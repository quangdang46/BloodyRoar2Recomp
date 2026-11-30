#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);

/* battle_intro_fsm_tail — guest 0x80137528/0x8013752C/0x80137548,
 * the shared exit tail of battle_intro_fsm (0x80137098) / its alias body:
 *   s0 += 0x758; sw v0,4(s0); sw zero,0x801F0940/0x801F0944/0x801F0930;
 *   restore s0-s6/ra, sp += 0x38, jr ra.
 * ATOMIC clean port (was a 3-piece CPS chain): the guest has no IRQ
 * boundary between the pieces, so they collapse to plain sequential
 * blocks; the only psx_check_interrupts_at is the guest `jr $ra` resume
 * check. All state lives in cpu->gpr/guest RAM so scheduler longjmps
 * preserve it. Entry-only — no cpu->pc continuation switch (the piece
 * addrs have no clean_cps.map rows; IRQ resumes fall through to
 * generated per-block coverage). */
uint32_t battle_intro_fsm_tail(void)
{
    CPUState *c = clean_cpu_state();
    if (!c) return 0;

    c->gpr[16] = c->gpr[16] + 1880u;                /* s0 += 0x758 */
    br2_st32(c->gpr[16] + 4u, c->gpr[2]);            /* sw v0,4(s0) */
    c->gpr[2] = 0x801F0000u;                         /* v0 = 0x801F0000 */
    br2_st32(c->gpr[2] + 2368u, c->gpr[0]);          /* sw zero,0x801F0940 */
    c->gpr[2] = c->gpr[2] + 2368u;                   /* v0 += 0x940 */
    br2_st32(c->gpr[2] + 4u, c->gpr[0]);             /* sw zero,0x801F0944 */
    c->gpr[2] = 0x801F0000u;                         /* v0 = 0x801F0000 */
    br2_st32(c->gpr[2] + 2352u, c->gpr[0]);          /* sw zero,0x801F0930 */

    c->gpr[31] = br2_ld32(c->gpr[29] + 52u);         /* restore ra */
    c->gpr[22] = br2_ld32(c->gpr[29] + 48u);         /* restore s6 */
    c->gpr[21] = br2_ld32(c->gpr[29] + 44u);         /* restore s5 */
    c->gpr[20] = br2_ld32(c->gpr[29] + 40u);         /* restore s4 */
    c->gpr[19] = br2_ld32(c->gpr[29] + 36u);         /* restore s3 */
    c->gpr[18] = br2_ld32(c->gpr[29] + 32u);         /* restore s2 */
    c->gpr[17] = br2_ld32(c->gpr[29] + 28u);         /* restore s1 */
    c->gpr[16] = br2_ld32(c->gpr[29] + 24u);         /* restore s0 */
    c->gpr[29] = c->gpr[29] + 56u;                   /* delay: sp += 0x38 */
    { uint32_t _jt = c->gpr[31];                     /* jr ra */
      psx_check_interrupts_at(c, _jt);
      c->pc = _jt;
      return c->gpr[2]; }
}

/* regwin_init_68 — guest 0x80135768 (fn 692, 1 block, jr ra).
 * a0 = register-window base. v0 = 0x1000; writes a fixed 0x1000/0 word
 * pattern at a0+{0xC4..0xE0, 0x114..0x130, 0x164..0x180} then halfword
 * 0 at a0+{42,40} and (jr-ra delay slot) a0+38. Returns v0 = 0x1000.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_80135768. */
uint32_t regwin_init_68(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[2] = 4096;
    c->write_word(a0 + 196, c->gpr[2]);
    c->write_word(a0 + 200, c->gpr[0]);
    c->write_word(a0 + 204, c->gpr[2]);
    c->write_word(a0 + 208, c->gpr[0]);
    c->write_word(a0 + 212, c->gpr[2]);
    c->write_word(a0 + 216, c->gpr[0]);
    c->write_word(a0 + 220, c->gpr[0]);
    c->write_word(a0 + 224, c->gpr[0]);
    c->write_word(a0 + 276, c->gpr[2]);
    c->write_word(a0 + 280, c->gpr[0]);
    c->write_word(a0 + 284, c->gpr[2]);
    c->write_word(a0 + 288, c->gpr[0]);
    c->write_word(a0 + 292, c->gpr[2]);
    c->write_word(a0 + 296, c->gpr[0]);
    c->write_word(a0 + 300, c->gpr[0]);
    c->write_word(a0 + 304, c->gpr[0]);
    c->write_word(a0 + 356, c->gpr[2]);
    c->write_word(a0 + 360, c->gpr[0]);
    c->write_word(a0 + 364, c->gpr[2]);
    c->write_word(a0 + 368, c->gpr[0]);
    c->write_word(a0 + 372, c->gpr[2]);
    c->write_word(a0 + 376, c->gpr[0]);
    c->write_word(a0 + 380, c->gpr[0]);
    c->write_word(a0 + 384, c->gpr[0]);
    c->write_half(a0 + 42, (uint16_t)c->gpr[0]);
    c->write_half(a0 + 40, (uint16_t)c->gpr[0]);
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);   /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_40 — guest 0x80135740 (fn 691, 1 block, jr ra).
 * Byte-identical twin of regwin_init_dc: a0+{116..144} = 0x1000/0
 * pattern (middle register window), delay-slot store at +144.
 * Returns v0 = 0x1000.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_80135740. */
uint32_t regwin_init_40(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[2] = 4096;
    c->write_word(a0 + 116, c->gpr[2]);
    c->write_word(a0 + 120, c->gpr[0]);
    c->write_word(a0 + 124, c->gpr[2]);
    c->write_word(a0 + 128, c->gpr[0]);
    c->write_word(a0 + 132, c->gpr[2]);
    c->write_word(a0 + 136, c->gpr[0]);
    c->write_word(a0 + 140, c->gpr[0]);
    c->write_word(a0 + 144, c->gpr[0]);            /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_dc — guest 0x801357DC (fn 693, 1 block, jr ra).
 * Same shape as regwin_init_68 but only the middle window:
 * a0+{116..144} = 0x1000/0 alternating (7 stores + delay-slot store
 * at +144). Returns v0 = 0x1000.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_801357DC. */
uint32_t regwin_init_dc(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[2] = 4096;
    c->write_word(a0 + 116, c->gpr[2]);
    c->write_word(a0 + 120, c->gpr[0]);
    c->write_word(a0 + 124, c->gpr[2]);
    c->write_word(a0 + 128, c->gpr[0]);
    c->write_word(a0 + 132, c->gpr[2]);
    c->write_word(a0 + 136, c->gpr[0]);
    c->write_word(a0 + 140, c->gpr[0]);
    c->write_word(a0 + 144, c->gpr[0]);            /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_sh — guest 0x80135804 (fn 694, 1 block).
 * Bare `jr ra` whose delay slot is a single halfword 0 store at
 * a0+38. v0 is NOT written — preserved from caller.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_80135804. */
uint32_t regwin_init_sh(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);   /* delay slot */
    return c->gpr[2];
}

/* regwin_init_0c — guest 0x8013580C (fn 695, 1 block, jr ra).
 * First window of regwin_init_68 only: a0+{196..224} = 0x1000/0
 * pattern, halfword 0 at a0+40, delay-slot halfword 0 at a0+38.
 * Returns v0 = 0x1000.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_8013580C. */
uint32_t regwin_init_0c(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[2] = 4096;
    c->write_word(a0 + 196, c->gpr[2]);
    c->write_word(a0 + 200, c->gpr[0]);
    c->write_word(a0 + 204, c->gpr[2]);
    c->write_word(a0 + 208, c->gpr[0]);
    c->write_word(a0 + 212, c->gpr[2]);
    c->write_word(a0 + 216, c->gpr[0]);
    c->write_word(a0 + 220, c->gpr[0]);
    c->write_word(a0 + 224, c->gpr[0]);
    c->write_half(a0 + 40, (uint16_t)c->gpr[0]);
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);   /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_sh2 — guest 0x8013583C (12 bytes, 1 block, jr ra).
 * regwin_init_sh variant: halfword 0 at a0+38, jr-ra delay-slot
 * halfword 0 at a0+40. v0 preserved from caller.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_8013583C. */
uint32_t regwin_init_sh2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);
    c->write_half(a0 + 40, (uint16_t)c->gpr[0]);   /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_0c_dc — guest 0x80135848 (80 bytes, 1 block, jr ra).
 * Composite window init: v1=0x1000, v0=0xFFFFEE5A; first register
 * window a0+{196..224} = 1000/0 pattern except +224 = v0 sentinel;
 * halfword 0 at a0+38; second window a0+{116..140} = 1000/0 pattern;
 * jr-ra delay-slot word 0 at a0+144. Returns v0 = 0xFFFFEE5A.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_80135848. */
uint32_t regwin_init_0c_dc(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[3] = 4096;
    c->gpr[2] = 0xFFFFEE5Au;
    c->write_word(a0 + 196, c->gpr[3]);
    c->write_word(a0 + 200, c->gpr[0]);
    c->write_word(a0 + 204, c->gpr[3]);
    c->write_word(a0 + 208, c->gpr[0]);
    c->write_word(a0 + 212, c->gpr[3]);
    c->write_word(a0 + 216, c->gpr[0]);
    c->write_word(a0 + 220, c->gpr[0]);
    c->write_word(a0 + 224, c->gpr[2]);
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);
    c->write_word(a0 + 116, c->gpr[3]);
    c->write_word(a0 + 120, c->gpr[0]);
    c->write_word(a0 + 124, c->gpr[3]);
    c->write_word(a0 + 128, c->gpr[0]);
    c->write_word(a0 + 132, c->gpr[3]);
    c->write_word(a0 + 136, c->gpr[0]);
    c->write_word(a0 + 140, c->gpr[0]);
    c->write_word(a0 + 144, c->gpr[0]);            /* jr-ra delay slot */
    return c->gpr[2];
}

/* regwin_init_0c_114 — guest 0x80135898 (80 bytes, 1 block, jr ra).
 * Same skeleton as regwin_init_0c_dc but the second window is the
 * +{276..304} band (regwin_init_68's third window) instead of
 * +{116..144}: v1=0x1000, v0=0xFFFFEE5A; a0+{196..224} = 1000/0
 * pattern except +224 = v0 sentinel; halfword 0 at a0+38;
 * a0+{276..304} = 1000/0 pattern; jr-ra delay-slot word 0 at a0+304.
 * Returns v0 = 0xFFFFEE5A.
 * Disasm generated/SLES_017.22_full_06.c br2eu_func_80135898. */
uint32_t regwin_init_0c_114(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    CPUState *c = clean_cpu_state();
    (void)a1; (void)a2; (void)a3;
    c->gpr[3] = 4096;
    c->gpr[2] = 0xFFFFEE5Au;
    c->write_word(a0 + 196, c->gpr[3]);
    c->write_word(a0 + 200, c->gpr[0]);
    c->write_word(a0 + 204, c->gpr[3]);
    c->write_word(a0 + 208, c->gpr[0]);
    c->write_word(a0 + 212, c->gpr[3]);
    c->write_word(a0 + 216, c->gpr[0]);
    c->write_word(a0 + 220, c->gpr[0]);
    c->write_word(a0 + 224, c->gpr[2]);
    c->write_half(a0 + 38, (uint16_t)c->gpr[0]);
    c->write_word(a0 + 276, c->gpr[3]);
    c->write_word(a0 + 280, c->gpr[0]);
    c->write_word(a0 + 284, c->gpr[3]);
    c->write_word(a0 + 288, c->gpr[0]);
    c->write_word(a0 + 292, c->gpr[3]);
    c->write_word(a0 + 296, c->gpr[0]);
    c->write_word(a0 + 300, c->gpr[0]);
    c->write_word(a0 + 304, c->gpr[0]);            /* jr-ra delay slot */
    return c->gpr[2];
}
