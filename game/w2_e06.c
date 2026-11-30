/* w2_e06.c — clean CPS-piece ports for the 0x80183630-0x80183948
 * piece-entry range (generated/SLES_017.22_full_38.c).
 *
 * All eight addrs are CPS split-piece / alias entries, NOT standalone
 * functions — the generated dispatch aliases each into its host body with
 * cpu->pc preset to the piece addr:
 *
 *   0x80183630, 0x80183648  -> host fn 0x801835D0
 *   0x8018371C, 0x801837B0, 0x801838B0, 0x801838E8, 0x80183920, 0x80183948
 *                          -> host fn 0x80183664 (scriptop_wait, vm.c)
 *
 * Group A (0x80183630/0x80183648): continuation blocks of guest fn
 * 0x801835D0. That function already has a faithful clean CPS
 * transliteration, cps_801835d0 (game/cps_clean.c), whose pc-switch
 * contains block_80183630 and block_80183648 verbatim. Both addrs are
 * routed to it through game/clean_cps.map — no new body needed here.
 *
 * Group B (the four addrs below): single-basic-block CPS resume entries
 * inside guest fn 0x80183664 (scriptop_wait, 1388 bytes / 70 blocks,
 * already clean-ported as a synchronous readable body in game/vm.c).
 * Each port transcribes the entry's own block op-by-op over cpu->gpr[]
 * from br2eu_psx_alias_body_80183664; the terminating branch is
 * expressed as the CPS tail-dispatch the generated body uses —
 * psx_check_interrupts_at(resume) + cpu->pc = resume-block +
 * return gpr[2] — so the dispatcher re-enters the generated alias body
 * at exactly that block with the live guest register image. The delay
 * slot (always executes) is applied before the dispatch.
 *
 * Register map (MIPS): gpr[2]=v0, gpr[16]=s0, gpr[17]=s1, gpr[18]=s2,
 * gpr[19]=s3.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability). */
#define zero cpu->gpr[0]
#define v0   cpu->gpr[2]
#define s0   cpu->gpr[16]
#define s1   cpu->gpr[17]
#define s2   cpu->gpr[18]
#define s3   cpu->gpr[19]

/* CPS tail-dispatch into a shared scriptop_wait block: identical to the
 * generated `psx_check_interrupts_at(cpu, T); goto block_T` / CPS split —
 * the check runs, then control leaves this host frame with cpu->pc = T so
 * the dispatcher resumes the generated alias body at that exact block. */
static uint32_t scriptop_tail_dispatch(CPUState *cpu, uint32_t target)
{
  psx_check_interrupts_at(cpu, target);
  cpu->pc = target;
  return v0;
}

/* ======== scriptop_wait CPS resume fragments (guest 0x80183664) ========
 * Each addr is a single-block CPS resume point of the generated 70-block
 * parent; the port runs that block then tail-dispatches to the branch
 * target block in the generated alias body. */

/* 0x8018371C — lh v0,60(s0); bnez -> 83738 / 8372C (nop delay slots).
 * Disasm block_8018371C. */
uint32_t scriptop_wait_fragment_8018371c(uint32_t h0, uint32_t h1,
                                         uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)h0; (void)h1; (void)h2; (void)h3;

  v0 = (int32_t)(int16_t)br2_ld16(s0 + 60); /* lh v0,60(s0) */
  _bc = (v0 != zero);                /* bnez v0 */
  /* delay: nop */
  if (_bc) return scriptop_tail_dispatch(cpu, 0x80183738u);
  return scriptop_tail_dispatch(cpu, 0x8018372Cu);
}

/* 0x801837B0 — lh v0,60(s0); bnez -> 8383C / 837C0 (nop delay slots).
 * Disasm block_801837B0. */
uint32_t scriptop_wait_fragment_801837b0(uint32_t h0, uint32_t h1,
                                         uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)h0; (void)h1; (void)h2; (void)h3;

  v0 = (int32_t)(int16_t)br2_ld16(s0 + 60); /* lh v0,60(s0) */
  _bc = (v0 != zero);                /* bnez v0 */
  /* delay: nop */
  if (_bc) return scriptop_tail_dispatch(cpu, 0x8018383Cu);
  return scriptop_tail_dispatch(cpu, 0x801837C0u);
}

/* 0x801838B0 — lw v0,88(s2); bgez -> 83A98 / 838C0; delay slot BCB8 is
 * `addiu v0,s3,2` (always executes, overwrites the loaded v0).
 * Disasm block_801838B0. */
uint32_t scriptop_wait_fragment_801838b0(uint32_t h0, uint32_t h1,
                                         uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)h0; (void)h1; (void)h2; (void)h3;

  v0 = br2_ld32(s2 + 88);         /* lw v0,88(s2) */
  _bc = ((int32_t)v0 >= 0);                 /* bgez v0 */
  v0 = s3 + 2;                    /* delay: addiu v0,s3,2 */
  if (_bc) return scriptop_tail_dispatch(cpu, 0x80183A98u);
  return scriptop_tail_dispatch(cpu, 0x801838C0u);
}

/* 0x801838E8 — lw v0,88(s1); bgez -> 83A98 / 838F8; delay slot F0 is
 * `addiu v0,s3,2` (always executes, overwrites the loaded v0).
 * Disasm block_801838E8. */
uint32_t scriptop_wait_fragment_801838e8(uint32_t h0, uint32_t h1,
                                         uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  (void)h0; (void)h1; (void)h2; (void)h3;

  v0 = br2_ld32(s1 + 88);         /* lw v0,88(s1) */
  _bc = ((int32_t)v0 >= 0);                 /* bgez v0 */
  v0 = s3 + 2;                    /* delay: addiu v0,s3,2 */
  if (_bc) return scriptop_tail_dispatch(cpu, 0x80183A98u);
  return scriptop_tail_dispatch(cpu, 0x801838F8u);
}
