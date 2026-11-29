/* freeze_heartbeat.c — see header for rationale. */

#include "freeze_heartbeat.h"
#include "freeze_dump_policy.h"
#include "debug_server.h"
#include "crash_trace.h"   /* g_psx_fatal_reason */
#include "cpu_state.h"     /* g_psx_bail_* call-contract counters */
#include "sio.h"           /* SioTxnEntry + card transaction getters */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#endif

/* State accessors. All defined in other compilation units; declared here
 * to avoid pulling in heavy headers. */
extern uint64_t s_frame_count;                 /* debug_server.c */
extern uint32_t g_debug_current_func_addr;     /* debug_server.c */
extern uint32_t g_debug_last_store_pc;         /* debug_server.c */
extern uint32_t i_stat;                        /* memory.c */
extern uint32_t i_mask;                        /* memory.c */

extern uint64_t psx_get_cycle_count(void);
extern void     psx_get_freeze_diag(uint64_t *total_checks,
                                    uint32_t *dispatch_count,
                                    int *in_exception,
                                    int *post_exception_cooldown,
                                    uint64_t *exception_entries,
                                    uint64_t *exception_reentry_blocks);
extern void     sio_get_freeze_diag(int *irq_pending, int *irq_countdown,
                                    uint16_t *sio_stat_out, uint16_t *sio_ctrl_out,
                                    int *card_active);
extern int      sio_get_mc_max_state(void);
extern int      sio_get_tx_writes(void);
extern int      sio_get_mc_cmd_count(void);
extern int      sio_get_mc_read_count(void);
extern int      sio_get_mc_read_done(void);
extern int      sio_get_mc_probe_count(void);
extern int      sio_get_mc_ack_count(void);
extern int      sio_get_mc_abort_count(void);
extern int      sio_get_mc_abort_state(void);
extern uint16_t sio_get_mc_abort_ctrl(void);
extern uint32_t sio_get_mc_last_caller(void);
extern int      sio_get_tx_gated(void);

/* dirty_ram_interp counters — defined as plain globals in dirty_ram_interp.c.
 * Declared weakly here in case a future build drops the unit; missing symbol
 * would only fail at link time and is easy to catch. */
extern uint64_t g_dirty_ram_blocks_run;
extern uint64_t g_dirty_ram_insns_run;
extern uint64_t g_dirty_pump_max_gap_insns;  /* largest insn gap between IRQ pumps */
extern uint64_t g_dirty_pump_count;          /* region-independent dirty IRQ pumps */
/* Timer/RootCounter debug accessor (timers.c) — Tomba 2 RCnt-wait diagnosis. */
extern void timers_get_debug(int t, uint16_t *counter, uint16_t *target,
                             uint32_t *mode, uint64_t *irq_fired);
/* Bail-source ledger (traps.c) — Tomba 2 wild-return / splash-spin diagnosis. */
extern void psx_bail_ledger_top(uint32_t *site_ra, uint32_t *wild_pc,
                                uint32_t *site_sp, uint32_t *guest_sp,
                                uint64_t *count, uint32_t *unique);
extern uint32_t g_bail_first_site_ra, g_bail_first_wild_pc, g_bail_first_frame;
extern uint32_t g_bail_first_in_exc;  /* was the trigger bail during an exception? */
/* IRQ raise/deliver/ack telemetry (interrupts.c + memory.c) — exception-reentry. */
extern uint64_t g_vblank_raise_count, g_vblank_deliver_count, g_irq_deliver_count;
extern uint64_t g_vblank_ack_count;
/* $ra->1 corruption tripwire (traps.c) — pins the clobber site. */
extern uint32_t g_ra_tw_latched, g_ra_tw_site, g_ra_tw_pc, g_ra_tw_prev_ra;
extern uint32_t g_ra_tw_frame, g_ra_tw_in_exc, g_ra_tw_sp;

/* Vsync self-heal counters — defined in main.cpp. Included in the dump
 * so a slow_frames wedge can be attributed to driver present
 * backpressure straight from the JSON. */
extern uint32_t g_present_slow_count;
extern int      g_present_vsync_disabled;

/* CPU register file + scratchpad — captured into the heartbeat so a logical
 * hang's exact wedged state survives in the small, user-uploadable file.
 * debug_cpu_ptr (CPUState*) is declared in debug_server.h; CPUState layout
 * (gpr[32], pc) in cpu_state.h — both already included above. */
extern uint8_t *memory_get_scratchpad_ptr(void);   /* memory.c */
extern uint8_t *g_psx_ram;                         /* memory.c — 2 MiB DRAM */
/* dev_cmd_round_dispatch per-call trace ring (game/save.c) — last {idx,tbl,fn}.
 * Defined here (runtime, always linked) because the USA target does not compile
 * game/save.c; save.c writes them via extern. */
uint32_t g_drr_idx_ring[64];
uint32_t g_drr_tbl_ring[64];
uint32_t g_drr_fn_ring[64];
volatile uint32_t g_drr_ring_pos;

/* Device-state capture for wedge dumps: CD / DMA / SPU / EvCB / the CD
 * coroutine's frame counter + VBlank callback table. These are the structures
 * the versus->fight CD-load stall wedges on; dumping them at freeze time is
 * the only reliable post-mortem (the debug server is gone by then). */
#include "cdrom.h"
#include "dma.h"
#include "spu.h"
#include "bios_hle.h"
extern void cdrom_debug_snapshot(CDROMDebugState *out);
extern void dma_debug_get_state(DMADebugState *out);
extern uint32_t spu_ta_total(void);
extern int      spu_ta_get(uint32_t i, uint32_t *addr, uint32_t *val,
                           uint32_t *cyc, uint32_t *is_wr);

/* fd guest rd32: uint32_t phys = gaddr & 0x1FFFFFFFu */
static uint32_t fd_guest_rd32(uint32_t gaddr) {
    /* KSEG0/KSEG1 cached+uncached -> physical; low mem used directly. */
    uint32_t phys = gaddr & 0x1FFFFFFFu;
    if (phys >= 0x00200000u || !g_psx_ram) return 0;
    uint32_t v;
    memcpy(&v, g_psx_ram + phys, 4);
    return v;
}

/* Dump one SioTxnEntry compactly: identity + protocol position + byte tails.
 * tx/rx are capped at SIO_TXN_MAX_BYTES; we emit only the last TAIL bytes so a
 * 256-byte sector dump stays small. */
#define FD_TXN_TAIL 24
/* fd dump txn: if (!t) { fputs("null", f); return;  */
static void fd_dump_txn(FILE *f, const SioTxnEntry *t, int live) {
    if (!t) { fputs("null", f); return; }
    uint16_t nb = t->byte_count;
    if (nb > SIO_TXN_MAX_BYTES) nb = SIO_TXN_MAX_BYTES;
    uint16_t tx0 = nb > FD_TXN_TAIL ? (uint16_t)(nb - FD_TXN_TAIL) : 0;
    uint16_t rx0 = tx0;
    fprintf(f, "{\"seq\":%u,\"live\":%d,\"slot\":%u,\"cmd\":\"0x%02X\","
               "\"sector\":\"0x%04X\",\"bytes\":%u,\"ack\":%u,"
               "\"term\":%u,\"end\":%u,\"sfn\":\"0x%08X\",\"efn\":\"0x%08X\","
               "\"tx\":\"", t->txn_seq, live, (unsigned)t->slot,
            (unsigned)t->cmd, (unsigned)t->sector, (unsigned)t->byte_count,
            (unsigned)t->ack_count, (unsigned)t->terminal_state,
            (unsigned)t->end_reason, t->start_func, t->end_func);
    for (uint16_t i = tx0; i < nb; i++) fprintf(f, "%02X", t->tx[i]);
    fputs("\",\"rx\":\"", f);
    for (uint16_t i = rx0; i < nb; i++) fprintf(f, "%02X", t->rx[i]);
    fputs("\"}", f);
}

/* freeze dump device state json: for (int i = 0; i < 8; i++)  */
static void freeze_dump_device_state_json(FILE *f) {
    fputs("  \"device_state\":{", f);

    /* Frame counter the vsync_wait_n spin polls + the VBlank callback table
     * cd_cb8_run_param iterates (0x801bddc0..0x801bddd8). */
    fputs("\"frame_ctr\":\"0x", f);
    fprintf(f, "%08X", fd_guest_rd32(0x801BDDE0u));
    fputs("\",\"cb_table\":[", f);
    for (int i = 0; i < 8; i++) {
        if (i) fputs(",", f);
        fprintf(f, "\"0x%08X\"", fd_guest_rd32(0x801BDDC0u + (uint32_t)i * 4u));
    }
    fputs("],", f);

    /* Game CD-completion globals: the callback-vs-DeliverEvent fork
     * (@0x801bdee8), the TestEvent handle cell (@0x801bde38), the cd_cb7
     * DMA-done dispatch inputs (DICR ptr @0x801bddf0, handler-table cursor
     * @0x801bddf4), and the per-channel handler slots. These decide whether a
     * finished CD read signals DeliverEvent(0xF0000009,0x20) or is dropped. */
    fputs("\"game_cd\":{", f);
    fprintf(f, "\"cb8_dee8\":\"0x%08X\",\"testev_handle\":\"0x%08X\","
               "\"dicr_ptr\":\"0x%08X\",\"cb7_cursor\":\"0x%08X\","
               "\"dma_base\":\"0x%08X\",\"ch4_handler\":\"0x%08X\","
               "\"cb7_handlers\":[",
            fd_guest_rd32(0x801BDEE8u), fd_guest_rd32(0x801BDE38u),
            fd_guest_rd32(0x801BDDF0u), fd_guest_rd32(0x801BDDF4u),
            fd_guest_rd32(0x801BDE14u), fd_guest_rd32(0x801BDE04u));
    for (int i = 0; i < 8; i++) {
        if (i) fputs(",", f);
        fprintf(f, "\"0x%08X\"", fd_guest_rd32(0x801BDDF4u + (uint32_t)i * 4u));
    }
    /* CD-INTC coroutine heartbeat: 0x801bce00 is bumped on every
     * cd_intc_dispatch entry; the 0x801bcd18 state block (+0 in-service u16,
     * +2 busy u16, +4 mask u16, +8 handler tbl u32[11]) drives the deferred-IRQ
     * resume that produces the DeliverEvent the game polls. If the counter
     * stalls while TestEvent spins, the coroutine is starved. */
    fprintf(f, "],\"intc_count\":\"0x%08X\",\"intc_state\":[", fd_guest_rd32(0x801BCE00u));
    for (int i = 0; i < 16; i++) {
        if (i) fputs(",", f);
        fprintf(f, "\"0x%08X\"", fd_guest_rd32(0x801BCD18u + (uint32_t)i * 4u));
    }
    /* The two status pointers cd_intc_dispatch ANDs into its handler mask —
     * dereference them (they hold MMIO/reg addresses) plus the u16 mask @0x801bcd48. */
    {
        uint32_t pa = fd_guest_rd32(0x801BDDA4u);
        uint32_t pb = fd_guest_rd32(0x801BDDA8u);
        fprintf(f, "],\"intc_ptrA\":\"0x%08X\",\"intc_ptrB\":\"0x%08X\","
                   "\"intc_statA\":\"0x%08X\",\"intc_statB\":\"0x%08X\","
                   "\"intc_mask48\":\"0x%08X\","
                   "\"regwin_calls\":\"0x%08X\",\"regwin_op3\":\"0x%08X\","
                   "\"regwin_op3_to\":\"0x%08X\",\"regwin_op3_ret\":\"0x%08X\","
                   "\"regwin_op3_a1\":\"0x%08X\",\"regwin_lastop\":\"0x%08X\"},",
                pa, pb,
                pa ? fd_guest_rd32(pa) : 0u, pb ? fd_guest_rd32(pb) : 0u,
                fd_guest_rd32(0x801BCD48u),
                fd_guest_rd32(0x801BCE30u), fd_guest_rd32(0x801BCE34u),
                fd_guest_rd32(0x801BCE38u), fd_guest_rd32(0x801BCE3Cu),
                fd_guest_rd32(0x801BCE40u), fd_guest_rd32(0x801BCE44u));
    }
    /* CD read-session state cells (game globals @0x801bcb80..bcbb0):
     * bcb88=sector cursor, bcb8c=mode byte, bcb90=stride, bcb94=sectors-
     * remaining/status (-1 = sector error), bcb9c=timer, bcba0=start sector,
     * bcba4=completion flag (0 = finish_cb completion branch never ran),
     * bcba8/bcbb0 aux. These decide whether the read aborts on an MSF stamp
     * mismatch (ring-dropped sector) vs stalls waiting on a channel event. */
    fprintf(f, "\"cd_read\":{\"bcb80\":\"0x%08X\",\"bcb84\":\"0x%08X\","
               "\"bcb88\":\"0x%08X\",\"bcb8c\":\"0x%08X\",\"bcb90\":\"0x%08X\","
               "\"bcb94\":\"0x%08X\",\"bcb98\":\"0x%08X\",\"bcb9c\":\"0x%08X\","
               "\"bcba0\":\"0x%08X\",\"bcba4\":\"0x%08X\",\"bcba8\":\"0x%08X\","
               "\"bcbb0\":\"0x%08X\"},",
            fd_guest_rd32(0x801BCB80u), fd_guest_rd32(0x801BCB84u),
            fd_guest_rd32(0x801BCB88u), fd_guest_rd32(0x801BCB8Cu),
            fd_guest_rd32(0x801BCB90u), fd_guest_rd32(0x801BCB94u),
            fd_guest_rd32(0x801BCB98u), fd_guest_rd32(0x801BCB9Cu),
            fd_guest_rd32(0x801BCBA0u), fd_guest_rd32(0x801BCBA4u),
            fd_guest_rd32(0x801BCBA8u), fd_guest_rd32(0x801BCBB0u));

    /* Memory-card protocol state. versus->fight wedges in TestEvent on the
     * card event classes (0xF0000011 / 0xF4000001); this captures whether the
     * SIO card transaction is still open (and where it stalled) or closed
     * without delivering the completion the game polls. */
    {
        fputs("\"card\":{", f);
        const SioTxnEntry *live = sio_get_card_txn_live();
        int open = 0;
        uint32_t total = sio_get_card_txns(NULL, NULL, &open);
        fprintf(f, "\"open\":%d,\"total\":%u,\"live\":", open, total);
        fd_dump_txn(f, live, 1);
        fputs(",\"tail\":[", f);
        const SioTxnEntry *buf = NULL;
        int widx = 0, open2 = 0;
        uint32_t closed = sio_get_card_txns(&buf, &widx, &open2);
        if (buf && closed > 0) {
            /* widx is the next-write slot; the most recent closed txn sits at
             * widx-1 (mod CAP). Emit up to the last 8, newest first. */
            uint32_t n = closed < 8 ? closed : 8;
            for (uint32_t j = 0; j < n; j++) {
                if (j) fputs(",", f);
                uint32_t slotidx = (uint32_t)((widx - 1 - (int)j + SIO_TXN_CAP) % SIO_TXN_CAP);
                fd_dump_txn(f, &buf[slotidx], 0);
            }
        }
        fprintf(f, "],\"mc\":{\"cmd\":%d,\"read\":%d,\"read_done\":%d,"
                   "\"probe\":%d,\"ack\":%d,\"abort\":%d,\"abort_state\":%d,"
                   "\"abort_ctrl\":\"0x%04X\",\"max_state\":%d,\"tx_w\":%d,"
                   "\"tx_gated\":%d,\"last_caller\":\"0x%08X\"},",
                sio_get_mc_cmd_count(), sio_get_mc_read_count(),
                sio_get_mc_read_done(), sio_get_mc_probe_count(),
                sio_get_mc_ack_count(), sio_get_mc_abort_count(),
                sio_get_mc_abort_state(), sio_get_mc_abort_ctrl(),
                sio_get_mc_max_state(), sio_get_tx_writes(),
                sio_get_tx_gated(), sio_get_mc_last_caller());
        /* BIOS libcard globals (kernel RAM, relocated): A6C10 nest depth/busy,
         * B4E30 scan cursor, B4E38 publish latch. LibCardIntRP only latches
         * B4E38 once A6C10 reaches idle (bit31); a merged/missing IRQ7 edge
         * leaves it nested and the card-completion DeliverEvent never fires —
         * the versus->fight TestEvent wedge. */
        fprintf(f, "\"libcard\":{\"a6c10\":\"0x%08X\",\"b4e30\":\"0x%08X\","
                   "\"b4e38\":\"0x%08X\",\"b4e34\":\"0x%08X\"},",
                fd_guest_rd32(0x800A6C10u), fd_guest_rd32(0x800B4E30u),
                fd_guest_rd32(0x800B4E38u), fd_guest_rd32(0x800B4E34u));
        /* card_handoff ring: bit7->TX0x57 / nest_irq_pulse / b7_hold events
         * with the a6c10/b4e30/b4e38/imask snapshot at each — shows whether the
         * unstick repair is firing and what state it keeps seeing. */
        {
            int hidx = 0, hcount = 0;
            int hcap = sio_card_handoff_cap();
            const SioCardHandoffEntry *hb = sio_get_card_handoff(&hidx, &hcount);
            fputs("\"handoff\":[", f);
            if (hb && hcount > 0 && hcap > 0) {
                int hn = hcount < 12 ? hcount : 12;
                for (int j = 0; j < hn; j++) {
                    if (j) fputs(",", f);
                    int hi = (hidx - 1 - j + hcap) % hcap;
                    const SioCardHandoffEntry *e = &hb[hi];
                    fprintf(f, "{\"k\":%u,\"im\":\"0x%04X\",\"pc\":\"0x%08X\","
                               "\"a6\":\"0x%08X\",\"b30\":\"0x%08X\",\"b38\":\"0x%08X\"}",
                            (unsigned)e->kind, (unsigned)e->imask, e->pc,
                            e->a6c10, e->b4e30, e->b4e38);
                }
            }
            fputs("]", f);
        }
        fputs("},", f);
    }

    /* irqctx_ring exit-half tail: per IRQ delivery the resume PC chosen at
     * entry (take_pc/real_epc), the PC/reason at the restore decision
     * (exit_pc/exit_reason), whether same-thread restore fired and the
     * interrupted GPRs were restored (same_thread/restored), and the
     * saved-vs-exit v0/v1/ra — the signature of a nested-IRQ resume-PC
     * corruption that skips a DeliverEvent or jumps to NULL (pc=0 wedge). */
    {
        extern uint64_t g_irqctx_seq;
        typedef struct {
            uint64_t seq, cycle; uint32_t frame, istat, imask, sr, d44,
                     cdrom_active, is_vblank; int dma_depth;
            uint32_t take_pc, real_epc, exit_pc, exit_reason, same_thread,
                     restored, v0_exit, v0_saved, v1_exit, v1_saved,
                     ra_exit, ra_saved, redirects, entry_sp, pump_site;
        } FdIrqCtx;
        extern FdIrqCtx g_irqctx_ring[];
        fputs("\"irqctx\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_irqctx_seq);
        uint64_t total = g_irqctx_seq;
        uint32_t avail = total < 4096ull ? (uint32_t)total : 4096u;
        uint32_t n = avail < 12 ? avail : 12;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t idx = total - 1 - j;
            FdIrqCtx *e = &g_irqctx_ring[idx & 4095u];
            fprintf(f, "{\"seq\":%llu,\"take\":\"0x%08X\",\"epc\":\"0x%08X\","
                       "\"xpc\":\"0x%08X\",\"rsn\":%u,\"st\":%u,\"rst\":%u,"
                       "\"v0x\":\"0x%08X\",\"v0s\":\"0x%08X\","
                       "\"v1x\":\"0x%08X\",\"v1s\":\"0x%08X\","
                       "\"rax\":\"0x%08X\",\"ras\":\"0x%08X\"}",
                    (unsigned long long)e->seq, e->take_pc, e->real_epc,
                    e->exit_pc, e->exit_reason, e->same_thread, e->restored,
                    e->v0_exit, e->v0_saved, e->v1_exit, e->v1_saved,
                    e->ra_exit, e->ra_saved);
        }
        fputs("]},", f);
    }

    /* thread_ctx_ring tail: cooperative thread context save/restore ledger
     * (traps.c). Each entry is one psx_save_context_to_tcb (op=0) or
     * psx_restore_context_from_tcb (op=1) with the TCB base and the
     * resume_pc saved/read at TCB+0x88. This is the decisive record for a
     * context-restore saved-PC corruption: the save that wrote the bad
     * resume_pc (e.g. a CD/SIO data address like 0x801BCBA0) and the
     * restore that resumed it are both here, tagged by TCB + frame. */
    {
        typedef struct {
            uint32_t seq;
            uint32_t frame;
            uint8_t  op;
            uint8_t  pad0[3];
            uint32_t tcb;
            uint32_t resume_pc;
            uint32_t gpr_29;
            uint32_t gpr_31;
            uint32_t cop0_sr;
            uint32_t cop0_epc;
        } FdThreadCtx;
        extern FdThreadCtx g_thread_ctx_ring[];
        extern uint64_t     g_thread_ctx_ring_seq;
        fputs("\"tctxring\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_thread_ctx_ring_seq);
        uint64_t total = g_thread_ctx_ring_seq;
        uint32_t avail = total < 256ull ? (uint32_t)total : 256u;
        uint32_t n = avail < 16 ? avail : 16;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t idx = total - 1 - j;
            FdThreadCtx *e = &g_thread_ctx_ring[idx & 255u];
            fprintf(f, "{\"seq\":%u,\"frame\":%u,\"op\":%u,\"tcb\":\"0x%08X\","
                       "\"resume_pc\":\"0x%08X\",\"sp\":\"0x%08X\","
                       "\"ra\":\"0x%08X\",\"sr\":\"0x%08X\",\"epc\":\"0x%08X\"}",
                    e->seq, e->frame, (unsigned)e->op, e->tcb, e->resume_pc,
                    e->gpr_29, e->gpr_31, e->cop0_sr, e->cop0_epc);
        }
        fputs("]},", f);
    }

    /* wedgectx: devin-azc TCB save/restore + guest-RFE ledger (traps.c
     * WedgeCtxEntry). Each row carries resume_pc + gpr[10] (t2, the
     * SwitchThread jalr target) + gpr[4] (a0 ctx) + site/in_exc/depth —
     * the discriminator for TCB-poison vs saved_gpr-poison on the
     * ra=0xBFC06694 wild-dispatch wedge. */
    {
        typedef struct {
            uint64_t seq, cycle;
            uint32_t frame, op, site, tcb, resume_pc, gpr10, gpr4,
                     gpr29, gpr31, pc, in_exc, depth;
        } FdWedgeCtx;
        extern FdWedgeCtx g_wedge_ctx_ring[];
        extern uint64_t   g_wedge_ctx_seq;
        fputs("\"wedgectx\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_wedge_ctx_seq);
        uint64_t total = g_wedge_ctx_seq;
        uint32_t avail = total < 256ull ? (uint32_t)total : 256u;
        uint32_t n = avail < 24 ? avail : 24;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t idx = total - 1 - j;
            FdWedgeCtx *e = &g_wedge_ctx_ring[idx & 255u];
            fprintf(f, "{\"seq\":%llu,\"cyc\":%llu,\"fr\":%u,\"op\":%u,"
                       "\"site\":%u,\"tcb\":\"0x%08X\",\"pc\":\"0x%08X\","
                       "\"t2\":\"0x%08X\",\"a0\":\"0x%08X\",\"sp\":\"0x%08X\","
                       "\"ra\":\"0x%08X\",\"xpc\":\"0x%08X\",\"exc\":%u,\"dep\":%u}",
                    (unsigned long long)e->seq, (unsigned long long)e->cycle,
                    e->frame, e->op, e->site, e->tcb, e->pc, e->gpr10,
                    e->gpr4, e->gpr29, e->gpr31, e->resume_pc,
                    e->in_exc, e->depth);
        }
        fputs("]},", f);
    }

    /* badval scan: locate every guest-RAM word whose VALUE is a pointer into
     * the CD read-session data block 0x801BC000-0x801CD000 — the bogus
     * saved-PC candidates (observed dispatched as code: 0x801BCB98,
     * 0x801BCBA0). Reports each container guest-addr -> stored value so the
     * dump names the structure holding the bad PC (real TCB+0x88 slot vs
     * CD/SIO descriptor). Capped at 32 hits; count = true total. */
    {
        fputs("\"badvalcdptr\":{\"count\":", f);
        uint32_t hits = 0, shown = 0;
        if (g_psx_ram) {
            for (uint32_t p = 0; p + 4 <= 0x00200000u; p += 4) {
                uint32_t v; memcpy(&v, g_psx_ram + p, 4);
                if (v >= 0x801BC000u && v < 0x801CD000u) hits++;
            }
            fprintf(f, "%u,\"cells\":[", hits);
            for (uint32_t p = 0; p + 4 <= 0x00200000u && shown < 32; p += 4) {
                uint32_t v; memcpy(&v, g_psx_ram + p, 4);
                if (v >= 0x801BC000u && v < 0x801CD000u) {
                    if (shown) fputs(",", f);
                    fprintf(f, "{\"a\":\"0x%08X\",\"v\":\"0x%08X\"}",
                            0x80000000u | p, v);
                    shown++;
                }
            }
            fputs("]}", f);
        } else {
            fputs("0,\"cells\":[]}", f);
        }
        fputs(",", f);
    }

    /* wvalring: always-on store watch (memory.c wval_note_write). Every
     * main-RAM word store whose VALUE is a pointer into the CD read-session
     * block 0x801BC000-0x801CD000 - the bogus saved-PC candidates. Each
     * entry names the writer PC (effective_store_pc) and the target guest
     * address, so the dump shows which store plants 0x801BCBA0/0x801BCB98
     * and whether the container is a TCB+0x88 slot or a CD descriptor. */
    {
        typedef struct { uint32_t seq, frame, pc, gaddr, val; } FdWVal;
        extern FdWVal   g_wval_ring[];
        extern uint64_t g_wval_seq;
        fputs("\"wvalring\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_wval_seq);
        uint64_t total = g_wval_seq;
        uint32_t avail = total < 256ull ? (uint32_t)total : 256u;
        uint32_t n = avail < 24 ? avail : 24;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t idx2 = total - 1 - j;
            FdWVal *e = &g_wval_ring[idx2 & 255u];
            fprintf(f, "{\"seq\":%u,\"frame\":%u,\"pc\":\"0x%08X\","
                       "\"gaddr\":\"0x%08X\",\"val\":\"0x%08X\"}",
                    e->seq, e->frame, e->pc, e->gaddr, e->val);
        }
        fputs("]},", f);
    }

    /* recvalring: stores of a CD-session-pointer value (0x801BCxxx) into the
     * device-command record/kernel region (0x801FFxxx) — the bad rec+0x14/+0x18
     * handler source for the state_commit/state_rx wild dispatch. */
    {
        typedef struct { uint32_t seq, frame, pc, gaddr, val, sp, ra; } FdRecVal;
        extern FdRecVal   g_recval_ring[];
        extern uint64_t   g_recval_seq;
        fputs("\"recvalring\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_recval_seq);
        uint64_t total = g_recval_seq;
        uint32_t avail = total < 64ull ? (uint32_t)total : 64u;
        uint32_t n = avail < 32u ? avail : 32u;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t idx2 = total - 1 - j;
            FdRecVal *e = &g_recval_ring[idx2 & 63u];
            fprintf(f, "{\"seq\":%u,\"frame\":%u,\"pc\":\"0x%08X\","
                       "\"gaddr\":\"0x%08X\",\"val\":\"0x%08X\",\"sp\":\"0x%08X\","
                       "\"ra\":\"0x%08X\"}",
                    e->seq, e->frame, e->pc, e->gaddr, e->val, e->sp, e->ra);
        }
        fputs("]},", f);
    }

    /* badctxring: the exact context-restore commits that produced a bogus
     * resume-PC in the CD data block (traps.c psx_syscall case-3). Each row
     * = {seq, target_tcb, *(0x108), ctx_base, save_area, saved_epc, pc, ra}.
     * This names the guilty context block (real TCB vs CD/SIO struct) at the
     * precise commit, independent of store-ring wrap. */
    {
        extern uint64_t g_badctx_seq;
        extern uint32_t g_badctx_ring[][8];
        fputs("\"badctxring\":{\"seq\":\"0x", f);
        fprintf(f, "%llX\",\"tail\":[", (unsigned long long)g_badctx_seq);
        uint64_t total = g_badctx_seq;
        uint32_t n = total < 16ull ? (uint32_t)total : 16u;
        for (uint32_t j = 0; j < n; j++) {
            if (j) fputs(",", f);
            uint64_t ridx = total - 1 - j;
            uint32_t *e = g_badctx_ring[ridx & 15u];
            fprintf(f, "{\"seq\":%u,\"tcb\":\"0x%08X\",\"p108\":\"0x%08X\","
                       "\"ctx\":\"0x%08X\",\"sv\":\"0x%08X\","
                       "\"epc\":\"0x%08X\",\"pc\":\"0x%08X\",\"ra\":\"0x%08X\"}",
                    e[0], e[1], e[2], e[3], e[4], e[5], e[6], e[7]);
        }
        fputs("]},", f);
    }

    /* ctxchain: the guest-kernel thread-context chain at freeze time.
     * The 0x801BCB94/98/A0 wild-dispatch is a guest-kernel ChangeThread /
     * ReturnFromException `jr $k0` committing *(ctx+0x88) as the resume PC
     * (badctxring proved the host case-3 path is NOT the commit). This reads
     * the live *(0x108)->TCBH->TCB->+0x88 chain from guest RAM so the dump
     * names the resolved context base and whether it is a real TCB-table
     * entry or a stack/CD-block address. TCB pointers are physical/low. */
    {
        uint32_t p108 = fd_guest_rd32(0x00000108u);   /* TCBH cell addr   */
        uint32_t pcb  = p108 ? fd_guest_rd32(p108) : 0; /* current ctx/TCB */
        uint32_t tb   = fd_guest_rd32(0x00000110u);   /* TCB table base   */
        uint32_t ts   = fd_guest_rd32(0x00000114u);   /* TCB table size   */
        uint32_t epc_slot = pcb ? (pcb + 0x88u) : 0;
        uint32_t epc_val  = epc_slot ? fd_guest_rd32(epc_slot) : 0;
        uint32_t tcb0 = pcb ? fd_guest_rd32(pcb) : 0;      /* ctx[0] state/next */
        int in_table = 0;
        if (pcb && tb && ts) {
            uint32_t off = pcb - tb;
            in_table = (off < ts) && ((off % 0xC0u) == 0u);
        }
        fprintf(f, "\"ctxchain\":{\"p108\":\"0x%08X\",\"pcb\":\"0x%08X\","
                   "\"tcbbase\":\"0x%08X\",\"tcbsize\":\"0x%08X\","
                   "\"intable\":%d,\"epcslot\":\"0x%08X\","
                   "\"epcval\":\"0x%08X\",\"ctx0\":\"0x%08X\"},",
                p108, pcb, tb, ts, in_table, epc_slot, epc_val, tcb0);
    }

    /* pc=0 / null-jr $k0 wedge latches (interrupts.c): the kernel
     * ReturnFromException/ChangeThread at 0x29CC ends `jr $k0` where
     * k0 = *(current_TCB + 0x88) saved-PC. When that slot is 0 the restore
     * jumps to pc==0. g_rfe29cc_null_* names the guilty TCB/PCB/tcb88;
     * g_pc0exc_* names the dispatching block+ra+stop of the first in-exception
     * pc==0; g_irqanom_* captures k0/ra/sp/pcb0/tcb/tcb88/cause at the first
     * anomalous exit. */
    {
        extern uint64_t g_rfe29cc_null_count, g_pc0exc_total, g_irqanom_count;
        extern uint32_t g_rfe29cc_null_tcb, g_rfe29cc_null_pcb,
                        g_rfe29cc_null_tcb88, g_rfe29cc_null_ra,
                        g_rfe29cc_null_sp, g_rfe29cc_null_depth;
        extern int      g_rfe29cc_null_latched;
        extern uint32_t g_pc0exc_ring[32], g_pc0exc_ra[32], g_pc0exc_stop[32],
                        g_pc0exc_ctx[32], g_pc0exc_head,
                        g_pc0exc_first_addr, g_pc0exc_first_ra,
                        g_pc0exc_first_stop, g_pc0exc_first_ctx;
        extern int      g_pc0exc_first_inexc;
        const uint32_t pc0ring = 32u;
        extern uint32_t g_irqanom_k0, g_irqanom_ra, g_irqanom_sp,
                        g_irqanom_pcb0, g_irqanom_tcb, g_irqanom_tcb88,
                        g_irqanom_cause, g_irqanom_epc, g_irqanom_lastfunc;
        extern uint64_t g_irqanom_seq;
        fputs("\"pc0exc\":{\"total\":\"0x", f);
        fprintf(f, "%llX\",\"first_addr\":\"0x%08X\",\"first_ra\":\"0x%08X\","
                   "\"first_stop\":\"0x%08X\",\"first_ctx\":\"0x%08X\","
                   "\"first_inexc\":%d,\"ring\":[",
                (unsigned long long)g_pc0exc_total, g_pc0exc_first_addr,
                g_pc0exc_first_ra, g_pc0exc_first_stop, g_pc0exc_first_ctx,
                g_pc0exc_first_inexc);
        for (int j = 0; j < 8; j++) {
            if (j) fputs(",", f);
            uint32_t h = (g_pc0exc_head + pc0ring - 1 - j) % pc0ring;
            fprintf(f, "{\"a\":\"0x%08X\",\"ra\":\"0x%08X\",\"st\":\"0x%08X\","
                       "\"ctx\":\"0x%08X\"}", g_pc0exc_ring[h],
                    g_pc0exc_ra[h], g_pc0exc_stop[h], g_pc0exc_ctx[h]);
        }
        fprintf(f, "]},\"rfe29cc\":{\"n\":\"0x%llX\",\"lat\":%d,"
                   "\"tcb\":\"0x%08X\",\"pcb\":\"0x%08X\",\"tcb88\":\"0x%08X\","
                   "\"ra\":\"0x%08X\",\"sp\":\"0x%08X\",\"depth\":%u},"
                   "\"irqanom\":{\"n\":\"0x%llX\",\"seq\":\"0x%llX\","
                   "\"epc\":\"0x%08X\",\"func\":\"0x%08X\",\"k0\":\"0x%08X\","
                   "\"ra\":\"0x%08X\",\"sp\":\"0x%08X\",\"pcb0\":\"0x%08X\","
                   "\"tcb\":\"0x%08X\",\"tcb88\":\"0x%08X\",\"cause\":\"0x%08X\"},",
                (unsigned long long)g_rfe29cc_null_count, g_rfe29cc_null_latched,
                g_rfe29cc_null_tcb, g_rfe29cc_null_pcb, g_rfe29cc_null_tcb88,
                g_rfe29cc_null_ra, g_rfe29cc_null_sp, g_rfe29cc_null_depth,
                (unsigned long long)g_irqanom_count,
                (unsigned long long)g_irqanom_seq, g_irqanom_epc,
                g_irqanom_lastfunc, g_irqanom_k0, g_irqanom_ra,
                g_irqanom_sp, g_irqanom_pcb0, g_irqanom_tcb,
                g_irqanom_tcb88, g_irqanom_cause);
    }

    /* EvCB table: kernel event control blocks (base ptr @0x120, size @0x124,
     * 28-byte entries: cls,status,spec,mode,fhandler). */
    {
        uint32_t ebase = fd_guest_rd32(0x00000120u) & 0x1FFFFFu;
        uint32_t ebytes = fd_guest_rd32(0x00000124u);
        uint32_t n = ebytes / 28u; if (n > 32u) n = 32u;
        fputs("\"evcb\":{\"base\":\"0x", f);
        fprintf(f, "%08X\",\"bytes\":%u,\"entries\":[", ebase, ebytes);
        for (uint32_t i = 0; i < n; i++) {
            uint32_t off = ebase + i * 28u;
            if (off + 28u > 0x200000u) break;
            if (i) fputs(",", f);
            fprintf(f, "{\"i\":%u,\"cls\":\"0x%08X\",\"status\":\"0x%08X\","
                       "\"spec\":\"0x%08X\",\"mode\":\"0x%08X\",\"fn\":\"0x%08X\"}",
                    i, fd_guest_rd32(off), fd_guest_rd32(off + 4u),
                    fd_guest_rd32(off + 8u), fd_guest_rd32(off + 12u),
                    fd_guest_rd32(off + 16u));
        }
        fputs("]},", f);
    }

    /* CD-ROM device state. */
    {
        CDROMDebugState *cd = (CDROMDebugState *)calloc(1, sizeof(CDROMDebugState));
        if (cd) {
            cdrom_debug_snapshot(cd);
            fprintf(f, "\"cdrom\":{\"seq\":%llu,\"stat\":\"0x%02X\",\"req\":\"0x%02X\","
                       "\"irq_en\":\"0x%02X\",\"irq_fl\":\"0x%02X\",\"pend_cmd\":\"0x%02X\","
                       "\"pend_ph\":%d,\"pend_act\":%d,\"sec_avail\":%d,\"sec_pos\":%d,"
                       "\"sec_size\":%d,\"reading\":%d,\"last_lba\":%d,\"last_frame\":%u,"
                       "\"ring_drop\":%llu,\"ring_part\":%llu,\"bfrd_set\":%llu,\"bfrd_clr\":%llu,"
                       "\"int1_pended\":%llu,\"int1_lost\":%llu},",
                    (unsigned long long)cd->seq, cd->stat_reg, cd->request_reg,
                    cd->irq_enable, cd->irq_flag, cd->pending_cmd,
                    cd->pending_phase, cd->pending_pending, cd->sector_available,
                    cd->sector_read_pos, cd->sector_size, cd->reading,
                    cd->last_sector_lba, (unsigned)cd->last_sector_frame,
                    (unsigned long long)cd->ring_dropped,
                    (unsigned long long)cd->ring_partial,
                    (unsigned long long)cd->bfrd_set_count,
                    (unsigned long long)cd->bfrd_clear_count,
                    (unsigned long long)cd->int1_pended,
                    (unsigned long long)cd->int1_lost);
            free(cd);
        }
    }

    /* DMA device state: DPCR/DICR + per-channel busy/remaining. ch4=SPU. */
    {
        DMADebugState *dm = (DMADebugState *)calloc(1, sizeof(DMADebugState));
        if (dm) {
            dma_debug_get_state(dm);
            fputs("\"dma\":{\"dpcr\":\"0x", f);
            fprintf(f, "%08X\",\"dicr\":\"0x%08X\",\"ch\":[", dm->dpcr, dm->dicr);
            for (int i = 0; i < 7; i++) {
                if (i) fputs(",", f);
                fprintf(f, "{\"madr\":\"0x%08X\",\"bcr\":\"0x%08X\",\"chcr\":\"0x%08X\","
                           "\"act\":%u,\"rem\":%u}",
                        dm->channels[i].madr, dm->channels[i].bcr,
                        dm->channels[i].chcr, dm->channels[i].active,
                        dm->channels[i].remaining_words);
            }
            fputs("]},", f);
            free(dm);
        }
    }

    /* SPU TA(0x1F801DA6) handshake ring tail — the file-read op1/op3 protocol. */
    {
        uint32_t tot = spu_ta_total();
        uint32_t start = (tot > 12u) ? (tot - 12u) : 0u;
        fputs("\"spu_ta\":{\"total\":", f);
        fprintf(f, "%u,\"tail\":[", tot);
        for (uint32_t i = start; i < tot; i++) {
            uint32_t a = 0, v = 0, c = 0, w = 0;
            if (!spu_ta_get(i, &a, &v, &c, &w)) break;
            if (i > start) fputs(",", f);
            fprintf(f, "{\"a\":\"0x%08X\",\"v\":\"0x%08X\",\"wr\":%u}", a, v, w);
        }
        fputs("]},", f);
    }

    /* DMA trace tail — channel kicks/completions (esp. ch4=SPU) with DICR
     * before/after, showing whether the completion IRQ ever latched. */
    {
        const DMATraceEntry *tr = NULL;
        uint64_t tseq = dma_debug_get_trace(&tr);
        uint64_t start = (tseq > 24ull) ? (tseq - 24ull) : 0ull;
        fputs("\"dma_trace\":{\"total\":", f);
        fprintf(f, "%llu,\"tail\":[", (unsigned long long)tseq);
        int first = 1;
        for (uint64_t i = start; i < tseq; i++) {
            const DMATraceEntry *e = &tr[i % DMA_TRACE_CAP];
            if (e->seq != i) continue;
            if (!first) fputs(",", f);
            first = 0;
            fprintf(f, "{\"ch\":%u,\"kind\":\"0x%X\",\"tot\":%u,\"madr\":\"0x%08X\","
                       "\"dicr_b\":\"0x%08X\",\"dicr_a\":\"0x%08X\",\"istat_b\":\"0x%08X\","
                       "\"istat_a\":\"0x%08X\",\"fn\":\"0x%08X\",\"pc\":\"0x%08X\"}",
                    e->channel, e->kind, e->total_words, e->madr,
                    e->dicr_before, e->dicr_after, e->i_stat_before,
                    e->i_stat_after, e->func, e->pc);
        }
        fputs("]},", f);

        /* Per-channel kick('S')/complete('C') histogram across the WHOLE ring —
         * the tail alone can't show whether ch4 (SPU) / ch3 (CDROM) ever ran
         * earlier in the load. This is the decisive ch4-kick-presence check. */
        {
            uint32_t kick[8] = {0}, done[8] = {0};
            uint64_t lo = (tseq > (uint64_t)DMA_TRACE_CAP) ? (tseq - DMA_TRACE_CAP) : 0ull;
            for (uint64_t i = lo; i < tseq; i++) {
                const DMATraceEntry *e = &tr[i % DMA_TRACE_CAP];
                if (e->seq != i || e->channel > 7u) continue;
                if (e->kind == (uint8_t)'S') kick[e->channel]++;
                else if (e->kind == (uint8_t)'C') done[e->channel]++;
            }
            fputs("\"dma_chan_hist\":{\"kick\":[", f);
            for (int i = 0; i < 8; i++) { if (i) fputs(",", f); fprintf(f, "%u", kick[i]); }
            fputs("],\"done\":[", f);
            for (int i = 0; i < 8; i++) { if (i) fputs(",", f); fprintf(f, "%u", done[i]); }
            fputs("]},", f);
        }
    }

    /* BIOS/HLE call ring tail — every kernel B0/A0/C0 call (vector, fn,
     * args, ra) even when LLE-serviced. Shows the TestEvent/DeliverEvent/
     * EnableEvent polling the kernel was doing when it wedged. */
    {
        uint64_t hseq = psx_hle_ring_seq();
        uint64_t hstart = (hseq > 32ull) ? (hseq - 32ull) : 0ull;
        fputs("\"bios_calls\":{\"total\":", f);
        fprintf(f, "%llu,\"tail\":[", (unsigned long long)hseq);
        int first = 1;
        for (uint64_t i = hstart; i < hseq; i++) {
            const PsxHleCallEntry *e = psx_hle_ring_entry(i);
            if (!e) continue;
            if (!first) fputs(",", f);
            first = 0;
            fprintf(f, "{\"vec\":\"0x%X\",\"fn\":\"0x%X\",\"a0\":\"0x%08X\",\"a1\":\"0x%08X\","
                       "\"a2\":\"0x%08X\",\"ra\":\"0x%08X\",\"v0\":\"0x%08X\",\"rep\":%u,"
                       "\"tcb\":\"0x%08X\",\"exc\":%u}",
                    e->vector, e->fn, e->a0, e->a1, e->a2, e->ra, e->v0,
                    e->repeat, e->tcb, (unsigned)e->in_exc);
        }
        fputs("]},", f);
    }

    /* Event-call breakdown over a deep HLE-ring window: DeliverEvent (fn 0x7)
     * grouped by class+spec (repeat-weighted) + last producer ra; TestEvent
     * (fn 0xB) grouped by handle. Shows which classes ARE delivered vs which
     * the wedged TestEvent spins on. */
    {
        uint64_t hseq = psx_hle_ring_seq();
        uint64_t hstart = (hseq > 8192ull) ? (hseq - 8192ull) : 0ull;
        #define EV_AGG_CAP 64
        struct { uint32_t c,s,ra; uint64_t n; } de[EV_AGG_CAP]; int nde=0;
        struct { uint32_t h,ra; uint64_t n; } te[EV_AGG_CAP]; int nte=0;
        for (uint64_t i = hstart; i < hseq; i++) {
            const PsxHleCallEntry *e = psx_hle_ring_entry(i);
            if (!e) continue;
            uint64_t rep = e->repeat ? e->repeat : 1;
            if (e->vector == 0xB0u && e->fn == 0x7u) {
                int k; for (k=0;k<nde;k++) if (de[k].c==e->a0 && de[k].s==e->a1) break;
                if (k==nde && nde<EV_AGG_CAP) { de[nde].c=e->a0; de[nde].s=e->a1; de[nde].ra=e->ra; de[nde].n=0; nde++; k=nde-1; }
                if (k<nde) { de[k].n += rep; de[k].ra = e->ra; }
            } else if (e->vector == 0xB0u && e->fn == 0xBu) {
                int k; for (k=0;k<nte;k++) if (te[k].h==e->a0) break;
                if (k==nte && nte<EV_AGG_CAP) { te[nte].h=e->a0; te[nte].ra=e->ra; te[nte].n=0; nte++; k=nte-1; }
                if (k<nte) { te[k].n += rep; te[k].ra = e->ra; }
            }
        }
        fputs("\"ev_agg\":{\"deliver\":[", f);
        for (int i=0;i<nde;i++) { if(i)fputs(",",f); fprintf(f,"{\"cls\":\"0x%08X\",\"spec\":\"0x%08X\",\"n\":%llu,\"ra\":\"0x%08X\"}",de[i].c,de[i].s,(unsigned long long)de[i].n,de[i].ra); }
        fputs("],\"test\":[", f);
        for (int i=0;i<nte;i++) { if(i)fputs(",",f); fprintf(f,"{\"h\":\"0x%08X\",\"n\":%llu,\"ra\":\"0x%08X\"}",te[i].h,(unsigned long long)te[i].n,te[i].ra); }
        fputs("]},", f);
    }

    /* CD command history tail — last commands issued with IRQ state, showing
     * whether a completion interrupt was expected for the wedged operation. */
    {
        const CDROMCommandHistoryEntry *ch = NULL;
        uint64_t cseq = cdrom_debug_get_command_history(&ch);
        uint64_t cstart = (cseq > 16ull) ? (cseq - 16ull) : 0ull;
        fputs("\"cd_cmds\":{\"total\":", f);
        fprintf(f, "%llu,\"tail\":[", (unsigned long long)cseq);
        int first = 1;
        for (uint64_t i = cstart; i < cseq; i++) {
            const CDROMCommandHistoryEntry *e = NULL;
            e = &ch[i % CDROM_COMMAND_HISTORY_CAP];
            if (e->seq != i) continue;
            if (!first) fputs(",", f);
            first = 0;
            fprintf(f, "{\"k\":\"%c\",\"cmd\":\"0x%02X\",\"pc\":\"0x%08X\",\"fn\":\"0x%08X\","
                       "\"fr\":%u,\"irqfl\":\"0x%02X\",\"pend\":\"0x%02X\",\"q\":\"0x%02X\","
                       "\"stat\":\"0x%02X\",\"seek\":\"%02X:%02X:%02X\"}",
                    (char)e->kind, e->cmd, e->pc, e->func, e->frame,
                    e->irq_flag, e->pending_cmd, e->queued_cmd, e->stat,
                    e->seek_min, e->seek_sec, e->seek_sect);
        }
        fputs("]},", f);
    }

    /* IRQ raise/deliver/ack counters — which interrupt sources actually reach
     * the guest during the wedge (CD vs VBlank vs DMA delivery rate). */
    {
        extern uint64_t g_vblank_raise_count, g_vblank_deliver_count;
        extern uint64_t g_irq_deliver_count, g_cdrom_deliver_count;
        extern uint64_t g_vblank_ack_count;
        fputs("\"irq_counts\":{\"vb_raise\":", f);
        fprintf(f, "%llu,\"vb_deliver\":%llu,\"irq_deliver\":%llu,"
                   "\"cdrom_deliver\":%llu,\"vb_ack\":%llu},",
                (unsigned long long)g_vblank_raise_count,
                (unsigned long long)g_vblank_deliver_count,
                (unsigned long long)g_irq_deliver_count,
                (unsigned long long)g_cdrom_deliver_count,
                (unsigned long long)g_vblank_ack_count);
    }

    fputs("\"_end\":true}\n", f);
}

static int s_started = 0;
static char s_backend[32] = "psx-runtime";

#ifdef _WIN32
static HANDLE s_thread = NULL;
static HANDLE s_main_thread = NULL;       /* DuplicateHandle of main thread */
static DWORD  s_main_thread_id = 0;
static int    s_sym_initialized = 0;
#endif

#define HB_FILE        "psx_freeze_heartbeat.json"
#define HB_INTERVAL_MS 100u

/* Wedge detection.
 *
 * Three failure modes to catch:
 *   A. HARD freeze — main thread is fully wedged; frame_count stops
 *      advancing entirely. Detected by zero frame_delta over the window.
 *      (Bug B root cause was this kind: the old pacing loop's double
 *      counter read underflowed into a ~24.7-day SDL_Delay.)
 *   B. REENTRY storm — frames advance but exception-handler reentry
 *      per frame is far above the chronic baseline. The baseline is
 *      ~2K reentry blocks per frame (the whole VSync callback chain
 *      runs in exception context, every block leader checks), so the
 *      storm test must be normalized PER FRAME, not per second. The
 *      old absolute threshold (10K per 2s window = 5K/sec) was below
 *      the healthy baseline (~2K/frame x 30-60 fps = 60-120K/sec) and
 *      labeled normal play, boots, and host-side slowdowns all as
 *      "reentry_storm" — which twice sent freeze investigations down
 *      the wrong path.
 *   C. SLOW frames — frames advance but pathologically slowly while
 *      per-frame PSX work is normal: the wall clock is being eaten
 *      outside the simulation (observed: NVIDIA GL SwapBuffers
 *      blocking ~1.5s per present, dump 1781045865). Multi-sample
 *      stack capture attributes the wait.
 *   D. SPIN freeze (logical hang) — frames advance at a HEALTHY rate
 *      (the IRQ/VSync/render loop keeps running) but the GAME logic is
 *      wedged: current_func and last_store_pc are pinned and no new
 *      dirty-RAM (interpreted) instructions retire. The classic shape
 *      is a guest poll loop spinning on a kernel call / event flag that
 *      never flips (Tomba dwarf-village dialogue freeze, issue #1:
 *      ~51 fps, exc_re ~1.6K/frame — UNDER every threshold above, so
 *      A/B/C all miss it). Detected by cur_fn + store_pc + dirty_insns
 *      all stable across the window while frame_delta is healthy.
 *
 * Window = 20 ticks = 2.0 sec. Long enough that legitimate startup
 * activity (boot, FMV decode, save load) doesn't trip it; short enough
 * that real wedges dump within seconds. */
#define WEDGE_WINDOW_TICKS 20u
#define WEDGE_EXC_REENTRY_PER_FRAME_THRESHOLD 20000u /* ~10x chronic 2K/frame */
#define WEDGE_SLOW_FRAMES_MAX_DELTA 10u   /* <5 fps avg over the 2s window */

/* Per-ring caps for auto-dump. Newest-first window. The old 4-16K caps
 * spanned well under a second of activity — too short to cross a
 * degradation transition (attract-idle investigation, 2026-06-10). The
 * underlying rings hold far more (wtrace_all / dirty-block: 4M entries);
 * dump a window that covers minutes, at the cost of a ~50-80 MB JSON. */
#define DUMP_CAP_WTRACE_ALL   262144u
#define DUMP_CAP_WTRACE        65536u
#define DUMP_CAP_FRAME_HISTORY  3600u
#define DUMP_CAP_SIO_PC        65536u
#define DUMP_CAP_THREAD_TRACE  65536u
#define DUMP_CAP_RESTORE_TRACE 65536u
#define DUMP_CAP_FN_ENTRY      65536u
#define DUMP_CAP_DIRTY_BLOCK  262144u

/* Pre-freeze history ring. Each entry = a snapshot taken at one heartbeat
 * tick (~100 ms). When the runtime freezes, all the "now" values stop
 * advancing but the past N entries still show what state it was in for
 * the seconds leading up to the stall. RING_CAP * 100ms = window length. */
#define RING_CAP 64
typedef struct {
    uint64_t frame_count;
    uint64_t psx_cycle_count;
    uint64_t exc_reentry;
    uint64_t dirty_ram_insns;
    uint32_t current_func;
    uint32_t last_store_pc;
    uint32_t i_stat;
    uint16_t sio_stat;
    uint16_t sio_ctrl;
    uint8_t  in_exception;
    uint8_t  mc_max_state;
    long long wall_clock;
    uint64_t tcp_stall_ms;
    uint16_t t1_count;        /* Timer1/RCnt1 counter — must advance if the wait is to complete */
    uint64_t t1_irq_fired;    /* Timer1 IRQ-fire count — flat == RCnt IRQ never fires */
} HbRingEntry;
static HbRingEntry s_ring[RING_CAP];
static uint32_t    s_ring_head = 0;
static uint32_t    s_ring_count = 0;

/* Automatic full dumps are bounded independently from deliberate fatal dumps.
 * The heartbeat JSON reports both written and suppressed event counts. */
static FreezeDumpPolicy s_dump_policy = {0};
static uint32_t s_last_wedge_kind = 0;  /* informational, last detected kind */

#ifdef _WIN32
/* Capture the main thread's call stack at the moment of a hard freeze.
 *
 * Called from the heartbeat thread when wedge_kind==1 (frame_count not
 * advancing). Suspends the main thread, walks its stack via StackWalk64,
 * symbolizes via SymFromAddr, then resumes. Each frame becomes a JSON
 * object {addr, symbol?, displacement?, module?}.
 *
 * Best-effort: if DbgHelp init fails, dump an empty array and continue. */
static void freeze_dump_main_stack_json(FILE *f) {
    if (!f) return;
    if (!s_main_thread) { fputs("[]", f); return; }
    /* Never suspend self: a dump running ON the main thread (fatal path)
     * must not walk the main thread — SuspendThread(self) parks forever. */
    if (GetCurrentThreadId() == s_main_thread_id) { fputs("[]", f); return; }

    if (!s_sym_initialized) {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        if (SymInitialize(GetCurrentProcess(), NULL, TRUE)) {
            s_sym_initialized = 1;
        } else {
            fputs("[]", f);
            return;
        }
    }

    DWORD susp_count = SuspendThread(s_main_thread);
    if (susp_count == (DWORD)-1) { fputs("[]", f); return; }

    CONTEXT ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(s_main_thread, &ctx)) {
        ResumeThread(s_main_thread);
        fputs("[]", f);
        return;
    }

    STACKFRAME64 frame;
    memset(&frame, 0, sizeof(frame));
#if defined(_M_X64) || defined(__x86_64__)
    DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = ctx.Rip;
    frame.AddrFrame.Offset = ctx.Rbp;
    frame.AddrStack.Offset = ctx.Rsp;
#else
    DWORD machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = ctx.Eip;
    frame.AddrFrame.Offset = ctx.Ebp;
    frame.AddrStack.Offset = ctx.Esp;
#endif
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Mode = AddrModeFlat;

    fputc('[', f);
    int first = 1;
    union {
        SYMBOL_INFO si;
        char buf[sizeof(SYMBOL_INFO) + 512];
    } sym_storage;
    SYMBOL_INFO *sym = &sym_storage.si;

    for (int depth = 0; depth < 128; depth++) {
        if (!StackWalk64(machine, GetCurrentProcess(), s_main_thread, &frame,
                         &ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64,
                         NULL)) {
            break;
        }
        DWORD64 addr = frame.AddrPC.Offset;
        if (!addr) break;

        memset(sym, 0, sizeof(SYMBOL_INFO));
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen   = 511;
        DWORD64 displacement = 0;
        BOOL got_sym = SymFromAddr(GetCurrentProcess(), addr, &displacement, sym);

        IMAGEHLP_MODULE64 mod;
        memset(&mod, 0, sizeof(mod));
        mod.SizeOfStruct = sizeof(mod);
        BOOL got_mod = SymGetModuleInfo64(GetCurrentProcess(), addr, &mod);

        fprintf(f, "%s{\"depth\":%d,\"addr\":\"0x%016llX\"",
                first ? "" : ",", depth, (unsigned long long)addr);
        if (got_sym) {
            /* Escape JSON-special chars in symbol name (best-effort: bracket replace). */
            char safe[512];
            size_t k = 0;
            for (size_t i = 0; sym->Name[i] && k < sizeof(safe) - 2; i++) {
                char c = sym->Name[i];
                if (c == '"' || c == '\\') safe[k++] = '_';
                else if ((unsigned char)c < 0x20) safe[k++] = '_';
                else safe[k++] = c;
            }
            safe[k] = 0;
            fprintf(f, ",\"symbol\":\"%s\",\"displacement\":%llu",
                    safe, (unsigned long long)displacement);
        }
        if (got_mod && mod.ModuleName[0]) {
            fprintf(f, ",\"module\":\"%s\"", mod.ModuleName);
            /* Emit module-relative RVA. DbgHelp/SymFromAddr can't resolve mingw
             * DWARF symbols for the main module (the symbol field stays absent),
             * but addr2line CAN — given the RVA. addr - BaseOfImage is the input
             * for `addr2line -e psx-runtime.exe -f <rva>`. Always present so any
             * frame is offline-resolvable regardless of the DbgHelp gap. */
            fprintf(f, ",\"rva\":\"0x%llX\"",
                    (unsigned long long)(addr - (DWORD64)mod.BaseOfImage));
        }
        fputc('}', f);
        first = 0;
    }
    fputc(']', f);

    ResumeThread(s_main_thread);
}

/* Multi-sample stack capture for still-running wedges (wedge_kind 2 and 3).
 * The main thread is still running (bouncing through the exception/VSync
 * dispatch), so a single snapshot could land on a random recompiled block.
 * Taking N snapshots a few ms apart reveals the RECURRING frames (the
 * persistent dispatch/handler chain), which is what we want. Emits a JSON
 * array of per-sample frame arrays: [[...],[...],...]. */
static void freeze_dump_main_stack_samples_json(FILE *f, int n) {
    if (!f) return;
    /* Never suspend self (see freeze_dump_main_stack_json). */
    if (GetCurrentThreadId() == s_main_thread_id) { fputs("[]", f); return; }
    fputc('[', f);
    for (int i = 0; i < n; i++) {
        if (i) fputc(',', f);
        freeze_dump_main_stack_json(f);   /* one suspend/walk/resume snapshot */
        Sleep(2);
    }
    fputc(']', f);
}
#endif /* _WIN32 */

/* One dump at a time. The watchdog (heartbeat thread) and psx_fatal_halt
 * (main thread) can both reach freeze_dump_write concurrently; they share
 * the static io_buf via setvbuf and the stack walkers suspend the main
 * thread — racing them corrupted BOTH dump files and self-suspended the
 * main thread mid-dump (2026-06-10 chest-freeze postmortem). First dump
 * in wins; the loser skips (same rings either way). */
static volatile long s_dump_in_progress = 0;
static uint32_t s_dump_sequence = 0;  /* protected by s_dump_in_progress */

static void freeze_dump_unlock(void) {
#ifdef _WIN32
    InterlockedExchange((volatile LONG *)&s_dump_in_progress, 0);
#else
    __sync_lock_release(&s_dump_in_progress);
#endif
}

/* Guest DRAM or scratchpad bytes at `vaddr`, as a JSON object. No MMIO.
 * 2 MiB RAM is mirrored across the first 8 MiB of each KSEG. */
static int hb_append_ram_peek(char *out, int n, size_t cap, uint32_t vaddr, int len) {
    static const char hexd[] = "0123456789abcdef";
    uint32_t phys = vaddr & 0x1FFFFFFFu;
    const uint8_t *src = NULL;
    int ncopy = len;
    if (ncopy < 0) ncopy = 0;
    if (phys >= 0x1F800000u && phys < 0x1F800400u) {
        uint8_t *sp = memory_get_scratchpad_ptr();
        if (sp) {
            uint32_t off = phys - 0x1F800000u;
            src = sp + off;
            if (off + (uint32_t)ncopy > 0x400u)
                ncopy = (int)(0x400u - off);
        }
    } else if (phys < 0x00800000u && g_psx_ram) {
        uint32_t folded = phys & 0x1FFFFFu;
        src = g_psx_ram + folded;
        if (folded + (uint32_t)ncopy > 0x200000u)
            ncopy = (int)(0x200000u - folded);
    }
    if (!src) ncopy = 0;
    int m = snprintf(out + n, cap - (size_t)n,
                     "{\"addr\":\"0x%08X\",\"len\":%d,\"hex\":\"",
                     vaddr, ncopy);
    if (m > 0) n += m;
    for (int i = 0; i < ncopy && (size_t)(n + 3) < cap; i++) {
        out[n++] = hexd[(src[i] >> 4) & 0xF];
        out[n++] = hexd[src[i] & 0xF];
    }
    if ((size_t)(n + 2) < cap) { out[n++] = '"'; out[n++] = '}'; }
    return n;
}

/* If the insn at $ra-8 is j/jal, return its target (live RAM, not AOT). */
static uint32_t hb_jal_target_from_ra(uint32_t ra) {
    uint32_t pc, phys, insn, op;
    const uint8_t *src = NULL;
    if (ra < 8u) return 0;
    pc = (ra - 8u) & ~3u;
    phys = pc & 0x1FFFFFFFu;
    if (phys >= 0x1F800000u && phys + 4u <= 0x1F800400u) {
        uint8_t *sp = memory_get_scratchpad_ptr();
        if (sp) src = sp + (phys - 0x1F800000u);
    } else if (phys < 0x00800000u && g_psx_ram) {
        src = g_psx_ram + (phys & 0x1FFFFFu);
    }
    if (!src) return 0;
    memcpy(&insn, src, 4);
    op = (insn >> 26) & 0x3Fu;
    if (op != 2u && op != 3u) return 0; /* j / jal */
    return (pc & 0xF0000000u) | ((insn & 0x03FFFFFFu) << 2);
}

/* Format the CPU register file (pc + all 32 GPRs) and the full 1 KB
 * scratchpad as JSON into `out`. Returns bytes written (NUL-terminated,
 * clamped to cap). Shared by the small per-tick heartbeat and the big
 * auto-dump so both carry identical state.
 *
 * Why this is the decisive observability for a logical hang: the scratchpad
 * (0x1F800000..0x1F8003FF) is the R3000A's only fast working RAM, and PSX
 * engines keep per-frame command/entity-list state there. A spin-freeze
 * leaves its cause in those words (Tomba's dwarf-village dialogue processor
 * at 0x8010D464 gates its entire loop on scratchpad 0x19E/0x1FC/0x250/0x260/
 * 0x3C4). The register file pins down the poll site, and $t1 (gpr[9]) holds
 * the BIOS A0/B0/C0 function index while the guest is parked in a kernel-call
 * poll — i.e. "which B0 function is it waiting on" with no extra plumbing.
 * Emitting the GPRs in the same shape as psx_last_run_report.json's "cpu"
 * means existing analysis tooling reads it unchanged. COP0 sr/cause/epc
 * (plus IEc / IM2) are required to tell a VSync wait from a stuck IRQ
 * gate — R3000A has no EXL; IEc=0 is "cannot take VBlank". */
static int hb_format_cpu_scratchpad(char *out, size_t cap) {
    if (cap < 64) { if (cap) out[0] = 0; return 0; }
    const CPUState *cpu = debug_cpu_ptr;
    uint32_t sr = cpu ? cpu->cop0[12] : 0u;
    int n = snprintf(out, cap,
                     "  \"cpu\":{\"pc\":\"0x%08X\",\"hi\":\"0x%08X\",\"lo\":\"0x%08X\","
                     "\"sr\":\"0x%08X\",\"cause\":\"0x%08X\",\"epc\":\"0x%08X\","
                     "\"iec\":%u,\"im2\":%u,\"gpr\":[",
                     cpu ? cpu->pc : 0u,
                     cpu ? cpu->hi : 0u,
                     cpu ? cpu->lo : 0u,
                     sr,
                     cpu ? cpu->cop0[13] : 0u,
                     cpu ? cpu->cop0[14] : 0u,
                     (sr & 1u) ? 1u : 0u,
                     (sr & (1u << 10)) ? 1u : 0u);
    for (int i = 0; i < 32 && n > 0 && (size_t)n < cap; i++) {
        int m = snprintf(out + n, cap - (size_t)n, "%s\"0x%08X\"",
                         i ? "," : "", cpu ? cpu->gpr[i] : 0u);
        if (m <= 0) break;
        n += m;
    }
    if (n > 0 && (size_t)n < cap) {
        int m = snprintf(out + n, cap - (size_t)n, "]},\n  \"scratchpad\":\"");
        if (m > 0) n += m;
    }
    const uint8_t *sp = memory_get_scratchpad_ptr();
    if (sp) {
        static const char hexd[] = "0123456789abcdef";
        for (int i = 0; i < 1024 && (size_t)(n + 3) < cap; i++) {
            out[n++] = hexd[(sp[i] >> 4) & 0xF];
            out[n++] = hexd[sp[i] & 0xF];
        }
    }
    if ((size_t)(n + 2) < cap) out[n++] = '"';

    /* DRAM slices: $ra-32 (jalr at ra-8), $s0-16, j/jal target, overlay page. */
    {
        uint32_t ra = cpu ? (cpu->gpr[31] & ~3u) : 0u;
        uint32_t s0 = cpu ? (cpu->gpr[16] & ~3u) : 0u;
        uint32_t ra_peek = (ra >= 32u) ? (ra - 32u) : ra;
        uint32_t s0_peek = (s0 >= 16u) ? (s0 - 16u) : s0;
        uint32_t jal_tgt = hb_jal_target_from_ra(ra);
        int m = snprintf(out + n, cap - (size_t)n,
                         ",\n  \"ram_peeks\":{\"ra\":");
        if (m > 0) n += m;
        n = hb_append_ram_peek(out, n, cap, ra_peek, 64);
        m = snprintf(out + n, cap - (size_t)n, ",\"s0\":");
        if (m > 0) n += m;
        n = hb_append_ram_peek(out, n, cap, s0_peek, 48);
        m = snprintf(out + n, cap - (size_t)n, ",\"jal_target\":");
        if (m > 0) n += m;
        n = hb_append_ram_peek(out, n, cap, jal_tgt, jal_tgt ? 64 : 0);
        m = snprintf(out + n, cap - (size_t)n, ",\"overlay_80165000\":");
        if (m > 0) n += m;
        n = hb_append_ram_peek(out, n, cap, 0x80165000u, 64);
        /* dev_cmd_round_dispatch state: the whole driver fn-ptr/callback
         * block 0x801BE780-0x801BE830 — error fn @0x801BE780, per-op callback
         * cells @0x801BE784..0x801BE7B4, round-robin counter @0x801BE7C4 and
         * the 5-slot handler table @0x801BE808. A wild fn like 0x801BCB98 is a
         * CD command-block field address; dumping the full block names which
         * callback slot held the data pointer. */
        m = snprintf(out + n, cap - (size_t)n, ",\"devcmd_rr\":");
        if (m > 0) n += m;
        n = hb_append_ram_peek(out, n, cap, 0x801BE780u, 0xB0);
        /* Last dev_cmd_round_dispatch table reads: {idx, table_addr, fn}.
         * The entry whose fn is the wild dispatch target names whether the
         * counter went OOB (tbl far from 0x801BE808) or a slot was bad. */
        {
            uint32_t pos = g_drr_ring_pos;
            int shown = 0;
            m = snprintf(out + n, cap - (size_t)n, ",\"drr_ring\":[");
            if (m > 0) n += m;
            for (int k = 0; k < 16 && (size_t)(n + 48) < cap; k++) {
                uint32_t i = (pos - 1u - (uint32_t)k) & 63u;
                m = snprintf(out + n, cap - (size_t)n,
                             "%s{\"idx\":\"0x%08X\",\"tbl\":\"0x%08X\",\"fn\":\"0x%08X\"}",
                             shown ? "," : "",
                             g_drr_idx_ring[i], g_drr_tbl_ring[i], g_drr_fn_ring[i]);
                if (m > 0) n += m;
                shown++;
            }
            m = snprintf(out + n, cap - (size_t)n, "]");
            if (m > 0) n += m;
        }
        if ((size_t)(n + 2) < cap) out[n++] = '}';
    }

    out[n] = 0;
    return n;
}

/* freeze dump write: uint32_t wedge_kind = s_last_wedge_kind */
static int freeze_dump_write(long long wall, uint64_t frame, uint64_t cyc,
                             uint64_t exc_reentry, uint32_t cur_fn,
                             uint32_t last_store, uint32_t i_stat_v,
                             uint32_t i_mask_v, int in_exc,
                             uint64_t total_checks, uint32_t dispatch_count,
                             uint64_t exc_entries,
                             uint16_t sio_stat_v, uint16_t sio_ctrl_v,
                             int sio_card_active, int mc_max, int tx_writes)
{
    /* Snapshot the kind at entry — the global can be flipped mid-write by
     * the other thread, which is what sent the fatal (kind 4) path into
     * the SuspendThread stack walkers on the main thread. */
    uint32_t wedge_kind = s_last_wedge_kind;

#ifdef _WIN32
    if (InterlockedCompareExchange((volatile LONG *)&s_dump_in_progress, 1, 0) != 0)
        return 0;
#else
    if (__sync_lock_test_and_set(&s_dump_in_progress, 1) != 0)
        return 0;
#endif

    char path[128];
    uint32_t sequence = s_dump_sequence++;
    if (!freeze_dump_format_path(path, sizeof(path), s_backend, wall, sequence)) {
        freeze_dump_unlock();
        return 0;
    }

    FILE *f = fopen(path, "wb");
    if (!f) { freeze_dump_unlock(); return 0; }

    /* Large stdio buffer so multi-MB JSON arrays write efficiently. */
    static char io_buf[1 << 16];
    setvbuf(f, io_buf, _IOFBF, sizeof(io_buf));

    fprintf(f,
        "{\n"
        "  \"backend\":\"%s\",\n"
        "  \"wall_clock_epoch\":%lld,\n"
        "  \"frame_count\":%llu,\n"
        "  \"psx_cycle_count\":%llu,\n"
        "  \"current_func\":\"0x%08X\",\n"
        "  \"last_store_pc\":\"0x%08X\",\n"
        "  \"total_checks\":%llu,\n"
        "  \"dispatch_count\":%u,\n"
        "  \"in_exception\":%d,\n"
        "  \"exception_entries\":%llu,\n"
        "  \"exception_reentry_blocks\":%llu,\n"
        "  \"sio_stat\":\"0x%04X\",\n"
        "  \"sio_ctrl\":\"0x%04X\",\n"
        "  \"sio_card_active\":%d,\n"
        "  \"i_stat\":\"0x%08X\",\n"
        "  \"i_mask\":\"0x%08X\",\n"
        "  \"mc_max_state\":%d,\n"
        "  \"tx_writes\":%d,\n"
        "  \"dirty_ram_blocks\":%llu,\n"
        "  \"dirty_ram_insns\":%llu,\n"
        "  \"dirty_pump_max_gap_insns\":%llu,\n"
        "  \"dirty_pump_count\":%llu,\n"
        "  \"tcp_send_stall_ms\":%llu,\n"
        "  \"tcp_clients_dropped\":%u,\n"
        "  \"bail_first\":%llu,\n"
        "  \"bail_resolved\":%llu,\n"
        "  \"bail_flattened\":%llu,\n"
        "  \"bail_anomaly\":%llu,\n"
        "  \"present_slow_count\":%u,\n"
        "  \"present_vsync_disabled\":%d,\n"
        "  \"wedge_kind\":%u,\n"
        "  \"wedge_kind_name\":\"%s\",\n"
        "  \"caps\":{\"wtrace_all\":%u,\"wtrace\":%u,\"frames\":%u,"
                  "\"sio_pc\":%u,\"thread\":%u,\"restore\":%u,\"fn_entry\":%u,"
                  "\"dirty_block\":%u},\n",
        s_backend, wall,
        (unsigned long long)frame, (unsigned long long)cyc,
        cur_fn, last_store,
        (unsigned long long)total_checks, dispatch_count,
        in_exc,
        (unsigned long long)exc_entries,
        (unsigned long long)exc_reentry,
        (unsigned)sio_stat_v, (unsigned)sio_ctrl_v,
        sio_card_active,
        i_stat_v, i_mask_v,
        mc_max, tx_writes,
        (unsigned long long)g_dirty_ram_blocks_run,
        (unsigned long long)g_dirty_ram_insns_run,
        (unsigned long long)g_dirty_pump_max_gap_insns,
        (unsigned long long)g_dirty_pump_count,
        (unsigned long long)debug_server_get_tcp_stall_ms(),
        debug_server_get_tcp_drops(),
        (unsigned long long)g_psx_bail_first,
        (unsigned long long)g_psx_bail_resolved,
        (unsigned long long)g_psx_bail_flattened,
        (unsigned long long)g_psx_bail_anomaly,
        g_present_slow_count,
        g_present_vsync_disabled,
        wedge_kind,
        (wedge_kind == 1) ? "hard_freeze" :
        (wedge_kind == 2) ? "reentry_storm" :
        (wedge_kind == 3) ? "slow_frames" :
        (wedge_kind == 4) ? "fatal" :
        (wedge_kind == 5) ? "spin_freeze" : "unknown",
        (unsigned)DUMP_CAP_WTRACE_ALL,
        (unsigned)DUMP_CAP_WTRACE,
        (unsigned)DUMP_CAP_FRAME_HISTORY,
        (unsigned)DUMP_CAP_SIO_PC,
        (unsigned)DUMP_CAP_THREAD_TRACE,
        (unsigned)DUMP_CAP_RESTORE_TRACE,
        (unsigned)DUMP_CAP_FN_ENTRY,
        (unsigned)DUMP_CAP_DIRTY_BLOCK);

    fputs("  \"heartbeat_ring\":[\n", f);
    uint32_t avail = s_ring_count;
    uint32_t start = (s_ring_count < RING_CAP) ? 0 : s_ring_head;
    for (uint32_t i = 0; i < avail; i++) {
        HbRingEntry *e = &s_ring[(start + i) % RING_CAP];
        fprintf(f,
            "    {\"wall\":%lld,\"frame\":%llu,\"cyc\":%llu,"
            "\"exc_re\":%llu,\"dirty_insns\":%llu,"
            "\"cur_fn\":\"0x%08X\",\"store_pc\":\"0x%08X\","
            "\"i_stat\":\"0x%08X\",\"sio_stat\":\"0x%04X\","
            "\"sio_ctrl\":\"0x%04X\",\"in_exc\":%u,\"mc_max\":%u,"
            "\"t1_count\":%u,\"t1_irq_fired\":%llu,"
            "\"tcp_ms\":%llu}%s\n",
            e->wall_clock,
            (unsigned long long)e->frame_count,
            (unsigned long long)e->psx_cycle_count,
            (unsigned long long)e->exc_reentry,
            (unsigned long long)e->dirty_ram_insns,
            e->current_func, e->last_store_pc,
            e->i_stat, (unsigned)e->sio_stat, (unsigned)e->sio_ctrl,
            (unsigned)e->in_exception, (unsigned)e->mc_max_state,
            (unsigned)e->t1_count, (unsigned long long)e->t1_irq_fired,
            (unsigned long long)e->tcp_stall_ms,
            (i + 1 < avail) ? "," : "");
    }
    fputs("  ],\n", f);

    fputs("  \"wtrace_all\":", f);
    debug_server_freeze_dump_wtrace_all_json(f, DUMP_CAP_WTRACE_ALL);
    fputs(",\n", f);

    fputs("  \"wtrace\":", f);
    debug_server_freeze_dump_wtrace_json(f, DUMP_CAP_WTRACE);
    fputs(",\n", f);

    fputs("  \"frame_history\":", f);
    debug_server_freeze_dump_frame_history_json(f, DUMP_CAP_FRAME_HISTORY);
    fputs(",\n", f);

    fputs("  \"sio_pc_trace\":", f);
    debug_server_freeze_dump_sio_pc_json(f, DUMP_CAP_SIO_PC);
    fputs(",\n", f);

    fputs("  \"thread_trace\":", f);
    debug_server_freeze_dump_thread_trace_json(f, DUMP_CAP_THREAD_TRACE);
    fputs(",\n", f);

    fputs("  \"restore_trace\":", f);
    debug_server_freeze_dump_restore_trace_json(f, DUMP_CAP_RESTORE_TRACE);
    fputs(",\n", f);

    fputs("  \"fn_entry\":", f);
    debug_server_freeze_dump_fn_entry_json(f, DUMP_CAP_FN_ENTRY);
    fputs(",\n", f);

    fputs("  \"dirty_block\":", f);
    debug_server_freeze_dump_dirty_block_json(f, DUMP_CAP_DIRTY_BLOCK);
    fputs(",\n", f);

    freeze_dump_device_state_json(f);
    fputs(",\n", f);

#ifdef _WIN32
    /* Main-thread call stack. Hard freeze (wedge_kind==1): one snapshot of the
     * wedged thread in `main_stack`. Still-running wedges (kind 2 reentry
     * storm, kind 3 slow frames): a single frame is noise — take multiple
     * samples in `main_stack_samples` to expose the recurring wait (the
     * dispatch/handler chain, or a driver present block). */
    fputs("  \"main_stack\":", f);
    if (wedge_kind == 1) {
        freeze_dump_main_stack_json(f);
    } else {
        fputs("[]", f);
    }
    fputs(",\n  \"main_stack_samples\":", f);
    if (wedge_kind == 2 || wedge_kind == 3 || wedge_kind == 5) {
        freeze_dump_main_stack_samples_json(f, 8);
    } else {
        fputs("[]", f);
    }
    fputs("\n", f);
#else
    fputs("  \"main_stack\":[]\n", f);
#endif

    {
        static char cs_buf[6144];
        hb_format_cpu_scratchpad(cs_buf, sizeof(cs_buf));
        fputs(",\n", f);
        fputs(cs_buf, f);
        fputs("\n", f);
    }

    fputs("}\n", f);
    int written = !ferror(f);
    if (fclose(f) != 0) written = 0;
    if (!written) (void)remove(path);
    freeze_dump_unlock();
    return written;
}

/* Full ring dump for deliberate fatal sites (psx_fatal_halt). Runs ON the
 * faulting (main) thread, unlike the watchdog path — wedge kind 4 keeps
 * freeze_dump_write away from the SuspendThread-based stack walkers,
 * which would self-suspend here. Gathers the same diag snapshot the
 * heartbeat tick does so the dump is self-contained. */
void freeze_heartbeat_fatal_dump(const char *reason) {
    (void)reason;  /* reason travels via g_psx_fatal_reason in the heartbeat */

    /* First dump wins. A post-mortem TCP command served from the fatal
     * halt loop can trip a host fault whose SEH handler also calls this;
     * the original fatal state is the one worth keeping. */
    static int s_fatal_dumped = 0;
    if (s_fatal_dumped) return;
    s_fatal_dumped = 1;

    uint64_t total_checks = 0;
    uint32_t dispatch_count = 0;
    int in_exc = 0;
    int post_cool = 0;
    uint64_t exc_entries = 0;
    uint64_t exc_reentry = 0;
    psx_get_freeze_diag(&total_checks, &dispatch_count, &in_exc,
                        &post_cool, &exc_entries, &exc_reentry);

    int sio_irq_pending = 0;
    int sio_irq_countdown = 0;
    uint16_t sio_stat = 0;
    uint16_t sio_ctrl = 0;
    int card_active = 0;
    sio_get_freeze_diag(&sio_irq_pending, &sio_irq_countdown,
                        &sio_stat, &sio_ctrl, &card_active);

    s_last_wedge_kind = 4;
    (void)freeze_dump_write((long long)time(NULL), s_frame_count,
                            psx_get_cycle_count(), exc_reentry,
                            g_debug_current_func_addr, g_debug_last_store_pc,
                            i_stat, i_mask, in_exc, total_checks,
                            dispatch_count, exc_entries,
                            sio_stat, sio_ctrl, card_active,
                            sio_get_mc_max_state(), sio_get_tx_writes());
}

/* heartbeat write: uint64_t cyc = psx_get_cycle_count() */
static void heartbeat_write(void) {
    uint64_t cyc = psx_get_cycle_count();
    uint64_t frame = s_frame_count;
    uint32_t cur_fn = g_debug_current_func_addr;
    uint32_t last_store = g_debug_last_store_pc;

    uint64_t total_checks = 0;
    uint32_t dispatch_count = 0;
    int in_exc = 0;
    int post_cool = 0;
    uint64_t exc_entries = 0;
    uint64_t exc_reentry = 0;
    psx_get_freeze_diag(&total_checks, &dispatch_count, &in_exc,
                        &post_cool, &exc_entries, &exc_reentry);

    int sio_irq_pending = 0;
    int sio_irq_countdown = 0;
    uint16_t sio_stat = 0;
    uint16_t sio_ctrl = 0;
    int card_active = 0;
    sio_get_freeze_diag(&sio_irq_pending, &sio_irq_countdown,
                        &sio_stat, &sio_ctrl, &card_active);

    int mc_max = sio_get_mc_max_state();
    int tx_writes = sio_get_tx_writes();

    /* Wall-clock seconds since epoch — coarse but enough to spot stalls. */
    long long wall = (long long)time(NULL);

    /* Push current state into the ring. The ring captures the seconds
     * leading up to the freeze; when main thread stalls, "current" values
     * stop advancing but the ring's older entries still show the recent
     * trajectory. */
    HbRingEntry *re = &s_ring[s_ring_head];
    re->frame_count     = frame;
    re->psx_cycle_count = cyc;
    re->exc_reentry     = exc_reentry;
    re->dirty_ram_insns = g_dirty_ram_insns_run;
    re->current_func    = cur_fn;
    re->last_store_pc   = last_store;
    re->i_stat          = i_stat;
    re->sio_stat        = sio_stat;
    re->sio_ctrl        = sio_ctrl;
    re->in_exception    = (uint8_t)in_exc;
    re->mc_max_state    = (uint8_t)mc_max;
    re->wall_clock      = wall;
    re->tcp_stall_ms    = debug_server_get_tcp_stall_ms();
    { uint16_t _t1c = 0; uint64_t _t1f = 0;
      timers_get_debug(1, &_t1c, NULL, NULL, &_t1f);
      re->t1_count = _t1c; re->t1_irq_fired = _t1f; }
    s_ring_head = (s_ring_head + 1) % RING_CAP;
    if (s_ring_count < RING_CAP) s_ring_count++;

    /* ---- Wedge detection: bounded automatic dump ----
     * Walk back WEDGE_WINDOW_TICKS in the heartbeat ring (just pushed
     * above) and compute deltas. Trigger if any of:
     *   A. frame_count delta == 0                  (hard freeze)
     *   B. exc_reentry delta PER FRAME > threshold (reentry storm)
     *   C. frame_count delta < slow-frames floor   (host-side stall)
     *
     * Only fires once the ring has enough history. The dump policy requires
     * a sustained healthy interval before it accepts a new event, and bounds
     * automatic full dumps for the process. Deliberate fatal dumps bypass it. */
    uint32_t wedge_kind = 0;  /* 0=healthy 1=hard 2=reentry storm 3=slow frames */
    if (s_ring_count >= WEDGE_WINDOW_TICKS) {
        /* The just-pushed tick is at (s_ring_head - 1). The oldest in
         * our window is WEDGE_WINDOW_TICKS - 1 ticks before it. */
        uint32_t newest_idx = (s_ring_head + RING_CAP - 1u) % RING_CAP;
        uint32_t oldest_idx = (s_ring_head + RING_CAP - WEDGE_WINDOW_TICKS) % RING_CAP;
        uint64_t newest_frame = s_ring[newest_idx].frame_count;
        uint64_t oldest_frame = s_ring[oldest_idx].frame_count;
        uint64_t newest_excre = s_ring[newest_idx].exc_reentry;
        uint64_t oldest_excre = s_ring[oldest_idx].exc_reentry;
        uint64_t frame_delta = (newest_frame >= oldest_frame)
                               ? (newest_frame - oldest_frame) : 0;
        uint64_t excre_delta = (newest_excre >= oldest_excre)
                               ? (newest_excre - oldest_excre) : 0;

        /* Logical-hang (kind D) signature: the executing function, the last
         * store PC, and the retired dirty-RAM instruction count are all
         * unchanged across the whole window. Requiring all three pinned makes
         * this specific to a guest spin loop — a legitimate long native
         * compute would still move last_store_pc, and any interpreted/overlay
         * work would advance dirty_insns. Checked only when frames are
         * advancing healthily (kinds 1/2/3 take precedence below). */
        int logic_pinned =
            (s_ring[newest_idx].current_func    == s_ring[oldest_idx].current_func) &&
            (s_ring[newest_idx].last_store_pc   == s_ring[oldest_idx].last_store_pc) &&
            (s_ring[newest_idx].dirty_ram_insns == s_ring[oldest_idx].dirty_ram_insns);

        if (frame_delta == 0)
            wedge_kind = 1;
        else if (excre_delta / frame_delta > WEDGE_EXC_REENTRY_PER_FRAME_THRESHOLD)
            wedge_kind = 2;
        else if (frame_delta < WEDGE_SLOW_FRAMES_MAX_DELTA)
            wedge_kind = 3;
        else if (logic_pinned)
            wedge_kind = 5;  /* spin freeze: game wedged while frames advance */
    }

    if (freeze_dump_policy_observe(&s_dump_policy, wedge_kind,
                                   g_psx_fatal_reason != NULL)) {
        s_last_wedge_kind = wedge_kind;
        int written = freeze_dump_write(
            wall, frame, cyc, exc_reentry, cur_fn, last_store,
            i_stat, i_mask, in_exc, total_checks,
            dispatch_count, exc_entries,
            sio_stat, sio_ctrl, card_active, mc_max, tx_writes);
        freeze_dump_policy_record_result(&s_dump_policy, written);
    }

    /* Timer1/RootCounter1 decode (Tomba 2 RCnt-wait diagnosis): if the game
     * spins on an RCnt1-based wait that never completes, t1_irq_fired stays
     * flat and/or t1_count never reaches t1_target. clock-source (mode bits
     * 8-9) is decoded because a bad clock-source would make T1 never tick. */
    uint16_t t1_count = 0, t1_target = 0; uint32_t t1_mode = 0; uint64_t t1_irq_fired = 0;
    timers_get_debug(1, &t1_count, &t1_target, &t1_mode, &t1_irq_fired);
    unsigned t1_clk = (unsigned)((t1_mode >> 8) & 3u);
    unsigned t1_irq_on_target = (unsigned)((t1_mode >> 4) & 1u);

    /* Bail-source ledger: the dominant wild-return source (= the game wait-site
     * spinning into the kernel) + how many distinct sites bail. */
    uint32_t bl_site_ra = 0, bl_wild = 0, bl_ssp = 0, bl_gsp = 0, bl_uniq = 0;
    uint64_t bl_count = 0;
    psx_bail_ledger_top(&bl_site_ra, &bl_wild, &bl_ssp, &bl_gsp, &bl_count, &bl_uniq);

    /* FAIL-FAST reasons contain raw newlines; unescaped they break this JSON
     * (psx_freeze_heartbeat.json.tmp was invalid on the TM4 jalr dumps). */
    char fatal_esc[384];
    fatal_esc[0] = 0;
    if (g_psx_fatal_reason) {
        size_t w = 0;
        for (const char *p = g_psx_fatal_reason; *p && w + 2 < sizeof(fatal_esc); p++) {
            unsigned char ch = (unsigned char)*p;
            if (ch == '\\' || ch == '"') {
                fatal_esc[w++] = '\\';
                fatal_esc[w++] = (char)ch;
            } else if (ch >= 0x20) {
                fatal_esc[w++] = (char)ch;
            } else {
                fatal_esc[w++] = ' ';
            }
        }
        fatal_esc[w] = 0;
    }

    /* Buffer sized for current-state JSON + ring (~256B per ring entry). */
    static char buf[64 * 1024];
    int n = snprintf(buf, sizeof(buf),
        "{\n"
        "  \"backend\":\"%s\",\n"
        "  \"wall_clock_epoch\":%lld,\n"
        "  \"frame_count\":%llu,\n"
        "  \"psx_cycle_count\":%llu,\n"
        "  \"current_func\":\"0x%08X\",\n"
        "  \"last_store_pc\":\"0x%08X\",\n"
        "  \"total_checks\":%llu,\n"
        "  \"dispatch_count\":%u,\n"
        "  \"in_exception\":%d,\n"
        "  \"post_exception_cooldown\":%d,\n"
        "  \"exception_entries\":%llu,\n"
        "  \"exception_reentry_blocks\":%llu,\n"
        "  \"sio_irq_pending\":%d,\n"
        "  \"sio_irq_countdown\":%d,\n"
        "  \"sio_stat\":\"0x%04X\",\n"
        "  \"sio_ctrl\":\"0x%04X\",\n"
        "  \"sio_card_active\":%d,\n"
        "  \"i_stat\":\"0x%08X\",\n"
        "  \"i_mask\":\"0x%08X\",\n"
        "  \"mc_max_state\":%d,\n"
        "  \"tx_writes\":%d,\n"
        "  \"dirty_ram_blocks\":%llu,\n"
        "  \"dirty_ram_insns\":%llu,\n"
        "  \"dirty_pump_max_gap_insns\":%llu,\n"
        "  \"dirty_pump_count\":%llu,\n"
        "  \"t1_count\":%u,\n"
        "  \"t1_target\":%u,\n"
        "  \"t1_mode\":\"0x%04X\",\n"
        "  \"t1_clock_src\":%u,\n"
        "  \"t1_irq_on_target\":%u,\n"
        "  \"t1_irq_fired\":%llu,\n"
        "  \"bail_top_site_ra\":\"0x%08X\",\n"
        "  \"bail_top_wild_pc\":\"0x%08X\",\n"
        "  \"bail_top_site_sp\":\"0x%08X\",\n"
        "  \"bail_top_guest_sp\":\"0x%08X\",\n"
        "  \"bail_top_count\":%llu,\n"
        "  \"bail_unique_keys\":%u,\n"
        "  \"bail_first_site_ra\":\"0x%08X\",\n"
        "  \"bail_first_wild_pc\":\"0x%08X\",\n"
        "  \"bail_first_frame\":%u,\n"
        "  \"bail_first_in_exc\":%u,\n"
        "  \"ra_tw_latched\":%u,\n"
        "  \"ra_tw_site\":%u,\n"
        "  \"ra_tw_pc\":\"0x%08X\",\n"
        "  \"ra_tw_prev_ra\":\"0x%08X\",\n"
        "  \"ra_tw_frame\":%u,\n"
        "  \"ra_tw_in_exc\":%u,\n"
        "  \"ra_tw_sp\":\"0x%08X\",\n"
        "  \"vblank_raise_count\":%llu,\n"
        "  \"vblank_deliver_count\":%llu,\n"
        "  \"vblank_ack_count\":%llu,\n"
        "  \"irq_deliver_count\":%llu,\n"
        "  \"tcp_send_stall_ms\":%llu,\n"
        "  \"tcp_clients_dropped\":%u,\n"
        "  \"bail_first\":%llu,\n"
        "  \"bail_resolved\":%llu,\n"
        "  \"bail_flattened\":%llu,\n"
        "  \"bail_anomaly\":%llu,\n"
        "  \"automatic_freeze_dumps\":%u,\n"
        "  \"failed_freeze_dumps\":%u,\n"
        "  \"suppressed_freeze_events\":%u,\n"
        "  \"automatic_freeze_dump_limit\":%u,\n"
        "  \"fatal\":%s%s%s\n"
        "}\n",
        s_backend,
        wall,
        (unsigned long long)frame,
        (unsigned long long)cyc,
        cur_fn,
        last_store,
        (unsigned long long)total_checks,
        dispatch_count,
        in_exc,
        post_cool,
        (unsigned long long)exc_entries,
        (unsigned long long)exc_reentry,
        sio_irq_pending,
        sio_irq_countdown,
        (unsigned)sio_stat,
        (unsigned)sio_ctrl,
        card_active,
        i_stat, i_mask,
        mc_max,
        tx_writes,
        (unsigned long long)g_dirty_ram_blocks_run,
        (unsigned long long)g_dirty_ram_insns_run,
        (unsigned long long)g_dirty_pump_max_gap_insns,
        (unsigned long long)g_dirty_pump_count,
        (unsigned)t1_count,
        (unsigned)t1_target,
        (unsigned)t1_mode,
        t1_clk,
        t1_irq_on_target,
        (unsigned long long)t1_irq_fired,
        bl_site_ra,
        bl_wild,
        bl_ssp,
        bl_gsp,
        (unsigned long long)bl_count,
        bl_uniq,
        g_bail_first_site_ra,
        g_bail_first_wild_pc,
        g_bail_first_frame,
        g_bail_first_in_exc,
        g_ra_tw_latched,
        g_ra_tw_site,
        g_ra_tw_pc,
        g_ra_tw_prev_ra,
        g_ra_tw_frame,
        g_ra_tw_in_exc,
        g_ra_tw_sp,
        (unsigned long long)g_vblank_raise_count,
        (unsigned long long)g_vblank_deliver_count,
        (unsigned long long)g_vblank_ack_count,
        (unsigned long long)g_irq_deliver_count,
        (unsigned long long)debug_server_get_tcp_stall_ms(),
        debug_server_get_tcp_drops(),
        (unsigned long long)g_psx_bail_first,
        (unsigned long long)g_psx_bail_resolved,
        (unsigned long long)g_psx_bail_flattened,
        (unsigned long long)g_psx_bail_anomaly,
        s_dump_policy.automatic_dumps,
        s_dump_policy.failed_dumps,
        s_dump_policy.suppressed_events,
        (unsigned)FREEZE_DUMP_AUTO_LIMIT,
        g_psx_fatal_reason ? "\"" : "",
        g_psx_fatal_reason ? fatal_esc : "null",
        g_psx_fatal_reason ? "\"" : "");

    if (n <= 0 || n >= (int)sizeof(buf)) return;

    /* Append pre-freeze history ring. Format: array of compact rows,
     * oldest first, newest last. Reader can spot the moment all values
     * stop advancing — that's the stall point. */
    /* Strip the closing brace of the main object so we can append. */
    if (n > 0 && buf[n - 1] == '\n') n--;     /* drop trailing newline */
    if (n > 0 && buf[n - 1] == '}')  n--;     /* drop closing brace */
    if (n > 0 && buf[n - 1] == '\n') n--;     /* and any preceding newline */

    int m = snprintf(buf + n, sizeof(buf) - (size_t)n, ",\n  \"ring\":[\n");
    if (m > 0) n += m;

    uint32_t avail = s_ring_count;
    uint32_t start = (s_ring_count < RING_CAP) ? 0
                   : (s_ring_head /* head points to next-to-write = oldest */);
    for (uint32_t i = 0; i < avail; i++) {
        HbRingEntry *e = &s_ring[(start + i) % RING_CAP];
        m = snprintf(buf + n, sizeof(buf) - (size_t)n,
            "    {\"wall\":%lld,\"frame\":%llu,\"cyc\":%llu,"
            "\"exc_re\":%llu,\"dirty_insns\":%llu,"
            "\"cur_fn\":\"0x%08X\",\"store_pc\":\"0x%08X\","
            "\"i_stat\":\"0x%08X\",\"sio_stat\":\"0x%04X\","
            "\"sio_ctrl\":\"0x%04X\",\"in_exc\":%u,\"mc_max\":%u,"
            "\"t1_count\":%u,\"t1_irq_fired\":%llu,"
            "\"tcp_ms\":%llu}%s\n",
            e->wall_clock,
            (unsigned long long)e->frame_count,
            (unsigned long long)e->psx_cycle_count,
            (unsigned long long)e->exc_reentry,
            (unsigned long long)e->dirty_ram_insns,
            e->current_func, e->last_store_pc,
            e->i_stat, (unsigned)e->sio_stat, (unsigned)e->sio_ctrl,
            (unsigned)e->in_exception, (unsigned)e->mc_max_state,
            (unsigned)e->t1_count, (unsigned long long)e->t1_irq_fired,
            (unsigned long long)e->tcp_stall_ms,
            (i + 1 < avail) ? "," : "");
        if (m <= 0 || (size_t)(n + m) >= sizeof(buf)) break;
        n += m;
    }
    m = snprintf(buf + n, sizeof(buf) - (size_t)n, "  ],\n");
    if (m > 0) n += m;

    /* CPU register file + full scratchpad: the wedged state of a logical
     * hang, present every tick so it survives even a plain force-close
     * (no auto-dump needed). See hb_format_cpu_scratchpad. */
    m = hb_format_cpu_scratchpad(buf + n, sizeof(buf) - (size_t)n);
    if (m > 0) n += m;

    m = snprintf(buf + n, sizeof(buf) - (size_t)n, "\n}\n");
    if (m > 0) n += m;

    /* Atomic overwrite via .tmp + rename. Avoids a reader catching a
     * mid-write file and parsing partial JSON. Cheap on Windows
     * (MoveFileEx with REPLACE_EXISTING). */
    char tmp_path[64];
    snprintf(tmp_path, sizeof(tmp_path), HB_FILE ".tmp");

    FILE *f = fopen(tmp_path, "wb");
    if (!f) return;
    fwrite(buf, 1, (size_t)n, f);
    fclose(f);

#ifdef _WIN32
    MoveFileExA(tmp_path, HB_FILE,
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    rename(tmp_path, HB_FILE);
#endif
}

#ifdef _WIN32
/* heartbeat thread: for (;;)  */
static DWORD WINAPI heartbeat_thread(LPVOID arg) {
    (void)arg;
    for (;;) {
        heartbeat_write();
        Sleep(HB_INTERVAL_MS);
    }
}
#endif

/* freeze heartbeat start: if (s_started) return */
void freeze_heartbeat_start(const char *backend_label) {
    /* INTENTIONALLY not gated by PSX_NO_DEBUG_TOOLS. The heartbeat thread
     * is the only observability mechanism that survives a main-thread
     * stall (TCP server is on main thread; debug log functions are
     * called from the stalled code). Cost is ~1 KB/sec disk write and
     * one extra thread — small enough to keep in production builds for
     * crash forensics. */
    if (s_started) return;
    if (backend_label && backend_label[0]) {
        size_t n = strlen(backend_label);
        if (n >= sizeof(s_backend)) n = sizeof(s_backend) - 1;
        memcpy(s_backend, backend_label, n);
        s_backend[n] = 0;
    }
#ifdef _WIN32
    /* Duplicate the main thread's pseudo-handle into a real handle so the
     * heartbeat thread can SuspendThread/GetThreadContext for stack capture
     * on hard freezes. GetCurrentThread() returns a pseudo-handle that's
     * only valid in the calling thread, so the duplication is required. */
    s_main_thread_id = GetCurrentThreadId();
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(),
                         GetCurrentProcess(), &s_main_thread,
                         THREAD_ALL_ACCESS, FALSE, 0)) {
        s_main_thread = NULL;
    }
    s_thread = CreateThread(NULL, 0, heartbeat_thread, NULL, 0, NULL);
    if (s_thread) s_started = 1;
#endif
}
