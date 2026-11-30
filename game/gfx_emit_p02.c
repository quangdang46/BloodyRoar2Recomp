#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "cpu_state.h"

extern void *guest_at(uint32_t addr);
extern uint32_t guest_of(const void *p);
extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);
extern uint8_t  br2_ld8(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st8(uint32_t a, uint8_t v);
extern void     br2_st16(uint32_t a, uint16_t v);
extern int      psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);
extern uint32_t br2_call_generated(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);
extern void     gte_light_set(uint32_t a0, uint32_t a1, uint32_t a2);

#define DB16(a) (*(uint16_t *)guest_at(a))
#define DB32(a) (*(uint32_t *)guest_at(a))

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

/* guest 0x8018C1D4 — spr_desc_slot_alloc commit tail: keep v1 when it is
 * already < 32 else clamp to 0, publish the cursor at gp+0x55E0, mark the
 * slot with a1, and return slot+4. */
uint32_t spr_desc_slot_alloc_commit(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc = ((int32_t)v1 < 32);
  a0 = a2;                                   /* delay slot: a0 = a2 */
  if (!_bc) v1 = zero;
  v0 = a0 + 4;
  br2_st32(a3 + 21984, v1);
  br2_st32(a0, a1);                          /* jr $ra delay slot */
  return v0;
}

/* guest 0x8018CC4C — spr_pool_a_alloc commit tail: same shape with the
 * 24-slot cursor at gp+0x55E4 and the sentinel in a2. */
uint32_t spr_pool_a_alloc_commit(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc = ((int32_t)v1 < 24);
  a0 = a1;                                   /* delay slot: a0 = a1 */
  if (!_bc) v1 = zero;
  v0 = a0 + 4;
  br2_st32(a3 + 21988, v1);
  br2_st32(a0, a2);                          /* jr $ra delay slot */
  return v0;
}

/* guest 0x8018CE50 — sprite_node_alloc commit tail: same shape with the
 * 8-slot cursor at gp+0x55E8 and the sentinel in a2. */
uint32_t sprite_node_alloc_commit(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc = ((int32_t)v1 < 8);
  a0 = a1;                                   /* delay slot: a0 = a1 */
  if (!_bc) v1 = zero;
  v0 = a0 + 4;
  br2_st32(a3 + 21992, v1);
  br2_st32(a0, a2);                          /* jr $ra delay slot */
  return v0;
}

/* guest 0x8018CFD4 — file_rec_size_get negative-index tail: jr $ra with
 * v0 = 0 in the delay slot. */
uint32_t file_rec_size_get_zero(void)
{
  CPUState *cpu = clean_cpu_state();
  v0 = zero;
  return v0;
}

/* guest 0x8018D27C — LUT sign tail: jr $ra with v0 = -v0 in the delay slot. */
uint32_t lut_tail_neg(void)
{
  CPUState *cpu = clean_cpu_state();
  v0 = zero - v0;
  return v0;
}

/* guest 0x8018D290 — LUT positive tail: jr $ra; nop, v0 unchanged. */
void lut_tail_pos(void)
{
}

/* guest 0x8018D284 — trig_sin_lookup saturation tail: v1 = a0 & 0x400,
 * v0 = 0x7FFF, then tail-dispatch to the neg/pos return stubs. */
uint32_t lut_sat_sign(void)
{
  CPUState *cpu = clean_cpu_state();
  v1 = a0 & 0x0400;
  v0 = 0x7FFF;
  if (v1 != zero)
    return lut_tail_neg();
  lut_tail_pos();
  return v0;
}

/* guest 0x8018D2D8 — lut_sin_q12 positive tail: jr $ra; nop, v0 unchanged. */
void lut_q12_tail_pos(void)
{
}

/* guest 0x8018D2E0 — GTE light set with Q4 inputs: a0-a2 are shifted left
 * by 4, then the body falls through to gte_light_set (0x8018D2EC). */
void gte_light_set_q4(void)
{
  CPUState *cpu = clean_cpu_state();
  a0 = a0 << 4;
  a1 = a1 << 4;
  a2 = a2 << 4;
  gte_light_set(a0, a1, a2);
}
