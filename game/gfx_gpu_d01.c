/* gfx_gpu_d01.c — clean CPS-piece ports.
 *
 * text_format_* pieces (0x80190CA4/0x80190CC4/0x80190CE4): interior CPS
 * resume entries inside the text-format parent (guest 0x80190A14, alias
 * body br2eu_psx_alias_body_80190A14 in generated/SLES_017.22_full_43.c).
 * Each port transcribes the entry's own basic block(s) op-by-op over
 * cpu->gpr[]; transfers into shared parent blocks tail-dispatch via
 * psx_check_interrupts_at(resume) + cpu->pc = resume + return gpr[2],
 * exactly like the generated CPS split — the dispatcher re-enters the
 * generated alias body (or the clean piece, for 0x80190CE4) at that
 * block with the live guest register image. Fallthrough continuations
 * (no interrupt check in the generated body) are inlined.
 *
 * draw_env_field_compare_fragment (0x80191A78): standalone 2-block CPS
 * piece (br2eu_func_80191A78, SLES_017.22_full_43.c) comparing the
 * sign-extended low half of v0 against draw-env fields; both exits are
 * CPS splits into the parent continuation blocks 0x80191AA4/0x80191B90.
 *
 * Register map (MIPS): gpr[2]=v0, gpr[3]=v1, gpr[4]=a0, gpr[5]=a1,
 * gpr[16]=s0, gpr[17]=s1, gpr[18]=s2, gpr[19]=s3, gpr[29]=sp, gpr[31]=ra.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);
extern uint8_t  br2_ld8(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st8(uint32_t a, uint8_t v);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* CPS tail-dispatch into a shared parent block: identical to the
 * generated `psx_check_interrupts_at(cpu, T); cpu->pc = T; return`. */
static uint32_t textfmt_tail_dispatch(CPUState *cpu, uint32_t target)
{
  psx_check_interrupts_at(cpu, target);
  cpu->pc = target;
  return cpu->gpr[2];
}

/* 0x80190CA4 — copy-byte piece: s0 -= 1; v0 = lw 0x210(sp) (arg cursor);
 * a1 = 1; v1 = lbu 0(v0); v0 += 4; sb v1,0(s0); j CE4 with delay
 * `sw v0,0x210(sp)`. Disasm block_80190CA4. */
uint32_t text_format_copy_byte_fragment(uint32_t a0, uint32_t a1,
                                        uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0; (void)a1; (void)a2; (void)a3;

  cpu->gpr[16] = cpu->gpr[16] + 0xFFFFFFFFu;         /* addiu s0,s0,-1 */
  cpu->gpr[2]  = br2_ld32(cpu->gpr[29] + 528);       /* lw v0,0x210(sp) */
  cpu->gpr[5]  = 1;                                  /* li a1,1 */
  cpu->gpr[3]  = br2_ld8(cpu->gpr[2]);               /* lbu v1,0(v0) */
  cpu->gpr[2]  = cpu->gpr[2] + 4;                    /* addiu v0,v0,4 */
  br2_st8(cpu->gpr[16], (uint8_t)cpu->gpr[3]);       /* sb v1,0(s0) */
  br2_st32(cpu->gpr[29] + 528, cpu->gpr[2]);         /* delay: sw v0,0x210(sp) */
  return textfmt_tail_dispatch(cpu, 0x80190CE4u);    /* j CE4 */
}

/* 0x80190CC4 — measure-string piece: v0 = lw 0x210(sp); nop; s0 = lw
 * 0(v0); v0 += 4; sw v0,0x210(sp); jal 0x8018E510 with delay
 * `move a0,s0` (ra = CE0). CPS jal: check + pc = callee; the callee's
 * jr ra resumes the generated body at block_80190CE0. Disasm
 * block_80190CC4. */
uint32_t text_format_measure_string_fragment(uint32_t a0, uint32_t a1,
                                             uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  (void)a0; (void)a1; (void)a2; (void)a3;

  cpu->gpr[2]  = br2_ld32(cpu->gpr[29] + 528);       /* lw v0,0x210(sp) */
  cpu->gpr[16] = br2_ld32(cpu->gpr[2]);              /* lw s0,0(v0) */
  cpu->gpr[2]  = cpu->gpr[2] + 4;                    /* addiu v0,v0,4 */
  br2_st32(cpu->gpr[29] + 528, cpu->gpr[2]);         /* sw v0,0x210(sp) */
  cpu->gpr[31] = 0x80190CE0u;                        /* jal link */
  cpu->gpr[4]  = cpu->gpr[16];                       /* delay: move a0,s0 */
  psx_check_interrupts_at(cpu, 0x8018E510u);         /* CPS jal -> E510 */
  cpu->pc = 0x8018E510u;
  return cpu->gpr[2];
}

/* 0x80190CE4 — width-check piece + its fallthrough block CE8: slt
 * v0,a1,s2; then beqz -> D28 / bnez-path -> CF0 with delay `li a0,32`.
 * CE4->CE8 is a generated fallthrough (no interrupt check — inlined).
 * Disasm blocks_80190CE4/80190CE8. */
uint32_t text_format_width_check_fragment(uint32_t a0, uint32_t a1,
                                          uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)a0; (void)a1; (void)a2; (void)a3;

  cpu->gpr[2] = ((int32_t)cpu->gpr[5] < (int32_t)cpu->gpr[18]) ? 1u : 0u;
                                                  /* slt v0,a1,s2 */
  _bc = (cpu->gpr[2] == cpu->gpr[0]);               /* beqz v0 */
  cpu->gpr[4] = 32;                                 /* delay: li a0,32 */
  if (_bc) return textfmt_tail_dispatch(cpu, 0x80190D28u);
  return textfmt_tail_dispatch(cpu, 0x80190CF0u);
}

/* 0x80191A78 — draw-env field compare piece (2 blocks, 44 bytes):
 *   A78: lh v1,4(s1); sll v0,v0,16; sra v0,v0,16  (sext low16 of v0)
 *   A84: bne v0,v1 -> AA4 (nop delay)
 *   A8C: lhu v0,6(a0); lh v1,6(s1); sll/sra v0    (sext low16)
 *   A9C: beq v0,v1 -> B90 (nop delay) else -> AA4
 * Both exits are generated CPS splits (cpu->pc = target; return). */
uint32_t draw_env_field_compare_fragment(uint32_t a0, uint32_t a1,
                                         uint32_t a2, uint32_t a3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)a0; (void)a1; (void)a2; (void)a3;

  cpu->gpr[3] = (int32_t)(int16_t)br2_ld16(cpu->gpr[17] + 4); /* lh v1,4(s1) */
  cpu->gpr[2] = cpu->gpr[2] << 16;                   /* sll v0,v0,16 */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16); /* sra v0,v0,16 */
  _bc = (cpu->gpr[2] != cpu->gpr[3]);                /* bne v0,v1 */
  /* delay: nop */
  if (_bc)
    return textfmt_tail_dispatch(cpu, 0x80191AA4u);

  /* generated checks interrupts on the not-taken bne edge into block
   * 0x80191A8C (full_43.c:35140-35152); the block is inlined below so the
   * check must be emitted explicitly (devin-dh review D1). */
  psx_check_interrupts_at(cpu, 0x80191A8Cu);
  cpu->gpr[2] = br2_ld16(cpu->gpr[4] + 6);           /* lhu v0,6(a0) */
  cpu->gpr[3] = (int32_t)(int16_t)br2_ld16(cpu->gpr[17] + 6); /* lh v1,6(s1) */
  cpu->gpr[2] = cpu->gpr[2] << 16;                   /* sll v0,v0,16 */
  cpu->gpr[2] = (uint32_t)((int32_t)cpu->gpr[2] >> 16); /* sra v0,v0,16 */
  _bc = (cpu->gpr[2] == cpu->gpr[3]);                /* beq v0,v1 */
  /* delay: nop */
  if (_bc)
    return textfmt_tail_dispatch(cpu, 0x80191B90u);
  return textfmt_tail_dispatch(cpu, 0x80191AA4u);
}
