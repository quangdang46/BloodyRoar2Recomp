/* recon_80138.c — clean-room reconstruction of guest range
 * 0x80138000-0x8013FFFF (unowned gap between w5e01's 0x80137 band and
 * w6e00's 0x80134-0x80136 / w5e04's 0x80140+ bands).
 *
 * Faithful clean-C ports of functions still covered by cps_ transliterations
 * in game/cps_clean.c. Each port takes over its guest entry addr via
 * game/renames.map + game/clean_cps.map + gen_clean_table.py; the cps_<addr>
 * defs remain as unreachable shadow code.
 *
 * Coroutine-style ports keep the guest `psx_check_interrupts_at` yield points
 * and the cpu->pc continuation switch exactly like the cps_ bodies they
 * replace; the CLEAN_ENT_CPS wrapper hands the fn cpu->pc == the dispatched
 * addr on entry and converts an untouched cpu->pc back to $ra on return.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern int      br2_bail_pending(void);
extern int      clean_try_dispatch(CPUState *cpu, uint32_t addr);
extern void     psx_dispatch_call(CPUState *cpu, uint32_t target_addr,
                                  uint32_t return_addr);

/* MIPS unaligned word accessors — same contract as cps_clean.c's br2_lwl/lwr/
 * swl/swr (MMIO-aware cpu read/write path, no per-access cycle charge). */
static inline uint32_t wb_lwl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return (rt_value & 0x00FFFFFFu) | (word << 24);
        case 1: return (rt_value & 0x0000FFFFu) | (word << 16);
        case 2: return (rt_value & 0x000000FFu) | (word << 8);
        default: return word;
    }
}
static inline uint32_t wb_lwr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return word;
        case 1: return (rt_value & 0xFF000000u) | (word >> 8);
        case 2: return (rt_value & 0xFFFF0000u) | (word >> 16);
        default: return (rt_value & 0xFFFFFF00u) | (word >> 24);
    }
}
static inline void wb_swl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = (word & 0xFFFFFF00u) | (rt_value >> 24); break;
        case 1: word = (word & 0xFFFF0000u) | (rt_value >> 16); break;
        case 2: word = (word & 0xFF000000u) | (rt_value >> 8); break;
        default: word = rt_value; break;
    }
    cpu->write_word(aligned, word);
}
static inline void wb_swr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = rt_value; break;
        case 1: word = (word & 0x000000FFu) | (rt_value << 8); break;
        case 2: word = (word & 0x0000FFFFu) | (rt_value << 16); break;
        default: word = (word & 0x00FFFFFFu) | (rt_value << 24); break;
    }
    cpu->write_word(aligned, word);
}

/* wb_lw_pair / wb_sw_pair — the guest unaligned-word idioms: a lwl at
 * addr+3 followed by lwr at addr (load), or swl at addr+3 followed by
 * swr at addr (store). The load keeps the incoming rt_value chain exactly
 * like the CPS bodies (untouched byte lanes of rt survive, per MIPS
 * lwl/lwr semantics); the store order matches the generated swl-then-swr
 * sequence. Same cpu-> MMIO path, same op order — no psx_* calls inside,
 * so IRQ fidelity is unaffected. */
static inline uint32_t wb_lw_pair(CPUState *cpu, uint32_t addr, uint32_t rt)
{
    rt = wb_lwl(cpu, addr + 3u, rt);
    return wb_lwr(cpu, addr, rt);
}
static inline void wb_sw_pair(CPUState *cpu, uint32_t addr, uint32_t v)
{
    wb_swl(cpu, addr + 3u, v);
    wb_swr(cpu, addr, v);
}

/* wb_gte_load_ctrl5 / wb_gte_load_ctrl8 — the repeated "push a 20/32-byte
 * matrix into the GTE control registers with a psx_gte_stall before every
 * register write" sequences in anim_workblock_tick. Register write order
 * and stall placement are identical to the inlined CPS blocks; there are
 * no psx_check_interrupts_at points inside, so folding them changes no
 * yield/resume behaviour. */
static void wb_gte_load_ctrl5(CPUState *cpu, uint32_t m)
{
    uint32_t w0 = cpu->read_word(m);
    uint32_t w1 = cpu->read_word(m + 4u);
    psx_gte_stall(cpu);
    cpu->gte_ctrl[0] = w0;
    psx_gte_stall(cpu);
    cpu->gte_ctrl[1] = w1;
    w0 = cpu->read_word(m + 8u);
    w1 = cpu->read_word(m + 12u);
    uint32_t w2 = cpu->read_word(m + 16u);
    psx_gte_stall(cpu);
    cpu->gte_ctrl[2] = w0;
    psx_gte_stall(cpu);
    cpu->gte_ctrl[3] = w1;
    psx_gte_stall(cpu);
    gte_write_ctrl(cpu, 4, w2);
    /* the CPS blocks leave the last three matrix words in t4/t5/t6 —
     * keep the architectural leftovers identical. */
    cpu->gpr[12] = w0;
    cpu->gpr[13] = w1;
    cpu->gpr[14] = w2;
}
static void wb_gte_load_ctrl8(CPUState *cpu, uint32_t m)
{
    wb_gte_load_ctrl5(cpu, m);
    uint32_t w0 = cpu->read_word(m + 20u);
    psx_gte_stall(cpu);
    cpu->gte_ctrl[5] = w0;
    uint32_t w1 = cpu->read_word(m + 24u);
    psx_gte_stall(cpu);
    cpu->gte_ctrl[6] = w1;
    uint32_t w2 = cpu->read_word(m + 28u);
    psx_gte_stall(cpu);
    cpu->gte_ctrl[7] = w2;
    cpu->gpr[12] = w0;
    cpu->gpr[13] = w1;
    cpu->gpr[14] = w2;
}

/* wb_avg16_store — the guest's signed (a+b)/2 rounding idiom:
 *   v0 = lh A; v1 = lh B; v0 += v1; v1 = (u32)v0 >> 31; v0 += v1;
 *   v0 = (s32)v0 >> 1; sh v0, dst
 * i.e. (sum + (sum<0)) >> 1 — round-half-up mean of two signed halfwords.
 * Leaves the same architectural leftovers (v0 = avg, v1 = sign bit). */
static inline void wb_avg16_store(CPUState *cpu, uint32_t dst,
                                  uint32_t ha, uint32_t hb)
{
    int32_t s = (int32_t)(int16_t)cpu->read_half(ha)
              + (int32_t)(int16_t)cpu->read_half(hb);
    cpu->gpr[3] = (uint32_t)s >> 31;                  /* v1 = sign bit */
    s += (int32_t)cpu->gpr[3];
    cpu->gpr[2] = (uint32_t)((int32_t)s >> 1);        /* v0 = avg */
    cpu->write_half(dst, (uint16_t)cpu->gpr[2]);
}

/* wb_jal — faithful guest `jal` from clean C: dispatch the callee
 * synchronously (clean port when one exists, generated body otherwise),
 * return its v0. Same contract as ev.c's br2_jal. */
static uint32_t wb_jal(uint32_t fn, uint32_t link)
{
    CPUState *cpu = clean_cpu_state();
    uint32_t ra, pc, sp;
    if (!cpu || fn == 0) return 0;
    if (br2_bail_pending()) return cpu->gpr[2];
    ra = cpu->gpr[31]; pc = cpu->pc; sp = cpu->gpr[29];
    uint32_t cs[10];
    br2_cs_save(cpu, cs);
    cpu->gpr[31] = link;
    if (clean_try_dispatch(cpu, fn)) {
        /* CPS callees tail-dispatch mid-chain: keep driving cpu->pc until
         * the coroutine returns to the link (see br2_clean_call_drive). */
        extern void br2_clean_call_drive(CPUState *, uint32_t);
        br2_clean_call_drive(cpu, link);
        if (br2_bail_pending()) return cpu->gpr[2];
        uint32_t r = cpu->gpr[2];
        cpu->gpr[31] = ra; cpu->pc = pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
    psx_dispatch_call(cpu, fn, link);
    if (br2_bail_pending()) return cpu->gpr[2];
    cpu->gpr[29] = sp;
    {
        uint32_t r = cpu->gpr[2];
        cpu->gpr[31] = ra; cpu->pc = pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
}

/* MIPS GPR names — file-local aliases for cpu->gpr[N], identical to
 * cps_clean.c's block so the transliterated bodies below read the same. */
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

/* ======== popup_field_update (guest 0x8013AB40) ========
 * br2eu_func_8013AB40 — 3-piece CPS coroutine (entry + continuation addrs
 * 0x8013AB48/50/64 inside the entry def, split pieces 0x8013AB68/7C).
 * Halfword field updates on the s0 record:
 *   sh v1, 0x14(s0)                 0x8013AB44 (delay slot, always)
 *   if (v0 != 0) sh 160, 0x18(s0)   via block 0x8013AB48
 *   h = lh 0x0C(s0); if (h < 15) sh 15, 0x0C(s0)   (delay: v0 = 15)
 *   sh (lhu 0x06(s0) + lhu 0x08(s0)), 0x06(s0)
 * epilogue: restore ra/s0, sp += 32, jr ra.
 * s0/ra/sp frame is owned by the caller-side prologue outside this cluster;
 * only the epilogue ops shown here are guest-faithful. */
uint32_t popup_field_update(void)
{
    CPUState *cpu = clean_cpu_state();
    if (!cpu) return 0;

    /* block_8013AB40 — cond = (v0 == 0); delay: sh v1, 0x14(s0) */
    {
        int cond = (cpu->gpr[2] == cpu->gpr[0]);
        cpu->write_half(cpu->gpr[16] + 20u, (uint16_t)cpu->gpr[3]);
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8013ab50u);
            goto b50;
        } else {
            psx_check_interrupts_at(cpu, 0x8013ab48u);
            goto b48;
        }
    }

b48:
    cpu->gpr[2] = 160u;
    cpu->write_half(cpu->gpr[16] + 24u, (uint16_t)cpu->gpr[2]);
    /* fall through to block_8013AB50 */

b50:
    /* h = lh 0x0C(s0); cond = !(h < 15); delay: v0 = 15 */
    {
        int32_t h = (int32_t)(int16_t)cpu->read_half(cpu->gpr[16] + 12u);
        int cond = !(h < 15);
        cpu->gpr[2] = 15u;
        if (cond) {
            psx_check_interrupts_at(cpu, 0x8013ab68u);
            goto b68;
        } else {
            psx_check_interrupts_at(cpu, 0x8013ab64u);
            goto b64;
        }
    }

b64:
    cpu->write_half(cpu->gpr[16] + 12u, (uint16_t)cpu->gpr[2]);
    /* cps_ edge: cpu->pc = 0x8013ab68; return — intra-function, goto */

b68:
    cpu->gpr[2] = cpu->read_half(cpu->gpr[16] + 6u);   /* lhu 0x06(s0) */
    cpu->gpr[3] = cpu->read_half(cpu->gpr[16] + 8u);   /* lhu 0x08(s0) */
    cpu->gpr[2] = cpu->gpr[2] + cpu->gpr[3];           /* v0 += v1 */
    cpu->write_half(cpu->gpr[16] + 6u, (uint16_t)cpu->gpr[2]);
    /* cps_ edge: cpu->pc = 0x8013ab7c; return — intra-function, goto */

b7c:
    /* epilogue: lw ra,0x1C(sp); lw s0,0x18(sp); delay: addiu sp,sp,0x20 */
    cpu->gpr[31] = cpu->read_word(cpu->gpr[29] + 28u);
    cpu->gpr[16] = cpu->read_word(cpu->gpr[29] + 24u);
    {
        uint32_t jt = cpu->gpr[31];
        cpu->gpr[29] = cpu->gpr[29] + 32u;
        psx_check_interrupts_at(cpu, jt);
        cpu->pc = jt;               /* jr ra — explicit so a stale
                                       continuation pc can't survive */
    }
    return cpu->gpr[2];
}

/* ======== anim_workblock_tick (guest 0x8013F828) ========
 * Per-frame task callback spawned by anim_workblock_init
 * (task_node_alloc(1,2,0xc,0x8013f828,0,0x978) in menu.c) — advances the
 * 0x978-byte animation work-block record in a0 through its GTE vertex
 * transform / halfword channel-shuffle states.
 *
 * Atomic clean port of the whole 9-def CPS cluster
 * (0x8013F828..0x801401C8: cps_8013f828/f888/f904/f914/fc38/fd2c/fd48/
 * fea0/80140198, 65 clean_cps.map rows). The guest body is one function
 * with a 64-byte frame (s0-s7/fp/ra saved at sp+24..60, scratch spills at
 * sp+16/sp+20) — reproduced literally so live guest state at every
 * psx_check_interrupts_at edge is identical to generated execution; an
 * IRQ there resumes through the generated piece at resume_pc, exactly
 * like the CPS coroutine did. The four guest `jal`s run synchronously
 * through wb_jal (all four callees have clean ports: task_slot_step,
 * gte_rtps3_sxy_pack_ctrl x2, gte_rtps3_sxy_pack, gte_xform_accum).
 * Entry-only: no cpu->pc continuation switch — the ordinary clean
 * wrapper forces pc=$ra on return, matching the guest `jr $ra` epilogue. */
uint32_t anim_workblock_tick(uint32_t a0_, uint32_t a1_, uint32_t a2_, uint32_t a3_)
{
    (void)a0_; (void)a1_; (void)a2_; (void)a3_;
    CPUState *cpu = clean_cpu_state();
    if (!cpu) return 0;

block_8013F828:
    /* prologue: 64-byte frame; s6 = workblock record (arg a0). The
     * 0x1F800082 gate short-circuits the whole tick to the second
     * transform pass when set. */
    v0 = 0x1F800000u;
    v0 = (int32_t)(int16_t)cpu->read_half(v0 + 130);      /* lh 0x1F800082 gate */
    sp -= 64;
    cpu->write_word(sp + 48, s6);
    s6 = a0;
    cpu->write_word(sp + 60, ra);
    cpu->write_word(sp + 56, fp);
    cpu->write_word(sp + 52, s7);
    cpu->write_word(sp + 44, s5);
    cpu->write_word(sp + 40, s4);
    cpu->write_word(sp + 36, s3);
    cpu->write_word(sp + 32, s2);
    cpu->write_word(sp + 28, s1);
    int hw_gate_set = (v0 != zero);
    cpu->write_word(sp + 24, s0);                        /* delay slot */
    if (hw_gate_set) {
        psx_check_interrupts_at(cpu, 0x8013FD48u);
        goto block_8013FD48;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F864u);
        goto block_8013F864;
    }

block_8013F864:
    /* per-slot enable byte: 0x801F0AD8[lh(rec+0x96E)] — nonzero means
     * this workblock slot is live and skips the vertex shuffle. */
    v0 = 0x801F0000u;
    v1 = (int32_t)(int16_t)cpu->read_half(s6 + 2414);    /* lh +0x96E */
    v0 += 2776;                                          /* -> 0x801F0AD8 */
    v1 += v0;
    v0 = cpu->read_byte(v1);
    int slot_enabled = (v0 != zero);
    if (slot_enabled) {
        psx_check_interrupts_at(cpu, 0x8013F904u);
        goto block_8013F904;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F884u);
        goto block_8013F884;
    }

block_8013F884:
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2410);    /* lh +0x96A */
    goto block_8013F888;                                 /* piece fallthrough */

block_8013F888:
    ;
    int age_nonzero = (v0 != zero);
    if (age_nonzero) {
        psx_check_interrupts_at(cpu, 0x8013F8CCu);
        goto block_8013F8CC;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F894u);
        goto block_8013F894;
    }

block_8013F894:
    /* +0x96A == 0: run the 3-iteration vertex-window shift, then fall
     * into the +0x96A decrement below. */
    s5 = zero;
    v1 = s6;
    /* fall through */

block_8013F89C:
    /* 3 iterations: shift the rec's 8-byte vertex window down — copy the
     * unaligned word pair at src+0x6CC/0x6D0 to dst+0x6C4/0x6C8 (rec+1740
     * -> rec+1732), advancing both pointers by 144 (3 vertex slots). */
    t2 = wb_lw_pair(cpu, v1 + 1740u, t2);
    t7 = wb_lw_pair(cpu, v1 + 1744u, t7);
    wb_sw_pair(cpu, v1 + 1732u, t2);
    wb_sw_pair(cpu, v1 + 1736u, t7);
    s5++;
    v0 = (int32_t)s5 < 3;
    int shift_more = (v0 != zero);
    v1 += 144;                                          /* delay slot */
    if (shift_more) {
        psx_check_interrupts_at(cpu, 0x8013F89Cu);
        goto block_8013F89C;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F8CCu);
        goto block_8013F8CC;
    }

block_8013F8CC:
    /* age the workblock: --rec[+0x96A]; while it stays positive run the
     * RTPS vertex transform (block_8013F914); on expiry check +0x972. */
    v0 = cpu->read_half(s6 + 2410);                     /* lhu +0x96A */
    v0--;
    cpu->write_half(s6 + 2410, (uint16_t)v0);
    v0 <<= 16;
    int age_positive = ((int32_t)v0 > 0);
    if (age_positive) {
        psx_check_interrupts_at(cpu, 0x8013F914u);
        goto block_8013F914;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F8E8u);
        goto block_8013F8E8;
    }

block_8013F8E8:
    v0 = cpu->read_half(s6 + 2418);                     /* lhu +0x972 */
    v0--;
    cpu->write_half(s6 + 2418, (uint16_t)v0);
    v0 <<= 16;
    int cnt972_nonneg = ((int32_t)v0 >= 0);
    if (cnt972_nonneg) {
        psx_check_interrupts_at(cpu, 0x8013FEA0u);
        goto block_8013FEA0;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F904u);
        goto block_8013F904;
    }

block_8013F904:
    /* slot finished (or gated off): release the task slot and return —
     * j epilogue. */
    wb_jal(0x801A482Cu, 0x8013F90Cu);                   /* jal task_slot_step */
    if (br2_bail_pending()) return cpu->gpr[2];
    goto block_8013F90C;

block_8013F90C:
    psx_check_interrupts_at(cpu, 0x80140198u);          /* j epilogue */
    goto block_80140198;

block_8013F914:
    /* +0x96C vertex-pass countdown: while >0 just decrement and exit;
     * on hitting 0 advance +0x968 and run the two GTE vertex passes. */
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2412);   /* lh +0x96C */
    v1 = cpu->read_half(s6 + 2412);                     /* lhu +0x96C */
    int pass_cnt_done = ((int32_t)v0 <= 0);
    v0 = v1 + -1;                                       /* delay slot */
    if (pass_cnt_done) {
        psx_check_interrupts_at(cpu, 0x8013F92Cu);
        goto block_8013F92C;
    } else {
        cpu->write_half(s6 + 2412, (uint16_t)v0);       /* block_8013F924 */
        psx_check_interrupts_at(cpu, 0x80140198u);      /* j epilogue */
        goto block_80140198;
    }

block_8013F92C:
    v0 = cpu->read_half(s6 + 2408);                     /* lhu +0x968 */
    v1 = (int32_t)(int16_t)cpu->read_half(s6 + 2412);   /* lh +0x96C */
    v0++;
    int cnt96C_nonzero = (v1 != zero);
    cpu->write_half(s6 + 2408, (uint16_t)v0);           /* delay slot */
    if (cnt96C_nonzero) {
        psx_check_interrupts_at(cpu, 0x8013FA44u);
        goto block_8013FA44;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F940u);
        goto block_8013F940;
    }

block_8013F940:
    /* first vertex pass setup: s0 = 0x1F8003F4 GTE output area. +0x970
     * selects between the gte_rtps3_sxy_pack_ctrl jal (nonzero) and the
     * direct ctrl-matrix load (zero). */
    s0 = 0x1F800000u;
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2416);   /* lh +0x970 */
    int direct_ctrl_matrix = (v0 == zero);
    s0 |= 0x03F4;                                       /* delay slot -> 0x1F8003F4 */
    if (direct_ctrl_matrix) {
        psx_check_interrupts_at(cpu, 0x8013F968u);
        goto block_8013F968;
    } else {
        psx_check_interrupts_at(cpu, 0x8013F954u);
        goto block_8013F954;
    }

block_8013F954:
    a0 = cpu->read_word(s6 + 2364);                     /* lw +0x93C */
    a1 = s6 + 2376;                                     /* delay slot +0x948 */
    wb_jal(0x80194F40u, 0x8013F960u);                   /* jal gte_rtps3_sxy_pack_ctrl */
    if (br2_bail_pending()) return cpu->gpr[2];
    goto block_8013F960;

block_8013F960:
    s2 = s6 + 2164;                                     /* +0x874 */
    psx_check_interrupts_at(cpu, 0x8013F99Cu);          /* j */
    goto block_8013F99C;

block_8013F968:
    /* +0x970 == 0: load the RT ctrl matrix pointed to by rec+0x93C into
     * the GTE control regs (identity/RT setup for the vertex pass). */
    t2 = cpu->read_word(s6 + 2364);                     /* lw +0x93C */
    wb_gte_load_ctrl5(cpu, t2);
    s2 = s6 + 2164;                                     /* +0x874 */
    /* fall through */

block_8013F99C:
    s4 = cpu->read_word(s6 + 2368);                     /* lw +0x940 */
    s5 = zero;
    /* fall through */

block_8013F9A4:
    s3 = zero;
    a0 = s2 + 4;
    /* fall through */

block_8013F9AC:
    /* RTPS vertex transform: feed one XYZ pair (s4 stream, 8-byte stride)
     * through GTE cmd 0x12, store SXYZ to 0x1F8003F4, and add the per-axis
     * halfword offsets from rec+0x93C ctrl block (+20/+24/+28) into both
     * dst copies (s2 slot and a0 mirror). 2 verts x 3 slots. */
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((s4)));
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((s4 + 4))));
    gte_execute(cpu, 0x0486012);                        /* gte cmd 0x12 RTPS */
    psx_gte_stall(cpu);
    cpu->write_word((s0), (cpu->gte_data[25]));
    gte_precision_store_word((s0), 25);
    psx_gte_stall(cpu);
    cpu->write_word((s0 + 4), (cpu->gte_data[26]));
    gte_precision_store_word((s0 + 4), 26);
    psx_gte_stall(cpu);
    cpu->write_word((s0 + 8), (cpu->gte_data[27]));
    gte_precision_store_word((s0 + 8), 27);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(s0);
    v1 = cpu->read_half(v1 + 20);
    s4 += 8;
    v0 += v1;
    cpu->write_half(a0 + 12, (uint16_t)v0);
    cpu->write_half(s2, (uint16_t)v0);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(s0 + 4);
    v1 = cpu->read_half(v1 + 24);
    s3++;
    v0 += v1;
    cpu->write_half(a0 + 14, (uint16_t)v0);
    cpu->write_half(a0 + -2, (uint16_t)v0);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(s0 + 8);
    v1 = cpu->read_half(v1 + 28);
    s2 += 8;
    v0 += v1;
    cpu->write_half(a0 + 16, (uint16_t)v0);
    cpu->write_half(a0, (uint16_t)v0);
    v0 = (int32_t)s3 < 2;
    int vert2_more = (v0 != zero);
    a0 += 8;                                            /* delay slot */
    if (vert2_more) {
        psx_check_interrupts_at(cpu, 0x8013F9ACu);
        goto block_8013F9AC;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FA2Cu);
        goto block_8013FA2C;
    }

block_8013FA2C:
    s5++;
    v0 = (int32_t)s5 < 3;
    int slot3_more = (v0 != zero);
    s2 += 32;                                           /* delay slot */
    if (slot3_more) {
        psx_check_interrupts_at(cpu, 0x8013F9A4u);
        goto block_8013F9A4;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FA3Cu);
        goto block_8013FA3C;
    }

block_8013FA3C:
    v0 = -1;
    cpu->write_half(s6 + 2412, (uint16_t)v0);           /* +0x96C = 0xFFFF */
    /* fall through */

block_8013FA44:
    /* rotate the three 16-byte ptr groups at rec+0x694..+0x6A3 one slot
     * forward (fifo of vertex-stream descriptors), 3 iterations. */
    s5 = zero;
    a2 = s6;
    /* fall through */

block_8013FA4C:
    a1 = cpu->read_word(a2 + 1696);                     /* +0x6A0 */
    v0 = cpu->read_word(a2 + 1692);                     /* +0x69C */
    v1 = cpu->read_word(a2 + 1688);                     /* +0x698 */
    a0 = cpu->read_word(a2 + 1684);                     /* +0x694 */
    s5++;
    cpu->write_word(a2 + 1696, v0);
    cpu->write_word(a2 + 1692, v1);
    cpu->write_word(a2 + 1688, a0);
    cpu->write_word(a2 + 1684, a1);                     /* 4-word rotate */
    v0 = (int32_t)s5 < 3;
    int ptrgrp3_more = (v0 != zero);
    a2 += 16;                                           /* delay slot */
    if (ptrgrp3_more) {
        psx_check_interrupts_at(cpu, 0x8013FA4Cu);
        goto block_8013FA4C;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FA7Cu);
        goto block_8013FA7C;
    }

block_8013FA7C:
    /* rotate the four halfword animation counters at rec+0x934..+0x93A
     * (phase counters for the channel shuffle below). */
    s2 = s6 + 2164;                                     /* +0x874 */
    s5 = (int32_t)(int16_t)cpu->read_half(s6 + 2362);   /* lh +0x93A */
    v0 = cpu->read_half(s6 + 2356);                     /* lhu +0x934 */
    v1 = cpu->read_half(s6 + 2360);                     /* lhu +0x938 */
    a0 = cpu->read_half(s6 + 2358);                     /* lhu +0x936 */
    a1 = s6 + 2188;                                     /* +0x88C */
    cpu->write_half(s6 + 2356, (uint16_t)s5);           /* rotate 4 halfword ctrs */
    s5 = zero;
    cpu->write_half(s6 + 2362, (uint16_t)v1);
    cpu->write_half(s6 + 2360, (uint16_t)a0);
    cpu->write_half(s6 + 2358, (uint16_t)v0);
    /* fall through */

block_8013FAA8:
    /* Per-iteration 48-byte vertex shuffle (3 iterations): rotate 8-byte
     * unaligned word pairs between the src window at a1-16.. and the two
     * dst slots at a1+8/+16, pulling two words from the s2 vertex stream.
     * Op order is the guest's exact lwl/lwr/swl/swr sequence. */
    t7 = wb_lw_pair(cpu, a1 - 8, t7);
    t8 = wb_lw_pair(cpu, a1 - 4, t8);
    wb_sw_pair(cpu, a1 + 8, t7);
    wb_sw_pair(cpu, a1 + 12, t8);
    t7 = wb_lw_pair(cpu, a1 + 0, t7);
    t8 = wb_lw_pair(cpu, a1 + 4, t8);
    wb_sw_pair(cpu, a1 + 16, t7);
    wb_sw_pair(cpu, a1 + 20, t8);
    t7 = wb_lw_pair(cpu, s2 + 0, t7);
    t8 = wb_lw_pair(cpu, s2 + 4, t8);
    wb_sw_pair(cpu, a1 - 8, t7);
    wb_sw_pair(cpu, a1 - 4, t8);
    t7 = wb_lw_pair(cpu, a1 - 16, t7);
    t8 = wb_lw_pair(cpu, a1 - 12, t8);
    wb_sw_pair(cpu, a1 + 0, t7);
    wb_sw_pair(cpu, a1 + 4, t8);
    a1 += 48;
    s5++;
    v0 = (int32_t)s5 < 3;
    int shuffle_more = (v0 != zero);
    s2 += 48;                                           /* delay slot */
    if (shuffle_more) {
        psx_check_interrupts_at(cpu, 0x8013FAA8u);
        goto block_8013FAA8;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FB3Cu);
        goto block_8013FB3C;
    }

block_8013FB3C:
    /* second vertex pass: same +0x970 ctrl-source select as the first. */
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2416);   /* lh +0x970 */
    s4 = cpu->read_word(s6 + 2368);                     /* lw +0x940 */
    int direct_ctrl_matrix_2 = (v0 == zero);
    s2 = s6 + 2164;                                     /* delay slot +0x874 */
    if (direct_ctrl_matrix_2) {
        psx_check_interrupts_at(cpu, 0x8013FB60u);
        goto block_8013FB60;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FB4Cu);
        goto block_8013FB4C;
    }

block_8013FB4C:
    a0 = cpu->read_word(s6 + 2364);                     /* lw +0x93C */
    a1 = s6 + 2376;                                     /* delay slot +0x948 */
    wb_jal(0x80194F40u, 0x8013FB58u);                   /* jal gte_rtps3_sxy_pack_ctrl */
    if (br2_bail_pending()) return cpu->gpr[2];
    goto block_8013FB58;

block_8013FB58:
    a1 = 0x1F800000u;                                   /* delay slot */
    psx_check_interrupts_at(cpu, 0x8013FB94u);          /* j */
    goto block_8013FB94;

block_8013FB60:
    /* +0x970 == 0 (second pass): same RT ctrl-matrix load via rec+0x93C. */
    t7 = cpu->read_word(s6 + 2364);                     /* lw +0x93C */
    wb_gte_load_ctrl5(cpu, t7);
    a1 = 0x1F800000u;
    /* fall through */

block_8013FB94:
    a1 |= 0x03F4;                                       /* -> 0x1F8003F4 */
    s5 = zero;
    /* fall through */

block_8013FB9C:
    s3 = zero;
    a0 = s2 + 4;
    /* fall through */

block_8013FBA4:
    /* second RTPS vertex pass — same transform as block_8013F9AC but
     * writing SXYZ through a1 (0x1F8003F4) and mirrored coords to s2/a0. */
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((s4)));
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((s4 + 4))));
    gte_execute(cpu, 0x0486012);                        /* gte cmd 0x12 RTPS */
    psx_gte_stall(cpu);
    cpu->write_word((a1), (cpu->gte_data[25]));
    gte_precision_store_word((a1), 25);
    psx_gte_stall(cpu);
    cpu->write_word((a1 + 4), (cpu->gte_data[26]));
    gte_precision_store_word((a1 + 4), 26);
    psx_gte_stall(cpu);
    cpu->write_word((a1 + 8), (cpu->gte_data[27]));
    gte_precision_store_word((a1 + 8), 27);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(a1);
    v1 = cpu->read_half(v1 + 20);
    s4 += 8;
    v0 += v1;
    cpu->write_half(s2, (uint16_t)v0);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(a1 + 4);
    v1 = cpu->read_half(v1 + 24);
    s3++;
    v0 += v1;
    cpu->write_half(a0 + -2, (uint16_t)v0);
    v1 = cpu->read_word(s6 + 2364);
    v0 = cpu->read_half(a1 + 8);
    v1 = cpu->read_half(v1 + 28);
    s2 += 8;
    v0 += v1;
    cpu->write_half(a0, (uint16_t)v0);
    v0 = (int32_t)s3 < 2;
    int vert2_more_2 = (v0 != zero);
    a0 += 8;                                            /* delay slot */
    if (vert2_more_2) {
        psx_check_interrupts_at(cpu, 0x8013FBA4u);
        goto block_8013FBA4;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FC18u);
        goto block_8013FC18;
    }

block_8013FC18:
    s5++;
    v0 = (int32_t)s5 < 3;
    int slot3_more_2 = (v0 != zero);
    s2 += 32;                                           /* delay slot */
    if (slot3_more_2) {
        psx_check_interrupts_at(cpu, 0x8013FB9Cu);
        goto block_8013FB9C;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FC28u);
        goto block_8013FC28;
    }

block_8013FC28:
    s4 = s6 + 2164;                                     /* +0x874 */
    s5 = zero;
    a1 = s6;
    a0 = s6 + 2192;                                     /* +0x890 */
    /* fall through */

block_8013FC38:
    /* dst = rec->slot ptr (+0x694); copy two 8-byte vertex records from
     * the s4/a0 source streams into dst+0/+8 (unaligned lwl/lwr pairs),
     * then six round-half-up coordinate averages at dst+16..28. */
    s2 = cpu->read_word(a1 + 1684);                     /* lw +0x694 ptr */
    t8 = wb_lw_pair(cpu, s4 + 0, t8);
    t9 = wb_lw_pair(cpu, s4 + 4, t9);
    wb_sw_pair(cpu, s2 + 0, t8);
    wb_sw_pair(cpu, s2 + 4, t9);
    t8 = wb_lw_pair(cpu, a0 - 20, t8);
    t9 = wb_lw_pair(cpu, a0 - 16, t9);
    wb_sw_pair(cpu, s2 + 8, t8);
    wb_sw_pair(cpu, s2 + 12, t9);
    wb_avg16_store(cpu, s2 + 16, s4 + 0, a0 - 12);
    wb_avg16_store(cpu, s2 + 18, a0 - 26, a0 - 10);
    a1 += 16;
    wb_avg16_store(cpu, s2 + 20, a0 - 24, a0 - 8);
    s5++;
    wb_avg16_store(cpu, s2 + 24, a0 - 20, a0 - 4);
    s4 += 48;
    wb_avg16_store(cpu, s2 + 26, a0 - 18, a0 - 2);
    /* piece boundary 0x8013FD2C — tail of the same iteration */
    wb_avg16_store(cpu, s2 + 28, a0 - 16, a0 + 0);
    v0 = (int32_t)s5 < 3;
    int avg3_more = (v0 != zero);
    a0 += 48;                                           /* delay slot */
    if (avg3_more) {
        psx_check_interrupts_at(cpu, 0x8013FC38u);
        goto block_8013FC38;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FD48u);
        goto block_8013FD48;
    }

block_8013FD48:
    /* Second transform pass: load the fixed RT matrix at 0x801B1860 into
     * the GTE control regs, then per slot pack 9 halfword coords into the
     * 0x1F8003E0 input area and run gte_rtps3_sxy_pack. */
    s2 = s6 + 2164;                                     /* +0x874 */
    t8 = 0x801B1860u;
    wb_gte_load_ctrl5(cpu, t8);
    s0 = 0x1F800000u;
    s0 |= 0x03E0;                                       /* -> 0x1F8003E0 */
    s5 = zero;
    a1 = s6;
    /* fall through */

block_8013FD8C:
    s3 = zero;
    s1 = s2 + 36;
    fp = cpu->read_word(a1 + 1688);                     /* lw +0x698 */
    s4 = cpu->read_word(a1 + 1684);                     /* lw +0x694 */
    s7 = fp + 4;
    s4 += 36;
    /* fall through */

block_8013FDA4:
    /* pack 9 signed halfword coords (3 verts x/y/z-ish layout) from the
     * s1 source window into the contiguous s0 (0x1F8003E0) GTE input. */
    v0 = cpu->read_half(s2);
    cpu->write_half(s0, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -20);
    cpu->write_half(s0 + 6, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -4);
    cpu->write_half(s0 + 12, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -34);
    cpu->write_half(s0 + 2, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -18);
    cpu->write_half(s0 + 8, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -2);
    cpu->write_half(s0 + 14, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -32);
    cpu->write_half(s0 + 4, (uint16_t)v0);
    v0 = cpu->read_half(s1 + -16);
    cpu->write_half(s0 + 10, (uint16_t)v0);
    v0 = cpu->read_half(s1);
    a0 = s0;
    cpu->write_half(s0 + 16, (uint16_t)v0);
    cpu->write_word(sp + 16, a1);                       /* delay slot spill */
    wb_jal(0x80194A70u, 0x8013FE18u);                   /* jal gte_rtps3_sxy_pack */
    if (br2_bail_pending()) return cpu->gpr[2];
    goto block_8013FE18;

block_8013FE18:
    /* store the packed XYZ triplet back to the dst slot (s4-4/-2/0),
     * advancing s2/s1; +0x934==12 selects the alt fp/s7 dst instead. */
    v0 = cpu->read_half(s0);
    cpu->write_half(s4 + -4, (uint16_t)v0);
    v0 = cpu->read_half(s0 + 2);
    s2 += 8;
    cpu->write_half(s4 + -2, (uint16_t)v0);
    v0 = cpu->read_half(s0 + 4);
    cpu->write_half(s4, (uint16_t)v0);
    v0 = 12;
    v1 = (int32_t)(int16_t)cpu->read_half(s6 + 2356);   /* lh +0x934 */
    a1 = cpu->read_word(sp + 16);                       /* reload spill */
    int skip_alt_store = (v1 != v0);
    s1 += 8;                                            /* delay slot */
    if (skip_alt_store) {
        psx_check_interrupts_at(cpu, 0x8013FE74u);
        goto block_8013FE74;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FE50u);
        goto block_8013FE50;
    }

block_8013FE50:
    v0 = cpu->read_half(s0);
    cpu->write_half(fp, (uint16_t)v0);
    v0 = cpu->read_half(s0 + 2);
    cpu->write_half(s7 + -2, (uint16_t)v0);
    v0 = cpu->read_half(s0 + 4);
    cpu->write_half(s7, (uint16_t)v0);
    /* fall through */

block_8013FE74:
    s4 += 8;
    s7 += 8;
    s3++;
    v0 = (int32_t)s3 < 2;
    int pair2_more = (v0 != zero);
    fp += 8;                                            /* delay slot */
    if (pair2_more) {
        psx_check_interrupts_at(cpu, 0x8013FDA4u);
        goto block_8013FDA4;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FE8Cu);
        goto block_8013FE8C;
    }

block_8013FE8C:
    s2 += 32;
    s5++;
    v0 = (int32_t)s5 < 3;
    int slot3_more_3 = (v0 != zero);
    a1 += 16;                                           /* delay slot */
    if (slot3_more_3) {
        psx_check_interrupts_at(cpu, 0x8013FD8Cu);
        goto block_8013FD8C;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FEA0u);
        goto block_8013FEA0;
    }

block_8013FEA0:
    /* third pass gate: skip when the 0x1F800082 debug/trace halfword is
     * set, or when rec+0x96A >= 0 (only the negative/expired state runs
     * the indexed-record accumulation below). */
    v0 = 0x1F800000u;
    v0 = (int32_t)(int16_t)cpu->read_half(v0 + 130);    /* lh 0x1F800082 gate */
    int hw_gate_set_2 = (v0 != zero);
    v0 = 0x801C0000u;                                   /* delay slot */
    if (hw_gate_set_2) {
        psx_check_interrupts_at(cpu, 0x8013FF80u);
        goto block_8013FF80;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FEB4u);
        goto block_8013FEB4;
    }

block_8013FEB4:
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2410);   /* lh +0x96A */
    int age_nonneg = ((int32_t)v0 >= 0);
    v0 = 0x801C0000u;                                   /* delay slot */
    if (age_nonneg) {
        psx_check_interrupts_at(cpu, 0x8013FF80u);
        goto block_8013FF80;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FEC4u);
        goto block_8013FEC4;
    }

block_8013FEC4:
    /* select the per-fighter record: idx = lw 0x801BEF00, rec slot =
     * s6 + idx*840 + 4; s1 = that +0x234. +0x974 -= +0x976 (angle step). */
    s2 = 0x1F800000u;
    s2 |= 0x03F8;                                       /* -> 0x1F8003F8 */
    s4 = zero;
    v0 = 0x801C0000u;
    v0 = cpu->read_word(v0 + -4352);                    /* lw 0x801BEF00 idx cell */
    s3 = cpu->read_word(s6 + 2372);                     /* lw +0x944 */
    a0 = cpu->read_half(s6 + 2422);                     /* lhu +0x976 */
    v1 = v0 << 3;
    v1 -= v0;
    v0 = v1 << 4;
    v0 -= v1;
    v0 <<= 3;                                           /* idx*840 */
    v0 += 4;
    v0 = s6 + v0;
    v1 = cpu->read_half(s6 + 2420);                     /* lhu +0x974 */
    s1 = v0 + 564;                                      /* +0x234 -> record base */
    v1 -= a0;
    cpu->write_half(s6 + 2420, (uint16_t)v1);
    /* fall through */

block_8013FF0C:
    a0 = s2;
    a1 = s3;
    s3 += 8;
    s4++;
    cpu->write_half(s2, (uint16_t)zero);
    cpu->write_half(s2 + 2, (uint16_t)zero);
    cpu->write_half(s2 + 4, (uint16_t)zero);
    a3 = (int32_t)(int16_t)cpu->read_half(s6 + 2420);   /* lh +0x974 */
    s0 = cpu->read_word(s1 + -560);
    a2 = 1;                                             /* delay slot */
    wb_jal(0x80194840u, 0x8013FF38u);                   /* jal gte_xform_accum */
    if (br2_bail_pending()) return cpu->gpr[2];
    goto block_8013FF38;

block_8013FF38:
    a0 = 0xFF000000u;
    a0 = s0 & a0;
    v0 = (int32_t)(int16_t)cpu->read_half(s2);
    v1 = cpu->read_half(s2 + 2);
    a0 += v0;
    v1 <<= 16;
    v1 = (int32_t)v1 >> 8;
    v0 = cpu->read_half(s2 + 4);
    a0 += v1;
    v0 <<= 16;
    s0 = a0 + v0;
    cpu->write_word(s1 + -560, s0);
    cpu->write_word(s1 + -280, s0);
    cpu->write_word(s1, s0);
    v0 = (int32_t)s4 < 7;
    int accum7_more = (v0 != zero);
    s1 += 40;                                           /* delay slot */
    if (accum7_more) {
        psx_check_interrupts_at(cpu, 0x8013FF0Cu);
        goto block_8013FF0C;
    } else {
        psx_check_interrupts_at(cpu, 0x8013FF7Cu);
        goto block_8013FF7C;
    }

block_8013FF7C:
    v0 = 0x801C0000u;
    /* fall through */

block_8013FF80:
    /* load the full 8-reg matrix (RT + LMT/OR/IR-ish extras) from the ptr
     * cell at 0x801BE838 into the GTE control regs. */
    v0 -= 6088;                                         /* -> 0x801BE838 ptr cell */
    t9 = cpu->read_word(v0);
    wb_gte_load_ctrl8(cpu, t9);
    s1 = 0x1F800000u;
    s1 |= 0x03B8;                                       /* -> 0x1F8003B8 */
    s2 = 0x1F800000u;
    s2 |= 0x03A0;                                       /* -> 0x1F8003A0 */
    t5 = s6 + 1732;                                     /* +0x6C4 */
    s7 = zero;
    s5 = 3;
    s4 = 2063;                                          /* clamp hi */
    s0 = 0x801C0000u;
    v0 = 0x801C0000u;
    v0 = cpu->read_word(v0 + -4352);                    /* lw 0x801BEF00 idx cell */
    s3 = 0x09000000u;
    v1 = v0 << (s5 & 0x1F);
    v1 -= v0;
    v0 = v1 << 4;
    v0 -= v1;
    v0 <<= (s5 & 0x1F);
    v0 += 4;
    t3 = s6 + v0;                                       /* idx*840+4 record ptr */
    /* fall through */

block_80140018:
    a3 = s1;
    t1 = zero;
    a0 = s2;
    /* fall through */

block_80140024:
    /* 6 iterations: feed 3 vertex XYZ pairs (24-byte stride at t5) through
     * GTE cmd 0x30, store the OT/Z results (gte_data 12-14) at a3, and
     * clamp mfc2 data19>>2 into [3,2063] at a0 (depth-sort key). */
    v1 = t5 + 8;
    v0 = t5 + 16;
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((t5)));
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((t5 + 4))));
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (cpu->read_word((v1)));
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (cpu->read_word((v1 + 4))));
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (cpu->read_word((v0)));
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (cpu->read_word((v0 + 4))));
    gte_execute(cpu, 0x0280030);                        /* gte cmd 0x30 */
    v1 = a3 + 4;
    v0 = a3 + 8;
    psx_gte_stall(cpu);
    cpu->write_word((a3), (cpu->gte_data[12]));
    gte_precision_store_word((a3), 12);
    psx_gte_stall(cpu);
    cpu->write_word((v1), (cpu->gte_data[13]));
    gte_precision_store_word((v1), 13);
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[14]));
    gte_precision_store_word((v0), 14);
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);                        /* mfc2 */
    t4 = (int32_t)t4 >> 2;
    cpu->write_word(a0, t4);
    v1 = cpu->read_word(a0);
    v0 = (int32_t)v1 < 3;
    int depth_lt_3 = (v0 == zero);                   /* v1 >= 3 -> clamp check */
    v0 = (int32_t)v1 < 2063;                            /* delay slot */
    if (depth_lt_3) {
        psx_check_interrupts_at(cpu, 0x80140090u);
        goto block_80140090;
    } else {
        cpu->write_word(a0, s5);                        /* block_80140088: store 3 */
        psx_check_interrupts_at(cpu, 0x8014009Cu);      /* j */
        goto block_8014009C;
    }

block_80140090:
    ;
    int depth_lt_max = (v0 != zero);                   /* v1 < 2063 */
    if (depth_lt_max) {
        psx_check_interrupts_at(cpu, 0x8014009Cu);
        goto block_8014009C;
    } else {
        cpu->write_word(a0, s4);                        /* block_80140098: store 2063 */
        psx_check_interrupts_at(cpu, 0x8014009Cu);
        goto block_8014009C;
    }

block_8014009C:
    t5 += 24;
    a3 += 12;
    t1++;
    v0 = (int32_t)t1 < 6;
    int depth6_more = (v0 != zero);
    a0 += 4;                                            /* delay slot */
    if (depth6_more) {
        psx_check_interrupts_at(cpu, 0x80140024u);
        goto block_80140024;
    } else {
        psx_check_interrupts_at(cpu, 0x801400B4u);
        goto block_801400B4;
    }

block_801400B4:
    t1 = zero;
    t6 = s2;
    t4 = s6;
    /* fall through */

block_801400C0:
    v0 = (int32_t)(int16_t)cpu->read_half(s6 + 2408);   /* lh +0x968 count */
    v0 = (int32_t)t1 < (int32_t)v0;
    int rec_count_done = (v0 == zero);                   /* t1 >= count -> exit */
    v1 = t1 ^ 0x0003;                                   /* delay slot */
    if (rec_count_done) {
        psx_check_interrupts_at(cpu, 0x80140188u);
        goto block_80140188;
    } else {
        psx_check_interrupts_at(cpu, 0x801400D4u);
        goto block_801400D4;
    }

block_801400D4:
    v0 = (int32_t)(int16_t)cpu->read_half(t4 + 2356);   /* lh t4+0x934 */
    t0 = v1 < (uint32_t)1;                              /* sltiu: v1==0 (t1==3) */
    v0 <<= 2;
    a3 = s1 + v0;
    v0 = (int32_t)t0 < 2;
    int t0_ge_2 = (v0 == zero);
    if (t0_ge_2) {
        psx_check_interrupts_at(cpu, 0x80140174u);
        goto block_80140174;
    } else {
        psx_check_interrupts_at(cpu, 0x801400F0u);
        goto block_801400F0;
    }

block_801400F0:
    cpu->write_word(sp + 20, t6);                       /* spill */
    a1 = t3 + 32;
    a2 = a3 + 12;
    /* fall through */

block_801400FC:
    v0 = cpu->read_word(a3);
    a3 += 8;
    cpu->write_word(a1 + -24, v0);
    v0 = cpu->read_word(a2 + -4);
    t0++;
    cpu->write_word(a1 + -16, v0);
    v0 = cpu->read_word(a2 + -8);
    a0 = t3 << 8;
    cpu->write_word(a1 + -8, v0);
    v0 = cpu->read_word(a2);
    a0 = (uint32_t)a0 >> 8;                             /* t3 & 0xFFFFFF */
    cpu->write_word(a1, v0);
    t2 = cpu->read_word(sp + 20);                       /* reload spill */
    a2 += 8;
    v0 = cpu->read_word(t2);
    v1 = cpu->read_word(s0 + -4316);                    /* lw 0x801BEF2C */
    v0 <<= 2;
    v0 += v1;
    v0 = cpu->read_word(v0);
    a1 += 40;
    v0 |= s3;
    cpu->write_word(t3, v0);
    v0 = cpu->read_word(t2);
    v1 = cpu->read_word(s0 + -4316);
    v0 <<= 2;
    v0 += v1;
    cpu->write_word(v0, a0);
    v0 = (int32_t)t0 < 2;
    int copy2_more = (v0 != zero);
    t3 += 40;                                           /* delay slot */
    if (copy2_more) {
        psx_check_interrupts_at(cpu, 0x801400FCu);
        goto block_801400FC;
    } else {
        psx_check_interrupts_at(cpu, 0x80140174u);
        goto block_80140174;
    }

block_80140174:
    t6 += 4;
    t1++;
    v0 = (int32_t)t1 < 4;
    int rec4_more = (v0 != zero);
    t4 += 2;                                            /* delay slot */
    if (rec4_more) {
        psx_check_interrupts_at(cpu, 0x801400C0u);
        goto block_801400C0;
    } else {
        psx_check_interrupts_at(cpu, 0x80140188u);
        goto block_80140188;
    }

block_80140188:
    s7++;
    v0 = (int32_t)s7 < 3;
    int tri3_more = (v0 != zero);
    if (tri3_more) {
        psx_check_interrupts_at(cpu, 0x80140018u);
        goto block_80140018;
    } else {
        psx_check_interrupts_at(cpu, 0x80140198u);
        goto block_80140198;
    }

block_80140198:
    ra = cpu->read_word(sp + 60);
    fp = cpu->read_word(sp + 56);
    s7 = cpu->read_word(sp + 52);
    s6 = cpu->read_word(sp + 48);
    s5 = cpu->read_word(sp + 44);
    s4 = cpu->read_word(sp + 40);
    s3 = cpu->read_word(sp + 36);
    s2 = cpu->read_word(sp + 32);
    s1 = cpu->read_word(sp + 28);
    s0 = cpu->read_word(sp + 24);
    {
        uint32_t jt = ra;                               /* latch jr target */
        sp += 64;                                       /* delay slot */
        psx_check_interrupts_at(cpu, jt);
        cpu->pc = jt;                                   /* jr $ra */
    }
    return cpu->gpr[2];
}
