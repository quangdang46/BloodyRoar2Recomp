/* w4_e02.c — clean CPS ports (worktree orch/w4/e02).
 *
 * Three leftover guest entries not yet routed through clean_table:
 * (the 0x80188200/0x80188308/0x80188434 prim-emit CPS twins were retired
 *  — their generated bodies dropped psx_swl stores; clean ports
 *  prim_quad_emit_54/5c + prim_emit_48 in gfx_emit_p00.c are
 *  authoritative.)
 *
 *   0x80194470  gte_screen_init_defer_mfhi — 2-insn alt entry: mfhi $t6;
 *                                      nop; falls through into
 *                                      gte_screen_init_defer (0x80194478).
 *   0x80194614  fixed_point_ret_neg1  — shared error tail: li $v0,-1;
 *                                      jr $ra (reached from
 *                                      fixed_rsqrt_q12_ex LZCR guards).
 *   0x80194940  fixed_recip_neg_exp   — negative-exponent tail of
 *                                      fixed_recip_lut: $t1=-$t1;
 *                                      $v0=$t5>>($t1&31); jr $ra.
 *
 * Bodies are timing-faithful clean CPS transliterations (gen_cps_clean.py
 * --timing form, same as game/cd_irq_probe.c): identical guest
 * ops/order/yield points AND the per-instruction psx_cyc_step /
 * psx_icache_fetch / psx_slice_block / psx_cyc_load_* instrumentation of
 * the generated br2eu_func_* twins, so device deadlines service inside a
 * piece exactly as generated. cosim/debug/PGXP instrumentation stays
 * dropped; memory ops use the MMIO-aware cpu->read_x/cpu->write_x
 * accessors. Dispatch addrs are registered in game/clean_cps.map;
 * renames.map carries the addr->name authority.
 *
 * NOT in this file: 0x80196370 (cd_response_process) and 0x80199440
 * (cd_mc_state_machine) are CD-ROM functions already delegated to
 * generated per AGENTS.md §4 via call_guest4 wrappers in game/cd.c —
 * their CPS continuation PCs must stay on the generated resume path,
 * so they get no clean_cps.map entries here.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern void     psx_muldiv_stall(CPUState *cpu);
extern void     psx_gte_stall(CPUState *cpu);
extern void     psx_gte_read(CPUState *cpu, uint32_t rt);
extern void     gte_execute(CPUState *cpu, uint32_t cmd);
extern uint32_t gte_read_data(CPUState *cpu, uint8_t reg);
extern void     gte_write_data(CPUState *cpu, uint8_t reg, uint32_t val);
extern void     gte_precision_store_word(uint32_t addr, uint8_t reg);

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability),
 * same convention as game/cps_clean.c. */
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

/* ======== 0x80194470 ======== */
/* gte_screen_init_defer_mfhi — timing-faithful clean CPS transliteration of
 * br2eu_func_80194470 (generated/SLES_017.22_full_44.c, guest 0x80194470):
 * mfhi $t6; nop; fallthrough to gte_screen_init_defer (0x80194478).
 * Per-insn psx_cyc_step / psx_icache_fetch / psx_slice_block kept verbatim
 * (gen_cps_clean.py --timing form). */
void gte_screen_init_defer_mfhi(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80194470, Size: 8 bytes, Blocks: 1 */

block_80194470:
    if (psx_slice_block(cpu, 0x80194470u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80194470u);
    psx_cyc_step(cpu, 0x4000u);
    t6 = cpu->hi;
    psx_muldiv_stall(cpu);  /* 0x80194470: 0x00097350 */
    psx_cyc_step(cpu, 0x11u);
    /* nop: write to $zero */  /* 0x80194474: 0x00440000 */
    cpu->pc = 0x80194478u; return;  /* fallthrough to split piece -> gte_screen_init_defer (0x80194478) */
}

/* ======== 0x80194614 ======== */
/* fixed_point_ret_neg1 — timing-faithful clean CPS transliteration of
 * br2eu_func_80194614 (generated/SLES_017.22_full_44.c, guest 0x80194614):
 * li $v0,-1; jr $ra. Per-insn instrumentation kept verbatim
 * (gen_cps_clean.py --timing form). */
void fixed_point_ret_neg1(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80194614, Size: 8 bytes, Blocks: 1 */

block_80194614:
    if (psx_slice_block(cpu, 0x80194614u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80194614u);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_80194614 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x80194618: 0x2402FFFF */
    psx_check_interrupts_at(cpu, jt_80194614);
    cpu->pc = jt_80194614; return;  /* CPS: jr $ra */
}

/* ======== 0x80194940 ======== */
/* fixed_recip_neg_exp — timing-faithful clean CPS transliteration of
 * br2eu_func_80194940 (generated/SLES_017.22_full_44.c, guest 0x80194940):
 * $t1=-$t1; $v0=$t5>>($t1&31); jr $ra. Per-insn instrumentation kept
 * verbatim (gen_cps_clean.py --timing form). */
void fixed_recip_neg_exp(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80194940, Size: 12 bytes, Blocks: 1 */

block_80194940:
    if (psx_slice_block(cpu, 0x80194940u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80194940u);
    psx_cyc_step(cpu, 0x201u);
    t1 = zero - t1;  /* 0x80194940: 0x00094822 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_80194944 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x2204u);
    v0 = (uint32_t)t5 >> (t1 & 0x1F);  /* 0x80194948: 0x012D1006 */
    psx_check_interrupts_at(cpu, jt_80194944);
    cpu->pc = jt_80194944; return;  /* CPS: jr $ra */
}
