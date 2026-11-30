#include <stdint.h>
#include "cpu_state.h"

#include "psx_cyc.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* Timing-faithful CPS ports of the 0x80191AA4..0x80191C04 GPU callback
 * chain. Per-instruction psx_cyc_step / psx_icache_fetch / psx_slice_block
 * calls mirror generated/SLES_017.22_full_43.c br2eu_func_80191AA4 /
 * _80191B80 / _80191B90 / _80191C04 exactly; every psx_check_interrupts_at
 * and cpu->pc yield is preserved. */

/* gpu_callback_state_flags @0x80191AA4 — GPU callback preamble: jal
 * 0x8019B1E4 (resume via ra=0x80191AAC), store status byte, then a
 * chain of byte/halfword tests that set flag bits in s0 (0x8/0x10/
 * 0x20/0x80 byte tests; 0x1/0x2/0x3/0x40/0x24 threshold classes on
 * s1+4 and s1+6 halfwords), tail-jumping to gpu_callback_dispatch
 * (0x80191B80).
 *
 * Hand port of the CPS body. cpu->pc resume values: every block PC
 * below (ISR resume points) plus the jal-link resume 0x80191AAC.
 * Every psx_* timing call preserved verbatim. */
uint32_t gpu_callback_state_flags(uint32_t a0, uint32_t a1,
                                  uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;

  if (cpu->pc == 0x80191AACu) { cpu->pc = 0; goto store_status; }
  if (cpu->pc == 0x80191AC0u) { cpu->pc = 0; goto flag_8; }
  if (cpu->pc == 0x80191AC4u) { cpu->pc = 0; goto test_b17; }
  if (cpu->pc == 0x80191AD4u) { cpu->pc = 0; goto flag_10; }
  if (cpu->pc == 0x80191AD8u) { cpu->pc = 0; goto test_b16; }
  if (cpu->pc == 0x80191AE8u) { cpu->pc = 0; goto flag_20; }
  if (cpu->pc == 0x80191AECu) { cpu->pc = 0; goto test_global; }
  if (cpu->pc == 0x80191B00u) { cpu->pc = 0; goto flag_80; }
  if (cpu->pc == 0x80191B04u) { cpu->pc = 0; goto thresh_281; }
  if (cpu->pc == 0x80191B18u) { cpu->pc = 0; goto thresh_401; }
  if (cpu->pc == 0x80191B20u) { cpu->pc = 0; goto set_bit0; }
  if (cpu->pc == 0x80191B28u) { cpu->pc = 0; goto thresh_561; }
  if (cpu->pc == 0x80191B30u) { cpu->pc = 0; goto set_bit6; }
  if (cpu->pc == 0x80191B38u) { cpu->pc = 0; goto test_zero; }
  if (cpu->pc == 0x80191B40u) { cpu->pc = 0; goto set_bit1; }
  if (cpu->pc == 0x80191B48u) { cpu->pc = 0; goto set_bits01; }
  if (cpu->pc == 0x80191B4Cu) { cpu->pc = 0; goto field_test; }
  if (cpu->pc == 0x80191B5Cu) { cpu->pc = 0; goto thresh_257; }
  if (cpu->pc == 0x80191B60u) { cpu->pc = 0; goto flag_24_test; }
  if (cpu->pc == 0x80191B68u) { cpu->pc = 0; goto flag_24; }
  if (cpu->pc == 0x80191B6Cu) { cpu->pc = 0; goto tail_load; }
  cpu->pc = 0;

  /* entry 0x80191AA4: jal 0x8019B1E4 with ra = 0x80191AAC (delay
   * nop); on return the dispatcher re-enters here with pc == AAC. */
  if (psx_slice_block(cpu, 0x80191AA4u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AA4u);
  psx_cyc_step(cpu, 0x80000000u);
  cpu->gpr[31] = 0x80191AACu;
  /* delay slot (nop 0x80191AA8, always executes) */
  psx_cyc_step(cpu, 0x1u);
  psx_check_interrupts_at(cpu, 0x8019B1E4u);
  cpu->pc = 0x8019B1E4u;
  return cpu->gpr[2];

store_status:
  if (psx_slice_block(cpu, 0x80191AACu, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AACu);
  psx_cyc_step(cpu, 0x20004u);
  psx_store_cycle_barrier();
  cpu->write_byte(cpu->gpr[17] + 18u, (uint8_t)cpu->gpr[2]);
  psx_icache_fetch(cpu, 0x80191AB0u);
  psx_cyc_step(cpu, 0x4u);
  cpu->gpr[2] &= 0x00FFu;
  psx_cyc_step(cpu, 0x9u);
  cpu->gpr[3] = 1u;
  psx_cyc_step(cpu, 0xCu);
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[3];
    /* delay slot (nop 0x80191ABC, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191AC4u);
      goto test_b17;
    }
    psx_check_interrupts_at(cpu, 0x80191AC0u);
  }

flag_8:
  if (psx_slice_block(cpu, 0x80191AC0u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AC0u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0008u;
  /* Fall through to the shared byte test. */

test_b17:
  if (psx_slice_block(cpu, 0x80191AC4u, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AC4u);
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 17u, 2u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191AC8 */
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191ACC */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (nop 0x80191AD0, always executes) */
    psx_icache_fetch(cpu, 0x80191AD0u);
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191AD8u);
      goto test_b16;
    }
    psx_check_interrupts_at(cpu, 0x80191AD4u);
  }

flag_10:
  if (psx_slice_block(cpu, 0x80191AD4u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AD4u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0010u;
  /* Fall through to the next byte test. */

test_b16:
  if (psx_slice_block(cpu, 0x80191AD8u, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AD8u);
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 16u, 2u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191ADC */
  psx_icache_fetch(cpu, 0x80191AE0u);
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191AE0 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (nop 0x80191AE4, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191AECu);
      goto test_global;
    }
    psx_check_interrupts_at(cpu, 0x80191AE8u);
  }

flag_20:
  if (psx_slice_block(cpu, 0x80191AE8u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AE8u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0020u;
  /* Fall through to the next byte test. */

test_global:
  if (psx_slice_block(cpu, 0x80191AECu, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AECu);
  psx_cyc_step(cpu, 0x4u);
  cpu->gpr[2] = 0x801C0000u;
  psx_icache_fetch(cpu, 0x80191AF0u);
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[2] - 31965u, 2u, 0x4u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191AF4 */
  psx_cyc_step(cpu, 0x5u);   /* beq 0x80191AF8 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (nop 0x80191AFC, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B04u);
      goto thresh_281;
    }
    psx_check_interrupts_at(cpu, 0x80191B00u);
  }

flag_80:
  if (psx_slice_block(cpu, 0x80191B00u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B00u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0080u;
  /* Fall through to the signed halfword tests. */

thresh_281:
  if (psx_slice_block(cpu, 0x80191B04u, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B04u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 4u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191B08 */
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191B0C */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 281 ? 1u : 0u;
  psx_icache_fetch(cpu, 0x80191B10u);
  psx_cyc_step(cpu, 0x5u);   /* bnez 0x80191B10 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* The branch delay slot always evaluates the next threshold. */
    psx_cyc_step(cpu, 0xCu); /* slti 0x80191B14 */
    cpu->gpr[2] = (int32_t)cpu->gpr[3] < 353 ? 1u : 0u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B4Cu);
      goto field_test;
    }
    psx_check_interrupts_at(cpu, 0x80191B18u);
  }

thresh_401:
  if (psx_slice_block(cpu, 0x80191B18u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B18u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B18 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* The branch delay slot always evaluates the third threshold. */
    psx_cyc_step(cpu, 0xCu); /* slti 0x80191B1C */
    cpu->gpr[2] = (int32_t)cpu->gpr[3] < 401 ? 1u : 0u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B28u);
      goto thresh_561;
    }
    psx_check_interrupts_at(cpu, 0x80191B20u);
  }

set_bit0:
  if (psx_slice_block(cpu, 0x80191B20u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B20u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B20 */
  /* The unconditional jump's delay slot sets flag bit 0. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B24 */
  cpu->gpr[16] |= 0x0001u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  goto field_test;

thresh_561:
  if (psx_slice_block(cpu, 0x80191B28u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B28u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B28 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* The branch delay slot always evaluates the fourth threshold. */
    psx_cyc_step(cpu, 0xCu); /* slti 0x80191B2C */
    cpu->gpr[2] = (int32_t)cpu->gpr[3] < 561 ? 1u : 0u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B38u);
      goto test_zero;
    }
    psx_check_interrupts_at(cpu, 0x80191B30u);
  }

set_bit6:
  if (psx_slice_block(cpu, 0x80191B30u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B30u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B30 */
  /* The unconditional jump's delay slot sets flag bit 6. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B34 */
  cpu->gpr[16] |= 0x0040u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  goto field_test;

test_zero:
  if (psx_slice_block(cpu, 0x80191B38u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B38u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B38 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (nop 0x80191B3C, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B48u);
      goto set_bits01;
    }
    psx_check_interrupts_at(cpu, 0x80191B40u);
  }

set_bit1:
  if (psx_slice_block(cpu, 0x80191B40u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B40u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B40 */
  /* The unconditional jump's delay slot sets flag bit 1. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B44 */
  cpu->gpr[16] |= 0x0002u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  goto field_test;

set_bits01:
  if (psx_slice_block(cpu, 0x80191B48u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B48u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0003u;
  /* Fall through to the remaining field tests. */

field_test:
  if (psx_slice_block(cpu, 0x80191B4Cu, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B4Cu);
  cpu->gpr[2] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 18u, 2u, 0x20000u);
  psx_icache_fetch(cpu, 0x80191B50u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 6u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B54 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* The branch delay slot always tests the first halfword threshold. */
    psx_cyc_step(cpu, 0xCu); /* slti 0x80191B58 */
    cpu->gpr[2] = (int32_t)cpu->gpr[3] < 289 ? 1u : 0u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B60u);
      goto flag_24_test;
    }
    psx_check_interrupts_at(cpu, 0x80191B5Cu);
  }

thresh_257:
  if (psx_slice_block(cpu, 0x80191B5Cu, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B5Cu);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191B5C */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 257 ? 1u : 0u;
  /* Fall through to the branch on the selected threshold. */

flag_24_test:
  if (psx_slice_block(cpu, 0x80191B60u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B60u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B60 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (nop 0x80191B64, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B6Cu);
      goto tail_load;
    }
    psx_check_interrupts_at(cpu, 0x80191B68u);
  }

flag_24:
  if (psx_slice_block(cpu, 0x80191B68u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B68u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0024u;
  /* Fall through to the guest-global pointer loads. */

tail_load:
  if (psx_slice_block(cpu, 0x80191B6Cu, 5u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B6Cu);
  psx_cyc_step(cpu, 0x4u);
  cpu->gpr[2] = 0x801C0000u;
  psx_icache_fetch(cpu, 0x80191B70u);
  cpu->gpr[2] = psx_cyc_load_word(cpu, cpu->gpr[2] - 31976u, 2u, 0x4u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191B74 */
  cpu->gpr[2] = psx_cyc_load_word(cpu, cpu->gpr[2] + 16u, 2u, 0x4u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191B7C */
  cpu->pc = 0x80191B80u;
  return cpu->gpr[2];
}

/* gpu_callback_dispatch @0x80191B80 — jalr v0 with ra=0x80191B88,
 * delay-slot move a0,s0; on return store 8 -> byte s1+18 and tail-jump
 * to piece 0x80191B90 (gpu_callback_descriptor_match).
 *
 * Hand port: the only cpu->pc resume value is the jalr link 0x80191B88.
 * Every psx_* timing call preserved verbatim. */
uint32_t gpu_callback_dispatch(uint32_t a0, uint32_t a1,
                               uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;

  if (cpu->pc == 0x80191B88u) { cpu->pc = 0; goto resume_tail; }
  cpu->pc = 0;

  /* entry 0x80191B80: jalr v0; ra=0x80191B88; delay move a0,s0. */
  if (psx_slice_block(cpu, 0x80191B80u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B80u);
  psx_cyc_step(cpu, 0x80000004u);
  {
    uint32_t target = cpu->gpr[2];
    cpu->gpr[31] = 0x80191B88u;
    /* delay slot (move a0,s0 0x80191B84, always executes) */
    psx_cyc_step(cpu, 0x10011u);
    cpu->gpr[4] = cpu->gpr[16];
    psx_check_interrupts_at(cpu, target);
    cpu->pc = target;
    return cpu->gpr[2];
  }

resume_tail:
  /* 0x80191B88: li v0,8; sb v0,18(s1); j 0x80191B90 (next piece). */
  if (psx_slice_block(cpu, 0x80191B88u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B88u);
  psx_cyc_step(cpu, 0x5u);   /* li v0,8 0x80191B88 */
  cpu->gpr[2] = 8u;
  psx_cyc_step(cpu, 0x20004u); /* sb v0,18(s1) 0x80191B8C */
  psx_store_cycle_barrier();
  cpu->write_byte(cpu->gpr[17] + 18u, (uint8_t)cpu->gpr[2]);
  cpu->pc = 0x80191B90u;
  return cpu->gpr[2];
}

/* gpu_callback_descriptor_match @0x80191B90 — compares four packed s16
 * descriptor fields (gpu reg image +0/+2/+4/+6 vs s1+8/+10/+12/+14),
 * sets v0=8 on the path, then byte-compares s1+18 vs v0; mismatch tails
 * to 0x80191E74, match tails to 0x80191C08.
 *
 * Hand port: cpu->pc resume values are the four branch block PCs
 * 0x80191BB0 / 0x80191BC8 / 0x80191BE0 / 0x80191BF8 (ISR resume via
 * psx_check_interrupts_at). Mismatch exits tail-jump out of this
 * function via cpu->pc. Every psx_* timing call preserved verbatim. */
uint32_t gpu_callback_descriptor_match(uint32_t a0, uint32_t a1,
                                       uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;

  if (cpu->pc == 0x80191BB0u) { cpu->pc = 0; goto cmp_field1; }
  if (cpu->pc == 0x80191BC8u) { cpu->pc = 0; goto cmp_field2; }
  if (cpu->pc == 0x80191BE0u) { cpu->pc = 0; goto cmp_field3; }
  if (cpu->pc == 0x80191BF8u) { cpu->pc = 0; goto final_byte_cmp; }
  cpu->pc = 0;

  /* entry 0x80191B90: a0 = 0x801BE000-ish descriptor base
   * (0x801C0000-31852); v0 = s16 desc[0] sign-extended; v1 = s16
   * s1[8]; mismatch -> tail 0x80191C08. */
  if (psx_slice_block(cpu, 0x80191B90u, 8u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B90u);
  psx_cyc_step(cpu, 0x10u);
  cpu->gpr[4] = 0x801C0000u;
  psx_cyc_step(cpu, 0x10u);
  cpu->gpr[4] -= 31852u;
  cpu->gpr[2] = psx_cyc_load_half(cpu, cpu->gpr[4], 2u, 0x10u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 8u, 3u, 0x20000u);
  psx_icache_fetch(cpu, 0x80191BA0u);
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191BA0 */
  cpu->gpr[2] = cpu->gpr[2] << 16;
  psx_cyc_step(cpu, 0x4u);   /* sra 0x80191BA4 */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16);
  psx_cyc_step(cpu, 0xCu);   /* branch 0x80191BA8 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[3];
    /* delay slot (nop 0x80191BAC, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C08u);
      cpu->pc = 0x80191C08u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191BB0u);
  }

cmp_field1:
  /* 0x80191BB0: desc[1] vs s1[10]; mismatch -> tail 0x80191C08. */
  if (psx_slice_block(cpu, 0x80191BB0u, 6u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191BB0u);
  cpu->gpr[2] = psx_cyc_load_half(cpu, cpu->gpr[4] + 2u, 2u, 0x10u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 10u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191BB8 */
  cpu->gpr[2] = cpu->gpr[2] << 16;
  psx_cyc_step(cpu, 0x4u);   /* sra 0x80191BBC */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16);
  psx_icache_fetch(cpu, 0x80191BC0u);
  psx_cyc_step(cpu, 0xCu);   /* branch 0x80191BC0 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[3];
    /* delay slot (nop 0x80191BC4, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C08u);
      cpu->pc = 0x80191C08u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191BC8u);
  }

cmp_field2:
  /* 0x80191BC8: desc[2] vs s1[12]; mismatch -> tail 0x80191C08. */
  if (psx_slice_block(cpu, 0x80191BC8u, 6u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191BC8u);
  cpu->gpr[2] = psx_cyc_load_half(cpu, cpu->gpr[4] + 4u, 2u, 0x10u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 12u, 3u, 0x20000u);
  psx_icache_fetch(cpu, 0x80191BD0u);
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191BD0 */
  cpu->gpr[2] = cpu->gpr[2] << 16;
  psx_cyc_step(cpu, 0x4u);   /* sra 0x80191BD4 */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16);
  psx_cyc_step(cpu, 0xCu);   /* branch 0x80191BD8 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[3];
    /* delay slot (nop 0x80191BDC, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C08u);
      cpu->pc = 0x80191C08u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191BE0u);
  }

cmp_field3:
  /* 0x80191BE0: desc[3] vs s1[14]; v0=8 in delay slot on both paths;
   * mismatch -> tail 0x80191C08. */
  if (psx_slice_block(cpu, 0x80191BE0u, 6u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191BE0u);
  cpu->gpr[2] = psx_cyc_load_half(cpu, cpu->gpr[4] + 6u, 2u, 0x10u);
  cpu->gpr[3] = (uint32_t)(int32_t)(int16_t)
      psx_cyc_load_half(cpu, cpu->gpr[17] + 14u, 3u, 0x20000u);
  psx_icache_fetch(cpu, 0x80191BF0u);
  psx_cyc_step(cpu, 0x4u);   /* sll 0x80191BE8 */
  cpu->gpr[2] = cpu->gpr[2] << 16;
  psx_cyc_step(cpu, 0x4u);   /* sra 0x80191BEC */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16);
  psx_cyc_step(cpu, 0xCu);   /* branch 0x80191BF0 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[3];
    /* The branch delay slot sets v0 to eight on either path. */
    psx_cyc_step(cpu, 0x5u); /* li v0,8 0x80191BF4 */
    cpu->gpr[2] = 8u;
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191C08u);
      cpu->pc = 0x80191C08u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191BF8u);
  }

final_byte_cmp:
  /* 0x80191BF8: v1 = byte s1[18]; if v1 != v0(=8) -> tail 0x80191E74;
   * else tail 0x80191C08. */
  if (psx_slice_block(cpu, 0x80191BF8u, 4u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191BF8u);
  cpu->gpr[3] = psx_cyc_load_byte(cpu, cpu->gpr[17] + 18u, 3u, 0x20000u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191BFC */
  psx_icache_fetch(cpu, 0x80191C00u);
  psx_cyc_step(cpu, 0xCu);   /* branch 0x80191C00 */
  {
    int branch_taken = cpu->gpr[3] != cpu->gpr[2];
    /* delay slot (nop 0x80191C04, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191E74u);
      cpu->pc = 0x80191E74u;
      return cpu->gpr[2];
    }
    psx_check_interrupts_at(cpu, 0x80191C08u);
    cpu->pc = 0x80191C08u;
    return cpu->gpr[2];
  }
}

uint32_t gpu_callback_resume_next(uint32_t a0, uint32_t a1,
                                  uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;

  if (psx_slice_block(cpu, 0x80191C04u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191C04u);
  psx_cyc_step(cpu, 0x1u);   /* nop 0x80191C04 */
  cpu->pc = 0x80191C08u;
  return cpu->gpr[2];
}
