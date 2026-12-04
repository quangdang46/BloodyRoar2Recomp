/* recon_8019.c — clean-room reconstructions of guest functions in the
 * 0x8019xxxx/0x801Axxxx band, ported from the cpst_ timing-faithful CPS
 * transliterations in cd_irq_probe.c.
 *
 * TIMING CONTRACT (proof/cps_fallthrough_cycle_wedge.md): this band is
 * CD/IRQ/kernel + GTE render-pipeline code. Unlike the game-logic cps_
 * bodies, these ports MUST keep the per-instruction psx_cyc_step /
 * psx_cyc_load_* / psx_cyc_lwc2_read / psx_icache_fetch / psx_slice_block
 * calls and the psx_gte_stall / psx_muldiv_* / gte_execute timing hooks —
 * device deadlines (CD IRQ, DMA, VBlank, GTE/MUL-DIV pipes) service
 * inside a piece only through them. clean_cost supplies only the
 * per-dispatch estimate; it does NOT replace intra-piece servicing.
 *
 * Coroutine contract (cd_irq_init_seq / cd_response_pump style): the body
 * resumes on cpu->pc via the entry switch, every psx_check_interrupts_at
 * is a hard IRQ/yield delivery point, and external jal targets tail-
 * dispatch through cpu->pc so clean_try_dispatch re-enters the callee.
 * clean_cps.map routes the entry + all continuation addrs here; the
 * cpst_* bodies in cd_irq_probe.c remain as unreachable shadow.
 *
 * The text-window ports at the bottom (text_win_emit / text_format_run)
 * use the ATOMIC variant: no cpu->pc resume switch; jal edges go through
 * rs_jal and IRQ resume falls through to generated dispatch.
 * All mutable state lives in cpu->gpr[]/guest RAM so scheduler longjmps
 * are safe.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

extern int      br2_bail_pending(void);
extern int      clean_try_dispatch(CPUState *cpu, uint32_t addr);
extern void     psx_dispatch_call(CPUState *cpu, uint32_t target_addr,
                                  uint32_t return_addr);

/* rs_jal — faithful guest `jal` from clean C: dispatch the callee
 * synchronously (clean port when covered, generated body otherwise),
 * return its v0. Same contract as recon_8015.c's rs_jal / ev.c's br2_jal.
 * Defined before the GPR #defines so its locals may use ra/pc/sp names. */
static uint32_t rs_jal(uint32_t fn, uint32_t link)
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

/* ao_jal — rs_jal + br2_clean_call_drive: identical contract, but a clean
 * CPS coroutine callee is driven to completion (cpu->pc stepped until the
 * chain returns to link) instead of being truncated after one piece.
 * Required for the atomic ports below whose jal targets may themselves be
 * CPS bodies. Defined before the GPR #defines like rs_jal. */
static uint32_t ao_jal(uint32_t fn, uint32_t link)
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

/* ======== cd_init_session (guest 0x80198AF0) ========
 * CD read-session init + async-Pause handshake (29 CPS blocks / 416
 * bytes). Probes the CD-init flag cell, busy-waits, walks the mc_session
 * channel table, issues CD cmd 9 via cd_cmd_issue_async, then polls the
 * session timers through cpst_8019a460 (cd_timer_read family). Ports the
 * cpst_80198af0 timing-faithful body 1:1 — the BIOS-trampoline /
 * mc_session / cd_cmd_issue_async jals are kernel+device boundaries that
 * need the generated CPS live-resume contract. */

void cd_init_session(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80198AF0, Size: 416 bytes, Blocks: 29 */
  if (cpu->pc == 0x80198B18u) { cpu->pc = 0; goto b_80198b18; }
  if (cpu->pc == 0x80198B50u) { cpu->pc = 0; goto b_80198b50; }
  if (cpu->pc == 0x80198B70u) { cpu->pc = 0; goto b_80198b70; }
  if (cpu->pc == 0x80198B84u) { cpu->pc = 0; goto b_80198b84; }
  if (cpu->pc == 0x80198BA0u) { cpu->pc = 0; goto b_80198ba0; }
  if (cpu->pc == 0x80198BE0u) { cpu->pc = 0; goto b_80198be0; }
  if (cpu->pc == 0x80198C04u) { cpu->pc = 0; goto b_80198c04; }
  if (cpu->pc == 0x80198C10u) { cpu->pc = 0; goto b_80198c10; }
  if (cpu->pc == 0x80198C1Cu) { cpu->pc = 0; goto b_80198c1c; }
  if (cpu->pc == 0x80198C40u) { cpu->pc = 0; goto b_80198c40; }
  if (cpu->pc == 0x80198C5Cu) { cpu->pc = 0; goto b_80198c5c; }
  if (cpu->pc == 0x80198B10u) { cpu->pc = 0; goto b_80198b10; }
  if (cpu->pc == 0x80198B34u) { cpu->pc = 0; goto b_80198b34; }
  if (cpu->pc == 0x80198B3Cu) { cpu->pc = 0; goto b_80198b3c; }
  if (cpu->pc == 0x80198B5Cu) { cpu->pc = 0; goto b_80198b5c; }
  if (cpu->pc == 0x80198B7Cu) { cpu->pc = 0; goto b_80198b7c; }
  if (cpu->pc == 0x80198B94u) { cpu->pc = 0; goto b_80198b94; }
  if (cpu->pc == 0x80198B98u) { cpu->pc = 0; goto b_80198b98; }
  if (cpu->pc == 0x80198BB0u) { cpu->pc = 0; goto b_80198bb0; }
  if (cpu->pc == 0x80198BC0u) { cpu->pc = 0; goto b_80198bc0; }
  if (cpu->pc == 0x80198BC4u) { cpu->pc = 0; goto b_80198bc4; }
  if (cpu->pc == 0x80198BCCu) { cpu->pc = 0; goto b_80198bcc; }
  if (cpu->pc == 0x80198BF8u) { cpu->pc = 0; goto b_80198bf8; }
  if (cpu->pc == 0x80198C38u) { cpu->pc = 0; goto b_80198c38; }
  if (cpu->pc == 0x80198C50u) { cpu->pc = 0; goto b_80198c50; }
  if (cpu->pc == 0x80198C54u) { cpu->pc = 0; goto b_80198c54; }
  if (cpu->pc == 0x80198C6Cu) { cpu->pc = 0; goto b_80198c6c; }
  if (cpu->pc == 0x80198C7Cu) { cpu->pc = 0; goto b_80198c7c; }

  cpu->pc = 0;
    /* Entry: if *0x801C7B4 bit0 clear -> B80198B18 else jal cd_busy_wait_fwd(0) first; frame (sp-=32, save ra/s1/s0). */
    if (psx_slice_block(cpu, 0x80198AF0u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80198AF0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198AF0: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14412, 2, 0x4u);  /* 0x80198AF4: 0x8C42C7B4  mask=v0 */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 32;  /* 0x80198AF8: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 24, ra);  /* 0x80198AFC: 0xAFBF0018 */
    psx_icache_fetch(cpu, 0x80198B00u);
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x80198B00: 0xAFB10014 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x80198B04: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7b4_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x80198B0C: 0xAFB00010 */
    if (flag7b4_clear) {
        psx_check_interrupts_at(cpu, 0x80198B18u);
        goto b_80198b18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198B10u);
    }

    goto b_80198b10;
     b_80198b10:
    /* jal cd_busy_wait_fwd(0); resume B80198B18. */
    if (psx_slice_block(cpu, 0x80198B10u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B10u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198B18u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198B14: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x801961CCu);
    cpu->pc = 0x801961CCu; return;  /* CPS jal -> cd_busy_wait_fwd (0x801961CC) */

     b_80198b18:
    /* s0 = 0x801CCB80 chan-state; *(s0+20) = 0; if *(s0+36) != 0 -> B80198B7C (wait pending job, then return 0) else B80198B34 (v0=1 -> run init). */
    if (psx_slice_block(cpu, 0x80198B18u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B18u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198B18: 0x3C10801C */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13440;  /* 0x80198B1C: 0x2610CB80 */
    psx_icache_fetch(cpu, 0x80198B20u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_word(s0 + 20, zero);  /* 0x80198B20: 0xAE000014 */
    v0 = psx_cyc_load_word(cpu, s0 + 36, 2, 0x10000u);  /* 0x80198B24: 0x8E020024  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198B28: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int job_pending = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198B30u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80198B30: 0x24020001 */
    if (job_pending) {
        psx_check_interrupts_at(cpu, 0x80198B7Cu);
        goto b_80198b7c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198B34u);
    }

    goto b_80198b34;
     b_80198b34:
    /* j -> B80198BC4. */
    if (psx_slice_block(cpu, 0x80198B34u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B34u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198B38: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198BC4u);
    goto b_80198bc4;  /* j */

     b_80198b3c:
    /* Phase-1 timeout: s0 = 0x801CCBA8; a0 = *s0; s0 -= 40 (0x801CCB80); jal mc_session(a0); resume B80198B50. */
    if (psx_slice_block(cpu, 0x80198B3Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B3Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198B3C: 0x3C10801C */
    psx_icache_fetch(cpu, 0x80198B40u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13400;  /* 0x80198B40: 0x2610CBA8 */
    a0 = psx_cyc_load_word(cpu, s0, 4, 0x10000u);  /* 0x80198B44: 0x8E040000  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198B50u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 40;  /* 0x80198B4C: 0x2610FFD8 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return;  /* CPS jal -> mc_session (0x80195D64) */

     b_80198b50:
    /* v0 = -1; *(s0+36) = 0; -> B80198BC4 (run init). */
    if (psx_slice_block(cpu, 0x80198B50u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B50u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80198B50: 0x2402FFFF */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_word(s0 + 36, zero);  /* 0x80198B58: 0xAE000024 */
    psx_check_interrupts_at(cpu, 0x80198BC4u);
    goto b_80198bc4;  /* j */

     b_80198b5c:
    /* Phase-2 timeout: s0 = 0x801CCBA8; a0 = *s0; s0 -= 40; jal mc_session(a0); resume B80198B70. */
    if (psx_slice_block(cpu, 0x80198B5Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B5Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198B5C: 0x3C10801C */
    psx_icache_fetch(cpu, 0x80198B60u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13400;  /* 0x80198B60: 0x2610CBA8 */
    a0 = psx_cyc_load_word(cpu, s0, 4, 0x10000u);  /* 0x80198B64: 0x8E040000  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198B70u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 40;  /* 0x80198B6C: 0x2610FFD8 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return;  /* CPS jal -> mc_session (0x80195D64) */

     b_80198b70:
    /* *(s0+36) = 0 -> B80198C7C return. */
    if (psx_slice_block(cpu, 0x80198B70u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B70u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_word(s0 + 36, zero);  /* 0x80198B70: 0xAE000024 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198B78: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198C7Cu);
    goto b_80198c7c;  /* j */

     b_80198b7c:
    /* jal cpst_8019a460(-1) — sample clock; resume B80198B84. */
    if (psx_slice_block(cpu, 0x80198B7Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B7Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198B84u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198B80u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198B80: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198b84:
    /* v1 = *(s0+36) job flag; s1 = v0 timestamp; if v1 == 0 -> B80198BC0 (return 0) else B80198B94. */
    if (psx_slice_block(cpu, 0x80198B84u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B84u);
    v1 = psx_cyc_load_word(cpu, s0 + 36, 3, 0x10000u);  /* 0x80198B84: 0x8E030024  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198B88: 0x00000000 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int job_done = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198B90u);
    psx_cyc_step(cpu, 0x20005u);  /* mask=v0|s1 */
    s1 = v0;  /* 0x80198B90: 0x00408821 */
    if (job_done) {
        psx_check_interrupts_at(cpu, 0x80198BC0u);
        goto b_80198bc0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198B94u);
    }

    goto b_80198b94;
     b_80198b94:
    /* s0 += 36 (poll the job-flag word) -> B80198B98. */
    if (psx_slice_block(cpu, 0x80198B94u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B94u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 += 36;  /* 0x80198B94: 0x26100024 */
    /* fall through to block_80198B98 */

    goto b_80198b98;
     b_80198b98:
    /* jal cpst_8019a460(-1); resume B80198BA0. */
    if (psx_slice_block(cpu, 0x80198B98u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198B98u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198BA0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198B9C: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198ba0:
    /* if (v0 - s1) >= 121 -> B80198B3C (re-issue mc_session) else B80198BB0. */
    if (psx_slice_block(cpu, 0x80198BA0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BA0u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 -= s1;  /* 0x80198BA0: 0x00511023 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)121;  /* 0x80198BA4: 0x2C420079 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int elapsed_ge_121 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BAC: 0x00000000 */
    if (elapsed_ge_121) {
        psx_check_interrupts_at(cpu, 0x80198B3Cu);
        goto b_80198b3c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198BB0u);
    }

    goto b_80198bb0;
     b_80198bb0:
    /* if *s0 != 0 -> B80198B98 (keep waiting) else B80198BC0. */
    if (psx_slice_block(cpu, 0x80198BB0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BB0u);
    v0 = psx_cyc_load_word(cpu, s0, 2, 0x10000u);  /* 0x80198BB0: 0x8E020000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BB4: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag_still_set = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BBC: 0x00000000 */
    if (flag_still_set) {
        psx_check_interrupts_at(cpu, 0x80198B98u);
        goto b_80198b98;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198BC0u);
    }

    goto b_80198bc0;
     b_80198bc0:
    /* v0 = 0 -> B80198BC4 (return 0: a job was already pending). */
    if (psx_slice_block(cpu, 0x80198BC0u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BC0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80198BC0: 0x00001021 */
    /* fall through to block_80198BC4 */

    goto b_80198bc4;
     b_80198bc4:
    /* if v0 == 0 -> B80198C7C return 0 else B80198BCC (run init sequence). */
    if (psx_slice_block(cpu, 0x80198BC4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BC4u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ret_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BC8: 0x00000000 */
    if (ret_zero) {
        psx_check_interrupts_at(cpu, 0x80198C7Cu);
        goto b_80198c7c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198BCCu);
    }

    goto b_80198bcc;
     b_80198bcc:
    /* s1 = 0x801CCBAC; a0 = *s1; jal mc_session_b(a0); resume B80198BE0. */
    if (psx_slice_block(cpu, 0x80198BCCu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BCCu);
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198BCC: 0x3C11801C */
    psx_icache_fetch(cpu, 0x80198BD0u);
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 -= 13396;  /* 0x80198BD0: 0x2631CBAC */
    a0 = psx_cyc_load_word(cpu, s1, 4, 0x20000u);  /* 0x80198BD4: 0x8E240000  mask=s1 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198BE0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BDC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80195D78u);
    cpu->pc = 0x80195D78u; return;  /* CPS jal -> mc_session_b (0x80195D78) */

     b_80198be0:
    /* if (*0x801C7B4 & 1) == 0 -> B80198C04 else B80198BF8. */
    if (psx_slice_block(cpu, 0x80198BE0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BE0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198BE0: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14412, 2, 0x4u);  /* 0x80198BE4: 0x8C42C7B4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BE8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x80198BEC: 0x30420001 */
    psx_icache_fetch(cpu, 0x80198BF0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7b4_clear_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198BF4: 0x00000000 */
    if (flag7b4_clear_b) {
        psx_check_interrupts_at(cpu, 0x80198C04u);
        goto b_80198c04;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198BF8u);
    }

    goto b_80198bf8;
     b_80198bf8:
    /* a0 = *(s1+4); jal cd_cmd_dispatch3(a0); resume B80198C04. */
    if (psx_slice_block(cpu, 0x80198BF8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198BF8u);
    a0 = psx_cyc_load_word(cpu, s1 + 4, 4, 0x20000u);  /* 0x80198BF8: 0x8E240004  mask=s1 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198C04u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198C00u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C00: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801961A8u);
    cpu->pc = 0x801961A8u; return;  /* CPS jal -> cd_cmd_dispatch3 (0x801961A8) */

     b_80198c04:
    /* a0 = 0x801A8590; jal mc_session(a0); resume B80198C10. */
    if (psx_slice_block(cpu, 0x80198C04u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C04u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x80198C04: 0x3C04801A */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198C10u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 31344;  /* 0x80198C0C: 0x24848590 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return;  /* CPS jal -> mc_session (0x80195D64) */

     b_80198c10:
    /* jal cd_cmd_issue_async(a0 = 9, a1 = 0); resume B80198C1C. */
    if (psx_slice_block(cpu, 0x80198C10u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C10u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 9;  /* 0x80198C10: 0x24040009 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198C1Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x80198C18: 0x00002821 */
    psx_check_interrupts_at(cpu, 0x80195EC8u);
    cpu->pc = 0x80195EC8u; return;  /* CPS jal -> cd_cmd_issue_async (0x80195EC8) */

     b_80198c1c:
    /* *(s1-8) = 1 (mark slot); test *(s1-8) == 0 -> return else B80198C38. */
    if (psx_slice_block(cpu, 0x80198C1Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C1Cu);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = s1 + -44;  /* 0x80198C1C: 0x2622FFD4 */
    psx_icache_fetch(cpu, 0x80198C20u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 1;  /* 0x80198C20: 0x24030001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 36, v1);  /* 0x80198C24: 0xAC430024 */
    v0 = psx_cyc_load_word(cpu, s1 + -8, 2, 0x20000u);  /* 0x80198C28: 0x8E22FFF8  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C2C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198C30u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int slot_flag_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C34: 0x00000000 */
    if (slot_flag_clear) {
        psx_check_interrupts_at(cpu, 0x80198C7Cu);
        goto b_80198c7c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198C38u);
    }

    goto b_80198c38;
     b_80198c38:
    /* jal cpst_8019a460(-1); resume B80198C40. */
    if (psx_slice_block(cpu, 0x80198C38u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C38u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198C40u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198C3C: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198c40:
    /* v1 = *(s1-8) next-slot flag; s0 = v0 timestamp; if v1 == 0 -> B80198C7C done else B80198C50. */
    if (psx_slice_block(cpu, 0x80198C40u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C40u);
    v1 = psx_cyc_load_word(cpu, s1 + -8, 3, 0x20000u);  /* 0x80198C40: 0x8E23FFF8  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C44: 0x00000000 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int slot_done = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    s0 = v0;  /* 0x80198C4C: 0x00408021 */
    if (slot_done) {
        psx_check_interrupts_at(cpu, 0x80198C7Cu);
        goto b_80198c7c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198C50u);
    }

    goto b_80198c50;
     b_80198c50:
    /* s1 -= 8 (next slot) -> B80198C54. */
    if (psx_slice_block(cpu, 0x80198C50u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C50u);
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 -= 8;  /* 0x80198C50: 0x2631FFF8 */
    /* fall through to block_80198C54 */

    goto b_80198c54;
     b_80198c54:
    /* jal cpst_8019a460(-1); resume B80198C5C. */
    if (psx_slice_block(cpu, 0x80198C54u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C54u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198C5Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198C58: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198c5c:
    /* if (v0 - s0) >= 121 -> B80198B5C (timeout: re-issue + clear flag) else B80198C6C. */
    if (psx_slice_block(cpu, 0x80198C5Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C5Cu);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 -= s0;  /* 0x80198C5C: 0x00501023 */
    psx_icache_fetch(cpu, 0x80198C60u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)121;  /* 0x80198C60: 0x2C420079 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int elapsed_ge_121_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C68: 0x00000000 */
    if (elapsed_ge_121_b) {
        psx_check_interrupts_at(cpu, 0x80198B5Cu);
        goto b_80198b5c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198C6Cu);
    }

    goto b_80198c6c;
     b_80198c6c:
    /* if *s1 != 0 -> B80198C54 (keep waiting this slot) else B80198C7C done. */
    if (psx_slice_block(cpu, 0x80198C6Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C6Cu);
    v0 = psx_cyc_load_word(cpu, s1, 2, 0x20000u);  /* 0x80198C6C: 0x8E220000  mask=s1 */
    psx_icache_fetch(cpu, 0x80198C70u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C70: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int slot_busy = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198C78: 0x00000000 */
    if (slot_busy) {
        psx_check_interrupts_at(cpu, 0x80198C54u);
        goto b_80198c54;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198C7Cu);
    }

    goto b_80198c7c;
     b_80198c7c:
    /* Epilogue: restore ra/s1/s0, sp += 32, jr ra. */
    if (psx_slice_block(cpu, 0x80198C7Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C7Cu);
    ra = psx_cyc_load_word(cpu, sp + 24, 31, 0x20000000u);  /* 0x80198C7C: 0x8FBF0018  mask=sp */
    psx_icache_fetch(cpu, 0x80198C80u);
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x80198C80: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x80198C84: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80198C88 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 32;  /* 0x80198C8C: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_80198C88);
    cpu->pc = jt_80198C88; return;  /* CPS: jr $ra */
}

/* ======== cd_read_setup_cps (guest 0x80198C90) ========
 * CD read-setup entry (25 CPS blocks). Reads the pending command block,
 * calls cd_read_open / cd_cmd_issue_sync / cd_cmd_dispatch3 and the
 * mc_session pair; timing-faithful port of cpst_80198c90. The cd.c
 * cd_read_setup(count,pos,mode) 3-arg host wrapper is unchanged — it
 * forwards through call_guest4 into this body.
 *
 * Guest semantics (a0 -> s4, a1 -> s3, a2 -> s2):
 *   frame sp-=40; s0 = 0x801CCBA4 (slot flag cell)
 *   wait-for-slot: while *s0 != 0 poll cd_timer_read_b(-1); if the
 *     timestamp delta >= 121 ticks -> timeout path: a0 = *0x801CCBA8,
 *     jal mc_session(a0), then *(0x801CCB80+36) = 0 and retry the wait
 *   slot free (9D0C): a0 = 0x801CCB80 chan-state;
 *     *(a0+12) = s2 (mode); sector size by mode & 0x30:
 *       0x00 -> 512, 0x20 -> 585, else -> 582  -> *(a0+16)
 *   *(s0+12) |= 0x20; *(s0+4) = s3; *(s0) = s4 (delay slot)
 *   jal mc_session(0)      -> *(s0+40) = v0
 *   jal mc_session_b(0)    -> *(s0+44) = v0
 *   if (*0x801C7B4 & 1):    jal cd_cmd_dispatch3(0) -> *(s0+48) = v0
 *   jal cd_timer_read_b(-1)-> *(s0+28) = v0
 *   jal cd_status_raw; v0 &= 0xE0; if != 0 -> jal cd_cmd_issue_sync(9,0,0)
 *   jal cd_read_open(0) -> return (0 < v0, signed) via epilogue. */

void cd_read_setup_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80198C90, Size: 412 bytes, Blocks: 25 */
  if (cpu->pc == 0x80198CD4u) { cpu->pc = 0; goto b_80198cd4; }
  if (cpu->pc == 0x80198CECu) { cpu->pc = 0; goto b_80198cec; }
  if (cpu->pc == 0x80198D50u) { cpu->pc = 0; goto b_80198d50; }
  if (cpu->pc == 0x80198DA4u) { cpu->pc = 0; goto b_80198da4; }
  if (cpu->pc == 0x80198DB0u) { cpu->pc = 0; goto b_80198db0; }
  if (cpu->pc == 0x80198DD0u) { cpu->pc = 0; goto b_80198dd0; }
  if (cpu->pc == 0x80198DDCu) { cpu->pc = 0; goto b_80198ddc; }
  if (cpu->pc == 0x80198DE8u) { cpu->pc = 0; goto b_80198de8; }
  if (cpu->pc == 0x80198E00u) { cpu->pc = 0; goto b_80198e00; }
  if (cpu->pc == 0x80198E08u) { cpu->pc = 0; goto b_80198e08; }
  if (cpu->pc == 0x80198CCCu) { cpu->pc = 0; goto b_80198ccc; }
  if (cpu->pc == 0x80198CE4u) { cpu->pc = 0; goto b_80198ce4; }
  if (cpu->pc == 0x80198CFCu) { cpu->pc = 0; goto b_80198cfc; }
  if (cpu->pc == 0x80198D0Cu) { cpu->pc = 0; goto b_80198d0c; }
  if (cpu->pc == 0x80198D2Cu) { cpu->pc = 0; goto b_80198d2c; }
  if (cpu->pc == 0x80198D34u) { cpu->pc = 0; goto b_80198d34; }
  if (cpu->pc == 0x80198D3Cu) { cpu->pc = 0; goto b_80198d3c; }
  if (cpu->pc == 0x80198D5Cu) { cpu->pc = 0; goto b_80198d5c; }
  if (cpu->pc == 0x80198D68u) { cpu->pc = 0; goto b_80198d68; }
  if (cpu->pc == 0x80198D74u) { cpu->pc = 0; goto b_80198d74; }
  if (cpu->pc == 0x80198D80u) { cpu->pc = 0; goto b_80198d80; }
  if (cpu->pc == 0x80198DC8u) { cpu->pc = 0; goto b_80198dc8; }
  if (cpu->pc == 0x80198DD4u) { cpu->pc = 0; goto b_80198dd4; }
  if (cpu->pc == 0x80198DF4u) { cpu->pc = 0; goto b_80198df4; }

  cpu->pc = 0;
    /* Entry: frame (sp-=40); s4 = a0, s3 = a1, s2 = a2; s0 = 0x801CCBA4; if *s0 == 0 -> B80198D0C else wait-for-slot loop (timestamp polls, 121-tick timeout -> B80198D3C re-issue). */
    if (psx_slice_block(cpu, 0x80198C90u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x80198C90u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 40;  /* 0x80198C90: 0x27BDFFD8 */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 32, s4);  /* 0x80198C94: 0xAFB40020 */
    psx_cyc_step(cpu, 0x100011u);  /* mask=a0|s4 */
    s4 = a0;  /* 0x80198C98: 0x0080A021 */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 28, s3);  /* 0x80198C9C: 0xAFB3001C */
    psx_icache_fetch(cpu, 0x80198CA0u);
    psx_cyc_step(cpu, 0x80021u);  /* mask=a1|s3 */
    s3 = a1;  /* 0x80198CA0: 0x00A09821 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x80198CA4: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198CA8: 0x3C10801C */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13404;  /* 0x80198CAC: 0x2610CBA4 */
    psx_icache_fetch(cpu, 0x80198CB0u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 36, ra);  /* 0x80198CB0: 0xAFBF0024 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 24, s2);  /* 0x80198CB4: 0xAFB20018 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x80198CB8: 0xAFB10014 */
    v0 = psx_cyc_load_word(cpu, s0, 2, 0x10000u);  /* 0x80198CBC: 0x8E020000  mask=s0 */
    psx_icache_fetch(cpu, 0x80198CC0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198CC0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int slot_free = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40041u);  /* mask=a2|s2 */
    s2 = a2;  /* 0x80198CC8: 0x00C09021 */
    if (slot_free) {
        psx_check_interrupts_at(cpu, 0x80198D0Cu);
        goto b_80198d0c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198CCCu);
    }

    goto b_80198ccc;
     b_80198ccc:
    /* jal cpst_8019a460(-1); resume B80198CD4. */
    if (psx_slice_block(cpu, 0x80198CCCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198CCCu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198CD4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198CD0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198CD0: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198cd4:
    /* v1 = *s0 slot flag; s1 = v0 timestamp; if v1 == 0 -> B80198D0C (slot free) else B80198CE4. */
    if (psx_slice_block(cpu, 0x80198CD4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198CD4u);
    v1 = psx_cyc_load_word(cpu, s0, 3, 0x10000u);  /* 0x80198CD4: 0x8E030000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198CD8: 0x00000000 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int slot_free_b = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198CE0u);
    psx_cyc_step(cpu, 0x20005u);  /* mask=v0|s1 */
    s1 = v0;  /* 0x80198CE0: 0x00408821 */
    if (slot_free_b) {
        psx_check_interrupts_at(cpu, 0x80198D0Cu);
        goto b_80198d0c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198CE4u);
    }

    goto b_80198ce4;
     b_80198ce4:
    /* jal cpst_8019a460(-1); resume B80198CEC. */
    if (psx_slice_block(cpu, 0x80198CE4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198CE4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198CECu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198CE8: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198cec:
    /* if (v0 - s1) >= 121 -> B80198D3C (timeout re-issue) else B80198CFC. */
    if (psx_slice_block(cpu, 0x80198CECu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198CECu);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 -= s1;  /* 0x80198CEC: 0x00511023 */
    psx_icache_fetch(cpu, 0x80198CF0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)121;  /* 0x80198CF0: 0x2C420079 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int elapsed_ge_121 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198CF8: 0x00000000 */
    if (elapsed_ge_121) {
        psx_check_interrupts_at(cpu, 0x80198D3Cu);
        goto b_80198d3c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198CFCu);
    }

    goto b_80198cfc;
     b_80198cfc:
    /* if *s0 != 0 -> B80198CE4 (keep waiting) else B80198D0C. */
    if (psx_slice_block(cpu, 0x80198CFCu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198CFCu);
    v0 = psx_cyc_load_word(cpu, s0, 2, 0x10000u);  /* 0x80198CFC: 0x8E020000  mask=s0 */
    psx_icache_fetch(cpu, 0x80198D00u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198D00: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int slot_busy = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198D08: 0x00000000 */
    if (slot_busy) {
        psx_check_interrupts_at(cpu, 0x80198CE4u);
        goto b_80198ce4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198D0Cu);
    }

    goto b_80198d0c;
     b_80198d0c:
    /* a0 = 0x801CCB80 chan-state; *(a0+12) = s2 (mode); v1 = mode & 0x30; if bits clear -> B80198D5C (512) elif == 0x20 -> B80198D68 (585) else B80198D34. */
    if (psx_slice_block(cpu, 0x80198D0Cu, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D0Cu);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198D0C: 0x3C04801C */
    psx_icache_fetch(cpu, 0x80198D10u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 13440;  /* 0x80198D10: 0x2484CB80 */
    psx_cyc_step(cpu, 0x40010u);  /* mask=a0|s2 */
    cpu->write_word(a0 + 12, s2);  /* 0x80198D14: 0xAC92000C */
    v0 = psx_cyc_load_word(cpu, a0 + 12, 2, 0x10u);  /* 0x80198D18: 0x8C82000C  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198D1C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198D20u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 & 0x0030;  /* 0x80198D20: 0x30430030 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int mode_bits_clear = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 32;  /* 0x80198D28: 0x24020020 */
    if (mode_bits_clear) {
        psx_check_interrupts_at(cpu, 0x80198D5Cu);
        goto b_80198d5c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198D2Cu);
    }

    goto b_80198d2c;
     b_80198d2c:
    /* if (mode & 0x30) == 0x20 -> B80198D68 else B80198D34; delay slot v0 = 582. */
    if (psx_slice_block(cpu, 0x80198D2Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D2Cu);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int mode_eq_32 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198D30u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 582;  /* 0x80198D30: 0x24020246 */
    if (mode_eq_32) {
        psx_check_interrupts_at(cpu, 0x80198D68u);
        goto b_80198d68;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198D34u);
    }

    goto b_80198d34;
     b_80198d34:
    /* j -> B80198D74 (sector size = 582 path). */
    if (psx_slice_block(cpu, 0x80198D34u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D34u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198D38: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198D74u);
    goto b_80198d74;  /* j */

     b_80198d3c:
    /* Slot-wait timeout: s0 = 0x801CCBA8; a0 = *s0; s0 -= 40 (0x801CCB80); jal mc_session(a0); resume B80198D50. */
    if (psx_slice_block(cpu, 0x80198D3Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D3Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198D3C: 0x3C10801C */
    psx_icache_fetch(cpu, 0x80198D40u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13400;  /* 0x80198D40: 0x2610CBA8 */
    a0 = psx_cyc_load_word(cpu, s0, 4, 0x10000u);  /* 0x80198D44: 0x8E040000  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198D50u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 40;  /* 0x80198D4C: 0x2610FFD8 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return;  /* CPS jal -> mc_session (0x80195D64) */

     b_80198d50:
    /* *(s0+36) = 0 -> B80198D0C (retry slot wait). */
    if (psx_slice_block(cpu, 0x80198D50u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D50u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_word(s0 + 36, zero);  /* 0x80198D50: 0xAE000024 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198D58: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198D0Cu);
    goto b_80198d0c;  /* j */

     b_80198d5c:
    /* *(a0+16) = 512 (sector size) -> B80198D80. */
    if (psx_slice_block(cpu, 0x80198D5Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D5Cu);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 512;  /* 0x80198D5C: 0x24020200 */
    psx_icache_fetch(cpu, 0x80198D60u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(a0 + 16, v0);  /* 0x80198D64: 0xAC820010 */
    psx_check_interrupts_at(cpu, 0x80198D80u);
    goto b_80198d80;  /* j */

     b_80198d68:
    /* *(a0+16) = 585 -> B80198D80. */
    if (psx_slice_block(cpu, 0x80198D68u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D68u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 585;  /* 0x80198D68: 0x24020249 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198D70u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(a0 + 16, v0);  /* 0x80198D70: 0xAC820010 */
    psx_check_interrupts_at(cpu, 0x80198D80u);
    goto b_80198d80;  /* j */

     b_80198d74:
    /* *(0x801CCB80+16) = 582 -> B80198D80. */
    if (psx_slice_block(cpu, 0x80198D74u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D74u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198D74: 0x3C03801C */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 -= 13440;  /* 0x80198D78: 0x2463CB80 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1 + 16, v0);  /* 0x80198D7C: 0xAC620010 */
    /* fall through to block_80198D80 */

    goto b_80198d80;
     b_80198d80:
    /* s0 = 0x801CCB80; *(s0+12) |= 0x20; *(s0+4) = s3; a0 = 0; *(s0) = s4 (delay); jal mc_session(0); resume B80198DA4. */
    if (psx_slice_block(cpu, 0x80198D80u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x80198D80u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198D80: 0x3C10801C */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13440;  /* 0x80198D84: 0x2610CB80 */
    v0 = psx_cyc_load_word(cpu, s0 + 12, 2, 0x10000u);  /* 0x80198D88: 0x8E02000C  mask=s0 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198D8C: 0x00002021 */
    psx_icache_fetch(cpu, 0x80198D90u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 |= 0x0020;  /* 0x80198D90: 0x34420020 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 12, v0);  /* 0x80198D94: 0xAE02000C */
    psx_cyc_step(cpu, 0x90000u);  /* mask=s0|s3 */
    cpu->write_word(s0 + 4, s3);  /* 0x80198D98: 0xAE130004 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198DA4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198DA0u);
    psx_cyc_step(cpu, 0x110000u);  /* mask=s0|s4 */
    cpu->write_word(s0, s4);  /* 0x80198DA0: 0xAE140000 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return;  /* CPS jal -> mc_session (0x80195D64) */

     b_80198da4:
    /* *(s0+40) = v0; a0 = 0; jal mc_session_b(0); resume B80198DB0. */
    if (psx_slice_block(cpu, 0x80198DA4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DA4u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198DA4: 0x00002021 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198DB0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 40, v0);  /* 0x80198DAC: 0xAE020028 */
    psx_check_interrupts_at(cpu, 0x80195D78u);
    cpu->pc = 0x80195D78u; return;  /* CPS jal -> mc_session_b (0x80195D78) */

     b_80198db0:
    /* *(s0+44) = v0; if (*0x801C7B4 & 1) == 0 -> B80198DD4 else B80198DC8: jal cd_cmd_dispatch3(0) -> *(s0+48) = v0 -> B80198DD4. */
    if (psx_slice_block(cpu, 0x80198DB0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DB0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198DB0: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -14412, 3, 0x8u);  /* 0x80198DB4: 0x8C63C7B4  mask=v1 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 44, v0);  /* 0x80198DB8: 0xAE02002C */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 &= 0x0001;  /* 0x80198DBC: 0x30630001 */
    psx_icache_fetch(cpu, 0x80198DC0u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int flag7b4_clear = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198DC4: 0x00000000 */
    if (flag7b4_clear) {
        psx_check_interrupts_at(cpu, 0x80198DD4u);
        goto b_80198dd4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198DC8u);
    }

    goto b_80198dc8;
     b_80198dc8:
    /* a0 = 0; jal cd_cmd_dispatch3(0); resume B80198DD0. */
    if (psx_slice_block(cpu, 0x80198DC8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DC8u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198DD0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198DCC: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x801961A8u);
    cpu->pc = 0x801961A8u; return;  /* CPS jal -> cd_cmd_dispatch3 (0x801961A8) */

     b_80198dd0:
    /* *(s0+48) = v0 -> B80198DD4. */
    if (psx_slice_block(cpu, 0x80198DD0u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DD0u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 48, v0);  /* 0x80198DD0: 0xAE020030 */
    /* fall through to block_80198DD4 */

    goto b_80198dd4;
     b_80198dd4:
    /* jal cpst_8019a460(-1); resume B80198DDC. */
    if (psx_slice_block(cpu, 0x80198DD4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DD4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198DDCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198DD8: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198ddc:
    /* *(s0+28) = v0; jal cd_status_raw; resume B80198DE8. */
    if (psx_slice_block(cpu, 0x80198DDCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DDCu);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 28, v0);  /* 0x80198DDC: 0xAE02001C */
    psx_icache_fetch(cpu, 0x80198DE0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198DE8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198DE4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80195BE0u);
    cpu->pc = 0x80195BE0u; return;  /* CPS jal -> cd_status_raw (0x80195BE0) */

     b_80198de8:
    /* v0 &= 0xE0; a0 = 9; if == 0 -> B80198E00 else B80198DF4: jal cd_cmd_issue_sync(9, 0, 0) -> B80198E00. */
    if (psx_slice_block(cpu, 0x80198DE8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DE8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x00E0;  /* 0x80198DE8: 0x304200E0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int stat_bits_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198DF0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 9;  /* 0x80198DF0: 0x24040009 */
    if (stat_bits_clear) {
        psx_check_interrupts_at(cpu, 0x80198E00u);
        goto b_80198e00;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198DF4u);
    }

    goto b_80198df4;
     b_80198df4:
    /* a1 = 0, a2 = 0; jal cd_cmd_issue_sync(a0 = 9); resume B80198E00. */
    if (psx_slice_block(cpu, 0x80198DF4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198DF4u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x80198DF4: 0x00002821 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198E00u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = zero;  /* 0x80198DFC: 0x00003021 */
    psx_check_interrupts_at(cpu, 0x80195FFCu);
    cpu->pc = 0x80195FFCu; return;  /* CPS jal -> cd_cmd_issue_sync (0x80195FFC) */

     b_80198e00:
    /* a0 = 0; jal cd_read_open(0); resume B80198E08. */
    if (psx_slice_block(cpu, 0x80198E00u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E00u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198E08u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198E04: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x80198908u);
    cpu->pc = 0x80198908u; return;  /* CPS jal -> cd_read_open (0x80198908) */

     b_80198e08:
    /* v0 = (0 < v0) signed -> return via epilogue. */
    if (psx_slice_block(cpu, 0x80198E08u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E08u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = (int32_t)zero < (int32_t)v0;  /* 0x80198E08: 0x0002102A */
    ra = psx_cyc_load_word(cpu, sp + 36, 31, 0x20000000u);  /* 0x80198E0C: 0x8FBF0024  mask=sp */
    psx_icache_fetch(cpu, 0x80198E10u);
    s4 = psx_cyc_load_word(cpu, sp + 32, 20, 0x20000000u);  /* 0x80198E10: 0x8FB40020  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x80198E14: 0x8FB3001C  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x80198E18: 0x8FB20018  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x80198E1C: 0x8FB10014  mask=sp */
    psx_icache_fetch(cpu, 0x80198E20u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x80198E20: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80198E24 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 40;  /* 0x80198E28: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_80198E24);
    cpu->pc = jt_80198E24; return;  /* CPS: jr $ra */
}

/* ======== cd_chan_cmd_pump_cps (guest 0x801A0660) ========
 * CD command pump, up to 8 retries (22 CPS blocks / 324 bytes): XOR
 * checksum over the 126-byte command image at a2, then the
 * cd_svc_50/4e/5c/4f + cd_bzero service calls with retry-on-mismatch.
 * The cd.c cd_chan_cmd_pump(a0,a1,a2) 3-arg host wrapper is unchanged —
 * it forwards through call_guest4 into this body. */

void cd_chan_cmd_pump_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x801A0660, Size: 324 bytes, Blocks: 22 */
  if (cpu->pc == 0x801A06D4u) { cpu->pc = 0; goto b_801a06d4; }
  if (cpu->pc == 0x801A06E4u) { cpu->pc = 0; goto b_801a06e4; }
  if (cpu->pc == 0x801A06F4u) { cpu->pc = 0; goto b_801a06f4; }
  if (cpu->pc == 0x801A0708u) { cpu->pc = 0; goto b_801a0708; }
  if (cpu->pc == 0x801A0710u) { cpu->pc = 0; goto b_801a0710; }
  if (cpu->pc == 0x801A0720u) { cpu->pc = 0; goto b_801a0720; }
  if (cpu->pc == 0x801A0734u) { cpu->pc = 0; goto b_801a0734; }
  if (cpu->pc == 0x801A0744u) { cpu->pc = 0; goto b_801a0744; }
  if (cpu->pc == 0x801A069Cu) { cpu->pc = 0; goto b_801a069c; }
  if (cpu->pc == 0x801A06B4u) { cpu->pc = 0; goto b_801a06b4; }
  if (cpu->pc == 0x801A06C0u) { cpu->pc = 0; goto b_801a06c0; }
  if (cpu->pc == 0x801A06CCu) { cpu->pc = 0; goto b_801a06cc; }
  if (cpu->pc == 0x801A06ECu) { cpu->pc = 0; goto b_801a06ec; }
  if (cpu->pc == 0x801A0700u) { cpu->pc = 0; goto b_801a0700; }
  if (cpu->pc == 0x801A0728u) { cpu->pc = 0; goto b_801a0728; }
  if (cpu->pc == 0x801A073Cu) { cpu->pc = 0; goto b_801a073c; }
  if (cpu->pc == 0x801A0750u) { cpu->pc = 0; goto b_801a0750; }
  if (cpu->pc == 0x801A0758u) { cpu->pc = 0; goto b_801a0758; }
  if (cpu->pc == 0x801A076Cu) { cpu->pc = 0; goto b_801a076c; }
  if (cpu->pc == 0x801A077Cu) { cpu->pc = 0; goto b_801a077c; }
  if (cpu->pc == 0x801A0780u) { cpu->pc = 0; goto b_801a0780; }

  cpu->pc = 0;
    /* Entry: frame (sp-=176, save s0-s5/ra); s0 = a0, s4 = a1, s3 = a2 (126-byte cmd image); s1 = 0 (retry); v1 = s3, a1 = 0, a0 = 126 -> XOR-fold loop. */
    if (psx_slice_block(cpu, 0x801A0660u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0660u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 176;  /* 0x801A0660: 0x27BDFF50 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 144, s0);  /* 0x801A0664: 0xAFB00090 */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x801A0668: 0x00808021 */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 160, s4);  /* 0x801A066C: 0xAFB400A0 */
    psx_icache_fetch(cpu, 0x801A0670u);
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    s4 = a1;  /* 0x801A0670: 0x00A0A021 */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 156, s3);  /* 0x801A0674: 0xAFB3009C */
    psx_cyc_step(cpu, 0x80041u);  /* mask=a2|s3 */
    s3 = a2;  /* 0x801A0678: 0x00C09821 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 148, s1);  /* 0x801A067C: 0xAFB10094 */
    psx_icache_fetch(cpu, 0x801A0680u);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x801A0680: 0x00008821 */
    psx_cyc_step(cpu, 0x80009u);  /* mask=v1|s3 */
    v1 = s3;  /* 0x801A0684: 0x02601821 */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x801A0688: 0x00002821 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 126;  /* 0x801A068C: 0x2404007E */
    psx_icache_fetch(cpu, 0x801A0690u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 168, ra);  /* 0x801A0690: 0xAFBF00A8 */
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 164, s5);  /* 0x801A0694: 0xAFB500A4 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 152, s2);  /* 0x801A0698: 0xAFB20098 */
    /* fall through to block_801A069C */

    goto b_801a069c;
     b_801a069c:
    /* XOR-fold loop: a1 ^= *v1++ while --a0 >= 0 (127 bytes) -> B801A06B4. */
    if (psx_slice_block(cpu, 0x801A069Cu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801A069Cu);
    v0 = psx_cyc_load_byte(cpu, v1, 2, 0x8u);  /* 0x801A069C: 0x90620000  mask=v1 */
    psx_icache_fetch(cpu, 0x801A06A0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x801A06A0: 0x24630001 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x801A06A4: 0x2484FFFF */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    v0 = a1 ^ v0;  /* 0x801A06A8: 0x00A21026 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    int xor_more = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A06B0u);
    psx_cyc_step(cpu, 0x25u);  /* mask=v0|a1 */
    a1 = v0;  /* 0x801A06B0: 0x00402821 */
    if (xor_more) {
        psx_check_interrupts_at(cpu, 0x801A069Cu);
        goto b_801a069c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A06B4u);
    }

    goto b_801a06b4;
     b_801a06b4:
    /* *v1 = checksum byte; s5 = 1 (expected svc result); s2 = sp+16 (128-byte resp buf) -> B801A06C0. */
    if (psx_slice_block(cpu, 0x801A06B4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06B4u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x801A06B4: 0xA0620000 */
    psx_cyc_step(cpu, 0x200001u);  /* mask=s5 */
    s5 = 1;  /* 0x801A06B8: 0x24150001 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    s2 = sp + 16;  /* 0x801A06BC: 0x27B20010 */
    /* fall through to block_801A06C0 */

    goto b_801a06c0;
     b_801a06c0:
    /* if s1 >= 8 -> B801A0780 return 0 (retries exhausted) else B801A06CC. */
    if (psx_slice_block(cpu, 0x801A06C0u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06C0u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = (int32_t)s1 < 8;  /* 0x801A06C0: 0x2A220008 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int retries_ge_8 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A06C8: 0x00001021 */
    if (retries_ge_8) {
        psx_check_interrupts_at(cpu, 0x801A0780u);
        goto b_801a0780;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A06CCu);
    }

    goto b_801a06cc;
     b_801a06cc:
    /* jal cd_svc_50; resume B801A06D4. */
    if (psx_slice_block(cpu, 0x801A06CCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06CCu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A06D4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A06D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A06D0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A0610u);
    cpu->pc = 0x801A0610u; return;  /* CPS jal -> cd_svc_50 (0x801A0610) */

     b_801a06d4:
    /* jal cd_svc_4e(s0, s4, s3); resume B801A06E4. */
    if (psx_slice_block(cpu, 0x801A06D4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06D4u);
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x801A06D4: 0x02002021 */
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    a1 = s4;  /* 0x801A06D8: 0x02802821 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A06E4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A06E0u);
    psx_cyc_step(cpu, 0x80041u);  /* mask=a2|s3 */
    a2 = s3;  /* 0x801A06E0: 0x02603021 */
    psx_check_interrupts_at(cpu, 0x801A0600u);
    cpu->pc = 0x801A0600u; return;  /* CPS jal -> cd_svc_4e (0x801A0600) */

     b_801a06e4:
    /* if svc_4e v0 != 1 -> B801A0780 return 0 else B801A06EC; v0 = 0. */
    if (psx_slice_block(cpu, 0x801A06E4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06E4u);
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    int svc4e_bad = (v0 != s5);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A06E8: 0x00001021 */
    if (svc4e_bad) {
        psx_check_interrupts_at(cpu, 0x801A0780u);
        goto b_801a0780;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A06ECu);
    }

    goto b_801a06ec;
     b_801a06ec:
    /* a0 = s0 >> 4; jal cd_svc_5c(a0); resume B801A06F4. */
    if (psx_slice_block(cpu, 0x801A06ECu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06ECu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A06F4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A06F0u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    a0 = (int32_t)s0 >> 4;  /* 0x801A06F0: 0x00102103 */
    psx_check_interrupts_at(cpu, 0x801A09F0u);
    cpu->pc = 0x801A09F0u; return;  /* CPS jal -> cd_svc_5c (0x801A09F0) */

     b_801a06f4:
    /* v0 &= 1; a0 = sp+16; if bit clear -> B801A06EC (retry svc_5c) else B801A0700. */
    if (psx_slice_block(cpu, 0x801A06F4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A06F4u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x801A06F4: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int svc5c_retry = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40011u);  /* mask=a0|s2 */
    a0 = s2;  /* 0x801A06FC: 0x02402021 */
    if (svc5c_retry) {
        psx_check_interrupts_at(cpu, 0x801A06ECu);
        goto b_801a06ec;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A0700u);
    }

    goto b_801a0700;
     b_801a0700:
    /* a1 = 128; jal cd_bzero(sp+16, 128); resume B801A0708. */
    if (psx_slice_block(cpu, 0x801A0700u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0700u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A0708u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = 128;  /* 0x801A0704: 0x24050080 */
    psx_check_interrupts_at(cpu, 0x801A09B0u);
    cpu->pc = 0x801A09B0u; return;  /* CPS jal -> cd_bzero (0x801A09B0) */

     b_801a0708:
    /* jal cd_svc_50; resume B801A0710. */
    if (psx_slice_block(cpu, 0x801A0708u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0708u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A0710u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A070C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A0610u);
    cpu->pc = 0x801A0610u; return;  /* CPS jal -> cd_svc_50 (0x801A0610) */

     b_801a0710:
    /* jal cd_svc_4f(s0, s4, s2 = sp+16); resume B801A0720. */
    if (psx_slice_block(cpu, 0x801A0710u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0710u);
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x801A0710: 0x02002021 */
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    a1 = s4;  /* 0x801A0714: 0x02802821 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A0720u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40041u);  /* mask=a2|s2 */
    a2 = s2;  /* 0x801A071C: 0x02403021 */
    psx_check_interrupts_at(cpu, 0x801A09E0u);
    cpu->pc = 0x801A09E0u; return;  /* CPS jal -> cd_svc_4f (0x801A09E0) */

     b_801a0720:
    /* if svc_4f v0 == 1 -> B801A073C else B801A0728 (print 0x80125F78) -> B801A0734. */
    if (psx_slice_block(cpu, 0x801A0720u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0720u);
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    int svc4f_ok = (v0 == s5);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A0724: 0x00000000 */
    if (svc4f_ok) {
        psx_check_interrupts_at(cpu, 0x801A073Cu);
        goto b_801a073c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A0728u);
    }

    goto b_801a0728;
     b_801a0728:
    /* printf_forward_guest(0x80125F78) -> B801A0734. */
    if (psx_slice_block(cpu, 0x801A0728u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0728u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x801A0728: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A0734u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A0730u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 24440;  /* 0x801A0730: 0x24845F78 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_801a0734:
    /* a0 = sp+16 -> B801A0750 (verify pass). */
    if (psx_slice_block(cpu, 0x801A0734u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0734u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 16;  /* 0x801A0738: 0x27A40010 */
    psx_check_interrupts_at(cpu, 0x801A0750u);
    goto b_801a0750;  /* j */

     b_801a073c:
    /* a0 = s0 >> 4; jal cd_svc_5c(a0); resume B801A0744. */
    if (psx_slice_block(cpu, 0x801A073Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A073Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A0744u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A0740u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    a0 = (int32_t)s0 >> 4;  /* 0x801A0740: 0x00102103 */
    psx_check_interrupts_at(cpu, 0x801A09F0u);
    cpu->pc = 0x801A09F0u; return;  /* CPS jal -> cd_svc_5c (0x801A09F0) */

     b_801a0744:
    /* v0 &= 1; a0 = sp+16; if bit clear -> B801A073C (retry svc_5c) else B801A0750. */
    if (psx_slice_block(cpu, 0x801A0744u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0744u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x801A0744: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int svc5c_retry_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 16;  /* 0x801A074C: 0x27A40010 */
    if (svc5c_retry_b) {
        psx_check_interrupts_at(cpu, 0x801A073Cu);
        goto b_801a073c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A0750u);
    }

    goto b_801a0750;
     b_801a0750:
    /* a1 = 0; v1 = 126 -> B801A0758 (response XOR-fold). */
    if (psx_slice_block(cpu, 0x801A0750u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0750u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x801A0750: 0x00002821 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 126;  /* 0x801A0754: 0x2403007E */
    /* fall through to block_801A0758 */

    goto b_801a0758;
     b_801a0758:
    /* XOR-fold loop: a1 ^= *a0++ while --v1 >= 0 (127 bytes of resp buf) -> B801A076C. */
    if (psx_slice_block(cpu, 0x801A0758u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0758u);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x801A0758: 0x90820000  mask=a0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x801A075C: 0x24840001 */
    psx_icache_fetch(cpu, 0x801A0760u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x801A0760: 0x2463FFFF */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int xor2_more = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 ^= v0;  /* 0x801A0768: 0x00A22826 */
    if (xor2_more) {
        psx_check_interrupts_at(cpu, 0x801A0758u);
        goto b_801a0758;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A076Cu);
    }

    goto b_801a076c;
     b_801a076c:
    /* v1 = cmdimg[127] (s3+127); v0 = a1 & 0xFF; s1++ (retry count); if mismatch -> B801A06C0 (retry whole pump) else B801A077C. */
    if (psx_slice_block(cpu, 0x801A076Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A076Cu);
    v1 = psx_cyc_load_byte(cpu, s3 + 127, 3, 0x80000u);  /* 0x801A076C: 0x9263007F  mask=s3 */
    psx_icache_fetch(cpu, 0x801A0770u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    v0 = a1 & 0x00FF;  /* 0x801A0770: 0x30A200FF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int chk_mismatch = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1++;  /* 0x801A0778: 0x26310001 */
    if (chk_mismatch) {
        psx_check_interrupts_at(cpu, 0x801A06C0u);
        goto b_801a06c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A077Cu);
    }

    goto b_801a077c;
     b_801a077c:
    /* v0 = 1 -> B801A0780 return 1. */
    if (psx_slice_block(cpu, 0x801A077Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A077Cu);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801A077C: 0x24020001 */
    /* fall through to block_801A0780 */

    goto b_801a0780;
     b_801a0780:
    /* Epilogue: restore ra/s5..s0, sp += 176, jr ra -> return v0. */
    if (psx_slice_block(cpu, 0x801A0780u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0780u);
    ra = psx_cyc_load_word(cpu, sp + 168, 31, 0x20000000u);  /* 0x801A0780: 0x8FBF00A8  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 164, 21, 0x20000000u);  /* 0x801A0784: 0x8FB500A4  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 160, 20, 0x20000000u);  /* 0x801A0788: 0x8FB400A0  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 156, 19, 0x20000000u);  /* 0x801A078C: 0x8FB3009C  mask=sp */
    psx_icache_fetch(cpu, 0x801A0790u);
    s2 = psx_cyc_load_word(cpu, sp + 152, 18, 0x20000000u);  /* 0x801A0790: 0x8FB20098  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 148, 17, 0x20000000u);  /* 0x801A0794: 0x8FB10094  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 144, 16, 0x20000000u);  /* 0x801A0798: 0x8FB00090  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801A079C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A07A0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 176;  /* 0x801A07A0: 0x27BD00B0 */
    psx_check_interrupts_at(cpu, jt_801A079C);
    cpu->pc = jt_801A079C; return;  /* CPS: jr $ra */
}

/* ======== op_verts sequence (guest 0x801AA558-0x801AA968) ========
 * Unnamed vertex-op sequence function (between tween_seq_step and
 * data_relocate): reads the s0+52/+56/+58 vertex attribute tables,
 * classifies the packed vertex tag (0x2000/0x100/0x200/0x4000/0x8000
 * cases) and either runs the per-vertex fixup middle or writes the
 * s0+4/+0x44/+0x38/+0x3A attribute halfwords, then falls into the shared
 * epilogue (restore s0/ra, sp+=32, jr $ra). Was three CPS bodies
 * (op_verts_a558 head / a618 middle / a7e8 tail) merged whole from the
 * cpst_ pieces; timing-faithful psx_cyc_step / psx_cyc_load_* /
 * psx_slice_block / psx_check_interrupts_at calls verbatim. */

/* op_verts_core — ATOMIC clean port of the merged vertex-op
 * sequence function 0x801AA558-0x801AA968 (was three CPS bodies
 * op_verts_a558/a618/a7e8 + shared epilogue). Entry switch is on
 * the entry PARAM (memcard_dialog_core precedent), not cpu->pc;
 * every intra-function guest edge is a plain goto behind the same
 * psx_check_interrupts_at resume points, jal edges run through
 * ao_jal, and cpu->pc yields that remain (jr $ra) are faithful tail
 * returns. All 61 clean_cps.map rows retired — generated pieces
 * cover every continuation addr. */
static void op_verts_core(uint32_t entry)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
    switch (entry) {
        case 0x801AA558u: goto store_vert_idx;
        case 0x801AA618u: goto prim_check;
        case 0x801AA7E8u: goto mode_classify;
        default: return;
    }

    /* Entry A / 0x0100-continue: store v0 as vert-slot halfword at
     * s0+0x3A, then enter the record dispatch loop. */
store_vert_idx:
    if (psx_slice_block(cpu, 0x801AA558u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA558u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 58, (uint16_t)v0);  /* 0x801AA558: 0xA602003A */

    /* Vertex-record dispatch loop (guest 0x801AA55C head). Each
     * iteration fetches the record via s0+0x38 index into [s0+0x34]
     * table and s0+0x3A*2 byte offset, classifies the packed cmd halfword,
     * and either continues (0x0100 next-vert store, 0x0200 desc
     * reload, same-prim advance at 644) or exits to the prim fill /
     * early-out epilogue paths below. */
    for (;;) {
    if (psx_slice_block(cpu, 0x801AA55Cu, 14u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA55Cu);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 56, 3, 0x10000u);  /* 0x801AA55C: 0x86030038  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA560u);
    v0 = psx_cyc_load_word(cpu, s0 + 52, 2, 0x10000u);  /* 0x801AA560: 0x8E020034  mask=s0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 2;  /* 0x801AA564: 0x00031880 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801AA568: 0x00621821 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 58, 2, 0x10000u);  /* 0x801AA56C: 0x8602003A  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA570u);
    v1 = psx_cyc_load_word(cpu, v1, 3, 0x8u);  /* 0x801AA570: 0x8C630000  mask=v1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 1;  /* 0x801AA574: 0x00021040 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA578: 0x00431021 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0, 3, 0x4u);  /* 0x801AA57C: 0x84430000  mask=v0 */
    psx_icache_fetch(cpu, 0x801AA580u);
    a0 = psx_cyc_load_byte(cpu, v0, 4, 0x4u);  /* 0x801AA580: 0x90440000  mask=v0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 8192;  /* 0x801AA584: 0x24022000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 &= 0xFF00;  /* 0x801AA588: 0x3063FF00 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cmd_is_2000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA590u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 < 8193;  /* 0x801AA590: 0x28622001 */
    if (cmd_is_2000) {
        psx_check_interrupts_at(cpu, 0x801AA5ECu);
        goto cmd_2000_flag;
    }
    psx_check_interrupts_at(cpu, 0x801AA594u);

    /* cmd <=/> 0x2000 split: <= tests 0x0100/0x0200 below, > tests
     * 0x4000/0x8000 at cmd_gt2000. */
    if (psx_slice_block(cpu, 0x801AA594u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA594u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd_gt_2000 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 256;  /* 0x801AA598: 0x24020100 */
    if (cmd_gt_2000) {
        psx_check_interrupts_at(cpu, 0x801AA5B8u);
        goto cmd_gt2000;
    }
    psx_check_interrupts_at(cpu, 0x801AA59Cu);

    /* cmd==0x0100: v0 = sign-extended count byte -> loop to entry store (next vert idx). */
    if (psx_slice_block(cpu, 0x801AA59Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA59Cu);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cmd_is_0100 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA5A0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 24;  /* 0x801AA5A0: 0x00041600 */
    if (cmd_is_0100) {
        psx_check_interrupts_at(cpu, 0x801AA600u);
        /* 0x801AA600: v0 = sext(count byte) -> store as next vert idx. */
        if (psx_slice_block(cpu, 0x801AA600u, 2u, 0)) return;
        psx_icache_fetch(cpu, 0x801AA600u);
        psx_cyc_step(cpu, 0x0u);  /* mask=0 */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = (int32_t)v0 >> 24;  /* 0x801AA604: 0x00021603 */
        psx_check_interrupts_at(cpu, 0x801AA558u);
        goto store_vert_idx;
    }
    psx_check_interrupts_at(cpu, 0x801AA5A4u);

    /* cmd==0x0200: v0 = sext(count) -> s0+0x38, clear s0+0x3A, reload record (loop 55C). */
    if (psx_slice_block(cpu, 0x801AA5A4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5A4u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 512;  /* 0x801AA5A4: 0x24020200 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cmd_is_0200 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 24;  /* 0x801AA5AC: 0x00041600 */
    if (cmd_is_0200) {
        psx_check_interrupts_at(cpu, 0x801AA608u);
        /* 0x801AA608: v0 = sext(count) -> s0+0x38, s0+0x3A = 0,
         * reload record at loop head. */
        if (psx_slice_block(cpu, 0x801AA608u, 4u, 0)) return;
        psx_icache_fetch(cpu, 0x801AA608u);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = (int32_t)v0 >> 24;  /* 0x801AA608: 0x00021603 */
        psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
        cpu->write_half(s0 + 56, (uint16_t)v0);  /* 0x801AA60C: 0xA6020038 */
        psx_icache_fetch(cpu, 0x801AA610u);
        psx_cyc_step(cpu, 0x0u);  /* mask=0 */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
        cpu->write_half(s0 + 58, (uint16_t)zero);  /* 0x801AA614: 0xA600003A */
        psx_check_interrupts_at(cpu, 0x801AA55Cu);
        continue;
    }
    psx_check_interrupts_at(cpu, 0x801AA5B0u);

    /* No cmd match (<=0x2000): nop slide -> shared prim-check edge. */
    if (psx_slice_block(cpu, 0x801AA5B0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5B0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA5B4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA618u);
    goto prim_check;

    /* cmd > 0x2000 path: test cmd==0x4000 / ==0x8000. */
cmd_gt2000:
    if (psx_slice_block(cpu, 0x801AA5B8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5B8u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 16384;  /* 0x801AA5B8: 0x24024000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cmd_is_4000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA5C0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0x8000;  /* 0x801AA5C0: 0x34028000 */
    if (cmd_is_4000) {
        psx_check_interrupts_at(cpu, 0x801AA5D4u);
        goto cmd_4000_store;
    }
    psx_check_interrupts_at(cpu, 0x801AA5C4u);

    /* cmd==0x8000 -> cmd_8000_store (store -2); else -> 5CC join. */
    if (psx_slice_block(cpu, 0x801AA5C4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5C4u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cmd_is_8000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -2;  /* 0x801AA5C8: 0x2402FFFE */
    if (cmd_is_8000) {
        psx_check_interrupts_at(cpu, 0x801AA5E0u);
        goto cmd_8000_store;
    }
    psx_check_interrupts_at(cpu, 0x801AA5CCu);

    /* Join -> shared prim-check edge (nop slide). */
    if (psx_slice_block(cpu, 0x801AA5CCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5CCu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA5D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA5D0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA618u);
    goto prim_check;
    /* Address: 0x801AA5D4, Size: 12 bytes, Blocks: 1 */

    /* cmd==0x4000: store a1 -> s0+4 and s0+0x44, then early-out epilogue (skip remaining verts). */
cmd_4000_store:
    if (psx_slice_block(cpu, 0x801AA5D4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5D4u);
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    cpu->write_half(s0 + 4, (uint16_t)a1);  /* 0x801AA5D4: 0xA6050004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    cpu->write_half(s0 + 68, (uint16_t)a1);  /* 0x801AA5DC: 0xA6050044 */
    psx_check_interrupts_at(cpu, 0x801AA95Cu);
    goto epi;
    /* Address: 0x801AA5E0, Size: 12 bytes, Blocks: 1 */

    /* cmd==0x8000: store v0 -> s0+4 and a1 -> s0+0x44, then early-out epilogue. */
cmd_8000_store:
    if (psx_slice_block(cpu, 0x801AA5E0u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5E0u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 4, (uint16_t)v0);  /* 0x801AA5E0: 0xA6020004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    cpu->write_half(s0 + 68, (uint16_t)a1);  /* 0x801AA5E8: 0xA6050044 */
    psx_check_interrupts_at(cpu, 0x801AA95Cu);
    goto epi;
    /* Address: 0x801AA5EC, Size: 20 bytes, Blocks: 1 */

    /* cmd==0x2000: set bit 0x0100 in s0+0x44, then early-out epilogue. */
cmd_2000_flag:
    if (psx_slice_block(cpu, 0x801AA5ECu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA5ECu);
    v0 = psx_cyc_load_half(cpu, s0 + 68, 2, 0x10000u);  /* 0x801AA5EC: 0x96020044  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA5F0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA5F0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 |= 0x0100;  /* 0x801AA5F4: 0x34420100 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 68, (uint16_t)v0);  /* 0x801AA5FC: 0xA6020044 */
    psx_check_interrupts_at(cpu, 0x801AA95Cu);
    goto epi;
    /* Address: 0x801AA95C, Size: 16 bytes, Blocks: 1 */

    /* Entry B / prim-selector join (inside the record loop): load
     * signed prim selector s0+0x44; ==0 -> prim_count_setup, else
     * compare vs a3. */
prim_check:
    if (psx_slice_block(cpu, 0x801AA618u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA618u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 68, 2, 0x10000u);  /* 0x801AA618: 0x86020044  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA61C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AA620u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int prim_no_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA624: 0x00000000 */
    if (prim_no_is_0) {
        psx_check_interrupts_at(cpu, 0x801AA658u);
        goto prim_count_setup;
    }
    psx_check_interrupts_at(cpu, 0x801AA628u);

    /* prim_no != a3 -> process prim entry table at prim_fill; else -> next-desc check. */
    if (psx_slice_block(cpu, 0x801AA628u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA628u);
    psx_cyc_step(cpu, 0x84u);  /* mask=v0|a3 */
    int prim_no_ne_a3 = (v0 != a3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 << 24;  /* 0x801AA62C: 0x00041E00 */
    if (prim_no_ne_a3) {
        psx_check_interrupts_at(cpu, 0x801AA678u);
        goto prim_fill;
    }
    psx_check_interrupts_at(cpu, 0x801AA630u);

    /* sext(count) != h46 -> sign/select; else reload next vert desc (s0+0x38=h48, clear 3A/44) loop 55C. */
    if (psx_slice_block(cpu, 0x801AA630u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA630u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 24;  /* 0x801AA630: 0x00041600 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 70, 3, 0x10000u);  /* 0x801AA634: 0x86030046  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 >> 24;  /* 0x801AA638: 0x00021603 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int a0s_ne_h46 = (v0 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA640u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 24;  /* 0x801AA640: 0x00041600 */
    if (a0s_ne_h46) {
        psx_check_interrupts_at(cpu, 0x801AA65Cu);
        goto sign_select;
    }
    psx_check_interrupts_at(cpu, 0x801AA644u);

    /* Advance: s0+0x38 = h48 (next vert desc), clear s0+0x3A/s0+0x44,
     * loop record dispatch at 55C. */
    if (psx_slice_block(cpu, 0x801AA644u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA644u);
    v0 = psx_cyc_load_half(cpu, s0 + 72, 2, 0x10000u);  /* 0x801AA644: 0x96020048  mask=s0 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 58, (uint16_t)zero);  /* 0x801AA648: 0xA600003A */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 68, (uint16_t)zero);  /* 0x801AA64C: 0xA6000044 */
    psx_icache_fetch(cpu, 0x801AA650u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 56, (uint16_t)v0);  /* 0x801AA654: 0xA6020038 */
    psx_check_interrupts_at(cpu, 0x801AA55Cu);
    continue;  /* back-edge -> record dispatch loop head */
    }  /* end vertex-record dispatch loop */

    /* prim_no==0 path: v0 = a0<<24 -> sign/select. */
prim_count_setup:
    if (psx_slice_block(cpu, 0x801AA658u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA658u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 24;  /* 0x801AA658: 0x00041600 */
    /* Sign of count byte picks h3E = a1 (neg) or a3 (pos) -> count_v1. */
sign_select:
    if (psx_slice_block(cpu, 0x801AA65Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA65Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int a0_byte_pos = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA660u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA660: 0x00000000 */
    if (a0_byte_pos) {
        psx_check_interrupts_at(cpu, 0x801AA670u);
        goto h3e_from_a3;
    }
    psx_check_interrupts_at(cpu, 0x801AA664u);

    /* count byte negative: negate a0, h3E = a1 -> count_v1. */
    if (psx_slice_block(cpu, 0x801AA664u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA664u);
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    cpu->write_half(s0 + 62, (uint16_t)a1);  /* 0x801AA664: 0xA605003E */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero - a0;  /* 0x801AA66C: 0x00042023 */
    psx_check_interrupts_at(cpu, 0x801AA674u);
    goto count_v1;

    /* count byte non-negative: h3E = a3 -> count_v1. */
h3e_from_a3:
    if (psx_slice_block(cpu, 0x801AA670u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA670u);
    psx_cyc_step(cpu, 0x10080u);  /* mask=a3|s0 */
    cpu->write_half(s0 + 62, (uint16_t)a3);  /* 0x801AA670: 0xA607003E */

    /* v1 = a0<<24 (count byte) -> prim-entry fill. */
count_v1:
    if (psx_slice_block(cpu, 0x801AA674u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA674u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 << 24;  /* 0x801AA674: 0x00041E00 */

    /* Fill prim entry: idx = sext(count)-1 -> s0+0x0E; per-vert table [s0+0x18] stride 20 -> copy 5 words into s0+0x10..0x28; h02 != a3 -> variant C (mode_classify) else div_select. */
prim_fill:
    if (psx_slice_block(cpu, 0x801AA678u, 50u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA678u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 >> 24;  /* 0x801AA678: 0x00031603 */
    psx_cyc_step(cpu, 0xDu);  /* mask=v0|v1 */
    v1 = v0;  /* 0x801AA67C: 0x00401821 */
    psx_icache_fetch(cpu, 0x801AA680u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x801AA680: 0x2463FFFF */
    psx_cyc_step(cpu, 0x10008u);  /* mask=v1|s0 */
    cpu->write_half(s0 + 14, (uint16_t)v1);  /* 0x801AA684: 0xA603000E */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 16;  /* 0x801AA688: 0x00031C00 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = (int32_t)v1 >> 16;  /* 0x801AA68C: 0x00031C03 */
    psx_icache_fetch(cpu, 0x801AA690u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 60, (uint16_t)v0);  /* 0x801AA690: 0xA602003C */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA694: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA698: 0x00431021 */
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA69C: 0x8E030018  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA6A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA6A0: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6A4: 0x00431021 */
    v0 = psx_cyc_load_half(cpu, v0 + 4, 2, 0x4u);  /* 0x801AA6A8: 0x94420004  mask=v0 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 14, 3, 0x10000u);  /* 0x801AA6AC: 0x8603000E  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA6B0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0--;  /* 0x801AA6B0: 0x2442FFFF */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 10, (uint16_t)v0);  /* 0x801AA6B4: 0xA602000A */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA6B8: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6BC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AA6C0u);
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA6C0: 0x8E030018  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA6C4: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6C8: 0x00431021 */
    v0 = psx_cyc_load_word(cpu, v0 + 16, 2, 0x4u);  /* 0x801AA6CC: 0x8C420010  mask=v0 */
    psx_icache_fetch(cpu, 0x801AA6D0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 14, 3, 0x10000u);  /* 0x801AA6D0: 0x8603000E  mask=s0 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 20, v0);  /* 0x801AA6D4: 0xAE020014 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA6D8: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6DC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AA6E0u);
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA6E0: 0x8E030018  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA6E4: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6E8: 0x00431021 */
    v0 = psx_cyc_load_half(cpu, v0, 2, 0x4u);  /* 0x801AA6EC: 0x94420000  mask=v0 */
    psx_icache_fetch(cpu, 0x801AA6F0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 14, 3, 0x10000u);  /* 0x801AA6F0: 0x8603000E  mask=s0 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 16, (uint16_t)v0);  /* 0x801AA6F4: 0xA6020010 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA6F8: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA6FC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AA700u);
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA700: 0x8E030018  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA704: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA708: 0x00431021 */
    v0 = psx_cyc_load_word(cpu, v0 + 8, 2, 0x4u);  /* 0x801AA70C: 0x8C420008  mask=v0 */
    psx_icache_fetch(cpu, 0x801AA710u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 14, 3, 0x10000u);  /* 0x801AA710: 0x8603000E  mask=s0 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 36, v0);  /* 0x801AA714: 0xAE020024 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA718: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA71C: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AA720u);
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA720: 0x8E030018  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA724: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA728: 0x00431021 */
    v0 = psx_cyc_load_word(cpu, v0 + 12, 2, 0x4u);  /* 0x801AA72C: 0x8C42000C  mask=v0 */
    psx_icache_fetch(cpu, 0x801AA730u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 3, 0x10000u);  /* 0x801AA730: 0x86030002  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA734: 0x00000000 */
    psx_cyc_step(cpu, 0x88u);  /* mask=v1|a3 */
    int h02_ne_a3 = (v1 != a3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 40, v0);  /* 0x801AA73C: 0xAE020028 */
    if (h02_ne_a3) {
        psx_check_interrupts_at(cpu, 0x801AA7E8u);
        goto mode_classify;
    }
    psx_check_interrupts_at(cpu, 0x801AA740u);

    /* h3E > 0 -> div path div_pos; else mirror div_neg. */
    if (psx_slice_block(cpu, 0x801AA740u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA740u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 62, 2, 0x10000u);  /* 0x801AA740: 0x8602003E  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA744: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int h3e_le_0 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA74C: 0x00000000 */
    if (h3e_le_0) {
        psx_check_interrupts_at(cpu, 0x801AA790u);
        goto div_neg;
    }
    psx_check_interrupts_at(cpu, 0x801AA750u);

    /* div a2 / (h0A+1) with MIPS div-by-zero/overflow checks -> div_read_pos. */
    if (psx_slice_block(cpu, 0x801AA750u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA750u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 10, 2, 0x10000u);  /* 0x801AA750: 0x8602000A  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA754: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801AA758: 0x24420001 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)a2 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)a2 % (int32_t)v0); } else { cpu->lo = ((int32_t)a2 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)a2; }
    psx_muldiv_set(cpu, 37u);  /* 0x801AA75C: 0x00C2001A */
    psx_icache_fetch(cpu, 0x801AA760u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int divisor_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA764: 0x00000000 */
    if (divisor_ne_0) {
        psx_check_interrupts_at(cpu, 0x801AA76Cu);
        goto div_pos_chk;
    }
    psx_check_interrupts_at(cpu, 0x801AA768u);

    /* break 7168 (div-by-zero trap path, no-op). */
    if (psx_slice_block(cpu, 0x801AA768u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA768u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* break(7168) — trap, no-op in recompiler */  /* 0x801AA768: 0x0007000D */

    /* div overflow check: divisor != -1 -> div_read_pos else trap check on dividend. */
div_pos_chk:
    if (psx_slice_block(cpu, 0x801AA76Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA76Cu);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    at = -1;  /* 0x801AA76C: 0x2401FFFF */
    psx_icache_fetch(cpu, 0x801AA770u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    int divisor_ne_neg1 = (v0 != at);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80000000u;  /* 0x80000000 */  /* 0x801AA774: 0x3C018000 */
    if (divisor_ne_neg1) {
        psx_check_interrupts_at(cpu, 0x801AA784u);
        goto div_read_pos;
    }
    psx_check_interrupts_at(cpu, 0x801AA778u);

    /* dividend != INT_MIN -> div_read_pos ok; else break 6144 (overflow trap). */
    if (psx_slice_block(cpu, 0x801AA778u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA778u);
    psx_cyc_step(cpu, 0x42u);  /* mask=at|a2 */
    int dividend_ne_intmin = (a2 != at);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA77C: 0x00000000 */
    if (dividend_ne_intmin) {
        psx_check_interrupts_at(cpu, 0x801AA784u);
        goto div_read_pos;
    }
    psx_check_interrupts_at(cpu, 0x801AA780u);

    /* break 6144 (div-overflow trap path, no-op). */
    if (psx_slice_block(cpu, 0x801AA780u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA780u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* break(6144) — trap, no-op in recompiler */  /* 0x801AA780: 0x0006000D */

    /* v0 = LO quotient; h40 = 0 -> accumulate. */
div_read_pos:
    if (psx_slice_block(cpu, 0x801AA784u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA784u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x801AA784: 0x00001012 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 64, (uint16_t)zero);  /* 0x801AA78C: 0xA6000040 */
    psx_check_interrupts_at(cpu, 0x801AA7D0u);
    goto accumulate;

    /* h3E <= 0 mirror of 750: same div with checks -> div_chk_neg/div_read_neg. */
div_neg:
    if (psx_slice_block(cpu, 0x801AA790u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA790u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 10, 2, 0x10000u);  /* 0x801AA790: 0x8602000A  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA794: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801AA798: 0x24420001 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)a2 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)a2 % (int32_t)v0); } else { cpu->lo = ((int32_t)a2 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)a2; }
    psx_muldiv_set(cpu, 37u);  /* 0x801AA79C: 0x00C2001A */
    psx_icache_fetch(cpu, 0x801AA7A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int divisor_ne_0_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA7A4: 0x00000000 */
    if (divisor_ne_0_b) {
        psx_check_interrupts_at(cpu, 0x801AA7ACu);
        goto div_neg_chk;
    }
    psx_check_interrupts_at(cpu, 0x801AA7A8u);

    /* break 7168 (div-by-zero trap path, no-op). */
    if (psx_slice_block(cpu, 0x801AA7A8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7A8u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* break(7168) — trap, no-op in recompiler */  /* 0x801AA7A8: 0x0007000D */

    /* divisor != -1 check (mirror of div_pos_chk). */
div_neg_chk:
    if (psx_slice_block(cpu, 0x801AA7ACu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7ACu);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    at = -1;  /* 0x801AA7AC: 0x2401FFFF */
    psx_icache_fetch(cpu, 0x801AA7B0u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    int divisor_ne_neg1_b = (v0 != at);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80000000u;  /* 0x80000000 */  /* 0x801AA7B4: 0x3C018000 */
    if (divisor_ne_neg1_b) {
        psx_check_interrupts_at(cpu, 0x801AA7C4u);
        goto div_read_neg;
    }
    psx_check_interrupts_at(cpu, 0x801AA7B8u);

    /* dividend != INT_MIN check (mirror of div_pos_chk tail). */
    if (psx_slice_block(cpu, 0x801AA7B8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7B8u);
    psx_cyc_step(cpu, 0x42u);  /* mask=at|a2 */
    int dividend_ne_intmin_b = (a2 != at);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA7BC: 0x00000000 */
    if (dividend_ne_intmin_b) {
        psx_check_interrupts_at(cpu, 0x801AA7C4u);
        goto div_read_neg;
    }
    psx_check_interrupts_at(cpu, 0x801AA7C0u);

    /* break 6144 (div-overflow trap path, no-op). */
    if (psx_slice_block(cpu, 0x801AA7C0u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7C0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* break(6144) — trap, no-op in recompiler */  /* 0x801AA7C0: 0x0006000D */

    /* v0 = -LO; h40 = a2 -> accumulate. */
div_read_neg:
    if (psx_slice_block(cpu, 0x801AA7C4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7C4u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x801AA7C4: 0x00001012 */
    psx_cyc_step(cpu, 0x10040u);  /* mask=a2|s0 */
    cpu->write_half(s0 + 64, (uint16_t)a2);  /* 0x801AA7C8: 0xA6060040 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero - v0;  /* 0x801AA7CC: 0x00021023 */

    /* h42 = v0; h40 += h42 -> mode classify. */
accumulate:
    if (psx_slice_block(cpu, 0x801AA7D0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7D0u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 66, (uint16_t)v0);  /* 0x801AA7D0: 0xA6020042 */
    v0 = psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA7D4: 0x96020040  mask=s0 */
    v1 = psx_cyc_load_half(cpu, s0 + 66, 3, 0x10000u);  /* 0x801AA7D8: 0x96030042  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA7DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AA7E0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA7E0: 0x00431021 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 64, (uint16_t)v0);  /* 0x801AA7E4: 0xA6020040 */
    goto mode_classify;

    /* Entry C / mode join: mode half h02 != 2 -> mode_other; else emit select. */
mode_classify:
    if (psx_slice_block(cpu, 0x801AA7E8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7E8u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 2, 0x10000u);  /* 0x801AA7E8: 0x86020002  mask=s0 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 2;  /* 0x801AA7EC: 0x24030002 */
    psx_icache_fetch(cpu, 0x801AA7F0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int mode_ne_2 = (v0 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA7F4: 0x00000000 */
    if (mode_ne_2) {
        psx_check_interrupts_at(cpu, 0x801AA848u);
        goto mode_other;
    }
    psx_check_interrupts_at(cpu, 0x801AA7F8u);

    /* h3E > 0 -> emit via jal 801AD11C; else emit via jal 801AD180. */
    if (psx_slice_block(cpu, 0x801AA7F8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA7F8u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 62, 2, 0x10000u);  /* 0x801AA7F8: 0x8602003E  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA7FC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AA800u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int h3e_le_0_b = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA804: 0x00000000 */
    if (h3e_le_0_b) {
        psx_check_interrupts_at(cpu, 0x801AA828u);
        goto emit_alt;
    }
    psx_check_interrupts_at(cpu, 0x801AA808u);

    /* Emit args from s0+0x1C/0x24/0x14/0x10 -> ao_jal 0x801AD11C. */
    if (psx_slice_block(cpu, 0x801AA808u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA808u);
    a0 = psx_cyc_load_word(cpu, s0 + 28, 4, 0x10000u);  /* 0x801AA808: 0x8E04001C  mask=s0 */
    a1 = psx_cyc_load_word(cpu, s0 + 36, 5, 0x10000u);  /* 0x801AA80C: 0x8E050024  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA810u);
    a2 = psx_cyc_load_word(cpu, s0 + 20, 6, 0x10000u);  /* 0x801AA810: 0x8E060014  mask=s0 */
    a3 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 16, 7, 0x10000u);  /* 0x801AA814: 0x86070010  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AA820u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA81C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD11Cu);
    ao_jal(0x801AD11Cu, 0x801AA820u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801AA820u);

    /* Post-jal nop slide -> decrement vert counter. */
    if (psx_slice_block(cpu, 0x801AA820u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA820u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA824: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA94Cu);
    goto vert_dec;

    /* Emit args (same fields) -> ao_jal 0x801AD180. */
emit_alt:
    if (psx_slice_block(cpu, 0x801AA828u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA828u);
    a0 = psx_cyc_load_word(cpu, s0 + 28, 4, 0x10000u);  /* 0x801AA828: 0x8E04001C  mask=s0 */
    a1 = psx_cyc_load_word(cpu, s0 + 36, 5, 0x10000u);  /* 0x801AA82C: 0x8E050024  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA830u);
    a2 = psx_cyc_load_word(cpu, s0 + 20, 6, 0x10000u);  /* 0x801AA830: 0x8E060014  mask=s0 */
    a3 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 16, 7, 0x10000u);  /* 0x801AA834: 0x86070010  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AA840u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA83C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD180u);
    ao_jal(0x801AD180u, 0x801AA840u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801AA840u);

    /* Post-jal nop slide -> vert_dec. */
    if (psx_slice_block(cpu, 0x801AA840u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA840u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA844: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA94Cu);
    goto vert_dec;

    /* h40 >= 0 -> h40_range check; else clamp low. */
mode_other:
    if (psx_slice_block(cpu, 0x801AA848u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA848u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA848: 0x86020040  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA84C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AA850u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int h40_ge_0 = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 4097;  /* 0x801AA854: 0x28421001 */
    if (h40_ge_0) {
        psx_check_interrupts_at(cpu, 0x801AA868u);
        goto h40_range;
    }
    psx_check_interrupts_at(cpu, 0x801AA858u);

    /* h40 < 0: h40 = 0, reload, re-test < 4097 -> h40_range. */
    if (psx_slice_block(cpu, 0x801AA858u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA858u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 64, (uint16_t)zero);  /* 0x801AA858: 0xA6000040 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA85C: 0x86020040  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA860u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA860: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 4097;  /* 0x801AA864: 0x28421001 */

    /* h40 < 4097 -> h00_classify; else clamp h40 = 4096. */
h40_range:
    if (psx_slice_block(cpu, 0x801AA868u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA868u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h40_lt_4097 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4096;  /* 0x801AA86C: 0x24021000 */
    if (h40_lt_4097) {
        psx_check_interrupts_at(cpu, 0x801AA874u);
        goto h00_classify;
    }
    psx_check_interrupts_at(cpu, 0x801AA870u);

    /* h40 = 4096 (upper clamp) -> h00_classify. */
    if (psx_slice_block(cpu, 0x801AA870u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA870u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 64, (uint16_t)v0);  /* 0x801AA870: 0xA6020040 */

    /* h00 == 0 -> emit_direct; else h00 == 2 -> emit_indexed; else -> accumulate_tail. */
h00_classify:
    if (psx_slice_block(cpu, 0x801AA874u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA874u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x801AA874: 0x86020000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA878: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h00_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA880u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA880: 0x00000000 */
    if (h00_is_0) {
        psx_check_interrupts_at(cpu, 0x801AA894u);
        goto emit_direct;
    }
    psx_check_interrupts_at(cpu, 0x801AA884u);

    /* h00 == 2 -> emit_indexed; else -> accumulate_tail. */
    if (psx_slice_block(cpu, 0x801AA884u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA884u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int h00_eq_2 = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA888: 0x00000000 */
    if (h00_eq_2) {
        psx_check_interrupts_at(cpu, 0x801AA8CCu);
        goto emit_indexed;
    }
    psx_check_interrupts_at(cpu, 0x801AA88Cu);

    /* h00 other: nop slide -> accumulate_tail. */
    if (psx_slice_block(cpu, 0x801AA88Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA88Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA890u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA890: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA938u);
    goto accumulate_tail;

    /* Push h10/h40 on stack, args s0+0x24/0x28/0x1C/0x14 -> ao_jal 0x801ACFE4. */
emit_direct:
    if (psx_slice_block(cpu, 0x801AA894u, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA894u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 16, 2, 0x10000u);  /* 0x801AA894: 0x86020010  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA898: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 16, v0);  /* 0x801AA89C: 0xAFA20010 */
    psx_icache_fetch(cpu, 0x801AA8A0u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA8A0: 0x86020040  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA8A4: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 20, v0);  /* 0x801AA8A8: 0xAFA20014 */
    a0 = psx_cyc_load_word(cpu, s0 + 36, 4, 0x10000u);  /* 0x801AA8AC: 0x8E040024  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA8B0u);
    a1 = psx_cyc_load_word(cpu, s0 + 40, 5, 0x10000u);  /* 0x801AA8B0: 0x8E050028  mask=s0 */
    a2 = psx_cyc_load_word(cpu, s0 + 28, 6, 0x10000u);  /* 0x801AA8B4: 0x8E06001C  mask=s0 */
    a3 = psx_cyc_load_word(cpu, s0 + 20, 7, 0x10000u);  /* 0x801AA8B8: 0x8E070014  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AA8C4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AA8C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA8C0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801ACFE4u);
    ao_jal(0x801ACFE4u, 0x801AA8C4u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801AA8C4u);

    /* Post-jal nop slide -> accumulate_tail. */
    if (psx_slice_block(cpu, 0x801AA8C4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA8C4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA8C8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AA938u);
    goto accumulate_tail;

    /* h00==2: table lookup (stride 20 via s0+0x18, idx s0+0x0E) -> a0=[e+8], a1=[e+0xC]; gp+36 flag picks a2 = s0+0x20 or indexed [s0+0x20 + h08*4]. */
emit_indexed:
    if (psx_slice_block(cpu, 0x801AA8CCu, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA8CCu);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 14, 3, 0x10000u);  /* 0x801AA8CC: 0x8603000E  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA8D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA8D0: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801AA8D4: 0x00031080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA8D8: 0x00431021 */
    v1 = psx_cyc_load_word(cpu, s0 + 24, 3, 0x10000u);  /* 0x801AA8DC: 0x8E030018  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA8E0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA8E0: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA8E4: 0x00431021 */
    a0 = psx_cyc_load_word(cpu, v0 + 8, 4, 0x4u);  /* 0x801AA8E8: 0x8C440008  mask=v0 */
    v1 = psx_cyc_load_word(cpu, gp + 36, 3, 0x10000000u);  /* 0x801AA8EC: 0x8F830024  mask=gp */
    psx_icache_fetch(cpu, 0x801AA8F0u);
    a1 = psx_cyc_load_word(cpu, v0 + 12, 5, 0x4u);  /* 0x801AA8F0: 0x8C45000C  mask=v0 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int gp36_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA8F8: 0x00000000 */
    if (gp36_is_0) {
        psx_check_interrupts_at(cpu, 0x801AA910u);
        goto a2_direct;
    }
    psx_check_interrupts_at(cpu, 0x801AA8FCu);

    /* gp+36 != 0: a2 = s0+0x20 + (h08<<2) -> emit_call. */
    if (psx_slice_block(cpu, 0x801AA8FCu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA8FCu);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 8, 2, 0x10000u);  /* 0x801AA8FC: 0x86020008  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA900u);
    v1 = psx_cyc_load_word(cpu, s0 + 32, 3, 0x10000u);  /* 0x801AA900: 0x8E030020  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801AA904: 0x00021080 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4Cu);  /* mask=v0|v1|a2 */
    a2 = v1 + v0;  /* 0x801AA90C: 0x00623021 */
    psx_check_interrupts_at(cpu, 0x801AA914u);
    goto emit_call;

    /* gp+36 == 0: a2 = s0+0x20 -> emit_call. */
a2_direct:
    if (psx_slice_block(cpu, 0x801AA910u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA910u);
    a2 = psx_cyc_load_word(cpu, s0 + 32, 6, 0x10000u);  /* 0x801AA910: 0x8E060020  mask=s0 */

    /* Push h10/h40, a3 = s0+0x14 -> ao_jal 0x801AD070. */
emit_call:
    if (psx_slice_block(cpu, 0x801AA914u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA914u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 16, 2, 0x10000u);  /* 0x801AA914: 0x86020010  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA918: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 16, v0);  /* 0x801AA91C: 0xAFA20010 */
    psx_icache_fetch(cpu, 0x801AA920u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA920: 0x86020040  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA924: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 20, v0);  /* 0x801AA928: 0xAFA20014 */
    a3 = psx_cyc_load_word(cpu, s0 + 20, 7, 0x10000u);  /* 0x801AA92C: 0x8E070014  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA930u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AA938u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA934: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD070u);
    ao_jal(0x801AD070u, 0x801AA938u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801AA938u);
    goto accumulate_tail;

    /* h40 += h42 -> vert counter decrement. */
accumulate_tail:
    if (psx_slice_block(cpu, 0x801AA938u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA938u);
    v0 = psx_cyc_load_half(cpu, s0 + 64, 2, 0x10000u);  /* 0x801AA938: 0x96020040  mask=s0 */
    v1 = psx_cyc_load_half(cpu, s0 + 66, 3, 0x10000u);  /* 0x801AA93C: 0x96030042  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA940u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA940: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AA944: 0x00431021 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 64, (uint16_t)v0);  /* 0x801AA948: 0xA6020040 */

    /* h0A-- (verts remaining) -> epilogue. */
vert_dec:
    if (psx_slice_block(cpu, 0x801AA94Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA94Cu);
    v0 = psx_cyc_load_half(cpu, s0 + 10, 2, 0x10000u);  /* 0x801AA94C: 0x9602000A  mask=s0 */
    psx_icache_fetch(cpu, 0x801AA950u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AA950: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0--;  /* 0x801AA954: 0x2442FFFF */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 10, (uint16_t)v0);  /* 0x801AA958: 0xA602000A */
    goto epi;

    /* Shared epilogue: restore ra/s0, sp += 32, jr $ra (faithful tail return). */
epi:
    if (psx_slice_block(cpu, 0x801AA95Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801AA95Cu);
    ra = psx_cyc_load_word(cpu, sp + 28, 31, 0x20000000u);  /* 0x801AA95C: 0x8FBF001C  mask=sp */
    psx_icache_fetch(cpu, 0x801AA960u);
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x801AA960: 0x8FB00018  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AA964 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 32;  /* 0x801AA968: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_801AA964);
    cpu->pc = jt_801AA964; return;  /* CPS: jr $ra */

}

void op_verts_a558(void) { op_verts_core(0x801AA558u); }
void op_verts_a618(void) { op_verts_core(0x801AA618u); }
void op_verts_a7e8(void) { op_verts_core(0x801AA7E8u); }

/* ======== prim_emit_xform_a (guest 0x801A8EE0) ========
 * GTE transformed-vertex emitter, variant A (21 CPS blocks / 768
 * bytes): iterates the t2+48/50/52 vertex counts, runs the GTE pipe
 * (psx_gte_stall / gte_execute / gte_read_data / gte_write_data /
 * psx_cyc_lwc2_read) and stores RTPS results into the vertex buffers.
 * Sibling of prim_emit_xform_b (0x801A91E0) — near-identical body with
 * extra precision-store hooks. Timing-faithful port of cpst_801a8ee0. */

void prim_emit_xform_a(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x801A8EE0, Size: 768 bytes, Blocks: 21 */

    /* Prologue: t2 = arg prim ctx; bail to epilogue if vert count h34 (t2+52) == 0. */
    if (psx_slice_block(cpu, 0x801A8EE0u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8EE0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801A8EE0: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x411u);  /* mask=a0|t2 */
    t2 = a0;  /* 0x801A8EE4: 0x00805021 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 16, s2);  /* 0x801A8EE8: 0xAFB20010 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 12, s1);  /* 0x801A8EEC: 0xAFB1000C */
    psx_icache_fetch(cpu, 0x801A8EF0u);
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 8, s0);  /* 0x801A8EF0: 0xAFB00008 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 52, 2, 0x400u);  /* 0x801A8EF4: 0x85420034  mask=t2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8EF8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h34_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A8F00u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F00: 0x00000000 */
    if (h34_is_0) {
        psx_check_interrupts_at(cpu, 0x801A91CCu);
        goto epi_91cc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A8F04u);
    }

    /* Load ctx fields: t9=[t2+24], gp+36 flag, s0=[t2+36], v1=h32; index table t2+gp36*4 -> t1 = vert-array base; h32!=0 -> save to sp+4. */
    if (psx_slice_block(cpu, 0x801A8F04u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F04u);
    t9 = psx_cyc_load_word(cpu, t2 + 24, 25, 0x400u);  /* 0x801A8F04: 0x8D590018  mask=t2 */
    v0 = psx_cyc_load_word(cpu, gp + 36, 2, 0x10000000u);  /* 0x801A8F08: 0x8F820024  mask=gp */
    s0 = psx_cyc_load_word(cpu, t2 + 36, 16, 0x400u);  /* 0x801A8F0C: 0x8D500024  mask=t2 */
    psx_icache_fetch(cpu, 0x801A8F10u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 50, 3, 0x400u);  /* 0x801A8F10: 0x85430032  mask=t2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801A8F14: 0x00021080 */
    psx_cyc_step(cpu, 0x404u);  /* mask=v0|t2 */
    v0 = t2 + v0;  /* 0x801A8F18: 0x01421021 */
    t1 = psx_cyc_load_word(cpu, v0, 9, 0x4u);  /* 0x801A8F1C: 0x8C490000  mask=v0 */
    psx_icache_fetch(cpu, 0x801A8F20u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int h32_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F24: 0x00000000 */
    if (h32_is_0) {
        psx_check_interrupts_at(cpu, 0x801A8F2Cu);
    } else {
        psx_check_interrupts_at(cpu, 0x801A8F28u);
        /* h32 != 0: spill v1 (prim count) to sp+4. */
        if (psx_slice_block(cpu, 0x801A8F28u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x801A8F28u);
        psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
        cpu->write_word(sp + 4, v1);  /* 0x801A8F28: 0xAFA30004 */
        /* fall through — no IRQ check on this edge */
    }

    /* Require [t2+28] != 0 else early-out epilogue. */
    if (psx_slice_block(cpu, 0x801A8F2Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F2Cu);
    v0 = psx_cyc_load_word(cpu, t2 + 28, 2, 0x400u);  /* 0x801A8F2C: 0x8D42001C  mask=t2 */
    psx_icache_fetch(cpu, 0x801A8F30u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F30: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int t2_1c_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F38: 0x00000000 */
    if (t2_1c_is_0) {
        psx_check_interrupts_at(cpu, 0x801A91CCu);
        goto epi_91cc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A8F3Cu);
    }

    /* Load t0=[t2+20], v0=h30 (vert count), a3=[t2+32]; h30<=0 -> early-out; s1=0 loop counter. */
    if (psx_slice_block(cpu, 0x801A8F3Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F3Cu);
    t0 = psx_cyc_load_word(cpu, t2 + 20, 8, 0x400u);  /* 0x801A8F3C: 0x8D480014  mask=t2 */
    psx_icache_fetch(cpu, 0x801A8F40u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 48, 2, 0x400u);  /* 0x801A8F40: 0x85420030  mask=t2 */
    a3 = psx_cyc_load_word(cpu, t2 + 32, 7, 0x400u);  /* 0x801A8F44: 0x8D470020  mask=t2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int h30_le_0 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x801A8F4C: 0x00008821 */
    if (h30_le_0) {
        psx_check_interrupts_at(cpu, 0x801A91CCu);
        goto epi_91cc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A8F50u);
    }

    /* Loop preamble: s2 = 0x80126100 jump table base; per-iter ptrs t3=t9+4, t8=t1+7, t7=t1+32, t6=t1+20, t5=t1+8. */
    if (psx_slice_block(cpu, 0x801A8F50u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F50u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x801A8F50: 0x3C028012 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    s2 = v0 + 24832;  /* 0x801A8F54: 0x24526100 */
    psx_cyc_step(cpu, 0x2000800u);  /* mask=t3|t9 */
    t3 = t9 + 4;  /* 0x801A8F58: 0x272B0004 */
    psx_cyc_step(cpu, 0x1000200u);  /* mask=t1|t8 */
    t8 = t1 + 7;  /* 0x801A8F5C: 0x25380007 */
    psx_icache_fetch(cpu, 0x801A8F60u);
    psx_cyc_step(cpu, 0x8200u);  /* mask=t1|t7 */
    t7 = t1 + 32;  /* 0x801A8F60: 0x252F0020 */
    psx_cyc_step(cpu, 0x4200u);  /* mask=t1|t6 */
    t6 = t1 + 20;  /* 0x801A8F64: 0x252E0014 */
    psx_cyc_step(cpu, 0x2200u);  /* mask=t1|t5 */
    t5 = t1 + 8;  /* 0x801A8F68: 0x252D0008 */

    /* Per-primitive loop: guest back-edge 919C -> 8F6C while s1 < h30. */
    for (;;) {
    /* Loop head: h32 (t2+50) != 0 -> 4-vertex GTE path 900C; else 3-vertex path 7C. */
    if (psx_slice_block(cpu, 0x801A8F6Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F6Cu);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 50, 2, 0x400u);  /* 0x801A8F6C: 0x85420032  mask=t2 */
    psx_icache_fetch(cpu, 0x801A8F70u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F70: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h32_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8F78: 0x00000000 */
    if (h32_ne_0) {
        psx_check_interrupts_at(cpu, 0x801A900Cu);
        goto vert4;  /* taken — skips the 3-vert body */
    } else {
        psx_check_interrupts_at(cpu, 0x801A8F7Cu);
    }

    /* 3-vert path: load 3 vert indices (t9+0, t3-2, t3), build SXY0/1/2 + IR0 via GTE (RTPS 0x30, NCLIP? 0x06), store RGB triplet to t5/t6/t7 + flag to sp; mfc2 -> sp+4; -> 9074. */
    if (psx_slice_block(cpu, 0x801A8F7Cu, 36u, 0)) return;
    psx_icache_fetch(cpu, 0x801A8F7Cu);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t9, 5, 0x2000000u);  /* 0x801A8F7C: 0x87250000  mask=t9 */
    psx_icache_fetch(cpu, 0x801A8F80u);
    a0 = psx_cyc_load_word(cpu, t2 + 16, 4, 0x400u);  /* 0x801A8F80: 0x8D440010  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -2, 3, 0x800u);  /* 0x801A8F84: 0x8563FFFE  mask=t3 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3, 2, 0x800u);  /* 0x801A8F88: 0x85620000  mask=t3 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A8F8C: 0x000528C0 */
    psx_icache_fetch(cpu, 0x801A8F90u);
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A8F90: 0x00852821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A8F94: 0x000318C0 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A8F98: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A8F9C: 0x000210C0 */
    psx_icache_fetch(cpu, 0x801A8FA0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A8FA0: 0x00822021 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A8FA4: 0xC8A00000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A8FA8: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A8FAC: 0xC8620000 */
    psx_icache_fetch(cpu, 0x801A8FB0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A8FB0: 0xC8630004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A8FB4: 0xC8840000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A8FB8: 0xC8850004 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FBC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A8FC0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FC0: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x0280030);  /* gte cmd 0x30 */  /* 0x801A8FC4: 0x4A280030 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FC8: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FCC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A8FD0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x1400006);  /* gte cmd 0x06 */  /* 0x801A8FD0: 0x4B400006 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((sp), (cpu->gte_data[24]));  /* 0x801A8FD4: 0xEBB80000 */
    gte_precision_store_word((sp), 24);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t5), (cpu->gte_data[12]));  /* 0x801A8FD8: 0xE9AC0000 */
    gte_precision_store_word((t5), 12);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t6), (cpu->gte_data[13]));  /* 0x801A8FDC: 0xE9CD0000 */
    gte_precision_store_word((t6), 13);
    psx_icache_fetch(cpu, 0x801A8FE0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t7), (cpu->gte_data[14]));  /* 0x801A8FE0: 0xE9EE0000 */
    gte_precision_store_word((t7), 14);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FE4: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FE8: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x158002D);  /* gte cmd 0x2D */  /* 0x801A8FEC: 0x4B58002D */
    psx_icache_fetch(cpu, 0x801A8FF0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    v0 = sp + 4;  /* 0x801A8FF0: 0x27A20004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x801A8FF4: 0x480C9800 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A8FF8: 0x00000000 */
    psx_cyc_step(cpu, 0x1000u);  /* mask=t4 */
    t4 = (int32_t)t4 >> 2;  /* 0x801A8FFC: 0x000C6083 */
    psx_icache_fetch(cpu, 0x801A9000u);
    psx_cyc_step(cpu, 0x1004u);  /* mask=v0|t4 */
    cpu->write_word(v0, t4);  /* 0x801A9000: 0xAC4C0000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9008: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A9074u);
    goto dispatch;  /* j — skips the 4-vert body */

vert4:
    /* 4-vert path: same GTE setup for 3 verts then j 9074 (shares the dispatch tail). */
    if (psx_slice_block(cpu, 0x801A900Cu, 26u, 0)) return;
    psx_icache_fetch(cpu, 0x801A900Cu);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t9, 5, 0x2000000u);  /* 0x801A900C: 0x87250000  mask=t9 */
    psx_icache_fetch(cpu, 0x801A9010u);
    a0 = psx_cyc_load_word(cpu, t2 + 16, 4, 0x400u);  /* 0x801A9010: 0x8D440010  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -2, 3, 0x800u);  /* 0x801A9014: 0x8563FFFE  mask=t3 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3, 2, 0x800u);  /* 0x801A9018: 0x85620000  mask=t3 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A901C: 0x000528C0 */
    psx_icache_fetch(cpu, 0x801A9020u);
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A9020: 0x00852821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A9024: 0x000318C0 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A9028: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A902C: 0x000210C0 */
    psx_icache_fetch(cpu, 0x801A9030u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A9030: 0x00822021 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A9034: 0xC8A00000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A9038: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A903C: 0xC8620000 */
    psx_icache_fetch(cpu, 0x801A9040u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A9040: 0xC8630004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A9044: 0xC8840000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A9048: 0xC8850004 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A904C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9050u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9050: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x0280030);  /* gte cmd 0x30 */  /* 0x801A9054: 0x4A280030 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9058: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A905C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9060u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x1400006);  /* gte cmd 0x06 */  /* 0x801A9060: 0x4B400006 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((sp), (cpu->gte_data[24]));  /* 0x801A9064: 0xEBB80000 */
    gte_precision_store_word((sp), 24);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t5), (cpu->gte_data[12]));  /* 0x801A9068: 0xE9AC0000 */
    gte_precision_store_word((t5), 12);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t6), (cpu->gte_data[13]));  /* 0x801A906C: 0xE9CD0000 */
    gte_precision_store_word((t6), 13);
    psx_icache_fetch(cpu, 0x801A9070u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t7), (cpu->gte_data[14]));  /* 0x801A9070: 0xE9EE0000 */
    gte_precision_store_word((t7), 14);
    /* fall through to dispatch (0x801A9074) — no IRQ check on this edge */

dispatch:
    /* Prim-type dispatch: byte [s0] >= 5 -> skip to loop advance 919C; else jr through jump table [s2 + type*4]. */
    if (psx_slice_block(cpu, 0x801A9074u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9074u);
    v1 = psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x801A9074: 0x92030000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9078: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 < (uint32_t)5;  /* 0x801A907C: 0x2C620005 */
    psx_icache_fetch(cpu, 0x801A9080u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int type_ge_5 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801A9084: 0x00031080 */
    if (type_ge_5) {
        psx_check_interrupts_at(cpu, 0x801A919Cu);
        goto adv_loop;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A9088u);
    }

    /* Indirect jr: latch target, dispatch through the 0x80126100 table
     * (verified contents: [9198, 909C, 9194, 918C, 9194] for types 0-4).
     * Only table-reachable addrs get cases; anything else hands pc to
     * the dispatcher exactly like generated code would. */
    if (psx_slice_block(cpu, 0x801A9088u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9088u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 += s2;  /* 0x801A9088: 0x00521021 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x801A908C: 0x8C420000  mask=v0 */
    psx_icache_fetch(cpu, 0x801A9090u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9090: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    uint32_t jt_801A9094 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9098: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_801A9094);
    switch (jt_801A9094) {
        case 0x801A909Cu: goto h_chain;    /* table[1] — GTE clip/flag chain */
        case 0x801A9184u: goto h_a3p2_a;   /* a3 += 2 variant (unreachable via table, kept for faithfulness) */
        case 0x801A918Cu: goto h_a3p2_b;   /* table[3] — a3 += 2 */
        case 0x801A9194u: goto adv_a3_6;   /* table[2]/[4] — a3 += 6 */
        case 0x801A9198u: goto adv_t0;     /* table[0] — t0 += 12 */
        default: cpu->pc = jt_801A9094; return;
    }

    /* Handler: gte result word [sp] >= 0 -> 90C0 else 90AC flag check. */
h_chain:
    if (psx_slice_block(cpu, 0x801A909Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A909Cu);
    v0 = psx_cyc_load_word(cpu, sp, 2, 0x20000000u);  /* 0x801A909C: 0x8FA20000  mask=sp */
    psx_icache_fetch(cpu, 0x801A90A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A90A0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int gte0_ge_0 = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A90A8: 0x00000000 */
    if (gte0_ge_0) {
        psx_check_interrupts_at(cpu, 0x801A90C0u);
        goto hc_90c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A90ACu);
        /* [sp] < 0 path: test h00 & 0x0200; clear -> 9194 (a3 += 6) else 90C0. */
        if (psx_slice_block(cpu, 0x801A90ACu, 5u, 0)) return;
        psx_icache_fetch(cpu, 0x801A90ACu);
        v0 = psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x801A90AC: 0x96020000  mask=s0 */
        psx_icache_fetch(cpu, 0x801A90B0u);
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801A90B0: 0x00000000 */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 &= 0x0200;  /* 0x801A90B4: 0x30420200 */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int flag0200_is_0 = (v0 == zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801A90BC: 0x00000000 */
        if (flag0200_is_0) {
            psx_check_interrupts_at(cpu, 0x801A9194u);
            goto adv_a3_6;  /* taken */
        } else {
            psx_check_interrupts_at(cpu, 0x801A90C0u);
        }
    }
hc_90c0:
    /* [sp+4] < 2048 -> 9194 skip; else 90D4 textured emit. */
    if (psx_slice_block(cpu, 0x801A90C0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A90C0u);
    v0 = psx_cyc_load_word(cpu, sp + 4, 2, 0x20000000u);  /* 0x801A90C0: 0x8FA20004  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A90C4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)2048;  /* 0x801A90C8: 0x2C420800 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int gte1_ge_2048 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A90D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A90D0: 0x00000000 */
    if (gte1_ge_2048) {
        psx_check_interrupts_at(cpu, 0x801A9194u);
        goto adv_a3_6;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A90D4u);
    }

    /* Textured emit: 3 UV/attr halfs from a3 + byte from t8 -> GTE 0x3F; store RT11-13 to t1+4/16/28; tag byte -> t8; write prim word (gp+72 table | 0x09000000) -> t1, link ptr -> [gp+72 + h32*4]. */
    if (psx_slice_block(cpu, 0x801A90D4u, 44u, 0)) return;
    psx_icache_fetch(cpu, 0x801A90D4u);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3, 5, 0x80u);  /* 0x801A90D4: 0x84E50000  mask=a3 */
    a0 = psx_cyc_load_word(cpu, t2 + 28, 4, 0x400u);  /* 0x801A90D8: 0x8D44001C  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3 + 2, 3, 0x80u);  /* 0x801A90DC: 0x84E30002  mask=a3 */
    psx_icache_fetch(cpu, 0x801A90E0u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3 + 4, 2, 0x80u);  /* 0x801A90E0: 0x84E20004  mask=a3 */
    a2 = psx_cyc_load_byte(cpu, t8, 6, 0x1000000u);  /* 0x801A90E4: 0x93060000  mask=t8 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A90E8: 0x000528C0 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A90EC: 0x00852821 */
    psx_icache_fetch(cpu, 0x801A90F0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A90F0: 0x000318C0 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A90F4: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A90F8: 0x000210C0 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A90FC: 0x00822021 */
    psx_icache_fetch(cpu, 0x801A9100u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A9100: 0xC8A00000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A9104: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A9108: 0xC8620000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A910C: 0xC8630004 */
    psx_icache_fetch(cpu, 0x801A9110u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A9110: 0xC8840000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A9114: 0xC8850004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[6] = (psx_cyc_lwc2_read(cpu, (t0)));  /* 0x801A9118: 0xC9060000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A911C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9120u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9120: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x118043F);  /* gte cmd 0x3F */  /* 0x801A9124: 0x4B18043F */
    psx_cyc_step(cpu, 0x210u);  /* mask=a0|t1 */
    a0 = t1 + 4;  /* 0x801A9128: 0x25240004 */
    psx_cyc_step(cpu, 0x208u);  /* mask=v1|t1 */
    v1 = t1 + 16;  /* 0x801A912C: 0x25230010 */
    psx_icache_fetch(cpu, 0x801A9130u);
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 + 28;  /* 0x801A9130: 0x2522001C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((a0), (cpu->gte_data[20]));  /* 0x801A9134: 0xE8940000 */
    gte_precision_store_word((a0), 20);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v1), (cpu->gte_data[21]));  /* 0x801A9138: 0xE8750000 */
    gte_precision_store_word((v1), 21);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[22]));  /* 0x801A913C: 0xE8560000 */
    gte_precision_store_word((v0), 22);
    psx_icache_fetch(cpu, 0x801A9140u);
    psx_cyc_step(cpu, 0x1000040u);  /* mask=a2|t8 */
    cpu->write_byte(t8, (uint8_t)a2);  /* 0x801A9140: 0xA3060000 */
    v0 = psx_cyc_load_word(cpu, sp + 4, 2, 0x20000000u);  /* 0x801A9144: 0x8FA20004  mask=sp */
    v1 = psx_cyc_load_word(cpu, gp + 72, 3, 0x10000000u);  /* 0x801A9148: 0x8F830048  mask=gp */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801A914C: 0x00021080 */
    psx_icache_fetch(cpu, 0x801A9150u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801A9150: 0x00431021 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x801A9154: 0x8C420000  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x09000000u;  /* 0x09000000 */  /* 0x801A9158: 0x3C030900 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x801A915C: 0x00431025 */
    psx_icache_fetch(cpu, 0x801A9160u);
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    cpu->write_word(t1, v0);  /* 0x801A9160: 0xAD220000 */
    v1 = psx_cyc_load_word(cpu, sp + 4, 3, 0x20000000u);  /* 0x801A9164: 0x8FA30004  mask=sp */
    v0 = psx_cyc_load_word(cpu, gp + 72, 2, 0x10000000u);  /* 0x801A9168: 0x8F820048  mask=gp */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 2;  /* 0x801A916C: 0x00031880 */
    psx_icache_fetch(cpu, 0x801A9170u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801A9170: 0x00621821 */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 << 8;  /* 0x801A9174: 0x00091200 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (uint32_t)v0 >> 8;  /* 0x801A9178: 0x00021202 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A9180u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1, v0);  /* 0x801A9180: 0xAC620000 */
    psx_check_interrupts_at(cpu, 0x801A9194u);
    goto adv_a3_6;  /* j */

    /* Per-type handler: a3 += 2 -> advance 9198. */
h_a3p2_a:
    if (psx_slice_block(cpu, 0x801A9184u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9184u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 2;  /* 0x801A9188: 0x24E70002 */
    psx_check_interrupts_at(cpu, 0x801A9198u);
    goto adv_t0;  /* j */

    /* Per-type handler: a3 += 2 -> advance 9198. */
h_a3p2_b:
    if (psx_slice_block(cpu, 0x801A918Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A918Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A9190u);
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 2;  /* 0x801A9190: 0x24E70002 */
    psx_check_interrupts_at(cpu, 0x801A9198u);
    goto adv_t0;  /* j */

adv_a3_6:
    /* Advance: a3 += 6 -> 9198. */
    if (psx_slice_block(cpu, 0x801A9194u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9194u);
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 6;  /* 0x801A9194: 0x24E70006 */
    /* fall through */

adv_t0:
    /* Advance: t0 += 12 -> 919C. */
    if (psx_slice_block(cpu, 0x801A9198u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9198u);
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0 += 12;  /* 0x801A9198: 0x2508000C */
    /* fall through */

adv_loop:
    /* Loop advance: t8/t7/t6/t5/t1 += 40, t3/t9 += 6, s1++; s1 < h30 -> loop 8F6C else epilogue. */
    if (psx_slice_block(cpu, 0x801A919Cu, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801A919Cu);
    psx_cyc_step(cpu, 0x1000000u);  /* mask=t8 */
    t8 += 40;  /* 0x801A919C: 0x27180028 */
    psx_icache_fetch(cpu, 0x801A91A0u);
    psx_cyc_step(cpu, 0x8000u);  /* mask=t7 */
    t7 += 40;  /* 0x801A91A0: 0x25EF0028 */
    psx_cyc_step(cpu, 0x4000u);  /* mask=t6 */
    t6 += 40;  /* 0x801A91A4: 0x25CE0028 */
    psx_cyc_step(cpu, 0x2000u);  /* mask=t5 */
    t5 += 40;  /* 0x801A91A8: 0x25AD0028 */
    psx_cyc_step(cpu, 0x200u);  /* mask=t1 */
    t1 += 40;  /* 0x801A91AC: 0x25290028 */
    psx_icache_fetch(cpu, 0x801A91B0u);
    psx_cyc_step(cpu, 0x800u);  /* mask=t3 */
    t3 += 6;  /* 0x801A91B0: 0x256B0006 */
    psx_cyc_step(cpu, 0x2000000u);  /* mask=t9 */
    t9 += 6;  /* 0x801A91B4: 0x27390006 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 48, 2, 0x400u);  /* 0x801A91B8: 0x85420030  mask=t2 */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1++;  /* 0x801A91BC: 0x26310001 */
    psx_icache_fetch(cpu, 0x801A91C0u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = (int32_t)s1 < (int32_t)v0;  /* 0x801A91C0: 0x0222102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_prims = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 += 2;  /* 0x801A91C8: 0x26100002 */
    if (more_prims) {
        psx_check_interrupts_at(cpu, 0x801A8F6Cu);
        continue;
    }
    psx_check_interrupts_at(cpu, 0x801A91CCu);
    break;
    }

epi_91cc:
    /* Epilogue: restore s0-s2, sp += 24, jr $ra. */
    if (psx_slice_block(cpu, 0x801A91CCu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A91CCu);
    s2 = psx_cyc_load_word(cpu, sp + 16, 18, 0x20000000u);  /* 0x801A91CC: 0x8FB20010  mask=sp */
    psx_icache_fetch(cpu, 0x801A91D0u);
    s1 = psx_cyc_load_word(cpu, sp + 12, 17, 0x20000000u);  /* 0x801A91D0: 0x8FB1000C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 8, 16, 0x20000000u);  /* 0x801A91D4: 0x8FB00008  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801A91D8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801A91DC: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801A91D8);
    cpu->pc = jt_801A91D8; return;  /* CPS: jr $ra */
}
/* ======== prim_emit_xform_b (guest 0x801A91E0) ========
 * GTE transformed-vertex emitter, variant B (21 CPS blocks / 860
 * bytes): same vertex-count walk as prim_emit_xform_a plus
 * gte_precision_store_word / psx_gte_stall hooks on the swc2 paths.
 * Timing-faithful port of cpst_801a91e0. */

void prim_emit_xform_b(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x801A91E0, Size: 860 bytes, Blocks: 21 */

    /* Prologue: t2 = arg prim ctx; bail to epilogue if vert count h34 (t2+52) == 0. */
    if (psx_slice_block(cpu, 0x801A91E0u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A91E0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801A91E0: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x411u);  /* mask=a0|t2 */
    t2 = a0;  /* 0x801A91E4: 0x00805021 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 16, s2);  /* 0x801A91E8: 0xAFB20010 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 12, s1);  /* 0x801A91EC: 0xAFB1000C */
    psx_icache_fetch(cpu, 0x801A91F0u);
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 8, s0);  /* 0x801A91F0: 0xAFB00008 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 52, 2, 0x400u);  /* 0x801A91F4: 0x85420034  mask=t2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A91F8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h34_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A9200u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9200: 0x00000000 */
    if (h34_is_0) {
        psx_check_interrupts_at(cpu, 0x801A9528u);
        goto epi_9528;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A9204u);
    }

    /* Load ctx fields: t9=[t2+24], gp+36 flag, s0=[t2+36], v1=h32; index table t2+gp36*4 -> t1 = vert-array base; h32!=0 -> save to sp+4. */
    if (psx_slice_block(cpu, 0x801A9204u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9204u);
    t9 = psx_cyc_load_word(cpu, t2 + 24, 25, 0x400u);  /* 0x801A9204: 0x8D590018  mask=t2 */
    v0 = psx_cyc_load_word(cpu, gp + 36, 2, 0x10000000u);  /* 0x801A9208: 0x8F820024  mask=gp */
    s0 = psx_cyc_load_word(cpu, t2 + 36, 16, 0x400u);  /* 0x801A920C: 0x8D500024  mask=t2 */
    psx_icache_fetch(cpu, 0x801A9210u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 50, 3, 0x400u);  /* 0x801A9210: 0x85430032  mask=t2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801A9214: 0x00021080 */
    psx_cyc_step(cpu, 0x404u);  /* mask=v0|t2 */
    v0 = t2 + v0;  /* 0x801A9218: 0x01421021 */
    t1 = psx_cyc_load_word(cpu, v0, 9, 0x4u);  /* 0x801A921C: 0x8C490000  mask=v0 */
    psx_icache_fetch(cpu, 0x801A9220u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int h32_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9224: 0x00000000 */
    if (h32_is_0) {
        psx_check_interrupts_at(cpu, 0x801A922Cu);
    } else {
        psx_check_interrupts_at(cpu, 0x801A9228u);
        /* h32 != 0: spill v1 (prim count) to sp+4. */
        if (psx_slice_block(cpu, 0x801A9228u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x801A9228u);
        psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
        cpu->write_word(sp + 4, v1);  /* 0x801A9228: 0xAFA30004 */
        /* fall through — no IRQ check on this edge */
    }

    /* Require [t2+28] != 0 else early-out epilogue. */
    if (psx_slice_block(cpu, 0x801A922Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A922Cu);
    v0 = psx_cyc_load_word(cpu, t2 + 28, 2, 0x400u);  /* 0x801A922C: 0x8D42001C  mask=t2 */
    psx_icache_fetch(cpu, 0x801A9230u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9230: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int t2_1c_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9238: 0x00000000 */
    if (t2_1c_is_0) {
        psx_check_interrupts_at(cpu, 0x801A9528u);
        goto epi_9528;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A923Cu);
    }

    /* Load t0=[t2+20], v0=h30 (vert count), a3=[t2+32]; h30<=0 -> early-out; s1=0 loop counter. */
    if (psx_slice_block(cpu, 0x801A923Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A923Cu);
    t0 = psx_cyc_load_word(cpu, t2 + 20, 8, 0x400u);  /* 0x801A923C: 0x8D480014  mask=t2 */
    psx_icache_fetch(cpu, 0x801A9240u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 48, 2, 0x400u);  /* 0x801A9240: 0x85420030  mask=t2 */
    a3 = psx_cyc_load_word(cpu, t2 + 32, 7, 0x400u);  /* 0x801A9244: 0x8D470020  mask=t2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int h30_le_0 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x801A924C: 0x00008821 */
    if (h30_le_0) {
        psx_check_interrupts_at(cpu, 0x801A9528u);
        goto epi_9528;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A9250u);
    }

    /* Loop preamble: s2 = 0x80126118 jump table base; per-iter ptrs t3=t9+6, t8=t1+7, t7=t1+32, t6=t1+20, t5=t1+8. */
    if (psx_slice_block(cpu, 0x801A9250u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9250u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x801A9250: 0x3C028012 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    s2 = v0 + 24856;  /* 0x801A9254: 0x24526118 */
    psx_cyc_step(cpu, 0x2000800u);  /* mask=t3|t9 */
    t3 = t9 + 6;  /* 0x801A9258: 0x272B0006 */
    psx_cyc_step(cpu, 0x1000200u);  /* mask=t1|t8 */
    t8 = t1 + 7;  /* 0x801A925C: 0x25380007 */
    psx_icache_fetch(cpu, 0x801A9260u);
    psx_cyc_step(cpu, 0x8200u);  /* mask=t1|t7 */
    t7 = t1 + 32;  /* 0x801A9260: 0x252F0020 */
    psx_cyc_step(cpu, 0x4200u);  /* mask=t1|t6 */
    t6 = t1 + 20;  /* 0x801A9264: 0x252E0014 */
    psx_cyc_step(cpu, 0x2200u);  /* mask=t1|t5 */
    t5 = t1 + 8;  /* 0x801A9268: 0x252D0008 */

    /* Per-primitive loop: guest back-edge 94F8 -> 926C while s1 < h30. */
    for (;;) {
    /* Loop head: h32 (t2+50) != 0 -> 4-vertex GTE path 930C; else 3-vertex path 27C. */
    if (psx_slice_block(cpu, 0x801A926Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A926Cu);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 50, 2, 0x400u);  /* 0x801A926C: 0x85420032  mask=t2 */
    psx_icache_fetch(cpu, 0x801A9270u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9270: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int h32_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9278: 0x00000000 */
    if (h32_ne_0) {
        psx_check_interrupts_at(cpu, 0x801A930Cu);
        goto vert4;  /* taken — skips the 3-vert body */
    } else {
        psx_check_interrupts_at(cpu, 0x801A927Cu);
    }

    /* 3-vert path: load 3 vert indices (t9+0, t3-4, t3-2), build SXY0/1/2 + IR0 via GTE (RTPS 0x30, NCLIP 0x06), store RGB triplet to t5/t6/t7 + flag to sp; cmd 0x2D, mfc2 -> sp+4; -> 9374. */
    if (psx_slice_block(cpu, 0x801A927Cu, 36u, 0)) return;
    psx_icache_fetch(cpu, 0x801A927Cu);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t9, 5, 0x2000000u);  /* 0x801A927C: 0x87250000  mask=t9 */
    psx_icache_fetch(cpu, 0x801A9280u);
    a0 = psx_cyc_load_word(cpu, t2 + 16, 4, 0x400u);  /* 0x801A9280: 0x8D440010  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -4, 3, 0x800u);  /* 0x801A9284: 0x8563FFFC  mask=t3 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -2, 2, 0x800u);  /* 0x801A9288: 0x8562FFFE  mask=t3 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A928C: 0x000528C0 */
    psx_icache_fetch(cpu, 0x801A9290u);
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A9290: 0x00852821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A9294: 0x000318C0 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A9298: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A929C: 0x000210C0 */
    psx_icache_fetch(cpu, 0x801A92A0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A92A0: 0x00822021 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A92A4: 0xC8A00000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A92A8: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A92AC: 0xC8620000 */
    psx_icache_fetch(cpu, 0x801A92B0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A92B0: 0xC8630004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A92B4: 0xC8840000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A92B8: 0xC8850004 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92BC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A92C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92C0: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x0280030);  /* gte cmd 0x30 */  /* 0x801A92C4: 0x4A280030 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92C8: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92CC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A92D0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x1400006);  /* gte cmd 0x06 */  /* 0x801A92D0: 0x4B400006 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((sp), (cpu->gte_data[24]));  /* 0x801A92D4: 0xEBB80000 */
    gte_precision_store_word((sp), 24);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t5), (cpu->gte_data[12]));  /* 0x801A92D8: 0xE9AC0000 */
    gte_precision_store_word((t5), 12);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t6), (cpu->gte_data[13]));  /* 0x801A92DC: 0xE9CD0000 */
    gte_precision_store_word((t6), 13);
    psx_icache_fetch(cpu, 0x801A92E0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t7), (cpu->gte_data[14]));  /* 0x801A92E0: 0xE9EE0000 */
    gte_precision_store_word((t7), 14);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92E4: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92E8: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x158002D);  /* gte cmd 0x2D */  /* 0x801A92EC: 0x4B58002D */
    psx_icache_fetch(cpu, 0x801A92F0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    v0 = sp + 4;  /* 0x801A92F0: 0x27A20004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x801A92F4: 0x480C9800 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A92F8: 0x00000000 */
    psx_cyc_step(cpu, 0x1000u);  /* mask=t4 */
    t4 = (int32_t)t4 >> 2;  /* 0x801A92FC: 0x000C6083 */
    psx_icache_fetch(cpu, 0x801A9300u);
    psx_cyc_step(cpu, 0x1004u);  /* mask=v0|t4 */
    cpu->write_word(v0, t4);  /* 0x801A9300: 0xAC4C0000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9308: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A9374u);
    goto dispatch;  /* j — skips the 4-vert body */

vert4:
    /* 4-vert path: same GTE setup for 3 verts (offsets t3-4/t3-2), then j 9374 (shares dispatch tail). */
    if (psx_slice_block(cpu, 0x801A930Cu, 26u, 0)) return;
    psx_icache_fetch(cpu, 0x801A930Cu);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t9, 5, 0x2000000u);  /* 0x801A930C: 0x87250000  mask=t9 */
    psx_icache_fetch(cpu, 0x801A9310u);
    a0 = psx_cyc_load_word(cpu, t2 + 16, 4, 0x400u);  /* 0x801A9310: 0x8D440010  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -4, 3, 0x800u);  /* 0x801A9314: 0x8563FFFC  mask=t3 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3 + -2, 2, 0x800u);  /* 0x801A9318: 0x8562FFFE  mask=t3 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A931C: 0x000528C0 */
    psx_icache_fetch(cpu, 0x801A9320u);
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A9320: 0x00852821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A9324: 0x000318C0 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A9328: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A932C: 0x000210C0 */
    psx_icache_fetch(cpu, 0x801A9330u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A9330: 0x00822021 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A9334: 0xC8A00000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A9338: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A933C: 0xC8620000 */
    psx_icache_fetch(cpu, 0x801A9340u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A9340: 0xC8630004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A9344: 0xC8840000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A9348: 0xC8850004 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A934C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9350u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9350: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x0280030);  /* gte cmd 0x30 */  /* 0x801A9354: 0x4A280030 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9358: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A935C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9360u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x1400006);  /* gte cmd 0x06 */  /* 0x801A9360: 0x4B400006 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((sp), (cpu->gte_data[24]));  /* 0x801A9364: 0xEBB80000 */
    gte_precision_store_word((sp), 24);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t5), (cpu->gte_data[12]));  /* 0x801A9368: 0xE9AC0000 */
    gte_precision_store_word((t5), 12);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t6), (cpu->gte_data[13]));  /* 0x801A936C: 0xE9CD0000 */
    gte_precision_store_word((t6), 13);
    psx_icache_fetch(cpu, 0x801A9370u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((t7), (cpu->gte_data[14]));  /* 0x801A9370: 0xE9EE0000 */
    gte_precision_store_word((t7), 14);
    /* fall through to dispatch (0x801A9374) — no IRQ check on this edge */

dispatch:
    /* Prim-type dispatch: byte [s0] >= 5 -> skip to loop advance 94F8; else jr through jump table [s2 + type*4]. */
    if (psx_slice_block(cpu, 0x801A9374u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9374u);
    v1 = psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x801A9374: 0x92030000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9378: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 < (uint32_t)5;  /* 0x801A937C: 0x2C620005 */
    psx_icache_fetch(cpu, 0x801A9380u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int type_ge_5 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801A9384: 0x00031080 */
    if (type_ge_5) {
        psx_check_interrupts_at(cpu, 0x801A94F8u);
        goto adv_loop;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A9388u);
    }

    /* Indirect jr: latch target, dispatch through the 0x80126118 table
     * (verified contents: [94F4, 939C, 94E0, 94E8, 94F0] for types 0-4).
     * Only table-reachable addrs get cases; anything else hands pc to
     * the dispatcher exactly like generated code would. */
    if (psx_slice_block(cpu, 0x801A9388u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9388u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 += s2;  /* 0x801A9388: 0x00521021 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x801A938C: 0x8C420000  mask=v0 */
    psx_icache_fetch(cpu, 0x801A9390u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9390: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    uint32_t jt_801A9394 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9398: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_801A9394);
    switch (jt_801A9394) {
        case 0x801A939Cu: goto h_chain;    /* table[1] — GTE clip/flag chain */
        case 0x801A94E0u: goto h_a3p2_a;   /* table[2] — a3 += 2 variant A */
        case 0x801A94E8u: goto h_a3p2_b;   /* table[3] — a3 += 2 variant B */
        case 0x801A94F0u: goto adv_a3_8;   /* table[4] — a3 += 8 */
        case 0x801A94F4u: goto adv_t0;     /* table[0] — t0 += 16 */
        default: cpu->pc = jt_801A9394; return;
    }

    /* Handler: gte result word [sp] >= 0 -> 93C0 else 93AC flag check. */
h_chain:
    if (psx_slice_block(cpu, 0x801A939Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A939Cu);
    v0 = psx_cyc_load_word(cpu, sp, 2, 0x20000000u);  /* 0x801A939C: 0x8FA20000  mask=sp */
    psx_icache_fetch(cpu, 0x801A93A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93A0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int gte0_ge_0 = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93A8: 0x00000000 */
    if (gte0_ge_0) {
        psx_check_interrupts_at(cpu, 0x801A93C0u);
        goto hc_93c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A93ACu);
        /* [sp] < 0 path: test h00 & 0x0200; clear -> 94F0 (a3 += 8) else 93C0. */
        if (psx_slice_block(cpu, 0x801A93ACu, 5u, 0)) return;
        psx_icache_fetch(cpu, 0x801A93ACu);
        v0 = psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x801A93AC: 0x96020000  mask=s0 */
        psx_icache_fetch(cpu, 0x801A93B0u);
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801A93B0: 0x00000000 */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 &= 0x0200;  /* 0x801A93B4: 0x30420200 */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int flag0200_is_0 = (v0 == zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801A93BC: 0x00000000 */
        if (flag0200_is_0) {
            psx_check_interrupts_at(cpu, 0x801A94F0u);
            goto adv_a3_8;  /* taken */
        } else {
            psx_check_interrupts_at(cpu, 0x801A93C0u);
        }
    }
hc_93c0:
    /* [sp+4] < 2048 -> 94F0 skip; else 93D4 textured emit. */
    if (psx_slice_block(cpu, 0x801A93C0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A93C0u);
    v0 = psx_cyc_load_word(cpu, sp + 4, 2, 0x20000000u);  /* 0x801A93C0: 0x8FA20004  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93C4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)2048;  /* 0x801A93C8: 0x2C420800 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int gte1_ge_2048 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A93D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93D0: 0x00000000 */
    if (gte1_ge_2048) {
        psx_check_interrupts_at(cpu, 0x801A94F0u);
        goto adv_a3_8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A93D4u);
    }

    /* Textured emit: RT11 via GTE 0x01 from t3-indexed vert -> t1+44; 3 UV/attr halfs from a3 + byte t8 -> GTE 0x3F -> t1+4/16/28; 4th vert (a3+6) + t0 -> GTE 0x1B -> t1+40; tag byte -> t8; prim word (gp+72[sp+4] | 0x0C000000) -> t1, link -> [gp+72 + h32*4]. */
    if (psx_slice_block(cpu, 0x801A93D4u, 67u, 0)) return;
    psx_icache_fetch(cpu, 0x801A93D4u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t3, 2, 0x800u);  /* 0x801A93D4: 0x85620000  mask=t3 */
    v1 = psx_cyc_load_word(cpu, t2 + 16, 3, 0x400u);  /* 0x801A93D8: 0x8D430010  mask=t2 */
    a2 = psx_cyc_load_byte(cpu, t8, 6, 0x1000000u);  /* 0x801A93DC: 0x93060000  mask=t8 */
    psx_icache_fetch(cpu, 0x801A93E0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A93E0: 0x000210C0 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801A93E4: 0x00621821 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A93E8: 0xC8600000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A93EC: 0xC8610004 */
    psx_icache_fetch(cpu, 0x801A93F0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93F0: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A93F4: 0x00000000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x801A93F8: 0x4A180001 */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 + 44;  /* 0x801A93FC: 0x2522002C */
    psx_icache_fetch(cpu, 0x801A9400u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[14]));  /* 0x801A9400: 0xE84E0000 */
    gte_precision_store_word((v0), 14);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3, 5, 0x80u);  /* 0x801A9404: 0x84E50000  mask=a3 */
    a0 = psx_cyc_load_word(cpu, t2 + 28, 4, 0x400u);  /* 0x801A9408: 0x8D44001C  mask=t2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3 + 2, 3, 0x80u);  /* 0x801A940C: 0x84E30002  mask=a3 */
    psx_icache_fetch(cpu, 0x801A9410u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3 + 4, 2, 0x80u);  /* 0x801A9410: 0x84E20004  mask=a3 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 3;  /* 0x801A9414: 0x000528C0 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 = a0 + a1;  /* 0x801A9418: 0x00852821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 3;  /* 0x801A941C: 0x000318C0 */
    psx_icache_fetch(cpu, 0x801A9420u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + v1;  /* 0x801A9420: 0x00831821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A9424: 0x000210C0 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801A9428: 0x00822021 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (a1)));  /* 0x801A942C: 0xC8A00000 */
    psx_icache_fetch(cpu, 0x801A9430u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (a1 + 4))));  /* 0x801A9430: 0xC8A10004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[2] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A9434: 0xC8620000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 3, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A9438: 0xC8630004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[4] = (psx_cyc_lwc2_read(cpu, (a0)));  /* 0x801A943C: 0xC8840000 */
    psx_icache_fetch(cpu, 0x801A9440u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 5, (psx_cyc_lwc2_read(cpu, (a0 + 4))));  /* 0x801A9440: 0xC8850004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[6] = (psx_cyc_lwc2_read(cpu, (t0)));  /* 0x801A9444: 0xC9060000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9448: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A944C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9450u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x118043F);  /* gte cmd 0x3F */  /* 0x801A9450: 0x4B18043F */
    psx_cyc_step(cpu, 0x210u);  /* mask=a0|t1 */
    a0 = t1 + 4;  /* 0x801A9454: 0x25240004 */
    psx_cyc_step(cpu, 0x208u);  /* mask=v1|t1 */
    v1 = t1 + 16;  /* 0x801A9458: 0x25230010 */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 + 28;  /* 0x801A945C: 0x2522001C */
    psx_icache_fetch(cpu, 0x801A9460u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((a0), (cpu->gte_data[20]));  /* 0x801A9460: 0xE8940000 */
    gte_precision_store_word((a0), 20);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v1), (cpu->gte_data[21]));  /* 0x801A9464: 0xE8750000 */
    gte_precision_store_word((v1), 21);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[22]));  /* 0x801A9468: 0xE8560000 */
    gte_precision_store_word((v0), 22);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a3 + 6, 2, 0x80u);  /* 0x801A946C: 0x84E20006  mask=a3 */
    psx_icache_fetch(cpu, 0x801A9470u);
    v1 = psx_cyc_load_word(cpu, t2 + 28, 3, 0x400u);  /* 0x801A9470: 0x8D43001C  mask=t2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801A9474: 0x000210C0 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801A9478: 0x00621821 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (psx_cyc_lwc2_read(cpu, (v1)));  /* 0x801A947C: 0xC8600000 */
    psx_icache_fetch(cpu, 0x801A9480u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (psx_cyc_lwc2_read(cpu, (v1 + 4))));  /* 0x801A9480: 0xC8610004 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[6] = (psx_cyc_lwc2_read(cpu, (t0)));  /* 0x801A9484: 0xC9060000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A9488: 0x00000000 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A948C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A9490u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    gte_execute(cpu, 0x108041B);  /* gte cmd 0x1B */  /* 0x801A9490: 0x4B08041B */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 + 40;  /* 0x801A9494: 0x25220028 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[22]));  /* 0x801A9498: 0xE8560000 */
    gte_precision_store_word((v0), 22);
    psx_cyc_step(cpu, 0x1000040u);  /* mask=a2|t8 */
    cpu->write_byte(t8, (uint8_t)a2);  /* 0x801A949C: 0xA3060000 */
    psx_icache_fetch(cpu, 0x801A94A0u);
    v0 = psx_cyc_load_word(cpu, sp + 4, 2, 0x20000000u);  /* 0x801A94A0: 0x8FA20004  mask=sp */
    v1 = psx_cyc_load_word(cpu, gp + 72, 3, 0x10000000u);  /* 0x801A94A4: 0x8F830048  mask=gp */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801A94A8: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801A94AC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801A94B0u);
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x801A94B0: 0x8C420000  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x0C000000u;  /* 0x0C000000 */  /* 0x801A94B4: 0x3C030C00 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x801A94B8: 0x00431025 */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    cpu->write_word(t1, v0);  /* 0x801A94BC: 0xAD220000 */
    psx_icache_fetch(cpu, 0x801A94C0u);
    v1 = psx_cyc_load_word(cpu, sp + 4, 3, 0x20000000u);  /* 0x801A94C0: 0x8FA30004  mask=sp */
    v0 = psx_cyc_load_word(cpu, gp + 72, 2, 0x10000000u);  /* 0x801A94C4: 0x8F820048  mask=gp */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 2;  /* 0x801A94C8: 0x00031880 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801A94CC: 0x00621821 */
    psx_icache_fetch(cpu, 0x801A94D0u);
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = t1 << 8;  /* 0x801A94D0: 0x00091200 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (uint32_t)v0 >> 8;  /* 0x801A94D4: 0x00021202 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1, v0);  /* 0x801A94DC: 0xAC620000 */
    psx_check_interrupts_at(cpu, 0x801A94F0u);
    goto adv_a3_8;  /* j */

    /* Per-type handler: a3 += 2 -> advance 94F4. */
h_a3p2_a:
    if (psx_slice_block(cpu, 0x801A94E0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A94E0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 2;  /* 0x801A94E4: 0x24E70002 */
    psx_check_interrupts_at(cpu, 0x801A94F4u);
    goto adv_t0;  /* j */

    /* Per-type handler: a3 += 2 -> advance 94F4. */
h_a3p2_b:
    if (psx_slice_block(cpu, 0x801A94E8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A94E8u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 2;  /* 0x801A94EC: 0x24E70002 */
    psx_check_interrupts_at(cpu, 0x801A94F4u);
    goto adv_t0;  /* j */

adv_a3_8:
    /* Advance: a3 += 8 -> 94F4. */
    if (psx_slice_block(cpu, 0x801A94F0u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A94F0u);
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 += 8;  /* 0x801A94F0: 0x24E70008 */
    /* fall through */

adv_t0:
    /* Advance: t0 += 16 -> 94F8. */
    if (psx_slice_block(cpu, 0x801A94F4u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A94F4u);
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0 += 16;  /* 0x801A94F4: 0x25080010 */
    /* fall through */

adv_loop:
    /* Loop advance: t8/t7/t6/t5/t1 += 52, t3/t9 += 8, s1++; s1 < h30 -> loop 926C else epilogue. */
    if (psx_slice_block(cpu, 0x801A94F8u, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801A94F8u);
    psx_cyc_step(cpu, 0x1000000u);  /* mask=t8 */
    t8 += 52;  /* 0x801A94F8: 0x27180034 */
    psx_cyc_step(cpu, 0x8000u);  /* mask=t7 */
    t7 += 52;  /* 0x801A94FC: 0x25EF0034 */
    psx_icache_fetch(cpu, 0x801A9500u);
    psx_cyc_step(cpu, 0x4000u);  /* mask=t6 */
    t6 += 52;  /* 0x801A9500: 0x25CE0034 */
    psx_cyc_step(cpu, 0x2000u);  /* mask=t5 */
    t5 += 52;  /* 0x801A9504: 0x25AD0034 */
    psx_cyc_step(cpu, 0x200u);  /* mask=t1 */
    t1 += 52;  /* 0x801A9508: 0x25290034 */
    psx_cyc_step(cpu, 0x800u);  /* mask=t3 */
    t3 += 8;  /* 0x801A950C: 0x256B0008 */
    psx_icache_fetch(cpu, 0x801A9510u);
    psx_cyc_step(cpu, 0x2000000u);  /* mask=t9 */
    t9 += 8;  /* 0x801A9510: 0x27390008 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t2 + 48, 2, 0x400u);  /* 0x801A9514: 0x85420030  mask=t2 */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1++;  /* 0x801A9518: 0x26310001 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = (int32_t)s1 < (int32_t)v0;  /* 0x801A951C: 0x0222102A */
    psx_icache_fetch(cpu, 0x801A9520u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_prims = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 += 2;  /* 0x801A9524: 0x26100002 */
    if (more_prims) {
        psx_check_interrupts_at(cpu, 0x801A926Cu);
        continue;
    }
    psx_check_interrupts_at(cpu, 0x801A9528u);
    break;
    }

epi_9528:
    /* Epilogue: restore s0-s2, sp += 24, jr $ra. */
    if (psx_slice_block(cpu, 0x801A9528u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A9528u);
    s2 = psx_cyc_load_word(cpu, sp + 16, 18, 0x20000000u);  /* 0x801A9528: 0x8FB20010  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 12, 17, 0x20000000u);  /* 0x801A952C: 0x8FB1000C  mask=sp */
    psx_icache_fetch(cpu, 0x801A9530u);
    s0 = psx_cyc_load_word(cpu, sp + 8, 16, 0x20000000u);  /* 0x801A9530: 0x8FB00008  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801A9534 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801A9538: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801A9534);
    cpu->pc = jt_801A9534; return;  /* CPS: jr $ra */
}
/* ======== scene_prim_tag_dispatch (guest 0x801AFB28) ========
 * Scene/prim tag dispatcher (24 CPS blocks / 528 bytes): loads three
 * u16 indices at a0+0/2/4 against the node base, then dispatches on the
 * prim tag class (0x1000/0x2000/0x3000/0x4000 ranges) into the
 * scene_node_walk (0x801B0DB8) chain. Timing-faithful port of
 * cpst_801afb28. */

void scene_prim_tag_dispatch(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Piece-entry alias 0x801AFB24 (4 bytes): `lw v0,0x4c(gp)` then
     * falls through into this body — the generated split keeps it as a
     * separate br2eu_func that tail-calls br2eu_func_801AFB28. */
    if (cpu->pc == 0x801AFB24u) {
        cpu->pc = 0;
        if (psx_slice_block(cpu, 0x801AFB24u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x801AFB24u);
        v0 = psx_cyc_load_word(cpu, gp + 76, 2, 0x10000000u);  /* 0x801AFB24: 0x8F82004C  mask=gp */
    }

    /* Address: 0x801AFB28, Size: 528 bytes, Blocks: 24 */

    /* Prologue sp-=40, save ra/s0-s3; v0 (from 801AFB24 alias or caller) = node-array base; read 3 u16 offsets at a0+0/2/4 -> s1/s2/s3 node ptrs. */
block_801AFB28:
    if (psx_slice_block(cpu, 0x801AFB28u, 14u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB28u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 40;  /* 0x801AFB28: 0x27BDFFD8 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 32, ra);  /* 0x801AFB2C: 0xAFBF0020 */
    psx_icache_fetch(cpu, 0x801AFB30u);
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 28, s3);  /* 0x801AFB30: 0xAFB3001C */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 24, s2);  /* 0x801AFB34: 0xAFB20018 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x801AFB38: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x801AFB3C: 0xAFB00010 */
    psx_icache_fetch(cpu, 0x801AFB40u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0, 3, 0x10u);  /* 0x801AFB40: 0x84830000  mask=a0 */
    v0 = psx_cyc_load_word(cpu, v0 + 8, 2, 0x4u);  /* 0x801AFB44: 0x8C420008  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFB48: 0x00000000 */
    psx_cyc_step(cpu, 0x2000Cu);  /* mask=v0|v1|s1 */
    s1 = v0 + v1;  /* 0x801AFB4C: 0x00438821 */
    psx_icache_fetch(cpu, 0x801AFB50u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 2, 3, 0x10u);  /* 0x801AFB50: 0x84830002  mask=a0 */
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 4, 4, 0x10u);  /* 0x801AFB54: 0x84840004  mask=a0 */
    psx_cyc_step(cpu, 0x4000Cu);  /* mask=v0|v1|s2 */
    s2 = v0 + v1;  /* 0x801AFB58: 0x00439021 */
    psx_cyc_step(cpu, 0x80014u);  /* mask=v0|a0|s3 */
    s3 = v0 + a0;  /* 0x801AFB5C: 0x00449821 */
    /* fall through to block_801AFB60 */

    /* Loop head: a0 = *s2 (current link target); v1 = tag half at *a0; dispatch on tag class (0x1000/0x2000/0x3000/0x4000). */
block_801AFB60:
    if (psx_slice_block(cpu, 0x801AFB60u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB60u);
    a0 = psx_cyc_load_word(cpu, s2, 4, 0x40000u);  /* 0x801AFB60: 0x8E440000  mask=s2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFB64: 0x00000000 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0, 3, 0x10u);  /* 0x801AFB68: 0x84830000  mask=a0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 8192;  /* 0x801AFB6C: 0x24022000 */
    psx_icache_fetch(cpu, 0x801AFB70u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int tag_is_2000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 < 8193;  /* 0x801AFB74: 0x28622001 */
    if (tag_is_2000) {
        psx_check_interrupts_at(cpu, 0x801AFBE0u);
        goto block_801AFBE0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFB78u);
    }

    /* tag <= 0x2000 path: tag > 0x2000 -> 0x3000/0x4000 checks at B90; else 0x1000 check at B80. */
block_801AFB78:
    if (psx_slice_block(cpu, 0x801AFB78u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB78u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int tag_gt_2000 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4096;  /* 0x801AFB7C: 0x24021000 */
    if (tag_gt_2000) {
        psx_check_interrupts_at(cpu, 0x801AFB90u);
        goto block_801AFB90;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFB80u);
    }

    /* tag == 0x1000 -> BAC ordering fix-up; else -> FC64 tail walk. */
block_801AFB80:
    if (psx_slice_block(cpu, 0x801AFB80u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB80u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int tag_is_1000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFB84: 0x00000000 */
    if (tag_is_1000) {
        psx_check_interrupts_at(cpu, 0x801AFBACu);
        goto block_801AFBAC;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFB88u);
    }

    /* tag unmatched -> FC64. */
block_801AFB88:
    if (psx_slice_block(cpu, 0x801AFB88u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB88u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFB8C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AFC64u);
    goto block_801AFC64;  /* j */

    /* tag > 0x2000 path: tag == 0x3000 -> FC34; else 0x4000 check. */
block_801AFB90:
    if (psx_slice_block(cpu, 0x801AFB90u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB90u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 12288;  /* 0x801AFB90: 0x24023000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int tag_is_3000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 16384;  /* 0x801AFB98: 0x24024000 */
    if (tag_is_3000) {
        psx_check_interrupts_at(cpu, 0x801AFC34u);
        goto block_801AFC34;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFB9Cu);
    }

    /* tag == 0x4000 -> FC58 clear global+20 then FD1C; else -> FC64. */
block_801AFB9C:
    if (psx_slice_block(cpu, 0x801AFB9Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFB9Cu);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int tag_is_4000 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AFBA0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFBA0: 0x00000000 */
    if (tag_is_4000) {
        psx_check_interrupts_at(cpu, 0x801AFC58u);
        goto block_801AFC58;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFBA4u);
    }

    /* tag unmatched (>0x2000) -> FC64. */
block_801AFBA4:
    if (psx_slice_block(cpu, 0x801AFBA4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBA4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFBA8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AFC64u);
    goto block_801AFC64;  /* j */

    /* tag==0x1000: compare half a0+2 vs half s1+2; if s1cnt >= anext -> BD8 (advance a0+4) else BC4 splice link. */
block_801AFBAC:
    if (psx_slice_block(cpu, 0x801AFBACu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBACu);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 2, 3, 0x10u);  /* 0x801AFBAC: 0x84830002  mask=a0 */
    psx_icache_fetch(cpu, 0x801AFBB0u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1 + 2, 2, 0x20000u);  /* 0x801AFBB0: 0x86220002  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFBB4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x801AFBB8: 0x0043102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_ge_next = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AFBC0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 + -6;  /* 0x801AFBC0: 0x2482FFFA */
    if (cnt_ge_next) {
        psx_check_interrupts_at(cpu, 0x801AFBD8u);
        goto block_801AFBD8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFBC4u);
    }

    /* Splice: *s2 = a0-6; reload halves; v0 = s1cnt+1 -> FC1C store tag pair, loop. */
block_801AFBC4:
    if (psx_slice_block(cpu, 0x801AFBC4u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBC4u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    cpu->write_word(s2, v0);  /* 0x801AFBC4: 0xAE420000 */
    v0 = psx_cyc_load_half(cpu, s1 + 2, 2, 0x20000u);  /* 0x801AFBC8: 0x96220002  mask=s1 */
    v1 = psx_cyc_load_half(cpu, a0 + -6, 3, 0x10u);  /* 0x801AFBCC: 0x9483FFFA  mask=a0 */
    psx_icache_fetch(cpu, 0x801AFBD0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801AFBD4: 0x24420001 */
    psx_check_interrupts_at(cpu, 0x801AFC1Cu);
    goto block_801AFC1C;  /* j */

    /* Advance: v0 = a0+4 -> FC28. */
block_801AFBD8:
    if (psx_slice_block(cpu, 0x801AFBD8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBD8u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 + 4;  /* 0x801AFBDC: 0x24820004 */
    psx_check_interrupts_at(cpu, 0x801AFC28u);
    goto block_801AFC28;  /* j */

    /* tag==0x2000: same count compare; >= -> FC28 (v0=a0+6) else FBF8. */
block_801AFBE0:
    if (psx_slice_block(cpu, 0x801AFBE0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBE0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 2, 3, 0x10u);  /* 0x801AFBE0: 0x84830002  mask=a0 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1 + 2, 2, 0x20000u);  /* 0x801AFBE4: 0x86220002  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFBE8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x801AFBEC: 0x0043102A */
    psx_icache_fetch(cpu, 0x801AFBF0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_ge_next_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 + 6;  /* 0x801AFBF4: 0x24820006 */
    if (cnt_ge_next_b) {
        psx_check_interrupts_at(cpu, 0x801AFC28u);
        goto block_801AFC28;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFBF8u);
    }

    /* Resolve *s2 = gp80 + h(a0+4); v1 = half at new target; v0 = s1cnt+1 -> FC1C store, loop. */
block_801AFBF8:
    if (psx_slice_block(cpu, 0x801AFBF8u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFBF8u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 4, 3, 0x10u);  /* 0x801AFBF8: 0x84830004  mask=a0 */
    v0 = psx_cyc_load_word(cpu, gp + 80, 2, 0x10000000u);  /* 0x801AFBFC: 0x8F820050  mask=gp */
    psx_icache_fetch(cpu, 0x801AFC00u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC00: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AFC04: 0x00431021 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    cpu->write_word(s2, v0);  /* 0x801AFC08: 0xAE420000 */
    v1 = psx_cyc_load_half(cpu, v0, 3, 0x4u);  /* 0x801AFC0C: 0x94430000  mask=v0 */
    psx_icache_fetch(cpu, 0x801AFC10u);
    v0 = psx_cyc_load_half(cpu, s1 + 2, 2, 0x20000u);  /* 0x801AFC10: 0x96220002  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC14: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801AFC18: 0x24420001 */
    /* fall through to block_801AFC1C */

    /* Store v1 -> half [s1], v0 -> half [s1+2]; loop to AFB60. */
block_801AFC1C:
    if (psx_slice_block(cpu, 0x801AFC1Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC1Cu);
    psx_cyc_step(cpu, 0x20008u);  /* mask=v1|s1 */
    cpu->write_half(s1, (uint16_t)v1);  /* 0x801AFC1C: 0xA6230000 */
    psx_icache_fetch(cpu, 0x801AFC20u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_half(s1 + 2, (uint16_t)v0);  /* 0x801AFC24: 0xA6220002 */
    psx_check_interrupts_at(cpu, 0x801AFB60u);
    goto block_801AFB60;  /* j */

    /* *s2 = v0; half [s1+2] = 0; loop to AFB60. */
block_801AFC28:
    if (psx_slice_block(cpu, 0x801AFC28u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC28u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    cpu->write_word(s2, v0);  /* 0x801AFC28: 0xAE420000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AFC30u);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    cpu->write_half(s1 + 2, (uint16_t)zero);  /* 0x801AFC30: 0xA6200002 */
    psx_check_interrupts_at(cpu, 0x801AFB60u);
    goto block_801AFB60;  /* j */

    /* tag==0x3000: *s2 = gp80 + h(a0+2); v0 = half at target -> [s1], [s1+2]=0; loop. */
block_801AFC34:
    if (psx_slice_block(cpu, 0x801AFC34u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC34u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0 + 2, 2, 0x10u);  /* 0x801AFC34: 0x84820002  mask=a0 */
    v1 = psx_cyc_load_word(cpu, gp + 80, 3, 0x10000000u);  /* 0x801AFC38: 0x8F830050  mask=gp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC3C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AFC40u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801AFC40: 0x00621821 */
    psx_cyc_step(cpu, 0x40008u);  /* mask=v1|s2 */
    cpu->write_word(s2, v1);  /* 0x801AFC44: 0xAE430000 */
    v0 = psx_cyc_load_half(cpu, v1, 2, 0x8u);  /* 0x801AFC48: 0x94620000  mask=v1 */
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    cpu->write_half(s1 + 2, (uint16_t)zero);  /* 0x801AFC4C: 0xA6200002 */
    psx_icache_fetch(cpu, 0x801AFC50u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_half(s1, (uint16_t)v0);  /* 0x801AFC54: 0xA6220000 */
    psx_check_interrupts_at(cpu, 0x801AFB60u);
    goto block_801AFB60;  /* j */

    /* tag==0x4000: *gp76+20 = 0 -> FD1C epilogue. */
block_801AFC58:
    if (psx_slice_block(cpu, 0x801AFC58u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC58u);
    v0 = psx_cyc_load_word(cpu, gp + 76, 2, 0x10000000u);  /* 0x801AFC58: 0x8F82004C  mask=gp */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AFC60u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_word(v0 + 20, zero);  /* 0x801AFC60: 0xAC400014 */
    psx_check_interrupts_at(cpu, 0x801AFD1Cu);
    goto block_801AFD1C;  /* j */

    /* Tail walk: a1 = *s2; compare half [s1] vs half [*a1]; != -> FCF8 bump/exit path. */
block_801AFC64:
    if (psx_slice_block(cpu, 0x801AFC64u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC64u);
    a1 = psx_cyc_load_word(cpu, s2, 5, 0x40000u);  /* 0x801AFC64: 0x8E450000  mask=s2 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1, 3, 0x20000u);  /* 0x801AFC68: 0x86230000  mask=s1 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a1, 2, 0x20u);  /* 0x801AFC6C: 0x84A20000  mask=a1 */
    psx_icache_fetch(cpu, 0x801AFC70u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC70: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int h_s1_ne_h_a1 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC78: 0x00000000 */
    if (h_s1_ne_h_a1) {
        psx_check_interrupts_at(cpu, 0x801AFCF8u);
        goto block_801AFCF8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFC7Cu);
    }

    /* v1 = a1 (current node); v0 = sext(half v1+2) child count; <=0 -> FCD4 next-link; else C90 child loop. */
block_801AFC7C:
    if (psx_slice_block(cpu, 0x801AFC7Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC7Cu);
    psx_cyc_step(cpu, 0x29u);  /* mask=v1|a1 */
    v1 = a1;  /* 0x801AFC7C: 0x00A01821 */
    psx_icache_fetch(cpu, 0x801AFC80u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v1 + 2, 2, 0x8u);  /* 0x801AFC80: 0x84620002  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFC84: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int nchild_le_0 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = zero;  /* 0x801AFC8C: 0x00008021 */
    if (nchild_le_0) {
        psx_check_interrupts_at(cpu, 0x801AFCD4u);
        goto block_801AFCD4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFC90u);
    }

    /* Child emit: idx = h(v1+4)*2 + *s3 -> half; + gp80 -> store to gp76+12; ao_jal scene_node_walk(0x801B0DB8). */
block_801AFC90:
    if (psx_slice_block(cpu, 0x801AFC90u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFC90u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v1 + 4, 2, 0x8u);  /* 0x801AFC90: 0x84620004  mask=v1 */
    v1 = psx_cyc_load_word(cpu, s3, 3, 0x80000u);  /* 0x801AFC94: 0x8E630000  mask=s3 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 1;  /* 0x801AFC98: 0x00021040 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AFC9C: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AFCA0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0, 3, 0x4u);  /* 0x801AFCA0: 0x84430000  mask=v0 */
    v0 = psx_cyc_load_word(cpu, gp + 80, 2, 0x10000000u);  /* 0x801AFCA4: 0x8F820050  mask=gp */
    a0 = psx_cyc_load_word(cpu, gp + 76, 4, 0x10000000u);  /* 0x801AFCA8: 0x8F84004C  mask=gp */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AFCAC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AFCB0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AFCB8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(a0 + 12, v0);  /* 0x801AFCB4: 0xAC82000C */
    psx_check_interrupts_at(cpu, 0x801B0DB8u);
    ao_jal(0x801B0DB8u, 0x801AFCB8u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801AFCB8u);
    goto block_801AFCB8;

    /* Child loop: s0++; s0 < h(*s2 +2) -> C90. */
block_801AFCB8:
    if (psx_slice_block(cpu, 0x801AFCB8u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFCB8u);
    v1 = psx_cyc_load_word(cpu, s2, 3, 0x40000u);  /* 0x801AFCB8: 0x8E430000  mask=s2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFCBC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AFCC0u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v1 + 2, 2, 0x8u);  /* 0x801AFCC0: 0x84620002  mask=v1 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x801AFCC4: 0x26100001 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = (int32_t)s0 < (int32_t)v0;  /* 0x801AFCC8: 0x0202102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_children = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AFCD0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFCD0: 0x00000000 */
    if (more_children) {
        psx_check_interrupts_at(cpu, 0x801AFC90u);
        goto block_801AFC90;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFCD4u);
    }

    /* Advance link: *s2 += 6; a0 = half [s1]; v0 = half [old_s2 + 6]; a0 == v0 -> back to C7C else FCF8. */
block_801AFCD4:
    if (psx_slice_block(cpu, 0x801AFCD4u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFCD4u);
    v0 = psx_cyc_load_word(cpu, s2, 2, 0x40000u);  /* 0x801AFCD4: 0x8E420000  mask=s2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFCD8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 + 6;  /* 0x801AFCDC: 0x24430006 */
    psx_icache_fetch(cpu, 0x801AFCE0u);
    psx_cyc_step(cpu, 0x40008u);  /* mask=v1|s2 */
    cpu->write_word(s2, v1);  /* 0x801AFCE0: 0xAE430000 */
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1, 4, 0x20000u);  /* 0x801AFCE4: 0x86240000  mask=s1 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + 6, 2, 0x4u);  /* 0x801AFCE8: 0x84420006  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFCEC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AFCF0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    int cur_eq_next_tag = (a0 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x29u);  /* mask=v1|a1 */
    a1 = v1;  /* 0x801AFCF4: 0x00602821 */
    if (cur_eq_next_tag) {
        psx_check_interrupts_at(cpu, 0x801AFC7Cu);
        goto block_801AFC7C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801AFCF8u);
    }

    /* Exit path: half [s1]++; v0 = half [*s2]; *gp76+20 = v0 -> FD1C epilogue. */
block_801AFCF8:
    if (psx_slice_block(cpu, 0x801AFCF8u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFCF8u);
    v0 = psx_cyc_load_half(cpu, s1, 2, 0x20000u);  /* 0x801AFCF8: 0x96220000  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFCFC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AFD00u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801AFD00: 0x24420001 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_half(s1, (uint16_t)v0);  /* 0x801AFD04: 0xA6220000 */
    v0 = psx_cyc_load_word(cpu, s2, 2, 0x40000u);  /* 0x801AFD08: 0x8E420000  mask=s2 */
    v1 = psx_cyc_load_word(cpu, gp + 76, 3, 0x10000000u);  /* 0x801AFD0C: 0x8F83004C  mask=gp */
    psx_icache_fetch(cpu, 0x801AFD10u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0, 2, 0x4u);  /* 0x801AFD10: 0x84420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AFD14: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1 + 20, v0);  /* 0x801AFD18: 0xAC620014 */
    /* fall through to block_801AFD1C */

    /* Epilogue: restore ra/s0-s3, sp += 40, jr $ra. */
block_801AFD1C:
    if (psx_slice_block(cpu, 0x801AFD1Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801AFD1Cu);
    ra = psx_cyc_load_word(cpu, sp + 32, 31, 0x20000000u);  /* 0x801AFD1C: 0x8FBF0020  mask=sp */
    psx_icache_fetch(cpu, 0x801AFD20u);
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x801AFD20: 0x8FB3001C  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x801AFD24: 0x8FB20018  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x801AFD28: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801AFD2C: 0x8FB00010  mask=sp */
    psx_icache_fetch(cpu, 0x801AFD30u);
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AFD30 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 40;  /* 0x801AFD34: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_801AFD30);
    cpu->pc = jt_801AFD30; return;  /* CPS: jr $ra */
}

/* ======== text_win_emit (guest 0x801906E8) ========
 * Text-window draw/emit coroutine — renders the active text window's
 * string buffer into the GPU primitive stream (glyph quad emit family).
 * CPS body: per-block psx_slice_block / psx_cyc_* /
 * psx_check_interrupts_at hooks are contractual (file header). */
void text_win_emit(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

/* Address: 0x801906E8, Size: 796 bytes, Blocks: 39 */

    /* Prologue sp-=80, save ra/fp/s0-s7; init stack slots 28/32/36 = 128, sp+20 = 0; a0 = text idx. */
block_801906E8:
    psx_icache_fetch(cpu, 0x801906E8u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 80;  /* 0x801906E8: 0x27BDFFB0 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = 128;  /* 0x801906EC: 0x24060080 */
    psx_icache_fetch(cpu, 0x801906F0u);
    psx_cyc_step(cpu, 0x20000040u);  /* mask=a2|sp */
    cpu->write_word(sp + 28, a2);  /* 0x801906F0: 0xAFA6001C */
    psx_cyc_step(cpu, 0x20000040u);  /* mask=a2|sp */
    cpu->write_word(sp + 32, a2);  /* 0x801906F4: 0xAFA60020 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 76, ra);  /* 0x801906F8: 0xAFBF004C */
    psx_cyc_step(cpu, 0x60000000u);  /* mask=sp|fp */
    cpu->write_word(sp + 72, fp);  /* 0x801906FC: 0xAFBE0048 */
    psx_icache_fetch(cpu, 0x80190700u);
    psx_cyc_step(cpu, 0x20800000u);  /* mask=s7|sp */
    cpu->write_word(sp + 68, s7);  /* 0x80190700: 0xAFB70044 */
    psx_cyc_step(cpu, 0x20400000u);  /* mask=s6|sp */
    cpu->write_word(sp + 64, s6);  /* 0x80190704: 0xAFB60040 */
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 60, s5);  /* 0x80190708: 0xAFB5003C */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 56, s4);  /* 0x8019070C: 0xAFB40038 */
    psx_icache_fetch(cpu, 0x80190710u);
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 52, s3);  /* 0x80190710: 0xAFB30034 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 48, s2);  /* 0x80190714: 0xAFB20030 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 44, s1);  /* 0x80190718: 0xAFB1002C */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 40, s0);  /* 0x8019071C: 0xAFB00028 */
    psx_icache_fetch(cpu, 0x80190720u);
    psx_cyc_step(cpu, 0x20000001u);  /* mask=sp */
    cpu->write_word(sp + 20, zero);  /* 0x80190720: 0xAFA00014 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    int idx_neg = ((int32_t)a0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000040u);  /* mask=a2|sp */
    cpu->write_word(sp + 36, a2);  /* 0x80190728: 0xAFA60024 */
    if (idx_neg) {
        psx_check_interrupts_at(cpu, 0x80190744u);
        goto block_80190744;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019072Cu);
    }

    /* a0 >= 0 path: bounds-check a0 < *0x801B78C0 -> 77C else 744 (negative/foreign path). */
block_8019072C:
    psx_icache_fetch(cpu, 0x8019072Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801B0000u;  /* 0x801B0000 */  /* 0x8019072C: 0x3C02801B */
    psx_icache_fetch(cpu, 0x80190730u);
    v0 = psx_cyc_load_word(cpu, v0 + 30912, 2, 0x4u);  /* 0x80190730: 0x8C4278C0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190734: 0x00000000 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = (int32_t)a0 < (int32_t)v0;  /* 0x80190738: 0x0082102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int idx_in_range = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190740u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 1;  /* 0x80190740: 0x00041040 */
    if (idx_in_range) {
        psx_check_interrupts_at(cpu, 0x8019077Cu);
        goto block_8019077C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190744u);
    }

    /* a0 < 0 or out-of-range: a0 = *0x801B78C4 (alt index); if entry[0x801B7764 + a0*48] == 0 -> v0=0 epilogue. */
block_80190744:
    psx_icache_fetch(cpu, 0x80190744u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190744: 0x3C04801B */
    a0 = psx_cyc_load_word(cpu, a0 + 30916, 4, 0x10u);  /* 0x80190748: 0x8C8478C4  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019074C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80190750u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 1;  /* 0x80190750: 0x00041040 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 += a0;  /* 0x80190754: 0x00441021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 4;  /* 0x80190758: 0x00021100 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801B0000u;  /* 0x801B0000 */  /* 0x8019075C: 0x3C01801B */
    psx_icache_fetch(cpu, 0x80190760u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x80190760: 0x00220821 */
    v0 = psx_cyc_load_word(cpu, at + 30564, 2, 0x2u);  /* 0x80190764: 0x8C227764  mask=at */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190768: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int win_valid = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190770u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 1;  /* 0x80190770: 0x00041040 */
    if (win_valid) {
        psx_check_interrupts_at(cpu, 0x8019077Cu);
        goto block_8019077C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190774u);
    }

    /* Window slot invalid: v0 = 0 -> epilogue 9D4. */
block_80190774:
    psx_icache_fetch(cpu, 0x80190774u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80190778: 0x00001021 */
    psx_check_interrupts_at(cpu, 0x801909D4u);
    goto block_801909D4;  /* j */

    /* Window found: s3 = 0x801B7740 + (a0*3)<<4 (48-byte win rec); load dims/colors; rs_jal 0x80194040 setup -> 7D0. */
block_8019077C:
    psx_icache_fetch(cpu, 0x8019077Cu);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 += a0;  /* 0x8019077C: 0x00441021 */
    psx_icache_fetch(cpu, 0x80190780u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 4;  /* 0x80190780: 0x00021100 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190784: 0x3C03801B */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 30528;  /* 0x80190788: 0x24637740 */
    psx_cyc_step(cpu, 0x8000Cu);  /* mask=v0|v1|s3 */
    s3 = v0 + v1;  /* 0x8019078C: 0x00439821 */
    psx_icache_fetch(cpu, 0x80190790u);
    psx_cyc_step(cpu, 0x80040u);  /* mask=a2|s3 */
    a2 = s3 + 16;  /* 0x80190790: 0x26660010 */
    psx_cyc_step(cpu, 0x20000040u);  /* mask=a2|sp */
    cpu->write_word(sp + 16, a2);  /* 0x80190794: 0xAFA60010 */
    a0 = psx_cyc_load_word(cpu, sp + 16, 4, 0x20000000u);  /* 0x80190798: 0x8FA40010  mask=sp */
    s0 = psx_cyc_load_word(cpu, s3 + 36, 16, 0x80000u);  /* 0x8019079C: 0x8E700024  mask=s3 */
    psx_icache_fetch(cpu, 0x801907A0u);
    fp = psx_cyc_load_word(cpu, s3 + 28, 30, 0x80000u);  /* 0x801907A0: 0x8E7E001C  mask=s3 */
    s1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s3 + 8, 17, 0x80000u);  /* 0x801907A4: 0x86710008  mask=s3 */
    s5 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s3 + 10, 21, 0x80000u);  /* 0x801907A8: 0x8675000A  mask=s3 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s3 + 12, 2, 0x80000u);  /* 0x801907AC: 0x8662000C  mask=s3 */
    psx_icache_fetch(cpu, 0x801907B0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s3 + 14, 3, 0x80000u);  /* 0x801907B0: 0x8663000E  mask=s3 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801907B4: 0x00000000 */
    psx_cyc_step(cpu, 0x200008u);  /* mask=v1|s5 */
    v1 = s5 + v1;  /* 0x801907B8: 0x02A31821 */
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_word(sp + 24, v1);  /* 0x801907BC: 0xAFA30018 */
    psx_icache_fetch(cpu, 0x801907C0u);
    s2 = psx_cyc_load_word(cpu, s3 + 32, 18, 0x80000u);  /* 0x801907C0: 0x8E720020  mask=s3 */
    s6 = psx_cyc_load_word(cpu, s3 + 44, 22, 0x80000u);  /* 0x801907C4: 0x8E76002C  mask=s3 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801907D0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x820004u);  /* mask=v0|s1|s7 */
    s7 = s1 + v0;  /* 0x801907CC: 0x0222B821 */
    psx_check_interrupts_at(cpu, 0x80194040u);
    rs_jal(0x80194040u, 0x801907D0u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801907D0u);
    goto block_801907D0;

    /* -> char-loop dispatch 964. */
block_801907D0:
    psx_icache_fetch(cpu, 0x801907D0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801907D4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80190964u);
    goto block_80190964;  /* j */

    /* Char loop head: fp (lines left) == 0 -> tail 974. */
block_801907D8:
    psx_icache_fetch(cpu, 0x801907D8u);
    psx_cyc_step(cpu, 0x40000001u);  /* mask=fp */
    int lines_done = (fp == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 24;  /* 0x801907DC: 0x00031600 */
    if (lines_done) {
        psx_check_interrupts_at(cpu, 0x80190974u);
        goto block_80190974;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801907E0u);
    }

    /* v1 = sext(char byte); == 32 (space) -> 908 (advance 8, no glyph). */
block_801907E0:
    psx_icache_fetch(cpu, 0x801907E0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v0 >> 24;  /* 0x801907E0: 0x00021E03 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 32;  /* 0x801907E4: 0x24020020 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ch_is_space = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x100001u);  /* mask=s4 */
    s4 = zero;  /* 0x801907EC: 0x0000A021 */
    if (ch_is_space) {
        psx_check_interrupts_at(cpu, 0x80190908u);
        goto block_80190908;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801907F0u);
    }

    /* char >= 33 -> 7FC small-char checks; else 814. */
block_801907F0:
    psx_icache_fetch(cpu, 0x801907F0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 < 33;  /* 0x801907F0: 0x28620021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ch_ge_33 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 9;  /* 0x801907F8: 0x24020009 */
    if (ch_ge_33) {
        psx_check_interrupts_at(cpu, 0x80190814u);
        goto block_80190814;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801907FCu);
    }

    /* char == 9 (tab) -> 874 (s1 += 32). */
block_801907FC:
    psx_icache_fetch(cpu, 0x801907FCu);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ch_is_tab = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190800u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 10;  /* 0x80190800: 0x2402000A */
    if (ch_is_tab) {
        psx_check_interrupts_at(cpu, 0x80190874u);
        goto block_80190874;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190804u);
    }

    /* char == 10 (LF) -> 920 set s4=1 (line-start flag). */
block_80190804:
    psx_icache_fetch(cpu, 0x80190804u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ch_is_lf = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190808: 0x00000000 */
    if (ch_is_lf) {
        psx_check_interrupts_at(cpu, 0x80190920u);
        goto block_80190920;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019080Cu);
    }

    /* other control char -> 87C. */
block_8019080C:
    psx_icache_fetch(cpu, 0x8019080Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190810u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190810: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019087Cu);
    goto block_8019087C;  /* j */

    /* char > 32 path: != 126 (~) -> 87C glyph; == 126 -> 820 numeric color parse. */
block_80190814:
    psx_icache_fetch(cpu, 0x80190814u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 126;  /* 0x80190814: 0x2402007E */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ch_ne_tilde = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 99;  /* 0x8019081C: 0x24020063 */
    if (ch_ne_tilde) {
        psx_check_interrupts_at(cpu, 0x8019087Cu);
        goto block_8019087C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190820u);
    }

    /* After ~: expect "c" marker else 924; parse 3 digits -> RGB bytes into sp+28/32/36. */
block_80190820:
    psx_icache_fetch(cpu, 0x80190820u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x80190820: 0x26100001 */
    v1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x80190824: 0x82030000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190828: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ch_ne_c = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190830u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190830: 0x00000000 */
    if (ch_ne_c) {
        psx_check_interrupts_at(cpu, 0x80190924u);
        goto block_80190924;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190834u);
    }

    /* ~cNNN: read 3 digit bytes, (d-48)<<4 -> stack color slots -> 924. */
block_80190834:
    psx_icache_fetch(cpu, 0x80190834u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x80190834: 0x26100001 */
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80190838: 0x82020000  mask=s0 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x8019083C: 0x26100001 */
    psx_icache_fetch(cpu, 0x80190840u);
    v1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x80190840: 0x82030000  mask=s0 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x80190844: 0x26100001 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 48;  /* 0x80190848: 0x2442FFD0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 4;  /* 0x8019084C: 0x00021100 */
    psx_icache_fetch(cpu, 0x80190850u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 -= 48;  /* 0x80190850: 0x2463FFD0 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 28, v0);  /* 0x80190854: 0xAFA2001C */
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80190858: 0x82020000  mask=s0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 4;  /* 0x8019085C: 0x00031900 */
    psx_icache_fetch(cpu, 0x80190860u);
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_word(sp + 32, v1);  /* 0x80190860: 0xAFA30020 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 48;  /* 0x80190864: 0x2442FFD0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 4;  /* 0x80190868: 0x00021100 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190870u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 36, v0);  /* 0x80190870: 0xAFA20024 */
    psx_check_interrupts_at(cpu, 0x80190924u);
    goto block_80190924;  /* j */

    /* tab: s1 += 32 -> 90C loop test. */
block_80190874:
    psx_icache_fetch(cpu, 0x80190874u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 += 32;  /* 0x80190878: 0x26310020 */
    psx_check_interrupts_at(cpu, 0x8019090Cu);
    goto block_8019090C;  /* j */

    /* Glyph path: c-97 < 26 (a-z) -> 894 (c-64) else 8A0 (c-32) case-fold to glyph idx. */
block_8019087C:
    psx_icache_fetch(cpu, 0x8019087Cu);
    v1 = psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x8019087C: 0x92030000  mask=s0 */
    psx_icache_fetch(cpu, 0x80190880u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190880: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 + -97;  /* 0x80190884: 0x2462FF9F */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)26;  /* 0x80190888: 0x2C42001A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ch_is_lower = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190890u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 24;  /* 0x80190890: 0x00031600 */
    if (ch_is_lower) {
        psx_check_interrupts_at(cpu, 0x801908A0u);
        goto block_801908A0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190894u);
    }

    /* lowercase: v1 = c - 64 -> 8A8. */
block_80190894:
    psx_icache_fetch(cpu, 0x80190894u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 >> 24;  /* 0x80190894: 0x00021603 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 + -64;  /* 0x8019089C: 0x2443FFC0 */
    psx_check_interrupts_at(cpu, 0x801908A8u);
    goto block_801908A8;  /* j */

    /* non-lowercase: v1 = c - 32 -> 8A8. */
block_801908A0:
    psx_icache_fetch(cpu, 0x801908A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 >> 24;  /* 0x801908A0: 0x00021603 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 + -32;  /* 0x801908A4: 0x2443FFE0 */
    /* fall through to block_801908A8 */

    /* Round negative glyph idx up (+15) for >>4 -> 8B4. */
block_801908A8:
    psx_icache_fetch(cpu, 0x801908A8u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int idx_ge_0 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xDu);  /* mask=v0|v1 */
    v0 = v1;  /* 0x801908AC: 0x00601021 */
    if (idx_ge_0) {
        psx_check_interrupts_at(cpu, 0x801908B4u);
        goto block_801908B4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801908B0u);
    }

    /* idx < 0: v0 = v1 + 15 -> 8B4. */
block_801908B0:
    psx_icache_fetch(cpu, 0x801908B0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 + 15;  /* 0x801908B0: 0x2462000F */
    /* fall through to block_801908B4 */

    /* Emit glyph: cell = idx>>4; bytes -> s2+0xC/0xD; s2+8/0xA = s1/s5; RGB bytes -> s2+4/5/6; rs_jal 0x80194000 emit; s2 += 16. */
block_801908B4:
    psx_icache_fetch(cpu, 0x801908B4u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 = (int32_t)v0 >> 4;  /* 0x801908B4: 0x00022103 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 4;  /* 0x801908B8: 0x00041100 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 - v0;  /* 0x801908BC: 0x00621023 */
    psx_icache_fetch(cpu, 0x801908C0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801908C0: 0x000210C0 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    cpu->write_byte(s2 + 12, (uint8_t)v0);  /* 0x801908C4: 0xA242000C */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 3;  /* 0x801908C8: 0x000410C0 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    cpu->write_byte(s2 + 13, (uint8_t)v0);  /* 0x801908CC: 0xA242000D */
    psx_icache_fetch(cpu, 0x801908D0u);
    psx_cyc_step(cpu, 0x60000u);  /* mask=s1|s2 */
    cpu->write_half(s2 + 8, (uint16_t)s1);  /* 0x801908D0: 0xA6510008 */
    psx_cyc_step(cpu, 0x240000u);  /* mask=s2|s5 */
    cpu->write_half(s2 + 10, (uint16_t)s5);  /* 0x801908D4: 0xA655000A */
    a2 = psx_cyc_load_byte(cpu, sp + 28, 6, 0x20000000u);  /* 0x801908D8: 0x93A6001C  mask=sp */
    psx_cyc_step(cpu, 0x40021u);  /* mask=a1|s2 */
    a1 = s2;  /* 0x801908DC: 0x02402821 */
    psx_icache_fetch(cpu, 0x801908E0u);
    psx_cyc_step(cpu, 0x40040u);  /* mask=a2|s2 */
    cpu->write_byte(s2 + 4, (uint8_t)a2);  /* 0x801908E0: 0xA2460004 */
    a2 = psx_cyc_load_byte(cpu, sp + 32, 6, 0x20000000u);  /* 0x801908E4: 0x93A60020  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801908E8: 0x00000000 */
    psx_cyc_step(cpu, 0x40040u);  /* mask=a2|s2 */
    cpu->write_byte(s2 + 5, (uint8_t)a2);  /* 0x801908EC: 0xA2460005 */
    psx_icache_fetch(cpu, 0x801908F0u);
    a2 = psx_cyc_load_byte(cpu, sp + 36, 6, 0x20000000u);  /* 0x801908F0: 0x93A60024  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801908F4: 0x00000000 */
    psx_cyc_step(cpu, 0x40040u);  /* mask=a2|s2 */
    cpu->write_byte(s2 + 6, (uint8_t)a2);  /* 0x801908F8: 0xA2460006 */
    a0 = psx_cyc_load_word(cpu, sp + 16, 4, 0x20000000u);  /* 0x801908FC: 0x8FA40010  mask=sp */
    psx_icache_fetch(cpu, 0x80190900u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80190908u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 += 16;  /* 0x80190904: 0x26520010 */
    psx_check_interrupts_at(cpu, 0x80194000u);
    rs_jal(0x80194000u, 0x80190908u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80190908u);
    goto block_80190908;

    /* space: s1 += 8 -> 90C. */
block_80190908:
    psx_icache_fetch(cpu, 0x80190908u);
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 += 8;  /* 0x80190908: 0x26310008 */
    /* fall through to block_8019090C */

    /* s1 < s7 (line end) -> 924 advance; else check s6. */
block_8019090C:
    psx_icache_fetch(cpu, 0x8019090Cu);
    psx_cyc_step(cpu, 0x820004u);  /* mask=v0|s1|s7 */
    v0 = (int32_t)s1 < (int32_t)s7;  /* 0x8019090C: 0x0237102A */
    psx_icache_fetch(cpu, 0x80190910u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_chars = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190914: 0x00000000 */
    if (more_chars) {
        psx_check_interrupts_at(cpu, 0x80190924u);
        goto block_80190924;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190918u);
    }

    /* s6 != 0 -> 924; else 920 s4 = 1. */
block_80190918:
    psx_icache_fetch(cpu, 0x80190918u);
    psx_cyc_step(cpu, 0x400001u);  /* mask=s6 */
    int s6_ne_0 = (s6 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019091C: 0x00000000 */
    if (s6_ne_0) {
        psx_check_interrupts_at(cpu, 0x80190924u);
        goto block_80190924;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190920u);
    }

    /* s4 = 1 (at line start) -> 924. */
block_80190920:
    psx_icache_fetch(cpu, 0x80190920u);
    psx_cyc_step(cpu, 0x100001u);  /* mask=s4 */
    s4 = 1;  /* 0x80190920: 0x24140001 */
    /* fall through to block_80190924 */

    /* s4 == 0 -> 95C (skip min-pos tracking); else 92C. */
block_80190924:
    psx_icache_fetch(cpu, 0x80190924u);
    psx_cyc_step(cpu, 0x100001u);  /* mask=s4 */
    int at_line_start = (s4 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190928: 0x00000000 */
    if (at_line_start) {
        psx_check_interrupts_at(cpu, 0x8019095Cu);
        goto block_8019095C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019092Cu);
    }

    /* Track min char pos: a2 = [sp+20]; a2 < s1 -> 940 store s1. */
block_8019092C:
    psx_icache_fetch(cpu, 0x8019092Cu);
    a2 = psx_cyc_load_word(cpu, sp + 20, 6, 0x20000000u);  /* 0x8019092C: 0x8FA60014  mask=sp */
    psx_icache_fetch(cpu, 0x80190930u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190930: 0x00000000 */
    psx_cyc_step(cpu, 0x20044u);  /* mask=v0|a2|s1 */
    v0 = (int32_t)a2 < (int32_t)s1;  /* 0x80190934: 0x00D1102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int s1_ge_prev = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019093C: 0x00000000 */
    if (s1_ge_prev) {
        psx_check_interrupts_at(cpu, 0x80190944u);
        goto block_80190944;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190940u);
    }

    /* [sp+20] = s1 -> 944. */
block_80190940:
    psx_icache_fetch(cpu, 0x80190940u);
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x80190940: 0xAFB10014 */
    /* fall through to block_80190944 */

    /* s5 += 8; s5 < [sp+24] (glyph budget) -> 95C loop; else -> 974 tail. */
block_80190944:
    psx_icache_fetch(cpu, 0x80190944u);
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 += 8;  /* 0x80190944: 0x26B50008 */
    a2 = psx_cyc_load_word(cpu, sp + 24, 6, 0x20000000u);  /* 0x80190948: 0x8FA60018  mask=sp */
    s1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s3 + 8, 17, 0x80000u);  /* 0x8019094C: 0x86710008  mask=s3 */
    psx_icache_fetch(cpu, 0x80190950u);
    psx_cyc_step(cpu, 0x200044u);  /* mask=v0|a2|s5 */
    v0 = (int32_t)s5 < (int32_t)a2;  /* 0x80190950: 0x02A6102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_glyphs = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190958: 0x00000000 */
    if (more_glyphs) {
        psx_check_interrupts_at(cpu, 0x80190974u);
        goto block_80190974;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019095Cu);
    }

    /* Advance: s0++, fp-- -> 964 char loop. */
block_8019095C:
    psx_icache_fetch(cpu, 0x8019095Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x8019095C: 0x26100001 */
    psx_icache_fetch(cpu, 0x80190960u);
    psx_cyc_step(cpu, 0x40000000u);  /* mask=fp */
    fp--;  /* 0x80190960: 0x27DEFFFF */
    /* fall through to block_80190964 */

    /* Fetch next bytes [s0]/[s0]; v0 != 0 -> 7D8 char dispatch. */
block_80190964:
    psx_icache_fetch(cpu, 0x80190964u);
    v0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80190964: 0x82020000  mask=s0 */
    v1 = psx_cyc_load_byte(cpu, s0, 3, 0x10000u);  /* 0x80190968: 0x92030000  mask=s0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ch_cont = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190970u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190970: 0x00000000 */
    if (ch_cont) {
        psx_check_interrupts_at(cpu, 0x801907D8u);
        goto block_801907D8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190974u);
    }

    /* Tail: byte [s3+7] == 0 -> 9B8 finalize; else 984. */
block_80190974:
    psx_icache_fetch(cpu, 0x80190974u);
    v0 = psx_cyc_load_byte(cpu, s3 + 7, 2, 0x80000u);  /* 0x80190974: 0x92620007  mask=s3 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190978: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190980u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190980: 0x00000000 */
    if (flag7_is_0) {
        psx_check_interrupts_at(cpu, 0x801909B8u);
        goto block_801909B8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190984u);
    }

    /* flag set: rs_jal 0x80194000 (flush) -> 990. */
block_80190984:
    psx_icache_fetch(cpu, 0x80190984u);
    a0 = psx_cyc_load_word(cpu, sp + 16, 4, 0x20000000u);  /* 0x80190984: 0x8FA40010  mask=sp */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80190990u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80021u);  /* mask=a1|s3 */
    a1 = s3;  /* 0x8019098C: 0x02602821 */
    psx_check_interrupts_at(cpu, 0x80194000u);
    rs_jal(0x80194000u, 0x80190990u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80190990u);
    goto block_80190990;

    /* s6 == 0 -> 9B8; else 998 fixup h12/h14 from saved pos. */
block_80190990:
    psx_icache_fetch(cpu, 0x80190990u);
    psx_cyc_step(cpu, 0x400001u);  /* mask=s6 */
    int s6_is_0 = (s6 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190994: 0x00000000 */
    if (s6_is_0) {
        psx_check_interrupts_at(cpu, 0x801909B8u);
        goto block_801909B8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190998u);
    }

    /* Recompute win h12 = [sp+20] - h08, h14 = s5 - (h0A - 8) -> 9B8. */
block_80190998:
    psx_icache_fetch(cpu, 0x80190998u);
    v0 = psx_cyc_load_half(cpu, s3 + 8, 2, 0x80000u);  /* 0x80190998: 0x96620008  mask=s3 */
    a2 = psx_cyc_load_word(cpu, sp + 20, 6, 0x20000000u);  /* 0x8019099C: 0x8FA60014  mask=sp */
    psx_icache_fetch(cpu, 0x801909A0u);
    v1 = psx_cyc_load_half(cpu, s3 + 10, 3, 0x80000u);  /* 0x801909A0: 0x9663000A  mask=s3 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    v0 = a2 - v0;  /* 0x801909A4: 0x00C21023 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 -= 8;  /* 0x801909A8: 0x2463FFF8 */
    psx_cyc_step(cpu, 0x200008u);  /* mask=v1|s5 */
    v1 = s5 - v1;  /* 0x801909AC: 0x02A31823 */
    psx_icache_fetch(cpu, 0x801909B0u);
    psx_cyc_step(cpu, 0x80004u);  /* mask=v0|s3 */
    cpu->write_half(s3 + 12, (uint16_t)v0);  /* 0x801909B0: 0xA662000C */
    psx_cyc_step(cpu, 0x80008u);  /* mask=v1|s3 */
    cpu->write_half(s3 + 14, (uint16_t)v1);  /* 0x801909B4: 0xA663000E */
    /* fall through to block_801909B8 */

    /* rs_jal 0x80191770 finalize window -> 9C4. */
block_801909B8:
    psx_icache_fetch(cpu, 0x801909B8u);
    a0 = psx_cyc_load_word(cpu, sp + 16, 4, 0x20000000u);  /* 0x801909B8: 0x8FA40010  mask=sp */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801909C4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801909C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801909C0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80191770u);
    rs_jal(0x80191770u, 0x801909C4u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801909C4u);
    goto block_801909C4;

    /* Clear win+0x28 = 0 and *([s3+0x24]) = 0 -> 9D4 epilogue. */
block_801909C4:
    psx_icache_fetch(cpu, 0x801909C4u);
    v1 = psx_cyc_load_word(cpu, s3 + 36, 3, 0x80000u);  /* 0x801909C4: 0x8E630024  mask=s3 */
    v0 = psx_cyc_load_word(cpu, sp + 16, 2, 0x20000000u);  /* 0x801909C8: 0x8FA20010  mask=sp */
    psx_cyc_step(cpu, 0x80001u);  /* mask=s3 */
    cpu->write_word(s3 + 40, zero);  /* 0x801909CC: 0xAE600028 */
    psx_icache_fetch(cpu, 0x801909D0u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_byte(v1, (uint8_t)zero);  /* 0x801909D0: 0xA0600000 */
    /* fall through to block_801909D4 */

    /* Epilogue: restore ra/fp/s0-s7, sp += 80, jr $ra. */
block_801909D4:
    psx_icache_fetch(cpu, 0x801909D4u);
    ra = psx_cyc_load_word(cpu, sp + 76, 31, 0x20000000u);  /* 0x801909D4: 0x8FBF004C  mask=sp */
    fp = psx_cyc_load_word(cpu, sp + 72, 30, 0x20000000u);  /* 0x801909D8: 0x8FBE0048  mask=sp */
    s7 = psx_cyc_load_word(cpu, sp + 68, 23, 0x20000000u);  /* 0x801909DC: 0x8FB70044  mask=sp */
    psx_icache_fetch(cpu, 0x801909E0u);
    s6 = psx_cyc_load_word(cpu, sp + 64, 22, 0x20000000u);  /* 0x801909E0: 0x8FB60040  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 60, 21, 0x20000000u);  /* 0x801909E4: 0x8FB5003C  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 56, 20, 0x20000000u);  /* 0x801909E8: 0x8FB40038  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 52, 19, 0x20000000u);  /* 0x801909EC: 0x8FB30034  mask=sp */
    psx_icache_fetch(cpu, 0x801909F0u);
    s2 = psx_cyc_load_word(cpu, sp + 48, 18, 0x20000000u);  /* 0x801909F0: 0x8FB20030  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 44, 17, 0x20000000u);  /* 0x801909F4: 0x8FB1002C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 40, 16, 0x20000000u);  /* 0x801909F8: 0x8FB00028  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801909FC = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190A00u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 80;  /* 0x80190A00: 0x27BD0050 */
    psx_check_interrupts_at(cpu, jt_801909FC);
    cpu->pc = jt_801909FC; return;  /* CPS: jr $ra */
}

/* ======== text_format_run (guest 0x80190A14) ========
 * Text-format interpreter — walks a format string, measures glyph runs
 * (text_format_measure_string / width-check / copy-byte CPS pieces in
 * gfx_gpu_d01.c resume into this body), wraps lines and emits positioned
 * text primitives. 49 blocks / 944 bytes. CPS body: timing + IRQ hooks
 * contractual (file header). */
void text_format_run(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

/* Address: 0x80190A14, Size: 944 bytes, Blocks: 49 */

    /* Prologue sp-=568, save ra/s0-s5; a0 = win idx -> sp+568; sp+528 = arg cursor (sp+576). */
block_80190A14:
    psx_icache_fetch(cpu, 0x80190A14u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 568;  /* 0x80190A14: 0x27BDFDC8 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    v0 = sp + 572;  /* 0x80190A18: 0x27A2023C */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 560, ra);  /* 0x80190A1C: 0xAFBF0230 */
    psx_icache_fetch(cpu, 0x80190A20u);
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 556, s5);  /* 0x80190A20: 0xAFB5022C */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 552, s4);  /* 0x80190A24: 0xAFB40228 */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 548, s3);  /* 0x80190A28: 0xAFB30224 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 544, s2);  /* 0x80190A2C: 0xAFB20220 */
    psx_icache_fetch(cpu, 0x80190A30u);
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 540, s1);  /* 0x80190A30: 0xAFB1021C */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 536, s0);  /* 0x80190A34: 0xAFB00218 */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    cpu->write_word(sp + 568, a0);  /* 0x80190A38: 0xAFA40238 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    int idx_neg = ((int32_t)a0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190A40u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190A40: 0xAFA20210 */
    if (idx_neg) {
        psx_check_interrupts_at(cpu, 0x80190A5Cu);
        goto block_80190A5C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190A44u);
    }

    /* idx >= 0: bounds-check a0 < *0x801B78C0 -> A94 (caller win rec at sp+572) else A5C table path. */
block_80190A44:
    psx_icache_fetch(cpu, 0x80190A44u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190A44: 0x3C02801B */
    v0 = psx_cyc_load_word(cpu, v0 + 30912, 2, 0x4u);  /* 0x80190A48: 0x8C4278C0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190A4C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80190A50u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = (int32_t)a0 < (int32_t)v0;  /* 0x80190A50: 0x0082102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int idx_in_range = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    v0 = sp + 576;  /* 0x80190A58: 0x27A20240 */
    if (idx_in_range) {
        psx_check_interrupts_at(cpu, 0x80190A94u);
        goto block_80190A94;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190A5Cu);
    }

    /* Resolve win rec: *0x801B78C4 *48 + 0x801B7764; entry[0] != 0 -> A9C else -1 return. */
block_80190A5C:
    psx_icache_fetch(cpu, 0x80190A5Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190A5C: 0x3C02801B */
    psx_icache_fetch(cpu, 0x80190A60u);
    v0 = psx_cyc_load_word(cpu, v0 + 30916, 2, 0x4u);  /* 0x80190A60: 0x8C4278C4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190A64: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 << 1;  /* 0x80190A68: 0x00021840 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x80190A6C: 0x00621821 */
    psx_icache_fetch(cpu, 0x80190A70u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 4;  /* 0x80190A70: 0x00031900 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190A74: 0x3C01801B */
    psx_cyc_step(cpu, 0xAu);  /* mask=at|v1 */
    at += v1;  /* 0x80190A78: 0x00230821 */
    v1 = psx_cyc_load_word(cpu, at + 30564, 3, 0x2u);  /* 0x80190A7C: 0x8C237764  mask=at */
    psx_icache_fetch(cpu, 0x80190A80u);
    psx_cyc_step(cpu, 0x80011u);  /* mask=a0|s3 */
    s3 = a0;  /* 0x80190A80: 0x00809821 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int win_valid = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 568, v0);  /* 0x80190A88: 0xAFA20238 */
    if (win_valid) {
        psx_check_interrupts_at(cpu, 0x80190A9Cu);
        goto block_80190A9C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190A8Cu);
    }

    /* Window entry empty: v0 = -1 -> DA0 epilogue. */
block_80190A8C:
    psx_icache_fetch(cpu, 0x80190A8Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190A90u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80190A90: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80190DA0u);
    goto block_80190DA0;  /* j */

    /* In-range: s3 = *sp+572 (win rec ptr); sp+528 = v0 arg cursor -> A9C. */
block_80190A94:
    psx_icache_fetch(cpu, 0x80190A94u);
    s3 = psx_cyc_load_word(cpu, sp + 572, 19, 0x20000000u);  /* 0x80190A94: 0x8FB3023C  mask=sp */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190A98: 0xAFA20210 */
    /* fall through to block_80190A9C */

    /* s1 = 0x801B7740 + winidx*48 win struct; require used(0x1C) >= cap(0x28) -> error -1 else AD4. */
block_80190A9C:
    psx_icache_fetch(cpu, 0x80190A9Cu);
    v1 = psx_cyc_load_word(cpu, sp + 568, 3, 0x20000000u);  /* 0x80190A9C: 0x8FA30238  mask=sp */
    psx_icache_fetch(cpu, 0x80190AA0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AA0: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 1;  /* 0x80190AA4: 0x00031040 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x80190AA8: 0x00431021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 4;  /* 0x80190AAC: 0x00021100 */
    psx_icache_fetch(cpu, 0x80190AB0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801B0000u;  /* 0x801B0000 */  /* 0x80190AB0: 0x3C03801B */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 30528;  /* 0x80190AB4: 0x24637740 */
    psx_cyc_step(cpu, 0x2000Cu);  /* mask=v0|v1|s1 */
    s1 = v0 + v1;  /* 0x80190AB8: 0x00438821 */
    v1 = psx_cyc_load_word(cpu, s1 + 40, 3, 0x20000u);  /* 0x80190ABC: 0x8E230028  mask=s1 */
    psx_icache_fetch(cpu, 0x80190AC0u);
    v0 = psx_cyc_load_word(cpu, s1 + 28, 2, 0x20000u);  /* 0x80190AC0: 0x8E22001C  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AC4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x80190AC8: 0x0043102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int has_room = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190AD0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AD0: 0x00000000 */
    if (has_room) {
        psx_check_interrupts_at(cpu, 0x80190A8Cu);
        goto block_80190A8C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190AD4u);
    }

    /* Read first fmt byte [s3]; NUL -> D88 terminate; else AE4 init (s4=37 pct, s5=0xCCCCCCCD). */
block_80190AD4:
    psx_icache_fetch(cpu, 0x80190AD4u);
    a0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s3, 4, 0x80000u);  /* 0x80190AD4: 0x82640000  mask=s3 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AD8: 0x00000000 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int ch_is_nul = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190AE0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AE0: 0x00000000 */
    if (ch_is_nul) {
        psx_check_interrupts_at(cpu, 0x80190D88u);
        goto block_80190D88;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190AE4u);
    }

    /* Init: s4 = 37 (pct), s5 = 0xCCCCCCCD -> AF0 char loop. */
block_80190AE4:
    psx_icache_fetch(cpu, 0x80190AE4u);
    psx_cyc_step(cpu, 0x100001u);  /* mask=s4 */
    s4 = 37;  /* 0x80190AE4: 0x24140025 */
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 = 0xCCCC0000u;  /* 0xCCCC0000 */  /* 0x80190AE8: 0x3C15CCCC */
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 |= 0xCCCD;  /* 0x80190AEC: 0x36B5CCCD */
    /* fall through to block_80190AF0 */

    /* Char loop: a0 != pct -> B0C emit literal; else AF8 skip pct and reload. */
block_80190AF0:
    psx_icache_fetch(cpu, 0x80190AF0u);
    psx_cyc_step(cpu, 0x100010u);  /* mask=a0|s4 */
    int ch_ne_pct = (a0 != s4);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190AF4: 0x00000000 */
    if (ch_ne_pct) {
        psx_check_interrupts_at(cpu, 0x80190B0Cu);
        goto block_80190B0C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190AF8u);
    }

    /* After pct: s3++, a0 = next byte; still pct -> B3C (%% escape) else B0C. */
block_80190AF8:
    psx_icache_fetch(cpu, 0x80190AF8u);
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3++;  /* 0x80190AF8: 0x26730001 */
    a0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s3, 4, 0x80000u);  /* 0x80190AFC: 0x82640000  mask=s3 */
    psx_icache_fetch(cpu, 0x80190B00u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190B00: 0x00000000 */
    psx_cyc_step(cpu, 0x100010u);  /* mask=a0|s4 */
    int ch_ne_pct_b = (a0 != s4);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    s2 = zero;  /* 0x80190B08: 0x00009021 */
    if (ch_ne_pct_b) {
        psx_check_interrupts_at(cpu, 0x80190B3Cu);
        goto block_80190B3C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190B0Cu);
    }

    /* Emit literal byte: *([s1+0x24] + [s1+0x28]) = a0; used++; overflow -> D74 next char else B34 return -1. */
block_80190B0C:
    psx_icache_fetch(cpu, 0x80190B0Cu);
    v0 = psx_cyc_load_word(cpu, s1 + 40, 2, 0x20000u);  /* 0x80190B0C: 0x8E220028  mask=s1 */
    psx_icache_fetch(cpu, 0x80190B10u);
    v1 = psx_cyc_load_word(cpu, s1 + 36, 3, 0x20000u);  /* 0x80190B10: 0x8E230024  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190B14: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x80190B18: 0x00621821 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    cpu->write_byte(v1, (uint8_t)a0);  /* 0x80190B1C: 0xA0640000 */
    psx_icache_fetch(cpu, 0x80190B20u);
    v1 = psx_cyc_load_word(cpu, s1 + 28, 3, 0x20000u);  /* 0x80190B20: 0x8E23001C  mask=s1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80190B24: 0x24420001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80190B28: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int fits = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190B30u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 40, v0);  /* 0x80190B30: 0xAE220028 */
    if (fits) {
        psx_check_interrupts_at(cpu, 0x80190D74u);
        goto block_80190D74;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190B34u);
    }

    /* Buffer overflow: v0 = -1 -> DA0. */
block_80190B34:
    psx_icache_fetch(cpu, 0x80190B34u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80190B38: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80190DA0u);
    goto block_80190DA0;  /* j */

    /* pct-pct escape: a2 = (a0==48) then B68 digit/dispatch. */
block_80190B3C:
    psx_icache_fetch(cpu, 0x80190B3Cu);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 ^ 0x0030;  /* 0x80190B3C: 0x38820030 */
    psx_icache_fetch(cpu, 0x80190B40u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)1;  /* 0x80190B40: 0x2C420001 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x45u);  /* mask=v0|a2 */
    a2 = v0;  /* 0x80190B48: 0x00403021 */
    psx_check_interrupts_at(cpu, 0x80190B68u);
    goto block_80190B68;  /* j */

    /* Width-accumulate: s2 = s2*10 + (a0-48); s3++, a0 = next -> B68. */
block_80190B4C:
    psx_icache_fetch(cpu, 0x80190B4Cu);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 += s2;  /* 0x80190B4C: 0x00521021 */
    psx_icache_fetch(cpu, 0x80190B50u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 1;  /* 0x80190B50: 0x00021040 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 48;  /* 0x80190B54: 0x2442FFD0 */
    psx_cyc_step(cpu, 0x40014u);  /* mask=v0|a0|s2 */
    s2 = v0 + a0;  /* 0x80190B58: 0x00449021 */
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3++;  /* 0x80190B5C: 0x26730001 */
    psx_icache_fetch(cpu, 0x80190B60u);
    a0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s3, 4, 0x80000u);  /* 0x80190B60: 0x82640000  mask=s3 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190B64: 0x00000000 */
    /* fall through to block_80190B68 */

    /* Parse loop: a0-48 < 10 -> B4C accumulate width; else B78 sign check. */
block_80190B68:
    psx_icache_fetch(cpu, 0x80190B68u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 + -48;  /* 0x80190B68: 0x2482FFD0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = v0 < (uint32_t)10;  /* 0x80190B6C: 0x2C42000A */
    psx_icache_fetch(cpu, 0x80190B70u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int is_digit = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 = s2 << 2;  /* 0x80190B74: 0x00121080 */
    if (is_digit) {
        psx_check_interrupts_at(cpu, 0x80190B4Cu);
        goto block_80190B4C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190B78u);
    }

    /* s2 (width) > 0 -> B84; else B80 force width = 1. */
block_80190B78:
    psx_icache_fetch(cpu, 0x80190B78u);
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    int num_pos = ((int32_t)s2 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = a0 + -88;  /* 0x80190B7C: 0x2483FFA8 */
    if (num_pos) {
        psx_check_interrupts_at(cpu, 0x80190B84u);
        goto block_80190B84;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190B80u);
    }

    /* width = 1 -> B84. */
block_80190B80:
    psx_icache_fetch(cpu, 0x80190B80u);
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    s2 = 1;  /* 0x80190B80: 0x24120001 */
    /* fall through to block_80190B84 */

    /* Dispatch on spec char: a0-88 < 33 -> jump table 0x80125350+idx*4; else CE4 pad/emit. */
block_80190B84:
    psx_icache_fetch(cpu, 0x80190B84u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 < (uint32_t)33;  /* 0x80190B84: 0x2C620021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int spec_out_of_range = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    s0 = sp + 528;  /* 0x80190B8C: 0x27B00210 */
    if (spec_out_of_range) {
        psx_check_interrupts_at(cpu, 0x80190CE4u);
        goto block_80190CE4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190B90u);
    }

    /* Indirect jr through spec jump table. */
block_80190B90:
    psx_icache_fetch(cpu, 0x80190B90u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x80190B90: 0x00031080 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80120000u;  /* 0x80120000 */  /* 0x80190B94: 0x3C018012 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x80190B98: 0x00220821 */
    v0 = psx_cyc_load_word(cpu, at + 21328, 2, 0x2u);  /* 0x80190B9C: 0x8C225350  mask=at */
    psx_icache_fetch(cpu, 0x80190BA0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190BA0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    uint32_t jt_80190BA4 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190BA8: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_80190BA4);
    cpu->pc = jt_80190BA4; return;  /* CPS: jr v0 */

    /* dec handler: a0 = *arg_cursor (signed); cursor += 4; >=0 -> BD0 (a2=0) else BC4 negate a0, a2=45. */
block_80190BAC:
    psx_icache_fetch(cpu, 0x80190BACu);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x80190BAC: 0x8FA20210  mask=sp */
    psx_icache_fetch(cpu, 0x80190BB0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190BB0: 0x00000000 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x80190BB4: 0x8C440000  mask=v0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 4;  /* 0x80190BB8: 0x24420004 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    int num_is_pos = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190BC0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190BC0: 0xAFA20210 */
    if (num_is_pos) {
        psx_check_interrupts_at(cpu, 0x80190BD0u);
        goto block_80190BD0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190BC4u);
    }

    /* Negative: a0 = -a0, a2 = 45 (minus) -> BD4. */
block_80190BC4:
    psx_icache_fetch(cpu, 0x80190BC4u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero - a0;  /* 0x80190BC4: 0x00042023 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = 45;  /* 0x80190BCC: 0x2406002D */
    psx_check_interrupts_at(cpu, 0x80190BD4u);
    goto block_80190BD4;  /* j */

    /* Non-negative: a2 = 0 -> BD4. */
block_80190BD0:
    psx_icache_fetch(cpu, 0x80190BD0u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = zero;  /* 0x80190BD0: 0x00003021 */
    /* fall through to block_80190BD4 */

    /* a1 = 0 digit count -> BD8. */
block_80190BD4:
    psx_icache_fetch(cpu, 0x80190BD4u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x80190BD4: 0x00002821 */
    /* fall through to block_80190BD8 */

    /* itoa loop: a0 * 0xCCCCCCCD >>35 = /10; emit remainder+48 backward into sp buf; a0 = quotient; a1++; loop while a1==0 or a0!=0. */
block_80190BD8:
    psx_icache_fetch(cpu, 0x80190BD8u);
    psx_cyc_step(cpu, 0x200010u);  /* mask=a0|s5 */
    { uint64_t result = (uint64_t)a0 * (uint64_t)s5; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_u(a0));  /* 0x80190BD8: 0x00950019 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190BDC: 0x2610FFFF */
    psx_icache_fetch(cpu, 0x80190BE0u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80190BE0: 0x24A50001 */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 = cpu->hi;
    psx_muldiv_stall(cpu);  /* 0x80190BE4: 0x00003810 */
    psx_cyc_step(cpu, 0x88u);  /* mask=v1|a3 */
    v1 = (uint32_t)a3 >> 3;  /* 0x80190BE8: 0x000718C2 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x80190BEC: 0x00031080 */
    psx_icache_fetch(cpu, 0x80190BF0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x80190BF0: 0x00431021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 1;  /* 0x80190BF4: 0x00021040 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 - v0;  /* 0x80190BF8: 0x00821023 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 48;  /* 0x80190BFC: 0x24420030 */
    psx_icache_fetch(cpu, 0x80190C00u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0, (uint8_t)v0);  /* 0x80190C00: 0xA2020000 */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    int first_digit = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x19u);  /* mask=v1|a0 */
    a0 = v1;  /* 0x80190C08: 0x00602021 */
    if (first_digit) {
        psx_check_interrupts_at(cpu, 0x80190BD8u);
        goto block_80190BD8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C0Cu);
    }

    /* a0 != 0 -> more digits BD8; else C14. */
block_80190C0C:
    psx_icache_fetch(cpu, 0x80190C0Cu);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int more_digits = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190C10u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190C10: 0x00000000 */
    if (more_digits) {
        psx_check_interrupts_at(cpu, 0x80190BD8u);
        goto block_80190BD8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C14u);
    }

    /* a2 (sign) == 0 -> CE8 skip sign byte; else C1C emit minus. */
block_80190C14:
    psx_icache_fetch(cpu, 0x80190C14u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    int no_sign = (a2 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40024u);  /* mask=v0|a1|s2 */
    v0 = (int32_t)a1 < (int32_t)s2;  /* 0x80190C18: 0x00B2102A */
    if (no_sign) {
        psx_check_interrupts_at(cpu, 0x80190CE8u);
        goto block_80190CE8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C1Cu);
    }

    /* Emit sign byte, a1++ -> CE4. */
block_80190C1C:
    psx_icache_fetch(cpu, 0x80190C1Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190C1C: 0x2610FFFF */
    psx_icache_fetch(cpu, 0x80190C20u);
    psx_cyc_step(cpu, 0x10040u);  /* mask=a2|s0 */
    cpu->write_byte(s0, (uint8_t)a2);  /* 0x80190C20: 0xA2060000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80190C28: 0x24A50001 */
    psx_check_interrupts_at(cpu, 0x80190CE4u);
    goto block_80190CE4;  /* j */

    /* hex handler: a0 = *arg_cursor; cursor += 4 -> C40. */
block_80190C2C:
    psx_icache_fetch(cpu, 0x80190C2Cu);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x80190C2C: 0x8FA20210  mask=sp */
    psx_icache_fetch(cpu, 0x80190C30u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x80190C30: 0x00002821 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x80190C34: 0x8C440000  mask=v0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 4;  /* 0x80190C38: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190C3C: 0xAFA20210 */
    /* fall through to block_80190C40 */

    /* Hex loop: s0-- buf ptr -> C44. */
block_80190C40:
    psx_icache_fetch(cpu, 0x80190C40u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190C40: 0x2610FFFF */
    /* fall through to block_80190C44 */

    /* Nibble = a0 & 0xF; a0 >>= 4; byte = *(0x801C82CC + nib) hex digit table; a1++; a1==0 -> C40 loop. */
block_80190C44:
    psx_icache_fetch(cpu, 0x80190C44u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 & 0x000F;  /* 0x80190C44: 0x3082000F */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80190C48: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -32052, 3, 0x8u);  /* 0x80190C4C: 0x8C6382CC  mask=v1 */
    psx_icache_fetch(cpu, 0x80190C50u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = (uint32_t)a0 >> 4;  /* 0x80190C50: 0x00042102 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x80190C54: 0x00621821 */
    v0 = psx_cyc_load_byte(cpu, v1, 2, 0x8u);  /* 0x80190C58: 0x90620000  mask=v1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80190C5C: 0x24A50001 */
    psx_icache_fetch(cpu, 0x80190C60u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    int first_nib = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0, (uint8_t)v0);  /* 0x80190C64: 0xA2020000 */
    if (first_nib) {
        psx_check_interrupts_at(cpu, 0x80190C40u);
        goto block_80190C40;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C68u);
    }

    /* a0 != 0 -> more nibbles C44; else C70. */
block_80190C68:
    psx_icache_fetch(cpu, 0x80190C68u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int more_nibs = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190C6C: 0x2610FFFF */
    if (more_nibs) {
        psx_check_interrupts_at(cpu, 0x80190C44u);
        goto block_80190C44;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C70u);
    }

    /* s0++ (re-wind buf); a2==0 -> CE4 no sign; else C78 check pad. */
block_80190C70:
    psx_icache_fetch(cpu, 0x80190C70u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x80190C70: 0x26100001 */
    psx_cyc_step(cpu, 0x45u);  /* mask=v0|a2 */
    v0 = a2;  /* 0x80190C74: 0x00C01021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int no_sign_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40024u);  /* mask=v0|a1|s2 */
    v0 = (int32_t)a1 < (int32_t)s2;  /* 0x80190C7C: 0x00B2102A */
    if (no_sign_b) {
        psx_check_interrupts_at(cpu, 0x80190CE4u);
        goto block_80190CE4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C80u);
    }

    /* a1 >= s2 (width) -> D28 done; else C88 pad zero loop. */
block_80190C80:
    psx_icache_fetch(cpu, 0x80190C80u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int pad_done = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 48;  /* 0x80190C84: 0x24030030 */
    if (pad_done) {
        psx_check_interrupts_at(cpu, 0x80190D28u);
        goto block_80190D28;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C88u);
    }

    /* Pad: *--s0 = 48 (zero); a1++; a1 < s2 -> C88. */
block_80190C88:
    psx_icache_fetch(cpu, 0x80190C88u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190C88: 0x2610FFFF */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80190C8C: 0x24A50001 */
    psx_icache_fetch(cpu, 0x80190C90u);
    psx_cyc_step(cpu, 0x40024u);  /* mask=v0|a1|s2 */
    v0 = (int32_t)a1 < (int32_t)s2;  /* 0x80190C90: 0x00B2102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_pad = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10008u);  /* mask=v1|s0 */
    cpu->write_byte(s0, (uint8_t)v1);  /* 0x80190C98: 0xA2030000 */
    if (more_pad) {
        psx_check_interrupts_at(cpu, 0x80190C88u);
        goto block_80190C88;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190C9Cu);
    }

    /* Pad done -> CE8. */
block_80190C9C:
    psx_icache_fetch(cpu, 0x80190C9Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190CA0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190CA0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80190CE8u);
    goto block_80190CE8;  /* j */

    /* char handler: emit *arg_cursor byte; cursor += 4 -> CE4. */
block_80190CA4:
    psx_icache_fetch(cpu, 0x80190CA4u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0--;  /* 0x80190CA4: 0x2610FFFF */
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x80190CA8: 0x8FA20210  mask=sp */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = 1;  /* 0x80190CAC: 0x24050001 */
    psx_icache_fetch(cpu, 0x80190CB0u);
    v1 = psx_cyc_load_byte(cpu, v0, 3, 0x4u);  /* 0x80190CB0: 0x90430000  mask=v0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 4;  /* 0x80190CB4: 0x24420004 */
    psx_cyc_step(cpu, 0x10008u);  /* mask=v1|s0 */
    cpu->write_byte(s0, (uint8_t)v1);  /* 0x80190CB8: 0xA2030000 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190CC0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190CC0: 0xAFA20210 */
    psx_check_interrupts_at(cpu, 0x80190CE4u);
    goto block_80190CE4;  /* j */

    /* string handler: s0 = *arg_cursor; cursor += 4; rs_jal 0x8018E510 (strlen) -> CE0. */
block_80190CC4:
    psx_icache_fetch(cpu, 0x80190CC4u);
    v0 = psx_cyc_load_word(cpu, sp + 528, 2, 0x20000000u);  /* 0x80190CC4: 0x8FA20210  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190CC8: 0x00000000 */
    s0 = psx_cyc_load_word(cpu, v0, 16, 0x4u);  /* 0x80190CCC: 0x8C500000  mask=v0 */
    psx_icache_fetch(cpu, 0x80190CD0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 4;  /* 0x80190CD0: 0x24420004 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 528, v0);  /* 0x80190CD4: 0xAFA20210 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80190CE0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x80190CDC: 0x02002021 */
    psx_check_interrupts_at(cpu, 0x8018E510u);
    rs_jal(0x8018E510u, 0x80190CE0u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80190CE0u);
    goto block_80190CE0;

    /* a1 = v0 (string len) -> CE4. */
block_80190CE0:
    psx_icache_fetch(cpu, 0x80190CE0u);
    psx_cyc_step(cpu, 0x25u);  /* mask=v0|a1 */
    a1 = v0;  /* 0x80190CE0: 0x00402821 */
    /* fall through to block_80190CE4 */

    /* Emit loop test: a1 < s2 -> CF0 emit/pad else D28. */
block_80190CE4:
    psx_icache_fetch(cpu, 0x80190CE4u);
    psx_cyc_step(cpu, 0x40024u);  /* mask=v0|a1|s2 */
    v0 = (int32_t)a1 < (int32_t)s2;  /* 0x80190CE4: 0x00B2102A */
    /* fall through to block_80190CE8 */

    /* a1 >= s2 -> D28; else CF0 emit buf byte (a0=32 pad space or digit). */
block_80190CE8:
    psx_icache_fetch(cpu, 0x80190CE8u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_emit = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 32;  /* 0x80190CEC: 0x24040020 */
    if (more_emit) {
        psx_check_interrupts_at(cpu, 0x80190D28u);
        goto block_80190D28;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190CF0u);
    }

    /* Emit byte: *([s1+0x24]+[s1+0x28]) = a0; used++; overflow -> A8C err -1; else D18. */
block_80190CF0:
    psx_icache_fetch(cpu, 0x80190CF0u);
    v0 = psx_cyc_load_word(cpu, s1 + 40, 2, 0x20000u);  /* 0x80190CF0: 0x8E220028  mask=s1 */
    v1 = psx_cyc_load_word(cpu, s1 + 36, 3, 0x20000u);  /* 0x80190CF4: 0x8E230024  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190CF8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x80190CFC: 0x00621821 */
    psx_icache_fetch(cpu, 0x80190D00u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    cpu->write_byte(v1, (uint8_t)a0);  /* 0x80190D00: 0xA0640000 */
    v1 = psx_cyc_load_word(cpu, s1 + 28, 3, 0x20000u);  /* 0x80190D04: 0x8E23001C  mask=s1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80190D08: 0x24420001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80190D0C: 0x0062182A */
    psx_icache_fetch(cpu, 0x80190D10u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int fits_b = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 40, v0);  /* 0x80190D14: 0xAE220028 */
    if (fits_b) {
        psx_check_interrupts_at(cpu, 0x80190A8Cu);
        goto block_80190A8C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D18u);
    }

    /* s2-- (pad count); a1 < s2 -> CF0 more pad spaces; else D28. */
block_80190D18:
    psx_icache_fetch(cpu, 0x80190D18u);
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2--;  /* 0x80190D18: 0x2652FFFF */
    psx_cyc_step(cpu, 0x40024u);  /* mask=v0|a1|s2 */
    v0 = (int32_t)a1 < (int32_t)s2;  /* 0x80190D1C: 0x00B2102A */
    psx_icache_fetch(cpu, 0x80190D20u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int more_pad2 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D24: 0x00000000 */
    if (more_pad2) {
        psx_check_interrupts_at(cpu, 0x80190CF0u);
        goto block_80190CF0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D28u);
    }

    /* a1-- (chars left); a1 == -1 -> D74 next fmt char. */
block_80190D28:
    psx_icache_fetch(cpu, 0x80190D28u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1--;  /* 0x80190D28: 0x24A5FFFF */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80190D2C: 0x2402FFFF */
    psx_icache_fetch(cpu, 0x80190D30u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    int count_done = (a1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D34: 0x00000000 */
    if (count_done) {
        psx_check_interrupts_at(cpu, 0x80190D74u);
        goto block_80190D74;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D38u);
    }

    /* a2 = -1 copy limit -> D3C. */
block_80190D38:
    psx_icache_fetch(cpu, 0x80190D38u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x80190D38: 0x2406FFFF */
    /* fall through to block_80190D3C */

    /* Copy loop: emit *s0++ byte into win buf; used++; overflow -> A8C; a1--; a1 != -1 -> D3C. */
block_80190D3C:
    psx_icache_fetch(cpu, 0x80190D3Cu);
    v1 = psx_cyc_load_word(cpu, s1 + 40, 3, 0x20000u);  /* 0x80190D3C: 0x8E230028  mask=s1 */
    psx_icache_fetch(cpu, 0x80190D40u);
    v0 = psx_cyc_load_word(cpu, s1 + 36, 2, 0x20000u);  /* 0x80190D40: 0x8E220024  mask=s1 */
    a0 = psx_cyc_load_byte(cpu, s0, 4, 0x10000u);  /* 0x80190D44: 0x92040000  mask=s0 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x80190D48: 0x26100001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x80190D4C: 0x00431021 */
    psx_icache_fetch(cpu, 0x80190D50u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_byte(v0, (uint8_t)a0);  /* 0x80190D50: 0xA0440000 */
    v0 = psx_cyc_load_word(cpu, s1 + 28, 2, 0x20000u);  /* 0x80190D54: 0x8E22001C  mask=s1 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x80190D58: 0x24630001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x80190D5C: 0x0043102A */
    psx_icache_fetch(cpu, 0x80190D60u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fits_c = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20008u);  /* mask=v1|s1 */
    cpu->write_word(s1 + 40, v1);  /* 0x80190D64: 0xAE230028 */
    if (fits_c) {
        psx_check_interrupts_at(cpu, 0x80190A8Cu);
        goto block_80190A8C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D68u);
    }

    /* a1 != a2(-1) -> D3C copy; else D74. */
block_80190D68:
    psx_icache_fetch(cpu, 0x80190D68u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1--;  /* 0x80190D68: 0x24A5FFFF */
    psx_cyc_step(cpu, 0x60u);  /* mask=a1|a2 */
    int more_copy = (a1 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190D70u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D70: 0x00000000 */
    if (more_copy) {
        psx_check_interrupts_at(cpu, 0x80190D3Cu);
        goto block_80190D3C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D74u);
    }

    /* Next fmt char: s3++, a0 = [s3]; != 0 -> AF0 loop. */
block_80190D74:
    psx_icache_fetch(cpu, 0x80190D74u);
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3++;  /* 0x80190D74: 0x26730001 */
    a0 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, s3, 4, 0x80000u);  /* 0x80190D78: 0x82640000  mask=s3 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D7C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80190D80u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int ch_cont = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D84: 0x00000000 */
    if (ch_cont) {
        psx_check_interrupts_at(cpu, 0x80190AF0u);
        goto block_80190AF0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80190D88u);
    }

    /* NUL terminator: *([s1+0x24]+[s1+0x28]) = 0 -> DA0. */
block_80190D88:
    psx_icache_fetch(cpu, 0x80190D88u);
    v0 = psx_cyc_load_word(cpu, s1 + 36, 2, 0x20000u);  /* 0x80190D88: 0x8E220024  mask=s1 */
    v1 = psx_cyc_load_word(cpu, s1 + 40, 3, 0x20000u);  /* 0x80190D8C: 0x8E230028  mask=s1 */
    psx_icache_fetch(cpu, 0x80190D90u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80190D90: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x80190D94: 0x00431021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80190D98: 0xA0400000 */
    v0 = psx_cyc_load_word(cpu, s1 + 40, 2, 0x20000u);  /* 0x80190D9C: 0x8E220028  mask=s1 */
    /* fall through to block_80190DA0 */

    /* Epilogue: restore ra/s0-s5, sp += 568, jr $ra (v0 = status). */
block_80190DA0:
    psx_icache_fetch(cpu, 0x80190DA0u);
    ra = psx_cyc_load_word(cpu, sp + 560, 31, 0x20000000u);  /* 0x80190DA0: 0x8FBF0230  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 556, 21, 0x20000000u);  /* 0x80190DA4: 0x8FB5022C  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 552, 20, 0x20000000u);  /* 0x80190DA8: 0x8FB40228  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 548, 19, 0x20000000u);  /* 0x80190DAC: 0x8FB30224  mask=sp */
    psx_icache_fetch(cpu, 0x80190DB0u);
    s2 = psx_cyc_load_word(cpu, sp + 544, 18, 0x20000000u);  /* 0x80190DB0: 0x8FB20220  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 540, 17, 0x20000000u);  /* 0x80190DB4: 0x8FB1021C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 536, 16, 0x20000000u);  /* 0x80190DB8: 0x8FB00218  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80190DBC = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80190DC0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 568;  /* 0x80190DC0: 0x27BD0238 */
    psx_check_interrupts_at(cpu, jt_80190DBC);
    cpu->pc = jt_80190DBC; return;  /* CPS: jr $ra */
}
/* ======== cd_result_wait_a_cps (guest 0x801968CC) ========
 * CD synchronous command-result wait (33 CPS blocks / 640 bytes).
 * a0 = wait mode (s6; 0 = retry until response, nonzero = single pass),
 * a1 = optional 8-byte result buffer guest addr (s7).
 *
 * Arms the shared busy-wait triple @0x801FC6E0/E4/E8 (deadline =
 * cd_timer_read(-1)+960, iteration counter, message ptr 0x8012582C),
 * then loops: cd_timer_read -> deadline/counter timeout check ->
 * cd_intc_busy_read -> while busy run the cd_response_process pump
 * (status bits 4->handlerA @0x801BC84C arg state@0x801BCB25 buf
 * 0x801FC6D0, bit 2->handlerB @0x801BC848 arg state@0x801BCB24 buf
 * 0x801FC6C8 — the same handler cells cd_response_pump dispatches) ->
 * when idle check the response byte @0x801BCB24: 2 or 5 = success
 * (commit 2, copy 8 bytes 0x801FC6C8 -> out_buf, return the byte),
 * else loop (mode 0) or return 0 (mode != 0). Timeout prints
 * "CD timeout"-class strings via cd_str_print + printf_forward_guest
 * then cd_cmd_state_reset and returns -1.
 *
 * Guest frame: sp-=64, saves s0-s7+fp+ra; all state in gpr[]/guest RAM.
 * 32 continuation addrs registered in clean_cps.map. */
uint32_t cd_result_wait_a_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return 0;

    /* Address: 0x801968CC, Size: 640 bytes, Blocks: 33 */
  if (cpu->pc == 0x80196908u) { cpu->pc = 0; goto b_80196908; }
  if (cpu->pc == 0x80196954u) { cpu->pc = 0; goto b_80196954; }
  if (cpu->pc == 0x801969A4u) { cpu->pc = 0; goto b_801969a4; }
  if (cpu->pc == 0x801969F0u) { cpu->pc = 0; goto b_801969f0; }
  if (cpu->pc == 0x801969F8u) { cpu->pc = 0; goto b_801969f8; }
  if (cpu->pc == 0x80196A14u) { cpu->pc = 0; goto b_80196a14; }
  if (cpu->pc == 0x80196A3Cu) { cpu->pc = 0; goto b_80196a3c; }
  if (cpu->pc == 0x80196A74u) { cpu->pc = 0; goto b_80196a74; }
  if (cpu->pc == 0x80196AA4u) { cpu->pc = 0; goto b_80196aa4; }
  if (cpu->pc == 0x8019694Cu) { cpu->pc = 0; goto b_8019694c; }
  if (cpu->pc == 0x8019696Cu) { cpu->pc = 0; goto b_8019696c; }
  if (cpu->pc == 0x80196998u) { cpu->pc = 0; goto b_80196998; }
  if (cpu->pc == 0x80196A00u) { cpu->pc = 0; goto b_80196a00; }
  if (cpu->pc == 0x80196A04u) { cpu->pc = 0; goto b_80196a04; }
  if (cpu->pc == 0x80196A0Cu) { cpu->pc = 0; goto b_80196a0c; }
  if (cpu->pc == 0x80196A1Cu) { cpu->pc = 0; goto b_80196a1c; }
  if (cpu->pc == 0x80196A34u) { cpu->pc = 0; goto b_80196a34; }
  if (cpu->pc == 0x80196A48u) { cpu->pc = 0; goto b_80196a48; }
  if (cpu->pc == 0x80196A50u) { cpu->pc = 0; goto b_80196a50; }
  if (cpu->pc == 0x80196A64u) { cpu->pc = 0; goto b_80196a64; }
  if (cpu->pc == 0x80196A78u) { cpu->pc = 0; goto b_80196a78; }
  if (cpu->pc == 0x80196A80u) { cpu->pc = 0; goto b_80196a80; }
  if (cpu->pc == 0x80196A94u) { cpu->pc = 0; goto b_80196a94; }
  if (cpu->pc == 0x80196AACu) { cpu->pc = 0; goto b_80196aac; }
  if (cpu->pc == 0x80196ABCu) { cpu->pc = 0; goto b_80196abc; }
  if (cpu->pc == 0x80196AD0u) { cpu->pc = 0; goto b_80196ad0; }
  if (cpu->pc == 0x80196AD8u) { cpu->pc = 0; goto b_80196ad8; }
  if (cpu->pc == 0x80196AF0u) { cpu->pc = 0; goto b_80196af0; }
  if (cpu->pc == 0x80196AF4u) { cpu->pc = 0; goto b_80196af4; }
  if (cpu->pc == 0x80196B0Cu) { cpu->pc = 0; goto b_80196b0c; }
  if (cpu->pc == 0x80196B14u) { cpu->pc = 0; goto b_80196b14; }
  if (cpu->pc == 0x80196B1Cu) { cpu->pc = 0; goto b_80196b1c; }

  cpu->pc = 0;
    /* Entry: frame (sp-=64); s6 = a0, s7 = a1; a0 = -1; jal cpst_8019a460 (timestamp); resume B80196908. */
    if (psx_slice_block(cpu, 0x801968CCu, 15u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801968CCu);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 64;  /* 0x801968CC: 0x27BDFFC0 */
    psx_icache_fetch(cpu, 0x801968D0u);
    psx_cyc_step(cpu, 0x20400000u);  /* mask=s6|sp */
    cpu->write_word(sp + 48, s6);  /* 0x801968D0: 0xAFB60030 */
    psx_cyc_step(cpu, 0x400011u);  /* mask=a0|s6 */
    s6 = a0;  /* 0x801968D4: 0x0080B021 */
    psx_cyc_step(cpu, 0x20800000u);  /* mask=s7|sp */
    cpu->write_word(sp + 52, s7);  /* 0x801968D8: 0xAFB70034 */
    psx_cyc_step(cpu, 0x800021u);  /* mask=a1|s7 */
    s7 = a1;  /* 0x801968DC: 0x00A0B821 */
    psx_icache_fetch(cpu, 0x801968E0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x801968E0: 0x2404FFFF */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 60, ra);  /* 0x801968E4: 0xAFBF003C */
    psx_cyc_step(cpu, 0x60000000u);  /* mask=sp|fp */
    cpu->write_word(sp + 56, fp);  /* 0x801968E8: 0xAFBE0038 */
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 44, s5);  /* 0x801968EC: 0xAFB5002C */
    psx_icache_fetch(cpu, 0x801968F0u);
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 40, s4);  /* 0x801968F0: 0xAFB40028 */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 36, s3);  /* 0x801968F4: 0xAFB30024 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 32, s2);  /* 0x801968F8: 0xAFB20020 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 28, s1);  /* 0x801968FC: 0xAFB1001C */
    psx_icache_fetch(cpu, 0x80196900u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196908u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 24, s0);  /* 0x80196904: 0xAFB00018 */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80196908:
    /* Arm the wait: fp = 0x801CC86C, s4 = 0x801CC8EC, s2 = 0x801CCB24 (s5 = s2+1), s3 = 2; *0x801fc6e0 = v0+960 (deadline), *0x801fc6e4 = 0, *0x801fc6e8 = 0x8012582C -> B8019694C. */
    if (psx_slice_block(cpu, 0x80196908u, 17u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196908u);
    psx_cyc_step(cpu, 0x40000000u);  /* mask=fp */
    fp = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196908: 0x3C1E801C */
    psx_cyc_step(cpu, 0x40000000u);  /* mask=fp */
    fp -= 14228;  /* 0x8019690C: 0x27DEC86C */
    psx_icache_fetch(cpu, 0x80196910u);
    psx_cyc_step(cpu, 0x100000u);  /* mask=s4 */
    s4 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196910: 0x3C14801C */
    psx_cyc_step(cpu, 0x100000u);  /* mask=s4 */
    s4 -= 14100;  /* 0x80196914: 0x2694C8EC */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196918: 0x3C12801C */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 -= 13532;  /* 0x8019691C: 0x2652CB24 */
    psx_icache_fetch(cpu, 0x80196920u);
    psx_cyc_step(cpu, 0x240000u);  /* mask=s2|s5 */
    s5 = s2 + 1;  /* 0x80196920: 0x26550001 */
    psx_cyc_step(cpu, 0x80001u);  /* mask=s3 */
    s3 = 2;  /* 0x80196924: 0x24130002 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 960;  /* 0x80196928: 0x244203C0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019692C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80196930u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14624, v0);  /* 0x80196930: 0xAC22C6E0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196934: 0x3C028012 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 22572;  /* 0x80196938: 0x2442582C */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019693C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80196940u);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14620, zero);  /* 0x80196940: 0xAC20C6E4 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196944: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14616, v0);  /* 0x80196948: 0xAC22C6E8 */
    /* fall through to block_8019694C */

    goto b_8019694c;

     b_8019694c:
    /* jal cpst_8019a460(a0 = -1) — sample clock; resume B80196954. */
    if (psx_slice_block(cpu, 0x8019694Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019694Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196954u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196950u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80196950: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80196954:
    /* if (*0x801fc6e0 deadline < v0 now) != 0 -> B80196998 (timeout report) else B8019696C. */
    if (psx_slice_block(cpu, 0x80196954u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196954u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196954: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14624, 3, 0x8u);  /* 0x80196958: 0x8C63C6E0  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019695C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196960u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80196960: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int deadline_passed = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196968: 0x00000000 */
    if (deadline_passed) {
        psx_check_interrupts_at(cpu, 0x80196998u);
        goto b_80196998;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019696Cu);
    }

     b_8019696c:
    /* v1 = *0x801fc6e4 poll count; *0x801fc6e4 = v1+1; if !(0x3C0000 < v1) -> B80196A00 (v0=0, proceed) else B80196998 (timeout). */
    if (psx_slice_block(cpu, 0x8019696Cu, 11u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019696Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019696C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80196970u);
    v0 = psx_cyc_load_word(cpu, v0 + -14620, 2, 0x4u);  /* 0x80196970: 0x8C42C6E4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196974: 0x00000000 */
    psx_cyc_step(cpu, 0xDu);  /* mask=v0|v1 */
    v1 = v0;  /* 0x80196978: 0x00401821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x8019697C: 0x24420001 */
    psx_icache_fetch(cpu, 0x80196980u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196980: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14620, v0);  /* 0x80196984: 0xAC22C6E4 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x003C0000u;  /* 0x003C0000 */  /* 0x80196988: 0x3C02003C */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x8019698C: 0x0043102A */
    psx_icache_fetch(cpu, 0x80196990u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_within_max = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196994: 0x00000000 */
    if (cnt_within_max) {
        psx_check_interrupts_at(cpu, 0x80196A00u);
        goto b_80196a00;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196998u);
    }

     b_80196998:
    /* Timeout: jal cd_str_print(0x801257A4); resume B801969A4. */
    if (psx_slice_block(cpu, 0x80196998u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196998u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196998: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801969A4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801969A0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22436;  /* 0x801969A0: 0x248457A4 */
    psx_check_interrupts_at(cpu, 0x80197AD0u);
    cpu->pc = 0x80197AD0u; return v0;  /* CPS jal -> cd_str_print (0x80197AD0) */

     b_801969a4:
    /* printf_forward_guest(0x801257B4, cmd bytes s2[0..1], table entries via s4/fp indexed by cmd nibbles); resume B801969F0. */
    if (psx_slice_block(cpu, 0x801969A4u, 19u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801969A4u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x801969A4: 0x92440000  mask=s2 */
    v0 = psx_cyc_load_byte(cpu, s2 + 1, 2, 0x40000u);  /* 0x801969A8: 0x92420001  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x801969AC: 0x3C058020 */
    psx_icache_fetch(cpu, 0x801969B0u);
    a1 = psx_cyc_load_word(cpu, a1 + -14616, 5, 0x20u);  /* 0x801969B0: 0x8CA5C6E8  mask=a1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801969B4: 0x00021080 */
    psx_cyc_step(cpu, 0x100004u);  /* mask=v0|s4 */
    v0 += s4;  /* 0x801969B8: 0x00541021 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 <<= 2;  /* 0x801969BC: 0x00042080 */
    psx_icache_fetch(cpu, 0x801969C0u);
    v1 = psx_cyc_load_word(cpu, v0, 3, 0x4u);  /* 0x801969C0: 0x8C430000  mask=v0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801969C4: 0x3C02801C */
    v0 = psx_cyc_load_byte(cpu, v0 + -14235, 2, 0x4u);  /* 0x801969C8: 0x9042C865  mask=v0 */
    psx_cyc_step(cpu, 0x100010u);  /* mask=a0|s4 */
    a0 += s4;  /* 0x801969CC: 0x00942021 */
    psx_icache_fetch(cpu, 0x801969D0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801969D0: 0x00021080 */
    psx_cyc_step(cpu, 0x40000004u);  /* mask=v0|fp */
    v0 += fp;  /* 0x801969D4: 0x005E1021 */
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_word(sp + 16, v1);  /* 0x801969D8: 0xAFA30010 */
    a2 = psx_cyc_load_word(cpu, v0, 6, 0x4u);  /* 0x801969DC: 0x8C460000  mask=v0 */
    psx_icache_fetch(cpu, 0x801969E0u);
    a3 = psx_cyc_load_word(cpu, a0, 7, 0x10u);  /* 0x801969E0: 0x8C870000  mask=a0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x801969E4: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801969F0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22452;  /* 0x801969EC: 0x248457B4 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_801969f0:
    /* jal cd_cmd_state_reset; resume B801969F8. */
    if (psx_slice_block(cpu, 0x801969F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801969F0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801969F8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801969F4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801972A8u);
    cpu->pc = 0x801972A8u; return v0;  /* CPS jal -> cd_cmd_state_reset (0x801972A8) */

     b_801969f8:
    /* v0 = -1 -> B80196A04 (error return). */
    if (psx_slice_block(cpu, 0x801969F8u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801969F8u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x801969FC: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80196A04u);
    goto b_80196a04;  /* j */

     b_80196a00:
    /* v0 = 0 -> B80196A04. */
    if (psx_slice_block(cpu, 0x80196A00u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A00u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80196A00: 0x00001021 */
    /* fall through to block_80196A04 */

    goto b_80196a04;

     b_80196a04:
    /* if v0 != 0 -> B80196B1C return v0 (-1) else B80196A0C. */
    if (psx_slice_block(cpu, 0x80196A04u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A04u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ret_err_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80196A08: 0x2402FFFF */
    if (ret_err_ne_0) {
        psx_check_interrupts_at(cpu, 0x80196B1Cu);
        goto b_80196b1c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A0Cu);
    }

     b_80196a0c:
    /* jal cd_intc_busy_read; resume B80196A14. */
    if (psx_slice_block(cpu, 0x80196A0Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A0Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196A14u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196A10u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A10: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A7D4u);
    cpu->pc = 0x8019A7D4u; return v0;  /* CPS jal -> cd_intc_busy_read (0x8019A7D4) */

     b_80196a14:
    /* if cd_intc_busy_read v0 == 0 -> B80196ABC (idle: harvest result) else B80196A1C. */
    if (psx_slice_block(cpu, 0x80196A14u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A14u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int intc_idle = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A18: 0x00000000 */
    if (intc_idle) {
        psx_check_interrupts_at(cpu, 0x80196ABCu);
        goto b_80196abc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A1Cu);
    }

     b_80196a1c:
    /* s1 = *(*(u32*)0x801BCB0C) & 3 (saved flag bits) -> B80196A34 poll loop. */
    if (psx_slice_block(cpu, 0x80196A1Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A1Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196A1C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80196A20u);
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x80196A20: 0x8C42CB0C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A24: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80196A28: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A2C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196A30u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    s1 = v0 & 0x0003;  /* 0x80196A30: 0x30510003 */
    /* fall through to block_80196A34 */

    goto b_80196a34;

     b_80196a34:
    /* jal cpst_80196370 (cd_response_process); resume B80196A3C. */
    if (psx_slice_block(cpu, 0x80196A34u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A34u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196A3Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A38: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196370u);
    cpu->pc = 0x80196370u; return v0;  /* CPS jal -> cpst_80196370 */

     b_80196a3c:
    /* s0 = response; if s0 == 0 -> B80196AAC (restore flag, harvest) else v0 = s0 & 4. */
    if (psx_slice_block(cpu, 0x80196A3Cu, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A3Cu);
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    s0 = v0;  /* 0x80196A3C: 0x00408021 */
    psx_icache_fetch(cpu, 0x80196A40u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int resp_is_0 = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0004;  /* 0x80196A44: 0x32020004 */
    if (resp_is_0) {
        psx_check_interrupts_at(cpu, 0x80196AACu);
        goto b_80196aac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A48u);
    }

     b_80196a48:
    /* if (s0 & 4) == 0 -> B80196A78 else B80196A50. */
    if (psx_slice_block(cpu, 0x80196A48u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A48u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_bit2_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80196A4C: 0x32020002 */
    if (resp_bit2_clear) {
        psx_check_interrupts_at(cpu, 0x80196A78u);
        goto b_80196a78;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A50u);
    }

     b_80196a50:
    /* if *0x801BC84C == 0 -> B80196A74 else B80196A64: jalr *0x801BC84C(a0 = *s5, a1 = 0x801FC6D0); resume B80196A74. */
    if (psx_slice_block(cpu, 0x80196A50u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A50u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196A50: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14260, 2, 0x4u);  /* 0x80196A54: 0x8C42C84C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A58: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb84c_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196A60u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A60: 0x00000000 */
    if (cb84c_is_0) {
        psx_check_interrupts_at(cpu, 0x80196A74u);
        goto b_80196a74;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A64u);
    }

     b_80196a64:
    if (psx_slice_block(cpu, 0x80196A64u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A64u);
    a0 = psx_cyc_load_byte(cpu, s5, 4, 0x200000u);  /* 0x80196A64: 0x92A40000  mask=s5 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196A68: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t jt_80196A6C = v0;  /* latch indirect target before delay slot */
    ra = 0x80196A74u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196A70u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14640;  /* 0x80196A70: 0x24A5C6D0 */
    psx_check_interrupts_at(cpu, jt_80196A6C);
    cpu->pc = jt_80196A6C; return v0;  /* CPS jalr */

     b_80196a74:
    /* v0 = s0 & 2 -> B80196A78. */
    if (psx_slice_block(cpu, 0x80196A74u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A74u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80196A74: 0x32020002 */
    /* fall through to block_80196A78 */

    goto b_80196a78;

     b_80196a78:
    /* if (s0 & 2) == 0 -> B80196A34 (poll response again) else B80196A80. */
    if (psx_slice_block(cpu, 0x80196A78u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A78u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_bit1_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A7C: 0x00000000 */
    if (resp_bit1_clear) {
        psx_check_interrupts_at(cpu, 0x80196A34u);
        goto b_80196a34;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A80u);
    }

     b_80196a80:
    /* if *0x801BC848 == 0 -> B80196A34 else B80196A94: jalr *0x801BC848(a0 = *s2, a1 = 0x801FC6C8); resume B80196AA4 -> poll again. */
    if (psx_slice_block(cpu, 0x80196A80u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A80u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196A80: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14264, 2, 0x4u);  /* 0x80196A84: 0x8C42C848  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A88: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb848_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196A90u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196A90: 0x00000000 */
    if (cb848_is_0) {
        psx_check_interrupts_at(cpu, 0x80196A34u);
        goto b_80196a34;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196A94u);
    }

     b_80196a94:
    if (psx_slice_block(cpu, 0x80196A94u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196A94u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x80196A94: 0x92440000  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196A98: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t jt_80196A9C = v0;  /* latch indirect target before delay slot */
    ra = 0x80196AA4u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196AA0u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14648;  /* 0x80196AA0: 0x24A5C6C8 */
    psx_check_interrupts_at(cpu, jt_80196A9C);
    cpu->pc = jt_80196A9C; return v0;  /* CPS jalr */

     b_80196aa4:
    /* j -> B80196A34 (poll response again). */
    if (psx_slice_block(cpu, 0x80196AA4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AA4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196AA8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196A34u);
    goto b_80196a34;  /* j */

     b_80196aac:
    /* *(*(u32*)0x801BCB0C) = s1 (restore saved flag bits) -> B80196ABC harvest. */
    if (psx_slice_block(cpu, 0x80196AACu, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AACu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196AAC: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80196AB0u);
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x80196AB0: 0x8C42CB0C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196AB4: 0x00000000 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_byte(v0, (uint8_t)s1);  /* 0x80196AB8: 0xA0510000 */
    /* fall through to block_80196ABC */

    goto b_80196abc;

     b_80196abc:
    /* a2 = cmd[0] (s2+0) & 0xFF; if a2 == 2 (s3) -> B80196AD8; else if a2 != 5 -> B80196B14; else B80196AD8. */
    if (psx_slice_block(cpu, 0x80196ABCu, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196ABCu);
    v0 = psx_cyc_load_byte(cpu, s2, 2, 0x40000u);  /* 0x80196ABC: 0x92420000  mask=s2 */
    psx_icache_fetch(cpu, 0x80196AC0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196AC0: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    a2 = v0 & 0x00FF;  /* 0x80196AC4: 0x304600FF */
    psx_cyc_step(cpu, 0x80040u);  /* mask=a2|s3 */
    int cmd0_eq_2 = (a2 == s3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x80196ACC: 0x24020005 */
    if (cmd0_eq_2) {
        psx_check_interrupts_at(cpu, 0x80196AD8u);
        goto b_80196ad8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196AD0u);
    }

     b_80196ad0:
    /* if a2 != 5 -> B80196B14 else B80196AD8. */
    if (psx_slice_block(cpu, 0x80196AD0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AD0u);
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    int cmd0_ne_5 = (a2 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196AD4: 0x00000000 */
    if (cmd0_ne_5) {
        psx_check_interrupts_at(cpu, 0x80196B14u);
        goto b_80196b14;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196AD8u);
    }

     b_80196ad8:
    /* cmd[0] = 2 (s3); a1 = s7 out buf; a0 = 0x801FC6C8 src; if out buf == 0 -> B80196B0C return a2 else copy 8 bytes 0x801FC6C8 -> s7 (loop B80196AF4) -> return a2. */
    if (psx_slice_block(cpu, 0x80196AD8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AD8u);
    psx_cyc_step(cpu, 0xC0000u);  /* mask=s2|s3 */
    cpu->write_byte(s2, (uint8_t)s3);  /* 0x80196AD8: 0xA2530000 */
    psx_cyc_step(cpu, 0x800021u);  /* mask=a1|s7 */
    a1 = s7;  /* 0x80196ADC: 0x02E02821 */
    psx_icache_fetch(cpu, 0x80196AE0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80196AE0: 0x3C048020 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 14648;  /* 0x80196AE4: 0x2484C6C8 */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    int outbuf_is_0 = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x80196AEC: 0x24030007 */
    if (outbuf_is_0) {
        psx_check_interrupts_at(cpu, 0x80196B0Cu);
        goto b_80196b0c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196AF0u);
    }

     b_80196af0:
    /* Copy-loop init: a3 = -1 -> B80196AF4. */
    if (psx_slice_block(cpu, 0x80196AF0u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AF0u);
    psx_cyc_step(cpu, 0x81u);  /* mask=a3 */
    a3 = -1;  /* 0x80196AF0: 0x2407FFFF */
    /* fall through to block_80196AF4 */

    goto b_80196af4;

     b_80196af4:
    /* Copy loop: *a1++ = *a0++ while --v1 != -1 (8 bytes) -> B80196B0C. */
    if (psx_slice_block(cpu, 0x80196AF4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196AF4u);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x80196AF4: 0x90820000  mask=a0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80196AF8: 0x24840001 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x80196AFC: 0x2463FFFF */
    psx_icache_fetch(cpu, 0x80196B00u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_byte(a1, (uint8_t)v0);  /* 0x80196B00: 0xA0A20000 */
    psx_cyc_step(cpu, 0x88u);  /* mask=v1|a3 */
    int cpy_c8_ne_done = (v1 != a3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80196B08: 0x24A50001 */
    if (cpy_c8_ne_done) {
        psx_check_interrupts_at(cpu, 0x80196AF4u);
        goto b_80196af4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196B0Cu);
    }

     b_80196b0c:
    /* v0 = a2 -> B80196B1C return. */
    if (psx_slice_block(cpu, 0x80196B0Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196B0Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196B10u);
    psx_cyc_step(cpu, 0x45u);  /* mask=v0|a2 */
    v0 = a2;  /* 0x80196B10: 0x00C01021 */
    psx_check_interrupts_at(cpu, 0x80196B1Cu);
    goto b_80196b1c;  /* j */

     b_80196b14:
    /* if s6 (a0 arg) == 0 -> B8019694C (restart the whole wait) else B80196B1C return 0. */
    if (psx_slice_block(cpu, 0x80196B14u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196B14u);
    psx_cyc_step(cpu, 0x400001u);  /* mask=s6 */
    int arg0_is_0 = (s6 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80196B18: 0x00001021 */
    if (arg0_is_0) {
        psx_check_interrupts_at(cpu, 0x8019694Cu);
        goto b_8019694c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196B1Cu);
    }

     b_80196b1c:
    /* Epilogue: restore ra/fp/s7..s0, sp += 64, jr ra -> return v0. */
    if (psx_slice_block(cpu, 0x80196B1Cu, 12u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196B1Cu);
    ra = psx_cyc_load_word(cpu, sp + 60, 31, 0x20000000u);  /* 0x80196B1C: 0x8FBF003C  mask=sp */
    psx_icache_fetch(cpu, 0x80196B20u);
    fp = psx_cyc_load_word(cpu, sp + 56, 30, 0x20000000u);  /* 0x80196B20: 0x8FBE0038  mask=sp */
    s7 = psx_cyc_load_word(cpu, sp + 52, 23, 0x20000000u);  /* 0x80196B24: 0x8FB70034  mask=sp */
    s6 = psx_cyc_load_word(cpu, sp + 48, 22, 0x20000000u);  /* 0x80196B28: 0x8FB60030  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 44, 21, 0x20000000u);  /* 0x80196B2C: 0x8FB5002C  mask=sp */
    psx_icache_fetch(cpu, 0x80196B30u);
    s4 = psx_cyc_load_word(cpu, sp + 40, 20, 0x20000000u);  /* 0x80196B30: 0x8FB40028  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 36, 19, 0x20000000u);  /* 0x80196B34: 0x8FB30024  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 32, 18, 0x20000000u);  /* 0x80196B38: 0x8FB20020  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 28, 17, 0x20000000u);  /* 0x80196B3C: 0x8FB1001C  mask=sp */
    psx_icache_fetch(cpu, 0x80196B40u);
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x80196B40: 0x8FB00018  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80196B44 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 64;  /* 0x80196B48: 0x27BD0040 */
    psx_check_interrupts_at(cpu, jt_80196B44);
    cpu->pc = jt_80196B44; return v0;  /* CPS: jr $ra */
}


/* ======== cd_result_wait_b_cps (guest 0x80196B4C) ========
 * CD synchronous two-slot result wait (37 CPS blocks / 712 bytes).
 * a0 = wait mode (s7; 0 = retry until a result lands, nonzero = single
 * pass), a1 = optional out_buf guest addr (s3).
 *
 * Same busy-wait triple @0x801FC6E0/E4/E8 as wait_a (deadline +960,
 * counter cap 0x3C0000, message ptr 0x80125834) and the same
 * cd_response_process pump (status bit4 -> handlerA @0x801BC84C arg
 * state@0x801BCB25 buf 0x801FC6D0, bit2 -> handlerB @0x801BC848 arg
 * state@0x801BCB24 buf 0x801FC6C8). On idle it polls TWO response
 * slots: *0x801BCB26 != 0 -> consume (write 0), copy 8 bytes
 * 0x801FC6D8 -> out_buf, return the slot byte; elif *0x801BCB25 != 0 ->
 * consume, copy 8 bytes 0x801FC6D0 -> out_buf, return the byte; else
 * mode==0 loops / mode!=0 returns 0. Timeout path identical shape to
 * wait_a (cd_str_print + printf_forward_guest + cd_cmd_state_reset,
 * return -1).
 * Guest frame sp-=64 saves s0-s7+fp+ra; 36 continuation addrs. */
uint32_t cd_result_wait_b_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return 0;

    /* Address: 0x80196B4C, Size: 712 bytes, Blocks: 37 */
  if (cpu->pc == 0x80196B88u) { cpu->pc = 0; goto b_80196b88; }
  if (cpu->pc == 0x80196BD4u) { cpu->pc = 0; goto b_80196bd4; }
  if (cpu->pc == 0x80196C24u) { cpu->pc = 0; goto b_80196c24; }
  if (cpu->pc == 0x80196C70u) { cpu->pc = 0; goto b_80196c70; }
  if (cpu->pc == 0x80196C78u) { cpu->pc = 0; goto b_80196c78; }
  if (cpu->pc == 0x80196C94u) { cpu->pc = 0; goto b_80196c94; }
  if (cpu->pc == 0x80196CBCu) { cpu->pc = 0; goto b_80196cbc; }
  if (cpu->pc == 0x80196CF4u) { cpu->pc = 0; goto b_80196cf4; }
  if (cpu->pc == 0x80196D24u) { cpu->pc = 0; goto b_80196d24; }
  if (cpu->pc == 0x80196BCCu) { cpu->pc = 0; goto b_80196bcc; }
  if (cpu->pc == 0x80196BECu) { cpu->pc = 0; goto b_80196bec; }
  if (cpu->pc == 0x80196C18u) { cpu->pc = 0; goto b_80196c18; }
  if (cpu->pc == 0x80196C80u) { cpu->pc = 0; goto b_80196c80; }
  if (cpu->pc == 0x80196C84u) { cpu->pc = 0; goto b_80196c84; }
  if (cpu->pc == 0x80196C8Cu) { cpu->pc = 0; goto b_80196c8c; }
  if (cpu->pc == 0x80196C9Cu) { cpu->pc = 0; goto b_80196c9c; }
  if (cpu->pc == 0x80196CB4u) { cpu->pc = 0; goto b_80196cb4; }
  if (cpu->pc == 0x80196CC8u) { cpu->pc = 0; goto b_80196cc8; }
  if (cpu->pc == 0x80196CD0u) { cpu->pc = 0; goto b_80196cd0; }
  if (cpu->pc == 0x80196CE4u) { cpu->pc = 0; goto b_80196ce4; }
  if (cpu->pc == 0x80196CF8u) { cpu->pc = 0; goto b_80196cf8; }
  if (cpu->pc == 0x80196D00u) { cpu->pc = 0; goto b_80196d00; }
  if (cpu->pc == 0x80196D14u) { cpu->pc = 0; goto b_80196d14; }
  if (cpu->pc == 0x80196D2Cu) { cpu->pc = 0; goto b_80196d2c; }
  if (cpu->pc == 0x80196D3Cu) { cpu->pc = 0; goto b_80196d3c; }
  if (cpu->pc == 0x80196D50u) { cpu->pc = 0; goto b_80196d50; }
  if (cpu->pc == 0x80196D64u) { cpu->pc = 0; goto b_80196d64; }
  if (cpu->pc == 0x80196D6Cu) { cpu->pc = 0; goto b_80196d6c; }
  if (cpu->pc == 0x80196D84u) { cpu->pc = 0; goto b_80196d84; }
  if (cpu->pc == 0x80196D8Cu) { cpu->pc = 0; goto b_80196d8c; }
  if (cpu->pc == 0x80196DA0u) { cpu->pc = 0; goto b_80196da0; }
  if (cpu->pc == 0x80196DB8u) { cpu->pc = 0; goto b_80196db8; }
  if (cpu->pc == 0x80196DBCu) { cpu->pc = 0; goto b_80196dbc; }
  if (cpu->pc == 0x80196DD4u) { cpu->pc = 0; goto b_80196dd4; }
  if (cpu->pc == 0x80196DDCu) { cpu->pc = 0; goto b_80196ddc; }
  if (cpu->pc == 0x80196DE4u) { cpu->pc = 0; goto b_80196de4; }

  cpu->pc = 0;
    /* Entry: frame (sp-=64, save s7/s3/ra/fp/s6/s5/s4/s2/s1/s0); s7 = a0, s3 = a1; a0 = -1; jal cpst_8019a460 (timestamp); resume B80196B88. */
    if (psx_slice_block(cpu, 0x80196B4Cu, 15u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196B4Cu);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 64;  /* 0x80196B4C: 0x27BDFFC0 */
    psx_icache_fetch(cpu, 0x80196B50u);
    psx_cyc_step(cpu, 0x20800000u);  /* mask=s7|sp */
    cpu->write_word(sp + 52, s7);  /* 0x80196B50: 0xAFB70034 */
    psx_cyc_step(cpu, 0x800011u);  /* mask=a0|s7 */
    s7 = a0;  /* 0x80196B54: 0x0080B821 */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 36, s3);  /* 0x80196B58: 0xAFB30024 */
    psx_cyc_step(cpu, 0x80021u);  /* mask=a1|s3 */
    s3 = a1;  /* 0x80196B5C: 0x00A09821 */
    psx_icache_fetch(cpu, 0x80196B60u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80196B60: 0x2404FFFF */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 60, ra);  /* 0x80196B64: 0xAFBF003C */
    psx_cyc_step(cpu, 0x60000000u);  /* mask=sp|fp */
    cpu->write_word(sp + 56, fp);  /* 0x80196B68: 0xAFBE0038 */
    psx_cyc_step(cpu, 0x20400000u);  /* mask=s6|sp */
    cpu->write_word(sp + 48, s6);  /* 0x80196B6C: 0xAFB60030 */
    psx_icache_fetch(cpu, 0x80196B70u);
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 44, s5);  /* 0x80196B70: 0xAFB5002C */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 40, s4);  /* 0x80196B74: 0xAFB40028 */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 32, s2);  /* 0x80196B78: 0xAFB20020 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 28, s1);  /* 0x80196B7C: 0xAFB1001C */
    psx_icache_fetch(cpu, 0x80196B80u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196B88u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 24, s0);  /* 0x80196B84: 0xAFB00018 */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80196b88:
    /* Arm the wait: fp = 0x801CC86C, s5 = 0x801CC8EC, s2 = 0x801CCB24 (s6 = s2+1, s4 = s2+2); *0x801fc6e0 = v0+960 (deadline), *0x801fc6e4 = 0 (poll count), *0x801fc6e8 = 0x80125834 -> B80196BCC. */
    if (psx_slice_block(cpu, 0x80196B88u, 17u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196B88u);
    psx_cyc_step(cpu, 0x40000000u);  /* mask=fp */
    fp = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196B88: 0x3C1E801C */
    psx_cyc_step(cpu, 0x40000000u);  /* mask=fp */
    fp -= 14228;  /* 0x80196B8C: 0x27DEC86C */
    psx_icache_fetch(cpu, 0x80196B90u);
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196B90: 0x3C15801C */
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 -= 14100;  /* 0x80196B94: 0x26B5C8EC */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196B98: 0x3C12801C */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 -= 13532;  /* 0x80196B9C: 0x2652CB24 */
    psx_icache_fetch(cpu, 0x80196BA0u);
    psx_cyc_step(cpu, 0x440000u);  /* mask=s2|s6 */
    s6 = s2 + 1;  /* 0x80196BA0: 0x26560001 */
    psx_cyc_step(cpu, 0x140000u);  /* mask=s2|s4 */
    s4 = s2 + 2;  /* 0x80196BA4: 0x26540002 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 960;  /* 0x80196BA8: 0x244203C0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196BAC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80196BB0u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14624, v0);  /* 0x80196BB0: 0xAC22C6E0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196BB4: 0x3C028012 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 22580;  /* 0x80196BB8: 0x24425834 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196BBC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80196BC0u);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14620, zero);  /* 0x80196BC0: 0xAC20C6E4 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196BC4: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14616, v0);  /* 0x80196BC8: 0xAC22C6E8 */
    /* fall through to block_80196BCC */

    goto b_80196bcc;

     b_80196bcc:
    /* jal cpst_8019a460(a0 = -1) — sample clock; resume B80196BD4. */
    if (psx_slice_block(cpu, 0x80196BCCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196BCCu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196BD4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196BD0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80196BD0: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80196bd4:
    /* if (*0x801fc6e0 deadline < v0 now) != 0 -> B80196C18 (timeout report) else B80196BEC. */
    if (psx_slice_block(cpu, 0x80196BD4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196BD4u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196BD4: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14624, 3, 0x8u);  /* 0x80196BD8: 0x8C63C6E0  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196BDC: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196BE0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80196BE0: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int deadline_passed = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196BE8: 0x00000000 */
    if (deadline_passed) {
        psx_check_interrupts_at(cpu, 0x80196C18u);
        goto b_80196c18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196BECu);
    }

     b_80196bec:
    /* v1 = *0x801fc6e4 poll count; *0x801fc6e4 = v1+1; if !(0x3C0000 < v1) -> B80196C80 (v0=0, proceed) else B80196C18 (timeout). */
    if (psx_slice_block(cpu, 0x80196BECu, 11u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196BECu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80196BEC: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80196BF0u);
    v0 = psx_cyc_load_word(cpu, v0 + -14620, 2, 0x4u);  /* 0x80196BF0: 0x8C42C6E4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196BF4: 0x00000000 */
    psx_cyc_step(cpu, 0xDu);  /* mask=v0|v1 */
    v1 = v0;  /* 0x80196BF8: 0x00401821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80196BFC: 0x24420001 */
    psx_icache_fetch(cpu, 0x80196C00u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196C00: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14620, v0);  /* 0x80196C04: 0xAC22C6E4 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x003C0000u;  /* 0x003C0000 */  /* 0x80196C08: 0x3C02003C */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x80196C0C: 0x0043102A */
    psx_icache_fetch(cpu, 0x80196C10u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_within_max = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196C14: 0x00000000 */
    if (cnt_within_max) {
        psx_check_interrupts_at(cpu, 0x80196C80u);
        goto b_80196c80;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196C18u);
    }

     b_80196c18:
    /* Timeout: jal cd_str_print(0x801257A4); resume B80196C24. */
    if (psx_slice_block(cpu, 0x80196C18u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C18u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196C18: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196C24u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196C20u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22436;  /* 0x80196C20: 0x248457A4 */
    psx_check_interrupts_at(cpu, 0x80197AD0u);
    cpu->pc = 0x80197AD0u; return v0;  /* CPS jal -> cd_str_print (0x80197AD0) */

     b_80196c24:
    /* printf_forward_guest(0x801257B4, cmd bytes s2[0..1], table entries via s5/fp indexed by cmd nibbles); resume B80196C70. */
    if (psx_slice_block(cpu, 0x80196C24u, 19u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C24u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x80196C24: 0x92440000  mask=s2 */
    v0 = psx_cyc_load_byte(cpu, s2 + 1, 2, 0x40000u);  /* 0x80196C28: 0x92420001  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196C2C: 0x3C058020 */
    psx_icache_fetch(cpu, 0x80196C30u);
    a1 = psx_cyc_load_word(cpu, a1 + -14616, 5, 0x20u);  /* 0x80196C30: 0x8CA5C6E8  mask=a1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80196C34: 0x00021080 */
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    v0 += s5;  /* 0x80196C38: 0x00551021 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 <<= 2;  /* 0x80196C3C: 0x00042080 */
    psx_icache_fetch(cpu, 0x80196C40u);
    v1 = psx_cyc_load_word(cpu, v0, 3, 0x4u);  /* 0x80196C40: 0x8C430000  mask=v0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196C44: 0x3C02801C */
    v0 = psx_cyc_load_byte(cpu, v0 + -14235, 2, 0x4u);  /* 0x80196C48: 0x9042C865  mask=v0 */
    psx_cyc_step(cpu, 0x200010u);  /* mask=a0|s5 */
    a0 += s5;  /* 0x80196C4C: 0x00952021 */
    psx_icache_fetch(cpu, 0x80196C50u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80196C50: 0x00021080 */
    psx_cyc_step(cpu, 0x40000004u);  /* mask=v0|fp */
    v0 += fp;  /* 0x80196C54: 0x005E1021 */
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_word(sp + 16, v1);  /* 0x80196C58: 0xAFA30010 */
    a2 = psx_cyc_load_word(cpu, v0, 6, 0x4u);  /* 0x80196C5C: 0x8C460000  mask=v0 */
    psx_icache_fetch(cpu, 0x80196C60u);
    a3 = psx_cyc_load_word(cpu, a0, 7, 0x10u);  /* 0x80196C60: 0x8C870000  mask=a0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196C64: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196C70u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22452;  /* 0x80196C6C: 0x248457B4 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80196c70:
    /* jal cd_cmd_state_reset; resume B80196C78. */
    if (psx_slice_block(cpu, 0x80196C70u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C70u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196C78u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196C74: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801972A8u);
    cpu->pc = 0x801972A8u; return v0;  /* CPS jal -> cd_cmd_state_reset (0x801972A8) */

     b_80196c78:
    /* v0 = -1 -> B80196C84 (error return). */
    if (psx_slice_block(cpu, 0x80196C78u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C78u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80196C7C: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80196C84u);
    goto b_80196c84;  /* j */

     b_80196c80:
    /* v0 = 0 -> B80196C84. */
    if (psx_slice_block(cpu, 0x80196C80u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C80u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80196C80: 0x00001021 */
    /* fall through to block_80196C84 */

    goto b_80196c84;

     b_80196c84:
    /* if v0 != 0 -> B80196DE4 return v0 (-1) else B80196C8C. */
    if (psx_slice_block(cpu, 0x80196C84u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C84u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ret_err_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80196C88: 0x2402FFFF */
    if (ret_err_ne_0) {
        psx_check_interrupts_at(cpu, 0x80196DE4u);
        goto b_80196de4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196C8Cu);
    }

     b_80196c8c:
    /* jal cd_intc_busy_read; resume B80196C94. */
    if (psx_slice_block(cpu, 0x80196C8Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C8Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196C94u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196C90u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196C90: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A7D4u);
    cpu->pc = 0x8019A7D4u; return v0;  /* CPS jal -> cd_intc_busy_read (0x8019A7D4) */

     b_80196c94:
    /* if cd_intc_busy_read v0 == 0 -> B80196D3C (idle: harvest result) else B80196C9C. */
    if (psx_slice_block(cpu, 0x80196C94u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C94u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int intc_idle = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196C98: 0x00000000 */
    if (intc_idle) {
        psx_check_interrupts_at(cpu, 0x80196D3Cu);
        goto b_80196d3c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196C9Cu);
    }

     b_80196c9c:
    /* s1 = *(*(u32*)0x801BCB0C) & 3 (saved flag bits); -> B80196CB4 poll loop. */
    if (psx_slice_block(cpu, 0x80196C9Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196C9Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196C9C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80196CA0u);
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x80196CA0: 0x8C42CB0C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CA4: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80196CA8: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CAC: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196CB0u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    s1 = v0 & 0x0003;  /* 0x80196CB0: 0x30510003 */
    /* fall through to block_80196CB4 */

    goto b_80196cb4;

     b_80196cb4:
    /* jal cpst_80196370 (cd_response_process); resume B80196CBC. */
    if (psx_slice_block(cpu, 0x80196CB4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CB4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196CBCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CB8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196370u);
    cpu->pc = 0x80196370u; return v0;  /* CPS jal -> cpst_80196370 */

     b_80196cbc:
    /* s0 = response; if s0 == 0 -> B80196D2C (restore flag, harvest); v0 = s0 & 4. */
    if (psx_slice_block(cpu, 0x80196CBCu, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CBCu);
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    s0 = v0;  /* 0x80196CBC: 0x00408021 */
    psx_icache_fetch(cpu, 0x80196CC0u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int resp_is_0 = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0004;  /* 0x80196CC4: 0x32020004 */
    if (resp_is_0) {
        psx_check_interrupts_at(cpu, 0x80196D2Cu);
        goto b_80196d2c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196CC8u);
    }

     b_80196cc8:
    /* if (s0 & 4) == 0 -> B80196CF8 else B80196CD0. */
    if (psx_slice_block(cpu, 0x80196CC8u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CC8u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_bit2_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80196CCC: 0x32020002 */
    if (resp_bit2_clear) {
        psx_check_interrupts_at(cpu, 0x80196CF8u);
        goto b_80196cf8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196CD0u);
    }

     b_80196cd0:
    /* if *0x801BC84C == 0 -> B80196CF4 else B80196CE4: jalr *0x801BC84C(a0 = *s6, a1 = 0x801FC6D0); resume B80196CF4. */
    if (psx_slice_block(cpu, 0x80196CD0u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CD0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196CD0: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14260, 2, 0x4u);  /* 0x80196CD4: 0x8C42C84C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CD8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb84c_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196CE0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CE0: 0x00000000 */
    if (cb84c_is_0) {
        psx_check_interrupts_at(cpu, 0x80196CF4u);
        goto b_80196cf4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196CE4u);
    }

     b_80196ce4:
    if (psx_slice_block(cpu, 0x80196CE4u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CE4u);
    a0 = psx_cyc_load_byte(cpu, s6, 4, 0x400000u);  /* 0x80196CE4: 0x92C40000  mask=s6 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196CE8: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t jt_80196CEC = v0;  /* latch indirect target before delay slot */
    ra = 0x80196CF4u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196CF0u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14640;  /* 0x80196CF0: 0x24A5C6D0 */
    psx_check_interrupts_at(cpu, jt_80196CEC);
    cpu->pc = jt_80196CEC; return v0;  /* CPS jalr */

     b_80196cf4:
    /* v0 = s0 & 2 -> B80196CF8. */
    if (psx_slice_block(cpu, 0x80196CF4u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CF4u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80196CF4: 0x32020002 */
    /* fall through to block_80196CF8 */

    goto b_80196cf8;

     b_80196cf8:
    /* if (s0 & 2) == 0 -> B80196CB4 (poll response again) else B80196D00. */
    if (psx_slice_block(cpu, 0x80196CF8u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196CF8u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_bit1_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196CFC: 0x00000000 */
    if (resp_bit1_clear) {
        psx_check_interrupts_at(cpu, 0x80196CB4u);
        goto b_80196cb4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196D00u);
    }

     b_80196d00:
    /* if *0x801BC848 == 0 -> B80196CB4 else B80196D14: jalr *0x801BC848(a0 = *s2, a1 = 0x801FC6C8); resume B80196D24 -> poll again. */
    if (psx_slice_block(cpu, 0x80196D00u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D00u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196D00: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14264, 2, 0x4u);  /* 0x80196D04: 0x8C42C848  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D08: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb848_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196D10u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D10: 0x00000000 */
    if (cb848_is_0) {
        psx_check_interrupts_at(cpu, 0x80196CB4u);
        goto b_80196cb4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196D14u);
    }

     b_80196d14:
    if (psx_slice_block(cpu, 0x80196D14u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D14u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x80196D14: 0x92440000  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80196D18: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t jt_80196D1C = v0;  /* latch indirect target before delay slot */
    ra = 0x80196D24u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196D20u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14648;  /* 0x80196D20: 0x24A5C6C8 */
    psx_check_interrupts_at(cpu, jt_80196D1C);
    cpu->pc = jt_80196D1C; return v0;  /* CPS jalr */

     b_80196d24:
    if (psx_slice_block(cpu, 0x80196D24u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D24u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D28: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196CB4u);
    goto b_80196cb4;  /* j */

     b_80196d2c:
    /* *(*(u32*)0x801BCB0C) = s1 (restore saved flag bits) -> B80196D3C harvest. */
    if (psx_slice_block(cpu, 0x80196D2Cu, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D2Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196D2C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80196D30u);
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x80196D30: 0x8C42CB0C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D34: 0x00000000 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_byte(v0, (uint8_t)s1);  /* 0x80196D38: 0xA0510000 */
    /* fall through to block_80196D3C */

    goto b_80196d3c;

     b_80196d3c:
    /* a2 = cmd[2] (s4-2) & 0xFF; if a2 == 0 -> B80196D8C else B80196D50. */
    if (psx_slice_block(cpu, 0x80196D3Cu, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D3Cu);
    v0 = psx_cyc_load_byte(cpu, s4, 2, 0x100000u);  /* 0x80196D3C: 0x92820000  mask=s4 */
    psx_icache_fetch(cpu, 0x80196D40u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D40: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    a2 = v0 & 0x00FF;  /* 0x80196D44: 0x304600FF */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    int cmd2_is_0 = (a2 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D4C: 0x00000000 */
    if (cmd2_is_0) {
        psx_check_interrupts_at(cpu, 0x80196D8Cu);
        goto b_80196d8c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196D50u);
    }

     b_80196d50:
    /* cmd[2] = 0; a0 = 0x801FC6D8 src; if s3 (out buf) == 0 -> B80196DD4 return a2 else copy 8 bytes 0x801FC6D8 -> s3 (loop B80196D6C) -> return a2. */
    if (psx_slice_block(cpu, 0x80196D50u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D50u);
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    cpu->write_byte(s2 + 2, (uint8_t)zero);  /* 0x80196D50: 0xA2400002 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80196D54: 0x3C048020 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 14632;  /* 0x80196D58: 0x2484C6D8 */
    psx_cyc_step(cpu, 0x80001u);  /* mask=s3 */
    int outbuf_is_0 = (s3 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196D60u);
    psx_cyc_step(cpu, 0x80021u);  /* mask=a1|s3 */
    a1 = s3;  /* 0x80196D60: 0x02602821 */
    if (outbuf_is_0) {
        psx_check_interrupts_at(cpu, 0x80196DD4u);
        goto b_80196dd4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196D64u);
    }

     b_80196d64:
    /* Copy-loop init: v1 = 7, a3 = -1 -> B80196D6C. */
    if (psx_slice_block(cpu, 0x80196D64u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D64u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x80196D64: 0x24030007 */
    psx_cyc_step(cpu, 0x81u);  /* mask=a3 */
    a3 = -1;  /* 0x80196D68: 0x2407FFFF */
    /* fall through to block_80196D6C */

    goto b_80196d6c;

     b_80196d6c:
    /* Copy loop: *a1++ = *a0++ while --v1 != -1 (8 bytes) -> B80196D84. */
    if (psx_slice_block(cpu, 0x80196D6Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D6Cu);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x80196D6C: 0x90820000  mask=a0 */
    psx_icache_fetch(cpu, 0x80196D70u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80196D70: 0x24840001 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x80196D74: 0x2463FFFF */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_byte(a1, (uint8_t)v0);  /* 0x80196D78: 0xA0A20000 */
    psx_cyc_step(cpu, 0x88u);  /* mask=v1|a3 */
    int cpy_d8_ne_done = (v1 != a3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196D80u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80196D80: 0x24A50001 */
    if (cpy_d8_ne_done) {
        psx_check_interrupts_at(cpu, 0x80196D6Cu);
        goto b_80196d6c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196D84u);
    }

     b_80196d84:
    /* v0 = a2 -> B80196DE4 return. */
    if (psx_slice_block(cpu, 0x80196D84u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D84u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x45u);  /* mask=v0|a2 */
    v0 = a2;  /* 0x80196D88: 0x00C01021 */
    psx_check_interrupts_at(cpu, 0x80196DE4u);
    goto b_80196de4;  /* j */

     b_80196d8c:
    /* a2 = cmd[1] (s4-1) & 0xFF; if a2 == 0 -> B80196DDC else B80196DA0. */
    if (psx_slice_block(cpu, 0x80196D8Cu, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196D8Cu);
    v0 = psx_cyc_load_byte(cpu, s4 + -1, 2, 0x100000u);  /* 0x80196D8C: 0x9282FFFF  mask=s4 */
    psx_icache_fetch(cpu, 0x80196D90u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D90: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    a2 = v0 & 0x00FF;  /* 0x80196D94: 0x304600FF */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    int cmd1_is_0 = (a2 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196D9C: 0x00000000 */
    if (cmd1_is_0) {
        psx_check_interrupts_at(cpu, 0x80196DDCu);
        goto b_80196ddc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196DA0u);
    }

     b_80196da0:
    /* cmd[1] = 0; a1 = s3; a0 = 0x801FC6D0; if out buf == 0 -> B80196DD4 return a2 else copy 8 bytes 0x801FC6D0 -> s3 (loop B80196DBC) -> return a2. */
    if (psx_slice_block(cpu, 0x80196DA0u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DA0u);
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    cpu->write_byte(s2 + 1, (uint8_t)zero);  /* 0x80196DA0: 0xA2400001 */
    psx_cyc_step(cpu, 0x80021u);  /* mask=a1|s3 */
    a1 = s3;  /* 0x80196DA4: 0x02602821 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80196DA8: 0x3C048020 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 14640;  /* 0x80196DAC: 0x2484C6D0 */
    psx_icache_fetch(cpu, 0x80196DB0u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    int outbuf_is_0_b = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x80196DB4: 0x24030007 */
    if (outbuf_is_0_b) {
        psx_check_interrupts_at(cpu, 0x80196DD4u);
        goto b_80196dd4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196DB8u);
    }

     b_80196db8:
    /* Copy-loop init: a3 = -1 -> B80196DBC. */
    if (psx_slice_block(cpu, 0x80196DB8u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DB8u);
    psx_cyc_step(cpu, 0x81u);  /* mask=a3 */
    a3 = -1;  /* 0x80196DB8: 0x2407FFFF */
    /* fall through to block_80196DBC */

    goto b_80196dbc;

     b_80196dbc:
    /* Copy loop: *a1++ = *a0++ while --v1 != -1 (8 bytes) -> B80196DD4. */
    if (psx_slice_block(cpu, 0x80196DBCu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DBCu);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x80196DBC: 0x90820000  mask=a0 */
    psx_icache_fetch(cpu, 0x80196DC0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80196DC0: 0x24840001 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x80196DC4: 0x2463FFFF */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_byte(a1, (uint8_t)v0);  /* 0x80196DC8: 0xA0A20000 */
    psx_cyc_step(cpu, 0x88u);  /* mask=v1|a3 */
    int cpy_d0_ne_done = (v1 != a3);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196DD0u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80196DD0: 0x24A50001 */
    if (cpy_d0_ne_done) {
        psx_check_interrupts_at(cpu, 0x80196DBCu);
        goto b_80196dbc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196DD4u);
    }

     b_80196dd4:
    /* v0 = a2 -> B80196DE4 return. */
    if (psx_slice_block(cpu, 0x80196DD4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DD4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x45u);  /* mask=v0|a2 */
    v0 = a2;  /* 0x80196DD8: 0x00C01021 */
    psx_check_interrupts_at(cpu, 0x80196DE4u);
    goto b_80196de4;  /* j */

     b_80196ddc:
    /* if s7 (a0 arg) == 0 -> B80196BCC (restart the whole wait) else B80196DE4 return 0. */
    if (psx_slice_block(cpu, 0x80196DDCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DDCu);
    psx_cyc_step(cpu, 0x800001u);  /* mask=s7 */
    int arg0_is_0 = (s7 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196DE0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80196DE0: 0x00001021 */
    if (arg0_is_0) {
        psx_check_interrupts_at(cpu, 0x80196BCCu);
        goto b_80196bcc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196DE4u);
    }

     b_80196de4:
    /* Epilogue: restore ra/fp/s7..s0, sp += 64, jr ra -> return v0. */
    if (psx_slice_block(cpu, 0x80196DE4u, 12u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196DE4u);
    ra = psx_cyc_load_word(cpu, sp + 60, 31, 0x20000000u);  /* 0x80196DE4: 0x8FBF003C  mask=sp */
    fp = psx_cyc_load_word(cpu, sp + 56, 30, 0x20000000u);  /* 0x80196DE8: 0x8FBE0038  mask=sp */
    s7 = psx_cyc_load_word(cpu, sp + 52, 23, 0x20000000u);  /* 0x80196DEC: 0x8FB70034  mask=sp */
    psx_icache_fetch(cpu, 0x80196DF0u);
    s6 = psx_cyc_load_word(cpu, sp + 48, 22, 0x20000000u);  /* 0x80196DF0: 0x8FB60030  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 44, 21, 0x20000000u);  /* 0x80196DF4: 0x8FB5002C  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 40, 20, 0x20000000u);  /* 0x80196DF8: 0x8FB40028  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 36, 19, 0x20000000u);  /* 0x80196DFC: 0x8FB30024  mask=sp */
    psx_icache_fetch(cpu, 0x80196E00u);
    s2 = psx_cyc_load_word(cpu, sp + 32, 18, 0x20000000u);  /* 0x80196E00: 0x8FB20020  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 28, 17, 0x20000000u);  /* 0x80196E04: 0x8FB1001C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x80196E08: 0x8FB00018  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80196E0C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196E10u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 64;  /* 0x80196E10: 0x27BD0040 */
    psx_check_interrupts_at(cpu, jt_80196E0C);
    cpu->pc = jt_80196E0C; return v0;  /* CPS: jr $ra */
}


/* ======== cd_read_step_cb_cps (guest 0x801985C4) ========
 * CD read-step state-machine step callback (39 CPS blocks / 628 bytes).
 * a0 = step selector (only 1 continues; other -> mark chan +20 = -1 and
 * bail), a1 = user cookie (s1, passed through to the completion cb).
 *
 * Timing-faithful port of cpst_801985c4 (cd_irq_probe.c): keeps every
 * psx_slice_block / psx_icache_fetch / psx_cyc_step / psx_cyc_load_word
 * call verbatim -- this per-sector hot path arms CD command deadlines and
 * the +1200 chan+28 polls depend on real guest-cycle accounting (the
 * stripped variant livelocked the 0x801A1Fxx queue service). Channel
 * struct base 0x801BCB80 (alt 0x801BCB88/0x801BCBA0 ring cells), flag
 * 0x801BC7B4 bit0 selects sync_wait_c vs sync_wait_b, tail jalr through
 * *0x801BC7B0 cb(a0=5|2, s1). Guest frame sp-=48 saves s0/s1/ra;
 * 38 continuation addrs. */
uint32_t cd_read_step_cb_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return 0;

    /* Address: 0x801985C4, Size: 628 bytes, Blocks: 39 */
  if (cpu->pc == 0x80198634u) { cpu->pc = 0; goto b_80198634; }
  if (cpu->pc == 0x80198640u) { cpu->pc = 0; goto b_80198640; }
  if (cpu->pc == 0x80198648u) { cpu->pc = 0; goto b_80198648; }
  if (cpu->pc == 0x80198654u) { cpu->pc = 0; goto b_80198654; }
  if (cpu->pc == 0x80198664u) { cpu->pc = 0; goto b_80198664; }
  if (cpu->pc == 0x8019866Cu) { cpu->pc = 0; goto b_8019866c; }
  if (cpu->pc == 0x80198690u) { cpu->pc = 0; goto b_80198690; }
  if (cpu->pc == 0x801986CCu) { cpu->pc = 0; goto b_801986cc; }
  if (cpu->pc == 0x801986ECu) { cpu->pc = 0; goto b_801986ec; }
  if (cpu->pc == 0x80198734u) { cpu->pc = 0; goto b_80198734; }
  if (cpu->pc == 0x80198758u) { cpu->pc = 0; goto b_80198758; }
  if (cpu->pc == 0x80198760u) { cpu->pc = 0; goto b_80198760; }
  if (cpu->pc == 0x80198794u) { cpu->pc = 0; goto b_80198794; }
  if (cpu->pc == 0x801987B8u) { cpu->pc = 0; goto b_801987b8; }
  if (cpu->pc == 0x801987DCu) { cpu->pc = 0; goto b_801987dc; }
  if (cpu->pc == 0x801987E8u) { cpu->pc = 0; goto b_801987e8; }
  if (cpu->pc == 0x801987F4u) { cpu->pc = 0; goto b_801987f4; }
  if (cpu->pc == 0x80198824u) { cpu->pc = 0; goto b_80198824; }
  if (cpu->pc == 0x801985F4u) { cpu->pc = 0; goto b_801985f4; }
  if (cpu->pc == 0x80198604u) { cpu->pc = 0; goto b_80198604; }
  if (cpu->pc == 0x80198614u) { cpu->pc = 0; goto b_80198614; }
  if (cpu->pc == 0x8019862Cu) { cpu->pc = 0; goto b_8019862c; }
  if (cpu->pc == 0x8019865Cu) { cpu->pc = 0; goto b_8019865c; }
  if (cpu->pc == 0x80198684u) { cpu->pc = 0; goto b_80198684; }
  if (cpu->pc == 0x8019869Cu) { cpu->pc = 0; goto b_8019869c; }
  if (cpu->pc == 0x801986B4u) { cpu->pc = 0; goto b_801986b4; }
  if (cpu->pc == 0x801986D4u) { cpu->pc = 0; goto b_801986d4; }
  if (cpu->pc == 0x80198728u) { cpu->pc = 0; goto b_80198728; }
  if (cpu->pc == 0x8019872Cu) { cpu->pc = 0; goto b_8019872c; }
  if (cpu->pc == 0x80198750u) { cpu->pc = 0; goto b_80198750; }
  if (cpu->pc == 0x80198778u) { cpu->pc = 0; goto b_80198778; }
  if (cpu->pc == 0x8019877Cu) { cpu->pc = 0; goto b_8019877c; }
  if (cpu->pc == 0x8019878Cu) { cpu->pc = 0; goto b_8019878c; }
  if (cpu->pc == 0x801987ACu) { cpu->pc = 0; goto b_801987ac; }
  if (cpu->pc == 0x801987D0u) { cpu->pc = 0; goto b_801987d0; }
  if (cpu->pc == 0x80198808u) { cpu->pc = 0; goto b_80198808; }
  if (cpu->pc == 0x80198818u) { cpu->pc = 0; goto b_80198818; }
  if (cpu->pc == 0x8019881Cu) { cpu->pc = 0; goto b_8019881c; }

  cpu->pc = 0;
    /* Entry: sp -= 48, save s0/s1/ra; s1 = a1; v1 = 0x801CB980 chan-state; chan = a0 & 0xFF; *(v1+52) = s1. chan != 1 -> B80198728 (state = -1, done). */
    if (psx_slice_block(cpu, 0x801985C4u, 12u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801985C4u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 48;  /* 0x801985C4: 0x27BDFFD0 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 36, s1);  /* 0x801985C8: 0xAFB10024 */
    psx_cyc_step(cpu, 0x20021u);  /* mask=a1|s1 */
    s1 = a1;  /* 0x801985CC: 0x00A08821 */
    psx_icache_fetch(cpu, 0x801985D0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801985D0: 0x3C03801C */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 -= 13440;  /* 0x801985D4: 0x2463CB80 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 &= 0x00FF;  /* 0x801985D8: 0x308400FF */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801985DC: 0x24020001 */
    psx_icache_fetch(cpu, 0x801985E0u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 40, ra);  /* 0x801985E0: 0xAFBF0028 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 32, s0);  /* 0x801985E4: 0xAFB00020 */
    psx_cyc_step(cpu, 0x20008u);  /* mask=v1|s1 */
    cpu->write_word(v1 + 52, s1);  /* 0x801985E8: 0xAC710034 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    int chan_ne_1 = (a0 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801985F0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x801985F0: 0x2402FFFF */
    if (chan_ne_1) {
        psx_check_interrupts_at(cpu, 0x80198728u);
        goto b_80198728;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801985F4u);
    }

    goto b_801985f4;
     b_801985f4:
    /* Gate: *(0x801CB994) <= 0 -> B8019872C (finish, cpst_8019a460). */
    if (psx_slice_block(cpu, 0x801985F4u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801985F4u);
    v0 = psx_cyc_load_word(cpu, v1 + 20, 2, 0x8u);  /* 0x801985F4: 0x8C620014  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801985F8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int state_nonpos = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198600u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198600: 0x00000000 */
    if (state_nonpos) {
        psx_check_interrupts_at(cpu, 0x8019872Cu);
        goto b_8019872c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198604u);
    }

    goto b_80198604;
     b_80198604:
    /* Sector-size check: *(0x801CB990) != 512 -> B8019869C. */
    if (psx_slice_block(cpu, 0x80198604u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198604u);
    v1 = psx_cyc_load_word(cpu, v1 + 16, 3, 0x8u);  /* 0x80198604: 0x8C630010  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 512;  /* 0x80198608: 0x24020200 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int sector_sz_ne_512 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198610u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198610: 0x00000000 */
    if (sector_sz_ne_512) {
        psx_check_interrupts_at(cpu, 0x8019869Cu);
        goto b_8019869c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198614u);
    }

    goto b_80198614;
     b_80198614:
    /* *0x801C7B4 bit0 set -> B8019862C else B8019865C (sync variant). a0 = sp+16 stamp buf. */
    if (psx_slice_block(cpu, 0x80198614u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198614u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198614: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14412, 2, 0x4u);  /* 0x80198618: 0x8C42C7B4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019861C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198620u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x80198620: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7b4_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 16;  /* 0x80198628: 0x27A40010 */
    if (flag7b4_clear) {
        psx_check_interrupts_at(cpu, 0x8019865Cu);
        goto b_8019865c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019862Cu);
    }

    goto b_8019862c;
     b_8019862c:
    /* jal cd_cmd_dispatch3(a0 = 0). */
    if (psx_slice_block(cpu, 0x8019862Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019862Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198634u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198630u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198630: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x801961A8u);
    cpu->pc = 0x801961A8u; return v0;  /* CPS jal -> cd_cmd_dispatch3 (0x801961A8) */

     b_80198634:
    /* jal cd_sync_wait_c(a0 = sp+16, a1 = 3). */
    if (psx_slice_block(cpu, 0x80198634u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198634u);
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 16;  /* 0x80198634: 0x27A40010 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198640u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = 3;  /* 0x8019863C: 0x24050003 */
    psx_check_interrupts_at(cpu, 0x80196188u);
    cpu->pc = 0x80196188u; return v0;  /* CPS jal -> cd_sync_wait_c (0x80196188) */

     b_80198640:
    /* jal cd_busy_wait_fwd(a0 = 0). */
    if (psx_slice_block(cpu, 0x80198640u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198640u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198648u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80198644: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x801961CCu);
    cpu->pc = 0x801961CCu; return v0;  /* CPS jal -> cd_busy_wait_fwd (0x801961CC) */

     b_80198648:
    /* jal cd_cmd_dispatch3(a0 = 0x80198838 cmd block). */
    if (psx_slice_block(cpu, 0x80198648u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198648u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x80198648: 0x3C04801A */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198654u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198650u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 30664;  /* 0x80198650: 0x24848838 */
    psx_check_interrupts_at(cpu, 0x801961A8u);
    cpu->pc = 0x801961A8u; return v0;  /* CPS jal -> cd_cmd_dispatch3 (0x801961A8) */

     b_80198654:
    /* -> B80198664. */
    if (psx_slice_block(cpu, 0x80198654u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198654u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198658: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198664u);
    goto b_80198664;  /* j */

     b_8019865c:
    /* jal cd_sync_wait_b(a0 = sp+16, a1 = 3) — alt sync path. */
    if (psx_slice_block(cpu, 0x8019865Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019865Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198664u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198660u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = 3;  /* 0x80198660: 0x24050003 */
    psx_check_interrupts_at(cpu, 0x80196168u);
    cpu->pc = 0x80196168u; return v0;  /* CPS jal -> cd_sync_wait_b (0x80196168) */

     b_80198664:
    /* jal cd_stamp_to_sector(a0 = sp+16); resume B8019866C (v0 = stamp). */
    if (psx_slice_block(cpu, 0x80198664u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198664u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019866Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 16;  /* 0x80198668: 0x27A40010 */
    psx_check_interrupts_at(cpu, 0x801962F0u);
    cpu->pc = 0x801962F0u; return v0;  /* CPS jal -> cd_stamp_to_sector (0x801962F0) */

     b_8019866c:
    /* s0 = 0x801CB9A0 session; stamp == *session -> B8019869C ok; else B80198684 diag. */
    if (psx_slice_block(cpu, 0x8019866Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019866Cu);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019866C: 0x3C10801C */
    psx_icache_fetch(cpu, 0x80198670u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13408;  /* 0x80198670: 0x2610CBA0 */
    v1 = psx_cyc_load_word(cpu, s0, 3, 0x10000u);  /* 0x80198674: 0x8E030000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198678: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int stamp_match = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198680u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198680: 0x00000000 */
    if (stamp_match) {
        psx_check_interrupts_at(cpu, 0x8019869Cu);
        goto b_8019869c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198684u);
    }

    goto b_80198684;
     b_80198684:
    /* cd_str_print(str @0x80125AC8) — stamp/session mismatch diag; resume B80198690. */
    if (psx_slice_block(cpu, 0x80198684u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198684u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80198684: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198690u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 23240;  /* 0x8019868C: 0x24845AC8 */
    psx_check_interrupts_at(cpu, 0x80197AD0u);
    cpu->pc = 0x80197AD0u; return v0;  /* CPS jal -> cd_str_print (0x80197AD0) */

     b_80198690:
    /* *(0x801CB994) = -1 (error state) -> B8019869C. */
    if (psx_slice_block(cpu, 0x80198690u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198690u);
    psx_cyc_step(cpu, 0x10008u);  /* mask=v1|s0 */
    v1 = s0 + -32;  /* 0x80198690: 0x2603FFE0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80198694: 0x2402FFFF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1 + 20, v0);  /* 0x80198698: 0xAC620014 */
    /* fall through to block_8019869C */

    goto b_8019869c;
     b_8019869c:
    /* *0x801C7B4 bit0 set -> B801986B4 (cd_sync_wait_c on 0x801CB988 pair); else B801986D4 (cd_sync_wait_b + bookkeeping). */
    if (psx_slice_block(cpu, 0x8019869Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019869Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019869C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x801986A0u);
    v0 = psx_cyc_load_word(cpu, v0 + -14412, 2, 0x4u);  /* 0x801986A0: 0x8C42C7B4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801986A4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x801986A8: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7b4_clear2 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801986B0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801986B0: 0x00000000 */
    if (flag7b4_clear2) {
        psx_check_interrupts_at(cpu, 0x801986D4u);
        goto b_801986d4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801986B4u);
    }

    goto b_801986b4;
     b_801986b4:
    /* a0 = *0x801CB988, a1 = *0x801CB990; jal cd_sync_wait_c -> B801986CC -> B8019872C. */
    if (psx_slice_block(cpu, 0x801986B4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801986B4u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801986B4: 0x3C02801C */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 13432;  /* 0x801986B8: 0x2442CB88 */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x801986BC: 0x8C440000  mask=v0 */
    psx_icache_fetch(cpu, 0x801986C0u);
    a1 = psx_cyc_load_word(cpu, v0 + 8, 5, 0x4u);  /* 0x801986C0: 0x8C450008  mask=v0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801986CCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801986C8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196188u);
    cpu->pc = 0x80196188u; return v0;  /* CPS jal -> cd_sync_wait_c (0x80196188) */

     b_801986cc:
    /* -> B8019872C. */
    if (psx_slice_block(cpu, 0x801986CCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801986CCu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801986D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801986D0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019872Cu);
    goto b_8019872c;  /* j */

     b_801986d4:
    /* s0 = 0x801CB988; a0 = *s0, a1 = *(s0+8); jal cd_sync_wait_b -> B801986EC. */
    if (psx_slice_block(cpu, 0x801986D4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801986D4u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801986D4: 0x3C10801C */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13432;  /* 0x801986D8: 0x2610CB88 */
    a0 = psx_cyc_load_word(cpu, s0, 4, 0x10000u);  /* 0x801986DC: 0x8E040000  mask=s0 */
    psx_icache_fetch(cpu, 0x801986E0u);
    a1 = psx_cyc_load_word(cpu, s0 + 8, 5, 0x10000u);  /* 0x801986E0: 0x8E050008  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801986ECu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801986E8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196168u);
    cpu->pc = 0x80196168u; return v0;  /* CPS jal -> cd_sync_wait_b (0x80196168) */

     b_801986ec:
    /* Bookkeeping: *0x801CB988 += (*0x801CB990 << 2); --*0x801CB994; ++*0x801CB9A0 -> B8019872C. */
    if (psx_slice_block(cpu, 0x801986ECu, 15u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801986ECu);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    a0 = s0 + -8;  /* 0x801986EC: 0x2604FFF8 */
    psx_icache_fetch(cpu, 0x801986F0u);
    v0 = psx_cyc_load_word(cpu, s0 + 8, 2, 0x10000u);  /* 0x801986F0: 0x8E020008  mask=s0 */
    v1 = psx_cyc_load_word(cpu, s0, 3, 0x10000u);  /* 0x801986F4: 0x8E030000  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801986F8: 0x00021080 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x801986FC: 0x00621821 */
    psx_icache_fetch(cpu, 0x80198700u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    cpu->write_word(a0 + 8, v1);  /* 0x80198700: 0xAC830008 */
    v0 = psx_cyc_load_word(cpu, a0 + 20, 2, 0x10u);  /* 0x80198704: 0x8C820014  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198708: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0--;  /* 0x8019870C: 0x2442FFFF */
    psx_icache_fetch(cpu, 0x80198710u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(a0 + 20, v0);  /* 0x80198710: 0xAC820014 */
    v0 = psx_cyc_load_word(cpu, a0 + 32, 2, 0x10u);  /* 0x80198714: 0x8C820020  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198718: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x8019871C: 0x24420001 */
    psx_icache_fetch(cpu, 0x80198720u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(a0 + 32, v0);  /* 0x80198724: 0xAC820020 */
    psx_check_interrupts_at(cpu, 0x8019872Cu);
    goto b_8019872c;  /* j */

     b_80198728:
    /* chan != 1: *(0x801CB994) = -1 -> B8019872C. */
    if (psx_slice_block(cpu, 0x80198728u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198728u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1 + 20, v0);  /* 0x80198728: 0xAC620014 */
    /* fall through to block_8019872C */

    goto b_8019872c;
     b_8019872c:
    /* jal cpst_8019a460(a0 = -1); resume B80198734 (v0 = ret). */
    if (psx_slice_block(cpu, 0x8019872Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019872Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198734u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198730u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198730: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80198734:
    /* s0 = 0x801CB980; *(s0+24) = ret; if *(s0+20) >= 0 -> B80198758 else B80198750. */
    if (psx_slice_block(cpu, 0x80198734u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198734u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198734: 0x3C10801C */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 13440;  /* 0x80198738: 0x2610CB80 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 24, v0);  /* 0x8019873C: 0xAE020018 */
    psx_icache_fetch(cpu, 0x80198740u);
    v0 = psx_cyc_load_word(cpu, s0 + 20, 2, 0x10000u);  /* 0x80198740: 0x8E020014  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198744: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int state_nonneg = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019874C: 0x00000000 */
    if (state_nonneg) {
        psx_check_interrupts_at(cpu, 0x80198758u);
        goto b_80198758;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198750u);
    }

    goto b_80198750;
     b_80198750:
    /* jal cd_read_open(a0 = 1) -> resume B80198758. */
    if (psx_slice_block(cpu, 0x80198750u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198750u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198758u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x80198754: 0x24040001 */
    psx_check_interrupts_at(cpu, 0x80198908u);
    cpu->pc = 0x80198908u; return v0;  /* CPS jal -> cd_read_open (0x80198908) */

     b_80198758:
    /* jal cpst_8019a460(a0 = -1); resume B80198760. */
    if (psx_slice_block(cpu, 0x80198758u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198758u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198760u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x8019875C: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80198760:
    /* Deadline check: *0x801CB99C + 1200 < ret -> B80198778 store state=-1, else B8019877C. */
    if (psx_slice_block(cpu, 0x80198760u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198760u);
    v1 = psx_cyc_load_word(cpu, s0 + 28, 3, 0x10000u);  /* 0x80198760: 0x8E03001C  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198764: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 1200;  /* 0x80198768: 0x246304B0 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x8019876C: 0x0062182A */
    psx_icache_fetch(cpu, 0x80198770u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int deadline_not_exceeded = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80198774: 0x2402FFFF */
    if (deadline_not_exceeded) {
        psx_check_interrupts_at(cpu, 0x8019877Cu);
        goto b_8019877c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198778u);
    }

    goto b_80198778;
     b_80198778:
    /* *(s0+20) = -1 -> B8019877C. */
    if (psx_slice_block(cpu, 0x80198778u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198778u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 20, v0);  /* 0x80198778: 0xAE020014 */
    /* fall through to block_8019877C */

    goto b_8019877c;
     b_8019877c:
    /* if *(s0+20) == 0 -> B801987AC (mc path); else B8019878C. */
    if (psx_slice_block(cpu, 0x8019877Cu, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019877Cu);
    v0 = psx_cyc_load_word(cpu, s0 + 20, 2, 0x10000u);  /* 0x8019877C: 0x8E020014  mask=s0 */
    psx_icache_fetch(cpu, 0x80198780u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198780: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int state_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198788: 0x00000000 */
    if (state_zero) {
        psx_check_interrupts_at(cpu, 0x801987ACu);
        goto b_801987ac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019878Cu);
    }

    goto b_8019878c;
     b_8019878c:
    /* jal cpst_8019a460(a0 = -1); resume B80198794. */
    if (psx_slice_block(cpu, 0x8019878Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019878Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198794u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198790u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198790: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80198794:
    /* Deadline re-check: *0x801CB99C + 1200 < ret -> B8018824? no: -> B80198824 epilogue when not exceeded; else B801987AC. */
    if (psx_slice_block(cpu, 0x80198794u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198794u);
    v1 = psx_cyc_load_word(cpu, s0 + 28, 3, 0x10000u);  /* 0x80198794: 0x8E03001C  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198798: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 1200;  /* 0x8019879C: 0x246304B0 */
    psx_icache_fetch(cpu, 0x801987A0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x801987A0: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int deadline_not_exceeded2 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801987A8: 0x00000000 */
    if (deadline_not_exceeded2) {
        psx_check_interrupts_at(cpu, 0x80198824u);
        goto b_80198824;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801987ACu);
    }

    goto b_801987ac;
     b_801987ac:
    /* a0 = *(s0+44) = *0x801CB9AC; jal mc_session_b -> B801987B8. */
    if (psx_slice_block(cpu, 0x801987ACu, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987ACu);
    a0 = psx_cyc_load_word(cpu, s0 + 44, 4, 0x10000u);  /* 0x801987AC: 0x8E04002C  mask=s0 */
    psx_icache_fetch(cpu, 0x801987B0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801987B8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801987B4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80195D78u);
    cpu->pc = 0x80195D78u; return v0;  /* CPS jal -> mc_session_b (0x80195D78) */

     b_801987b8:
    /* *0x801C7B4 bit0 set -> B801987D0 dispatch3(*0x801CB9B0); else B801987DC. */
    if (psx_slice_block(cpu, 0x801987B8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987B8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801987B8: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14412, 2, 0x4u);  /* 0x801987BC: 0x8C42C7B4  mask=v0 */
    psx_icache_fetch(cpu, 0x801987C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801987C0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0001;  /* 0x801987C4: 0x30420001 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int flag7b4_clear3 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801987CC: 0x00000000 */
    if (flag7b4_clear3) {
        psx_check_interrupts_at(cpu, 0x801987DCu);
        goto b_801987dc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801987D0u);
    }

    goto b_801987d0;
     b_801987d0:
    /* a0 = *(s0+48); jal cd_cmd_dispatch3 -> B801987DC. */
    if (psx_slice_block(cpu, 0x801987D0u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987D0u);
    a0 = psx_cyc_load_word(cpu, s0 + 48, 4, 0x10000u);  /* 0x801987D0: 0x8E040030  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801987DCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801987D8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801961A8u);
    cpu->pc = 0x801961A8u; return v0;  /* CPS jal -> cd_cmd_dispatch3 (0x801961A8) */

     b_801987dc:
    /* a0 = 0x80198590; jal mc_session -> B801987E8. */
    if (psx_slice_block(cpu, 0x801987DCu, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987DCu);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801987DC: 0x3C04801A */
    psx_icache_fetch(cpu, 0x801987E0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801987E8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 31344;  /* 0x801987E4: 0x24848590 */
    psx_check_interrupts_at(cpu, 0x80195D64u);
    cpu->pc = 0x80195D64u; return v0;  /* CPS jal -> mc_session (0x80195D64) */

     b_801987e8:
    /* jal cd_cmd_issue_async(a0 = 9, a1 = 0) -> B801987F4. */
    if (psx_slice_block(cpu, 0x801987E8u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987E8u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 9;  /* 0x801987E8: 0x24040009 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801987F4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801987F0u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x801987F0: 0x00002821 */
    psx_check_interrupts_at(cpu, 0x80195EC8u);
    cpu->pc = 0x80195EC8u; return v0;  /* CPS jal -> cd_cmd_issue_async (0x80195EC8) */

     b_801987f4:
    /* *(s0+36) = 1; if *0x801C7B0 == 0 -> B80198824 epilogue; else B80198808. */
    if (psx_slice_block(cpu, 0x801987F4u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801987F4u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801987F4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -14416, 3, 0x8u);  /* 0x801987F8: 0x8C63C7B0  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801987FC: 0x24020001 */
    psx_icache_fetch(cpu, 0x80198800u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int cb7b0_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 36, v0);  /* 0x80198804: 0xAE020024 */
    if (cb7b0_null) {
        psx_check_interrupts_at(cpu, 0x80198824u);
        goto b_80198824;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198808u);
    }

    goto b_80198808;
     b_80198808:
    /* if *(s0+20) != 0 -> B8019881C with a0 = 5; else a0 = 2 -> B8019881C. */
    if (psx_slice_block(cpu, 0x80198808u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198808u);
    v0 = psx_cyc_load_word(cpu, s0 + 20, 2, 0x10000u);  /* 0x80198808: 0x8E020014  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019880C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198810u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int state_nonzero = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 5;  /* 0x80198814: 0x24040005 */
    if (state_nonzero) {
        psx_check_interrupts_at(cpu, 0x8019881Cu);
        goto b_8019881c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198818u);
    }

    goto b_80198818;
     b_80198818:
    /* a0 = 2 (state idle variant) -> B8019881C. */
    if (psx_slice_block(cpu, 0x80198818u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198818u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 2;  /* 0x80198818: 0x24040002 */
    /* fall through to block_8019881C */

    goto b_8019881c;
     b_8019881c:
    /* jalr *0x801C7B0(a0 = 5 or 2, a1 = s1) — read-step callback; resume B80198824. */
    if (psx_slice_block(cpu, 0x8019881Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019881Cu);
    psx_cyc_step(cpu, 0x80000008u);  /* mask=v1|ra */
    uint32_t step_cb_fn = v1;  /* latch indirect target before delay slot */
    ra = 0x80198824u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198820u);
    psx_cyc_step(cpu, 0x20021u);  /* mask=a1|s1 */
    a1 = s1;  /* 0x80198820: 0x02202821 */
    psx_check_interrupts_at(cpu, step_cb_fn);
    cpu->pc = step_cb_fn; return v0;  /* CPS jalr */

     b_80198824:
    /* Epilogue: restore s0/s1/ra, sp += 48, jr ra. */
    if (psx_slice_block(cpu, 0x80198824u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80198824u);
    ra = psx_cyc_load_word(cpu, sp + 40, 31, 0x20000000u);  /* 0x80198824: 0x8FBF0028  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 36, 17, 0x20000000u);  /* 0x80198828: 0x8FB10024  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 32, 16, 0x20000000u);  /* 0x8019882C: 0x8FB00020  mask=sp */
    psx_icache_fetch(cpu, 0x80198830u);
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t ra_ret = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 48;  /* 0x80198834: 0x27BD0030 */
    psx_check_interrupts_at(cpu, ra_ret);
    cpu->pc = ra_ret; return v0;  /* CPS: jr $ra */
}

/* ======== cd_response_process_cps (guest 0x80196370) ========
 * CD response-int8_t state machine — IRQ2-context leaf pumped by
 * cd_response_pump / cd_result_wait_a/b. Timing-faithful port of the
 * cpst_80196370 CPS transliteration: every psx_cyc_step /
 * psx_cyc_load_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at kept verbatim; the cpu->pc resume-switch
 * coroutine contract is unchanged. The cd.c cd_response_process()
 * wrapper still forwards here via call_guest4 -> clean dispatch.
 * 70 CPS continuation addrs registered in clean_cps.map. */

uint32_t cd_response_process_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return 0;

    /* Address: 0x80196370, Size: 1372 bytes, Blocks: 70 */
  if (cpu->pc == 0x80196554u) { cpu->pc = 0; goto b_80196554; }
  if (cpu->pc == 0x8019659Cu) { cpu->pc = 0; goto b_8019659c; }
  if (cpu->pc == 0x801968A4u) { cpu->pc = 0; goto b_801968a4; }
  if (cpu->pc == 0x801968B4u) { cpu->pc = 0; goto b_801968b4; }
  if (cpu->pc == 0x801963BCu) { cpu->pc = 0; goto b_801963bc; }
  if (cpu->pc == 0x801963C4u) { cpu->pc = 0; goto b_801963c4; }
  if (cpu->pc == 0x801963D4u) { cpu->pc = 0; goto b_801963d4; }
  if (cpu->pc == 0x801963E8u) { cpu->pc = 0; goto b_801963e8; }
  if (cpu->pc == 0x801963ECu) { cpu->pc = 0; goto b_801963ec; }
  if (cpu->pc == 0x8019640Cu) { cpu->pc = 0; goto b_8019640c; }
  if (cpu->pc == 0x80196430u) { cpu->pc = 0; goto b_80196430; }
  if (cpu->pc == 0x8019643Cu) { cpu->pc = 0; goto b_8019643c; }
  if (cpu->pc == 0x80196444u) { cpu->pc = 0; goto b_80196444; }
  if (cpu->pc == 0x80196458u) { cpu->pc = 0; goto b_80196458; }
  if (cpu->pc == 0x80196498u) { cpu->pc = 0; goto b_80196498; }
  if (cpu->pc == 0x801964C0u) { cpu->pc = 0; goto b_801964c0; }
  if (cpu->pc == 0x801964D8u) { cpu->pc = 0; goto b_801964d8; }
  if (cpu->pc == 0x801964ECu) { cpu->pc = 0; goto b_801964ec; }
  if (cpu->pc == 0x80196504u) { cpu->pc = 0; goto b_80196504; }
  if (cpu->pc == 0x80196524u) { cpu->pc = 0; goto b_80196524; }
  if (cpu->pc == 0x80196534u) { cpu->pc = 0; goto b_80196534; }
  if (cpu->pc == 0x80196548u) { cpu->pc = 0; goto b_80196548; }
  if (cpu->pc == 0x80196568u) { cpu->pc = 0; goto b_80196568; }
  if (cpu->pc == 0x801965B4u) { cpu->pc = 0; goto b_801965b4; }
  if (cpu->pc == 0x801965CCu) { cpu->pc = 0; goto b_801965cc; }
  if (cpu->pc == 0x801965D4u) { cpu->pc = 0; goto b_801965d4; }
  if (cpu->pc == 0x801965F0u) { cpu->pc = 0; goto b_801965f0; }
  if (cpu->pc == 0x801965F8u) { cpu->pc = 0; goto b_801965f8; }
  if (cpu->pc == 0x80196610u) { cpu->pc = 0; goto b_80196610; }
  if (cpu->pc == 0x80196618u) { cpu->pc = 0; goto b_80196618; }
  if (cpu->pc == 0x80196640u) { cpu->pc = 0; goto b_80196640; }
  if (cpu->pc == 0x8019665Cu) { cpu->pc = 0; goto b_8019665c; }
  if (cpu->pc == 0x80196664u) { cpu->pc = 0; goto b_80196664; }
  if (cpu->pc == 0x8019667Cu) { cpu->pc = 0; goto b_8019667c; }
  if (cpu->pc == 0x80196684u) { cpu->pc = 0; goto b_80196684; }
  if (cpu->pc == 0x801966A4u) { cpu->pc = 0; goto b_801966a4; }
  if (cpu->pc == 0x801966ACu) { cpu->pc = 0; goto b_801966ac; }
  if (cpu->pc == 0x801966C4u) { cpu->pc = 0; goto b_801966c4; }
  if (cpu->pc == 0x801966CCu) { cpu->pc = 0; goto b_801966cc; }
  if (cpu->pc == 0x801966D4u) { cpu->pc = 0; goto b_801966d4; }
  if (cpu->pc == 0x801966D8u) { cpu->pc = 0; goto b_801966d8; }
  if (cpu->pc == 0x801966F0u) { cpu->pc = 0; goto b_801966f0; }
  if (cpu->pc == 0x801966F8u) { cpu->pc = 0; goto b_801966f8; }
  if (cpu->pc == 0x80196710u) { cpu->pc = 0; goto b_80196710; }
  if (cpu->pc == 0x80196718u) { cpu->pc = 0; goto b_80196718; }
  if (cpu->pc == 0x80196720u) { cpu->pc = 0; goto b_80196720; }
  if (cpu->pc == 0x80196728u) { cpu->pc = 0; goto b_80196728; }
  if (cpu->pc == 0x8019672Cu) { cpu->pc = 0; goto b_8019672c; }
  if (cpu->pc == 0x80196734u) { cpu->pc = 0; goto b_80196734; }
  if (cpu->pc == 0x80196738u) { cpu->pc = 0; goto b_80196738; }
  if (cpu->pc == 0x80196754u) { cpu->pc = 0; goto b_80196754; }
  if (cpu->pc == 0x8019675Cu) { cpu->pc = 0; goto b_8019675c; }
  if (cpu->pc == 0x80196774u) { cpu->pc = 0; goto b_80196774; }
  if (cpu->pc == 0x80196798u) { cpu->pc = 0; goto b_80196798; }
  if (cpu->pc == 0x801967C4u) { cpu->pc = 0; goto b_801967c4; }
  if (cpu->pc == 0x801967C8u) { cpu->pc = 0; goto b_801967c8; }
  if (cpu->pc == 0x801967E0u) { cpu->pc = 0; goto b_801967e0; }
  if (cpu->pc == 0x801967F0u) { cpu->pc = 0; goto b_801967f0; }
  if (cpu->pc == 0x801967F8u) { cpu->pc = 0; goto b_801967f8; }
  if (cpu->pc == 0x80196810u) { cpu->pc = 0; goto b_80196810; }
  if (cpu->pc == 0x80196818u) { cpu->pc = 0; goto b_80196818; }
  if (cpu->pc == 0x80196844u) { cpu->pc = 0; goto b_80196844; }
  if (cpu->pc == 0x80196848u) { cpu->pc = 0; goto b_80196848; }
  if (cpu->pc == 0x80196860u) { cpu->pc = 0; goto b_80196860; }
  if (cpu->pc == 0x80196870u) { cpu->pc = 0; goto b_80196870; }
  if (cpu->pc == 0x80196878u) { cpu->pc = 0; goto b_80196878; }
  if (cpu->pc == 0x80196890u) { cpu->pc = 0; goto b_80196890; }
  if (cpu->pc == 0x80196898u) { cpu->pc = 0; goto b_80196898; }
  if (cpu->pc == 0x801968B8u) { cpu->pc = 0; goto b_801968b8; }

  cpu->pc = 0;
    /* Entry: build the 0x30 frame (save ra/s1/s0), raise the CD
     * "response active" flag (*u8 @ *0x801BCB0C = 1), then sample the
     * drive status byte (*u8 @ *0x801BCB18) & 7 into the sp+0x10 local.
     * status==0 -> return 0 via the B801968B4 epilogue tail. */
    if (psx_slice_block(cpu, 0x80196370u, 19u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196370u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 48;  /* 0x80196370: 0x27BDFFD0 — frame 0x30 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = psx_cyc_load_word(cpu, 0x801BCB0Cu, 3, 0x8u);  /* 0x80196374+78: v1 = *(u32*)0x801BCB0C = flag ptr  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019637C: 0x24020001 */
    psx_icache_fetch(cpu, 0x80196380u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 40, ra);  /* 0x80196380: 0xAFBF0028 — save ra */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 36, s1);  /* 0x80196384: 0xAFB10024 — save s1 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 32, s0);  /* 0x80196388: 0xAFB00020 — save s0 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x8019638C: 0xA0620000 — *flag_ptr = 1 */
    psx_icache_fetch(cpu, 0x80196390u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = psx_cyc_load_word(cpu, 0x801BCB18u, 4, 0x10u);  /* 0x80196390+94: a0 = *(u32*)0x801BCB18 = status ptr  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196398: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x8019639C: 0x90820000 — v0 = *status_ptr  mask=a0 */
    psx_icache_fetch(cpu, 0x801963A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963A0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0007;  /* 0x801963A4: 0x30420007 — status = raw & 7 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_byte(sp + 16, (uint8_t)v0);  /* 0x801963A8: 0xA3A20010 — local status int8_t */
    v0 = psx_cyc_load_byte(cpu, sp + 16, 2, 0x20000000u);  /* 0x801963AC: 0x93A20010  mask=sp */
    psx_icache_fetch(cpu, 0x801963B0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963B0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int status_is_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x801963B8: 0x00008821 — s1 = reply-class flags = 0 */
    if (status_is_zero) {
        psx_check_interrupts_at(cpu, 0x801968B4u);
        goto b_801968b4;  /* taken: ret 0 */
    } else {
        psx_check_interrupts_at(cpu, 0x801963BCu);
    }

    goto b_801963bc;
     b_801963bc:
    /* Unconditional jump to the status-stabilize loop head. */
    if (psx_slice_block(cpu, 0x801963BCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801963BCu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801963C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963C0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801963D4u);
    goto b_801963d4;  /* j */

     b_801963c4:
    /* Status re-sample (loop body): v0 = *status_ptr & 7 -> sp+0x10. */
    if (psx_slice_block(cpu, 0x801963C4u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801963C4u);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x801963C4: 0x90820000 — *status_ptr  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963C8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0007;  /* 0x801963CC: 0x30420007 */
    psx_icache_fetch(cpu, 0x801963D0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_byte(sp + 16, (uint8_t)v0);  /* 0x801963D0: 0xA3A20010 */
    /* fall through to block_801963D4 */

    goto b_801963d4;
     b_801963d4:
    /* Status-stabilize wait: re-read *status_ptr & 7 into v0; if it
     * differs from the sp+0x10 snapshot, loop back to B801963C4 until
     * two consecutive reads agree (CD status settling). */
    if (psx_slice_block(cpu, 0x801963D4u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801963D4u);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x801963D4: 0x90820000 — *status_ptr  mask=a0 */
    v1 = psx_cyc_load_byte(cpu, sp + 16, 3, 0x20000000u);  /* 0x801963D8: 0x93A30010 — saved status  mask=sp */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0007;  /* 0x801963DC: 0x30420007 */
    psx_icache_fetch(cpu, 0x801963E0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int status_changed = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = zero;  /* 0x801963E4: 0x00008021 — s0 = response byte count = 0 */
    if (status_changed) {
        psx_check_interrupts_at(cpu, 0x801963C4u);
        goto b_801963c4;  /* taken: re-sample */
    } else {
        psx_check_interrupts_at(cpu, 0x801963E8u);
    }

    goto b_801963e8;
     b_801963e8:
    /* a0 = &response_buf (sp+0x18); fall into the 8-byte read loop. */
    if (psx_slice_block(cpu, 0x801963E8u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801963E8u);
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 24;  /* 0x801963E8: 0x27A40018 — response buffer base */
    /* fall through to block_801963EC */

    goto b_801963ec;
     b_801963ec:
    /* Response-byte read loop head: while (*flag_ptr & 0x20)!=0 copy
     * *byte_src_ptr -> buf[s0], s0++ (max 8). Data-ready clear -> done. */
    if (psx_slice_block(cpu, 0x801963ECu, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801963ECu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_icache_fetch(cpu, 0x801963F0u);
    v0 = psx_cyc_load_word(cpu, 0x801BCB0Cu, 2, 0x4u);  /* 0x801963EC+F0: v0 = *CB0C-cell = flag ptr  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963F4: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x801963F8: 0x90420000 — *flag_ptr  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801963FC: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196400u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0020;  /* 0x80196400: 0x30420020 — data-ready bit */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int no_more_response = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10018u);  /* mask=v1|a0|s0 */
    v1 = a0 + s0;  /* 0x80196408: 0x00901821 — dst = buf + count */
    if (no_more_response) {
        psx_check_interrupts_at(cpu, 0x80196430u);
        goto b_80196430;  /* taken: short read done */
    } else {
        psx_check_interrupts_at(cpu, 0x8019640Cu);
    }

    goto b_8019640c;
     b_8019640c:
    /* Read one response byte: v0 = *(*0x801BCB10) (byte source the CD
     * side updates), store to buf[s0] (dst precomputed in v1), s0++,
     * loop while count < 8. */
    if (psx_slice_block(cpu, 0x8019640Cu, 9u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019640Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_icache_fetch(cpu, 0x80196410u);
    v0 = psx_cyc_load_word(cpu, 0x801BCB10u, 2, 0x4u);  /* 0x8019640C+10: v0 = *CB10-cell = byte-source ptr  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196414: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80196418: 0x90420000 — response byte  mask=v0 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0++;  /* 0x8019641C: 0x26100001 — count++ */
    psx_icache_fetch(cpu, 0x80196420u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196420: 0xA0620000 — buf[i] = byte */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = (int32_t)s0 < 8;  /* 0x80196424: 0x2A020008 — count < 8 ? */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int count_under_8 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019642C: 0x00000000 */
    if (count_under_8) {
        psx_check_interrupts_at(cpu, 0x801963ECu);
        goto b_801963ec;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196430u);
    }

    goto b_80196430;
     b_80196430:
    /* If fewer than 8 bytes arrived, zero-fill buf[count..7]. */
    if (psx_slice_block(cpu, 0x80196430u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196430u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = (int32_t)s0 < 8;  /* 0x80196430: 0x2A020008 — short read ? */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int count_at_8 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10009u);  /* mask=v1|s0 */
    v1 = s0;  /* 0x80196438: 0x02001821 — i = count */
    if (count_at_8) {
        psx_check_interrupts_at(cpu, 0x80196458u);
        goto b_80196458;  /* taken: buf full, skip fill */
    } else {
        psx_check_interrupts_at(cpu, 0x8019643Cu);
    }

    goto b_8019643c;
     b_8019643c:
    /* Zero-fill setup: a0 = buf base, v0 = buf + count. */
    if (psx_slice_block(cpu, 0x8019643Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019643Cu);
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    a0 = sp + 24;  /* 0x8019643C: 0x27A40018 */
    psx_icache_fetch(cpu, 0x80196440u);
    psx_cyc_step(cpu, 0x1Cu);  /* mask=v0|v1|a0 */
    v0 = a0 + v1;  /* 0x80196440: 0x00831021 — dst = buf + i */
    /* fall through to block_80196444 */

    goto b_80196444;
     b_80196444:
    /* Zero-fill loop: buf[i] = 0 while i < 8 (v0 = buf+i each pass). */
    if (psx_slice_block(cpu, 0x80196444u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196444u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80196444: 0xA0400000 — *dst = 0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x80196448: 0x24630001 — i++ */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 < 8;  /* 0x8019644C: 0x28620008 — i < 8 ? */
    psx_icache_fetch(cpu, 0x80196450u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fill_under_8 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1Cu);  /* mask=v0|v1|a0 */
    v0 = a0 + v1;  /* 0x80196454: 0x00831021 — dst = buf + i */
    if (fill_under_8) {
        psx_check_interrupts_at(cpu, 0x80196444u);
        goto b_80196444;  /* taken: next slot */
    } else {
        psx_check_interrupts_at(cpu, 0x80196458u);
    }

    goto b_80196458;
     b_80196458:
    /* Response buffer complete (8 bytes or zero-filled). Re-arm the CD
     * flag (*CB0C-ptr = 1) and reset the two status bytes (*CB18-ptr =
     * *CB14-ptr = 7). If saved status == 3, check the per-unit table
     * entry for a pending record; otherwise go straight to the
     * buf[0]-flag decode. */
    if (psx_slice_block(cpu, 0x80196458u, 16u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196458u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = psx_cyc_load_word(cpu, 0x801BCB0Cu, 3, 0x8u);  /* 0x80196458+5C: v1 = *CB0C-cell = flag ptr  mask=v1 */
    psx_icache_fetch(cpu, 0x80196460u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80196460: 0x24020001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196464: 0xA0620000 — *flag_ptr = 1 (re-arm) */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BCB18u, 2, 0x4u);  /* 0x80196468+6C: v0 = *CB18-cell = status ptr  mask=v0 */
    psx_icache_fetch(cpu, 0x80196470u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x80196470: 0x24030007 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0, (uint8_t)v1);  /* 0x80196474: 0xA0430000 — *status_ptr = 7 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BCB14u, 2, 0x4u);  /* 0x80196478+7C: v0 = *CB14-cell = aux status ptr  mask=v0 */
    psx_icache_fetch(cpu, 0x80196480u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196480: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0, (uint8_t)v1);  /* 0x80196484: 0xA0430000 — *aux_ptr = 7 */
    v1 = psx_cyc_load_byte(cpu, sp + 16, 3, 0x20000000u);  /* 0x80196488: 0x93A30010 — saved status  mask=sp */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 3;  /* 0x8019648C: 0x24020003 */
    psx_icache_fetch(cpu, 0x80196490u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int status_ne_3 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196494: 0x00000000 */
    if (status_ne_3) {
        psx_check_interrupts_at(cpu, 0x801964C0u);
        goto b_801964c0;  /* taken: skip unit-table check */
    } else {
        psx_check_interrupts_at(cpu, 0x80196498u);
    }

    goto b_80196498;
     b_80196498:
    /* status == 3 path: idx = unit_idx byte @0x801BC865; if the
     * per-unit word table @0x801BCA0C[idx] is NULL skip the buf[0]
     * flag decode and go to the status-5 check. */
    if (psx_slice_block(cpu, 0x80196498u, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196498u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_byte(cpu, 0x801BC865u, 2, 0x4u);  /* 0x80196498+9C: v0 = unit_idx byte  mask=v0 */
    psx_icache_fetch(cpu, 0x801964A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964A0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801964A4: 0x00021080 — idx * 4 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801964A8: 0x3C01801C — data base */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x801964AC: 0x00220821 — at = 0x801C0000 + idx*4 */
    psx_icache_fetch(cpu, 0x801964B0u);
    v0 = psx_cyc_load_word(cpu, at + -13812, 2, 0x2u);  /* 0x801964B0: 0x8C22CA0C — unit_tblA[idx]  mask=at */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964B4: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int unit_slot_empty = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964BC: 0x00000000 */
    if (unit_slot_empty) {
        psx_check_interrupts_at(cpu, 0x80196524u);
        goto b_80196524;  /* taken: no pending record */
    } else {
        psx_check_interrupts_at(cpu, 0x801964C0u);
    }

    goto b_801964c0;
     b_801964c0:
    /* Decode buf[0] flags: if (*(u32)0x801BC854 & 0x10) commit the
     * response words; else check buf[0]'s own bit4. */
    if (psx_slice_block(cpu, 0x801964C0u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801964C0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BC854u, 2, 0x4u);  /* 0x801964C0+4: v0 = *(u32*)0x801BC854 = resp word0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964C8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0010;  /* 0x801964CC: 0x30420010 — bit4 */
    psx_icache_fetch(cpu, 0x801964D0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_word_bit4 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964D4: 0x00000000 */
    if (resp_word_bit4) {
        psx_check_interrupts_at(cpu, 0x80196504u);
        goto b_80196504;  /* taken: commit words */
    } else {
        psx_check_interrupts_at(cpu, 0x801964D8u);
    }

    goto b_801964d8;
     b_801964d8:
    /* If buf[0] bit4 set, bump the 0x801BC85C counter; either way fall
     * into the word-commit block. */
    if (psx_slice_block(cpu, 0x801964D8u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801964D8u);
    v0 = psx_cyc_load_byte(cpu, sp + 24, 2, 0x20000000u);  /* 0x801964D8: 0x93A20018 — buf[0]  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801964E0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0010;  /* 0x801964E0: 0x30420010 — buf[0] bit4 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int buf0_bit4_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964E8: 0x00000000 */
    if (buf0_bit4_clear) {
        psx_check_interrupts_at(cpu, 0x80196504u);
        goto b_80196504;  /* taken: skip counter bump */
    } else {
        psx_check_interrupts_at(cpu, 0x801964ECu);
    }

    goto b_801964ec;
     b_801964ec:
    /* *(u32*)0x801BC85C += 1 (response counter), then commit words. */
    if (psx_slice_block(cpu, 0x801964ECu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801964ECu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_icache_fetch(cpu, 0x801964F0u);
    v0 = psx_cyc_load_word(cpu, 0x801BC85Cu, 2, 0x4u);  /* 0x801964EC+F0: v0 = *(u32*)0x801BC85C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801964F4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801964F8: 0x24420001 — ++ */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801964FC: 0x3C01801C — data base */
    psx_icache_fetch(cpu, 0x80196500u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14244, v0);  /* 0x80196500: 0xAC22C85C — *(u32*)0x801BC85C = v0 */
    /* fall through to block_80196504 */

    goto b_80196504;
     b_80196504:
    /* Commit response words: s1 = buf[0] & 0x1D (reply-class flags);
     * *(u32*)0x801BC854 = buf[0]; *(u32*)0x801BC858 = buf[1]. */
    if (psx_slice_block(cpu, 0x80196504u, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196504u);
    v0 = psx_cyc_load_byte(cpu, sp + 24, 2, 0x20000000u);  /* 0x80196504: 0x93A20018 — buf[0]  mask=sp */
    v1 = psx_cyc_load_byte(cpu, sp + 25, 3, 0x20000000u);  /* 0x80196508: 0x93A30019 — buf[1]  mask=sp */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x00FF;  /* 0x8019650C: 0x304200FF */
    psx_icache_fetch(cpu, 0x80196510u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    s1 = v0 & 0x001D;  /* 0x80196510: 0x3051001D — reply-class flags */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x80196514: 0x3C01801C — data base */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14252, v0);  /* 0x80196518: 0xAC22C854 — resp word0 = buf[0] */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x8019651C: 0x3C01801C — data base */
    psx_icache_fetch(cpu, 0x80196520u);
    psx_cyc_step(cpu, 0xAu);  /* mask=at|v1 */
    cpu->write_word(at + -14248, v1);  /* 0x80196520: 0xAC23C858 — resp word1 = buf[1] */
    /* fall through to block_80196524 */

    goto b_80196524;
     b_80196524:
    /* If saved status == 5 and *(s32)0x801BC850 > 0, printf the
     * extended-status debug line(s) before dispatch. */
    if (psx_slice_block(cpu, 0x80196524u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196524u);
    v1 = psx_cyc_load_byte(cpu, sp + 16, 3, 0x20000000u);  /* 0x80196524: 0x93A30010 — saved status  mask=sp */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x80196528: 0x24020005 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int status_ne_5 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196530u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196530: 0x00000000 */
    if (status_ne_5) {
        psx_check_interrupts_at(cpu, 0x8019659Cu);
        goto b_8019659c;  /* taken: -> jump-table dispatch */
    } else {
        psx_check_interrupts_at(cpu, 0x80196534u);
    }

    goto b_80196534;
     b_80196534:
    /* status == 5: only print when the signed word @0x801BC850 > 0. */
    if (psx_slice_block(cpu, 0x80196534u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196534u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BC850u, 2, 0x4u);  /* 0x80196534+38: v0 = *(u32*)0x801BC850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019653C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196540u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int debug_count_le_0 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196544: 0x00000000 */
    if (debug_count_le_0) {
        psx_check_interrupts_at(cpu, 0x8019659Cu);
        goto b_8019659c;  /* taken: skip printf */
    } else {
        psx_check_interrupts_at(cpu, 0x80196548u);
    }

    goto b_80196548;
     b_80196548:
    /* printf_forward_guest("...", fmt @0x801257D0) — status-5 debug. */
    if (psx_slice_block(cpu, 0x80196548u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196548u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80196548: 0x3C048012 — string base */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196554u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196550u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22480;  /* 0x80196550: 0x248457D0 — a0 = fmt @0x801257D0 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80196554:
    /* Post-printf: re-check debug count; if still >0 print the
     * second (arg-carrying) status-5 line, then dispatch. */
    if (psx_slice_block(cpu, 0x80196554u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196554u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BC850u, 2, 0x4u);  /* 0x80196554+58: v0 = *(u32*)0x801BC850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019655C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196560u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int debug_count_still_pos = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196564: 0x00000000 */
    if (debug_count_still_pos) {
        psx_check_interrupts_at(cpu, 0x8019659Cu);
        goto b_8019659c;  /* taken: skip 2nd printf */
    } else {
        psx_check_interrupts_at(cpu, 0x80196568u);
    }

    goto b_80196568;
     b_80196568:
    /* Second status-5 printf: a2 = resp word0, a3 = resp word1,
     * a1 = unit_tblB[unit_idx] (word @0x801BC86C+idx*4), fmt @0x801257DC. */
    if (psx_slice_block(cpu, 0x80196568u, 13u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196568u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_byte(cpu, 0x801BC865u, 2, 0x4u);  /* 0x80196568+6C: v0 = unit_idx byte  mask=v0 */
    psx_icache_fetch(cpu, 0x80196570u);
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 = psx_cyc_load_word(cpu, 0x801BC854u, 6, 0x40u);  /* 0x80196570+74: a2 = resp word0  mask=a2 */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 = psx_cyc_load_word(cpu, 0x801BC858u, 7, 0x80u);  /* 0x80196578+7C: a3 = resp word1  mask=a3 */
    psx_icache_fetch(cpu, 0x80196580u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80196580: 0x00021080 — idx * 4 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x801C0000u;  /* 0x80196584: 0x3C05801C — data base */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 += v0;  /* 0x80196588: 0x00A22821 — a1 = 0x801C0000 + idx*4 */
    a1 = psx_cyc_load_word(cpu, a1 + -14228, 5, 0x20u);  /* 0x8019658C: 0x8CA5C86C — unit_tblB[idx]  mask=a1 */
    psx_icache_fetch(cpu, 0x80196590u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80196590: 0x3C048012 — string base */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019659Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22492;  /* 0x80196598: 0x248457DC — a0 = fmt @0x801257DC */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_8019659c:
    /* Jump-table dispatch: idx = saved_status - 1; if idx >= 5
     * (unsigned) -> default case (debug print + ret 0). Otherwise
     * v0 = jtable_80125818[idx] and tail-jump through it. */
    if (psx_slice_block(cpu, 0x8019659Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019659Cu);
    v0 = psx_cyc_load_byte(cpu, sp + 16, 2, 0x20000000u);  /* 0x8019659C: 0x93A20010 — saved status  mask=sp */
    psx_icache_fetch(cpu, 0x801965A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801965A0: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 + -1;  /* 0x801965A4: 0x2443FFFF — idx = status - 1 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 < (uint32_t)5;  /* 0x801965A8: 0x2C620005 — idx < 5 ? */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int bad_response_status = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801965B0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 << 2;  /* 0x801965B0: 0x00031080 — idx * 4 (delay slot) */
    if (bad_response_status) {
        psx_check_interrupts_at(cpu, 0x80196898u);
        goto b_80196898;  /* taken: default -> ret 0 */
    } else {
        psx_check_interrupts_at(cpu, 0x801965B4u);
    }

    goto b_801965b4;
     b_801965b4:
    /* jr jtable[status-1]: v0 = *(u32*)(0x80125818 + idx*4). */
    if (psx_slice_block(cpu, 0x801965B4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801965B4u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80120000u;  /* 0x801965B4: 0x3C018012 — jtable base */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x801965B8: 0x00220821 — at = 0x80120000 + idx*4 */
    v0 = psx_cyc_load_word(cpu, at + 22552, 2, 0x2u);  /* 0x801965BC: 0x8C225818 — jtable_80125818[idx]  mask=at */
    psx_icache_fetch(cpu, 0x801965C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801965C0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    uint32_t jt_801965C4 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801965C8: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_801965C4);
    cpu->pc = jt_801965C4; return v0;  /* CPS: jr v0 */

     b_801965cc:
    /* jtable case status3: s1 (reply-class) == 0 -> ret-2 path with
     * CB24=2; else CB24=5 ret-2 after a unit_tblB presence check. */
    if (psx_slice_block(cpu, 0x801965CCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801965CCu);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    int class_flags_zero = (s1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801965D0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x801965D0: 0x24020005 — default ret-code byte */
    if (class_flags_zero) {
        psx_check_interrupts_at(cpu, 0x80196618u);
        goto b_80196618;  /* taken: s1==0 path */
    } else {
        psx_check_interrupts_at(cpu, 0x801965D4u);
    }

    goto b_801965d4;
     b_801965d4:
    /* s1 != 0: CB24 = 5, then copy the 8-byte response buf to
     * *0x801FC6C8 if that dest ptr is non-NULL. */
    if (psx_slice_block(cpu, 0x801965D4u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801965D4u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801BCB24u;  /* 0x801965D4+8: 0x3C03+0x2463 — CB24 status byte */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x801965DC: 0xA0620000 — CB24 = 5 */
    psx_icache_fetch(cpu, 0x801965E0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6C8u;  /* 0x801965E0+4+8: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x801965EC: 0x27A50018 — src = response buf */
    if (copy_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196710u);
        goto b_80196710;  /* taken: no dest -> ret 2 */
    } else {
        psx_check_interrupts_at(cpu, 0x801965F0u);
    }

    goto b_801965f0;
     b_801965f0:
    /* Copy-loop init: a0 = 7 (count), a2 = -1 (sentinel). */
    if (psx_slice_block(cpu, 0x801965F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801965F0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x801965F0: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x801965F4: 0x2406FFFF — sentinel */
    /* fall through to block_801965F8 */

    goto b_801965f8;
     b_801965f8:
    /* 8-byte copy loop: v0 = *a1++ (src), a0--, *v1++ = v0; while
     * a0 != -1 (8 iterations). */
    if (psx_slice_block(cpu, 0x801965F8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801965F8u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x801965F8: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x801965FC: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x80196600u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80196600: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196604: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x8019660C: 0x24630001 — dst++ */
    if (copy_more) {
        psx_check_interrupts_at(cpu, 0x801965F8u);
        goto b_801965f8;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196610u);
    }

    goto b_80196610;
     b_80196610:
    /* Copy done -> ret 2 (v0 = 2) via the epilogue. */
    if (psx_slice_block(cpu, 0x80196610u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196610u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x80196614: 0x24020002 — return code 2 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196618:
    /* jtable case status3, s1 == 0: check unit_tblB[idx] @0x801BC90C;
     * empty -> CB24=2 ret-2 path, present -> CB24=3 ret-1 path. */
    if (psx_slice_block(cpu, 0x80196618u, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196618u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_byte(cpu, 0x801BC865u, 2, 0x4u);  /* 0x80196618+1C: v0 = unit_idx byte  mask=v0 */
    psx_icache_fetch(cpu, 0x80196620u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196620: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80196624: 0x00021080 — idx * 4 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x80196628: 0x3C01801C — data base */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x8019662C: 0x00220821 — at = 0x801C0000 + idx*4 */
    psx_icache_fetch(cpu, 0x80196630u);
    v0 = psx_cyc_load_word(cpu, at + -14068, 2, 0x2u);  /* 0x80196630: 0x8C22C90C — unit_tblB[idx]  mask=at */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196634: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int unit_tblB_empty = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 3;  /* 0x8019663C: 0x24020003 — default CB24 byte = 3 */
    if (unit_tblB_empty) {
        psx_check_interrupts_at(cpu, 0x80196684u);
        goto b_80196684;  /* taken: empty -> CB24=2 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196640u);
    }

    goto b_80196640;
     b_80196640:
    /* unit_tblB present, s1 == 0: CB24 = 3, copy 8-byte buf to
     * *0x801FC6C8 when non-NULL, then ret 1. */
    if (psx_slice_block(cpu, 0x80196640u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196640u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801BCB24u;  /* 0x80196640+4+8: 0x3C03+0x2463 — CB24 status byte */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196648: 0xA0620000 — CB24 = 3 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6C8u;  /* 0x8019664C+50: 0x3C03+0x2463 — copy dest ptr */
    psx_icache_fetch(cpu, 0x80196650u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6c8_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x80196658: 0x27A50018 — src = response buf */
    if (copy6c8_dst_null) {
        psx_check_interrupts_at(cpu, 0x8019667Cu);
        goto b_8019667c;  /* taken: no dest -> ret 1 */
    } else {
        psx_check_interrupts_at(cpu, 0x8019665Cu);
    }

    goto b_8019665c;
     b_8019665c:
    /* Copy-loop init for the 0x801FC6C8 dest: a0 = 7, a2 = -1. */
    if (psx_slice_block(cpu, 0x8019665Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019665Cu);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x8019665C: 0x24040007 — count = 7 */
    psx_icache_fetch(cpu, 0x80196660u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x80196660: 0x2406FFFF — sentinel */
    /* fall through to block_80196664 */

    goto b_80196664;
     b_80196664:
    /* 8-byte copy loop -> *0x801FC6C8; done -> ret 1. */
    if (psx_slice_block(cpu, 0x80196664u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196664u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x80196664: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80196668: 0x24A50001 — src++ */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x8019666C: 0x2484FFFF — count-- */
    psx_icache_fetch(cpu, 0x80196670u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196670: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6c8_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x80196678: 0x24630001 — dst++ */
    if (copy6c8_more) {
        psx_check_interrupts_at(cpu, 0x80196664u);
        goto b_80196664;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x8019667Cu);
    }

    goto b_8019667c;
     b_8019667c:
    /* -> ret 1 (v0 = 1) via the epilogue. */
    if (psx_slice_block(cpu, 0x8019667Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019667Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196680u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80196680: 0x24020001 — return code 1 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196684:
    /* status3, s1 == 0, unit_tblB empty: CB24 = 2, copy 8-byte buf to
     * *0x801FC6C8 when non-NULL, then ret 2. */
    if (psx_slice_block(cpu, 0x80196684u, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196684u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801BCB24u;  /* 0x80196684+8: 0x3C03+0x2463 — CB24 status byte */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x8019668C: 0x24020002 — CB24 byte = 2 */
    psx_icache_fetch(cpu, 0x80196690u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196690: 0xA0620000 — CB24 = 2 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6C8u;  /* 0x80196694+98: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6c8b_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801966A0u);
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x801966A0: 0x27A50018 — src = response buf */
    if (copy6c8b_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196710u);
        goto b_80196710;  /* taken: no dest -> ret 2 */
    } else {
        psx_check_interrupts_at(cpu, 0x801966A4u);
    }

    goto b_801966a4;
     b_801966a4:
    /* Copy-loop init for the 0x801FC6C8 dest: a0 = 7, a2 = -1. */
    if (psx_slice_block(cpu, 0x801966A4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966A4u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x801966A4: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x801966A8: 0x2406FFFF — sentinel */
    /* fall through to block_801966AC */

    goto b_801966ac;
     b_801966ac:
    /* 8-byte copy loop -> *0x801FC6C8; done -> ret 2. */
    if (psx_slice_block(cpu, 0x801966ACu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966ACu);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x801966AC: 0x90A20000 — *src++  mask=a1 */
    psx_icache_fetch(cpu, 0x801966B0u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x801966B0: 0x24A50001 — src++ */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x801966B4: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x801966B8: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6c8b_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801966C0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x801966C0: 0x24630001 — dst++ */
    if (copy6c8b_more) {
        psx_check_interrupts_at(cpu, 0x801966ACu);
        goto b_801966ac;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x801966C4u);
    }

    goto b_801966c4;
     b_801966c4:
    /* -> ret 2 (v0 = 2) via the epilogue. */
    if (psx_slice_block(cpu, 0x801966C4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966C4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x801966C8: 0x24020002 — return code 2 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_801966cc:
    /* jtable case status2: s1 (reply-class) == 0 -> CB24=2 ret-2 path;
     * else CB24=5 ret-2 after unit_tblB presence check. */
    if (psx_slice_block(cpu, 0x801966CCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966CCu);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    int class2_flags_zero = (s1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801966D0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x801966D0: 0x24020002 — default CB24 byte = 2 */
    if (class2_flags_zero) {
        psx_check_interrupts_at(cpu, 0x801966D8u);
        goto b_801966d8;  /* taken: s1==0 -> CB24=2 */
    } else {
        psx_check_interrupts_at(cpu, 0x801966D4u);
    }

    goto b_801966d4;
     b_801966d4:
    /* s1 != 0: CB24 = 5, fall into the copy/ret-2 tail. */
    if (psx_slice_block(cpu, 0x801966D4u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966D4u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x801966D4: 0x24020005 — CB24 byte = 5 */
    /* fall through to block_801966D8 */

    goto b_801966d8;
     b_801966d8:
    /* CB24 = v0 (2 or 5), then copy 8-byte buf to *0x801FC6C8 when
     * non-NULL; done -> ret 2. */
    if (psx_slice_block(cpu, 0x801966D8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966D8u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801966D8: 0x3C01801C — data base */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_byte(at + -13532, (uint8_t)v0);  /* 0x801966DC: 0xA022CB24 — CB24 = v0 */
    psx_icache_fetch(cpu, 0x801966E0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6C8u;  /* 0x801966E0+4+8: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6c8c_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x801966EC: 0x27A50018 — src = response buf */
    if (copy6c8c_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196710u);
        goto b_80196710;  /* taken: no dest -> ret 2 */
    } else {
        psx_check_interrupts_at(cpu, 0x801966F0u);
    }

    goto b_801966f0;
     b_801966f0:
    /* Copy-loop init: a0 = 7 (count), a2 = -1 (sentinel). */
    if (psx_slice_block(cpu, 0x801966F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966F0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x801966F0: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x801966F4: 0x2406FFFF — sentinel */
    /* fall through to block_801966F8 */

    goto b_801966f8;
     b_801966f8:
    /* 8-byte copy loop -> *0x801FC6C8; done -> ret 2. */
    if (psx_slice_block(cpu, 0x801966F8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801966F8u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x801966F8: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x801966FC: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x80196700u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80196700: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196704: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6c8c_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x8019670C: 0x24630001 — dst++ */
    if (copy6c8c_more) {
        psx_check_interrupts_at(cpu, 0x801966F8u);
        goto b_801966f8;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196710u);
    }

    goto b_80196710;
     b_80196710:
    /* -> ret 2 (v0 = 2) via the epilogue. */
    if (psx_slice_block(cpu, 0x80196710u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196710u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x80196714: 0x24020002 — return code 2 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196718:
    /* jtable case status1: if s1==0 skip the count check; else
     * require s0 == 1 else clear s1. Then CB25 = s1 ? 5 : 1,
     * copy buf -> *0x801FC6D0, clear *CB0C and *CB18 flag bytes, ret 4. */
    if (psx_slice_block(cpu, 0x80196718u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196718u);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    int class1_flags_zero = (s1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019671C: 0x24020001 — expected count = 1 */
    if (class1_flags_zero) {
        psx_check_interrupts_at(cpu, 0x8019672Cu);
        goto b_8019672c;  /* taken: s1==0 -> CB25=1 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196720u);
    }

    goto b_80196720;
     b_80196720:
    /* s1 != 0: if count != 1 keep s1; if count == 1 clear s1 = 0. */
    if (psx_slice_block(cpu, 0x80196720u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196720u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int count_ne_1 = (s0 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196724: 0x00000000 */
    if (count_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019672Cu);
        goto b_8019672c;  /* taken: keep s1 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196728u);
    }

    goto b_80196728;
     b_80196728:
    /* count == 1 && s1 != 0: s1 = 0 (single-byte reply class). */
    if (psx_slice_block(cpu, 0x80196728u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196728u);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x80196728: 0x00008821 — reply-class flags = 0 */
    /* fall through to block_8019672C */

    goto b_8019672c;
     b_8019672c:
    /* CB25 = s1 ? 5 : 1 (v1 = 1 if s1==0 else 5). */
    if (psx_slice_block(cpu, 0x8019672Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019672Cu);
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    int class1_still_zero = (s1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196730u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 1;  /* 0x80196730: 0x24030001 — CB25 = 1 default */
    if (class1_still_zero) {
        psx_check_interrupts_at(cpu, 0x80196738u);
        goto b_80196738;  /* taken: CB25 = 1 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196734u);
    }

    goto b_80196734;
     b_80196734:
    /* s1 != 0: CB25 = 5. */
    if (psx_slice_block(cpu, 0x80196734u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196734u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 5;  /* 0x80196734: 0x24030005 — CB25 = 5 */
    /* fall through to block_80196738 */

    goto b_80196738;
     b_80196738:
    /* CB25 = v1 (1 or 5); copy 8-byte buf -> *0x801FC6D0 when
     * non-NULL; then clear *CB0C and *CB18 flag bytes and ret 4. */
    if (psx_slice_block(cpu, 0x80196738u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196738u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801BCB24u;  /* 0x80196738+3C: 0x3C02+0x2442 — CB24 area base */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_icache_fetch(cpu, 0x80196740u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0 + 1, (uint8_t)v1);  /* 0x80196740: 0xA0430001 — CB25 = v1 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6D0u;  /* 0x80196744+48: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6d0_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196750u);
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x80196750: 0x27A50018 — src = response buf */
    if (copy6d0_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196774u);
        goto b_80196774;  /* taken: no dest -> clear+ret4 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196754u);
    }

    goto b_80196754;
     b_80196754:
    /* Copy-loop init for the 0x801FC6D0 dest: a0 = 7, a2 = -1. */
    if (psx_slice_block(cpu, 0x80196754u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196754u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x80196754: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x80196758: 0x2406FFFF — sentinel */
    /* fall through to block_8019675C */

    goto b_8019675c;
     b_8019675c:
    /* 8-byte copy loop -> *0x801FC6D0; done -> clear+ret4. */
    if (psx_slice_block(cpu, 0x8019675Cu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019675Cu);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x8019675C: 0x90A20000 — *src++  mask=a1 */
    psx_icache_fetch(cpu, 0x80196760u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x80196760: 0x24A50001 — src++ */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80196764: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196768: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6d0_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196770u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x80196770: 0x24630001 — dst++ */
    if (copy6d0_more) {
        psx_check_interrupts_at(cpu, 0x8019675Cu);
        goto b_8019675c;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196774u);
    }

    goto b_80196774;
     b_80196774:
    /* Clear both flag bytes (*CB0C-ptr = 0, *CB18-ptr = 0) and ret 4. */
    if (psx_slice_block(cpu, 0x80196774u, 9u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196774u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = psx_cyc_load_word(cpu, 0x801BCB0Cu, 2, 0x4u);  /* 0x80196774+78: v0 = *CB0C-cell = flag ptr  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019677C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196780u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80196780: 0xA0400000 — *flag_ptr = 0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = psx_cyc_load_word(cpu, 0x801BCB18u, 3, 0x8u);  /* 0x80196784+88: v1 = *CB18-cell = status ptr  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4;  /* 0x8019678C: 0x24020004 — return code 4 */
    psx_icache_fetch(cpu, 0x80196790u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_byte(v1, (uint8_t)zero);  /* 0x80196794: 0xA0600000 — *status_ptr = 0 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196798:
    /* jtable case status4: CB26 = 4 then CB25 = CB26 (both = 4);
     * copy 8-byte buf -> *0x801FC6D8 when non-NULL (reverse-order
     * copy, count 7 -> -1), then -> status5-style tail. */
    if (psx_slice_block(cpu, 0x80196798u, 11u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196798u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801FC6D8u;  /* 0x80196798+9C: 0x3C04+0x2484 — copy dest ptr */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    psx_icache_fetch(cpu, 0x801967A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801BCB24u;  /* 0x801967A0+4: 0x3C02+0x2442 — CB24 area base */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 4;  /* 0x801967A8: 0x24030004 — CB26 byte = 4 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0 + 2, (uint8_t)v1);  /* 0x801967AC: 0xA0430002 — CB26 = 4 */
    psx_icache_fetch(cpu, 0x801967B0u);
    v1 = psx_cyc_load_byte(cpu, v0 + 2, 3, 0x4u);  /* 0x801967B0: 0x90430002 — v1 = CB26  mask=v0 */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x801967B4: 0x27A50018 — src = response buf */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0 + 1, (uint8_t)v1);  /* 0x801967B8: 0xA0430001 — CB25 = CB26 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int copy6d8_dst_null = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801967C0u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x801967C0: 0x24030007 — count = 7 */
    if (copy6d8_dst_null) {
        psx_check_interrupts_at(cpu, 0x801967E0u);
        goto b_801967e0;  /* taken: no dest -> next stage */
    } else {
        psx_check_interrupts_at(cpu, 0x801967C4u);
    }

    goto b_801967c4;
     b_801967c4:
    /* Copy-loop init for the 0x801FC6D8 dest: a2 = -1 (sentinel);
     * v1 = 7 count was set in the delay slot above. */
    if (psx_slice_block(cpu, 0x801967C4u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801967C4u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x801967C4: 0x2406FFFF — sentinel */
    /* fall through to block_801967C8 */

    goto b_801967c8;
     b_801967c8:
    /* 8-byte copy loop -> *0x801FC6D8 (dst=a0++, count v1--);
     * done -> next stage. */
    if (psx_slice_block(cpu, 0x801967C8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801967C8u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x801967C8: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x801967CC: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x801967D0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x801967D0: 0x2463FFFF — count-- */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_byte(a0, (uint8_t)v0);  /* 0x801967D4: 0xA0820000 — *dst = byte */
    psx_cyc_step(cpu, 0x48u);  /* mask=v1|a2 */
    int copy6d8_more = (v1 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x801967DC: 0x24840001 — dst++ */
    if (copy6d8_more) {
        psx_check_interrupts_at(cpu, 0x801967C8u);
        goto b_801967c8;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x801967E0u);
    }

    goto b_801967e0;
     b_801967e0:
    /* Next stage gate: if *0x801FC6D0 == NULL skip its copy; else
     * copy buf -> *0x801FC6D0, then ret 4. */
    if (psx_slice_block(cpu, 0x801967E0u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801967E0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6D0u;  /* 0x801967E0+4+8: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6d0b_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x801967EC: 0x27A50018 — src = response buf */
    if (copy6d0b_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196810u);
        goto b_80196810;  /* taken: no dest -> ret 4 */
    } else {
        psx_check_interrupts_at(cpu, 0x801967F0u);
    }

    goto b_801967f0;
     b_801967f0:
    /* Copy-loop init for the 0x801FC6D0 dest: a0 = 7, a2 = -1. */
    if (psx_slice_block(cpu, 0x801967F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801967F0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x801967F0: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x801967F4: 0x2406FFFF — sentinel */
    /* fall through to block_801967F8 */

    goto b_801967f8;
     b_801967f8:
    /* 8-byte copy loop -> *0x801FC6D0; done -> ret 4. */
    if (psx_slice_block(cpu, 0x801967F8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801967F8u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x801967F8: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x801967FC: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x80196800u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80196800: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196804: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6d0b_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x8019680C: 0x24630001 — dst++ */
    if (copy6d0b_more) {
        psx_check_interrupts_at(cpu, 0x801967F8u);
        goto b_801967f8;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196810u);
    }

    goto b_80196810;
     b_80196810:
    /* -> ret 4 (v0 = 4) via the epilogue. */
    if (psx_slice_block(cpu, 0x80196810u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196810u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4;  /* 0x80196814: 0x24020004 — return code 4 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196818:
    /* jtable case status5: CB25 = 5 then CB24 = CB25 (both = 5);
     * copy 8-byte buf -> *0x801FC6C8 when non-NULL, then the
     * *0x801FC6D0 copy stage, ret 6. */
    if (psx_slice_block(cpu, 0x80196818u, 11u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196818u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801FC6C8u;  /* 0x80196818+1C: 0x3C04+0x2484 — copy dest ptr */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    psx_icache_fetch(cpu, 0x80196820u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801BCB24u;  /* 0x80196820+24: 0x3C02+0x2442 — CB24 area base */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 5;  /* 0x80196828: 0x24030005 — CB25 byte = 5 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0 + 1, (uint8_t)v1);  /* 0x8019682C: 0xA0430001 — CB25 = 5 */
    psx_icache_fetch(cpu, 0x80196830u);
    v1 = psx_cyc_load_byte(cpu, v0 + 1, 3, 0x4u);  /* 0x80196830: 0x90430001 — v1 = CB25  mask=v0 */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x80196834: 0x27A50018 — src = response buf */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v0, (uint8_t)v1);  /* 0x80196838: 0xA0430000 — CB24 = CB25 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int copy6c8d_dst_null = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196840u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x80196840: 0x24030007 — count = 7 */
    if (copy6c8d_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196860u);
        goto b_80196860;  /* taken: no dest -> next stage */
    } else {
        psx_check_interrupts_at(cpu, 0x80196844u);
    }

    goto b_80196844;
     b_80196844:
    /* Copy-loop init for the 0x801FC6C8 dest: a2 = -1 (sentinel);
     * v1 = 7 count was set in the delay slot above. */
    if (psx_slice_block(cpu, 0x80196844u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196844u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x80196844: 0x2406FFFF — sentinel */
    /* fall through to block_80196848 */

    goto b_80196848;
     b_80196848:
    /* 8-byte copy loop -> *0x801FC6C8 (dst=a0++, count v1--);
     * done -> next stage. */
    if (psx_slice_block(cpu, 0x80196848u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196848u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x80196848: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x8019684C: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x80196850u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x80196850: 0x2463FFFF — count-- */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_byte(a0, (uint8_t)v0);  /* 0x80196854: 0xA0820000 — *dst = byte */
    psx_cyc_step(cpu, 0x48u);  /* mask=v1|a2 */
    int copy6c8d_more = (v1 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x8019685C: 0x24840001 — dst++ */
    if (copy6c8d_more) {
        psx_check_interrupts_at(cpu, 0x80196848u);
        goto b_80196848;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196860u);
    }

    goto b_80196860;
     b_80196860:
    /* Next stage gate: if *0x801FC6D0 == NULL skip its copy; else
     * copy buf -> *0x801FC6D0, then ret 6. */
    if (psx_slice_block(cpu, 0x80196860u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196860u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801FC6D0u;  /* 0x80196860+4+8: 0x3C03+0x2463 — copy dest ptr */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int copy6d0c_dst_null = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 24;  /* 0x8019686C: 0x27A50018 — src = response buf */
    if (copy6d0c_dst_null) {
        psx_check_interrupts_at(cpu, 0x80196890u);
        goto b_80196890;  /* taken: no dest -> ret 6 */
    } else {
        psx_check_interrupts_at(cpu, 0x80196870u);
    }

    goto b_80196870;
     b_80196870:
    /* Copy-loop init for the 0x801FC6D0 dest: a0 = 7, a2 = -1. */
    if (psx_slice_block(cpu, 0x80196870u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196870u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 7;  /* 0x80196870: 0x24040007 — count = 7 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = -1;  /* 0x80196874: 0x2406FFFF — sentinel */
    /* fall through to block_80196878 */

    goto b_80196878;
     b_80196878:
    /* 8-byte copy loop -> *0x801FC6D0; done -> ret 6. */
    if (psx_slice_block(cpu, 0x80196878u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196878u);
    v0 = psx_cyc_load_byte(cpu, a1, 2, 0x20u);  /* 0x80196878: 0x90A20000 — *src++  mask=a1 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1++;  /* 0x8019687C: 0x24A50001 — src++ */
    psx_icache_fetch(cpu, 0x80196880u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80196880: 0x2484FFFF — count-- */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196884: 0xA0620000 — *dst = byte */
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    int copy6d0c_more = (a0 != a2);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1++;  /* 0x8019688C: 0x24630001 — dst++ */
    if (copy6d0c_more) {
        psx_check_interrupts_at(cpu, 0x80196878u);
        goto b_80196878;  /* taken: next byte */
    } else {
        psx_check_interrupts_at(cpu, 0x80196890u);
    }

    goto b_80196890;
     b_80196890:
    /* -> ret 6 (v0 = 6) via the epilogue. */
    if (psx_slice_block(cpu, 0x80196890u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196890u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 6;  /* 0x80196894: 0x24020006 — return code 6 */
    psx_check_interrupts_at(cpu, 0x801968B8u);
    goto b_801968b8;  /* j epilogue */

     b_80196898:
    /* Default case (bad status): cd_str_print(fmt @0x801257F8) then
     * printf_forward_guest(fmt @0x8012580C, status) -> ret 0. */
    if (psx_slice_block(cpu, 0x80196898u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196898u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80196898: 0x3C048012 — string base */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801968A4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801968A0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22520;  /* 0x801968A0: 0x248457F8 — a0 = str @0x801257F8 */
    psx_check_interrupts_at(cpu, 0x80197AD0u);
    cpu->pc = 0x80197AD0u; return v0;  /* CPS jal -> cd_str_print (0x80197AD0) */

     b_801968a4:
    /* a1 = saved status byte; printf_forward_guest(fmt @0x8012580C). */
    if (psx_slice_block(cpu, 0x801968A4u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801968A4u);
    a1 = psx_cyc_load_byte(cpu, sp + 16, 5, 0x20000000u);  /* 0x801968A4: 0x93A50010 — saved status  mask=sp */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x801968A8: 0x3C048012 — string base */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801968B4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801968B0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22540;  /* 0x801968B0: 0x2484580C — a0 = fmt @0x8012580C */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_801968b4:
    /* ret-0 tail: v0 = 0, fall into the epilogue. */
    if (psx_slice_block(cpu, 0x801968B4u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801968B4u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801968B4: 0x00001021 — return code 0 */
    /* fall through to block_801968B8 */

    goto b_801968b8;
     b_801968b8:
    /* Epilogue: restore ra/s1/s0, sp += 0x30, jr ra. */
    if (psx_slice_block(cpu, 0x801968B8u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801968B8u);
    ra = psx_cyc_load_word(cpu, sp + 40, 31, 0x20000000u);  /* 0x801968B8: 0x8FBF0028 — restore ra  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 36, 17, 0x20000000u);  /* 0x801968BC: 0x8FB10024 — restore s1  mask=sp */
    psx_icache_fetch(cpu, 0x801968C0u);
    s0 = psx_cyc_load_word(cpu, sp + 32, 16, 0x20000000u);  /* 0x801968C0: 0x8FB00020 — restore s0  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801968C4 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 48;  /* 0x801968C8: 0x27BD0030 — pop frame */
    psx_check_interrupts_at(cpu, jt_801968C4);
    cpu->pc = jt_801968C4; return v0;  /* CPS: jr $ra */
}



/* ======== cd_cmd_issue_cps (guest 0x80196E14) ========
 * CD command issue + synchronous result wait — the load-bearing state
 * machine behind the cd.c cd_cmd_issue() thunk (which forwards via
 * call_guest4 -> clean dispatch). Timing-faithful port of the
 * cpst_80196e14 CPS transliteration: all psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at calls verbatim, cpu->pc
 * resume-switch contract preserved. 53 CPS continuation addrs
 * registered in clean_cps.map. */

uint32_t cd_cmd_issue_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return 0;

    /* Address: 0x80196E14, Size: 1036 bytes, Blocks: 53 */
  if (cpu->pc == 0x80196E78u) { cpu->pc = 0; goto b_80196e78; }
  if (cpu->pc == 0x80196ECCu) { cpu->pc = 0; goto b_80196ecc; }
  if (cpu->pc == 0x80196EDCu) { cpu->pc = 0; goto b_80196edc; }
  if (cpu->pc == 0x80196FD8u) { cpu->pc = 0; goto b_80196fd8; }
  if (cpu->pc == 0x80197030u) { cpu->pc = 0; goto b_80197030; }
  if (cpu->pc == 0x80197080u) { cpu->pc = 0; goto b_80197080; }
  if (cpu->pc == 0x801970CCu) { cpu->pc = 0; goto b_801970cc; }
  if (cpu->pc == 0x801970D4u) { cpu->pc = 0; goto b_801970d4; }
  if (cpu->pc == 0x801970F0u) { cpu->pc = 0; goto b_801970f0; }
  if (cpu->pc == 0x80197118u) { cpu->pc = 0; goto b_80197118; }
  if (cpu->pc == 0x80197150u) { cpu->pc = 0; goto b_80197150; }
  if (cpu->pc == 0x80197180u) { cpu->pc = 0; goto b_80197180; }
  if (cpu->pc == 0x80196E58u) { cpu->pc = 0; goto b_80196e58; }
  if (cpu->pc == 0x80196E98u) { cpu->pc = 0; goto b_80196e98; }
  if (cpu->pc == 0x80196EA0u) { cpu->pc = 0; goto b_80196ea0; }
  if (cpu->pc == 0x80196EB4u) { cpu->pc = 0; goto b_80196eb4; }
  if (cpu->pc == 0x80196ED4u) { cpu->pc = 0; goto b_80196ed4; }
  if (cpu->pc == 0x80196EECu) { cpu->pc = 0; goto b_80196eec; }
  if (cpu->pc == 0x80196EF4u) { cpu->pc = 0; goto b_80196ef4; }
  if (cpu->pc == 0x80196F14u) { cpu->pc = 0; goto b_80196f14; }
  if (cpu->pc == 0x80196F1Cu) { cpu->pc = 0; goto b_80196f1c; }
  if (cpu->pc == 0x80196F24u) { cpu->pc = 0; goto b_80196f24; }
  if (cpu->pc == 0x80196F30u) { cpu->pc = 0; goto b_80196f30; }
  if (cpu->pc == 0x80196F58u) { cpu->pc = 0; goto b_80196f58; }
  if (cpu->pc == 0x80196F5Cu) { cpu->pc = 0; goto b_80196f5c; }
  if (cpu->pc == 0x80196F84u) { cpu->pc = 0; goto b_80196f84; }
  if (cpu->pc == 0x80196F8Cu) { cpu->pc = 0; goto b_80196f8c; }
  if (cpu->pc == 0x80196FB4u) { cpu->pc = 0; goto b_80196fb4; }
  if (cpu->pc == 0x80196FD0u) { cpu->pc = 0; goto b_80196fd0; }
  if (cpu->pc == 0x80197010u) { cpu->pc = 0; goto b_80197010; }
  if (cpu->pc == 0x80197028u) { cpu->pc = 0; goto b_80197028; }
  if (cpu->pc == 0x80197048u) { cpu->pc = 0; goto b_80197048; }
  if (cpu->pc == 0x80197074u) { cpu->pc = 0; goto b_80197074; }
  if (cpu->pc == 0x801970DCu) { cpu->pc = 0; goto b_801970dc; }
  if (cpu->pc == 0x801970E0u) { cpu->pc = 0; goto b_801970e0; }
  if (cpu->pc == 0x801970E8u) { cpu->pc = 0; goto b_801970e8; }
  if (cpu->pc == 0x801970F8u) { cpu->pc = 0; goto b_801970f8; }
  if (cpu->pc == 0x80197110u) { cpu->pc = 0; goto b_80197110; }
  if (cpu->pc == 0x80197124u) { cpu->pc = 0; goto b_80197124; }
  if (cpu->pc == 0x8019712Cu) { cpu->pc = 0; goto b_8019712c; }
  if (cpu->pc == 0x80197140u) { cpu->pc = 0; goto b_80197140; }
  if (cpu->pc == 0x80197154u) { cpu->pc = 0; goto b_80197154; }
  if (cpu->pc == 0x8019715Cu) { cpu->pc = 0; goto b_8019715c; }
  if (cpu->pc == 0x80197170u) { cpu->pc = 0; goto b_80197170; }
  if (cpu->pc == 0x80197188u) { cpu->pc = 0; goto b_80197188; }
  if (cpu->pc == 0x80197198u) { cpu->pc = 0; goto b_80197198; }
  if (cpu->pc == 0x801971A8u) { cpu->pc = 0; goto b_801971a8; }
  if (cpu->pc == 0x801971B8u) { cpu->pc = 0; goto b_801971b8; }
  if (cpu->pc == 0x801971BCu) { cpu->pc = 0; goto b_801971bc; }
  if (cpu->pc == 0x801971D4u) { cpu->pc = 0; goto b_801971d4; }
  if (cpu->pc == 0x801971F0u) { cpu->pc = 0; goto b_801971f0; }
  if (cpu->pc == 0x801971F8u) { cpu->pc = 0; goto b_801971f8; }

  cpu->pc = 0;
    /* Prologue + gate: sp -= 56, save s0-s6/ra; s1=a0 cmd class, s0=a1 params, s6=a2 dst, s2=a3 src. v0 = *0x801BC860; if >= 2 detour via B80196E58 warn-print. */
    if (psx_slice_block(cpu, 0x80196E14u, 17u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196E14u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196E14: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x80196E18: 0x8C42C850  mask=v0 */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 56;  /* 0x80196E1C: 0x27BDFFC8 */
    psx_icache_fetch(cpu, 0x80196E20u);
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 24, s0);  /* 0x80196E20: 0xAFB00018 */
    psx_cyc_step(cpu, 0x10021u);  /* mask=a1|s0 */
    s0 = a1;  /* 0x80196E24: 0x00A08021 */
    psx_cyc_step(cpu, 0x20400000u);  /* mask=s6|sp */
    cpu->write_word(sp + 48, s6);  /* 0x80196E28: 0xAFB60030 */
    psx_cyc_step(cpu, 0x400041u);  /* mask=a2|s6 */
    s6 = a2;  /* 0x80196E2C: 0x00C0B021 */
    psx_icache_fetch(cpu, 0x80196E30u);
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 32, s2);  /* 0x80196E30: 0xAFB20020 */
    psx_cyc_step(cpu, 0x40081u);  /* mask=a3|s2 */
    s2 = a3;  /* 0x80196E34: 0x00E09021 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 28, s1);  /* 0x80196E38: 0xAFB1001C */
    psx_cyc_step(cpu, 0x20011u);  /* mask=a0|s1 */
    s1 = a0;  /* 0x80196E3C: 0x00808821 */
    psx_icache_fetch(cpu, 0x80196E40u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 52, ra);  /* 0x80196E40: 0xAFBF0034 */
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 44, s5);  /* 0x80196E44: 0xAFB5002C */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 40, s4);  /* 0x80196E48: 0xAFB40028 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 2;  /* 0x80196E4C: 0x28420002 */
    psx_icache_fetch(cpu, 0x80196E50u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cd_state_ge_2 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 36, s3);  /* 0x80196E54: 0xAFB30024 */
    if (cd_state_ge_2) {
        psx_check_interrupts_at(cpu, 0x80196E78u);
        goto b_80196e78;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196E58u);
    }

    goto b_80196e58;
     b_80196e58:
    /* Warn: printf_forward_guest(fmt @0x80125840, u32 name_tbl[(s1 & 0xFF)] @0x801BC864). */
    if (psx_slice_block(cpu, 0x80196E58u, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196E58u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = s1 & 0x00FF;  /* 0x80196E58: 0x322200FF */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80196E5C: 0x00021080 */
    psx_icache_fetch(cpu, 0x80196E60u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196E60: 0x3C05801C */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 += v0;  /* 0x80196E64: 0x00A22821 */
    a1 = psx_cyc_load_word(cpu, a1 + -14228, 5, 0x20u);  /* 0x80196E68: 0x8CA5C86C  mask=a1 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196E6C: 0x3C048012 */
    psx_icache_fetch(cpu, 0x80196E70u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196E78u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22592;  /* 0x80196E74: 0x24845840 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80196e78:
    /* Handler dispatch: v0 = u32 tbl @0x801BCA8C[(s1 & 0xFF)] (class*4 + 0x801C0000 - 13684); NULL -> B80196ED4. */
    if (psx_slice_block(cpu, 0x80196E78u, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196E78u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = s1 & 0x00FF;  /* 0x80196E78: 0x322200FF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = v0 << 2;  /* 0x80196E7C: 0x00021880 */
    psx_icache_fetch(cpu, 0x80196E80u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196E80: 0x3C02801C */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x80196E84: 0x00431021 */
    v0 = psx_cyc_load_word(cpu, v0 + -13684, 2, 0x4u);  /* 0x80196E88: 0x8C42CA8C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196E8C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80196E90u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int handler_null = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80196E94: 0x00002021 */
    if (handler_null) {
        psx_check_interrupts_at(cpu, 0x80196ED4u);
        goto b_80196ed4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196E98u);
    }

    goto b_80196e98;
     b_80196e98:
    /* params (s0) != NULL -> B80196ED4 proceed; == NULL -> B80196EA0 error check. */
    if (psx_slice_block(cpu, 0x80196E98u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196E98u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int params_nonnull = (s0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196E9C: 0x00000000 */
    if (params_nonnull) {
        psx_check_interrupts_at(cpu, 0x80196ED4u);
        goto b_80196ed4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196EA0u);
    }

    goto b_80196ea0;
     b_80196ea0:
    /* Error gate: *0x801BC860 <= 0 -> ret -2 (v0=-2 in delay slot); else B80196EB4 warn then ret -2. */
    if (psx_slice_block(cpu, 0x80196EA0u, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196EA0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196EA0: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x80196EA4: 0x8C42C850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196EA8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int param_len_nonpos = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196EB0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -2;  /* 0x80196EB0: 0x2402FFFE */
    if (param_len_nonpos) {
        psx_check_interrupts_at(cpu, 0x801971F8u);
        goto b_801971f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196EB4u);
    }

    goto b_80196eb4;
     b_80196eb4:
    /* Warn2: printf_forward_guest(fmt @0x80125848, name_tbl[(s1 & 0xFF)]) -> ret -2 via B80196ECC. */
    if (psx_slice_block(cpu, 0x80196EB4u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196EB4u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196EB4: 0x3C05801C */
    psx_cyc_step(cpu, 0x28u);  /* mask=v1|a1 */
    a1 += v1;  /* 0x80196EB8: 0x00A32821 */
    a1 = psx_cyc_load_word(cpu, a1 + -14228, 5, 0x20u);  /* 0x80196EBC: 0x8CA5C86C  mask=a1 */
    psx_icache_fetch(cpu, 0x80196EC0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196EC0: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196ECCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22600;  /* 0x80196EC8: 0x24845848 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80196ecc:
    /* ret -2 tail: v0 = -2 -> epilogue B801971F8. */
    if (psx_slice_block(cpu, 0x80196ECCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196ECCu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196ED0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -2;  /* 0x80196ED0: 0x2402FFFE */
    psx_check_interrupts_at(cpu, 0x801971F8u);
    goto b_801971f8;  /* j */

     b_80196ed4:
    /* jal cpst_801968cc (a1 = 0) — pre-issue hook; resume B80196EDC. */
    if (psx_slice_block(cpu, 0x80196ED4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196ED4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196EDCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = zero;  /* 0x80196ED8: 0x00002821 */
    psx_check_interrupts_at(cpu, 0x801968CCu);
    cpu->pc = 0x801968CCu; return v0;  /* CPS jal -> cpst_801968cc */

     b_80196edc:
    /* Post-hook: class = s1 & 0xFF; class == 2 -> B80196EEC copy params; else straight to B80196F1C. */
    if (psx_slice_block(cpu, 0x80196EDCu, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196EDCu);
    psx_cyc_step(cpu, 0x20008u);  /* mask=v1|s1 */
    v1 = s1 & 0x00FF;  /* 0x80196EDC: 0x322300FF */
    psx_icache_fetch(cpu, 0x80196EE0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x80196EE0: 0x24020002 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int class_ne_2 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 14;  /* 0x80196EE8: 0x2402000E */
    if (class_ne_2) {
        psx_check_interrupts_at(cpu, 0x80196F1Cu);
        goto b_80196f1c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196EECu);
    }

    goto b_80196eec;
     b_80196eec:
    /* class-2 param copy init: a0 = 0 -> B80196EF4 loop. */
    if (psx_slice_block(cpu, 0x80196EECu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196EECu);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80196EEC: 0x00002021 */
    psx_icache_fetch(cpu, 0x80196EF0u);
    psx_cyc_step(cpu, 0x10014u);  /* mask=v0|a0|s0 */
    v0 = s0 + a0;  /* 0x80196EF0: 0x02041021 */
    /* fall through to block_80196EF4 */

    goto b_80196ef4;
     b_80196ef4:
    /* Copy s0[a0] -> 0x801BC860[a0] for a0 = 0..3 (4-byte param block). */
    if (psx_slice_block(cpu, 0x80196EF4u, 8u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196EF4u);
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80196EF4: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196EF8: 0x3C01801C */
    psx_cyc_step(cpu, 0x12u);  /* mask=at|a0 */
    at += a0;  /* 0x80196EFC: 0x00240821 */
    psx_icache_fetch(cpu, 0x80196F00u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_byte(at + -14240, (uint8_t)v0);  /* 0x80196F00: 0xA022C860 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80196F04: 0x24840001 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = (int32_t)a0 < 4;  /* 0x80196F08: 0x28820004 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int copy4_more = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196F10u);
    psx_cyc_step(cpu, 0x10014u);  /* mask=v0|a0|s0 */
    v0 = s0 + a0;  /* 0x80196F10: 0x02041021 */
    if (copy4_more) {
        psx_check_interrupts_at(cpu, 0x80196EF4u);
        goto b_80196ef4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196F14u);
    }

    goto b_80196f14;
     b_80196f14:
    /* Reload class = s1 & 0xFF, v0 = 14 -> B80196F1C. */
    if (psx_slice_block(cpu, 0x80196F14u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F14u);
    psx_cyc_step(cpu, 0x20008u);  /* mask=v1|s1 */
    v1 = s1 & 0x00FF;  /* 0x80196F14: 0x322300FF */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 14;  /* 0x80196F18: 0x2402000E */
    /* fall through to block_80196F1C */

    goto b_80196f1c;
     b_80196f1c:
    /* class != 14 -> B80196F30; == 14 -> B80196F24 extra byte. */
    if (psx_slice_block(cpu, 0x80196F1Cu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F1Cu);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int class_ne_14 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196F20u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196F20: 0x00000000 */
    if (class_ne_14) {
        psx_check_interrupts_at(cpu, 0x80196F30u);
        goto b_80196f30;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196F24u);
    }

    goto b_80196f24;
     b_80196f24:
    /* class 14: s0[0] -> 0x801BC864 (extra param byte). */
    if (psx_slice_block(cpu, 0x80196F24u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F24u);
    v0 = psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80196F24: 0x92020000  mask=s0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F28: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_byte(at + -14236, (uint8_t)v0);  /* 0x80196F2C: 0xA022C864 */
    /* fall through to block_80196F30 */

    goto b_80196f30;
     b_80196f30:
    /* Clear status bytes *0x801BCB0C (and *0x801BCB0D if per-class slot @0x801BC98C[class] != NULL); a0 = class*4. */
    if (psx_slice_block(cpu, 0x80196F30u, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F30u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F30: 0x3C05801C */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 13532;  /* 0x80196F34: 0x24A5CB24 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    a0 = v1 << 2;  /* 0x80196F38: 0x00032080 */
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    cpu->write_byte(a1, (uint8_t)zero);  /* 0x80196F3C: 0xA0A00000 */
    psx_icache_fetch(cpu, 0x80196F40u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F40: 0x3C02801C */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 += a0;  /* 0x80196F44: 0x00441021 */
    v0 = psx_cyc_load_word(cpu, v0 + -13940, 2, 0x4u);  /* 0x80196F48: 0x8C42C98C  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F4C: 0x3C03801C */
    psx_icache_fetch(cpu, 0x80196F50u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int class_slot_null = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 -= 13940;  /* 0x80196F54: 0x2463C98C */
    if (class_slot_null) {
        psx_check_interrupts_at(cpu, 0x80196F5Cu);
        goto b_80196f5c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196F58u);
    }

    goto b_80196f58;
     b_80196f58:
    /* class slot non-NULL: also clear *0x801BCB0D. */
    if (psx_slice_block(cpu, 0x80196F58u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F58u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    cpu->write_byte(a1 + 1, (uint8_t)zero);  /* 0x80196F58: 0xA0A00001 */
    /* fall through to block_80196F5C */

    goto b_80196f5c;
     b_80196f5c:
    /* *0x801BCB0C cell = 0; slot = tbl @0x801BCA8C[class]; if slot <= 0 skip param copy -> B80196FB4. */
    if (psx_slice_block(cpu, 0x80196F5Cu, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F5Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F5C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80196F60u);
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x80196F60: 0x8C42CB0C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196F64: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80196F68: 0xA0400000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v1 + 256;  /* 0x80196F6C: 0x24620100 */
    psx_icache_fetch(cpu, 0x80196F70u);
    psx_cyc_step(cpu, 0x1Cu);  /* mask=v0|v1|a0 */
    v1 = a0 + v0;  /* 0x80196F70: 0x00821821 */
    v0 = psx_cyc_load_word(cpu, v1, 2, 0x8u);  /* 0x80196F74: 0x8C620000  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196F78: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int slot_count_nonpos = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196F80u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80196F80: 0x00002021 */
    if (slot_count_nonpos) {
        psx_check_interrupts_at(cpu, 0x80196FB4u);
        goto b_80196fb4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196F84u);
    }

    goto b_80196f84;
     b_80196f84:
    /* Param copy setup: a1 = &slot; v0 = s0 + a0 (src byte ptr). */
    if (psx_slice_block(cpu, 0x80196F84u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F84u);
    psx_cyc_step(cpu, 0x29u);  /* mask=v1|a1 */
    a1 = v1;  /* 0x80196F84: 0x00602821 */
    psx_cyc_step(cpu, 0x10014u);  /* mask=v0|a0|s0 */
    v0 = s0 + a0;  /* 0x80196F88: 0x02041021 */
    /* fall through to block_80196F8C */

    goto b_80196f8c;
     b_80196f8c:
    /* Copy loop: *(*0x801BCB14) = s0[a0]; a0++; while a0 < *slot. */
    if (psx_slice_block(cpu, 0x80196F8Cu, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196F8Cu);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196F8C: 0x3C03801C */
    psx_icache_fetch(cpu, 0x80196F90u);
    v1 = psx_cyc_load_word(cpu, v1 + -13548, 3, 0x8u);  /* 0x80196F90: 0x8C63CB14  mask=v1 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80196F94: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80196F98: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80196F9C: 0xA0620000 */
    psx_icache_fetch(cpu, 0x80196FA0u);
    v0 = psx_cyc_load_word(cpu, a1, 2, 0x20u);  /* 0x80196FA0: 0x8CA20000  mask=a1 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80196FA4: 0x24840001 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = (int32_t)a0 < (int32_t)v0;  /* 0x80196FA8: 0x0082102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int param_copy_more = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80196FB0u);
    psx_cyc_step(cpu, 0x10014u);  /* mask=v0|a0|s0 */
    v0 = s0 + a0;  /* 0x80196FB0: 0x02041021 */
    if (param_copy_more) {
        psx_check_interrupts_at(cpu, 0x80196F8Cu);
        goto b_80196f8c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196FB4u);
    }

    goto b_80196fb4;
     b_80196fb4:
    /* Publish: *0x801BC865 = class; **0x801BCB10 = class; s2 != NULL -> ret 0, else B80196FD0. */
    if (psx_slice_block(cpu, 0x80196FB4u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196FB4u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196FB4: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13552, 2, 0x4u);  /* 0x80196FB8: 0x8C42CB10  mask=v0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196FBC: 0x3C01801C */
    psx_icache_fetch(cpu, 0x80196FC0u);
    psx_cyc_step(cpu, 0x20002u);  /* mask=at|s1 */
    cpu->write_byte(at + -14235, (uint8_t)s1);  /* 0x80196FC0: 0xA031C865 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_byte(v0, (uint8_t)s1);  /* 0x80196FC4: 0xA0510000 */
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    int src_nonnull = (s2 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80196FCC: 0x00001021 */
    if (src_nonnull) {
        psx_check_interrupts_at(cpu, 0x801971F8u);
        goto b_801971f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80196FD0u);
    }

    goto b_80196fd0;
     b_80196fd0:
    /* jal cpst_8019a460(a0 = -1); resume B80196FD8. */
    if (psx_slice_block(cpu, 0x80196FD0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196FD0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80196FD8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80196FD4: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80196fd8:
    /* Post-call: *0x802039E0 = ret + 960; *0x802039E4 = 0; *0x802039E8 = str @0x80125858; *0x801BCB0C != 0 -> B801971A8 else B80197010. */
    if (psx_slice_block(cpu, 0x80196FD8u, 14u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80196FD8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 960;  /* 0x80196FD8: 0x244203C0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80196FDC: 0x3C04801C */
    psx_icache_fetch(cpu, 0x80196FE0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 13532;  /* 0x80196FE0: 0x2484CB24 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196FE4: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14624, v0);  /* 0x80196FE8: 0xAC22C6E0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80196FEC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80196FF0u);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14620, zero);  /* 0x80196FF0: 0xAC20C6E4 */
    v1 = psx_cyc_load_byte(cpu, a0, 3, 0x10u);  /* 0x80196FF4: 0x90830000  mask=a0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x80196FF8: 0x3C028012 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 += 22616;  /* 0x80196FFC: 0x24425858 */
    psx_icache_fetch(cpu, 0x80197000u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80197000: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14616, v0);  /* 0x80197004: 0xAC22C6E8 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int flag_cb24_set = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x400041u);  /* mask=a2|s6 */
    a2 = s6;  /* 0x8019700C: 0x02C03021 */
    if (flag_cb24_set) {
        psx_check_interrupts_at(cpu, 0x801971A8u);
        goto b_801971a8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197010u);
    }

    goto b_80197010;
     b_80197010:
    /* s5 = 0x801BC864, s3 = 0x801BC8EC, s2 = 0x801BCB0C, s4 = 0x801BCB0D; s2save = a0. */
    if (psx_slice_block(cpu, 0x80197010u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197010u);
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80197010: 0x3C15801C */
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 -= 14228;  /* 0x80197014: 0x26B5C86C */
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80197018: 0x3C13801C */
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3 -= 14100;  /* 0x8019701C: 0x2673C8EC */
    psx_icache_fetch(cpu, 0x80197020u);
    psx_cyc_step(cpu, 0x40011u);  /* mask=a0|s2 */
    s2 = a0;  /* 0x80197020: 0x00809021 */
    psx_cyc_step(cpu, 0x140000u);  /* mask=s2|s4 */
    s4 = s2 + 1;  /* 0x80197024: 0x26540001 */
    /* fall through to block_80197028 */

    goto b_80197028;
     b_80197028:
    /* jal cpst_8019a460(a0 = -1) again; resume B80197030. */
    if (psx_slice_block(cpu, 0x80197028u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197028u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80197030u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x8019702C: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return v0;  /* CPS jal -> cpst_8019a460 */

     b_80197030:
    /* if *(u32*)0x802039E0 < ret -> B80197074 (str_print @0x801257A4); else B80197048. */
    if (psx_slice_block(cpu, 0x80197030u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197030u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80197030: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14624, 3, 0x8u);  /* 0x80197034: 0x8C63C6E0  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197038: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x8019703C: 0x0062182A */
    psx_icache_fetch(cpu, 0x80197040u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int ctr_e0_below = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197044: 0x00000000 */
    if (ctr_e0_below) {
        psx_check_interrupts_at(cpu, 0x80197074u);
        goto b_80197074;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197048u);
    }

    goto b_80197048;
     b_80197048:
    /* ++*0x802039E4; if old <= 0x3C0000 -> B801970DC (v0=0) else B80197074 print. */
    if (psx_slice_block(cpu, 0x80197048u, 11u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197048u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80197048: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14620, 2, 0x4u);  /* 0x8019704C: 0x8C42C6E4  mask=v0 */
    psx_icache_fetch(cpu, 0x80197050u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197050: 0x00000000 */
    psx_cyc_step(cpu, 0xDu);  /* mask=v0|v1 */
    v1 = v0;  /* 0x80197054: 0x00401821 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80197058: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019705C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80197060u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14620, v0);  /* 0x80197060: 0xAC22C6E4 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x003C0000u;  /* 0x003C0000 */  /* 0x80197064: 0x3C02003C */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v0 < (int32_t)v1;  /* 0x80197068: 0x0043102A */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ctr_e4_over = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80197070u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197070: 0x00000000 */
    if (ctr_e4_over) {
        psx_check_interrupts_at(cpu, 0x801970DCu);
        goto b_801970dc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197074u);
    }

    goto b_80197074;
     b_80197074:
    /* cd_str_print(str @0x801257A4) — rate-limit/overflow diagnostic; resume B80197080. */
    if (psx_slice_block(cpu, 0x80197074u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197074u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80197074: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80197080u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22436;  /* 0x8019707C: 0x248457A4 */
    psx_check_interrupts_at(cpu, 0x80197AD0u);
    cpu->pc = 0x80197AD0u; return v0;  /* CPS jal -> cd_str_print (0x80197AD0) */

     b_80197080:
    /* Diagnostic dump: printf_forward_guest(fmt @0x801257B4, ...) pulling params via s2/s3/s5 tables; resume B801970CC. */
    if (psx_slice_block(cpu, 0x80197080u, 19u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197080u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x80197080: 0x92440000  mask=s2 */
    v0 = psx_cyc_load_byte(cpu, s2 + 1, 2, 0x40000u);  /* 0x80197084: 0x92420001  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80197088: 0x3C058020 */
    a1 = psx_cyc_load_word(cpu, a1 + -14616, 5, 0x20u);  /* 0x8019708C: 0x8CA5C6E8  mask=a1 */
    psx_icache_fetch(cpu, 0x80197090u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x80197090: 0x00021080 */
    psx_cyc_step(cpu, 0x80004u);  /* mask=v0|s3 */
    v0 += s3;  /* 0x80197094: 0x00531021 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 <<= 2;  /* 0x80197098: 0x00042080 */
    v1 = psx_cyc_load_word(cpu, v0, 3, 0x4u);  /* 0x8019709C: 0x8C430000  mask=v0 */
    psx_icache_fetch(cpu, 0x801970A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801970A0: 0x3C02801C */
    v0 = psx_cyc_load_byte(cpu, v0 + -14235, 2, 0x4u);  /* 0x801970A4: 0x9042C865  mask=v0 */
    psx_cyc_step(cpu, 0x80010u);  /* mask=a0|s3 */
    a0 += s3;  /* 0x801970A8: 0x00932021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801970AC: 0x00021080 */
    psx_icache_fetch(cpu, 0x801970B0u);
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    v0 += s5;  /* 0x801970B0: 0x00551021 */
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_word(sp + 16, v1);  /* 0x801970B4: 0xAFA30010 */
    a2 = psx_cyc_load_word(cpu, v0, 6, 0x4u);  /* 0x801970B8: 0x8C460000  mask=v0 */
    a3 = psx_cyc_load_word(cpu, a0, 7, 0x10u);  /* 0x801970BC: 0x8C870000  mask=a0 */
    psx_icache_fetch(cpu, 0x801970C0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x801970C0: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801970CCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 22452;  /* 0x801970C8: 0x248457B4 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return v0;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_801970cc:
    /* jal cd_cmd_state_reset (0x801972A8); resume B801970D4 (v0 = -1 -> ret -1). */
    if (psx_slice_block(cpu, 0x801970CCu, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970CCu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801970D4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801970D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801970D0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801972A8u);
    cpu->pc = 0x801972A8u; return v0;  /* CPS jal -> cd_cmd_state_reset (0x801972A8) */

     b_801970d4:
    /* ret -1 tail: v0 = -1 -> B801970E0. */
    if (psx_slice_block(cpu, 0x801970D4u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970D4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x801970D8: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x801970E0u);
    goto b_801970e0;  /* j */

     b_801970dc:
    /* ret 0 tail: v0 = 0 -> B801970E0. */
    if (psx_slice_block(cpu, 0x801970DCu, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970DCu);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801970DC: 0x00001021 */
    /* fall through to block_801970E0 */

    goto b_801970e0;
     b_801970e0:
    /* Return-code gate: v0 != 0 -> epilogue ret; == 0 -> B801970E8. */
    if (psx_slice_block(cpu, 0x801970E0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970E0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int retcode_nonzero = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x801970E4: 0x2402FFFF */
    if (retcode_nonzero) {
        psx_check_interrupts_at(cpu, 0x801971F8u);
        goto b_801971f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801970E8u);
    }

    goto b_801970e8;
     b_801970e8:
    /* jal cd_intc_busy_read; resume B801970F0. */
    if (psx_slice_block(cpu, 0x801970E8u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970E8u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801970F0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801970EC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A7D4u);
    cpu->pc = 0x8019A7D4u; return v0;  /* CPS jal -> cd_intc_busy_read (0x8019A7D4) */

     b_801970f0:
    /* cd_intc_busy_read() == 0 -> B80197198 status poll; != 0 -> B801970F8. */
    if (psx_slice_block(cpu, 0x801970F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970F0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int intc_busy = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801970F4: 0x00000000 */
    if (intc_busy) {
        psx_check_interrupts_at(cpu, 0x80197198u);
        goto b_80197198;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801970F8u);
    }

    goto b_801970f8;
     b_801970f8:
    /* s1 = **0x801BCB0C & 3 (status bits) -> B80197110. */
    if (psx_slice_block(cpu, 0x801970F8u, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801970F8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801970F8: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x801970FC: 0x8C42CB0C  mask=v0 */
    psx_icache_fetch(cpu, 0x80197100u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197100: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x80197104: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197108: 0x00000000 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    s1 = v0 & 0x0003;  /* 0x8019710C: 0x30510003 */
    /* fall through to block_80197110 */

    goto b_80197110;
     b_80197110:
    /* jal cpst_80196370 (= cd_response_process_cps) — fetch response; resume B80197118, s0 = result. */
    if (psx_slice_block(cpu, 0x80197110u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197110u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80197118u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197114: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80196370u);
    cpu->pc = 0x80196370u; return v0;  /* CPS jal -> cpst_80196370 */

     b_80197118:
    /* s0 = response result; == 0 -> B80197188; else test status bits. */
    if (psx_slice_block(cpu, 0x80197118u, 3u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197118u);
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    s0 = v0;  /* 0x80197118: 0x00408021 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int resp_result_zero = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80197120u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0004;  /* 0x80197120: 0x32020004 */
    if (resp_result_zero) {
        psx_check_interrupts_at(cpu, 0x80197188u);
        goto b_80197188;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197124u);
    }

    goto b_80197124;
     b_80197124:
    /* (s0 & 4) == 0 -> B80197154; else B8019712C. */
    if (psx_slice_block(cpu, 0x80197124u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197124u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int stat_bit4_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80197128: 0x32020002 */
    if (stat_bit4_clear) {
        psx_check_interrupts_at(cpu, 0x80197154u);
        goto b_80197154;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019712Cu);
    }

    goto b_8019712c;
     b_8019712c:
    /* *0x801BC84C == NULL -> B80197150; else B80197140 jalr callback. */
    if (psx_slice_block(cpu, 0x8019712Cu, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019712Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019712C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80197130u);
    v0 = psx_cyc_load_word(cpu, v0 + -14260, 2, 0x4u);  /* 0x80197130: 0x8C42C84C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197134: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb84c_null = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019713C: 0x00000000 */
    if (cb84c_null) {
        psx_check_interrupts_at(cpu, 0x80197150u);
        goto b_80197150;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197140u);
    }

    goto b_80197140;
     b_80197140:
    /* jalr *0x801BC84C(a0 = *s4, a1 = 0x802039D0) — class callback; resume B80197150. */
    if (psx_slice_block(cpu, 0x80197140u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197140u);
    a0 = psx_cyc_load_byte(cpu, s4, 4, 0x100000u);  /* 0x80197140: 0x92840000  mask=s4 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80197144: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t cb84c_fn = v0;  /* latch indirect target before delay slot */
    ra = 0x80197150u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14640;  /* 0x8019714C: 0x24A5C6D0 */
    psx_check_interrupts_at(cpu, cb84c_fn);
    cpu->pc = cb84c_fn; return v0;  /* CPS jalr */

     b_80197150:
    /* v0 = s0 & 2 -> B80197154. */
    if (psx_slice_block(cpu, 0x80197150u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197150u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 & 0x0002;  /* 0x80197150: 0x32020002 */
    /* fall through to block_80197154 */

    goto b_80197154;
     b_80197154:
    /* (s0 & 2) == 0 -> B80197110 poll loop; else B8019715C. */
    if (psx_slice_block(cpu, 0x80197154u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197154u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int stat_bit2_clear = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197158: 0x00000000 */
    if (stat_bit2_clear) {
        psx_check_interrupts_at(cpu, 0x80197110u);
        goto b_80197110;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019715Cu);
    }

    goto b_8019715c;
     b_8019715c:
    /* *0x801BC848 == NULL -> B80197110 loop; else B80197170 jalr. */
    if (psx_slice_block(cpu, 0x8019715Cu, 5u, 0)) return v0;
    psx_icache_fetch(cpu, 0x8019715Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019715C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80197160u);
    v0 = psx_cyc_load_word(cpu, v0 + -14264, 2, 0x4u);  /* 0x80197160: 0x8C42C848  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197164: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cb848_null = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019716C: 0x00000000 */
    if (cb848_null) {
        psx_check_interrupts_at(cpu, 0x80197110u);
        goto b_80197110;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80197170u);
    }

    goto b_80197170;
     b_80197170:
    /* jalr *0x801BC848(a0 = *s2, a1 = 0x802039C8) — 2nd class callback; resume B80197180 -> loop. */
    if (psx_slice_block(cpu, 0x80197170u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197170u);
    a0 = psx_cyc_load_byte(cpu, s2, 4, 0x40000u);  /* 0x80197170: 0x92440000  mask=s2 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80197174: 0x3C058020 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t cb848_fn = v0;  /* latch indirect target before delay slot */
    ra = 0x80197180u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 14648;  /* 0x8019717C: 0x24A5C6C8 */
    psx_check_interrupts_at(cpu, cb848_fn);
    cpu->pc = cb848_fn; return v0;  /* CPS jalr */

     b_80197180:
    /* -> B80197110 (response poll loop). */
    if (psx_slice_block(cpu, 0x80197180u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197180u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197184: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80197110u);
    goto b_80197110;  /* j */

     b_80197188:
    /* s0 == 0: *(*0x801BCB0C) = s1 (restore status bits) -> B80197198. */
    if (psx_slice_block(cpu, 0x80197188u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197188u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80197188: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13556, 2, 0x4u);  /* 0x8019718C: 0x8C42CB0C  mask=v0 */
    psx_icache_fetch(cpu, 0x80197190u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80197190: 0x00000000 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_byte(v0, (uint8_t)s1);  /* 0x80197194: 0xA0510000 */
    /* fall through to block_80197198 */

    goto b_80197198;
     b_80197198:
    /* v0 = *s2 (= *0x801BCB0C byte); == 0 -> B80197028 retry; else B801971A8. */
    if (psx_slice_block(cpu, 0x80197198u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x80197198u);
    v0 = psx_cyc_load_byte(cpu, s2, 2, 0x40000u);  /* 0x80197198: 0x92420000  mask=s2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019719C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801971A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int src_byte_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x400041u);  /* mask=a2|s6 */
    a2 = s6;  /* 0x801971A4: 0x02C03021 */
    if (src_byte_zero) {
        psx_check_interrupts_at(cpu, 0x80197028u);
        goto b_80197028;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801971A8u);
    }

    goto b_801971a8;
     b_801971a8:
    /* a0 = 0x802039C8; a2(s6 dst) == NULL -> B801971D4 skip; else 8-byte copy -> a2. */
    if (psx_slice_block(cpu, 0x801971A8u, 4u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971A8u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801971A8: 0x3C048020 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 14648;  /* 0x801971AC: 0x2484C6C8 */
    psx_icache_fetch(cpu, 0x801971B0u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    int dst_null = (a2 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 7;  /* 0x801971B4: 0x24030007 */
    if (dst_null) {
        psx_check_interrupts_at(cpu, 0x801971D4u);
        goto b_801971d4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801971B8u);
    }

    goto b_801971b8;
     b_801971b8:
    /* Copy init: a1 = -1 sentinel; v1 = 7 count (delay slot). */
    if (psx_slice_block(cpu, 0x801971B8u, 1u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971B8u);
    psx_cyc_step(cpu, 0x21u);  /* mask=a1 */
    a1 = -1;  /* 0x801971B8: 0x2405FFFF */
    /* fall through to block_801971BC */

    goto b_801971bc;
     b_801971bc:
    /* 8-byte copy loop: *a2++ = *a0++ (src 0x802039C8). */
    if (psx_slice_block(cpu, 0x801971BCu, 6u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971BCu);
    v0 = psx_cyc_load_byte(cpu, a0, 2, 0x10u);  /* 0x801971BC: 0x90820000  mask=a0 */
    psx_icache_fetch(cpu, 0x801971C0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x801971C0: 0x24840001 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1--;  /* 0x801971C4: 0x2463FFFF */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_byte(a2, (uint8_t)v0);  /* 0x801971C8: 0xA0C20000 */
    psx_cyc_step(cpu, 0x28u);  /* mask=v1|a1 */
    int copy8_more = (v1 != a1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801971D0u);
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2++;  /* 0x801971D0: 0x24C60001 */
    if (copy8_more) {
        psx_check_interrupts_at(cpu, 0x801971BCu);
        goto b_801971bc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801971D4u);
    }

    goto b_801971d4;
     b_801971d4:
    /* Final gate: *0x801BCB0C != 5 -> ret 0; == 5 -> B801971F0 ret -1. */
    if (psx_slice_block(cpu, 0x801971D4u, 7u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971D4u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x801971D4: 0x00002021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801971D8: 0x3C02801C */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 13532;  /* 0x801971DC: 0x2442CB24 */
    psx_icache_fetch(cpu, 0x801971E0u);
    v1 = psx_cyc_load_byte(cpu, v0, 3, 0x4u);  /* 0x801971E0: 0x90430000  mask=v0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x801971E4: 0x24020005 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int cb0c_ne_5 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x15u);  /* mask=v0|a0 */
    v0 = a0;  /* 0x801971EC: 0x00801021 */
    if (cb0c_ne_5) {
        psx_check_interrupts_at(cpu, 0x801971F8u);
        goto b_801971f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801971F0u);
    }

    goto b_801971f0;
     b_801971f0:
    /* ret -1 tail: a0 = -1, v0 = a0 -> epilogue. */
    if (psx_slice_block(cpu, 0x801971F0u, 2u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971F0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x801971F0: 0x2404FFFF */
    psx_cyc_step(cpu, 0x15u);  /* mask=v0|a0 */
    v0 = a0;  /* 0x801971F4: 0x00801021 */
    /* fall through to block_801971F8 */

    goto b_801971f8;
     b_801971f8:
    /* Epilogue: restore s0-s6/ra, sp += 56, jr ra. */
    if (psx_slice_block(cpu, 0x801971F8u, 10u, 0)) return v0;
    psx_icache_fetch(cpu, 0x801971F8u);
    ra = psx_cyc_load_word(cpu, sp + 52, 31, 0x20000000u);  /* 0x801971F8: 0x8FBF0034  mask=sp */
    s6 = psx_cyc_load_word(cpu, sp + 48, 22, 0x20000000u);  /* 0x801971FC: 0x8FB60030  mask=sp */
    psx_icache_fetch(cpu, 0x80197200u);
    s5 = psx_cyc_load_word(cpu, sp + 44, 21, 0x20000000u);  /* 0x80197200: 0x8FB5002C  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 40, 20, 0x20000000u);  /* 0x80197204: 0x8FB40028  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 36, 19, 0x20000000u);  /* 0x80197208: 0x8FB30024  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 32, 18, 0x20000000u);  /* 0x8019720C: 0x8FB20020  mask=sp */
    psx_icache_fetch(cpu, 0x80197210u);
    s1 = psx_cyc_load_word(cpu, sp + 28, 17, 0x20000000u);  /* 0x80197210: 0x8FB1001C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x80197214: 0x8FB00018  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t ra_ret = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 56;  /* 0x8019721C: 0x27BD0038 */
    psx_check_interrupts_at(cpu, ra_ret);
    cpu->pc = ra_ret; return v0;  /* CPS: jr $ra */
}
/* ======== cd_mc_state_machine_cps (guest 0x80199440) ========
 * Memory-card state machine / mc-session coroutine (65 CPS blocks /
 * 1640 bytes). Timing-faithful 1:1 port of cpst_80199440
 * (cd_irq_probe.c): all psx_cyc_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at calls verbatim, cpu->pc resume-switch
 * contract, tail jals via cpu->pc re-dispatch.
 *
 * Why a CPS port and not the cd.c cd_mc_state_machine wrapper: that
 * wrapper (game/cd.c:4612) is a delegate — call_guest4(0x80199440)
 * re-enters dispatch here because the clean-C port cannot reserve the
 * guest stack frame cd_result_wait_b's out-buffer needs. The guest
 * entry 0x80199440 must therefore keep CPS dispatch; retiring the rows
 * would route call_guest4 back into cd_mc_state_machine -> infinite
 * recursion. clean_cps.map routes the entry + all 64 continuation
 * addrs here; cpst_80199440 remains as unreachable shadow.
 *
 * rs_lwl/lwr/swl/swr — cycle-faithful unaligned word ops, verbatim
 * ports of cd_irq_probe.c's cpst_lwl/lwr/swl/swl (static inline there,
 * invisible to this TU): loads keep the psx_cyc_load_word interlock,
 * stores keep psx_store_cycle_barrier + read-modify-write. */
static inline uint32_t rs_lwl(CPUState *cpu, uint32_t addr, uint32_t rt_value, uint32_t rt, uint32_t reg_mask) {
    uint32_t word = psx_cyc_load_word(cpu, addr & ~3u, rt, reg_mask);
    switch (addr & 3u) {
        case 0: return (rt_value & 0x00FFFFFFu) | (word << 24);
        case 1: return (rt_value & 0x0000FFFFu) | (word << 16);
        case 2: return (rt_value & 0x000000FFu) | (word << 8);
        default: return word;
    }
}
static inline uint32_t rs_lwr(CPUState *cpu, uint32_t addr, uint32_t rt_value, uint32_t rt, uint32_t reg_mask) {
    uint32_t word = psx_cyc_load_word(cpu, addr & ~3u, rt, reg_mask);
    switch (addr & 3u) {
        case 0: return word;
        case 1: return (rt_value & 0xFF000000u) | (word >> 8);
        case 2: return (rt_value & 0xFFFF0000u) | (word >> 16);
        default: return (rt_value & 0xFFFFFF00u) | (word >> 24);
    }
}
static inline void rs_swl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    psx_store_cycle_barrier();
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
static inline void rs_swr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    psx_store_cycle_barrier();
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

/* ======== cd_mc_state_machine_cps (guest 0x80199440) ========
 * CD channel-command state machine — the deferred-coroutine heart of the
 * CD path (cd_result_wait_b -> cd_copy_u32 / cd_chan_cmd_submit ->
 * command issue via lwl/lwr into *0x801FEB18 -> cd_dir_clear ranges ->
 * *0x801FEB14 completion-callback jalr). 65 blocks / 1640 bytes; every
 * block boundary is a required IRQ resume point (VBlank/CD-IRQ delivery
 * depends on it), so the CPS form is the faithful deliverable. */
void cd_mc_state_machine_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80199440, Size: 1640 bytes, Blocks: 65 */
  if (cpu->pc == 0x801994CCu) { cpu->pc = 0; goto b_801994cc; }
  if (cpu->pc == 0x8019966Cu) { cpu->pc = 0; goto b_8019966c; }
  if (cpu->pc == 0x80199698u) { cpu->pc = 0; goto b_80199698; }
  if (cpu->pc == 0x8019986Cu) { cpu->pc = 0; goto b_8019986c; }
  if (cpu->pc == 0x80199938u) { cpu->pc = 0; goto b_80199938; }
  if (cpu->pc == 0x80199974u) { cpu->pc = 0; goto b_80199974; }
  if (cpu->pc == 0x80199A18u) { cpu->pc = 0; goto b_80199a18; }
  if (cpu->pc == 0x80199458u) { cpu->pc = 0; goto b_80199458; }
  if (cpu->pc == 0x8019946Cu) { cpu->pc = 0; goto b_8019946c; }
  if (cpu->pc == 0x8019948Cu) { cpu->pc = 0; goto b_8019948c; }
  if (cpu->pc == 0x801994A0u) { cpu->pc = 0; goto b_801994a0; }
  if (cpu->pc == 0x801994B8u) { cpu->pc = 0; goto b_801994b8; }
  if (cpu->pc == 0x801994C4u) { cpu->pc = 0; goto b_801994c4; }
  if (cpu->pc == 0x801994D8u) { cpu->pc = 0; goto b_801994d8; }
  if (cpu->pc == 0x801994FCu) { cpu->pc = 0; goto b_801994fc; }
  if (cpu->pc == 0x80199508u) { cpu->pc = 0; goto b_80199508; }
  if (cpu->pc == 0x80199538u) { cpu->pc = 0; goto b_80199538; }
  if (cpu->pc == 0x8019954Cu) { cpu->pc = 0; goto b_8019954c; }
  if (cpu->pc == 0x80199568u) { cpu->pc = 0; goto b_80199568; }
  if (cpu->pc == 0x80199574u) { cpu->pc = 0; goto b_80199574; }
  if (cpu->pc == 0x801995E8u) { cpu->pc = 0; goto b_801995e8; }
  if (cpu->pc == 0x801995ECu) { cpu->pc = 0; goto b_801995ec; }
  if (cpu->pc == 0x80199610u) { cpu->pc = 0; goto b_80199610; }
  if (cpu->pc == 0x80199620u) { cpu->pc = 0; goto b_80199620; }
  if (cpu->pc == 0x80199634u) { cpu->pc = 0; goto b_80199634; }
  if (cpu->pc == 0x80199648u) { cpu->pc = 0; goto b_80199648; }
  if (cpu->pc == 0x80199674u) { cpu->pc = 0; goto b_80199674; }
  if (cpu->pc == 0x801996B8u) { cpu->pc = 0; goto b_801996b8; }
  if (cpu->pc == 0x801996BCu) { cpu->pc = 0; goto b_801996bc; }
  if (cpu->pc == 0x801996D0u) { cpu->pc = 0; goto b_801996d0; }
  if (cpu->pc == 0x80199724u) { cpu->pc = 0; goto b_80199724; }
  if (cpu->pc == 0x80199738u) { cpu->pc = 0; goto b_80199738; }
  if (cpu->pc == 0x80199754u) { cpu->pc = 0; goto b_80199754; }
  if (cpu->pc == 0x8019976Cu) { cpu->pc = 0; goto b_8019976c; }
  if (cpu->pc == 0x80199788u) { cpu->pc = 0; goto b_80199788; }
  if (cpu->pc == 0x80199790u) { cpu->pc = 0; goto b_80199790; }
  if (cpu->pc == 0x801997ACu) { cpu->pc = 0; goto b_801997ac; }
  if (cpu->pc == 0x801997C8u) { cpu->pc = 0; goto b_801997c8; }
  if (cpu->pc == 0x801997DCu) { cpu->pc = 0; goto b_801997dc; }
  if (cpu->pc == 0x801997E8u) { cpu->pc = 0; goto b_801997e8; }
  if (cpu->pc == 0x801997ECu) { cpu->pc = 0; goto b_801997ec; }
  if (cpu->pc == 0x80199808u) { cpu->pc = 0; goto b_80199808; }
  if (cpu->pc == 0x80199820u) { cpu->pc = 0; goto b_80199820; }
  if (cpu->pc == 0x80199834u) { cpu->pc = 0; goto b_80199834; }
  if (cpu->pc == 0x80199844u) { cpu->pc = 0; goto b_80199844; }
  if (cpu->pc == 0x8019989Cu) { cpu->pc = 0; goto b_8019989c; }
  if (cpu->pc == 0x801998B8u) { cpu->pc = 0; goto b_801998b8; }
  if (cpu->pc == 0x801998C4u) { cpu->pc = 0; goto b_801998c4; }
  if (cpu->pc == 0x801998E0u) { cpu->pc = 0; goto b_801998e0; }
  if (cpu->pc == 0x80199908u) { cpu->pc = 0; goto b_80199908; }
  if (cpu->pc == 0x80199910u) { cpu->pc = 0; goto b_80199910; }
  if (cpu->pc == 0x8019996Cu) { cpu->pc = 0; goto b_8019996c; }
  if (cpu->pc == 0x80199988u) { cpu->pc = 0; goto b_80199988; }
  if (cpu->pc == 0x801999A4u) { cpu->pc = 0; goto b_801999a4; }
  if (cpu->pc == 0x801999B0u) { cpu->pc = 0; goto b_801999b0; }
  if (cpu->pc == 0x801999E0u) { cpu->pc = 0; goto b_801999e0; }
  if (cpu->pc == 0x801999F4u) { cpu->pc = 0; goto b_801999f4; }
  if (cpu->pc == 0x80199A10u) { cpu->pc = 0; goto b_80199a10; }
  if (cpu->pc == 0x80199A2Cu) { cpu->pc = 0; goto b_80199a2c; }
  if (cpu->pc == 0x80199A48u) { cpu->pc = 0; goto b_80199a48; }
  if (cpu->pc == 0x80199A54u) { cpu->pc = 0; goto b_80199a54; }
  if (cpu->pc == 0x80199A70u) { cpu->pc = 0; goto b_80199a70; }
  if (cpu->pc == 0x80199A88u) { cpu->pc = 0; goto b_80199a88; }
  if (cpu->pc == 0x80199AA4u) { cpu->pc = 0; goto b_80199aa4; }

  cpu->pc = 0;
    /* Entry: prologue (sp-=64, save ra); if *0x801fc69c == 1 -> exit piece cpst_80199d4c, else run the dir-entry scan. */
    if (psx_slice_block(cpu, 0x80199440u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80199440u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 64;  /* 0x80199440: 0x27BDFFC0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199444: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14692, 2, 0x4u);  /* 0x80199448: 0x8C42C69C  mask=v0 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x8019944C: 0x24040001 */
    psx_icache_fetch(cpu, 0x80199450u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    int fc69c_is_1 = (v0 == a0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 56, ra);  /* 0x80199454: 0xAFBF0038 */
    if (fc69c_is_1) {
        psx_check_interrupts_at(cpu, 0x80199D4Cu);
        cpu->pc = 0x80199D4Cu; return;  /* CPS taken: split -> cpst_80199d4c */
    } else {
        psx_check_interrupts_at(cpu, 0x80199458u);
    }

    goto b_80199458;
     b_80199458:
    /* Gate: *0x801fc688 == 0 -> B801994C4 (result-wait path); else continue scan. */
    if (psx_slice_block(cpu, 0x80199458u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199458u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199458: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14712, 2, 0x4u);  /* 0x8019945C: 0x8C42C688  mask=v0 */
    psx_icache_fetch(cpu, 0x80199460u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199460: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc688_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199468: 0x00000000 */
    if (fc688_is_0) {
        psx_check_interrupts_at(cpu, 0x801994C4u);
        goto b_801994c4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019946Cu);
    }

    goto b_8019946c;
     b_8019946c:
    /* ctx = **0x801bcc60; if (*ctx & 0x01000000) == 0 -> B801994C4 else B8019948C. */
    if (psx_slice_block(cpu, 0x8019946Cu, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8019946Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019946C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80199470u);
    v0 = psx_cyc_load_word(cpu, v0 + -13216, 2, 0x4u);  /* 0x80199470: 0x8C42CC60  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199474: 0x00000000 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80199478: 0x8C420000  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x01000000u;  /* 0x01000000 */  /* 0x8019947C: 0x3C030100 */
    psx_icache_fetch(cpu, 0x80199480u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 &= v1;  /* 0x80199480: 0x00431024 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ctx_bit24_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199488: 0x00000000 */
    if (ctx_bit24_is_0) {
        psx_check_interrupts_at(cpu, 0x801994C4u);
        goto b_801994c4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019948Cu);
    }

    goto b_8019948c;
     b_8019948c:
    /* Delay slot stores a0 -> *0x801fc68c; if *0x801fc6b0 == 0 -> B801994B8 (exit, status=a0) else B801994A0. */
    if (psx_slice_block(cpu, 0x8019948Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019948Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019948C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80199490u);
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199490: 0x8C42C6B0  mask=v0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199494: 0x3C018020 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_a = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x12u);  /* mask=at|a0 */
    cpu->write_word(at + -14708, a0);  /* 0x8019949C: 0xAC24C68C */
    if (fc6b0_is_0_a) {
        psx_check_interrupts_at(cpu, 0x801994B8u);
        goto b_801994b8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801994A0u);
    }

    goto b_801994a0;
     b_801994a0:
    /* Retry bump: *0x801fc6a0++ -> B801994B8 exit. */
    if (psx_slice_block(cpu, 0x801994A0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801994A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801994A0: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x801994A4: 0x8C42C6A0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801994A8: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801994AC: 0x24420001 */
    psx_icache_fetch(cpu, 0x801994B0u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801994B0: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x801994B4: 0xAC22C6A0 */
    /* fall through to block_801994B8 */

    goto b_801994b8;
     b_801994b8:
    /* Exit: *0x801bcc88 = a0 (status) -> cpst_80199d4c. */
    if (psx_slice_block(cpu, 0x801994B8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801994B8u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801994B8: 0x3C01801C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801994C0u);
    psx_cyc_step(cpu, 0x12u);  /* mask=at|a0 */
    cpu->write_word(at + -13176, a0);  /* 0x801994C0: 0xAC24CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_801994c4:
    /* jal cd_result_wait_b_fwd(a1 = sp+48 out buf); resume B801994CC. */
    if (psx_slice_block(cpu, 0x801994C4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801994C4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801994CCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 48;  /* 0x801994C8: 0x27A50030 */
    psx_check_interrupts_at(cpu, 0x80195D44u);
    cpu->pc = 0x80195D44u; return;  /* CPS jal -> cd_result_wait_b_fwd (0x80195D44) */

     b_801994cc:
    /* if wait result v0 == 5 -> exit piece cpst_80199d4c; else B801994D8. */
    if (psx_slice_block(cpu, 0x801994CCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801994CCu);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 5;  /* 0x801994CC: 0x24030005 */
    psx_icache_fetch(cpu, 0x801994D0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int resp_eq_5 = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801994D4: 0x00000000 */
    if (resp_eq_5) {
        psx_check_interrupts_at(cpu, 0x80199D4Cu);
        cpu->pc = 0x80199D4Cu; return;  /* CPS taken: split -> cpst_80199d4c */
    } else {
        psx_check_interrupts_at(cpu, 0x801994D8u);
    }

    goto b_801994d8;
     b_801994d8:
    /* Stage resp hdr bytes sp+48/49 -> sp+34/36; if (staged half & 4) == 0 -> B80199508 else status 3 exit via B801994FC. */
    if (psx_slice_block(cpu, 0x801994D8u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801994D8u);
    v0 = psx_cyc_load_byte(cpu, sp + 48, 2, 0x20000000u);  /* 0x801994D8: 0x93A20030  mask=sp */
    v1 = psx_cyc_load_byte(cpu, sp + 49, 3, 0x20000000u);  /* 0x801994DC: 0x93A30031  mask=sp */
    psx_icache_fetch(cpu, 0x801994E0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 34, (uint16_t)v0);  /* 0x801994E0: 0xA7A20022 */
    psx_cyc_step(cpu, 0x20000008u);  /* mask=v1|sp */
    cpu->write_half(sp + 36, (uint16_t)v1);  /* 0x801994E4: 0xA7A30024 */
    v0 = psx_cyc_load_half(cpu, sp + 34, 2, 0x20000000u);  /* 0x801994E8: 0x97A20022  mask=sp */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801994EC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801994F0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x0004;  /* 0x801994F0: 0x30420004 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int resp_bit2_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 3;  /* 0x801994F8: 0x24020003 */
    if (resp_bit2_is_0) {
        psx_check_interrupts_at(cpu, 0x80199508u);
        goto b_80199508;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801994FCu);
    }

    goto b_801994fc;
     b_801994fc:
    /* Status 3 -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x801994FCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801994FCu);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801994FC: 0x3C01801C */
    psx_icache_fetch(cpu, 0x80199500u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x80199504: 0xAC22CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_80199508:
    /* entry = *0x801fc6c0 + idx@0x801fc6a4*0x20 -> *0x801feb18; lhu(entry) == 0 -> B80199574 (ctx init) else B80199538. */
    if (psx_slice_block(cpu, 0x80199508u, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x80199508u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199508: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14684, 2, 0x4u);  /* 0x8019950C: 0x8C42C6A4  mask=v0 */
    psx_icache_fetch(cpu, 0x80199510u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199510: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14656, 3, 0x8u);  /* 0x80199514: 0x8C63C6C0  mask=v1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 5;  /* 0x80199518: 0x00021140 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 += v0;  /* 0x8019951C: 0x00621821 */
    psx_icache_fetch(cpu, 0x80199520u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199520: 0x3C018020 */
    psx_cyc_step(cpu, 0xAu);  /* mask=at|v1 */
    cpu->write_word(at + -5352, v1);  /* 0x80199524: 0xAC23EB18 */
    v0 = psx_cyc_load_half(cpu, v1, 2, 0x8u);  /* 0x80199528: 0x94620000  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019952C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199530u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ent_tag_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199534: 0x00000000 */
    if (ent_tag_is_0) {
        psx_check_interrupts_at(cpu, 0x80199574u);
        goto b_80199574;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199538u);
    }

    goto b_80199538;
     b_80199538:
    /* if *0x801fc6b0 == 0 -> B80199568 (status 4 exit); delay slot v0 = 4. else retry-bump path B8019954C. */
    if (psx_slice_block(cpu, 0x80199538u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199538u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199538: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x8019953C: 0x8C42C6B0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199540u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199540: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4;  /* 0x80199548: 0x24020004 */
    if (fc6b0_is_0_b) {
        psx_check_interrupts_at(cpu, 0x80199568u);
        goto b_80199568;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019954Cu);
    }

    goto b_8019954c;
     b_8019954c:
    /* *0x801fc6a0++; v0 = 4 -> B80199568 status-4 exit. */
    if (psx_slice_block(cpu, 0x8019954Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8019954Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019954C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80199550u);
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199550: 0x8C42C6A0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199554: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80199558: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019955C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80199560u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x80199560: 0xAC22C6A0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4;  /* 0x80199564: 0x24020004 */
    /* fall through to block_80199568 */

    goto b_80199568;
     b_80199568:
    /* Status v0 -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x80199568u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80199568u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199568: 0x3C01801C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199570u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x80199570: 0xAC22CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_80199574:
    /* Init channel ctx: clear flag bytes via *0x801bcc40/*0x801bcc4c ptrs, *(*0x801bcc4c) = 0x80, *(*0x801bcc50) = 0x20020943, *(*0x801bcc54) = 0x1323; if *0x801fc6f8 != 0 -> B80199634 else set up the 4-byte copy loop. */
    if (psx_slice_block(cpu, 0x80199574u, 29u, 0)) return;
    psx_icache_fetch(cpu, 0x80199574u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199574: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13248, 2, 0x4u);  /* 0x80199578: 0x8C42CC40  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019957C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199580u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80199580: 0xA0400000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199584: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13236, 2, 0x4u);  /* 0x80199588: 0x8C42CC4C  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019958C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199590u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x80199590: 0xA0400000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199594: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13248, 2, 0x4u);  /* 0x80199598: 0x8C42CC40  mask=v0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x00020000u;  /* 0x00020000 */  /* 0x8019959C: 0x3C040002 */
    psx_icache_fetch(cpu, 0x801995A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x801995A0: 0xA0400000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801995A4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -13236, 3, 0x8u);  /* 0x801995A8: 0x8C63CC4C  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 128;  /* 0x801995AC: 0x24020080 */
    psx_icache_fetch(cpu, 0x801995B0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x801995B0: 0xA0620000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801995B4: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13232, 2, 0x4u);  /* 0x801995B8: 0x8C42CC50  mask=v0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 |= 0x0943;  /* 0x801995BC: 0x34840943 */
    psx_icache_fetch(cpu, 0x801995C0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_word(v0, a0);  /* 0x801995C0: 0xAC440000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801995C4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -13228, 3, 0x8u);  /* 0x801995C8: 0x8C63CC54  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4899;  /* 0x801995CC: 0x24021323 */
    psx_icache_fetch(cpu, 0x801995D0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1, v0);  /* 0x801995D0: 0xAC620000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801995D4: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14600, 2, 0x4u);  /* 0x801995D8: 0x8C42C6F8  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801995DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801995E0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6f8_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x801995E4: 0x00002021 */
    if (fc6f8_ne_0) {
        psx_check_interrupts_at(cpu, 0x80199634u);
        goto b_80199634;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801995E8u);
    }

    goto b_801995e8;
     b_801995e8:
    /* a1 = sp+40 (4-byte local out buf). */
    if (psx_slice_block(cpu, 0x801995E8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801995E8u);
    psx_cyc_step(cpu, 0x20000020u);  /* mask=a1|sp */
    a1 = sp + 40;  /* 0x801995E8: 0x27A50028 */
    /* fall through to block_801995EC */

    goto b_801995ec;
     b_801995ec:
    /* Loop i = 0..3: sp+40[i] = *(*0x801bcc48 + i) — copy 4 ctx flag bytes. */
    if (psx_slice_block(cpu, 0x801995ECu, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801995ECu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801995EC: 0x3C02801C */
    psx_icache_fetch(cpu, 0x801995F0u);
    v0 = psx_cyc_load_word(cpu, v0 + -13240, 2, 0x4u);  /* 0x801995F0: 0x8C42CC48  mask=v0 */
    psx_cyc_step(cpu, 0x38u);  /* mask=v1|a0|a1 */
    v1 = a1 + a0;  /* 0x801995F4: 0x00A41821 */
    v0 = psx_cyc_load_byte(cpu, v0, 2, 0x4u);  /* 0x801995F8: 0x90420000  mask=v0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x801995FC: 0x24840001 */
    psx_icache_fetch(cpu, 0x80199600u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_byte(v1, (uint8_t)v0);  /* 0x80199600: 0xA0620000 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 < (uint32_t)4;  /* 0x80199604: 0x2C820004 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cp4_i_lt_4 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019960C: 0x00000000 */
    if (cp4_i_lt_4) {
        psx_check_interrupts_at(cpu, 0x801995ECu);
        goto b_801995ec;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199610u);
    }

    goto b_80199610;
     b_80199610:
    /* a0 = 0; v1 = *0x801bcc48 (src base for the skip loop). */
    if (psx_slice_block(cpu, 0x80199610u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80199610u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x80199610: 0x00002021 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199614: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -13240, 3, 0x8u);  /* 0x80199618: 0x8C63CC48  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019961C: 0x00000000 */
    /* fall through to block_80199620 */

    goto b_80199620;
     b_80199620:
    /* Loop i = 0..7: advance past 8 bytes at *0x801bcc48 -> B80199634. */
    if (psx_slice_block(cpu, 0x80199620u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199620u);
    v0 = psx_cyc_load_byte(cpu, v1, 2, 0x8u);  /* 0x80199620: 0x90620000  mask=v1 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0++;  /* 0x80199624: 0x24840001 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 < (uint32_t)8;  /* 0x80199628: 0x2C820008 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cp8_i_lt_8 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199630u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199630: 0x00000000 */
    if (cp8_i_lt_8) {
        psx_check_interrupts_at(cpu, 0x80199620u);
        goto b_80199620;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199634u);
    }

    goto b_80199634;
     b_80199634:
    /* if *0x801fc6b0 == 0 -> B80199674 (chan_cmd_submit path) else B80199648 (copy_u32 path); delay slot t0 = 0x11000000 (CHCR). */
    if (psx_slice_block(cpu, 0x80199634u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199634u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199634: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199638: 0x8C42C6B0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019963C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199640u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_c = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0 = 0x11000000u;  /* 0x11000000 */  /* 0x80199644: 0x3C081100 */
    if (fc6b0_is_0_c) {
        psx_check_interrupts_at(cpu, 0x80199674u);
        goto b_80199674;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199648u);
    }

    goto b_80199648;
     b_80199648:
    /* jal cd_copy_u32(a0 = *0x801feb18 entry, a1 = *0x801fc6a0 << 11, a2 = 8, a3 = 0); resume B8019966C -> B80199698. */
    if (psx_slice_block(cpu, 0x80199648u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x80199648u);
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = 8;  /* 0x80199648: 0x24060008 */
    psx_cyc_step(cpu, 0x81u);  /* mask=a3 */
    a3 = zero;  /* 0x8019964C: 0x00003821 */
    psx_icache_fetch(cpu, 0x80199650u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199650: 0x3C058020 */
    a1 = psx_cyc_load_word(cpu, a1 + -14688, 5, 0x20u);  /* 0x80199654: 0x8CA5C6A0  mask=a1 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199658: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -5352, 4, 0x10u);  /* 0x8019965C: 0x8C84EB18  mask=a0 */
    psx_icache_fetch(cpu, 0x80199660u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 11;  /* 0x80199660: 0x00052AC0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019966Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 = v0 + a1;  /* 0x80199668: 0x00452821 */
    psx_check_interrupts_at(cpu, 0x80199D5Cu);
    cpu->pc = 0x80199D5Cu; return;  /* CPS jal -> cd_copy_u32 (0x80199D5C) */

     b_8019966c:
    if (psx_slice_block(cpu, 0x8019966Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019966Cu);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199670u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199670: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80199698u);
    goto b_80199698;  /* j */

     b_80199674:
    /* jal cd_chan_cmd_submit(a0 = 3, a1 = *0x801feb18, a2 = 0, a3 = 8, stack: CHCR 0x11000000, 0, 0); resume B80199698. */
    if (psx_slice_block(cpu, 0x80199674u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x80199674u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 3;  /* 0x80199674: 0x24040003 */
    psx_cyc_step(cpu, 0x41u);  /* mask=a2 */
    a2 = zero;  /* 0x80199678: 0x00003021 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x8019967C: 0x3C058020 */
    psx_icache_fetch(cpu, 0x80199680u);
    a1 = psx_cyc_load_word(cpu, a1 + -5352, 5, 0x20u);  /* 0x80199680: 0x8CA5EB18  mask=a1 */
    psx_cyc_step(cpu, 0x81u);  /* mask=a3 */
    a3 = 8;  /* 0x80199684: 0x24070008 */
    psx_cyc_step(cpu, 0x20000100u);  /* mask=t0|sp */
    cpu->write_word(sp + 16, t0);  /* 0x80199688: 0xAFA80010 */
    psx_cyc_step(cpu, 0x20000001u);  /* mask=sp */
    cpu->write_word(sp + 20, zero);  /* 0x8019968C: 0xAFA00014 */
    psx_icache_fetch(cpu, 0x80199690u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80199698u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000001u);  /* mask=sp */
    cpu->write_word(sp + 24, zero);  /* 0x80199694: 0xAFA00018 */
    psx_check_interrupts_at(cpu, 0x80199D88u);
    cpu->pc = 0x80199D88u; return;  /* CPS jal -> cd_chan_cmd_submit (0x80199D88) */

     b_80199698:
    /* regblk = *0x801bcc70; v1 = regblk; if (*regblk & 0x01000000) != 0 -> B801996B8 (busy wait) else B801996D0. */
    if (psx_slice_block(cpu, 0x80199698u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80199698u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199698: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -13200, 4, 0x10u);  /* 0x8019969C: 0x8C84CC70  mask=a0 */
    psx_icache_fetch(cpu, 0x801996A0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801996A0: 0x00000000 */
    v0 = psx_cyc_load_word(cpu, a0, 2, 0x10u);  /* 0x801996A4: 0x8C820000  mask=a0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x01000000u;  /* 0x01000000 */  /* 0x801996A8: 0x3C030100 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 &= v1;  /* 0x801996AC: 0x00431024 */
    psx_icache_fetch(cpu, 0x801996B0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int chan_bit24_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x19u);  /* mask=v1|a0 */
    v1 = a0;  /* 0x801996B4: 0x00801821 */
    if (chan_bit24_is_0) {
        psx_check_interrupts_at(cpu, 0x801996D0u);
        goto b_801996d0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801996B8u);
    }

    goto b_801996b8;
     b_801996b8:
    /* a0 = 0x01000000 (busy mask) -> B801996BC poll. */
    if (psx_slice_block(cpu, 0x801996B8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801996B8u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x01000000u;  /* 0x01000000 */  /* 0x801996B8: 0x3C040100 */
    /* fall through to block_801996BC */

    goto b_801996bc;
     b_801996bc:
    /* Poll: while (*v1 & 0x01000000) != 0 loop here; cleared -> B801996D0. */
    if (psx_slice_block(cpu, 0x801996BCu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801996BCu);
    v0 = psx_cyc_load_word(cpu, v1, 2, 0x8u);  /* 0x801996BC: 0x8C620000  mask=v1 */
    psx_icache_fetch(cpu, 0x801996C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801996C0: 0x00000000 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 &= a0;  /* 0x801996C4: 0x00441024 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int chan_bit24_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801996CC: 0x00000000 */
    if (chan_bit24_ne_0) {
        psx_check_interrupts_at(cpu, 0x801996BCu);
        goto b_801996bc;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801996D0u);
    }

    goto b_801996d0;
     b_801996d0:
    /* Issue cmd: lwl/lwr resp u32 sp+40 -> swl/swr into *0x801feb18+28; *(*0x801bcc50) = 0x20020843; *(*0x801bcc54) = 0x1325; if *0x801fc6b8 != 1 -> B80199790 else B80199724. */
    if (psx_slice_block(cpu, 0x801996D0u, 21u, 0)) return;
    psx_icache_fetch(cpu, 0x801996D0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x00020000u;  /* 0x00020000 */  /* 0x801996D0: 0x3C040002 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 |= 0x0843;  /* 0x801996D4: 0x34840843 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801996D8: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -5352, 2, 0x4u);  /* 0x801996DC: 0x8C42EB18  mask=v0 */
    psx_icache_fetch(cpu, 0x801996E0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801996E0: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -13232, 3, 0x8u);  /* 0x801996E4: 0x8C63CC50  mask=v1 */
    a1 = rs_lwl(cpu, sp + 43, a1, 5, 0x20000000u);  /* 0x801996E8: 0x8BA5002B */
    a1 = rs_lwr(cpu, sp + 40, a1, 5, 0x20000000u);  /* 0x801996EC: 0x9BA50028 */
    psx_icache_fetch(cpu, 0x801996F0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801996F0: 0x00000000 */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    rs_swl(cpu, v0 + 31, a1);  /* 0x801996F4: 0xA845001F */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    rs_swr(cpu, v0 + 28, a1);  /* 0x801996F8: 0xB845001C */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    cpu->write_word(v1, a0);  /* 0x801996FC: 0xAC640000 */
    psx_icache_fetch(cpu, 0x80199700u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199700: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -13228, 3, 0x8u);  /* 0x80199704: 0x8C63CC54  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4901;  /* 0x80199708: 0x24021325 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v1, v0);  /* 0x8019970C: 0xAC620000 */
    psx_icache_fetch(cpu, 0x80199710u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199710: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14664, 3, 0x8u);  /* 0x80199714: 0x8C63C6B8  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80199718: 0x24020001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int fc6b8_ne_1 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199720u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199720: 0x00000000 */
    if (fc6b8_ne_1) {
        psx_check_interrupts_at(cpu, 0x80199790u);
        goto b_80199790;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199724u);
    }

    goto b_80199724;
     b_80199724:
    /* a0 = *0x801fc694; if a0 == 0 -> B80199790 else B80199738 (compare vs entry field). */
    if (psx_slice_block(cpu, 0x80199724u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199724u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199724: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -14700, 4, 0x10u);  /* 0x80199728: 0x8C84C694  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019972C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199730u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    int fc694_is_0 = (a0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199734: 0x00000000 */
    if (fc694_is_0) {
        psx_check_interrupts_at(cpu, 0x80199790u);
        goto b_80199790;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199738u);
    }

    goto b_80199738;
     b_80199738:
    /* v1 = *0x801feb18; if a0 == lhu(v1+8) -> B80199788 (clear fc6b8) else B80199754 (reject). */
    if (psx_slice_block(cpu, 0x80199738u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199738u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199738: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x8019973C: 0x8C63EB18  mask=v1 */
    psx_icache_fetch(cpu, 0x80199740u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199740: 0x00000000 */
    v0 = psx_cyc_load_half(cpu, v1 + 8, 2, 0x8u);  /* 0x80199744: 0x94620008  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199748: 0x00000000 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    int fc694_eq_ent8 = (a0 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199750u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199750: 0x00000000 */
    if (fc694_eq_ent8) {
        psx_check_interrupts_at(cpu, 0x80199788u);
        goto b_80199788;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199754u);
    }

    goto b_80199754;
     b_80199754:
    /* *v1 = 0 (clear entry tag); if *0x801fc6b0 == 0 -> exit else *0x801fc6a0++ -> exit. */
    if (psx_slice_block(cpu, 0x80199754u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80199754u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_half(v1, (uint16_t)zero);  /* 0x80199754: 0xA4600000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199758: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x8019975C: 0x8C42C6B0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199760u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199760: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_d = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199768: 0x00000000 */
    if (fc6b0_is_0_d) {
        psx_check_interrupts_at(cpu, 0x80199D4Cu);
        cpu->pc = 0x80199D4Cu; return;  /* CPS taken: split -> cpst_80199d4c */
    } else {
        psx_check_interrupts_at(cpu, 0x8019976Cu);
    }

    goto b_8019976c;
     b_8019976c:
    /* *0x801fc6a0++; exit piece. */
    if (psx_slice_block(cpu, 0x8019976Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8019976Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019976C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80199770u);
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199770: 0x8C42C6A0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199774: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80199778: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019977C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80199780u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x80199784: 0xAC22C6A0 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_80199788:
    /* *0x801fc6b8 = 0 -> B80199790. */
    if (psx_slice_block(cpu, 0x80199788u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80199788u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199788: 0x3C018020 */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14664, zero);  /* 0x8019978C: 0xAC20C6B8 */
    /* fall through to block_80199790 */

    goto b_80199790;
     b_80199790:
    /* a0 = *0x801feb18; v1 = lhu(a0); if v1 != 352 -> B801997C8 else B801997AC (extent check). */
    if (psx_slice_block(cpu, 0x80199790u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199790u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199790: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -5352, 4, 0x10u);  /* 0x80199794: 0x8C84EB18  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199798: 0x00000000 */
    v1 = psx_cyc_load_half(cpu, a0, 3, 0x10u);  /* 0x8019979C: 0x94830000  mask=a0 */
    psx_icache_fetch(cpu, 0x801997A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 352;  /* 0x801997A0: 0x24020160 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ent_len_ne_352 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801997A8: 0x00000000 */
    if (ent_len_ne_352) {
        psx_check_interrupts_at(cpu, 0x801997C8u);
        goto b_801997c8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801997ACu);
    }

    goto b_801997ac;
     b_801997ac:
    /* v0 = (lhu(a0+2) >> 10) & 0x1f; if v0 == *0x801fc698 -> B80199808 else B801997C8. */
    if (psx_slice_block(cpu, 0x801997ACu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801997ACu);
    v0 = psx_cyc_load_half(cpu, a0 + 2, 2, 0x10u);  /* 0x801997AC: 0x94820002  mask=a0 */
    psx_icache_fetch(cpu, 0x801997B0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801997B0: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14696, 3, 0x8u);  /* 0x801997B4: 0x8C63C698  mask=v1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (uint32_t)v0 >> 10;  /* 0x801997B8: 0x00021282 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x001F;  /* 0x801997BC: 0x3042001F */
    psx_icache_fetch(cpu, 0x801997C0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int ent_f2eq_fc698 = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801997C4: 0x00000000 */
    if (ent_f2eq_fc698) {
        psx_check_interrupts_at(cpu, 0x80199808u);
        goto b_80199808;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801997C8u);
    }

    goto b_801997c8;
     b_801997c8:
    /* if *0x801fc6b0 == 0 -> B801997E8 else *0x801fc6a0 = 0 -> B801997EC (status 5 exit). */
    if (psx_slice_block(cpu, 0x801997C8u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801997C8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801997C8: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x801997CC: 0x8C42C6B0  mask=v0 */
    psx_icache_fetch(cpu, 0x801997D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801997D0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_e = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801997D8: 0x00000000 */
    if (fc6b0_is_0_e) {
        psx_check_interrupts_at(cpu, 0x801997E8u);
        goto b_801997e8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801997DCu);
    }

    goto b_801997dc;
     b_801997dc:
    /* *0x801fc6a0 = 0 -> B801997EC. */
    if (psx_slice_block(cpu, 0x801997DCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801997DCu);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801997DC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x801997E0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14688, zero);  /* 0x801997E4: 0xAC20C6A0 */
    psx_check_interrupts_at(cpu, 0x801997ECu);
    goto b_801997ec;  /* j */

     b_801997e8:
    /* v0 = lhu(a0) reload -> B801997EC. */
    if (psx_slice_block(cpu, 0x801997E8u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801997E8u);
    v0 = psx_cyc_load_half(cpu, a0, 2, 0x10u);  /* 0x801997E8: 0x94820000  mask=a0 */
    /* fall through to block_801997EC */

    goto b_801997ec;
     b_801997ec:
    /* *(*0x801feb18) u16 = 0; status 5 -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x801997ECu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801997ECu);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801997EC: 0x3C038020 */
    psx_icache_fetch(cpu, 0x801997F0u);
    v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x801997F0: 0x8C63EB18  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 5;  /* 0x801997F4: 0x24020005 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801997F8: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x801997FC: 0xAC22CC88 */
    psx_icache_fetch(cpu, 0x80199800u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_half(v1, (uint16_t)zero);  /* 0x80199804: 0xA4600000 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_80199808:
    /* v1 = (s16)lhu(0x801fc684); if v1 != lhu(a0+4) -> B80199844 else B80199820. */
    if (psx_slice_block(cpu, 0x80199808u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80199808u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199808: 0x3C038020 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v1 + -14716, 3, 0x8u);  /* 0x8019980C: 0x8463C684  mask=v1 */
    psx_icache_fetch(cpu, 0x80199810u);
    v0 = psx_cyc_load_half(cpu, a0 + 4, 2, 0x10u);  /* 0x80199810: 0x94820004  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199814: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int fc684_ne_ent4 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019981C: 0x00000000 */
    if (fc684_ne_ent4) {
        psx_check_interrupts_at(cpu, 0x80199844u);
        goto b_80199844;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199820u);
    }

    goto b_80199820;
     b_80199820:
    /* v1 = *0x801fc680; if v1 == 0 -> B801998C4 else B80199834. */
    if (psx_slice_block(cpu, 0x80199820u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199820u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199820: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14720, 3, 0x8u);  /* 0x80199824: 0x8C63C680  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199828: 0x00000000 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int fc680_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199830u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199830: 0x00000000 */
    if (fc680_is_0) {
        psx_check_interrupts_at(cpu, 0x801998C4u);
        goto b_801998c4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199834u);
    }

    goto b_80199834;
     b_80199834:
    /* if v1 == lhu(a0+8) -> B801998C4 else B80199844. */
    if (psx_slice_block(cpu, 0x80199834u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80199834u);
    v0 = psx_cyc_load_half(cpu, a0 + 8, 2, 0x10u);  /* 0x80199834: 0x94820008  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199838: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int fc680_eq_ent8 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199840u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199840: 0x00000000 */
    if (fc680_eq_ent8) {
        psx_check_interrupts_at(cpu, 0x801998C4u);
        goto b_801998c4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199844u);
    }

    goto b_80199844;
     b_80199844:
    /* a0 = *0x801fc6a8, a1 = *0x801fc6a4; clear 0x801fc680/0x801fc684; jal cd_dir_clear(a0, a1 - a0); resume B8019986C. */
    if (psx_slice_block(cpu, 0x80199844u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80199844u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199844: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -14680, 4, 0x10u);  /* 0x80199848: 0x8C84C6A8  mask=a0 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x8019984C: 0x3C058020 */
    psx_icache_fetch(cpu, 0x80199850u);
    a1 = psx_cyc_load_word(cpu, a1 + -14684, 5, 0x20u);  /* 0x80199850: 0x8CA5C6A4  mask=a1 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199854: 0x3C018020 */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14720, zero);  /* 0x80199858: 0xAC20C680 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019985C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80199860u);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_half(at + -14716, (uint16_t)zero);  /* 0x80199860: 0xA420C684 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019986Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 -= a0;  /* 0x80199868: 0x00A42823 */
    psx_check_interrupts_at(cpu, 0x80199320u);
    cpu->pc = 0x80199320u; return;  /* CPS jal -> cd_dir_clear (0x80199320) */

     b_8019986c:
    /* *0x801fc6a4 = *0x801fc6a8; *entry = 0; v0 = 6; if *0x801fc6b0 == 0 -> status-6 exit else *0x801fc6a0++ -> status-6 exit. */
    if (psx_slice_block(cpu, 0x8019986Cu, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x8019986Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019986C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80199870u);
    v0 = psx_cyc_load_word(cpu, v0 + -14680, 2, 0x4u);  /* 0x80199870: 0x8C42C6A8  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199874: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x80199878: 0x8C63EB18  mask=v1 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019987C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80199880u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14684, v0);  /* 0x80199880: 0xAC22C6A4 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_half(v1, (uint16_t)zero);  /* 0x80199884: 0xA4600000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199888: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x8019988C: 0x8C42C6B0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199890u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199890: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_f = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 6;  /* 0x80199898: 0x24020006 */
    if (fc6b0_is_0_f) {
        psx_check_interrupts_at(cpu, 0x801998B8u);
        goto b_801998b8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019989Cu);
    }

    goto b_8019989c;
     b_8019989c:
    /* *0x801fc6a0++; v0 = 6 -> B801998B8. */
    if (psx_slice_block(cpu, 0x8019989Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8019989Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019989C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x801998A0u);
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x801998A0: 0x8C42C6A0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801998A4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801998A8: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801998AC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x801998B0u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x801998B0: 0xAC22C6A0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 6;  /* 0x801998B4: 0x24020006 */
    /* fall through to block_801998B8 */

    goto b_801998b8;
     b_801998b8:
    /* Status v0 (6) -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x801998B8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801998B8u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801998B8: 0x3C01801C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801998C0u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x801998C0: 0xAC22CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_801998c4:
    /* v1 = *0x801feb18; if lhu(v1+4) != 0 -> exit piece cpst_80199b10 (v0 = 10) else B801998E0. */
    if (psx_slice_block(cpu, 0x801998C4u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801998C4u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801998C4: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x801998C8: 0x8C63EB18  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801998CC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801998D0u);
    v0 = psx_cyc_load_half(cpu, v1 + 4, 2, 0x8u);  /* 0x801998D0: 0x94620004  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801998D4: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int ent_f4_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 10;  /* 0x801998DC: 0x2402000A */
    if (ent_f4_ne_0) {
        psx_check_interrupts_at(cpu, 0x80199B10u);
        cpu->pc = 0x80199B10u; return;  /* CPS taken: split -> cpst_80199b10 */
    } else {
        psx_check_interrupts_at(cpu, 0x801998E0u);
    }

    goto b_801998e0;
     b_801998e0:
    /* v0 = lhu(v1+8) & 0xFFFF -> *0x801fc680, s16 0x801fc684 = 0; if *0x801fc6b4 == 0 -> B801999B0 else test v0 < *0x801fc6b4 in delay slot -> B80199908. */
    if (psx_slice_block(cpu, 0x801998E0u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x801998E0u);
    v0 = psx_cyc_load_half(cpu, v1 + 8, 2, 0x8u);  /* 0x801998E0: 0x94620008  mask=v1 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801998E4: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14668, 3, 0x8u);  /* 0x801998E8: 0x8C63C6B4  mask=v1 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801998EC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x801998F0u);
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_half(at + -14716, (uint16_t)zero);  /* 0x801998F0: 0xA420C684 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0xFFFF;  /* 0x801998F4: 0x3042FFFF */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801998F8: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14720, v0);  /* 0x801998FC: 0xAC22C680 */
    psx_icache_fetch(cpu, 0x80199900u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int fc6b4_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v0 < v1;  /* 0x80199904: 0x0043102B */
    if (fc6b4_is_0) {
        psx_check_interrupts_at(cpu, 0x801999B0u);
        goto b_801999b0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199908u);
    }

    goto b_80199908;
     b_80199908:
    /* if (len < *0x801fc6b4) != 0 -> B801999B0 else B80199910. */
    if (psx_slice_block(cpu, 0x80199908u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80199908u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int below_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019990C: 0x00000000 */
    if (below_ne_0) {
        psx_check_interrupts_at(cpu, 0x801999B0u);
        goto b_801999b0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199910u);
    }

    goto b_80199910;
     b_80199910:
    /* a0 = *0x801fc6a8, a1 = *0x801fc6a4; clear 0x801fc680/0x801fc684; jal cd_dir_clear(a0, a1 - a0); resume B80199938. */
    if (psx_slice_block(cpu, 0x80199910u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80199910u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199910: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -14680, 4, 0x10u);  /* 0x80199914: 0x8C84C6A8  mask=a0 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199918: 0x3C058020 */
    a1 = psx_cyc_load_word(cpu, a1 + -14684, 5, 0x20u);  /* 0x8019991C: 0x8CA5C6A4  mask=a1 */
    psx_icache_fetch(cpu, 0x80199920u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199920: 0x3C018020 */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_word(at + -14720, zero);  /* 0x80199924: 0xAC20C680 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199928: 0x3C018020 */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_half(at + -14716, (uint16_t)zero);  /* 0x8019992C: 0xA420C684 */
    psx_icache_fetch(cpu, 0x80199930u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80199938u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 -= a0;  /* 0x80199934: 0x00A42823 */
    psx_check_interrupts_at(cpu, 0x80199320u);
    cpu->pc = 0x80199320u; return;  /* CPS jal -> cd_dir_clear (0x80199320) */

     b_80199938:
    /* *0x801fc6a4 = *0x801fc6a8; *entry = 0; cb = *0x801feb14; *0x801fc6b8 = 1; if cb == 0 -> B80199974 else jalr cb (B8019996C). */
    if (psx_slice_block(cpu, 0x80199938u, 13u, 0)) return;
    psx_icache_fetch(cpu, 0x80199938u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199938: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14680, 2, 0x4u);  /* 0x8019993C: 0x8C42C6A8  mask=v0 */
    psx_icache_fetch(cpu, 0x80199940u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199940: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5352, 3, 0x8u);  /* 0x80199944: 0x8C63EB18  mask=v1 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199948: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14684, v0);  /* 0x8019994C: 0xAC22C6A4 */
    psx_icache_fetch(cpu, 0x80199950u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    cpu->write_half(v1, (uint16_t)zero);  /* 0x80199950: 0xA4600000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x80199954: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5356, 3, 0x8u);  /* 0x80199958: 0x8C63EB14  mask=v1 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019995C: 0x24020001 */
    psx_icache_fetch(cpu, 0x80199960u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199960: 0x3C018020 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int cb14_is_0 = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14664, v0);  /* 0x80199968: 0xAC22C6B8 */
    if (cb14_is_0) {
        psx_check_interrupts_at(cpu, 0x80199974u);
        goto b_80199974;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019996Cu);
    }

    goto b_8019996c;
     b_8019996c:
    /* jalr *0x801feb14 completion callback (ra = 0x80199974) -> B80199974. */
    if (psx_slice_block(cpu, 0x8019996Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019996Cu);
    psx_cyc_step(cpu, 0x80000008u);  /* mask=v1|ra */
    uint32_t jt_8019996C = v1;  /* latch indirect target before delay slot */
    ra = 0x80199974u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199970u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199970: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019996C);
    cpu->pc = jt_8019996C; return;  /* CPS jalr */

     b_80199974:
    /* if *0x801fc6b0 == 0 -> B801999A4 (status 7 exit) else *0x801fc6a0++ -> status-7 exit; v0 = 7. */
    if (psx_slice_block(cpu, 0x80199974u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199974u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199974: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199978: 0x8C42C6B0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019997C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199980u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_g = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 7;  /* 0x80199984: 0x24020007 */
    if (fc6b0_is_0_g) {
        psx_check_interrupts_at(cpu, 0x801999A4u);
        goto b_801999a4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199988u);
    }

    goto b_80199988;
     b_80199988:
    /* *0x801fc6a0++; v0 = 7 -> B801999A4. */
    if (psx_slice_block(cpu, 0x80199988u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199988u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199988: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x8019998C: 0x8C42C6A0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199990u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199990: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80199994: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199998: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x8019999C: 0xAC22C6A0 */
    psx_icache_fetch(cpu, 0x801999A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 7;  /* 0x801999A0: 0x24020007 */
    /* fall through to block_801999A4 */

    goto b_801999a4;
     b_801999a4:
    /* Status 7 -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x801999A4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801999A4u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801999A4: 0x3C01801C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x801999AC: 0xAC22CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_801999b0:
    /* left = *0x801fc6c4 - *0x801fc6a4 - 1; if !(left < lhu(entry+6)) -> exit piece cpst_80199afc else B801999E0. */
    if (psx_slice_block(cpu, 0x801999B0u, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801999B0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801999B0: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14652, 2, 0x4u);  /* 0x801999B4: 0x8C42C6C4  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801999B8: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -14684, 3, 0x8u);  /* 0x801999BC: 0x8C63C6A4  mask=v1 */
    psx_icache_fetch(cpu, 0x801999C0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x801999C0: 0x3C048020 */
    a0 = psx_cyc_load_word(cpu, a0 + -5352, 4, 0x10u);  /* 0x801999C4: 0x8C84EB18  mask=a0 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 -= v1;  /* 0x801999C8: 0x00431023 */
    v1 = psx_cyc_load_half(cpu, a0 + 6, 3, 0x10u);  /* 0x801999CC: 0x94830006  mask=a0 */
    psx_icache_fetch(cpu, 0x801999D0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0--;  /* 0x801999D0: 0x2442FFFF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v0 < v1;  /* 0x801999D4: 0x0043102B */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int remain_ge_ent6 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801999DC: 0x00000000 */
    if (remain_ge_ent6) {
        psx_check_interrupts_at(cpu, 0x80199AFCu);
        cpu->pc = 0x80199AFCu; return;  /* CPS taken: split -> cpst_80199afc */
    } else {
        psx_check_interrupts_at(cpu, 0x801999E0u);
    }

    goto b_801999e0;
     b_801999e0:
    /* if *0x801fc6b4 != 0 -> B80199A54 else B801999F4; v0 = 1. */
    if (psx_slice_block(cpu, 0x801999E0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801999E0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801999E0: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14668, 2, 0x4u);  /* 0x801999E4: 0x8C42C6B4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801999E8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b4_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801999F0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801999F0: 0x24020001 */
    if (fc6b4_ne_0) {
        psx_check_interrupts_at(cpu, 0x80199A54u);
        goto b_80199a54;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801999F4u);
    }

    goto b_801999f4;
     b_801999f4:
    /* sh 1 -> *a0 entry u16 (mark); v1 = *0x801feb14; *0x801fc6b8 = 1; if cb == 0 -> B80199A18 else jalr cb (B80199A10). */
    if (psx_slice_block(cpu, 0x801999F4u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801999F4u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    cpu->write_half(a0, (uint16_t)v0);  /* 0x801999F4: 0xA4820000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80200000u;  /* 0x80200000 */  /* 0x801999F8: 0x3C038020 */
    v1 = psx_cyc_load_word(cpu, v1 + -5356, 3, 0x8u);  /* 0x801999FC: 0x8C63EB14  mask=v1 */
    psx_icache_fetch(cpu, 0x80199A00u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80199A00: 0x24020001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199A04: 0x3C018020 */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int cb14_is_0_b = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14664, v0);  /* 0x80199A0C: 0xAC22C6B8 */
    if (cb14_is_0_b) {
        psx_check_interrupts_at(cpu, 0x80199A18u);
        goto b_80199a18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199A10u);
    }

    goto b_80199a10;
     b_80199a10:
    /* jalr *0x801feb14 callback (ra = 0x80199A18) -> B80199A18. */
    if (psx_slice_block(cpu, 0x80199A10u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A10u);
    psx_cyc_step(cpu, 0x80000008u);  /* mask=v1|ra */
    uint32_t jt_80199A10 = v1;  /* latch indirect target before delay slot */
    ra = 0x80199A18u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A14: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_80199A10);
    cpu->pc = jt_80199A10; return;  /* CPS jalr */

     b_80199a18:
    /* if *0x801fc6b0 == 0 -> B80199A48 (status 8 exit) else *0x801fc6a0++ -> status-8 exit; v0 = 8. */
    if (psx_slice_block(cpu, 0x80199A18u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A18u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199A18: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199A1C: 0x8C42C6B0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199A20u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A20: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_h = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 8;  /* 0x80199A28: 0x24020008 */
    if (fc6b0_is_0_h) {
        psx_check_interrupts_at(cpu, 0x80199A48u);
        goto b_80199a48;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199A2Cu);
    }

    goto b_80199a2c;
     b_80199a2c:
    /* *0x801fc6a0++; v0 = 8 -> B80199A48. */
    if (psx_slice_block(cpu, 0x80199A2Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A2Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199A2C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80199A30u);
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199A30: 0x8C42C6A0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A34: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80199A38: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199A3C: 0x3C018020 */
    psx_icache_fetch(cpu, 0x80199A40u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x80199A40: 0xAC22C6A0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 8;  /* 0x80199A44: 0x24020008 */
    /* fall through to block_80199A48 */

    goto b_80199a48;
     b_80199a48:
    /* Status 8 -> *0x801bcc88, exit piece. */
    if (psx_slice_block(cpu, 0x80199A48u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A48u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199A48: 0x3C01801C */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80199A50u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -13176, v0);  /* 0x80199A50: 0xAC22CC88 */
    psx_check_interrupts_at(cpu, 0x80199D4Cu);
    cpu->pc = 0x80199D4Cu; return;  /* CPS j: split -> cpst_80199d4c */

     b_80199a54:
    /* v0 = s16 lhu(*0x801fc6c0) (table head tag); if v0 == 0 -> exit piece cpst_80199ab0 else B80199A70; v0 = 1. */
    if (psx_slice_block(cpu, 0x80199A54u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A54u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199A54: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14656, 2, 0x4u);  /* 0x80199A58: 0x8C42C6C0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A5C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199A60u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0, 2, 0x4u);  /* 0x80199A60: 0x84420000  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A64: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int tbl0_tag_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80199A6C: 0x24020001 */
    if (tbl0_tag_is_0) {
        psx_check_interrupts_at(cpu, 0x80199AB0u);
        cpu->pc = 0x80199AB0u; return;  /* CPS taken: split -> cpst_80199ab0 */
    } else {
        psx_check_interrupts_at(cpu, 0x80199A70u);
    }

    goto b_80199a70;
     b_80199a70:
    /* sh 0 -> *a0 (clear); if *0x801fc6b0 == 0 -> B80199AA4 (status 9) else *0x801fc6a0++ -> status-9; v0 = 9. */
    if (psx_slice_block(cpu, 0x80199A70u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A70u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    cpu->write_half(a0, (uint16_t)zero);  /* 0x80199A70: 0xA4800000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199A74: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14672, 2, 0x4u);  /* 0x80199A78: 0x8C42C6B0  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A7C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80199A80u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int fc6b0_is_0_i = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 9;  /* 0x80199A84: 0x24020009 */
    if (fc6b0_is_0_i) {
        psx_check_interrupts_at(cpu, 0x80199AA4u);
        goto b_80199aa4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80199A88u);
    }

    goto b_80199a88;
     b_80199a88:
    /* *0x801fc6a0++; v0 = 9 -> B80199AA4. */
    if (psx_slice_block(cpu, 0x80199A88u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80199A88u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x80199A88: 0x3C028020 */
    v0 = psx_cyc_load_word(cpu, v0 + -14688, 2, 0x4u);  /* 0x80199A8C: 0x8C42C6A0  mask=v0 */
    psx_icache_fetch(cpu, 0x80199A90u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80199A90: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x80199A94: 0x24420001 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x80199A98: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -14688, v0);  /* 0x80199A9C: 0xAC22C6A0 */
    psx_icache_fetch(cpu, 0x80199AA0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 9;  /* 0x80199AA0: 0x24020009 */
    /* fall through to block_80199AA4 */

    goto b_80199aa4;
     b_80199aa4:
    /* Tail into cpst_80199aa8: status-9 store to *0x801bcc88 and exit continue in the split piece. */
    if (psx_slice_block(cpu, 0x80199AA4u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80199AA4u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x80199AA4: 0x3C01801C */
    cpu->pc = 0x80199aa8u; return;  /* fallthrough to split piece -> cpst_80199aa8 */
}

/* ======== gpu_prim_pkt_emit_cps (guest 0x80192714) ========
 * GPU ordered-primitive packet emitter — packs drawing primitives
 * (poly FT4 family) into the GPU packet stream.
 *
 * Guest semantics:
 *   entry: clamp prim X -> [0, h8326-1] -> t0+4; clamp Y ->
 *     [0, h8328-1] -> t0+6
 *   if (t0+0)&0x3F != 0            -> normal emit (927D4)
 *   else if (t0+4)&0x3F == 0       -> offscreen emit (928AC)
 *   else                           -> normal emit (927D4)
 *   normal emit: 5-word GPU packet at 0x8020AD20 (pos/uv/col words,
 *     TEXFLUSH via jal 0x80192EC0 x3) + trans-matrix words at
 *     s0=0x8020AD48; jal 0x80192E78 submit -> epilogue
 *   offscreen emit: 4-word packet at 0x8020AD20 (no trans-matrix
 *     stores), then same submit -> epilogue
 *   epilogue 92928: v0=0, restore ra/s0-s2, sp+=32, jr ra.
 * CPS body: timing + IRQ hooks contractual (file header). */
void gpu_prim_pkt_emit_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80192714, Size: 560 bytes, Blocks: 17 */

    /* Prologue sp-=32, save ra/s0-s2; t0=a0 prim rec, t1=a1 cmd buf; load X/Y halfs t0+4/t0+6 (signed + raw). */
block_80192714:
    if (psx_slice_block(cpu, 0x80192714u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80192714u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 32;  /* 0x80192714: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0x111u);  /* mask=a0|t0 */
    t0 = a0;  /* 0x80192718: 0x00804021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 28, ra);  /* 0x8019271C: 0xAFBF001C */
    psx_icache_fetch(cpu, 0x80192720u);
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 24, s2);  /* 0x80192720: 0xAFB20018 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x80192724: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x80192728: 0xAFB00010 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t0 + 4, 3, 0x100u);  /* 0x8019272C: 0x85030004  mask=t0 */
    psx_icache_fetch(cpu, 0x80192730u);
    a0 = psx_cyc_load_half(cpu, t0 + 4, 4, 0x100u);  /* 0x80192730: 0x95040004  mask=t0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int x_neg = ((int32_t)v1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x221u);  /* mask=a1|t1 */
    t1 = a1;  /* 0x80192738: 0x00A04821 */
    if (x_neg) {
        psx_check_interrupts_at(cpu, 0x80192768u);
        /* X negative: v0 = 0. Falls through to the 0x8019276C merge
         * with NO IRQ check on this edge. */
        if (psx_slice_block(cpu, 0x80192768u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x80192768u);
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        v0 = zero;  /* 0x80192768: 0x00001021 */
    } else {
        psx_check_interrupts_at(cpu, 0x8019273Cu);
        /* Clamp X: if sext(X) < 0 -> v0=0 (92768); else v0 = min(X, h8326-1) screen width bound. */
        if (psx_slice_block(cpu, 0x8019273Cu, 9u, 0)) return;
        psx_icache_fetch(cpu, 0x8019273Cu);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019273C: 0x3C02801C */
        psx_icache_fetch(cpu, 0x80192740u);
        v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31964, 2, 0x4u);  /* 0x80192740: 0x84428324  mask=v0 */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x80192744: 0x00000000 */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0--;  /* 0x80192748: 0x2442FFFF */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = (int32_t)v0 < (int32_t)v1;  /* 0x8019274C: 0x0043102A */
        psx_icache_fetch(cpu, 0x80192750u);
        psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
        v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192750: 0x3C03801C */
        v1 = psx_cyc_load_half(cpu, v1 + -31964, 3, 0x8u);  /* 0x80192754: 0x94638324  mask=v1 */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int x_clamp_hi = (v0 != zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = v1 + -1;  /* 0x8019275C: 0x2462FFFF */
        if (x_clamp_hi) {
            psx_check_interrupts_at(cpu, 0x8019276Cu);
            /* v0 = h8326-1 latched in the delay slot above. */
        } else {
            psx_check_interrupts_at(cpu, 0x80192760u);
            /* X in range: v0 = raw X half. */
            if (psx_slice_block(cpu, 0x80192760u, 2u, 0)) return;
            psx_icache_fetch(cpu, 0x80192760u);
            psx_cyc_step(cpu, 0x0u);  /* mask=0 */
            /* delay slot (always executes) */
            psx_cyc_step(cpu, 0x15u);  /* mask=v0|a0 */
            v0 = a0;  /* 0x80192764: 0x00801021 */
            psx_check_interrupts_at(cpu, 0x8019276Cu);
        }
    }

    /* Store clamped X -> t0+4; load Y pair; Y < 0 -> 927A8 (v1=0) else 9277C clamp. */
    if (psx_slice_block(cpu, 0x8019276Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019276Cu);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, t0 + 6, 3, 0x100u);  /* 0x8019276C: 0x85030006  mask=t0 */
    psx_icache_fetch(cpu, 0x80192770u);
    a0 = psx_cyc_load_half(cpu, t0 + 6, 4, 0x100u);  /* 0x80192770: 0x95040006  mask=t0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int y_neg = ((int32_t)v1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x104u);  /* mask=v0|t0 */
    cpu->write_half(t0 + 4, (uint16_t)v0);  /* 0x80192778: 0xA5020004 */
    if (y_neg) {
        psx_check_interrupts_at(cpu, 0x801927A8u);
        /* Y negative: v1 = 0. Falls through to the 0x801927AC merge
         * with NO IRQ check on this edge. */
        if (psx_slice_block(cpu, 0x801927A8u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x801927A8u);
        psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
        v1 = zero;  /* 0x801927A8: 0x00001821 */
    } else {
        psx_check_interrupts_at(cpu, 0x8019277Cu);
        /* Clamp Y: v0 = min(Y, h8328-1) -> v1 = clamped (or raw a0). */
        if (psx_slice_block(cpu, 0x8019277Cu, 9u, 0)) return;
        psx_icache_fetch(cpu, 0x8019277Cu);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019277C: 0x3C02801C */
        psx_icache_fetch(cpu, 0x80192780u);
        v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31962, 2, 0x4u);  /* 0x80192780: 0x84428326  mask=v0 */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x80192784: 0x00000000 */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0--;  /* 0x80192788: 0x2442FFFF */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = (int32_t)v0 < (int32_t)v1;  /* 0x8019278C: 0x0043102A */
        psx_icache_fetch(cpu, 0x80192790u);
        psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
        v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192790: 0x3C03801C */
        v1 = psx_cyc_load_half(cpu, v1 + -31962, 3, 0x8u);  /* 0x80192794: 0x94638326  mask=v1 */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int y_clamp_hi = (v0 != zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
        v1--;  /* 0x8019279C: 0x2463FFFF */
        if (y_clamp_hi) {
            psx_check_interrupts_at(cpu, 0x801927ACu);
            /* v1 = h8328-1 latched in the delay slot above. */
        } else {
            psx_check_interrupts_at(cpu, 0x801927A0u);
            /* Y in range: v1 = raw Y half. */
            if (psx_slice_block(cpu, 0x801927A0u, 2u, 0)) return;
            psx_icache_fetch(cpu, 0x801927A0u);
            psx_cyc_step(cpu, 0x0u);  /* mask=0 */
            /* delay slot (always executes) */
            psx_cyc_step(cpu, 0x19u);  /* mask=v1|a0 */
            v1 = a0;  /* 0x801927A4: 0x00801821 */
            psx_check_interrupts_at(cpu, 0x801927ACu);
        }
    }

    /* Store clamped Y -> t0+6; test prim code fields: (t0+0)&0x3F != 0 -> 927D4 normal emit. */
    if (psx_slice_block(cpu, 0x801927ACu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801927ACu);
    v0 = psx_cyc_load_half(cpu, t0, 2, 0x100u);  /* 0x801927AC: 0x95020000  mask=t0 */
    psx_icache_fetch(cpu, 0x801927B0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801927B0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x003F;  /* 0x801927B4: 0x3042003F */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int code6_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x108u);  /* mask=v1|t0 */
    cpu->write_half(t0 + 6, (uint16_t)v1);  /* 0x801927BC: 0xA5030006 */
    if (code6_ne_0) {
        psx_check_interrupts_at(cpu, 0x801927D4u);
        goto emit_normal;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801927C0u);
    }

    /* code6==0: check (t0+4)&0x3F; ==0 -> 928AC offscreen emit else 927D4. */
    if (psx_slice_block(cpu, 0x801927C0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801927C0u);
    v0 = psx_cyc_load_half(cpu, t0 + 4, 2, 0x100u);  /* 0x801927C0: 0x95020004  mask=t0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801927C4: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x003F;  /* 0x801927C8: 0x3042003F */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int code4_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801927D0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x05FF0000u;  /* 0x05FF0000 */  /* 0x801927D0: 0x3C0205FF */
    if (code4_is_0) {
        psx_check_interrupts_at(cpu, 0x801928ACu);
        goto emit_offscreen;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801927D4u);
    }

    /* Normal emit: build 5-word GPU packet at 0x8020AD20 (pos/uv/col words, TEXFLUSH via ao_jal 0x80192EC0 x3) + trans matrix words at s0=0x8020AD48; then ao_jal 0x80192E78 submit -> epilogue. */
emit_normal:
    if (psx_slice_block(cpu, 0x801927D4u, 42u, 0)) return;
    psx_icache_fetch(cpu, 0x801927D4u);
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 = 0x00FF0000u;  /* 0x00FF0000 */  /* 0x801927D4: 0x3C0600FF */
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 |= 0xFFFF;  /* 0x801927D8: 0x34C6FFFF */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0xE4FF0000u;  /* 0xE4FF0000 */  /* 0x801927DC: 0x3C04E4FF */
    psx_icache_fetch(cpu, 0x801927E0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 |= 0xFFFF;  /* 0x801927E0: 0x3484FFFF */
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 = 0x03FF0000u;  /* 0x03FF0000 */  /* 0x801927E4: 0x3C0703FF */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x801927E8: 0x3C058020 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 -= 21216;  /* 0x801927EC: 0x24A5AD20 */
    psx_icache_fetch(cpu, 0x801927F0u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x80200000u;  /* 0x80200000 */  /* 0x801927F0: 0x3C108020 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 21176;  /* 0x801927F4: 0x2610AD48 */
    psx_cyc_step(cpu, 0x10044u);  /* mask=v0|a2|s0 */
    v0 = s0 & a2;  /* 0x801927F8: 0x02061024 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x08000000u;  /* 0x08000000 */  /* 0x801927FC: 0x3C030800 */
    psx_icache_fetch(cpu, 0x80192800u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x80192800: 0x00431025 */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 = 0xE3000000u;  /* 0xE3000000 */  /* 0x80192804: 0x3C11E300 */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2 = 0xE5000000u;  /* 0xE5000000 */  /* 0x80192808: 0x3C12E500 */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1, v0);  /* 0x8019280C: 0xACA20000 */
    psx_icache_fetch(cpu, 0x80192810u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0xE6000000u;  /* 0xE6000000 */  /* 0x80192810: 0x3C02E600 */
    psx_cyc_step(cpu, 0x240u);  /* mask=a2|t1 */
    a2 = t1 & a2;  /* 0x80192814: 0x01263024 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x60000000u;  /* 0x60000000 */  /* 0x80192818: 0x3C036000 */
    psx_cyc_step(cpu, 0x48u);  /* mask=v1|a2 */
    a2 |= v1;  /* 0x8019281C: 0x00C33025 */
    psx_icache_fetch(cpu, 0x80192820u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1 + 16, v0);  /* 0x80192820: 0xACA20010 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192824: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192828: 0x8C428428  mask=v0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0xE1000000u;  /* 0xE1000000 */  /* 0x8019282C: 0x3C03E100 */
    psx_icache_fetch(cpu, 0x80192830u);
    psx_cyc_step(cpu, 0x20020u);  /* mask=a1|s1 */
    cpu->write_word(a1 + 4, s1);  /* 0x80192830: 0xACB10004 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    cpu->write_word(a1 + 8, a0);  /* 0x80192834: 0xACA40008 */
    psx_cyc_step(cpu, 0x40020u);  /* mask=a1|s2 */
    cpu->write_word(a1 + 12, s2);  /* 0x80192838: 0xACB2000C */
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x8019283C: 0x8C440000  mask=v0 */
    psx_icache_fetch(cpu, 0x80192840u);
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = (uint32_t)t1 >> 31;  /* 0x80192840: 0x000917C2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 10;  /* 0x80192844: 0x00021280 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x80192848: 0x00431025 */
    psx_cyc_step(cpu, 0x60u);  /* mask=a1|a2 */
    cpu->write_word(a1 + 24, a2);  /* 0x8019284C: 0xACA60018 */
    psx_icache_fetch(cpu, 0x80192850u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 &= 0x07FF;  /* 0x80192850: 0x308407FF */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 |= v0;  /* 0x80192854: 0x00822025 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    cpu->write_word(a1 + 20, a0);  /* 0x80192858: 0xACA40014 */
    v0 = psx_cyc_load_word(cpu, t0, 2, 0x100u);  /* 0x8019285C: 0x8D020000  mask=t0 */
    psx_icache_fetch(cpu, 0x80192860u);
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 |= 0xFFFF;  /* 0x80192860: 0x34E7FFFF */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1 + 28, v0);  /* 0x80192864: 0xACA2001C */
    v0 = psx_cyc_load_word(cpu, t0 + 4, 2, 0x100u);  /* 0x80192868: 0x8D020004  mask=t0 */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 3;  /* 0x8019286C: 0x24040003 */
    psx_icache_fetch(cpu, 0x80192870u);
    psx_cyc_step(cpu, 0x10080u);  /* mask=a3|s0 */
    cpu->write_word(s0, a3);  /* 0x80192870: 0xAE070000 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019287Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1 + 32, v0);  /* 0x80192878: 0xACA20020 */
    psx_check_interrupts_at(cpu, 0x80192EC0u);
    ao_jal(0x80192EC0u, 0x8019287Cu);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019287Cu);

    /* Emit word1 (E300|t1 hi) via jal 0x80192EC0 -> 9288C. */
    if (psx_slice_block(cpu, 0x8019287Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019287Cu);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 4;  /* 0x8019287C: 0x24040004 */
    psx_icache_fetch(cpu, 0x80192880u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 |= s1;  /* 0x80192880: 0x00511025 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019288Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 4, v0);  /* 0x80192888: 0xAE020004 */
    psx_check_interrupts_at(cpu, 0x80192EC0u);
    ao_jal(0x80192EC0u, 0x8019288Cu);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019288Cu);

    /* Emit word2 (E400|..) via jal -> 928A0. */
    if (psx_slice_block(cpu, 0x8019288Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019288Cu);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 5;  /* 0x8019288C: 0x24040005 */
    psx_icache_fetch(cpu, 0x80192890u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0xE4000000u;  /* 0xE4000000 */  /* 0x80192890: 0x3C03E400 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x80192894: 0x00431025 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801928A0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 8, v0);  /* 0x8019289C: 0xAE020008 */
    psx_check_interrupts_at(cpu, 0x80192EC0u);
    ao_jal(0x80192EC0u, 0x801928A0u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801928A0u);

    /* Emit word3 (E500|..) -> 9291C submit. */
    if (psx_slice_block(cpu, 0x801928A0u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801928A0u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 |= s2;  /* 0x801928A0: 0x00521025 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_word(s0 + 12, v0);  /* 0x801928A8: 0xAE02000C */
    psx_check_interrupts_at(cpu, 0x8019291Cu);
    goto submit_pkt;  /* j — skips the offscreen emit block */

    /* Offscreen emit: 4-word packet at 0x8020AD20 (no trans-matrix stores), then 9291C. */
emit_offscreen:
    if (psx_slice_block(cpu, 0x801928ACu, 28u, 0)) return;
    psx_icache_fetch(cpu, 0x801928ACu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 |= 0xFFFF;  /* 0x801928AC: 0x3442FFFF */
    psx_icache_fetch(cpu, 0x801928B0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x00FF0000u;  /* 0x00FF0000 */  /* 0x801928B0: 0x3C0300FF */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 |= 0xFFFF;  /* 0x801928B4: 0x3463FFFF */
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 = 0x80200000u;  /* 0x80200000 */  /* 0x801928B8: 0x3C068020 */
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 -= 21216;  /* 0x801928BC: 0x24C6AD20 */
    psx_icache_fetch(cpu, 0x801928C0u);
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_word(a2, v0);  /* 0x801928C0: 0xACC20000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0xE6000000u;  /* 0xE6000000 */  /* 0x801928C4: 0x3C02E600 */
    psx_cyc_step(cpu, 0x208u);  /* mask=v1|t1 */
    v1 = t1 & v1;  /* 0x801928C8: 0x01231824 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x02000000u;  /* 0x02000000 */  /* 0x801928CC: 0x3C050200 */
    psx_icache_fetch(cpu, 0x801928D0u);
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_word(a2 + 4, v0);  /* 0x801928D0: 0xACC20004 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801928D4: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x801928D8: 0x8C428428  mask=v0 */
    psx_cyc_step(cpu, 0x28u);  /* mask=v1|a1 */
    v1 |= a1;  /* 0x801928DC: 0x00651825 */
    psx_icache_fetch(cpu, 0x801928E0u);
    a0 = psx_cyc_load_word(cpu, v0, 4, 0x4u);  /* 0x801928E0: 0x8C440000  mask=v0 */
    psx_cyc_step(cpu, 0x204u);  /* mask=v0|t1 */
    v0 = (uint32_t)t1 >> 31;  /* 0x801928E4: 0x000917C2 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 10;  /* 0x801928E8: 0x00021280 */
    psx_cyc_step(cpu, 0x48u);  /* mask=v1|a2 */
    cpu->write_word(a2 + 12, v1);  /* 0x801928EC: 0xACC3000C */
    psx_icache_fetch(cpu, 0x801928F0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0xE1000000u;  /* 0xE1000000 */  /* 0x801928F0: 0x3C03E100 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x801928F4: 0x00431025 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 &= 0x07FF;  /* 0x801928F8: 0x308407FF */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 |= v0;  /* 0x801928FC: 0x00822025 */
    psx_icache_fetch(cpu, 0x80192900u);
    psx_cyc_step(cpu, 0x50u);  /* mask=a0|a2 */
    cpu->write_word(a2 + 8, a0);  /* 0x80192900: 0xACC40008 */
    v0 = psx_cyc_load_word(cpu, t0, 2, 0x100u);  /* 0x80192904: 0x8D020000  mask=t0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192908: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_word(a2 + 16, v0);  /* 0x8019290C: 0xACC20010 */
    psx_icache_fetch(cpu, 0x80192910u);
    v0 = psx_cyc_load_word(cpu, t0 + 4, 2, 0x100u);  /* 0x80192910: 0x8D020004  mask=t0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192914: 0x00000000 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_word(a2 + 20, v0);  /* 0x80192918: 0xACC20014 */
    /* fall through to submit_pkt */

    /* ao_jal 0x80192E78 (pkt submit) -> 92928. */
submit_pkt:
    if (psx_slice_block(cpu, 0x8019291Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8019291Cu);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019291C: 0x3C048020 */
    psx_icache_fetch(cpu, 0x80192920u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80192928u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 21216;  /* 0x80192924: 0x2484AD20 */
    psx_check_interrupts_at(cpu, 0x80192E78u);
    ao_jal(0x80192E78u, 0x80192928u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80192928u);

    /* Epilogue: v0=0, restore ra/s0-s2, sp+=32, jr $ra. */
    if (psx_slice_block(cpu, 0x80192928u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80192928u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x80192928: 0x00001021 */
    ra = psx_cyc_load_word(cpu, sp + 28, 31, 0x20000000u);  /* 0x8019292C: 0x8FBF001C  mask=sp */
    psx_icache_fetch(cpu, 0x80192930u);
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x80192930: 0x8FB20018  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x80192934: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x80192938: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_8019293C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192940u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 32;  /* 0x80192940: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_8019293C);
    cpu->pc = jt_8019293C; return;  /* CPS: jr $ra */
}
/* ======== gpu_texprim_pkt_emit_cps (guest 0x80191FC8) ========
 * GPU textured-primitive packet emitter — packs textured primitives
 * (poly FT4 + texpage/clut words) into the GPU packet stream.
 *
 * Guest semantics (a0 = pkt buf -> s1, a1 = prim rec -> s0):
 *   prologue sp-=40, save s0/s1/ra
 *   jal 0x80192450 (uv/attr setup)         -> store -> s1+4
 *   X=(h4+h0-1)<<16>>16, Y=(h2+h6-1) packed
 *     jal 0x801924E8 (pos calc)            -> store -> s1+8
 *   jal 0x80192580 (h8/hA pair)            -> store -> s1+12
 *   jal 0x80192430 (bytes s0+0x17/0x16+h0x14) -> store -> s1+16
 *   a0=s0+12; jal 0x8019259C               -> store -> s1+20
 *   s1+24 = 0xE6000000 (cmd word)
 *   if byte[s0+0x18] == 0 -> skip vertex emit (21A4)
 *   else:
 *     copy 4 UV halfs s0+0/2/4/6 -> sp+16..22
 *     clamp X to [0, h8324-1] -> sp+20; clamp Y -> sp+22
 *     emit 3 prim verts: UV words s1+0/4/8, CLUT/texpage word from
 *       s0+0x19/0x1A/0x1B, pos words sp+16/20 -> packet
 *   21A4: vert count-1 -> s1+3; epilogue restore s0/s1/ra, sp+=40,
 *   jr ra -> v0.
 * CPS body: timing + IRQ hooks contractual (file header). */
void gpu_texprim_pkt_emit_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  /* ATOMIC port: entry 0x80191FC8 is the only clean_cps.map row — the
   * cpst_ block labels were intra-function flow only. Structured
   * rewrite: five helper jals run linearly, then the tex-flag vertex
   * skip is one forward goto, the X/Y clamps are nested if/else
   * (neg -> 0, hi -> dim-1, else pass-through). Every psx_* timing call
   * kept verbatim and in exact guest order on every path; per-edge
   * psx_check_interrupts_at resume PCs unchanged — including the
   * edge-keyed asymmetry where 0x80192124/0x80192118 reach the emit
   * block with their own checks while the y_neg and y_clamp_hi paths
   * enter it with none. */

    /* Address: 0x80191FC8, Size: 504 bytes, Blocks: 15 */

    /* 0x80191FC8: Prologue sp-=40, save s0/s1/ra; s0=a1 prim rec,
     * s1=a0 pkt buf; ao_jal 0x80192450 (uv/attr setup) -> 1FF0. */
    if (psx_slice_block(cpu, 0x80191FC8u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80191FC8u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 40;  /* 0x80191FC8: 0x27BDFFD8 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 24, s0);  /* 0x80191FCC: 0xAFB00018 */
    psx_icache_fetch(cpu, 0x80191FD0u);
    psx_cyc_step(cpu, 0x10021u);  /* mask=a1|s0 */
    s0 = a1;  /* 0x80191FD0: 0x00A08021 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 28, s1);  /* 0x80191FD4: 0xAFB1001C */
    psx_cyc_step(cpu, 0x20011u);  /* mask=a0|s1 */
    s1 = a0;  /* 0x80191FD8: 0x00808821 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 32, ra);  /* 0x80191FDC: 0xAFBF0020 */
    psx_icache_fetch(cpu, 0x80191FE0u);
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0, 4, 0x10000u);  /* 0x80191FE0: 0x86040000  mask=s0 */
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 5, 0x10000u);  /* 0x80191FE4: 0x86050002  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80191FF0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80191FEC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80192450u);
    ao_jal(0x80192450u, 0x80191FF0u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80191FF0u);

    /* 0x80191FF0: Store result -> s1+4; compute X=(h4+h0-1)<<16>>16,
     * Y=(h2+h6-1) packed -> ao_jal 0x801924E8 (pos calc) -> 2028. */
    if (psx_slice_block(cpu, 0x80191FF0u, 14u, 0)) return;
    psx_icache_fetch(cpu, 0x80191FF0u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 4, v0);  /* 0x80191FF0: 0xAE220004 */
    a0 = psx_cyc_load_half(cpu, s0 + 4, 4, 0x10000u);  /* 0x80191FF4: 0x96040004  mask=s0 */
    v0 = psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x80191FF8: 0x96020000  mask=s0 */
    a1 = psx_cyc_load_half(cpu, s0 + 2, 5, 0x10000u);  /* 0x80191FFC: 0x96050002  mask=s0 */
    psx_icache_fetch(cpu, 0x80192000u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x80192000: 0x00822021 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0--;  /* 0x80192004: 0x2484FFFF */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 <<= 16;  /* 0x80192008: 0x00042400 */
    v0 = psx_cyc_load_half(cpu, s0 + 6, 2, 0x10000u);  /* 0x8019200C: 0x96020006  mask=s0 */
    psx_icache_fetch(cpu, 0x80192010u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = (int32_t)a0 >> 16;  /* 0x80192010: 0x00042403 */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 += v0;  /* 0x80192014: 0x00A22821 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1--;  /* 0x80192018: 0x24A5FFFF */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 <<= 16;  /* 0x8019201C: 0x00052C00 */
    psx_icache_fetch(cpu, 0x80192020u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80192028u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = (int32_t)a1 >> 16;  /* 0x80192024: 0x00052C03 */
    psx_check_interrupts_at(cpu, 0x801924E8u);
    ao_jal(0x801924E8u, 0x80192028u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80192028u);

    /* 0x80192028: Store -> s1+8; ao_jal 0x80192580 on h8/hA pair -> 203C. */
    if (psx_slice_block(cpu, 0x80192028u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80192028u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 8, v0);  /* 0x80192028: 0xAE220008 */
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 8, 4, 0x10000u);  /* 0x8019202C: 0x86040008  mask=s0 */
    psx_icache_fetch(cpu, 0x80192030u);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 10, 5, 0x10000u);  /* 0x80192030: 0x8605000A  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019203Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192038: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80192580u);
    ao_jal(0x80192580u, 0x8019203Cu);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019203Cu);

    /* 0x8019203C: Store -> s1+12; ao_jal 0x80192430 on bytes
     * s0+0x17/0x16 + h0x14 -> 2054. */
    if (psx_slice_block(cpu, 0x8019203Cu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019203Cu);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 12, v0);  /* 0x8019203C: 0xAE22000C */
    psx_icache_fetch(cpu, 0x80192040u);
    a0 = psx_cyc_load_byte(cpu, s0 + 23, 4, 0x10000u);  /* 0x80192040: 0x92040017  mask=s0 */
    a1 = psx_cyc_load_byte(cpu, s0 + 22, 5, 0x10000u);  /* 0x80192044: 0x92050016  mask=s0 */
    a2 = psx_cyc_load_half(cpu, s0 + 20, 6, 0x10000u);  /* 0x80192048: 0x96060014  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80192054u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192050u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192050: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80192430u);
    ao_jal(0x80192430u, 0x80192054u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80192054u);

    /* 0x80192054: a0 = s0+12; ao_jal 0x8019259C -> 2060; the jal delay
     * slot stores the previous v0 -> s1+16. */
    if (psx_slice_block(cpu, 0x80192054u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80192054u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    a0 = s0 + 12;  /* 0x80192054: 0x2604000C */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80192060u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 16, v0);  /* 0x8019205C: 0xAE220010 */
    psx_check_interrupts_at(cpu, 0x8019259Cu);
    ao_jal(0x8019259Cu, 0x80192060u);
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x80192060u);

    /* 0x80192060: Store -> s1+20; s1+24 = 0xE6000000 cmd word;
     * byte [s0+0x18] == 0 -> skip vertex emit (21A4) else 207C. */
    if (psx_slice_block(cpu, 0x80192060u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80192060u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 20, v0);  /* 0x80192060: 0xAE220014 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0xE6000000u;  /* 0xE6000000 */  /* 0x80192064: 0x3C02E600 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_word(s1 + 24, v0);  /* 0x80192068: 0xAE220018 */
    v0 = psx_cyc_load_byte(cpu, s0 + 24, 2, 0x10000u);  /* 0x8019206C: 0x92020018  mask=s0 */
    psx_icache_fetch(cpu, 0x80192070u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192070: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int tex_flag_is_0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x101u);  /* mask=t0 */
    t0 = 7;  /* 0x80192078: 0x24080007 */
    if (tex_flag_is_0) {
        psx_check_interrupts_at(cpu, 0x801921A4u);
        goto epi_21a4;  /* skip vertex emit */
    }
    psx_check_interrupts_at(cpu, 0x8019207Cu);

    /* 0x8019207C: Copy 4 UV halfs s0+0/2/4/6 -> sp+16..22; clamp X:
     * sext(h4) < 0 -> 0 else min(h8324-1) -> sp+20. */
    if (psx_slice_block(cpu, 0x8019207Cu, 16u, 0)) return;
    psx_icache_fetch(cpu, 0x8019207Cu);
    v0 = psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x8019207C: 0x96020000  mask=s0 */
    psx_icache_fetch(cpu, 0x80192080u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192080: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 16, (uint16_t)v0);  /* 0x80192084: 0xA7A20010 */
    v0 = psx_cyc_load_half(cpu, s0 + 2, 2, 0x10000u);  /* 0x80192088: 0x96020002  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019208C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80192090u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 18, (uint16_t)v0);  /* 0x80192090: 0xA7A20012 */
    a0 = psx_cyc_load_half(cpu, s0 + 4, 4, 0x10000u);  /* 0x80192094: 0x96040004  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80192098: 0x00000000 */
    psx_cyc_step(cpu, 0x20000010u);  /* mask=a0|sp */
    cpu->write_half(sp + 20, (uint16_t)a0);  /* 0x8019209C: 0xA7A40014 */
    psx_icache_fetch(cpu, 0x801920A0u);
    v0 = psx_cyc_load_half(cpu, s0 + 6, 2, 0x10000u);  /* 0x801920A0: 0x96020006  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801920A4: 0x00000000 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 22, (uint16_t)v0);  /* 0x801920A8: 0xA7A20016 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 << 16;  /* 0x801920AC: 0x00041400 */
    psx_icache_fetch(cpu, 0x801920B0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v0 >> 16;  /* 0x801920B0: 0x00021C03 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int x_neg = ((int32_t)v1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801920B8: 0x00001021 */
    if (x_neg) {
        /* X < 0 -> clamped v0 = 0 (delay slot) -> store at 20E4. */
        psx_check_interrupts_at(cpu, 0x801920E4u);
    } else {
        psx_check_interrupts_at(cpu, 0x801920BCu);

        /* 0x801920BC: X upper clamp — v0 = min(x, h8324-1); the branch
         * delay slot pre-loads v0 = h8324-1 for the clamp path. */
        if (psx_slice_block(cpu, 0x801920BCu, 9u, 0)) return;
        psx_icache_fetch(cpu, 0x801920BCu);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801920BC: 0x3C02801C */
        psx_icache_fetch(cpu, 0x801920C0u);
        v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31964, 2, 0x4u);  /* 0x801920C0: 0x84428324  mask=v0 */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801920C4: 0x00000000 */
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0--;  /* 0x801920C8: 0x2442FFFF */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = (int32_t)v0 < (int32_t)v1;  /* 0x801920CC: 0x0043102A */
        psx_icache_fetch(cpu, 0x801920D0u);
        psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
        v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801920D0: 0x3C03801C */
        v1 = psx_cyc_load_half(cpu, v1 + -31964, 3, 0x8u);  /* 0x801920D4: 0x94638324  mask=v1 */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int x_clamp_hi = (v0 != zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = v1 + -1;  /* 0x801920DC: 0x2462FFFF */
        if (x_clamp_hi) {
            psx_check_interrupts_at(cpu, 0x801920E4u);
        } else {
            psx_check_interrupts_at(cpu, 0x801920E0u);

            /* 0x801920E0: X pass-through — v0 = a0 (raw half). */
            if (psx_slice_block(cpu, 0x801920E0u, 1u, 0)) return;
            psx_icache_fetch(cpu, 0x801920E0u);
            psx_cyc_step(cpu, 0x15u);  /* mask=v0|a0 */
            v0 = a0;  /* 0x801920E0: 0x00801021 */
        }
    }

    /* 0x801920E4: Store clamped X -> sp+20; clamp Y on sp+22:
     * <0 -> 2120 (v0=0) else 20F4. */
    if (psx_slice_block(cpu, 0x801920E4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801920E4u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, sp + 22, 3, 0x20000000u);  /* 0x801920E4: 0x87A30016  mask=sp */
    a0 = psx_cyc_load_half(cpu, sp + 22, 4, 0x20000000u);  /* 0x801920E8: 0x97A40016  mask=sp */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    int y_neg = ((int32_t)v1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801920F0u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 20, (uint16_t)v0);  /* 0x801920F0: 0xA7A20014 */
    if (y_neg) {
        /* Y < 0 -> clamped v0 = 0 -> emit at 2124 (no IRQ check on this
         * edge, matching the original fall-through). */
        psx_check_interrupts_at(cpu, 0x80192120u);
        if (psx_slice_block(cpu, 0x80192120u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x80192120u);
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        v0 = zero;  /* 0x80192120: 0x00001021 */
    } else {
        psx_check_interrupts_at(cpu, 0x801920F4u);

        /* 0x801920F4: Y upper clamp — v0 = min(y, h8326-1); delay slot
         * pre-loads v0 = h8326-1 for the clamp path. */
        if (psx_slice_block(cpu, 0x801920F4u, 9u, 0)) return;
        psx_icache_fetch(cpu, 0x801920F4u);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801920F4: 0x3C02801C */
        v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31962, 2, 0x4u);  /* 0x801920F8: 0x84428326  mask=v0 */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x801920FC: 0x00000000 */
        psx_icache_fetch(cpu, 0x80192100u);
        psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
        v0--;  /* 0x80192100: 0x2442FFFF */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = (int32_t)v0 < (int32_t)v1;  /* 0x80192104: 0x0043102A */
        psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
        v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192108: 0x3C03801C */
        v1 = psx_cyc_load_half(cpu, v1 + -31962, 3, 0x8u);  /* 0x8019210C: 0x94638326  mask=v1 */
        psx_icache_fetch(cpu, 0x80192110u);
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int y_clamp_hi = (v0 != zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
        v0 = v1 + -1;  /* 0x80192114: 0x2462FFFF */
        if (y_clamp_hi) {
            psx_check_interrupts_at(cpu, 0x80192124u);
        } else {
            psx_check_interrupts_at(cpu, 0x80192118u);

            /* 0x80192118: Y pass-through — v0 = a0 (raw half). */
            if (psx_slice_block(cpu, 0x80192118u, 2u, 0)) return;
            psx_icache_fetch(cpu, 0x80192118u);
            psx_cyc_step(cpu, 0x0u);  /* mask=0 */
            /* delay slot (always executes) */
            psx_cyc_step(cpu, 0x15u);  /* mask=v0|a0 */
            v0 = a0;  /* 0x8019211C: 0x00801021 */
            psx_check_interrupts_at(cpu, 0x80192124u);
        }
    }

    /* 0x80192124: Emit 3 prim verts — UV words at s1+0/4/8 (t0*4
     * offsets, t0 runs 7->10), CLUT/texpage word from s0+0x19/0x1A/0x1B,
     * pos words sp+16/20 -> packet; -> 21A4. */
    if (psx_slice_block(cpu, 0x80192124u, 32u, 0)) return;
    psx_icache_fetch(cpu, 0x80192124u);
    psx_cyc_step(cpu, 0x140u);  /* mask=a2|t0 */
    a2 = t0 << 2;  /* 0x80192124: 0x00083080 */
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0++;  /* 0x80192128: 0x25080001 */
    psx_cyc_step(cpu, 0x180u);  /* mask=a3|t0 */
    a3 = t0 << 2;  /* 0x8019212C: 0x00083880 */
    psx_icache_fetch(cpu, 0x80192130u);
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0++;  /* 0x80192130: 0x25080001 */
    psx_cyc_step(cpu, 0x120u);  /* mask=a1|t0 */
    a1 = t0 << 2;  /* 0x80192134: 0x00082880 */
    psx_cyc_step(cpu, 0x100u);  /* mask=t0 */
    t0++;  /* 0x80192138: 0x25080001 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 22, (uint16_t)v0);  /* 0x8019213C: 0xA7A20016 */
    psx_icache_fetch(cpu, 0x80192140u);
    v0 = psx_cyc_load_half(cpu, sp + 16, 2, 0x20000000u);  /* 0x80192140: 0x97A20010  mask=sp */
    v1 = psx_cyc_load_half(cpu, s0 + 8, 3, 0x10000u);  /* 0x80192144: 0x96030008  mask=s0 */
    psx_cyc_step(cpu, 0x20040u);  /* mask=a2|s1 */
    a2 += s1;  /* 0x80192148: 0x00D13021 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 -= v1;  /* 0x8019214C: 0x00431023 */
    psx_icache_fetch(cpu, 0x80192150u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 16, (uint16_t)v0);  /* 0x80192150: 0xA7A20010 */
    v0 = psx_cyc_load_half(cpu, sp + 18, 2, 0x20000000u);  /* 0x80192154: 0x97A20012  mask=sp */
    v1 = psx_cyc_load_half(cpu, s0 + 10, 3, 0x10000u);  /* 0x80192158: 0x9603000A  mask=s0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x60000000u;  /* 0x60000000 */  /* 0x8019215C: 0x3C046000 */
    psx_icache_fetch(cpu, 0x80192160u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 -= v1;  /* 0x80192160: 0x00431023 */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_half(sp + 18, (uint16_t)v0);  /* 0x80192164: 0xA7A20012 */
    v0 = psx_cyc_load_byte(cpu, s0 + 27, 2, 0x10000u);  /* 0x80192168: 0x9202001B  mask=s0 */
    v1 = psx_cyc_load_byte(cpu, s0 + 26, 3, 0x10000u);  /* 0x8019216C: 0x9203001A  mask=s0 */
    psx_icache_fetch(cpu, 0x80192170u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 16;  /* 0x80192170: 0x00021400 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 8;  /* 0x80192174: 0x00031A00 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 |= a0;  /* 0x80192178: 0x00641825 */
    a0 = psx_cyc_load_byte(cpu, s0 + 25, 4, 0x10000u);  /* 0x8019217C: 0x92040019  mask=s0 */
    psx_icache_fetch(cpu, 0x80192180u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 |= v1;  /* 0x80192180: 0x00431025 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 |= a0;  /* 0x80192184: 0x00441025 */
    psx_cyc_step(cpu, 0x44u);  /* mask=v0|a2 */
    cpu->write_word(a2, v0);  /* 0x80192188: 0xACC20000 */
    v0 = psx_cyc_load_word(cpu, sp + 16, 2, 0x20000000u);  /* 0x8019218C: 0x8FA20010  mask=sp */
    psx_icache_fetch(cpu, 0x80192190u);
    psx_cyc_step(cpu, 0x20080u);  /* mask=a3|s1 */
    a3 += s1;  /* 0x80192190: 0x00F13821 */
    psx_cyc_step(cpu, 0x84u);  /* mask=v0|a3 */
    cpu->write_word(a3, v0);  /* 0x80192194: 0xACE20000 */
    v0 = psx_cyc_load_word(cpu, sp + 20, 2, 0x20000000u);  /* 0x80192198: 0x8FA20014  mask=sp */
    psx_cyc_step(cpu, 0x20020u);  /* mask=a1|s1 */
    a1 += s1;  /* 0x8019219C: 0x00B12821 */
    psx_icache_fetch(cpu, 0x801921A0u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1, v0);  /* 0x801921A0: 0xACA20000 */
    /* fall through to epilogue */

epi_21a4:
    /* 0x801921A4: Store vert count-1 -> s1+3; epilogue restore
     * s0/s1/ra, sp+=40, jr $ra. */
    if (psx_slice_block(cpu, 0x801921A4u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801921A4u);
    psx_cyc_step(cpu, 0x104u);  /* mask=v0|t0 */
    v0 = t0 + -1;  /* 0x801921A4: 0x2502FFFF */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    cpu->write_byte(s1 + 3, (uint8_t)v0);  /* 0x801921A8: 0xA2220003 */
    ra = psx_cyc_load_word(cpu, sp + 32, 31, 0x20000000u);  /* 0x801921AC: 0x8FBF0020  mask=sp */
    psx_icache_fetch(cpu, 0x801921B0u);
    s1 = psx_cyc_load_word(cpu, sp + 28, 17, 0x20000000u);  /* 0x801921B0: 0x8FB1001C  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x801921B4: 0x8FB00018  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801921B8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 40;  /* 0x801921BC: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_801921B8);
    cpu->pc = jt_801921B8; return;  /* CPS: jr $ra */
}
/* ======== cd_read_poll_cps (guest 0x80198e2c) ========
 * Timing-faithful clean CPS port of cpst_80198e2c (br2eu_func_80198E2C) —
 * verbatim cpst_ transliteration: every psx_cyc_* / psx_icache_fetch/
 * psx_slice_block/psx_check_interrupts_at kept; cpu->pc resume-switch
 * and CPS jal tail-dispatch contract preserved. Rows in
 * clean_cps.map route entry + continuations here. */
void cd_read_poll_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80198E2C, Size: 260 bytes, Blocks: 18 */
  if (cpu->pc == 0x80198E64u) { cpu->pc = 0; goto b_80198e64; }
  if (cpu->pc == 0x80198E94u) { cpu->pc = 0; goto b_80198e94; }
  if (cpu->pc == 0x80198EB4u) { cpu->pc = 0; goto b_80198eb4; }
  if (cpu->pc == 0x80198EF4u) { cpu->pc = 0; goto b_80198ef4; }
  if (cpu->pc == 0x80198E5Cu) { cpu->pc = 0; goto b_80198e5c; }
  if (cpu->pc == 0x80198E7Cu) { cpu->pc = 0; goto b_80198e7c; }
  if (cpu->pc == 0x80198E8Cu) { cpu->pc = 0; goto b_80198e8c; }
  if (cpu->pc == 0x80198EACu) { cpu->pc = 0; goto b_80198eac; }
  if (cpu->pc == 0x80198EC0u) { cpu->pc = 0; goto b_80198ec0; }
  if (cpu->pc == 0x80198EC4u) { cpu->pc = 0; goto b_80198ec4; }
  if (cpu->pc == 0x80198ECCu) { cpu->pc = 0; goto b_80198ecc; }
  if (cpu->pc == 0x80198EDCu) { cpu->pc = 0; goto b_80198edc; }
  if (cpu->pc == 0x80198EE4u) { cpu->pc = 0; goto b_80198ee4; }
  if (cpu->pc == 0x80198EECu) { cpu->pc = 0; goto b_80198eec; }
  if (cpu->pc == 0x80198F04u) { cpu->pc = 0; goto b_80198f04; }
  if (cpu->pc == 0x80198F0Cu) { cpu->pc = 0; goto b_80198f0c; }
  if (cpu->pc == 0x80198F10u) { cpu->pc = 0; goto b_80198f10; }

  cpu->pc = 0;
    /* Entry: frame (sp-=40); s3 = a0, s4 = a1; s1 = 0x801BCB94, s2 = s1+8 (CD poll state globals) -> B80198E5C. */
    if (psx_slice_block(cpu, 0x80198E2Cu, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E2Cu);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 40;  /* 0x80198E2C: 0x27BDFFD8 */
    psx_icache_fetch(cpu, 0x80198E30u);
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 28, s3);  /* 0x80198E30: 0xAFB3001C */
    psx_cyc_step(cpu, 0x80011u);  /* mask=a0|s3 */
    s3 = a0;  /* 0x80198E34: 0x00809821 */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 32, s4);  /* 0x80198E38: 0xAFB40020 */
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    s4 = a1;  /* 0x80198E3C: 0x00A0A021 */
    psx_icache_fetch(cpu, 0x80198E40u);
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x80198E40: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198E44: 0x3C11801C */
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 -= 13412;  /* 0x80198E48: 0x2631CB9C */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 24, s2);  /* 0x80198E4C: 0xAFB20018 */
    psx_icache_fetch(cpu, 0x80198E50u);
    psx_cyc_step(cpu, 0x60000u);  /* mask=s1|s2 */
    s2 = s1 + 8;  /* 0x80198E50: 0x26320008 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 36, ra);  /* 0x80198E54: 0xAFBF0024 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x80198E58: 0xAFB00010 */
    /* fall through to block_80198E5C */

    goto b_80198e5c;
     b_80198e5c:
    /* a0 = -1; jal cpst_8019a460 (timestamp); resume B80198E64. */
    if (psx_slice_block(cpu, 0x80198E5Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E5Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198E64u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198E60u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198E60: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198e64:
    /* v1 = *s1 + 1200; s0 = -1; if now(ts) > deadline -> B80198EC4 else B80198E7C. */
    if (psx_slice_block(cpu, 0x80198E64u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E64u);
    v1 = psx_cyc_load_word(cpu, s1, 3, 0x20000u);  /* 0x80198E64: 0x8E230000  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198E68: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 1200;  /* 0x80198E6C: 0x246304B0 */
    psx_icache_fetch(cpu, 0x80198E70u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80198E70: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int deadline_passed = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = -1;  /* 0x80198E78: 0x2410FFFF */
    if (deadline_passed) {
        psx_check_interrupts_at(cpu, 0x80198EC4u);
        goto b_80198ec4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198E7Cu);
    }

    goto b_80198e7c;
     b_80198e7c:
    /* v0 = *(s1-8); if v0 < 0 -> B80198EAC (open read) else B80198E8C. */
    if (psx_slice_block(cpu, 0x80198E7Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E7Cu);
    v0 = psx_cyc_load_word(cpu, s1 + -8, 2, 0x20000u);  /* 0x80198E7C: 0x8E22FFF8  mask=s1 */
    psx_icache_fetch(cpu, 0x80198E80u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198E80: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int stat_is_neg = ((int32_t)v0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198E88: 0x00000000 */
    if (stat_is_neg) {
        psx_check_interrupts_at(cpu, 0x80198EACu);
        goto b_80198eac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198E8Cu);
    }

    goto b_80198e8c;
     b_80198e8c:
    /* a0 = -1; jal cpst_8019a460 (timestamp); resume B80198E94. */
    if (psx_slice_block(cpu, 0x80198E8Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E8Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198E94u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198E90u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = -1;  /* 0x80198E90: 0x2404FFFF */
    psx_check_interrupts_at(cpu, 0x8019A460u);
    cpu->pc = 0x8019A460u; return;  /* CPS jal -> cpst_8019a460 */

     b_80198e94:
    /* v1 = *(s1-4) + 60; if now(ts) < deadline -> B80198EC0 (s0 = *(s1-8)) else B80198EAC. */
    if (psx_slice_block(cpu, 0x80198E94u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80198E94u);
    v1 = psx_cyc_load_word(cpu, s1 + -4, 3, 0x20000u);  /* 0x80198E94: 0x8E23FFFC  mask=s1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198E98: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 60;  /* 0x80198E9C: 0x2463003C */
    psx_icache_fetch(cpu, 0x80198EA0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v1 = (int32_t)v1 < (int32_t)v0;  /* 0x80198EA0: 0x0062182A */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int tmo2_not_passed = (v1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198EA8: 0x00000000 */
    if (tmo2_not_passed) {
        psx_check_interrupts_at(cpu, 0x80198EC0u);
        goto b_80198ec0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198EACu);
    }

    goto b_80198eac;
     b_80198eac:
    /* a0 = 1; jal cd_read_open(1); resume B80198EB4. */
    if (psx_slice_block(cpu, 0x80198EACu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EACu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198EB4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198EB0u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x80198EB0: 0x24040001 */
    psx_check_interrupts_at(cpu, 0x80198908u);
    cpu->pc = 0x80198908u; return;  /* CPS jal -> cd_read_open (0x80198908) */

     b_80198eb4:
    /* s0 = *(s1-28) -> B80198EC4. */
    if (psx_slice_block(cpu, 0x80198EB4u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EB4u);
    s0 = psx_cyc_load_word(cpu, s1 + -28, 16, 0x20000u);  /* 0x80198EB4: 0x8E30FFE4  mask=s1 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198EBC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198EC4u);
    goto b_80198ec4;  /* j */

     b_80198ec0:
    /* s0 = *(s1-8) -> B80198EC4. */
    if (psx_slice_block(cpu, 0x80198EC0u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EC0u);
    s0 = psx_cyc_load_word(cpu, s1 + -8, 16, 0x20000u);  /* 0x80198EC0: 0x8E30FFF8  mask=s1 */
    /* fall through to block_80198EC4 */

    goto b_80198ec4;
     b_80198ec4:
    /* a0 = 1; if s3 != 0 -> B80198EEC else B80198ECC. */
    if (psx_slice_block(cpu, 0x80198EC4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EC4u);
    psx_cyc_step(cpu, 0x80001u);  /* mask=s3 */
    int arg0_set = (s3 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x80198EC8: 0x24040001 */
    if (arg0_set) {
        psx_check_interrupts_at(cpu, 0x80198EECu);
        goto b_80198eec;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198ECCu);
    }

    goto b_80198ecc;
     b_80198ecc:
    /* v0 = *s2; if v0 == 0 -> B80198EE4 else B80198EDC. */
    if (psx_slice_block(cpu, 0x80198ECCu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198ECCu);
    v0 = psx_cyc_load_word(cpu, s2, 2, 0x40000u);  /* 0x80198ECC: 0x8E420000  mask=s2 */
    psx_icache_fetch(cpu, 0x80198ED0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198ED0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int s2_flag_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198ED8: 0x00000000 */
    if (s2_flag_zero) {
        psx_check_interrupts_at(cpu, 0x80198EE4u);
        goto b_80198ee4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198EDCu);
    }

    goto b_80198edc;
     b_80198edc:
    /* if s0 == 0 -> B80198E5C (repoll) else B80198EE4. */
    if (psx_slice_block(cpu, 0x80198EDCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EDCu);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int res_zero = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198EE0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198EE0: 0x00000000 */
    if (res_zero) {
        psx_check_interrupts_at(cpu, 0x80198E5Cu);
        goto b_80198e5c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198EE4u);
    }

    goto b_80198ee4;
     b_80198ee4:
    /* if s0 > 0 -> B80198E5C (repoll) else B80198EEC. */
    if (psx_slice_block(cpu, 0x80198EE4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EE4u);
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    int res_pos = ((int32_t)s0 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x80198EE8: 0x24040001 */
    if (res_pos) {
        psx_check_interrupts_at(cpu, 0x80198E5Cu);
        goto b_80198e5c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198EECu);
    }

    goto b_80198eec;
     b_80198eec:
    /* a1 = s4; jal cd_result_wait_b_fwd; resume B80198EF4. */
    if (psx_slice_block(cpu, 0x80198EECu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EECu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198EF4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198EF0u);
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    a1 = s4;  /* 0x80198EF0: 0x02802821 */
    psx_check_interrupts_at(cpu, 0x80195D44u);
    cpu->pc = 0x80195D44u; return;  /* CPS jal -> cd_result_wait_b_fwd (0x80195D44) */

     b_80198ef4:
    /* v0 = *s2; v0 = s0; if *s2 == 0 -> B80198F10 return s0 else B80198F04. */
    if (psx_slice_block(cpu, 0x80198EF4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198EF4u);
    v0 = psx_cyc_load_word(cpu, s2, 2, 0x40000u);  /* 0x80198EF4: 0x8E420000  mask=s2 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198EF8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int s2_flag_zero_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198F00u);
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    v0 = s0;  /* 0x80198F00: 0x02001021 */
    if (s2_flag_zero_b) {
        psx_check_interrupts_at(cpu, 0x80198F10u);
        goto b_80198f10;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198F04u);
    }

    goto b_80198f04;
     b_80198f04:
    /* if s0 != 0 -> B80198F10 else B80198F0C; delay slot s0 = 1. */
    if (psx_slice_block(cpu, 0x80198F04u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198F04u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    int res_nonzero = (s0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = 1;  /* 0x80198F08: 0x24100001 */
    if (res_nonzero) {
        psx_check_interrupts_at(cpu, 0x80198F10u);
        goto b_80198f10;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198F0Cu);
    }

    goto b_80198f0c;
     b_80198f0c:
    /* v0 = s0 (=1) -> B80198F10 return 1. */
    if (psx_slice_block(cpu, 0x80198F0Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198F0Cu);
    psx_cyc_step(cpu, 0x10005u);  /* mask=v0|s0 */
    v0 = s0;  /* 0x80198F0C: 0x02001021 */
    /* fall through to block_80198F10 */

    goto b_80198f10;
     b_80198f10:
    /* Epilogue: restore ra/s4..s0, sp += 40, jr ra -> return v0. */
    if (psx_slice_block(cpu, 0x80198F10u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80198F10u);
    ra = psx_cyc_load_word(cpu, sp + 36, 31, 0x20000000u);  /* 0x80198F10: 0x8FBF0024  mask=sp */
    s4 = psx_cyc_load_word(cpu, sp + 32, 20, 0x20000000u);  /* 0x80198F14: 0x8FB40020  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x80198F18: 0x8FB3001C  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x80198F1C: 0x8FB20018  mask=sp */
    psx_icache_fetch(cpu, 0x80198F20u);
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x80198F20: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x80198F24: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80198F28 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 40;  /* 0x80198F2C: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_80198F28);
    cpu->pc = jt_80198F28; return;  /* CPS: jr $ra */
}


/* ======== cd_seek_complete_poll_cps (guest 0x8019d500) ========
 * Timing-faithful clean CPS port of cpst_8019d500 (br2eu_func_8019D500) —
 * verbatim cpst_ transliteration: every psx_cyc_* / psx_icache_fetch/
 * psx_slice_block/psx_check_interrupts_at kept; cpu->pc resume-switch
 * and CPS jal tail-dispatch contract preserved. Rows in
 * clean_cps.map route entry + continuations here. */
/* cd_seek_complete_poll_cps — clean CPS port of the seek-complete poll
 * (guest 0x8019D500, 12 blocks / 164B). Block-exact transliteration of
 * the generated body preserving every psx_slice_block /
 * psx_icache_fetch / psx_cyc_step / psx_cyc_load_word /
 * psx_check_interrupts_at call; internal edges are gotos.
 *
 * Guest semantics:
 *   s1 = a0 (caller arg); s0 = 1
 *   if *0x801CDE40 == 1            -> return 1            (9D538)
 *   if *0x801CDEE4 == 1            -> return 1            (9D538)
 *   a0 = *0x801CDE38; jal cd_seek_state_machine (ra=9D550)
 *   if s1 != 1:
 *       if smc_ret != 1 -> return smc_ret               (9D590, v0 kept)
 *       else           -> *0x801CDEE4 = 1; return        (9D588)
 *   else (s1 == 1):
 *       if smc_ret != 0 -> *0x801CDEE4 = 1; return        (9D588)
 *       else:
 *           do { a0 = *0x801CDE38; jal smc (ra=9D570) }  (9D560 retry)
 *           while (smc_ret == 0)
 *           -> *0x801CDEE4 = 1; return                   (9D588)
 *   Epilogue 9D590 restores ra/s1/s0, sp += 32, jr ra -> v0.
 * Note: both 9D558/9D570 delay slots set v0 = 1 before the branch
 * resolves, so the flag store at 9D588 always writes 1. */
void cd_seek_complete_poll_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  /* ATOMIC port (devin-ap): cpu->pc switch dropped — both jal sites run
   * synchronously through ao_jal; internal edges are gotos. Entry row
   * (0x8019D500) stays in clean_cps.map; continuation resumes fall
   * through to generated per-block coverage.
   *
   * Structured rewrite (same contract as cd_mode_apply_seq_cps): the
   * cpst_ transliteration is re-expressed as sequential C — early-out
   * flag checks, the s1==1 retry loop as for(;;)+continue, shared
   * return-1 / flag-store / epilogue tails as forward gotos. Every
   * psx_* timing call kept verbatim and in exact guest order on every
   * path; per-edge psx_check_interrupts_at resume PCs unchanged. */

    /* Address: 0x8019D500, Size: 164 bytes, Blocks: 12 */

    /* 0x8019D500: frame (sp-=32); s1 = a0; s0 = 1; v0 = *0x801CDE40;
     * if v0 == 1 -> return 1 (0x8019D538) else -> 0x8019D524. */
    if (psx_slice_block(cpu, 0x8019D500u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D500u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D500: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -8640, 2, 0x4u);  /* 0x8019D504: 0x8C42DE40  mask=v0 */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 32;  /* 0x8019D508: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x8019D50C: 0xAFB10014 */
    psx_icache_fetch(cpu, 0x8019D510u);
    psx_cyc_step(cpu, 0x20011u);  /* mask=a0|s1 */
    s1 = a0;  /* 0x8019D510: 0x00808821 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x8019D514: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = 1;  /* 0x8019D518: 0x24100001 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int de40_is_1 = (v0 == s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019D520u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 24, ra);  /* 0x8019D520: 0xAFBF0018 */
    if (de40_is_1) {
        psx_check_interrupts_at(cpu, 0x8019D538u);
        goto d538_ret1;
    }
    psx_check_interrupts_at(cpu, 0x8019D524u);

    /* 0x8019D524: v0 = *0x801CDEE4; if v0 != 1 -> run seek machine
     * (0x8019D540) else -> return 1 (0x8019D538). */
    if (psx_slice_block(cpu, 0x8019D524u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D524u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D524: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -8476, 2, 0x4u);  /* 0x8019D528: 0x8C42DEE4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D52C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019D530u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int dee4_ne_1 = (v0 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D534: 0x00000000 */
    if (dee4_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D540u);
        goto d540_smc;
    }
    psx_check_interrupts_at(cpu, 0x8019D538u);

d538_ret1:
    /* 0x8019D538: v0 = 1 -> epilogue (return 1). */
    if (psx_slice_block(cpu, 0x8019D538u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D538u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019D53C: 0x24020001 */
    psx_check_interrupts_at(cpu, 0x8019D590u);
    goto d590_epilogue;

d540_smc:
    /* 0x8019D540: a0 = *0x801CDE38; jal cd_seek_state_machine. */
    if (psx_slice_block(cpu, 0x8019D540u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D540u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D540: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -8648, 4, 0x10u);  /* 0x8019D544: 0x8C84DE38  mask=a0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019D550u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D54C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019D5B0u);
    (void)ao_jal(0x8019D5B0u, 0x8019D550u);  /* jal cd_seek_state_machine */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019D550u);

    /* 0x8019D550: if s1 != 1 -> 0x8019D580 else -> 0x8019D558. */
    if (psx_slice_block(cpu, 0x8019D550u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D550u);
    psx_cyc_step(cpu, 0x30000u);  /* mask=s0|s1 */
    int arg_ne_1 = (s1 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D554: 0x00000000 */
    if (arg_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D580u);
        goto d580_smc_ne1;
    }
    psx_check_interrupts_at(cpu, 0x8019D558u);

    /* 0x8019D558 (s1 == 1): if smc v0 != 0 -> store flag (0x8019D588)
     * else -> retry loop at 0x8019D560; delay slot v0 = 1. */
    if (psx_slice_block(cpu, 0x8019D558u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D558u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int smc_ret_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019D55C: 0x24020001 */
    if (smc_ret_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019D588u);
        goto d588_flag;
    }
    psx_check_interrupts_at(cpu, 0x8019D560u);

    /* 0x8019D560/0x8019D570: retry loop — re-run cd_seek_state_machine
     * until it returns nonzero; each iteration re-checks IRQs at the
     * jal boundary and at the retry edge. */
    for (;;) {
        /* 0x8019D560: a0 = *0x801CDE38; jal cd_seek_state_machine. */
        if (psx_slice_block(cpu, 0x8019D560u, 4u, 0)) return;
        psx_icache_fetch(cpu, 0x8019D560u);
        psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
        a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D560: 0x3C04801C */
        a0 = psx_cyc_load_word(cpu, a0 + -8648, 4, 0x10u);  /* 0x8019D564: 0x8C84DE38  mask=a0 */
        psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
        ra = 0x8019D570u;  /* jal link before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x1u);  /* mask=0 */
        /* nop */  /* 0x8019D56C: 0x00000000 */
        psx_check_interrupts_at(cpu, 0x8019D5B0u);
        (void)ao_jal(0x8019D5B0u, 0x8019D570u);  /* jal cd_seek_state_machine */
        if (br2_bail_pending()) return;
        psx_check_interrupts_at(cpu, 0x8019D570u);

        /* 0x8019D570: if smc v0 == 0 -> retry (0x8019D560); delay v0 = 1. */
        if (psx_slice_block(cpu, 0x8019D570u, 2u, 0)) return;
        psx_icache_fetch(cpu, 0x8019D570u);
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        int smc_ret_zero = (v0 == zero);  /* save branch cond before delay slot */
        /* delay slot (always executes) */
        psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
        v0 = 1;  /* 0x8019D574: 0x24020001 */
        if (smc_ret_zero) {
            psx_check_interrupts_at(cpu, 0x8019D560u);
            continue;  /* retry */
        }
        psx_check_interrupts_at(cpu, 0x8019D578u);
        break;
    }

    /* 0x8019D578: -> store flag (0x8019D588). */
    if (psx_slice_block(cpu, 0x8019D578u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D578u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D57C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019D588u);
    goto d588_flag;

d580_smc_ne1:
    /* 0x8019D580 (s1 != 1): if smc v0 != 1 -> return v0 (0x8019D590)
     * else -> store flag (0x8019D588). */
    if (psx_slice_block(cpu, 0x8019D580u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D580u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int smc_ret_ne_1 = (v0 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D584: 0x00000000 */
    if (smc_ret_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D590u);
        goto d590_epilogue;
    }
    psx_check_interrupts_at(cpu, 0x8019D588u);

d588_flag:
    /* 0x8019D588: *0x801CDEE4 = v0 (seek-done flag; delay slots always
     * leave v0 = 1 here) -> epilogue. */
    if (psx_slice_block(cpu, 0x8019D588u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D588u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D588: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -8476, v0);  /* 0x8019D58C: 0xAC22DEE4 */
    /* fall through to epilogue */

d590_epilogue:
    /* 0x8019D590: Epilogue — restore ra/s1/s0, sp += 32, jr ra -> v0. */
    if (psx_slice_block(cpu, 0x8019D590u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D590u);
    ra = psx_cyc_load_word(cpu, sp + 24, 31, 0x20000000u);  /* 0x8019D590: 0x8FBF0018  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x8019D594: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8019D598: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_8019D59C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019D5A0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 32;  /* 0x8019D5A0: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_8019D59C);
    cpu->pc = jt_8019D59C; return;  /* CPS: jr $ra */
}

/* ======== cd_mode_apply_seq_cps (guest 0x8019e330) ========
 * Timing-faithful clean CPS port of cpst_8019e330 (br2eu_func_8019E330) —
 * verbatim cpst_ transliteration: every psx_cyc_* / psx_icache_fetch/
 * psx_slice_block/psx_check_interrupts_at kept; cpu->pc resume-switch
 * and CPS jal tail-dispatch contract preserved. Rows in
 * clean_cps.map route entry + continuations here. */
void cd_mode_apply_seq_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  /* ATOMIC port (devin-ap): cpu->pc switch dropped — the jal chain runs
   * synchronously through ao_jal (BIOS/kobj callees still get their own
   * dispatch frame, so the §4 boundary contract is preserved). Entry row
   * (0x8019E330) stays in clean_cps.map; continuation resumes fall
   * through to generated per-block coverage.
   *
   * Semantic shape (guest 0x8019E330, 108B, 11 blocks): straight-line
   * critical-section sequence — s0 = a0 (mode arg); bios_table_tramp(0);
   * cpu_critical_enter; v0 = cd_status_bcc90(); if (v0 == 0) s0 = 0
   * (status-fail forces mode 0); cd_mode_apply(s0); cd_kobj_param_copy;
   * cd_kobj_b56_commit; cd_kobj_b57_commit; cpu_critical_exit; restore
   * ra/s0, sp += 24, jr ra. Structured rewrite of the cpst_
   * transliteration: every psx_* timing call kept verbatim and in guest
   * order; block labels dropped (entry is the only clean_cps.map row —
   * labels were intra-function flow only). */

    /* Address: 0x8019E330, Size: 108 bytes, Blocks: 11 */

    /* 0x8019E330: frame (sp-=24); s0 = a0; a0 = 0; jal bios_table_tramp. */
    if (psx_slice_block(cpu, 0x8019E330u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E330u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x8019E330: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x8019E334: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x8019E338: 0x00808021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 20, ra);  /* 0x8019E33C: 0xAFBF0014 */
    psx_icache_fetch(cpu, 0x8019E340u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E348u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x8019E344: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x80199FE0u);
    (void)ao_jal(0x80199FE0u, 0x8019E348u);  /* jal bios_table_tramp */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E348u);

    /* 0x8019E348: jal cpu_critical_enter. */
    if (psx_slice_block(cpu, 0x8019E348u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E348u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E350u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E34C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x8019E350u);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E350u);

    /* 0x8019E350: jal cd_status_bcc90. */
    if (psx_slice_block(cpu, 0x8019E350u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E350u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E358u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E354: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80199FFCu);
    (void)ao_jal(0x80199FFCu, 0x8019E358u);  /* jal cd_status_bcc90 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E358u);

    /* 0x8019E358: if status v0 != 0 skip the mode-clear block at 0x8019E360. */
    if (psx_slice_block(cpu, 0x8019E358u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E358u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int status_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E35C: 0x00000000 */
    if (status_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019E364u);
    } else {
        psx_check_interrupts_at(cpu, 0x8019E360u);

        /* 0x8019E360: s0 = 0 — mode arg cleared on status failure. */
        if (psx_slice_block(cpu, 0x8019E360u, 1u, 0)) return;
        psx_icache_fetch(cpu, 0x8019E360u);
        psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
        s0 = zero;  /* 0x8019E360: 0x00008021 */
    }

    /* 0x8019E364: a0 = s0; jal cd_mode_apply. */
    if (psx_slice_block(cpu, 0x8019E364u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E364u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E36Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x8019E368: 0x02002021 */
    psx_check_interrupts_at(cpu, 0x8019E400u);
    (void)ao_jal(0x8019E400u, 0x8019E36Cu);  /* jal cd_mode_apply */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E36Cu);

    /* 0x8019E36C: jal cd_kobj_param_copy. */
    if (psx_slice_block(cpu, 0x8019E36Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E36Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E374u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019E370u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E370: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019E5CCu);
    (void)ao_jal(0x8019E5CCu, 0x8019E374u);  /* jal cd_kobj_param_copy */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E374u);

    /* 0x8019E374: jal cd_kobj_b56_commit. */
    if (psx_slice_block(cpu, 0x8019E374u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E374u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E37Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E378: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019E4C8u);
    (void)ao_jal(0x8019E4C8u, 0x8019E37Cu);  /* jal cd_kobj_b56_commit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E37Cu);

    /* 0x8019E37C: jal cd_kobj_b57_commit. */
    if (psx_slice_block(cpu, 0x8019E37Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E37Cu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E384u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019E380u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E380: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019E55Cu);
    (void)ao_jal(0x8019E55Cu, 0x8019E384u);  /* jal cd_kobj_b57_commit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E384u);

    /* 0x8019E384: jal cpu_critical_exit. */
    if (psx_slice_block(cpu, 0x8019E384u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E384u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E38Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E388: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    (void)ao_jal(0x8018E310u, 0x8019E38Cu);  /* jal cpu_critical_exit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E38Cu);

    /* 0x8019E38C: Epilogue — restore ra/s0, sp += 24, jr ra. */
    if (psx_slice_block(cpu, 0x8019E38Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E38Cu);
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x8019E38C: 0x8FBF0014  mask=sp */
    psx_icache_fetch(cpu, 0x8019E390u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8019E390: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_8019E394 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x8019E398: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_8019E394);
    cpu->pc = jt_8019E394; return;  /* CPS: jr $ra */
}

/* ======== cd_mode_reset_seq_cps (guest 0x8019e39c) ========
 * ATOMIC port of cpst_8019e39c (cd_irq_probe.c transliteration):
 * cpu->pc continuation switch dropped — the four-jal critical-section
 * chain runs synchronously through ao_jal; every psx_* timing call kept
 * verbatim and in exact guest order; per-edge psx_check_interrupts_at
 * resume PCs unchanged. clean_cps.map keeps ONLY the entry row
 * (0x8019E39C); continuation resumes (E3AC/E3B4/E3BC/E3C4) fall through
 * to generated per-block coverage, same contract as
 * cd_mode_apply_seq_cps above.
 *
 * Semantic shape (guest 0x8019E39C, 56B, 5 blocks): sp-=24, save
 * ra@sp+16; cpu_critical_enter; cd_mode_apply_wrap; a0=0,
 * bios_table_tramp; cpu_critical_exit; restore ra, sp+=24, jr ra. */
void cd_mode_reset_seq_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019E39C, Size: 56 bytes, Blocks: 5 */

    /* 0x8019E39C: frame sp-=24; save ra@sp+16; jal cpu_critical_enter. */
    if (psx_slice_block(cpu, 0x8019E39Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E39Cu);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x8019E39C: 0x27BDFFE8 */
    psx_icache_fetch(cpu, 0x8019E3A0u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 16, ra);  /* 0x8019E3A0: 0xAFBF0010 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E3ACu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E3A8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x8019E3ACu);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E3ACu);

    /* 0x8019E3AC: jal cd_mode_apply_wrap. */
    if (psx_slice_block(cpu, 0x8019E3ACu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E3ACu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E3B4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019E3B0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E3B0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019E410u);
    (void)ao_jal(0x8019E410u, 0x8019E3B4u);  /* jal cd_mode_apply_wrap */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E3B4u);

    /* 0x8019E3B4: a0 = 0; jal bios_table_tramp. */
    if (psx_slice_block(cpu, 0x8019E3B4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E3B4u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E3BCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = zero;  /* 0x8019E3B8: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x80199FE0u);
    (void)ao_jal(0x80199FE0u, 0x8019E3BCu);  /* jal bios_table_tramp */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E3BCu);

    /* 0x8019E3BC: jal cpu_critical_exit. */
    if (psx_slice_block(cpu, 0x8019E3BCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E3BCu);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019E3C4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019E3C0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E3C0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    (void)ao_jal(0x8018E310u, 0x8019E3C4u);  /* jal cpu_critical_exit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019E3C4u);

    /* 0x8019E3C4: Epilogue — restore ra, sp += 24, jr ra. */
    if (psx_slice_block(cpu, 0x8019E3C4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019E3C4u);
    ra = psx_cyc_load_word(cpu, sp + 16, 31, 0x20000000u);  /* 0x8019E3C4: 0x8FBF0010 */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 24;  /* 0x8019E3C8: 0x27BD0018 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019E3CC = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019E3D0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019E3D0: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019E3CC);
    cpu->pc = jt_8019E3CC; return;  /* CPS: jr $ra */
}

/* ======== cd_kobj_init_a_cps (guest 0x8019a3f0) ========
 * ATOMIC port of cpst_8019a3f0 (cd_irq_probe.c transliteration):
 * cpu->pc continuation switch dropped — the critical-section chain runs
 * synchronously through ao_jal (incl. the jalr t2 kobj call at 0xB0);
 * the A420 zero-fill loop stays inline with its per-iteration IRQ edge
 * check verbatim. Every psx_* timing call kept in exact guest order;
 * per-edge psx_check_interrupts_at resume PCs unchanged. clean_cps.map
 * keeps ONLY the entry row (0x8019A3F0); continuation resumes
 * (A400/A410/A420/A434/A43C/A444) fall through to generated per-block
 * coverage, same contract as cd_mode_reset_seq_cps above.
 *
 * Semantic shape (guest 0x8019A3F0, 104B, 7 blocks): stash ra ->
 * 0x801FEB60; cpu_critical_enter; kobj call B0:0x57 (t1=87,t2=0xB0,
 * jalr t2); v0 = *(v0+364); zero 9 words at v0+1580; bios_tramp_a044;
 * cpu_critical_exit; restore ra, jr ra. */
void cd_kobj_init_a_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A3F0, Size: 104 bytes, Blocks: 7 */

    /* 0x8019A3F0: stash ra -> *0x801FEB60; jal cpu_critical_enter. */
    if (psx_slice_block(cpu, 0x8019A3F0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A3F0u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019A3F0: 0x3C018020 */
    psx_cyc_step(cpu, 0x80000002u);
    cpu->write_word(at + -5280, ra);  /* 0x8019A3F4: 0xAC3FEB60 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A400u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A3FC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x8019A400u);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A400u);

    /* 0x8019A400: t1 = 87; t2 = 0xB0; jalr t2 — kobj call B0:0x57. */
    if (psx_slice_block(cpu, 0x8019A400u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A400u);
    psx_cyc_step(cpu, 0x201u);
    t1 = 87;  /* 0x8019A400: 0x24090057 */
    psx_cyc_step(cpu, 0x401u);
    t2 = 176;  /* 0x8019A404: 0x240A00B0 */
    psx_cyc_step(cpu, 0x80000400u);
    uint32_t jt_8019A408 = t2;  /* latch indirect target before delay slot */
    ra = 0x8019A410u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A40C: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A408);
    (void)ao_jal(jt_8019A408, 0x8019A410u);  /* jalr t2 (kobj call) */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A410u);

    /* 0x8019A410: t2 = 9; v0 = *(v0+364); v1 = v0 + 1580. */
    if (psx_slice_block(cpu, 0x8019A410u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A410u);
    psx_cyc_step(cpu, 0x401u);
    t2 = 9;  /* 0x8019A410: 0x240A0009 */
    v0 = psx_cyc_load_word(cpu, v0 + 364, 2, 0x4u);  /* 0x8019A414: 0x8C42016C */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A418: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    v1 = v0 + 1580;  /* 0x8019A41C: 0x2043062C */
    /* fall through to block_8019A420 */

    /* 0x8019A420: zero-fill loop — 9 words at v1..v1+32; IRQ edge check
     * per iteration (resume PC 0x8019A420), exit edge 0x8019A434. */
    for (;;) {
      if (psx_slice_block(cpu, 0x8019A420u, 5u, 0)) return;
      psx_icache_fetch(cpu, 0x8019A420u);
      psx_cyc_step(cpu, 0x9u);
      cpu->write_word(v1, zero);  /* 0x8019A420: 0xAC600000 */
      psx_cyc_step(cpu, 0x8u);
      v1 += 4;  /* 0x8019A424: 0x24630004 */
      psx_cyc_step(cpu, 0x400u);
      t2--;  /* 0x8019A428: 0x254AFFFF */
      psx_cyc_step(cpu, 0x401u);
      int cnt_ne_0 = (t2 != zero);  /* bne cond, saved before delay slot */
      /* delay slot (always executes) */
      psx_icache_fetch(cpu, 0x8019A430u);
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x8019A430: 0x00000000 */
      if (cnt_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019A420u);
        continue;  /* loop-back edge */
      }
      psx_check_interrupts_at(cpu, 0x8019A434u);
      break;
    }

    /* 0x8019A434: jal bios_tramp_a044. */
    if (psx_slice_block(cpu, 0x8019A434u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A434u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A43Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A438: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801957F0u);
    (void)ao_jal(0x801957F0u, 0x8019A43Cu);  /* jal bios_tramp_a044 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A43Cu);

    /* 0x8019A43C: jal cpu_critical_exit. */
    if (psx_slice_block(cpu, 0x8019A43Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A43Cu);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A444u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A440u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A440: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    (void)ao_jal(0x8018E310u, 0x8019A444u);  /* jal cpu_critical_exit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A444u);

    /* 0x8019A444: Epilogue — restore ra from 0x801FEB60 stash, jr ra. */
    if (psx_slice_block(cpu, 0x8019A444u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A444u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80200000u;  /* 0x80200000 */  /* 0x8019A444: 0x3C1F8020 */
    ra = psx_cyc_load_word(cpu, ra + -5280, 31, 0x80000000u);  /* 0x8019A448: 0x8FFFEB60 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A44C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019A450u);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019A450 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A454: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A450);
    cpu->pc = jt_8019A450; return;  /* CPS: jr $ra */
}

/* ======== cd_kobj_init_b_cps (guest 0x8019a378) ========
 * ATOMIC port of cpst_8019a378 (cd_irq_probe.c transliteration):
 * cpu->pc continuation switch dropped — critical_enter -> jalr t2 kobj
 * call (B0:0x57) -> stash-pointer stores -> A3B8 clear loop runs
 * synchronously through ao_jal; every psx_* timing call kept verbatim
 * and in exact guest order; per-edge psx_check_interrupts_at resume PCs
 * unchanged. clean_cps.map keeps ONLY the entry row (0x8019A378);
 * continuation resumes (A388/A398/A3B8/A3CC/A3D4) fall through to
 * generated per-block coverage, same contract as cd_kobj_init_a_cps.
 *
 * Semantic shape (guest 0x8019A378, 112B, 6 blocks): stash ra ->
 * 0x801FEB50; cpu_critical_enter; kobj call B0:0x57 (t1=87,t2=0xB0,
 * jalr t2); v0 = *(v0+364); t1 = 11; stash v0+2180 -> 0x801FEB58 and
 * v0+2196 -> 0x801FEB5C; clear 11 words at v0+1428..; bios_tramp_a044;
 * restore ra, jr ra (no cpu_critical_exit — faithful to guest). */
void cd_kobj_init_b_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A378, Size: 112 bytes, Blocks: 6 */

    /* 0x8019A378: stash ra -> *0x801FEB50; jal cpu_critical_enter. */
    if (psx_slice_block(cpu, 0x8019A378u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A378u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019A378: 0x3C018020 */
    psx_cyc_step(cpu, 0x80000002u);
    cpu->write_word(at + -5296, ra);  /* 0x8019A37C: 0xAC3FEB50 */
    psx_icache_fetch(cpu, 0x8019A380u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A388u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A384: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x8019A388u);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A388u);

    /* 0x8019A388: t1 = 87; t2 = 0xB0; jalr t2 — kobj call B0:0x57. */
    if (psx_slice_block(cpu, 0x8019A388u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A388u);
    psx_cyc_step(cpu, 0x201u);
    t1 = 87;  /* 0x8019A388: 0x24090057 */
    psx_cyc_step(cpu, 0x401u);
    t2 = 176;  /* 0x8019A38C: 0x240A00B0 */
    psx_icache_fetch(cpu, 0x8019A390u);
    psx_cyc_step(cpu, 0x80000400u);
    uint32_t jt_8019A390 = t2;  /* latch indirect target before delay slot */
    ra = 0x8019A398u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A394: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A390);
    (void)ao_jal(jt_8019A390, 0x8019A398u);  /* jalr t2 (kobj call) */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A398u);

    /* 0x8019A398: v0 = *(v0+364); t1 = 11; stash v0+2180 -> 0x801FEB58,
     * v0+2196 -> 0x801FEB5C. */
    if (psx_slice_block(cpu, 0x8019A398u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A398u);
    v0 = psx_cyc_load_word(cpu, v0 + 364, 2, 0x4u);  /* 0x8019A398: 0x8C42016C */
    psx_cyc_step(cpu, 0x201u);
    t1 = 11;  /* 0x8019A39C: 0x2409000B */
    psx_icache_fetch(cpu, 0x8019A3A0u);
    psx_cyc_step(cpu, 0xCu);
    v1 = v0 + 2180;  /* 0x8019A3A0: 0x20430884 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019A3A4: 0x3C018020 */
    psx_cyc_step(cpu, 0xAu);
    cpu->write_word(at + -5288, v1);  /* 0x8019A3A8: 0xAC23EB58 */
    psx_cyc_step(cpu, 0xCu);
    v1 = v0 + 2196;  /* 0x8019A3AC: 0x20430894 */
    psx_icache_fetch(cpu, 0x8019A3B0u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x80200000 */  /* 0x8019A3B0: 0x3C018020 */
    psx_cyc_step(cpu, 0xAu);
    cpu->write_word(at + -5284, v1);  /* 0x8019A3B4: 0xAC23EB5C */
    /* fall through to block_8019A3B8 */

    /* 0x8019A3B8: clear loop — 11 words at v0+1428..; IRQ edge check per
     * iteration (resume PC 0x8019A3B8), exit edge 0x8019A3CC. */
    for (;;) {
      if (psx_slice_block(cpu, 0x8019A3B8u, 5u, 0)) return;
      psx_icache_fetch(cpu, 0x8019A3B8u);
      psx_cyc_step(cpu, 0x5u);
      cpu->write_word(v0 + 1428, zero);  /* 0x8019A3B8: 0xAC400594 */
      psx_cyc_step(cpu, 0x4u);
      v0 += 4;  /* 0x8019A3BC: 0x24420004 */
      psx_icache_fetch(cpu, 0x8019A3C0u);
      psx_cyc_step(cpu, 0x200u);
      t1--;  /* 0x8019A3C0: 0x2529FFFF */
      psx_cyc_step(cpu, 0x201u);
      int clr_cnt_ne_0 = (t1 != zero);  /* bne cond, saved before delay slot */
      /* delay slot (always executes) */
      psx_cyc_step(cpu, 0x1u);
      /* nop */  /* 0x8019A3C8: 0x00000000 */
      if (clr_cnt_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019A3B8u);
        continue;  /* loop-back edge */
      }
      psx_check_interrupts_at(cpu, 0x8019A3CCu);
      break;
    }

    /* 0x8019A3CC: jal bios_tramp_a044. */
    if (psx_slice_block(cpu, 0x8019A3CCu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A3CCu);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A3D4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A3D0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A3D0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801957F0u);
    (void)ao_jal(0x801957F0u, 0x8019A3D4u);  /* jal bios_tramp_a044 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A3D4u);

    /* 0x8019A3D4: Epilogue — restore ra from 0x801FEB50 stash, jr ra. */
    if (psx_slice_block(cpu, 0x8019A3D4u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A3D4u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80200000u;  /* 0x80200000 */  /* 0x8019A3D4: 0x3C1F8020 */
    ra = psx_cyc_load_word(cpu, ra + -5296, 31, 0x80000000u);  /* 0x8019A3D8: 0x8FFFEB50 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A3DC: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019A3E0u);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019A3E0 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A3E4: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019A3E0);
    cpu->pc = jt_8019A3E0; return;  /* CPS: jr $ra */
}

/* ======== cd_subsys_init_full_cps (guest 0x8019a09c) ========
 * ATOMIC port of the last unwrapped named function. The earlier
 * semantic port (game/cd.c cd_subsys_init_full) delegated the whole
 * body to generated MIPS after regressing early boot via an inline
 * B0 BIOS svc6 path; this CPS-faithful port keeps every psx_* timing
 * call verbatim and drives the 6-jal chain synchronously through
 * ao_jal — including the BIOS-trampoline jals (0x80199FE0,
 * 0x8019A194, 0x8019A2F0) that the semantic port could not express.
 * cpu->pc continuation switch dropped; per-edge
 * psx_check_interrupts_at resume PCs unchanged, continuation addrs
 * (A0C8..A104) keep generated per-block coverage for IRQ resume.
 * clean_cps.map keeps ONLY the entry row (0x8019A09C).
 *
 * Semantic shape (guest 0x8019A09C, 144B, 8 blocks): prologue saves
 * a0-a3 -> s0-s3 on stack; jal chain cd_kobj_init_a(0x8019A3F0) ->
 * cpu_critical_enter(0x8018E300) -> cd_kobj_init_b(0x8019A378) ->
 * cpu_critical_exit(0x8018E310) -> bios_table_tramp(0x80199FE0,
 * a0=0 in delay slot) -> cd_subchan_table_install(0x8019A194) ->
 * bios_tramp_b012(0x8019A2F0, args restored s0-s3); epilogue stores
 * v0=1 to *0x801BCC90, restores regs, jr ra. */
void cd_subsys_init_full_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A09C, Size: 144 bytes, Blocks: 8 */

    /* 0x8019A09C: prologue — sp-=40, save s0-s3/ra, s0=a0 s1=a1 s2=a2;
     * delay slot s3=a3; jal cd_kobj_init_a. */
    if (psx_slice_block(cpu, 0x8019A09Cu, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A09Cu);
    psx_cyc_step(cpu, 0x20000000u);
    sp = sp + -40;  /* 0x8019A09C: 0x27BDFFD8 */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x8019A0A0: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);
    s0 = a0;  /* 0x8019A0A4: 0x00808021 */
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 20, s1);  /* 0x8019A0A8: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20021u);
    s1 = a1;  /* 0x8019A0AC: 0x00A08821 */
    psx_icache_fetch(cpu, 0x8019A0B0u);
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 24, s2);  /* 0x8019A0B0: 0xAFB20018 */
    psx_cyc_step(cpu, 0x40041u);
    s2 = a2;  /* 0x8019A0B4: 0x00C09021 */
    psx_cyc_step(cpu, 0x20080000u);
    cpu->write_word(sp + 28, s3);  /* 0x8019A0B8: 0xAFB3001C */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 32, ra);  /* 0x8019A0BC: 0xAFBF0020 */
    psx_icache_fetch(cpu, 0x8019A0C0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0C8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80081u);
    s3 = a3;  /* 0x8019A0C4: 0x00E09821 */
    psx_check_interrupts_at(cpu, 0x8019A3F0u);
    (void)ao_jal(0x8019A3F0u, 0x8019A0C8u);  /* jal cd_kobj_init_a */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0C8u);

    /* 0x8019A0C8: jal cpu_critical_enter. */
    if (psx_slice_block(cpu, 0x8019A0C8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0C8u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0D0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A0CC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x8019A0D0u);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0D0u);

    /* 0x8019A0D0: jal cd_kobj_init_b. */
    if (psx_slice_block(cpu, 0x8019A0D0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0D0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0D8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A0D4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A378u);
    (void)ao_jal(0x8019A378u, 0x8019A0D8u);  /* jal cd_kobj_init_b */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0D8u);

    /* 0x8019A0D8: jal cpu_critical_exit. */
    if (psx_slice_block(cpu, 0x8019A0D8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0D8u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0E0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A0DC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    (void)ao_jal(0x8018E310u, 0x8019A0E0u);  /* jal cpu_critical_exit */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0E0u);

    /* 0x8019A0E0: jal bios_table_tramp; delay slot a0 = 0. */
    if (psx_slice_block(cpu, 0x8019A0E0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0E0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0E8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);
    a0 = zero;  /* 0x8019A0E4: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x80199FE0u);
    (void)ao_jal(0x80199FE0u, 0x8019A0E8u);  /* jal bios_table_tramp */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0E8u);

    /* 0x8019A0E8: jal cd_subchan_table_install. */
    if (psx_slice_block(cpu, 0x8019A0E8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0E8u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A0F0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A0EC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A194u);
    (void)ao_jal(0x8019A194u, 0x8019A0F0u);  /* jal cd_subchan_table_install */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A0F0u);

    /* 0x8019A0F0: restore args a0=s0 a1=s1 a2=s2; delay slot a3=s3;
     * jal bios_tramp_b012. */
    if (psx_slice_block(cpu, 0x8019A0F0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A0F0u);
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x8019A0F0: 0x02002021 */
    psx_cyc_step(cpu, 0x20021u);
    a1 = s1;  /* 0x8019A0F4: 0x02202821 */
    psx_cyc_step(cpu, 0x40041u);
    a2 = s2;  /* 0x8019A0F8: 0x02403021 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A104u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A100u);
    psx_cyc_step(cpu, 0x80081u);
    a3 = s3;  /* 0x8019A100: 0x02603821 */
    psx_check_interrupts_at(cpu, 0x8019A2F0u);
    (void)ao_jal(0x8019A2F0u, 0x8019A104u);  /* jal bios_tramp_b012 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A104u);

    /* 0x8019A104: epilogue — v0=1 -> *0x801BCC90; restore s0-s3/ra;
     * jr ra. */
    if (psx_slice_block(cpu, 0x8019A104u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A104u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8019A104: 0x24020001 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019A108: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -13168, v0);  /* 0x8019A10C: 0xAC22CC90 -> *0x801BCC90 */
    psx_icache_fetch(cpu, 0x8019A110u);
    ra = psx_cyc_load_word(cpu, sp + 32, 31, 0x20000000u);  /* 0x8019A110: 0x8FBF0020 */
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x8019A114: 0x8FB3001C */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x8019A118: 0x8FB20018 */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x8019A11C: 0x8FB10014 */
    psx_icache_fetch(cpu, 0x8019A120u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8019A120: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019A124 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp = sp + 40;  /* 0x8019A128: 0x27BD0028 */
    psx_cyc_bb_defer_flush();
    psx_check_interrupts_at(cpu, jt_8019A124);
    cpu->pc = jt_8019A124; return;  /* CPS: jr $ra */
}

/* ======== op_row4_tbl_fetch (guest 0x801AEB24 / 0x801AEB40) ========
 * Clean CPS port of the unnamed 172-byte/2-block helper in the op_* band
 * (SLES_017.22_full_53.c, generated br2eu_func_801AEB24). Entry
 * 0x801AEB24 saves s0/ra, calls noop_c(*(u32*)a1) via a CPS jal
 * (tail-dispatch through cpu->pc), and the continuation entry
 * 0x801AEB40 fills v0[1..4] from the gp[0x4c]->8 table indexed by
 * lh(s0+2)/lh(s0+4)*4, then returns v0 (the callee's result pointer).
 * Both addrs are fnmap entries of the same body; the cpu->pc switch
 * covers the post-jal continuation exactly like the generated alias
 * dispatch. Faithful op/cycle transcription minus
 * debug/cosim/PGXP instrumentation. */
void op_row4_tbl_fetch(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


    /* Address: 0x801AEB24, Size: 172 bytes, Blocks: 2 */
  if (cpu->pc == 0x801AEB24u) { cpu->pc = 0; goto b_801aeb24; }
  if (cpu->pc == 0x801AEB40u) { cpu->pc = 0; goto b_801aeb40; }

  cpu->pc = 0;
    b_801aeb24:
    if (psx_slice_block(cpu, 0x801AEB24u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801AEB24u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801AEB24: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x801AEB28: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x801AEB2C: 0x00808021 */
    psx_icache_fetch(cpu, 0x801AEB30u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 20, ra);  /* 0x801AEB30: 0xAFBF0014 */
    a0 = psx_cyc_load_word(cpu, a1, 4, 0x20u);  /* 0x801AEB34: 0x8CA40000  mask=a1 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AEB40u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB3C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD284u);
    cpu->pc = 0x801AD284u; return;  /* CPS jal -> noop_c (0x801AD284) */

     b_801aeb40:
    if (psx_slice_block(cpu, 0x801AEB40u, 36u, 0)) return;
    psx_icache_fetch(cpu, 0x801AEB40u);
    v1 = psx_cyc_load_word(cpu, gp + 76, 3, 0x10000000u);  /* 0x801AEB40: 0x8F83004C  mask=gp */
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 5, 0x10000u);  /* 0x801AEB44: 0x86050002  mask=s0 */
    a0 = psx_cyc_load_word(cpu, v1 + 8, 4, 0x8u);  /* 0x801AEB48: 0x8C640008  mask=v1 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 3, 0x10000u);  /* 0x801AEB4C: 0x86030004  mask=s0 */
    psx_icache_fetch(cpu, 0x801AEB50u);
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a0 = a0 + a1;  /* 0x801AEB50: 0x00852021 */
    a0 = psx_cyc_load_word(cpu, a0, 4, 0x10u);  /* 0x801AEB54: 0x8C840000  mask=a0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = v1 << 2;  /* 0x801AEB58: 0x00031880 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = v1 + a0;  /* 0x801AEB5C: 0x00641821 */
    psx_icache_fetch(cpu, 0x801AEB60u);
    v1 = psx_cyc_load_word(cpu, v1, 3, 0x8u);  /* 0x801AEB60: 0x8C630000  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB64: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 4, v1);  /* 0x801AEB68: 0xAC430004 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 3, 0x10000u);  /* 0x801AEB6C: 0x86030004  mask=s0 */
    psx_icache_fetch(cpu, 0x801AEB70u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB70: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = v1 << 2;  /* 0x801AEB74: 0x00031880 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = v1 + a0;  /* 0x801AEB78: 0x00641821 */
    v1 = psx_cyc_load_word(cpu, v1 + 4, 3, 0x8u);  /* 0x801AEB7C: 0x8C630004  mask=v1 */
    psx_icache_fetch(cpu, 0x801AEB80u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB80: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 8, v1);  /* 0x801AEB84: 0xAC430008 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 3, 0x10000u);  /* 0x801AEB88: 0x86030004  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB8C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AEB90u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = v1 << 2;  /* 0x801AEB90: 0x00031880 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = v1 + a0;  /* 0x801AEB94: 0x00641821 */
    v1 = psx_cyc_load_word(cpu, v1 + 8, 3, 0x8u);  /* 0x801AEB98: 0x8C630008  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEB9C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AEBA0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 12, v1);  /* 0x801AEBA0: 0xAC43000C */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 3, 0x10000u);  /* 0x801AEBA4: 0x86030004  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEBA8: 0x00000000 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = v1 << 2;  /* 0x801AEBAC: 0x00031880 */
    psx_icache_fetch(cpu, 0x801AEBB0u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 = v1 + a0;  /* 0x801AEBB0: 0x00641821 */
    v1 = psx_cyc_load_word(cpu, v1 + 12, 3, 0x8u);  /* 0x801AEBB4: 0x8C63000C  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801AEBB8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 16, v1);  /* 0x801AEBBC: 0xAC430010 */
    psx_icache_fetch(cpu, 0x801AEBC0u);
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801AEBC0: 0x8FBF0014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801AEBC4: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AEBC8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801AEBCC: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801AEBC8);
    cpu->pc = jt_801AEBC8; return;  /* CPS: jr $ra */
}


/* ======== cd_ext_init_once_mid ========
 * One-shot extension-subsystem init (guest 0x8019B308 coroutine, mid-entry
 * 0x8019B310). Guarded by flag *0x801CDEA0: when clear it marks the flag,
 * then under cpu_critical_enter/exit runs cd_ext_table_init(0x8019B7E0),
 * allocates the ext buffer via bios B008(0xF0000009, 32, 8192, 0), stores
 * the result to *0x801CDE38, and passes it to bios B00C. Every stage is a
 * CPS jal tail-dispatch — control leaves this frame per call and re-enters
 * at the link addr, so the psx_slice_block / psx_cyc_* /
 * psx_check_interrupts_at hooks are all contractual (see file header).
 * clean_cps.map routes entry + continuation addrs here. */
void cd_ext_init_once_mid(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

  /* CPS resume dispatch: each continuation block re-enters with
   * cpu->pc = its guest addr. */
  if (cpu->pc == 0x8019B32Cu) { cpu->pc = 0; goto b_8019b32c; }
  if (cpu->pc == 0x8019B338u) { cpu->pc = 0; goto b_8019b338; }
  if (cpu->pc == 0x8019B350u) { cpu->pc = 0; goto b_8019b350; }
  if (cpu->pc == 0x8019B360u) { cpu->pc = 0; goto b_8019b360; }
  if (cpu->pc == 0x8019B368u) { cpu->pc = 0; goto b_8019b368; }
  if (cpu->pc == 0x8019B31Cu) { cpu->pc = 0; goto b_8019b31c; }


  cpu->pc = 0;
    /* Address: 0x8019B308, Size: 112 bytes, Blocks: 7 */

    /* Entry: v0 = *0x801CDEA0 (ext-init flag); frame (sp-=24); if flag != 0 -> block_8019B368 (already done) else block_8019B31C. */
    if (psx_slice_block(cpu, 0x8019B308u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B308u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019B308: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -8544, 2, 0x4u);  /* 0x8019B30C: 0x8C42DEA0  mask=v0 */
    psx_icache_fetch(cpu, 0x8019B310u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x8019B310: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x5u);  /* mask=zero|v0 */
    int init_done = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 16, ra);  /* 0x8019B318: 0xAFBF0010 */
    if (init_done) {
        psx_check_interrupts_at(cpu, 0x8019B368u);
        goto b_8019b368;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019B31Cu);
    }

    /* v0 = 1; *0x801CDEA0 = 1 (mark init); jal cpu_critical_enter -> block_8019B32C. */
    goto b_8019b31c;

     b_8019b31c:
    if (psx_slice_block(cpu, 0x8019B31Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B31Cu);
    psx_cyc_step(cpu, 0x5u);  /* mask=zero|v0 */
    v0 = 1;  /* 0x8019B31C: 0x24020001 */
    psx_icache_fetch(cpu, 0x8019B320u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019B320: 0x3C01801C */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019B32Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -8544, v0);  /* 0x8019B328: 0xAC22DEA0 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

    /* a0 = 0x8019B7E0; jal cd_ext_table_init -> block_8019B338. */
    goto b_8019b32c;

     b_8019b32c:
    if (psx_slice_block(cpu, 0x8019B32Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B32Cu);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x8019B32C: 0x3C04801A */
    psx_icache_fetch(cpu, 0x8019B330u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019B338u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 -= 18464;  /* 0x8019B334: 0x2484B7E0 */
    psx_check_interrupts_at(cpu, 0x8019BEE0u);
    cpu->pc = 0x8019BEE0u; return;  /* CPS jal -> cd_ext_table_init (0x8019BEE0) */

    /* a0 = 0xF0000009, a1 = 32, a2 = 8192, a3 = 0; jal bios_tramp_b008 -> block_8019B350. */
    goto b_8019b338;

     b_8019b338:
    if (psx_slice_block(cpu, 0x8019B338u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B338u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0xF0000000u;  /* 0xF0000000 */  /* 0x8019B338: 0x3C04F000 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 |= 0x0009;  /* 0x8019B33C: 0x34840009 */
    psx_icache_fetch(cpu, 0x8019B340u);
    psx_cyc_step(cpu, 0x21u);  /* mask=zero|a1 */
    a1 = 32;  /* 0x8019B340: 0x24050020 */
    psx_cyc_step(cpu, 0x41u);  /* mask=zero|a2 */
    a2 = 8192;  /* 0x8019B344: 0x24062000 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019B350u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x81u);  /* mask=zero|a3 */
    a3 = zero;  /* 0x8019B34C: 0x00003821 */
    psx_check_interrupts_at(cpu, 0x8019B380u);
    cpu->pc = 0x8019B380u; return;  /* CPS jal -> bios_tramp_b008 (0x8019B380) */

    /* *0x801CDE38 = v0 (ext buffer base); jal bios_tramp_b00c -> block_8019B360. */
    goto b_8019b350;

     b_8019b350:
    if (psx_slice_block(cpu, 0x8019B350u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B350u);
    psx_cyc_step(cpu, 0x15u);  /* mask=zero|v0|a0 */
    a0 = v0;  /* 0x8019B350: 0x00402021 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019B354: 0x3C01801C */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019B360u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x12u);  /* mask=at|a0 */
    cpu->write_word(at + -8648, a0);  /* 0x8019B35C: 0xAC24DE38 */
    psx_check_interrupts_at(cpu, 0x8019B390u);
    cpu->pc = 0x8019B390u; return;  /* CPS jal -> bios_tramp_b00c (0x8019B390) */

    /* jal cpu_critical_exit -> block_8019B368. */
    goto b_8019b360;

     b_8019b360:
    if (psx_slice_block(cpu, 0x8019B360u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B360u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019B368u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=zero */
    /* nop */  /* 0x8019B364: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    cpu->pc = 0x8018E310u; return;  /* CPS jal -> cpu_critical_exit (0x8018E310) */

    /* Epilogue: restore ra, sp += 24, jr ra. */
    goto b_8019b368;

     b_8019b368:
    if (psx_slice_block(cpu, 0x8019B368u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019B368u);
    ra = psx_cyc_load_word(cpu, sp + 16, 31, 0x20000000u);  /* 0x8019B368: 0x8FBF0010  mask=sp */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x8019B36C: 0x27BD0018 */
    psx_icache_fetch(cpu, 0x8019B370u);
    psx_cyc_step(cpu, 0x80000001u);  /* mask=zero|ra */
    uint32_t jt_8019B370 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=zero */
    /* nop */  /* 0x8019B374: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8019B370);
    cpu->pc = jt_8019B370; return;  /* CPS: jr $ra */
}



/* ======== cd_seek_step ========
 * Timing-faithful clean CPS port of cpst_8019d508 (cd_seek_step — mid-entry 0x8019D508 of br2eu_func_8019D500) — verbatim
 * cpst_ transliteration relocated from game/cd_irq_probe.c: every
 * psx_cyc_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at hook kept; cpu->pc resume-switch and CPS jal
 * tail-dispatch contract preserved. clean_cps.map routes entry +
 * continuation addrs here. */
void cd_seek_step(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  if (cpu->pc == 0x8019D508u) { cpu->pc = 0; goto b_8019d508; }
  if (cpu->pc == 0x8019D550u) { cpu->pc = 0; goto b_8019d550; }
  if (cpu->pc == 0x8019D570u) { cpu->pc = 0; goto b_8019d570; }
  if (cpu->pc == 0x8019D524u) { cpu->pc = 0; goto b_8019d524; }
  if (cpu->pc == 0x8019D538u) { cpu->pc = 0; goto b_8019d538; }
  if (cpu->pc == 0x8019D540u) { cpu->pc = 0; goto b_8019d540; }
  if (cpu->pc == 0x8019D558u) { cpu->pc = 0; goto b_8019d558; }
  if (cpu->pc == 0x8019D560u) { cpu->pc = 0; goto b_8019d560; }
  if (cpu->pc == 0x8019D578u) { cpu->pc = 0; goto b_8019d578; }
  if (cpu->pc == 0x8019D580u) { cpu->pc = 0; goto b_8019d580; }
  if (cpu->pc == 0x8019D588u) { cpu->pc = 0; goto b_8019d588; }
  if (cpu->pc == 0x8019D590u) { cpu->pc = 0; goto b_8019d590; }


  cpu->pc = 0;
    /* Address: 0x8019D500, Size: 164 bytes, Blocks: 12 */

    /* Mid-entry (v0 already = *0x801CDE40): frame (sp-=32); s1 = a0; s0 = 1; if v0 == 1 -> block_8019D538 else block_8019D524. */
    b_8019d508:
    if (psx_slice_block(cpu, 0x8019D508u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D500u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 32;  /* 0x8019D508: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 20, s1);  /* 0x8019D50C: 0xAFB10014 */
    psx_icache_fetch(cpu, 0x8019D510u);
    psx_cyc_step(cpu, 0x20011u);  /* mask=a0|s1 */
    s1 = a0;  /* 0x8019D510: 0x00808821 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x8019D514: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    s0 = 1;  /* 0x8019D518: 0x24100001 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int de40_is_1 = (v0 == s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019D520u);
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 24, ra);  /* 0x8019D520: 0xAFBF0018 */
    if (de40_is_1) {
        psx_check_interrupts_at(cpu, 0x8019D538u);
        goto b_8019d538;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D524u);
    }

    /* v0 = *0x801CDEE4; if v0 != 1 -> block_8019D540 (run seek machine) else block_8019D538. */
    goto b_8019d524;

     b_8019d524:
    if (psx_slice_block(cpu, 0x8019D524u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D524u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D524: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -8476, 2, 0x4u);  /* 0x8019D528: 0x8C42DEE4  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D52C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019D530u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int dee4_ne_1 = (v0 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D534: 0x00000000 */
    if (dee4_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D540u);
        goto b_8019d540;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D538u);
    }

    /* v0 = 1 -> block_8019D590 return 1. */

     b_8019d538:
    if (psx_slice_block(cpu, 0x8019D538u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D538u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019D53C: 0x24020001 */
    psx_check_interrupts_at(cpu, 0x8019D590u);
    goto b_8019d590;  /* j */

    /* a0 = *0x801CDE38; jal cd_seek_state_machine (cpu->pc CPS jal) -> block_8019D550. */
    goto b_8019d540;

     b_8019d540:
    if (psx_slice_block(cpu, 0x8019D540u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D540u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D540: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -8648, 4, 0x10u);  /* 0x8019D544: 0x8C84DE38  mask=a0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019D550u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D54C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019D5B0u);
    cpu->pc = 0x8019D5B0u; return;  /* CPS jal -> cd_seek_state_machine (0x8019D5B0) */

    /* if s1 != 1 -> block_8019D580 else block_8019D558. */
    goto b_8019d550;

     b_8019d550:
    if (psx_slice_block(cpu, 0x8019D550u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D550u);
    psx_cyc_step(cpu, 0x30000u);  /* mask=s0|s1 */
    int arg_ne_1 = (s1 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D554: 0x00000000 */
    if (arg_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D580u);
        goto b_8019d580;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D558u);
    }

    /* if smc v0 != 0 -> block_8019D588 (store result) else block_8019D560; delay v0 = 1. */
    goto b_8019d558;

     b_8019d558:
    if (psx_slice_block(cpu, 0x8019D558u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D558u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int smc_ret_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019D55C: 0x24020001 */
    if (smc_ret_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019D588u);
        goto b_8019d588;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D560u);
    }

    /* a0 = *0x801CDE38; jal cd_seek_state_machine -> block_8019D570. */
    goto b_8019d560;

     b_8019d560:
    if (psx_slice_block(cpu, 0x8019D560u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D560u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D560: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -8648, 4, 0x10u);  /* 0x8019D564: 0x8C84DE38  mask=a0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019D570u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D56C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019D5B0u);
    cpu->pc = 0x8019D5B0u; return;  /* CPS jal -> cd_seek_state_machine (0x8019D5B0) */

    /* if smc v0 == 0 -> block_8019D560 (retry) else block_8019D578 -> block_8019D588; delay v0 = 1. */
    goto b_8019d570;

     b_8019d570:
    if (psx_slice_block(cpu, 0x8019D570u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D570u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int smc_ret_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x8019D574: 0x24020001 */
    if (smc_ret_zero) {
        psx_check_interrupts_at(cpu, 0x8019D560u);
        goto b_8019d560;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D578u);
    }

    /* -> block_8019D588 (store result). */
    goto b_8019d578;

     b_8019d578:
    if (psx_slice_block(cpu, 0x8019D578u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D578u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D57C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019D588u);
    goto b_8019d588;  /* j */

    /* if smc v0 != 1 -> block_8019D590 return v0 else block_8019D588. */

     b_8019d580:
    if (psx_slice_block(cpu, 0x8019D580u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D580u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    int smc_ret_ne_1 = (v0 != s0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019D584: 0x00000000 */
    if (smc_ret_ne_1) {
        psx_check_interrupts_at(cpu, 0x8019D590u);
        goto b_8019d590;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019D588u);
    }

    /* *0x801CDEE4 = v0 (seek-done flag) -> block_8019D590. */
    goto b_8019d588;

     b_8019d588:
    if (psx_slice_block(cpu, 0x8019D588u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D588u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019D588: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    cpu->write_word(at + -8476, v0);  /* 0x8019D58C: 0xAC22DEE4 */
    /* fall through to block_8019D590 */

    /* Epilogue: restore ra/s1/s0, sp += 32, jr ra -> return v0. */

     b_8019d590:
    if (psx_slice_block(cpu, 0x8019D590u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019D590u);
    ra = psx_cyc_load_word(cpu, sp + 24, 31, 0x20000000u);  /* 0x8019D590: 0x8FBF0018  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x8019D594: 0x8FB10014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8019D598: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_8019D59C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019D5A0u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 32;  /* 0x8019D5A0: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_8019D59C);
    cpu->pc = jt_8019D59C; return;  /* CPS: jr $ra */
}



/* ======== cd_file_rec_lookup ========
 * Timing-faithful clean CPS port of cpst_80198190 (CD file-table lookup helper — guest 0x80198190, 30 blocks) — verbatim
 * cpst_ transliteration relocated from game/cd_irq_probe.c: every
 * psx_cyc_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at hook kept; cpu->pc resume-switch and CPS jal
 * tail-dispatch contract preserved. clean_cps.map routes entry +
 * continuation addrs here. */
void cd_file_rec_lookup(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  if (cpu->pc == 0x801981F8u) { cpu->pc = 0; goto b_801981f8; }
  if (cpu->pc == 0x80198224u) { cpu->pc = 0; goto b_80198224; }
  if (cpu->pc == 0x80198250u) { cpu->pc = 0; goto b_80198250; }
  if (cpu->pc == 0x801982A4u) { cpu->pc = 0; goto b_801982a4; }
  if (cpu->pc == 0x80198310u) { cpu->pc = 0; goto b_80198310; }
  if (cpu->pc == 0x8019837Cu) { cpu->pc = 0; goto b_8019837c; }
  if (cpu->pc == 0x80198400u) { cpu->pc = 0; goto b_80198400; }
  if (cpu->pc == 0x801981C4u) { cpu->pc = 0; goto b_801981c4; }
  if (cpu->pc == 0x80198204u) { cpu->pc = 0; goto b_80198204; }
  if (cpu->pc == 0x80198218u) { cpu->pc = 0; goto b_80198218; }
  if (cpu->pc == 0x8019822Cu) { cpu->pc = 0; goto b_8019822c; }
  if (cpu->pc == 0x80198244u) { cpu->pc = 0; goto b_80198244; }
  if (cpu->pc == 0x80198254u) { cpu->pc = 0; goto b_80198254; }
  if (cpu->pc == 0x80198260u) { cpu->pc = 0; goto b_80198260; }
  if (cpu->pc == 0x80198274u) { cpu->pc = 0; goto b_80198274; }
  if (cpu->pc == 0x80198284u) { cpu->pc = 0; goto b_80198284; }
  if (cpu->pc == 0x801982C8u) { cpu->pc = 0; goto b_801982c8; }
  if (cpu->pc == 0x801982D0u) { cpu->pc = 0; goto b_801982d0; }
  if (cpu->pc == 0x801982D8u) { cpu->pc = 0; goto b_801982d8; }
  if (cpu->pc == 0x801982E8u) { cpu->pc = 0; goto b_801982e8; }
  if (cpu->pc == 0x80198304u) { cpu->pc = 0; goto b_80198304; }
  if (cpu->pc == 0x80198320u) { cpu->pc = 0; goto b_80198320; }
  if (cpu->pc == 0x80198338u) { cpu->pc = 0; goto b_80198338; }
  if (cpu->pc == 0x8019839Cu) { cpu->pc = 0; goto b_8019839c; }
  if (cpu->pc == 0x801983B0u) { cpu->pc = 0; goto b_801983b0; }
  if (cpu->pc == 0x801983C4u) { cpu->pc = 0; goto b_801983c4; }
  if (cpu->pc == 0x801983D8u) { cpu->pc = 0; goto b_801983d8; }
  if (cpu->pc == 0x801983F0u) { cpu->pc = 0; goto b_801983f0; }
  if (cpu->pc == 0x80198404u) { cpu->pc = 0; goto b_80198404; }


  cpu->pc = 0;
    /* Address: 0x80198190, Size: 668 bytes, Blocks: 30 */

    /* Entry: v0 = *0x801CB70 (cached idx); frame (sp-=64); s6 = a0 (requested idx); if s6 == cached -> block_80198400 return 1 else block_801981C4. */
    if (psx_slice_block(cpu, 0x80198190u, 13u, 0)) return;
    psx_icache_fetch(cpu, 0x80198190u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198190: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -13456, 2, 0x4u);  /* 0x80198194: 0x8C42CB70  mask=v0 */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 64;  /* 0x80198198: 0x27BDFFC0 */
    psx_cyc_step(cpu, 0x20400000u);  /* mask=s6|sp */
    cpu->write_word(sp + 56, s6);  /* 0x8019819C: 0xAFB60038 */
    psx_icache_fetch(cpu, 0x801981A0u);
    psx_cyc_step(cpu, 0x400011u);  /* mask=a0|s6 */
    s6 = a0;  /* 0x801981A0: 0x0080B021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 60, ra);  /* 0x801981A4: 0xAFBF003C */
    psx_cyc_step(cpu, 0x20200000u);  /* mask=s5|sp */
    cpu->write_word(sp + 52, s5);  /* 0x801981A8: 0xAFB50034 */
    psx_cyc_step(cpu, 0x20100000u);  /* mask=s4|sp */
    cpu->write_word(sp + 48, s4);  /* 0x801981AC: 0xAFB40030 */
    psx_icache_fetch(cpu, 0x801981B0u);
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 44, s3);  /* 0x801981B0: 0xAFB3002C */
    psx_cyc_step(cpu, 0x20040000u);  /* mask=s2|sp */
    cpu->write_word(sp + 40, s2);  /* 0x801981B4: 0xAFB20028 */
    psx_cyc_step(cpu, 0x20020000u);  /* mask=s1|sp */
    cpu->write_word(sp + 36, s1);  /* 0x801981B8: 0xAFB10024 */
    psx_cyc_step(cpu, 0x400004u);  /* mask=v0|s6 */
    int idx_cached = (s6 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801981C0u);
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 32, s0);  /* 0x801981C0: 0xAFB00020 */
    if (idx_cached) {
        psx_check_interrupts_at(cpu, 0x80198400u);
        goto b_80198400;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801981C4u);
    }
    goto b_801981c4;

     b_801981c4:
    /* a0 = 1, a1 = *(u32*)(0x801CCCDC + s6*44) (dir-table slot), a2 = s0 = 0x801FE300 (load buf); jal cd_file_load_sync; resume block_801981F8. */
    if (psx_slice_block(cpu, 0x801981C4u, 13u, 0)) return;
    psx_icache_fetch(cpu, 0x801981C4u);
    psx_cyc_step(cpu, 0x11u);  /* mask=a0 */
    a0 = 1;  /* 0x801981C4: 0x24040001 */
    psx_cyc_step(cpu, 0x400004u);  /* mask=v0|s6 */
    v0 = s6 << 1;  /* 0x801981C8: 0x00161040 */
    psx_cyc_step(cpu, 0x400004u);  /* mask=v0|s6 */
    v0 += s6;  /* 0x801981CC: 0x00561021 */
    psx_icache_fetch(cpu, 0x801981D0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801981D0: 0x00021080 */
    psx_cyc_step(cpu, 0x400004u);  /* mask=v0|s6 */
    v0 -= s6;  /* 0x801981D4: 0x00561023 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 2;  /* 0x801981D8: 0x00021080 */
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x801981DC: 0x3C058020 */
    psx_icache_fetch(cpu, 0x801981E0u);
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    a1 += v0;  /* 0x801981E0: 0x00A22821 */
    a1 = psx_cyc_load_word(cpu, a1 + -13092, 5, 0x20u);  /* 0x801981E4: 0x8CA5CCDC  mask=a1 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 = 0x80200000u;  /* 0x80200000 */  /* 0x801981E8: 0x3C108020 */
    psx_cyc_step(cpu, 0x10000u);  /* mask=s0 */
    s0 -= 7424;  /* 0x801981EC: 0x2610E300 */
    psx_icache_fetch(cpu, 0x801981F0u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801981F8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10041u);  /* mask=a2|s0 */
    a2 = s0;  /* 0x801981F4: 0x02003021 */
    psx_check_interrupts_at(cpu, 0x8019842Cu);
    cpu->pc = 0x8019842Cu; return;  /* CPS jal -> cd_file_load_sync (0x8019842C) */

     b_801981f8:
    /* if cd_file_load_sync v0 == 1 -> block_8019822C (success) else block_80198204 (error path). */
    if (psx_slice_block(cpu, 0x801981F8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801981F8u);
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    v1 = 1;  /* 0x801981F8: 0x24030001 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int load_ok = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198200u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198200: 0x00000000 */
    if (load_ok) {
        psx_check_interrupts_at(cpu, 0x8019822Cu);
        goto b_8019822c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198204u);
    }
    goto b_80198204;

     b_80198204:
    /* if *0x801C850 <= 0 -> return -1 (block_80198404) else block_80198218. */
    if (psx_slice_block(cpu, 0x80198204u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198204u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198204: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x80198208: 0x8C42C850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019820C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198210u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int mode_nonpos = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80198214: 0x2402FFFF */
    if (mode_nonpos) {
        psx_check_interrupts_at(cpu, 0x80198404u);
        goto b_80198404;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198218u);
    }
    goto b_80198218;

     b_80198218:
    /* printf_forward_guest(0x80125A44) -> block_80198224 return -1. */
    if (psx_slice_block(cpu, 0x80198218u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198218u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80198218: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198224u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198220u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 23108;  /* 0x80198220: 0x24845A44 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80198224:
    /* v0 = -1 -> block_80198404 return -1. */
    if (psx_slice_block(cpu, 0x80198224u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80198224u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = -1;  /* 0x80198228: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80198404u);
    goto b_80198404;  /* j */
    goto b_8019822c;

     b_8019822c:
    /* v0 = *0x801C850; if v0 < 2 -> block_80198254 (v0 = s0+2048 = table end 0x801FEB00) else block_80198244. */
    if (psx_slice_block(cpu, 0x8019822Cu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8019822Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019822C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80198230u);
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x80198230: 0x8C42C850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198234: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 2;  /* 0x80198238: 0x28420002 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int mode_lt_2 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198240u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 + 2048;  /* 0x80198240: 0x26020800 */
    if (mode_lt_2) {
        psx_check_interrupts_at(cpu, 0x80198254u);
        goto b_80198254;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198244u);
    }
    goto b_80198244;

     b_80198244:
    /* printf_forward_guest(0x80125A64) -> block_80198250. */
    if (psx_slice_block(cpu, 0x80198244u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198244u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80198244: 0x3C048012 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198250u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 23140;  /* 0x8019824C: 0x24845A64 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80198250:
    /* v0 = s0 + 2048 (end = 0x801FEB00) -> block_80198254. */
    if (psx_slice_block(cpu, 0x80198250u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198250u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 + 2048;  /* 0x80198250: 0x26020800 */
    /* fall through to block_80198254 */
    goto b_80198254;

     b_80198254:
    /* if s0 >= end -> block_801983B0 (finish) else block_80198260 loop init. */
    if (psx_slice_block(cpu, 0x80198254u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198254u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 < v0;  /* 0x80198254: 0x0202102B */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int scan_finished = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    s2 = zero;  /* 0x8019825C: 0x00009021 */
    if (scan_finished) {
        psx_check_interrupts_at(cpu, 0x801983B0u);
        goto b_801983b0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198260u);
    }
    goto b_80198260;

     b_80198260:
    /* Loop init: s5 = 0x801FC700 slot table, s3 = s5+8, s1 = 0, s4 = s5, s2 = 0 -> block_80198274. */
    if (psx_slice_block(cpu, 0x80198260u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x80198260u);
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 = 0x80200000u;  /* 0x80200000 */  /* 0x80198260: 0x3C158020 */
    psx_cyc_step(cpu, 0x200000u);  /* mask=s5 */
    s5 -= 14592;  /* 0x80198264: 0x26B5C700 */
    psx_cyc_step(cpu, 0x280000u);  /* mask=s3|s5 */
    s3 = s5 + 8;  /* 0x80198268: 0x26B30008 */
    psx_cyc_step(cpu, 0x20001u);  /* mask=s1 */
    s1 = zero;  /* 0x8019826C: 0x00008821 */
    psx_icache_fetch(cpu, 0x80198270u);
    psx_cyc_step(cpu, 0x300001u);  /* mask=s4|s5 */
    s4 = s5;  /* 0x80198270: 0x02A0A021 */
    /* fall through to block_80198274 */
    goto b_80198274;

     b_80198274:
    /* Loop head: if *s0 == 0 (record length) -> block_801983B0 done else block_80198284. */
    if (psx_slice_block(cpu, 0x80198274u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198274u);
    v0 = psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80198274: 0x92020000  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198278: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int rec_len_zero = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198280u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198280: 0x00000000 */
    if (rec_len_zero) {
        psx_check_interrupts_at(cpu, 0x801983B0u);
        goto b_801983b0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198284u);
    }
    goto b_80198284;

     b_80198284:
    /* name = unaligned u32 at s0+2 -> sp+24; a0 = name, a1 = s4 (24-byte slot); jal cd_file_open; resume block_801982A4. */
    if (psx_slice_block(cpu, 0x80198284u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80198284u);
    v0 = rs_lwl(cpu, s0 + 5, v0, 2, 0x10000u);  /* 0x80198284: 0x8A020005 */
    v0 = rs_lwr(cpu, s0 + 2, v0, 2, 0x10000u);  /* 0x80198288: 0x9A020002 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x8019828C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80198290u);
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    rs_swl(cpu, sp + 27, v0);  /* 0x80198290: 0xABA2001B */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    rs_swr(cpu, sp + 24, v0);  /* 0x80198294: 0xBBA20018 */
    a0 = psx_cyc_load_word(cpu, sp + 24, 4, 0x20000000u);  /* 0x80198298: 0x8FA40018  mask=sp */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801982A4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801982A0u);
    psx_cyc_step(cpu, 0x100021u);  /* mask=a1|s4 */
    a1 = s4;  /* 0x801982A0: 0x02802821 */
    psx_check_interrupts_at(cpu, 0x801961ECu);
    cpu->pc = 0x801961ECu; return;  /* CPS jal -> cd_file_open (0x801961EC) */

     b_801982a4:
    /* Store unaligned u32 s0+10 -> slot+4 (s5+4+s1); if s2 == 0 -> block_801982D8 (1st rec) elif s2 == 1 -> block_801982E8 (2nd) else block_80198304. */
    if (psx_slice_block(cpu, 0x801982A4u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801982A4u);
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    v0 = s5 + 4;  /* 0x801982A4: 0x26A20004 */
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 = s1 + v0;  /* 0x801982A8: 0x02221021 */
    v1 = rs_lwl(cpu, s0 + 13, v1, 3, 0x10000u);  /* 0x801982AC: 0x8A03000D */
    psx_icache_fetch(cpu, 0x801982B0u);
    v1 = rs_lwr(cpu, s0 + 10, v1, 3, 0x10000u);  /* 0x801982B0: 0x9A03000A */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801982B4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    rs_swl(cpu, v0 + 3, v1);  /* 0x801982B8: 0xA8430003 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    rs_swr(cpu, v0, v1);  /* 0x801982BC: 0xB8430000 */
    psx_icache_fetch(cpu, 0x801982C0u);
    psx_cyc_step(cpu, 0x40001u);  /* mask=s2 */
    int first_rec = (s2 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801982C4: 0x24020001 */
    if (first_rec) {
        psx_check_interrupts_at(cpu, 0x801982D8u);
        goto b_801982d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801982C8u);
    }
    goto b_801982c8;

     b_801982c8:
    /* if s2 == 1 -> block_801982E8 else block_80198304; delay slot a0 = s3. */
    if (psx_slice_block(cpu, 0x801982C8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801982C8u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    int second_rec = (s2 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80011u);  /* mask=a0|s3 */
    a0 = s3;  /* 0x801982CC: 0x02602021 */
    if (second_rec) {
        psx_check_interrupts_at(cpu, 0x801982E8u);
        goto b_801982e8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801982D0u);
    }
    goto b_801982d0;

     b_801982d0:
    /* j -> block_80198304 (generic record). */
    if (psx_slice_block(cpu, 0x801982D0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801982D0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801982D4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198304u);
    goto b_80198304;  /* j */
    goto b_801982d8;

     b_801982d8:
    /* 1st record: slot+8 u16 = lhu 0x80125A80 -> block_80198320. */
    if (psx_slice_block(cpu, 0x801982D8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801982D8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x801982D8: 0x3C028012 */
    v0 = psx_cyc_load_half(cpu, v0 + 23168, 2, 0x4u);  /* 0x801982DC: 0x94425A80  mask=v0 */
    psx_icache_fetch(cpu, 0x801982E0u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    cpu->write_half(s5 + 8, (uint16_t)v0);  /* 0x801982E4: 0xA6A20008 */
    psx_check_interrupts_at(cpu, 0x80198320u);
    goto b_80198320;  /* j */
    goto b_801982e8;

     b_801982e8:
    /* 2nd record: slot+0x20 u16 = s16 lhu 0x80125A84, slot+0x22 byte = s8 lb 0x80125A86 -> block_80198320. */
    if (psx_slice_block(cpu, 0x801982E8u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801982E8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x801982E8: 0x3C028012 */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + 23172, 2, 0x4u);  /* 0x801982EC: 0x84425A84  mask=v0 */
    psx_icache_fetch(cpu, 0x801982F0u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 = 0x80120000u;  /* 0x80120000 */  /* 0x801982F0: 0x3C038012 */
    v1 = (int32_t)(int8_t)psx_cyc_load_byte(cpu, v1 + 23174, 3, 0x8u);  /* 0x801982F4: 0x80635A86  mask=v1 */
    psx_cyc_step(cpu, 0x200004u);  /* mask=v0|s5 */
    cpu->write_half(s5 + 32, (uint16_t)v0);  /* 0x801982F8: 0xA6A20020 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80198300u);
    psx_cyc_step(cpu, 0x200008u);  /* mask=v1|s5 */
    cpu->write_byte(s5 + 34, (uint8_t)v1);  /* 0x80198300: 0xA2A30022 */
    psx_check_interrupts_at(cpu, 0x80198320u);
    goto b_80198320;  /* j */
    goto b_80198304;

     b_80198304:
    /* Generic record: a2 = rec[32] len, a1 = s0+33; jal guest_memcpy(a0, s0+33, len); resume block_80198310. */
    if (psx_slice_block(cpu, 0x80198304u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x80198304u);
    a2 = psx_cyc_load_byte(cpu, s0 + 32, 6, 0x10000u);  /* 0x80198304: 0x92060020  mask=s0 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198310u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    a1 = s0 + 33;  /* 0x8019830C: 0x26050021 */
    psx_check_interrupts_at(cpu, 0x8018E490u);
    cpu->pc = 0x8018E490u; return;  /* CPS jal -> guest_memcpy (0x8018E490) */

     b_80198310:
    /* *(s3 + rec[32]) = 0 (NUL-terminate name at slot+8) -> block_80198320. */
    if (psx_slice_block(cpu, 0x80198310u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80198310u);
    v0 = psx_cyc_load_byte(cpu, s0 + 32, 2, 0x10000u);  /* 0x80198310: 0x92020020  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198314: 0x00000000 */
    psx_cyc_step(cpu, 0x80004u);  /* mask=v0|s3 */
    v0 = s3 + v0;  /* 0x80198318: 0x02621021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    cpu->write_byte(v0, (uint8_t)zero);  /* 0x8019831C: 0xA0400000 */
    /* fall through to block_80198320 */
    goto b_80198320;

     b_80198320:
    /* if *0x801C850 < 2 -> block_8019837C else printf_forward_guest(0x80125A88, slot bytes +0/+1/+2/+4 and s3) -> block_8019837C. */
    if (psx_slice_block(cpu, 0x80198320u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80198320u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80198320: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x80198324: 0x8C42C850  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198328: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 2;  /* 0x8019832C: 0x28420002 */
    psx_icache_fetch(cpu, 0x80198330u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int mode_lt_2_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x80198334: 0x00000000 */
    if (mode_lt_2_b) {
        psx_check_interrupts_at(cpu, 0x8019837Cu);
        goto b_8019837c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80198338u);
    }
    goto b_80198338;

     b_80198338:
    if (psx_slice_block(cpu, 0x80198338u, 17u, 0)) return;
    psx_icache_fetch(cpu, 0x80198338u);
    psx_cyc_step(cpu, 0x20u);  /* mask=a1 */
    a1 = 0x80200000u;  /* 0x80200000 */  /* 0x80198338: 0x3C058020 */
    psx_cyc_step(cpu, 0x20020u);  /* mask=a1|s1 */
    a1 += s1;  /* 0x8019833C: 0x00B12821 */
    psx_icache_fetch(cpu, 0x80198340u);
    a1 = psx_cyc_load_byte(cpu, a1 + -14592, 5, 0x20u);  /* 0x80198340: 0x90A5C700  mask=a1 */
    psx_cyc_step(cpu, 0x40u);  /* mask=a2 */
    a2 = 0x80200000u;  /* 0x80200000 */  /* 0x80198344: 0x3C068020 */
    psx_cyc_step(cpu, 0x20040u);  /* mask=a2|s1 */
    a2 += s1;  /* 0x80198348: 0x00D13021 */
    a2 = psx_cyc_load_byte(cpu, a2 + -14591, 6, 0x40u);  /* 0x8019834C: 0x90C6C701  mask=a2 */
    psx_icache_fetch(cpu, 0x80198350u);
    psx_cyc_step(cpu, 0x80u);  /* mask=a3 */
    a3 = 0x80200000u;  /* 0x80200000 */  /* 0x80198350: 0x3C078020 */
    psx_cyc_step(cpu, 0x20080u);  /* mask=a3|s1 */
    a3 += s1;  /* 0x80198354: 0x00F13821 */
    a3 = psx_cyc_load_byte(cpu, a3 + -14590, 7, 0x80u);  /* 0x80198358: 0x90E7C702  mask=a3 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019835C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x80198360u);
    psx_cyc_step(cpu, 0x20004u);  /* mask=v0|s1 */
    v0 += s1;  /* 0x80198360: 0x00511021 */
    v0 = psx_cyc_load_word(cpu, v0 + -14588, 2, 0x4u);  /* 0x80198364: 0x8C42C704  mask=v0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x80198368: 0x3C048012 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 23176;  /* 0x8019836C: 0x24845A88 */
    psx_icache_fetch(cpu, 0x80198370u);
    psx_cyc_step(cpu, 0x20080000u);  /* mask=s3|sp */
    cpu->write_word(sp + 20, s3);  /* 0x80198370: 0xAFB30014 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x8019837Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);  /* mask=v0|sp */
    cpu->write_word(sp + 16, v0);  /* 0x80198378: 0xAFA20010 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_8019837c:
    /* Advance: s3 += 24, s1 += 24, s4 += 24, s2++, s0 += rec-len byte; if s2 >= 64 -> block_801983B0 else block_8019839C. */
    if (psx_slice_block(cpu, 0x8019837Cu, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8019837Cu);
    psx_cyc_step(cpu, 0x80000u);  /* mask=s3 */
    s3 += 24;  /* 0x8019837C: 0x26730018 */
    psx_icache_fetch(cpu, 0x80198380u);
    psx_cyc_step(cpu, 0x20000u);  /* mask=s1 */
    s1 += 24;  /* 0x80198380: 0x26310018 */
    v0 = psx_cyc_load_byte(cpu, s0, 2, 0x10000u);  /* 0x80198384: 0x92020000  mask=s0 */
    psx_cyc_step(cpu, 0x40000u);  /* mask=s2 */
    s2++;  /* 0x80198388: 0x26520001 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    s0 += v0;  /* 0x8019838C: 0x02028021 */
    psx_icache_fetch(cpu, 0x80198390u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 = (int32_t)s2 < 64;  /* 0x80198390: 0x2A420040 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_ge_64 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x100000u);  /* mask=s4 */
    s4 += 24;  /* 0x80198398: 0x26940018 */
    if (cnt_ge_64) {
        psx_check_interrupts_at(cpu, 0x801983B0u);
        goto b_801983b0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8019839Cu);
    }
    goto b_8019839c;

     b_8019839c:
    /* if s0 < 0x801FEB00 -> loop block_80198274 else block_801983B0. */
    if (psx_slice_block(cpu, 0x8019839Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019839Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x8019839C: 0x3C028020 */
    psx_icache_fetch(cpu, 0x801983A0u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 -= 5376;  /* 0x801983A0: 0x2442EB00 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    v0 = s0 < v0;  /* 0x801983A4: 0x0202102B */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int within_table = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801983AC: 0x00000000 */
    if (within_table) {
        psx_check_interrupts_at(cpu, 0x80198274u);
        goto b_80198274;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801983B0u);
    }
    goto b_801983b0;

     b_801983b0:
    /* *0x801CB70 = s6 (cache idx); if s2 >= 64 -> block_801983D8 else block_801983C4: slot-table byte 0x801FC708 + s2*24 = 0 -> block_801983D8. */
    if (psx_slice_block(cpu, 0x801983B0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801983B0u);
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801983B0: 0x3C01801C */
    psx_cyc_step(cpu, 0x400002u);  /* mask=at|s6 */
    cpu->write_word(at + -13456, s6);  /* 0x801983B4: 0xAC36CB70 */
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 = (int32_t)s2 < 64;  /* 0x801983B8: 0x2A420040 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_ge_64_b = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801983C0u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 = s2 << 1;  /* 0x801983C0: 0x00121040 */
    if (cnt_ge_64_b) {
        psx_check_interrupts_at(cpu, 0x801983D8u);
        goto b_801983d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801983C4u);
    }
    goto b_801983c4;

     b_801983c4:
    /* Clear next slot flag byte: *(0x801FC708 + s2*24) = 0 -> block_801983D8. */
    if (psx_slice_block(cpu, 0x801983C4u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801983C4u);
    psx_cyc_step(cpu, 0x40004u);  /* mask=v0|s2 */
    v0 += s2;  /* 0x801983C4: 0x00521021 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 3;  /* 0x801983C8: 0x000210C0 */
    psx_cyc_step(cpu, 0x2u);  /* mask=at */
    at = 0x80200000u;  /* 0x80200000 */  /* 0x801983CC: 0x3C018020 */
    psx_icache_fetch(cpu, 0x801983D0u);
    psx_cyc_step(cpu, 0x6u);  /* mask=at|v0 */
    at += v0;  /* 0x801983D0: 0x00220821 */
    psx_cyc_step(cpu, 0x3u);  /* mask=at */
    cpu->write_byte(at + -14584, (uint8_t)zero);  /* 0x801983D4: 0xA020C708 */
    /* fall through to block_801983D8 */
    goto b_801983d8;

     b_801983d8:
    /* if *0x801C850 < 2 -> block_80198404 return 1 else printf_forward_guest(0x80125AA4, s2) -> block_80198400 return 1. */
    if (psx_slice_block(cpu, 0x801983D8u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801983D8u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801983D8: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -14256, 2, 0x4u);  /* 0x801983DC: 0x8C42C850  mask=v0 */
    psx_icache_fetch(cpu, 0x801983E0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801983E0: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 2;  /* 0x801983E4: 0x28420002 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int mode_lt_2_c = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801983EC: 0x24020001 */
    if (mode_lt_2_c) {
        psx_check_interrupts_at(cpu, 0x80198404u);
        goto b_80198404;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801983F0u);
    }
    goto b_801983f0;

     b_801983f0:
    /* printf_forward_guest(0x80125AA4, s2=count) -> block_80198400. */
    if (psx_slice_block(cpu, 0x801983F0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801983F0u);
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 = 0x80120000u;  /* 0x80120000 */  /* 0x801983F0: 0x3C048012 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 23204;  /* 0x801983F4: 0x24845AA4 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x80198400u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40021u);  /* mask=a1|s2 */
    a1 = s2;  /* 0x801983FC: 0x02402821 */
    psx_check_interrupts_at(cpu, 0x8018E550u);
    cpu->pc = 0x8018E550u; return;  /* CPS jal -> printf_forward_guest (0x8018E550) */

     b_80198400:
    /* v0 = 1 -> block_80198404 return 1. */
    if (psx_slice_block(cpu, 0x80198400u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80198400u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x80198400: 0x24020001 */
    /* fall through to block_80198404 */
    goto b_80198404;

     b_80198404:
    /* Epilogue: restore ra/s6..s0, sp += 64, jr ra -> return v0. */
    if (psx_slice_block(cpu, 0x80198404u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80198404u);
    ra = psx_cyc_load_word(cpu, sp + 60, 31, 0x20000000u);  /* 0x80198404: 0x8FBF003C  mask=sp */
    s6 = psx_cyc_load_word(cpu, sp + 56, 22, 0x20000000u);  /* 0x80198408: 0x8FB60038  mask=sp */
    s5 = psx_cyc_load_word(cpu, sp + 52, 21, 0x20000000u);  /* 0x8019840C: 0x8FB50034  mask=sp */
    psx_icache_fetch(cpu, 0x80198410u);
    s4 = psx_cyc_load_word(cpu, sp + 48, 20, 0x20000000u);  /* 0x80198410: 0x8FB40030  mask=sp */
    s3 = psx_cyc_load_word(cpu, sp + 44, 19, 0x20000000u);  /* 0x80198414: 0x8FB3002C  mask=sp */
    s2 = psx_cyc_load_word(cpu, sp + 40, 18, 0x20000000u);  /* 0x80198418: 0x8FB20028  mask=sp */
    s1 = psx_cyc_load_word(cpu, sp + 36, 17, 0x20000000u);  /* 0x8019841C: 0x8FB10024  mask=sp */
    psx_icache_fetch(cpu, 0x80198420u);
    s0 = psx_cyc_load_word(cpu, sp + 32, 16, 0x20000000u);  /* 0x80198420: 0x8FB00020  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_80198424 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 64;  /* 0x80198428: 0x27BD0040 */
    psx_check_interrupts_at(cpu, jt_80198424);
    cpu->pc = jt_80198424; return;  /* CPS: jr $ra */
}



/* ======== cd_cmd_rx_state_default ========
 * Timing-faithful clean CPS port of cpst_801a2560 (cd_cmd_rx_state_default — guest 0x801A2560, 34 blocks) — verbatim
 * cpst_ transliteration relocated from game/cd_irq_probe.c: every
 * psx_cyc_* / psx_icache_fetch / psx_slice_block /
 * psx_check_interrupts_at hook kept; cpu->pc resume-switch and CPS jal
 * tail-dispatch contract preserved. clean_cps.map routes entry +
 * continuation addrs here. */
void cd_cmd_rx_state_default(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;
  if (cpu->pc == 0x801A273Cu) { cpu->pc = 0; goto b_801a273c; }
  if (cpu->pc == 0x801A275Cu) { cpu->pc = 0; goto b_801a275c; }
  if (cpu->pc == 0x801A27B0u) { cpu->pc = 0; goto b_801a27b0; }
  if (cpu->pc == 0x801A2580u) { cpu->pc = 0; goto b_801a2580; }
  if (cpu->pc == 0x801A2588u) { cpu->pc = 0; goto b_801a2588; }
  if (cpu->pc == 0x801A2590u) { cpu->pc = 0; goto b_801a2590; }
  if (cpu->pc == 0x801A2598u) { cpu->pc = 0; goto b_801a2598; }
  if (cpu->pc == 0x801A25A4u) { cpu->pc = 0; goto b_801a25a4; }
  if (cpu->pc == 0x801A25ACu) { cpu->pc = 0; goto b_801a25ac; }
  if (cpu->pc == 0x801A25C4u) { cpu->pc = 0; goto b_801a25c4; }
  if (cpu->pc == 0x801A25D8u) { cpu->pc = 0; goto b_801a25d8; }
  if (cpu->pc == 0x801A25ECu) { cpu->pc = 0; goto b_801a25ec; }
  if (cpu->pc == 0x801A2600u) { cpu->pc = 0; goto b_801a2600; }
  if (cpu->pc == 0x801A2614u) { cpu->pc = 0; goto b_801a2614; }
  if (cpu->pc == 0x801A261Cu) { cpu->pc = 0; goto b_801a261c; }
  if (cpu->pc == 0x801A2620u) { cpu->pc = 0; goto b_801a2620; }
  if (cpu->pc == 0x801A2664u) { cpu->pc = 0; goto b_801a2664; }
  if (cpu->pc == 0x801A266Cu) { cpu->pc = 0; goto b_801a266c; }
  if (cpu->pc == 0x801A2684u) { cpu->pc = 0; goto b_801a2684; }
  if (cpu->pc == 0x801A2694u) { cpu->pc = 0; goto b_801a2694; }
  if (cpu->pc == 0x801A26B4u) { cpu->pc = 0; goto b_801a26b4; }
  if (cpu->pc == 0x801A26B8u) { cpu->pc = 0; goto b_801a26b8; }
  if (cpu->pc == 0x801A26C0u) { cpu->pc = 0; goto b_801a26c0; }
  if (cpu->pc == 0x801A26D4u) { cpu->pc = 0; goto b_801a26d4; }
  if (cpu->pc == 0x801A26ECu) { cpu->pc = 0; goto b_801a26ec; }
  if (cpu->pc == 0x801A26FCu) { cpu->pc = 0; goto b_801a26fc; }
  if (cpu->pc == 0x801A2734u) { cpu->pc = 0; goto b_801a2734; }
  if (cpu->pc == 0x801A2748u) { cpu->pc = 0; goto b_801a2748; }
  if (cpu->pc == 0x801A2770u) { cpu->pc = 0; goto b_801a2770; }
  if (cpu->pc == 0x801A2784u) { cpu->pc = 0; goto b_801a2784; }
  if (cpu->pc == 0x801A2794u) { cpu->pc = 0; goto b_801a2794; }
  if (cpu->pc == 0x801A27BCu) { cpu->pc = 0; goto b_801a27bc; }
  if (cpu->pc == 0x801A27C0u) { cpu->pc = 0; goto b_801a27c0; }


  cpu->pc = 0;
    /* Address: 0x801A2560, Size: 624 bytes, Blocks: 34 */

    /* Entry: frame (sp-=24, save s0/ra); s0 = rec (a0); b70 = rec[70]; b70==3 -> state-3 path block_801A266C; b70<4 -> block_801A2588 chain; b70>=4 -> block_801A2598. */
    if (psx_slice_block(cpu, 0x801A2560u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2560u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801A2560: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x801A2564: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x801A2568: 0x00808021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 20, ra);  /* 0x801A256C: 0xAFBF0014 */
    psx_icache_fetch(cpu, 0x801A2570u);
    v1 = psx_cyc_load_byte(cpu, s0 + 70, 3, 0x10000u);  /* 0x801A2570: 0x92030046  mask=s0 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 3;  /* 0x801A2574: 0x24020003 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int b70_eq_3 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = (int32_t)v1 < 4;  /* 0x801A257C: 0x28620004 */
    if (b70_eq_3) {
        psx_check_interrupts_at(cpu, 0x801A266Cu);
        goto b_801a266c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2580u);
    }
    goto b_801a2580;

     b_801a2580:
    /* b70>=4 test: (b70<4)==0 -> block_801A2598 else block_801A2588; delay slot v0 = 2. */
    if (psx_slice_block(cpu, 0x801A2580u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2580u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int b70_ge_4 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x801A2584: 0x24020002 */
    if (b70_ge_4) {
        psx_check_interrupts_at(cpu, 0x801A2598u);
        goto b_801a2598;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2588u);
    }
    goto b_801a2588;

     b_801a2588:
    /* if b70 == 2 -> block_801A25AC (extent field compares); else block_801A2590 (return 1). */
    if (psx_slice_block(cpu, 0x801A2588u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2588u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int b70_eq_2 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801A258C: 0x24020001 */
    if (b70_eq_2) {
        psx_check_interrupts_at(cpu, 0x801A25ACu);
        goto b_801a25ac;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2590u);
    }
    goto b_801a2590;

     b_801a2590:
    /* Return v0 (=1) via epilogue block_801A27C0. */
    if (psx_slice_block(cpu, 0x801A2590u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2590u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2594: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A27C0u);
    goto b_801a27c0;  /* j */
    goto b_801a2598;

     b_801a2598:
    /* b70>=4: if b70 == 4 -> block_801A26D4 else block_801A25A4 (return 1); delay slot v0 = 1. */
    if (psx_slice_block(cpu, 0x801A2598u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2598u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 4;  /* 0x801A2598: 0x24020004 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int b70_eq_4 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A25A0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801A25A0: 0x24020001 */
    if (b70_eq_4) {
        psx_check_interrupts_at(cpu, 0x801A26D4u);
        goto b_801a26d4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A25A4u);
    }
    goto b_801a25a4;

     b_801a25a4:
    /* Return v0 (=1) via epilogue block_801A27C0. */
    if (psx_slice_block(cpu, 0x801A25A4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A25A4u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25A8: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A27C0u);
    goto b_801a27c0;  /* j */
    goto b_801a25ac;

     b_801a25ac:
    /* a0 = *(u32*)(rec+60) cmd ptr; if cmd[7] != 0 -> return 0 (v0=0) else block_801A25C4. */
    if (psx_slice_block(cpu, 0x801A25ACu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801A25ACu);
    a0 = psx_cyc_load_word(cpu, s0 + 60, 4, 0x10000u);  /* 0x801A25AC: 0x8E04003C  mask=s0 */
    psx_icache_fetch(cpu, 0x801A25B0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25B0: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, a0 + 7, 2, 0x10u);  /* 0x801A25B4: 0x90820007  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25B8: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd7_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A25C0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A25C0: 0x00001021 */
    if (cmd7_ne_0) {
        psx_check_interrupts_at(cpu, 0x801A27C0u);
        goto b_801a27c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A25C4u);
    }
    goto b_801a25c4;

     b_801a25c4:
    /* if rec[227] != cmd[3] -> block_801A261C (rec[238]=0xFFFF) else block_801A25D8. */
    if (psx_slice_block(cpu, 0x801A25C4u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A25C4u);
    v1 = psx_cyc_load_byte(cpu, s0 + 227, 3, 0x10000u);  /* 0x801A25C4: 0x920300E3  mask=s0 */
    v0 = psx_cyc_load_byte(cpu, a0 + 3, 2, 0x10u);  /* 0x801A25C8: 0x90820003  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25CC: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A25D0u);
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f227_ne_cmd3 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0xFFFF;  /* 0x801A25D4: 0x3402FFFF */
    if (f227_ne_cmd3) {
        psx_check_interrupts_at(cpu, 0x801A261Cu);
        goto b_801a261c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A25D8u);
    }
    goto b_801a25d8;

     b_801a25d8:
    /* if rec[228] != cmd[4] -> block_801A261C else block_801A25EC. */
    if (psx_slice_block(cpu, 0x801A25D8u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A25D8u);
    v1 = psx_cyc_load_byte(cpu, s0 + 228, 3, 0x10000u);  /* 0x801A25D8: 0x920300E4  mask=s0 */
    v0 = psx_cyc_load_byte(cpu, a0 + 4, 2, 0x10u);  /* 0x801A25DC: 0x90820004  mask=a0 */
    psx_icache_fetch(cpu, 0x801A25E0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25E0: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f228_ne_cmd4 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0xFFFF;  /* 0x801A25E8: 0x3402FFFF */
    if (f228_ne_cmd4) {
        psx_check_interrupts_at(cpu, 0x801A261Cu);
        goto b_801a261c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A25ECu);
    }
    goto b_801a25ec;

     b_801a25ec:
    /* if rec[233] != cmd[5] -> block_801A261C else block_801A2600. */
    if (psx_slice_block(cpu, 0x801A25ECu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A25ECu);
    v1 = psx_cyc_load_byte(cpu, s0 + 233, 3, 0x10000u);  /* 0x801A25EC: 0x920300E9  mask=s0 */
    psx_icache_fetch(cpu, 0x801A25F0u);
    v0 = psx_cyc_load_byte(cpu, a0 + 5, 2, 0x10u);  /* 0x801A25F0: 0x90820005  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A25F4: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f233_ne_cmd5 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0xFFFF;  /* 0x801A25FC: 0x3402FFFF */
    if (f233_ne_cmd5) {
        psx_check_interrupts_at(cpu, 0x801A261Cu);
        goto b_801a261c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2600u);
    }
    goto b_801a2600;

     b_801a2600:
    /* if rec[234] != cmd[6] -> block_801A261C else block_801A2614. */
    if (psx_slice_block(cpu, 0x801A2600u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2600u);
    v1 = psx_cyc_load_byte(cpu, s0 + 234, 3, 0x10000u);  /* 0x801A2600: 0x920300EA  mask=s0 */
    v0 = psx_cyc_load_byte(cpu, a0 + 6, 2, 0x10u);  /* 0x801A2604: 0x90820006  mask=a0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2608: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f234_ne_cmd6 = (v1 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2610u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0xFFFF;  /* 0x801A2610: 0x3402FFFF */
    if (f234_ne_cmd6) {
        psx_check_interrupts_at(cpu, 0x801A261Cu);
        goto b_801a261c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2614u);
    }
    goto b_801a2614;

     b_801a2614:
    /* All four fields match: rec[238] = 0 -> block_801A2620. */
    if (psx_slice_block(cpu, 0x801A2614u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2614u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 238, (uint16_t)zero);  /* 0x801A2618: 0xA60000EE */
    psx_check_interrupts_at(cpu, 0x801A2620u);
    goto b_801a2620;  /* j */
    goto b_801a261c;

     b_801a261c:
    /* Mismatch: rec[238] = 0xFFFF -> block_801A2620. */
    if (psx_slice_block(cpu, 0x801A261Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A261Cu);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 238, (uint16_t)v0);  /* 0x801A261C: 0xA60200EE */
    /* fall through to block_801A2620 */
    goto b_801a2620;

     b_801a2620:
    /* Copy cmd[3..6] -> rec[227/228/233/234]; rec[230] = rec[236] = 0; if rec[238] != 0 -> block_801A26B8 (ret 0) else rec[235]=0 -> block_801A27BC (ret 1). */
    if (psx_slice_block(cpu, 0x801A2620u, 17u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2620u);
    v0 = psx_cyc_load_word(cpu, s0 + 60, 2, 0x10000u);  /* 0x801A2620: 0x8E02003C  mask=s0 */
    v1 = psx_cyc_load_word(cpu, s0 + 60, 3, 0x10000u);  /* 0x801A2624: 0x8E03003C  mask=s0 */
    v0 = psx_cyc_load_byte(cpu, v0 + 3, 2, 0x4u);  /* 0x801A2628: 0x90420003  mask=v0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A262C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801A2630u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 227, (uint8_t)v0);  /* 0x801A2630: 0xA20200E3 */
    v0 = psx_cyc_load_byte(cpu, v1 + 4, 2, 0x8u);  /* 0x801A2634: 0x90620004  mask=v1 */
    v1 = psx_cyc_load_word(cpu, s0 + 60, 3, 0x10000u);  /* 0x801A2638: 0x8E03003C  mask=s0 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 230, (uint16_t)zero);  /* 0x801A263C: 0xA60000E6 */
    psx_icache_fetch(cpu, 0x801A2640u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 228, (uint8_t)v0);  /* 0x801A2640: 0xA20200E4 */
    v0 = psx_cyc_load_byte(cpu, v1 + 5, 2, 0x8u);  /* 0x801A2644: 0x90620005  mask=v1 */
    v1 = psx_cyc_load_word(cpu, s0 + 60, 3, 0x10000u);  /* 0x801A2648: 0x8E03003C  mask=s0 */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 233, (uint8_t)v0);  /* 0x801A264C: 0xA20200E9 */
    psx_icache_fetch(cpu, 0x801A2650u);
    v0 = psx_cyc_load_byte(cpu, v1 + 6, 2, 0x8u);  /* 0x801A2650: 0x90620006  mask=v1 */
    v1 = psx_cyc_load_half(cpu, s0 + 238, 3, 0x10000u);  /* 0x801A2654: 0x960300EE  mask=s0 */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 236, (uint16_t)zero);  /* 0x801A2658: 0xA60000EC */
    psx_cyc_step(cpu, 0x9u);  /* mask=v1 */
    int f238_ne_0 = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2660u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 234, (uint8_t)v0);  /* 0x801A2660: 0xA20200EA */
    if (f238_ne_0) {
        psx_check_interrupts_at(cpu, 0x801A26B8u);
        goto b_801a26b8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2664u);
    }
    goto b_801a2664;

     b_801a2664:
    /* rec[235] = 0 -> block_801A27BC (return 1). */
    if (psx_slice_block(cpu, 0x801A2664u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2664u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_byte(s0 + 235, (uint8_t)zero);  /* 0x801A2668: 0xA20000EB */
    psx_check_interrupts_at(cpu, 0x801A27BCu);
    goto b_801a27bc;  /* j */
    goto b_801a266c;

     b_801a266c:
    /* State 3: v1 = *(u32*)(rec+60); if cmd[2] != 0 -> ret 0 else block_801A2684. */
    if (psx_slice_block(cpu, 0x801A266Cu, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801A266Cu);
    v1 = psx_cyc_load_word(cpu, s0 + 60, 3, 0x10000u);  /* 0x801A266C: 0x8E03003C  mask=s0 */
    psx_icache_fetch(cpu, 0x801A2670u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2670: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v1 + 2, 2, 0x8u);  /* 0x801A2674: 0x90620002  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2678: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd2_ne_0_a = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2680u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A2680: 0x00001021 */
    if (cmd2_ne_0_a) {
        psx_check_interrupts_at(cpu, 0x801A27C0u);
        goto b_801a27c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2684u);
    }
    goto b_801a2684;

     b_801a2684:
    /* if cmd[3] != 0 -> ret 0 else block_801A2694. */
    if (psx_slice_block(cpu, 0x801A2684u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2684u);
    v0 = psx_cyc_load_byte(cpu, v1 + 3, 2, 0x8u);  /* 0x801A2684: 0x90620003  mask=v1 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2688: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd3_ne_0_a = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2690u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A2690: 0x00001021 */
    if (cmd3_ne_0_a) {
        psx_check_interrupts_at(cpu, 0x801A27C0u);
        goto b_801a27c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2694u);
    }
    goto b_801a2694;

     b_801a2694:
    /* a0 = (cmd[4]<<8) + cmd[5]; rec[230] = a0; if rec[238] == (a0 & 0xFFFF) -> block_801A26C0 else block_801A26B4. */
    if (psx_slice_block(cpu, 0x801A2694u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2694u);
    v0 = psx_cyc_load_byte(cpu, v1 + 4, 2, 0x8u);  /* 0x801A2694: 0x90620004  mask=v1 */
    v1 = psx_cyc_load_byte(cpu, v1 + 5, 3, 0x8u);  /* 0x801A2698: 0x90630005  mask=v1 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 <<= 8;  /* 0x801A269C: 0x00021200 */
    psx_icache_fetch(cpu, 0x801A26A0u);
    psx_cyc_step(cpu, 0x1Cu);  /* mask=v0|v1|a0 */
    a0 = v1 + v0;  /* 0x801A26A0: 0x00622021 */
    v1 = psx_cyc_load_half(cpu, s0 + 238, 3, 0x10000u);  /* 0x801A26A4: 0x960300EE  mask=s0 */
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    v0 = a0 & 0xFFFF;  /* 0x801A26A8: 0x3082FFFF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f238_eq_new = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A26B0u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    cpu->write_half(s0 + 230, (uint16_t)a0);  /* 0x801A26B0: 0xA60400E6 */
    if (f238_eq_new) {
        psx_check_interrupts_at(cpu, 0x801A26C0u);
        goto b_801a26c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A26B4u);
    }
    goto b_801a26b4;

     b_801a26b4:
    /* rec[238] = a0 -> block_801A26B8 (return 0). */
    if (psx_slice_block(cpu, 0x801A26B4u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26B4u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    cpu->write_half(s0 + 238, (uint16_t)a0);  /* 0x801A26B4: 0xA60400EE */
    /* fall through to block_801A26B8 */
    goto b_801a26b8;

     b_801a26b8:
    /* Return v0 (=0) via epilogue block_801A27C0. */
    if (psx_slice_block(cpu, 0x801A26B8u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26B8u);
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A26BC: 0x00001021 */
    psx_check_interrupts_at(cpu, 0x801A27C0u);
    goto b_801a27c0;  /* j */
    goto b_801a26c0;

     b_801a26c0:
    /* Match: rec[238] = 0xFFFF, rec[235] = 0, rec[71] = 0 -> block_801A27BC (return 1). */
    if (psx_slice_block(cpu, 0x801A26C0u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26C0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 0xFFFF;  /* 0x801A26C0: 0x3402FFFF */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_half(s0 + 238, (uint16_t)v0);  /* 0x801A26C4: 0xA60200EE */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_byte(s0 + 235, (uint8_t)zero);  /* 0x801A26C8: 0xA20000EB */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A26D0u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_byte(s0 + 71, (uint8_t)zero);  /* 0x801A26D0: 0xA2000047 */
    psx_check_interrupts_at(cpu, 0x801A27BCu);
    goto b_801a27bc;  /* j */
    goto b_801a26d4;

     b_801a26d4:
    /* State 4: v1 = *(u32*)(rec+60); if cmd[2] != 0 -> ret 0 else block_801A26EC. */
    if (psx_slice_block(cpu, 0x801A26D4u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26D4u);
    v1 = psx_cyc_load_word(cpu, s0 + 60, 3, 0x10000u);  /* 0x801A26D4: 0x8E03003C  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A26D8: 0x00000000 */
    v0 = psx_cyc_load_byte(cpu, v1 + 2, 2, 0x8u);  /* 0x801A26DC: 0x90620002  mask=v1 */
    psx_icache_fetch(cpu, 0x801A26E0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A26E0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd2_ne_0_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A26E8: 0x00001021 */
    if (cmd2_ne_0_b) {
        psx_check_interrupts_at(cpu, 0x801A27C0u);
        goto b_801a27c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A26ECu);
    }
    goto b_801a26ec;

     b_801a26ec:
    /* if cmd[3] != 0 -> ret 0 else block_801A26FC. */
    if (psx_slice_block(cpu, 0x801A26ECu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26ECu);
    v0 = psx_cyc_load_byte(cpu, v1 + 3, 2, 0x8u);  /* 0x801A26EC: 0x90620003  mask=v1 */
    psx_icache_fetch(cpu, 0x801A26F0u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A26F0: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cmd3_ne_0_b = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A26F8: 0x00001021 */
    if (cmd3_ne_0_b) {
        psx_check_interrupts_at(cpu, 0x801A27C0u);
        goto b_801a27c0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A26FCu);
    }
    goto b_801a26fc;

     b_801a26fc:
    /* a0 = lhu(rec+236) + 8 + ((cmd[4]+3) & 0x1FC); rec[71]++; rec[236] = a0; if (rec[71] & 0xFF) < rec[234] -> block_801A26B8 (ret 0, keep waiting) else block_801A2734. */
    if (psx_slice_block(cpu, 0x801A26FCu, 14u, 0)) return;
    psx_icache_fetch(cpu, 0x801A26FCu);
    a0 = psx_cyc_load_half(cpu, s0 + 236, 4, 0x10000u);  /* 0x801A26FC: 0x960400EC  mask=s0 */
    psx_icache_fetch(cpu, 0x801A2700u);
    v1 = psx_cyc_load_byte(cpu, v1 + 4, 3, 0x8u);  /* 0x801A2700: 0x90630004  mask=v1 */
    v0 = psx_cyc_load_byte(cpu, s0 + 71, 2, 0x10000u);  /* 0x801A2704: 0x92020047  mask=s0 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 += 8;  /* 0x801A2708: 0x24840008 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 += 3;  /* 0x801A270C: 0x24630003 */
    psx_icache_fetch(cpu, 0x801A2710u);
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 &= 0x01FC;  /* 0x801A2710: 0x306301FC */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    a0 += v1;  /* 0x801A2714: 0x00832021 */
    v1 = psx_cyc_load_byte(cpu, s0 + 234, 3, 0x10000u);  /* 0x801A2718: 0x920300EA  mask=s0 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0++;  /* 0x801A271C: 0x24420001 */
    psx_icache_fetch(cpu, 0x801A2720u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 71, (uint8_t)v0);  /* 0x801A2720: 0xA2020047 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 &= 0x00FF;  /* 0x801A2724: 0x304200FF */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 = v0 < v1;  /* 0x801A2728: 0x0043102B */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int cnt_lt_f234 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2730u);
    psx_cyc_step(cpu, 0x10010u);  /* mask=a0|s0 */
    cpu->write_half(s0 + 236, (uint16_t)a0);  /* 0x801A2730: 0xA60400EC */
    if (cnt_lt_f234) {
        psx_check_interrupts_at(cpu, 0x801A26B8u);
        goto b_801a26b8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2734u);
    }
    goto b_801a2734;

     b_801a2734:
    /* jal cd_extent_len(rec); resume block_801A273C. */
    if (psx_slice_block(cpu, 0x801A2734u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2734u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A273Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x801A2738: 0x02002021 */
    psx_check_interrupts_at(cpu, 0x801A27D0u);
    cpu->pc = 0x801A27D0u; return;  /* CPS jal -> cd_extent_len (0x801A27D0) */

     b_801a273c:
    /* if extent_len v0 < 129 -> block_801A2770 else block_801A2748. */
    if (psx_slice_block(cpu, 0x801A273Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A273Cu);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = (int32_t)v0 < 129;  /* 0x801A273C: 0x28420081 */
    psx_icache_fetch(cpu, 0x801A2740u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    int extent_lt_129 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2744: 0x00000000 */
    if (extent_lt_129) {
        psx_check_interrupts_at(cpu, 0x801A2770u);
        goto b_801a2770;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2748u);
    }
    goto b_801a2748;

     b_801a2748:
    /* jalr *(*(u32*)0x801BE784) notify cell (a0 = rec); resume block_801A275C. */
    if (psx_slice_block(cpu, 0x801A2748u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2748u);
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A2748: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -6268, 2, 0x4u);  /* 0x801A274C: 0x8C42E784  mask=v0 */
    psx_icache_fetch(cpu, 0x801A2750u);
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2750: 0x00000000 */
    psx_cyc_step(cpu, 0x80000004u);  /* mask=v0|ra */
    uint32_t jt_801A2754 = v0;  /* latch indirect target before delay slot */
    ra = 0x801A275Cu;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x801A2758: 0x02002021 */
    psx_check_interrupts_at(cpu, jt_801A2754);
    cpu->pc = jt_801A2754; return;  /* CPS jalr */

     b_801a275c:
    /* rec[70] = 254, rec[73] = 2 -> block_801A26B8 (return 0). */
    if (psx_slice_block(cpu, 0x801A275Cu, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A275Cu);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 254;  /* 0x801A275C: 0x240200FE */
    psx_icache_fetch(cpu, 0x801A2760u);
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 70, (uint8_t)v0);  /* 0x801A2760: 0xA2020046 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x801A2764: 0x24020002 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 73, (uint8_t)v0);  /* 0x801A276C: 0xA2020049 */
    psx_check_interrupts_at(cpu, 0x801A26B8u);
    goto b_801a26b8;  /* j */
    goto b_801a2770;

     b_801a2770:
    /* v1 = lhu(rec+236), v0 = lhu(rec+238); if equal -> block_801A2794 else block_801A2784; v0 = 0. */
    if (psx_slice_block(cpu, 0x801A2770u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2770u);
    v1 = psx_cyc_load_half(cpu, s0 + 236, 3, 0x10000u);  /* 0x801A2770: 0x960300EC  mask=s0 */
    v0 = psx_cyc_load_half(cpu, s0 + 238, 2, 0x10000u);  /* 0x801A2774: 0x960200EE  mask=s0 */
    psx_cyc_step(cpu, 0x1u);  /* mask=0 */
    /* nop */  /* 0x801A2778: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    int f236_eq_f238 = (v0 == v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2780u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = zero;  /* 0x801A2780: 0x00001021 */
    if (f236_eq_f238) {
        psx_check_interrupts_at(cpu, 0x801A2794u);
        goto b_801a2794;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A2784u);
    }
    goto b_801a2784;

     b_801a2784:
    /* rec[238] = v1, rec[71] = 0, rec[236] = 0 -> return 0 via block_801A27C0. */
    if (psx_slice_block(cpu, 0x801A2784u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2784u);
    psx_cyc_step(cpu, 0x10008u);  /* mask=v1|s0 */
    cpu->write_half(s0 + 238, (uint16_t)v1);  /* 0x801A2784: 0xA60300EE */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_byte(s0 + 71, (uint8_t)zero);  /* 0x801A2788: 0xA2000047 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A2790u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 236, (uint16_t)zero);  /* 0x801A2790: 0xA60000EC */
    psx_check_interrupts_at(cpu, 0x801A27C0u);
    goto b_801a27c0;  /* j */
    goto b_801a2794;

     b_801a2794:
    /* a0 = rec, a1 = rec+99, v0 = 255; rec[238] = rec[235] = 0, rec[70] = 255 (delay); jal 0x801A2808 cd_cmd_rec_arm_extent; resume block_801A27B0. */
    if (psx_slice_block(cpu, 0x801A2794u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A2794u);
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    a0 = s0;  /* 0x801A2794: 0x02002021 */
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 255;  /* 0x801A2798: 0x240200FF */
    psx_cyc_step(cpu, 0x10020u);  /* mask=a1|s0 */
    a1 = s0 + 99;  /* 0x801A279C: 0x26050063 */
    psx_icache_fetch(cpu, 0x801A27A0u);
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_half(s0 + 238, (uint16_t)zero);  /* 0x801A27A0: 0xA60000EE */
    psx_cyc_step(cpu, 0x10001u);  /* mask=s0 */
    cpu->write_byte(s0 + 235, (uint8_t)zero);  /* 0x801A27A4: 0xA20000EB */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801A27B0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 70, (uint8_t)v0);  /* 0x801A27AC: 0xA2020046 */
    psx_check_interrupts_at(cpu, 0x801A2808u);
    cpu->pc = 0x801A2808u; return;  /* CPS jal -> 0x801A2808 */

     b_801a27b0:
    /* rec[70] = 2 -> block_801A26B8 (return 0). */
    if (psx_slice_block(cpu, 0x801A27B0u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A27B0u);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 2;  /* 0x801A27B0: 0x24020002 */
    psx_cyc_step(cpu, 0x0u);  /* mask=0 */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);  /* mask=v0|s0 */
    cpu->write_byte(s0 + 70, (uint8_t)v0);  /* 0x801A27B8: 0xA2020046 */
    psx_check_interrupts_at(cpu, 0x801A26B8u);
    goto b_801a26b8;  /* j */
    goto b_801a27bc;

     b_801a27bc:
    /* v0 = 1 -> fall through to epilogue (return 1). */
    if (psx_slice_block(cpu, 0x801A27BCu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x801A27BCu);
    psx_cyc_step(cpu, 0x5u);  /* mask=v0 */
    v0 = 1;  /* 0x801A27BC: 0x24020001 */
    /* fall through to block_801A27C0 */
    goto b_801a27c0;

     b_801a27c0:
    /* Epilogue: restore ra/s0, sp += 24, jr ra. */
    if (psx_slice_block(cpu, 0x801A27C0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A27C0u);
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801A27C0: 0x8FBF0014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A27C4: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801A27C8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801A27CC: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801A27C8);
    cpu->pc = jt_801A27C8; return;  /* CPS: jr $ra */
}


/* ======== op_deref14_gate_hadd_inv (guest 0x801AD788 / cont 0x801AD7A0) ========
 * Inverted-polarity sibling of op_deref14_gate_hadd (0x801AD7CC): reads
 * v = *(u32*)(*(gp+0x4c)+0x14); bltz v CPS-splits to 0x801AD7B8
 * (op_dword_add4_ret_b tail) else stores sext16(lhu(a0)) + *(gp+0x50)
 * into *a1 and returns the sum. 48B/2blk; continuation 0x801AD7A0 via
 * clean_cps.map. Timing-faithful port of br2eu_func_801AD788 minus
 * debug/cosim/PGXP instrumentation. */
void op_deref14_gate_hadd_inv(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x801AD7A0u: goto block_801AD7A0;
            default: break;
        }
    }
    /* Address: 0x801AD788, Size: 48 bytes, Blocks: 2 */

block_801AD788:
    if (psx_slice_block(cpu, 0x801AD788u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AD788u);
    v0 = psx_cyc_load_word(cpu, gp + 76, 2, 0x10000000u);  /* 0x801AD788: 0x8F82004C  mask=gp */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AD78C: 0x00000000 */
    psx_icache_fetch(cpu, 0x801AD790u);
    v0 = psx_cyc_load_word(cpu, v0 + 20, 2, 0x4u);  /* 0x801AD790: 0x8C420014  mask=v0 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AD794: 0x00000000 */
    psx_cyc_step(cpu, 0x4u);  /* mask=v0 */
    int cond_801AD798 = ((int32_t)v0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AD79C: 0x00000000 */
    if (cond_801AD798) {
        psx_check_interrupts_at(cpu, 0x801AD7B8u);
        cpu->pc = 0x801AD7B8u; return;  /* CPS taken: split */
    } else {
        psx_check_interrupts_at(cpu, 0x801AD7A0u);
    }

block_801AD7A0:
    if (psx_slice_block(cpu, 0x801AD7A0u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801AD7A0u);
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, a0, 2, 0x10u);  /* 0x801AD7A0: 0x84820000  mask=a0 */
    v1 = psx_cyc_load_word(cpu, gp + 80, 3, 0x10000000u);  /* 0x801AD7A4: 0x8F830050  mask=gp */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AD7A8: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    v0 += v1;  /* 0x801AD7AC: 0x00431021 */
    psx_icache_fetch(cpu, 0x801AD7B0u);
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AD7B0 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x24u);  /* mask=v0|a1 */
    cpu->write_word(a1, v0);  /* 0x801AD7B4: 0xACA20000 */
    psx_check_interrupts_at(cpu, jt_801AD7B0);
    cpu->pc = jt_801AD7B0; return;  /* CPS: jr $ra */
}


/* ======== op_tblwalk_store (guest 0x801AE96C / cont 0x801AE988) ========
 * Op-handler: saves s0/ra, a0 = *a1, jal noop_c(0x801AD284) to fetch the
 * task-payload record pointer into v0; continuation 0x801AE988 walks the
 * gp+0x4c -> +8 table twice (lh(s0+4)/lh(s0+6) index pair, then
 * lh(s0+2)<<2 + v0) and stores v1 at the computed address. 92B/2blk;
 * continuation 0x801AE988 via clean_cps.map. Timing-faithful port of
 * br2eu_func_801AE96C minus debug/cosim/PGXP instrumentation. */
void op_tblwalk_store(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x801AE988u: goto block_801AE988;
            default: break;
        }
    }
    /* Address: 0x801AE96C, Size: 92 bytes, Blocks: 2 */

block_801AE96C:
    if (psx_slice_block(cpu, 0x801AE96Cu, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801AE96Cu);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801AE96C: 0x27BDFFE8 */
    psx_icache_fetch(cpu, 0x801AE970u);
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x801AE970: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x801AE974: 0x00808021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 20, ra);  /* 0x801AE978: 0xAFBF0014 */
    a0 = psx_cyc_load_word(cpu, a1, 4, 0x20u);  /* 0x801AE97C: 0x8CA40000  mask=a1 */
    psx_icache_fetch(cpu, 0x801AE980u);
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AE988u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AE984: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD284u);
    cpu->pc = 0x801AD284u; return;  /* CPS jal -> noop_c (0x801AD284) */

block_801AE988:
    if (psx_slice_block(cpu, 0x801AE988u, 16u, 0)) return;
    psx_icache_fetch(cpu, 0x801AE988u);
    v1 = psx_cyc_load_word(cpu, gp + 76, 3, 0x10000000u);  /* 0x801AE988: 0x8F83004C  mask=gp */
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 4, 0x10000u);  /* 0x801AE98C: 0x86040004  mask=s0 */
    psx_icache_fetch(cpu, 0x801AE990u);
    a1 = psx_cyc_load_word(cpu, v1 + 8, 5, 0x8u);  /* 0x801AE990: 0x8C650008  mask=v1 */
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 6, 3, 0x10000u);  /* 0x801AE994: 0x86030006  mask=s0 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a1 += a0;  /* 0x801AE998: 0x00A42821 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 2;  /* 0x801AE99C: 0x00031880 */
    psx_icache_fetch(cpu, 0x801AE9A0u);
    psx_cyc_step(cpu, 0x28u);  /* mask=v1|a1 */
    v1 += a1;  /* 0x801AE9A0: 0x00651821 */
    a0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 4, 0x10000u);  /* 0x801AE9A4: 0x86040002  mask=s0 */
    v1 = psx_cyc_load_word(cpu, v1, 3, 0x8u);  /* 0x801AE9A8: 0x8C630000  mask=v1 */
    psx_cyc_step(cpu, 0x10u);  /* mask=a0 */
    a0 <<= 2;  /* 0x801AE9AC: 0x00042080 */
    psx_icache_fetch(cpu, 0x801AE9B0u);
    psx_cyc_step(cpu, 0x14u);  /* mask=v0|a0 */
    a0 += v0;  /* 0x801AE9B0: 0x00822021 */
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    cpu->write_word(a0, v1);  /* 0x801AE9B4: 0xAC830000 */
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801AE9B8: 0x8FBF0014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801AE9BC: 0x8FB00010  mask=sp */
    psx_icache_fetch(cpu, 0x801AE9C0u);
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AE9C0 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801AE9C4: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801AE9C0);
    cpu->pc = jt_801AE9C0; return;  /* CPS: jr $ra */
}


/* ======== op_tblwalk_store_b (guest 0x801AE9C8 / cont 0x801AE9E4) ========
 * Same prologue/jal-noop_c shape as op_tblwalk_store; continuation
 * 0x801AE9E4 uses the lh(s0+2)/lh(s0+4) index pair against the gp+0x4c
 * -> +8 table and stores the fetched word at v0+4. 88B/2blk;
 * continuation 0x801AE9E4 via clean_cps.map. Timing-faithful port of
 * br2eu_func_801AE9C8 minus debug/cosim/PGXP instrumentation. */
void op_tblwalk_store_b(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x801AE9E4u: goto block_801AE9E4;
            default: break;
        }
    }
    /* Address: 0x801AE9C8, Size: 88 bytes, Blocks: 2 */

block_801AE9C8:
    if (psx_slice_block(cpu, 0x801AE9C8u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801AE9C8u);
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp -= 24;  /* 0x801AE9C8: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0x20010000u);  /* mask=s0|sp */
    cpu->write_word(sp + 16, s0);  /* 0x801AE9CC: 0xAFB00010 */
    psx_icache_fetch(cpu, 0x801AE9D0u);
    psx_cyc_step(cpu, 0x10011u);  /* mask=a0|s0 */
    s0 = a0;  /* 0x801AE9D0: 0x00808021 */
    psx_cyc_step(cpu, 0xA0000000u);  /* mask=sp|ra */
    cpu->write_word(sp + 20, ra);  /* 0x801AE9D4: 0xAFBF0014 */
    a0 = psx_cyc_load_word(cpu, a1, 4, 0x20u);  /* 0x801AE9D8: 0x8CA40000  mask=a1 */
    psx_cyc_step(cpu, 0x80000000u);  /* mask=ra */
    ra = 0x801AE9E4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801AE9E0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AE9E0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801AD284u);
    cpu->pc = 0x801AD284u; return;  /* CPS jal -> noop_c (0x801AD284) */

block_801AE9E4:
    if (psx_slice_block(cpu, 0x801AE9E4u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x801AE9E4u);
    v1 = psx_cyc_load_word(cpu, gp + 76, 3, 0x10000000u);  /* 0x801AE9E4: 0x8F83004C  mask=gp */
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 2, 5, 0x10000u);  /* 0x801AE9E8: 0x86050002  mask=s0 */
    a0 = psx_cyc_load_word(cpu, v1 + 8, 4, 0x8u);  /* 0x801AE9EC: 0x8C640008  mask=v1 */
    psx_icache_fetch(cpu, 0x801AE9F0u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s0 + 4, 3, 0x10000u);  /* 0x801AE9F0: 0x86030004  mask=s0 */
    psx_cyc_step(cpu, 0x30u);  /* mask=a0|a1 */
    a0 += a1;  /* 0x801AE9F4: 0x00852021 */
    a0 = psx_cyc_load_word(cpu, a0, 4, 0x10u);  /* 0x801AE9F8: 0x8C840000  mask=a0 */
    psx_cyc_step(cpu, 0x8u);  /* mask=v1 */
    v1 <<= 2;  /* 0x801AE9FC: 0x00031880 */
    psx_icache_fetch(cpu, 0x801AEA00u);
    psx_cyc_step(cpu, 0x18u);  /* mask=v1|a0 */
    v1 += a0;  /* 0x801AEA00: 0x00641821 */
    v1 = psx_cyc_load_word(cpu, v1, 3, 0x8u);  /* 0x801AEA04: 0x8C630000  mask=v1 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801AEA08: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);  /* mask=v0|v1 */
    cpu->write_word(v0 + 4, v1);  /* 0x801AEA0C: 0xAC430004 */
    psx_icache_fetch(cpu, 0x801AEA10u);
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801AEA10: 0x8FBF0014  mask=sp */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801AEA14: 0x8FB00010  mask=sp */
    psx_cyc_step(cpu, 0x80000001u);  /* mask=ra */
    uint32_t jt_801AEA18 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);  /* mask=sp */
    sp += 24;  /* 0x801AEA1C: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801AEA18);
    cpu->pc = jt_801AEA18; return;  /* CPS: jr $ra */
}


/* ======== cd_read_issue_cps (guest 0x8018D150) ========
 * Timing-faithful clean CPS port of cpst_8018d150 (br2eu_func_8018D150
 * cd_read_issue) — verbatim cpst_ transliteration relocated from
 * game/cd_irq_probe.c: every psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at hook kept; cpu->pc
 * resume-switch and CPS jal tail-dispatch contract preserved.
 * Retry-poll loops on cd_mode_flag_set(2,..) and
 * cd_read_setup_cps(..,128) must keep their CPS yields so IRQs are
 * serviced between attempts. clean_cps.map routes entry + all 6
 * continuation addrs here. */
void cd_read_issue_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8018D150, Size: 108 bytes, Blocks: 7 */
  if (cpu->pc == 0x8018D180u) { cpu->pc = 0; goto b_8018d180; }
  if (cpu->pc == 0x8018D198u) { cpu->pc = 0; goto b_8018d198; }
  if (cpu->pc == 0x8018D174u) { cpu->pc = 0; goto b_8018d174; }
  if (cpu->pc == 0x8018D188u) { cpu->pc = 0; goto b_8018d188; }
  if (cpu->pc == 0x8018D18Cu) { cpu->pc = 0; goto b_8018d18c; }
  if (cpu->pc == 0x8018D1A0u) { cpu->pc = 0; goto b_8018d1a0; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x8018D150u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D150u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 32;  /* 0x8018D150: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 20, s1);  /* 0x8018D154: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20011u);
    s1 = a0;  /* 0x8018D158: 0x00808821 */
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 24, s2);  /* 0x8018D15C: 0xAFB20018 */
    psx_icache_fetch(cpu, 0x8018D160u);
    psx_cyc_step(cpu, 0x40021u);
    s2 = a1;  /* 0x8018D160: 0x00A09021 */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x8018D164: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10041u);
    s0 = a2;  /* 0x8018D168: 0x00C08021 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 28, ra);  /* 0x8018D16C: 0xAFBF001C */
    psx_icache_fetch(cpu, 0x8018D170u);
    psx_cyc_step(cpu, 0x11u);
    a0 = 2;  /* 0x8018D170: 0x24040002 */
    /* fall through to block_8018D174 */
    goto b_8018d174;

     b_8018d174:
    if (psx_slice_block(cpu, 0x8018D174u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D174u);
    psx_cyc_step(cpu, 0x20021u);
    a1 = s1;  /* 0x8018D174: 0x02202821 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D180u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x41u);
    a2 = zero;  /* 0x8018D17C: 0x00003021 */
    psx_check_interrupts_at(cpu, 0x80195D8Cu);
    cpu->pc = 0x80195D8Cu; return;  /* CPS jal -> cd_mode_flag_set (0x80195D8C) */

     b_8018d180:
    if (psx_slice_block(cpu, 0x8018D180u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D180u);
    psx_cyc_step(cpu, 0x5u);
    int mode_set_ok = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);
    a0 = 2;  /* 0x8018D184: 0x24040002 */
    if (mode_set_ok) {
        psx_check_interrupts_at(cpu, 0x8018D174u);
        goto b_8018d174;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D188u);
    }
    goto b_8018d188;

     b_8018d188:
    if (psx_slice_block(cpu, 0x8018D188u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D188u);
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x8018D188: 0x02002021 */
    /* fall through to block_8018D18C */
    goto b_8018d18c;

     b_8018d18c:
    if (psx_slice_block(cpu, 0x8018D18Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D18Cu);
    psx_cyc_step(cpu, 0x40021u);
    a1 = s2;  /* 0x8018D18C: 0x02402821 */
    psx_icache_fetch(cpu, 0x8018D190u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D198u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x41u);
    a2 = 128;  /* 0x8018D194: 0x24060080 */
    psx_check_interrupts_at(cpu, 0x80198C90u);
    cpu->pc = 0x80198C90u; return;  /* CPS jal -> cd_read_setup_cps (0x80198C90) */

     b_8018d198:
    if (psx_slice_block(cpu, 0x8018D198u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D198u);
    psx_cyc_step(cpu, 0x5u);
    int setup_ok = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x8018D19C: 0x02002021 */
    if (setup_ok) {
        psx_check_interrupts_at(cpu, 0x8018D18Cu);
        goto b_8018d18c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D1A0u);
    }
    goto b_8018d1a0;

     b_8018d1a0:
    if (psx_slice_block(cpu, 0x8018D1A0u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D1A0u);
    psx_cyc_step(cpu, 0x10005u);
    v0 = s0;  /* 0x8018D1A0: 0x02001021 */
    ra = psx_cyc_load_word(cpu, sp + 28, 31, 0x20000000u);  /* 0x8018D1A4: 0x8FBF001C */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x8018D1A8: 0x8FB20018 */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x8018D1AC: 0x8FB10014 */
    psx_icache_fetch(cpu, 0x8018D1B0u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8018D1B0: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8018D1B4 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 32;  /* 0x8018D1B8: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_8018D1B4);
    cpu->pc = jt_8018D1B4; return;  /* CPS: jr $ra */
}

/* ======== cd_file_load_sm_cps (guest 0x8018CFDC) ========
 * Timing-faithful clean CPS port of cpst_8018cfdc (br2eu_func_8018CFDC
 * cd_file_load_sm) — verbatim cpst_ transliteration relocated from
 * game/cd_irq_probe.c: every psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at hook kept; cpu->pc
 * resume-switch and CPS jal tail-dispatch contract preserved.
 * File-load state machine; suspends on every jal (mc_init_reset /
 * cd_init_session / cd_mode_flag_set / cd_read_poll_cps /
 * cd_read_issue_cps) so IRQs stay serviced. clean_cps.map routes
 * entry + all 24 continuation addrs here. */
void cd_file_load_sm_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8018CFDC, Size: 372 bytes, Blocks: 25 */
  if (cpu->pc == 0x8018D020u) { cpu->pc = 0; goto b_8018d020; }
  if (cpu->pc == 0x8018D028u) { cpu->pc = 0; goto b_8018d028; }
  if (cpu->pc == 0x8018D040u) { cpu->pc = 0; goto b_8018d040; }
  if (cpu->pc == 0x8018D0CCu) { cpu->pc = 0; goto b_8018d0cc; }
  if (cpu->pc == 0x8018D0F4u) { cpu->pc = 0; goto b_8018d0f4; }
  if (cpu->pc == 0x8018D118u) { cpu->pc = 0; goto b_8018d118; }
  if (cpu->pc == 0x8018D018u) { cpu->pc = 0; goto b_8018d018; }
  if (cpu->pc == 0x8018D054u) { cpu->pc = 0; goto b_8018d054; }
  if (cpu->pc == 0x8018D064u) { cpu->pc = 0; goto b_8018d064; }
  if (cpu->pc == 0x8018D068u) { cpu->pc = 0; goto b_8018d068; }
  if (cpu->pc == 0x8018D074u) { cpu->pc = 0; goto b_8018d074; }
  if (cpu->pc == 0x8018D084u) { cpu->pc = 0; goto b_8018d084; }
  if (cpu->pc == 0x8018D08Cu) { cpu->pc = 0; goto b_8018d08c; }
  if (cpu->pc == 0x8018D09Cu) { cpu->pc = 0; goto b_8018d09c; }
  if (cpu->pc == 0x8018D0A4u) { cpu->pc = 0; goto b_8018d0a4; }
  if (cpu->pc == 0x8018D0BCu) { cpu->pc = 0; goto b_8018d0bc; }
  if (cpu->pc == 0x8018D0D8u) { cpu->pc = 0; goto b_8018d0d8; }
  if (cpu->pc == 0x8018D0E4u) { cpu->pc = 0; goto b_8018d0e4; }
  if (cpu->pc == 0x8018D0ECu) { cpu->pc = 0; goto b_8018d0ec; }
  if (cpu->pc == 0x8018D104u) { cpu->pc = 0; goto b_8018d104; }
  if (cpu->pc == 0x8018D10Cu) { cpu->pc = 0; goto b_8018d10c; }
  if (cpu->pc == 0x8018D120u) { cpu->pc = 0; goto b_8018d120; }
  if (cpu->pc == 0x8018D12Cu) { cpu->pc = 0; goto b_8018d12c; }
  if (cpu->pc == 0x8018D130u) { cpu->pc = 0; goto b_8018d130; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x8018CFDCu, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x8018CFDCu);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 48;  /* 0x8018CFDC: 0x27BDFFD0 */
    psx_icache_fetch(cpu, 0x8018CFE0u);
    psx_cyc_step(cpu, 0x20100000u);
    cpu->write_word(sp + 40, s4);  /* 0x8018CFE0: 0xAFB40028 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801B0000u;  /* 0x801B0000 */  /* 0x8018CFE4: 0x3C03801B */
    psx_cyc_step(cpu, 0x8u);
    v1 += 23444;  /* 0x8018CFE8: 0x24635B94 */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 << 3;  /* 0x8018CFEC: 0x000410C0 */
    psx_icache_fetch(cpu, 0x8018CFF0u);
    psx_cyc_step(cpu, 0xCu);
    v0 += v1;  /* 0x8018CFF0: 0x00431021 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 44, ra);  /* 0x8018CFF4: 0xAFBF002C */
    psx_cyc_step(cpu, 0x20080000u);
    cpu->write_word(sp + 36, s3);  /* 0x8018CFF8: 0xAFB30024 */
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 32, s2);  /* 0x8018CFFC: 0xAFB20020 */
    psx_icache_fetch(cpu, 0x8018D000u);
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 28, s1);  /* 0x8018D000: 0xAFB1001C */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 24, s0);  /* 0x8018D004: 0xAFB00018 */
    s1 = psx_cyc_load_word(cpu, v0, 17, 0x4u);  /* 0x8018D008: 0x8C510000 */
    s3 = psx_cyc_load_word(cpu, v0 + 4, 19, 0x4u);  /* 0x8018D00C: 0x8C530004 */
    psx_icache_fetch(cpu, 0x8018D010u);
    psx_cyc_step(cpu, 0x10u);
    int a0_ge_0 = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x100021u);
    s4 = a1;  /* 0x8018D014: 0x00A0A021 */
    if (a0_ge_0) {
        psx_check_interrupts_at(cpu, 0x8018D074u);
        goto b_8018d074;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D018u);
    }
    goto b_8018d018;

     b_8018d018:
    if (psx_slice_block(cpu, 0x8018D018u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D018u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D020u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018D01C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80157368u);
    cpu->pc = 0x80157368u; return;  /* CPS jal -> mc_init_reset (0x80157368) */

     b_8018d020:
    if (psx_slice_block(cpu, 0x8018D020u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D020u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D028u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018D024: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80198AF0u);
    cpu->pc = 0x80198AF0u; return;  /* CPS jal -> cd_init_session (0x80198AF0) */

     b_8018d028:
    if (psx_slice_block(cpu, 0x8018D028u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D028u);
    psx_cyc_step(cpu, 0x11u);
    a0 = 14;  /* 0x8018D028: 0x2404000E */
    psx_cyc_step(cpu, 0x20000020u);
    a1 = sp + 16;  /* 0x8018D02C: 0x27A50010 */
    psx_icache_fetch(cpu, 0x8018D030u);
    psx_cyc_step(cpu, 0x41u);
    a2 = zero;  /* 0x8018D030: 0x00003021 */
    psx_cyc_step(cpu, 0x5u);
    v0 = 128;  /* 0x8018D034: 0x24020080 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D040u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000004u);
    cpu->write_byte(sp + 16, (uint8_t)v0);  /* 0x8018D03C: 0xA3A20010 */
    psx_check_interrupts_at(cpu, 0x80195D8Cu);
    cpu->pc = 0x80195D8Cu; return;  /* CPS jal -> cd_mode_flag_set (0x80195D8C) */

     b_8018d040:
    if (psx_slice_block(cpu, 0x8018D040u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D040u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8018D040: 0x3C02801C */
    v0 = psx_cyc_load_byte(cpu, v0 + 17792, 2, 0x4u);  /* 0x8018D044: 0x90424580 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018D048: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);
    int flag4580_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D050u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801F0000u;  /* 0x801F0000 */  /* 0x8018D050: 0x3C02801F */
    if (flag4580_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018D064u);
        goto b_8018d064;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D054u);
    }
    goto b_8018d054;

     b_8018d054:
    if (psx_slice_block(cpu, 0x8018D054u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D054u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801F0000u;  /* 0x801F0000 */  /* 0x8018D054: 0x3C03801F */
    psx_cyc_step(cpu, 0x5u);
    v0 = 3;  /* 0x8018D058: 0x24020003 */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D060u);
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1 + 26840, v0);  /* 0x8018D060: 0xAC6268D8 */
    psx_check_interrupts_at(cpu, 0x8018D068u);
    goto b_8018d068;  /* j */

     b_8018d064:
    if (psx_slice_block(cpu, 0x8018D064u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D064u);
    psx_cyc_step(cpu, 0x5u);
    cpu->write_word(v0 + 26840, zero);  /* 0x8018D064: 0xAC4068D8 */
    /* fall through to block_8018D068 */
    goto b_8018d068;

     b_8018d068:
    if (psx_slice_block(cpu, 0x8018D068u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D068u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801B0000u;  /* 0x801B0000 */  /* 0x8018D068: 0x3C02801B */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D070u);
    psx_cyc_step(cpu, 0x5u);
    cpu->write_word(v0 + 21996, zero);  /* 0x8018D070: 0xAC4055EC */
    psx_check_interrupts_at(cpu, 0x8018D12Cu);
    goto b_8018d12c;  /* j */

     b_8018d074:
    if (psx_slice_block(cpu, 0x8018D074u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D074u);
    v0 = psx_cyc_load_word(cpu, s1, 2, 0x20000u);  /* 0x8018D074: 0x8E220000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018D078: 0x00000000 */
    psx_cyc_step(cpu, 0x5u);
    int hdr_word_ne_0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D080u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801F0000u;  /* 0x801F0000 */  /* 0x8018D080: 0x3C03801F */
    if (hdr_word_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018D08Cu);
        goto b_8018d08c;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D084u);
    }
    goto b_8018d084;

     b_8018d084:
    if (psx_slice_block(cpu, 0x8018D084u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D084u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x8018D088: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x8018D130u);
    goto b_8018d130;  /* j */

     b_8018d08c:
    if (psx_slice_block(cpu, 0x8018D08Cu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D08Cu);
    s0 = psx_cyc_load_word(cpu, v1 + 26840, 16, 0x8u);  /* 0x8018D08C: 0x8C7068D8 */
    psx_icache_fetch(cpu, 0x8018D090u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8018D090: 0x00000000 */
    psx_cyc_step(cpu, 0x10001u);
    int ptr_is_0 = (s0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10004u);
    v0 = s0 + -1;  /* 0x8018D098: 0x2602FFFF */
    if (ptr_is_0) {
        psx_check_interrupts_at(cpu, 0x8018D0A4u);
        goto b_8018d0a4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D09Cu);
    }
    goto b_8018d09c;

     b_8018d09c:
    if (psx_slice_block(cpu, 0x8018D09Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D09Cu);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D0A0u);
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1 + 26840, v0);  /* 0x8018D0A0: 0xAC6268D8 */
    psx_check_interrupts_at(cpu, 0x8018D12Cu);
    goto b_8018d12c;  /* j */

     b_8018d0a4:
    if (psx_slice_block(cpu, 0x8018D0A4u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0A4u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x8018D0A4: 0x3C03801C */
    psx_cyc_step(cpu, 0x40000u);
    s2 = 0x801B0000u;  /* 0x801B0000 */  /* 0x8018D0A8: 0x3C12801B */
    a0 = psx_cyc_load_word(cpu, s2 + 21996, 4, 0x40000u);  /* 0x8018D0AC: 0x8E4455EC */
    psx_icache_fetch(cpu, 0x8018D0B0u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018D0B0: 0x24020001 */
    psx_cyc_step(cpu, 0x11u);
    int chan55ec_ne_0 = (a0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_byte(v1 + 17792, (uint8_t)v0);  /* 0x8018D0B8: 0xA0624580 */
    if (chan55ec_ne_0) {
        psx_check_interrupts_at(cpu, 0x8018D0D8u);
        goto b_8018d0d8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D0BCu);
    }
    goto b_8018d0bc;

     b_8018d0bc:
    if (psx_slice_block(cpu, 0x8018D0BCu, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0BCu);
    psx_cyc_step(cpu, 0x20011u);
    a0 = s1;  /* 0x8018D0BC: 0x02202021 */
    psx_icache_fetch(cpu, 0x8018D0C0u);
    psx_cyc_step(cpu, 0x100021u);
    a1 = s4;  /* 0x8018D0C0: 0x02802821 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D0CCu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80041u);
    a2 = s3;  /* 0x8018D0C8: 0x02603021 */
    psx_check_interrupts_at(cpu, 0x8018D150u);
    cpu->pc = 0x8018D150u; return;  /* CPS jal -> 0x8018D150 */

     b_8018d0cc:
    if (psx_slice_block(cpu, 0x8018D0CCu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0CCu);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018D0CC: 0x24020001 */
    psx_icache_fetch(cpu, 0x8018D0D0u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40004u);
    cpu->write_word(s2 + 21996, v0);  /* 0x8018D0D4: 0xAE4255EC */
    psx_check_interrupts_at(cpu, 0x8018D12Cu);
    goto b_8018d12c;  /* j */

     b_8018d0d8:
    if (psx_slice_block(cpu, 0x8018D0D8u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0D8u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 2;  /* 0x8018D0D8: 0x24020002 */
    psx_cyc_step(cpu, 0x14u);
    int val_ne_2 = (a0 != v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D0E0u);
    psx_cyc_step(cpu, 0x11u);
    a0 = 1;  /* 0x8018D0E0: 0x24040001 */
    if (val_ne_2) {
        psx_check_interrupts_at(cpu, 0x8018D0ECu);
        goto b_8018d0ec;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D0E4u);
    }
    goto b_8018d0e4;

     b_8018d0e4:
    if (psx_slice_block(cpu, 0x8018D0E4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0E4u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018D0E8: 0x24020001 */
    psx_check_interrupts_at(cpu, 0x8018D130u);
    goto b_8018d130;  /* j */

     b_8018d0ec:
    if (psx_slice_block(cpu, 0x8018D0ECu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0ECu);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D0F4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D0F0u);
    psx_cyc_step(cpu, 0x21u);
    a1 = zero;  /* 0x8018D0F0: 0x00002821 */
    psx_check_interrupts_at(cpu, 0x80198E2Cu);
    cpu->pc = 0x80198E2Cu; return;  /* CPS jal -> cd_read_poll_cps (0x80198E2C) */

     b_8018d0f4:
    if (psx_slice_block(cpu, 0x8018D0F4u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D0F4u);
    psx_cyc_step(cpu, 0xDu);
    v1 = v0;  /* 0x8018D0F4: 0x00401821 */
    psx_cyc_step(cpu, 0x1000Cu);
    v0 = (int32_t)s0 < (int32_t)v1;  /* 0x8018D0F8: 0x0203102A */
    psx_cyc_step(cpu, 0x5u);
    int poll_busy = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8018D100u);
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x8018D100: 0x00001021 */
    if (poll_busy) {
        psx_check_interrupts_at(cpu, 0x8018D130u);
        goto b_8018d130;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D104u);
    }
    goto b_8018d104;

     b_8018d104:
    if (psx_slice_block(cpu, 0x8018D104u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D104u);
    psx_cyc_step(cpu, 0x8u);
    int rc_ge_0 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20011u);
    a0 = s1;  /* 0x8018D108: 0x02202021 */
    if (rc_ge_0) {
        psx_check_interrupts_at(cpu, 0x8018D120u);
        goto b_8018d120;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8018D10Cu);
    }
    goto b_8018d10c;

     b_8018d10c:
    if (psx_slice_block(cpu, 0x8018D10Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D10Cu);
    psx_cyc_step(cpu, 0x100021u);
    a1 = s4;  /* 0x8018D10C: 0x02802821 */
    psx_icache_fetch(cpu, 0x8018D110u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8018D118u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80041u);
    a2 = s3;  /* 0x8018D114: 0x02603021 */
    psx_check_interrupts_at(cpu, 0x8018D150u);
    cpu->pc = 0x8018D150u; return;  /* CPS jal -> 0x8018D150 */

     b_8018d118:
    if (psx_slice_block(cpu, 0x8018D118u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D118u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x8018D11C: 0x00001021 */
    psx_check_interrupts_at(cpu, 0x8018D130u);
    goto b_8018d130;  /* j */

     b_8018d120:
    if (psx_slice_block(cpu, 0x8018D120u, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D120u);
    psx_cyc_step(cpu, 0x40001u);
    cpu->write_word(s2 + 21996, zero);  /* 0x8018D120: 0xAE4055EC */
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8018D128: 0x24020001 */
    psx_check_interrupts_at(cpu, 0x8018D130u);
    goto b_8018d130;  /* j */

     b_8018d12c:
    if (psx_slice_block(cpu, 0x8018D12Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D12Cu);
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x8018D12C: 0x00001021 */
    /* fall through to block_8018D130 */
    goto b_8018d130;

     b_8018d130:
    if (psx_slice_block(cpu, 0x8018D130u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x8018D130u);
    ra = psx_cyc_load_word(cpu, sp + 44, 31, 0x20000000u);  /* 0x8018D130: 0x8FBF002C */
    s4 = psx_cyc_load_word(cpu, sp + 40, 20, 0x20000000u);  /* 0x8018D134: 0x8FB40028 */
    s3 = psx_cyc_load_word(cpu, sp + 36, 19, 0x20000000u);  /* 0x8018D138: 0x8FB30024 */
    s2 = psx_cyc_load_word(cpu, sp + 32, 18, 0x20000000u);  /* 0x8018D13C: 0x8FB20020 */
    psx_icache_fetch(cpu, 0x8018D140u);
    s1 = psx_cyc_load_word(cpu, sp + 28, 17, 0x20000000u);  /* 0x8018D140: 0x8FB1001C */
    s0 = psx_cyc_load_word(cpu, sp + 24, 16, 0x20000000u);  /* 0x8018D144: 0x8FB00018 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8018D148 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 48;  /* 0x8018D14C: 0x27BD0030 */
    psx_check_interrupts_at(cpu, jt_8018D148);
    cpu->pc = jt_8018D148; return;  /* CPS: jr $ra */
}

/* ======== cd_cmd_sequence_cps (guest 0x8019A00C) ========
 * Timing-faithful clean CPS port of cpst_8019a00c (br2eu_func_8019A00C
 * cd_cmd_sequence) — verbatim cpst_ transliteration relocated from
 * game/cd_irq_probe.c: every psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at hook kept; cpu->pc
 * resume-switch and CPS jal tail-dispatch contract preserved.
 * CD command sequence under cpu_critical_enter/exit chaining into
 * cd_kobj_init_a/b. clean_cps.map routes entry + all 7 continuation
 * addrs here. */
void cd_cmd_sequence_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019A00C, Size: 144 bytes, Blocks: 8 */
  if (cpu->pc == 0x8019A038u) { cpu->pc = 0; goto b_8019a038; }
  if (cpu->pc == 0x8019A040u) { cpu->pc = 0; goto b_8019a040; }
  if (cpu->pc == 0x8019A048u) { cpu->pc = 0; goto b_8019a048; }
  if (cpu->pc == 0x8019A050u) { cpu->pc = 0; goto b_8019a050; }
  if (cpu->pc == 0x8019A058u) { cpu->pc = 0; goto b_8019a058; }
  if (cpu->pc == 0x8019A060u) { cpu->pc = 0; goto b_8019a060; }
  if (cpu->pc == 0x8019A074u) { cpu->pc = 0; goto b_8019a074; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x8019A00Cu, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A00Cu);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 40;  /* 0x8019A00C: 0x27BDFFD8 */
    psx_icache_fetch(cpu, 0x8019A010u);
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x8019A010: 0xAFB00010 */
    psx_cyc_step(cpu, 0x10011u);
    s0 = a0;  /* 0x8019A014: 0x00808021 */
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 20, s1);  /* 0x8019A018: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20021u);
    s1 = a1;  /* 0x8019A01C: 0x00A08821 */
    psx_icache_fetch(cpu, 0x8019A020u);
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 24, s2);  /* 0x8019A020: 0xAFB20018 */
    psx_cyc_step(cpu, 0x40041u);
    s2 = a2;  /* 0x8019A024: 0x00C09021 */
    psx_cyc_step(cpu, 0x20080000u);
    cpu->write_word(sp + 28, s3);  /* 0x8019A028: 0xAFB3001C */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 32, ra);  /* 0x8019A02C: 0xAFBF0020 */
    psx_icache_fetch(cpu, 0x8019A030u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A038u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x80081u);
    s3 = a3;  /* 0x8019A034: 0x00E09821 */
    psx_check_interrupts_at(cpu, 0x8019A3F0u);
    cpu->pc = 0x8019A3F0u; return;  /* CPS jal -> 0x8019A3F0 */

     b_8019a038:
    if (psx_slice_block(cpu, 0x8019A038u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A038u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A040u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A03C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

     b_8019a040:
    if (psx_slice_block(cpu, 0x8019A040u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A040u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A048u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A044: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A378u);
    cpu->pc = 0x8019A378u; return;  /* CPS jal -> 0x8019A378 */

     b_8019a048:
    if (psx_slice_block(cpu, 0x8019A048u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A048u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A050u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A04C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    cpu->pc = 0x8018E310u; return;  /* CPS jal -> cpu_critical_exit (0x8018E310) */

     b_8019a050:
    if (psx_slice_block(cpu, 0x8019A050u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A050u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A058u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x11u);
    a0 = zero;  /* 0x8019A054: 0x00002021 */
    psx_check_interrupts_at(cpu, 0x80199FE0u);
    cpu->pc = 0x80199FE0u; return;  /* CPS jal -> bios_table_tramp (0x80199FE0) */

     b_8019a058:
    if (psx_slice_block(cpu, 0x8019A058u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A058u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A060u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A05C: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8019A194u);
    cpu->pc = 0x8019A194u; return;  /* CPS jal -> cd_subchan_table_install (0x8019A194) */

     b_8019a060:
    if (psx_slice_block(cpu, 0x8019A060u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A060u);
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x8019A060: 0x02002021 */
    psx_cyc_step(cpu, 0x20021u);
    a1 = s1;  /* 0x8019A064: 0x02202821 */
    psx_cyc_step(cpu, 0x40041u);
    a2 = s2;  /* 0x8019A068: 0x02403021 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A074u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A070u);
    psx_cyc_step(cpu, 0x80081u);
    a3 = s3;  /* 0x8019A070: 0x02603821 */
    psx_check_interrupts_at(cpu, 0x8019A320u);
    cpu->pc = 0x8019A320u; return;  /* CPS jal -> bios_tramp_b015 (0x8019A320) */

     b_8019a074:
    if (psx_slice_block(cpu, 0x8019A074u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A074u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x8019A074: 0x24020001 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x8019A078: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -13168, v0);  /* 0x8019A07C: 0xAC22CC90 */
    psx_icache_fetch(cpu, 0x8019A080u);
    ra = psx_cyc_load_word(cpu, sp + 32, 31, 0x20000000u);  /* 0x8019A080: 0x8FBF0020 */
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x8019A084: 0x8FB3001C */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x8019A088: 0x8FB20018 */
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x8019A08C: 0x8FB10014 */
    psx_icache_fetch(cpu, 0x8019A090u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x8019A090: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019A094 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 40;  /* 0x8019A098: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_8019A094);
    cpu->pc = jt_8019A094; return;  /* CPS: jr $ra */
}

/* ======== cd_channel_main_init_cps (guest 0x801A1A40) ========
 * Timing-faithful clean CPS port of cpst_801a1a40 (br2eu_func_801A1A40
 * cd_channel_main_init) — verbatim cpst_ transliteration relocated from
 * game/cd_irq_probe.c: every psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at hook kept; cpu->pc
 * resume-switch and CPS jal tail-dispatch contract preserved.
 * clean_cps.map routes entry + all 7 continuation addrs here. */
void cd_channel_main_init_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x801A1A40, Size: 204 bytes, Blocks: 8 */
  if (cpu->pc == 0x801A1A58u) { cpu->pc = 0; goto b_801a1a58; }
  if (cpu->pc == 0x801A1A6Cu) { cpu->pc = 0; goto b_801a1a6c; }
  if (cpu->pc == 0x801A1A78u) { cpu->pc = 0; goto b_801a1a78; }
  if (cpu->pc == 0x801A1AA0u) { cpu->pc = 0; goto b_801a1aa0; }
  if (cpu->pc == 0x801A1AA8u) { cpu->pc = 0; goto b_801a1aa8; }
  if (cpu->pc == 0x801A1AC4u) { cpu->pc = 0; goto b_801a1ac4; }
  if (cpu->pc == 0x801A1AE0u) { cpu->pc = 0; goto b_801a1ae0; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x801A1A40u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1A40u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 24;  /* 0x801A1A40: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 20, ra);  /* 0x801A1A44: 0xAFBF0014 */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x801A1A48: 0xAFB00010 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1A4C: 0x3C01801C */
    psx_icache_fetch(cpu, 0x801A1A50u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A1A58u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x3u);
    cpu->write_word(at + -6216, zero);  /* 0x801A1A54: 0xAC20E7B8 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    cpu->pc = 0x8018E300u; return;  /* CPS jal -> cpu_critical_enter (0x8018E300) */

     b_801a1a58:
    if (psx_slice_block(cpu, 0x801A1A58u, 5u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1A58u);
    psx_cyc_step(cpu, 0x11u);
    a0 = 2;  /* 0x801A1A58: 0x24040002 */
    psx_cyc_step(cpu, 0x10000u);
    s0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A1A5C: 0x3C108020 */
    psx_icache_fetch(cpu, 0x801A1A60u);
    psx_cyc_step(cpu, 0x10000u);
    s0 -= 4160;  /* 0x801A1A60: 0x2610EFC0 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A1A6Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10021u);
    a1 = s0;  /* 0x801A1A68: 0x02002821 */
    psx_check_interrupts_at(cpu, 0x8019A340u);
    cpu->pc = 0x8019A340u; return;  /* CPS jal -> bios_tramp_c003 (0x8019A340) */

     b_801a1a6c:
    if (psx_slice_block(cpu, 0x801A1A6Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1A6Cu);
    psx_cyc_step(cpu, 0x11u);
    a0 = 2;  /* 0x801A1A6C: 0x24040002 */
    psx_icache_fetch(cpu, 0x801A1A70u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A1A78u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10021u);
    a1 = s0;  /* 0x801A1A74: 0x02002821 */
    psx_check_interrupts_at(cpu, 0x8019A330u);
    cpu->pc = 0x8019A330u; return;  /* CPS jal -> bios_tramp_c002 (0x8019A330) */

     b_801a1a78:
    if (psx_slice_block(cpu, 0x801A1A78u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1A78u);
    psx_cyc_step(cpu, 0x11u);
    a0 = 3;  /* 0x801A1A78: 0x24040003 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1A7C: 0x3C03801C */
    psx_icache_fetch(cpu, 0x801A1A80u);
    v1 = psx_cyc_load_word(cpu, v1 + -6176, 3, 0x8u);  /* 0x801A1A80: 0x8C63E7E0 */
    psx_cyc_step(cpu, 0x5u);
    v0 = -2;  /* 0x801A1A84: 0x2402FFFE */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x801A1A88: 0xAC620000 */
    v0 = psx_cyc_load_word(cpu, v1 + 4, 2, 0x8u);  /* 0x801A1A8C: 0x8C620004 */
    psx_icache_fetch(cpu, 0x801A1A90u);
    psx_cyc_step(cpu, 0x21u);
    a1 = zero;  /* 0x801A1A90: 0x00002821 */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0001;  /* 0x801A1A94: 0x34420001 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A1AA0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1 + 4, v0);  /* 0x801A1A9C: 0xAC620004 */
    psx_check_interrupts_at(cpu, 0x8019A670u);
    cpu->pc = 0x8019A670u; return;  /* CPS jal -> bios_kobj_tramp (0x8019A670) */

     b_801a1aa0:
    if (psx_slice_block(cpu, 0x801A1AA0u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1AA0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A1AA8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801A1AA4: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018E310u);
    cpu->pc = 0x8018E310u; return;  /* CPS jal -> cpu_critical_exit (0x8018E310) */

     b_801a1aa8:
    if (psx_slice_block(cpu, 0x801A1AA8u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1AA8u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1AA8: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -6220, 4, 0x10u);  /* 0x801A1AAC: 0x8C84E7B4 */
    psx_icache_fetch(cpu, 0x801A1AB0u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1AB0: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -6268, 2, 0x4u);  /* 0x801A1AB4: 0x8C42E784 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801A1AB8: 0x00000000 */
    psx_cyc_step(cpu, 0x80000004u);
    uint32_t jt_801A1ABC = v0;  /* latch indirect target before delay slot */
    ra = 0x801A1AC4u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A1AC0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801A1AC0: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_801A1ABC);
    cpu->pc = jt_801A1ABC; return;  /* CPS jalr */

     b_801a1ac4:
    if (psx_slice_block(cpu, 0x801A1AC4u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1AC4u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1AC4: 0x3C04801C */
    a0 = psx_cyc_load_word(cpu, a0 + -6220, 4, 0x10u);  /* 0x801A1AC8: 0x8C84E7B4 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1ACC: 0x3C02801C */
    psx_icache_fetch(cpu, 0x801A1AD0u);
    v0 = psx_cyc_load_word(cpu, v0 + -6268, 2, 0x4u);  /* 0x801A1AD0: 0x8C42E784 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801A1AD4: 0x00000000 */
    psx_cyc_step(cpu, 0x80000004u);
    uint32_t jt_801A1AD8 = v0;  /* latch indirect target before delay slot */
    ra = 0x801A1AE0u;  /* jalr link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10u);
    a0 += 240;  /* 0x801A1ADC: 0x248400F0 */
    psx_check_interrupts_at(cpu, jt_801A1AD8);
    cpu->pc = jt_801A1AD8; return;  /* CPS jalr */

     b_801a1ae0:
    if (psx_slice_block(cpu, 0x801A1AE0u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x801A1AE0u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A1AE0: 0x3C028020 */
    psx_cyc_step(cpu, 0x4u);
    v0 -= 4144;  /* 0x801A1AE4: 0x2442EFD0 */
    psx_cyc_step(cpu, 0x5u);
    cpu->write_word(v0 + 4, zero);  /* 0x801A1AE8: 0xAC400004 */
    psx_cyc_step(cpu, 0x5u);
    cpu->write_word(v0, zero);  /* 0x801A1AEC: 0xAC400000 */
    psx_icache_fetch(cpu, 0x801A1AF0u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x801A1AF0: 0x24020001 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A1AF4: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6216, v0);  /* 0x801A1AF8: 0xAC22E7B8 */
    ra = psx_cyc_load_word(cpu, sp + 20, 31, 0x20000000u);  /* 0x801A1AFC: 0x8FBF0014 */
    psx_icache_fetch(cpu, 0x801A1B00u);
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A1B00: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_801A1B04 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 24;  /* 0x801A1B08: 0x27BD0018 */
    psx_check_interrupts_at(cpu, jt_801A1B04);
    cpu->pc = jt_801A1B04; return;  /* CPS: jr $ra */
}

/* ======== cd_channel_table_init_cps (guest 0x801A36F0) ========
 * Timing-faithful clean CPS port of cpst_801a36f0 (br2eu_func_801A36F0
 * cd_channel_table_init) — verbatim cpst_ transliteration relocated
 * from game/cd_irq_probe.c: every psx_cyc_* / psx_icache_fetch /
 * psx_slice_block / psx_check_interrupts_at hook kept; cpu->pc
 * resume-switch and CPS jal tail-dispatch contract preserved.
 * clean_cps.map routes entry + all 7 continuation addrs here. */
void cd_channel_table_init_cps(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x801A36F0, Size: 352 bytes, Blocks: 8 */
  if (cpu->pc == 0x801A3720u) { cpu->pc = 0; goto b_801a3720; }
  if (cpu->pc == 0x801A37ACu) { cpu->pc = 0; goto b_801a37ac; }
  if (cpu->pc == 0x801A382Cu) { cpu->pc = 0; goto b_801a382c; }
  if (cpu->pc == 0x801A37D0u) { cpu->pc = 0; goto b_801a37d0; }
  if (cpu->pc == 0x801A37F8u) { cpu->pc = 0; goto b_801a37f8; }
  if (cpu->pc == 0x801A3808u) { cpu->pc = 0; goto b_801a3808; }
  if (cpu->pc == 0x801A3824u) { cpu->pc = 0; goto b_801a3824; }

  cpu->pc = 0;
    if (psx_slice_block(cpu, 0x801A36F0u, 12u, 0)) return;
    psx_icache_fetch(cpu, 0x801A36F0u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 32;  /* 0x801A36F0: 0x27BDFFE0 */
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 20, s1);  /* 0x801A36F4: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20011u);
    s1 = a0;  /* 0x801A36F8: 0x00808821 */
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 24, s2);  /* 0x801A36FC: 0xAFB20018 */
    psx_icache_fetch(cpu, 0x801A3700u);
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 28, ra);  /* 0x801A3700: 0xAFBF001C */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x801A3704: 0xAFB00010 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3708: 0x3C01801C */
    psx_cyc_step(cpu, 0x3u);
    cpu->write_word(at + -6216, zero);  /* 0x801A370C: 0xAC20E7B8 */
    psx_icache_fetch(cpu, 0x801A3710u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3710: 0x3C01801C */
    psx_cyc_step(cpu, 0x3u);
    cpu->write_word(at + -6196, zero);  /* 0x801A3714: 0xAC20E7CC */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A3720u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40021u);
    s2 = a1;  /* 0x801A371C: 0x00A09021 */
    psx_check_interrupts_at(cpu, 0x801A3D50u);
    cpu->pc = 0x801A3D50u; return;  /* CPS jal -> cd_handler_triple_install (0x801A3D50) */

     b_801a3720:
    if (psx_slice_block(cpu, 0x801A3720u, 35u, 0)) return;
    psx_icache_fetch(cpu, 0x801A3720u);
    psx_cyc_step(cpu, 0x10000u);
    s0 = 0x80200000u;  /* 0x80200000 */  /* 0x801A3720: 0x3C108020 */
    psx_cyc_step(cpu, 0x10000u);
    s0 -= 3968;  /* 0x801A3724: 0x2610F080 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3728: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 14520;  /* 0x801A372C: 0x244238B8 */
    psx_icache_fetch(cpu, 0x801A3730u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3730: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6272, v0);  /* 0x801A3734: 0xAC22E780 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3738: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 14416;  /* 0x801A373C: 0x24423850 */
    psx_icache_fetch(cpu, 0x801A3740u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3740: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6268, v0);  /* 0x801A3744: 0xAC22E784 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3748: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 14780;  /* 0x801A374C: 0x244239BC */
    psx_icache_fetch(cpu, 0x801A3750u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3750: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6264, v0);  /* 0x801A3754: 0xAC22E788 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3758: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 14968;  /* 0x801A375C: 0x24423A78 */
    psx_icache_fetch(cpu, 0x801A3760u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3760: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6260, v0);  /* 0x801A3764: 0xAC22E78C */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3768: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 15604;  /* 0x801A376C: 0x24423CF4 */
    psx_icache_fetch(cpu, 0x801A3770u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3770: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6256, v0);  /* 0x801A3774: 0xAC22E790 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3778: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 15660;  /* 0x801A377C: 0x24423D2C */
    psx_icache_fetch(cpu, 0x801A3780u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3780: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6252, v0);  /* 0x801A3784: 0xAC22E794 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801A0000u;  /* 0x801A0000 */  /* 0x801A3788: 0x3C02801A */
    psx_cyc_step(cpu, 0x4u);
    v0 += 14764;  /* 0x801A378C: 0x244239AC */
    psx_icache_fetch(cpu, 0x801A3790u);
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x801A3790: 0x02002021 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3794: 0x3C01801C */
    psx_cyc_step(cpu, 0x10002u);
    cpu->write_word(at + -6220, s0);  /* 0x801A3798: 0xAC30E7B4 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A379C: 0x3C01801C */
    psx_icache_fetch(cpu, 0x801A37A0u);
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6236, v0);  /* 0x801A37A0: 0xAC22E7A4 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A37ACu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x21u);
    a1 = 480;  /* 0x801A37A8: 0x240501E0 */
    psx_check_interrupts_at(cpu, 0x801A09B0u);
    cpu->pc = 0x801A09B0u; return;  /* CPS jal -> cd_bzero (0x801A09B0) */

     b_801a37ac:
    if (psx_slice_block(cpu, 0x801A37ACu, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A37ACu);
    psx_cyc_step(cpu, 0x101u);
    t0 = zero;  /* 0x801A37AC: 0x00004021 */
    psx_icache_fetch(cpu, 0x801A37B0u);
    psx_cyc_step(cpu, 0x201u);
    t1 = 255;  /* 0x801A37B0: 0x240900FF */
    psx_cyc_step(cpu, 0x10010u);
    a0 = s0 + 64;  /* 0x801A37B4: 0x26040040 */
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x80200000u;  /* 0x80200000 */  /* 0x801A37B8: 0x3C078020 */
    psx_cyc_step(cpu, 0x80u);
    a3 -= 4040;  /* 0x801A37BC: 0x24E7F038 */
    psx_icache_fetch(cpu, 0x801A37C0u);
    psx_cyc_step(cpu, 0x40u);
    a2 = 0x80200000u;  /* 0x80200000 */  /* 0x801A37C0: 0x3C068020 */
    psx_cyc_step(cpu, 0x40u);
    a2 -= 4112;  /* 0x801A37C4: 0x24C6EFF0 */
    psx_cyc_step(cpu, 0x30000u);
    cpu->write_word(s0 + 48, s1);  /* 0x801A37C8: 0xAE110030 */
    psx_cyc_step(cpu, 0x50000u);
    cpu->write_word(s0 + 288, s2);  /* 0x801A37CC: 0xAE120120 */
    /* fall through to block_801A37D0 */
    goto b_801a37d0;

     b_801a37d0:
    if (psx_slice_block(cpu, 0x801A37D0u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x801A37D0u);
    v0 = psx_cyc_load_word(cpu, a0 + -16, 2, 0x10u);  /* 0x801A37D0: 0x8C82FFF0 */
    psx_cyc_step(cpu, 0x10020u);
    a1 = s0 + 93;  /* 0x801A37D4: 0x2605005D */
    psx_cyc_step(cpu, 0x11u);
    cpu->write_word(a0 + -52, zero);  /* 0x801A37D8: 0xAC80FFCC */
    psx_cyc_step(cpu, 0x10010u);
    cpu->write_word(a0 + -48, s0);  /* 0x801A37DC: 0xAC90FFD0 */
    psx_icache_fetch(cpu, 0x801A37E0u);
    psx_cyc_step(cpu, 0x204u);
    cpu->write_byte(v0, (uint8_t)t1);  /* 0x801A37E0: 0xA0490000 */
    v0 = psx_cyc_load_word(cpu, a0 + -16, 2, 0x10u);  /* 0x801A37E4: 0x8C82FFF0 */
    psx_cyc_step(cpu, 0x9u);
    v1 = 5;  /* 0x801A37E8: 0x24030005 */
    psx_cyc_step(cpu, 0x5u);
    cpu->write_byte(v0 + 1, (uint8_t)zero);  /* 0x801A37EC: 0xA0400001 */
    psx_icache_fetch(cpu, 0x801A37F0u);
    psx_cyc_step(cpu, 0x50u);
    cpu->write_word(a0 + -4, a2);  /* 0x801A37F0: 0xAC86FFFC */
    psx_cyc_step(cpu, 0x90u);
    cpu->write_word(a0, a3);  /* 0x801A37F4: 0xAC870000 */
    /* fall through to block_801A37F8 */
    goto b_801a37f8;

     b_801a37f8:
    if (psx_slice_block(cpu, 0x801A37F8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A37F8u);
    psx_cyc_step(cpu, 0x220u);
    cpu->write_byte(a1, (uint8_t)t1);  /* 0x801A37F8: 0xA0A90000 */
    psx_cyc_step(cpu, 0x8u);
    v1--;  /* 0x801A37FC: 0x2463FFFF */
    psx_icache_fetch(cpu, 0x801A3800u);
    psx_cyc_step(cpu, 0x8u);
    int idx_ge_0 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20u);
    a1++;  /* 0x801A3804: 0x24A50001 */
    if (idx_ge_0) {
        psx_check_interrupts_at(cpu, 0x801A37F8u);
        goto b_801a37f8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A3808u);
    }
    goto b_801a3808;

     b_801a3808:
    if (psx_slice_block(cpu, 0x801A3808u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x801A3808u);
    psx_cyc_step(cpu, 0x80u);
    a3 += 35;  /* 0x801A3808: 0x24E70023 */
    psx_cyc_step(cpu, 0x40u);
    a2 += 35;  /* 0x801A380C: 0x24C60023 */
    psx_icache_fetch(cpu, 0x801A3810u);
    psx_cyc_step(cpu, 0x100u);
    t0++;  /* 0x801A3810: 0x25080001 */
    psx_cyc_step(cpu, 0x10u);
    a0 += 240;  /* 0x801A3814: 0x248400F0 */
    psx_cyc_step(cpu, 0x104u);
    v0 = (int32_t)t0 < 2;  /* 0x801A3818: 0x29020002 */
    psx_cyc_step(cpu, 0x5u);
    int col_lt_2 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A3820u);
    psx_cyc_step(cpu, 0x10000u);
    s0 += 240;  /* 0x801A3820: 0x261000F0 */
    if (col_lt_2) {
        psx_check_interrupts_at(cpu, 0x801A37D0u);
        goto b_801a37d0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801A3824u);
    }
    goto b_801a3824;

     b_801a3824:
    if (psx_slice_block(cpu, 0x801A3824u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x801A3824u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A382Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x801A3828: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A1808u);
    cpu->pc = 0x801A1808u; return;  /* CPS jal -> cd_handler_pair_install (0x801A1808) */

     b_801a382c:
    if (psx_slice_block(cpu, 0x801A382Cu, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A382Cu);
    psx_cyc_step(cpu, 0x5u);
    v0 = 1;  /* 0x801A382C: 0x24020001 */
    psx_icache_fetch(cpu, 0x801A3830u);
    psx_cyc_step(cpu, 0x2u);
    at = 0x801C0000u;  /* 0x801C0000 */  /* 0x801A3830: 0x3C01801C */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -6216, v0);  /* 0x801A3834: 0xAC22E7B8 */
    ra = psx_cyc_load_word(cpu, sp + 28, 31, 0x20000000u);  /* 0x801A3838: 0x8FBF001C */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x801A383C: 0x8FB20018 */
    psx_icache_fetch(cpu, 0x801A3840u);
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x801A3840: 0x8FB10014 */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x801A3844: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_801A3848 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 32;  /* 0x801A384C: 0x27BD0020 */
    psx_check_interrupts_at(cpu, jt_801A3848);
    cpu->pc = jt_801A3848; return;  /* CPS: jr $ra */
}
