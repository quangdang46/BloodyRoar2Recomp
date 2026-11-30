#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);
extern uint8_t  br2_ld8(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st16(uint32_t a, uint16_t v);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability),
 * same convention as game/cps_clean.c / gen_cps_clean.py --timing output. */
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


/*
 * GPU image upload through the indirect GP0/status and DMA register cells.
 * The block PCs are registered in clean_cps.map because every status poll
 * can yield and must resume at its guest continuation.
 */
/* gpu_image_transfer_dma — timing-faithful clean CPS transliteration of
 * br2eu_func_80192B80 (generated/SLES_017.22_full_44.c, guest 0x80192B80).
 * Keeps the per-instruction psx_cyc_step / psx_cyc_load_* / psx_icache_fetch /
 * psx_slice_block instrumentation and every psx_check_interrupts_at yield of
 * the generated twin (gen_cps_clean.py --timing form). */
enum GPU_IMAGE_TRANSFER_DMA_state {
  GPU_IMAGE_TRANSFER_DMA_ENTRY = 0,   /* 0x80192B80 — fresh dispatch entry / default */
  GPU_IMAGE_TRANSFER_DMA_B80192B80,
  GPU_IMAGE_TRANSFER_DMA_B80192BA8,
  GPU_IMAGE_TRANSFER_DMA_B80192BB8,
  GPU_IMAGE_TRANSFER_DMA_B80192BD4,
  GPU_IMAGE_TRANSFER_DMA_B80192BDC,
  GPU_IMAGE_TRANSFER_DMA_B80192BE0,
  GPU_IMAGE_TRANSFER_DMA_B80192BF0,
  GPU_IMAGE_TRANSFER_DMA_B80192C10,
  GPU_IMAGE_TRANSFER_DMA_B80192C18,
  GPU_IMAGE_TRANSFER_DMA_B80192C1C,
  GPU_IMAGE_TRANSFER_DMA_B80192C20,
  GPU_IMAGE_TRANSFER_DMA_B80192C4C,
  GPU_IMAGE_TRANSFER_DMA_B80192C54,
  GPU_IMAGE_TRANSFER_DMA_B80192C80,
  GPU_IMAGE_TRANSFER_DMA_B80192C84,
  GPU_IMAGE_TRANSFER_DMA_B80192C8C,
  GPU_IMAGE_TRANSFER_DMA_B80192C94,
  GPU_IMAGE_TRANSFER_DMA_B80192CB4,
  GPU_IMAGE_TRANSFER_DMA_B80192D2C,
  GPU_IMAGE_TRANSFER_DMA_B80192D30,
  GPU_IMAGE_TRANSFER_DMA_B80192D38,
  GPU_IMAGE_TRANSFER_DMA_B80192D40,
  GPU_IMAGE_TRANSFER_DMA_B80192D60,
  GPU_IMAGE_TRANSFER_DMA_B80192D70,
  GPU_IMAGE_TRANSFER_DMA_B80192D90,
  GPU_IMAGE_TRANSFER_DMA_B80192D98,
  GPU_IMAGE_TRANSFER_DMA_B80192DDC,
  GPU_IMAGE_TRANSFER_DMA_B80192DE0
};

static enum GPU_IMAGE_TRANSFER_DMA_state GPU_IMAGE_TRANSFER_DMA_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80192BA8: return GPU_IMAGE_TRANSFER_DMA_B80192BA8;
  case 0x80192C8C: return GPU_IMAGE_TRANSFER_DMA_B80192C8C;
  case 0x80192D38: return GPU_IMAGE_TRANSFER_DMA_B80192D38;
  case 0x80192BB8: return GPU_IMAGE_TRANSFER_DMA_B80192BB8;
  case 0x80192BD4: return GPU_IMAGE_TRANSFER_DMA_B80192BD4;
  case 0x80192BDC: return GPU_IMAGE_TRANSFER_DMA_B80192BDC;
  case 0x80192BE0: return GPU_IMAGE_TRANSFER_DMA_B80192BE0;
  case 0x80192BF0: return GPU_IMAGE_TRANSFER_DMA_B80192BF0;
  case 0x80192C10: return GPU_IMAGE_TRANSFER_DMA_B80192C10;
  case 0x80192C18: return GPU_IMAGE_TRANSFER_DMA_B80192C18;
  case 0x80192C1C: return GPU_IMAGE_TRANSFER_DMA_B80192C1C;
  case 0x80192C20: return GPU_IMAGE_TRANSFER_DMA_B80192C20;
  case 0x80192C4C: return GPU_IMAGE_TRANSFER_DMA_B80192C4C;
  case 0x80192C54: return GPU_IMAGE_TRANSFER_DMA_B80192C54;
  case 0x80192C80: return GPU_IMAGE_TRANSFER_DMA_B80192C80;
  case 0x80192C84: return GPU_IMAGE_TRANSFER_DMA_B80192C84;
  case 0x80192C94: return GPU_IMAGE_TRANSFER_DMA_B80192C94;
  case 0x80192CB4: return GPU_IMAGE_TRANSFER_DMA_B80192CB4;
  case 0x80192D2C: return GPU_IMAGE_TRANSFER_DMA_B80192D2C;
  case 0x80192D30: return GPU_IMAGE_TRANSFER_DMA_B80192D30;
  case 0x80192D40: return GPU_IMAGE_TRANSFER_DMA_B80192D40;
  case 0x80192D60: return GPU_IMAGE_TRANSFER_DMA_B80192D60;
  case 0x80192D70: return GPU_IMAGE_TRANSFER_DMA_B80192D70;
  case 0x80192D90: return GPU_IMAGE_TRANSFER_DMA_B80192D90;
  case 0x80192D98: return GPU_IMAGE_TRANSFER_DMA_B80192D98;
  case 0x80192DDC: return GPU_IMAGE_TRANSFER_DMA_B80192DDC;
  case 0x80192DE0: return GPU_IMAGE_TRANSFER_DMA_B80192DE0;
  default: return GPU_IMAGE_TRANSFER_DMA_ENTRY;
  }
}

void gpu_image_transfer_dma(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum GPU_IMAGE_TRANSFER_DMA_state st;
  st = GPU_IMAGE_TRANSFER_DMA_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x80192B80, Size: 640 bytes, Blocks: 28 */

    case GPU_IMAGE_TRANSFER_DMA_ENTRY:
    case GPU_IMAGE_TRANSFER_DMA_B80192B80:
    if (psx_slice_block(cpu, 0x80192B80u, 10u, 0)) return;
    psx_icache_fetch(cpu, 0x80192B80u);
    psx_cyc_step(cpu, 0x20000000u);
    sp -= 40;  /* 0x80192B80: 0x27BDFFD8 */
    psx_cyc_step(cpu, 0x20020000u);
    cpu->write_word(sp + 20, s1);  /* 0x80192B84: 0xAFB10014 */
    psx_cyc_step(cpu, 0x20011u);
    s1 = a0;  /* 0x80192B88: 0x00808821 */
    psx_cyc_step(cpu, 0x20040000u);
    cpu->write_word(sp + 24, s2);  /* 0x80192B8C: 0xAFB20018 */
    psx_icache_fetch(cpu, 0x80192B90u);
    psx_cyc_step(cpu, 0x40021u);
    s2 = a1;  /* 0x80192B90: 0x00A09021 */
    psx_cyc_step(cpu, 0xA0000000u);
    cpu->write_word(sp + 36, ra);  /* 0x80192B94: 0xAFBF0024 */
    psx_cyc_step(cpu, 0x20100000u);
    cpu->write_word(sp + 32, s4);  /* 0x80192B98: 0xAFB40020 */
    psx_cyc_step(cpu, 0x20080000u);
    cpu->write_word(sp + 28, s3);  /* 0x80192B9C: 0xAFB3001C */
    psx_icache_fetch(cpu, 0x80192BA0u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80192BA8u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010000u);
    cpu->write_word(sp + 16, s0);  /* 0x80192BA4: 0xAFB00010 */
    psx_check_interrupts_at(cpu, 0x801936B0u);
    cpu->pc = 0x801936B0u; return;  /* CPS jal -> cd_timeout_arm (0x801936B0) */

    case GPU_IMAGE_TRANSFER_DMA_B80192BA8:
    if (psx_slice_block(cpu, 0x80192BA8u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BA8u);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1 + 4, 5, 0x20000u);  /* 0x80192BA8: 0x86250004 */
    v1 = psx_cyc_load_half(cpu, s1 + 4, 3, 0x20000u);  /* 0x80192BAC: 0x96230004 */
    psx_icache_fetch(cpu, 0x80192BB0u);
    psx_cyc_step(cpu, 0x20u);
    int cond_80192BB0 = ((int32_t)a1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x19u);
    a0 = v1;  /* 0x80192BB4: 0x00602021 */
    if (cond_80192BB0) {
        psx_check_interrupts_at(cpu, 0x80192BDCu);
        st = GPU_IMAGE_TRANSFER_DMA_B80192BDC; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192BB8u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192BB8; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192BB8:
    if (psx_slice_block(cpu, 0x80192BB8u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BB8u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192BB8: 0x3C02801C */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31964, 2, 0x4u);  /* 0x80192BBC: 0x84428324 */
    psx_icache_fetch(cpu, 0x80192BC0u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192BC0: 0x3C03801C */
    v1 = psx_cyc_load_half(cpu, v1 + -31964, 3, 0x8u);  /* 0x80192BC4: 0x94638324 */
    psx_cyc_step(cpu, 0x24u);
    v0 = (int32_t)v0 < (int32_t)a1;  /* 0x80192BC8: 0x0045102A */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192BCC = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192BD0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192BD0: 0x00000000 */
    if (cond_80192BCC) {
        psx_check_interrupts_at(cpu, 0x80192BE0u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192BE0; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192BD4u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192BD4; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192BD4:
    if (psx_slice_block(cpu, 0x80192BD4u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BD4u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x19u);
    a0 = v1;  /* 0x80192BD8: 0x00602021 */
    psx_check_interrupts_at(cpu, 0x80192BE0u);
    st = GPU_IMAGE_TRANSFER_DMA_B80192BE0; break;  /* j */
    st = GPU_IMAGE_TRANSFER_DMA_B80192BDC; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192BDC:
    if (psx_slice_block(cpu, 0x80192BDCu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BDCu);
    psx_cyc_step(cpu, 0x11u);
    a0 = zero;  /* 0x80192BDC: 0x00002021 */
    /* fall through to block_80192BE0 */
    st = GPU_IMAGE_TRANSFER_DMA_B80192BE0; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192BE0:
    if (psx_slice_block(cpu, 0x80192BE0u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BE0u);
    a1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1 + 6, 5, 0x20000u);  /* 0x80192BE0: 0x86250006 */
    v1 = psx_cyc_load_half(cpu, s1 + 6, 3, 0x20000u);  /* 0x80192BE4: 0x96230006 */
    psx_cyc_step(cpu, 0x20u);
    int cond_80192BE8 = ((int32_t)a1 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20010u);
    cpu->write_half(s1 + 4, (uint16_t)a0);  /* 0x80192BEC: 0xA6240004 */
    if (cond_80192BE8) {
        psx_check_interrupts_at(cpu, 0x80192C18u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192C18; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192BF0u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192BF0; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192BF0:
    if (psx_slice_block(cpu, 0x80192BF0u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80192BF0u);
    psx_cyc_step(cpu, 0x19u);
    a0 = v1;  /* 0x80192BF0: 0x00602021 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192BF4: 0x3C02801C */
    v0 = (int32_t)(int16_t)psx_cyc_load_half(cpu, v0 + -31962, 2, 0x4u);  /* 0x80192BF8: 0x84428326 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192BFC: 0x3C03801C */
    psx_icache_fetch(cpu, 0x80192C00u);
    v1 = psx_cyc_load_half(cpu, v1 + -31962, 3, 0x8u);  /* 0x80192C00: 0x94638326 */
    psx_cyc_step(cpu, 0x24u);
    v0 = (int32_t)v0 < (int32_t)a1;  /* 0x80192C04: 0x0045102A */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192C08 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 << 16;  /* 0x80192C0C: 0x00041400 */
    if (cond_80192C08) {
        psx_check_interrupts_at(cpu, 0x80192C20u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192C20; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192C10u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192C10; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C10:
    if (psx_slice_block(cpu, 0x80192C10u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C10u);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x19u);
    a0 = v1;  /* 0x80192C14: 0x00602021 */
    psx_check_interrupts_at(cpu, 0x80192C1Cu);
    st = GPU_IMAGE_TRANSFER_DMA_B80192C1C; break;  /* j */
    st = GPU_IMAGE_TRANSFER_DMA_B80192C18; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C18:
    if (psx_slice_block(cpu, 0x80192C18u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C18u);
    psx_cyc_step(cpu, 0x11u);
    a0 = zero;  /* 0x80192C18: 0x00002021 */
    /* fall through to block_80192C1C */
    st = GPU_IMAGE_TRANSFER_DMA_B80192C1C; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C1C:
    if (psx_slice_block(cpu, 0x80192C1Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C1Cu);
    psx_cyc_step(cpu, 0x14u);
    v0 = a0 << 16;  /* 0x80192C1C: 0x00041400 */
    /* fall through to block_80192C20 */
    st = GPU_IMAGE_TRANSFER_DMA_B80192C20; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C20:
    if (psx_slice_block(cpu, 0x80192C20u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C20u);
    v1 = (int32_t)(int16_t)psx_cyc_load_half(cpu, s1 + 4, 3, 0x20000u);  /* 0x80192C20: 0x86230004 */
    psx_cyc_step(cpu, 0x4u);
    v0 = (int32_t)v0 >> 16;  /* 0x80192C24: 0x00021403 */
    psx_cyc_step(cpu, 0xCu);
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));  /* 0x80192C28: 0x00620018 */
    psx_cyc_step(cpu, 0x20010u);
    cpu->write_half(s1 + 6, (uint16_t)a0);  /* 0x80192C2C: 0xA6240006 */
    psx_icache_fetch(cpu, 0x80192C30u);
    psx_cyc_step(cpu, 0x40u);
    a2 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80192C30: 0x00003012 */
    psx_cyc_step(cpu, 0x48u);
    v1 = a2 + 1;  /* 0x80192C34: 0x24C30001 */
    psx_cyc_step(cpu, 0xCu);
    v0 = (uint32_t)v1 >> 31;  /* 0x80192C38: 0x000317C2 */
    psx_cyc_step(cpu, 0xCu);
    v1 += v0;  /* 0x80192C3C: 0x00621821 */
    psx_icache_fetch(cpu, 0x80192C40u);
    psx_cyc_step(cpu, 0x18u);
    a0 = (int32_t)v1 >> 1;  /* 0x80192C40: 0x00032043 */
    psx_cyc_step(cpu, 0x10u);
    int cond_80192C44 = ((int32_t)a0 > 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x10008u);
    s0 = (int32_t)v1 >> 5;  /* 0x80192C48: 0x00038143 */
    if (cond_80192C44) {
        psx_check_interrupts_at(cpu, 0x80192C54u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192C54; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192C4Cu);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192C4C; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C4C:
    if (psx_slice_block(cpu, 0x80192C4Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C4Cu);
    psx_cyc_step(cpu, 0x0u);
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192C50u);
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x80192C50: 0x2402FFFF */
    psx_check_interrupts_at(cpu, 0x80192DE0u);
    st = GPU_IMAGE_TRANSFER_DMA_B80192DE0; break;  /* j */
    st = GPU_IMAGE_TRANSFER_DMA_B80192C54; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C54:
    if (psx_slice_block(cpu, 0x80192C54u, 11u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C54u);
    psx_cyc_step(cpu, 0x10009u);
    v1 = s0;  /* 0x80192C54: 0x02001821 */
    psx_cyc_step(cpu, 0xCu);
    v0 = v1 << 4;  /* 0x80192C58: 0x00031100 */
    psx_cyc_step(cpu, 0x10014u);
    s0 = a0 - v0;  /* 0x80192C5C: 0x00828023 */
    psx_icache_fetch(cpu, 0x80192C60u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192C60: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192C64: 0x8C428428 */
    psx_cyc_step(cpu, 0x100009u);
    s4 = v1;  /* 0x80192C68: 0x0060A021 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80192C6C: 0x8C420000 */
    psx_icache_fetch(cpu, 0x80192C70u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x04000000u;  /* 0x04000000 */  /* 0x80192C70: 0x3C030400 */
    psx_cyc_step(cpu, 0xCu);
    v0 &= v1;  /* 0x80192C74: 0x00431024 */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192C78 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192C7C: 0x00000000 */
    if (cond_80192C78) {
        psx_check_interrupts_at(cpu, 0x80192CB4u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192CB4; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192C80u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192C80; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C80:
    if (psx_slice_block(cpu, 0x80192C80u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C80u);
    psx_cyc_step(cpu, 0x80000u);
    s3 = 0x04000000u;  /* 0x04000000 */  /* 0x80192C80: 0x3C130400 */
    /* fall through to block_80192C84 */
    st = GPU_IMAGE_TRANSFER_DMA_B80192C84; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C84:
    if (psx_slice_block(cpu, 0x80192C84u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C84u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80192C8Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192C88: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801936E4u);
    cpu->pc = 0x801936E4u; return;  /* CPS jal -> cd_pump_watchdog (0x801936E4) */

    case GPU_IMAGE_TRANSFER_DMA_B80192C8C:
    if (psx_slice_block(cpu, 0x80192C8Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C8Cu);
    psx_cyc_step(cpu, 0x5u);
    int cond_80192C8C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192C90u);
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x80192C90: 0x2402FFFF */
    if (cond_80192C8C) {
        psx_check_interrupts_at(cpu, 0x80192DE0u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192DE0; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192C94u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192C94; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192C94:
    if (psx_slice_block(cpu, 0x80192C94u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80192C94u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192C94: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192C98: 0x8C428428 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192C9C: 0x00000000 */
    psx_icache_fetch(cpu, 0x80192CA0u);
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80192CA0: 0x8C420000 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192CA4: 0x00000000 */
    psx_cyc_step(cpu, 0x80004u);
    v0 &= s3;  /* 0x80192CA8: 0x00531024 */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192CAC = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80192CB0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192CB0: 0x00000000 */
    if (cond_80192CAC) {
        psx_check_interrupts_at(cpu, 0x80192C84u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192C84; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192CB4u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192CB4; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192CB4:
    if (psx_slice_block(cpu, 0x80192CB4u, 30u, 0)) return;
    psx_icache_fetch(cpu, 0x80192CB4u);
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192CB4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -31704, 3, 0x8u);  /* 0x80192CB8: 0x8C638428 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x04000000u;  /* 0x04000000 */  /* 0x80192CBC: 0x3C020400 */
    psx_icache_fetch(cpu, 0x80192CC0u);
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192CC0: 0xAC620000 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192CC4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -31708, 3, 0x8u);  /* 0x80192CC8: 0x8C638424 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x01000000u;  /* 0x01000000 */  /* 0x80192CCC: 0x3C020100 */
    psx_icache_fetch(cpu, 0x80192CD0u);
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192CD0: 0xAC620000 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192CD4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -31708, 3, 0x8u);  /* 0x80192CD8: 0x8C638424 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0xC0000000u;  /* 0xC0000000 */  /* 0x80192CDC: 0x3C02C000 */
    psx_icache_fetch(cpu, 0x80192CE0u);
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192CE0: 0xAC620000 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192CE4: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -31708, 3, 0x8u);  /* 0x80192CE8: 0x8C638424 */
    v0 = psx_cyc_load_word(cpu, s1, 2, 0x20000u);  /* 0x80192CEC: 0x8E220000 */
    psx_icache_fetch(cpu, 0x80192CF0u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192CF0: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192CF4: 0xAC620000 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192CF8: 0x3C03801C */
    v1 = psx_cyc_load_word(cpu, v1 + -31708, 3, 0x8u);  /* 0x80192CFC: 0x8C638424 */
    psx_icache_fetch(cpu, 0x80192D00u);
    v0 = psx_cyc_load_word(cpu, s1 + 4, 2, 0x20000u);  /* 0x80192D00: 0x8E220004 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D04: 0x00000000 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192D08: 0xAC620000 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192D0C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80192D10u);
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192D10: 0x8C428428 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D14: 0x00000000 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80192D18: 0x8C420000 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x08000000u;  /* 0x08000000 */  /* 0x80192D1C: 0x3C030800 */
    psx_icache_fetch(cpu, 0x80192D20u);
    psx_cyc_step(cpu, 0xCu);
    v0 &= v1;  /* 0x80192D20: 0x00431024 */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192D24 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D28: 0x00000000 */
    if (cond_80192D24) {
        psx_check_interrupts_at(cpu, 0x80192D60u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192D60; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D2Cu);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D2C; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D2C:
    if (psx_slice_block(cpu, 0x80192D2Cu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D2Cu);
    psx_cyc_step(cpu, 0x20000u);
    s1 = 0x08000000u;  /* 0x08000000 */  /* 0x80192D2C: 0x3C110800 */
    /* fall through to block_80192D30 */
    st = GPU_IMAGE_TRANSFER_DMA_B80192D30; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D30:
    if (psx_slice_block(cpu, 0x80192D30u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D30u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80192D38u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D34: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801936E4u);
    cpu->pc = 0x801936E4u; return;  /* CPS jal -> cd_pump_watchdog (0x801936E4) */

    case GPU_IMAGE_TRANSFER_DMA_B80192D38:
    if (psx_slice_block(cpu, 0x80192D38u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D38u);
    psx_cyc_step(cpu, 0x5u);
    int cond_80192D38 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x80192D3C: 0x2402FFFF */
    if (cond_80192D38) {
        psx_check_interrupts_at(cpu, 0x80192DE0u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192DE0; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D40u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D40; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D40:
    if (psx_slice_block(cpu, 0x80192D40u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D40u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192D40: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192D44: 0x8C428428 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D48: 0x00000000 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80192D4C: 0x8C420000 */
    psx_icache_fetch(cpu, 0x80192D50u);
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D50: 0x00000000 */
    psx_cyc_step(cpu, 0x20004u);
    v0 &= s1;  /* 0x80192D54: 0x00511024 */
    psx_cyc_step(cpu, 0x5u);
    int cond_80192D58 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D5C: 0x00000000 */
    if (cond_80192D58) {
        psx_check_interrupts_at(cpu, 0x80192D30u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192D30; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D60u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D60; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D60:
    if (psx_slice_block(cpu, 0x80192D60u, 4u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D60u);
    psx_cyc_step(cpu, 0x10000u);
    s0--;  /* 0x80192D60: 0x2610FFFF */
    psx_cyc_step(cpu, 0x5u);
    v0 = -1;  /* 0x80192D64: 0x2402FFFF */
    psx_cyc_step(cpu, 0x10004u);
    int cond_80192D68 = (s0 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x9u);
    v1 = -1;  /* 0x80192D6C: 0x2403FFFF */
    if (cond_80192D68) {
        psx_check_interrupts_at(cpu, 0x80192D90u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192D90; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D70u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D70; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D70:
    if (psx_slice_block(cpu, 0x80192D70u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D70u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192D70: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31708, 2, 0x4u);  /* 0x80192D74: 0x8C428424 */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80192D78: 0x00000000 */
    v0 = psx_cyc_load_word(cpu, v0, 2, 0x4u);  /* 0x80192D7C: 0x8C420000 */
    psx_icache_fetch(cpu, 0x80192D80u);
    psx_cyc_step(cpu, 0x10000u);
    s0--;  /* 0x80192D80: 0x2610FFFF */
    psx_cyc_step(cpu, 0x40004u);
    cpu->write_word(s2, v0);  /* 0x80192D84: 0xAE420000 */
    psx_cyc_step(cpu, 0x10008u);
    int cond_80192D88 = (s0 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x40000u);
    s2 += 4;  /* 0x80192D8C: 0x26520004 */
    if (cond_80192D88) {
        psx_check_interrupts_at(cpu, 0x80192D70u);
        st = GPU_IMAGE_TRANSFER_DMA_B80192D70; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D90u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D90; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D90:
    if (psx_slice_block(cpu, 0x80192D90u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D90u);
    psx_cyc_step(cpu, 0x100001u);
    int cond_80192D90 = (s4 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x04000000u;  /* 0x04000000 */  /* 0x80192D94: 0x3C030400 */
    if (cond_80192D90) {
        psx_check_interrupts_at(cpu, 0x80192DDCu);
        st = GPU_IMAGE_TRANSFER_DMA_B80192DDC; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192D98u);
    }
    st = GPU_IMAGE_TRANSFER_DMA_B80192D98; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192D98:
    if (psx_slice_block(cpu, 0x80192D98u, 17u, 0)) return;
    psx_icache_fetch(cpu, 0x80192D98u);
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192D98: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31704, 2, 0x4u);  /* 0x80192D9C: 0x8C428428 */
    psx_icache_fetch(cpu, 0x80192DA0u);
    psx_cyc_step(cpu, 0x8u);
    v1 |= 0x0003;  /* 0x80192DA0: 0x34630003 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v0, v1);  /* 0x80192DA4: 0xAC430000 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192DA8: 0x3C02801C */
    v0 = psx_cyc_load_word(cpu, v0 + -31700, 2, 0x4u);  /* 0x80192DAC: 0x8C42842C */
    psx_icache_fetch(cpu, 0x80192DB0u);
    psx_cyc_step(cpu, 0x10u);
    a0 = 0x01000000u;  /* 0x01000000 */  /* 0x80192DB0: 0x3C040100 */
    psx_cyc_step(cpu, 0x40004u);
    cpu->write_word(v0, s2);  /* 0x80192DB4: 0xAC520000 */
    psx_cyc_step(cpu, 0x100004u);
    v0 = s4 << 16;  /* 0x80192DB8: 0x00141400 */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192DBC: 0x3C03801C */
    psx_icache_fetch(cpu, 0x80192DC0u);
    v1 = psx_cyc_load_word(cpu, v1 + -31696, 3, 0x8u);  /* 0x80192DC0: 0x8C638430 */
    psx_cyc_step(cpu, 0x4u);
    v0 |= 0x0010;  /* 0x80192DC4: 0x34420010 */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192DC8: 0xAC620000 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192DCC: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80192DD0u);
    v0 = psx_cyc_load_word(cpu, v0 + -31692, 2, 0x4u);  /* 0x80192DD0: 0x8C428434 */
    psx_cyc_step(cpu, 0x10u);
    a0 |= 0x0200;  /* 0x80192DD4: 0x34840200 */
    psx_cyc_step(cpu, 0x14u);
    cpu->write_word(v0, a0);  /* 0x80192DD8: 0xAC440000 */
    /* fall through to block_80192DDC */
    st = GPU_IMAGE_TRANSFER_DMA_B80192DDC; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192DDC:
    if (psx_slice_block(cpu, 0x80192DDCu, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192DDCu);
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x80192DDC: 0x00001021 */
    /* fall through to block_80192DE0 */
    st = GPU_IMAGE_TRANSFER_DMA_B80192DE0; break;

    case GPU_IMAGE_TRANSFER_DMA_B80192DE0:
    if (psx_slice_block(cpu, 0x80192DE0u, 8u, 0)) return;
    psx_icache_fetch(cpu, 0x80192DE0u);
    ra = psx_cyc_load_word(cpu, sp + 36, 31, 0x20000000u);  /* 0x80192DE0: 0x8FBF0024 */
    s4 = psx_cyc_load_word(cpu, sp + 32, 20, 0x20000000u);  /* 0x80192DE4: 0x8FB40020 */
    s3 = psx_cyc_load_word(cpu, sp + 28, 19, 0x20000000u);  /* 0x80192DE8: 0x8FB3001C */
    s2 = psx_cyc_load_word(cpu, sp + 24, 18, 0x20000000u);  /* 0x80192DEC: 0x8FB20018 */
    psx_icache_fetch(cpu, 0x80192DF0u);
    s1 = psx_cyc_load_word(cpu, sp + 20, 17, 0x20000000u);  /* 0x80192DF0: 0x8FB10014 */
    s0 = psx_cyc_load_word(cpu, sp + 16, 16, 0x20000000u);  /* 0x80192DF4: 0x8FB00010 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_80192DF8 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x20000000u);
    sp += 40;  /* 0x80192DFC: 0x27BD0028 */
    psx_check_interrupts_at(cpu, jt_80192DF8);
    cpu->pc = jt_80192DF8; return;  /* CPS: jr $ra */
    }
  }
}

/* Read the unsigned command-tag byte at 0x801FAD68 + index. */
uint32_t gpu_tag_cmd_byte_get(uint32_t index)
{
  CPUState *cpu = clean_cpu_state();
  cpu->gpr[2] = br2_ld8(0x801FAD68u + index);
  psx_check_interrupts_at(cpu, cpu->gpr[31]);
  return cpu->gpr[2];
}

/* Send a GP0 command header followed by count words from a guest buffer.
 * The stores in both branch delay slots are intentional, including count=0.
 * Timing-faithful clean CPS transliteration of br2eu_func_80192E38
 * (generated/SLES_017.22_full_44.c, guest 0x80192E38): same per-instruction
 * cycle/icache/slice instrumentation as the generated twin
 * (gen_cps_clean.py --timing form). */
enum GPU_COMMAND_WORDS_SEND_state {
  GPU_COMMAND_WORDS_SEND_ENTRY = 0,   /* 0x80192E38 — fresh dispatch entry / default */
  GPU_COMMAND_WORDS_SEND_B80192E38,
  GPU_COMMAND_WORDS_SEND_B80192E50,
  GPU_COMMAND_WORDS_SEND_B80192E54,
  GPU_COMMAND_WORDS_SEND_B80192E70
};

static enum GPU_COMMAND_WORDS_SEND_state GPU_COMMAND_WORDS_SEND_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80192E50: return GPU_COMMAND_WORDS_SEND_B80192E50;
  case 0x80192E54: return GPU_COMMAND_WORDS_SEND_B80192E54;
  case 0x80192E70: return GPU_COMMAND_WORDS_SEND_B80192E70;
  default: return GPU_COMMAND_WORDS_SEND_ENTRY;
  }
}

void gpu_command_words_send(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum GPU_COMMAND_WORDS_SEND_state st;
  st = GPU_COMMAND_WORDS_SEND_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x80192E38, Size: 64 bytes, Blocks: 4 */

    case GPU_COMMAND_WORDS_SEND_ENTRY:
    case GPU_COMMAND_WORDS_SEND_B80192E38:
    if (psx_slice_block(cpu, 0x80192E38u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80192E38u);
    psx_cyc_step(cpu, 0x60u);
    a2 = a1 + -1;  /* 0x80192E38: 0x24A6FFFF */
    psx_cyc_step(cpu, 0x8u);
    v1 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192E3C: 0x3C03801C */
    psx_icache_fetch(cpu, 0x80192E40u);
    v1 = psx_cyc_load_word(cpu, v1 + -31704, 3, 0x8u);  /* 0x80192E40: 0x8C638428 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x04000000u;  /* 0x04000000 */  /* 0x80192E44: 0x3C020400 */
    psx_cyc_step(cpu, 0x21u);
    int cond_80192E48 = (a1 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v1, v0);  /* 0x80192E4C: 0xAC620000 */
    if (cond_80192E48) {
        psx_check_interrupts_at(cpu, 0x80192E70u);
        st = GPU_COMMAND_WORDS_SEND_B80192E70; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192E50u);
    }
    st = GPU_COMMAND_WORDS_SEND_B80192E50; break;

    case GPU_COMMAND_WORDS_SEND_B80192E50:
    if (psx_slice_block(cpu, 0x80192E50u, 1u, 0)) return;
    psx_icache_fetch(cpu, 0x80192E50u);
    psx_cyc_step(cpu, 0x21u);
    a1 = -1;  /* 0x80192E50: 0x2405FFFF */
    /* fall through to block_80192E54 */
    st = GPU_COMMAND_WORDS_SEND_B80192E54; break;

    case GPU_COMMAND_WORDS_SEND_B80192E54:
    if (psx_slice_block(cpu, 0x80192E54u, 7u, 0)) return;
    psx_icache_fetch(cpu, 0x80192E54u);
    v1 = psx_cyc_load_word(cpu, a0, 3, 0x10u);  /* 0x80192E54: 0x8C830000 */
    psx_cyc_step(cpu, 0x10u);
    a0 += 4;  /* 0x80192E58: 0x24840004 */
    psx_cyc_step(cpu, 0x4u);
    v0 = 0x801C0000u;  /* 0x801C0000 */  /* 0x80192E5C: 0x3C02801C */
    psx_icache_fetch(cpu, 0x80192E60u);
    v0 = psx_cyc_load_word(cpu, v0 + -31708, 2, 0x4u);  /* 0x80192E60: 0x8C428424 */
    psx_cyc_step(cpu, 0x40u);
    a2--;  /* 0x80192E64: 0x24C6FFFF */
    psx_cyc_step(cpu, 0x60u);
    int cond_80192E68 = (a2 != a1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0xCu);
    cpu->write_word(v0, v1);  /* 0x80192E6C: 0xAC430000 */
    if (cond_80192E68) {
        psx_check_interrupts_at(cpu, 0x80192E54u);
        st = GPU_COMMAND_WORDS_SEND_B80192E54; break;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80192E70u);
    }
    st = GPU_COMMAND_WORDS_SEND_B80192E70; break;

    case GPU_COMMAND_WORDS_SEND_B80192E70:
    if (psx_slice_block(cpu, 0x80192E70u, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x80192E70u);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_80192E70 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x5u);
    v0 = zero;  /* 0x80192E74: 0x00001021 */
    psx_check_interrupts_at(cpu, jt_80192E70);
    cpu->pc = jt_80192E70; return;  /* CPS: jr $ra */
    }
  }
}

/* This two-instruction entry falls through into gte_screen_init_defer.
 * Keep the HI result and multiply interlock, then dispatch the next guest PC.
 */
uint32_t gte_screen_init_hi_entry(void)
{
  CPUState *cpu = clean_cpu_state();
  cpu->gpr[14] = cpu->hi;
#ifdef PSX_ENABLE_BLOCK_CYCLES
  psx_muldiv_stall(cpu);
#endif
  cpu->pc = 0x80194478u;
  return cpu->gpr[2];
}
