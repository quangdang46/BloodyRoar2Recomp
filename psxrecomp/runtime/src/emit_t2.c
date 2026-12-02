/* emit_t2.c — last-writer-before-VBlank probe (audit 4474cfaf).
 *
 * call_guest4 (src/clean_bridge.c) is the record-runner dispatch for
 * prim_task_run/prim_list_gte_invoke emit callbacks and deliberately
 * leaves $t2 (gpr[10]) callee-clobbered, so the last emit fn to run owns
 * gpr[10] into the next IRQ poll. Every successful call_guest4 calls
 * emit_t2_note() with the post-call register file; the ring keeps the
 * last EMIT_T2_RING_CAP dispatches so a wild-dispatch wedge can name the
 * fn that left a versus-pos-class t2. Query via debug cmd "emit_t2_ring".
 * Lives in the runtime (not clean_bridge.c) so the psx-runtime-us target,
 * which does not compile clean_bridge.c, still links the debug handler. */
#include <stdint.h>
#include "cpu_state.h"

#define EMIT_T2_RING_CAP 256u
typedef struct EmitT2Entry {
    uint64_t seq;
    uint64_t cycle;
    uint32_t frame;
    uint32_t fn;      /* record-fn entry PC dispatched */
    uint32_t a0;      /* record ptr arg */
    uint32_t pc;      /* caller pc at call_guest4 entry */
    uint32_t ra;      /* caller ra at entry */
    uint32_t gpr10;   /* t2 AFTER callee ran — the poison candidate */
    uint32_t gpr2;    /* v0 result */
} EmitT2Entry;
EmitT2Entry g_emit_t2_ring[EMIT_T2_RING_CAP];
uint64_t    g_emit_t2_seq = 0;
/* Latch for the most recent versus-pos-class t2 (hi16 0x0300-0x0600,
 * lo16 0x0800-0x2000 — the observed wild shape). The 256-deep ring evicts
 * ~1.5M dispatches per few thousand frames, so a rare poison producer
 * would be lost without this. */
EmitT2Entry g_emit_t2_pos_last;
uint32_t    g_emit_t2_pos_count = 0;

extern uint64_t s_frame_count;
extern uint64_t psx_get_cycle_count(void);

void emit_t2_note(CPUState *cpu, uint32_t fn, uint32_t a0,
                  uint32_t pc, uint32_t ra)
{
    EmitT2Entry *e = &g_emit_t2_ring[g_emit_t2_seq & (EMIT_T2_RING_CAP - 1u)];
    e->seq   = g_emit_t2_seq;
    e->cycle = psx_get_cycle_count();
    e->frame = (uint32_t)s_frame_count;
    e->fn    = fn;
    e->a0    = a0;
    e->pc    = pc;
    e->ra    = ra;
    e->gpr10 = cpu->gpr[10];
    e->gpr2  = cpu->gpr[2];
    {
        uint32_t hi = e->gpr10 >> 16, lo = e->gpr10 & 0xFFFFu;
        if (hi >= 0x0300u && hi <= 0x0600u && lo >= 0x0800u && lo <= 0x2000u) {
            g_emit_t2_pos_last = *e;
            g_emit_t2_pos_count++;
        }
    }
    g_emit_t2_seq++;
}
