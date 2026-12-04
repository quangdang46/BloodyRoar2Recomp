/* cd_chan_init.c — structured clean CPS port of cd_chan_full_init_cps
 * (guest 0x8019A814, 104 bytes / 3 blocks) from the cpst_8019a814
 * transliteration in cd_irq_probe.c / generated twin
 * br2eu_func_8019A814 (SLES_017.22_full_46.c).
 *
 * Atomic contract (same as cd_kobj_init_a_cps in recon_8019.c): the body
 * runs start-to-finish in one dispatch. The jal to cd_guest_zero32_a
 * (0x8019AD1C, in-function link 0x8019A874) goes through ao_jal
 * synchronously; the nonzero status-halfword path tail-dispatches to
 * cd_chan_epilogue_24 (0x8019A8DC); the final jal to cd_ctx_save
 * (0x8019AD90) keeps its CPS yield because its link (0x8019A87C =
 * cd_irq_init_seq) is outside this function — the callee returns into
 * the next init stage exactly as generated. IRQ resume PCs A838/A874
 * are NOT in clean_cps.map, so an IRQ edge there falls through to the
 * generated per-block coverage.
 *
 * Guest semantics: if the u16 at 0x801BCD18 (CD channel status) is
 * nonzero, bail through the shared epilogue. Else rewrite the INTC
 * mask/edge cells at cells 0x801CDDA4/0x801CDDA8/0x801CDDAC and zero the
 * 0x801BCD18 state block (a0=s0, a1=1050) via cd_guest_zero32_a, then
 * cd_ctx_save(s0+56) and chain into cd_irq_init_seq.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

extern int      br2_bail_pending(void);
extern int      clean_try_dispatch(CPUState *cpu, uint32_t addr);

/* ao_jal — identical contract to recon_8019.c: dispatch the callee
 * synchronously (clean port when covered, generated body otherwise),
 * drive clean CPS coroutine callees to completion, return v0. */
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
#define t0   cpu->gpr[8]
#define t1   cpu->gpr[9]
#define t2   cpu->gpr[10]
#define s0   cpu->gpr[16]
#define sp   cpu->gpr[29]
#define ra   cpu->gpr[31]

void cd_chan_full_init_cps(void)
{
    CPUState *cpu = clean_cpu_state();
    if (!cpu) return;

    /* 0x8019A814: prologue sp-=24; save s0@sp+16, ra@sp+20;
     * s0 = 0x801C0000 - 13032 = 0x801BCD18; v0 = lhu [s0]. */
    if (psx_slice_block(cpu, 0x8019A814u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A814u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 24;
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);
    psx_cyc_step(cpu, 0x10000u);
    s0 = 0x801C0000u;
    psx_cyc_step(cpu, 0x10000u);
    s0 += (uint32_t)-13032;  /* 0x8019A820: 0x2610CD18 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 20, ra);
    v0 = psx_cyc_load_half(cpu, s0, 2, 0x10000u);  /* 0x8019A828: 0x96020000 lhu */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019A82C: 0x00000000 */
    psx_icache_fetch(cpu, 0x8019A830u);
    psx_cyc_step(cpu, 0x5u);
    int v0_ne_0 = (v0 != zero);  /* bnez cond, saved before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x8019A834: 0x00001021 move v0,zero */
    if (v0_ne_0) {
        psx_check_interrupts_at(cpu, 0x8019A8DCu);
        cpu->pc = 0x8019A8DCu; return;  /* CPS taken: split -> cd_chan_epilogue_24 */
    }
    psx_check_interrupts_at(cpu, 0x8019A838u);

    /* 0x8019A838: INTC cell rewrite + state-block zero via
     * cd_guest_zero32_a. */
    if (psx_slice_block(cpu, 0x8019A838u, 15u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A838u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x8019A838: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -8796, 3, 0x8u);  /* 0x8019A83C: 0x8C63DDA4 */
    psx_icache_fetch(cpu, 0x8019A840u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x8019A840: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -8792, 2, 0x4u);  /* 0x8019A844: 0x8C42DDA8 */
    psx_cyc_step(cpu, 0x20u);
    a1 = 0x3333u << 16;  /* 0x8019A848: 0x3C053333 */
    psx_cyc_step(cpu, 0x5u);
    cpu->write_half(v0, (uint16_t)zero);  /* 0x8019A84C: 0xA4400000 sh zero,0(v0) */
    v0 = psx_cyc_load_half(cpu, v0, 2, 0x4u);  /* 0x8019A850: 0x94420000 lhu v0,0(v0) */
    psx_cyc_step(cpu, 0x20u);
    a1 |= 0x3333u;  /* 0x8019A854: 0x34A53333 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_half(v1, (uint16_t)v0);  /* 0x8019A858: 0xA4620000 sh v0,0(v1) */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x8019A85C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x8019A860u);
    v0 = psx_cyc_load_word(cpu, v0 + -8788, 2, 0x4u);  /* 0x8019A860: 0x8C42DDAC */
    psx_cyc_step(cpu, 0x10011u);
    a0 = s0;  /* 0x8019A864: 0x02002021 move a0,s0 */
    psx_cyc_step(cpu, 0x24u);
    cpu->write_word(v0, a1);  /* 0x8019A868: 0xAC450000 sw a1,0(v0) */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A874u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x8019A870u);
    psx_cyc_step(cpu, 0x21u);
    a1 = 1050;  /* 0x8019A870: 0x2405041A */
    psx_check_interrupts_at(cpu, 0x8019AD1Cu);
    (void)ao_jal(0x8019AD1Cu, 0x8019A874u);  /* jal cd_guest_zero32_a */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x8019A874u);

    /* 0x8019A874: jal cd_ctx_save, ra = 0x8019A87C (cd_irq_init_seq) —
     * tail-call into the next init stage; keep the CPS yield. */
    if (psx_slice_block(cpu, 0x8019A874u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019A874u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x8019A87Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10010u);
    a0 = s0 + 56;  /* 0x8019A878: 0x26040038 */
    psx_check_interrupts_at(cpu, 0x8019AD90u);
    cpu->pc = 0x8019AD90u; return;  /* CPS jal -> cd_ctx_save */
}

#define a2   cpu->gpr[6]
#define a3   cpu->gpr[7]

/* cd_hw_chan_init_cps — clean CPS port of cd_hw_chan_init
 * (guest 0x801A0BE0, 5 blocks / 136B). Atomic port of cpst_801a0be0:
 * cpu_critical_enter, then three bios_tramp_b008(0x8019B380) calls that
 * publish channel table cells (a0=0xF4000001, a1=size, a2=4096,
 * a3=src 0x801A0B10/0x801A0B24/0x801A0B38) storing each v0 result into
 * the 0x801FEF70/0x801FEF74 cells; block C58 tail-falls into the
 * cpst_801a0c68 piece (0x801A0C68) which owns the critical_exit +
 * epilogue. All psx_* timing calls and resume PCs preserved verbatim. */
void cd_hw_chan_init_cps(void)
{
    CPUState *cpu = clean_cpu_state();
    if (!cpu) return;

    /* 0x801A0BE0: prologue sp-=24; jal cpu_critical_enter, ra=0x801A0BF0 */
    if (psx_slice_block(cpu, 0x801A0BE0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0BE0u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 24;  /* 0x801A0BE0: 0x27BDFFE8 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 20, ra);  /* 0x801A0BE4: 0xAFBF0014 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A0BF0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x801A0BEC: 0xAFB00010 */
    psx_check_interrupts_at(cpu, 0x8018E300u);
    (void)ao_jal(0x8018E300u, 0x801A0BF0u);  /* jal cpu_critical_enter */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801A0BF0u);

    /* 0x801A0BF0: chan0 table publish via bios_tramp_b008, link 0x801A0C10 */
    if (psx_slice_block(cpu, 0x801A0BF0u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0BF0u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0xF4000000u;  /* 0x801A0BF0: 0x3C04F400 */
    psx_cyc_step(cpu, 0x10u);
    a0 |= 0x0001;  /* 0x801A0BF4: 0x34840001 */
    psx_cyc_step(cpu, 0x21u);
    a1 = 4;  /* 0x801A0BF8: 0x24050004 */
    psx_cyc_step(cpu, 0x41u);
    a2 = 4096;  /* 0x801A0BFC: 0x24061000 */
    psx_icache_fetch(cpu, 0x801A0C00u);
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x801A0000u;  /* 0x801A0C00: 0x3C07801A */
    psx_cyc_step(cpu, 0x80u);
    a3 += 2832;  /* 0x801A0C04: 0x24E70B10 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A0C10u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10005u);
    s0 = v0;  /* 0x801A0C0C: 0x00408021 */
    psx_check_interrupts_at(cpu, 0x8019B380u);
    (void)ao_jal(0x8019B380u, 0x801A0C10u);  /* jal bios_tramp_b008 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801A0C10u);

    /* 0x801A0C10: chan1 publish + sw v0 -> 0x801FEF70, link 0x801A0C34 */
    if (psx_slice_block(cpu, 0x801A0C10u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0C10u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0xF4000000u;  /* 0x801A0C10: 0x3C04F400 */
    psx_cyc_step(cpu, 0x10u);
    a0 |= 0x0001;  /* 0x801A0C14: 0x34840001 */
    psx_cyc_step(cpu, 0x21u);
    a1 = 0x8000;  /* 0x801A0C18: 0x34058000 */
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x801A0000u;  /* 0x801A0C1C: 0x3C07801A */
    psx_icache_fetch(cpu, 0x801A0C20u);
    psx_cyc_step(cpu, 0x80u);
    a3 += 2852;  /* 0x801A0C20: 0x24E70B24 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x801A0C24: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -4240, v0);  /* 0x801A0C28: 0xAC22EF70 */
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A0C34u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x801A0C30u);
    psx_cyc_step(cpu, 0x41u);
    a2 = 4096;  /* 0x801A0C30: 0x24061000 */
    psx_check_interrupts_at(cpu, 0x8019B380u);
    (void)ao_jal(0x8019B380u, 0x801A0C34u);  /* jal bios_tramp_b008 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801A0C34u);

    /* 0x801A0C34: chan2 publish + sw v0 -> 0x801FEF74, link 0x801A0C58 */
    if (psx_slice_block(cpu, 0x801A0C34u, 9u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0C34u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0xF4000000u;  /* 0x801A0C34: 0x3C04F400 */
    psx_cyc_step(cpu, 0x10u);
    a0 |= 0x0001;  /* 0x801A0C38: 0x34840001 */
    psx_cyc_step(cpu, 0x21u);
    a1 = 256;  /* 0x801A0C3C: 0x24050100 */
    psx_icache_fetch(cpu, 0x801A0C40u);
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x801A0000u;  /* 0x801A0C40: 0x3C07801A */
    psx_cyc_step(cpu, 0x80u);
    a3 += 2872;  /* 0x801A0C44: 0x24E70B38 */
    psx_cyc_step(cpu, 0x2u);
    at = 0x80200000u;  /* 0x801A0C48: 0x3C018020 */
    psx_cyc_step(cpu, 0x6u);
    cpu->write_word(at + -4236, v0);  /* 0x801A0C4C: 0xAC22EF74 */
    psx_icache_fetch(cpu, 0x801A0C50u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x801A0C58u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x41u);
    a2 = 4096;  /* 0x801A0C54: 0x24061000 */
    psx_check_interrupts_at(cpu, 0x8019B380u);
    (void)ao_jal(0x8019B380u, 0x801A0C58u);  /* jal bios_tramp_b008 */
    if (br2_bail_pending()) return;
    psx_check_interrupts_at(cpu, 0x801A0C58u);

    /* 0x801A0C58: chan3 publish begins; piece continues at 0x801A0C68
     * (cpst_801a0c68 owns the rest incl. critical_exit + epilogue). */
    if (psx_slice_block(cpu, 0x801A0C58u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x801A0C58u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0xF4000000u;  /* 0x801A0C58: 0x3C04F400 */
    psx_cyc_step(cpu, 0x10u);
    a0 |= 0x0001;  /* 0x801A0C5C: 0x34840001 */
    psx_icache_fetch(cpu, 0x801A0C60u);
    psx_cyc_step(cpu, 0x21u);
    a1 = 8192;  /* 0x801A0C60: 0x24052000 */
    psx_cyc_step(cpu, 0x80u);
    a3 = 0x801A0000u;  /* 0x801A0C64: 0x3C07801A */
    cpu->pc = 0x801A0C68u; return;  /* fallthrough to cpst_801a0c68 piece */
}
