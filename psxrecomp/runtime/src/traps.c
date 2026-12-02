/* traps.c — Phase 2 trap handlers.
 *
 * All traps abort with a diagnostic message.
 * Phase 2 expects MMIO abort before any trap fires.
 */

#include "cpu_state.h"
#include "psx_bss.h"
#include "psx_runtime.h"   /* fix B: psx_exc_escape_reason_t + g_exc_escape_reason */
#include "debug_server.h"
#include "crash_trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "psx_fiber.h"   /* cross-platform fibers (Win32 fibers / POSIX ucontext) */
#include "psx_scheduler.h" /* deterministic TCB scheduler carve-out (scaffolding) */
#include "parity_trace.h"  /* general two-process control-flow parity ring */
extern int  psx_wildtgt_is_data(uint32_t pc);
extern void psx_wildtgt_note(CPUState* cpu, uint32_t resume_pc, uint32_t cpu_pc);

/* RAM reader adapter for the parity trace (cpu->read_word takes only addr). */
static uint32_t traps_parity_rw(void* ctx, uint32_t addr) {
    return ((CPUState*)ctx)->read_word(addr);
}

/* Forward declarations from interrupts.c */
int psx_get_in_exception(void);
void psx_exc_window_enter(void);
void psx_exc_window_exit(void);
int psx_exc_window_active(void);
void psx_exc_window_reset(void);
void psx_exception_longjmp(void);
void psx_irq_refresh_cause_ip2(void);
void psx_kctx_escape_probe(CPUState *cpu, uint32_t site); /* interrupts.c */

/* Game-side clean-bridge guest-frame stack reset (src/clean_bridge.c strong
 * def overrides this stub when the game bridge is linked). Called on every
 * structured-escape landing: the longjmp abandons every live
 * br2_guest_frame without _free/_abandon, leaving the LIFO records and the
 * guest_sp mirror stale — the next _free would restore a foreign sp into
 * gpr[29]. */
__attribute__((weak))
void br2_guest_frame_reset(CPUState *cpu) { (void)cpu; }

/* Sentinel-0x80000048 reach diagnostics (battle VBlank IRQ wedge). Counts which
 * branch each reach takes and latches the full resume context of the FIRST
 * fallthrough — the in_exception==0 && async_rfe==0 case that produces pc=0. */
uint64_t g_sent_reach_total    = 0;
uint64_t g_sent_sync_longjmp   = 0;
uint64_t g_sent_async_resume   = 0;
uint64_t g_sent_fallthrough    = 0;
int      g_sent_ft_latched     = 0;
uint32_t g_sent_ft_in_exc      = 0;
uint32_t g_sent_ft_real_epc    = 0;
uint32_t g_sent_ft_escreason   = 0;
uint32_t g_sent_ft_rfe_pending = 0;
uint32_t g_sent_ft_k0          = 0;
uint32_t g_sent_ft_epc         = 0;
uint32_t g_sent_ft_ra          = 0;
uint32_t g_sent_ft_sp          = 0;
uint32_t g_sent_ft_asyncrfe    = 0;
uint32_t g_sent_ft_owner_lo    = 0;
uint32_t g_sent_ft_cur_lo      = 0;

/* ── Deterministic TCB scheduler — SCAFFOLDING (plan steps 1-2, INERT) ───────
 * These definitions back psx_scheduler.h. They are NOT yet wired into the live
 * thread-switch path: psx_change_thread_fiber (the host-fiber bridge) below is
 * still authoritative. Later steps add the outer scheduler loop, route
 * ChangeThread / ReturnFromException through structured escapes (longjmp to
 * g_scheduler_jmpbuf with a psx_run_reason_t), and remove the cpu->pc=0
 * host-control signalling + per-frame fiber recreation. Exported (external
 * linkage) so the inert symbols don't trip unused-symbol checks. */
jmp_buf            g_scheduler_jmpbuf;
psx_sched_escape_t g_sched_escape;

/* Single-level "switch back to the yielder" safety net. The old fiber bridge
 * remembered each thread's return_fiber so a target whose dispatch RETURNS
 * (rather than yielding back) resumed its yielder instead of killing the run.
 * In the redispatch model we keep the same one-level notion: the yielder's TCB
 * latched at the last YIELD_TO_TCB, restored if the target's top-level dispatch
 * returns. Zero = no pending return target (top-level pc==0 is a real exit). */
static uint32_t g_sched_return_tcb = 0;

/* sched_escape_ring (plan step 8) — always-on record of every structured
 * scheduler escape, queryable via the `sched_escape_ring` debug command. This
 * is the deterministic replacement for the fiber thread_event kinds 3-12. */
typedef struct SchedEscapeEntry {
    uint32_t seq;
    uint32_t frame;
    uint32_t reason;       /* psx_run_reason_t */
    uint32_t current_tcb;
    uint32_t target_tcb;
    uint32_t resume_pc;
    uint32_t pc;
    uint32_t ra;
    uint32_t sp;
} SchedEscapeEntry;
#define SCHED_ESCAPE_RING_CAP 256u
PSX_BSS SchedEscapeEntry g_sched_escape_ring[SCHED_ESCAPE_RING_CAP];
uint64_t g_sched_escape_seq = 0;

/* Kernel ctx-window escape probe ring (see psx_scheduler_run fixup): every
 * structured escape whose guest pc/EPC sat inside the interpreted kernel
 * SaveContext/RFE window [0x80002700,0x800029CC). */
uint64_t g_kctx_escape_count = 0;
uint32_t g_kctx_escape_ring[16][8];

static void sched_escape_ring_log(CPUState* cpu, uint32_t reason,
                                  uint32_t current_tcb, uint32_t target_tcb,
                                  uint32_t resume_pc)
{
    extern uint64_t s_frame_count;
    SchedEscapeEntry* e =
        &g_sched_escape_ring[g_sched_escape_seq & (SCHED_ESCAPE_RING_CAP - 1u)];
    e->seq         = (uint32_t)g_sched_escape_seq;
    e->frame       = (uint32_t)s_frame_count;
    e->reason      = reason;
    e->current_tcb = current_tcb;
    e->target_tcb  = target_tcb;
    e->resume_pc   = resume_pc;
    e->pc          = cpu->pc;
    e->ra          = cpu->gpr[31];
    e->sp          = cpu->gpr[29];
    g_sched_escape_seq++;
}

int psx_is_dispatchable(uint32_t pc)
{
    /* Fail closed on the known-bad resume PCs that the old pc=0 sentinel +
     * sentinel-EPC pathologies produced. A nonzero, non-sentinel PC is treated
     * as potentially dispatchable for now; a later step tightens this to "is a
     * registered function entry / re-enterable block leader" via the dispatch
     * tables (psx_game_is_function_entry + the BIOS dispatch table). */
    if (pc == 0u) return 0;
    if (pc == PSX_EXC_SENTINEL_PC) return 0;
    return 1;
}

/* Dispatch call contract state (see cpu_state.h for the model). */
int      g_psx_call_bail      = 0;
uint64_t g_psx_bail_first     = 0;
uint64_t g_psx_bail_resolved  = 0;
uint64_t g_psx_bail_flattened = 0;
uint64_t g_psx_bail_anomaly   = 0;

/* br2_call_generated bail telemetry — defined HERE (runtime) rather than in
 * src/clean_bridge.c so every game target links them: the EU target compiles
 * clean_bridge.c, but psx-runtime-us/-japan/-universal do not, and the debug
 * server's "call_bail" command references these unconditionally. clean_bridge.c
 * externs and increments them. */
uint64_t g_br2_bail_drops    = 0;
uint64_t g_br2_bail_unwinds  = 0;
uint32_t g_br2_bail_last_fn  = 0;
uint32_t g_bail_diag_site_fn = 0;
uint32_t g_bail_diag_entry_fn = 0; /* DIAG(f3117): last dispatched addr at bail set */
void *g_bail_diag_caller = 0;
uint32_t g_bail_diag_site_pc = 0, g_bail_diag_site_gpr8 = 0;
void *g_br2_badcall_caller = 0;
uint32_t g_br2_badcall_fn = 0, g_br2_badcall_ra = 0;
uint32_t g_br2_bail_last_ra  = 0;

/* Bail gpr[] snapshot (f3117): clean-C bridge frames restore callee-saved
 * regs on unwind, destroying the guest wild-flow register state before the
 * outermost trampoline flattens. Snapshot the full guest register file at the
 * moment bail is FIRST raised (deepest point, before any epilogue runs) and
 * restore it when the flatten resumes the wild pc — the resume must see the
 * register state the wild flow actually had, not host-restored leftovers. */
uint32_t g_bail_snap_gpr[32];
uint32_t g_bail_snap_hi = 0, g_bail_snap_lo = 0;
uint32_t g_bail_snap_pc = 0;    /* cpu->pc at snap (wild target for interp bail) */
uint32_t g_bail_snap_ra = 0;    /* gpr[31] at snap (wild target for contract bail) */
uint32_t g_bail_snap_wild = 0;  /* explicit wild resume pc for the snap pairing check */
uint32_t g_bail_restore_pc = 0; /* cpu->pc at last restore (dispatch pairing check) */
uint32_t g_bail_restore_site = 0;
int      g_bail_snap_valid = 0;

/* Last context-restore mechanism that committed cpu->gpr[] (t2-tripwire
 * tag, read by the T2TRIP ring in interrupts.c). 0 = none observed yet.
 *   1 = IRQ saved_gpr restore (interrupts.c do_restore)
 *   2 = IRQ deferred-switch saved_gpr restore (interrupts.c)
 *   3 = psx_restore_context_from_tcb (scheduler/CPS/manual-RFE resumes)
 *   4 = guest-RFE mirror (psx_syscall case 3, in-exception TCB restore)
 *   5 = bail-snapshot restore (psx_bail_restore_state)
 *   6 = PSX_RUN_RESUME_CURRENT (GPRs committed by the guest RFE itself) */
uint32_t g_ctx_restore_tag = 0;

void psx_bail_snap_state(CPUState *cpu) {
    int i;
    for (i = 0; i < 32; i++) g_bail_snap_gpr[i] = cpu->gpr[i];
    g_bail_snap_hi = cpu->hi;
    g_bail_snap_lo = cpu->lo;
    g_bail_snap_pc = cpu->pc;
    g_bail_snap_ra = cpu->gpr[31];
    /* Contract bail: the wild target is $ra (cpu->pc is set to it after the
     * snap returns). Interp bail overrides this with the handoff target. */
    g_bail_snap_wild = cpu->gpr[31];
    g_bail_snap_valid = 1;
}

/* Invalidate the snapshot WITHOUT restoring — for bail episodes that ended
 * without a flatten (contract resolve, scheduler escape, shadow-diff abort).
 * Leaving it armed lets a later unrelated dispatch consume stale gpr[] and
 * pair them with a foreign pc (the {pc,sp} desync behind the pc=0 deaths). */
void psx_bail_discard_state(void) {
    g_bail_snap_valid = 0;
}

void psx_bail_restore_state(CPUState *cpu) {
    int i;
    extern uint64_t g_tcb_ctx_gen; /* defined below with the TCB ctx helpers */
    if (!g_bail_snap_valid) return;
    g_bail_restore_pc = cpu->pc;   /* pc that will dispatch with restored gpr[] */
    for (i = 0; i < 32; i++) cpu->gpr[i] = g_bail_snap_gpr[i];
    cpu->hi = g_bail_snap_hi;
    cpu->lo = g_bail_snap_lo;
    /* Unconditional ctx-gen bump (audit d1c62bd4): this rewrites all 32
     * GPRs + HI/LO — a guest-visible register materialization the host
     * save/restore helpers never see, so the IRQ round-trip veto must
     * treat cpu->gpr[] as re-owned. */
    g_tcb_ctx_gen++;
    g_ctx_restore_tag = 5u;
    g_bail_snap_valid = 0;
}

/* ---- Deduped bail-source ledger (Tomba 2 wild-return / splash-spin diag) ----
 * psx_call_contract (cpu_state.h) calls psx_bail_record() at each FIRST-detected
 * contract violation with the call site's expected return address (site_ra — the
 * caller's continuation, i.e. the GAME wait-site that called into the kernel) and
 * the guest's actual wild target ($ra). We aggregate by (site_ra, wild_pc) and
 * surface the dominant key + unique-key count in the freeze heartbeat, so the
 * wild-return SOURCE is readable even when the bail storm saturates the main
 * thread and the window goes "Not Responding". unique_keys==1 ⇒ one bad call site
 * (a real contract bug); many ⇒ normal trampolines (just the cost of the spin). */
extern uint64_t s_frame_count;
#define BAIL_LEDGER_SLOTS 1024u
typedef struct {
    uint32_t site_ra;     /* expected return = caller continuation (game wait-site) */
    uint32_t wild_pc;     /* guest's actual $ra = wild-return destination          */
    uint32_t site_sp;
    uint32_t guest_sp;
    uint64_t count;
    uint32_t first_frame;
    uint8_t  used;
} BailLedgerSlot;
static BailLedgerSlot s_bail_ledger[BAIL_LEDGER_SLOTS];
static uint32_t s_bail_unique = 0;
/* First-ever wild return, latched (never overwritten) — the trigger instance. */
uint32_t g_bail_first_site_ra = 0, g_bail_first_wild_pc = 0;
uint32_t g_bail_first_site_sp = 0, g_bail_first_guest_sp = 0, g_bail_first_frame = 0;
/* Exception context at the first bail — confirms the "async interrupt delivered
 * mid-dirty-call" mechanism: in_exc=1 means the trigger bail happened while an
 * exception was being handled (= interrupt landed mid-overlay-call). */
uint32_t g_bail_first_in_exc = 0;
static int s_bail_first_latched = 0;

void psx_bail_record(uint32_t site_ra, uint32_t site_sp,
                     uint32_t wild_pc, uint32_t guest_sp) {
    if (!s_bail_first_latched) {
        s_bail_first_latched   = 1;
        g_bail_first_site_ra   = site_ra;  g_bail_first_wild_pc  = wild_pc;
        g_bail_first_site_sp   = site_sp;  g_bail_first_guest_sp = guest_sp;
        g_bail_first_frame     = (uint32_t)s_frame_count;
        g_bail_first_in_exc    = (uint32_t)psx_get_in_exception();
    }
    uint32_t h = (site_ra * 2654435761u) ^ (wild_pc * 40503u);
    uint32_t start = h & (BAIL_LEDGER_SLOTS - 1u);
    for (uint32_t i = 0; i < 16u; i++) {
        BailLedgerSlot *s = &s_bail_ledger[(start + i) & (BAIL_LEDGER_SLOTS - 1u)];
        if (s->used && s->site_ra == site_ra && s->wild_pc == wild_pc) {
            s->count++;
            return;
        }
        if (!s->used) {
            s->used = 1; s->site_ra = site_ra; s->wild_pc = wild_pc;
            s->site_sp = site_sp; s->guest_sp = guest_sp;
            s->count = 1; s->first_frame = (uint32_t)s_frame_count;
            s_bail_unique++;
            return;
        }
    }
    /* Probe window exhausted (>16 collisions): fold into the hashed slot so the
     * total stays honest even if the precise key is lost. */
    s_bail_ledger[start].count++;
}

/* Read the highest-count ledger entry (the dominant wild-return source). */
void psx_bail_ledger_top(uint32_t *site_ra, uint32_t *wild_pc, uint32_t *site_sp,
                         uint32_t *guest_sp, uint64_t *count, uint32_t *unique) {
    uint64_t best = 0; const BailLedgerSlot *bs = NULL;
    for (uint32_t i = 0; i < BAIL_LEDGER_SLOTS; i++) {
        if (s_bail_ledger[i].used && s_bail_ledger[i].count > best) {
            best = s_bail_ledger[i].count; bs = &s_bail_ledger[i];
        }
    }
    if (site_ra)  *site_ra  = bs ? bs->site_ra  : 0;
    if (wild_pc)  *wild_pc  = bs ? bs->wild_pc  : 0;
    if (site_sp)  *site_sp  = bs ? bs->site_sp  : 0;
    if (guest_sp) *guest_sp = bs ? bs->guest_sp : 0;
    if (count)    *count    = best;
    if (unique)   *unique   = s_bail_unique;
}

/* ---- $ra->1 corruption tripwire (Tomba 2 freeze confirm-first probe) ----
 * Latch the EXACT first moment guest $ra transitions to 0x00000001 (the degenerate
 * spin state $ra=$sp=1), tagged with the SITE that did it. Pins whether the clobber
 * is an overlay instruction (interp), the exception GPR-restore (exc-exit), or the
 * bail-flatten. Surfaced in the heartbeat. Site: 0=INTERP 1=EXC_EXIT 2=other. */
uint32_t g_ra_tw_latched = 0;
uint32_t g_ra_tw_site = 0;       /* which site clobbered $ra->1 */
uint32_t g_ra_tw_pc = 0;         /* guest PC at the clobber */
uint32_t g_ra_tw_prev_ra = 0;    /* $ra value immediately before */
uint32_t g_ra_tw_frame = 0;
uint32_t g_ra_tw_in_exc = 0;
uint32_t g_ra_tw_sp = 0;

/* One-shot latch: record the first $ra->1 clobber site for diagnostics. */
void psx_ra_tripwire(CPUState *cpu, uint32_t prev_ra, uint32_t pc, uint32_t site) {
    if (g_ra_tw_latched) return;
    if (cpu->gpr[31] == 1u && prev_ra != 1u) {
        g_ra_tw_latched = 1;
        g_ra_tw_site    = site;
        g_ra_tw_pc      = pc;
        g_ra_tw_prev_ra = prev_ra;
        g_ra_tw_frame   = (uint32_t)s_frame_count;
        g_ra_tw_in_exc  = (uint32_t)psx_get_in_exception();
        g_ra_tw_sp      = cpu->gpr[29];
    }
}

/* Write crash text, dump the ring, then halt/exit via psx_fatal_halt. */
static void trap_crash(const char* msg) {
    FILE* cf = fopen("psx_crash.txt", "w");
    if (cf) { fprintf(cf, "%s\n", msg); fclose(cf); }
    /* Full ring dump, then halt-and-serve (debug builds) / exit(1)
     * (release). Never returns — call sites' trailing exit(1) are
     * unreachable belt-and-braces. */
    psx_fatal_halt(msg);
}

static int psx_is_valid_tcb(CPUState* cpu, uint32_t tcb)
{
    uint32_t base = cpu->read_word(0x00000110u);
    uint32_t size = cpu->read_word(0x00000114u);
    if (base == 0 || size == 0) return 0;
    uint32_t offset = tcb - base;
    return offset < size && (offset % 0xC0u) == 0;
}

/* ChatGPT-conferred 2026-06-29 "slice-exit provenance": records WHY cpu->pc became 0
 * when a thread fiber's psx_dispatch returns (fiber_dispatch_exit). Distinguishes a
 * legitimate GUEST return (the guest's own jr/function-return left pc=0 — normal
 * per-frame recreate, fiber theory dead) from a HOST artifact (fiber-switch resume,
 * dispatch miss, etc.). Reset to GUEST_RETURN before each psx_dispatch slice; the
 * artifact sites override it. Logged as the value of the kind-13/26 fiber_dispatch_exit
 * thread event (was cpu->pc, which is always 0 there and uninformative). */
enum {
    PSX_PC0_GUEST_RETURN = 0,   /* default: guest jr/function-return set pc=0 */
    PSX_PC0_CHANGE_SELF  = 1,   /* psx_change_thread_fiber current==target */
    PSX_PC0_FIBER_SWITCH = 2,   /* psx_change_thread_fiber after psx_fiber_switch resume */
    PSX_PC0_CRIT_SECTION = 3,   /* EnterCriticalSection/ExitCriticalSection */
    PSX_PC0_DISPATCH_MISS = 4,  /* psx_unknown_dispatch couldn't resolve a target */
};
uint32_t g_pc0_reason = PSX_PC0_GUEST_RETURN;

static uint32_t psx_current_tcb_ptr(CPUState* cpu)
{
    uint32_t tcbh = cpu->read_word(0x00000108u);
    return tcbh ? cpu->read_word(tcbh) : 0;
}

static void psx_set_current_tcb(CPUState* cpu, uint32_t tcb)
{
    uint32_t tcbh = cpu->read_word(0x00000108u);
    if (tcbh) cpu->write_word(tcbh, tcb);
}

/* Save/restore PC ring — diagnoses thread-resume drift.
 *
 * Each thread switch logs the (op, tcb, pc, sp, ra) tuple at save and
 * restore. Read back via debug_server "thread_ctx_ring" to see whether
 * a thread's saved resume_pc matches the one we later restore. If a
 * save/restore pair for the same TCB shows different resume_pc with no
 * intervening progress, the recompiled code never advanced and we have
 * a thread-state corruption signal. */
typedef struct ThreadCtxRingEntry {
    uint32_t seq;
    uint32_t frame;
    uint8_t  op;       /* 0=save 1=restore */
    uint8_t  pad0[3];
    uint32_t tcb;
    uint32_t resume_pc;/* save: passed-in resume_pc; restore: read from TCB+128 */
    uint32_t gpr_29;   /* sp */
    uint32_t gpr_31;   /* ra */
    uint32_t cop0_sr;
    uint32_t cop0_epc;
} ThreadCtxRingEntry;
#define THREAD_CTX_RING_CAP 256u
PSX_BSS ThreadCtxRingEntry g_thread_ctx_ring[THREAD_CTX_RING_CAP];
uint64_t g_thread_ctx_ring_seq = 0;

/* bad-epc latch ring (psx_syscall case-3 manual TCB restore): each row is
 * {seq, target_tcb(gpr5), tcb_ptr_addr=*(0x108), ctx_base=*tcb_ptr_addr,
 *  save_area=ctx_base+8, saved_epc=*(save_area+128), cpu->pc, ra} captured
 * when the committed resume-PC lands in the CD read-session data block
 * 0x801BC000-0x801CD000 — the 0x801BCB98/0x801BCBA0 wild-dispatch family.
 * 16-deep rolling ring; dumped by freeze_heartbeat. */
uint64_t g_badctx_seq = 0;
uint32_t g_badctx_ring[16][8];

/* wildfn ring (f3117 wedge): clean-bridge call_* entries whose target fn
 * landed in a guest DATA window — fed by src/clean_bridge.c wildfn_check,
 * which tests phys<0x10000 / top-of-RAM / scratchpad before calling
 * br2_wildfn_note. Row: {seq, fn, ra, pc, a0, a1, a2, a3}; ra is the
 * synthetic jalr link (e.g. 0x801a1c34) naming the exact call site.
 * Storage lives here (not clean_bridge.c) so runtime targets that compile
 * debug_server.c without the BR2 game bridge still link. */
#define WILDFN_RING_CAP 32u
uint64_t g_wildfn_seq = 0;
uint32_t g_wildfn_ring[WILDFN_RING_CAP][8];

void br2_wildfn_note(uint32_t fn, uint32_t ra, uint32_t pc,
                     uint32_t a0, uint32_t a1,
                     uint32_t a2, uint32_t a3)
{
    uint32_t i = (uint32_t)(g_wildfn_seq & (WILDFN_RING_CAP - 1u));
    g_wildfn_ring[i][0] = (uint32_t)g_wildfn_seq;
    g_wildfn_ring[i][1] = fn;
    g_wildfn_ring[i][2] = ra;
    g_wildfn_ring[i][3] = pc;
    g_wildfn_ring[i][4] = a0;
    g_wildfn_ring[i][5] = a1;
    g_wildfn_ring[i][6] = a2;
    g_wildfn_ring[i][7] = a3;
    g_wildfn_seq++;
}

/* gp_call ring (f3117): EVERY clean-bridge call_* entry records live gp
 * (gpr[28]) and sp (gpr[29] — thread discriminator: kernel coroutine
 * stacks vs the main-thread 0x801FFxxx stack). wildfn only catches
 * data-window targets, but the poison is gp=0 entering task_slot_fns_run
 * (clean C, no guest block pc for op6). Row:
 * {seq, fn, gp, ra, sp, a0, a1, frame}. */
#define GP_CALL_RING_CAP 512u
uint64_t g_gp_call_seq = 0;
uint32_t g_gp_call_ring[GP_CALL_RING_CAP][8];

/* gp transition detector state (see br2_gp_call_note) */
#define GP_PG_CAP 256u
#define GP_TR_CAP 128u
uint64_t g_gp_tr_seq = 0;
uint32_t g_gp_pg_page[GP_PG_CAP];
uint32_t g_gp_pg_gp[GP_PG_CAP];
uint32_t g_gp_tr[GP_TR_CAP][8];

void br2_gp_call_note(uint32_t fn, uint32_t gp, uint32_t ra, uint32_t sp,
                      uint32_t a0, uint32_t a1)
{
    uint32_t i = (uint32_t)(g_gp_call_seq & (GP_CALL_RING_CAP - 1u));
    g_gp_call_ring[i][0] = (uint32_t)g_gp_call_seq;
    g_gp_call_ring[i][1] = fn;
    g_gp_call_ring[i][2] = gp;
    g_gp_call_ring[i][3] = ra;
    g_gp_call_ring[i][4] = sp;
    g_gp_call_ring[i][5] = a0;
    g_gp_call_ring[i][6] = a1;
    g_gp_call_ring[i][7] = (uint32_t)s_frame_count;
    g_gp_call_seq++;

    /* gp-transition detector: each thread's stack pages have a CONSTANT gp
     * (set once at thread start, never legitimately rewritten). A gp change
     * observed on the same sp page = the ctx-restore poison boundary.
     * Direct-mapped page->gp table; collisions only cause extra first-seen
     * records, never a missed transition (the flip is per-page immediate). */
    {
        uint32_t pg = sp & ~0xFFFu;
        uint32_t h = (pg >> 12) & (GP_PG_CAP - 1u);
        if (g_gp_pg_page[h] == pg) {
            if (g_gp_pg_gp[h] != gp) {
                uint32_t j = (uint32_t)(g_gp_tr_seq & (GP_TR_CAP - 1u));
                g_gp_tr[j][0] = (uint32_t)g_gp_tr_seq;
                g_gp_tr[j][1] = sp;
                g_gp_tr[j][2] = g_gp_pg_gp[h];   /* old gp */
                g_gp_tr[j][3] = gp;              /* new gp */
                g_gp_tr[j][4] = fn;
                g_gp_tr[j][5] = ra;
                g_gp_tr[j][6] = a0;
                g_gp_tr[j][7] = (uint32_t)s_frame_count;
                g_gp_tr_seq++;
                g_gp_pg_gp[h] = gp;
            }
        } else {
            g_gp_pg_page[h] = pg;
            g_gp_pg_gp[h] = gp;
        }
    }
}

extern uint64_t s_frame_count;

static void thread_ctx_ring_log(CPUState* cpu, uint32_t tcb,
                                uint32_t resume_pc, uint8_t op)
{
    ThreadCtxRingEntry* e = &g_thread_ctx_ring[g_thread_ctx_ring_seq & (THREAD_CTX_RING_CAP - 1u)];
    e->seq        = (uint32_t)g_thread_ctx_ring_seq;
    e->frame      = (uint32_t)s_frame_count;
    e->op         = op;
    e->tcb        = tcb;
    e->resume_pc  = resume_pc;
    e->gpr_29     = cpu->gpr[29];
    e->gpr_31     = cpu->gpr[31];
    e->cop0_sr    = cpu->cop0[12];
    e->cop0_epc   = cpu->cop0[14];
    g_thread_ctx_ring_seq++;
}

/* Wedge-context ring (devin-azc; proof/az3b_gpr_audit.md): records EVERY
 * TCB save / TCB restore / guest-RFE TCB restore with the registers that
 * decide the OpenBIOS SwitchThread `jalr ra,t2` target — resume_pc,
 * gpr[10] (t2), gpr[4] (a0) — plus the call-site tag (g_wedge_ctx_site),
 * in_exception, dispatch depth, frame and cycle. This discriminates the
 * two poison classes for the ra=0xBFC06694 wild-dispatch wedge:
 *   TCB-poison   — a save paired resume_pc=0xBFC06684-class with a gpr[10]
 *                  that was already non-code (0x1F800028-class), or a
 *                  restore delivering a foreign gpr[10];
 *   saved_gpr-poison — the same-thread IRQ snapshot/restore pairing in
 *                  interrupts.c skewed instead.
 * op: 1=psx_save_context_to_tcb, 2=psx_restore_context_from_tcb,
 *     3=guest-emulated RFE mirror (psx_syscall case 3, in-exception). */
#define WEDGE_CTX_RING_CAP 256u
typedef struct WedgeCtxEntry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t op;
    uint32_t site;
    uint32_t tcb;
    uint32_t resume_pc;
    uint32_t gpr10;   /* t2 — SwitchThread jalr target register */
    uint32_t gpr4;    /* a0 — ctx pointer arg */
    uint32_t gpr29;   /* sp */
    uint32_t gpr31;   /* ra */
    uint32_t pc;      /* cpu->pc at the event (syscall site for op 3) */
    uint32_t in_exc;
    uint32_t depth;
} WedgeCtxEntry;
PSX_BSS WedgeCtxEntry g_wedge_ctx_ring[WEDGE_CTX_RING_CAP];
uint64_t g_wedge_ctx_seq  = 0;
uint32_t g_wedge_ctx_site = 0; /* callers tag the save/restore site */

static void wedge_ctx_ring_log(CPUState* cpu, uint32_t op, uint32_t tcb,
                               uint32_t resume_pc)
{
    extern uint64_t psx_get_cycle_count(void);
    extern int      g_psx_dispatch_depth;
    WedgeCtxEntry* e =
        &g_wedge_ctx_ring[g_wedge_ctx_seq & (WEDGE_CTX_RING_CAP - 1u)];
    e->seq       = g_wedge_ctx_seq;
    e->cycle     = psx_get_cycle_count();
    e->frame     = (uint32_t)s_frame_count;
    e->op        = op;
    e->site      = g_wedge_ctx_site;
    e->tcb       = tcb;
    e->resume_pc = resume_pc;
    e->gpr10     = cpu->gpr[10];
    e->gpr4      = cpu->gpr[4];
    e->gpr29     = cpu->gpr[29];
    e->gpr31     = cpu->gpr[31];
    e->pc        = cpu->pc;
    e->in_exc    = (uint32_t)psx_get_in_exception();
    e->depth     = (uint32_t)g_psx_dispatch_depth;
    g_wedge_ctx_seq++;
}

/* Wild-dispatch TCB snapshot ring (devin-azc): the guest kernel's own
 * exception/TCB machinery (interpreted RAM ~0x27BC save / ~0x29CC RFE)
 * delivers thread resumes WITHOUT a host block-leader check, so a poisoned
 * guest TCB image {resume_pc@+128, gpr[]@+8..} jumps straight to a wild
 * dispatch target. At the miss moment the just-consumed TCB save area still
 * holds the exact image the guest RFE loaded (k0=save+128, gpr[i]=save+i*4).
 * This ring captures that image: slot_* are the TCB bytes, live_* are the
 * CPUState registers at the miss. site: 1=unknown_dispatch (traps.c),
 * 2=dirty-dispatch pc=0 tripwire (dirty_ram_interp.c). */
#define WILD_TCB_RING_CAP 32u
typedef struct WildTcbEntry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t addr;        /* wild dispatch target just attempted */
    uint32_t site;
    uint32_t pcb;
    uint32_t tcb;
    uint32_t slot_resume; /* TCB+136  = save+128 (guest RFE k0) */
    uint32_t slot_gpr10;  /* TCB+48   = save+40  (t2) */
    uint32_t slot_ra;     /* TCB+132  = save+124 */
    uint32_t slot_sr;     /* TCB+148  = save+140 */
    uint32_t slot_cause;  /* TCB+152  = save+144 */
    uint32_t live_gpr10;
    uint32_t live_gpr31;
    uint32_t live_gpr4;
    uint32_t live_gpr16;
    uint32_t epc;
    uint32_t cause;
} WildTcbEntry;
PSX_BSS WildTcbEntry g_wild_tcb_ring[WILD_TCB_RING_CAP];
uint64_t g_wild_tcb_seq = 0;

void psx_wild_tcb_snapshot(CPUState* cpu, uint32_t addr, uint32_t site)
{
    extern uint64_t psx_get_cycle_count(void);
    extern uint64_t s_frame_count;
    WildTcbEntry* e =
        &g_wild_tcb_ring[g_wild_tcb_seq & (WILD_TCB_RING_CAP - 1u)];
    e->seq   = g_wild_tcb_seq++;
    e->cycle = psx_get_cycle_count();
    e->frame = (uint32_t)s_frame_count;
    e->addr  = addr;
    e->site  = site;
    e->live_gpr10 = cpu->gpr[10];
    e->live_gpr31 = cpu->gpr[31];
    e->live_gpr4  = cpu->gpr[4];
    e->live_gpr16 = cpu->gpr[16];
    e->epc        = cpu->cop0[14];
    e->cause      = cpu->cop0[13];
    /* Kernel PCB: *(0x108) = PCB ptr, *PCB = current TCB (same walk the
     * guest save routine at phys ~0x27BC and interrupts.c entry_tcb use). */
    uint32_t pcb = cpu->read_word(0x108u);
    e->pcb = pcb;
    uint32_t tcb = pcb ? cpu->read_word(pcb & 0x1FFFFFFFu) : 0u;
    e->tcb = tcb;
    if (tcb) {
        uint32_t t = tcb & 0x1FFFFFFFu;
        e->slot_resume = cpu->read_word(t + 136u);
        e->slot_gpr10  = cpu->read_word(t + 48u);
        e->slot_ra     = cpu->read_word(t + 132u);
        e->slot_sr     = cpu->read_word(t + 148u);
        e->slot_cause  = cpu->read_word(t + 152u);
    } else {
        e->slot_resume = e->slot_gpr10 = e->slot_ra = 0u;
        e->slot_sr = e->slot_cause = 0u;
    }
}

/* Fail-closed: the host exception sentinel must NEVER be persisted into a TCB as a
 * thread's resume PC, nor read back out of one. Fix B made the interrupted resume PC
 * the REAL guest PC; if a sentinel ever lands in a TCB EPC slot again it means the
 * legacy boundary-fallback (interrupts.c) leaked into a SAVED (cross-thread) context,
 * which would silently mis-resume that thread through stale host escape state. Halt
 * loudly instead of resuming wrong. Never returns on a hit. */
static void psx_assert_no_sentinel_pc(const char* where, uint32_t tcb, uint32_t pc)
{
    if (pc == PSX_EXC_SENTINEL_PC) {
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "fatal: exception sentinel 0x%08X persisted in TCB 0x%08X resume PC (%s)",
                 (unsigned)pc, (unsigned)tcb, where);
        trap_crash(buf);
    }
}

/* Diagnostic (battle VBlank pc=0 wedge): psx_assert_no_sentinel_pc rejects the
 * exception sentinel but NOT resume_pc==0, so a thread can be saved with a null
 * resume PC into TCB+0x88 and later restored to pc==0. Latch every null-resume
 * save with the context that produced it. */
uint64_t g_tcbsave_zero_count  = 0;
uint32_t g_tcbsave_zero_tcb    = 0;
uint32_t g_tcbsave_zero_pc     = 0;
uint32_t g_tcbsave_zero_func   = 0;
int      g_tcbsave_zero_inexc  = -1;
int      g_tcbsave_zero_depth  = -1;
int      g_tcbsave_zero_latched= 0;

/* TCB context-materialization generation (BR2 wild-jalr wedge, round-trip
 * hole): bumped on EVERY psx_save_context_to_tcb / psx_restore_context_from_tcb.
 * The IRQ exit classifier snapshots it at exception entry; if it advanced
 * during the handler window, the guest's own context machinery re-materialized
 * cpu->gpr[] from a TCB — including PCB[0] round-trips (A->B->A) that leave
 * entry_tcb == exit_tcb while the register file legitimately changed twice.
 * In that case the entry-time saved_gpr snapshot is stale and restoring it
 * installs foreign registers (the SwitchThread wild-jalr poison). */
uint64_t g_tcb_ctx_gen = 0;

static void psx_save_context_to_tcb(CPUState* cpu, uint32_t tcb, uint32_t resume_pc)
{
    g_tcb_ctx_gen++;
    psx_assert_no_sentinel_pc("save_context_to_tcb", tcb, resume_pc);
    if (resume_pc == 0u) {
        extern uint32_t g_debug_current_func_addr;
        extern int      psx_get_in_exception(void);
        extern int      g_psx_dispatch_depth;
        g_tcbsave_zero_count++;
        if (!g_tcbsave_zero_latched) {
            g_tcbsave_zero_latched = 1;
            g_tcbsave_zero_tcb     = tcb;
            g_tcbsave_zero_pc      = cpu->pc;
            g_tcbsave_zero_func    = g_debug_current_func_addr;
            g_tcbsave_zero_inexc   = psx_get_in_exception();
            g_tcbsave_zero_depth   = g_psx_dispatch_depth;
        }
    }
    uint32_t save = tcb + 8u;
    uint32_t sr = cpu->cop0[12];
    for (int i = 1; i < 32; i++) {
        if (i == 26) continue; /* k0 is the BIOS restore jump register. */
        cpu->write_word(save + (uint32_t)i * 4u, cpu->gpr[i]);
    }
    cpu->write_word(save + 128u, resume_pc);
    cpu->write_word(save + 132u, cpu->hi);
    cpu->write_word(save + 136u, cpu->lo);
    cpu->write_word(save + 140u, (sr & ~0x3Fu) | ((sr & 0x0Fu) << 2));
    cpu->write_word(save + 144u, cpu->cop0[13]);
    thread_ctx_ring_log(cpu, tcb, resume_pc, 0);
    wedge_ctx_ring_log(cpu, 1u, tcb, resume_pc);
    debug_server_log_thread_event(1, cpu, tcb, tcb, resume_pc);
}

static uint32_t psx_restore_context_from_tcb(CPUState* cpu, uint32_t tcb)
{
    g_tcb_ctx_gen++;
    uint32_t save = tcb + 8u;
    for (int i = 1; i < 32; i++) {
        if (i == 26) continue;
        cpu->gpr[i] = cpu->read_word(save + (uint32_t)i * 4u);
    }
    cpu->hi = cpu->read_word(save + 132u);
    cpu->lo = cpu->read_word(save + 136u);
    {
        uint32_t saved_sr = cpu->read_word(save + 140u);
        cpu->cop0[12] = (saved_sr & 0xFFFFFFF0u) | ((saved_sr >> 2) & 0x0Fu);
    }
    /* Restore the saved CAUSE, then re-derive IP2. On hardware the IP field is
     * live interrupt-line state and is never storage, so it cannot meaningfully
     * be saved and restored: a context captured while an interrupt was pending
     * and restored after the ack would re-latch a phantom IP2 out of guest
     * memory. Reload the architecturally-saved bits, then let the single owner
     * recompute bit 10 from the actual line. */
    cpu->cop0[13] = cpu->read_word(save + 144u);
    psx_irq_refresh_cause_ip2();
    cpu->gpr[26] = cpu->read_word(save + 128u);
    psx_assert_no_sentinel_pc("restore_context_from_tcb", tcb, cpu->gpr[26]);
    g_ctx_restore_tag = 3u;
    thread_ctx_ring_log(cpu, tcb, cpu->gpr[26], 1);
    wedge_ctx_ring_log(cpu, 2u, tcb, cpu->gpr[26]);
    debug_server_log_thread_event(2, cpu, psx_current_tcb_ptr(cpu), tcb, cpu->gpr[26]);
    if (psx_wildtgt_is_data(cpu->gpr[26]))
        psx_wildtgt_note(cpu, cpu->gpr[26], tcb);
    return cpu->gpr[26];
}

/* Deferred cooperative thread switch (Ape Escape memcard fix #2).
 *
 * A genuine in-exception ChangeThread (interrupts.c kind-30) must be honored at
 * the OUTERMOST dispatch boundary, never mid-nested-host-dispatch: only at the
 * outermost boundary is the interrupted thread's guest state fully materialized
 * in CPUState (cpu->pc == the true block PC, GPRs live) rather than split across
 * a stale resume-PC latch + the host C call stack. Switching mid-nest saves a
 * poisoned TCB context (latched PC ahead of the live registers) → the resumed
 * thread dispatches a jumptable with a smeared index → misaligned DISPATCH FATAL.
 *
 * These thin exports let the interrupt path (interrupts.c) re-save the deferred
 * thread cleanly and re-point PCB[0] at the outermost boundary, using the same
 * TCB layout the scheduler save/restore already owns. */
void psx_sched_save_context(CPUState* cpu, uint32_t tcb, uint32_t resume_pc)
{
    psx_save_context_to_tcb(cpu, tcb, resume_pc);
}

void psx_sched_set_current_tcb(CPUState* cpu, uint32_t tcb)
{
    psx_set_current_tcb(cpu, tcb);
}

uint32_t psx_sched_current_tcb(CPUState* cpu)
{
    return psx_current_tcb_ptr(cpu);
}

typedef struct HostThreadFiber {
    uint32_t tcb;
    psx_fiber_t fiber;
    psx_fiber_t return_fiber;
    uint32_t return_tcb;
    CPUState* cpu;
    int used;
    int owned;
    int closed;
} HostThreadFiber;

static HostThreadFiber s_host_threads[32];
static psx_fiber_t s_main_fiber;

static uint32_t psx_tcb_state(CPUState* cpu, uint32_t tcb)
{
    return psx_is_valid_tcb(cpu, tcb) ? cpu->read_word(tcb) : 0;
}

static psx_fiber_t psx_current_host_fiber(void)
{
    if (!s_main_fiber) {
        s_main_fiber = psx_fiber_convert_thread();
        if (!s_main_fiber) {
            trap_crash("psx_fiber_convert_thread failed");
            exit(1);
        }
    }
    return psx_fiber_current();
}

static HostThreadFiber* psx_find_host_thread(uint32_t tcb)
{
    for (size_t i = 0; i < sizeof(s_host_threads) / sizeof(s_host_threads[0]); i++) {
        if (s_host_threads[i].used && s_host_threads[i].tcb == tcb) {
            return &s_host_threads[i];
        }
    }
    return NULL;
}

static HostThreadFiber* psx_alloc_host_thread(void)
{
    for (size_t i = 0; i < sizeof(s_host_threads) / sizeof(s_host_threads[0]); i++) {
        if (!s_host_threads[i].used) {
            memset(&s_host_threads[i], 0, sizeof(s_host_threads[i]));
            s_host_threads[i].used = 1;
            return &s_host_threads[i];
        }
    }
    trap_crash("BIOS thread fiber table full");
    exit(1);
}

static HostThreadFiber* psx_bind_current_host_thread(CPUState* cpu, uint32_t tcb)
{
    psx_fiber_t fiber = psx_current_host_fiber();
    HostThreadFiber* slot = psx_find_host_thread(tcb);
    if (!slot) {
        slot = psx_alloc_host_thread();
    }
    slot->tcb = tcb;
    slot->fiber = fiber;
    slot->cpu = cpu;
    slot->used = 1;
    slot->owned = (fiber != s_main_fiber);
    slot->closed = 0;
    return slot;
}

static void psx_thread_fiber_entry(void* param)
{
    HostThreadFiber* slot = (HostThreadFiber*)param;
    CPUState* cpu = slot->cpu;

    debug_server_log_thread_event(10, cpu, psx_current_tcb_ptr(cpu), slot->tcb, 0);
    psx_set_current_tcb(cpu, slot->tcb);
    g_wedge_ctx_site = 4u;
    uint32_t target_pc = psx_restore_context_from_tcb(cpu, slot->tcb);
    g_wedge_ctx_site = 0u;
    psx_assert_no_sentinel_pc("thread_fiber_entry dispatch", slot->tcb, target_pc);
    g_pc0_reason = PSX_PC0_GUEST_RETURN; /* default; artifact sites override during dispatch */
    if (target_pc != 0) {
        psx_dispatch(cpu, target_pc);
    }

    /* Tomba2 loader-thread diagnosis (Patch 1, trace-only): record the dispatch
     * EXIT state for this thread's fiber. kind 13 = psx_dispatch returned with
     * in_exception==0; kind 26 = with in_exception==1. target_pc field carries the
     * FINAL cpu->pc the dispatch returned with (0 = sentinel/clean-exit path; any
     * non-zero = a surfaced transfer). This is the decisive "exit reason" (vs the
     * garbage ra): if the worker thread's dispatch returns with cpu->pc==0 / a
     * surfaced transfer rather than a verified thread-close, closing the fiber here
     * is wrong. */
    /* value = g_pc0_reason (slice-exit provenance) instead of cpu->pc (always 0 here). */
    debug_server_log_thread_event(psx_get_in_exception() ? 26u : 13u, cpu,
                                  psx_current_tcb_ptr(cpu), slot->tcb, g_pc0_reason);
    debug_server_log_thread_event(11, cpu, psx_current_tcb_ptr(cpu), slot->tcb, target_pc);
    slot->closed = 1;
    /* Guest BIOS code owns the TCB state. A host fiber can finish because a
     * thread returned through the BIOS scheduler path, but changing the BIOS
     * TCB here races with games that keep that thread runnable. */

    if (slot->return_fiber) {
        if (psx_is_valid_tcb(cpu, slot->return_tcb)) {
            psx_set_current_tcb(cpu, slot->return_tcb);
            g_wedge_ctx_site = 4u;
            (void)psx_restore_context_from_tcb(cpu, slot->return_tcb);
            g_wedge_ctx_site = 0u;
        }
        debug_server_log_thread_event(12, cpu, slot->tcb, slot->return_tcb, 0);
        psx_fiber_switch(slot->return_fiber);
    }

    trap_crash("BIOS thread fiber returned with no scheduler target");
    exit(1);
}

static HostThreadFiber* psx_get_or_create_host_thread(CPUState* cpu, uint32_t tcb)
{
    HostThreadFiber* slot = psx_find_host_thread(tcb);
    if (psx_tcb_state(cpu, tcb) != 0x4000u) {
        return NULL;
    }

    if (slot && slot->fiber && !slot->closed) {
        return slot;
    }

    if (!slot) {
        slot = psx_alloc_host_thread();
    } else if (slot->fiber && slot->owned && slot->fiber != psx_fiber_current()) {
        psx_fiber_destroy(slot->fiber);
        slot->fiber = NULL;
    }

    slot->tcb = tcb;
    slot->cpu = cpu;
    slot->return_fiber = NULL;
    slot->return_tcb = 0;
    slot->owned = 1;
    slot->closed = 0;
    /* Guest-thread fiber stack. Default 1 MB; PSX_FIBER_STACK_KB overrides it so
     * the long-run-freeze repro can be run at 0.5x/2x stack (RECURSION_BUG.md §17
     * orthogonal test): if the overflow frame scales ~linearly with stack size,
     * the freeze is gradual host-stack accumulation, not a frame-50k trigger. */
    static long s_fiber_kb = -1;
    if (s_fiber_kb < 0) {
        const char *e = getenv("PSX_FIBER_STACK_KB");
        s_fiber_kb = (e && *e) ? atol(e) : 1024;
        if (s_fiber_kb < 256) s_fiber_kb = 256;
    }
    slot->fiber = psx_fiber_create((size_t)s_fiber_kb * 1024u, psx_thread_fiber_entry, slot);
    if (!slot->fiber) {
        trap_crash("psx_fiber_create failed for BIOS thread");
        exit(1);
    }
    return slot;
}

static int psx_change_thread_fiber(CPUState* cpu, uint32_t target_tcb)
{
    uint32_t current_tcb = psx_current_tcb_ptr(cpu);
    /* data-shard purity: a green-thread switch inside a capture window would
     * record OTHER threads' work into the shard — poison the capture. */
    { extern void ds_note_thread_switch(void); ds_note_thread_switch(); }
    debug_server_log_thread_event(3, cpu, current_tcb, target_tcb, 0);
    if (!psx_is_valid_tcb(cpu, current_tcb) || !psx_is_valid_tcb(cpu, target_tcb)) {
        debug_server_log_thread_event(4, cpu, current_tcb, target_tcb, 0);
        return 0;
    }
    if (current_tcb == target_tcb) {
        debug_server_log_thread_event(5, cpu, current_tcb, target_tcb, cpu->gpr[31]);
        g_pc0_reason = PSX_PC0_CHANGE_SELF;
        cpu->pc = 0;
        return 1;
    }

    /* Never let a speculative native shadow pass switch host/guest threads.
     * The authoritative interpreter pass would already have escaped if this
     * switch were real; reaching it only in native code proves divergence. */
    {
        extern int overlay_loader_shadow_native_thread_switch_bail(void);
        if (overlay_loader_shadow_native_thread_switch_bail()) return -1;
    }

    HostThreadFiber* current = psx_bind_current_host_thread(cpu, current_tcb);
    int saved_current_context = 0;
    if (psx_tcb_state(cpu, current_tcb) == 0x4000u) {
        g_wedge_ctx_site = 2u;
        psx_save_context_to_tcb(cpu, current_tcb, cpu->gpr[31]);
        g_wedge_ctx_site = 0u;
        saved_current_context = 1;
    } else {
        /* 0x1000 is the BIOS closed/free state and must retire the host fiber.
         * Other non-runnable states can still have a suspended generated C
         * stack that must be resumed later. */
        if (psx_tcb_state(cpu, current_tcb) == 0x1000u) {
            current->closed = 1;
        }
        debug_server_log_thread_event(6, cpu, current_tcb, target_tcb, 0);
    }

    HostThreadFiber* target = psx_get_or_create_host_thread(cpu, target_tcb);
    if (!target) {
        debug_server_log_thread_event(7, cpu, current_tcb, target_tcb, 0);
        return 0;
    }

    target->return_fiber = current->fiber;
    target->return_tcb = current_tcb;

    psx_set_current_tcb(cpu, target_tcb);
    g_wedge_ctx_site = 5u;
    (void)psx_restore_context_from_tcb(cpu, target_tcb);
    g_wedge_ctx_site = 0u;
    debug_server_log_thread_event(8, cpu, current_tcb, target_tcb, 0);
    psx_fiber_switch(target->fiber);

    /* The switch returns on the original native stack, but CPUState is
     * shared globally and still contains the fiber that just yielded back.
     * Restore the TCB we saved above before continuing on this stack. */
    if (saved_current_context && psx_is_valid_tcb(cpu, current_tcb)) {
        psx_set_current_tcb(cpu, current_tcb);
        g_wedge_ctx_site = 5u;
        (void)psx_restore_context_from_tcb(cpu, current_tcb);
        g_wedge_ctx_site = 0u;
    }

    /* If a non-owner fiber requested an exception longjmp while we were
     * suspended, it deferred it by SwitchToFiber'ing back to us (the
     * owner). Honor it now from the correct stack. */
    extern void* g_exception_owner_fiber;
    extern int   g_pending_exception_longjmp;
    extern jmp_buf exception_jmpbuf;
    extern int   psx_exception_jmpbuf_live(void);
    if (g_pending_exception_longjmp && psx_fiber_current() == g_exception_owner_fiber) {
        int code = g_pending_exception_longjmp;
        g_pending_exception_longjmp = 0;
        /* Dead-frame guard (same as deferred_exception_longjmp): the jmp_buf
         * bytes may be stale if the owning setjmp frame already returned —
         * never longjmp into it. The escape's cpu->pc/GPR commit already
         * happened, so declining just lets this thread continue. */
        if (!psx_exception_jmpbuf_live()) {
            extern uint64_t g_stale_exc_longjmp;
            g_stale_exc_longjmp++;
        } else {
        /* Same shadow-frame hardening as deferred_exception_longjmp: this is
         * the deferred-honor site — the actual unwind of the OWNER fiber's
         * frames happens here, so a live shadow frame on this stack must have
         * its globals restored before the jump. */
        extern uint64_t g_exc_setjmp_epoch;
        extern void overlay_loader_shadow_escape_fixup(uint64_t target_epoch);
        overlay_loader_shadow_escape_fixup(g_exc_setjmp_epoch);
        psx_kctx_escape_probe(cpu, 0xFDu); /* deferred pending-longjmp honor */
        longjmp(exception_jmpbuf, code);
        }
    }

    debug_server_log_thread_event(9, cpu, target_tcb, current_tcb, 0);
    g_pc0_reason = PSX_PC0_FIBER_SWITCH;
    cpu->pc = 0;
    return 1;
}

/* ── Deterministic TCB scheduler — LIVE (carve-out, replaces the fiber bridge) ─
 *
 * psx_request_thread_switch performs a cooperative thread switch by committing
 * the yielding thread's full context to its TCB, repointing dword_108->entry at
 * the target, and longjmp-ing to the outer scheduler loop (psx_scheduler_run),
 * which restores the target TCB and re-dispatches its EPC. No host fibers, no
 * per-thread native stacks, no cpu->pc=0 host signal — thread selection is a
 * pure function of guest TCB state (HLE_SCHEDULER_CARVEOUT_PLAN.md §9).
 *
 * This only runs with in_exception==0 (psx_syscall case 3 gates it), so the
 * longjmp never unwinds through a live setjmp(exception_jmpbuf) frame — the sole
 * native state skipped is nested psx_dispatch_impl frames, whose only invariant
 * (g_psx_dispatch_depth + g_psx_call_bail) the scheduler loop resets on landing.
 *
 * INVARIANT (psx_scheduler.h): all guest thread context lives in CPUState / RAM
 * / the TCB reg array — never in a host stack. The yielding thread resumes by
 * re-dispatching its saved EPC, which therefore MUST be a dispatchable block
 * leader (CLASS-B every-leader re-entry guarantees this); psx_is_dispatchable
 * fails loud if it ever is not. */
static int psx_request_thread_switch(CPUState* cpu, uint32_t target_tcb)
{
    uint32_t current_tcb = psx_current_tcb_ptr(cpu);
    debug_server_log_thread_event(3, cpu, current_tcb, target_tcb, 0);
    if (!psx_is_valid_tcb(cpu, current_tcb) || !psx_is_valid_tcb(cpu, target_tcb)) {
        debug_server_log_thread_event(4, cpu, current_tcb, target_tcb, 0);
        return 0; /* invalid TCB(s): caller falls back to the manual-RFE path */
    }
    if (current_tcb == target_tcb) {
        /* Same thread — not a switch. The syscall wrapper returns 0 and falls
         * through to its own jr $ra (CPS); the thread simply continues. No
         * cpu->pc=0 host signal (removed with the fiber bridge). */
        debug_server_log_thread_event(5, cpu, current_tcb, target_tcb, cpu->gpr[31]);
        return 1;
    }
    /* The target's entire context already lives in its TCB; it must be runnable
     * (0x4000). A non-runnable target is not a cooperative yield — let the
     * manual-RFE fallback handle it rather than dispatch a stale EPC. */
    if (psx_tcb_state(cpu, target_tcb) != 0x4000u) {
        debug_server_log_thread_event(7, cpu, current_tcb, target_tcb, 0);
        return 0;
    }
    /* Contain a native-only shadow divergence before it mutates TCB/RAM,
     * scheduler targets, or crosses run_shadow_diff with a longjmp. */
    {
        extern int overlay_loader_shadow_native_thread_switch_bail(void);
        if (overlay_loader_shadow_native_thread_switch_bail()) return -1;
    }
    /* Commit the yielding thread's context so it can be re-dispatched later.
     * resume PC = its return address (resume right after the ChangeThread call).
     * Only a still-running (0x4000) thread keeps a live context; a closed/free
     * (0x1000) thread is being torn down and must not be saved. */
    if (psx_tcb_state(cpu, current_tcb) == 0x4000u) {
        g_wedge_ctx_site = 3u;
        psx_save_context_to_tcb(cpu, current_tcb, cpu->gpr[31]);
        g_wedge_ctx_site = 0u;
    }
    psx_set_current_tcb(cpu, target_tcb);
    g_sched_return_tcb        = current_tcb; /* one-level switch-back safety net */
    g_sched_escape.target_tcb = target_tcb;
    g_sched_escape.resume_pc  = 0;
    g_sched_escape.reason     = PSX_RUN_YIELD_TO_TCB;
    sched_escape_ring_log(cpu, PSX_RUN_YIELD_TO_TCB, current_tcb, target_tcb, 0);
    debug_server_log_thread_event(8, cpu, current_tcb, target_tcb, 0);
    if (parity_trace_is_armed())
        parity_trace_record(PARITY_KIND_YIELD, cpu->pc, cpu->gpr[31],
                            cpu->gpr[29], target_tcb, traps_parity_rw, cpu);
    psx_kctx_escape_probe(cpu, (uint32_t)g_sched_escape.reason);
    longjmp(g_scheduler_jmpbuf, 1); /* unwind to psx_scheduler_run; never returns */
    return 1;                        /* unreachable */
}

/* Save-state restore hook: unwind the entire guest native stack back to
 * psx_scheduler_run and re-dispatch at `resume_pc` (the PC stored in the just-
 * restored CPUState). Reuses the same structured-escape mechanism a same-thread
 * RFE uses (PSX_RUN_RESUME_CURRENT) — abandons every suspended CPS continuation
 * on the old stack (safe: the restored state is complete in CPUState/RAM/devices
 * and every block leader is re-enterable). MUST be called on the scheduler fiber
 * (HLE mode, default) at a block-leader boundary with in_exception == 0. */
/* Set by resume_at; cleared on first post-resume finish_frame (or abort). */
static int g_sched_top_level_resume;

int psx_scheduler_top_level_resume_active(void)
{
    return g_sched_top_level_resume;
}

void psx_scheduler_top_level_resume_clear(void)
{
    g_sched_top_level_resume = 0;
}

void psx_scheduler_resume_at(uint32_t resume_pc)
{
    if (!psx_is_dispatchable(resume_pc)) {
        char b[96];
        snprintf(b, sizeof(b),
                 "savestate restore: non-dispatchable resume PC 0x%08X", (unsigned)resume_pc);
        trap_crash(b);
        return;
    }
    g_sched_escape.target_tcb = 0;
    g_sched_escape.resume_pc  = resume_pc;
    g_sched_escape.reason     = PSX_RUN_RESUME_CURRENT;
    /* longjmp abandons every mid-block CPS frame — sentinel RFE must not
     * treat the new top-level dispatch as a continuable live chain. */
    g_sched_top_level_resume = 1;
    /* Publish before the longjmp lands in dispatch: sticky I_STAT can deliver
     * on the first edge with take_pc=0 otherwise (LEGACY_SENTINEL fork). */
    {
        extern void psx_irq_arm_compiled_resume_pc(uint32_t pc);
        psx_irq_arm_compiled_resume_pc(resume_pc);
    }
    {
        extern CPUState *debug_cpu_ptr;
        if (debug_cpu_ptr)
            psx_kctx_escape_probe(debug_cpu_ptr, (uint32_t)g_sched_escape.reason);
    }
    longjmp(g_scheduler_jmpbuf, 1); /* unwind to psx_scheduler_run; never returns */
}

/* Scheduler mode. HLE = the deterministic TCB scheduler
 * (psx_request_thread_switch, default); LLE = the legacy host-fiber bridge
 * (psx_change_thread_fiber). This is the HLE tier's standing SUBSYSTEM
 * REPLACEMENT (CLAUDE.md §0 amendments 2026-06-29 + 2026-07-02): unlike the
 * opt-in call-HLE in bios_hle.c it defaults ON in BOTH backends, because the
 * LLE path it replaces (host fibers) has a genuine landmine — host-side
 * non-determinism with no hardware analog. Config default via
 * psx_hle_scheduler_set_default ([runtime] hle_scheduler, main.cpp);
 * PSX_HLE_SCHEDULER env wins over config. Latched at first query so the mode
 * can't flip mid-run — a thread suspended under one scheduler cannot be
 * resumed under the other (fibers keep a native stack; the TCB scheduler
 * keeps none). */
static int s_hle_sched_default = 1;

void psx_hle_scheduler_set_default(int on)
{
    s_hle_sched_default = on ? 1 : 0;
}

int psx_hle_scheduler_enabled(void)
{
    static int s_mode = -1;
    if (s_mode < 0) {
        const char* e = getenv("PSX_HLE_SCHEDULER");
        if (e && e[0]) s_mode = (e[0] == '0') ? 0 : 1;
        else           s_mode = s_hle_sched_default;
    }
    return s_mode;
}

static int psx_change_thread(CPUState* cpu, uint32_t target_tcb)
{
    if (psx_hle_scheduler_enabled())
        return psx_request_thread_switch(cpu, target_tcb);
    return psx_change_thread_fiber(cpu, target_tcb);
}

static int g_in_scheduler_run = 0;
static int g_return_to_lobby_req = 0;

void psx_clear_return_to_lobby(void)
{
    g_return_to_lobby_req = 0;
}

int psx_return_to_lobby_requested(void)
{
    return g_return_to_lobby_req;
}

void psx_request_return_to_lobby(void)
{
    /* Defer while a bare-exception window (or real exception handler) is
     * active (audit c6953b46): a lobby escape longjmp would unwind the
     * interpreted kernel SaveContext mid-write. The request is dropped, not
     * latched — callers re-issue on the next poll once the window closes. */
    if (psx_exc_window_active()) return;
    g_return_to_lobby_req = 1;
    if (!g_in_scheduler_run) {
        return;
    }
    g_sched_escape.target_tcb = 0;
    g_sched_escape.resume_pc = 0;
    g_sched_escape.reason = PSX_RUN_RETURN_TO_LOBBY;
    {
        extern CPUState *debug_cpu_ptr;
        if (debug_cpu_ptr)
            psx_kctx_escape_probe(debug_cpu_ptr, (uint32_t)g_sched_escape.reason);
    }
    longjmp(g_scheduler_jmpbuf, 1);
}

void psx_scheduler_run(CPUState* cpu)
{
    extern int g_psx_dispatch_depth;
    g_in_scheduler_run = 1;
    g_sched_escape.reason = PSX_RUN_CONTINUE;
    for (;;) {
        if (setjmp(g_scheduler_jmpbuf) != 0) {
            /* A structured escape unwound the native stack to here. Reset the
             * invariants the skipped psx_dispatch_impl frames would otherwise
             * own. No exception_jmpbuf frame is ever skipped (switch fires only
             * with in_exception==0), so interrupt state needs no fixup here. */
            extern void overlay_loader_shadow_scheduler_escape_fixup(void);
            overlay_loader_shadow_scheduler_escape_fixup();
            g_psx_dispatch_depth = 0;
            g_psx_call_bail      = 0;
            /* A structured escape abandons every native frame below this
             * landing — including any psx_syscall-default bare-exception
             * window whose psx_exc_window_exit will now never run. */
            psx_exc_window_reset();
            psx_bail_discard_state();
            /* Soft-exit / yield longjmps out of vblank inside
             * psx_devices_service_to_now; without this the re-entrancy guard
             * stays set and every later advance skips device service forever. */
            { extern int psx_in_device_service; psx_in_device_service = 0; }
            /* A longjmp-out through a nested call unit (overlay_loader_call_native
             * or dispatch_nonlocal_call) would skip its depth restore; clear the
             * nested-unit gate so IRQ checks are not wedged-off after the escape
             * (backstop for the Ape memcard native<->interp fix). */
            { extern int g_call_unit_depth; g_call_unit_depth = 0; }
            /* flush_resume / savestate longjmp skips generated bb_defer cleanup. */
            {
                extern int g_psx_cyc_bb_defer;
                extern uint32_t g_psx_cyc_batch;
                extern uint32_t *g_psx_cyc_local_acc;
                if (g_psx_cyc_local_acc) *g_psx_cyc_local_acc = 0;
                g_psx_cyc_local_acc = NULL;
                g_psx_cyc_bb_defer = 0;
                g_psx_cyc_batch = 0;
            }
            /* A dirty-RAM pump boundary (dirty_ram_pump_boundary) arms
             * g_dirty_safe_resume_pc/g_cosim_dirty_pump_site around its
             * psx_check_interrupts call and restores them after. Any escape
             * to the scheduler unwinds past that restore, leaving the resume
             * PC latched stale — every later compiled check then prefers it
             * over the real check-site PC, so a deferred thread switch can
             * save live GPRs under a foreign resume PC (the 0xBFC06684/
             * wild-jalr wedge). The pump frame is gone; its boundary state
             * must not survive the escape. */
            { extern uint32_t g_dirty_safe_resume_pc;
              g_dirty_safe_resume_pc = 0; }
            { extern int g_cosim_dirty_pump_site;
              g_cosim_dirty_pump_site = 0; }
            /* Same leak class one level up: psx_check_interrupts_at saves
             * s_compiled_interrupt_resume_pc, overwrites it with the inner
             * check site's resume_pc, and restores prev only on normal
             * return. An escape to here skips that restore, leaving the
             * INNER site's PC latched — every later check prefers it over
             * the real check-site PC until the next arm (traps.c resume
             * dispatch), so take_pc/defer-honor can pair live GPRs with a
             * foreign resume PC (same wedge family as the dirty latch). */
            psx_irq_clear_resume_latches();
            /* Same unwind class for the deferred-switch triple: an escape
             * while s_defer_switch_pending leaves from/to TCB naming
             * abandoned contexts; the next honor would pair live GPRs with
             * a stale target. */
            psx_irq_clear_defer_switch();
            /* Same unwind class for the clean-bridge guest-frame stack: every
             * live br2_guest_frame was abandoned by this longjmp without
             * _free/_abandon, so g_frm_depth records and the guest_sp mirror
             * are stale. Drop them and re-mirror the live $sp (the resumed
             * thread's gpr[29] is committed by the restore below / already
             * live on RESUME_CURRENT). */
            br2_guest_frame_reset(cpu);
            /* Kernel ctx-window escape probe (coordinator hypothesis): the
             * guest kernel SaveContext (~phys 0x27BC, guest 0x800027xx) writes
             * the TCB image in two phases — gpr[] stores first, epc/hi/lo/sr/
             * cause second. A host escape landing while the guest PC sits in
             * the interpreted kernel window [0x80002700,0x800029CC) abandons
             * the routine mid-write → TCB keeps NEW gpr[] + STALE epc — the
             * exact {epc=0x8019A648 steady-vsync, ra=0xBFC06694} mix behind
             * the f3117 ADEL. The window covers SaveContext AND the
             * RestoreContext band [0x296C,0x29CC); returnFromException
             * @0x29CC is excluded: its escape is the normal handler exit.
             * site=reason; escape-site records (interrupts.c
             * psx_kctx_escape_probe) use 0xFF/0xFE/0xFD tags instead. */
            {
                uint32_t esc_pc = cpu->pc & 0x1FFFFFFFu;
                uint32_t esc_epc = cpu->cop0[14] & 0x1FFFFFFFu;
                if ((esc_pc >= 0x00002700u && esc_pc < 0x000029CCu) ||
                    (esc_epc >= 0x00002700u && esc_epc < 0x000029CCu)) {
                    extern uint64_t g_kctx_escape_count;
                    extern uint32_t g_kctx_escape_ring[][8];
                    g_kctx_escape_count++;
                    uint32_t i = (uint32_t)(g_kctx_escape_count & 15u);
                    g_kctx_escape_ring[i][0] = (uint32_t)g_kctx_escape_count;
                    g_kctx_escape_ring[i][1] = cpu->pc;
                    g_kctx_escape_ring[i][2] = cpu->cop0[14];
                    g_kctx_escape_ring[i][3] = cpu->gpr[31];
                    g_kctx_escape_ring[i][4] = cpu->gpr[16];
                    g_kctx_escape_ring[i][5] = (uint32_t)g_sched_escape.reason;
                    g_kctx_escape_ring[i][6] = cpu->gpr[29];
                    g_kctx_escape_ring[i][7] = psx_current_tcb_ptr(cpu);
                }
            }
        }

        switch (g_sched_escape.reason) {
            case PSX_RUN_FATAL:
                g_in_scheduler_run = 0;
                trap_crash("scheduler: structured FATAL escape");
                return;
            case PSX_RUN_GUEST_EXIT:
                g_in_scheduler_run = 0;
                return; /* abnormal top-level exit — main.cpp dumps diagnostics */
            case PSX_RUN_RETURN_TO_LOBBY:
                g_in_scheduler_run = 0;
                return; /* netplay soft-exit — main.cpp reopens lobby UI */
            default:
                break;  /* CONTINUE / YIELD_TO_TCB / RESUME_CURRENT */
        }

        uint32_t run_pc;
        uint32_t run_tcb = 0;
        int from_top_resume = 0;
        if (g_sched_escape.reason == PSX_RUN_RESUME_CURRENT &&
            g_sched_escape.resume_pc != 0u) {
            /* Same-thread RFE: GPRs already committed by the RFE; just re-dispatch. */
            g_ctx_restore_tag = 6u;
            run_pc = g_sched_escape.resume_pc;
            from_top_resume = 1;
            run_tcb = psx_current_tcb_ptr(cpu);
        } else {
            uint32_t cur = psx_current_tcb_ptr(cpu);
            run_tcb = cur;
            if (psx_is_valid_tcb(cpu, cur)) {
                g_wedge_ctx_site = 6u;
                run_pc = psx_restore_context_from_tcb(cpu, cur);
                g_wedge_ctx_site = 0u;
                if (!psx_is_dispatchable(run_pc)) {
                    char b[112];
                    snprintf(b, sizeof(b),
                        "scheduler: TCB 0x%08X has non-dispatchable resume PC 0x%08X",
                        (unsigned)cur, (unsigned)run_pc);
                    trap_crash(b);
                    return;
                }
            } else {
                run_pc = cpu->pc; /* boot / pre-TCB: run the raw PC */
            }
        }

        /* f3117 scheduler-commit latch (badctx_ring was EMPTY on the
         * manual-RFE path — the whole-ctx poison must enter here): a valid
         * pool TCB can still hold a poisoned epc slot, and psx_is_dispatchable
         * only rejects 0/sentinel, so a table-interior resume_pc (0x801FFxxx
         * CD record window) dispatches straight into interpreted data-code.
         * Log before dispatch — do NOT block: the wedge must still reproduce
         * so the post-mortem rings stay comparable. */
        if (run_pc >= 0x801FE000u && run_pc < 0x80200000u) {
            extern uint64_t g_badctx_seq; extern uint32_t g_badctx_ring[][8];
            uint32_t bi = (uint32_t)(g_badctx_seq & 15u);
            g_badctx_ring[bi][0] = (uint32_t)g_badctx_seq;
            g_badctx_ring[bi][1] = cpu->gpr[5];          /* target_tcb arg */
            g_badctx_ring[bi][2] = cpu->read_word(0x108u); /* *(0x108) PCB ptr */
            g_badctx_ring[bi][3] = run_tcb;              /* ctx_base consumed */
            g_badctx_ring[bi][4] = run_tcb ? run_tcb + 8u : 0u;
            g_badctx_ring[bi][5] = run_pc;               /* committed epc */
            g_badctx_ring[bi][6] = cpu->pc;              /* pre-dispatch pc */
            g_badctx_ring[bi][7] = cpu->gpr[31];         /* ra */
            g_badctx_seq++;
        }

        if (psx_wildtgt_is_data(run_pc))
            psx_wildtgt_note(cpu, run_pc, cpu->pc);
        cpu->pc = run_pc;
        g_sched_escape.reason = PSX_RUN_CONTINUE;
        /* Re-arm on the dispatch that consumes RESUME_CURRENT (covers
         * recover_null_pc continues that skip resume_at). */
        if (from_top_resume) {
            extern void psx_irq_arm_compiled_resume_pc(uint32_t pc);
            psx_irq_arm_compiled_resume_pc(run_pc);
        }
        psx_dispatch(cpu, run_pc);

        /* psx_dispatch returned with NO structured escape => the outermost
         * dispatch saw cpu->pc==0. If a thread yielded to us and then ran to
         * completion, hand control back to its yielder (one-level safety net)
         * instead of tearing down the whole run. Otherwise it's the legacy
         * top-level abnormal exit — unless an RB top-level resume can recover
         * at $ra / sticky BB (returning-leaf snap after flush_resume). */
        if (psx_is_valid_tcb(cpu, g_sched_return_tcb) &&
            g_sched_return_tcb != psx_current_tcb_ptr(cpu)) {
            uint32_t yielder = g_sched_return_tcb;
            g_sched_return_tcb = 0;
            psx_set_current_tcb(cpu, yielder);
            g_sched_escape.reason = PSX_RUN_YIELD_TO_TCB;
            sched_escape_ring_log(cpu, PSX_RUN_YIELD_TO_TCB,
                                  psx_current_tcb_ptr(cpu), yielder, 0);
            continue;
        }
        {
            extern int psx_netplay_rb_recover_null_pc(CPUState *c, uint32_t *out_pc);
            uint32_t recover_pc = 0;
            if (psx_netplay_rb_recover_null_pc(cpu, &recover_pc) && recover_pc) {
                g_sched_escape.target_tcb = 0;
                g_sched_escape.resume_pc = recover_pc;
                g_sched_escape.reason = PSX_RUN_RESUME_CURRENT;
                continue;
            }
        }
        g_sched_escape.reason = PSX_RUN_GUEST_EXIT;
        g_in_scheduler_run = 0;
        return;
    }
}

/* BIOS syscall dispatch (EnterCriticalSection/Exit/ReturnFromException
 * and unknown numbers via the installed exception handler). */
/* Syscall-default reachability telemetry (audit c6953b46): the a0-not-in-{1,2,3}
 * path dispatches the guest exception handler with in_exception untouched —
 * architecturally a real exception but modeled as a bare dispatch. BR2 should
 * never hit it (OpenBIOS only emits a0 in {0..3}, PsyQ only 1/2); the counter
 * proves reachability empirically before any semantic fix. */
uint64_t g_psx_syscall_default_count = 0;
uint32_t g_psx_syscall_default_last_pc = 0;
uint32_t g_psx_syscall_default_last_a0 = 0;
uint32_t g_psx_syscall_default_last_in_exc = 0;

int psx_syscall(CPUState* cpu, uint32_t code) {
    /*
     * PS1 BIOS SYSCALL convention:
     *   $a0 = 1: EnterCriticalSection — disable interrupts, return old SR
     *   $a0 = 2: ExitCriticalSection  — enable interrupts, preserve GPRs
     *   $a0 = 3: ReturnFromException  — restore full TCB state + RFE
     *
     * Syscalls 1 and 2 are always handled directly — they only touch IEc
     * in SR and don't need the full exception mechanism.
     *
     * Syscall 3 and unknown numbers route through the real BIOS exception
     * handler once it's installed, because ReturnFromException must restore
     * the full register state from the current thread's TCB (including the
     * saved SR which carries IM[2]).
     */
    uint32_t func = cpu->gpr[4]; /* $a0 = syscall function number */
    uint32_t sr = cpu->cop0[12];

    switch (func) {
        case 1: /* EnterCriticalSection: disable interrupts.
         * HW/OpenBIOS syscallVerifier clears BOTH IEc and IM[2] (SR mask
         * 0x404 in exception-SR terms = IEc+IM2 here) and returns 1 iff
         * both were set — callers nest DI/EI on that value. */
            cpu->cop0[12] = sr & ~0x401u; /* clear IEc (bit 0) + IM[2] (bit 10) */
            cpu->gpr[2] = (sr & 0x401u) == 0x401u; /* return old IEc && IM2 */
            g_pc0_reason = PSX_PC0_CRIT_SECTION;
            cpu->pc = 0;
            /* Directly handled "void" syscall. Return 0: under CPS the caller
             * (`if (psx_syscall(...)) return;`) falls through to the inline
             * post-syscall code (the guest's own jr $ra), which returns to the
             * caller via the flat trampoline — matching real-HW resume at
             * EPC+4. Legacy callers ignore this and rely on cpu->pc==0. */
            return 0;

        case 2: /* ExitCriticalSection: enable interrupts */
            cpu->cop0[12] = sr | 0x0401u; /* set IEc (bit 0) + IM[2] (bit 10) */
            /* SYS(02h) has no return value: it preserves the caller's v0.
             * SDK wrappers can return an earlier BIOS result through this
             * call, so assigning zero here changes their guest contract. */
            g_pc0_reason = PSX_PC0_CRIT_SECTION;
            cpu->pc = 0;
            return 0;

        case 3: { /* ChangeThread / ReturnFromException */
            uint32_t target_tcb = cpu->gpr[5];
            /* Tomba2 loader-thread diagnosis (Patch 1, trace-only): record every
             * syscall-3 (ChangeThread/RFE) at its decision point. kind 20 = entered
             * with in_exception==0 (eligible for psx_change_thread); kind 24 = entered
             * with in_exception==1 (will be forced down the manual-RFE path, NOT a
             * thread switch). target_tcb is the requested switch target; its state
             * word is auto-captured as target_state. This tells us whether the loader
             * ChangeThread is ever requested (Case A) and, if so, whether in_exception
             * diverts it (Case B). */
            debug_server_log_thread_event(psx_get_in_exception() ? 24u : 20u, cpu,
                                          psx_current_tcb_ptr(cpu), target_tcb, cpu->pc);
            int switch_result = 0;
            if (!psx_get_in_exception())
                switch_result = psx_change_thread(cpu, target_tcb);
            if (switch_result < 0) {
                /* Native shadow validation requested an impossible thread
                 * switch. Its bail flag unwinds the speculative call; return
                 * true so CPS syscall wrappers stop this block immediately. */
                return 1;
            }
            if (switch_result > 0) {
                /* Thread switched (and this thread has since been resumed): the
                 * fiber scheduler leaves cpu->pc == 0. Under CPS that must NOT
                 * be a transfer — return 0 so the syscall wrapper falls through
                 * to its own jr $ra and this thread resumes at its caller via
                 * the flat trampoline. Legacy ignores the return value (it uses
                 * cpu->pc == 0 + the nested-dispatch C-return to resume). */
                return 0;
            }

            uint32_t tcb_ptr_addr = cpu->read_word(0x00000108u);
            if (tcb_ptr_addr != 0) {
                uint32_t save_area = cpu->read_word(tcb_ptr_addr);
                if (save_area != 0) {
                    uint32_t ctx_base = save_area;      /* *( *(0x108) )  */
                    save_area += 8; /* handler adds 8 before saving */
                    uint32_t saved_epc = cpu->read_word(save_area + 128);
                    uint32_t saved_sr  = cpu->read_word(save_area + 140);
                    /* bad-epc latch: a CD read-session data address committed as
                     * the thread resume-PC (proof/crash_801bcba0_dispatch_rootcause.md).
                     * Record the full *(0x108)->ctx->+0x88 chain + writer-side
                     * state at the exact commit so the freeze dump names the
                     * guilty context block. */
                    /* f3117 whole-ctx corruption tripwire (:20708 op6 saw
                     * interpreted exec ON THE STACK pc=0x801FF404 with the
                     * full gpr[] stack-sourced — ctx_base pointed into the
                     * kernel stack, not a pool TCB). The restore below trusts
                     * ctx_base blindly; widen the badctx latch to fire on ANY
                     * of: the legacy CD data-block epc, a ctx_base outside the
                     * TCB pool (once the pool is initialized), or an epc inside
                     * the kernel stack window — the three poison shapes. */
                    {
                        int ctx_base_bad = (cpu->read_word(0x110u) != 0u &&
                                            cpu->read_word(0x114u) != 0u &&
                                            !psx_is_valid_tcb(cpu, ctx_base));
                        int epc_stack    = (saved_epc >= 0x801FE000u &&
                                            saved_epc <  0x80200000u);
                        if ((saved_epc >= 0x801BC000u && saved_epc < 0x801CD000u) ||
                            ctx_base_bad || epc_stack) {
                        extern uint64_t g_badctx_seq; extern uint32_t g_badctx_ring[][8];
                        uint32_t i = (uint32_t)(g_badctx_seq & 15u);
                        g_badctx_ring[i][0] = (uint32_t)g_badctx_seq;
                        g_badctx_ring[i][1] = cpu->gpr[5];      /* target_tcb */
                        g_badctx_ring[i][2] = tcb_ptr_addr;     /* *(0x108) */
                        g_badctx_ring[i][3] = ctx_base;         /* save_area raw */
                        g_badctx_ring[i][4] = save_area;        /* +8 */
                        g_badctx_ring[i][5] = saved_epc;        /* +0x88 read */
                        g_badctx_ring[i][6] = cpu->pc;          /* syscall site */
                        g_badctx_ring[i][7] = cpu->gpr[31];     /* ra */
                        g_badctx_seq++;
                        }
                    }
                    /* Restore ALL GPRs from TCB save area.
                     * Layout: offset 0 = $zero (skip), 4 = $at, ... 124 = $ra,
                     *         128 = EPC, 132 = HI, 136 = LO, 140 = SR.
                     * k0 ($26) is never saved by the guest handler (it is the
                     * temp kernel pointer); guest RFE restores k0 = EPC.
                     * Mirrors psx_restore_context_from_tcb. */
                    for (int i = 1; i < 32; i++) {
                        if (i == 26) continue;
                        cpu->gpr[i] = cpu->read_word(save_area + i * 4);
                    }
                    cpu->gpr[26] = saved_epc;
                    cpu->hi = cpu->read_word(save_area + 132);
                    cpu->lo = cpu->read_word(save_area + 136);
                    /* Hash-gated ctx-gen bump (audit d1c62bd4): this manual
                     * TCB restore rewrote every GPR — guest-side register
                     * materialization the host helpers never bump for.
                     * Compare the restored image against the IRQ exception
                     * -entry snapshot (interrupts.c s_entry_gpr_hash):
                     * identical ⇒ saved_gpr still valid; different ⇒ the
                     * round-trip veto must keep the guest-installed regs. */
                    {
                        extern uint32_t psx_gpr_image_hash(const CPUState *cpu);
                        extern uint32_t psx_irq_entry_gpr_hash(void);
                        if (psx_gpr_image_hash(cpu) != psx_irq_entry_gpr_hash())
                            g_tcb_ctx_gen++;
                    }
                    /* Wedge ring: gpr[10] is now the TCB-restored t2 that a
                     * resumed SwitchThread would jalr through; cpu->pc is
                     * still the syscall site (saved_epc not yet committed). */
                    g_wedge_ctx_site = 7u;
                    wedge_ctx_ring_log(cpu, 3u, ctx_base, saved_epc);
                    g_wedge_ctx_site = 0u;
                    /* RFE pop on saved SR (clears bits [5:0], shifts [5:2]→[3:0]). */
                    cpu->cop0[12] = (saved_sr & 0xFFFFFFF0u) | ((saved_sr >> 2) & 0x0Fu);
                    g_ctx_restore_tag = 4u;
                    if (psx_wildtgt_is_data(saved_epc)) psx_wildtgt_note(cpu, saved_epc, cpu->pc);
                    cpu->pc = saved_epc;
                    if (psx_get_in_exception()) {
                        /* Fix B: saved_epc is the REAL guest EPC restored from the TCB
                         * (never the sentinel). Mark the escape reason so the landing in
                         * psx_check_interrupts does NOT clobber the resumed thread's
                         * TCB-restored GPRs with the entering thread's saved_gpr. */
                        extern int g_exc_escape_reason; extern int g_rfe_escape_pending;
                        g_exc_escape_reason  = PSX_EXC_ESCAPE_SYSCALL_RETURN;
                        g_rfe_escape_pending = 0;
                        psx_exception_longjmp(); /* unwind handler */
                    }
                    return 1;
                }
            }
            /* Fallback: simple RFE on current SR. */
            cpu->cop0[12] = (sr & ~0x0Fu) | ((sr >> 2) & 0x0Fu);
            if (psx_wildtgt_is_data(cpu->cop0[14])) psx_wildtgt_note(cpu, cpu->cop0[14], cpu->pc);
            cpu->pc = cpu->cop0[14];
            return 1;
        }

        default:
            break;
    }

    /* Unknown syscalls: route through the real BIOS exception handler. */
    g_psx_syscall_default_count++;
    g_psx_syscall_default_last_pc = cpu->pc;
    g_psx_syscall_default_last_a0 = func;
    g_psx_syscall_default_last_in_exc = (uint32_t)psx_get_in_exception();
    uint32_t handler_word = cpu->read_word(0x80000080u);
    if (handler_word != 0) {
        /* Route through the real BIOS exception handler. */
        cpu->cop0[14] = cpu->pc;  /* EPC */
        cpu->cop0[13] = (cpu->cop0[13] & ~0x7Cu) | (0x08u << 2); /* Cause: Syscall */
        cpu->cop0[12] = (sr & ~0x3Fu) | ((sr & 0x0Fu) << 2); /* SR push */
        uint32_t vector = (sr & 0x00400000u) ? 0xBFC00180u : 0x80000080u;
        /* Bare-exception window (audit c6953b46, Option B+): this path pushes
         * SR but deliberately leaves in_exception==0 (the rfe escape
         * machinery must keep seeing 0), so without the window every
         * !in_exception host-escape surface would stay live while the
         * interpreted kernel SaveContext runs. enter/exit only mark the span
         * for the host polls/switches/lobby-request gates.
         *
         * NOTE: psx_dispatch does NOT return at the handler's RFE — it
         * continues into the resumed guest code until the pc==0 boundary, so
         * the window over-runs into that tail. Accepted: bounded and harmless
         * (escapes merely defer a few extra instructions).
         *
         * Residual edge: a cooperative thread-switch longjmp fired from
         * inside the window abandons this frame before psx_exc_window_exit,
         * leaving the depth elevated. The scheduler escape landing
         * (psx_scheduler_run setjmp below) calls psx_exc_window_reset() for
         * exactly this reason — the abandoned frame's exit will never run.
         * The legacy fiber bridge instead suspends the whole C stack, so the
         * exit DOES run when that fiber resumes (depth stays balanced). */
        psx_exc_window_enter();
        psx_dispatch(cpu, vector);
        psx_exc_window_exit();
        return 1;
    }

    /* Early boot fallback for syscall 3. */
    if (func == 3) {
        cpu->cop0[12] = (sr & ~0x0Fu) | ((sr >> 2) & 0x0Fu);
        if (psx_wildtgt_is_data(cpu->cop0[14])) psx_wildtgt_note(cpu, cpu->cop0[14], cpu->pc);
        cpu->pc = cpu->cop0[14];
        return 1;
    }

    /* Unknown syscall number and no handler — fatal. */
    {
        char buf[128];
        snprintf(buf, sizeof(buf), "SYSCALL %u with no handler @ PC=0x%08X",
                 func, cpu->pc);
        trap_crash(buf);
        fprintf(stderr, "%s\n", buf); fflush(stderr);
        exit(1);
    }
    return 1;
}

/* BREAK exception: fatal crash report + halt. */
void psx_break(CPUState* cpu, uint32_t code, uint32_t pc) {
    char buf[128];
    snprintf(buf, sizeof(buf), "BREAK @ PC=0x%08X, code=0x%05X", pc, code);
    trap_crash(buf);
    fprintf(stderr, "%s\n", buf); fflush(stderr);
    exit(1);
}

/* Arithmetic-overflow exception: fatal crash report + halt. */
void psx_arith_overflow(CPUState* cpu) {
    char buf[128];
    snprintf(buf, sizeof(buf), "OVERFLOW @ PC=0x%08X", cpu->pc);
    trap_crash(buf);
    fprintf(stderr, "%s\n", buf); fflush(stderr);
    exit(1);
}

/* Surviving ADEL fault: log diagnostics (first 3 hits) and skip on. */
void psx_unaligned_access(CPUState* cpu, uint32_t addr, uint32_t pc) {
    /* Survivable fault: log diagnostics and let the generated code's
     * `return;` skip the rest of the current function. */
    static int count = 0;
    if (count < 3) {
        char buf[1024];
        int n = snprintf(buf, sizeof(buf),
            "ADEL: addr=0x%08X PC=0x%08X ra=0x%08X v0=0x%08X a0=0x%08X t9=0x%08X (hit #%d)\n"
            "  Callback table at 0x800DFEE0:",
            addr, pc, cpu->gpr[31], cpu->gpr[2], cpu->gpr[4], cpu->gpr[25], count + 1);
        for (int i = 0; i < 11; i++) {
            uint32_t cb = cpu->read_word(0x800DFEE0u + (uint32_t)(i * 4));
            n += snprintf(buf + n, sizeof(buf) - (size_t)n, " [%d]=0x%08X", i, cb);
        }
        n += snprintf(buf + n, sizeof(buf) - (size_t)n,
            "\n  Mask=0x%08X s0=0x%08X s1=0x%08X s2=0x%08X",
            cpu->read_word(0x800DFF0Cu),
            cpu->gpr[16], cpu->gpr[17], cpu->gpr[18]);
        trap_crash(buf);
        count++;
    }
}

/* Dispatch miss handler: absorb null targets, detect ReturnFromException. */
void psx_unknown_dispatch(CPUState* cpu, uint32_t addr, uint32_t phys) {
    /* NULL dispatch: address 0 is never a valid function target.
     * Silently absorb — this can happen when a corrupt function pointer
     * or uninitialized callback slot is dispatched. */
    if (addr == 0) {
        g_pc0_reason = PSX_PC0_DISPATCH_MISS; /* guest jumped/returned to a null (0) target */
        cpu->pc = 0;
        return;
    }

    /* Detect ReturnFromException: when the recompiled B0:0x17 function
     * (or handler epilogue) has already restored all registers from the
     * TCB and done RFE, it sets cpu->pc = saved_epc = our sentinel
     * 0x80000048.  The dispatch loop tail-calls here.  If we're inside
     * the exception handler, longjmp back to psx_check_interrupts to
     * properly unwind the handler call tree. */
    if (addr == 0x80000048u) g_sent_reach_total++;
    if (addr == 0x80000048u && psx_get_in_exception()) {
        g_sent_sync_longjmp++;
        cpu->pc = 0;
        psx_exception_longjmp(); /* does not return */
    }
    /* Async ReturnFromException (Tomba 2 frame-1997 fix): a game-installed handler
     * called ReturnFromException OUTSIDE our synchronous exception window (in_exception
     * already 0). The recompiled BIOS RFE restored the interrupted GPRs from the TCB and
     * set pc = saved EPC = sentinel; with in_exception==0 the longjmp above does not fire.
     * Previously this fell through to pc=0 -> abnormal "execution completed" exit. The
     * interrupted code was dirty-interpreted, so a real guest resume PC was latched at
     * exception entry (g_async_rfe_resume_pc) — resume there instead of exiting. */
    if (addr == 0x80000048u) {
        extern uint32_t g_async_rfe_resume_pc;
        extern uint64_t g_async_rfe_fire_count;
        extern uint64_t g_sentinel_reach_traps;
        extern uint32_t g_sentinel_reach_async;
        extern uint32_t g_exception_real_epc;
        extern int g_exc_escape_reason, g_rfe_escape_pending;
        extern void* g_exception_owner_fiber;
        extern void* psx_fiber_current(void);
        g_sentinel_reach_traps++;
        g_sentinel_reach_async = g_async_rfe_resume_pc;
        if (g_async_rfe_resume_pc != 0u) {
            g_sent_async_resume++;
            g_async_rfe_fire_count++;
            if (psx_wildtgt_is_data(g_async_rfe_resume_pc)) psx_wildtgt_note(cpu, g_async_rfe_resume_pc, cpu->pc);
            cpu->pc = g_async_rfe_resume_pc;
            return;
        }
        /* Fallthrough: in_exception==0 && async_rfe==0 -> this reach produces pc=0.
         * Latch the full resume context of the FIRST occurrence to name the fault. */
        g_sent_fallthrough++;
        if (!g_sent_ft_latched) {
            g_sent_ft_latched     = 1;
            g_sent_ft_in_exc      = (uint32_t)psx_get_in_exception();
            g_sent_ft_real_epc    = g_exception_real_epc;
            g_sent_ft_escreason   = (uint32_t)g_exc_escape_reason;
            g_sent_ft_rfe_pending = (uint32_t)g_rfe_escape_pending;
            g_sent_ft_k0          = cpu->gpr[26];
            g_sent_ft_epc         = cpu->cop0[14];
            g_sent_ft_ra          = cpu->gpr[31];
            g_sent_ft_sp          = cpu->gpr[29];
            g_sent_ft_asyncrfe    = g_async_rfe_resume_pc;
            g_sent_ft_owner_lo    = (uint32_t)(uintptr_t)g_exception_owner_fiber;
            g_sent_ft_cur_lo      = (uint32_t)(uintptr_t)psx_fiber_current();
        }
    }

    /* Exception handler chain-walk continuation: 0xBFC10910 (phys 0x00000E10)
     * is the return address set by jalr $s1 in the exception handler chain
     * walker.  In the merged exception handler function, the continuation
     * code at BFC10910 follows the psx_dispatch call as a C fall-through.
     * When the chain handler returns via jr $ra (compiled as C `return;`),
     * the fall-through handles the continuation.  But if external code
     * dispatches to BFC10910 directly (e.g., the trampoline resolver or
     * the psx_dispatch tail-call loop picking up $ra), it's a no-op — the
     * continuation was already handled by the merged function. */
    if (phys == 0x00000E10u) {
        cpu->pc = 0;
        return;
    }

    /* Reject non-word-aligned targets — corrupt function pointer. Hard fail. */
    if (addr & 3) {
        char buf[16384];
        int pos = snprintf(buf, sizeof(buf),
            "DISPATCH FATAL: misaligned target 0x%08X\n"
            "  aligned form: 0x%08X\n"
            "  physical:     0x%08X\n"
            "  cpu->pc:      0x%08X\n"
            "  $ra:          0x%08X\n"
            "  $t9:          0x%08X\n"
            "  $v0:          0x%08X\n"
            "  $a0:          0x%08X\n"
            "  $a1:          0x%08X\n"
            "  $a2:          0x%08X\n"
            "  $a3:          0x%08X\n"
            "  COP0_EPC:     0x%08X\n"
            "  COP0_SR:      0x%08X\n"
            "  COP0_Cause:   0x%08X\n",
            addr, addr & ~3u, phys,
            cpu->pc, cpu->gpr[31], cpu->gpr[25],
            cpu->gpr[2], cpu->gpr[4], cpu->gpr[5],
            cpu->gpr[6], cpu->gpr[7],
            cpu->cop0[14], cpu->cop0[12], cpu->cop0[13]);
        /* Include the dispatch chain that led to the corrupt target. */
        {
            extern uint32_t crash_trace_dispatch_ring_get(int idx);
            extern uint64_t crash_trace_dispatch_seq_get(void);
            uint64_t total = crash_trace_dispatch_seq_get();
            int count = total < 32 ? (int)total : 32;
            pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                            "\n  dispatch_tail (last %d of %llu):\n", count,
                            (unsigned long long)total);
            uint64_t start = total - (uint64_t)count;
            for (int i = 0; i < count && pos < (int)sizeof(buf) - 48; i++) {
                uint32_t dispatch = crash_trace_dispatch_ring_get(
                    (int)((start + (uint64_t)i) & 0xFFFFu));
                pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                                "    [%3d] 0x%08X\n", i, dispatch);
            }
        }

        /* Locate stored copies of both the bad pointer and its aligned form.
         * This is diagnostic-only and runs immediately before the fatal trap. */
        {
            extern uint8_t *memory_get_ram_ptr(void);
            uint8_t *ram = memory_get_ram_ptr();
            uint32_t needles[2] = { addr, addr & ~3u };
            int needle_count = needles[0] == needles[1] ? 1 : 2;
            for (int n = 0; n < needle_count; n++) {
                int hits = 0;
                pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                                "\n  RAM scan for 0x%08X:\n", needles[n]);
                for (uint32_t off = 0; off + 4 <= 2u * 1024u * 1024u; off += 4) {
                    uint32_t word;
                    memcpy(&word, ram + off, sizeof(word));
                    if (word != needles[n]) continue;
                    pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                                    "    RAM[0x%08X] = 0x%08X\n",
                                    0x80000000u + off, word);
                    if (++hits == 16 || pos >= (int)sizeof(buf) - 64) break;
                }
                if (!hits)
                    pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos,
                                    "    (not found in 2MB PSX RAM)\n");
            }
        }

        /* stderr is emitted before trap_crash enters halt-and-serve. */
        fprintf(stderr, "%s", buf);
        fflush(stderr);
        trap_crash(buf);
        exit(1);
    }

    /*
     * The BIOS writes small jump trampolines into RAM at runtime
     * (e.g., at 0xA0, 0xB0, 0xC0 for the A0/B0/C0 vectors).
     * Pattern: lui rN, hi / addiu rN, rN, lo / jr rN / nop
     * Since we can't execute RAM instructions, resolve the pattern
     * and re-dispatch to the computed target.
     */
    {
        uint32_t w0 = cpu->read_word(addr);
        uint32_t w1 = cpu->read_word(addr + 4);
        uint32_t w2 = cpu->read_word(addr + 8);
        uint32_t op0 = (w0 >> 26) & 0x3F;
        uint32_t op1 = (w1 >> 26) & 0x3F;

        /* Trampoline resolution: set cpu->pc so the dispatch loop re-dispatches.
         * This avoids growing the native stack for RAM trampoline chains. */

        /* Pattern 1: J target */
        if (op0 == 2) {
            uint32_t target = (addr & 0xF0000000u) | ((w0 & 0x03FFFFFFu) << 2);
            if (psx_wildtgt_is_data(target)) psx_wildtgt_note(cpu, target, addr);
            cpu->pc = target;
            return;
        }

        /* Pattern 2: JR rs (single instruction) */
        if (op0 == 0 && (w0 & 0x3F) == 0x08) {
            uint32_t rs = (w0 >> 21) & 0x1F;
            if (psx_wildtgt_is_data(cpu->gpr[rs])) psx_wildtgt_note(cpu, cpu->gpr[rs], addr);
            cpu->pc = cpu->gpr[rs];
            return;
        }

        /* Pattern 3: addiu rN, $zero, imm / jr rN (small address trampoline) */
        if (op0 == 0x09) { /* ADDIU */
            uint32_t rs0 = (w0 >> 21) & 0x1F;
            uint32_t rt0 = (w0 >> 16) & 0x1F;
            if (rs0 == 0) { /* addiu rN, $zero, imm = li rN, imm */
                int16_t imm = (int16_t)(w0 & 0xFFFF);
                uint32_t target = (uint32_t)(int32_t)imm;
                /* w1 should be jr rN */
                if ((w1 & 0xFC1FFFFF) == 0x00000008) { /* jr rs */
                    uint32_t jr_rs = (w1 >> 21) & 0x1F;
                    if (jr_rs == rt0) {
                        /* w2 is delay slot — execute it as load of $t1 */
                        uint32_t ds_op = (w2 >> 26) & 0x3F;
                        if (ds_op == 0x09) { /* ADDIU in delay slot */
                            uint32_t ds_rs = (w2 >> 21) & 0x1F;
                            uint32_t ds_rt = (w2 >> 16) & 0x1F;
                            int16_t ds_imm = (int16_t)(w2 & 0xFFFF);
                            if (ds_rs == 0) {
                                cpu->gpr[ds_rt] = (uint32_t)(int32_t)ds_imm;
                            }
                        }
                        if (psx_wildtgt_is_data(target)) psx_wildtgt_note(cpu, target, addr);
                        cpu->pc = target;
                        return;
                    }
                }
            }
        }

        /* Pattern 4: lui rN, hi / addiu|ori rN, rN, lo / jr rN / nop
         * All three instructions must be present. Without the jr check,
         * any function prologue that loads a constant via lui+ori would
         * be misidentified as a trampoline (see 0xBFC3DF90 incident). */
        if (op0 == 0x0F) { /* LUI */
            uint32_t rt0 = (w0 >> 16) & 0x1F;
            uint32_t hi_val = (w0 & 0xFFFF) << 16;
            uint32_t computed = 0;
            int have_target = 0;

            if (op1 == 0x09) { /* ADDIU */
                uint32_t rs1 = (w1 >> 21) & 0x1F;
                uint32_t rt1 = (w1 >> 16) & 0x1F;
                if (rs1 == rt0 && rt1 == rt0) {
                    int16_t lo_val = (int16_t)(w1 & 0xFFFF);
                    computed = hi_val + (uint32_t)(int32_t)lo_val;
                    have_target = 1;
                }
            }
            if (!have_target && op1 == 0x0D) { /* ORI */
                uint32_t rs1 = (w1 >> 21) & 0x1F;
                uint32_t rt1 = (w1 >> 16) & 0x1F;
                if (rs1 == rt0 && rt1 == rt0) {
                    computed = hi_val | (w1 & 0xFFFF);
                    have_target = 1;
                }
            }
            /* Only resolve if w2 is jr rN targeting the same register. */
            if (have_target && (w2 & 0xFC1FFFFF) == 0x00000008) {
                uint32_t jr_rs = (w2 >> 21) & 0x1F;
                if (jr_rs == rt0) {
                    if (psx_wildtgt_is_data(computed)) psx_wildtgt_note(cpu, computed, addr);
                    cpu->pc = computed;
                    return;
                }
            }

            /* Pattern 5: BIOS vector dispatch table.
             * lui  rN, hi             w0
             * addiu rN, rN, lo        w1  (base = hi|lo)
             * sll  rM, rM, 2          w2  (index <<= 2)
             * addu rN, rN, rM         w3  (ptr = base + index*4)
             * lw   rN, 0(rN)          w4  (func = *ptr)
             * jr   rN                 w5
             * This is the A0/B0/C0 dispatch pattern the BIOS writes at
             * 0x500+.  rM holds the function number (set by the A0/B0/C0
             * trampoline delay slot before we get here). */
            if (have_target) {
                uint32_t w3 = cpu->read_word(addr + 12);
                uint32_t w4 = cpu->read_word(addr + 16);
                uint32_t w5 = cpu->read_word(addr + 20);

                /* w2: sll rM, rM, 2  (opcode 0, func 0, sa 2) */
                if ((w2 & 0xFC0007FF) == 0x00000080) { /* SLL with sa=2 */
                    uint32_t idx_rt = (w2 >> 16) & 0x1F;
                    uint32_t idx_rd = (w2 >> 11) & 0x1F;
                    /* w3: add/addu rN, rN, rM */
                    if ((w3 & 0xFC0007FE) == 0x00000020) { /* ADD or ADDU */
                        uint32_t a_rs = (w3 >> 21) & 0x1F;
                        uint32_t a_rt = (w3 >> 16) & 0x1F;
                        uint32_t a_rd = (w3 >> 11) & 0x1F;
                        if (a_rs == rt0 && a_rt == idx_rd && a_rd == rt0) {
                            /* w4: lw rN, 0(rN) */
                            if ((w4 & 0xFFFF0000) == (0x8C000000u | ((uint32_t)rt0 << 21) | ((uint32_t)rt0 << 16))) {
                                /* w5: jr rN — or nop then jr rN (load delay slot) */
                                uint32_t jr_word = w5;
                                if (w5 == 0x00000000u) {
                                    jr_word = cpu->read_word(addr + 24);
                                }
                                if ((jr_word & 0xFC1FFFFF) == 0x00000008 && ((jr_word >> 21) & 0x1F) == rt0) {
                                    uint32_t index_val = cpu->gpr[idx_rt];
                                    uint32_t table_addr = computed + (index_val << 2);
                                    uint32_t func_ptr = cpu->read_word(table_addr);
                                    if (psx_wildtgt_is_data(func_ptr)) psx_wildtgt_note(cpu, func_ptr, addr);
                                    cpu->pc = func_ptr;
                                    return;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    {
        /* Always-on ring buffer of dispatch misses. Queryable via the
         * `unknown_dispatch_log` debug command. Replaces the prior
         * file-based log per CLAUDE.md §3. */
        extern void psx_unknown_dispatch_record(uint32_t addr, uint32_t phys,
                                                 uint32_t ra, uint32_t a0,
                                                 uint32_t a1);
        psx_unknown_dispatch_record(addr, phys, cpu->gpr[31],
                                    cpu->gpr[4], cpu->gpr[5]);
        psx_wild_tcb_snapshot(cpu, addr, 1u);

        /* LOUD BY DEFAULT. A miss that reaches this point is a real,
         * unresolvable dispatch target — a recompiler discovery bug (ROM
         * code the static pass never found) or corrupt guest state. The
         * old default silently no-op'd it, leaving stale register state
         * and a broken call chain; that masked the MMX6 memset miss
         * (A0:2B -> ROM 0xBFC02B8C) for weeks while the symptom was
         * chased as an event/timing bug (2026-07-02). Per CLAUDE.md §0
         * a function is either fully implemented or it aborts fatally —
         * so the first miss dumps a full crash report and halts.
         *
         * PSX_FAIL_FAST_UNKNOWN_DISPATCH=0 opts OUT for diagnostic
         * sessions that need to survive misses to enumerate them (the
         * miss is still ring-recorded either way; see
         * unknown_dispatch_log). No interp fallback here on purpose:
         * the dirty-RAM interpreter is reserved for runtime-written
         * code (Rule 18); interpreting around a static-discovery hole
         * would hide it exactly like the silent no-op did. */
        static int s_fail_fast = -1;
        if (s_fail_fast < 0) {
            const char *e = getenv("PSX_FAIL_FAST_UNKNOWN_DISPATCH");
            s_fail_fast = (e && *e == '0') ? 0 : 1;
        }
        if (s_fail_fast) {
            extern void psx_crash_trace_dump(const char *reason, void *seh_info);
            psx_crash_trace_dump("fail_fast_unknown_dispatch", NULL);
            char msg[256];
            snprintf(msg, sizeof(msg),
                "FAIL-FAST unknown dispatch: addr=0x%08X phys=0x%08X ra=0x%08X "
                "a0=0x%08X a1=0x%08X — see psx_last_run_report.json\n"
                "(recompiler discovery gap: if addr is BIOS ROM, seed it — "
                "recompiler/seeds/ — and regen; PSX_FAIL_FAST_UNKNOWN_DISPATCH=0 "
                "to survive-and-log instead)\n",
                addr, phys, cpu->gpr[31], cpu->gpr[4], cpu->gpr[5]);
            trap_crash(msg);
            exit(1);
        }

        /* Opt-out path: return without executing (function is a no-op),
         * ring-recorded above. Stale registers WILL corrupt the caller —
         * diagnostic use only. */
        g_pc0_reason = PSX_PC0_DISPATCH_MISS;
        cpu->pc = 0;
    }
}
