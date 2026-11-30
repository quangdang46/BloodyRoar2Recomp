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

enum GPU_CALLBACK_STATE_FLAGS_state {
  GPU_CALLBACK_STATE_FLAGS_ENTRY = 0,   /* 0x80191AA4 — fresh dispatch entry / default */
  GPU_CALLBACK_STATE_FLAGS_B80191AA4,
  GPU_CALLBACK_STATE_FLAGS_B80191AAC,
  GPU_CALLBACK_STATE_FLAGS_B80191AC0,
  GPU_CALLBACK_STATE_FLAGS_B80191AC4,
  GPU_CALLBACK_STATE_FLAGS_B80191AD4,
  GPU_CALLBACK_STATE_FLAGS_B80191AD8,
  GPU_CALLBACK_STATE_FLAGS_B80191AE8,
  GPU_CALLBACK_STATE_FLAGS_B80191AEC,
  GPU_CALLBACK_STATE_FLAGS_B80191B00,
  GPU_CALLBACK_STATE_FLAGS_B80191B04,
  GPU_CALLBACK_STATE_FLAGS_B80191B18,
  GPU_CALLBACK_STATE_FLAGS_B80191B20,
  GPU_CALLBACK_STATE_FLAGS_B80191B28,
  GPU_CALLBACK_STATE_FLAGS_B80191B30,
  GPU_CALLBACK_STATE_FLAGS_B80191B38,
  GPU_CALLBACK_STATE_FLAGS_B80191B40,
  GPU_CALLBACK_STATE_FLAGS_B80191B48,
  GPU_CALLBACK_STATE_FLAGS_B80191B4C,
  GPU_CALLBACK_STATE_FLAGS_B80191B5C,
  GPU_CALLBACK_STATE_FLAGS_B80191B60,
  GPU_CALLBACK_STATE_FLAGS_B80191B68,
  GPU_CALLBACK_STATE_FLAGS_B80191B6C
};

static enum GPU_CALLBACK_STATE_FLAGS_state GPU_CALLBACK_STATE_FLAGS_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80191AAC: return GPU_CALLBACK_STATE_FLAGS_B80191AAC;
  case 0x80191AC0: return GPU_CALLBACK_STATE_FLAGS_B80191AC0;
  case 0x80191AC4: return GPU_CALLBACK_STATE_FLAGS_B80191AC4;
  case 0x80191AD4: return GPU_CALLBACK_STATE_FLAGS_B80191AD4;
  case 0x80191AD8: return GPU_CALLBACK_STATE_FLAGS_B80191AD8;
  case 0x80191AE8: return GPU_CALLBACK_STATE_FLAGS_B80191AE8;
  case 0x80191AEC: return GPU_CALLBACK_STATE_FLAGS_B80191AEC;
  case 0x80191B00: return GPU_CALLBACK_STATE_FLAGS_B80191B00;
  case 0x80191B04: return GPU_CALLBACK_STATE_FLAGS_B80191B04;
  case 0x80191B18: return GPU_CALLBACK_STATE_FLAGS_B80191B18;
  case 0x80191B20: return GPU_CALLBACK_STATE_FLAGS_B80191B20;
  case 0x80191B28: return GPU_CALLBACK_STATE_FLAGS_B80191B28;
  case 0x80191B30: return GPU_CALLBACK_STATE_FLAGS_B80191B30;
  case 0x80191B38: return GPU_CALLBACK_STATE_FLAGS_B80191B38;
  case 0x80191B40: return GPU_CALLBACK_STATE_FLAGS_B80191B40;
  case 0x80191B48: return GPU_CALLBACK_STATE_FLAGS_B80191B48;
  case 0x80191B4C: return GPU_CALLBACK_STATE_FLAGS_B80191B4C;
  case 0x80191B5C: return GPU_CALLBACK_STATE_FLAGS_B80191B5C;
  case 0x80191B60: return GPU_CALLBACK_STATE_FLAGS_B80191B60;
  case 0x80191B68: return GPU_CALLBACK_STATE_FLAGS_B80191B68;
  case 0x80191B6C: return GPU_CALLBACK_STATE_FLAGS_B80191B6C;
  default: return GPU_CALLBACK_STATE_FLAGS_ENTRY;
  }
}

uint32_t gpu_callback_state_flags(uint32_t a0, uint32_t a1,
                                  uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;


  enum GPU_CALLBACK_STATE_FLAGS_state st;
  st = GPU_CALLBACK_STATE_FLAGS_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {

    case GPU_CALLBACK_STATE_FLAGS_ENTRY:
    case GPU_CALLBACK_STATE_FLAGS_B80191AA4:
  if (psx_slice_block(cpu, 0x80191AA4u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AA4u);
  psx_cyc_step(cpu, 0x80000000u);
  cpu->gpr[31] = 0x80191AACu;
  /* delay slot (nop 0x80191AA8, always executes) */
  psx_cyc_step(cpu, 0x1u);
  psx_check_interrupts_at(cpu, 0x8019B1E4u);
  cpu->pc = 0x8019B1E4u;
  return cpu->gpr[2];

    case GPU_CALLBACK_STATE_FLAGS_B80191AAC:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191AC4; break;
    }
    psx_check_interrupts_at(cpu, 0x80191AC0u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191AC0; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AC0:
  if (psx_slice_block(cpu, 0x80191AC0u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AC0u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0008u;
  /* Fall through to the shared byte test. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191AC4; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AC4:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191AD8; break;
    }
    psx_check_interrupts_at(cpu, 0x80191AD4u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191AD4; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AD4:
  if (psx_slice_block(cpu, 0x80191AD4u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AD4u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0010u;
  /* Fall through to the next byte test. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191AD8; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AD8:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191AEC; break;
    }
    psx_check_interrupts_at(cpu, 0x80191AE8u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191AE8; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AE8:
  if (psx_slice_block(cpu, 0x80191AE8u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191AE8u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0020u;
  /* Fall through to the next byte test. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191AEC; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191AEC:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191B04; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B00u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B00; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B00:
  if (psx_slice_block(cpu, 0x80191B00u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B00u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0080u;
  /* Fall through to the signed halfword tests. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191B04; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B04:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191B4C; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B18u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B18; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B18:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191B28; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B20u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B20; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B20:
  if (psx_slice_block(cpu, 0x80191B20u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B20u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B20 */
  /* The unconditional jump's delay slot sets flag bit 0. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B24 */
  cpu->gpr[16] |= 0x0001u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  st = GPU_CALLBACK_STATE_FLAGS_B80191B4C; break;
    st = GPU_CALLBACK_STATE_FLAGS_B80191B28; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B28:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191B38; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B30u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B30; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B30:
  if (psx_slice_block(cpu, 0x80191B30u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B30u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B30 */
  /* The unconditional jump's delay slot sets flag bit 6. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B34 */
  cpu->gpr[16] |= 0x0040u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  st = GPU_CALLBACK_STATE_FLAGS_B80191B4C; break;
    st = GPU_CALLBACK_STATE_FLAGS_B80191B38; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B38:
  if (psx_slice_block(cpu, 0x80191B38u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B38u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B38 */
  {
    int branch_taken = cpu->gpr[2] == cpu->gpr[0];
    /* delay slot (nop 0x80191B3C, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B48u);
      st = GPU_CALLBACK_STATE_FLAGS_B80191B48; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B40u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B40; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B40:
  if (psx_slice_block(cpu, 0x80191B40u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B40u);
  psx_cyc_step(cpu, 0x0u);   /* j 0x80191B40 */
  /* The unconditional jump's delay slot sets flag bit 1. */
  psx_cyc_step(cpu, 0x10000u); /* ori 0x80191B44 */
  cpu->gpr[16] |= 0x0002u;
  psx_check_interrupts_at(cpu, 0x80191B4Cu);
  st = GPU_CALLBACK_STATE_FLAGS_B80191B4C; break;
    st = GPU_CALLBACK_STATE_FLAGS_B80191B48; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B48:
  if (psx_slice_block(cpu, 0x80191B48u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B48u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0003u;
  /* Fall through to the remaining field tests. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191B4C; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B4C:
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
      st = GPU_CALLBACK_STATE_FLAGS_B80191B60; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B5Cu);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B5C; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B5C:
  if (psx_slice_block(cpu, 0x80191B5Cu, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B5Cu);
  psx_cyc_step(cpu, 0xCu);   /* slti 0x80191B5C */
  cpu->gpr[2] = (int32_t)cpu->gpr[3] < 257 ? 1u : 0u;
  /* Fall through to the branch on the selected threshold. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191B60; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B60:
  if (psx_slice_block(cpu, 0x80191B60u, 2u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B60u);
  psx_cyc_step(cpu, 0x5u);   /* branch 0x80191B60 */
  {
    int branch_taken = cpu->gpr[2] != cpu->gpr[0];
    /* delay slot (nop 0x80191B64, always executes) */
    psx_cyc_step(cpu, 0x1u);
    if (branch_taken) {
      psx_check_interrupts_at(cpu, 0x80191B6Cu);
      st = GPU_CALLBACK_STATE_FLAGS_B80191B6C; break;
    }
    psx_check_interrupts_at(cpu, 0x80191B68u);
  }
    st = GPU_CALLBACK_STATE_FLAGS_B80191B68; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B68:
  if (psx_slice_block(cpu, 0x80191B68u, 1u, 0)) return cpu->gpr[2];
  psx_icache_fetch(cpu, 0x80191B68u);
  psx_cyc_step(cpu, 0x10000u);
  cpu->gpr[16] |= 0x0024u;
  /* Fall through to the guest-global pointer loads. */
    st = GPU_CALLBACK_STATE_FLAGS_B80191B6C; break;

    case GPU_CALLBACK_STATE_FLAGS_B80191B6C:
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
  }
}

enum GPU_CALLBACK_DISPATCH_state {
  GPU_CALLBACK_DISPATCH_ENTRY = 0,   /* 0x80191B80 — fresh dispatch entry / default */
  GPU_CALLBACK_DISPATCH_B80191B80,
  GPU_CALLBACK_DISPATCH_B80191B88
};

static enum GPU_CALLBACK_DISPATCH_state GPU_CALLBACK_DISPATCH_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80191B88: return GPU_CALLBACK_DISPATCH_B80191B88;
  default: return GPU_CALLBACK_DISPATCH_ENTRY;
  }
}

uint32_t gpu_callback_dispatch(uint32_t a0, uint32_t a1,
                               uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;


  enum GPU_CALLBACK_DISPATCH_state st;
  st = GPU_CALLBACK_DISPATCH_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {

    case GPU_CALLBACK_DISPATCH_ENTRY:
    case GPU_CALLBACK_DISPATCH_B80191B80:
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
    st = GPU_CALLBACK_DISPATCH_B80191B88; break;

    case GPU_CALLBACK_DISPATCH_B80191B88:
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
  }
}

enum GPU_CALLBACK_DESCRIPTOR_MATCH_state {
  GPU_CALLBACK_DESCRIPTOR_MATCH_ENTRY = 0,   /* 0x80191B90 — fresh dispatch entry / default */
  GPU_CALLBACK_DESCRIPTOR_MATCH_B80191B90,
  GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BB0,
  GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BC8,
  GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BE0,
  GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BF8
};

static enum GPU_CALLBACK_DESCRIPTOR_MATCH_state GPU_CALLBACK_DESCRIPTOR_MATCH_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80191BB0: return GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BB0;
  case 0x80191BC8: return GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BC8;
  case 0x80191BE0: return GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BE0;
  case 0x80191BF8: return GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BF8;
  default: return GPU_CALLBACK_DESCRIPTOR_MATCH_ENTRY;
  }
}

uint32_t gpu_callback_descriptor_match(uint32_t a0, uint32_t a1,
                                       uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0;
  (void)a1;
  (void)a2;
  (void)a3;


  enum GPU_CALLBACK_DESCRIPTOR_MATCH_state st;
  st = GPU_CALLBACK_DESCRIPTOR_MATCH_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {

    case GPU_CALLBACK_DESCRIPTOR_MATCH_ENTRY:
    case GPU_CALLBACK_DESCRIPTOR_MATCH_B80191B90:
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
    st = GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BB0; break;

    case GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BB0:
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
    st = GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BC8; break;

    case GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BC8:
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
    st = GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BE0; break;

    case GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BE0:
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
    st = GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BF8; break;

    case GPU_CALLBACK_DESCRIPTOR_MATCH_B80191BF8:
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
