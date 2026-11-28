/* cd_cps_tail.c — timing-faithful clean CPS port of the
 * cd_mc_state_machine tail (guest 0x80199B10-0x80199D58).
 *
 * These are the split-piece continuations of the memcard-state coroutine
 * (parent head 0x80199440 = cd_mc_state_machine_cps in recon_8019.c, which
 * yields cpu->pc to 0x80199B10 / 0x80199D4C). Fused into ONE clean
 * coroutine `cd_mc_state_machine_tail` in the cd.c cd_job_exec style:
 * a pc->state map plus a single dispatch body, so every block leader keeps
 * its psx_slice_block / psx_cyc_* / psx_icache_fetch /
 * psx_check_interrupts_at timing at the SAME resume PC as the generated
 * br2eu_func_* twins in SLES_017.22_full_46.c — device deadlines service
 * inside the coroutine exactly as in generated code. Internal piece edges
 * run as state transitions in the same invocation; external jal/jr exits
 * tail-dispatch via cpu->pc. Dispatch addrs are registered in
 * game/clean_cps.map (all 22 rows name this one symbol).
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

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

/* cd_mc_state_machine_tail — clean CPS port of the cd_mc_state_machine
 * tail pieces (guest 0x80199B10-0x80199D58, parent head 0x80199440 in
 * recon_8019.c). One state per CPS block leader; the 22 clean_cps.map
 * rows (entry yields + every slice/branch resume addr) all land here and
 * state_of picks the block. Transliterated 1:1 from the generated
 * br2eu_func_* twins — same guest ops, delay slots, jal links, and the
 * psx_cyc / psx_slice_block / psx_check_interrupts_at timing calls. */
enum cd_mc_tail_state {
  CD_TAIL_B10 = 0,   /* 0x80199B10 — tail head (parent yield target) */
  CD_TAIL_B30,       /* 0x80199B30 — seq counter update + DMA desc fixup */
  CD_TAIL_B74,       /* 0x80199B74 — MC channel reg poke path A */
  CD_TAIL_B9C,       /* 0x80199B9C — MC channel reg poke path B */
  CD_TAIL_BB8,       /* 0x80199BB8 — channel-entry seq-tag check */
  CD_TAIL_BC8,       /* 0x80199BC8 — tag compare + dispatch */
  CD_TAIL_BD8,       /* 0x80199BD8 — flag clear + param setup */
  CD_TAIL_BF0,       /* 0x80199BF0 — arg build -> C0C */
  CD_TAIL_C0C,       /* 0x80199C0C — jal cd_copy_u32 (ret C14) */
  CD_TAIL_C14,       /* 0x80199C14 — seq counter bump -> C54 */
  CD_TAIL_C30,       /* 0x80199C30 — jal cd_chan_cmd_submit (ret C54) */
  CD_TAIL_C50,       /* 0x80199C50 — jal delay-slot store -> C54 */
  CD_TAIL_C54,       /* 0x80199C54 — state clear -> CF0 */
  CD_TAIL_C78,       /* 0x80199C78 — flag test dispatch */
  CD_TAIL_C8C,       /* 0x80199C8C — arg build -> C94 */
  CD_TAIL_C94,       /* 0x80199C94 — jal cd_copy_u32 (ret CB0) */
  CD_TAIL_CB0,       /* 0x80199CB0 — seq counter bump -> CF0 */
  CD_TAIL_CCC,       /* 0x80199CCC — jal cd_chan_cmd_submit (ret CF0) */
  CD_TAIL_CF0,       /* 0x80199CF0 — status write + result dispatch */
  CD_TAIL_D30,       /* 0x80199D30 — second flag test */
  CD_TAIL_D44,       /* 0x80199D44 — jal cd_dir_entry_finalize (ret D4C) */
  CD_TAIL_D4C,       /* 0x80199D4C — epilogue: jr ra */
};

static enum cd_mc_tail_state cd_mc_tail_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80199B10u: return CD_TAIL_B10;
  case 0x80199B30u: return CD_TAIL_B30;
  case 0x80199B74u: return CD_TAIL_B74;
  case 0x80199B9Cu: return CD_TAIL_B9C;
  case 0x80199BB8u: return CD_TAIL_BB8;
  case 0x80199BC8u: return CD_TAIL_BC8;
  case 0x80199BD8u: return CD_TAIL_BD8;
  case 0x80199BF0u: return CD_TAIL_BF0;
  case 0x80199C0Cu: return CD_TAIL_C0C;
  case 0x80199C14u: return CD_TAIL_C14;
  case 0x80199C30u: return CD_TAIL_C30;
  case 0x80199C50u: return CD_TAIL_C50;
  case 0x80199C54u: return CD_TAIL_C54;
  case 0x80199C78u: return CD_TAIL_C78;
  case 0x80199C8Cu: return CD_TAIL_C8C;
  case 0x80199C94u: return CD_TAIL_C94;
  case 0x80199CB0u: return CD_TAIL_CB0;
  case 0x80199CCCu: return CD_TAIL_CCC;
  case 0x80199CF0u: return CD_TAIL_CF0;
  case 0x80199D30u: return CD_TAIL_D30;
  case 0x80199D44u: return CD_TAIL_D44;
  case 0x80199D4Cu: return CD_TAIL_D4C;
  default: return CD_TAIL_B10;
  }
}

void cd_mc_state_machine_tail(void)
{
  CPUState *cpu = clean_cpu_state();
  enum cd_mc_tail_state st;
  if (!cpu) return;
  st = cd_mc_tail_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {

    case CD_TAIL_B10:
      /* block_80199B10 — at=0x801C0000; *-0x3378=v0; load seq/tag fields */
      if (psx_slice_block(cpu, 0x80199B10u, 8u, 0)) return;
      psx_icache_fetch(cpu, 0x80199B10u);
      psx_cyc_step(cpu, 0x2u);
      at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199B10: 0x3C01801C */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_word(at + -13176, v0);  /* 0x80199B14: 0xAC22CC88 */
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199B18: 0x3C028020 */
      v0 = psx_cyc_load_half(cpu, v0 + -14716, 2, 0x4u);  /* 0x80199B1C: 0x9442C684 */
      psx_icache_fetch(cpu, 0x80199B20u);
      psx_cyc_step(cpu, 0x10u);
      a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199B20: 0x3C048020 */
      a0 = psx_cyc_load_word(cpu, a0 + -14652, 4, 0x10u);  /* 0x80199B24: 0x8C84C6C4 */
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199B28: 0x3C038020 */
      v1 = psx_cyc_load_word(cpu, v1 + -14656, 3, 0x8u);  /* 0x80199B2C: 0x8C63C6C0 */
      st = CD_TAIL_B30; break;  /* fallthrough to split piece */

    case CD_TAIL_B30:
      /* block_80199B30 — seq++ store, descriptor ptr fixup, beq a0==0 */
      if (psx_slice_block(cpu, 0x80199B30u, 17u, 0)) return;
      psx_icache_fetch(cpu, 0x80199B30u);
      psx_cyc_step(cpu, 0x20u);
      a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199B30: 0x3C058020 */
      a1 = psx_cyc_load_word(cpu, a1 + -14684, 5, 0x20u);  /* 0x80199B34: 0x8CA5C6A4 */
      psx_cyc_step(cpu, 0x4u);
      v0++;  /* 0x80199B38: 0x24420001 */
      psx_cyc_step(cpu, 0x10u);
      a0 <<= 5;  /* 0x80199B3C: 0x00042140 */
      psx_icache_fetch(cpu, 0x80199B40u);
      psx_cyc_step(cpu, 0x18u);
      v1 += a0;  /* 0x80199B40: 0x00641821 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199B44: 0x3C018020 */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_half(at + -14716, (uint16_t)v0);  /* 0x80199B48: 0xA422C684 */
      psx_cyc_step(cpu, 0x24u);
      v0 = a1 << 6;  /* 0x80199B4C: 0x00051180 */
      psx_icache_fetch(cpu, 0x80199B50u);
      psx_cyc_step(cpu, 0x24u);
      v0 -= a1;  /* 0x80199B50: 0x00451023 */
      psx_cyc_step(cpu, 0x4u);
      v0 <<= 5;  /* 0x80199B54: 0x00021140 */
      psx_cyc_step(cpu, 0x10u);
      a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199B58: 0x3C048020 */
      a0 = psx_cyc_load_word(cpu, a0 + -14712, 4, 0x10u);  /* 0x80199B5C: 0x8C84C688 */
      psx_icache_fetch(cpu, 0x80199B60u);
      psx_cyc_step(cpu, 0xCu);
      v1 += v0;  /* 0x80199B60: 0x00621821 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199B64: 0x3C018020 */
      psx_cyc_step(cpu, 0xAu);
      cpu->write_word(at + -14660, v1);  /* 0x80199B68: 0xAC23C6BC */
      psx_cyc_step(cpu, 0x11u);
      int cond_80199B6C = (a0 == zero);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_icache_fetch(cpu, 0x80199B70u);
      psx_cyc_step(cpu, 0x100u);
      t0 = 0x11000000u;  /* 0x11000000 */  /* 0x80199B70: 0x3C081100 */
      if (cond_80199B6C) {
        psx_check_interrupts_at(cpu, 0x80199B9Cu);
        st = CD_TAIL_B9C; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199B74u);
      st = CD_TAIL_B74; break;  /* CPS not taken: split */

    case CD_TAIL_B74:
      /* block_80199B74 — MC reg writes via *0x801CCC50 / *0x801CCC54, j BB8 */
      if (psx_slice_block(cpu, 0x80199B74u, 10u, 0)) return;
      psx_icache_fetch(cpu, 0x80199B74u);
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x00020000u;  /* 0x00020000 */  /* 0x80199B74: 0x3C030002 */
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199B78: 0x3C02801C */
      v0 = psx_cyc_load_word(cpu, v0 + -13232, 2, 0x4u);  /* 0x80199B7C: 0x8C42CC50 */
      psx_icache_fetch(cpu, 0x80199B80u);
      psx_cyc_step(cpu, 0x8u);
      v1 |= 0x0943;  /* 0x80199B80: 0x34630943 */
      psx_cyc_step(cpu, 0xCu);
      cpu->write_word(v0, v1);  /* 0x80199B84: 0xAC430000 */
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199B88: 0x3C03801C */
      v1 = psx_cyc_load_word(cpu, v1 + -13228, 3, 0x8u);  /* 0x80199B8C: 0x8C63CC54 */
      psx_icache_fetch(cpu, 0x80199B90u);
      psx_cyc_step(cpu, 0x5u);
      v0 = 4899;  /* 0x80199B90: 0x24021323 */
      psx_cyc_step(cpu, 0x0u);
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0xCu);
      cpu->write_word(v1, v0);  /* 0x80199B98: 0xAC620000 */
      psx_check_interrupts_at(cpu, 0x80199BB8u);
      st = CD_TAIL_BB8; break;  /* CPS j: split */

    case CD_TAIL_B9C:
      /* block_80199B9C — MC reg writes via *0x801CCC50, fall BB8 */
      if (psx_slice_block(cpu, 0x80199B9Cu, 7u, 0)) return;
      psx_icache_fetch(cpu, 0x80199B9Cu);
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x21020000u;  /* 0x21020000 */  /* 0x80199B9C: 0x3C032102 */
      psx_icache_fetch(cpu, 0x80199BA0u);
      psx_cyc_step(cpu, 0x8u);
      v1 |= 0x0843;  /* 0x80199BA0: 0x34630843 */
      psx_cyc_step(cpu, 0x100u);
      t0 = 0x11400000u;  /* 0x11400000 */  /* 0x80199BA4: 0x3C081140 */
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199BA8: 0x3C02801C */
      v0 = psx_cyc_load_word(cpu, v0 + -13232, 2, 0x4u);  /* 0x80199BAC: 0x8C42CC50 */
      psx_icache_fetch(cpu, 0x80199BB0u);
      psx_cyc_step(cpu, 0x100u);
      t0 |= 0x0100;  /* 0x80199BB0: 0x35080100 */
      psx_cyc_step(cpu, 0xCu);
      cpu->write_word(v0, v1);  /* 0x80199BB4: 0xAC430000 */
      st = CD_TAIL_BB8; break;  /* fallthrough to split piece */

    case CD_TAIL_BB8:
      /* block_80199BB8 — v0=lw *0x801EEB18; v1=lh 6(v0); fall BC8 */
      if (psx_slice_block(cpu, 0x80199BB8u, 4u, 0)) return;
      psx_icache_fetch(cpu, 0x80199BB8u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199BB8: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -5352, 2, 0x4u);  /* 0x80199BBC: 0x8C42EB18 */
      psx_icache_fetch(cpu, 0x80199BC0u);
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199BC0: 0x00000000 */
      v1 = psx_cyc_load_half(cpu, v0 + 6, 3, 0x4u);  /* 0x80199BC4: 0x94430006 */
      st = CD_TAIL_BC8; break;  /* fallthrough to split piece */

    case CD_TAIL_BC8:
      /* block_80199BC8 — v0=lh 4(v0); v1--; bne v1,v0 -> C78; delay v1=1 */
      if (psx_slice_block(cpu, 0x80199BC8u, 4u, 0)) return;
      psx_icache_fetch(cpu, 0x80199BC8u);
      v0 = psx_cyc_load_half(cpu, v0 + 4, 2, 0x4u);  /* 0x80199BC8: 0x94420004 */
      psx_cyc_step(cpu, 0x8u);
      v1--;  /* 0x80199BCC: 0x2463FFFF */
      psx_icache_fetch(cpu, 0x80199BD0u);
      psx_cyc_step(cpu, 0xCu);
      int cond_80199BD0 = (v1 != v0);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x9u);
      v1 = 1;  /* 0x80199BD4: 0x24030001 */
      if (cond_80199BD0) {
        psx_check_interrupts_at(cpu, 0x80199C78u);
        st = CD_TAIL_C78; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199BD8u);
      st = CD_TAIL_BD8; break;

    case CD_TAIL_BD8:
      /* block_80199BD8 — *0x801EC69C=v1; beqz *0x801EC6B0 -> C30; delay a2=504 */
      if (psx_slice_block(cpu, 0x80199BD8u, 6u, 0)) return;
      psx_icache_fetch(cpu, 0x80199BD8u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199BD8: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199BDC: 0x8C42C6B0 */
      psx_icache_fetch(cpu, 0x80199BE0u);
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199BE0: 0x3C018020 */
      psx_cyc_step(cpu, 0xAu);
      cpu->write_word(at + -14692, v1);  /* 0x80199BE4: 0xAC23C69C */
      psx_cyc_step(cpu, 0x5u);
      int cond_80199BE8 = (v0 == zero);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x41u);
      a2 = 504;  /* 0x80199BEC: 0x240601F8 */
      if (cond_80199BE8) {
        psx_check_interrupts_at(cpu, 0x80199C30u);
        st = CD_TAIL_C30; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199BF0u);
      st = CD_TAIL_BF0; break;

    case CD_TAIL_BF0:
      /* block_80199BF0 — a3=1; a1=lw *0x801EC6A0; a0=lw *0x801EC6BC;
       * a1<<=11; a1=v0+a1; fall C0C */
      if (psx_slice_block(cpu, 0x80199BF0u, 7u, 0)) return;
      psx_icache_fetch(cpu, 0x80199BF0u);
      psx_cyc_step(cpu, 0x81u);
      a3 = 1;  /* 0x80199BF0: 0x24070001 */
      psx_cyc_step(cpu, 0x20u);
      a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199BF4: 0x3C058020 */
      a1 = psx_cyc_load_word(cpu, a1 + -14688, 5, 0x20u);  /* 0x80199BF8: 0x8CA5C6A0 */
      psx_cyc_step(cpu, 0x10u);
      a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199BFC: 0x3C048020 */
      psx_icache_fetch(cpu, 0x80199C00u);
      a0 = psx_cyc_load_word(cpu, a0 + -14660, 4, 0x10u);  /* 0x80199C00: 0x8C84C6BC */
      psx_cyc_step(cpu, 0x20u);
      a1 <<= 11;  /* 0x80199C04: 0x00052AC0 */
      psx_cyc_step(cpu, 0x24u);
      a1 = v0 + a1;  /* 0x80199C08: 0x00452821 */
      st = CD_TAIL_C0C; break;  /* fallthrough to split piece */

    case CD_TAIL_C0C:
      /* block_80199C0C — jal cd_copy_u32(a0,a1+=32,a2=504,a3=1); ra=C14 */
      if (psx_slice_block(cpu, 0x80199C0Cu, 2u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C0Cu);
      psx_cyc_step(cpu, 0x80000000u);
      ra = 0x80199C14u;  /* jal link before delay slot */
      /* delay slot (always executes) */
      psx_icache_fetch(cpu, 0x80199C10u);
      psx_cyc_step(cpu, 0x20u);
      a1 += 32;  /* 0x80199C10: 0x24A50020 */
      psx_check_interrupts_at(cpu, 0x80199D5Cu);
      cpu->pc = 0x80199D5Cu; return;  /* CPS jal -> cd_copy_u32 (0x80199D5C) */

    case CD_TAIL_C14:
      /* block_80199C14 — v0=lw *0x801EC6A0; v0++; store; j C54 */
      if (psx_slice_block(cpu, 0x80199C14u, 7u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C14u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C14: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199C18: 0x8C42C6A0 */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199C1C: 0x00000000 */
      psx_icache_fetch(cpu, 0x80199C20u);
      psx_cyc_step(cpu, 0x4u);
      v0++;  /* 0x80199C20: 0x24420001 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199C24: 0x3C018020 */
      psx_cyc_step(cpu, 0x0u);
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_word(at + -14688, v0);  /* 0x80199C2C: 0xAC22C6A0 */
      psx_check_interrupts_at(cpu, 0x80199C54u);
      st = CD_TAIL_C54; break;  /* CPS j: split */

    case CD_TAIL_C30:
      /* block_80199C30 — jal cd_chan_cmd_submit(a0=3,a1=desc+0x20,a2=0,
       * a3=504, stack t0/v1/0); ra=C54; delay sw zero,24(sp) @C50 */
      if (psx_slice_block(cpu, 0x80199C30u, 9u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C30u);
      psx_cyc_step(cpu, 0x11u);
      a0 = 3;  /* 0x80199C30: 0x24040003 */
      psx_cyc_step(cpu, 0x41u);
      a2 = zero;  /* 0x80199C34: 0x00003021 */
      psx_cyc_step(cpu, 0x20u);
      a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C38: 0x3C058020 */
      a1 = psx_cyc_load_word(cpu, a1 + -14660, 5, 0x20u);  /* 0x80199C3C: 0x8CA5C6BC */
      psx_icache_fetch(cpu, 0x80199C40u);
      psx_cyc_step(cpu, 0x81u);
      a3 = 504;  /* 0x80199C40: 0x240701F8 */
      psx_cyc_step(cpu, 0x20000100u);
      cpu->write_word(sp + 16, t0);  /* 0x80199C44: 0xAFA80010 */
      psx_cyc_step(cpu, 0x20000008u);
      cpu->write_word(sp + 20, v1);  /* 0x80199C48: 0xAFA30014 */
      psx_cyc_step(cpu, 0x80000000u);
      ra = 0x80199C54u;  /* jal link before delay slot */
      /* delay slot (always executes) */
      psx_icache_fetch(cpu, 0x80199C50u);
      psx_cyc_step(cpu, 0x20000001u);
      cpu->write_word(sp + 24, zero);  /* 0x80199C50: 0xAFA00018 */
      psx_check_interrupts_at(cpu, 0x80199D88u);
      cpu->pc = 0x80199D88u; return;  /* CPS jal -> cd_chan_cmd_submit (0x80199D88) */

    case CD_TAIL_C50:
      /* block_80199C50 — jal delay-slot store: sw zero,24(sp); fall C54 */
      if (psx_slice_block(cpu, 0x80199C50u, 1u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C50u);
      psx_cyc_step(cpu, 0x20000001u);
      cpu->write_word(sp + 24, zero);  /* 0x80199C50: 0xAFA00018 */
      st = CD_TAIL_C54; break;  /* fallthrough to split piece */

    case CD_TAIL_C54:
      /* block_80199C54 — clear seq/tag state cells; j CF0 */
      if (psx_slice_block(cpu, 0x80199C54u, 9u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C54u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C54: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14704, 2, 0x4u);  /* 0x80199C58: 0x8C42C690 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199C5C: 0x3C018020 */
      psx_icache_fetch(cpu, 0x80199C60u);
      psx_cyc_step(cpu, 0x3u);
      cpu->write_half(at + -14716, (uint16_t)zero);  /* 0x80199C60: 0xA420C684 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199C64: 0x3C018020 */
      psx_cyc_step(cpu, 0x3u);
      cpu->write_word(at + -14720, zero);  /* 0x80199C68: 0xAC20C680 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199C6C: 0x3C018020 */
      psx_icache_fetch(cpu, 0x80199C70u);
      psx_cyc_step(cpu, 0x0u);
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_word(at + -14696, v0);  /* 0x80199C74: 0xAC22C698 */
      psx_check_interrupts_at(cpu, 0x80199CF0u);
      st = CD_TAIL_CF0; break;  /* CPS j: split */

    case CD_TAIL_C78:
      /* block_80199C78 — v0=lw *0x801EC6B0; beqz -> CCC; delay a2=504 */
      if (psx_slice_block(cpu, 0x80199C78u, 5u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C78u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C78: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199C7C: 0x8C42C6B0 */
      psx_icache_fetch(cpu, 0x80199C80u);
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199C80: 0x00000000 */
      psx_cyc_step(cpu, 0x5u);
      int cond_80199C84 = (v0 == zero);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x41u);
      a2 = 504;  /* 0x80199C88: 0x240601F8 */
      if (cond_80199C84) {
        psx_check_interrupts_at(cpu, 0x80199CCCu);
        st = CD_TAIL_CCC; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199C8Cu);
      st = CD_TAIL_C8C; break;

    case CD_TAIL_C8C:
      /* block_80199C8C — a3=0; a1=0x80200000; fall C94 */
      if (psx_slice_block(cpu, 0x80199C8Cu, 2u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C8Cu);
      psx_cyc_step(cpu, 0x81u);
      a3 = zero;  /* 0x80199C8C: 0x00003821 */
      psx_icache_fetch(cpu, 0x80199C90u);
      psx_cyc_step(cpu, 0x20u);
      a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C90: 0x3C058020 */
      st = CD_TAIL_C94; break;  /* fallthrough to split piece */

    case CD_TAIL_C94:
      /* block_80199C94 — a1=lw *0x801EC6A0; a0=lw *0x801EC6BC;
       * a1<<=11; a1=v0+a1; jal cd_copy_u32; ra=CB0; delay a1+=32 */
      if (psx_slice_block(cpu, 0x80199C94u, 7u, 0)) return;
      psx_icache_fetch(cpu, 0x80199C94u);
      a1 = psx_cyc_load_word(cpu, a1 + -14688, 5, 0x20u);  /* 0x80199C94: 0x8CA5C6A0 */
      psx_cyc_step(cpu, 0x10u);
      a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199C98: 0x3C048020 */
      a0 = psx_cyc_load_word(cpu, a0 + -14660, 4, 0x10u);  /* 0x80199C9C: 0x8C84C6BC */
      psx_icache_fetch(cpu, 0x80199CA0u);
      psx_cyc_step(cpu, 0x20u);
      a1 <<= 11;  /* 0x80199CA0: 0x00052AC0 */
      psx_cyc_step(cpu, 0x24u);
      a1 = v0 + a1;  /* 0x80199CA4: 0x00452821 */
      psx_cyc_step(cpu, 0x80000000u);
      ra = 0x80199CB0u;  /* jal link before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x20u);
      a1 += 32;  /* 0x80199CAC: 0x24A50020 */
      psx_check_interrupts_at(cpu, 0x80199D5Cu);
      cpu->pc = 0x80199D5Cu; return;  /* CPS jal -> cd_copy_u32 (0x80199D5C) */

    case CD_TAIL_CB0:
      /* block_80199CB0 — v0=lw *0x801EC6A0; v0++; store; j CF0 */
      if (psx_slice_block(cpu, 0x80199CB0u, 7u, 0)) return;
      psx_icache_fetch(cpu, 0x80199CB0u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199CB0: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199CB4: 0x8C42C6A0 */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199CB8: 0x00000000 */
      psx_cyc_step(cpu, 0x4u);
      v0++;  /* 0x80199CBC: 0x24420001 */
      psx_icache_fetch(cpu, 0x80199CC0u);
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199CC0: 0x3C018020 */
      psx_cyc_step(cpu, 0x0u);
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_word(at + -14688, v0);  /* 0x80199CC8: 0xAC22C6A0 */
      psx_check_interrupts_at(cpu, 0x80199CF0u);
      st = CD_TAIL_CF0; break;  /* CPS j: split */

    case CD_TAIL_CCC:
      /* block_80199CCC — jal cd_chan_cmd_submit(a0=3,a1=desc+0x20,a2=0,
       * a3=504, stack t0/0/0); ra=CF0; delay sw zero,24(sp) @CEC */
      if (psx_slice_block(cpu, 0x80199CCCu, 9u, 0)) return;
      psx_icache_fetch(cpu, 0x80199CCCu);
      psx_cyc_step(cpu, 0x11u);
      a0 = 3;  /* 0x80199CCC: 0x24040003 */
      psx_icache_fetch(cpu, 0x80199CD0u);
      psx_cyc_step(cpu, 0x41u);
      a2 = zero;  /* 0x80199CD0: 0x00003021 */
      psx_cyc_step(cpu, 0x20u);
      a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199CD4: 0x3C058020 */
      a1 = psx_cyc_load_word(cpu, a1 + -14660, 5, 0x20u);  /* 0x80199CD8: 0x8CA5C6BC */
      psx_cyc_step(cpu, 0x81u);
      a3 = 504;  /* 0x80199CDC: 0x240701F8 */
      psx_icache_fetch(cpu, 0x80199CE0u);
      psx_cyc_step(cpu, 0x20000100u);
      cpu->write_word(sp + 16, t0);  /* 0x80199CE0: 0xAFA80010 */
      psx_cyc_step(cpu, 0x20000001u);
      cpu->write_word(sp + 20, zero);  /* 0x80199CE4: 0xAFA00014 */
      psx_cyc_step(cpu, 0x80000000u);
      ra = 0x80199CF0u;  /* jal link before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x20000001u);
      cpu->write_word(sp + 24, zero);  /* 0x80199CEC: 0xAFA00018 */
      psx_check_interrupts_at(cpu, 0x80199D88u);
      cpu->pc = 0x80199D88u; return;  /* CPS jal -> cd_chan_cmd_submit (0x80199D88) */

    case CD_TAIL_CF0:
      /* block_80199CF0 — MC status writes; v0=*0x801EC6A4; v1=*0x801EC6B0;
       * v0++; store; beqz v1 -> D4C; delay store; else D30 */
      if (psx_slice_block(cpu, 0x80199CF0u, 16u, 0)) return;
      psx_icache_fetch(cpu, 0x80199CF0u);
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199CF0: 0x3C03801C */
      v1 = psx_cyc_load_word(cpu, v1 + -13228, 3, 0x8u);  /* 0x80199CF4: 0x8C63CC54 */
      psx_cyc_step(cpu, 0x5u);
      v0 = 4901;  /* 0x80199CF8: 0x24021325 */
      psx_cyc_step(cpu, 0xCu);
      cpu->write_word(v1, v0);  /* 0x80199CFC: 0xAC620000 */
      psx_icache_fetch(cpu, 0x80199D00u);
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199D00: 0x3C038020 */
      v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x80199D04: 0x8C63EB18 */
      psx_cyc_step(cpu, 0x5u);
      v0 = 3;  /* 0x80199D08: 0x24020003 */
      psx_cyc_step(cpu, 0xCu);
      cpu->write_half(v1, (uint16_t)v0);  /* 0x80199D0C: 0xA4620000 */
      psx_icache_fetch(cpu, 0x80199D10u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199D10: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14684, 2, 0x4u);  /* 0x80199D14: 0x8C42C6A4 */
      psx_cyc_step(cpu, 0x8u);
      v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199D18: 0x3C038020 */
      v1 = psx_cyc_load_word(cpu, v1 + -14672, 3, 0x8u);  /* 0x80199D1C: 0x8C63C6B0 */
      psx_icache_fetch(cpu, 0x80199D20u);
      psx_cyc_step(cpu, 0x4u);
      v0++;  /* 0x80199D20: 0x24420001 */
      psx_cyc_step(cpu, 0x2u);
      at = 0x80200000u;  /* 0x80200000 */  /* 0x80199D24: 0x3C018020 */
      psx_cyc_step(cpu, 0x9u);
      int cond_80199D28 = (v1 == zero);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x6u);
      cpu->write_word(at + -14684, v0);  /* 0x80199D2C: 0xAC22C6A4 */
      if (cond_80199D28) {
        psx_check_interrupts_at(cpu, 0x80199D4Cu);
        st = CD_TAIL_D4C; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199D30u);
      st = CD_TAIL_D30; break;

    case CD_TAIL_D30:
      /* block_80199D30 — v0=lw *0x801EC69C; beqz -> D4C; delay nop */
      if (psx_slice_block(cpu, 0x80199D30u, 5u, 0)) return;
      psx_icache_fetch(cpu, 0x80199D30u);
      psx_cyc_step(cpu, 0x4u);
      v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199D30: 0x3C028020 */
      v0 = psx_cyc_load_word(cpu, v0 + -14692, 2, 0x4u);  /* 0x80199D34: 0x8C42C69C */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199D38: 0x00000000 */
      psx_cyc_step(cpu, 0x5u);
      int cond_80199D3C = (v0 == zero);  /* save branch cond before delay slot */
      /* delay slot (always executes) */
      psx_icache_fetch(cpu, 0x80199D40u);
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199D40: 0x00000000 */
      if (cond_80199D3C) {
        psx_check_interrupts_at(cpu, 0x80199D4Cu);
        st = CD_TAIL_D4C; break;  /* CPS taken: split */
      }
      psx_check_interrupts_at(cpu, 0x80199D44u);
      st = CD_TAIL_D44; break;

    case CD_TAIL_D44:
      /* block_80199D44 — jal cd_dir_entry_finalize; ra=D4C; delay nop */
      if (psx_slice_block(cpu, 0x80199D44u, 2u, 0)) return;
      psx_icache_fetch(cpu, 0x80199D44u);
      psx_cyc_step(cpu, 0x80000000u);
      ra = 0x80199D4Cu;  /* jal link before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199D48: 0x00000000 */
      psx_check_interrupts_at(cpu, 0x801990F0u);
      cpu->pc = 0x801990F0u; return;  /* CPS jal -> cd_dir_entry_finalize (0x801990F0) */

    case CD_TAIL_D4C:
      /* block_80199D4C — epilogue: lw ra,56(sp); sp+=64; jr ra; delay nop */
      if (psx_slice_block(cpu, 0x80199D4Cu, 4u, 0)) return;
      psx_icache_fetch(cpu, 0x80199D4Cu);
      ra = psx_cyc_load_word(cpu, sp + 56, 31, 0x20000000u);  /* 0x80199D4C: 0x8FBF0038 */
      psx_icache_fetch(cpu, 0x80199D50u);
      psx_cyc_step(cpu, 0x20000000u);
      sp += 64;  /* 0x80199D50: 0x27BD0040 */
      psx_cyc_step(cpu, 0x80000001u);
      uint32_t jt_80199D54 = ra;  /* latch indirect target before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x80199D58: 0x00000000 */
      psx_check_interrupts_at(cpu, jt_80199D54);
      cpu->pc = jt_80199D54; return;  /* CPS: jr $ra */
    }
  }
}
