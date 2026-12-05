/*
 * interrupts.c — v4 interrupt delivery for recompiled BIOS.
 *
 * Pure hardware simulation. No BIOS state, no HLE, no interpreter.
 *
 * Since recompiled code runs as native C (no per-instruction stepping),
 * interrupt delivery happens at dispatch loop boundaries. The dispatch
 * loop calls psx_check_interrupts() after each function returns.
 *
 * Vblank is fired on a dispatch-count schedule to approximate 60 Hz.
 *
 * ReturnFromException handling:
 *   On real hardware, ReturnFromException (B0:0x17 or SYSCALL(3))
 *   restores the full register context from the TCB and jumps to the
 *   saved EPC.  This effectively "longjmps" out of the exception
 *   handler, bypassing any remaining chain-walk code.
 *
 *   In our recompiled model the exception handler runs as a nested
 *   psx_dispatch call.  A normal function return would unwind only one
 *   frame, leaving the chain walker running with corrupted registers.
 *   We use setjmp/longjmp to model the real hardware behaviour:
 *   psx_check_interrupts sets a jump point before dispatching the
 *   handler, and psx_exception_longjmp() (called by the runtime's
 *   ReturnFromException implementation) longjmps back, unwinding the
 *   entire handler call tree in one step.
 */

#include "interrupts.h"
#include "sio.h"
#include "timers.h"
#include "gpu.h"
#include "cdrom.h"
#include "dma.h"
#include "cpu_state.h"
#include "debug_server.h"
#include "event_ring.h"
#include "lockstep.h"
#include "psx_cycles.h"
#include "psx_scheduler.h"
#include "spu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>

/* Event-timeline ring: execution-mode flag owned by dirty_ram_interp.c. The
 * static BIOS exception handler is NOT interp code, so we clear it around the
 * handler dispatch (see psx_check_interrupts). */
extern int g_dirty_interp_active;
extern uint32_t g_dirty_safe_resume_pc;

/* IRQ-delivery context ring (MMX6 VSync-vs-CD-DMA hunt; dumped via `irqctx_ring`). */
#define IRQCTX_RING_CAP 4096u
typedef struct {
    uint64_t seq, cycle;
    uint32_t frame, istat, imask, sr, d44, cdrom_active, is_vblank;
    int      dma_depth;
    /* Exception-EXIT half (Tomba menu IRQ-resume wedge): filled when this
     * delivery returns to the interrupted code, so the ring shows for EVERY
     * delivery which escape path fired and whether the interrupted GPRs were
     * restored. take_pc/real_epc are the entry-side resume selection. */
    uint32_t take_pc;      /* resume PC selected at entry (0 = boundary/sentinel) */
    uint32_t real_epc;     /* g_exception_real_epc installed at entry */
    uint32_t exit_pc;      /* cpu->pc at the restore decision */
    uint32_t exit_reason;  /* g_exc_escape_reason at exit */
    uint32_t same_thread;  /* same_thread_resume discriminator result */
    uint32_t restored;     /* saved_gpr restore fired */
    uint32_t v0_exit;      /* cpu->gpr[2] at exit before restore decision */
    uint32_t v0_saved;     /* saved_gpr[2] (interrupted code's v0) */
    uint32_t v1_exit;      /* cpu->gpr[3] at exit before restore decision */
    uint32_t v1_saved;     /* saved_gpr[3] (interrupted code's v1) */
    uint32_t ra_exit;      /* cpu->gpr[31] at exit before restore decision */
    uint32_t ra_saved;     /* saved_gpr[31] */
    uint32_t redirects;    /* jmp_val==2 RestoreState redirects in this delivery */
    /* Ape memcard native<->interp resume-desync probe: the live sp and the
     * dirty pump-site at IRQ ENTRY. The interrupted-thread TCB save captures
     * exactly this (resume_pc=take_pc, sp=entry_sp); a pair where take_pc is a
     * dirty return point but entry_sp belongs to a native callee's frame is the
     * corrupt snapshot (0x801384AC paired with 0x801EFE80). */
    uint32_t entry_sp;     /* cpu->gpr[29] at exception entry */
    uint32_t pump_site;    /* g_cosim_dirty_pump_site at entry (which delivery path) */
    /* SwitchThread smear probe (BR2 wild-jalr specimens :4653/:4654/:4658):
     * host exit classification was uniformly clean (same_thread=1/restored=1
     * on ~7000 entries), so the poison must arrive via the GUEST-side TCB
     * context — the handler saving the interrupted ctx into a TCB that is
     * not the running thread's. entry/exit snapshot the PCB[0] chain, the
     * TCB identity, and the TCB's committed ctx (EPC @ +0x88, SP @ +0x7C —
     * save=tcb+8, gpr[i] @ save+i*4). A smear shows entry_tcb != exit_tcb
     * OR the committed image moving under an RFE escape. */
    uint32_t entry_pcb, entry_tcb, entry_tcb_epc, entry_tcb_sp;
    uint32_t exit_pcb,  exit_tcb,  exit_tcb_epc,  exit_tcb_sp;
} IrqCtxEntry;
IrqCtxEntry g_irqctx_ring[IRQCTX_RING_CAP];
uint64_t    g_irqctx_seq = 0;

/* Diagnostic (battle VBlank pc=0 wedge): latch HOW the synchronous exception
 * handler's psx_dispatch exited on the FIRST anomalous delivery — one that
 * reaches the epilogue with cpu->pc==0 and no recognised RFE/SYSCALL escape.
 * jmp_val==0 means psx_dispatch returned NORMALLY (the guest handler's own
 * pc==0 C-return contract leaked to the outermost boundary before its RFE);
 * jmp_val==1 means an RFE/SYSCALL escape longjmp fired but left pc==0.
 * last_func is g_debug_current_func_addr at exit (the last dispatched guest
 * function). first_anom_seq marks the first wedged delivery. */
int      g_irqanom_jmpval      = -1;
uint32_t g_irqanom_lastfunc    = 0;
int      g_irqanom_depth       = -1;
uint64_t g_irqanom_seq         = 0;
uint32_t g_irqanom_epc         = 0;
uint64_t g_irqanom_count       = 0;   /* deliveries exiting pc==0 & reason NONE */
/* Register/TCB context at the first anomalous exit: k0 is the jr target the
 * context-restore (0x29CC) committed before pc went 0; tcb88 is the saved-PC
 * slot it read; pcb0/tcb are the kernel current-thread pointers. */
uint32_t g_irqanom_k0          = 0;
uint32_t g_irqanom_ra          = 0;
uint32_t g_irqanom_sp          = 0;
uint32_t g_irqanom_pcb0        = 0;
uint32_t g_irqanom_tcb         = 0;
uint32_t g_irqanom_tcb88       = 0;
uint32_t g_irqanom_cause       = 0;
/* psx_rfe_escape_check outcome attribution: which guard declines the escape.
 * The wedge signature is esc_decline_fiber — an armed, in-exception, real-PC
 * RFE that cannot longjmp because the fiber differs from the exception owner. */
uint64_t g_esc_check_calls      = 0;
uint64_t g_esc_fired            = 0;
uint64_t g_esc_decline_nopending= 0;
uint64_t g_esc_decline_noexc    = 0;
uint64_t g_esc_decline_sentinel = 0;
uint64_t g_esc_decline_fiber    = 0;
uint64_t g_esc_decline_deadframe= 0;   /* armed RFE but exception_jmpbuf frame is dead */
int      g_esc_decline_latched  = 0;
uint32_t g_esc_l_pc             = 0;
uint32_t g_esc_l_curfiber       = 0;
uint32_t g_esc_l_ownfiber       = 0;
uint32_t g_esc_l_reason         = 0;
/* Battle VBlank pc=0 wedge: 0x29CC (ReturnFromException / ChangeThread context
 * restore) ends `jr $k0` where k0 = *(current_TCB + 0x88). When that slot is 0
 * the restore jumps to pc==0. Latch WHICH TCB produced the null target — the
 * current-Thread pointer chain *(0x108) -> *(pcb) -> TCB -> +0x88. */
uint64_t g_rfe29cc_null_count   = 0;
int      g_rfe29cc_null_latched = 0;
uint32_t g_rfe29cc_null_tcb     = 0;
uint32_t g_rfe29cc_null_pcb     = 0;
uint32_t g_rfe29cc_null_tcb88   = 0;
uint32_t g_rfe29cc_null_ra      = 0;
uint32_t g_rfe29cc_null_sp      = 0;
uint32_t g_rfe29cc_null_depth   = 0;
/* task_pool_alloc free-list anomaly latch (written by game/battle.c). Defined
 * here so both the full and -us builds link them. */
uint32_t g_tpool_bad_prev  = 0;
uint32_t g_tpool_bad_cur   = 0;
uint32_t g_tpool_bad_link  = 0;
uint32_t g_tpool_bad_count = 0;
int32_t  g_tpool_bad_p1    = -1;
int32_t  g_tpool_bad_p2    = -1;
int32_t  g_tpool_bad_p3    = -1;
/* task_pool_alloc give-up latch (written by game/battle.c): freelist head +
 * head-block fields captured at the moment alloc returns 0. */
uint32_t g_tpool_fail_count = 0;
uint32_t g_tpool_fail_head  = 0;
uint32_t g_tpool_fail_next  = 0;
uint32_t g_tpool_fail_size  = 0;
uint32_t g_tpool_fail_flag  = 0;
int32_t  g_tpool_fail_p1    = -1;
int32_t  g_tpool_fail_p2    = -1;
int32_t  g_tpool_fail_p3    = -1;
/* task_pool_alloc low-accept latch (written by game/battle.c): fires when the
 * freelist walk ACCEPTS a block below 0x80100000 (incl. cur==0, which the
 * bad-link latch exempts). Records the entry head, the predecessor block
 * whose +4 link led here (-1 if the head itself was low), and the accepted
 * block's size/flag fields — enough to name the corrupted link post-mortem. */
uint32_t g_tpool_z_count = 0;
uint32_t g_tpool_z_head0 = 0;
uint32_t g_tpool_z_prev  = 0;
uint32_t g_tpool_z_cur   = 0;
uint32_t g_tpool_z_p8    = 0;
uint32_t g_tpool_z_pC    = 0;
int32_t  g_tpool_z_p1    = -1;
int32_t  g_tpool_z_p2    = -1;
int32_t  g_tpool_z_p3    = -1;
uint32_t g_tpool_z_c0 = 0, g_tpool_z_c1 = 0, g_tpool_z_c2 = 0, g_tpool_z_c3 = 0;
uint32_t g_tpool_z_c4 = 0, g_tpool_z_c5 = 0, g_tpool_z_c6 = 0, g_tpool_z_c7 = 0;
uint32_t g_tpool_z_gra   = 0;   /* guest ra at low-accept — names MIPS caller */
uint64_t g_tpool_z_hra   = 0;   /* host return addr — names clean-C caller */
uint32_t g_tpool_z_hdrg  = 0;   /* guest addr of the pool header that produced
                                 * the wild walk (pool*0x3c+kind*0xc-0x7fe00d98) */
uint32_t g_tpool_z_disp  = 0;   /* last clean-dispatch addr at accept */
uint32_t g_tpool_z_dispra = 0;  /* guest ra at that dispatch */
/* task_pool_free bogus-block latch (written by game/battle.c): fires when the
 * block header being freed has implausible kind/pool fields — i.e. the "node"
 * passed in was not a real pool block (bad guest addr / wild free). Such a
 * free runs coalescing on garbage and can zero a real freelist link. */
uint32_t g_tpool_fz_count = 0;
uint32_t g_tpool_fz_node   = 0;
uint32_t g_tpool_fz_bh     = 0;
uint32_t g_tpool_fz_kind   = 0;
uint32_t g_tpool_fz_pool   = 0;
uint32_t g_tpool_fz_flag   = 0;
uint32_t g_tpool_fz_size   = 0;
uint32_t g_tpool_fz_next   = 0;
uint32_t g_tpool_fz_prev   = 0;
/* Caller attribution for the bogus free: gpr[31] is the GUEST ra (names the
 * MIPS caller when reached via wrap_801a4fd0 dispatch), hra is the host
 * return address (names the clean-C caller: task_node_free/task_slot_step). */
uint32_t g_tpool_fz_gra    = 0;
uint32_t g_tpool_fz_hra    = 0;
uint32_t g_tpool_fz_disp   = 0;   /* last clean-dispatch addr at fire */
uint32_t g_tpool_fz_dispra = 0;   /* guest ra at that dispatch */
/* versus task_alloc_wrap_e / LAB_80137acc script-trampoline latches:
 * prove whether the versus handshake task is ever allocated and whether its
 * channel-script coroutine runs/completes during the gs=8 ph=8 wedge. */
uint32_t g_wrape_calls      = 0;
uint32_t g_wrape_last_ret   = 0;
uint32_t g_wrape_p1         = 0;
uint32_t g_wrape_p2         = 0;
uint32_t g_wrape_p3         = 0;
uint32_t g_tramp_calls      = 0;
uint32_t g_tramp_last_node  = 0;
uint32_t g_tramp_last_cur   = 0;
uint32_t g_tramp_last_op    = 0;
/* script_stream_tick dest-ptr anomaly latch (written by game/battle.c). */
uint32_t g_sst_bad_state = 0, g_sst_bad_d0 = 0, g_sst_bad_d1 = 0;
uint32_t g_sst_bad_sbase = 0, g_sst_bad_spc = 0, g_sst_bad_count = 0;
uint32_t g_sst_bad_d2 = 0, g_sst_bad_d3 = 0, g_sst_bad_d4 = 0, g_sst_bad_d6 = 0;
/* task_alloc_wrap_d creation-time arg latch: records the dest-ptr args
 * (param_1..param_3) and script args (param_4,param_5) so freeze_check can
 * compare creation values against the runtime script_stream_tick snapshot —
 * distinguishes a bad br2_gaddr/puVar14 at alloc from later state overwrite. */
uint32_t g_wd_last_p1=0,g_wd_last_p2=0,g_wd_last_p3=0,g_wd_last_p4=0,g_wd_last_p5=0;
uint32_t g_wd_bad_count=0, g_wd_bad_node=0;
uint32_t g_wb_last_p1=0,g_wb_last_p2=0,g_wb_last_p3=0,g_wb_last_p4=0,g_wb_last_p5=0;
uint32_t g_wb_bad_count=0, g_wb_bad_node=0, g_wrap_src=0;
/* puVar14 (sprite node inline GPU buffer) conversion latch: captures the raw
 * host ptr low32, guest_of() result, the node's +0x10 buffer guest addr (Gbuf)
 * and the node guest addr, to explain why br2_gaddr(puVar14) yields garbage. */
uint32_t g_pu_raw=0,g_pu_guestof=0,g_pu_gbuf=0,g_pu_node=0,g_pu_count=0;
/* br2_gaddr fallback latch: last host pointer (>4GB) guest_of could not map. */
uint32_t g_bg_hi=0,g_bg_lo=0,g_bg_count=0;
/* Host return address of the last unmappable br2_gaddr() caller — names the
 * clean-C function that leaked a non-RAM host pointer into a guest field. */
uint64_t g_bg_ra=0;
/* task_node_free/task_slot_step open-bus latch: fires when the "node" guest
 * address resolves outside emulated RAM/scratchpad (guest_at -> g_openbus,
 * guest_of -> 0), which makes task_pool_free(0) run coalescing on garbage —
 * the phys-0 freelist-splatter root cause. Records the offending guest addr,
 * the guest ra (names the MIPS caller for generated dispatches) and the host
 * return address (names the clean-C caller). */
uint32_t g_tnf_bad_count = 0;
uint32_t g_tnf_bad_arg   = 0;
uint64_t g_tnf_bad_arg64 = 0;   /* full 64-bit node param — distinguishes a
                                 * host-pointer param (wrap_801a48fc's
                                 * guest_at result) from a raw guest-addr
                                 * param (internal callers' convention) */
uint32_t g_tnf_bad_gra   = 0;
uint64_t g_tnf_bad_hra   = 0;
uint32_t g_tnf_bad_gsp   = 0;   /* guest sp at latch — thread-context check */
/* Guest address the bogus node value was READ from (task_slot_step's
 * pbase-0x7fe00c28 cell; 0 for task_node_free whose arg is caller-computed).
 * Names the corruption site for a follow-up write watch. */
uint32_t g_tnf_bad_cell  = 0;
uint32_t g_tnf_bad_which = 0;   /* 1=task_node_free 2=task_slot_step */
uint32_t g_tnf_bad_disp  = 0;   /* last clean-dispatch addr at fire — names
                                 * the innermost clean fn (tail calls collapse
                                 * hra to clean_try_dispatch, hiding the real
                                 * C caller; the dispatch addr identifies the
                                 * guest function whose port fed the bad node) */
uint32_t g_tnf_bad_dispra = 0;  /* guest ra recorded at that dispatch */
/* cd_chan_cmd_submit latch: ch3 (CDROM) DMA arms whose MADR lands inside
 * the task_pool(2,2) arena phys range — streamed file data stomps freelist
 * block headers (the phys-0 splatter root cause). Ring of last 8 arms with
 * caller attribution. */
uint32_t g_cdpool_count = 0;
uint32_t g_cdpool_madr[8] = {0}, g_cdpool_bcr[8] = {0}, g_cdpool_gra[8] = {0};
uint64_t g_cdpool_hra[8] = {0};
uint32_t g_cdpool_disp[8] = {0}, g_cdpool_dispra[8] = {0};
/* try_execute latch (dma.c): ANY channel kick whose MADR phys lands inside
 * the task_pool(2,2) arena — catches every arm path, not just
 * cd_chan_cmd_submit (which proved innocent: cdpool_count stayed 0 while
 * the splatter recurred). pc = guest store PC that wrote CHCR. */
uint32_t g_dmapool_count = 0;
uint32_t g_dmapool_ch[8] = {0}, g_dmapool_madr[8] = {0}, g_dmapool_bcr[8] = {0};
uint32_t g_dmapool_chcr[8] = {0}, g_dmapool_pc[8] = {0};
uint64_t g_dmapool_frame[8] = {0};
/* task_pool_free link-validity latch (battle.c): fires when a freed node's
 * kind/pfld look sane but its prev/next link fields resolve outside guest
 * RAM — coalescing would then store guest_of(bh)==0 (literal 0) into a
 * freelist +4 link = the phys-0 splatter precursor. */
uint32_t g_tpf_bad_count = 0;
uint32_t g_tpf_bad_node = 0, g_tpf_bad_prev = 0, g_tpf_bad_next = 0;
uint32_t g_tpf_bad_bh = 0, g_tpf_bad_gob = 0;
uint32_t g_tpf_bad_kind = 0, g_tpf_bad_pfld = 0, g_tpf_bad_size = 0;
uint32_t g_tpf_bad_gra = 0, g_tpf_bad_hra = 0;
uint32_t g_tpf_bad_disp = 0, g_tpf_bad_dispra = 0;
/* tpool2_audit watchdog (battle.c): walks pool(2,2) freelist on every
 * task_pool_alloc/free entry; latches the first invalid link/flag/pool with
 * frame + caller — catches the corrupting write ~1 op after it happens. */
uint32_t g_tpa_bad_count = 0;
uint32_t g_tpa_bad_who = 0, g_tpa_bad_a0 = 0, g_tpa_bad_a1 = 0, g_tpa_bad_a2 = 0;
uint32_t g_tpa_bad_cur = 0, g_tpa_bad_next = 0;
uint32_t g_tpa_bad_flag = 0, g_tpa_bad_size = 0, g_tpa_bad_poolf = 0;
uint32_t g_tpa_bad_gra = 0, g_tpa_bad_hra = 0;
uint32_t g_tpa_bad_disp = 0, g_tpa_bad_dispra = 0;
/* fire-time snapshot: hdr[1] value + first 4 words of the block AT head,
 * to classify allocated-payload-vs-free-block transient fires. */
uint32_t g_tpa_bad_hdr1 = 0;
uint32_t g_tpa_bad_h0 = 0, g_tpa_bad_h1 = 0, g_tpa_bad_h2 = 0, g_tpa_bad_h3 = 0;
uint64_t g_tpa_bad_frame = 0;
/* post_battle_dispatch latch: is the round-phase state machine running, and
 * what phase/counter does it see? g_pbd_calls increments per call; g_pbd_phase
 * = MB8(s1+0x92), g_pbd_ctr = MBS16(s1+0x8c) as seen at entry; g_pbd_exit latches
 * the return path taken (see menu.c). */
uint32_t g_pbd_calls=0, g_pbd_phase=0, g_pbd_ctr=0, g_pbd_exit=0, g_pbd_writes=0;
/* battle_config_eval latch: does the per-fighter select-phase machine ever run
 * with fz=1 (param_3==0, the confirm/advance path) per-frame, or only the fz=0
 * announce path from battle_frame stage 8? bce_fz0 = param_3==0 calls (real
 * driver), bce_fzN = param_3!=0 calls (announce). bce_cls latches last phase
 * class (ph&0xf00) seen; bce_p3 latches last param_3. */
uint32_t g_bce_calls=0, g_bce_fz0=0, g_bce_fzN=0, g_bce_cls=0, g_bce_p3=0;
/* chan_cmd_interp_task (0x80137acc) exit-path breakdown — the
 * spawn-phase-channel-script wedge (proof/spawn_phase_channel_script_wedge.md)
 * had tick+cursor frozen at script start with the gate OPEN. These counters
 * record WHICH return path each invocation takes so a recurrence names the
 * blocker instead of guessing: gate = +0x82 early-out, bail_top/bail_mid =
 * g_psx_call_bail unwind, slot = op 0x4000 task_slot_step, dispatch = normal
 * *opp++ timeline advance. last_op/last_fn latch the dispatched record. */
uint32_t g_cit_gate=0, g_cit_bail_top=0, g_cit_slot=0, g_cit_bail_mid=0,
         g_cit_dispatch=0, g_cit_last_op=0, g_cit_last_fn=0;
/* Clean-C CD function entry counters (game/cd.c g_cdfn_*). These functions use
 * DB32()/guest_at() host pointers, invisible to wtrace/fntrace — this is the
 * only observability into the bc84c/mode/session lifecycle. Dumped by the
 * debug "cdfn_dump" command. Index order matches the CDFN_* enum in cd.c. */
uint32_t g_cdfn_log[24] = {0};
uint32_t g_cdfn_arg[24] = {0};
/* bc84c write sequence ring (game/cd.c mc_session_b): 64 (new,old) pairs,
 * plus a parallel caller-$ra ring to name each writer's call site. */
uint32_t g_bc84c_seq[192] = {0};
uint32_t g_bc84c_seq_n = 0;
uint32_t g_bc84c_caller[64] = {0};
/* Name the function whose dispatch produced the FIRST cpu->pc==0 while inside
 * an exception (the wedge's root). `addr` is the just-executed block leader;
 * a ring keeps the last few so the producing insn's neighbourhood is visible. */
#define PC0EXC_RING 32
uint64_t g_pc0exc_total         = 0;
uint32_t g_pc0exc_ring[PC0EXC_RING];
uint32_t g_pc0exc_ra[PC0EXC_RING];
uint32_t g_pc0exc_stop[PC0EXC_RING];
uint32_t g_pc0exc_ctx[PC0EXC_RING]; /* depth | (outermost<<8) | (inexc<<16) */
uint32_t g_pc0exc_head          = 0;
uint32_t g_pc0exc_first_addr    = 0;
uint32_t g_pc0exc_first_ra      = 0;
uint32_t g_pc0exc_first_stop    = 0;
uint32_t g_pc0exc_first_ctx     = 0;
int      g_pc0exc_first_inexc   = -1;
extern uint64_t psx_get_cycle_count(void);

void psx_dbg_pc0(CPUState* cpu, uint32_t addr, uint32_t stop_addr,
                 int outermost)
{
    extern int g_psx_dispatch_depth;
    extern int psx_get_in_exception(void);
    int inexc = psx_get_in_exception();
    g_pc0exc_total++;
    if (!inexc) return;   /* routine nested C-return: count only, no ring write */
    uint32_t ctx = ((uint32_t)g_psx_dispatch_depth & 0xFFu) |
                   ((uint32_t)(outermost & 1) << 8) |
                   ((uint32_t)(inexc & 1) << 16);
    uint32_t h = g_pc0exc_head++ % PC0EXC_RING;
    g_pc0exc_ring[h]  = addr;
    g_pc0exc_ra[h]    = cpu->gpr[31];
    g_pc0exc_stop[h]  = stop_addr;
    g_pc0exc_ctx[h]   = ctx;
    /* Latch the MOST RECENT pc==0 that is BOTH inside an exception AND at a
     * dispatch boundary (outermost frame or a real call stop_addr) — the wedge
     * signature, not a routine nested callee C-return. Overwritten each time so
     * at freeze it names a storm producer. */
    if (outermost || stop_addr != 0u) {
        g_pc0exc_first_addr = addr;
        g_pc0exc_first_ra   = cpu->gpr[31];
        g_pc0exc_first_stop = stop_addr;
        g_pc0exc_first_ctx  = ctx;
        g_pc0exc_first_inexc = inexc;
    }
}

void psx_dbg_null_jr(CPUState* cpu, uint32_t target)
{
    if (target != 0u) return;
    uint32_t pcb = cpu->read_word(0x108u);
    uint32_t tcb = (pcb != 0u) ? cpu->read_word(pcb) : 0u;
    uint32_t tcb88 = (tcb != 0u) ? cpu->read_word(tcb + 0x88u) : 0u;
    extern int g_psx_dispatch_depth;
    g_rfe29cc_null_count++;
    if (!g_rfe29cc_null_latched) {
        g_rfe29cc_null_latched = 1;
        g_rfe29cc_null_tcb     = tcb;
        g_rfe29cc_null_pcb     = pcb;
        g_rfe29cc_null_tcb88   = tcb88;
        g_rfe29cc_null_ra      = cpu->gpr[31];
        g_rfe29cc_null_sp      = cpu->gpr[29];
        g_rfe29cc_null_depth   = (uint32_t)g_psx_dispatch_depth;
    }
}

/* Record an interrupt-delivery decision into the event ring. GATE outcomes are
 * edge-suppressed (they repeat every block while blocked); DELIVER is always
 * recorded (once per interrupt); the not-pending (idle) case emits nothing but
 * still updates the edge key so the next gate/deliver is captured. */
/* Record an IRQ delivery decision into the event ring (edge-suppressed
 * for GATE; DELIVER carries the architectural take-PC in aux). */
static void irq_record_outcome(uint8_t kind, uint8_t detail, uint32_t aux) {
    static uint16_t s_last = 0xFFFFu;
    uint16_t key = ((uint16_t)kind << 8) | detail;
    int repeat = (key == s_last);
    s_last = key;
    if (kind == EV_NONE) return;                 /* idle: update key only */
    /* IRQ_DELIVER: aux carries the architectural TAKE-PC (the resume PC), so the
     * interrupt-take point can be compared across backends at the SAME guest
     * cycle — native takes the IRQ at a basic-block boundary, the dirty-interp
     * per-instruction. A take-PC that diverges at identical cycle is the
     * take-point-granularity signature (PRINCIPLES "Control Flow Semantics":
     * model the interrupt frame explicitly; the class fix is precise event
     * slicing). The independent Beetle oracle records the same field. */
    if (kind == EV_IRQ_DELIVER) { event_ring_record_aux(EV_IRQ_DELIVER, detail, aux); return; }
    if (!repeat) event_ring_record(kind, detail);/* GATE: edge only */
}

/* COP0 register indices */
#define COP0_SR    12
#define COP0_CAUSE 13
#define COP0_EPC   14

/* I_STAT and I_MASK are owned by memory.c */
extern uint32_t i_stat;
extern uint32_t i_mask;

/* Device-event cycle ring (device_trace.c): every hardware IRQ-raise edge is
 * recorded here with its guest cycle. */
#include "device_trace.h"

/* ---- CAUSE.IP2 is COMBINATIONAL, not latched ---------------------------
 *
 * On R3000A the Cause.IP field is not storage: it reflects the current state
 * of the interrupt input pins. On the PSX only IP2 (bit 10) is wired, and it
 * carries the interrupt controller's output line, i.e. (I_STAT & I_MASK) != 0.
 * It therefore RISES when a device raises and FALLS the instant the guest acks
 * I_STAT or masks the source — with no CPU involvement either way.
 *
 * This runtime previously only ever OR'd bit 10 in at delivery and never
 * cleared it, leaving a phantom IP2 in COP0.CAUSE. A kernel exception
 * dispatcher that loops on CAUSE.IP & SR.IM to decide whether to service
 * again sees a pending interrupt that no longer exists and can spin in its
 * event scan forever.
 *
 * Verified against the independent Beetle oracle rather than asserted:
 * beetle-psx/mednafen/psx/irq.cpp defines
 *     #define Recalc() PSX_CPU->AssertIRQ(0, (bool)(Status & Mask))
 * and calls it from IRQ_Assert (raise), from IRQ_Write for BOTH the Status ack
 * and the Mask write, and at power-on; cpu.cpp's AssertIRQ clears bit (10+n)
 * unconditionally and re-sets it only when the level is asserted. So the line
 * is recomputed at every point (I_STAT & I_MASK) can change, which is exactly
 * the set of call sites below.
 *
 * Ownership: this function is the ONLY writer of CAUSE bit 10. The delivery
 * path no longer ORs it in separately — one owner, no divergence.
 *
 * Derived from PR #102 by Alexandros Mandravillis; the mirror call sites and
 * the single-owner refactor are ours. */
static uint32_t *s_cause_ptr;

void psx_irq_refresh_cause_ip2(void)
{
    if (!s_cause_ptr) return;
    if ((i_stat & i_mask & 0x7FFu) != 0u)
        *s_cause_ptr |= (1u << 10);
    else
        *s_cause_ptr &= ~(1u << 10);
}

void psx_irq_set_cause_ptr(uint32_t *p)
{
    s_cause_ptr = p;
    /* Power-on recompute, mirroring Beetle's IRQ_Power() -> Recalc(). Without
     * this the first mirror only happens at the first raise/ack, so a CAUSE
     * read before any interrupt activity would show a stale bit. */
    psx_irq_refresh_cause_ip2();
}

/* Central IRQ-raise choke point. All device sources call this to set their
 * I_STAT bit so the device-event ring sees every raise from one place with the
 * exact guest cycle. */
void psx_irq_raise(uint32_t bit, uint32_t detail)
{
    i_stat |= (1u << bit);
    psx_irq_refresh_cause_ip2();
    device_trace_note(bit, detail);
}

/* Dispatch counter for vblank scheduling. */
#define VBLANK_INTERVAL 50000        /* legacy: dispatch-count fallback (unused for VBlank gating now) */
#define VBLANK_DEFER_STALE_CYCLES (vblank_cycles * 10ull)
uint32_t vblank_cycles = 564480u;    /* nominal period (legacy consumers); real threshold is s_vblank_cur_period */
static uint32_t dispatch_count;
static uint64_t total_checks;
static uint32_t cycles_since_vblank;  /* incremented by interrupts_advance_cycles */
extern uint64_t g_vblank_raise_count;
extern int g_cosim_dirty_pump_site;

/* Faithful VBlank period — CRTC-derived, rational.
 *
 * One VBlank IRQ per video frame. The frame is
 * horizontal_total * vertical_total GPU-CRTC ticks; converted into the
 * 33.8688 MHz master-clock units psx_cycle_count counts by the
 * DuckStation-verified ratio sysclk_per_crtc = 451584 / den:
 *   NTSC: 3413 ticks/line * 263 lines, den = 715909  -> 566203.78 cycles
 *   PAL:  3406 ticks/line * 314 lines, den = 709379  -> 680823.46 cycles
 * (gpu.cpp NTSC/PAL_TICKS_PER_LINE, NTSC/PAL_TOTAL_LINES,
 *  CRTCTicksToSystemTicks; timers.cpp feeds the same CRTC to timer 1.)
 *
 * The true period is NOT an integer number of cycles, so a fixed
 * vblank_cycles=677376 (PAL, nominal 50 Hz) ran ~0.5% fast — ~3447 cycles
 * of drift PER FRAME. Over ~1500 frames that is >5M cycles of accumulated
 * phase error versus every cycle-accurate device deadline (CD-ROM, DMA),
 * so VBlank IRQs landed at guest points real hardware never reaches.
 * The integer-Hz approximations also broke the NTSC case (564480 vs the
 * faithful 566203.78, ~0.3% fast).
 *
 * Bresenham carry: each fired frame consumes s_vblank_cur_period cycles,
 * then the next period is floor+1 on the frames where the remainder
 * accumulator crosses the denominator — identical in structure to
 * psx_vblank_clock (psx_vblank_clock.c). */
static uint64_t s_vblank_period_num = 897419ull * 451584ull; /* NTSC 3413*263 */
static uint32_t s_vblank_period_den = 715909u;
static uint64_t s_vblank_frac;        /* sub-period remainder, < den */
static uint32_t s_vblank_floor, s_vblank_rem;
static uint32_t s_vblank_cur_period;  /* period of the frame being counted */
static int      s_vblank_period_ready;

static void vblank_period_recompute(void) {
    s_vblank_floor = (uint32_t)(s_vblank_period_num / s_vblank_period_den);
    s_vblank_rem   = (uint32_t)(s_vblank_period_num % s_vblank_period_den);
    vblank_cycles  = s_vblank_floor;   /* legacy consumers see ~the period */
}

/* Advance the Bresenham sequence and return the NEXT frame's period. */
static uint32_t vblank_period_next(void) {
    uint64_t f = s_vblank_frac + s_vblank_rem;
    uint32_t p = s_vblank_floor;
    if (f >= s_vblank_period_den) { f -= s_vblank_period_den; p += 1u; }
    s_vblank_frac = f;
    return p;
}

/* Lazily init the CRTC VBlank period + phase accumulator. */
static void vblank_period_ensure(void) {
    if (s_vblank_period_ready) return;
    s_vblank_period_ready = 1;
    vblank_period_recompute();
    s_vblank_cur_period = vblank_period_next();
}

/* Configure the CRTC-derived VBlank period (num/den guest cycles per
 * frame). Called once at disc identification; NTSC is the compiled-in
 * default. Resets the phase accumulator — mid-run calls are only valid
 * at boot before the first frame. */
/* Set the VBlank period in guest cycles (NTSC default; call at boot). */
void psx_vblank_period_configure(uint64_t num, uint32_t den) {
    if (num == 0 || den == 0) return;
    s_vblank_period_num = num;
    s_vblank_period_den = den;
    s_vblank_frac = 0;
    s_vblank_period_ready = 0;
    vblank_period_ensure();
}

/* Reentrancy guard: prevent interrupt handler from triggering interrupts. */
static int in_exception;

/* Bare-exception window depth (audit c6953b46, Option B+). psx_syscall's
 * default path pushes SR and dispatches the guest exception vector but leaves
 * in_exception==0, so every !in_exception host-escape surface (savestate /
 * netplay / selfcheck / rewind polls, defer-switch honor, return-to-lobby)
 * would stay live while the interpreted kernel SaveContext runs. This
 * host-only depth latch marks that span WITHOUT touching in_exception — the
 * rfe escape machinery must keep seeing 0 there. */
static int g_exc_window_depth;

/* Selective BIOS-window context ring (devin-azc; proof/az3b_gpr_audit.md).
 * The SwitchThread wild-jalr wedge (FAIL-FAST ra=0xBFC06694, targets
 * 0x1F800028/0x00080000/1) needs resume_pc=0xBFC06684 (the beq-taken
 * re-entry that skips `lw t2,0(a0)`@0xBFC06670) paired with a foreign
 * gpr[10]. The general TCB rings stayed EMPTY on this title — thread
 * switches run entirely in guest code — so the poison can only arrive
 * through the IRQ saved_gpr/EPC path. This ring records, ONLY for PCs in
 * the OpenBIOS thread-switch window 0xBFC06000-0xBFC08000:
 *   op 1 = block-leader check (psx_check_interrupts_at resume_pc, live gpr)
 *   op 2 = IRQ delivery entry (real_epc, interrupted live gpr)
 *   op 3 = IRQ exit decision (epc, post-restore gpr10 vs saved_gpr[10])
 * Cheap: one masked-range test per check; logging only inside the window.
 * A second tiny ring (g_pcctx_wild_ring) catches compiled-side checks whose
 * resume_pc is a non-kseg wild target — the fatal jalr's
 * psx_check_interrupts_at(cpu,_t) carries the wild target itself. Physical
 * RAM PCs (<0x200000) are excluded there: the dirty interpreter legitimately
 * checks at those and would flood the ring. */
#define PCCTX_RING_CAP 4096u
#define PCCTX_WILD_CAP 256u
typedef struct PcCtxEntry {
    uint64_t seq, cycle;
    uint32_t frame;
    uint32_t op;
    uint32_t pc;       /* resume_pc / real_epc */
    uint32_t gpr10;    /* op1/2: live t2; op3: cpu->gpr[10] at exit decision */
    uint32_t gpr10b;   /* op3: saved_gpr[10] entry snapshot */
    uint32_t gpr4;
    uint32_t gpr16;    /* s0: ctx pointer inside func_1FC06634 */
    uint32_t gpr31;
    uint32_t aux;      /* op2: i_stat&i_mask; op3: reason|do_restore<<8|same<<16 */
    uint32_t tcb;      /* op2: entry_tcb; op3: exit_tcb */
    uint32_t in_exc;
    uint32_t depth;
} PcCtxEntry;
PcCtxEntry g_pcctx_ring[PCCTX_RING_CAP];
uint64_t g_pcctx_seq = 0;
PcCtxEntry g_pcctx_wild_ring[PCCTX_WILD_CAP];
uint64_t g_pcctx_wild_seq = 0;

static int pcctx_window(uint32_t pc)
{
    uint32_t p = pc & 0x1FFFFFFFu;
    /* Exclude 0xBFC06694: the SwitchThread epilogue jr-ra check fires on
     * EVERY call (~340+/frame) and evicts the ring before a wedge at
     * f2000-3400 can be correlated. The prologue/branch checks
     * (0xBFC06658/5C/6C/74/84) are the poison-relevant ones. */
    if (p == 0x1FC06694u) return 0;
    return p >= 0x1FC06000u && p < 0x1FC08000u;
}

/* Wild-for-compiled resume PC: anything below kseg0. The dirty-RAM
 * interpreter legitimately checks at physical RAM PCs, so this ring must
 * exclude the ranges it actually uses or the fatal entry is evicted within
 * milliseconds: observed flood was the guest kernel/exception trampoline
 * at phys 0x1800-0x2A00 (in_exc nested handler checks, ~6M entries). Exclude
 * [0x1000,0x10000) — keeps the true wild targets (0x1, 0x80000-class RAM
 * holes, 0x1F800028 scratchpad) while dropping the trampoline flood. */
static int pcctx_wild(uint32_t pc)
{
    if (pc == 0u || pc >= 0x80000000u) return 0;
    if (pc >= 0x1000u && pc < 0x10000u) return 0;
    return 1;
}

static void pcctx_log(CPUState* cpu, uint32_t op, uint32_t pc,
                      uint32_t gpr10, uint32_t gpr10b, uint32_t aux,
                      uint32_t tcb)
{
    extern uint64_t s_frame_count;
    extern int      g_psx_dispatch_depth;
    PcCtxEntry* e = &g_pcctx_ring[g_pcctx_seq & (PCCTX_RING_CAP - 1u)];
    e->seq    = g_pcctx_seq;
    e->cycle  = psx_get_cycle_count();
    e->frame  = (uint32_t)s_frame_count;
    e->op     = op;
    e->pc     = pc;
    e->gpr10  = gpr10;
    e->gpr10b = gpr10b;
    e->gpr4   = cpu->gpr[4];
    e->gpr16  = cpu->gpr[16];
    e->gpr31  = cpu->gpr[31];
    e->aux    = aux;
    e->tcb    = tcb;
    e->in_exc = (uint32_t)in_exception;
    e->depth  = (uint32_t)g_psx_dispatch_depth;
    g_pcctx_seq++;
}

/* Same entry shape, dedicated wild-PC ring. */
static void pcctx_wild_log(CPUState* cpu, uint32_t op, uint32_t pc,
                           uint32_t gpr10, uint32_t gpr10b, uint32_t aux,
                           uint32_t tcb)
{
    extern uint64_t s_frame_count;
    extern int      g_psx_dispatch_depth;
    PcCtxEntry* e = &g_pcctx_wild_ring[g_pcctx_wild_seq & (PCCTX_WILD_CAP - 1u)];
    e->seq    = g_pcctx_wild_seq;
    e->cycle  = psx_get_cycle_count();
    e->frame  = (uint32_t)s_frame_count;
    e->op     = op;
    e->pc     = pc;
    e->gpr10  = gpr10;
    e->gpr10b = gpr10b;
    e->gpr4   = cpu->gpr[4];
    e->gpr16  = cpu->gpr[16];
    e->gpr31  = cpu->gpr[31];
    e->aux    = aux;
    e->tcb    = tcb;
    e->in_exc = (uint32_t)in_exception;
    e->depth  = (uint32_t)g_psx_dispatch_depth;
    g_pcctx_wild_seq++;
}

/* SwitchThread s0 watch (f3117 wedge, coordinator negative-space result:
 * wedged vs survivor guest RAM is BYTE-IDENTICAL — divergence is host-side
 * gpr[16] at the LoadContext epilogue). Tiny ring logging:
 *   op 1 = resume_pc==0xBFC06634 (func_1FC06634 thread-switch entry)
 *   op 2 = resume_pc==0xBFC06694 (epilogue jr-ra target) AND gpr[16] holds a
 *          suspicious value — non-kseg, >=0x10000 (ctx ptr 0x8548-class and
 *          kseg data ptrs are excluded; counter-class poison like
 *          0x20000001 is caught). The ~340/frame epilogue traffic would
 *          evict a small ring, so op2 is filtered on the poison shape.
 * op3 = resume_pc==0xBFC0668C-adjacent checks are already covered by
 * pcctx_window; this ring only needs the two boundary PCs. */
#define SWCTX_RING_CAP 512u
PcCtxEntry g_swctx_ring[SWCTX_RING_CAP];
uint64_t   g_swctx_seq = 0;
/* Flood-proof side ring: op1 (trampoline entry via func_1FC06C54 tail-jump,
 * ra=0xBFC07140) is rare (~1 per 3000 frames) but the main 512-entry ring
 * still evicts it under op6/op7 traffic before a wedge pull. Mirror EVERY
 * op1 entry here; 64 slots retain the full op1 history across the run. */
#define SWCTX_HOT_CAP 64u
PcCtxEntry g_swctx_hot[SWCTX_HOT_CAP];
uint64_t   g_swctx_hot_seq = 0;

static int swctx_suspicious_s0(uint32_t s0)
{
    return (s0 & 0x80000000u) == 0u && s0 >= 0x10000u;
}

static void swctx_log(CPUState* cpu, uint32_t op, uint32_t pc)
{
    extern uint64_t s_frame_count;
    extern int      g_psx_dispatch_depth;
    PcCtxEntry* e = &g_swctx_ring[g_swctx_seq & (SWCTX_RING_CAP - 1u)];
    e->seq    = g_swctx_seq;
    e->cycle  = psx_get_cycle_count();
    e->frame  = (uint32_t)s_frame_count;
    e->op     = op;
    e->pc     = pc;
    e->gpr10  = cpu->gpr[10];
    e->gpr10b = 0;
    e->gpr4   = cpu->gpr[4];
    e->gpr16  = cpu->gpr[16];
    e->gpr31  = cpu->gpr[31];
    e->aux    = cpu->gpr[29];
    e->tcb    = cpu->gpr[8];
    e->in_exc = (uint32_t)in_exception;
    e->depth  = (uint32_t)g_psx_dispatch_depth;
    g_swctx_seq++;
}

static void swctx_check(CPUState* cpu, uint32_t resume_pc)
{
    uint32_t p = resume_pc & 0x1FFFFFFFu;
    if (p == 0x1FC06634u) {
        swctx_log(cpu, 1u, resume_pc);
        {
            PcCtxEntry *src = &g_swctx_ring[(g_swctx_seq - 1u) & (SWCTX_RING_CAP - 1u)];
            PcCtxEntry *e = &g_swctx_hot[g_swctx_hot_seq & (SWCTX_HOT_CAP - 1u)];
            *e = *src;
            e->seq = g_swctx_hot_seq++;
        }
    } else if (p == 0x1FC06694u && swctx_suspicious_s0(cpu->gpr[16])) {
        swctx_log(cpu, 2u, resume_pc);
        /* f3117: gpr10b is unused for op2 — stash cpu->pc (the block entry
         * containing the jr/jalr/b that targeted the epilogue) so the dump
         * names the CALL SITE of the poisoned-s0 epilogue invocation. */
        PcCtxEntry *e = &g_swctx_ring[(g_swctx_seq - 1u) & (SWCTX_RING_CAP - 1u)];
        e->gpr10b = cpu->pc;
    }
}

/* Wild-sp transition watch (f3117): coordinator's :20707 showed
 * gpr[29]=0x20 already live at IRQ entry — the poison was written inside a
 * compiled block before the next interrupt check. psx_check_interrupts_at
 * runs at every block boundary, so a valid->wild (op4) or wild->valid (op5)
 * transition here brackets the corrupting block: gpr10b carries the PREVIOUS
 * boundary's resume_pc = entry pc of the block that ran between the two
 * checks. sp<0x1000 is unambiguous (kernel sp=0x8548-class, stacks 0x8/0x1F).
 * op4 fires once per corruption episode; op5 catches a silent repair. */
static void swctx_sp_watch(CPUState* cpu, uint32_t resume_pc)
{
    static uint32_t s_prev_pc = 0;
    static uint32_t s_prev_sp = 0;
    uint32_t sp = cpu->gpr[29];
    int wild = (sp != 0u && sp < 0x1000u);
    int prev_wild = (s_prev_sp != 0u && s_prev_sp < 0x1000u);
    if (wild != prev_wild) {
        extern uint64_t s_frame_count;
        extern int      g_psx_dispatch_depth;
        PcCtxEntry* e = &g_swctx_ring[g_swctx_seq & (SWCTX_RING_CAP - 1u)];
        e->seq    = g_swctx_seq;
        e->cycle  = psx_get_cycle_count();
        e->frame  = (uint32_t)s_frame_count;
        e->op     = wild ? 4u : 5u;
        e->pc     = resume_pc;
        e->gpr10  = cpu->gpr[10];
        e->gpr10b = s_prev_pc;              /* block entry that ran the write */
        e->gpr4   = cpu->gpr[4];
        e->gpr16  = cpu->gpr[16];
        e->gpr31  = cpu->gpr[31];
        e->aux    = sp;
        e->tcb    = cpu->gpr[8];
        e->in_exc = (uint32_t)in_exception;
        e->depth  = (uint32_t)g_psx_dispatch_depth;
        g_swctx_seq++;
    }
    s_prev_pc = resume_pc;
    s_prev_sp = sp;
}

/* gp watch (f3117): $gp (gpr[28]) is 0x801BEEDC for the whole game thread
 * and 0 on kernel threads. Its only writers are CRT0 init, ctx restores
 * (OpenBIOS_full lw gp,<off>(ctx)), and kernel thread-init — no game code
 * or IRQ path zeroes it. A block boundary showing GAME-side pc with gp==0
 * therefore means a ctx restore loaded a ctx whose gp slot was saved as 0
 * (save ran while the thread was inside kernel/BIC context). gpr10 carries
 * gp itself, gpr10b the previous block-leader pc = the restore site.
 * Game text phys ~0x10000-0x1F0000; BIOS/kernel pc masks to 0x1FC0xxxx. */
static void swctx_gp_watch(CPUState* cpu, uint32_t resume_pc)
{
    static uint32_t s_prev_pc = 0;
    static uint32_t s_hits = 0;
    uint32_t phys = resume_pc & 0x1FFFFFFFu;
    int game_pc = (phys >= 0x10000u && phys < 0x1F0000u);
    /* frames <500 are boot/thread-spawn — gp=0 there is legitimate init
     * traffic (CD coroutine ctx@0x8D98 saves gp=0 by design). The f3117
     * poison is mid-game; skip boot so the cap survives to it. */
    extern uint64_t s_frame_count;
    if (cpu->gpr[28] == 0u && game_pc && s_hits < 400u &&
        (uint32_t)s_frame_count >= 500u) {
        extern int      g_psx_dispatch_depth;
        s_hits++;
        PcCtxEntry* e = &g_swctx_ring[g_swctx_seq & (SWCTX_RING_CAP - 1u)];
        e->seq    = g_swctx_seq;
        e->cycle  = psx_get_cycle_count();
        e->frame  = (uint32_t)s_frame_count;
        e->op     = 6u;
        e->pc     = resume_pc;
        e->gpr10  = cpu->gpr[28];              /* gp (always 0 here) */
        e->gpr10b = s_prev_pc;                 /* prev block-leader pc */
        e->gpr4   = cpu->gpr[4];
        e->gpr16  = cpu->gpr[16];
        e->gpr31  = cpu->gpr[31];
        e->aux    = cpu->gpr[29];
        e->tcb    = cpu->gpr[8];
        e->in_exc = (uint32_t)in_exception;
        e->depth  = (uint32_t)g_psx_dispatch_depth;
        g_swctx_seq++;
    }
    s_prev_pc = resume_pc;
}

/* T2 tripwire (BR2 :4742 register-poison): records EVERY resume/entry into
 * the two func_1FC06634 block leaders that feed `jalr ra,t2` @0xBFC0668C —
 *   0xBFC06674 = fall-through leader after `lw t2,0(a0)`@0xBFC06670
 *   0xBFC06684 = beq-taken merge that SKIPS the lw — t2 must arrive inside
 *                the restored register file (the poison delivery point).
 * site 1 = block-leader interrupt check, logged AFTER psx_check_interrupts
 *          returns so gpr[] is the post-IRQ-restore file the block will run
 *          with (a same-thread do_restore or deferred-switch restore inside
 *          the check is exactly what lands here).
 * site 2 = dispatch resume (scheduler TCB restore / guest RFE / bail unwind
 *          delivering cpu->pc=0xBFC06674|84 through psx_dispatch).
 * tag    = g_ctx_restore_tag — which restore path last committed gpr[].
 * suspicious flags t2 values that cannot be a jalr target; ALL hits are
 * recorded regardless, and the most recent suspicious hit is latched into
 * g_t2trip_susp_last so ring eviction cannot lose the poison specimen. */
#define T2TRIP_RING_CAP 256u
typedef struct T2TripEntry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t site;      /* 1=block-leader check resume, 2=dispatch resume */
    uint32_t pc;        /* resume pc as passed (0xBFC06674 / 0xBFC06684) */
    uint32_t gpr10;     /* t2 — the value jalr ra,t2 @0xBFC0668C consumes */
    uint32_t gpr4;      /* a0 — ctx pointer */
    uint32_t gpr16;     /* s0 */
    uint32_t gpr29;     /* sp */
    uint32_t gpr31;     /* ra */
    uint32_t tcb;       /* PCB[0] current TCB, 0 if unknown */
    uint32_t tag;       /* g_ctx_restore_tag: last restore mechanism */
    uint32_t ctx_gen;   /* g_tcb_ctx_gen low32 — materialization counter */
    uint32_t suspicious;/* consumed-reg value cannot be a plausible jump target */
    uint32_t in_exc;
    uint32_t depth;
    uint32_t gpr2;      /* v0 — deliverEvent's jalr-consumed reg */
    uint32_t consumed;  /* gpr index the site's jalr consumes: 10=t2 exec, 2=v0 deliverEvent */
    uint32_t gpr3;      /* v1 — game-side jalr-consumed reg (cd_read_step_cb, cd_mc_state_machine) */
    uint32_t cval;      /* cpu->gpr[consumed] — the exact value the site's jalr will consume */
} T2TripEntry;
T2TripEntry g_t2trip_ring[T2TRIP_RING_CAP];
uint64_t    g_t2trip_seq = 0;
T2TripEntry g_t2trip_susp_last;
uint32_t    g_t2trip_susp_count = 0;

/* wildtarget ring — every psx_check_interrupts_at whose resume_pc (the CPS
 * indirect-jump target) lands in a KNOWN-DATA region. resume_pc==jump target
 * for `cpu->pc = _jt; return` sites, so a data-region resume_pc is definition-
 * ally a wild indirect jump caught BEFORE dispatch (specimen :4762 f3174:
 * t0=0x80122DE8 "COUNTER" string ptr -> phys 0x00122DE8). cpu->pc at probe
 * time is the containing block-leader — identifies the consume site.
 * Region: SLES_017.22 EXE string pool phys 0x0011E800-0x00126170 (zero
 * generated coverage, verified). */
#define WILDTGT_RING_CAP 64u
typedef struct WildTgtEntry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t resume_pc;   /* the wild target as passed */
    uint32_t cpu_pc;      /* containing block leader at check time */
    uint32_t gpr8;        /* t0 — specimen consume reg */
    uint32_t gpr2;        /* v0 */
    uint32_t gpr10;       /* t2 */
    uint32_t gpr16;       /* s0 */
    uint32_t gpr31;       /* ra */
    uint32_t sp;
    uint32_t in_exc;
    uint32_t depth;
} WildTgtEntry;
WildTgtEntry g_wildtgt_ring[WILDTGT_RING_CAP];
uint64_t     g_wildtgt_seq = 0;
WildTgtEntry g_wildtgt_last;
uint32_t     g_wildtgt_count = 0;

int psx_wildtgt_is_data(uint32_t pc)
{
    /* BIOS window (0xBFC00000-0xBFFFFFFF) is always valid code. */
    if (pc >= 0xBFC00000u && pc < 0xC0000000u) return 0;
    uint32_t p = pc & 0x1FFFFFFFu;
    /* Past the 2MB RAM top — can never be a valid jump target. */
    if (p >= 0x00200000u) return 1;
    /* SLES_017.22 string pool (phys) — verified zero generated coverage. */
    return (p >= 0x0011E800u && p < 0x00126170u) ? 1 : 0;
}

void psx_wildtgt_note(CPUState* cpu, uint32_t resume_pc, uint32_t cpu_pc)
{
    extern uint64_t s_frame_count;
    extern int      g_psx_dispatch_depth;
    WildTgtEntry* e = &g_wildtgt_ring[g_wildtgt_seq & (WILDTGT_RING_CAP - 1u)];
    e->seq        = g_wildtgt_seq;
    e->cycle      = psx_get_cycle_count();
    e->frame      = (uint32_t)s_frame_count;
    e->resume_pc  = resume_pc;
    e->cpu_pc     = cpu_pc;
    e->gpr8       = cpu->gpr[8];
    e->gpr2       = cpu->gpr[2];
    e->gpr10      = cpu->gpr[10];
    e->gpr16      = cpu->gpr[16];
    e->gpr31      = cpu->gpr[31];
    e->sp         = cpu->gpr[29];
    e->in_exc     = (uint32_t)in_exception;
    e->depth      = (uint32_t)g_psx_dispatch_depth;
    g_wildtgt_seq++;
    g_wildtgt_count++;
    g_wildtgt_last = *e;
}

/* Returns the gpr index consumed by the site's jalr, or -1 if pc is not a
 * tripwire site. Sites:
 *   0xBFC06674/0xBFC06684 — exec leaders feeding `jalr ra,t2` (consumes gpr[10])
 *   0x000026C8 / 0xBFC206C8 — deliverEvent resume landing AFTER
 *     `lw v0,16(s0)`@0xBFC2068C, feeding `jalr ra,v0`@0xBFC206A0 (gpr[2])
 * Game-side (KSEG0 0x8019xxxx -> phys 0x0019xxxx) load->leader->jalr sites,
 * verified against generated/SLES_017.22_full_4{5,6}.c + game/recon_8019.c +
 * game/cd.c CPS ports. Each pc below is the BLOCK-LEADER resume argument to
 * psx_check_interrupts_at (or the CPS continuation re-entry through
 * psx_check_interrupts_dispatch_entry); the jalr sits inside that block:
 *   0x0019A9C0 cd_intc_dispatch   jalr ra,v0  (gpr[2])
 *   0x0019AEA8 cd_cb8_dispatch    jalr ra,v0  (gpr[2])
 *   0x0019B01C cd_cb7_run         jalr ra,v0  (gpr[2])
 *   0x00196A64 cd_result_wait_a   jalr *0x801BC84C via v0  (gpr[2]; jalr@0x80196A6C)
 *   0x00196A94 cd_result_wait_a   jalr *0x801BC848 via v0  (gpr[2]; jalr@0x80196A9C)
 *   0x00196CE4 cd_result_wait_b   jalr *0x801BC84C via v0  (gpr[2]; jalr@0x80196CEC)
 *   0x00196D14 cd_result_wait_b   jalr *0x801BC848 via v0  (gpr[2]; jalr@0x80196D1C)
 *   0x0019881C cd_read_step_cb    jalr ra,v1  (gpr[3])
 *   0x001988EC fn_80198838        jalr ra,v1  (gpr[3]; jalr@0x801988F0 mid-block,
 *                                 the leader is the real resume point)
 *   0x0019915C cd_dir_entry_fin.  jalr ra,a0  (gpr[4])
 *   0x0019996C cd_mc_state_machine jalr ra,v1 (gpr[3])
 *   0x00199A10 cd_mc_state_machine jalr ra,v1 (gpr[3])
 *   0x001A3E68 cd_cmd_state_commit  jalr via v0 (gpr[2]; full_50)
 *   0x001A40C0 cd_cmd_state_rx      jalr via v0 (gpr[2]; full_50)
 *   0x001A1880 op_flag_fn_check     jalr via v0 (gpr[2]; full_49)
 *   0x00002934 / 0x1FC20908 func_00002810 callgate resume -> `jalr ra,s1`
 *     @0xBFC20908 (gpr[17]; s1 = per-iteration lw @0xBFC208F8)
 *   0x0000294C / 0x1FC20920 func_00002810 callgate resume -> `jalr ra,s0`
 *     @0xBFC20920 (gpr[16]; s0 = per-iteration lw @0xBFC208FC)
 *   0x0018B098 / 0x0018B0F8 / 0x0018D43C / 0x0018D530 `jr t0` tail calls
 *     (gpr[8]; full_41/full_42 GTE region — specimen :4762 f3174 consumed
 *     t0=0x80122DE8 flag-name string ptr via one of these or a kernel
 *     interp site) */
static int t2trip_consumed_reg(uint32_t pc)
{
    uint32_t p = pc & 0x1FFFFFFFu;
    if (p == 0x1FC06674u || p == 0x1FC06684u) return 10;
    if (p == 0x000026C8u || p == 0x1FC206C8u) return 2;
    if (p == 0x00002934u || p == 0x1FC20908u) return 17; /* jalr ra,s1 */
    if (p == 0x0000294Cu || p == 0x1FC20920u) return 16; /* jalr ra,s0 */
    switch (p) {
        case 0x001A3E68u: case 0x001A40C0u: case 0x001A1880u:
        case 0x0019A9C0u: case 0x0019AEA8u: case 0x0019B01Cu:
        case 0x00196A64u: case 0x00196A94u:
        case 0x00196CE4u: case 0x00196D14u:
            return 2;   /* v0 */
        case 0x0019881Cu: case 0x001988ECu:
        case 0x0019996Cu: case 0x00199A10u:
            return 3;   /* v1 */
        case 0x0019915Cu:
            return 4;   /* a0 */
        case 0x0018B098u: case 0x0018B0F8u:
        case 0x0018D43Cu: case 0x0018D530u:
            return 8;   /* t0 — jr t0 tail calls (specimen :4762 f3174) */
        default:
            return -1;
    }
}
static int t2trip_pc_match(uint32_t pc)
{
    return t2trip_consumed_reg(pc) >= 0;
}

static int t2trip_suspicious_t2(uint32_t t2)
{
    /* Plausible jalr target: kseg0/kseg1 code+ROM (0x80000000-0xBFFFFFFF).
     * Everything below is phys/scratchpad/counter-class poison; the
     * 0x801FE000-0x80200000 kernel stack/record window is data even though
     * it sits inside kseg0. Conservative: only unambiguous non-targets. */
    if (t2 < 0x80000000u) return 1;
    if (t2 >= 0x801FE000u && t2 < 0x80200000u) return 1;
    /* SLES_017.22 EXE string pool: 0x8011E800-0x80126170 is pure data
     * (zero generated dispatch entries); a jump target landing here is
     * always wild (specimen :4762 f3174: t0=0x80122DE8 "COUNTER"). */
    if (t2 >= 0x8011E800u && t2 < 0x80126170u) return 1;
    return 0;
}

void psx_t2trip_probe(CPUState* cpu, uint32_t pc, uint32_t site)
{
    extern uint64_t s_frame_count;
    extern int      g_psx_dispatch_depth;
    extern uint32_t g_ctx_restore_tag;
    extern uint64_t g_tcb_ctx_gen;
    T2TripEntry* e = &g_t2trip_ring[g_t2trip_seq & (T2TRIP_RING_CAP - 1u)];
    int consumed = t2trip_consumed_reg(pc);
    uint32_t t2 = cpu->gpr[10];
    uint32_t consumed_val = cpu->gpr[consumed >= 0 ? (uint32_t)consumed : 10u];
    int susp = t2trip_suspicious_t2(consumed_val);
    /* PCB[0] current-TCB walk — same as the wild-TCB snapshot in traps.c. */
    uint32_t pcb = cpu->read_word(0x108u);
    uint32_t tcb = pcb ? cpu->read_word(pcb & 0x1FFFFFFFu) : 0u;
    e->seq        = g_t2trip_seq;
    e->cycle      = psx_get_cycle_count();
    e->frame      = (uint32_t)s_frame_count;
    e->site       = site;
    e->pc         = pc;
    e->gpr10      = t2;
    e->gpr4       = cpu->gpr[4];
    e->gpr16      = cpu->gpr[16];
    e->gpr29      = cpu->gpr[29];
    e->gpr31      = cpu->gpr[31];
    e->tcb        = tcb;
    e->tag        = g_ctx_restore_tag;
    e->ctx_gen    = (uint32_t)g_tcb_ctx_gen;
    e->suspicious = (uint32_t)susp;
    e->in_exc     = (uint32_t)in_exception;
    e->depth      = (uint32_t)g_psx_dispatch_depth;
    e->gpr2       = cpu->gpr[2];
    e->consumed   = (uint32_t)(consumed >= 0 ? consumed : 10);
    e->gpr3       = cpu->gpr[3];
    e->cval       = consumed_val;
    g_t2trip_seq++;
    if (susp) {
        g_t2trip_susp_count++;
        g_t2trip_susp_last = *e;
        g_t2trip_susp_last.seq = (uint64_t)g_t2trip_susp_count;
    }
}

/* gpr10-pos watch — block-boundary sampler for the versus-pos-class t2
 * (hi16 0x0300-0x0600, lo16 0x0800-0x2000, the observed wild shape).
 * emit_t2_ring exonerated call_guest4 (pos_count=0 over 3.2M dispatches);
 * this samples cpu->gpr[10] at EVERY psx_check_interrupts_at entry — the
 * value the just-retired block left live — so a versus soak names the
 * guest PC neighborhoods whose code produces pos-pair t2 values. Query
 * via debug cmd "gpr10pos_ring". */
#define GPR10POS_RING_CAP 256u
typedef struct Gpr10PosEntry {
    uint64_t seq;
    uint32_t frame;
    uint32_t pc;       /* resume_pc arg = next block leader */
    uint32_t gpr10;
    uint32_t site;     /* 1=_at, 2=dispatch_entry */
} Gpr10PosEntry;
Gpr10PosEntry g_gpr10pos_ring[GPR10POS_RING_CAP];
uint64_t      g_gpr10pos_seq = 0;
uint32_t      g_gpr10pos_count = 0;

static int gpr10pos_match(uint32_t v)
{
    uint32_t hi = v >> 16, lo = v & 0xFFFFu;
    return (hi >= 0x0300u && hi <= 0x0600u && lo >= 0x0800u && lo <= 0x2000u);
}

static void gpr10pos_note(CPUState *cpu, uint32_t pc, uint32_t site)
{
    extern uint64_t s_frame_count;
    uint32_t v = cpu->gpr[10];
    if (!gpr10pos_match(v)) return;
    Gpr10PosEntry *e = &g_gpr10pos_ring[g_gpr10pos_seq & (GPR10POS_RING_CAP - 1u)];
    e->seq   = g_gpr10pos_seq;
    e->frame = (uint32_t)s_frame_count;
    e->pc    = pc;
    e->gpr10 = v;
    e->site  = site;
    g_gpr10pos_seq++;
    g_gpr10pos_count++;
}

/* Plain-latch delivery detector (writer-A consumption-order probe).
 * psx_irq_arm_compiled_resume_pc latches s_compiled_interrupt_resume_pc
 * permanently; every psx_check_interrupts_at restores it to that armed
 * value on return. A plain psx_check_interrupts() — dispatch
 * return-boundary, overlay pump, call_guest return — that reaches delivery
 * therefore pairs the ARMED entry PC (or whatever prev the last _at
 * restored) with the CURRENT gpr[] image, which may have advanced many
 * blocks since the arm. Faithful HW would take the IRQ at the current PC
 * with current regs. This ring records every delivery where take_pc came
 * from s_compiled_interrupt_resume_pc with NO fresh resume PC carried by
 * this check (check_has_resume_pc==0) and no dirty safe PC — the exact
 * consumption-order signature. Query via debug cmd "plainlatch_ring". */
#define PLAINLATCH_RING_CAP 64u
typedef struct PlainLatchEntry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t take_pc;      /* s_compiled_interrupt_resume_pc used as EPC */
    uint32_t cpu_pc;       /* cpu->pc at delivery (often 0 host artifact) */
    uint32_t gpr10;
    uint32_t in_exc;
    uint32_t pump_site;    /* g_cosim_dirty_pump_site */
    uint32_t tag;          /* g_ctx_restore_tag */
} PlainLatchEntry;
PlainLatchEntry g_plainlatch_ring[PLAINLATCH_RING_CAP];
uint64_t        g_plainlatch_seq = 0;
uint32_t        g_plainlatch_count = 0;

static void plainlatch_note(CPUState *cpu, uint32_t take_pc)
{
    extern uint64_t s_frame_count;
    extern int      g_cosim_dirty_pump_site;
    extern uint32_t g_ctx_restore_tag;
    PlainLatchEntry *e = &g_plainlatch_ring[g_plainlatch_seq & (PLAINLATCH_RING_CAP - 1u)];
    e->seq      = g_plainlatch_seq;
    e->cycle    = psx_get_cycle_count();
    e->frame    = (uint32_t)s_frame_count;
    e->take_pc  = take_pc;
    e->cpu_pc   = cpu->pc;
    e->gpr10    = cpu->gpr[10];
    e->in_exc   = (uint32_t)in_exception;
    e->pump_site= (uint32_t)g_cosim_dirty_pump_site;
    e->tag      = g_ctx_restore_tag;
    g_plainlatch_seq++;
    g_plainlatch_count++;
}

/* Guest-cycle deadline: IRQ delivery is blocked while psx_get_cycle_count() is
 * below this. 0 = no cooldown active. Counted in guest cycles (not calls) so both
 * backends make the identical delivery decision — see the cooldown constants. */
static uint64_t post_exception_cooldown_until;

static uint32_t last_sio_seq_seen;
static uint64_t last_sio_progress_cycle;

#ifdef PSX_COSIM
#define COSIM_IRQ_RING_CAP 4096u
typedef struct {
    uint64_t seq;
    uint64_t cycle;
    uint32_t kind;
    uint32_t cpu_pc;
    uint32_t take_pc;
    uint32_t dirty_resume_pc;
    uint32_t compiled_resume_pc;
    uint32_t epc;
    uint32_t sr_before;
    uint32_t sr_after;
    uint32_t cause;
    uint32_t istat;
    uint32_t imask;
    uint32_t func;
    uint32_t block;
    uint32_t native;
    int32_t cooldown;
    int32_t dirty_site;
} CosimIrqEntry;
static CosimIrqEntry s_cosim_irq_ring[COSIM_IRQ_RING_CAP];
static uint64_t s_cosim_irq_seq;
extern int g_cosim_dirty_pump_site;
extern uint32_t g_debug_current_func_addr;
extern uint32_t cosim_last_block(void);
extern uint32_t overlay_loader_get_inprogress(void);

static void cosim_irq_note(CPUState *cpu,
                           uint32_t kind,
                           uint32_t take_pc,
                           uint32_t dirty_resume_pc,
                           uint32_t compiled_resume_pc,
                           uint32_t sr_before)
{
    CosimIrqEntry *e = &s_cosim_irq_ring[s_cosim_irq_seq & (COSIM_IRQ_RING_CAP - 1u)];
    e->seq = s_cosim_irq_seq++;
    e->cycle = psx_get_cycle_count();
    e->kind = kind;
    e->cpu_pc = cpu ? cpu->pc : 0;
    e->take_pc = take_pc;
    e->dirty_resume_pc = dirty_resume_pc;
    e->compiled_resume_pc = compiled_resume_pc;
    e->epc = cpu ? cpu->cop0[COP0_EPC] : 0;
    e->sr_before = sr_before;
    e->sr_after = cpu ? cpu->cop0[COP0_SR] : 0;
    e->cause = cpu ? cpu->cop0[COP0_CAUSE] : 0;
    e->istat = i_stat;
    e->imask = i_mask;
    e->func = g_debug_current_func_addr;
    e->block = cosim_last_block();
    e->native = overlay_loader_get_inprogress();
    {   /* remaining cooldown cycles (0 = inactive) for the cosim ring display */
        uint64_t now = psx_get_cycle_count();
        e->cooldown = (post_exception_cooldown_until > now)
                    ? (int32_t)(post_exception_cooldown_until - now) : 0;
    }
    e->dirty_site = g_cosim_dirty_pump_site;
}

void interrupts_cosim_irq_dump(char *out, int cap)
{
    if (!out || cap <= 0) return;
    char *p = out;
    size_t rem = (size_t)cap;
    uint64_t total = s_cosim_irq_seq < COSIM_IRQ_RING_CAP ? s_cosim_irq_seq : COSIM_IRQ_RING_CAP;
    uint64_t count = total;
    if (count > 16u) count = 16u;
    int w = snprintf(p, rem, "irqtrace count %llu",
                     (unsigned long long)count);
    if (w < 0 || (size_t)w >= rem) { out[cap - 1] = 0; return; }
    p += w; rem -= (size_t)w;
    for (uint64_t i = 0; i < count && rem > 1; i++) {
        uint64_t seq = s_cosim_irq_seq - count + i;
        CosimIrqEntry *e = &s_cosim_irq_ring[seq & (COSIM_IRQ_RING_CAP - 1u)];
        w = snprintf(p, rem,
                     " ; seq %llu kind %u cyc %llu pc %08x take %08x dirty %08x compiled %08x epc %08x sr0 %08x sr1 %08x cause %08x istat %08x imask %08x func %08x block %08x native %08x cool %d site %d",
                     (unsigned long long)e->seq,
                     e->kind,
                     (unsigned long long)e->cycle,
                     e->cpu_pc, e->take_pc, e->dirty_resume_pc,
                     e->compiled_resume_pc, e->epc, e->sr_before,
                     e->sr_after, e->cause, e->istat, e->imask,
                     e->func, e->block, e->native,
                     e->cooldown, e->dirty_site);
        if (w < 0 || (size_t)w >= rem) { break; }
        p += w; rem -= (size_t)w;
    }
    w = snprintf(p, rem, " | deliveries");
    if (w >= 0 && (size_t)w < rem) { p += w; rem -= (size_t)w; }
    uint64_t emitted = 0;
    for (uint64_t scanned = 0; scanned < total && emitted < 16u && rem > 1; scanned++) {
        uint64_t seq = s_cosim_irq_seq - 1u - scanned;
        CosimIrqEntry *e = &s_cosim_irq_ring[seq & (COSIM_IRQ_RING_CAP - 1u)];
        if (e->kind != 1u) continue;
        w = snprintf(p, rem,
                     " ; seq %llu cyc %llu pc %08x take %08x dirty %08x compiled %08x epc %08x sr0 %08x sr1 %08x cause %08x istat %08x imask %08x func %08x block %08x native %08x cool %d site %d",
                     (unsigned long long)e->seq,
                     (unsigned long long)e->cycle,
                     e->cpu_pc, e->take_pc, e->dirty_resume_pc,
                     e->compiled_resume_pc, e->epc, e->sr_before,
                     e->sr_after, e->cause, e->istat, e->imask,
                     e->func, e->block, e->native,
                     e->cooldown, e->dirty_site);
        if (w < 0 || (size_t)w >= rem) { break; }
        p += w; rem -= (size_t)w;
        emitted++;
    }
    uint64_t latest_delivery = UINT64_MAX;
    for (uint64_t scanned = 0; scanned < total; scanned++) {
        uint64_t seq = s_cosim_irq_seq - 1u - scanned;
        CosimIrqEntry *e = &s_cosim_irq_ring[seq & (COSIM_IRQ_RING_CAP - 1u)];
        if (e->kind == 1u) { latest_delivery = e->seq; break; }
    }
    if (latest_delivery != UINT64_MAX && rem > 1) {
        w = snprintf(p, rem, " | pre_delivery");
        if (w >= 0 && (size_t)w < rem) { p += w; rem -= (size_t)w; }
        uint64_t first = (latest_delivery >= 15u) ? (latest_delivery - 15u) : 0u;
        for (uint64_t seq = first; seq <= latest_delivery && rem > 1; seq++) {
            CosimIrqEntry *e = &s_cosim_irq_ring[seq & (COSIM_IRQ_RING_CAP - 1u)];
            w = snprintf(p, rem,
                         " ; seq %llu kind %u cyc %llu pc %08x take %08x dirty %08x compiled %08x epc %08x sr0 %08x sr1 %08x cause %08x istat %08x imask %08x func %08x block %08x native %08x cool %d site %d",
                         (unsigned long long)e->seq,
                         e->kind,
                         (unsigned long long)e->cycle,
                         e->cpu_pc, e->take_pc, e->dirty_resume_pc,
                         e->compiled_resume_pc, e->epc, e->sr_before,
                         e->sr_after, e->cause, e->istat, e->imask,
                         e->func, e->block, e->native,
                         e->cooldown, e->dirty_site);
            if (w < 0 || (size_t)w >= rem) { break; }
            p += w; rem -= (size_t)w;
        }
    }
    if (rem >= 2) {
        p[0] = '\n';
        p[1] = 0;
    } else if (cap == 1) {
        out[0] = 0;
    } else {
        out[cap - 2] = '\n';
        out[cap - 1] = 0;
    }
}
#endif

/* Track the last guest cycle where the SIO seq advanced. */
static void note_sio_progress_cycle(void) {
    uint32_t cur_sio_seq = sio_get_seq();
    if (cur_sio_seq != last_sio_seq_seen) {
        last_sio_seq_seen = cur_sio_seq;
        last_sio_progress_cycle = psx_get_cycle_count();
    }
}

/* Defer VBlank while a memory-card protocol is mid-transfer and SIO
 * made progress within VBLANK_DEFER_STALE_CYCLES. */
static int should_defer_vblank_for_sio(void) {
    if (!sio_card_protocol_active()) return 0;
    uint64_t now = psx_get_cycle_count();
    uint64_t since_progress = now >= last_sio_progress_cycle
                            ? now - last_sio_progress_cycle
                            : 0;
    return since_progress < VBLANK_DEFER_STALE_CYCLES;
}

/* ---- Mid-dispatch audio pump -------------------------------------------
 *
 * The SPU is autonomous on real hardware: it keeps consuming samples and
 * advancing voice positions while the CPU busy-waits. Our audio pump is driven
 * from the main loop between presented frames, so a guest busy-wait that never
 * completes a frame starves it and freezes SPU time. That is self-deadlocking
 * for any game that waits on an SPU-generated condition — the SPU IRQ it waits
 * for needs SPU time to advance, and SPU time only advances when the wait ends.
 *
 * The VBlank edge is the right place to also pump because it is derived from
 * the guest cycle counter, not from host presentation, so it keeps firing
 * through such a wait. The pump itself is guest-cycle-budgeted (it renders
 * elapsed_cycles/768 frames and carries the remainder), so pumping from both
 * here and the main loop produces the same total sample count — the second
 * caller simply finds little or no debt outstanding. Both callers are the main
 * loop thread, so this is not concurrent with the SDL audio callback, which
 * only drains an already-filled ring.
 *
 * Called at the END of the edge so the VBlank's own IRQ raise and ring records
 * complete first: the pump can itself raise an SPU IRQ, and that should land
 * after the VBlank edge it followed rather than interleaved into it.
 *
 * From PR #102 by Alexandros Mandravillis. */
static void (*s_midframe_audio_pump)(void);

/* First-divergence telemetry for the per-sample SPU scheduler. */
uint64_t g_spu_sample_deadline_queries;
uint64_t g_spu_sample_service_checks;
uint64_t g_spu_sample_service_pumps;
uint64_t g_spu_sample_raw_boundaries;
uint64_t g_spu_sample_deferred_mismatches;
uint64_t g_spu_sample_enabled_queries;
uint64_t g_spu_sample_enabled_services;
uint32_t g_spu_sample_last_query_phase;
uint32_t g_spu_sample_last_query_delta;
uint32_t g_spu_sample_last_service_phase;
uint64_t g_spu_sample_mode_rejects;
uint64_t g_spu_sample_pump_null_rejects;
uint64_t g_spu_sample_ctrl_rejects;

/* Register the mid-frame audio pump called on VBlank edges + SPU
 * sample boundaries (keeps SPU time flowing through guest busy-waits). */
void psx_set_midframe_audio_pump(void (*fn)(void)) { s_midframe_audio_pump = fn; }

/* While SPU IRQ9 is enabled, expose each 44.1-kHz sample as a device deadline
 * so guest code can acknowledge and re-arm an IRQ-address hit before the next
 * sample. Rendering a whole VBlank's accumulated samples as one chunk collapses
 * multiple hardware IRQ edges into one latch, slowing IRQ-driven audio engines
 * and blocking cutscene synchronization. Keep an explicit opt-out for bisecting
 * old captures; faithful per-sample scheduling is the production default. */
/* Cached PSX_SPU_SAMPLE_EVENTS gate (default on). */
static int spu_sample_event_mode(void) {
    static int enabled = -1;
    if (enabled < 0) {
        const char *e = getenv("PSX_SPU_SAMPLE_EVENTS");
        enabled = (!e || !*e || strcmp(e, "0") != 0) ? 1 : 0;
    }
    return enabled;
}

/* Cycles to the next 768-cycle SPU sample boundary (UINT32_MAX when
 * disabled/gated off) — feeds the device deadline scheduler. */
uint32_t psx_spu_sample_event_cycles_to_next(void) {
    g_spu_sample_deadline_queries++;
    if (!spu_sample_event_mode()) {
        g_spu_sample_mode_rejects++;
        return UINT32_MAX;
    }
    if (!s_midframe_audio_pump) {
        g_spu_sample_pump_null_rejects++;
        return UINT32_MAX;
    }
    /* Gate on SPUCNT alone — this runs on every deadline recompute, and the
     * full SpuGlobalState snapshot here dominated the emu thread under an
     * MMIO-polling guest loop (Capcom FMV, gdb-sampled 2026-09-01). */
    if ((spu_ctrl_read() & 0x0040u) == 0) {
        g_spu_sample_ctrl_rejects++;
        return UINT32_MAX;
    }
    g_spu_sample_enabled_queries++;

    /* The PS1 CPU/SPU ratio is exactly 768 CPU cycles per 44.1-kHz sample.
     * Cycle zero is the common hardware epoch; a value exactly on a sample
     * boundary names the following event, not an already-serviced event. */
    const uint32_t phase = (uint32_t)(psx_get_cycle_count() % 768u);
    const uint32_t delta = phase ? (768u - phase) : 768u;
    g_spu_sample_last_query_phase = phase;
    g_spu_sample_last_query_delta = delta;
    return delta;
}

/* Pump the audio callback when the cycle count lands on a sample
 * boundary with SPU IRQ9 enabled. */
void psx_spu_sample_event_service(void) {
    g_spu_sample_service_checks++;
    if (!spu_sample_event_mode() || !s_midframe_audio_pump)
        return;
    /* SPUCNT alone — same hot-gate rationale as the deadline query above. */
    const uint16_t ctrl = spu_ctrl_read();
    if ((ctrl & 0x0040u) != 0) {
        g_spu_sample_enabled_services++;
        g_spu_sample_last_service_phase = (uint32_t)(psx_cycle_count % 768u);
    }
    if ((psx_cycle_count % 768u) == 0) {
        g_spu_sample_raw_boundaries++;
        if ((psx_get_cycle_count() % 768u) != 0)
            g_spu_sample_deferred_mismatches++;
    }
    if ((ctrl & 0x0040u) != 0 &&
        (psx_get_cycle_count() % 768u) == 0) {
        g_spu_sample_service_pumps++;
        s_midframe_audio_pump();
    }
}

/* Fire one VBlank: advance period, DEQ/ENQ ring, raise IRQ2, tick
 * timers/CDROM/LCF, run the mid-frame audio pump. */
static void fire_vblank_edge(void) {
    /* Subtract one VBlank period rather than reset to 0 so cycle overshoot
     * carries forward. Prevents long-running blocks from rounding multiple
     * VBlanks together. The period is the rational CRTC-derived value
     * (s_vblank_cur_period); after consuming it, advance the Bresenham
     * carry so floor+1 periods land on the correct frames. */
    vblank_period_ensure();
    cycles_since_vblank -= s_vblank_cur_period;
    s_vblank_cur_period = vblank_period_next();
    dispatch_count = 0;
    /* DEQUEUE: this VBlank fired. ENQUEUE: next VBlank scheduled one period out. */
    event_ring_record_aux(EV_DEQ, (uint8_t)SRC_VBLANK,
                          (uint32_t)psx_get_cycle_count());
    event_ring_record_aux(EV_ENQ, (uint8_t)SRC_VBLANK,
                          (uint32_t)(psx_get_cycle_count() + s_vblank_cur_period));
    psx_irq_raise(IRQ_VBLANK, 0);
    g_vblank_raise_count++;
    event_ring_record(EV_ISTAT_RAISE, IRQ_VBLANK);
    gpu_vblank_tick();  /* Toggle LCF (GPUSTAT bit 31) */
#ifndef PSX_ENABLE_BLOCK_CYCLES
    timers_tick(33868); /* ~1 NTSC frame worth of cycles */
    cdrom_tick();      /* Process pending CDROM responses */
#endif
    /* Keep SPU time flowing across guest busy-waits (see comment above). */
    if (s_midframe_audio_pump) s_midframe_audio_pump();
}

/* Fire every VBlank edge whose period has elapsed (SIO-deferred). */
void interrupts_service_scheduled_events(void) {
    note_sio_progress_cycle();
    if (in_exception) return;
    vblank_period_ensure();
    while (cycles_since_vblank >= s_vblank_cur_period) {
        if (should_defer_vblank_for_sio()) return;
        fire_vblank_edge();
    }
}

/* Guest cycles until the next VBlank edge (0 if due now). */
uint32_t interrupts_cycles_to_vblank(void) {
    vblank_period_ensure();
    if (cycles_since_vblank >= s_vblank_cur_period) return 0;
    return s_vblank_cur_period - cycles_since_vblank;
}

/* Guest cycles elapsed since the last VBlank edge. */
uint32_t interrupts_get_cycles_since_vblank(void) {
    return cycles_since_vblank;
}

/* Set the since-VBlank counter (savestate/netplay sync). */
void interrupts_set_cycles_since_vblank(uint32_t v) {
    cycles_since_vblank = v;
}

/* Advance the interrupt clock and service due VBlank edges. */
void interrupts_advance_cycles(uint32_t cycles) {
    cycles_since_vblank += cycles;
    interrupts_service_scheduled_events();
}

/* Diagnostic: total times the exception handler was entered (in_exception
 * transitioned 0->1).  Diff this between two snapshots to measure handler
 * dispatch rate. */
static uint64_t exception_entries_total;

/* Diagnostic: psx_check_interrupts called while already in_exception (the
 * `return` path at line ~159).  Real hardware can't double-fault into the
 * same handler; on our model this should stay near zero — non-zero means
 * something is calling psx_check_interrupts from inside the recompiled
 * exception handler tree. */
static uint64_t exception_reentry_blocks;
/* Nested-exception depth (0 = not in exception). in_exception stays the
 * boolean the rest of the runtime reads; this tracks how deep the
 * synchronous-handler recursion is so the nested-delivery path (hardware
 * IEc-re-enabled semantics, see the gate below) can cap host-stack use. */
static int exception_nest_depth;
/* Nested-delivery gate veto attribution (freeze_check). One counter per guard
 * in the refinement gate below; first-true-wins ordering matches the gate. */
uint64_t g_nestgate_depth, g_nestgate_rfepend, g_nestgate_escreason, g_nestgate_iec;

/* After the exception handler returns, suppress the next interrupt delivery
 * to give the interrupted code at least one block of execution — matching
 * real hardware where at least one instruction runs after RFE before the
 * pending interrupt can re-fire.  Without this, unhandled interrupts cause
 * a livelock: the handler runs, doesn't clear I_STAT, returns, and the
 * very next psx_check_interrupts re-enters immediately. */
/* IRQ raise/deliver/ack telemetry (Tomba 2 exception-reentry-storm diagnosis).
 * Always-on, surfaced in the freeze heartbeat. Distinguishes:
 *   raise≈deliver≈ack≈1/frame  → healthy
 *   deliver≫ack                → handler runs but doesn't clear i_stat (re-delivered)
 *   raise≫1/frame              → something keeps RE-RAISING the bit (cycle/condition bug)
 * g_vblank_ack_count is incremented in memory.c at the I_STAT write that clears
 * the VBLANK bit. The others are incremented here. */
uint64_t g_vblank_raise_count   = 0;  /* bit0 set at the cycle-paced raise site */
uint64_t g_vblank_deliver_count = 0;  /* VBLANK delivered to the guest (exception taken) */
uint64_t g_irq_deliver_count    = 0;  /* ANY hardware interrupt delivered */
uint64_t g_cdrom_deliver_count  = 0;  /* CD IRQ (IRQ_CDROM) delivered to the guest — FMV dispatch probe */
extern uint64_t g_vblank_ack_count;   /* defined in memory.c */

/* Blocks of guaranteed main-code forward progress imposed after a CLAIMED
 * non-SIO interrupt (DMA/VBLANK/timer/...). With cooldown 0 (the prior blanket
 * policy, commit 6d2cb65) the block leader at the interrupted PC re-takes the
 * exception before the block body executes, so under a fast-disc DMA flood the
 * main code is pinned at one PC forever (reentry-storm freeze). A few blocks
 * guarantee the interrupted block — and the field loop — advance between
 * deliveries. SIO is exempt (card reads need immediate back-to-back IRQs).
 *
 * FAITHFULNESS (MMX5 cp-3259 fork, 2026-07-04): the cooldown window is counted
 * in GUEST CYCLES, not psx_check_interrupts CALLS. A call is a backend-dependent
 * unit — the compiled path checks at block edges, the dirty-RAM interp checks
 * per-instruction, and compiled has extra check sites (e.g. at a `jr ra` return
 * transition) the interp lacks. A per-call countdown therefore reached zero at a
 * DIFFERENT guest cycle in each backend → IRQ delivered at a different cycle/EPC
 * → the two backends forked (cosim first-divergence cp 3259 @ cyc ~213.5M). Guest
 * cycles are advanced identically by both backends (shared cycle-cost model, ruler-
 * validated), so a guest-cycle deadline makes the delivery decision backend-
 * independent. Magnitudes below preserve the old behavior's breathing room: the
 * claimed window ~= the old "8 blocks", the unclaimed ~= the old "500 blocks"
 * (a compiled block edge ~= one psx_check_interrupts call ~= ~15 guest cycles). */
#define POST_EXC_CLAIMED_COOLDOWN_CYCLES   128u   /* claimed non-SIO: a few blocks */
#define POST_EXC_UNCLAIMED_COOLDOWN_CYCLES 8192u  /* unclaimed: generous boot window */

/* setjmp target for ReturnFromException during handler dispatch.
 *
 * IMPORTANT: longjmp(exception_jmpbuf, ...) MUST execute on the same
 * Windows fiber that called setjmp; otherwise RSP is restored to that
 * fiber's stack while the OS still tracks a different fiber as current,
 * corrupting fiber state and eventually deadlocking SwitchToFiber.
 *
 * s_exception_owner_fiber records which fiber called setjmp. If a
 * longjmp request originates on a different fiber, the caller must:
 *   (1) set s_pending_exception_longjmp = code
 *   (2) SwitchToFiber back to s_exception_owner_fiber
 * That fiber's wrapped SwitchToFiber call will observe the flag on
 * return and execute the longjmp on the correct stack. */
jmp_buf exception_jmpbuf;  /* non-static so traps.c can deferred-longjmp */
/* Monotonic epoch of the exception setjmp frame: bumped each time the setjmp
 * loop is (re)armed at exception entry. Lets an observer holding a frame on
 * the C stack (the overlay shadow-diff, run_shadow_diff) decide whether a
 * longjmp targets a frame BELOW it (armed before it — the unwind escapes its
 * frame and skips its epilogue) or a frame armed after it (contained). The
 * single global exception_jmpbuf always holds the latest-armed frame, so the
 * current epoch identifies every longjmp's target. */
uint64_t g_exc_setjmp_epoch = 0;
/* Epoch of the live exception setjmp frame (longjmp-target identity). */
uint64_t psx_exception_setjmp_epoch(void) { return g_exc_setjmp_epoch; }
/* The fiber that owns the current exception setjmp. A longjmp must run on
 * that same fiber/stack, so a non-owner defers by switching back to it
 * first (see deferred_exception_longjmp). Used on all platforms now that
 * the thread scheduler is fiber-based everywhere. */
void* g_exception_owner_fiber = NULL;
int   g_pending_exception_longjmp = 0;
extern int g_psx_dispatch_depth;

/* Liveness token paired with exception_jmpbuf. A jmp_buf is a valid longjmp
 * target ONLY while the setjmp frame that filled it is still on a live host
 * stack. psx_check_interrupts arms exception_jmpbuf once per delivery and
 * that frame dies when the activation returns — but the jmp_buf BYTES stay
 * in the global afterwards (the epilogue memcpy restores whatever was there
 * before arming: dead content for an outermost delivery). Without this token
 * a late deferred_exception_longjmp / traps.c pending-honor /
 * psx_rfe_escape_check could resurrect that dead frame: stale SP plus stale
 * callee-saved x19-x28 (the -O2 compiler legitimately parks globals/ring
 * bases in those registers across the setjmp), delivering a foreign register
 * file into game code and poisoning TCB saved-PC slots (the frame-1899
 * battle_intro_flow crash / cpu.pc=0 RestoreState wedge).
 *
 * s_exc_jmpbuf_live is saved/restored in lockstep with the jmp_buf memcpy
 * pair in psx_check_interrupts, so it always describes the frame the CURRENT
 * exception_jmpbuf content belongs to: 1 = live setjmp frame on some host
 * stack, 0 = bytes are stale and MUST NOT be longjmp'd to. s_exc_jmpbuf_tag
 * is a unique arm id for diagnostics/ABA. */
static int      s_exc_jmpbuf_live   = 0;
static uint64_t s_exc_jmpbuf_tag    = 0;
static uint64_t s_exc_jmpbuf_armseq = 0;
/* Stale-longjmp refusals: incremented when an escape was requested against a
 * dead exception_jmpbuf frame (the faithful action is to let dispatch
 * continue — the RFE/RestoreState already committed cpu->pc/GPRs and there
 * is no handler call tree left to unwind). */
uint64_t g_stale_exc_longjmp        = 0;
/* Nonzero while exception_jmpbuf describes a live setjmp frame. */
int      psx_exception_jmpbuf_live(void) { return s_exc_jmpbuf_live; }
uint64_t psx_exception_jmpbuf_tag(void)  { return s_exc_jmpbuf_tag; }

/* Set by psx_check_interrupts_at while a compiled block-leader interrupt check
 * is in progress. If the delivered handler later RFEs to the sentinel outside
 * the synchronous host window, dirty_ram_dispatch can resume at this guest PC
 * instead of treating the sentinel as pc=0 termination. */
static uint32_t s_compiled_interrupt_resume_pc = 0;
/* Hole B provenance flag: 1 only while a psx_check_interrupts_run()
 * activation entered via psx_check_interrupts_at() (an explicit guest
 * resume-PC argument) is in progress; 0 for a plain psx_check_interrupts()
 * call (compiled dispatch return-boundary with stop_addr==0, overlay pump,
 * or any site that did not commit a resume PC for THIS check).
 * psx_check_interrupts_at() sets it before its inner check;
 * psx_check_interrupts_run() snapshots and clears it at entry so each
 * nested activation sees only its own provenance — an enclosing _at
 * frame's flag must NOT leak into plain checks made inside the handler
 * window it dispatched. */
static int s_check_carries_resume_pc = 0;
/* Nested-delivery veto counter: in_exception check with NO valid resume
 * context (plain check, no dirty committed PC) — delivery deferred to the
 * next real block-leader check. */
uint64_t g_nestgate_noctx = 0;
static uint32_t s_last_interrupt_check_pc = 0;
static uint64_t s_last_interrupt_check_cycle = UINT64_MAX;
/* Poll-throttle counter for fast IRQ paths — host-only; must not survive
 * rewind or load#N can hit the 16K poll edge at a different guest point. */
static uint32_t s_fast_maintenance = 0;

/* Guest PC of the most recent interrupt-check call. */
uint32_t psx_last_irq_check_pc(void) { return s_last_interrupt_check_pc; }
/* Resume PC latched by the compiled IRQ-delivery path. */
uint32_t psx_compiled_irq_resume_pc(void) { return s_compiled_interrupt_resume_pc; }
/* Guest cycle of the most recent interrupt check. */
uint64_t psx_last_irq_check_cycle(void) { return s_last_interrupt_check_cycle; }
/* Total psx_check_interrupts invocations. */
uint64_t psx_interrupt_total_checks(void) { return total_checks; }
/* Fast-path IRQ maintenance counter (host-only diagnostic). */
uint32_t psx_interrupt_fast_maintenance(void) { return s_fast_maintenance; }
int psx_irq_resume_context_snapshot_site(void)
{
    return g_cosim_dirty_pump_site;
}

uint32_t psx_irq_resume_context_snapshot_pc(void)
{
    return g_dirty_safe_resume_pc;
}

int psx_irq_resume_context_snapshot_safe_at(uint32_t resume_pc)
{
    if (g_cosim_dirty_pump_site == 0)
        return 1;

    /* Dirty interpreter pump sites are IRQ-precise, but only a subset are
     * whole-machine snapshot-safe: the interpreted instruction stream has fully
     * retired into CPUState, no host call unit is active, and the published
     * dirty resume PC is the same PC the caller intends to serialize. Keep
     * call-return and precise-IRQ pump sites rejected; those are the contexts
     * that can pair a plausible resume PC with stale nested-call registers. */
    extern int g_call_unit_depth;
    if (in_exception || g_call_unit_depth != 0 || g_psx_dispatch_depth > 1)
        return 0;
    if (resume_pc == 0u || (resume_pc & 3u) != 0u)
        return 0;
    if (g_dirty_safe_resume_pc == 0u ||
        ((g_dirty_safe_resume_pc ^ resume_pc) & 0x1FFFFFFFu) != 0u)
        return 0;
    switch (g_cosim_dirty_pump_site) {
    case 1: /* transfer surface: target PC is materialized in CPUState */
    case 2: /* stop_addr reached: straight-line dirty flow fully retired */
    case 3: /* left dirty page: next dispatch PC is materialized */
    case 4: /* interpreter guard-yield: CPUState PC was flushed */
    case 6: /* public dirty dispatch pump after handled block */
        return 1;
    default:
        return 0;
    }
}

int psx_irq_resume_context_snapshot_safe(void)
{
    return psx_irq_resume_context_snapshot_safe_at(g_dirty_safe_resume_pc);
}

void psx_irq_clear_resume_latches(void)
{
    s_compiled_interrupt_resume_pc = 0;
    s_last_interrupt_check_pc = 0;
    s_last_interrupt_check_cycle = UINT64_MAX;
    /* Dirty-RAM pump latches are resume latches too: a pump boundary arms
     * g_dirty_safe_resume_pc/g_cosim_dirty_pump_site around its interrupt
     * check and expects them cleared on teardown. Every prior caller that
     * needed them zeroed manually beside this call — fold them in so a
     * future "clear all" caller can't leave a stale dirty pair behind. */
    g_dirty_safe_resume_pc = 0;
    g_cosim_dirty_pump_site = 0;
}

/* Publish the known resume PC before the first post-load / flush_resume
 * dispatch. interrupts_resync zeros the latches; a sticky I_STAT.VBlank can
 * then deliver with take_pc=0 → LEGACY_SENTINEL / same_thr=0 and fork peers
 * (MotK loading-screen tip+1 @1480, Win irqctx reason=3 epc=sentinel). */
void psx_irq_arm_compiled_resume_pc(uint32_t pc)
{
    if (pc == 0u || (pc & 3u) != 0u)
        return;
    s_compiled_interrupt_resume_pc = pc;
    s_last_interrupt_check_pc = pc;
}

/* Deferred cooperative thread switch from nested exception delivery.
 *
 * A genuine in-exception ChangeThread (kind-30, escape site below) must be
 * honored at the OUTERMOST dispatch boundary, never mid-nested-host-dispatch.
 * Only at the outermost boundary is the outgoing thread's guest state fully
 * materialized in CPUState (its true block PC is live, GPRs current); nested
 * inside a call unit / dirty pump the PC lives only in the resume-PC latch,
 * which desyncs from the live GPRs when the IRQ was taken deep inside a nested
 * call (the async-poll callback), so switching there saves a poisoned context
 * (latched PC ahead of the callback's registers) → the resumed thread dispatches
 * a jumptable with a smeared index → misaligned DISPATCH FATAL. When a switch is
 * detected nested, we record it here, let the outgoing thread resume
 * transparently, and honor it at the next outermost block-leader boundary (top
 * of psx_check_interrupts) where the thread can be re-saved cleanly. */
static int      s_defer_switch_pending = 0;
static uint32_t s_defer_switch_target  = 0;  /* TCB PCB[0] should name after the switch */
static uint32_t s_defer_switch_from    = 0;  /* the interrupted thread to re-save cleanly */

/* Drop a pending deferred cooperative switch whose context was abandoned by
 * a scheduler escape (traps.c landing). The from/to TCB pair may name
 * since-freed contexts; honoring it later pairs live GPRs with a stale
 * target. Only called on unwind landings — never on the honor path itself
 * (which clears s_defer_switch_pending before longjmp). */
void psx_irq_clear_defer_switch(void)
{
    s_defer_switch_pending = 0;
    s_defer_switch_target  = 0;
    s_defer_switch_from    = 0;
}

/* A/B toggle: PSX_DEFER_SWITCH=0 forces the legacy immediate-switch behavior
 * (longjmp the instant a mid-exception ChangeThread is detected, regardless of
 * nesting) so the deferred-switch fix can be compared against the baseline
 * without a rebuild. Default ON (config [runtime] defer_switch via
 * psx_defer_switch_set_default; env wins). Latched at first query. */
static int s_defer_switch_default = 1;

void psx_defer_switch_set_default(int on)
{
    s_defer_switch_default = on ? 1 : 0;
}

/* Cached PSX_DEFER_SWITCH gate (default on). */
static int defer_switch_enabled(void) {
    static int s = -1;
    if (s < 0) { const char *e = getenv("PSX_DEFER_SWITCH");
                 s = (e && e[0]) ? ((e[0] == '0') ? 0 : 1) : s_defer_switch_default; }
    return s;
}

/* Compare PCs ignoring the KSEG mirror bit. */
static int same_guest_pc(uint32_t a, uint32_t b) {
    return (((a ^ b) & 0x1FFFFFFFu) == 0);
}

/* True while executing inside the exception handler. */
int psx_get_in_exception(void) { return in_exception; }

/* Bare-exception window (audit c6953b46, Option B+): active while inside a
 * synchronous exception handler (in_exception) OR while the traps.c default
 * syscall path's bare window is open. Host-escape surfaces gate on this so
 * they defer for the whole span. */
int psx_exc_window_active(void) {
    return in_exception || g_exc_window_depth > 0;
}

void psx_exc_window_enter(void) { g_exc_window_depth++; }

void psx_exc_window_exit(void) {
    if (g_exc_window_depth > 0) g_exc_window_depth--;
}

/* Stack-abandoning escapes (scheduler longjmp, savestate/session reset)
 * skip the matching psx_exc_window_exit on the abandoned frame — reset the
 * depth outright. Only valid at a landing that has unwound every frame that
 * could hold an open window. */
void psx_exc_window_reset(void) { g_exc_window_depth = 0; }

/* Co-sim (COSIM_ORACLE.md): fold the GENUINE guest-timing interrupt statics into the
 * state hash. Deliberately EXCLUDES total_checks / dispatch_count / post_exception_
 * cooldown / s_compiled_interrupt_resume_pc — those are counted in psx_check_interrupts
 * CALLS or are backend-internal, so they legitimately differ between the compiled and
 * interp backends by call frequency and would be a false first-divergence. The one
 * quantity that is a real guest-cycle timing value is cycles_since_vblank (drives the
 * VBLANK deadline); in_exception mirrors the architectural handler-active state. */
/* Fold genuine guest-timing IRQ state into the co-sim state hash. */
uint64_t interrupts_cosim_hash(uint64_t h) {
    const uint64_t P = 1099511628211ULL;
    uint32_t v = cycles_since_vblank;
    for (int i = 0; i < 4; i++) { h ^= (uint8_t)(v >> (i*8)); h *= P; }
    uint64_t sp = last_sio_progress_cycle;
    for (int i = 0; i < 8; i++) { h ^= (uint8_t)(sp >> (i*8)); h *= P; }
    h ^= (uint8_t)in_exception; h *= P;
    return h;
}
/* Co-sim field dump: expose the exact irqctl-timing fields so a divergence can be
 * field-diffed (is it cycles_since_vblank = VBLANK-raise-timing, or in_exception, ...). */
void interrupts_cosim_dump(uint32_t *csv, int *inexc) {
    if (csv)   *csv   = cycles_since_vblank;
    if (inexc) *inexc = in_exception;
}

/* ===== Fix B: faithful exception-return escape state (see psx_runtime.h) ===== */
int      g_rfe_escape_pending = 0;
int      g_exc_escape_reason  = PSX_EXC_ESCAPE_NONE;
uint32_t g_exception_real_epc = 0;
extern void psx_exception_longjmp(void);
void psx_kctx_escape_probe(CPUState *cpu, uint32_t site);

/* Called by the recompiled `rfe` opcode (after it pops the COP0 SR stack). When we
 * are inside the SYNCHRONOUS exception-handler window (in_exception) AND the handler
 * is returning to a REAL EPC (not the legacy boundary-sentinel fallback), arm the
 * host escape so the trampoline unwinds back to psx_check_interrupts after the jr
 * commits cpu->pc = real EPC. On a fiber/thread resume (in_exception==0) this is a
 * no-op and the real EPC is dispatched directly — that is how a suspended thread
 * resumes at its own PC. */
/* Diagnostic: every rfe calls this BEFORE the emitted `cpu->pc = gpr[26]`
 * commits the resume PC. Latch the resume target + in_exception so a null/bad
 * RFE resume (the battle VBlank pc=0 wedge) is visible in freeze_check. */
uint64_t g_rfe_mark_total    = 0;
uint64_t g_rfe_mark_noexc    = 0;   /* rfe with in_exception==0 (window already gone) */
uint32_t g_rfe_noexc_k0      = 0;   /* gpr[26] = resume PC about to be committed */
uint32_t g_rfe_noexc_pc      = 0;
uint32_t g_rfe_noexc_epc     = 0;
uint32_t g_rfe_noexc_cause   = 0;
uint32_t g_rfe_noexc_ra      = 0;
uint32_t g_rfe_noexc_sp      = 0;
uint32_t g_rfe_noexc_tcb     = 0;
static int  g_rfe_noexc_latched = 0;

/* ===== Hash-gated g_tcb_ctx_gen (audit d1c62bd4) =====
 * g_tcb_ctx_gen historically bumped only in the host
 * psx_save_context_to_tcb / psx_restore_context_from_tcb helpers, so the
 * IRQ-exit round-trip veto (entry_ctx_gen != g_tcb_ctx_gen) was dead on
 * titles whose switching is entirely guest-kernel: recompiled RFE
 * (psx_rfe_mark_escape), the syscall-3 manual TCB restore (traps.c),
 * module Restore, setjmp/longjmp, and psx_bail_restore_state all
 * re-materialize cpu->gpr[] without touching it.
 *
 * The discriminator is the register IMAGE, not the mechanism: snapshot a
 * hash of gpr[0..31]+hi+lo at exception entry, and at each guest-side
 * materialization point bump g_tcb_ctx_gen only when the current image
 * differs from that snapshot. An identical image means cpu->gpr[] was not
 * re-materialized and the entry-time saved_gpr restore is still valid
 * (restoring it writes the same values — harmless); a different image
 * means guest machinery owns the register file and the veto must fire so
 * the guest-installed registers are kept — the faithful behaviour, since
 * on hardware there is no host-side saved_gpr at all. */

/* FNV-1a-style fold over the 34-word register image (32 GPRs + HI + LO).
 * Deterministic and cheap: called once per IRQ exception entry and once
 * per guest RFE (thousands/frame). Collisions are negligible for this
 * use — a collision only means a missed bump (stale saved_gpr restore),
 * the same failure mode as before this fix. */
uint32_t psx_gpr_image_hash(const CPUState *cpu)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < 32; i++) {
        h ^= cpu->gpr[i];
        h *= 16777619u;
    }
    h ^= cpu->hi; h *= 16777619u;
    h ^= cpu->lo; h *= 16777619u;
    return h;
}

/* Register-image hash captured at IRQ exception entry (next to the
 * saved_gpr snapshot). Read by psx_rfe_mark_escape here and by the
 * syscall-3 manual-RFE path in traps.c via psx_irq_entry_gpr_hash(). */
static uint32_t s_entry_gpr_hash = 0;

uint32_t psx_irq_entry_gpr_hash(void)
{
    return s_entry_gpr_hash;
}

/* Diagnostic: count/latch ReturnFromException escapes outside an
 * exception context. */
void psx_rfe_mark_escape(void) {
    g_rfe_mark_total++;
    {
        extern CPUState *debug_cpu_ptr;
        CPUState *dc = debug_cpu_ptr;
        if (dc) {
            if (!in_exception) {
                g_rfe_mark_noexc++;
                if (!g_rfe_noexc_latched) {
                    g_rfe_noexc_latched = 1;
                    g_rfe_noexc_k0    = dc->gpr[26];
                    g_rfe_noexc_pc    = dc->pc;
                    g_rfe_noexc_epc   = dc->cop0[14];
                    g_rfe_noexc_cause = dc->cop0[13];
                    g_rfe_noexc_ra    = dc->gpr[31];
                    g_rfe_noexc_sp    = dc->gpr[29];
                    g_rfe_noexc_tcb   = dc->read_word(0x108u);
                }
            }
        }
    }
    if (!in_exception) return;
    /* Hash-gated ctx-gen bump: this fires on EVERY handler-window RFE,
     * including same-thread IRQ completions. Bump g_tcb_ctx_gen ONLY when
     * the live register image differs from the exception-entry snapshot —
     * identical image ⇒ cpu->gpr[] was not re-materialized, saved_gpr is
     * still valid; different image ⇒ guest-side machinery (kernel TCB
     * restore, module Restore, setjmp/longjmp) owns the register file, so
     * the round-trip veto at the IRQ exit classifier must keep the
     * guest-installed registers. Covers BOTH backends: every compiled rfe
     * emits this call (code_generator.cpp) and dirty_ram_interp.c calls it
     * too. */
    {
        extern CPUState *debug_cpu_ptr;
        extern uint64_t g_tcb_ctx_gen;
        CPUState *hc = debug_cpu_ptr;
        if (hc && psx_gpr_image_hash(hc) != s_entry_gpr_hash)
            g_tcb_ctx_gen++;
    }
    /* Arm on EVERY handler-window RFE, including LEGACY_SENTINEL deliveries.
     * The old blanket decline assumed a sentinel delivery always resumes AT
     * the sentinel — but a handler that switches threads (the guest's own
     * cooperative scheduler moving PCB[0] in its VBlank callback) RFEs to the
     * NEW thread's real EPC instead; with nothing armed, no exit path ever
     * fires and in_exception wedges the VBlank authority forever (Tomba 2
     * splash livelock). The take site keeps the legacy contract intact: a
     * resume that DOES land on the sentinel still declines there and exits
     * through the sentinel detector's saved-GPR restore. */
    g_rfe_escape_pending = 1;
    if (g_exc_escape_reason != PSX_EXC_ESCAPE_LEGACY_SENTINEL)
        g_exc_escape_reason = PSX_EXC_ESCAPE_RFE_RETURN;
}

/* Called in the dispatch trampoline after a function returns (cpu->pc holds the
 * real resume EPC). If an RFE armed the escape inside the synchronous handler,
 * longjmp back to psx_check_interrupts (cpu->pc preserved across the longjmp). */
void psx_rfe_escape_check(CPUState* cpu) {
    /* Escape ONLY when this RFE is the synchronous handler completing on the SAME
     * fiber that set up the exception (the owner of exception_jmpbuf). in_exception
     * is a single global, so a thread RESUMED on a different fiber (its own real EPC
     * was restored and it later RFEs) must NOT longjmp here — that would be a
     * cross-fiber jump to a stale jmpbuf (crash). For that case we fall through and
     * the trampoline keeps dispatching cpu->pc = the real resume EPC, which is
     * exactly how a suspended thread continues at its own PC. */
    extern void* psx_fiber_current(void); /* psx_fiber.h is included further down */
    /* Diagnostic: attribute every escape-check outcome. A wedge signature is a
     * call where the escape was ARMED (pending) and in_exception, the resume PC
     * was real (not sentinel), yet the fiber check declined — the RFE then ran
     * inline and the resumed code produced pc==0. */
    g_esc_check_calls++;
    {
        int pend = g_rfe_escape_pending;
        int iexc = in_exception;
        int sent = (cpu->pc == PSX_EXC_SENTINEL_PC);
        void *curf = psx_fiber_current();
        int fibmis = (curf != g_exception_owner_fiber);
        int dead   = !s_exc_jmpbuf_live;
        if (pend && iexc && !sent) {
            if (fibmis) {
                g_esc_decline_fiber++;
                if (!g_esc_decline_latched) {
                    g_esc_decline_latched = 1;
                    g_esc_l_pc        = cpu->pc;
                    g_esc_l_curfiber  = (uint32_t)(uintptr_t)curf;
                    g_esc_l_ownfiber  = (uint32_t)(uintptr_t)g_exception_owner_fiber;
                    g_esc_l_reason    = (uint32_t)g_exc_escape_reason;
                }
            } else if (dead) {
                g_esc_decline_deadframe++;
            } else {
                g_esc_fired++;
            }
        } else {
            if (!pend)        g_esc_decline_nopending++;
            else if (!iexc)   g_esc_decline_noexc++;
            else              g_esc_decline_sentinel++;
        }
    }
    if (g_rfe_escape_pending && in_exception &&
        cpu->pc != PSX_EXC_SENTINEL_PC &&
        s_exc_jmpbuf_live &&
        psx_fiber_current() == g_exception_owner_fiber) {
        g_rfe_escape_pending = 0;
        /* A LEGACY_SENTINEL delivery escaping to a NON-sentinel PC means the
         * handler switched threads and RFE'd to the new thread's real EPC.
         * Record the completion truthfully as an RFE return so the epilogue's
         * restore discriminator does NOT overwrite the kernel's freshly
         * restored TCB registers with the ENTERING thread's saved_gpr (the
         * cross-thread corruption Fix B exists to prevent). A resume that
         * lands ON the sentinel never reaches this longjmp (declined above):
         * it exits through the legacy sentinel detector, whose saved-GPR
         * restore contract stays keyed on the untouched LEGACY reason. */
        if (g_exc_escape_reason == PSX_EXC_ESCAPE_LEGACY_SENTINEL)
            g_exc_escape_reason = PSX_EXC_ESCAPE_RFE_RETURN;
        /* Same shadow-frame hardening as deferred_exception_longjmp. */
        extern void overlay_loader_shadow_escape_fixup(uint64_t target_epoch);
        overlay_loader_shadow_escape_fixup(g_exc_setjmp_epoch);
        psx_kctx_escape_probe(cpu, 0xFEu); /* RFE-return exception escape */
        longjmp(exception_jmpbuf, 1); /* same fiber: safe; lands in psx_check_interrupts */
    }
}

void psx_irq_delivery_diag(uint32_t out[12])
{
    out[0] = i_stat;
    out[1] = i_mask;
    out[2] = (uint32_t)in_exception;
    out[3] = (uint32_t)s_defer_switch_pending;
    out[4] = s_defer_switch_target;
    out[5] = s_defer_switch_from;
    out[6] = dispatch_count;
    out[7] = (uint32_t)exception_entries_total;
    out[9]  = (uint32_t)g_vblank_raise_count;    /* low32: JS diffs across samples */
    out[10] = (uint32_t)g_vblank_deliver_count;
    out[11] = (uint32_t)g_vblank_ack_count;
}

void psx_get_freeze_diag(uint64_t *out_total_checks,
                         uint32_t *out_dispatch_count,
                         int *out_in_exception,
                         int *out_post_exc_cooldown,
                         uint64_t *out_exc_entries,
                         uint64_t *out_exc_reentry_blocks) {
    if (out_total_checks)        *out_total_checks       = total_checks;
    if (out_dispatch_count)      *out_dispatch_count     = dispatch_count;
    if (out_in_exception)        *out_in_exception       = in_exception;
    if (out_post_exc_cooldown) {
        uint64_t now = psx_get_cycle_count();
        *out_post_exc_cooldown = (post_exception_cooldown_until > now)
                               ? (int)(post_exception_cooldown_until - now) : 0;
    }
    if (out_exc_entries)         *out_exc_entries        = exception_entries_total;
    if (out_exc_reentry_blocks)  *out_exc_reentry_blocks = exception_reentry_blocks;
}

/* Reset all interrupt state for boot/rematch (incl. I_STAT/I_MASK). */
void interrupts_init(void) {
    dispatch_count = 0;
    in_exception = 0;
    g_exc_window_depth = 0;   /* host-stack state; no window survives a reset */
    exception_nest_depth = 0;
    g_psx_dispatch_depth = 0;
    total_checks = 0;
    post_exception_cooldown_until = 0;
    exception_entries_total = 0;
    exception_reentry_blocks = 0;
    cycles_since_vblank = 0;
    /* Restart the CRTC VBlank Bresenham phase for the new session; the
     * configured num/den (region) survives — only the phase accumulator
     * resets, exactly like cycles_since_vblank above. */
    s_vblank_frac = 0;
    s_vblank_period_ready = 0;
    vblank_period_ensure();
    /* Rematch / session_reboot re-enters bring-up without process exit.
     * Stale I_STAT/I_MASK from the prior match (e.g. VBlank pending + game
     * mask) makes boot take a phantom IRQ at ~cycle 4 and wedge under
     * netplay lockstep. Cold boot also wants zeros (BSS already is). */
    i_stat = 0;
    i_mask = 0;
    g_vblank_raise_count = 0;
    last_sio_seq_seen = sio_get_seq();
    last_sio_progress_cycle = psx_get_cycle_count();
    s_defer_switch_pending = 0;
    s_defer_switch_target = 0;
    s_defer_switch_from = 0;
    /* Rematch soft-return: sticky BB/IRQ resume latches survive process lifetime.
     * pick_snap_resume_pc prefers them for tick-0 snaps → dig0 RAM + prior-match
     * game PC (host baseline pc=0x8006… vs guest BIOS 0xbfc0…) → hc-fork abort. */
    psx_irq_clear_resume_latches();
    /* Same host-only ambient as interrupts_resync_after_restore — soft-return
     * rematch is not a snap load, so resync is not called; cold peers start
     * with BSS zeros here. */
    g_exception_real_epc = 0;
    g_exc_escape_reason = PSX_EXC_ESCAPE_NONE;
    g_rfe_escape_pending = 0;
    g_pending_exception_longjmp = 0;
    s_exc_jmpbuf_live = 0;   /* no exception setjmp frame survives a reset */
    s_exc_jmpbuf_tag  = 0;
    s_fast_maintenance = 0;
    {
        extern uint32_t g_dirty_safe_resume_pc;
        extern int g_cosim_dirty_pump_site;
        g_dirty_safe_resume_pc = 0;
        g_cosim_dirty_pump_site = 0;
    }
}

/* Re-anchor interrupt timing after a savestate load (cooldown,
 * resume latches, VBlank phase preserved from the snap). */
void interrupts_resync_after_restore(void) {
    /* Absolute guest-cycle timestamps from the pre-load timeline are invalid
     * once psx_cycle_count rewinds (typical: save → play N seconds → load).
     * Leaving post_exception_cooldown_until in the future blocks every IRQ
     * delivery — including VBlank — until the restored clock catches up,
     * freezing the picture for those N seconds while host FPS stays at 60. */
    post_exception_cooldown_until = 0;
    /* Do NOT zero cycles_since_vblank: boot_state restores it from the snap
     * (BS_SEC_IRQ +4). Zeroing rebased every warm tip to phase 0 while timers /
     * LCF stayed at the snap's mid-frame phase — MotK wait-loop resim then
     * delivered VBlank on opposite CD54↔CDA0 edges (cyc±3 / core fork). Legacy
     * 8-byte IRQ sections still set csv=0 in boot_state_load. */
    dispatch_count = 0;
    in_exception = 0;
    g_exc_window_depth = 0;   /* load longjmp abandons any open window frame */
    exception_nest_depth = 0;
    last_sio_seq_seen = sio_get_seq();
    last_sio_progress_cycle = psx_get_cycle_count();
    s_defer_switch_pending = 0;
    s_defer_switch_target = 0;
    s_defer_switch_from = 0;
    /* Host-only IRQ/escape ambient — not in the snap. Stale RFE/SENTINEL
     * escape flags from the pre-load timeline can bias the first same-thread
     * restore decision after rewind. Also zero resume-PC latches: the poll
     * that triggered this load left the PRE-LOAD timeline's BB PC in
     * s_compiled_interrupt_resume_pc; if sticky I_STAT delivers before the
     * first post-resume BB edge rewrites it, EPC/saved_gpr fork warm
     * resim#2 vs #3 (selfcheck MotK attract win#70/#73, matched clocks). */
    g_exception_real_epc = 0;
    g_exc_escape_reason = PSX_EXC_ESCAPE_NONE;
    g_rfe_escape_pending = 0;
    g_pending_exception_longjmp = 0;
    /* The load longjmp abandoned every host stack that could hold a live
     * exception setjmp frame — the jmp_buf bytes are stale from here on. */
    s_exc_jmpbuf_live = 0;
    s_exc_jmpbuf_tag  = 0;
    s_compiled_interrupt_resume_pc = 0;
    s_last_interrupt_check_pc = 0;
    /* De-dupe key for dispatch_entry: a stale absolute cycle from the pre-load
     * timeline can equal the restored tip and skip the first post-resume IRQ
     * check at that PC (warm selfcheck MotK #2≠#3 at matched clocks). */
    s_last_interrupt_check_cycle = UINT64_MAX;
    s_fast_maintenance = 0;
    total_checks = 0;
    {
        extern uint32_t g_dirty_safe_resume_pc;
        extern int g_cosim_dirty_pump_site;
        g_dirty_safe_resume_pc = 0;
        g_cosim_dirty_pump_site = 0;
    }
    /* Load longjmp from mid-path abandons PSX_CHECK_INTERRUPTS_RETURN's
     * g_ls_suppress_record-- — clamp so suppress cannot accumulate. */
    {
        extern int g_ls_suppress_record;
        g_ls_suppress_record = 0;
    }
    /* Drop mid-quantum present armed before the rewind — do not finish_frame
     * against the restored tip with a stale pending count. */
    gpu_vblank_clear_deferred_present();
}

void interrupts_log_last_vblank_irqctx(const char *tag)
{
    uint64_t i;
    if (g_irqctx_seq == 0)
        return;
    /* Walk newest→oldest for the last completed VBLANK delivery. */
    for (i = 0; i < g_irqctx_seq && i < IRQCTX_RING_CAP; i++) {
        uint64_t idx = g_irqctx_seq - 1u - i;
        const IrqCtxEntry *e = &g_irqctx_ring[idx & (IRQCTX_RING_CAP - 1u)];
        if (!e->is_vblank)
            continue;
        fprintf(stderr,
                "psxrecomp: rb irqctx %s vb seq=%llu cyc=%llu restored=%u "
                "same_thr=%u reason=%u exit_pc=%08x epc=%08x "
                "v0_exit=%08x v0_saved=%08x v1_exit=%08x v1_saved=%08x\n",
                tag ? tag : "?",
                (unsigned long long)e->seq, (unsigned long long)e->cycle,
                (unsigned)e->restored, (unsigned)e->same_thread,
                (unsigned)e->exit_reason, (unsigned)e->exit_pc,
                (unsigned)e->real_epc, (unsigned)e->v0_exit,
                (unsigned)e->v0_saved, (unsigned)e->v1_exit,
                (unsigned)e->v1_saved);
        fflush(stderr);
        return;
    }
}

/*
 * Called by the runtime's ReturnFromException implementation (traps.c)
 * when the recompiled BIOS handler or a chain callback invokes
 * B0:0x17 or SYSCALL(3) during exception handling.
 *
 * At this point the caller has already:
 *   - Restored all GPRs from the TCB save area
 *   - Done RFE on the saved SR
 *   - Set cpu->pc = saved EPC
 *
 * We longjmp back to psx_check_interrupts, which will clear
 * in_exception and return, effectively letting the interrupted
 * code resume at the saved EPC through normal dispatch.
 */
#include "psx_fiber.h"
/* Defer a longjmp to the fiber that owns the current exception setjmp.
 * If we're on the owning fiber already, longjmp immediately. Otherwise
 * record the requested code, switch back to the owner, and the post-switch
 * check in traps.c psx_change_thread_fiber executes the longjmp on the
 * correct stack. */
void psx_kctx_escape_probe(CPUState *cpu, uint32_t site);

/* longjmp on the fiber owning the exception setjmp (deferred if needed). */
static void deferred_exception_longjmp(int code) {
    /* Dead-frame guard: exception_jmpbuf is only a valid target while the
     * setjmp frame that armed it is still on a live host stack. Once every
     * psx_check_interrupts activation has exited, the bytes are stale — a
     * longjmp would resurrect a returned frame (foreign SP + callee-saved
     * x19-x28, TCB saved-PC poisoning). The RFE/RestoreState that requested
     * this escape already committed cpu->pc/GPRs, so with no handler call
     * tree left to unwind the faithful action is to let dispatch continue.
     * Checked BEFORE the shadow fixup: no unwind means no skipped epilogue
     * to repair. */
    if (!s_exc_jmpbuf_live) {
        g_stale_exc_longjmp++;
        return;
    }
    /* If this unwind blows through a live shadow-diff frame (a frame armed
     * BEFORE the shadow started), restore the shadow-scoped globals its
     * skipped epilogue would have restored — otherwise the diff instrument
     * silently dies for the rest of the run (s_in_shadow stuck). No-op when
     * no shadow is live or the target frame was armed inside the shadow. */
    extern void overlay_loader_shadow_escape_fixup(uint64_t target_epoch);
    overlay_loader_shadow_escape_fixup(g_exc_setjmp_epoch);
    if (debug_cpu_ptr) psx_kctx_escape_probe(debug_cpu_ptr, 0xFFu);
    if (!g_exception_owner_fiber || psx_fiber_current() == g_exception_owner_fiber) {
        longjmp(exception_jmpbuf, code);
    }
    g_pending_exception_longjmp = code;
    psx_fiber_switch(g_exception_owner_fiber);
    /* If we end up back here, the owner didn't honor the flag (bug).
     * Fall through to direct longjmp as a last resort — even though
     * the stack is wrong, the alternative is hanging silently. */
    longjmp(exception_jmpbuf, code);
}

/* Kernel ctx-window escape probe (shared with traps.c scheduler fixup):
 * an exception longjmp while the guest PC/EPC sits inside the interpreted
 * kernel SaveContext/RestoreContext window [0x80002700,0x800029CC) abandons
 * the routine mid-write → TCB keeps NEW gpr[] + STALE epc (f3117 poison
 * mix). returnFromException @0x29CC is excluded — its escape is the normal
 * handler exit. site tags: 0xFF deferred exception escape, 0xFE RFE-return
 * escape (psx_rfe_escape_check), 0xFD deferred pending-longjmp honor
 * (traps.c); scheduler escapes pass the psx_run_reason_t. Non-static so
 * traps.c can probe its own escape sites (audit c6953b46). */
void psx_kctx_escape_probe(CPUState *cpu, uint32_t site)
{
    uint32_t esc_pc  = cpu->pc & 0x1FFFFFFFu;
    uint32_t esc_epc = cpu->cop0[14] & 0x1FFFFFFFu;
    /* cpu->pc may already have advanced past the window while the dirty-RAM
     * resume latch still names an in-window PC — check it too (audit
     * c6953b46). 0 = latch unset; it fails the >= 0x2700 test anyway. */
    uint32_t esc_res = g_dirty_safe_resume_pc & 0x1FFFFFFFu;
    if ((esc_pc  >= 0x00002700u && esc_pc  < 0x000029CCu) ||
        (esc_epc >= 0x00002700u && esc_epc < 0x000029CCu) ||
        (esc_res >= 0x00002700u && esc_res < 0x000029CCu)) {
        extern uint64_t g_kctx_escape_count;
        extern uint32_t g_kctx_escape_ring[][8];
        g_kctx_escape_count++;
        uint32_t i = (uint32_t)(g_kctx_escape_count & 15u);
        g_kctx_escape_ring[i][0] = (uint32_t)g_kctx_escape_count;
        g_kctx_escape_ring[i][1] = cpu->pc;
        g_kctx_escape_ring[i][2] = cpu->cop0[14];
        g_kctx_escape_ring[i][3] = cpu->gpr[31];
        g_kctx_escape_ring[i][4] = cpu->gpr[16];
        g_kctx_escape_ring[i][5] = site;
        g_kctx_escape_ring[i][6] = cpu->gpr[29];
        g_kctx_escape_ring[i][7] = 0;
    }
}

/* longjmp to the armed exception handler frame. */
void psx_exception_longjmp(void) {
    debug_server_log_restore_event(2, debug_cpu_ptr ? debug_cpu_ptr->pc : 0, 1);
    deferred_exception_longjmp(1);
}

/* Escape hatch for savestate-restore longjmps. */
void psx_restore_state_escape(void) {
    if (in_exception) {
        debug_server_log_restore_event(1, debug_cpu_ptr ? debug_cpu_ptr->pc : 0, 2);
        deferred_exception_longjmp(2);
    }
    /* Not in exception context — return normally, let caller's `return;` handle it. */
}

/* Cycle-budgeted precise event slicing — single source of truth.
 *
 * Returns the minimum guest-CPU-cycle distance to the next DELIVERABLE hardware
 * interrupt: a source raises its I_STAT bit AND that bit is unmasked in i_mask
 * (CPU-side SR/IE gating is checked separately at take time). UINT32_MAX means
 * no maskable hardware event is currently scheduled.
 *
 * The two-tier block executor uses this at each block leader: if a whole block
 * fits inside this distance (and the block has no IRQ-visibility side effects),
 * it runs as fast compiled C; otherwise it runs through the per-instruction
 * interpreter so the interrupt is taken at its exact architectural cycle (see
 * PRECISE_IRQ_SLICE.md). Each peripheral owns its own next-IRQ query; this just
 * takes the min. Every query is a conservative UNDER-estimate (smaller distance
 * => slice more => never run past an event), so this is too. */
/* Guest cycles to the next scheduled device/IRQ event. */
uint32_t cycles_to_next_event(void) {
    uint32_t best = 0xFFFFFFFFu;
    /* VBLANK is paced here (interrupts.c owns cycles_since_vblank). The deferred
     * card-SIO case only pushes VBlank LATER, so this estimate stays a safe
     * under-estimate. */
    if (i_mask & (1u << IRQ_VBLANK)) {
        uint32_t d = interrupts_cycles_to_vblank();
        if (d < best) best = d;
    }
    uint32_t t = timers_cycles_to_irq(i_mask); if (t < best) best = t;
    uint32_t c = cdrom_cycles_to_irq(i_mask);  if (c < best) best = c;
    uint32_t d = dma_cycles_to_irq(i_mask);    if (d < best) best = d;
    uint32_t s = sio_cycles_to_irq(i_mask);    if (s < best) best = s;
    return best;
}

static uint64_t s_need_defer, s_need_irq, s_skip_none, s_skip_sr;
static uint64_t s_skip_cooldown, s_skip_nested;

void psx_interrupt_delivery_diag(uint64_t *need_defer, uint64_t *need_irq,
                                 uint64_t *skip_none, uint64_t *skip_sr,
                                 uint64_t *skip_cooldown, uint64_t *skip_nested) {
    if (need_defer)    *need_defer    = s_need_defer;
    if (need_irq)      *need_irq      = s_need_irq;
    if (skip_none)     *skip_none     = s_skip_none;
    if (skip_sr)       *skip_sr       = s_skip_sr;
    if (skip_cooldown) *skip_cooldown = s_skip_cooldown;
    if (skip_nested)   *skip_nested   = s_skip_nested;
}

/* Hot-path attribution for post-load freeze probe (see psx_interrupt_check_path_diag). */
static uint64_t s_irq_path_entry;
static uint64_t s_irq_path_fast_sr;
static uint64_t s_irq_path_fast_none;
static uint64_t s_irq_path_eval;

void psx_interrupt_check_path_diag(uint64_t *entry, uint64_t *fast_sr,
                                   uint64_t *fast_none, uint64_t *mid,
                                   uint64_t *eval, uint64_t *irq_deliv) {
    if (entry)     *entry     = s_irq_path_entry;
    if (fast_sr)   *fast_sr   = s_irq_path_fast_sr;
    if (fast_none) *fast_none = s_irq_path_fast_none;
    if (mid)       *mid       = total_checks;
    if (eval)      *eval      = s_irq_path_eval;
    if (irq_deliv) *irq_deliv = g_irq_deliver_count;
}

/* True if an IRQ is pending+deliverable at the current cycle. */
int psx_interrupt_delivery_needed(const CPUState* cpu) {
    if (s_defer_switch_pending) { s_need_defer++; return 1; }
    if ((i_stat & i_mask) == 0) { s_skip_none++; return 0; }

    uint32_t sr = cpu->cop0[COP0_SR];
    if (!(sr & 0x01u) || !(sr & (1u << 10))) { s_skip_sr++; return 0; }

    if (post_exception_cooldown_until != 0 &&
        psx_get_cycle_count() < post_exception_cooldown_until) {
        s_skip_cooldown++;
        return 0;
    }

    if (in_exception &&
        (exception_nest_depth >= 2 ||
         g_rfe_escape_pending ||
         g_exc_escape_reason != PSX_EXC_ESCAPE_NONE)) {
        s_skip_nested++;
        return 0;
    }
    s_need_irq++;
    return 1;
}

/* Inner interrupt-check body (delivery + dispatch). */
void psx_check_interrupts_run(CPUState* cpu) {
    /* Snapshot + consume this activation's resume-PC provenance BEFORE any
     * gate runs. psx_check_interrupts_at() arms s_check_carries_resume_pc
     * for exactly one inner check; clearing it here means a plain
     * psx_check_interrupts() made later inside the handler window this
     * check may dispatch sees 0 — its own provenance, not the enclosing
     * _at frame's. Local copy lives for the whole activation (the
     * irq_deliver_eval gate below reads it). */
    int check_has_resume_pc = s_check_carries_resume_pc;
    s_check_carries_resume_pc = 0;
    psx_cyc_batch_flush();
    extern int g_ls_suppress_record;
    extern int psx_netplay_active(void);
    const int np_active = psx_netplay_active();
    /* Publish this edge's resume PC BEFORE deferred present flush. The MotK
     * CDA0 gate reads s_last_interrupt_check_pc; leaving it at the previous
     * BB (CD54) made every CDA0 entry flush look like CD54 and no-op. Present
     * then only drained on post-IRQ at a CDA0 delivery — if the first post-arm
     * VBlank was taken at CD54, peers waited a full extra VB (soak ep9: arm+2
     * vs arm+1). Offline keeps master's later publish (idle-skip / mid-path). */
    if (np_active) {
        uint32_t edge_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                  : s_compiled_interrupt_resume_pc;
        if (edge_pc != 0u)
            s_last_interrupt_check_pc = edge_pc;
    }
    /* Netplay-only: deferred sdl_vblank_present at BB edge (not mid-block
     * fire_vblank_edge). Prefer flush AFTER delivery so finish_frame digests
     * post-RFE GPRs — but also attempt flush at entry when delivery is due.
     * MotK's CDA0 gate no-ops the entry attempt on CD54; without it, sticky
     * I_STAT kept skipping entry flush while post-IRQ also skipped on CD54,
     * stacking multiple VBlanks into one drain (double finish_frame @ same
     * guest cyc → clk/tim ±9 on the next IRQ). Post-IRQ retry still runs.
     * Selfcheck stays on immediate present (see gpu.c).
     *
     * Never flush while in_exception: handler BB edges see IEc clear so
     * delivery_needed is false and an older else-branch called finish_frame
     * mid-BIOS-handler. Soak: irqctx left restored=0/reason=0, peers forked
     * dig_cpu at v0=1 vs countdown (cyc±14) on sealed Cross resim. Outer
     * delivery keeps np_present_after_irq and flushes on its RETURN.
     *
     * Offline must NOT flush here — master never did. BB-edge finish_frame
     * during Ape Escape's memcard busy-wait wedges the card-check scene
     * (empty starfield hang). Netplay MotK still needs the drain — but
     * gpu_vblank_flush_present holds while sio_hold_present_for_card(), and
     * we also skip while a deferred cooperative ChangeThread is pending
     * (Ape memcard fix #2) so finish_frame cannot run on a smeared TCB. */
    int np_present_after_irq = 0;
    if (!in_exception && np_active && !s_defer_switch_pending) {
        gpu_vblank_flush_present(); /* CDA0 / card gates inside; CD54 no-ops */
        if (psx_interrupt_delivery_needed(cpu))
            np_present_after_irq = 1;
    }
#define PSX_CHECK_INTERRUPTS_RETURN() do { \
        if (np_present_after_irq && !s_defer_switch_pending) \
            gpu_vblank_flush_present(); \
        if (g_ls_suppress_record > 0) g_ls_suppress_record--; \
        return; \
    } while (0)
#ifdef PSX_COSIM
    extern uint32_t g_dirty_safe_resume_pc;
#define COSIM_IRQ_TAKE_PC() (g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc : s_compiled_interrupt_resume_pc)
#define COSIM_IRQ_NOTE(kind_) cosim_irq_note(cpu, (kind_), COSIM_IRQ_TAKE_PC(), g_dirty_safe_resume_pc, s_compiled_interrupt_resume_pc, cpu->cop0[COP0_SR])
#endif

    /* MotK wait CD54 / post-FMV 768C8 + VBlank-only I_STAT: never deliver at
     * the "A" edge in netplay — hold until the canonical B edge. Delivering at
     * A leaves v0=slt(1) while a peer that hit B first delivers with countdown
     * in v0 (soak: non-det fin@946/@902 CD54 vs CDA0; post-FMV tip+1 @871
     * 768C8 vs 76880, cyc ±1). UNCONDITIONAL on the edge PC — the earlier gate
     * also required gpu_vblank_present_pending(), but s_present_pending is
     * host-only state (not in the snap), so replay delivery timing forked
     * across peers. Edge PC + I_STAT are guest-deterministic; the wait
     * ping-pong reaches B a few instructions later, so no starvation. */
    if (!in_exception && psx_netplay_active()) {
        const uint32_t wait_a = 0x8006CD54u;
        const uint32_t wait2_a = 0x800768C8u;
        uint32_t edge = s_last_interrupt_check_pc;
        uint32_t pend = i_stat & i_mask;
        if ((edge == wait_a || edge == wait2_a) && pend != 0u &&
            (pend & ~(1u << IRQ_VBLANK)) == 0u) {
            PSX_CHECK_INTERRUPTS_RETURN();
        }
    }

    s_irq_path_entry++;

    /* MotK VLC / FMV hot edge: sticky unmasked I_STAT (CD/VBlank) while
     * IEc or IM2 is clear — no architectural delivery possible. Skip the
     * mid-path bookkeeping / irq_deliver_eval that used to run every BB.
     * Guest-visible timing unchanged (same non-delivery). LTO can collapse
     * this into the VLC call sites. */
    /* g_exc_window_depth == 0: skip host polls while a bare-exception window
     * (psx_syscall default path) is open — SaveContext must run unpolluted. */
    if (!in_exception && g_exc_window_depth == 0 && !s_defer_switch_pending &&
        (i_stat & i_mask) != 0) {
        uint32_t sr = cpu->cop0[COP0_SR];
        if (!(sr & 0x01u) || !(sr & (1u << 10))) {
            s_irq_path_fast_sr++;
            if ((++s_fast_maintenance & 0x3FFFu) == 0) {
                extern void savestate_poll(CPUState* cpu, uint32_t resume_pc);
                extern void psx_netplay_poll_snap(CPUState* cpu, uint32_t resume_pc);
                extern void psx_selfcheck_poll(CPUState* cpu, uint32_t resume_pc);
                extern void psx_rewind_poll(CPUState* cpu, uint32_t resume_pc);
                savestate_poll(cpu, s_compiled_interrupt_resume_pc);
                /* MotK FMV/VLC live here — must flush pending RB snaps too. */
                psx_netplay_poll_snap(cpu, s_compiled_interrupt_resume_pc);
                psx_selfcheck_poll(cpu, s_compiled_interrupt_resume_pc);
                psx_rewind_poll(cpu, s_compiled_interrupt_resume_pc);
                debug_server_poll();
            }
            PSX_CHECK_INTERRUPTS_RETURN();
        }
    }

    /* Genuine entry fast paths. Generated resident code calls this at every
     * basic-block edge, which can mean tens of millions of calls inside an FMV
     * polling loop. psx_advance_cycles() has already serviced every device
     * deadline before this point, so no-pending and IEc-clear checks have no
     * architectural work to do. The old fast paths came after diagnostics and
     * savestate_poll, making a harmless callback expensive enough to reduce
     * Tomba 2's Whoopee FMV to ~1 guest fps.
     *
     * Idle-skip used to force the slow path on every edge so
     * psx_idle_note_check could observe poll PCs. That made MotK's VLC
     * (branchy, changing resume PCs, idle_skip=true) pay full IRQ bookkeeping
     * millions of times per second for zero skips. Keep the fast path; run the
     * idle note here when enabled, then re-check I_STAT in case a skip raised
     * an event. Guest timing is unchanged — skip still advances via
     * psx_advance_cycles.
     *
     * Poll host maintenance periodically so save/load and the debug socket stay
     * responsive even when the guest spends a long time in this path. At the
     * observed 1M+ block edges/s this is sub-frame latency. */
    if (g_idle_skip_enabled < 0) (void)psx_idle_skip_is_enabled();
    /* COP0 software interrupts (CAUSE.IP0/IP1 vs SR.IM0/IM1, bits 8-9): raised
     * purely by guest mtc0 to CAUSE, with no INTC involvement. Games use this
     * as a re-entrant exception-dispatch mechanism (Jackie Chan Stuntmaster's
     * handler saves SR/EPC, sets CAUSE=0x100 + SR=0x101, and relies on the
     * immediate sw-int to chain into its second stage; without it the CD INT3
     * ack never runs and the machine deadlocks with SR.IM2 stripped). */
    uint32_t sw_pending = cpu->cop0[COP0_CAUSE] & cpu->cop0[COP0_SR] & 0x0300u;
    if (!in_exception && g_exc_window_depth == 0 &&
        (i_stat & i_mask) == 0 && sw_pending == 0 &&
        !s_defer_switch_pending) {
        if (g_idle_skip_enabled > 0) {
            uint32_t check_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                       : s_compiled_interrupt_resume_pc;
            s_last_interrupt_check_pc = check_pc;
            s_last_interrupt_check_cycle = psx_get_cycle_count();
            psx_idle_note_check(cpu, check_pc);
        }
        if ((i_stat & i_mask) == 0 && sw_pending == 0) {
            s_irq_path_fast_none++;
            if ((++s_fast_maintenance & 0x3FFFu) == 0) {
                extern void savestate_poll(CPUState* cpu, uint32_t resume_pc);
                extern void psx_netplay_poll_snap(CPUState* cpu, uint32_t resume_pc);
                extern void psx_selfcheck_poll(CPUState* cpu, uint32_t resume_pc);
                extern void psx_rewind_poll(CPUState* cpu, uint32_t resume_pc);
                savestate_poll(cpu, s_compiled_interrupt_resume_pc);
                psx_netplay_poll_snap(cpu, s_compiled_interrupt_resume_pc);
                psx_selfcheck_poll(cpu, s_compiled_interrupt_resume_pc);
                psx_rewind_poll(cpu, s_compiled_interrupt_resume_pc);
                debug_server_poll();
            }
            PSX_CHECK_INTERRUPTS_RETURN();
        }
        /* Idle skip advanced time and a device raised I_STAT — deliver below. */
    }
    if (in_exception && !(cpu->cop0[COP0_SR] & 0x01u))
        PSX_CHECK_INTERRUPTS_RETURN();

    /* Mid path: unmasked IRQ already pending, ordinary compiled edge.
     * MotK VLC / FMV spend most BB edges here (sticky CD/VBlank bits).
     * Devices are already caught up via psx_advance_cycles, so skip
     * service/idle/savestate housekeeping and go straight to delivery. */
    if (!in_exception && g_exc_window_depth == 0 && !s_defer_switch_pending &&
        (i_stat & i_mask) != 0) {
        uint32_t check_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                   : s_compiled_interrupt_resume_pc;
        s_last_interrupt_check_pc = check_pc;
        s_last_interrupt_check_cycle = psx_get_cycle_count();
        g_ls_suppress_record++;
        total_checks++;
        if ((total_checks & 0x3FFFu) == 0) {
            extern void savestate_poll(CPUState* cpu, uint32_t resume_pc);
            extern void psx_netplay_poll_snap(CPUState* cpu, uint32_t resume_pc);
            extern void psx_selfcheck_poll(CPUState* cpu, uint32_t resume_pc);
            extern void psx_rewind_poll(CPUState* cpu, uint32_t resume_pc);
            savestate_poll(cpu, check_pc);
            /* Sticky CD/VBlank mid-path is MotK's FMV hot edge — without this
             * the RB snap ring never fills (pending save never polled). */
            psx_netplay_poll_snap(cpu, check_pc);
            psx_selfcheck_poll(cpu, check_pc);
            psx_rewind_poll(cpu, check_pc);
            debug_server_poll();
        }
        goto irq_deliver_eval;
    }

    {
        uint32_t check_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                   : s_compiled_interrupt_resume_pc;
        s_last_interrupt_check_pc = check_pc;
        s_last_interrupt_check_cycle = psx_get_cycle_count();
    }
    g_ls_suppress_record++;
    total_checks++;
    if ((total_checks & 0x3FFFu) == 0) {
        debug_server_poll();
    }

    /* SIO delayed IRQ delivery removed from here.
     * sio_tick() is now called only from SIO register accesses
     * (sio_read/sio_write) and I_STAT reads (memory.c).  The BIOS
     * pad detection sequence clears I_STAT bit 7 then polls I_STAT
     * waiting for it to re-appear.  If we tick here, the IRQ fires
     * during the delay loop BEFORE the clear, and the BIOS never
     * sees it. */
    /* Ape LOAD: libcard may poll nest/busy in RAM with no SIO MMIO, so
     * sio_tick never runs. Throttled nest-repair pump only. */
    if ((total_checks & 0xFFu) == 0) {
        extern void sio_ape_card_unstick_pump(void);
        sio_ape_card_unstick_pump();
    }

    interrupts_service_scheduled_events();

    /* Idle-loop cycle skip (psx_cycles.c): detect a side-effect-free poll
     * loop by its repeated same-PC checks and fast-forward guest time to the
     * next internal device event in whole loop quanta. Runs BEFORE the
     * deliverability evaluation below so an event raised by the skip is
     * delivered in this same check, exactly at the boundary real execution
     * would have taken it. Skip when an unmasked IRQ is already pending —
     * that is not an idle poll (FMV/VLC edges with sticky CD/VBlank bits),
     * and the fast path already noted when I_STAT was clear. */
    if ((i_stat & i_mask) == 0)
        psx_idle_note_check(cpu, s_last_interrupt_check_pc);

    /* User save states: this is a block-leader boundary with a known resume PC;
     * only act outside the exception handler so a restore's stack-unwind can't
     * strand a half-finished handler. Near-free when nothing is staged. A load
     * longjmps to the scheduler and never returns here. */
    if (!in_exception && g_exc_window_depth == 0) {
        extern void savestate_poll(CPUState* cpu, uint32_t resume_pc);
        extern void psx_netplay_poll_snap(CPUState* cpu, uint32_t resume_pc);
        extern void psx_selfcheck_poll(CPUState* cpu, uint32_t resume_pc);
        extern void psx_rewind_poll(CPUState* cpu, uint32_t resume_pc);
        savestate_poll(cpu, s_last_interrupt_check_pc);
        psx_netplay_poll_snap(cpu, s_last_interrupt_check_pc);
        psx_selfcheck_poll(cpu, s_last_interrupt_check_pc);
        psx_rewind_poll(cpu, s_last_interrupt_check_pc);
    }

    /* Deferred cooperative thread switch: honor at the next real thread-save
     * boundary (see s_defer_switch_* above). A
     * genuine in-exception ChangeThread was deferred because it was detected at a
     * poisoned point (the IRQ fired deep inside a nested call, e.g. the
     * async-poll callback, so the resume-PC latch desynced from the live GPRs).
     *
     * The dirty-RAM interpreter also pumps interrupts at synthetic transfer and
     * call-return sites. Those sites are precise enough to deliver hardware IRQs,
     * but not necessarily safe to snapshot a cooperative thread: the interpreter
     * may have committed a candidate resume PC while the live CPUState stack/GPRs
     * still describe the previous local frame. Keep the deferral pending there and
     * honor it only once execution reaches a normal interrupt poll with site 0.
     * Near-free when nothing is pending. g_exc_window_depth == 0: a bare
     * exception window (psx_syscall default path) is not a safe suspend
     * boundary either — the interpreted SaveContext is still running. */
    if (s_defer_switch_pending && !in_exception && g_exc_window_depth == 0) {
        if (psx_hle_scheduler_enabled()) {
            uint32_t from_tcb  = s_defer_switch_from;
            uint32_t to_tcb    = s_defer_switch_target;
            uint32_t resume_pc = s_last_interrupt_check_pc; /* materialized block PC */
            if (from_tcb == 0u || to_tcb == 0u ||
                psx_sched_current_tcb(cpu) != from_tcb) {
                /* STALE: the guest already re-scheduled cooperatively (PCB[0] no
                 * longer names the deferred thread) - abandon the deferral. This is
                 * the ONLY case we clear pending without honoring; dropping when a
                 * clean resume PC merely isn't available yet would LOSE the guest's
                 * ChangeThread and wedge (the bug this replaces). */
                s_defer_switch_pending = 0;
                s_defer_switch_target  = 0;
                s_defer_switch_from    = 0;
                debug_server_log_thread_event(33, cpu, from_tcb, to_tcb, resume_pc);
            } else if (g_cosim_dirty_pump_site != 0) {
                /* Not a real suspend boundary: dirty interpreter pump sites expose
                 * committed PCs for IRQ timing, but the matching CPUState may not
                 * be materialized yet. */
            } else if ((cpu->cop0[COP0_SR] & 0x01u) == 0) {
                /* Guest sits inside a masked critical section (IEc=0 — kernel
                 * SaveContext / EnterCriticalSection). Honoring a preemptive
                 * switch here abandons guest kernel state mid-write (the
                 * two-phase TCB save tear). Keep pending for the next
                 * unmasked boundary — HW defers IRQs under the same mask. */
            } else if (resume_pc != 0u && (resume_pc & 0x3u) == 0u &&
                       psx_is_dispatchable(resume_pc)) {
                /* Materialized clean boundary: re-save the deferred thread cleanly
                 * (this OVERWRITES any poisoned/sentinel EPC the guest handler wrote
                 * for it while nested), re-point PCB[0], and honor the switch. */
                extern int overlay_loader_shadow_native_thread_switch_bail(void);
                if (overlay_loader_shadow_native_thread_switch_bail())
                    PSX_CHECK_INTERRUPTS_RETURN();
                s_defer_switch_pending = 0;
                s_defer_switch_target  = 0;
                s_defer_switch_from    = 0;
                { extern uint32_t g_wedge_ctx_site;
                  g_wedge_ctx_site = 1u; }
                psx_sched_save_context(cpu, from_tcb, resume_pc);
                { extern uint32_t g_wedge_ctx_site;
                  g_wedge_ctx_site = 0u; }
                psx_sched_set_current_tcb(cpu, to_tcb);
                debug_server_log_thread_event(32, cpu, from_tcb, to_tcb, resume_pc);
                g_dirty_interp_active = 0;
                s_compiled_interrupt_resume_pc = 0;
                g_sched_escape.target_tcb = to_tcb;
                g_sched_escape.resume_pc  = 0;
                g_sched_escape.reason     = PSX_RUN_YIELD_TO_TCB;
                psx_kctx_escape_probe(cpu, (uint32_t)g_sched_escape.reason);
                longjmp(g_scheduler_jmpbuf, 1); /* unwind to psx_scheduler_run */
            }
            /* else: KEEP pending - this outermost boundary has no materialized
             * resume PC (both latches 0, e.g. a scheduled-event check not tied to a
             * block leader). Wait for the next block-leader boundary that does. */
        }
    }

    /* Dispatch-loop maintenance only when NOT inside the exception handler. */
    if (!in_exception) {
#if SIO_MODEL_CYCLE_PACED
        /* Builds without block-cycle accounting need a small dispatch-loop
         * SIO quantum. With PSX_ENABLE_BLOCK_CYCLES, psx_advance_cycles()
         * already drives SIO timing, so the fixed quantum would double-count.
         * arms shift/ack), so this gate never opens — per-call cost on
         * this hot path is one volatile load + one branch. */
#ifndef PSX_ENABLE_BLOCK_CYCLES
        if (g_sio_timing_active) {
            sio_tick_quantum();
        }
#endif
#endif
        dispatch_count++;
    }

    /* Event ring: generic i_stat-edge backstop. Catches raises from sites we
     * don't instrument precisely (memory.c MMIO acks, SIO, SPU). Bounded by
     * actual transitions, not by check frequency. */
    {
        static uint32_t s_last_istat = 0;
        if (i_stat != s_last_istat) {
            s_last_istat = i_stat;
            event_ring_record(EV_ISTAT_CHANGE, 0);
        }
    }

irq_deliver_eval:
    s_irq_path_eval++;
    /* Check if any interrupts are pending (INTC hardware or COP0 software). */
    if ((i_stat & i_mask) == 0 && sw_pending == 0) { irq_record_outcome(EV_NONE, 0, 0); PSX_CHECK_INTERRUPTS_RETURN(); }
    /* Nested delivery (hardware semantics). Real R3000A has no 'in exception'
     * gate — delivery is governed by SR alone. The handler normally runs with
     * IEc=0 (hardware bit-shift on entry), so the SR gates below block
     * re-entry faithfully on their own. A game that RE-ENABLES IEc inside the
     * handler is asking for a nested interrupt and real hardware delivers it:
     * Tomba2's lava attract demo parks in the kernel event-poll INSIDE the
     * VBlank handler waiting for the NEXT VBlank — the old unconditional
     * in_exception block starved it to ~1 fps (VBlank pending+unmasked,
     * ~1100 reentry blocks/s, 1 delivery/s). The synchronous-handler
     * machinery below is nesting-safe: the interrupted-context save
     * (saved_gpr/hi/lo) and owner state (prev_owner_fiber, prev_pending,
     * dispatch depth) are host-stack locals restored on unwind, and
     * in_exception is restored to its pre-delivery value at the epilogue.
     * Depth cap: a pathological IEc-re-enable loop would recurse the host
     * stack; real hardware would wedge the guest instead — we stop nesting
     * there (counted) so the rings expose it. */
    if (in_exception) {
        /* Hole B — stale resume-context veto. A nested IRQ IS legal on
         * hardware inside a handler (IEc permitting, depth < 2), but ONLY
         * when this check can name the CURRENT guest PC. Two resume
         * sources exist: g_dirty_safe_resume_pc (committed by the dirty
         * pump for THIS check — fresh by construction) and
         * s_compiled_interrupt_resume_pc. The compiled latch is only fresh
         * for a psx_check_interrupts_at() block-leader check
         * (check_has_resume_pc); psx_check_interrupts_at restores the
         * previous value on return, so BETWEEN handler block leaders it
         * still holds the OUTER interrupted frame's PC. A plain
         * psx_check_interrupts() — e.g. the generated dispatch
         * return-boundary with stop_addr==0 after a handler function
         * C-returns (cpu->pc==0 is a HOST artifact; the guest continuation
         * lives in ra/dispatch machinery, not cpu->pc) — would latch that
         * foreign PC as EPC while saved_gpr[] snapshots handler-live
         * registers: the foreign-PC + handler-regs poison class.
         * Hardware would record the CURRENT PC (inside the handler);
         * we have no faithful guest PC to use at this boundary, so the
         * faithful action is to DEFER delivery to the next real
         * block-leader check, which runs _at(handler_pc) with the correct
         * latch. I_STAT stays pending — nothing is lost, only delayed to
         * a context that can name its resume PC. */
        if (!check_has_resume_pc && g_dirty_safe_resume_pc == 0u) {
            g_nestgate_noctx++;
            exception_reentry_blocks++;
            irq_record_outcome(EV_IRQ_GATE, GATE_BAD_RESUME, 0);
#ifdef PSX_COSIM
            COSIM_IRQ_NOTE(2u);
#endif
            PSX_CHECK_INTERRUPTS_RETURN();
        }
        /* Refinements over plain SR gating (first attempt wedged BOOT at
         * f436): (1) never nest while an RFE/escape unwind is in flight —
         * the guest's RFE pops SR (IEc back to 1) BEFORE the host escape
         * completes, and a delivery in that window lands in half-unwound
         * machinery; (2) one nesting level only — enough for the
         * wait-inside-handler idiom, no host-stack pyramids. */
        if (exception_nest_depth >= 2 ||
            g_rfe_escape_pending ||
            g_exc_escape_reason != PSX_EXC_ESCAPE_NONE ||
            !(cpu->cop0[COP0_SR] & 0x01)) {
            /* Per-guard veto attribution (always-on counters, freeze_check):
             * which refinement is actually vetoing nested delivery. A wedge
             * where ONE guard dominates for thousands of frames names the
             * false veto (Tomba2 Whoopee-logo forensics 2026-07-03). */
            if (exception_nest_depth >= 2)                        g_nestgate_depth++;
            else if (g_rfe_escape_pending)                        g_nestgate_rfepend++;
            else if (g_exc_escape_reason != PSX_EXC_ESCAPE_NONE)  g_nestgate_escreason++;
            else                                                  g_nestgate_iec++;
            exception_reentry_blocks++;
            irq_record_outcome(EV_IRQ_GATE, GATE_IN_EXCEPTION, 0);
#ifdef PSX_COSIM
            COSIM_IRQ_NOTE(2u);
#endif
            PSX_CHECK_INTERRUPTS_RETURN();
        }
        /* IEc re-enabled inside the handler: fall through to the SR gates
         * and deliver a nested exception, as hardware would. */
    }

    /* Post-exception cooldown: let at least one block of guest time elapse after
     * RFE before the next delivery. Gated on the guest-cycle deadline (not a
     * per-call countdown) so compiled and interp agree on the delivery cycle. */
    if (post_exception_cooldown_until != 0) {
        if (psx_get_cycle_count() < post_exception_cooldown_until) {
            irq_record_outcome(EV_IRQ_GATE, GATE_COOLDOWN, 0);
#ifdef PSX_COSIM
            COSIM_IRQ_NOTE(3u);
#endif
            PSX_CHECK_INTERRUPTS_RETURN();
        }
        post_exception_cooldown_until = 0;  /* window elapsed */
    }

    /* Check COP0 SR: IEc (bit 0) must be set, and IM2 (bit 10) must be set. */
    uint32_t sr = cpu->cop0[COP0_SR];
    if (!(sr & 0x01)) {
        irq_record_outcome(EV_IRQ_GATE, GATE_SR_IE, 0);
#ifdef PSX_COSIM
        COSIM_IRQ_NOTE(4u);
#endif
        PSX_CHECK_INTERRUPTS_RETURN();
    }   /* Interrupts globally disabled */
    /* Deliverability per source: the INTC line needs SR.IM2; software
     * interrupts need only their own IM bit (already folded into sw_pending,
     * recomputed here against the CURRENT sr — the fast-path snapshot above
     * may predate an SR write earlier in this same check). */
    sw_pending = cpu->cop0[COP0_CAUSE] & sr & 0x0300u;
    int hw_deliverable = ((i_stat & i_mask) != 0) && ((sr & (1 << 10)) != 0);
    if (!hw_deliverable && sw_pending == 0) {
        irq_record_outcome(EV_IRQ_GATE, GATE_SR_IM2, 0);
#ifdef PSX_COSIM
        COSIM_IRQ_NOTE(5u);
#endif
        PSX_CHECK_INTERRUPTS_RETURN();
    } /* No deliverable interrupt source (hw masked and no sw pending) */

    /* Architectural take-PC = the resume PC (same selection the async-RFE block
     * below uses): the dirty-interp commits the exact interrupted instruction in
     * g_dirty_safe_resume_pc; compiled code passes its block-entry PC via
     * psx_check_interrupts_at -> s_compiled_interrupt_resume_pc. Combined with the
     * event's `mode`, this is the take-point for the cross-backend diff. */
    {
        extern uint32_t g_dirty_safe_resume_pc;
        uint32_t take_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                  : s_compiled_interrupt_resume_pc;
        irq_record_outcome(EV_IRQ_DELIVER, 0, take_pc);
    }
    g_irq_deliver_count++;
    if ((i_stat & i_mask) & (1u << IRQ_VBLANK)) g_vblank_deliver_count++;
    if ((i_stat & i_mask) & (1u << IRQ_CDROM))  g_cdrom_deliver_count++;
    /* IRQ-delivery context ring (MMX6 VSync-vs-CD-DMA hunt). Capture, at every IRQ
     * delivery, whether the kernel VSync callback-block word at 0x80079D44 is the
     * clobbered game value AND whether a CD DMA (ch3) is mid-transfer / a DMA is
     * executing. If VBlank gets delivered with d44 already==0x016F0110 while the CD
     * DMA is active, that is ChatGPT's class (c)+(#2): IRQ delivered in the DMA
     * clobber window because the CPU isn't stalled / the event wasn't torn down. */
    {
        extern int dma_cdrom_transfer_active(void);
        extern int g_dma_exec_depth;
        extern uint64_t s_frame_count;
        g_irqctx_ring[g_irqctx_seq & (IRQCTX_RING_CAP - 1u)] = (IrqCtxEntry){
            .seq = g_irqctx_seq, .cycle = psx_get_cycle_count(),
            .frame = (uint32_t)s_frame_count, .istat = i_stat, .imask = i_mask,
            .sr = cpu->cop0[COP0_SR], .d44 = cpu->read_word(0x80079D44u),
            .cdrom_active = (uint32_t)dma_cdrom_transfer_active(),
            .dma_depth = g_dma_exec_depth,
            .is_vblank = (uint32_t)(((i_stat & i_mask) & (1u << IRQ_VBLANK)) != 0),
        };
        g_irqctx_seq++;
    }
    ls_note_exception_entry();
    /* Nested delivery: remember whether we interrupted an OUTER handler so
     * the epilogue restores in_exception to the pre-delivery value instead
     * of clearing it (a nested level-2 exit must leave level-1 flagged). */
    int prev_in_exception = in_exception;
    /* Per-level exception state: g_exception_real_epc / g_exc_escape_reason /
     * g_rfe_escape_pending are single-slot globals written during THIS
     * delivery (:2385-2386, :2346) and by the guest handler's RFE marks. A
     * NESTED delivery (IRQ-B inside IRQ-A's handler window) overwrites all
     * three; without a restore, IRQ-A's exit classification reads IRQ-B's
     * leftovers — real_epc especially, where the shared wait-PC coincidence
     * (vsync_wait_n_b A600/A648, BR2 :4661 specimen #4) makes the wrong EPC
     * match cpu->pc and mis-fire same_thread_restore. Snapshot the outer
     * frame's values here (before :2346 clears pending) and restore them in
     * the epilogue next to in_exception. */
    uint32_t prev_real_epc       = g_exception_real_epc;
    int      prev_escape_reason  = g_exc_escape_reason;
    int      prev_rfe_pending    = g_rfe_escape_pending;
    /* s_entry_gpr_hash is the same single-slot class: a nested delivery
     * overwrites it below (saved_gpr block), so the outer frame's exit-time
     * RFE hash-compares would read the INNER frame's entry image and
     * spuriously bump g_tcb_ctx_gen. Snapshot/restore it with the rest. */
    uint32_t prev_entry_gpr_hash = s_entry_gpr_hash;
    in_exception = 1;
    exception_nest_depth++;
    exception_entries_total++;
    uint32_t pre_handler_istat = i_stat;  /* snapshot for cooldown decision */

    /* Set COP0 Cause: ExcCode=0 (interrupt). The ~0x7C mask deliberately
     * preserves the whole IP field, because a pure software interrupt must
     * present the guest-written IP0/IP1 bits unmodified (the guest's dispatcher
     * discriminates stages by exactly those bits — see the sw_pending rationale
     * at the top of this function).
     *
     * IP2 specifically is NOT set here. It is combinational and has a single
     * owner, psx_irq_refresh_cause_ip2(), which already tracks the INTC line at
     * every point that line can move. Refreshing rather than OR-ing means a
     * delivery that races an ack cannot leave a stale bit behind, and a
     * software-interrupt delivery gets IP2 reflecting the true line state
     * instead of whatever bit 10 happened to be left as. */
    cpu->cop0[COP0_CAUSE] = (cpu->cop0[COP0_CAUSE] & ~0x7C) | (0 << 2);
    psx_irq_refresh_cause_ip2();

    /* Push SR exception stack: shift bits [5:0] left by 2. */
    cpu->cop0[COP0_SR] = (sr & ~0x3F) | ((sr & 0x0F) << 2);

    /* EPC: set to a sentinel value. The recompiled exception handler reads
     * memory at [EPC] to check for COP2 branch delay. We use a dedicated
     * address in the kernel scratch area.  Address 0x80000048 is chosen
     * because it's between the exception vectors (0x80-0xBF) and the
     * kernel data pointer area (0x100+), and not used by the BIOS.
     *
     * The sentinel is the HOST escape token for the SYNCHRONOUS handler: when the
     * recompiled handler RFEs to it while in_exception, psx_unknown_dispatch /
     * dirty_ram_dispatch longjmp back here and resume the interrupted code via the
     * host-GPR-restore below. This is unchanged (Tomba 1 / MMX6 / Ape rely on it). */
    /* Fix B: COP0.EPC = the REAL interrupted resume PC, NOT a sentinel. The recompiled
     * BIOS exception handler saves COP0.EPC into the interrupted thread's TCB EPC slot,
     * so a thread suspended here (ChangeThread) resumes at its OWN real PC — never via a
     * single global that the next thread's IRQs overwrite (the MMX6 cooperative-thread
     * freeze). The host escape out of the nested synchronous handler is keyed on the
     * RFE-pending flag (psx_rfe_mark_escape / psx_rfe_escape_check), not on pc==sentinel.
     *
     * real_pc = the committed interrupted PC, latched by the delivery site (the dirty
     * pump exposes g_dirty_safe_resume_pc; a compiled block-leader check exposes
     * s_compiled_interrupt_resume_pc). When BOTH are 0 the IRQ was taken at a clean
     * trampoline boundary (the interrupted function already returned, pc was 0) — there
     * is no mid-function resume PC, so fall back to the legacy sentinel + saved_gpr path
     * for THIS delivery only (reason = LEGACY_SENTINEL gates the saved_gpr restore and
     * disarms the RFE-flag escape). */
    g_rfe_escape_pending = 0;
    {
        uint32_t real_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc
                                                  : s_compiled_interrupt_resume_pc;
        /* Top-level flush_resume / savestate: resync cleared the latches and
         * the first IRQ may fire before any BB edge republishes them. Prefer
         * cpu->pc (already set to the resume target) over the sentinel so
         * EPC/saved_gpr stay on the real same-thread path. */
        if (real_pc == 0u) {
            extern int psx_scheduler_top_level_resume_active(void);
            if (psx_scheduler_top_level_resume_active() &&
                cpu->pc != 0u && (cpu->pc & 3u) == 0u) {
                uint32_t phys = cpu->pc & 0x1FFFFFFFu;
                if (phys < 0x00200000u ||
                    (phys >= 0x1FC00000u && phys < 0x1FC80000u))
                    real_pc = cpu->pc;
            }
        }
        /* Accept the real resume PC from guest RAM (<2MB) OR the BIOS ROM
         * window. The old RAM-only guard rejected ROM-space block leaders
         * (e.g. OpenBIOS mcWaitForStatus spinning at 0xBFC076xx during a
         * card op), forcing EVERY such delivery onto the legacy sentinel.
         * A compiled handler escapes the sentinel host-side, so SCPH1001
         * never noticed — but an INTERPRETED handler (OpenBIOS: the patch
         * slots unbless the exception handler) saves/restores EPC
         * architecturally through the TCB, churning the sentinel through
         * guest state thousands of times per frame until one interleaving
         * leaves it unrepaired (observed as a torn IntRP walk and a wild
         * dispatch to 0x54000000 during the first memcard write at boot).
         * ROM acceptance is gated on psx_is_dispatchable so a non-leader
         * ROM pc still falls back to the sentinel (pre-fix behavior);
         * RAM acceptance is unchanged byte-for-byte. */
        uint32_t real_phys = real_pc & 0x1FFFFFFFu;
        int resume_in_ram  = real_phys < 0x00200000u;
        int resume_in_rom  = real_phys >= 0x1FC00000u && real_phys < 0x1FC80000u &&
                             psx_is_dispatchable(real_pc);
        if (real_pc != 0u && (real_pc & 0x3u) == 0u &&
            (resume_in_ram || resume_in_rom)) {
            cpu->cop0[COP0_EPC]  = real_pc;     /* architectural: the real resume PC */
            g_exception_real_epc = real_pc;
            g_exc_escape_reason  = PSX_EXC_ESCAPE_NONE; /* set at the actual RFE/SYSCALL return */
        } else {
            uint32_t sentinel = PSX_EXC_SENTINEL_PC;
            cpu->write_word(sentinel, 0x00000000u); /* NOP, read by the handler's BD check */
            cpu->cop0[COP0_EPC]  = sentinel;
            g_exception_real_epc = sentinel;
            g_exc_escape_reason  = PSX_EXC_ESCAPE_LEGACY_SENTINEL;
        }
        /* Plain-latch detector: this delivery's EPC came from the persistent
         * s_compiled_interrupt_resume_pc latch on a check that carried NO
         * fresh resume PC (plain psx_check_interrupts) and no dirty safe PC.
         * The latch value is the armed dispatch-entry PC (or an _at-restored
         * prev), not necessarily the guest's current position — the
         * consumption-order pairing writer A needs. */
        if (!check_has_resume_pc && g_dirty_safe_resume_pc == 0u &&
            real_pc != 0u && real_pc == s_compiled_interrupt_resume_pc)
            plainlatch_note(cpu, real_pc);
#ifdef PSX_COSIM
        cosim_irq_note(cpu, 1u, real_pc, g_dirty_safe_resume_pc,
                       s_compiled_interrupt_resume_pc, sr);
#endif
        /* Ring exit-half init: record the entry-side resume selection now; the
         * exit fields are filled at the restore decision below. No nesting is
         * possible between here and there (in_exception blocks re-entry), so
         * (g_irqctx_seq - 1) is this delivery's entry. */
        {
            IrqCtxEntry *e = &g_irqctx_ring[(g_irqctx_seq - 1u) & (IRQCTX_RING_CAP - 1u)];
            e->take_pc  = real_pc;
            e->real_epc = g_exception_real_epc;
            e->exit_pc = 0; e->exit_reason = 0; e->same_thread = 0;
            e->restored = 0; e->v1_exit = 0; e->v1_saved = 0;
            e->ra_exit = 0; e->ra_saved = 0; e->redirects = 0;
            e->entry_sp   = cpu->gpr[29];
            { extern int g_cosim_dirty_pump_site;
              e->pump_site = (uint32_t)g_cosim_dirty_pump_site; }
        }
    }

    /* Save the interrupted code's full register state.
     *
     * On real hardware, the exception handler saves all GPRs to the
     * TCB save area at entry, and ReturnFromException restores them
     * before jumping back to EPC.  The interrupted code always gets
     * its exact pre-exception register values back.
     *
     * In our model, the recompiled handler runs as a C function and
     * its `return;` goes back here — not to EPC.  The handler's
     * normal exit path (0xBFC10944) restores registers from the
     * kernel jmpbuf (intended for longjmp to WaitEvent's caller),
     * which corrupts the interrupted code's registers.
     *
     * We save all GPRs/HI/LO before the handler and restore them
     * after, so the interrupted code resumes with its original state
     * — matching real hardware behaviour. */
    uint32_t saved_gpr[32];
    uint32_t saved_hi, saved_lo;
    for (int i = 0; i < 32; i++) saved_gpr[i] = cpu->gpr[i];
    saved_hi = cpu->hi;
    saved_lo = cpu->lo;
    /* Register-image hash at exception entry: guest-side materialization
     * points (psx_rfe_mark_escape, traps.c syscall-3 manual RFE) compare
     * the live image against this snapshot to decide whether
     * g_tcb_ctx_gen must advance — see the hash-gated block above
     * psx_rfe_mark_escape. */
    s_entry_gpr_hash = psx_gpr_image_hash(cpu);

    /* Same-thread discriminator input (mmx6_card_load_regression_state): the
     * kernel's CURRENT-TCB pointer at exception ENTRY. PCB ptr lives at kernel
     * 0x108; PCB[0] = running thread's TCB. ChangeThread inside the handler
     * moves PCB[0] to the new thread, so entry-vs-exit TCB equality is the
     * STRUCTURAL "no thread switch happened" test — unlike PC equality, it is
     * immune to two threads parked at the SAME guest PC (shared spin loops:
     * MMX6's card poll), where the PC heuristic force-restores the OLD thread's
     * GPRs into the NEW thread. */
    extern uint32_t psx_read_word(uint32_t addr);   /* memory.c (plain RAM read) */
    uint32_t entry_pcb = psx_read_word(0x108u);
    uint32_t entry_tcb = entry_pcb ? psx_read_word(entry_pcb & 0x1FFFFFFFu) : 0u;
    /* Context-materialization generation at entry: any TCB save/restore
     * (host scheduler switch, fiber resume, guest RFE ctx reload) during the
     * handler window bumps g_tcb_ctx_gen and means cpu->gpr[] was
     * re-materialized from a TCB — saved_gpr is then stale. Catches the
     * PCB[0] round-trip (A->B->A) that leaves entry_tcb == exit_tcb while the
     * register file changed twice (BR2 :4669/:4670 wild-jalr residual). */
    extern uint64_t g_tcb_ctx_gen;
    uint64_t entry_ctx_gen = g_tcb_ctx_gen;
    /* irqctx TCB probe entry half: snapshot PCB[0] chain + the interrupted
     * thread's committed ctx image (EPC/SP slots in its TCB save area). */
    {
        IrqCtxEntry *e = &g_irqctx_ring[(g_irqctx_seq - 1u) & (IRQCTX_RING_CAP - 1u)];
        e->entry_pcb     = entry_pcb;
        e->entry_tcb     = entry_tcb;
        e->entry_tcb_epc = entry_tcb ? psx_read_word((entry_tcb & 0x1FFFFFFFu) + 0x88u) : 0u;
        e->entry_tcb_sp  = entry_tcb ? psx_read_word((entry_tcb & 0x1FFFFFFFu) + 0x7Cu) : 0u;
    }
    /* Wedge ring op2: a delivery whose architectural EPC lands in the
     * OpenBIOS thread-switch window — gpr[] here is what the exception
     * handler will save into the TCB (and what saved_gpr snapshots). */
    if (pcctx_window(g_exception_real_epc))
        pcctx_log(cpu, 2u, g_exception_real_epc, cpu->gpr[10], 0u,
                  i_stat & i_mask, entry_tcb);
    /* Wild-sp IRQ entry probe (f3117: fatal swctx approach carried
     * gpr[29]=0x20 — a ctx restore delivered a non-pointer sp). If the
     * interrupted context's sp is a small non-pointer value, the poison
     * was already live at IRQ entry; log op=3 into swctx_ring. */
    if (saved_gpr[29] != 0u && saved_gpr[29] < 0x1000u)
        swctx_log(cpu, 3u, g_exception_real_epc);

    /* Dispatch the BIOS exception handler.
     * BEV (SR bit 22) selects between 0x80000080 and 0xBFC00180.
     *
     * setjmp is placed here so ReturnFromException (longjmp code 1)
     * and RestoreState (longjmp code 2) can escape the handler call
     * tree.
     *
     * The loop handles the PSX VSync mechanism (SaveState/RestoreState):
     *   - Code 0: normal entry — dispatch the handler.
     *   - Code 2: RestoreState redirect — re-dispatch to cpu->pc
     *     (e.g. VSync callback loop at 0xBFC421D8), still in exception
     *     context.  The redirected code eventually calls ReturnFromException.
     *   - Code 1: ReturnFromException — exit the loop entirely. */
    uint32_t target_pc;
    if (sr & 0x00400000u) {
        target_pc = 0xBFC00180u;
    } else {
        uint32_t w0 = cpu->read_word(0x80000080u);
        uint32_t w1 = cpu->read_word(0x80000084u);
        /* The RAM exception vector is normally a LUI/ADDIU pair that
         * materializes the installed handler address in a scratch register
         * before transferring to it.  The host-side fast path decodes that
         * pair and dispatches straight to the target, so it must also commit
         * the pair's architectural register result.  Vigilante 8's handler
         * uses $k0 as its table base on its very first instruction; leaving
         * the interrupted value in $k0 made it load a BIOS instruction word
         * (0xAD400000) as a jump target.
         *
         * Only take that decode when the vector really is the
         * `lui $r,hi ; addiu $r,$r,lo` materialization.  OpenBIOS installs a
         * kernel-call gate trampoline at the vector instead — the same format
         * InitSyscall memcpy's to A0/B0/C0 — whose words are not LUI/ADDIU.
         * Decoding them produced a wild target (0xFFFF8040 at frame 648).
         * When the stub pattern is absent, dispatch the vector itself and let
         * the trampoline execute, matching the A0/B0/C0 fall-through. */
        uint32_t lui_rt  = (w0 >> 16) & 31u;
        uint32_t addiu_rs = (w1 >> 21) & 31u;
        uint32_t addiu_rt = (w1 >> 16) & 31u;
        int is_lui_addiu =
            (w0 >> 26) == 0x0Fu &&          /* LUI   $r, imm16 */
            (w1 >> 26) == 0x09u &&          /* ADDIU $r, $r, imm16 */
            addiu_rs == addiu_rt &&         /* addiu $r,$r (not $r,$other) */
            addiu_rs == lui_rt &&           /* same $r the LUI wrote */
            addiu_rt != 0u;                  /* not $zero */
        if (is_lui_addiu) {
            uint32_t hi_val = (w0 & 0xFFFFu) << 16;
            int16_t lo_val = (int16_t)(w1 & 0xFFFFu);
            target_pc = hi_val + (uint32_t)(int32_t)lo_val;
            cpu->gpr[addiu_rt] = target_pc;
        } else {
            target_pc = 0x80000080u;
        }
    }

    /* Record which fiber owns this setjmp. Any subsequent longjmp must
     * happen on this same fiber; if a non-owner fiber needs to longjmp
     * it must switch back here first (see deferred_exception_longjmp). */
    void *prev_owner_fiber = g_exception_owner_fiber;
    int   prev_pending = g_pending_exception_longjmp;
    g_exception_owner_fiber = psx_fiber_current();
    g_pending_exception_longjmp = 0;
    /* A bail unwind can never be in flight at exception entry: bail-mode
     * returns skip every block leader, so psx_check_interrupts is never
     * reached while g_psx_call_bail is set.  If it ever is, count the
     * anomaly and clear so the handler dispatch isn't poisoned. */
    if (g_psx_call_bail) {
        g_psx_bail_anomaly++;
        g_psx_call_bail = 0;
        { extern void psx_bail_discard_state(void); psx_bail_discard_state(); }
    }
    /* The static BIOS exception handler is not dirty-RAM-interp code. Clear the
     * interp mode flag across the handler dispatch so events recorded inside it
     * are tagged STATIC. The restore sits after the loop the longjmp lands in,
     * so the EPC-sentinel longjmp can't leave the flag wrong. */
    int prev_interp_active = g_dirty_interp_active;
    g_dirty_interp_active = 0;
    /* Ape memcard fix #3 (2026-07-07): clear the dirty-interp resume-PC latch
     * across the handler dispatch, exactly like g_dirty_interp_active above.
     *
     * The interrupted dirty block set g_dirty_safe_resume_pc = its committed PC
     * and left it LIVE across its own psx_check_interrupts call (the dirty pump
     * only restores it AFTER that call returns). Without clearing it here, a
     * NESTED interrupt taken inside the handler — e.g. a VBLANK delivered while
     * the kernel's async-poll memory-card callback runs (in_exception, IEc
     * re-enabled) — inherits the OUTER interrupted block's stale resume PC as its
     * EPC. same-thread-restore then matches (cpu->pc == that stale EPC) and
     * resumes the OUTER block with the CALLBACK's registers: the Ape memcard
     * consumer at 0x801382CC gets v1 (jumptable index) = the callback's pointer
     * 0x800B4E30, bounds-check already passed, `jr jumptable[garbage]` faults
     * (DISPATCH FATAL misaligned 0x3) — or, in the soft variant, drives a wrong
     * branch that skips DeliverEvent(0xF0000011,4) and the card scene wedges.
     * (irqctx_ring proof: exit_pc=0x801382CC, ra_saved=0x80010094 [callback],
     * v1_saved=0x800B4E30, restored=1.)
     *
     * Cleared here so a nested delivery latches the ACTUALLY-running code's PC:
     * the callback's own dirty pump re-sets g_dirty_safe_resume_pc for its
     * blocks, and compiled handler code uses s_compiled_interrupt_resume_pc.
     * Restored after the dispatch loop (below), which the RFE/escape longjmp
     * lands in — so the escape can't leave the latch wrong. A/B off:
     * PSX_EXC_CLEAR_RESUME_LATCH=0. */
    static int s_clear_resume_latch = -1;
    if (s_clear_resume_latch < 0) {
        const char *e = getenv("PSX_EXC_CLEAR_RESUME_LATCH");
        s_clear_resume_latch = (e && *e) ? atoi(e) : 1;
    }
    uint32_t saved_dirty_resume_pc = g_dirty_safe_resume_pc;
    if (s_clear_resume_latch) g_dirty_safe_resume_pc = 0;
    /* Wall-time sampler phase: the handler dispatch runs recompiled static
     * BIOS text. Same save/restore contract as g_dirty_interp_active above —
     * the restore sits after the setjmp loop, covering longjmp landings. */
    extern int g_exec_phase;
    int prev_exec_phase = g_exec_phase;
    g_exec_phase = 3;
    /* Dispatch-depth contract across the async handler (Tomba 2 splash, post
     * overlay-floor fix). The interrupt can be delivered from a NESTED dispatch
     * (the local-flow pump runs inside dirty_ram_dispatch at depth > 0). The
     * handler must run as its OWN outermost context (so its tail-call trampoline
     * flattens), and a ReturnFromException longjmp skips the handler frames'
     * `--g_psx_dispatch_depth` decrements — so we cannot leave the counter at 0.
     * Save the interrupted code's nesting here and RESTORE it after the handler;
     * otherwise the outer frames unwind below zero (dispatch_depth -> -1), the
     * `outermost` test misfires, and the top-level dispatch returns to PC=0
     * ("execution completed" abnormal exit). */
    int saved_dispatch_depth = g_psx_dispatch_depth;
    g_psx_dispatch_depth = 0;
    /* Nested delivery clobber guard: exception_jmpbuf is a single global, so a
     * nested exception's setjmp overwrites the OUTER frame's context. The outer
     * handler's later RFE would then longjmp into the dead inner frame (host
     * stack corruption — first hit by Jackie Chan Stuntmaster's software-
     * interrupt dispatcher, which nests by design). Save the armed frame here
     * and restore it in the epilogue so each nesting level's RFE lands in its
     * own live frame. */
    jmp_buf saved_exception_jmpbuf;
    int      saved_exc_jmpbuf_live = s_exc_jmpbuf_live;
    uint64_t saved_exc_jmpbuf_tag  = s_exc_jmpbuf_tag;
    memcpy(&saved_exception_jmpbuf, &exception_jmpbuf, sizeof(jmp_buf));
    g_exc_setjmp_epoch++;   /* new setjmp frame armed (see decl above) */
    /* Arm the liveness token in lockstep with the setjmp below: while the
     * for(;;) loop is inside its frame, exception_jmpbuf is a valid longjmp
     * target; the epilogue restore rewinds both to the saved (outer or dead)
     * state. */
    s_exc_jmpbuf_live = 1;
    s_exc_jmpbuf_tag  = ++s_exc_jmpbuf_armseq;
    int handler_jmp_val = -1;   /* diagnostic: how the handler dispatch exited */
    for (;;) {
        int jmp_val = setjmp(exception_jmpbuf);
        handler_jmp_val = jmp_val;
        if (jmp_val == 2) {
            /* RestoreState redirect: re-dispatch to cpu->pc.
             * GPRs were already set by RestoreState — do NOT restore.
             * Stay in exception context so ReturnFromException works. */
            g_irqctx_ring[(g_irqctx_seq - 1u) & (IRQCTX_RING_CAP - 1u)].redirects++;
            g_psx_dispatch_depth = 0;
            debug_server_log_restore_event(3, cpu->pc, (uint32_t)jmp_val);
            target_pc = cpu->pc;
            continue;
        }
        if (jmp_val == 1) {
            g_psx_dispatch_depth = 0;
            debug_server_log_restore_event(4, cpu->pc, (uint32_t)jmp_val);
        }
        if (jmp_val == 0) {
            /* Normal entry (or after RestoreState redirect): dispatch. */
            psx_dispatch(cpu, target_pc);
        }
        /* jmp_val 0 (normal return) or 1 (ReturnFromException): done. */
        break;
    }
    /* This delivery's setjmp frame has exited: exception_jmpbuf must not be
     * longjmp'd to until the restore below reinstates the OUTER frame's
     * (still-live) content or the dead pre-delivery state. */
    s_exc_jmpbuf_live = 0;
    /* Restore previous exception-owner state. Supports nested exceptions
     * if they ever arise (uncommon but harmless). */
    g_exception_owner_fiber = prev_owner_fiber;
    g_pending_exception_longjmp = prev_pending;
    g_dirty_interp_active = prev_interp_active;
    /* Re-arm the OUTER frame's jmpbuf (see save at entry): after a nested
     * delivery returns, the outer handler is live again and its RFE must land
     * in the outer setjmp frame, not this exited one. The liveness token is
     * restored in lockstep: outermost deliveries rewind to live=0 (the saved
     * pre-arm state), so the stale jmp_buf bytes can never be targeted. */
    memcpy(&exception_jmpbuf, &saved_exception_jmpbuf, sizeof(jmp_buf));
    s_exc_jmpbuf_live = saved_exc_jmpbuf_live;
    s_exc_jmpbuf_tag  = saved_exc_jmpbuf_tag;
    /* Ape memcard fix #3: restore the resume-PC latch cleared at handler entry
     * (see above). Sits with the other post-dispatch-loop restores so an
     * RFE/RestoreState longjmp — which lands in the setjmp loop above — can't
     * strand it at 0. */
    if (s_clear_resume_latch) g_dirty_safe_resume_pc = saved_dirty_resume_pc;
    g_exec_phase = prev_exec_phase;
    /* Restore the interrupted code's dispatch nesting (see save above). The
     * handler's frames were unwound by longjmp without decrementing, so the
     * live counter is meaningless here — overwrite, don't decrement. */
    g_psx_dispatch_depth = saved_dispatch_depth;

    /* Restore the interrupted code's registers.
     *
     * The handler has done its work (acknowledged i_stat, delivered
     * events, etc.) via MMIO writes and RAM writes — those side
     * effects are in memory.  We restore GPRs so the interrupted
     * code continues with its pre-exception state.
     *
     * For SR: if the handler did ReturnFromException (RFE already
     * applied, IEc restored), we keep that.  If the handler exited
     * normally (jmpbuf path, no RFE), IEc is still 0 from the
     * exception push — we do RFE to pop the SR stack.
     *
     * Fix B: only restore saved_gpr on the LEGACY (jmpbuf / boundary-sentinel)
     * exit. On a real RFE/ReturnFromException the recompiled BIOS handler already
     * restored the RESUMED thread's GPRs from its TCB; overwriting them with our
     * saved_gpr would clobber the resumed thread with the state of the thread that
     * ENTERED the exception (the cross-thread corruption fix B exists to prevent). */
    /* Fix B refinement (2026-07-01, Tomba pause-menu wedge): restore the
     * interrupted GPRs whenever this resume returns to the SAME thread it
     * interrupted — either the LEGACY sentinel exit, OR a real-EPC RFE that
     * resumes at exactly the PC we installed as EPC (no ChangeThread happened).
     *
     * Real hardware saves and restores ALL GPRs across every exception, so a
     * transparent same-thread interrupt must give the interrupted code its exact
     * pre-exception registers back. The original Fix B skipped this for all
     * real-EPC resumes, trusting the recompiled BIOS handler's TCB restore — but
     * for a same-thread compiled resume that restore is incomplete, so a live
     * value held in a register across a block-leader IRQ check gets clobbered by
     * the handler. Concretely: Tomba's pause-menu frame-wait spin holds its loop
     * bound (256) in gpr[3] across 0x80016588; a VBLANK there returned gpr[3]=1,
     * so the wait exited early every frame and the menu never opened.
     *
     * A GENUINE ChangeThread resumes a DIFFERENT thread at its own PC (!= our
     * EPC); there the BIOS handler restored the NEW thread's GPRs from its TCB
     * and saved_gpr holds the thread that ENTERED the exception — restoring it
     * would reintroduce the MMX6 cooperative-thread corruption Fix B prevents. */
    /* Discriminator selector (verification + candidate fix,
     * mmx6_card_load_regression_state — the PC heuristic below was BISECTED as
     * the "A game data could not be found" regression B on MMX6 while being
     * the fix for Tomba's pause menu):
     *   PSX_SAME_THREAD_RESTORE=0  original Fix B (legacy-sentinel-only restore)
     *   PSX_SAME_THREAD_RESTORE=1  PC-equality heuristic (13c5e0c behavior)
     *   PSX_SAME_THREAD_RESTORE=2  kernel current-TCB equality (+ PC match)
     * Offline default remains mode 1. Netplay (env unset) uses mode 3:
     * same-TCB RFE/SYSCALL always restores — MotK menu Replay forked only
     * v0 when one peer's PC heuristic missed and left BIOS v0=1 while the
     * other restored the wait-loop load (0x5bd2) with matched RAM/cycles. */
    static int s_str_mode_env = -2; /* -2 unset; -1 = auto */
    int s_str_mode;
    if (s_str_mode_env == -2) {
        const char *e = getenv("PSX_SAME_THREAD_RESTORE");
        s_str_mode_env = (e && *e) ? atoi(e) : -1;
        if (s_str_mode_env < -1 || s_str_mode_env > 3) s_str_mode_env = -1;
    }
    {
        extern int psx_netplay_active(void);
        extern int psx_selfcheck_enabled(void);
        if (s_str_mode_env >= 0)
            s_str_mode = s_str_mode_env;
        else if (psx_netplay_active() || psx_selfcheck_enabled())
            s_str_mode = 3; /* netplay/selfcheck: TCB-stable always restore */
        else
            s_str_mode = 1;
    }
    extern uint32_t psx_read_word(uint32_t addr);   /* memory.c (plain RAM read) */
    uint32_t exit_pcb = psx_read_word(0x108u);
    uint32_t exit_tcb = exit_pcb ? psx_read_word(exit_pcb & 0x1FFFFFFFu) : 0u;
    int same_thread_resume = 0;
    if (s_str_mode == 1) {
        same_thread_resume =
            (g_exc_escape_reason != PSX_EXC_ESCAPE_LEGACY_SENTINEL) &&
            g_exception_real_epc != 0u &&
            same_guest_pc(cpu->pc, g_exception_real_epc);
    } else if (s_str_mode == 2) {
        same_thread_resume =
            (g_exc_escape_reason != PSX_EXC_ESCAPE_LEGACY_SENTINEL) &&
            g_exception_real_epc != 0u &&
            same_guest_pc(cpu->pc, g_exception_real_epc) &&
            entry_tcb != 0u && entry_tcb == exit_tcb;
    } else if (s_str_mode == 3) {
        /* Netplay: PCB[0] unmoved ⇒ same thread. Ignore exit-PC noise that
         * made mode-1 restore asymmetrically across peers (v0-only MotK
         * Replay forks). Genuine ChangeThread still skips (TCB moved). */
        same_thread_resume =
            (g_exc_escape_reason == PSX_EXC_ESCAPE_RFE_RETURN ||
             g_exc_escape_reason == PSX_EXC_ESCAPE_SYSCALL_RETURN) &&
            entry_tcb != 0u && entry_tcb == exit_tcb;
    }
    /* Cross-thread restore veto (mode 1): a genuine guest context restore —
     * ReturnFromException / in-exception ChangeThread — reloads the CURRENT
     * TCB's committed image (k0 = *(TCB+0x88) = its saved EPC). When an IntRP
     * callback moved dword_108->entry to a DIFFERENT thread whose resume PC
     * coincidentally equals the interrupted EPC (threads parked at shared
     * poll/spin PCs — the CD-wait loop), the PC-equality heuristic alone
     * cannot tell the resume apart and would overwrite the new thread's
     * faithfully-restored GPRs with the entering thread's saved_gpr — the
     * cross-thread corruption Fix B exists to prevent, reintroduced through
     * the shared-PC hole.
     *
     * entry_tcb (at take) vs exit_tcb (at escape) moving is the structural
     * proof that the guest resumed a different thread — and it is
     * escape_reason-INDEPENDENT: the handler may ChangeThread and exit via a
     * path that never sets RFE_RETURN/SYSCALL_RETURN, and threads parked at
     * shared wait PCs (vsync_wait_n_b's A600/A648 — multiple coroutine
     * threads, BR2 :4653/:4654/:4658 wild-jalr specimens) make the PC
     * coincidence routine, not rare. On hardware there is no saved_gpr — the
     * architectural TCB restore already installed the right thread's ctx —
     * so our restore is only correct when PCB[0] provably did not move.
     * Unconditional TCB-mismatch veto; the deferred-switch machinery keeps
     * PCB[0] naming the still-running thread, so it is unaffected. */
    if (s_str_mode == 1 && same_thread_resume &&
        entry_tcb != 0u && exit_tcb != 0u && entry_tcb != exit_tcb)
        same_thread_resume = 0;
    /* Round-trip veto (mode 1): entry_tcb == exit_tcb does NOT prove the
     * register file is unchanged — a guest ChangeThread A->B->A inside the
     * handler window (or any TCB ctx save/restore) leaves both endpoints on
     * the same TCB while cpu->gpr[] was re-materialized from a DIFFERENT
     * point in that thread's life. saved_gpr still holds the ENTRY snapshot;
     * restoring it installs stale registers over the latest TCB-restored
     * image — the foreign-a0 wild-jalr poison (:4669/:4670 specimens, where
     * s0 kept a stale 0x8D98 proving mid-function entry skipped the
     * prologue's s0=a0 write). g_tcb_ctx_gen advancing is the structural
     * proof that context machinery ran; on hardware the architectural TCB
     * restore owns the register file, so skip ours. */
    if (s_str_mode == 1 && same_thread_resume &&
        entry_ctx_gen != g_tcb_ctx_gen)
        same_thread_resume = 0;
    /* Same-thread completion of a SENTINEL (legacy) delivery via an explicit
     * guest RFE / ReturnFromException. The guest TCB never holds the host
     * sentinel (psx_assert_no_sentinel_pc), so the kernel's restore resumed
     * cpu->pc at an APPROXIMATE saved PC (typically a stale earlier dirty
     * boundary) — but with PCB[0] unmoved the TRUE continuation of the
     * interrupted code is the LIVE host chain below this frame. Exit exactly
     * like the legacy sentinel detector: restore the interrupted GPRs and
     * return pc=0 so the interrupted compiled leader continues natively.
     * Without this the approximate PC surfaces up the trampoline, severs the
     * live chain, and one hop later lands on an un-re-enterable mid-function
     * PC — the top-level "execution completed, PC=0" abnormal exit (Tomba 2
     * splash, frame 1385). A GENUINE in-handler switch (PCB[0] moved) skips
     * this and is honored/deferred by the scheduler block below.
     *
     * Exception: after netplay RB flush_resume, dispatch is top-level — there
     * is no live native chain. Publishing pc=0 there is GUEST_EXIT. Prefer the
     * compiled IRQ resume PC (or keep the post-RFE guest PC). */
    if (g_exception_real_epc == (uint32_t)PSX_EXC_SENTINEL_PC &&
        entry_tcb != 0u && entry_tcb == exit_tcb &&
        (g_exc_escape_reason == PSX_EXC_ESCAPE_RFE_RETURN ||
         g_exc_escape_reason == PSX_EXC_ESCAPE_SYSCALL_RETURN)) {
        same_thread_resume = 1;
        {
            extern int psx_scheduler_top_level_resume_active(void);
            if (psx_scheduler_top_level_resume_active()) {
                uint32_t resume = s_compiled_interrupt_resume_pc;
                if (resume == 0u)
                    resume = s_last_interrupt_check_pc;
                if (resume != 0u) {
                    if (psx_wildtgt_is_data(resume))
                        psx_wildtgt_note(cpu, resume, cpu->pc);
                    cpu->pc = resume;
                }
                /* else keep post-RFE cpu->pc — never publish 0 */
            } else {
                cpu->pc = 0;   /* continue the interrupted live chain */
            }
        }
    }
    int do_restore =
        (g_exc_escape_reason == PSX_EXC_ESCAPE_LEGACY_SENTINEL || same_thread_resume);
    /* Capture the escape reason before it is cleared below: the scheduler
     * honor gate near the end of this epilogue still needs it to recognize a
     * guest-committed cross-thread RFE/SYSCALL return. */
    const int exit_escape_reason = (int)g_exc_escape_reason;
    /* Ring exit-half: every delivery records which escape path it took and
     * whether the interrupted GPRs were restored (Tomba menu wedge evidence). */
    {
        IrqCtxEntry *e = &g_irqctx_ring[(g_irqctx_seq - 1u) & (IRQCTX_RING_CAP - 1u)];
        e->exit_pc     = cpu->pc;
        e->exit_reason = (uint32_t)g_exc_escape_reason;
        e->same_thread = (uint32_t)same_thread_resume;
        e->restored    = (uint32_t)do_restore;
        e->v0_exit     = cpu->gpr[2];
        e->v0_saved    = saved_gpr[2];
        e->v1_exit     = cpu->gpr[3];
        e->v1_saved    = saved_gpr[3];
        e->ra_exit     = cpu->gpr[31];
        e->ra_saved    = saved_gpr[31];
        /* irqctx TCB probe exit half: PCB[0] chain + committed ctx image of
         * whatever thread is current at the restore decision. */
        e->exit_pcb     = exit_pcb;
        e->exit_tcb     = exit_tcb;
        e->exit_tcb_epc = exit_tcb ? psx_read_word((exit_tcb & 0x1FFFFFFFu) + 0x88u) : 0u;
        e->exit_tcb_sp  = exit_tcb ? psx_read_word((exit_tcb & 0x1FFFFFFFu) + 0x7Cu) : 0u;
    }
    /* Latch the FIRST anomalous exit: handler returned pc==0 with no recognised
     * escape (the battle VBlank wedge signature). Records how psx_dispatch
     * exited (jmp_val) and the last dispatched guest function so the producer
     * of the stray pc==0 is identifiable. */
    if (cpu->pc == 0 && g_exc_escape_reason == PSX_EXC_ESCAPE_NONE) {
        g_irqanom_count++;
        if (g_irqanom_seq == 0) {
            uint32_t pcb = psx_read_word(0x108u);
            uint32_t tcb = pcb ? psx_read_word(pcb & 0x1FFFFFFFu) : 0u;
            g_irqanom_seq      = g_irqctx_seq;
            g_irqanom_jmpval   = handler_jmp_val;
            g_irqanom_lastfunc = g_debug_current_func_addr;
            g_irqanom_depth    = g_psx_dispatch_depth;
            g_irqanom_epc      = g_exception_real_epc;
            g_irqanom_k0       = cpu->gpr[26];
            g_irqanom_ra       = cpu->gpr[31];
            g_irqanom_sp       = cpu->gpr[29];
            g_irqanom_pcb0     = pcb;
            g_irqanom_tcb      = tcb;
            g_irqanom_tcb88    = tcb ? psx_read_word((tcb & 0x1FFFFFFFu) + 0x88u) : 0u;
            g_irqanom_cause    = cpu->cop0[COP0_CAUSE];
        }
    }
    uint32_t pre_restore_gpr10 = cpu->gpr[10];
    if (do_restore) {
        for (int i = 0; i < 32; i++) cpu->gpr[i] = saved_gpr[i];
        cpu->hi = saved_hi;
        cpu->lo = saved_lo;
        { extern uint32_t g_ctx_restore_tag; g_ctx_restore_tag = 1u; }
    }
    /* Wedge ring op3: exit decision for a window EPC. gpr10 carries the
     * PRE-restore live t2 — the value guest code (e.g. a TCB RFE) had
     * installed before do_restore clobbered it; when do_restore fired,
     * post-restore t2 == saved_gpr[10] == gpr10b anyway, so nothing is
     * lost. gpr10b is the IRQ-entry snapshot. A gpr10 != gpr10b mismatch
     * names guest-side register materialization the host restore overwrote. */
    if (pcctx_window(g_exception_real_epc))
        pcctx_log(cpu, 3u, g_exception_real_epc, pre_restore_gpr10, saved_gpr[10],
                  (uint32_t)g_exc_escape_reason |
                  ((uint32_t)do_restore << 8) |
                  ((uint32_t)same_thread_resume << 16),
                  exit_tcb);
    g_rfe_escape_pending = 0;
    g_exc_escape_reason  = PSX_EXC_ESCAPE_NONE;

    if (!(cpu->cop0[COP0_SR] & 0x01)) {
        uint32_t sr2 = cpu->cop0[COP0_SR];
        cpu->cop0[COP0_SR] = (sr2 & 0xFFFFFFF0u) | ((sr2 >> 2) & 0x0Fu);
    }

    /* Nested delivery: a level-2 exit must leave level-1 flagged, and must
     * hand the OUTER frame its own exception state back — this frame's
     * delivery overwrote the single-slot globals, so restore the snapshots
     * taken at entry. The outer frame's exit classification then reads its
     * own real_epc/escape_reason/pending, not this frame's leftovers. */
    in_exception = prev_in_exception;
    if (exception_nest_depth > 0) exception_nest_depth--;
    g_exception_real_epc = prev_real_epc;
    g_exc_escape_reason  = prev_escape_reason;
    g_rfe_escape_pending = prev_rfe_pending;
    s_entry_gpr_hash     = prev_entry_gpr_hash;

    /* Adaptive cooldown: if the handler acknowledged the interrupt (cleared
     * some I_STAT bits), the interrupt won't immediately re-fire and we need
     * no cooldown.  If I_STAT is unchanged (no handler claimed the interrupt),
     * give the main code a generous window to make progress — e.g. to let
     * the shell finish installing handlers.  On real hardware, the CPU
     * executes at least one instruction between exceptions; in our model
     * each "block" is many instructions, but the handler also consumes
     * hundreds of sub-dispatches per invocation. */
    if ((i_stat & i_mask) != 0 && i_stat == pre_handler_istat) {
        /* unclaimed: give main code guest-time to install handlers */
        post_exception_cooldown_until = psx_get_cycle_count() + POST_EXC_UNCLAIMED_COOLDOWN_CYCLES;
    } else {
        /* Claimed: the handler acknowledged at least one I_STAT bit. Per-source
         * policy (this used to be a blanket cooldown=0 — commit 6d2cb65 — which
         * pins main code under a fast-disc DMA flood: the interrupted block's
         * leader re-takes the exception before its body runs):
         *   - SIO (card reads): 128 consecutive SIO IRQs must fire within one
         *     blocking wait; any gap stalls the card protocol → re-fire now.
         *   - DMA/VBLANK/timer/etc: guarantee a few blocks of main-code
         *     progress between deliveries so a flood can't starve the loop. */
        uint32_t claimed = pre_handler_istat & ~i_stat;            /* bits handler cleared */
        uint32_t sio_active = (claimed | (i_stat & i_mask)) & (1u << IRQ_SIO0);
        post_exception_cooldown_until = sio_active
            ? 0  /* SIO: no cooldown — card reads need immediate back-to-back IRQs */
            : psx_get_cycle_count() + POST_EXC_CLAIMED_COOLDOWN_CYCLES;
    }
    if (g_ls_suppress_record > 0) g_ls_suppress_record--;

    /* In-exception thread switch (Ape Escape NEW GAME memcard scene).
     *
     * A game can run its OWN cooperative scheduler inside the kernel exception
     * handler: its VBlank/exception callback moves dword_108->entry (PCB[0], the
     * current-thread pointer) to the next thread, and ReturnFromException (0xF40)
     * then restores THAT thread. On real hardware the RFE atomically switches
     * execution to the new thread. (docs/psx_bios_disasm.txt: both ExceptionHandler
     * 0xC80 and ReturnFromException 0xF40 key off dword_108->entry.)
     *
     * Under the HLE TCB scheduler the interrupted thread is running via a
     * structured dispatch on the host stack. Returning normally here does NOT
     * transfer to the new thread — the generated block leader just falls through
     * to the interrupted thread's next block (it never re-reads cpu->pc). The
     * interrupted thread therefore keeps physically executing while PCB[0] already
     * names a different thread; a subsequent exception then saves the running
     * (old) thread's EPC into the NEW thread's TCB, corrupting it. That is the
     * Ape "Checking… MEMORY CARD" wedge: the transition thread's ec8 PC is written
     * into main's TCB EPC, main is later RFE'd there with main's regs, and its
     * store lands on the transition thread's TCB status word (kill → target_missing
     * forever). See ape_thread_smear_rootcause.md.
     *
     * Honor the switch exactly as a cooperative ChangeThread is honored: unwind to
     * psx_scheduler_run and dispatch whatever PCB[0] now points at, from its
     * committed TCB context (the guest handler already saved the interrupted
     * thread into ITS own TCB before the switch). Gated to the OUTERMOST exception
     * (prev_in_exception==0 → no live outer exception_jmpbuf frame to skip) and to
     * the HLE scheduler (the legacy fiber bridge has no g_scheduler_jmpbuf and
     * switches threads by fiber).
     *
     * Guest-committed cross-thread restore: an in-exception RFE /
     * ReturnFromException (or the in-exception syscall-3 path) already saved
     * the outgoing thread's context into its own TCB and loaded the incoming
     * thread's GPRs + EPC — the switch is architecturally DONE. Hardware RFE
     * does not gate on the new thread's TCB status word, so neither may we:
     * declining the honor returns into the interrupted frame still carrying
     * the NEW thread's register file, and the next indirect dispatch latches
     * a stale target (the CD wedge: SwitchThread jalr'ing t2=0x1F800028 saved
     * in the incoming thread's ctx). The outgoing context is already cleanly
     * committed by the guest, so unwind immediately — the defer path (which
     * restores the OUTGOING thread's regs to resume it transparently) would
     * un-commit the guest's RFE.
     *
     * prev_in_exception==0 stays required for NON-committed switches (the
     * defer machinery needs the outer frame's resume-PC latch). A committed
     * switch is different: the guest already performed it, so it must be
     * honored even when THIS delivery was itself nested inside an outer
     * exception — declining would return into the outer handler carrying the
     * new thread's register file (the same corruption, one level down). The
     * BIOS ExceptionHandler saves the interrupted context into PCB[0]'s TCB
     * unconditionally, so on hardware the outer handler simply resumes inside
     * itself later via that TCB — abandoning the host frame here mirrors that. */
    int guest_committed =
        (exit_escape_reason == PSX_EXC_ESCAPE_RFE_RETURN ||
         exit_escape_reason == PSX_EXC_ESCAPE_SYSCALL_RETURN);
    if ((prev_in_exception == 0 || guest_committed) && psx_hle_scheduler_enabled() &&
        entry_tcb != 0u && exit_tcb != 0u && entry_tcb != exit_tcb) {
        extern uint32_t psx_read_word(uint32_t addr);   /* memory.c (plain RAM read) */
        uint32_t new_state = psx_read_word(exit_tcb & 0x1FFFFFFFu);
        if (new_state == 0x4000u || guest_committed) {   /* runnable, or guest already committed */
            /* A native-only shadow pass must never commit the handler's TCB/RAM
             * changes or escape past the authoritative restore. Bail before
             * configuring either immediate or deferred scheduler state. */
            extern int overlay_loader_shadow_native_thread_switch_bail(void);
            if (overlay_loader_shadow_native_thread_switch_bail())
                PSX_CHECK_INTERRUPTS_RETURN();
            /* Fix #2: honor the switch ONLY at the outermost dispatch boundary,
             * where the outgoing thread's guest state is fully materialized in
             * CPUState. Nested inside a host call unit / dirty pump, the outgoing
             * thread's PC lives only in the resume-PC latch, which desyncs from the
             * live GPRs when the IRQ was taken deep inside a nested call (the
             * async-poll callback) — switching there commits a poisoned TCB context
             * and the resumed thread faults on a smeared jumptable index. */
            extern int g_call_unit_depth;
            int at_outermost = (g_psx_dispatch_depth == 0 && g_call_unit_depth == 0);
            /* Defer only when nested AND the outgoing thread has a valid resume PC
             * of its OWN (g_exception_real_epc — the architectural EPC latched for
             * THIS delivery). The guest handler's in-exception ReturnFromException
             * (traps.c syscall 3, in_exception path) has already restored the TARGET
             * thread's GPRs and set cpu->pc to the target's EPC; to resume the
             * OUTGOING thread transparently we must put cpu->pc back to ITS resume PC
             * as well, not leave it pointing at the target. If we have no clean
             * outgoing resume PC (sentinel / clean-trampoline boundary), or the
             * toggle is off, or we are already outermost, switch immediately. */
            /* Low BIOS/kernel code is already scheduler code; deferring it can
             * starve a target thread by re-entering the same VBlank EPC forever. */
            uint32_t epc_phys = g_exception_real_epc & 0x1FFFFFFFu;
            int low_kernel_epc = (epc_phys < 0x00010000u);
            /* Low BIOS/kernel code is already scheduler code; deferring it can
             * starve a target thread by re-entering the same VBlank EPC forever.
             * (Card-guard overrides were tried for Ape LOAD and did not help —
             * tip already defers like master; the hang is post-probe arming.) */
            int can_defer = defer_switch_enabled() && !low_kernel_epc && !at_outermost &&
                            g_exception_real_epc != 0u &&
                            (g_exception_real_epc & 0x3u) == 0u &&
                            g_exception_real_epc != (uint32_t)PSX_EXC_SENTINEL_PC &&
                            psx_is_dispatchable(g_exception_real_epc);
            if (guest_committed || !can_defer) {
                /* Outermost / no clean deferral: honor immediately — the guest
                 * handler's save of the outgoing thread is consistent here (or this
                 * is the pre-existing baseline path). Kind 34 marks the nested
                 * committed-switch honor (prev_in_exception != 0): the unwind
                 * below abandons the still-live OUTER exception frame, a case
                 * that never reached this gate before. */
                debug_server_log_thread_event(prev_in_exception ? 34u : 30u, cpu, entry_tcb, exit_tcb, cpu->pc);
                /* The longjmp skips psx_check_interrupts_at's restore of the compiled
                 * resume-PC latch; clear it so the next thread's block-leader delivery
                 * recomputes real_pc cleanly rather than inheriting a stale value. */
                s_compiled_interrupt_resume_pc = 0;
                /* This escape uses g_scheduler_jmpbuf (unwinding to psx_scheduler_run),
                 * NOT exception_jmpbuf — so it BYPASSES the landing above that restores
                 * g_dirty_interp_active. From the dirty-RAM entry poll the flag is 1
                 * and would LEAK across the unwind; we abandon the dirty-interp
                 * dispatch here, so it MUST be 0 (dirty_ram_interp.c ~205-210 contract;
                 * no-op from compiled code where the flag was already 0). */
                g_dirty_interp_active = 0;
                if (prev_in_exception != 0) {
                    /* Nested committed switch: this unwind abandons the OUTER
                     * psx_check_interrupts frame, whose setjmp context was
                     * restored into exception_jmpbuf by THIS delivery's
                     * epilogue (the saved_* locals above). On hardware the
                     * outer handler simply never completes on this activation —
                     * the BIOS ExceptionHandler already saved the interrupted
                     * (handler) context into PCB[0]'s TCB, so the outgoing
                     * thread resumes inside that handler when next scheduled.
                     * Mirror that here: mark the abandoned jmpbuf frame dead so
                     * no later RFE/escape can longjmp into it, drop the owner
                     * pointer (a stale owner would make deferred_exception_
                     * longjmp SwitchToFiber back into the dead frame), and
                     * clear the nesting bookkeeping this frame would have
                     * restored on a normal exit. */
                    s_exc_jmpbuf_live = 0;
                    s_exc_jmpbuf_tag  = 0;
                    g_exception_owner_fiber = NULL;
                    in_exception = 0;
                    exception_nest_depth = 0;
                }
                g_sched_escape.target_tcb = exit_tcb;
                g_sched_escape.resume_pc  = 0;
                g_sched_escape.reason     = PSX_RUN_YIELD_TO_TCB;
                psx_kctx_escape_probe(cpu, (uint32_t)g_sched_escape.reason);
                longjmp(g_scheduler_jmpbuf, 1); /* unwind to psx_scheduler_run; never returns */
            }
            /* Nested in host dispatch: DEFER. The guest handler has already saved a
             * POISONED context for the outgoing thread (latched PC ahead of the live
             * registers), but we do NOT switch off it. Instead resume the outgoing
             * thread transparently — restoring its clean pre-exception GPRs/HI/LO/SR
             * (do_restore above ran false for this genuine cross-thread case) — so it
             * finishes its nested calls; record the switch as pending and honor it at
             * the next outermost boundary (top of this function), re-saving the thread
             * cleanly there. Keep PCB[0] naming the STILL-RUNNING thread during the
             * interim so any interim exception saves into the right TCB (closes the
             * mis-save window the immediate switch used to avoid); the guest's intent
             * to run exit_tcb is preserved as the pending switch. Coalesces: the newest
             * guest ChangeThread wins the target. */
            for (int i = 0; i < 32; i++) cpu->gpr[i] = saved_gpr[i];
            cpu->hi = saved_hi;
            cpu->lo = saved_lo;
            { extern uint32_t g_ctx_restore_tag; g_ctx_restore_tag = 2u; }
            cpu->cop0[COP0_SR] = sr;   /* pre-exception SR (IEc was set — gate above) */
            if (psx_wildtgt_is_data(g_exception_real_epc))
                psx_wildtgt_note(cpu, g_exception_real_epc, cpu->pc);
            cpu->pc = g_exception_real_epc; /* resume the OUTGOING thread at ITS own PC,
                                             * not the target PC the in-exception RFE
                                             * left in cpu->pc — else it runs the target's
                                             * code under the outgoing thread and never
                                             * reaches its own block leaders to be honored. */
            psx_sched_set_current_tcb(cpu, entry_tcb);
            s_defer_switch_from    = entry_tcb;
            s_defer_switch_target  = exit_tcb;
            s_defer_switch_pending = 1;
            s_compiled_interrupt_resume_pc = 0;
            debug_server_log_thread_event(31, cpu, entry_tcb, exit_tcb, cpu->pc);
            /* fall through: return normally — the outgoing thread resumes. */
        }
    }
    /* Exception-escape latch cleanup (mirror of the sched landing,
     * traps.c:1235-1247): RFE/sentinel/syscall-3/RestoreState escapes
     * longjmp to the exception_jmpbuf setjmp above and land here, skipping
     * the restore epilogues of every psx_check_interrupts_at /
     * dirty_ram_pump_boundary frame inside the abandoned handler window.
     * The resume latches then describe dead contexts — a later check can
     * pair live GPRs with a foreign resume_pc via psx_sched_save_context.
     * The delivery is complete; nothing below re-owns them. Gated on the
     * outermost delivery so nested handlers keep their live latches. */
    if (prev_in_exception == 0) {
        g_dirty_safe_resume_pc = 0;
        g_cosim_dirty_pump_site = 0;
        psx_irq_clear_resume_latches();
    }
#ifdef PSX_COSIM
#undef COSIM_IRQ_NOTE
#undef COSIM_IRQ_TAKE_PC
#endif
    if (np_present_after_irq && !s_defer_switch_pending)
        gpu_vblank_flush_present();
#undef PSX_CHECK_INTERRUPTS_RETURN
}

/* Host callee-saved register preservation across the exception boundary.
 *
 * psx_check_interrupts_run() arms exception_jmpbuf with setjmp() before it
 * dispatches the recompiled exception handler, and ReturnFromException /
 * RestoreState escape back through longjmp().  setjmp()/longjmp() restore the
 * register file captured at the setjmp point, which is correct for resuming
 * psx_check_interrupts_run itself — but the interrupted CALLER (compiled game
 * code, the dirty-RAM interpreter, clean C) can legitimately keep
 * guest-derived values or file-static base pointers live in host
 * callee-saved registers (arm64 x19-x28/fp/lr, x86-64 rbx/rbp/r12-r15)
 * across this call.  When the handler dispatch is inlined into a caller (or
 * the resumed path reuses a callee-saved register as an adrp/file-static
 * base), a value restored by the longjmp can be stale relative to what the
 * resumed code expects — the documented N+107/N+109/N+126 class (stale x28
 * phase writes, wild file-static bases in dirty_ram_text_native_ok_ranges).
 *
 * This wrapper makes the ABI callee-saved preservation contract explicit and
 * unconditional: it snapshots every host callee-saved register on entry and
 * restores them on return, so the interrupted context always resumes with the
 * exact register file it had when it called in — independent of how the
 * setjmp/longjmp path (or any inlined frame sharing it) left them.  The save
 * area is a stack local so nested deliveries (a handler that itself reaches
 * psx_check_interrupts_at) each keep their own snapshot.
 *
 * csr layout: arm64 stores x19..x30 as 6 stp pairs (96 bytes); x86-64 stores
 * rbx,rbp,r12..r15 as 6 movq (48 bytes). */
/* Per-block interrupt check entry (compiled path). */
void psx_check_interrupts(CPUState* cpu) {
    /* Fast path: no deliverable interrupt source, not inside an exception,
     * and no deferred cooperative switch pending.  psx_check_interrupts_run()
     * will return through one of its early gates WITHOUT arming
     * exception_jmpbuf, so there is no setjmp/longjmp boundary for stale
     * callee-saved registers to cross — skip the snapshot entirely.  This
     * keeps the per-block-edge cost at a few loads+branches (the same gates
     * run() itself evaluates first) instead of 12 register pairs of traffic.
     * Any uncertainty falls through to the preserving path below. */
    {
        uint32_t swp = cpu->cop0[COP0_CAUSE] & cpu->cop0[COP0_SR] & 0x0300u;
        /* Deferred cycle charges are published by psx_cyc_batch_flush() at
         * the TOP of psx_check_interrupts_run() — i.e. AFTER this gate. A
         * pending g_psx_cyc_batch / *g_psx_cyc_local_acc can advance guest
         * time across a device deadline inside run() and raise I_STAT there,
         * so run()'s own gates then see a deliverable interrupt this gate
         * could not. Taking the fast path in that case arms exception_jmpbuf
         * with NO callee-saved snapshot and the ensuing setjmp/longjmp
         * delivery returns the interrupted caller's x19-x30 clobbered by
         * run()'s leftover register file (the stale-x28 class: ring/base
         * pointers from the exception path surfacing in game code).
         * Any pending deferred charge therefore forces the preserving path;
         * run()'s flush is idempotent so the slow path costs only the
         * snapshot when nothing was actually pending at delivery time. */
        int cyc_pending = (g_psx_cyc_batch != 0u) ||
                          (g_psx_cyc_local_acc != NULL &&
                           *g_psx_cyc_local_acc != 0u);
        /* Idle-skip is the second post-gate I_STAT mutator: when enabled,
         * run()'s no-pending branch calls psx_idle_note_check(), which can
         * fast-forward guest cycles across a device deadline and raise an
         * interrupt the gate cannot see — same unsnapshotted-delivery hole.
         * Force the preserving path whenever it is armed. */
        int idle_armed = psx_idle_skip_is_enabled();
        if (!cyc_pending && !idle_armed && !in_exception &&
            (i_stat & i_mask) == 0 && swp == 0 &&
            !s_defer_switch_pending) {
            psx_check_interrupts_run(cpu);
            return;
        }
    }
#if defined(__aarch64__)
    uint64_t csr[12];
    /* Pin the snapshot pointer to a caller-saved scratch register (x9/t1) so
     * it can never collide with the callee-saved file being preserved, and
     * reload it after the run call (the call may clobber caller-saved regs). */
    register uint64_t *b asm("x9");
    b = csr;
    __asm__ volatile(
        "stp x19, x20, [%0]\n\t"
        "stp x21, x22, [%0, #16]\n\t"
        "stp x23, x24, [%0, #32]\n\t"
        "stp x25, x26, [%0, #48]\n\t"
        "stp x27, x28, [%0, #64]\n\t"
        "stp x29, x30, [%0, #80]\n\t"
        : : "r"(b) : "memory");
    psx_check_interrupts_run(cpu);
    b = csr;
    __asm__ volatile(
        "ldp x19, x20, [%0]\n\t"
        "ldp x21, x22, [%0, #16]\n\t"
        "ldp x23, x24, [%0, #32]\n\t"
        "ldp x25, x26, [%0, #48]\n\t"
        "ldp x27, x28, [%0, #64]\n\t"
        "ldp x29, x30, [%0, #80]\n\t"
        : : "r"(b) : "memory");
#elif defined(__x86_64__)
    uint64_t csr[6];
    register uint64_t *b asm("r10");
    b = csr;
    __asm__ volatile(
        "movq %%rbx, 0(%0)\n\t"
        "movq %%rbp, 8(%0)\n\t"
        "movq %%r12, 16(%0)\n\t"
        "movq %%r13, 24(%0)\n\t"
        "movq %%r14, 32(%0)\n\t"
        "movq %%r15, 40(%0)\n\t"
        : : "r"(b) : "memory");
    psx_check_interrupts_run(cpu);
    b = csr;
    __asm__ volatile(
        "movq 0(%0), %%rbx\n\t"
        "movq 8(%0), %%rbp\n\t"
        "movq 16(%0), %%r12\n\t"
        "movq 24(%0), %%r13\n\t"
        "movq 32(%0), %%r14\n\t"
        "movq 40(%0), %%r15\n\t"
        : : "r"(b) : "memory");
#else
    /* Portable fallback: rely on the normal ABI callee-saved contract. */
    psx_check_interrupts_run(cpu);
#endif
}

/* Compatibility shim: the ape-flavored generated code calls
 * psx_check_interrupts_at(cpu, resume_pc); the mmx6-fw baseline runtime delivers
 * interrupts via psx_check_interrupts (cpu->pc / scratch sentinel). Forwarding
 * here gives the mmx6 baseline interrupt behavior — sufficient to build+run the
 * current generated code on the good baseline for instrumented comparison. */
/* Interrupt check pinned to an explicit resume PC. */
void psx_check_interrupts_at(CPUState* cpu, uint32_t resume_pc) {
    uint32_t prev = s_compiled_interrupt_resume_pc;
    s_compiled_interrupt_resume_pc = resume_pc;
    /* Arm resume-PC provenance for THIS check only (Hole B gate in
     * psx_check_interrupts_run). resume_pc==0 carries no usable context —
     * leave the flag clear so an in_exception delivery defers rather than
     * latching a null/foreign PC. psx_check_interrupts_run() consumes
     * (snapshots + clears) it at entry, so the enclosing _at frame does
     * not leak provenance into later plain checks. */
    s_check_carries_resume_pc = (resume_pc != 0u);
    /* gpr10-pos watch: the value the just-retired block left in t2. */
    gpr10pos_note(cpu, resume_pc, 1u);
    /* Wild indirect-jump tripwire: resume_pc in a known-data region means a
     * CPS `cpu->pc = _jt` site is about to jump into data — record the
     * containing block (cpu->pc) + consume-class regs before fail-fast. */
    if (resume_pc != 0u && psx_wildtgt_is_data(resume_pc))
        psx_wildtgt_note(cpu, resume_pc, cpu->pc);
    /* Wedge ring op1: every compiled block-leader check inside the
     * OpenBIOS thread-switch window, with the LIVE gpr[10] — catches a
     * resume_pc=0xBFC06684 check whose t2 is already foreign. */
    if (pcctx_window(resume_pc))
        pcctx_log(cpu, 1u, resume_pc, cpu->gpr[10], 0u, 0u, 0u);
    else if (pcctx_wild(resume_pc))
        pcctx_wild_log(cpu, 1u, resume_pc, cpu->gpr[10], 0u, 0u, 0u);
    swctx_check(cpu, resume_pc);
    swctx_sp_watch(cpu, resume_pc);
    swctx_gp_watch(cpu, resume_pc);
    psx_check_interrupts(cpu); /* flushes load-charge batch on entry */
    /* T2 tripwire site 1: resume into a func_1FC06634 leader feeding
     * jalr ra,t2. Logged AFTER the check so gpr[] reflects any IRQ
     * saved_gpr/deferred restore that just ran inside it. */
    if (t2trip_pc_match(resume_pc))
        psx_t2trip_probe(cpu, resume_pc, 1u);
    /* If this check completed an outermost exception delivery, the epilogue
     * cleared the resume latches (they described the abandoned handler
     * window). Restoring prev here would resurrect that dead context's PC
     * as the global latch — skip the restore and leave them cleared. */
    if (!(resume_pc != 0u && s_compiled_interrupt_resume_pc == 0u))
        s_compiled_interrupt_resume_pc = prev;
}

/* True if an interrupt check already ran this cycle for resume_pc. */
int psx_interrupts_checked_at_current_cycle(uint32_t resume_pc) {
    return s_last_interrupt_check_cycle == psx_get_cycle_count() &&
           same_guest_pc(s_last_interrupt_check_pc, resume_pc);
}

/* Dispatch-entry interrupt check for generated code. */
void psx_check_interrupts_dispatch_entry(CPUState* cpu, uint32_t resume_pc) {
    /* CD/DMA handler-entry probe (PSX_CDPROBE): the fight-entry wedge waits on
     * DeliverEvent(0xF0000009,0x20) which only cd_dma_chan_reset emits, reached
     * via CD INTC idx3 -> cd_cb7_run -> ch4 handler. Log which of these guest
     * entry PCs actually dispatch so we can see where the chain breaks. The
     * clean C ports are bound 8 bytes past these prologue addresses, so the
     * executed code is the generated body — this hook is the only place that
     * observes the real entries. */
    {
        static int s_probe = -1;
        if (s_probe < 0) { const char *e = getenv("PSX_CDPROBE");
                           s_probe = (e && e[0] && e[0] != '0') ? 1 : 0; }
        if (s_probe) {
            uint32_t p = resume_pc & 0x1FFFFFFFu;
            const char *name = NULL;
            switch (p) {
                case 0x0019A8ECu: name = "cd_intc_dispatch"; break;
                case 0x0019AF7Cu: name = "cd_cb7_run";       break;
                case 0x0019B7E0u: name = "cd_dma_chan_reset"; break;
                case 0x0019B944u: name = "cd_reg_window_op"; break;
                case 0x0019D508u: name = "cd_seek_step?";    break;
                default: break;
            }
            if (name) {
                static uint32_t s_hits[8];
                static const uint32_t s_idx[8] = {0,1,2,3,4,5,6,7};
                (void)s_idx;
                /* count per-slot by name order */
                uint32_t slot = (p == 0x0019A8ECu) ? 0 :
                                (p == 0x0019AF7Cu) ? 1 :
                                (p == 0x0019B7E0u) ? 2 :
                                (p == 0x0019B944u) ? 3 : 4;
                if (s_hits[slot] < 4000) {
                    s_hits[slot]++;
                    fprintf(stderr, "[cdprobe] %s pc=0x%08X cyc=%llu hit=%u\n",
                            name, resume_pc,
                            (unsigned long long)psx_get_cycle_count(),
                            s_hits[slot]);
                }
            }
        }
    }
    if (psx_interrupts_checked_at_current_cycle(resume_pc)) {
        return;
    }
    psx_check_interrupts_at(cpu, resume_pc);
}
