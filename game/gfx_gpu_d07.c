#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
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


/* fixed_rsqrt_q12_zero_result — timing-faithful clean CPS transliteration
 * of br2eu_func_8019457C (generated/SLES_017.22_full_44.c, guest 0x8019457C).
 * Per-insn psx_cyc_step / psx_icache_fetch / psx_slice_block kept verbatim
 * (gen_cps_clean.py --timing form). */
void fixed_rsqrt_q12_zero_result(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x8019457C, Size: 8 bytes, Blocks: 1 */

block_8019457C:
    if (psx_slice_block(cpu, 0x8019457Cu, 2u, 0)) return;
    psx_icache_fetch(cpu, 0x8019457Cu);
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_8019457C = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_icache_fetch(cpu, 0x80194580u);
    psx_cyc_step(cpu, 0x5u);
    v0 = 0;  /* 0x80194580: 0x24020000 */
    psx_check_interrupts_at(cpu, jt_8019457C);
    cpu->pc = jt_8019457C; return;  /* CPS: jr $ra */
}


/* vec3_s32_h_normalize_store_tail — timing-faithful clean CPS
 * transliteration of br2eu_func_8019466C (generated/SLES_017.22_full_44.c,
 * guest 0x8019466C). Per-insn psx_cyc_step / psx_icache_fetch /
 * psx_slice_block kept verbatim (gen_cps_clean.py --timing form). */
enum VEC3_S32_H_NORMALIZE_STORE_TAIL_state {
  VEC3_S32_H_NORMALIZE_STORE_TAIL_ENTRY = 0,   /* 0x8019466C — fresh dispatch entry / default */
  VEC3_S32_H_NORMALIZE_STORE_TAIL_B8019466C,
  VEC3_S32_H_NORMALIZE_STORE_TAIL_B80194678
};

static enum VEC3_S32_H_NORMALIZE_STORE_TAIL_state VEC3_S32_H_NORMALIZE_STORE_TAIL_state_of(uint32_t pc)
{
  switch (pc) {
  case 0x80194678: return VEC3_S32_H_NORMALIZE_STORE_TAIL_B80194678;
  default: return VEC3_S32_H_NORMALIZE_STORE_TAIL_ENTRY;
  }
}

void vec3_s32_h_normalize_store_tail(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;


  enum VEC3_S32_H_NORMALIZE_STORE_TAIL_state st;
  st = VEC3_S32_H_NORMALIZE_STORE_TAIL_state_of(cpu->pc);
  cpu->pc = 0;
  for (;;) {
    switch (st) {
    /* Address: 0x8019466C, Size: 36 bytes, Blocks: 2 */

    case VEC3_S32_H_NORMALIZE_STORE_TAIL_ENTRY:
    case VEC3_S32_H_NORMALIZE_STORE_TAIL_B8019466C:
    if (psx_slice_block(cpu, 0x8019466Cu, 3u, 0)) return;
    psx_icache_fetch(cpu, 0x8019466Cu);
    psx_cyc_step(cpu, 0x80000081u);
    a3 = ra;  /* 0x8019466C: 0x03E03821 */
    psx_icache_fetch(cpu, 0x80194670u);
    psx_cyc_step(cpu, 0x80000000u);
    ra = 0x80194678u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x80194674: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80194690u);
    cpu->pc = 0x80194690u; return;  /* CPS jal -> gte_vec3_normalize (0x80194690) */

    case VEC3_S32_H_NORMALIZE_STORE_TAIL_B80194678:
    if (psx_slice_block(cpu, 0x80194678u, 6u, 0)) return;
    psx_icache_fetch(cpu, 0x80194678u);
    psx_cyc_step(cpu, 0x120u);
    cpu->write_half(a1, (uint16_t)t0);  /* 0x80194678: 0xA4A80000 */
    psx_cyc_step(cpu, 0x220u);
    cpu->write_half(a1 + 2, (uint16_t)t1);  /* 0x8019467C: 0xA4A90002 */
    psx_icache_fetch(cpu, 0x80194680u);
    psx_cyc_step(cpu, 0x420u);
    cpu->write_half(a1 + 4, (uint16_t)t2);  /* 0x80194680: 0xA4AA0004 */
    psx_cyc_step(cpu, 0x80000081u);
    ra = a3;  /* 0x80194684: 0x00E0F821 */
    psx_cyc_step(cpu, 0x80000001u);
    uint32_t jt_80194688 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    psx_cyc_step(cpu, 0x1u);
    /* nop */  /* 0x8019468C: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_80194688);
    cpu->pc = jt_80194688; return;  /* CPS: jr $ra */
    }
  }
}

