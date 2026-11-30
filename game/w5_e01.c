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
/* w5_e01.c — clean CPS ports for five unnamed jal-target functions
 * (worktree orch-w5-e01):
 *   0x8019E600 gpu_state_patch_submit_3w
 *   0x801A0DDC cd_hw_chan_release_all
 *   0x801A2560 cd_cmd_rx_state_default
 *   0x801A2808 cd_cmd_rec_arm_extent
 *   0x801A2EC8 cd_cmd_rec_arm_op
 *
 * Each body is a faithful CPS transliteration of its generated
 * br2eu_func_* body (game/gen_cps_clean.py transform): cpu->pc
 * continuation switch + entry fallthrough, block labels + goto,
 * psx_check_interrupts_at at every yield/dispatch boundary, and
 * cpu->pc=<callee>; return tail-dispatches. Memory ops use the
 * MMIO-aware cpu->read/write accessors; named GPRs alias
 * cpu->gpr[]. Piece addrs are registered in game/clean_cps.map;
 * entry addrs in game/renames.map (except 0x801A2560 — see its
 * comment for the call_guest single-shot constraint).
 */

/* gpu_state_patch_submit_3w (guest 0x8019E600) — DI; B0 svc 0x56 (GetC0Table, live a0-a3) -> obj; p = *(obj+0x18); copy 3 words 0x801AE670..0x801AE67C -> p+0x70..; jal 0x801957F0 (gpu_state_patch_defer); EI; restore ra, jr ra.
 * Sibling of the bind.c FUN_8019E4C8/FUN_8019E55C patch-submit family. */
/* faithful CPS transliteration of br2eu_func_8019E600 (guest 0x8019e600)
 * from SLES_017.22_full_48.c. */
/* gpu_state_patch_submit_3w (guest 0x8019E600) — DI; B0 svc 0x56
 * (GetC0Table, live a0-a3) -> obj; p = *(obj+0x18); copy 3 words
 * 0x801AE670..0x801AE67C -> p+0x70..; jal 0x801957F0
 * (gpu_state_patch_defer); EI; restore ra, jr ra. Sibling of the
 * w5_e00.c cd_kobj_b56/b57_commit patch-submit family.
 *
 * Hand port of the CPS body. cpu->pc resume values: jal/jalr link
 * addrs 0x8019E610 / 0x8019E620 / 0x8019E64C / 0x8019E654 / 0x8019E65C
 * and the copy-loop block PCs 0x8019E634 (loop head) / 0x8019E64C
 * already covered — i.e. every non-entry state_of case. The copy loop
 * stays inline; pointers live in cpu->gpr. Every psx_* timing call is
 * preserved verbatim. */
void gpu_state_patch_submit_3w(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

  if (cpu->pc == 0x8019E610u) { cpu->pc = 0; goto after_critical_enter; }
  if (cpu->pc == 0x8019E620u) { cpu->pc = 0; goto after_kobj_call; }
  if (cpu->pc == 0x8019E634u) { cpu->pc = 0; goto copy_loop; }
  if (cpu->pc == 0x8019E64Cu) { cpu->pc = 0; goto patch_defer; }
  if (cpu->pc == 0x8019E654u) { cpu->pc = 0; goto critical_exit; }
  if (cpu->pc == 0x8019E65Cu) { cpu->pc = 0; goto restore_ra; }
  cpu->pc = 0;

  /* entry 0x8019E600: sw ra,0x801FEBE0; jal cpu_critical_enter (DI). */
  if (psx_slice_block(cpu, 0x8019E600u, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E600u);
  psx_cyc_step(cpu, 0x2u);
  at = 0x80200000u;  /* 0x80200000 */  /* 0x8019E600: 0x3C018020 */
  psx_cyc_step(cpu, 0x80000002u);
  cpu->write_word(at + -5216, ra);  /* 0x8019E604: 0xAC3FEBA0 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x8019E610u;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E60C: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x8018E300u);
  cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

after_critical_enter:
  /* 0x8019E610: t1=0x56, t2=0xB0; jalr t2 — kobj call B0:0x56. */
  if (psx_slice_block(cpu, 0x8019E610u, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E610u);
  psx_cyc_step(cpu, 0x201u);
  t1 = 86;  /* 0x8019E610: 0x24090056 */
  psx_cyc_step(cpu, 0x401u);
  t2 = 176;  /* 0x8019E614: 0x240A00B0 */
  psx_cyc_step(cpu, 0x80000400u);
  uint32_t jt_8019E618 = t2;  /* latch indirect target before delay slot */
  ra = 0x8019E620u;  /* jalr link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E61C: 0x00000000 */
  psx_check_interrupts_at(cpu, jt_8019E618);
  cpu->pc = jt_8019E618; return;  /* CPS jalr */

after_kobj_call:
  /* 0x8019E620: v0 = p = *(obj+0x18); src = 0x801AE670;
   * src_end = 0x801AE67C. */
  if (psx_slice_block(cpu, 0x8019E620u, 5u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E620u);
  v0 = psx_cyc_load_word(cpu, v0 + 24, 2, 0x4u);  /* 0x8019E620: 0x8C420018 */
  psx_cyc_step(cpu, 0x400u);
  t2 = 0x801AE670u;  /* src — folded lui+addiu (E624/E628) */
  psx_cyc_step(cpu, 0x400u);
  psx_cyc_step(cpu, 0x200u);
  t1 = 0x801AE67Cu;  /* src end — folded lui+addiu (E62C/E630) */
  psx_icache_fetch(cpu, 0x8019E630u);
  psx_cyc_step(cpu, 0x200u);

copy_loop:
  /* 0x8019E634: copy 3 words 0x801AE670..0x801AE67C -> p+0x70 (v0+112),
   * inline loop; bne t2,t1 with delay slot v0+=4. */
  for (;;) {
    if (psx_slice_block(cpu, 0x8019E634u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E634u);
    v1 = psx_cyc_load_word(cpu, t2, 3, 0x400u);  /* 0x8019E634: 0x8D430000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E638: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v0 + 112, v1);  /* 0x8019E63C: 0xAC430070 */
    psx_icache_fetch(cpu, 0x8019E640u);
    psx_cyc_step(cpu, 0x400u);
    t2 += 4;  /* 0x8019E640: 0x254A0004 */
    psx_cyc_step(cpu, 0x600u);
    int more = (t2 != t1);  /* bne cond, saved before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8019E648: 0x24420004 */
    if (more) {
      psx_check_interrupts_at(cpu, 0x8019E634u);
      continue;  /* inline loop — ISR resume re-enters via cpu->pc=E634 */
    }
    psx_check_interrupts_at(cpu, 0x8019E64Cu);
    break;
  }

patch_defer:
  /* 0x8019E64C: jal bios_tramp_a044 / gpu_state_patch_defer (0x801957F0). */
  if (psx_slice_block(cpu, 0x8019E64Cu, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E64Cu);
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x8019E654u;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_icache_fetch(cpu, 0x8019E650u);
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E650: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801957F0u);
  cpu->pc = 0x801957F0u; return;  /* CPS jal -> bios_tramp_a044 (0x801957F0) */

critical_exit:
  /* 0x8019E654: jal cpu_critical_exit (0x8018E310) — EI. */
  if (psx_slice_block(cpu, 0x8019E654u, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E654u);
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x8019E65Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E658: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x8018E310u);
  cpu->pc = 0x8018E310u; return;  /* CPS jal -> cpu_critical_exit (0x8018E310) */

restore_ra:
  /* 0x8019E65C: lw ra,0x801FEBE0; jr ra. */
  if (psx_slice_block(cpu, 0x8019E65Cu, 5u, 0)) return;
  psx_icache_fetch(cpu, 0x8019E65Cu);
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x80200000u;  /* 0x80200000 */  /* 0x8019E65C: 0x3C1F8020 */
  psx_icache_fetch(cpu, 0x8019E660u);
  ra = psx_cyc_load_word(cpu, ra + -5216, 31, 0x80000000u);  /* 0x8019E660: 0x8FFFEBA0 */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E664: 0x00000000 */
  psx_cyc_step(cpu, 0x80000001u);
  uint32_t jt_8019E668 = ra;  /* latch indirect target before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x8019E66C: 0x00000000 */
  psx_check_interrupts_at(cpu, jt_8019E668);
  cpu->pc = jt_8019E668; return;  /* CPS: jr $ra */
}

/* cd_hw_chan_release_all (guest 0x801A0DDC) — DI; for i=0..7 jal 0x801A11C0 (bios_tramp_b009) with a0 = *(0x8020EF70+4i) — the eight channel objects allocated by cd_hw_chan_init; EI only when the saved DI return == 1. Called by cd_block7_init (0x8019E6F0). */
/* faithful CPS transliteration of br2eu_func_801A0DDC (guest 0x801a0ddc)
 * from SLES_017.22_full_49.c. */
/* cd_hw_chan_release_all (guest 0x801A0DDC) — DI; for i=0..7 jal
 * 0x801A11C0 (bios_tramp_b009) with a0 = *(0x8020EF70+4i) — the eight
 * channel objects allocated by cd_hw_chan_init; EI only when the saved
 * DI return == 1. Called by cd_block7_init (0x8019E6F0).
 *
 * Hand port of the CPS body. Each jal is a dispatcher yield, so the
 * eight calls are eight resume labels — cpu->pc re-enters at the jal
 * link addr with s0 (the DI return) live in cpu->gpr. Block order and
 * every psx_* timing call preserved verbatim. */
void cd_hw_chan_release_all(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

  if (cpu->pc == 0x801A0DECu) { cpu->pc = 0; goto after_critical_enter; }
  if (cpu->pc == 0x801A0DFCu) { cpu->pc = 0; goto chan0_done; }
  if (cpu->pc == 0x801A0E0Cu) { cpu->pc = 0; goto chan1_done; }
  if (cpu->pc == 0x801A0E1Cu) { cpu->pc = 0; goto chan2_done; }
  if (cpu->pc == 0x801A0E2Cu) { cpu->pc = 0; goto chan3_done; }
  if (cpu->pc == 0x801A0E3Cu) { cpu->pc = 0; goto chan4_done; }
  if (cpu->pc == 0x801A0E4Cu) { cpu->pc = 0; goto chan5_done; }
  if (cpu->pc == 0x801A0E5Cu) { cpu->pc = 0; goto chan6_done; }
  if (cpu->pc == 0x801A0E6Cu) { cpu->pc = 0; goto chan7_done; }
  if (cpu->pc == 0x801A0E78u) { cpu->pc = 0; goto critical_exit; }
  if (cpu->pc == 0x801A0E80u) { cpu->pc = 0; goto epilogue; }
  cpu->pc = 0;

  /* entry 0x801A0DDC: sp-=24; sw ra,20(sp); sw s0,16(sp); jal
   * cpu_critical_enter (DI); s0 = v0 (DI return). */
  if (psx_slice_block(cpu, 0x801A0DDCu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0DDCu);
  psx_cyc_step(cpu, 0x20000000u);
  sp -= 24;  /* 0x801A0DDC: 0x27BDFFE8 */
  psx_icache_fetch(cpu, 0x801A0DE0u);
  psx_cyc_step(cpu, 0xA0000000u);
  cpu->write_word(sp + 20, ra);  /* 0x801A0DE0: 0xAFBF0014 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0DECu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x20010000u);
  cpu->write_word(sp + 16, s0);  /* 0x801A0DE8: 0xAFB00010 */
  psx_check_interrupts_at(cpu, 0x8018E300u);
  cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

after_critical_enter:
  /* 0x801A0DEC: a0 = chan[0] = *(0x8020EF70); s0 = v0 (DI return, in
   * delay slot); jal bios_tramp_b009 (0x801A11C0). */
  if (psx_slice_block(cpu, 0x801A0DECu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0DECu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0DEC: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0DF0u);
  a0 = psx_cyc_load_word(cpu, a0 + -4240, 4, 0x10u);  /* 0x801A0DF0: 0x8C84EF70 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0DFCu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x10005u);
  s0 = v0;  /* 0x801A0DF8: 0x00408021 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan0_done:
  /* 0x801A0DFC: a0 = chan[1]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0DFCu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0DFCu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0DFC: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E00u);
  a0 = psx_cyc_load_word(cpu, a0 + -4236, 4, 0x10u);  /* 0x801A0E00: 0x8C84EF74 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E0Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E08: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan1_done:
  /* 0x801A0E0C: a0 = chan[2]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E0Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E0Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E0C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E10u);
  a0 = psx_cyc_load_word(cpu, a0 + -4232, 4, 0x10u);  /* 0x801A0E10: 0x8C84EF78 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E1Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E18: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan2_done:
  /* 0x801A0E1C: a0 = chan[3]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E1Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E1Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E1C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E20u);
  a0 = psx_cyc_load_word(cpu, a0 + -4228, 4, 0x10u);  /* 0x801A0E20: 0x8C84EF7C */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E2Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E28: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan3_done:
  /* 0x801A0E2C: a0 = chan[4]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E2Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E2Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E2C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E30u);
  a0 = psx_cyc_load_word(cpu, a0 + -4224, 4, 0x10u);  /* 0x801A0E30: 0x8C84EF80 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E3Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E38: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan4_done:
  /* 0x801A0E3C: a0 = chan[5]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E3Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E3Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E3C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E40u);
  a0 = psx_cyc_load_word(cpu, a0 + -4220, 4, 0x10u);  /* 0x801A0E40: 0x8C84EF84 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E4Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E48: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan5_done:
  /* 0x801A0E4C: a0 = chan[6]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E4Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E4Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E4C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E50u);
  a0 = psx_cyc_load_word(cpu, a0 + -4216, 4, 0x10u);  /* 0x801A0E50: 0x8C84EF88 */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E5Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E58: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan6_done:
  /* 0x801A0E5C: a0 = chan[7]; jal bios_tramp_b009. */
  if (psx_slice_block(cpu, 0x801A0E5Cu, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E5Cu);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A0E5C: 0x3C048020 */
  psx_icache_fetch(cpu, 0x801A0E60u);
  a0 = psx_cyc_load_word(cpu, a0 + -4212, 4, 0x10u);  /* 0x801A0E60: 0x8C84EF8C */
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E6Cu;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E68: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x801A11C0u);
  cpu->pc = 0x801A11C0u; return;  /* CPS jal -> bios_tramp_b009 (0x801A11C0) */

chan7_done:
  /* 0x801A0E6C: v0 = 1; bne s0,v0 -> epilogue (skip EI when DI returned
   * != 1); else jal cpu_critical_exit (EI). */
  if (psx_slice_block(cpu, 0x801A0E6Cu, 3u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E6Cu);
  psx_cyc_step(cpu, 0x5u);
  v0 = 1;  /* 0x801A0E6C: 0x24020001 */
  psx_icache_fetch(cpu, 0x801A0E70u);
  psx_cyc_step(cpu, 0x10004u);
  int was_disabled = (s0 != v0);  /* bne cond, saved before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E74: 0x00000000 */
  if (was_disabled) {
    psx_check_interrupts_at(cpu, 0x801A0E80u);
    goto epilogue;
  }
  psx_check_interrupts_at(cpu, 0x801A0E78u);

critical_exit:
  /* 0x801A0E78: jal cpu_critical_exit (0x8018E310) — EI. */
  if (psx_slice_block(cpu, 0x801A0E78u, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E78u);
  psx_cyc_step(cpu, 0x80000000u);
  ra = 0x801A0E80u;  /* jal link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A0E7C: 0x00000000 */
  psx_check_interrupts_at(cpu, 0x8018E310u);
  cpu->pc = 0x8018E310u; return;  /* CPS jal -> cpu_critical_exit (0x8018E310) */

epilogue:
  /* 0x801A0E80: lw ra,20(sp); lw s0,16(sp); sp+=24; jr ra. */
  if (psx_slice_block(cpu, 0x801A0E80u, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A0E80u);
  ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801A0E80: 0x8FBF0014 */
  s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A0E84: 0x8FB00010 */
  psx_cyc_step(cpu, 0x80000001u);
  uint32_t jt_801A0E88 = ra;  /* latch indirect target before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x20000000u);
  sp += 24;  /* 0x801A0E8C: 0x27BD0018 */
  psx_check_interrupts_at(cpu, jt_801A0E88);
  cpu->pc = jt_801A0E88; return;  /* CPS: jr $ra */
}

/* cd_cmd_rx_state_default (guest 0x801A2560) — default rec[24] RX-state handler invoked by cd_cmd_state_rx when the record has no custom fn. Dispatches on rec[70] (b70): state handlers compute extent offsets (cd_extent_len 0x801A27D0 family), arm handler pairs via cd_cmd_rec_arm_extent 0x801A2808, or jalr the *(0x801BE784) notify cell. NOTE: entry addr 0x801A2560 is NOT clean-registered — clean cd_cmd_state_rx reaches it through call_guest(), which can only drive a single CPS piece; the generated entry chains into these clean continuation pieces via cpu->pc. */
/* faithful CPS transliteration of br2eu_func_801A2560 (guest 0x801a2560)
 * from SLES_017.22_full_49.c. */

/* cd_cmd_rec_arm_extent (guest 0x801A2808) — gate jalr *(*(0x801BE79C)) must return 0; then rec[73]=4, rec[70]=1, rec[20]=0x801A28F4 (mid br2eu_func_801A28DC state-commit cb), rec[24]=0x801A298C (mid br2eu_func_801A2984 rx-state cb), and the extent table rec[0]/[4]/[8] is laid out from rec[227]/rec[233] (same math family as cd_extent_len). Returns 1 on arm, 0 when the gate reports busy. Called from cd_cmd_rx_state_default state-3. */
/* faithful CPS transliteration of br2eu_func_801A2808 (guest 0x801a2808)
 * from SLES_017.22_full_49.c. */
/* cd_cmd_rec_arm_extent (guest 0x801A2808) — gate jalr
 * *(*(0x801BE79C)) must return 0; then rec[73]=4, rec[70]=1,
 * rec[20]=0x801A28F4 (mid br2eu_func_801A28DC state-commit cb),
 * rec[24]=0x801A298C (mid br2eu_func_801A2984 rx-state cb), and the
 * extent table rec[0]/[4]/[8] is laid out from rec[227]/rec[233]
 * (same math family as cd_extent_len). Returns 1 on arm, 0 when the
 * gate reports busy. Called from cd_cmd_rx_state_default state-3.
 *
 * Hand port of the CPS body. cpu->pc resume values: the branch/jal
 * block PCs 0x801A2824 / 0x801A2834 / 0x801A2848 / 0x801A2850 /
 * 0x801A2858 and the epilogue 0x801A28C8 — every non-entry state_of
 * case. s0=rec, s1=len live in cpu->gpr across yields; every psx_*
 * timing call is preserved verbatim. */
void cd_cmd_rec_arm_extent(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

  if (cpu->pc == 0x801A2824u) { cpu->pc = 0; goto rec_busy_check; }
  if (cpu->pc == 0x801A2834u) { cpu->pc = 0; goto gate_call; }
  if (cpu->pc == 0x801A2848u) { cpu->pc = 0; goto gate_done; }
  if (cpu->pc == 0x801A2850u) { cpu->pc = 0; goto arm_fail; }
  if (cpu->pc == 0x801A2858u) { cpu->pc = 0; goto arm_rec; }
  if (cpu->pc == 0x801A28C8u) { cpu->pc = 0; goto epilogue; }
  cpu->pc = 0;

  /* entry 0x801A2808: sp-=32; s0=a0(rec), s1=a1(len); save s0/s1/ra;
   * if s1==0 -> arm_fail (v0=0, epilogue). */
  if (psx_slice_block(cpu, 0x801A2808u, 7u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2808u);
  psx_cyc_step(cpu, 0x20000000u);
  sp -= 32;  /* 0x801A2808: 0x27BDFFE0 */
  psx_cyc_step(cpu, 0x20010000u);
  cpu->write_word(sp + 16, s0);  /* 0x801A280C: 0xAFB00010 */
  psx_icache_fetch(cpu, 0x801A2810u);
  psx_cyc_step(cpu, 0x10011u);
  s0 = a0;  /* 0x801A2810: 0x00808021 */
  psx_cyc_step(cpu, 0x20020000u);
  cpu->write_word(sp + 20, s1);  /* 0x801A2814: 0xAFB10014 */
  psx_cyc_step(cpu, 0x20021u);
  s1 = a1;  /* 0x801A2818: 0x00A08821 */
  psx_cyc_step(cpu, 0x20001u);
  int len_zero = (s1 == zero);  /* beqz cond, saved before delay slot */
  /* delay slot (always executes) */
  psx_icache_fetch(cpu, 0x801A2820u);
  psx_cyc_step(cpu, 0xA0000000u);
  cpu->write_word(sp + 24, ra);  /* 0x801A2820: 0xAFBF0018 */
  if (len_zero) {
    psx_check_interrupts_at(cpu, 0x801A2850u);
    goto arm_fail;
  }
  psx_check_interrupts_at(cpu, 0x801A2824u);

rec_busy_check:
  /* 0x801A2824: if *(rec+4) != 0 -> epilogue with v0=0 (busy); else
   * fall to gate_call. */
  if (psx_slice_block(cpu, 0x801A2824u, 4u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2824u);
  v0 = psx_cyc_load_word(cpu, s0 + 4, 2, 0x10000u);  /* 0x801A2824: 0x8E020004 */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A2828: 0x00000000 */
  psx_cyc_step(cpu, 0x5u);
  int rec_busy = (v0 != zero);  /* bnez cond, saved before delay slot */
  /* delay slot (always executes) */
  psx_icache_fetch(cpu, 0x801A2830u);
  psx_cyc_step(cpu, 0x5u);
  v0 = zero;  /* 0x801A2830: 0x00001021 */
  if (rec_busy) {
    psx_check_interrupts_at(cpu, 0x801A28C8u);
    goto epilogue;
  }
  psx_check_interrupts_at(cpu, 0x801A2834u);

gate_call:
  /* 0x801A2834: jalr *(*(0x801BE79C)) — busy gate; ra=0x801A2848. */
  if (psx_slice_block(cpu, 0x801A2834u, 5u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2834u);
  psx_cyc_step(cpu, 0x4u);
  v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A2834: 0x3C02801C */
  v0 = psx_cyc_load_word(cpu, v0 + -6244, 2, 0x4u);  /* 0x801A2838: 0x8C42E79C */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A283C: 0x00000000 */
  psx_icache_fetch(cpu, 0x801A2840u);
  psx_cyc_step(cpu, 0x80000004u);
  uint32_t jt_801A2840 = v0;  /* latch indirect target before delay slot */
  ra = 0x801A2848u;  /* jalr link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x1u);
  /* nop */  /* 0x801A2844: 0x00000000 */
  psx_check_interrupts_at(cpu, jt_801A2840);
  cpu->pc = jt_801A2840; return;  /* CPS jalr */

gate_done:
  /* 0x801A2848: v0 = gate result; if v0==0 -> arm_rec; else arm_fail
   * (v0=0, epilogue). */
  if (psx_slice_block(cpu, 0x801A2848u, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2848u);
  psx_cyc_step(cpu, 0x5u);
  int gate_busy = (v0 == zero);  /* beqz cond, saved before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x5u);
  v0 = 1;  /* 0x801A284C: 0x24020001 */
  if (gate_busy) {
    psx_check_interrupts_at(cpu, 0x801A2858u);
    goto arm_rec;
  }
  psx_check_interrupts_at(cpu, 0x801A2850u);

arm_fail:
  /* 0x801A2850: v0 = 0; j epilogue. */
  if (psx_slice_block(cpu, 0x801A2850u, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2850u);
  psx_cyc_step(cpu, 0x0u);
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x5u);
  v0 = zero;  /* 0x801A2854: 0x00001021 */
  psx_check_interrupts_at(cpu, 0x801A28C8u);
  goto epilogue;

arm_rec:
  /* 0x801A2858: arm the record — rec[73]=4, rec[70]=1,
   * rec[20]=0x801A28DC, rec[24]=0x801A2984; extent table from
   * rec[227]/rec[233]; rec[71]=0; returns v0=1. */
  if (psx_slice_block(cpu, 0x801A2858u, 28u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2858u);
  psx_cyc_step(cpu, 0x9u);
  v1 = 4;  /* 0x801A2858: 0x24030004 */
  psx_cyc_step(cpu, 0x20020u);
  a1 = s1 + 3;  /* 0x801A285C: 0x26250003 */
  psx_icache_fetch(cpu, 0x801A2860u);
  psx_cyc_step(cpu, 0x20u);
  a1 = (int32_t)a1 >> 2;  /* 0x801A2860: 0x00052883 */
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_byte(s0 + 73, (uint8_t)v1);  /* 0x801A2864: 0xA2030049 */
  psx_cyc_step(cpu, 0x9u);
  v1 = 1;  /* 0x801A2868: 0x24030001 */
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_byte(s0 + 70, (uint8_t)v1);  /* 0x801A286C: 0xA2030046 */
  psx_icache_fetch(cpu, 0x801A2870u);
  psx_cyc_step(cpu, 0x8u);
  v1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A2870: 0x3C03801A */
  psx_cyc_step(cpu, 0x8u);
  v1 += 10460;  /* 0x801A2874: 0x246328DC */
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_word(s0 + 20, v1);  /* 0x801A2878: 0xAE030014 */
  v1 = psx_cyc_load_byte(cpu, s0 + 227, 3, 0x10000u);  /* 0x801A287C: 0x920300E3 */
  psx_icache_fetch(cpu, 0x801A2880u);
  psx_cyc_step(cpu, 0x10u);
  a0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A2880: 0x3C04801A */
  psx_cyc_step(cpu, 0x10u);
  a0 += 10628;  /* 0x801A2884: 0x24842984 */
  psx_cyc_step(cpu, 0x10010u);
  cpu->write_word(s0 + 24, a0);  /* 0x801A2888: 0xAE040018 */
  a0 = psx_cyc_load_byte(cpu, s0 + 233, 4, 0x10000u);  /* 0x801A288C: 0x920400E9 */
  psx_icache_fetch(cpu, 0x801A2890u);
  psx_cyc_step(cpu, 0x20u);
  a1 <<= 2;  /* 0x801A2890: 0x00052880 */
  psx_cyc_step(cpu, 0x10020u);
  cpu->write_word(s0, a1);  /* 0x801A2894: 0xAE050000 */
  psx_cyc_step(cpu, 0x10001u);
  cpu->write_byte(s0 + 71, (uint8_t)zero);  /* 0x801A2898: 0xA2000047 */
  psx_cyc_step(cpu, 0x8u);
  v1++;  /* 0x801A289C: 0x24630001 */
  psx_icache_fetch(cpu, 0x801A28A0u);
  psx_cyc_step(cpu, 0x8u);
  v1 = (int32_t)v1 >> 1;  /* 0x801A28A0: 0x00031843 */
  psx_cyc_step(cpu, 0x8u);
  v1 <<= 2;  /* 0x801A28A4: 0x00031880 */
  psx_cyc_step(cpu, 0x28u);
  a1 += v1;  /* 0x801A28A8: 0x00A32821 */
  psx_cyc_step(cpu, 0x18u);
  v1 = a0 << 2;  /* 0x801A28AC: 0x00041880 */
  psx_icache_fetch(cpu, 0x801A28B0u);
  psx_cyc_step(cpu, 0x18u);
  v1 += a0;  /* 0x801A28B0: 0x00641821 */
  psx_cyc_step(cpu, 0x8u);
  v1 += 3;  /* 0x801A28B4: 0x24630003 */
  psx_cyc_step(cpu, 0x8u);
  v1 &= 0x0FFC;  /* 0x801A28B8: 0x30630FFC */
  psx_cyc_step(cpu, 0x10020u);
  cpu->write_word(s0 + 4, a1);  /* 0x801A28BC: 0xAE050004 */
  psx_icache_fetch(cpu, 0x801A28C0u);
  psx_cyc_step(cpu, 0x28u);
  a1 += v1;  /* 0x801A28C0: 0x00A32821 */
  psx_cyc_step(cpu, 0x10020u);
  cpu->write_word(s0 + 8, a1);  /* 0x801A28C4: 0xAE050008 */
  /* fall through to epilogue */

epilogue:
  /* 0x801A28C8: lw ra,24(sp); lw s1,20(sp); lw s0,16(sp); sp+=32;
   * jr ra. */
  if (psx_slice_block(cpu, 0x801A28C8u, 5u, 0)) return;
  psx_icache_fetch(cpu, 0x801A28C8u);
  ra = psx_cyc_load_word(cpu, sp + 24, 31, 0x20000000u);  /* 0x801A28C8: 0x8FBF0018 */
  s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x801A28CC: 0x8FB10014 */
  psx_icache_fetch(cpu, 0x801A28D0u);
  s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A28D0: 0x8FB00010 */
  psx_cyc_step(cpu, 0x80000001u);
  uint32_t jt_801A28D4 = ra;  /* latch indirect target before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x20000000u);
  sp += 32;  /* 0x801A28D8: 0x27BD0020 */
  psx_check_interrupts_at(cpu, jt_801A28D4);
  cpu->pc = jt_801A28D4; return;  /* CPS: jr $ra */
}

/* cd_cmd_rec_arm_op (guest 0x801A2EC8) — gate jalr *(*(0x801BE79C)) must return 0; then rec[70]=1, rec[20]=0x801A2F70 (mid br2eu_func_801A2F60), rec[24]=0x801A2FC4 (mid op_state_dispatch 0x801A2FB4), rec[81]=a1, rec[82]=a2, rec[83]=((a1&0xFF)^rec[228])==0. Returns 1 on arm, 0 when busy. Called by 0x801A1654 with a0=gate-result record, a1/a2 = byte params. */
/* faithful CPS transliteration of br2eu_func_801A2EC8 (guest 0x801a2ec8)
 * from SLES_017.22_full_49.c. */
/* cd_cmd_rec_arm_op (guest 0x801A2EC8) — gate jalr
 * *(*(0x801BE79C)) must return 0; then rec[70]=1,
 * rec[20]=0x801A2F70 (mid br2eu_func_801A2F60), rec[24]=0x801A2FC4
 * (mid op_state_dispatch 0x801A2FB4), rec[81]=a1, rec[82]=a2,
 * rec[83]=((a1&0xFF)^rec[228])==0. Returns 1 on arm, 0 when busy.
 * Called by 0x801A1654 with a0=gate-result record, a1/a2 = byte
 * params.
 *
 * Hand port of the CPS body. cpu->pc resume values: jalr link
 * 0x801A2EFC and branch block PCs 0x801A2F04 / 0x801A2F44 — every
 * non-entry state_of case. s0=rec, s1=a1, s2=a2, s3=a1 live in
 * cpu->gpr across yields; every psx_* timing call is preserved
 * verbatim. */
void cd_cmd_rec_arm_op(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

  if (cpu->pc == 0x801A2EFCu) { cpu->pc = 0; goto gate_done; }
  if (cpu->pc == 0x801A2F04u) { cpu->pc = 0; goto arm_rec; }
  if (cpu->pc == 0x801A2F44u) { cpu->pc = 0; goto epilogue; }
  cpu->pc = 0;

  /* entry 0x801A2EC8: sp-=40; s0=a0(rec), s1=a1, s2=a2; s3=s1 (delay
   * slot); jalr *(*(0x801BE79C)) gate; ra=0x801A2EFC. */
  if (psx_slice_block(cpu, 0x801A2EC8u, 13u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2EC8u);
  psx_cyc_step(cpu, 0x20000000u);
  sp -= 40;  /* 0x801A2EC8: 0x27BDFFD8 */
  psx_cyc_step(cpu, 0x20010000u);
  cpu->write_word(sp + 16, s0);  /* 0x801A2ECC: 0xAFB00010 */
  psx_icache_fetch(cpu, 0x801A2ED0u);
  psx_cyc_step(cpu, 0x10011u);
  s0 = a0;  /* 0x801A2ED0: 0x00808021 */
  psx_cyc_step(cpu, 0x20020000u);
  cpu->write_word(sp + 20, s1);  /* 0x801A2ED4: 0xAFB10014 */
  psx_cyc_step(cpu, 0x20021u);
  s1 = a1;  /* 0x801A2ED8: 0x00A08821 */
  psx_cyc_step(cpu, 0x20040000u);
  cpu->write_word(sp + 24, s2);  /* 0x801A2EDC: 0xAFB20018 */
  psx_icache_fetch(cpu, 0x801A2EE0u);
  psx_cyc_step(cpu, 0x40041u);
  s2 = a2;  /* 0x801A2EE0: 0x00C09021 */
  psx_cyc_step(cpu, 0x20080000u);
  cpu->write_word(sp + 28, s3);  /* 0x801A2EE4: 0xAFB3001C */
  psx_cyc_step(cpu, 0x4u);
  v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A2EE8: 0x3C02801C */
  v0 = psx_cyc_load_word(cpu, v0 + -6244, 2, 0x4u);  /* 0x801A2EEC: 0x8C42E79C */
  psx_icache_fetch(cpu, 0x801A2EF0u);
  psx_cyc_step(cpu, 0xA0000000u);
  cpu->write_word(sp + 32, ra);  /* 0x801A2EF0: 0xAFBF0020 */
  psx_cyc_step(cpu, 0x80000004u);
  uint32_t jt_801A2EF4 = v0;  /* latch indirect target before delay slot */
  ra = 0x801A2EFCu;  /* jalr link before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0xA0001u);
  s3 = s1;  /* 0x801A2EF8: 0x02209821 */
  psx_check_interrupts_at(cpu, jt_801A2EF4);
  cpu->pc = jt_801A2EF4; return;  /* CPS jalr */

gate_done:
  /* 0x801A2EFC: v0 = gate result; if v0!=0 -> epilogue with v0=0
   * (busy); else fall to arm_rec. */
  if (psx_slice_block(cpu, 0x801A2EFCu, 2u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2EFCu);
  psx_cyc_step(cpu, 0x5u);
  int gate_busy = (v0 != zero);  /* bnez cond, saved before delay slot */
  /* delay slot (always executes) */
  psx_icache_fetch(cpu, 0x801A2F00u);
  psx_cyc_step(cpu, 0x5u);
  v0 = zero;  /* 0x801A2F00: 0x00001021 */
  if (gate_busy) {
    psx_check_interrupts_at(cpu, 0x801A2F44u);
    goto epilogue;
  }
  psx_check_interrupts_at(cpu, 0x801A2F04u);

arm_rec:
  /* 0x801A2F04: arm the record — v0=1; rec[70]=1,
   * rec[20]=0x801A2F60, rec[24]=0x801A2FB4; rec[81]=s1, rec[82]=s2,
   * rec[83]=((s3&0xFF)^rec[228])==0. */
  if (psx_slice_block(cpu, 0x801A2F04u, 16u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2F04u);
  psx_cyc_step(cpu, 0x5u);
  v0 = 1;  /* 0x801A2F04: 0x24020001 */
  a0 = psx_cyc_load_byte(cpu, s0 + 228, 4, 0x10000u);  /* 0x801A2F08: 0x920400E4 */
  psx_cyc_step(cpu, 0x9u);
  v1 = 1;  /* 0x801A2F0C: 0x24030001 */
  psx_icache_fetch(cpu, 0x801A2F10u);
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_byte(s0 + 70, (uint8_t)v1);  /* 0x801A2F10: 0xA2030046 */
  psx_cyc_step(cpu, 0x8u);
  v1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A2F14: 0x3C03801A */
  psx_cyc_step(cpu, 0x8u);
  v1 += 12128;  /* 0x801A2F18: 0x24632F60 */
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_word(s0 + 20, v1);  /* 0x801A2F1C: 0xAE030014 */
  psx_icache_fetch(cpu, 0x801A2F20u);
  psx_cyc_step(cpu, 0x8u);
  v1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A2F20: 0x3C03801A */
  psx_cyc_step(cpu, 0x8u);
  v1 += 12212;  /* 0x801A2F24: 0x24632FB4 */
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_word(s0 + 24, v1);  /* 0x801A2F28: 0xAE030018 */
  psx_cyc_step(cpu, 0x80008u);
  v1 = s3 & 0x00FF;  /* 0x801A2F2C: 0x326300FF */
  psx_icache_fetch(cpu, 0x801A2F30u);
  psx_cyc_step(cpu, 0x30000u);
  cpu->write_byte(s0 + 81, (uint8_t)s1);  /* 0x801A2F30: 0xA2110051 */
  psx_cyc_step(cpu, 0x50000u);
  cpu->write_byte(s0 + 82, (uint8_t)s2);  /* 0x801A2F34: 0xA2120052 */
  psx_cyc_step(cpu, 0x18u);
  v1 ^= a0;  /* 0x801A2F38: 0x00641826 */
  psx_cyc_step(cpu, 0x8u);
  v1 = v1 < (uint32_t)1;  /* 0x801A2F3C: 0x2C630001 */
  psx_icache_fetch(cpu, 0x801A2F40u);
  psx_cyc_step(cpu, 0x10008u);
  cpu->write_byte(s0 + 83, (uint8_t)v1);  /* 0x801A2F40: 0xA2030053 */
  /* fall through to epilogue */

epilogue:
  /* 0x801A2F44: lw ra,32(sp); lw s3,28(sp); lw s2,24(sp); lw s1,20(sp);
   * lw s0,16(sp); sp+=40; jr ra. */
  if (psx_slice_block(cpu, 0x801A2F44u, 7u, 0)) return;
  psx_icache_fetch(cpu, 0x801A2F44u);
  ra = psx_cyc_load_word(cpu, sp + 32, 31, 0x20000000u);  /* 0x801A2F44: 0x8FBF0020 */
  s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x801A2F48: 0x8FB3001C */
  s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x801A2F4C: 0x8FB20018 */
  psx_icache_fetch(cpu, 0x801A2F50u);
  s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x801A2F50: 0x8FB10014 */
  s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A2F54: 0x8FB00010 */
  psx_cyc_step(cpu, 0x80000001u);
  uint32_t jt_801A2F58 = ra;  /* latch indirect target before delay slot */
  /* delay slot (always executes) */
  psx_cyc_step(cpu, 0x20000000u);
  sp += 40;  /* 0x801A2F5C: 0x27BD0028 */
  psx_check_interrupts_at(cpu, jt_801A2F58);
  cpu->pc = jt_801A2F58; return;  /* CPS: jr $ra */
}
