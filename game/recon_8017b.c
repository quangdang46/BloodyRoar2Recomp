/* recon_8017b.c — clean-room reconstruction of guest range
 * 0x80178000-0x8017FFFF (worktree orch-w5-e05; w5e02 owns 0x80170-0x80177).
 *
 * Faithful clean-C ports of functions still covered by cps_ transliterations
 * in game/cps_clean.c. Each port takes over its guest entry addr via
 * game/renames.map + gen_clean_table.py; the cps_<addr> def remains as
 * unreachable shadow code (expected — same class as the shadowed delegates
 * in proof/generated_zero_audit.md).
 *
 * Leaf ports keep the guest `jr $ra` interrupt check
 * (psx_check_interrupts_at with resume = $ra) exactly like the cps_ body
 * they replace; the CLEAN_ENT_CPS wrapper converts the untouched cpu->pc
 * back to $ra on return.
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

/* ======== part_field4c_clear (guest 0x80179A60) ========
 * br2eu_func_80179A60 — single block, 12 bytes:
 *   sw zero, 0x4C(a1)        0x80179A60: 0xACA0004C
 *   jr ra  (delay: nop)      0x80179A64/68
 * Clears the +0x4C word of the a1 record and returns. */
void part_field4c_clear(void)
{
    CPUState *cpu = clean_cpu_state();
    if (!cpu) return;
    cpu->write_word(cpu->gpr[5] + 76u, cpu->gpr[0]);  /* sw zero,0x4C(a1) */
    psx_check_interrupts_at(cpu, cpu->gpr[31]);        /* jr $ra resume check */
}

/* ======== desc_u16pair_dispatch (guest 0x8017B8D4) ========
 * Descriptor-script op tail shared by the 0x8017B8xx walkers: v1 = op
 * index (0-10, callers mask the opcode nibble); a2 = source record cursor,
 * a0 = destination record. Jump table @0x8012282C[v1] selects one of the
 * u16-pair field writes into a0+0x8A..0x98 (raw copy from a2+2/+4, sum with
 * a0+0x70/+0x74, scaled (a1<<7)/h(a2+4), sign-extended adds with clamps
 * [-1280,4096] and *src>>7); v1>=11 returns unmodified. Epilogue:
 * v0 = a2+6 (3-halfword op consumed), jr $ra. Sibling leaves:
 * desc_ret_a2p6 (0x8017B8B4) / desc_ret_a2p6_b.
 *
 * ATOMIC clean port (was a 19-block CPS transliteration): the guest
 * `jr $v0` table dispatch is a switch on the loaded target, every guest
 * branch edge stays a plain goto behind the same psx_check_interrupts_at
 * resume points (delay-slot gpr writes land BEFORE the check, exactly like
 * the CPS blocks), and the whole clean_cps.map cluster is retired — an IRQ
 * taken at a check resumes through the generated block at resume_pc,
 * exactly like the CPS coroutine did. All mutable state lives in
 * cpu->gpr[]/guest RAM so scheduler longjmps preserve it. */
void desc_u16pair_dispatch(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* block 0x8017B8D4 — v1 < 11 gate; delay slot presets v0 = table base hi */
    v0 = v1 < (uint32_t)11;
    {
        int cond = (v0 == zero);            /* bnez -> table dispatch */
        v0 = 0x80120000u;                   /* delay: lui v0,0x8012 */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017BA34u);
            goto block_8017BA34;            /* v1 >= 11: unmodified return */
        }
        psx_check_interrupts_at(cpu, 0x8017B8E0u);
    }

    /* block 0x8017B8E0 — jt = table_8012282C[v1]; IRQ check on the case
     * addr (resume lands in the generated case block), then dispatch. */
    v0 += 10284;                            /* v0 = 0x8012282C */
    v1 <<= 2;
    v1 += v0;
    v0 = cpu->read_word(v1);                /* v0 = jt target */
    psx_check_interrupts_at(cpu, v0);
    switch (v0) {
      case 0x8017B8FCu: goto block_8017B8FC;
      case 0x8017B914u: goto block_8017B914;
      case 0x8017B92Cu: goto block_8017B92C;
      case 0x8017B944u: goto block_8017B944;
      case 0x8017B950u: goto block_8017B950;
      case 0x8017B98Cu: goto block_8017B98C;
      case 0x8017B9B4u: goto block_8017B9B4;
      case 0x8017B9C0u: goto block_8017B9C0;
      case 0x8017B9CCu: goto block_8017B9CC;
      case 0x8017B9DCu: goto block_8017B9DC;
      case 0x8017BA18u: goto block_8017BA18;
      default:         goto block_8017BA34; /* unreachable: ROM table */
    }

block_8017B8FC:                            /* op 0: copy pair -> +0x8A/+0x8C */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 138, (uint16_t)v0);
    v0 = cpu->read_half(a2 + 4);
    cpu->write_half(a0 + 140, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B914:                            /* op 1: copy pair -> +0x96/+0x98 */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 150, (uint16_t)v0);
    v0 = cpu->read_half(a2 + 4);
    cpu->write_half(a0 + 152, (uint16_t)v0);
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B92C:                            /* op 2: copy pair -> +0x90/+0x92 */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 144, (uint16_t)v0);
    v0 = cpu->read_half(a2 + 4);
    cpu->write_half(a0 + 146, (uint16_t)v0);
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B944:                            /* op 3: copy half -> +0x8E */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 142, (uint16_t)v0);
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B950:                            /* op 4: h+0x74 = min(sxt h+0x76,
                                               sxt h(a2+2)); h+0x98 =
                                               (a1<<7) / sxt h(a2+4) */
    v0 = cpu->read_half(a0 + 116);          /* lhu — zero-extended */
    a1 = (int32_t)(int16_t)cpu->read_half(a0 + 118);
    cpu->write_half(a0 + 150, (uint16_t)v0);
    v1 = (int32_t)(int16_t)cpu->read_half(a2 + 2);
    if ((int32_t)v1 < (int32_t)a1) {        /* slt v1,a1 — signed */
        psx_check_interrupts_at(cpu, 0x8017B970u);
        a1 = v1;                            /* block 0x8017B970: a1 = v1 */
    } else {
        psx_check_interrupts_at(cpu, 0x8017B974u);
    }
    /* block 0x8017B974 */
    v1 = (int32_t)(int16_t)cpu->read_half(a2 + 4);
    v0 = a1 << 7;
    if (v1 != 0) { cpu->lo = (uint32_t)((int32_t)v0 / (int32_t)v1); cpu->hi = (uint32_t)((int32_t)v0 % (int32_t)v1); } else { cpu->lo = ((int32_t)v0 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)v0; }
    psx_muldiv_set(cpu, 37u);
    v0 = cpu->lo;
    psx_muldiv_stall(cpu);
    cpu->write_half(a0 + 152, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B98C:                            /* op 5: h+0x96 = sext12(h+0x70 +
                                               sxt h(a2+2)); h+0x98 = h(a2+4) */
    v0 = (int32_t)(int16_t)cpu->read_half(a0 + 112);
    v1 = (int32_t)(int16_t)cpu->read_half(a2 + 2);
    v0 += v1;
    v0 <<= 20;
    v0 = (int32_t)v0 >> 20;                  /* sign-extend low 12 bits */
    cpu->write_half(a0 + 150, (uint16_t)v0);
    v0 = cpu->read_half(a2 + 4);
    cpu->write_half(a0 + 152, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B9B4:                            /* op 6: copy half -> +0x96 */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 150, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B9C0:                            /* op 7: copy half -> +0x92 */
    v0 = cpu->read_half(a2 + 2);
    cpu->write_half(a0 + 146, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017B9CC:                            /* op 8: h+0x98 += h(a2+2) */
    v0 = cpu->read_half(a0 + 152);
    v1 = cpu->read_half(a2 + 2);
    v0 += v1;
    psx_check_interrupts_at(cpu, 0x8017BA30u);
    goto block_8017BA30;

block_8017B9DC:                            /* op 9: h+0x98 += h(a2+2) then
                                               clamp sext16 result to
                                               [-1280, 4096] */
    v0 = cpu->read_half(a0 + 152);
    v1 = cpu->read_half(a2 + 2);
    v0 += v1;
    cpu->write_half(a0 + 152, (uint16_t)v0); /* unclamped sum first */
    v0 <<= 16;
    v1 = (int32_t)v0 >> 16;                  /* sext16 of the sum */
    v0 = (int32_t)v1 < 4097;
    {
        int cond = (v0 == zero);            /* v1 >= 4097 -> high clamp */
        v0 = 4096;                          /* delay slot: clamp value */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017BA30u);
            goto block_8017BA30;            /* store 4096 via shared tail */
        }
        psx_check_interrupts_at(cpu, 0x8017BA04u);
        goto block_8017BA04;
    }

block_8017BA04:                            /* op 9 low clamp: v1 < -1280? */
    v0 = (int32_t)v1 < -1280;
    {
        int cond = (v0 == zero);            /* v1 >= -1280 -> keep sum */
        v0 = (uint32_t)-1280;               /* delay slot: clamp value */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017BA34u);
            goto block_8017BA34;
        }
        psx_check_interrupts_at(cpu, 0x8017BA10u);
    }

block_8017BA10:                            /* store the -1280 clamp */
    cpu->write_half(a0 + 152, (uint16_t)v0); /* delay slot write */
    psx_check_interrupts_at(cpu, 0x8017BA34u);
    goto block_8017BA34;

block_8017BA18:                            /* op 10: h+0x98 =
                                                (sxt h+0x98 * sxt h(a2+2))
                                                >> 7 (mult hi:lo) */
    v1 = (int32_t)(int16_t)cpu->read_half(a0 + 152);
    v0 = (int32_t)(int16_t)cpu->read_half(a2 + 2);
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));
    a3 = cpu->lo;
    psx_muldiv_stall(cpu);
    v0 = (int32_t)a3 >> 7;
    /* fall through to block_8017BA30 — no check on this edge */

block_8017BA30:                            /* shared h+0x98 store tail */
    cpu->write_half(a0 + 152, (uint16_t)v0);
    /* fall through to block_8017BA34 — no check on this edge */

block_8017BA34:                            /* shared epilogue: delay slot
                                               v0 = a2+6, jr $ra */
    v0 = a2 + 6;
    psx_check_interrupts_at(cpu, ra);
    cpu->pc = ra; return;
}

/* ======== desc_flagcond_store (guest 0x8017E6B0) ========
 * Descriptor-script condition op tail: v1 selects the predicate over the
 * a0 record — flag word a0+0x58 sign/bit tests and signed-half compares
 * against a0+0xB8/+0xBA/+0xBC (plus the 0x0800 / 0x08030000 masks) —
 * producing v1 = 0/1 stored as a word at a1+0x94. Reached via CPS j: split
 * from cps_8017e628's opcode decode (v0=1 preset for the default arm).
 * Selector map: v1==v0(incoming) -> 0x8017E704 arm; v1<2 -> v1==0 tests
 * h+0xBA else bare return; v1==2 -> h+0xBC arm; v1==3 -> flag-bit arm;
 * v1>=4 -> bare return. Arms compute v1 = 0/1 into a1+0x94; the two bare
 * returns skip the store. Epilogue: v0 = a2+2 (2-byte op consumed),
 * jr $ra.
 *
 * ATOMIC clean port (was an 18-block CPS transliteration): same
 * psx_check_interrupts_at resume points, plain gotos for guest edges,
 * whole clean_cps.map cluster retired — IRQ resume goes through the
 * generated block at resume_pc. */
void desc_flagcond_store(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* block 0x8017E6B0 — top dispatch: v1 == incoming v0 ? */
    {
        int cond = (v1 == v0);
        v0 = (int32_t)v1 < 2;               /* delay: slti v0,v1,2 */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E704u);
            goto block_8017E704;
        }
        psx_check_interrupts_at(cpu, 0x8017E6B8u);
    }

    /* block 0x8017E6B8 — !(v1 < 2) i.e. v1 >= 2 ? (v0 == 0) */
    {
        int cond = (v0 == zero);
        v0 = 2;                             /* delay: li v0,2 */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E6D0u);
            goto block_8017E6D0;
        }
        psx_check_interrupts_at(cpu, 0x8017E6C0u);
    }

    /* block 0x8017E6C0 — v1 == 0 ? (v0 = a2+2 preset either way) */
    {
        int cond = (v1 == zero);
        v0 = a2 + 2;                        /* delay: v0 = next cursor */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E6E8u);
            goto block_8017E6E8;
        }
        psx_check_interrupts_at(cpu, 0x8017E6C8u);
    }

    /* block 0x8017E6C8 — v1 == 1 (and != incoming v0): bare return,
     * no store; v0 already = a2+2 */
    psx_check_interrupts_at(cpu, 0x8017E774u);
    goto block_8017E774;

block_8017E6D0:
    /* block 0x8017E6D0 — v1 == 2 ? (v0 = 3 preset) */
    {
        int cond = (v1 == v0);
        v0 = 3;                             /* delay: li v0,3 */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E730u);
            goto block_8017E730;
        }
        psx_check_interrupts_at(cpu, 0x8017E6D8u);
    }

    /* block 0x8017E6D8 — v1 == 3 ? (v0 = a2+2 preset either way) */
    {
        int cond = (v1 == v0);
        v0 = a2 + 2;                        /* delay: v0 = next cursor */
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E74Cu);
            goto block_8017E74C;
        }
        psx_check_interrupts_at(cpu, 0x8017E6E0u);
    }

    /* block 0x8017E6E0 — v1 >= 4: bare return, no store */
    psx_check_interrupts_at(cpu, 0x8017E774u);
    goto block_8017E774;

    /* ---- predicate arms: each leaves v1 = 0/1, falls into store ---- */

block_8017E6E8:
    /* block 0x8017E6E8 — v1==0 arm: flag word a0+0x58 >= 0 -> v1=0;
     * else v1 = (sxt h+0xBA > 0) */
    v0 = cpu->read_word(a0 + 88);
    v1 = zero;
    {
        int cond = ((int32_t)v0 >= 0);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E76Cu);
            goto block_8017E76C;
        }
        psx_check_interrupts_at(cpu, 0x8017E6F8u);
    }
    /* block 0x8017E6F8 */
    v0 = (int32_t)(int16_t)cpu->read_half(a0 + 186);
    v1 = v1 < v0;                           /* delay-slot slti -> v1 */
    psx_check_interrupts_at(cpu, 0x8017E76Cu);
    goto block_8017E76C;

block_8017E704:
    /* block 0x8017E704 — v1==incoming-v0 arm: flag >= 0 -> v1=0;
     * else h+0xBA != 0 -> v1=0, else v1 = (sxt h+0xB8 > 0) */
    v0 = cpu->read_word(a0 + 88);
    v1 = zero;
    {
        int cond = ((int32_t)v0 >= 0);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E76Cu);
            goto block_8017E76C;
        }
        psx_check_interrupts_at(cpu, 0x8017E714u);
    }
    /* block 0x8017E714 */
    v0 = (int32_t)(int16_t)cpu->read_half(a0 + 186);
    {
        int cond = (v0 != zero);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E76Cu);
            goto block_8017E76C;            /* h+0xBA nonzero -> v1 = 0 */
        }
        psx_check_interrupts_at(cpu, 0x8017E724u);
    }
    /* block 0x8017E724 */
    v0 = (int32_t)(int16_t)cpu->read_half(a0 + 184);
    v1 = v1 < v0;                           /* delay-slot slti -> v1 */
    psx_check_interrupts_at(cpu, 0x8017E76Cu);
    goto block_8017E76C;

block_8017E730:
    /* block 0x8017E730 — v1==2 arm: flag >= 0 -> v1=0;
     * else v1 = (sxt h+0xBC > 0) */
    v0 = cpu->read_word(a0 + 88);
    v1 = zero;
    {
        int cond = ((int32_t)v0 >= 0);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E76Cu);
            goto block_8017E76C;
        }
        psx_check_interrupts_at(cpu, 0x8017E740u);
    }
    /* block 0x8017E740 */
    v0 = (int32_t)(int16_t)cpu->read_half(a0 + 188);
    v1 = (int32_t)v1 < (int32_t)v0;
    psx_check_interrupts_at(cpu, 0x8017E76Cu);
    goto block_8017E76C;

block_8017E74C:
    /* block 0x8017E74C — v1==3 arm: a0 = flag word; bit 0x0800 set ->
     * v1=0; else v1 = (a0 & 0x08030000) != 0 */
    a0 = cpu->read_word(a0 + 88);
    v0 = a0 & 0x0800;
    v1 = zero;
    {
        int cond = (v0 != zero);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8017E76Cu);
            goto block_8017E76C;
        }
        psx_check_interrupts_at(cpu, 0x8017E760u);
    }
    /* block 0x8017E760 */
    v0 = 0x08030000u;
    v0 = a0 & v0;
    v1 = v1 < v0;                           /* delay-slot slti -> v1 */
    /* fall through to block_8017E76C — no check on this edge */

block_8017E76C:
    /* block 0x8017E76C — store predicate result, preset return cursor */
    cpu->write_word(a1 + 148, v1);
    v0 = a2 + 2;                            /* delay slot: v0 = a2+2 */
    /* fall through to block_8017E774 — no check on this edge */

block_8017E774:
    /* block 0x8017E774 — shared epilogue: jr $ra */
    psx_check_interrupts_at(cpu, ra);
    cpu->pc = ra; return;
}
