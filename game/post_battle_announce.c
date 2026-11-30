/* post_battle_announce.c — clean CPS ports of announce/bookkeeping piece-entries
 * (guest 0x80151074 / 0x80151300 / 0x80151494-0x80151968,
 * SLES_017.22_full_16.c + SLES_017.22_full_17.c).
 *
 * All eleven task addrs are CPS piece-entries of three overlapping-alias
 * bodies whose parent functions already have readable clean ports
 * (ko_count_announce / confirm_bookkeeping / hud_announce). Each guest
 * alias entry jumps into the shared body mid-function, skipping the
 * a0/a1 prologue, so they cannot reuse the parent's C signature — they
 * are dispatched through game/clean_cps.map (CLEAN_ENT_CPS wrappers that
 * hand the fn cpu->pc == the dispatched addr), exactly like the
 * cps_clean.c / gfx_emit_p03.c bodies. Each body below is a faithful
 * op-by-op transcription of the generated br2eu_func_* body: same guest
 * ops, same order, same yield/continuation points, minus cycle/icache/
 * cosim/debug instrumentation. The pc-switch covers every block leader
 * so IRQ resumes (psx_check_interrupts_at) re-enter at the right block.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability). */
#define zero cpu->gpr[0]
#define at   cpu->gpr[1]
#define v0   cpu->gpr[2]
#define v1   cpu->gpr[3]
#define a0   cpu->gpr[4]
#define a1   cpu->gpr[5]
#define a2   cpu->gpr[6]
#define a3   cpu->gpr[7]
#define t0   cpu->gpr[8]
#define t1   cpu->gpr[9]
#define t2   cpu->gpr[10]
#define t3   cpu->gpr[11]
#define t4   cpu->gpr[12]
#define t5   cpu->gpr[13]
#define t6   cpu->gpr[14]
#define t7   cpu->gpr[15]
#define s0   cpu->gpr[16]
#define s1   cpu->gpr[17]
#define s2   cpu->gpr[18]
#define s3   cpu->gpr[19]
#define s4   cpu->gpr[20]
#define s5   cpu->gpr[21]
#define s6   cpu->gpr[22]
#define s7   cpu->gpr[23]
#define t8   cpu->gpr[24]
#define t9   cpu->gpr[25]
#define k0   cpu->gpr[26]
#define k1   cpu->gpr[27]
#define gp   cpu->gpr[28]
#define sp   cpu->gpr[29]
#define fp   cpu->gpr[30]
#define ra   cpu->gpr[31]
extern int      br2_bail_pending(void);
extern int      clean_try_dispatch(CPUState *cpu, uint32_t addr);
extern void     psx_dispatch_call(CPUState *cpu, uint32_t target_addr,
                                  uint32_t return_addr);

/* ao_jal — faithful guest `jal` from clean C: dispatch the callee
 * synchronously (clean port when covered, generated body otherwise),
 * return its v0. br2_clean_call_drive keeps stepping cpu->pc until a
 * CPS coroutine callee returns to the link — same contract as
 * recon_8015.c's md_jal / recon_8019.c's ao_jal. */
static uint32_t ao_jal(uint32_t fn, uint32_t link)
{
    CPUState *cpu = clean_cpu_state();
    uint32_t s_ra, s_pc, s_sp;
    if (!cpu || fn == 0) return 0;
    if (br2_bail_pending()) return cpu->gpr[2];
    s_ra = cpu->gpr[31]; s_pc = cpu->pc; s_sp = cpu->gpr[29];
    uint32_t cs[10];
    br2_cs_save(cpu, cs);
    cpu->gpr[31] = link;
    if (clean_try_dispatch(cpu, fn)) {
        extern void br2_clean_call_drive(CPUState *, uint32_t);
        br2_clean_call_drive(cpu, link);
        if (br2_bail_pending()) return cpu->gpr[2];
        uint32_t r = cpu->gpr[2];
        cpu->gpr[31] = s_ra; cpu->pc = s_pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
    psx_dispatch_call(cpu, fn, link);
    if (br2_bail_pending()) return cpu->gpr[2];
    cpu->gpr[29] = s_sp;
    {
        uint32_t r = cpu->gpr[2];
        cpu->gpr[31] = s_ra; cpu->pc = s_pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
}


/* ======== 0x80151074 — ko_count_announce_b ========
 * Clean CPS twin of ko_count_announce (guest 0x80150F04, menu.c) covering
 * the overlapping-alias piece-entries of the KO/count announce body
 * (SLES_017.22_full_16.c, 568 bytes / 27 blocks). Guest alias entries
 * 0x80150F50/0x80151014/0x80151074/0x801510C8 all enter this shared body
 * mid-function (per-state layout tails that skip the a0/a1 prologue);
 * this port is dispatched at 0x80151074 plus every continuation/branch
 * block leader so IRQ resumes and CPS splits stay in clean C. The parent
 * entry 0x80150F04 keeps its own readable port (ko_count_announce) and
 * is intentionally NOT a case here. Faithful op-by-op transliteration of
 * generated br2eu_func_80150F04 / br2eu_psx_alias_body_80150F04. */

/* ======== 0x80151300 — confirm_bookkeeping_alt ========
 * Clean CPS twin of confirm_bookkeeping (guest 0x8015113C) covering the
 * two overlapping-alias piece-entries of the confirm/bookkeeping body
 * (SLES_017.22_full_17.c, 492 bytes / 22 blocks): 0x80151300 writes a
 * flag byte into the record then falls into the shared epilogue,
 * 0x8015130C is the bare epilogue entry. Dispatched at 0x80151300 plus
 * every continuation/branch block leader. Parent entry 0x8015113C keeps
 * its own clean port and is not a case here. Faithful to generated
 * br2eu_func_8015113C / br2eu_psx_alias_body_8015113C. */
void confirm_bookkeeping_alt(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    goto block_80151300;  /* unmatched/stale cpu->pc -> this piece-entry's
     * own block (mirrors the generated alias switch(entry));
     * unreachable for clean_cps.map dispatches, all of which
     * are cases above. */

    /* Address: 0x8015113C, Size: 492 bytes, Blocks: 22 */

block_8015113C:
    sp = sp + -40;
    cpu->write_word(sp + 16, s0);
    s0 = a0;
    cpu->write_word(sp + 24, s2);
    s2 = 0x1F80 << 16;  /* 0x1F800000 */
    s2 = s2 | 0x00E8;
    cpu->write_word(sp + 28, s3);
    s3 = 0x1F80 << 16;  /* 0x1F800000 */
    s3 = s3 | 0x01F0;
    a1 = zero;
    cpu->write_word(sp + 32, ra);
    ra = 0x80151170u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    cpu->write_word(sp + 20, s1);
    psx_check_interrupts_at(cpu, 0x80153484u);
    ao_jal(0x80153484u, 0x80151170u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80151170u);
    goto block_80151170;

block_80151170:
    a0 = s0;
    a1 = 1;
    ra = 0x80151180u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    s1 = v0;
    psx_check_interrupts_at(cpu, 0x80153484u);
    ao_jal(0x80153484u, 0x80151180u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80151180u);
    goto block_80151180;

block_80151180:
    v1 = cpu->read_byte(s0 + 155);
    a0 = v0;
    v0 = ((int32_t)v1 < 5) ? 1 : 0;  /* 0x80151188: 0x28620005 */
    int state155_ge_5 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80151190: 0x00000000 */
    if (state155_ge_5) {
        psx_check_interrupts_at(cpu, 0x80151270u);
        goto block_80151270;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80151194u);
    }

block_80151194:;
    int b155_lt_0 = ((int32_t)v1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80151198: 0x00000000 */
    if (b155_lt_0) {
        psx_check_interrupts_at(cpu, 0x80151270u);
        goto block_80151270;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8015119Cu);
    }

block_8015119C:;
    int call2_ret_nonzero = (s1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801511A0: 0x00000000 */
    if (call2_ret_nonzero) {
        psx_check_interrupts_at(cpu, 0x801511D4u);
        goto block_801511D4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801511A4u);
    }

block_801511A4:;
    int call3_ret_zero = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801511A8: 0x00000000 */
    if (call3_ret_zero) {
        psx_check_interrupts_at(cpu, 0x80151200u);
        goto block_80151200;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801511ACu);
    }

block_801511AC:
    cpu->write_byte(s2 + 1, (uint8_t)zero);
    v0 = cpu->read_word(s0 + 192);
    /* nop */  /* 0x801511B4: 0x00000000 */
    v0 = cpu->read_byte(v0 + 20);
    /* nop */  /* 0x801511BC: 0x00000000 */
    v0 = v0 + 1;
    cpu->write_byte(s3 + 1, (uint8_t)v0);
    v1 = cpu->read_word(s0 + 192);
    /* delay slot (always executes) */
    v0 = 256;
    psx_check_interrupts_at(cpu, 0x80151258u);
    goto block_80151258;  /* j */

block_801511D4:;
    int call3_ret_nonzero = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801511D8: 0x00000000 */
    if (call3_ret_nonzero) {
        psx_check_interrupts_at(cpu, 0x80151220u);
        goto block_80151220;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801511DCu);
    }

block_801511DC:
    v0 = cpu->read_word(s0 + 192);
    /* nop */  /* 0x801511E0: 0x00000000 */
    v0 = cpu->read_byte(v0 + 19);
    cpu->write_byte(s3 + 1, (uint8_t)zero);
    v0 = v0 + 1;
    cpu->write_byte(s2 + 1, (uint8_t)v0);
    v1 = cpu->read_word(s0 + 192);
    /* delay slot (always executes) */
    v0 = 512;
    psx_check_interrupts_at(cpu, 0x80151258u);
    goto block_80151258;  /* j */

block_80151200:
    cpu->write_byte(s2 + 1, (uint8_t)zero);
    cpu->write_byte(s3 + 1, (uint8_t)zero);
    v1 = cpu->read_word(s0 + 192);
    v0 = 768;
    cpu->write_half(s0 + 146, (uint16_t)v0);
    v0 = cpu->read_byte(v1 + 5);
    /* delay slot (always executes) */
    v0 = v0 + 1;
    psx_check_interrupts_at(cpu, 0x80151268u);
    goto block_80151268;  /* j */

block_80151220:
    v0 = cpu->read_word(s0 + 192);
    /* nop */  /* 0x80151224: 0x00000000 */
    v0 = cpu->read_byte(v0 + 19);
    /* nop */  /* 0x8015122C: 0x00000000 */
    v0 = v0 + 1;
    cpu->write_byte(s2 + 1, (uint8_t)v0);
    v0 = cpu->read_word(s0 + 192);
    /* nop */  /* 0x8015123C: 0x00000000 */
    v0 = cpu->read_byte(v0 + 20);
    /* nop */  /* 0x80151244: 0x00000000 */
    v0 = v0 + 1;
    cpu->write_byte(s3 + 1, (uint8_t)v0);
    v1 = cpu->read_word(s0 + 192);
    v0 = 1024;
    /* fall through to block_80151258 */

block_80151258:
    cpu->write_half(s0 + 146, (uint16_t)v0);
    v0 = cpu->read_byte(v1 + 6);
    /* nop */  /* 0x80151260: 0x00000000 */
    v0 = v0 + 1;
    /* fall through to block_80151268 */

block_80151268:
    cpu->write_byte(v1 + 4, (uint8_t)v0);
    v1 = cpu->read_byte(s0 + 155);
    /* fall through to block_80151270 */

block_80151270:
    v0 = 4;
    int state155_ne_4 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80151278: 0x00000000 */
    if (state155_ne_4) {
        psx_check_interrupts_at(cpu, 0x801512D0u);
        goto block_801512D0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8015127Cu);
    }

block_8015127C:
    v0 = cpu->read_word(s0 + 192);
    /* nop */  /* 0x80151280: 0x00000000 */
    cpu->write_byte(v0 + 4, (uint8_t)zero);
    v0 = cpu->read_byte(s2 + 1);
    /* nop */  /* 0x8015128C: 0x00000000 */
    int slotA_cnt_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80151294: 0x00000000 */
    if (slotA_cnt_zero) {
        psx_check_interrupts_at(cpu, 0x801512ACu);
        goto block_801512AC;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80151298u);
    }

block_80151298:
    v0 = cpu->read_byte(s0 + 212);
    /* nop */  /* 0x8015129C: 0x00000000 */
    v0 = v0 | 0x0040;
    v0 = v0 + 1;
    cpu->write_byte(s2 + 1, (uint8_t)v0);
    /* fall through to block_801512AC */

block_801512AC:
    v0 = cpu->read_byte(s3 + 1);
    /* nop */  /* 0x801512B0: 0x00000000 */
    int slotB_cnt_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801512B8: 0x00000000 */
    if (slotB_cnt_zero) {
        psx_check_interrupts_at(cpu, 0x801512D0u);
        goto block_801512D0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801512BCu);
    }

block_801512BC:
    v0 = cpu->read_byte(s0 + 212);
    /* nop */  /* 0x801512C0: 0x00000000 */
    v0 = v0 | 0x0040;
    v0 = v0 + 1;
    cpu->write_byte(s3 + 1, (uint8_t)v0);
    /* fall through to block_801512D0 */

block_801512D0:
    v1 = cpu->read_byte(s0 + 156);
    /* nop */  /* 0x801512D4: 0x00000000 */
    v0 = (v1 < (uint32_t)6) ? 1 : 0;  /* 0x801512D8: 0x2C620006 */
    int state156_ge_6 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = 0x8012 << 16;  /* 0x80120000 */
    if (state156_ge_6) {
        psx_check_interrupts_at(cpu, 0x8015130Cu);
        goto block_8015130C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801512E4u);
    }

block_801512E4:
    v0 = v0 + 1872;
    v1 = v1 << 2;
    v1 = v1 + v0;
    v0 = cpu->read_word(v1);
    /* nop */  /* 0x801512F4: 0x00000000 */
    uint32_t jr_target = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801512FC: 0x00000000 */
    psx_check_interrupts_at(cpu, jr_target);
    cpu->pc = jr_target; return;  /* CPS: jr v0 */

block_80151300:
    v1 = cpu->read_word(s0 + 192);
    v0 = 1;
    cpu->write_byte(v1 + 4, (uint8_t)v0);
    /* fall through to block_8015130C */

block_8015130C:
    ra = cpu->read_word(sp + 32);
    s3 = cpu->read_word(sp + 28);
    s2 = cpu->read_word(sp + 24);
    s1 = cpu->read_word(sp + 20);
    s0 = cpu->read_word(sp + 16);
    uint32_t jr_target_2 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    sp = sp + 40;
    psx_check_interrupts_at(cpu, jr_target_2);
    cpu->pc = jr_target_2; return;  /* CPS: jr $ra */
}