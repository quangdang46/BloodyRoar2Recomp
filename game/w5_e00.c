/* w5_e00.c — clean CPS ports for unnamed jal-target functions in the
 * CD/kernel-object region (0x8019A350 / 0x8019A364 / 0x8019E4C8 /
 * 0x8019E55C / 0x8019E5CC).
 *
 * All five are CPS piece-entries: they perform guest ops then tail-dispatch
 * via cpu->pc (the clean-CPS idiom — see cps_clean.c). Registered in
 * game/renames.map (canonical names) and game/clean_cps.map (entry +
 * continuation addrs -> CLEAN_ENT_CPS so cpu->pc is preserved across
 * yields and tail dispatches).
 *
 *   0x8019a350 / 0x8019a364 — kobj method tail-calls: `lw t1, mem[0x801FEB58
 *               /0x801FEB5C]; jr t1`. The cells hold OpenBIOS kernel-object
 *               method pointers installed by cd_kobj_init_b (sub+0x884 /
 *               sub+0x894). Called from cd_chan_reset_seq.
 *   0x8019e4c8 — DI; B0:0x57-family kobj call (t1=0x56, jr 0xB0 gate) with
 *               live a0-a3 -> obj; dst = (*(obj+0x18)+0x70/0x74 packed)
 *               +0x28; copy 5 words 0x801AE4A0..0x801AE4B4 -> dst;
 *               *(0x0000DFFC) = dst_end; jal 0x801957F0 (bios_tramp_a044).
 *               No EI — faithful to the guest epilogue (see bind.c
 *               FUN_8019e4c8 / proof/game_gfx_bind_audit.md).
 *   0x8019e55c — same shape, t1=0x57: p = *(obj+0x16C); copy 5 words
 *               0x801AE4B4..0x801AE4C8 -> p+0x9C8..; jal bios_tramp_a044.
 *   0x8019e5cc — pure copy: 28 words 0x801AE430..0x801AE4A0 -> 0x0000DF80,
 *               jr ra. No calls.
 */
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

/* ======== cd_kobj_mcall_58 (guest 0x8019a350) ======== */

/* Faithful CPS transliteration of generated br2eu_func_8019A350
 * (SLES_017.22_full_46.c): lui t1,0x8020; lw t1,-5288(t1) -> *0x801FEB58;
 * jr t1. Indirect tail-call through the kobj method cell — the loaded
 * target is left in cpu->pc for the dispatcher. */
void cd_kobj_mcall_58(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A350, Size: 20 bytes, Blocks: 1 */

block_8019A350:
    if (psx_slice_block(cpu, 0x8019A350u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A350u);
    psx_cyc_step(cpu, 0x200u);
    t1 = 0x80200000u;  /* 0x80200000 */  /* 0x8019A350: 0x3C098020 */
    t1 = psx_cyc_load_word(cpu, t1 + -5288, 9, 0x200u);  /* 0x8019A354: 0x8D29EB58 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A358: 0x00000000 */
    psx_cyc_step(cpu, 0x201u);
    uint32_t jt_8019A35C = t1;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A360u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A360: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A35C);
    cpu->pc = jt_8019A35C; return;  /* CPS: jr t1 */
}

/* ======== cd_kobj_mcall_5c (guest 0x8019a364) ======== */

/* Faithful CPS transliteration of generated br2eu_func_8019A364:
 * same shape, loads *0x801FEB5C (sub+0x894 method ptr). */
void cd_kobj_mcall_5c(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A364, Size: 20 bytes, Blocks: 1 */

block_8019A364:
    if (psx_slice_block(cpu, 0x8019A364u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A364u);
    psx_cyc_step(cpu, 0x200u);
    t1 = 0x80200000u;  /* 0x80200000 */  /* 0x8019A364: 0x3C098020 */
    t1 = psx_cyc_load_word(cpu, t1 + -5284, 9, 0x200u);  /* 0x8019A368: 0x8D29EB5C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A36C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019A370u);
    psx_cyc_step(cpu, 0x201u);
    uint32_t jt_8019A370 = t1;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A374: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A370);
    cpu->pc = jt_8019A370; return;  /* CPS: jr t1 */
}

/* ======== cd_kobj_b56_commit (guest 0x8019e4c8) ======== */

/* Faithful CPS transliteration of generated br2eu_func_8019E4C8
 * (SLES_017.22_full_48.c): save $ra -> 0x801FEB90, jal cpu_critical_enter
 * (DI), kobj call B0:0x56 via the 0xB0 gate with live a0-a3, copy 5 words
 * 0x801AE4A0..0x801AE4B4 -> computed dst, store dst_end -> 0x0000DFFC,
 * jal bios_tramp_a044, restore $ra, jr $ra. cpu->pc continuation switch
 * covers the jal/jalr return addrs and the copy-loop yield points. */
enum CD_KOBJ_B56_COMMIT_state {
  CD_KOBJ_B56_COMMIT_ENTRY = 0,   /* 0x8019E4C8 — fresh dispatch entry / default */
  CD_KOBJ_B56_COMMIT_B8019E4C8,
  CD_KOBJ_B56_COMMIT_B8019E4D8,
  CD_KOBJ_B56_COMMIT_B8019E4E8,
  CD_KOBJ_B56_COMMIT_B8019E524,
  CD_KOBJ_B56_COMMIT_B8019E53C,
  CD_KOBJ_B56_COMMIT_B8019E548
};

static enum CD_KOBJ_B56_COMMIT_state CD_KOBJ_B56_COMMIT_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x8019E4D8: return CD_KOBJ_B56_COMMIT_B8019E4D8;
  case 0x8019E4E8: return CD_KOBJ_B56_COMMIT_B8019E4E8;
  case 0x8019E548: return CD_KOBJ_B56_COMMIT_B8019E548;
  case 0x8019E524: return CD_KOBJ_B56_COMMIT_B8019E524;
  case 0x8019E53C: return CD_KOBJ_B56_COMMIT_B8019E53C;
  default: return CD_KOBJ_B56_COMMIT_ENTRY;
  }
}

void cd_kobj_b56_commit(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum CD_KOBJ_B56_COMMIT_state st;
  st = CD_KOBJ_B56_COMMIT_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x8019E4C8, Size: 148 bytes, Blocks: 6 */

    case CD_KOBJ_B56_COMMIT_ENTRY:
    case CD_KOBJ_B56_COMMIT_B8019E4C8:
    if (psx_slice_block(cpu, 0x8019E4C8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E4C8u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019E4C8: 0x3C018020 */
    psx_cyc_step(cpu, 0x80000002u);
    cpu->write_word(at + -5232, ra);  /* 0x8019E4CC: 0xAC3FEB90 */
    psx_icache_fetch(cpu, 0x8019E4D0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019E4D8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E4D4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

    case CD_KOBJ_B56_COMMIT_B8019E4D8:
    if (psx_slice_block(cpu, 0x8019E4D8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E4D8u);
    psx_cyc_step(cpu, 0x201u);
    t1 = 86;  /* 0x8019E4D8: 0x24090056 */
    psx_cyc_step(cpu, 0x401u);
    t2 = 176;  /* 0x8019E4DC: 0x240A00B0 */
    psx_icache_fetch(cpu, 0x8019E4E0u);
    psx_cyc_step(cpu, 0x80000400u);
    uint32_t jt_8019E4E0 = t2;  /* latch indirect target before delay slot */
    ra = 0x8019E4E8u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E4E4: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E4E0);
    cpu->pc = jt_8019E4E0; return;  /* CPS jalr */

    case CD_KOBJ_B56_COMMIT_B8019E4E8:
    if (psx_slice_block(cpu, 0x8019E4E8u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E4E8u);
    v0 = psx_cyc_load_word(cpu, v0 + 24, 2, 0x4u);  /* 0x8019E4E8: 0x8C420018 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E4EC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019E4F0u);
    v1 = psx_cyc_load_word(cpu, v0 + 112, 3, 0x4u);  /* 0x8019E4F0: 0x8C430070 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E4F4: 0x00000000 */
    psx_cyc_step(cpu, 0x208u);
    t1 = v1 & 0xFFFF;  /* 0x8019E4F8: 0x3069FFFF */
    psx_cyc_step(cpu, 0x200u);
    t1 <<= 16;  /* 0x8019E4FC: 0x00094C00 */
    psx_icache_fetch(cpu, 0x8019E500u);
    v1 = psx_cyc_load_word(cpu, v0 + 116, 3, 0x4u);  /* 0x8019E500: 0x8C430074 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E504: 0x00000000 */
    psx_cyc_step(cpu, 0x408u);
    t2 = v1 & 0xFFFF;  /* 0x8019E508: 0x306AFFFF */
    psx_cyc_step(cpu, 0x608u);
    v1 = t1 + t2;  /* 0x8019E50C: 0x012A1821 */
    psx_icache_fetch(cpu, 0x8019E510u);
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 + 40;  /* 0x8019E510: 0x24620028 */
    psx_cyc_step(cpu, 0x400u);
    t2 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E514: 0x3C0A801A */
    psx_cyc_step(cpu, 0x400u);
    t2 -= 7008;  /* 0x8019E518: 0x254AE4A0 */
    psx_cyc_step(cpu, 0x200u);
    t1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E51C: 0x3C09801A */
    psx_icache_fetch(cpu, 0x8019E520u);
    psx_cyc_step(cpu, 0x200u);
    t1 -= 6988;  /* 0x8019E520: 0x2529E4B4 */
    /* fall through to block_8019E524 */
    st = CD_KOBJ_B56_COMMIT_B8019E524; break;

    case CD_KOBJ_B56_COMMIT_B8019E524:
    if (psx_slice_block(cpu, 0x8019E524u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E524u);
    v1 = psx_cyc_load_word(cpu, t2, 3, 0x400u);  /* 0x8019E524: 0x8D430000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E528: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v0, v1);  /* 0x8019E52C: 0xAC430000 */
    psx_icache_fetch(cpu, 0x8019E530u);
    psx_cyc_step(cpu, 0x400u);
    t2 += 4;  /* 0x8019E530: 0x254A0004 */
    psx_cyc_step(cpu, 0x600u);
    int cond_8019E534 = (t2 != t1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8019E538: 0x24420004 */
    if (cond_8019E534) {
        psx_check_interrupts_at(cpu, 0x8019E524u);
        st = CD_KOBJ_B56_COMMIT_B8019E524; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019E53Cu);
    }
    st = CD_KOBJ_B56_COMMIT_B8019E53C; break;

    case CD_KOBJ_B56_COMMIT_B8019E53C:
    if (psx_slice_block(cpu, 0x8019E53Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E53Cu);
    psx_cyc_step(cpu, 0x2u);
    at = 0x00010000u;  /* 0x00010000 */  /* 0x8019E53C: 0x3C010001 */
    psx_icache_fetch(cpu, 0x8019E540u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019E548u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -8196, v0);  /* 0x8019E544: 0xAC22DFFC */
    psx_check_interrupts_at(cpu, 0x801957F0u);
    cpu->pc = 0x801957F0u; return;  /* CPS jal -> bios_tramp_a044 (0x801957F0) */

    case CD_KOBJ_B56_COMMIT_B8019E548:
    if (psx_slice_block(cpu, 0x8019E548u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E548u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80200000u;  /* 0x80200000 */  /* 0x8019E548: 0x3C1F8020 */
    ra = psx_cyc_load_word(cpu, ra + -5232, 31, 0x80000000u);  /* 0x8019E54C: 0x8FFFEB90 */
    psx_icache_fetch(cpu, 0x8019E550u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E550: 0x00000000 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019E554 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E558: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E554);
    cpu->pc = jt_8019E554; return;  /* CPS: jr $ra */
    }
  }
}

/* ======== cd_kobj_b57_commit (guest 0x8019e55c) ======== */

/* Faithful CPS transliteration of generated br2eu_func_8019E55C
 * (SLES_017.22_full_48.c): same prologue/kobj-call shape with t1=0x57;
 * p = *(obj+0x16C); copy 5 words 0x801AE4B4..0x801AE4C8 -> p+0x9C8..;
 * jal bios_tramp_a044; restore $ra; jr $ra. */
enum CD_KOBJ_B57_COMMIT_state {
  CD_KOBJ_B57_COMMIT_ENTRY = 0,   /* 0x8019E55C — fresh dispatch entry / default */
  CD_KOBJ_B57_COMMIT_B8019E55C,
  CD_KOBJ_B57_COMMIT_B8019E56C,
  CD_KOBJ_B57_COMMIT_B8019E57C,
  CD_KOBJ_B57_COMMIT_B8019E598,
  CD_KOBJ_B57_COMMIT_B8019E5B0,
  CD_KOBJ_B57_COMMIT_B8019E5B8
};

static enum CD_KOBJ_B57_COMMIT_state CD_KOBJ_B57_COMMIT_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x8019E56C: return CD_KOBJ_B57_COMMIT_B8019E56C;
  case 0x8019E57C: return CD_KOBJ_B57_COMMIT_B8019E57C;
  case 0x8019E5B8: return CD_KOBJ_B57_COMMIT_B8019E5B8;
  case 0x8019E598: return CD_KOBJ_B57_COMMIT_B8019E598;
  case 0x8019E5B0: return CD_KOBJ_B57_COMMIT_B8019E5B0;
  default: return CD_KOBJ_B57_COMMIT_ENTRY;
  }
}

void cd_kobj_b57_commit(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum CD_KOBJ_B57_COMMIT_state st;
  st = CD_KOBJ_B57_COMMIT_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x8019E55C, Size: 112 bytes, Blocks: 6 */

    case CD_KOBJ_B57_COMMIT_ENTRY:
    case CD_KOBJ_B57_COMMIT_B8019E55C:
    if (psx_slice_block(cpu, 0x8019E55Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E55Cu);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019E55C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x8019E560u);
    psx_cyc_step(cpu, 0x80000002u);
    cpu->write_word(at + -5232, ra);  /* 0x8019E560: 0xAC3FEB90 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019E56Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E568: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

    case CD_KOBJ_B57_COMMIT_B8019E56C:
    if (psx_slice_block(cpu, 0x8019E56Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E56Cu);
    psx_cyc_step(cpu, 0x201u);
    t1 = 87;  /* 0x8019E56C: 0x24090057 */
    psx_icache_fetch(cpu, 0x8019E570u);
    psx_cyc_step(cpu, 0x401u);
    t2 = 176;  /* 0x8019E570: 0x240A00B0 */
    psx_cyc_step(cpu, 0x80000400u);
    uint32_t jt_8019E574 = t2;  /* latch indirect target before delay slot */
    ra = 0x8019E57Cu;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E578: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E574);
    cpu->pc = jt_8019E574; return;  /* CPS jalr */

    case CD_KOBJ_B57_COMMIT_B8019E57C:
    if (psx_slice_block(cpu, 0x8019E57Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E57Cu);
    v0 = psx_cyc_load_word(cpu, v0 + 364, 2, 0x4u);  /* 0x8019E57C: 0x8C42016C */
    psx_icache_fetch(cpu, 0x8019E580u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E580: 0x00000000 */
    v1 = psx_cyc_load_word(cpu, v0 + 2504, 3, 0x4u);  /* 0x8019E584: 0x8C4309C8 */
    psx_cyc_step(cpu, 0x400u);
    t2 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E588: 0x3C0A801A */
    psx_cyc_step(cpu, 0x400u);
    t2 -= 6988;  /* 0x8019E58C: 0x254AE4B4 */
    psx_icache_fetch(cpu, 0x8019E590u);
    psx_cyc_step(cpu, 0x200u);
    t1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E590: 0x3C09801A */
    psx_cyc_step(cpu, 0x200u);
    t1 -= 6968;  /* 0x8019E594: 0x2529E4C8 */
    /* fall through to block_8019E598 */
    st = CD_KOBJ_B57_COMMIT_B8019E598; break;

    case CD_KOBJ_B57_COMMIT_B8019E598:
    if (psx_slice_block(cpu, 0x8019E598u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E598u);
    t0 = psx_cyc_load_word(cpu, t2, 8, 0x400u);  /* 0x8019E598: 0x8D480000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E59C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019E5A0u);
    psx_cyc_step(cpu, 0x104u);
    cpu->write_word(v0 + 2504, t0);  /* 0x8019E5A0: 0xAC4809C8 */
    psx_cyc_step(cpu, 0x400u);
    t2 += 4;  /* 0x8019E5A4: 0x254A0004 */
    psx_cyc_step(cpu, 0x600u);
    int cond_8019E5A8 = (t2 != t1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8019E5AC: 0x24420004 */
    if (cond_8019E5A8) {
        psx_check_interrupts_at(cpu, 0x8019E598u);
        st = CD_KOBJ_B57_COMMIT_B8019E598; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019E5B0u);
    }
    st = CD_KOBJ_B57_COMMIT_B8019E5B0; break;

    case CD_KOBJ_B57_COMMIT_B8019E5B0:
    if (psx_slice_block(cpu, 0x8019E5B0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E5B0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019E5B8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E5B4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801957F0u);
    cpu->pc = 0x801957F0u; return;  /* CPS jal -> bios_tramp_a044 (0x801957F0) */

    case CD_KOBJ_B57_COMMIT_B8019E5B8:
    if (psx_slice_block(cpu, 0x8019E5B8u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E5B8u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80200000u;  /* 0x80200000 */  /* 0x8019E5B8: 0x3C1F8020 */
    ra = psx_cyc_load_word(cpu, ra + -5232, 31, 0x80000000u);  /* 0x8019E5BC: 0x8FFFEB90 */
    psx_icache_fetch(cpu, 0x8019E5C0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E5C0: 0x00000000 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019E5C4 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E5C8: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E5C4);
    cpu->pc = jt_8019E5C4; return;  /* CPS: jr $ra */
    }
  }
}

/* ======== cd_kobj_param_copy (guest 0x8019e5cc) ======== */

/* Faithful CPS transliteration of generated br2eu_func_8019E5CC
 * (SLES_017.22_full_48.c): v0=0xDF80; copy 28 words
 * 0x801AE430..0x801AE4A0 -> 0x0000DF80..; jr ra. No calls — pure copy. */
enum CD_KOBJ_PARAM_COPY_state {
  CD_KOBJ_PARAM_COPY_ENTRY = 0,   /* 0x8019E5CC — fresh dispatch entry / default */
  CD_KOBJ_PARAM_COPY_B8019E5CC,
  CD_KOBJ_PARAM_COPY_B8019E5E0,
  CD_KOBJ_PARAM_COPY_B8019E5F8
};

static enum CD_KOBJ_PARAM_COPY_state CD_KOBJ_PARAM_COPY_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x8019E5E0: return CD_KOBJ_PARAM_COPY_B8019E5E0;
  case 0x8019E5F8: return CD_KOBJ_PARAM_COPY_B8019E5F8;
  default: return CD_KOBJ_PARAM_COPY_ENTRY;
  }
}

void cd_kobj_param_copy(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum CD_KOBJ_PARAM_COPY_state st;
  st = CD_KOBJ_PARAM_COPY_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x8019E5CC, Size: 52 bytes, Blocks: 3 */

    case CD_KOBJ_PARAM_COPY_ENTRY:
    case CD_KOBJ_PARAM_COPY_B8019E5CC:
    if (psx_slice_block(cpu, 0x8019E5CCu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E5CCu);
    psx_cyc_step(cpu, 0x5u);
    v0 = 0xDF80;  /* 0x8019E5CC: 0x3402DF80 */
    psx_icache_fetch(cpu, 0x8019E5D0u);
    psx_cyc_step(cpu, 0x400u);
    t2 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E5D0: 0x3C0A801A */
    psx_cyc_step(cpu, 0x400u);
    t2 -= 7120;  /* 0x8019E5D4: 0x254AE430 */
    psx_cyc_step(cpu, 0x200u);
    t1 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019E5D8: 0x3C09801A */
    psx_cyc_step(cpu, 0x200u);
    t1 -= 7008;  /* 0x8019E5DC: 0x2529E4A0 */
    /* fall through to block_8019E5E0 */
    st = CD_KOBJ_PARAM_COPY_B8019E5E0; break;

    case CD_KOBJ_PARAM_COPY_B8019E5E0:
    if (psx_slice_block(cpu, 0x8019E5E0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E5E0u);
    v1 = psx_cyc_load_word(cpu, t2, 3, 0x400u);  /* 0x8019E5E0: 0x8D430000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E5E4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v0, v1);  /* 0x8019E5E8: 0xAC430000 */
    psx_cyc_step(cpu, 0x400u);
    t2 += 4;  /* 0x8019E5EC: 0x254A0004 */
    psx_icache_fetch(cpu, 0x8019E5F0u);
    psx_cyc_step(cpu, 0x600u);
    int cond_8019E5F0 = (t2 != t1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);
    v0 += 4;  /* 0x8019E5F4: 0x24420004 */
    if (cond_8019E5F0) {
        psx_check_interrupts_at(cpu, 0x8019E5E0u);
        st = CD_KOBJ_PARAM_COPY_B8019E5E0; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019E5F8u);
    }
    st = CD_KOBJ_PARAM_COPY_B8019E5F8; break;

    case CD_KOBJ_PARAM_COPY_B8019E5F8:
    if (psx_slice_block(cpu, 0x8019E5F8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E5F8u);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019E5F8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019E5FC: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E5F8);
    cpu->pc = jt_8019E5F8; return;  /* CPS: jr $ra */
    }
  }
}
