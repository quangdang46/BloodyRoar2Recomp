#include <stdint.h>
#include "cpu_state.h"

#include "psx_cyc.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* Timing-faithful CPS ports of the 0x80191C08..0x80191D8C draw-env timing
 * chain. Per-instruction psx_cyc_step / psx_cyc_load_* / psx_icache_fetch /
 * psx_slice_block calls mirror generated/SLES_017.22_full_43.c
 * br2eu_func_80191C08 / _80191C88 / _80191D0C / _80191D80 exactly; every
 * psx_check_interrupts_at and cpu->pc yield is preserved. */

/* draw_env_timing_status_store @0x80191C08 — store the draw-env
 * status byte, pick a 5-way timing-class index a2 from the +4 halfword
 * (281/353/401/561 thresholds), read the class table byte, and tail
 * into draw_env_timing_interpolate (0x80191C88).
 *
 * Hand port of the CPS body. cpu->pc resume values: every block PC
 * below (ISR resume points) plus the jal-link resume 0x80191C10 that
 * the entry block plants in $ra before tail-calling 0x8019B1E4.
 * Every psx_* timing call preserved verbatim. */
uint32_t draw_env_timing_status_store(void)
{
  CPUState *cpu = clean_cpu_state();

  if (cpu->pc == 0x80191C10u) { cpu->pc = 0; goto status_store; }
  if (cpu->pc == 0x80191C24u) { cpu->pc = 0; goto base_plus16; }
  if (cpu->pc == 0x80191C28u) { cpu->pc = 0; goto span_ptr; }
  if (cpu->pc == 0x80191C38u) { cpu->pc = 0; goto span_plus240; }
  if (cpu->pc == 0x80191C3Cu) { cpu->pc = 0; goto class_pick; }
  if (cpu->pc == 0x80191C50u) { cpu->pc = 0; goto class_353; }
  if (cpu->pc == 0x80191C5Cu) { cpu->pc = 0; goto class_401; }
  if (cpu->pc == 0x80191C68u) { cpu->pc = 0; goto class_561; }
  if (cpu->pc == 0x80191C74u) { cpu->pc = 0; goto class_3; }
  if (cpu->pc == 0x80191C78u) { cpu->pc = 0; goto class_store; }
  cpu->pc = 0;

  /* 0x80191C08: jal 0x8019B1E4 with ra = 0x80191C10 (delay nop);
   * on return the dispatcher re-enters here with pc == C10. */
  if (psx_slice_block(cpu, 0x80191C08u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C08u);
  psx_cyc_step(cpu, 0x80000000u);
  cpu->gpr[31] = 0x80191C10u;
  /* delay slot (nop 0x80191C0C, always executes) */
  psx_cyc_step(cpu, 0x1u);
  psx_check_interrupts_at(cpu, 0x8019B1E4u);
  cpu->pc = 0x8019B1E4u;
  return cpu->gpr[2];

status_store:
  /* 0x80191C10: write status byte; a0 = s16[s1+10]; s0 = a0+19;
   * bne a0 -> 0x80191C28 else fall to C24. */
  if (psx_slice_block(cpu, 0x80191C10u, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C10u);
  psx_cyc_step(cpu, 0x20004u);
  psx_store_cycle_barrier();
  cpu->write_byte(cpu->gpr[17] + 18u, (uint8_t)cpu->gpr[2]);
  psx_cyc_step(cpu, 0x4u);   /* andi 0x80191C14 */
  cpu->gpr[2] &= 0x00FFu;
  cpu->gpr[4] = (int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 10u, 4u, 0x20000u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191C1C */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (addiu s0,a0,19 0x80191C20, always executes) */
    psx_icache_fetch(cpu, 0x80191C20u);
    psx_cyc_step(cpu, 0x10010u);
    cpu->gpr[16] = cpu->gpr[4] + 19u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C28u);
      goto span_ptr;
    }
    psx_check_interrupts_at(cpu, 0x80191C24u);
  }

base_plus16:
  if (psx_slice_block(cpu, 0x80191C24u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C24u);
  psx_cyc_step(cpu, 0x10010u);
  cpu->gpr[16] = cpu->gpr[4] + 16u;
  /* fall through */

span_ptr:
  if (psx_slice_block(cpu, 0x80191C28u, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C28u);
  cpu->gpr[2] = (int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 14u, 2u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191C2C */
  psx_icache_fetch(cpu, 0x80191C30u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191C30 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (addiu s2,s0,v0 0x80191C34, always executes) */
    psx_cyc_step(cpu, 0x50004u);
    cpu->gpr[18] = cpu->gpr[16] + cpu->gpr[2];
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C3Cu);
      goto class_pick;
    }
    psx_check_interrupts_at(cpu, 0x80191C38u);
  }

span_plus240:
  if (psx_slice_block(cpu, 0x80191C38u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C38u);
  psx_cyc_step(cpu, 0x50000u);
  cpu->gpr[18] = cpu->gpr[16] + 240u;
  /* fall through */

class_pick:
  if (psx_slice_block(cpu, 0x80191C3Cu, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C3Cu);
  cpu->gpr[3] = (int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 4u, 3u, 0x20000u);
  psx_icache_fetch(cpu, 0x80191C40u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191C40 */
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191C44 */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 281;
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191C48 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (move a2,zero 0x80191C4C, always executes) */
    psx_cyc_step(cpu, 0x41u);
    cpu->gpr[6] = cpu->gpr[0];
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C78u);
      goto class_store;
    }
    psx_check_interrupts_at(cpu, 0x80191C50u);
  }

class_353:
  if (psx_slice_block(cpu, 0x80191C50u, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C50u);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191C50 */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 353;
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191C54 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (li a2,1 0x80191C58, always executes) */
    psx_cyc_step(cpu, 0x41u);
    cpu->gpr[6] = 1;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C78u);
      goto class_store;
    }
    psx_check_interrupts_at(cpu, 0x80191C5Cu);
  }

class_401:
  if (psx_slice_block(cpu, 0x80191C5Cu, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C5Cu);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191C5C */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 401;
  psx_icache_fetch(cpu, 0x80191C60u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191C60 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (li a2,2 0x80191C64, always executes) */
    psx_cyc_step(cpu, 0x41u);
    cpu->gpr[6] = 2;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C78u);
      goto class_store;
    }
    psx_check_interrupts_at(cpu, 0x80191C68u);
  }

class_561:
  if (psx_slice_block(cpu, 0x80191C68u, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C68u);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191C68 */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 561;
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191C6C */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (li a2,4 0x80191C70, always executes) */
    psx_icache_fetch(cpu, 0x80191C70u);
    psx_cyc_step(cpu, 0x41u);
    cpu->gpr[6] = 4;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C78u);
      goto class_store;
    }
    psx_check_interrupts_at(cpu, 0x80191C74u);
  }

class_3:
  if (psx_slice_block(cpu, 0x80191C74u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C74u);
  psx_cyc_step(cpu, 0x41u);
  cpu->gpr[6] = 3;
  /* fall through */

class_store:
  if (psx_slice_block(cpu, 0x80191C78u, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C78u);
  cpu->gpr[3] = (int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 8u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x4u);   /* lui 0x80191C7C */
  cpu->gpr[2] = 0x801C0000u;
  psx_icache_fetch(cpu, 0x80191C80u);
  psx_cyc_step(cpu, 0x44u);  /* addiu 0x80191C80 */
  cpu->gpr[2] += cpu->gpr[6];
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[2] - 31716u, 2u, 0x4u);
  cpu->pc = 0x80191C88u;
  return cpu->gpr[2];
}

/* draw_env_timing_interpolate @0x80191C88 — interpolate the draw-env
 * timing value: 5x5 table lookup via mult, fixed-point lerp, then clamp
 * gates that tail into draw_env_timing_axis_limit (0x80191D80) or
 * draw_env_timing_span_clamp (0x80191D0C).
 *
 * Hand port of the CPS body. cpu->pc resume values: the branch block
 * PCs 0x80191CD4 / 0x80191CE0 / 0x80191CF4 / 0x80191CFC / 0x80191D08
 * (ISR resume points). Every psx_* timing call preserved verbatim. */
uint32_t draw_env_timing_interpolate(void)
{
  CPUState *cpu = clean_cpu_state();

  if (cpu->pc == 0x80191CD4u) { cpu->pc = 0; goto lerp_mult; }
  if (cpu->pc == 0x80191CE0u) { cpu->pc = 0; goto accum; }
  if (cpu->pc == 0x80191CF4u) { cpu->pc = 0; goto clamp_low; }
  if (cpu->pc == 0x80191CFCu) { cpu->pc = 0; goto clamp_high; }
  if (cpu->pc == 0x80191D08u) { cpu->pc = 0; goto tail_span; }
  cpu->pc = 0;

  if (psx_slice_block(cpu, 0x80191C88u, 19u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C88u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191C88 */
  psx_cyc_step(cpu, 0xCu);   /* mult 0x80191C8C */
  /* MULT v1,v0: write the full signed product to LO/HI. */
  {
    int64_t product =
        (int64_t)(int32_t)cpu->gpr[3] * (int64_t)(int32_t)cpu->gpr[2];
    cpu->lo = (uint32_t)product;
    cpu->hi = (uint32_t)((uint64_t)product >> 32);
  }
#ifdef PSX_ENABLE_BLOCK_CYCLES
  psx_muldiv_set(cpu, psx_mult_latency_s(cpu->gpr[3]));
#endif
  psx_icache_fetch(cpu, 0x80191C90u);
  cpu->gpr[3] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 18u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191C94 */
  psx_cyc_step(cpu, 0xCu);   /* sll 0x80191C98 */
  cpu->gpr[2] = cpu->gpr[3] << 2;
  psx_cyc_step(cpu, 0xCu);   /* addu 0x80191C9C */
  cpu->gpr[2] += cpu->gpr[3];
  psx_icache_fetch(cpu, 0x80191CA0u);
  psx_cyc_step(cpu, 0x44u);  /* addu 0x80191CA0 */
  cpu->gpr[2] += cpu->gpr[6];
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191CA4 */
  cpu->gpr[2] <<= 2;
  psx_cyc_step(cpu, 0x8u);   /* lui 0x80191CA8 */
  cpu->gpr[3] = 0x801C0000u;
  psx_cyc_step(cpu, 0xCu);   /* addu 0x80191CAC */
  cpu->gpr[3] += cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191CB0u);
  cpu->gpr[3] = psx_cyc_load_half(cpu, cpu->gpr[3] - 31756u, 3u, 0x8u);
  psx_cyc_step(cpu, 0x2u);   /* lui 0x80191CB4 */
  cpu->gpr[1] = 0x801C0000u;
  psx_cyc_step(cpu, 0x6u);   /* addu 0x80191CB8 */
  cpu->gpr[1] += cpu->gpr[2];
  cpu->gpr[2] = psx_cyc_load_half(cpu, cpu->gpr[1] - 31754u, 2u, 0x2u);
  psx_icache_fetch(cpu, 0x80191CC0u);
  cpu->gpr[5] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 12u, 5u, 0x20000u);
  psx_cyc_step(cpu, 0xCu);   /* subu 0x80191CC4 */
  cpu->gpr[2] -= cpu->gpr[3];
  psx_cyc_step(cpu, 0x80u);  /* mflo 0x80191CC8 */
  cpu->gpr[7] = cpu->lo;
#ifdef PSX_ENABLE_BLOCK_CYCLES
  psx_muldiv_stall(cpu);
#endif
  psx_cyc_step(cpu, 0x21u);  /* branch 0x80191CCC */
  {
    int branch_taken = cpu->gpr[5] == cpu->gpr[0];
    /* delay slot (addu a0,v1,a3 0x80191CD0, always executes) */
    psx_icache_fetch(cpu, 0x80191CD0u);
    psx_cyc_step(cpu, 0x98u);
    cpu->gpr[4] = cpu->gpr[3] + cpu->gpr[7];
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191CE0u);
      goto accum;
    }
    psx_check_interrupts_at(cpu, 0x80191CD4u);
  }

lerp_mult:
  if (psx_slice_block(cpu, 0x80191CD4u, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191CD4u);
  psx_cyc_step(cpu, 0x24u);  /* mult 0x80191CD4 */
  {
    int64_t product =
        (int64_t)(int32_t)cpu->gpr[2] * (int64_t)(int32_t)cpu->gpr[5];
    cpu->lo = (uint32_t)product;
    cpu->hi = (uint32_t)((uint64_t)product >> 32);
  }
#ifdef PSX_ENABLE_BLOCK_CYCLES
  psx_muldiv_set(cpu, psx_mult_latency_s(cpu->gpr[2]));
#endif
  psx_cyc_step(cpu, 0x80u);  /* mflo 0x80191CD8 */
  cpu->gpr[7] = cpu->lo;
#ifdef PSX_ENABLE_BLOCK_CYCLES
  psx_muldiv_stall(cpu);
#endif
  psx_cyc_step(cpu, 0x84u);  /* sra 0x80191CDC */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[7] >> 8);
  /* fall through */

accum:
  if (psx_slice_block(cpu, 0x80191CE0u, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191CE0u);
  psx_cyc_step(cpu, 0x1Cu);  /* addu 0x80191CE0 */
  cpu->gpr[3] = cpu->gpr[4] + cpu->gpr[2];
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 18u, 2u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191CE8 */
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191CEC */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (slti 0x80191CF0, always executes) */
    psx_icache_fetch(cpu, 0x80191CF0u);
    psx_cyc_step(cpu, 0x14u);
    cpu->gpr[2] = (int32_t)cpu->gpr[4] < 540;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D80u);
      cpu->pc = 0x80191D80u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191CF4u);
  }

clamp_low:
  if (psx_slice_block(cpu, 0x80191CF4u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191CF4u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191CF4 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (li a1,540 0x80191CF8, always executes) */
    psx_cyc_step(cpu, 0x21u);
    cpu->gpr[5] = 540;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D0Cu);
      cpu->pc = 0x80191D0Cu;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191CFCu);
  }

clamp_high:
  if (psx_slice_block(cpu, 0x80191CFCu, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191CFCu);
  psx_cyc_step(cpu, 0x14u);  /* slti 0x80191CFC */
  cpu->gpr[2] = (int32_t)cpu->gpr[4] < 3221;
  psx_icache_fetch(cpu, 0x80191D00u);
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191D00 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (li a1,3220 0x80191D04, always executes) */
    psx_cyc_step(cpu, 0x21u);
    cpu->gpr[5] = 3220;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D0Cu);
      cpu->pc = 0x80191D0Cu;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191D08u);
  }

tail_span:
  if (psx_slice_block(cpu, 0x80191D08u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D08u);
  psx_cyc_step(cpu, 0x31u);
  cpu->gpr[5] = cpu->gpr[4];
  cpu->pc = 0x80191D0Cu;
  return cpu->gpr[2];
}

/* draw_env_timing_span_clamp @0x80191D0C — clamp the draw-env timing
 * span: table-indexed span lookup, bound by 3260, low/high clamps at
 * 19/304 with the s0 loop-carried cursor, tail to 0x80191E18 or
 * 0x80191E0C.
 *
 * Hand port of the CPS body. cpu->pc resume values: every block PC
 * below (ISR resume points from psx_check_interrupts_at) plus the two
 * function-exit tails 0x80191E18 / 0x80191E0C. Every psx_* timing
 * call preserved verbatim. */
uint32_t draw_env_timing_span_clamp(void)
{
  CPUState *cpu = clean_cpu_state();

  if (cpu->pc == 0x80191D30u) { cpu->pc = 0; goto b_d30; }
  if (cpu->pc == 0x80191D3Cu) { cpu->pc = 0; goto b_d3c; }
  if (cpu->pc == 0x80191D40u) { cpu->pc = 0; goto b_d40; }
  if (cpu->pc == 0x80191D44u) { cpu->pc = 0; goto b_d44; }
  if (cpu->pc == 0x80191D4Cu) { cpu->pc = 0; goto b_d4c; }
  if (cpu->pc == 0x80191D58u) { cpu->pc = 0; goto b_d58; }
  if (cpu->pc == 0x80191D60u) { cpu->pc = 0; goto b_d60; }
  if (cpu->pc == 0x80191D64u) { cpu->pc = 0; goto b_d64; }
  if (cpu->pc == 0x80191D78u) { cpu->pc = 0; goto b_d78; }
  cpu->pc = 0;

  /* 0x80191D0C: table byte = [0x801C0000 + s6 - 31716]; a0 = a1;
   * v1 = a0 << 2; a1 = a0 + v1; v0 = (v1 < a1); delay slot v0 =
   * (s0 < 19) overwrites; bne v0 -> 0x80191D44 else fall to D30. */
  if (psx_slice_block(cpu, 0x80191D0Cu, 9u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D0Cu);
  psx_cyc_step(cpu, 0x4u);   /* lui 0x80191D0C */
  cpu->gpr[2] = 0x801C0000u;
  psx_icache_fetch(cpu, 0x80191D10u);
  psx_cyc_step(cpu, 0x44u);  /* addu 0x80191D10 */
  cpu->gpr[2] += cpu->gpr[6];
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[2] - 31716u, 2u, 0x4u);
  psx_cyc_step(cpu, 0x31u);  /* move a0,a1 0x80191D18 */
  cpu->gpr[4] = cpu->gpr[5];
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191D1C */
  cpu->gpr[2] <<= 2;
  psx_icache_fetch(cpu, 0x80191D20u);
  psx_cyc_step(cpu, 0x34u);  /* addu 0x80191D20 */
  cpu->gpr[5] = cpu->gpr[4] + cpu->gpr[2];
  psx_cyc_step(cpu, 0x2Cu);  /* slt 0x80191D24 */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < (int32_t)cpu->gpr[5];
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191D28 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (slti 0x80191D2C, always executes) */
    psx_cyc_step(cpu, 0x10004u);
    cpu->gpr[2] = (int32_t)cpu->gpr[16] < 19;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D44u);
      goto b_d44;
    }
    psx_check_interrupts_at(cpu, 0x80191D30u);
  }

b_d30:
  if (psx_slice_block(cpu, 0x80191D30u, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D30u);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191D30 */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 3261;
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191D34 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (li a1,3260 0x80191D38, always executes) */
    psx_cyc_step(cpu, 0x21u);
    cpu->gpr[5] = 3260;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D40u);
      goto b_d40;
    }
    psx_check_interrupts_at(cpu, 0x80191D3Cu);
  }

b_d3c:
  if (psx_slice_block(cpu, 0x80191D3Cu, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D3Cu);
  psx_cyc_step(cpu, 0x29u);
  cpu->gpr[5] = cpu->gpr[3];
  /* fall through */

b_d40:
  if (psx_slice_block(cpu, 0x80191D40u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D40u);
  psx_cyc_step(cpu, 0x10004u);
  cpu->gpr[2] = (int32_t)cpu->gpr[16] < 19;
  /* fall through */

b_d44:
  if (psx_slice_block(cpu, 0x80191D44u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D44u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191D44 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (move v1,a1 0x80191D48, always executes) */
    psx_cyc_step(cpu, 0x29u);
    cpu->gpr[3] = cpu->gpr[5];
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D60u);
      goto b_d60;
    }
    psx_check_interrupts_at(cpu, 0x80191D4Cu);
  }

b_d4c:
  if (psx_slice_block(cpu, 0x80191D4Cu, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D4Cu);
  psx_cyc_step(cpu, 0x10004u); /* slti 0x80191D4C */
  cpu->gpr[2] = (int32_t)cpu->gpr[16] < 304;
  psx_icache_fetch(cpu, 0x80191D50u);
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191D50 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (li a1,303 0x80191D54, always executes) */
    psx_cyc_step(cpu, 0x21u);
    cpu->gpr[5] = 303;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D64u);
      goto b_d64;
    }
    psx_check_interrupts_at(cpu, 0x80191D58u);
  }

b_d58:
  if (psx_slice_block(cpu, 0x80191D58u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D58u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191D58 */
  /* delay slot (move a1,s0 0x80191D5C, always executes) */
  psx_cyc_step(cpu, 0x10021u);
  cpu->gpr[5] = cpu->gpr[16];
  psx_check_interrupts_at(cpu, 0x80191D64u);
  goto b_d64;

b_d60:
  if (psx_slice_block(cpu, 0x80191D60u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D60u);
  psx_cyc_step(cpu, 0x21u);
  cpu->gpr[5] = 19;
  /* fall through */

b_d64:
  if (psx_slice_block(cpu, 0x80191D64u, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D64u);
  psx_cyc_step(cpu, 0x10021u); /* move s0,a1 0x80191D64 */
  cpu->gpr[16] = cpu->gpr[5];
  psx_cyc_step(cpu, 0x10020u); /* addiu a1,s0,2 0x80191D68 */
  cpu->gpr[5] = cpu->gpr[16] + 2u;
  psx_cyc_step(cpu, 0x40024u); /* slt 0x80191D6C */
  cpu->gpr[2] = (int32_t)cpu->gpr[18] < (int32_t)cpu->gpr[5];
  psx_icache_fetch(cpu, 0x80191D70u);
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191D70 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (slti 0x80191D74, always executes) */
    psx_cyc_step(cpu, 0x40004u);
    cpu->gpr[2] = (int32_t)cpu->gpr[18] < 306;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191E18u);
      cpu->pc = 0x80191E18u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191D78u);
  }

b_d78:
  if (psx_slice_block(cpu, 0x80191D78u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D78u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191D78 */
  /* delay slot (li a1,305 0x80191D7C, always executes) */
  psx_cyc_step(cpu, 0x21u);
  cpu->gpr[5] = 305;
  psx_check_interrupts_at(cpu, 0x80191E0Cu);
  cpu->pc = 0x80191E0Cu;
  return cpu->gpr[2];
}

/* draw_env_timing_axis_limit @0x80191D80 — if a0 < 500 tail to
 * 0x80191D9C (with a1=500 in the delay slot); else v0 = (a0 < 3251)
 * and tail to 0x80191D90.
 *
 * Hand port: the only cpu->pc resume value is the branch block PC
 * 0x80191D8C (ISR resume via psx_check_interrupts_at). Every psx_*
 * timing call preserved verbatim. */
uint32_t draw_env_timing_axis_limit(void)
{
  CPUState *cpu = clean_cpu_state();

  if (cpu->pc == 0x80191D8Cu) { cpu->pc = 0; goto upper_bound; }
  cpu->pc = 0;

  /* entry 0x80191D80: v0 = (a0 < 500); bne v0,zero -> 0x80191D9C;
   * delay slot a1 = 500. */
  if (psx_slice_block(cpu, 0x80191D80u, 3u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D80u);
  psx_cyc_step(cpu, 0x14u);  /* slti 0x80191D80 */
  cpu->gpr[2] = (int32_t)cpu->gpr[4] < 500;
  psx_cyc_step(cpu, 0x5u);   /* bne 0x80191D84 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (li a1,500 0x80191D88, always executes) */
    psx_cyc_step(cpu, 0x21u);
    cpu->gpr[5] = 500;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191D9Cu);
      cpu->pc = 0x80191D9Cu;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191D8Cu);
  }

upper_bound:
  /* 0x80191D8C: v0 = (a0 < 3251); j 0x80191D90. */
  if (psx_slice_block(cpu, 0x80191D8Cu, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191D8Cu);
  psx_cyc_step(cpu, 0x14u);  /* slti 0x80191D8C */
  cpu->gpr[2] = (int32_t)cpu->gpr[4] < 3251;
  cpu->pc = 0x80191D90u;
  return cpu->gpr[2];
}
