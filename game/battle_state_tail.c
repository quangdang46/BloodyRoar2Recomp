/* battle_state_tail.c — clean CPS piece-entry ports (orch-w3-e04 batch).
 *
 * All eleven guest addrs below are OVERLAPPING-ALIAS / jump-table piece
 * entries inside already-clean-ported parent functions (the parents are
 * plain clean C in menu.c/save.c, so these PCs only dispatch when the
 * parent runs generated — e.g. CLEAN_EXCLUDE bisection — or as CPS resume
 * targets). Each body is a faithful op-by-op transliteration of its
 * generated block(s): identical gpr ops/order, delay slots executed before
 * the branch resolves, and psx_check_interrupts_at + cpu->pc tail-dispatch
 * at every control boundary so continuation blocks resume inside the
 * generated parent body (its pc-switch covers every block addr).
 *
 * Dispatch addrs are registered in game/clean_cps.map (CLEAN_ENT_CPS):
 * clean_try_dispatch sets cpu->pc = the dispatched addr, this body's
 * entry-switch picks the block, and an unresolved cpu->pc is preserved
 * for the next dispatch (jr $ra / j / b<cond> targets).
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st8(uint32_t a, uint8_t v);
extern void     br2_st16(uint32_t a, uint16_t v);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability). */
#define zero cpu->gpr[0]
#define v0   cpu->gpr[2]
#define v1   cpu->gpr[3]
#define a0   cpu->gpr[4]
#define s1   cpu->gpr[17]
#define ra   cpu->gpr[31]

/* ======== battle_state_gate (guest 0x801521A4) piece tail ========
 * Jump-table tail of battle_state_gate (clean port: menu.c). The parent's
 * JT @0x80120948 dispatches states {12-14} here: block 0x80152248 loads
 * s16(a0+0xa4) and returns (val>=0)?1:0 via the 0x80152264 `jr $ra` stub;
 * block 0x80152258 is the shared `jr $ra` with v0=0 delay slot. Disasm
 * generated/SLES_017.22_full_17.c br2eu_psx_alias_body_801521A4. */
void battle_state_gate_tail(void)
{
  CPUState *cpu = clean_cpu_state();
  uint32_t pc;
  if (!cpu) return;
  pc = cpu->pc;
  if (pc != 0x80152248u && pc != 0x80152258u) return;  /* alias default: nop */

  if (pc == 0x80152248u) goto block_80152248;
  goto block_80152258;

block_80152248:
  v0 = (int32_t)(int16_t)br2_ld16(a0 + 0xa4); /* lh v0,0xa4(a0) */
  /* nop @0x8015224C */
  { int slot_a4_nonneg = ((int32_t)v0 >= 0);   /* bgez v0 — cond before delay */
    v0 = 1;                          /* delay: li v0,1 */
    if (slot_a4_nonneg) {
      psx_check_interrupts_at(cpu, 0x80152264u);
      cpu->pc = 0x80152264u; return;          /* CPS taken: split -> jr-ra stub */
    } else {
      psx_check_interrupts_at(cpu, 0x80152258u);
    } }

block_80152258:
  { uint32_t jr_target = ra;              /* jr $ra — latch before delay */
    v0 = zero;                /* delay: move v0,zero */
    psx_check_interrupts_at(cpu, jr_target);
    cpu->pc = jr_target; return; }                  /* CPS: jr $ra */
}

/* ======== mc_slot_action (guest 0x8015260C) case-0 piece ========
 * Jump-table case 0 of mc_slot_action's param_1[0x9b] dispatch (clean port:
 * save.c). Writes 0x100 to the slot's +0xb4 halfword then joins the shared
 * tail at 0x801526F0 (generated continuation — not clean-registered).
 * Disasm generated/SLES_017.22_full_17.c br2eu_psx_alias_body_8015260C. */

/* ======== battle_config_eval (guest 0x80153544) state-0 case ========
 * JT case 0 of the phase-0x300/state sub-dispatch (table 0x801209f8,
 * clean port: menu.c battle_config_eval L_B0). Loads u16(B+0x92), masks
 * 0xf00, and branches: ==0x200 -> 0x80153774, else slti(v1,0x201) result
 * decides 0x80153748. Both targets stay in the generated parent body.
 * Disasm generated/SLES_017.22_full_18.c br2eu_psx_alias_body_80153544. */

/* ======== post_battle_dispatch (guest 0x80154930) select pieces ========
 * Two jump-table case entries of post_battle_dispatch (clean port:
 * menu.c). Both read s16(s1+0x8c); case @0x80155678 continues the
 * <30/select flow, case @0x80155708 writes a flag byte. Targets stay in
 * the generated parent body. Disasm generated/SLES_017.22_full_19.c
 * br2eu_psx_alias_body_80154930. */
void post_battle_dispatch_sel(void)
{
  CPUState *cpu = clean_cpu_state();
  uint32_t pc;
  if (!cpu) return;
  pc = cpu->pc;
  if (pc != 0x80155678u && pc != 0x80155708u) return;

  if (pc == 0x80155678u) goto block_80155678;
  goto block_80155708;

block_80155678:
  v0 = (int32_t)(int16_t)br2_ld16(s1 + 0x8c); /* lh v0,0x8c(s1) */
  /* nop @0x8015567C */
  v0 = ((int32_t)v0 < 30) ? 1u : 0u;  /* slti v0,v0,0x1e */
  { int count8c_lt_30 = (v0 != zero);   /* bnez v0 — cond before delay */
    v1 = 0x80020000u;                /* delay: lui v1,0x8002 */
    if (count8c_lt_30) {
      psx_check_interrupts_at(cpu, 0x801556ACu);
      cpu->pc = 0x801556ACu; return;
    } else {
      psx_check_interrupts_at(cpu, 0x8015568Cu);
      cpu->pc = 0x8015568Cu; return;
    } }

block_80155708:
  v1 = (int32_t)(int16_t)br2_ld16(s1 + 0x8c); /* lh v1,0x8c(s1) */
  v0 = 1;                            /* addiu v0,zero,1 */
  { int count8c_nonzero = (v1 != zero);   /* bnez v1 — cond before delay */
    br2_st8(s1 + 0xb1, (uint8_t)v0); /* delay: sb v0,0xb1(s1) */
    if (count8c_nonzero) {
      psx_check_interrupts_at(cpu, 0x80155720u);
      cpu->pc = 0x80155720u; return;
    } else {
      psx_check_interrupts_at(cpu, 0x80155718u);
      cpu->pc = 0x80155718u; return;
    } }
}

/* ======== page_table_ptr_set (guest 0x801566D4) case pieces ========
 * Five jump-table case entries of page_table_ptr_set's (param_2,
 * param_1) table select (clean port: menu.c). Each loads the selected
 * 0x801Bxxxx table pointer into a2 (or, for 0x80156784, bounds-checks
 * a0<0x14 first) and joins the shared store tail at 0x801568E4, which
 * stays in the generated parent body. Disasm
 * generated/SLES_017.22_full_19.c br2eu_psx_alias_body_801566D4. */
