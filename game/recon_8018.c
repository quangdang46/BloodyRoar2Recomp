/* recon_8018.c — guest 0x8018-band clean CPS ports.
 *
 * sprintf_core_engine_cps (guest 0x8018EF6C, 121 blocks / 2164B):
 * timing-faithful clean CPS port of cpst_8018ef6c — the sprintf core
 * engine transliteration relocated verbatim from game/cd_irq_probe.c.
 * Every psx_cyc_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at hook kept; cpu->pc resume-switch (121 piece
 * entries incl. the mid-piece aliases used by gfx_emit_p07/p08) and
 * CPS jal tail-dispatch contract preserved. fnmap routes guest
 * 0x8018EF6C -> sprintf_core_engine (gfx_emit_p07.c) -> this body;
 * sprintf_core_engine_piece_* aliases resume via the same pc-switch.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern int  psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);
extern void psx_restore_state_escape(void);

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

void sprintf_core_engine_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8018EF6C, Size: 2164 bytes, Blocks: 121 */
  if (cpu->pc == 0x8018F68Cu) { cpu->pc = 0; goto b_8018f68c; }
  if (cpu->pc == 0x8018F6A0u) { cpu->pc = 0; goto b_8018f6a0; }
  if (cpu->pc == 0x8018F75Cu) { cpu->pc = 0; goto b_8018f75c; }
  if (cpu->pc == 0x8018EFB0u) { cpu->pc = 0; goto b_8018efb0; }
  if (cpu->pc == 0x8018EFC0u) { cpu->pc = 0; goto b_8018efc0; }
  if (cpu->pc == 0x8018EFC8u) { cpu->pc = 0; goto b_8018efc8; }
  if (cpu->pc == 0x8018EFF0u) { cpu->pc = 0; goto b_8018eff0; }
  if (cpu->pc == 0x8018F010u) { cpu->pc = 0; goto b_8018f010; }
  if (cpu->pc == 0x8018F024u) { cpu->pc = 0; goto b_8018f024; }
  if (cpu->pc == 0x8018F02Cu) { cpu->pc = 0; goto b_8018f02c; }
  if (cpu->pc == 0x8018F040u) { cpu->pc = 0; goto b_8018f040; }
  if (cpu->pc == 0x8018F048u) { cpu->pc = 0; goto b_8018f048; }
  if (cpu->pc == 0x8018F050u) { cpu->pc = 0; goto b_8018f050; }
  if (cpu->pc == 0x8018F058u) { cpu->pc = 0; goto b_8018f058; }
  if (cpu->pc == 0x8018F06Cu) { cpu->pc = 0; goto b_8018f06c; }
  if (cpu->pc == 0x8018F074u) { cpu->pc = 0; goto b_8018f074; }
  if (cpu->pc == 0x8018F088u) { cpu->pc = 0; goto b_8018f088; }
  if (cpu->pc == 0x8018F090u) { cpu->pc = 0; goto b_8018f090; }
  if (cpu->pc == 0x8018F0ACu) { cpu->pc = 0; goto b_8018f0ac; }
  if (cpu->pc == 0x8018F0C0u) { cpu->pc = 0; goto b_8018f0c0; }
  if (cpu->pc == 0x8018F0D4u) { cpu->pc = 0; goto b_8018f0d4; }
  if (cpu->pc == 0x8018F110u) { cpu->pc = 0; goto b_8018f110; }
  if (cpu->pc == 0x8018F11Cu) { cpu->pc = 0; goto b_8018f11c; }
  if (cpu->pc == 0x8018F124u) { cpu->pc = 0; goto b_8018f124; }
  if (cpu->pc == 0x8018F144u) { cpu->pc = 0; goto b_8018f144; }
  if (cpu->pc == 0x8018F170u) { cpu->pc = 0; goto b_8018f170; }
  if (cpu->pc == 0x8018F1ACu) { cpu->pc = 0; goto b_8018f1ac; }
  if (cpu->pc == 0x8018F1B8u) { cpu->pc = 0; goto b_8018f1b8; }
  if (cpu->pc == 0x8018F1C8u) { cpu->pc = 0; goto b_8018f1c8; }
  if (cpu->pc == 0x8018F1D8u) { cpu->pc = 0; goto b_8018f1d8; }
  if (cpu->pc == 0x8018F1ECu) { cpu->pc = 0; goto b_8018f1ec; }
  if (cpu->pc == 0x8018F1F8u) { cpu->pc = 0; goto b_8018f1f8; }
  if (cpu->pc == 0x8018F1FCu) { cpu->pc = 0; goto b_8018f1fc; }
  if (cpu->pc == 0x8018F208u) { cpu->pc = 0; goto b_8018f208; }
  if (cpu->pc == 0x8018F220u) { cpu->pc = 0; goto b_8018f220; }
  if (cpu->pc == 0x8018F22Cu) { cpu->pc = 0; goto b_8018f22c; }
  if (cpu->pc == 0x8018F238u) { cpu->pc = 0; goto b_8018f238; }
  if (cpu->pc == 0x8018F244u) { cpu->pc = 0; goto b_8018f244; }
  if (cpu->pc == 0x8018F264u) { cpu->pc = 0; goto b_8018f264; }
  if (cpu->pc == 0x8018F290u) { cpu->pc = 0; goto b_8018f290; }
  if (cpu->pc == 0x8018F294u) { cpu->pc = 0; goto b_8018f294; }
  if (cpu->pc == 0x8018F29Cu) { cpu->pc = 0; goto b_8018f29c; }
  if (cpu->pc == 0x8018F2A8u) { cpu->pc = 0; goto b_8018f2a8; }
  if (cpu->pc == 0x8018F2B4u) { cpu->pc = 0; goto b_8018f2b4; }
  if (cpu->pc == 0x8018F2BCu) { cpu->pc = 0; goto b_8018f2bc; }
  if (cpu->pc == 0x8018F2E8u) { cpu->pc = 0; goto b_8018f2e8; }
  if (cpu->pc == 0x8018F2ECu) { cpu->pc = 0; goto b_8018f2ec; }
  if (cpu->pc == 0x8018F2F0u) { cpu->pc = 0; goto b_8018f2f0; }
  if (cpu->pc == 0x8018F308u) { cpu->pc = 0; goto b_8018f308; }
  if (cpu->pc == 0x8018F314u) { cpu->pc = 0; goto b_8018f314; }
  if (cpu->pc == 0x8018F328u) { cpu->pc = 0; goto b_8018f328; }
  if (cpu->pc == 0x8018F330u) { cpu->pc = 0; goto b_8018f330; }
  if (cpu->pc == 0x8018F340u) { cpu->pc = 0; goto b_8018f340; }
  if (cpu->pc == 0x8018F344u) { cpu->pc = 0; goto b_8018f344; }
  if (cpu->pc == 0x8018F34Cu) { cpu->pc = 0; goto b_8018f34c; }
  if (cpu->pc == 0x8018F354u) { cpu->pc = 0; goto b_8018f354; }
  if (cpu->pc == 0x8018F388u) { cpu->pc = 0; goto b_8018f388; }
  if (cpu->pc == 0x8018F39Cu) { cpu->pc = 0; goto b_8018f39c; }
  if (cpu->pc == 0x8018F3A0u) { cpu->pc = 0; goto b_8018f3a0; }
  if (cpu->pc == 0x8018F3B8u) { cpu->pc = 0; goto b_8018f3b8; }
  if (cpu->pc == 0x8018F3BCu) { cpu->pc = 0; goto b_8018f3bc; }
  if (cpu->pc == 0x8018F3CCu) { cpu->pc = 0; goto b_8018f3cc; }
  if (cpu->pc == 0x8018F3DCu) { cpu->pc = 0; goto b_8018f3dc; }
  if (cpu->pc == 0x8018F408u) { cpu->pc = 0; goto b_8018f408; }
  if (cpu->pc == 0x8018F40Cu) { cpu->pc = 0; goto b_8018f40c; }
  if (cpu->pc == 0x8018F418u) { cpu->pc = 0; goto b_8018f418; }
  if (cpu->pc == 0x8018F424u) { cpu->pc = 0; goto b_8018f424; }
  if (cpu->pc == 0x8018F430u) { cpu->pc = 0; goto b_8018f430; }
  if (cpu->pc == 0x8018F440u) { cpu->pc = 0; goto b_8018f440; }
  if (cpu->pc == 0x8018F444u) { cpu->pc = 0; goto b_8018f444; }
  if (cpu->pc == 0x8018F44Cu) { cpu->pc = 0; goto b_8018f44c; }
  if (cpu->pc == 0x8018F468u) { cpu->pc = 0; goto b_8018f468; }
  if (cpu->pc == 0x8018F480u) { cpu->pc = 0; goto b_8018f480; }
  if (cpu->pc == 0x8018F488u) { cpu->pc = 0; goto b_8018f488; }
  if (cpu->pc == 0x8018F498u) { cpu->pc = 0; goto b_8018f498; }
  if (cpu->pc == 0x8018F4A4u) { cpu->pc = 0; goto b_8018f4a4; }
  if (cpu->pc == 0x8018F4B8u) { cpu->pc = 0; goto b_8018f4b8; }
  if (cpu->pc == 0x8018F4BCu) { cpu->pc = 0; goto b_8018f4bc; }
  if (cpu->pc == 0x8018F4D4u) { cpu->pc = 0; goto b_8018f4d4; }
  if (cpu->pc == 0x8018F4DCu) { cpu->pc = 0; goto b_8018f4dc; }
  if (cpu->pc == 0x8018F4FCu) { cpu->pc = 0; goto b_8018f4fc; }
  if (cpu->pc == 0x8018F504u) { cpu->pc = 0; goto b_8018f504; }
  if (cpu->pc == 0x8018F530u) { cpu->pc = 0; goto b_8018f530; }
  if (cpu->pc == 0x8018F534u) { cpu->pc = 0; goto b_8018f534; }
  if (cpu->pc == 0x8018F540u) { cpu->pc = 0; goto b_8018f540; }
  if (cpu->pc == 0x8018F54Cu) { cpu->pc = 0; goto b_8018f54c; }
  if (cpu->pc == 0x8018F55Cu) { cpu->pc = 0; goto b_8018f55c; }
  if (cpu->pc == 0x8018F564u) { cpu->pc = 0; goto b_8018f564; }
  if (cpu->pc == 0x8018F574u) { cpu->pc = 0; goto b_8018f574; }
  if (cpu->pc == 0x8018F578u) { cpu->pc = 0; goto b_8018f578; }
  if (cpu->pc == 0x8018F580u) { cpu->pc = 0; goto b_8018f580; }
  if (cpu->pc == 0x8018F5A0u) { cpu->pc = 0; goto b_8018f5a0; }
  if (cpu->pc == 0x8018F5B4u) { cpu->pc = 0; goto b_8018f5b4; }
  if (cpu->pc == 0x8018F5BCu) { cpu->pc = 0; goto b_8018f5bc; }
  if (cpu->pc == 0x8018F5D4u) { cpu->pc = 0; goto b_8018f5d4; }
  if (cpu->pc == 0x8018F5D8u) { cpu->pc = 0; goto b_8018f5d8; }
  if (cpu->pc == 0x8018F5F0u) { cpu->pc = 0; goto b_8018f5f0; }
  if (cpu->pc == 0x8018F608u) { cpu->pc = 0; goto b_8018f608; }
  if (cpu->pc == 0x8018F628u) { cpu->pc = 0; goto b_8018f628; }
  if (cpu->pc == 0x8018F64Cu) { cpu->pc = 0; goto b_8018f64c; }
  if (cpu->pc == 0x8018F65Cu) { cpu->pc = 0; goto b_8018f65c; }
  if (cpu->pc == 0x8018F670u) { cpu->pc = 0; goto b_8018f670; }
  if (cpu->pc == 0x8018F678u) { cpu->pc = 0; goto b_8018f678; }
  if (cpu->pc == 0x8018F684u) { cpu->pc = 0; goto b_8018f684; }
  if (cpu->pc == 0x8018F694u) { cpu->pc = 0; goto b_8018f694; }
  if (cpu->pc == 0x8018F6A8u) { cpu->pc = 0; goto b_8018f6a8; }
  if (cpu->pc == 0x8018F6B4u) { cpu->pc = 0; goto b_8018f6b4; }
  if (cpu->pc == 0x8018F6D8u) { cpu->pc = 0; goto b_8018f6d8; }
  if (cpu->pc == 0x8018F6E0u) { cpu->pc = 0; goto b_8018f6e0; }
  if (cpu->pc == 0x8018F6E8u) { cpu->pc = 0; goto b_8018f6e8; }
  if (cpu->pc == 0x8018F6F4u) { cpu->pc = 0; goto b_8018f6f4; }
  if (cpu->pc == 0x8018F700u) { cpu->pc = 0; goto b_8018f700; }
  if (cpu->pc == 0x8018F714u) { cpu->pc = 0; goto b_8018f714; }
  if (cpu->pc == 0x8018F728u) { cpu->pc = 0; goto b_8018f728; }
  if (cpu->pc == 0x8018F74Cu) { cpu->pc = 0; goto b_8018f74c; }
  if (cpu->pc == 0x8018F750u) { cpu->pc = 0; goto b_8018f750; }
  if (cpu->pc == 0x8018F754u) { cpu->pc = 0; goto b_8018f754; }
  if (cpu->pc == 0x8018F770u) { cpu->pc = 0; goto b_8018f770; }
  if (cpu->pc == 0x8018F78Cu) { cpu->pc = 0; goto b_8018f78c; }
  if (cpu->pc == 0x8018F7ACu) { cpu->pc = 0; goto b_8018f7ac; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x8018EF6Cu, 17u, 0)) return;
    psx_icache_fetch(cpu, 0x8018EF6Cu);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 584;  /* 0x8018EF6C: 0x27BDFDB8 */
    psx_icache_fetch(cpu, 0x8018EF70u);
    psx_cyc_step(cpu, 0x20080000u);
    cpu->write_word(sp + 564, s3);  /* 0x8018EF70: 0xAFB30234 */
    psx_cyc_step(cpu, 0x80011u);
    s3 = a0;  /* 0x8018EF74: 0x00809821 */
    psx_cyc_step(cpu, 0x20000004u);
    v0 = sp + 592;  /* 0x8018EF78: 0x27A20250 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 580, ra);  /* 0x8018EF7C: 0xAFBF0244 */
    psx_icache_fetch(cpu, 0x8018EF80u);
    psx_cyc_step(cpu, 0x20400000u);
    cpu->write_word(sp + 576, s6);  /* 0x8018EF80: 0xAFB60240 */
    psx_cyc_step(cpu, 0x20200000u);
    cpu->write_word(sp + 572, s5);  /* 0x8018EF84: 0xAFB5023C */
    psx_cyc_step(cpu, 0x20100000u);
    cpu->write_word(sp + 568, s4);  /* 0x8018EF88: 0xAFB40238 */
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 560, s2);  /* 0x8018EF8C: 0xAFB20230 */
    psx_icache_fetch(cpu, 0x8018EF90u);
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 556, s1);  /* 0x8018EF90: 0xAFB1022C */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 552, s0);  /* 0x8018EF94: 0xAFB00228 */
    psx_cyc_step(cpu, 0x20000020u);
    cpu->write_word(sp + 588, a1);  /* 0x8018EF98: 0xAFA5024C */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018EF9C: 0xAFA20220 */
    psx_icache_fetch(cpu, 0x8018EFA0u);
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, a1, 5, 0x20u);  /* 0x8018EFA0: 0x80A50000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018EFA4: 0x00000000 */
    psx_cyc_step(cpu, 0x21u);
    int fmt_is_nul = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40001u);
    s2 = zero;  /* 0x8018EFAC: 0x00009021 */
    if (fmt_is_nul) {
        psx_check_interrupts_at(cpu, 0x8018F7ACu);
        goto b_8018f7ac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018EFB0u);
    }
    goto b_8018efb0;

     b_8018efb0:
    if (psx_slice_block(cpu, 0x8018EFB0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018EFB0u);
    psx_cyc_step(cpu, 0x200001u);
    s5 = 45;  /* 0x8018EFB0: 0x2415002D */
    psx_cyc_step(cpu, 0x400001u);
    s6 = 43;  /* 0x8018EFB4: 0x2416002B */
    psx_cyc_step(cpu, 0x100001u);
    s4 = 32;  /* 0x8018EFB8: 0x24140020 */
    psx_cyc_step(cpu, 0x5u);
    v0 = 37;  /* 0x8018EFBC: 0x24020025 */
    /* fall through to block_8018EFC0 */
    goto b_8018efc0;

     b_8018efc0:
    if (psx_slice_block(cpu, 0x8018EFC0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018EFC0u);
    psx_cyc_step(cpu, 0x24u);
    int ch_ne_pct = (a1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xC0004u);
    v0 = s3 + s2;  /* 0x8018EFC4: 0x02721021 */
    if (ch_ne_pct) {
        psx_check_interrupts_at(cpu, 0x8018F6F4u);
        goto b_8018f6f4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018EFC8u);
    }
    goto b_8018efc8;

     b_8018efc8:
    if (psx_slice_block(cpu, 0x8018EFC8u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x8018EFC8u);
    psx_cyc_step(cpu, 0x20u);
    a1 = 0x801B0000u;  /* 0x801B0000 */  /* 0x8018EFC8: 0x3C05801B */
    psx_cyc_step(cpu, 0x20u);
    a1 += 26528;  /* 0x8018EFCC: 0x24A567A0 */
    psx_icache_fetch(cpu, 0x8018EFD0u);
    v0 = psx_cyc_load_word(cpu, a1, 2, 0x20u);  /* 0x8018EFD0: 0x8CA20000 */
    v1 = psx_cyc_load_word(cpu, a1 + 4, 3, 0x20u);  /* 0x8018EFD4: 0x8CA30004 */
    a0 = psx_cyc_load_word(cpu, a1 + 8, 4, 0x20u);  /* 0x8018EFD8: 0x8CA40008 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018EFDC: 0xAFA20210 */
    psx_icache_fetch(cpu, 0x8018EFE0u);
    psx_cyc_step(cpu, 0x20000008u);
    cpu->write_word(sp + 532, v1);  /* 0x8018EFE0: 0xAFA30214 */
    psx_cyc_step(cpu, 0x20000010u);
    cpu->write_word(sp + 536, a0);  /* 0x8018EFE4: 0xAFA40218 */
    psx_cyc_step(cpu, 0x11u);
    a0 = 35;  /* 0x8018EFE8: 0x24040023 */
    psx_cyc_step(cpu, 0x9u);
    v1 = 48;  /* 0x8018EFEC: 0x24030030 */
    /* fall through to block_8018EFF0 */
    goto b_8018eff0;

     b_8018eff0:
    if (psx_slice_block(cpu, 0x8018EFF0u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018EFF0u);
    a2 = psx_cyc_load_word(cpu, sp + 588, 6, 0x20000000u);  /* 0x8018EFF0: 0x8FA6024C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018EFF4: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);
    v0 = a2 + 1;  /* 0x8018EFF8: 0x24C20001 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018EFFC: 0xAFA2024C */
    psx_icache_fetch(cpu, 0x8018F000u);
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, a2 + 1, 5, 0x40u);  /* 0x8018F000: 0x80C50001 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F004: 0x00000000 */
    psx_cyc_step(cpu, 0x200020u);
    int ch_ne_minus = (a1 != s5);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F00C: 0x00000000 */
    if (ch_ne_minus) {
        psx_check_interrupts_at(cpu, 0x8018F024u);
        goto b_8018f024;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F010u);
    }
    goto b_8018f010;

     b_8018f010:
    if (psx_slice_block(cpu, 0x8018F010u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F010u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F010: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F014: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0001;  /* 0x8018F018: 0x34420001 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F020u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F020: 0xAFA20210 */
    psx_check_interrupts_at(cpu, 0x8018EFF0u);
    goto b_8018eff0;  /* j */

     b_8018f024:
    if (psx_slice_block(cpu, 0x8018F024u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F024u);
    psx_cyc_step(cpu, 0x400020u);
    int ch_ne_plus = (a1 != s6);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F028: 0x00000000 */
    if (ch_ne_plus) {
        psx_check_interrupts_at(cpu, 0x8018F040u);
        goto b_8018f040;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F02Cu);
    }
    goto b_8018f02c;

     b_8018f02c:
    if (psx_slice_block(cpu, 0x8018F02Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F02Cu);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F02C: 0x8FA20210 */
    psx_icache_fetch(cpu, 0x8018F030u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F030: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0002;  /* 0x8018F034: 0x34420002 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F03C: 0xAFA20210 */
    psx_check_interrupts_at(cpu, 0x8018EFF0u);
    goto b_8018eff0;  /* j */

     b_8018f040:
    if (psx_slice_block(cpu, 0x8018F040u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F040u);
    psx_cyc_step(cpu, 0x100020u);
    int ch_ne_space = (a1 != s4);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F044: 0x00000000 */
    if (ch_ne_space) {
        psx_check_interrupts_at(cpu, 0x8018F050u);
        goto b_8018f050;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F048u);
    }
    goto b_8018f048;

     b_8018f048:
    if (psx_slice_block(cpu, 0x8018F048u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F048u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);
    cpu->write_byte(sp + 529, (uint8_t)a1);  /* 0x8018F04C: 0xA3A50211 */
    psx_check_interrupts_at(cpu, 0x8018EFF0u);
    goto b_8018eff0;  /* j */

     b_8018f050:
    if (psx_slice_block(cpu, 0x8018F050u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F050u);
    psx_cyc_step(cpu, 0x30u);
    int ch_ne_hash = (a1 != a0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F054: 0x00000000 */
    if (ch_ne_hash) {
        psx_check_interrupts_at(cpu, 0x8018F06Cu);
        goto b_8018f06c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F058u);
    }
    goto b_8018f058;

     b_8018f058:
    if (psx_slice_block(cpu, 0x8018F058u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F058u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F058: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F05C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F060u);
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0004;  /* 0x8018F060: 0x34420004 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F068: 0xAFA20210 */
    psx_check_interrupts_at(cpu, 0x8018EFF0u);
    goto b_8018eff0;  /* j */

     b_8018f06c:
    if (psx_slice_block(cpu, 0x8018F06Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F06Cu);
    psx_cyc_step(cpu, 0x28u);
    int ch_ne_zero = (a1 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F070u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 42;  /* 0x8018F070: 0x2402002A */
    if (ch_ne_zero) {
        psx_check_interrupts_at(cpu, 0x8018F088u);
        goto b_8018f088;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F074u);
    }
    goto b_8018f074;

     b_8018f074:
    if (psx_slice_block(cpu, 0x8018F074u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F074u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F074: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F078: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0008;  /* 0x8018F07C: 0x34420008 */
    psx_icache_fetch(cpu, 0x8018F080u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F084: 0xAFA20210 */
    psx_check_interrupts_at(cpu, 0x8018EFF0u);
    goto b_8018eff0;  /* j */

     b_8018f088:
    if (psx_slice_block(cpu, 0x8018F088u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F088u);
    psx_cyc_step(cpu, 0x24u);
    int ch_ne_star = (a1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x24u);
    v0 = a1 + -48;  /* 0x8018F08C: 0x24A2FFD0 */
    if (ch_ne_star) {
        psx_check_interrupts_at(cpu, 0x8018F110u);
        goto b_8018f110;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F090u);
    }
    goto b_8018f090;

     b_8018f090:
    if (psx_slice_block(cpu, 0x8018F090u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F090u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F090: 0x8FA20220 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F094: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8018F098: 0x8C440000 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F09C: 0x24420004 */
    psx_icache_fetch(cpu, 0x8018F0A0u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F0A0: 0xAFA20220 */
    psx_cyc_step(cpu, 0x10u);
    int arg_ge_0 = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000010u);
    cpu->write_word(sp + 532, a0);  /* 0x8018F0A8: 0xAFA40214 */
    if (arg_ge_0) {
        psx_check_interrupts_at(cpu, 0x8018F0C0u);
        goto b_8018f0c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F0ACu);
    }
    goto b_8018f0ac;

     b_8018f0ac:
    if (psx_slice_block(cpu, 0x8018F0ACu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F0ACu);
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F0AC: 0x8FA30210 */
    psx_icache_fetch(cpu, 0x8018F0B0u);
    psx_cyc_step(cpu, 0x15u);
    v0 = zero - a0;  /* 0x8018F0B0: 0x00041023 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 532, v0);  /* 0x8018F0B4: 0xAFA20214 */
    psx_cyc_step(cpu, 0x8u);
    v1 |= 0x0001;  /* 0x8018F0B8: 0x34630001 */
    psx_cyc_step(cpu, 0x20000008u);
    cpu->write_word(sp + 528, v1);  /* 0x8018F0BC: 0xAFA30210 */
    /* fall through to block_8018F0C0 */
    goto b_8018f0c0;

     b_8018f0c0:
    if (psx_slice_block(cpu, 0x8018F0C0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F0C0u);
    psx_cyc_step(cpu, 0x44u);
    v0 = a2 + 2;  /* 0x8018F0C0: 0x24C20002 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F0C4: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, a2 + 2, 5, 0x40u);  /* 0x8018F0C8: 0x80C50002 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F0D0u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 46;  /* 0x8018F0D0: 0x2402002E */
    psx_check_interrupts_at(cpu, 0x8018F11Cu);
    goto b_8018f11c;  /* j */

     b_8018f0d4:
    if (psx_slice_block(cpu, 0x8018F0D4u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F0D4u);
    v1 = psx_cyc_load_word(cpu, sp + 532, 3, 0x20000000u);  /* 0x8018F0D4: 0x8FA30214 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F0D8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 << 2;  /* 0x8018F0DC: 0x00031080 */
    psx_icache_fetch(cpu, 0x8018F0E0u);
    psx_cyc_step(cpu, 0xCu);
    v0 += v1;  /* 0x8018F0E0: 0x00431021 */
    psx_cyc_step(cpu, 0x4u);
    v0 <<= 1;  /* 0x8018F0E4: 0x00021040 */
    psx_cyc_step(cpu, 0x4u);
    v0 -= 48;  /* 0x8018F0E8: 0x2442FFD0 */
    psx_cyc_step(cpu, 0x24u);
    v0 += a1;  /* 0x8018F0EC: 0x00451021 */
    psx_icache_fetch(cpu, 0x8018F0F0u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 532, v0);  /* 0x8018F0F0: 0xAFA20214 */
    v1 = psx_cyc_load_word(cpu, sp + 588, 3, 0x20000000u);  /* 0x8018F0F4: 0x8FA3024C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F0F8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + 1;  /* 0x8018F0FC: 0x24620001 */
    psx_icache_fetch(cpu, 0x8018F100u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F100: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, v1 + 1, 5, 0x8u);  /* 0x8018F104: 0x80650001 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F108: 0x00000000 */
    psx_cyc_step(cpu, 0x24u);
    v0 = a1 + -48;  /* 0x8018F10C: 0x24A2FFD0 */
    /* fall through to block_8018F110 */
    goto b_8018f110;

     b_8018f110:
    if (psx_slice_block(cpu, 0x8018F110u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F110u);
    psx_cyc_step(cpu, 0x4u);
    v0 = v0 < (uint32_t)10;  /* 0x8018F110: 0x2C42000A */
    psx_cyc_step(cpu, 0x5u);
    int digit_lt_10 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 46;  /* 0x8018F118: 0x2402002E */
    if (digit_lt_10) {
        psx_check_interrupts_at(cpu, 0x8018F0D4u);
        goto b_8018f0d4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F11Cu);
    }
    goto b_8018f11c;

     b_8018f11c:
    if (psx_slice_block(cpu, 0x8018F11Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F11Cu);
    psx_cyc_step(cpu, 0x24u);
    int ch_ne_dot = (a1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F120u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F120: 0x00000000 */
    if (ch_ne_dot) {
        psx_check_interrupts_at(cpu, 0x8018F1D8u);
        goto b_8018f1d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F124u);
    }
    goto b_8018f124;

     b_8018f124:
    if (psx_slice_block(cpu, 0x8018F124u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F124u);
    a0 = psx_cyc_load_word(cpu, sp + 588, 4, 0x20000000u);  /* 0x8018F124: 0x8FA4024C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F128: 0x00000000 */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 + 1;  /* 0x8018F12C: 0x24820001 */
    psx_icache_fetch(cpu, 0x8018F130u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F130: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, a0 + 1, 5, 0x10u);  /* 0x8018F134: 0x80850001 */
    psx_cyc_step(cpu, 0x5u);
    v0 = 42;  /* 0x8018F138: 0x2402002A */
    psx_cyc_step(cpu, 0x24u);
    int ch_ne_star_b = (a1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F140u);
    psx_cyc_step(cpu, 0x24u);
    v0 = a1 + -48;  /* 0x8018F140: 0x24A2FFD0 */
    if (ch_ne_star_b) {
        psx_check_interrupts_at(cpu, 0x8018F1ACu);
        goto b_8018f1ac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F144u);
    }
    goto b_8018f144;

     b_8018f144:
    if (psx_slice_block(cpu, 0x8018F144u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F144u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F144: 0x8FA20220 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F148: 0x00000000 */
    v1 = psx_cyc_load_word(cpu, v0, 3, 0x4u);  /* 0x8018F14C: 0x8C430000 */
    psx_icache_fetch(cpu, 0x8018F150u);
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F150: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F154: 0xAFA20220 */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 + 2;  /* 0x8018F158: 0x24820002 */
    psx_cyc_step(cpu, 0x20000008u);
    cpu->write_word(sp + 536, v1);  /* 0x8018F15C: 0xAFA30218 */
    psx_icache_fetch(cpu, 0x8018F160u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F160: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, a0 + 2, 5, 0x10u);  /* 0x8018F164: 0x80850002 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F16C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018F1B8u);
    goto b_8018f1b8;  /* j */

     b_8018f170:
    if (psx_slice_block(cpu, 0x8018F170u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F170u);
    v1 = psx_cyc_load_word(cpu, sp + 536, 3, 0x20000000u);  /* 0x8018F170: 0x8FA30218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F174: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 << 2;  /* 0x8018F178: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);
    v0 += v1;  /* 0x8018F17C: 0x00431021 */
    psx_icache_fetch(cpu, 0x8018F180u);
    psx_cyc_step(cpu, 0x4u);
    v0 <<= 1;  /* 0x8018F180: 0x00021040 */
    psx_cyc_step(cpu, 0x4u);
    v0 -= 48;  /* 0x8018F184: 0x2442FFD0 */
    psx_cyc_step(cpu, 0x24u);
    v0 += a1;  /* 0x8018F188: 0x00451021 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F18C: 0xAFA20218 */
    psx_icache_fetch(cpu, 0x8018F190u);
    v1 = psx_cyc_load_word(cpu, sp + 588, 3, 0x20000000u);  /* 0x8018F190: 0x8FA3024C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F194: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + 1;  /* 0x8018F198: 0x24620001 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F19C: 0xAFA2024C */
    psx_icache_fetch(cpu, 0x8018F1A0u);
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, v1 + 1, 5, 0x8u);  /* 0x8018F1A0: 0x80650001 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1A4: 0x00000000 */
    psx_cyc_step(cpu, 0x24u);
    v0 = a1 + -48;  /* 0x8018F1A8: 0x24A2FFD0 */
    /* fall through to block_8018F1AC */
    goto b_8018f1ac;

     b_8018f1ac:
    if (psx_slice_block(cpu, 0x8018F1ACu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1ACu);
    psx_cyc_step(cpu, 0x4u);
    v0 = v0 < (uint32_t)10;  /* 0x8018F1AC: 0x2C42000A */
    psx_icache_fetch(cpu, 0x8018F1B0u);
    psx_cyc_step(cpu, 0x5u);
    int digit_lt_10_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1B4: 0x00000000 */
    if (digit_lt_10_b) {
        psx_check_interrupts_at(cpu, 0x8018F170u);
        goto b_8018f170;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F1B8u);
    }
    goto b_8018f1b8;

     b_8018f1b8:
    if (psx_slice_block(cpu, 0x8018F1B8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1B8u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F1B8: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1BC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F1C0u);
    psx_cyc_step(cpu, 0x4u);
    int prec_lt_0 = ((int32_t)v0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1C4: 0x00000000 */
    if (prec_lt_0) {
        psx_check_interrupts_at(cpu, 0x8018F1D8u);
        goto b_8018f1d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F1C8u);
    }
    goto b_8018f1c8;

     b_8018f1c8:
    if (psx_slice_block(cpu, 0x8018F1C8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1C8u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F1C8: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1CC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F1D0u);
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0010;  /* 0x8018F1D0: 0x34420010 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F1D4: 0xAFA20210 */
    /* fall through to block_8018F1D8 */
    goto b_8018f1d8;

     b_8018f1d8:
    if (psx_slice_block(cpu, 0x8018F1D8u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1D8u);
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F1D8: 0x8FA30210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F1DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F1E0u);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 & 0x0001;  /* 0x8018F1E0: 0x30620001 */
    psx_cyc_step(cpu, 0x5u);
    int ljust_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20020000u);
    s1 = sp + 528;  /* 0x8018F1E8: 0x27B10210 */
    if (ljust_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F1F8u);
        goto b_8018f1f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F1ECu);
    }
    goto b_8018f1ec;

     b_8018f1ec:
    if (psx_slice_block(cpu, 0x8018F1ECu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1ECu);
    psx_cyc_step(cpu, 0x5u);
    v0 = -9;  /* 0x8018F1EC: 0x2402FFF7 */
    psx_icache_fetch(cpu, 0x8018F1F0u);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 & v0;  /* 0x8018F1F0: 0x00621024 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F1F4: 0xAFA20210 */
    /* fall through to block_8018F1F8 */
    goto b_8018f1f8;

     b_8018f1f8:
    if (psx_slice_block(cpu, 0x8018F1F8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1F8u);
    psx_cyc_step(cpu, 0x28u);
    v1 = a1 + -76;  /* 0x8018F1F8: 0x24A3FFB4 */
    /* fall through to block_8018F1FC */
    goto b_8018f1fc;

     b_8018f1fc:
    if (psx_slice_block(cpu, 0x8018F1FCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F1FCu);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 < (uint32_t)45;  /* 0x8018F1FC: 0x2C62002D */
    psx_icache_fetch(cpu, 0x8018F200u);
    psx_cyc_step(cpu, 0x5u);
    int conv_unknown = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 << 2;  /* 0x8018F204: 0x00031080 */
    if (conv_unknown) {
        psx_check_interrupts_at(cpu, 0x8018F6E8u);
        goto b_8018f6e8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F208u);
    }
    goto b_8018f208;

     b_8018f208:
    if (psx_slice_block(cpu, 0x8018F208u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F208u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80120000u;  /* 0x80120000 */  /* 0x8018F208: 0x3C018012 */
    psx_cyc_step(cpu, 0x6u);
    at += v0;  /* 0x8018F20C: 0x00220821 */
    psx_icache_fetch(cpu, 0x8018F210u);
    v0 = psx_cyc_load_word(cpu, at + 21040, 2, 0x2u);  /* 0x8018F210: 0x8C225230 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F214: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);
    uint32_t jt_8018F218 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F21C: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8018F218);
    cpu->pc = jt_8018F218; return;  /* CPS: jr v0 */

     b_8018f220:
    if (psx_slice_block(cpu, 0x8018F220u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F220u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F220: 0x8FA20210 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0020;  /* 0x8018F228: 0x34420020 */
    psx_check_interrupts_at(cpu, 0x8018F244u);
    goto b_8018f244;  /* j */

     b_8018f22c:
    if (psx_slice_block(cpu, 0x8018F22Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F22Cu);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F22C: 0x8FA20210 */
    psx_icache_fetch(cpu, 0x8018F230u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0040;  /* 0x8018F234: 0x34420040 */
    psx_check_interrupts_at(cpu, 0x8018F244u);
    goto b_8018f244;  /* j */

     b_8018f238:
    if (psx_slice_block(cpu, 0x8018F238u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F238u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F238: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F23C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F240u);
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0080;  /* 0x8018F240: 0x34420080 */
    /* fall through to block_8018F244 */
    goto b_8018f244;

     b_8018f244:
    if (psx_slice_block(cpu, 0x8018F244u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F244u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 528, v0);  /* 0x8018F244: 0xAFA20210 */
    v1 = psx_cyc_load_word(cpu, sp + 588, 3, 0x20000000u);  /* 0x8018F248: 0x8FA3024C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F24C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F250u);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + 1;  /* 0x8018F250: 0x24620001 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F254: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, v1 + 1, 5, 0x8u);  /* 0x8018F258: 0x80650001 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F260u);
    psx_cyc_step(cpu, 0x28u);
    v1 = a1 + -76;  /* 0x8018F260: 0x24A3FFB4 */
    psx_check_interrupts_at(cpu, 0x8018F1FCu);
    goto b_8018f1fc;  /* j */

     b_8018f264:
    if (psx_slice_block(cpu, 0x8018F264u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F264u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F264: 0x8FA20220 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F268: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8018F26C: 0x8C440000 */
    psx_icache_fetch(cpu, 0x8018F270u);
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F270: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F274: 0xAFA20220 */
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F278: 0x8FA30210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F27C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F280u);
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 5;  /* 0x8018F280: 0x00031142 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F284: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag5_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 << 16;  /* 0x8018F28C: 0x00041400 */
    if (flag5_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F294u);
        goto b_8018f294;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F290u);
    }
    goto b_8018f290;

     b_8018f290:
    if (psx_slice_block(cpu, 0x8018F290u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F290u);
    psx_cyc_step(cpu, 0x14u);
    a0 = (int32_t)v0 >> 16;  /* 0x8018F290: 0x00022403 */
    /* fall through to block_8018F294 */
    goto b_8018f294;

     b_8018f294:
    if (psx_slice_block(cpu, 0x8018F294u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F294u);
    psx_cyc_step(cpu, 0x10u);
    int arg_ge_0_b = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 1;  /* 0x8018F298: 0x00031042 */
    if (arg_ge_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F2A8u);
        goto b_8018f2a8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F29Cu);
    }
    goto b_8018f29c;

     b_8018f29c:
    if (psx_slice_block(cpu, 0x8018F29Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F29Cu);
    psx_cyc_step(cpu, 0x11u);
    a0 = zero - a0;  /* 0x8018F29C: 0x00042023 */
    psx_icache_fetch(cpu, 0x8018F2A0u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20200000u);
    cpu->write_byte(sp + 529, (uint8_t)s5);  /* 0x8018F2A4: 0xA3B50211 */
    psx_check_interrupts_at(cpu, 0x8018F2F0u);
    goto b_8018f2f0;  /* j */

     b_8018f2a8:
    if (psx_slice_block(cpu, 0x8018F2A8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2A8u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F2A8: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int plus_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F2B0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F2B0: 0x00000000 */
    if (plus_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F2F0u);
        goto b_8018f2f0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F2B4u);
    }
    goto b_8018f2b4;

     b_8018f2b4:
    if (psx_slice_block(cpu, 0x8018F2B4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2B4u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20400000u);
    cpu->write_byte(sp + 529, (uint8_t)s6);  /* 0x8018F2B8: 0xA3B60211 */
    psx_check_interrupts_at(cpu, 0x8018F2F0u);
    goto b_8018f2f0;  /* j */

     b_8018f2bc:
    if (psx_slice_block(cpu, 0x8018F2BCu, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2BCu);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F2BC: 0x8FA20220 */
    psx_icache_fetch(cpu, 0x8018F2C0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F2C0: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8018F2C4: 0x8C440000 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F2C8: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F2CC: 0xAFA20220 */
    psx_icache_fetch(cpu, 0x8018F2D0u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F2D0: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F2D4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0 = (uint32_t)v0 >> 5;  /* 0x8018F2D8: 0x00021142 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F2DC: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F2E0u);
    psx_cyc_step(cpu, 0x5u);
    int flag5_is_0_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F2E4: 0x00000000 */
    if (flag5_is_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F2ECu);
        goto b_8018f2ec;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F2E8u);
    }
    goto b_8018f2e8;

     b_8018f2e8:
    if (psx_slice_block(cpu, 0x8018F2E8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2E8u);
    psx_cyc_step(cpu, 0x10u);
    a0 &= 0xFFFF;  /* 0x8018F2E8: 0x3084FFFF */
    /* fall through to block_8018F2EC */
    goto b_8018f2ec;

     b_8018f2ec:
    if (psx_slice_block(cpu, 0x8018F2ECu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2ECu);
    psx_cyc_step(cpu, 0x20000001u);
    cpu->write_byte(sp + 529, (uint8_t)zero);  /* 0x8018F2EC: 0xA3A00211 */
    /* fall through to block_8018F2F0 */
    goto b_8018f2f0;

     b_8018f2f0:
    if (psx_slice_block(cpu, 0x8018F2F0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F2F0u);
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F2F0: 0x8FA30210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F2F4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 4;  /* 0x8018F2F8: 0x00031102 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F2FC: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F300u);
    psx_cyc_step(cpu, 0x5u);
    int flag4_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 3;  /* 0x8018F304: 0x000310C2 */
    if (flag4_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018F344u);
        goto b_8018f344;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F308u);
    }
    goto b_8018f308;

     b_8018f308:
    if (psx_slice_block(cpu, 0x8018F308u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F308u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F308: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag3_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F310u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F310: 0x00000000 */
    if (flag3_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F330u);
        goto b_8018f330;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F314u);
    }
    goto b_8018f314;

     b_8018f314:
    if (psx_slice_block(cpu, 0x8018F314u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F314u);
    v1 = psx_cyc_load_word(cpu, sp + 532, 3, 0x20000000u);  /* 0x8018F314: 0x8FA30214 */
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, sp + 529, 2, 0x20000000u);  /* 0x8018F318: 0x83A20211 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F31C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F320u);
    psx_cyc_step(cpu, 0x5u);
    int pad_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000008u);
    cpu->write_word(sp + 536, v1);  /* 0x8018F324: 0xAFA30218 */
    if (pad_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F330u);
        goto b_8018f330;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F328u);
    }
    goto b_8018f328;

     b_8018f328:
    if (psx_slice_block(cpu, 0x8018F328u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F328u);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + -1;  /* 0x8018F328: 0x2462FFFF */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F32C: 0xAFA20218 */
    /* fall through to block_8018F330 */
    goto b_8018f330;

     b_8018f330:
    if (psx_slice_block(cpu, 0x8018F330u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F330u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F330: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F334: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    int cnt_gt_0 = ((int32_t)v0 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018F33C: 0x24020001 */
    if (cnt_gt_0) {
        psx_check_interrupts_at(cpu, 0x8018F344u);
        goto b_8018f344;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F340u);
    }
    goto b_8018f340;

     b_8018f340:
    if (psx_slice_block(cpu, 0x8018F340u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F340u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F340: 0xAFA20218 */
    /* fall through to block_8018F344 */
    goto b_8018f344;

     b_8018f344:
    if (psx_slice_block(cpu, 0x8018F344u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F344u);
    psx_cyc_step(cpu, 0x11u);
    int ndigits_eq_0 = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);
    s0 = zero;  /* 0x8018F348: 0x00008021 */
    if (ndigits_eq_0) {
        psx_check_interrupts_at(cpu, 0x8018F388u);
        goto b_8018f388;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F34Cu);
    }
    goto b_8018f34c;

     b_8018f34c:
    if (psx_slice_block(cpu, 0x8018F34Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F34Cu);
    psx_cyc_step(cpu, 0x20u);
    a1 = 0xCCCC0000u;  /* 0xCCCC0000 */  /* 0x8018F34C: 0x3C05CCCC */
    psx_icache_fetch(cpu, 0x8018F350u);
    psx_cyc_step(cpu, 0x20u);
    a1 |= 0xCCCD;  /* 0x8018F350: 0x34A5CCCD */
    /* fall through to block_8018F354 */
    goto b_8018f354;

     b_8018f354:
    if (psx_slice_block(cpu, 0x8018F354u, 13u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F354u);
    psx_cyc_step(cpu, 0x30u);
    { uint64_t result = (uint64_t)a0 * (uint64_t)a1; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_u(a0));  /* 0x8018F354: 0x00850019 */
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F358: 0x2631FFFF */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F35C: 0x26100001 */
    psx_icache_fetch(cpu, 0x8018F360u);
    psx_cyc_step(cpu, 0x100u);
    t0 = cpu->hi;
    psx_muldiv_stall(cpu);  /* 0x8018F360: 0x00004010 */
    psx_cyc_step(cpu, 0x108u);
    v1 = (uint32_t)t0 >> 3;  /* 0x8018F364: 0x000818C2 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 << 2;  /* 0x8018F368: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);
    v0 += v1;  /* 0x8018F36C: 0x00431021 */
    psx_icache_fetch(cpu, 0x8018F370u);
    psx_cyc_step(cpu, 0x4u);
    v0 <<= 1;  /* 0x8018F370: 0x00021040 */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 - v0;  /* 0x8018F374: 0x00821023 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 48;  /* 0x8018F378: 0x24420030 */
    psx_cyc_step(cpu, 0x19u);
    a0 = v1;  /* 0x8018F37C: 0x00602021 */
    psx_icache_fetch(cpu, 0x8018F380u);
    psx_cyc_step(cpu, 0x11u);
    int digits_remain = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);
    cpu->write_byte(s1, (uint8_t)v0);  /* 0x8018F384: 0xA2220000 */
    if (digits_remain) {
        psx_check_interrupts_at(cpu, 0x8018F354u);
        goto b_8018f354;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F388u);
    }
    goto b_8018f388;

     b_8018f388:
    if (psx_slice_block(cpu, 0x8018F388u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F388u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F388: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F38C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F390u);
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F390: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_lim = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);
    v1 = 48;  /* 0x8018F398: 0x24030030 */
    if (idx_lt_lim) {
        psx_check_interrupts_at(cpu, 0x8018F3BCu);
        goto b_8018f3bc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F39Cu);
    }
    goto b_8018f39c;

     b_8018f39c:
    if (psx_slice_block(cpu, 0x8018F39Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F39Cu);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F39C: 0x2631FFFF */
    /* fall through to block_8018F3A0 */
    goto b_8018f3a0;

     b_8018f3a0:
    if (psx_slice_block(cpu, 0x8018F3A0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F3A0u);
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F3A0: 0xA2230000 */
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F3A4: 0x8FA20218 */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F3A8: 0x26100001 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F3AC: 0x0202102A */
    psx_icache_fetch(cpu, 0x8018F3B0u);
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_lim_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F3B4: 0x2631FFFF */
    if (idx_lt_lim_b) {
        psx_check_interrupts_at(cpu, 0x8018F3A0u);
        goto b_8018f3a0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F3B8u);
    }
    goto b_8018f3b8;

     b_8018f3b8:
    if (psx_slice_block(cpu, 0x8018F3B8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F3B8u);
    psx_cyc_step(cpu, 0x20000u);
    s1++;  /* 0x8018F3B8: 0x26310001 */
    /* fall through to block_8018F3BC */
    goto b_8018f3bc;

     b_8018f3bc:
    if (psx_slice_block(cpu, 0x8018F3BCu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F3BCu);
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, sp + 529, 2, 0x20000000u);  /* 0x8018F3BC: 0x83A20211 */
    psx_icache_fetch(cpu, 0x8018F3C0u);
    v1 = psx_cyc_load_byte(cpu, sp + 529, 3, 0x20000000u);  /* 0x8018F3C0: 0x93A30211 */
    psx_cyc_step(cpu, 0x5u);
    int pad_s8_eq_u8 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F3C8: 0x00000000 */
    if (pad_s8_eq_u8) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F3CCu);
    }
    goto b_8018f3cc;

     b_8018f3cc:
    if (psx_slice_block(cpu, 0x8018F3CCu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F3CCu);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F3CC: 0x2631FFFF */
    psx_icache_fetch(cpu, 0x8018F3D0u);
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F3D0: 0xA2230000 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F3D8: 0x26100001 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f3dc:
    if (psx_slice_block(cpu, 0x8018F3DCu, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F3DCu);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F3DC: 0x8FA20220 */
    psx_icache_fetch(cpu, 0x8018F3E0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F3E0: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8018F3E4: 0x8C440000 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F3E8: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F3EC: 0xAFA20220 */
    psx_icache_fetch(cpu, 0x8018F3F0u);
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F3F0: 0x8FA30210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F3F4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 5;  /* 0x8018F3F8: 0x00031142 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F3FC: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F400u);
    psx_cyc_step(cpu, 0x5u);
    int flag5_is_0_c = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 4;  /* 0x8018F404: 0x00031102 */
    if (flag5_is_0_c) {
        psx_check_interrupts_at(cpu, 0x8018F40Cu);
        goto b_8018f40c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F408u);
    }
    goto b_8018f408;

     b_8018f408:
    if (psx_slice_block(cpu, 0x8018F408u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F408u);
    psx_cyc_step(cpu, 0x10u);
    a0 &= 0xFFFF;  /* 0x8018F408: 0x3084FFFF */
    /* fall through to block_8018F40C */
    goto b_8018f40c;

     b_8018f40c:
    if (psx_slice_block(cpu, 0x8018F40Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F40Cu);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F40C: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F410u);
    psx_cyc_step(cpu, 0x5u);
    int signflag_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 3;  /* 0x8018F414: 0x000310C2 */
    if (signflag_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018F444u);
        goto b_8018f444;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F418u);
    }
    goto b_8018f418;

     b_8018f418:
    if (psx_slice_block(cpu, 0x8018F418u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F418u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F418: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag3_is_0_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F420u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F420: 0x00000000 */
    if (flag3_is_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F430u);
        goto b_8018f430;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F424u);
    }
    goto b_8018f424;

     b_8018f424:
    if (psx_slice_block(cpu, 0x8018F424u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F424u);
    v0 = psx_cyc_load_word(cpu, sp + 532, 2, 0x20000000u);  /* 0x8018F424: 0x8FA20214 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F428: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F42C: 0xAFA20218 */
    /* fall through to block_8018F430 */
    goto b_8018f430;

     b_8018f430:
    if (psx_slice_block(cpu, 0x8018F430u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F430u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F430: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F434: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    int prec_gt_0 = ((int32_t)v0 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018F43C: 0x24020001 */
    if (prec_gt_0) {
        psx_check_interrupts_at(cpu, 0x8018F444u);
        goto b_8018f444;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F440u);
    }
    goto b_8018f440;

     b_8018f440:
    if (psx_slice_block(cpu, 0x8018F440u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F440u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F440: 0xAFA20218 */
    /* fall through to block_8018F444 */
    goto b_8018f444;

     b_8018f444:
    if (psx_slice_block(cpu, 0x8018F444u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F444u);
    psx_cyc_step(cpu, 0x11u);
    int rem_eq_0 = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);
    s0 = zero;  /* 0x8018F448: 0x00008021 */
    if (rem_eq_0) {
        psx_check_interrupts_at(cpu, 0x8018F468u);
        goto b_8018f468;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F44Cu);
    }
    goto b_8018f44c;

     b_8018f44c:
    if (psx_slice_block(cpu, 0x8018F44Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F44Cu);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F44C: 0x2631FFFF */
    psx_icache_fetch(cpu, 0x8018F450u);
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 & 0x0007;  /* 0x8018F450: 0x30820007 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 48;  /* 0x8018F454: 0x24420030 */
    psx_cyc_step(cpu, 0x20004u);
    cpu->write_byte(s1, (uint8_t)v0);  /* 0x8018F458: 0xA2220000 */
    psx_cyc_step(cpu, 0x10u);
    a0 = (uint32_t)a0 >> 3;  /* 0x8018F45C: 0x000420C2 */
    psx_icache_fetch(cpu, 0x8018F460u);
    psx_cyc_step(cpu, 0x11u);
    int oct_digits_remain = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F464: 0x26100001 */
    if (oct_digits_remain) {
        psx_check_interrupts_at(cpu, 0x8018F44Cu);
        goto b_8018f44c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F468u);
    }
    goto b_8018f468;

     b_8018f468:
    if (psx_slice_block(cpu, 0x8018F468u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F468u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F468: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F46C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F470u);
    psx_cyc_step(cpu, 0x4u);
    v0 = (uint32_t)v0 >> 2;  /* 0x8018F470: 0x00021082 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F474: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag2_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F47C: 0x00000000 */
    if (flag2_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F4A4u);
        goto b_8018f4a4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F480u);
    }
    goto b_8018f480;

     b_8018f480:
    if (psx_slice_block(cpu, 0x8018F480u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F480u);
    psx_cyc_step(cpu, 0x10001u);
    int idx_eq_0 = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);
    v1 = 48;  /* 0x8018F484: 0x24030030 */
    if (idx_eq_0) {
        psx_check_interrupts_at(cpu, 0x8018F4A4u);
        goto b_8018f4a4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F488u);
    }
    goto b_8018f488;

     b_8018f488:
    if (psx_slice_block(cpu, 0x8018F488u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F488u);
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s1, 2, 0x20000u);  /* 0x8018F488: 0x82220000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F48C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F490u);
    psx_cyc_step(cpu, 0xCu);
    int pad_match = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F494: 0x00000000 */
    if (pad_match) {
        psx_check_interrupts_at(cpu, 0x8018F4A4u);
        goto b_8018f4a4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F498u);
    }
    goto b_8018f498;

     b_8018f498:
    if (psx_slice_block(cpu, 0x8018F498u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F498u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F498: 0x2631FFFF */
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F49C: 0xA2230000 */
    psx_icache_fetch(cpu, 0x8018F4A0u);
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F4A0: 0x26100001 */
    /* fall through to block_8018F4A4 */
    goto b_8018f4a4;

     b_8018f4a4:
    if (psx_slice_block(cpu, 0x8018F4A4u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4A4u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F4A4: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F4A8: 0x00000000 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F4AC: 0x0202102A */
    psx_icache_fetch(cpu, 0x8018F4B0u);
    psx_cyc_step(cpu, 0x5u);
    int idx_ge_lim = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);
    v1 = 48;  /* 0x8018F4B4: 0x24030030 */
    if (idx_ge_lim) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F4B8u);
    }
    goto b_8018f4b8;

     b_8018f4b8:
    if (psx_slice_block(cpu, 0x8018F4B8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4B8u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F4B8: 0x2631FFFF */
    /* fall through to block_8018F4BC */
    goto b_8018f4bc;

     b_8018f4bc:
    if (psx_slice_block(cpu, 0x8018F4BCu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4BCu);
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F4BC: 0xA2230000 */
    psx_icache_fetch(cpu, 0x8018F4C0u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F4C0: 0x8FA20218 */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F4C4: 0x26100001 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F4C8: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_lim_c = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F4D0u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F4D0: 0x2631FFFF */
    if (idx_lt_lim_c) {
        psx_check_interrupts_at(cpu, 0x8018F4BCu);
        goto b_8018f4bc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F4D4u);
    }
    goto b_8018f4d4;

     b_8018f4d4:
    if (psx_slice_block(cpu, 0x8018F4D4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4D4u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000u);
    s1++;  /* 0x8018F4D8: 0x26310001 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f4dc:
    if (psx_slice_block(cpu, 0x8018F4DCu, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4DCu);
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F4DC: 0x8FA30210 */
    psx_icache_fetch(cpu, 0x8018F4E0u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 8;  /* 0x8018F4E0: 0x24020008 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F4E4: 0xAFA20218 */
    psx_cyc_step(cpu, 0x8u);
    v1 |= 0x0050;  /* 0x8018F4E8: 0x34630050 */
    psx_cyc_step(cpu, 0x20000008u);
    cpu->write_word(sp + 528, v1);  /* 0x8018F4EC: 0xAFA30210 */
    psx_icache_fetch(cpu, 0x8018F4F0u);
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x80120000u;  /* 0x80120000 */  /* 0x8018F4F0: 0x3C078012 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80u);
    a3 += 21000;  /* 0x8018F4F8: 0x24E75208 */
    psx_check_interrupts_at(cpu, 0x8018F504u);
    goto b_8018f504;  /* j */

     b_8018f4fc:
    if (psx_slice_block(cpu, 0x8018F4FCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F4FCu);
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x80120000u;  /* 0x80120000 */  /* 0x8018F4FC: 0x3C078012 */
    psx_icache_fetch(cpu, 0x8018F500u);
    psx_cyc_step(cpu, 0x80u);
    a3 += 21020;  /* 0x8018F500: 0x24E7521C */
    /* fall through to block_8018F504 */
    goto b_8018f504;

     b_8018f504:
    if (psx_slice_block(cpu, 0x8018F504u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F504u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F504: 0x8FA20220 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F508: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8018F50C: 0x8C440000 */
    psx_icache_fetch(cpu, 0x8018F510u);
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F510: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F514: 0xAFA20220 */
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F518: 0x8FA30210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F51C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F520u);
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 5;  /* 0x8018F520: 0x00031142 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F524: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag5_is_0_d = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 4;  /* 0x8018F52C: 0x00031102 */
    if (flag5_is_0_d) {
        psx_check_interrupts_at(cpu, 0x8018F534u);
        goto b_8018f534;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F530u);
    }
    goto b_8018f530;

     b_8018f530:
    if (psx_slice_block(cpu, 0x8018F530u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F530u);
    psx_cyc_step(cpu, 0x10u);
    a0 &= 0xFFFF;  /* 0x8018F530: 0x3084FFFF */
    /* fall through to block_8018F534 */
    goto b_8018f534;

     b_8018f534:
    if (psx_slice_block(cpu, 0x8018F534u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F534u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F534: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int signflag_ne_0_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 3;  /* 0x8018F53C: 0x000310C2 */
    if (signflag_ne_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F578u);
        goto b_8018f578;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F540u);
    }
    goto b_8018f540;

     b_8018f540:
    if (psx_slice_block(cpu, 0x8018F540u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F540u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F540: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag3_is_0_c = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 2;  /* 0x8018F548: 0x00031082 */
    if (flag3_is_0_c) {
        psx_check_interrupts_at(cpu, 0x8018F564u);
        goto b_8018f564;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F54Cu);
    }
    goto b_8018f54c;

     b_8018f54c:
    if (psx_slice_block(cpu, 0x8018F54Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F54Cu);
    a2 = psx_cyc_load_word(cpu, sp + 532, 6, 0x20000000u);  /* 0x8018F54C: 0x8FA60214 */
    psx_icache_fetch(cpu, 0x8018F550u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F550: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag1_ne_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000040u);
    cpu->write_word(sp + 536, a2);  /* 0x8018F558: 0xAFA60218 */
    if (flag1_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018F564u);
        goto b_8018f564;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F55Cu);
    }
    goto b_8018f55c;

     b_8018f55c:
    if (psx_slice_block(cpu, 0x8018F55Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F55Cu);
    psx_cyc_step(cpu, 0x44u);
    v0 = a2 + -2;  /* 0x8018F55C: 0x24C2FFFE */
    psx_icache_fetch(cpu, 0x8018F560u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F560: 0xAFA20218 */
    /* fall through to block_8018F564 */
    goto b_8018f564;

     b_8018f564:
    if (psx_slice_block(cpu, 0x8018F564u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F564u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F564: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F568: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    int prec_gt_0_b = ((int32_t)v0 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F570u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018F570: 0x24020001 */
    if (prec_gt_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F578u);
        goto b_8018f578;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F574u);
    }
    goto b_8018f574;

     b_8018f574:
    if (psx_slice_block(cpu, 0x8018F574u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F574u);
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 536, v0);  /* 0x8018F574: 0xAFA20218 */
    /* fall through to block_8018F578 */
    goto b_8018f578;

     b_8018f578:
    if (psx_slice_block(cpu, 0x8018F578u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F578u);
    psx_cyc_step(cpu, 0x11u);
    int rem_eq_0_b = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);
    s0 = zero;  /* 0x8018F57C: 0x00008021 */
    if (rem_eq_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F5A0u);
        goto b_8018f5a0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F580u);
    }
    goto b_8018f580;

     b_8018f580:
    if (psx_slice_block(cpu, 0x8018F580u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F580u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F580: 0x2631FFFF */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 & 0x000F;  /* 0x8018F584: 0x3082000F */
    psx_cyc_step(cpu, 0x10u);
    a0 = (uint32_t)a0 >> 4;  /* 0x8018F588: 0x00042102 */
    psx_cyc_step(cpu, 0x84u);
    v0 = a3 + v0;  /* 0x8018F58C: 0x00E21021 */
    psx_icache_fetch(cpu, 0x8018F590u);
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x8018F590: 0x90420000 */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F594: 0x26100001 */
    psx_cyc_step(cpu, 0x11u);
    int hex_digits_remain = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);
    cpu->write_byte(s1, (uint8_t)v0);  /* 0x8018F59C: 0xA2220000 */
    if (hex_digits_remain) {
        psx_check_interrupts_at(cpu, 0x8018F580u);
        goto b_8018f580;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F5A0u);
    }
    goto b_8018f5a0;

     b_8018f5a0:
    if (psx_slice_block(cpu, 0x8018F5A0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5A0u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F5A0: 0x8FA20218 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F5A4: 0x00000000 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F5A8: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_ge_lim_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F5B0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F5B0: 0x00000000 */
    if (idx_ge_lim_b) {
        psx_check_interrupts_at(cpu, 0x8018F5D8u);
        goto b_8018f5d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F5B4u);
    }
    goto b_8018f5b4;

     b_8018f5b4:
    if (psx_slice_block(cpu, 0x8018F5B4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5B4u);
    psx_cyc_step(cpu, 0x9u);
    v1 = 48;  /* 0x8018F5B4: 0x24030030 */
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F5B8: 0x2631FFFF */
    /* fall through to block_8018F5BC */
    goto b_8018f5bc;

     b_8018f5bc:
    if (psx_slice_block(cpu, 0x8018F5BCu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5BCu);
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F5BC: 0xA2230000 */
    psx_icache_fetch(cpu, 0x8018F5C0u);
    v0 = psx_cyc_load_word(cpu, sp + 536, 2, 0x20000000u);  /* 0x8018F5C0: 0x8FA20218 */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F5C4: 0x26100001 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F5C8: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_lim_d = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F5D0u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F5D0: 0x2631FFFF */
    if (idx_lt_lim_d) {
        psx_check_interrupts_at(cpu, 0x8018F5BCu);
        goto b_8018f5bc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F5D4u);
    }
    goto b_8018f5d4;

     b_8018f5d4:
    if (psx_slice_block(cpu, 0x8018F5D4u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5D4u);
    psx_cyc_step(cpu, 0x20000u);
    s1++;  /* 0x8018F5D4: 0x26310001 */
    /* fall through to block_8018F5D8 */
    goto b_8018f5d8;

     b_8018f5d8:
    if (psx_slice_block(cpu, 0x8018F5D8u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5D8u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F5D8: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F5DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8018F5E0u);
    psx_cyc_step(cpu, 0x4u);
    v0 = (uint32_t)v0 >> 2;  /* 0x8018F5E0: 0x00021082 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F5E4: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag2_is_0_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 48;  /* 0x8018F5EC: 0x24020030 */
    if (flag2_is_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F5F0u);
    }
    goto b_8018f5f0;

     b_8018f5f0:
    if (psx_slice_block(cpu, 0x8018F5F0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F5F0u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F5F0: 0x2631FFFF */
    psx_cyc_step(cpu, 0x20020u);
    cpu->write_byte(s1, (uint8_t)a1);  /* 0x8018F5F4: 0xA2250000 */
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F5F8: 0x2631FFFF */
    psx_cyc_step(cpu, 0x10000u);
    s0 += 2;  /* 0x8018F5FC: 0x26100002 */
    psx_icache_fetch(cpu, 0x8018F600u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);
    cpu->write_byte(s1, (uint8_t)v0);  /* 0x8018F604: 0xA2220000 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f608:
    if (psx_slice_block(cpu, 0x8018F608u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F608u);
    psx_cyc_step(cpu, 0x20000u);
    s1--;  /* 0x8018F608: 0x2631FFFF */
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F60C: 0x8FA20220 */
    psx_icache_fetch(cpu, 0x8018F610u);
    psx_cyc_step(cpu, 0x10001u);
    s0 = 1;  /* 0x8018F610: 0x24100001 */
    v1 = psx_cyc_load_byte(cpu, v0, 3, 0x4u);  /* 0x8018F614: 0x90430000 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F618: 0x24420004 */
    psx_cyc_step(cpu, 0x20008u);
    cpu->write_byte(s1, (uint8_t)v1);  /* 0x8018F61C: 0xA2230000 */
    psx_icache_fetch(cpu, 0x8018F620u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F624: 0xAFA20220 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f628:
    if (psx_slice_block(cpu, 0x8018F628u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F628u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F628: 0x8FA20220 */
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F62C: 0x8FA30210 */
    psx_icache_fetch(cpu, 0x8018F630u);
    s1 = psx_cyc_load_word(cpu, v0, 17, 0x4u);  /* 0x8018F630: 0x8C510000 */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F634: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F638: 0xAFA20220 */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 2;  /* 0x8018F63C: 0x00031082 */
    psx_icache_fetch(cpu, 0x8018F640u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F640: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag2_is_0_c = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 4;  /* 0x8018F648: 0x00031102 */
    if (flag2_is_0_c) {
        psx_check_interrupts_at(cpu, 0x8018F678u);
        goto b_8018f678;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F64Cu);
    }
    goto b_8018f64c;

     b_8018f64c:
    if (psx_slice_block(cpu, 0x8018F64Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F64Cu);
    s0 = psx_cyc_load_byte(cpu, s1, 16, 0x20000u);  /* 0x8018F64C: 0x92300000 */
    psx_icache_fetch(cpu, 0x8018F650u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F650: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag1_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000u);
    s1++;  /* 0x8018F658: 0x26310001 */
    if (flag1_is_0) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F65Cu);
    }
    goto b_8018f65c;

     b_8018f65c:
    if (psx_slice_block(cpu, 0x8018F65Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F65Cu);
    v1 = psx_cyc_load_word(cpu, sp + 536, 3, 0x20000000u);  /* 0x8018F65C: 0x8FA30218 */
    psx_icache_fetch(cpu, 0x8018F660u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F660: 0x00000000 */
    psx_cyc_step(cpu, 0x1000Cu);
    v0 = (int32_t)v1 < (int32_t)s0;  /* 0x8018F664: 0x0070102A */
    psx_cyc_step(cpu, 0x5u);
    int prec_ge_idx = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F66C: 0x00000000 */
    if (prec_ge_idx) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F670u);
    }
    goto b_8018f670;

     b_8018f670:
    if (psx_slice_block(cpu, 0x8018F670u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F670u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10009u);
    s0 = v1;  /* 0x8018F674: 0x00608021 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f678:
    if (psx_slice_block(cpu, 0x8018F678u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F678u);
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F678: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);
    int flag1_ne_0_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F680u);
    psx_cyc_step(cpu, 0x20011u);
    a0 = s1;  /* 0x8018F680: 0x02202021 */
    if (flag1_ne_0_b) {
        psx_check_interrupts_at(cpu, 0x8018F694u);
        goto b_8018f694;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F684u);
    }
    goto b_8018f684;

     b_8018f684:
    if (psx_slice_block(cpu, 0x8018F684u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F684u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018F68Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20011u);
    a0 = s1;  /* 0x8018F688: 0x02202021 */
    psx_check_interrupts_at(cpu, 0x8018E510u);
    cpu->pc = 0x8018E510u; return;  /* CPS jal -> str_len (0x8018E510) */

     b_8018f68c:
    if (psx_slice_block(cpu, 0x8018F68Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F68Cu);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F690u);
    psx_cyc_step(cpu, 0x10005u);
    s0 = v0;  /* 0x8018F690: 0x00408021 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f694:
    if (psx_slice_block(cpu, 0x8018F694u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F694u);
    a2 = psx_cyc_load_word(cpu, sp + 536, 6, 0x20000000u);  /* 0x8018F694: 0x8FA60218 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018F6A0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);
    a1 = zero;  /* 0x8018F69C: 0x00002821 */
    psx_check_interrupts_at(cpu, 0x8018ECA0u);
    cpu->pc = 0x8018ECA0u; return;  /* CPS jal -> strchr_bounded (0x8018ECA0) */

     b_8018f6a0:
    if (psx_slice_block(cpu, 0x8018F6A0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6A0u);
    psx_cyc_step(cpu, 0x5u);
    int strchr_hit = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x30004u);
    s0 = v0 - s1;  /* 0x8018F6A4: 0x00518023 */
    if (strchr_hit) {
        psx_check_interrupts_at(cpu, 0x8018F700u);
        goto b_8018f700;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F6A8u);
    }
    goto b_8018f6a8;

     b_8018f6a8:
    if (psx_slice_block(cpu, 0x8018F6A8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6A8u);
    s0 = psx_cyc_load_word(cpu, sp + 536, 16, 0x20000000u);  /* 0x8018F6A8: 0x8FB00218 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F6B0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F6B0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018F700u);
    goto b_8018f700;  /* j */

     b_8018f6b4:
    if (psx_slice_block(cpu, 0x8018F6B4u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6B4u);
    v0 = psx_cyc_load_word(cpu, sp + 544, 2, 0x20000000u);  /* 0x8018F6B4: 0x8FA20220 */
    v1 = psx_cyc_load_word(cpu, sp + 528, 3, 0x20000000u);  /* 0x8018F6B8: 0x8FA30210 */
    s1 = psx_cyc_load_word(cpu, v0, 17, 0x4u);  /* 0x8018F6BC: 0x8C510000 */
    psx_icache_fetch(cpu, 0x8018F6C0u);
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8018F6C0: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 544, v0);  /* 0x8018F6C4: 0xAFA20220 */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 5;  /* 0x8018F6C8: 0x00031142 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F6CC: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F6D0u);
    psx_cyc_step(cpu, 0x5u);
    int flag5_is_0_e = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F6D4: 0x00000000 */
    if (flag5_is_0_e) {
        psx_check_interrupts_at(cpu, 0x8018F6E0u);
        goto b_8018f6e0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F6D8u);
    }
    goto b_8018f6d8;

     b_8018f6d8:
    if (psx_slice_block(cpu, 0x8018F6D8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6D8u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x60000u);
    cpu->write_half(s1, (uint16_t)s2);  /* 0x8018F6DC: 0xA6320000 */
    psx_check_interrupts_at(cpu, 0x8018F78Cu);
    goto b_8018f78c;  /* j */

     b_8018f6e0:
    if (psx_slice_block(cpu, 0x8018F6E0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6E0u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x60000u);
    cpu->write_word(s1, s2);  /* 0x8018F6E4: 0xAE320000 */
    psx_check_interrupts_at(cpu, 0x8018F78Cu);
    goto b_8018f78c;  /* j */

     b_8018f6e8:
    if (psx_slice_block(cpu, 0x8018F6E8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6E8u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 37;  /* 0x8018F6E8: 0x24020025 */
    psx_cyc_step(cpu, 0x24u);
    int ch_ne_pct_b = (a1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F6F0u);
    psx_cyc_step(cpu, 0xC0004u);
    v0 = s3 + s2;  /* 0x8018F6F0: 0x02721021 */
    if (ch_ne_pct_b) {
        psx_check_interrupts_at(cpu, 0x8018F7ACu);
        goto b_8018f7ac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F6F4u);
    }
    goto b_8018f6f4;

     b_8018f6f4:
    if (psx_slice_block(cpu, 0x8018F6F4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F6F4u);
    psx_cyc_step(cpu, 0x24u);
    cpu->write_byte(v0, (uint8_t)a1);  /* 0x8018F6F4: 0xA0450000 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40000u);
    s2++;  /* 0x8018F6FC: 0x26520001 */
    psx_check_interrupts_at(cpu, 0x8018F78Cu);
    goto b_8018f78c;  /* j */

     b_8018f700:
    if (psx_slice_block(cpu, 0x8018F700u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F700u);
    v0 = psx_cyc_load_word(cpu, sp + 532, 2, 0x20000000u);  /* 0x8018F700: 0x8FA20214 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F704: 0x00000000 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F708: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_ge_width = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018F710u);
    psx_cyc_step(cpu, 0xC0010u);
    a0 = s3 + s2;  /* 0x8018F710: 0x02722021 */
    if (idx_ge_width) {
        psx_check_interrupts_at(cpu, 0x8018F750u);
        goto b_8018f750;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F714u);
    }
    goto b_8018f714;

     b_8018f714:
    if (psx_slice_block(cpu, 0x8018F714u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F714u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x8018F714: 0x8FA20210 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F718: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0 &= 0x0001;  /* 0x8018F71C: 0x30420001 */
    psx_icache_fetch(cpu, 0x8018F720u);
    psx_cyc_step(cpu, 0x5u);
    int ljust_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20021u);
    a1 = s1;  /* 0x8018F724: 0x02202821 */
    if (ljust_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018F754u);
        goto b_8018f754;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F728u);
    }
    goto b_8018f728;

     b_8018f728:
    if (psx_slice_block(cpu, 0x8018F728u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F728u);
    psx_cyc_step(cpu, 0xC0004u);
    v0 = s3 + s2;  /* 0x8018F728: 0x02721021 */
    psx_cyc_step(cpu, 0x100004u);
    cpu->write_byte(v0, (uint8_t)s4);  /* 0x8018F72C: 0xA0540000 */
    psx_icache_fetch(cpu, 0x8018F730u);
    v0 = psx_cyc_load_word(cpu, sp + 532, 2, 0x20000000u);  /* 0x8018F730: 0x8FA20214 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F734: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);
    v0--;  /* 0x8018F738: 0x2442FFFF */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 532, v0);  /* 0x8018F73C: 0xAFA20214 */
    psx_icache_fetch(cpu, 0x8018F740u);
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F740: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_width = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40000u);
    s2++;  /* 0x8018F748: 0x26520001 */
    if (idx_lt_width) {
        psx_check_interrupts_at(cpu, 0x8018F728u);
        goto b_8018f728;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F74Cu);
    }
    goto b_8018f74c;

     b_8018f74c:
    if (psx_slice_block(cpu, 0x8018F74Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F74Cu);
    psx_cyc_step(cpu, 0xC0010u);
    a0 = s3 + s2;  /* 0x8018F74C: 0x02722021 */
    /* fall through to block_8018F750 */
    goto b_8018f750;

     b_8018f750:
    if (psx_slice_block(cpu, 0x8018F750u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F750u);
    psx_cyc_step(cpu, 0x20021u);
    a1 = s1;  /* 0x8018F750: 0x02202821 */
    /* fall through to block_8018F754 */
    goto b_8018f754;

     b_8018f754:
    if (psx_slice_block(cpu, 0x8018F754u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F754u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018F75Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10041u);
    a2 = s0;  /* 0x8018F758: 0x02003021 */
    psx_check_interrupts_at(cpu, 0x8018F7E0u);
    cpu->pc = 0x8018F7E0u; return;  /* CPS jal -> mem_move (0x8018F7E0) */

     b_8018f75c:
    if (psx_slice_block(cpu, 0x8018F75Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F75Cu);
    v0 = psx_cyc_load_word(cpu, sp + 532, 2, 0x20000000u);  /* 0x8018F75C: 0x8FA20214 */
    psx_icache_fetch(cpu, 0x8018F760u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F760: 0x00000000 */
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F764: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_ge_width_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x50000u);
    s2 += s0;  /* 0x8018F76C: 0x02509021 */
    if (idx_ge_width_b) {
        psx_check_interrupts_at(cpu, 0x8018F78Cu);
        goto b_8018f78c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F770u);
    }
    goto b_8018f770;

     b_8018f770:
    if (psx_slice_block(cpu, 0x8018F770u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F770u);
    psx_cyc_step(cpu, 0xC0004u);
    v0 = s3 + s2;  /* 0x8018F770: 0x02721021 */
    psx_cyc_step(cpu, 0x100004u);
    cpu->write_byte(v0, (uint8_t)s4);  /* 0x8018F774: 0xA0540000 */
    v0 = psx_cyc_load_word(cpu, sp + 532, 2, 0x20000000u);  /* 0x8018F778: 0x8FA20214 */
    psx_cyc_step(cpu, 0x10000u);
    s0++;  /* 0x8018F77C: 0x26100001 */
    psx_icache_fetch(cpu, 0x8018F780u);
    psx_cyc_step(cpu, 0x10004u);
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x8018F780: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);
    int idx_lt_width_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40000u);
    s2++;  /* 0x8018F788: 0x26520001 */
    if (idx_lt_width_b) {
        psx_check_interrupts_at(cpu, 0x8018F770u);
        goto b_8018f770;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F78Cu);
    }
    goto b_8018f78c;

     b_8018f78c:
    if (psx_slice_block(cpu, 0x8018F78Cu, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F78Cu);
    v1 = psx_cyc_load_word(cpu, sp + 588, 3, 0x20000000u);  /* 0x8018F78C: 0x8FA3024C */
    psx_icache_fetch(cpu, 0x8018F790u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F790: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + 1;  /* 0x8018F794: 0x24620001 */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_word(sp + 588, v0);  /* 0x8018F798: 0xAFA2024C */
    a1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, v1 + 1, 5, 0x8u);  /* 0x8018F79C: 0x80650001 */
    psx_icache_fetch(cpu, 0x8018F7A0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018F7A0: 0x00000000 */
    psx_cyc_step(cpu, 0x21u);
    int fmt_more = (a1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 37;  /* 0x8018F7A8: 0x24020025 */
    if (fmt_more) {
        psx_check_interrupts_at(cpu, 0x8018EFC0u);
        goto b_8018efc0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018F7ACu);
    }
    goto b_8018f7ac;

     b_8018f7ac:
    if (psx_slice_block(cpu, 0x8018F7ACu, 13u, 0)) return;
    psx_icache_fetch(cpu, 0x8018F7ACu);
    psx_cyc_step(cpu, 0xC0004u);
    v0 = s3 + s2;  /* 0x8018F7AC: 0x02721021 */
    psx_icache_fetch(cpu, 0x8018F7B0u);
    psx_cyc_step(cpu, 0x5u);
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x8018F7B0: 0xA0400000 */
    psx_cyc_step(cpu, 0x40005u);
    v0 = s2;  /* 0x8018F7B4: 0x02401021 */
    ra = psx_cyc_load_word(cpu, sp + 580, 31, 0x20000000u);  /* 0x8018F7B8: 0x8FBF0244 */
    s6 = psx_cyc_load_word(cpu, sp + 576, 22, 0x20000000u);  /* 0x8018F7BC: 0x8FB60240 */
    psx_icache_fetch(cpu, 0x8018F7C0u);
    s5 = psx_cyc_load_word(cpu, sp + 572, 21, 0x20000000u);  /* 0x8018F7C0: 0x8FB5023C */
    s4 = psx_cyc_load_word(cpu, sp + 568, 20, 0x20000000u);  /* 0x8018F7C4: 0x8FB40238 */
    s3 = psx_cyc_load_word(cpu, sp + 564, 19, 0x20000000u);  /* 0x8018F7C8: 0x8FB30234 */
    s2 = psx_cyc_load_word(cpu, sp + 560, 18, 0x20000000u);  /* 0x8018F7CC: 0x8FB20230 */
    psx_icache_fetch(cpu, 0x8018F7D0u);
    s1 = psx_cyc_load_word(cpu, sp + 556, 17, 0x20000000u);  /* 0x8018F7D0: 0x8FB1022C */
    s0 = psx_cyc_load_word(cpu, sp + 552, 16, 0x20000000u);  /* 0x8018F7D4: 0x8FB00228 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8018F7D8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 584;  /* 0x8018F7DC: 0x27BD0248 */
    psx_check_interrupts_at(cpu, jt_8018F7D8);
    cpu->pc = jt_8018F7D8; return;  /* CPS: jr $ra */
}
