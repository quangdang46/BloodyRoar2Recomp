/* gfx_emit_p07.c — clean-room ports for guest 0x8018E86C-0x8018F220.
 *
 * NOTE: despite the emit-worklist label, this range is NOT GTE/OT emitter
 * code — it is the tail of the printf/sprintf engine. The nine addrs are
 * CPS piece/alias entries into two large coroutine bodies:
 *
 *   - 0x8018E86C/0x8018E8CC/0x8018E8D0/0x8018E904/0x8018E910/0x8018EBC0/
 *     0x8018EBD4  -> br2eu_psx_alias_body_8018E590, alternate entries into
 *     printf_core (guest 0x8018E590).
 *   - 0x8018EF6C  -> br2eu_func_8018EF6C, the sprintf/packet engine core
 *     (121 blocks / 2164 bytes). sprintf_core_guest (0x8018EF60) spills
 *     a1-a3 and falls into it.
 *   - 0x8018F220  -> br2eu_psx_alias_body_8018EF6C, a mid-piece alias
 *     entry into the same engine (`lw v0,528(sp)`; `j 0x8018F244` with
 *     delay `ori v0,v0,0x20`).
 *
 * The seven printf_core piece entries are ported exactly like
 * gfx_emit_p06.c: each entry's own basic block(s) are transcribed op-by-op
 * from the generated alias body (generated/SLES_017.22_full_42.c) into
 * clean C operating on cpu->gpr[]; where the block terminates by jumping
 * into SHARED printf_core blocks that have no standalone clean body, the
 * terminator is expressed as psx_check_interrupts_at(resume) +
 * cpu->pc = resume-block + return — the same CPS tail-dispatch the
 * generated body uses, so the dispatcher resumes the generated alias body
 * at exactly that block with live $s0-$s7/$ra/$sp state preserved.
 * Check-free fallthrough continuations (0x8018E8CC->0x8018E8D0,
 * 0x8018E904->0x8018E910, 0x8018EBD4->0x8018EBE4) are inlined, matching
 * the generated fallthrough edges which carry no interrupt check. The two
 * jal blocks (0x8018EBC0 -> 0x8018EDEC, inlined
 * 0x8018EBE4 -> 0x8018ECF0) keep their `jal link` register write and
 * CPS-jal tail-dispatch verbatim.
 *
 * The two sprintf entries need no transcription: the whole engine body
 * already exists as the timing-faithful clean CPS transliteration
 * sprintf_core_engine_cps (game/recon_8018.c), which keeps the per-instruction
 * psx_cyc and psx_slice_block instrumentation and whose entry pc-switch
 * resumes at the matching block — the same wrapper shape gfx_emit_p08.c
 * uses for the gpu_pkt_cmd_* piece entries. Both addrs are registered in
 * CPS_CONTINUATION_PORTS (game/gen_clean_table.py) so their clean_table
 * entries emit CLEAN_ENT_CPS (flag 1): cpu->pc = entry addr on dispatch
 * (the pc-switch contract) and a non-ra cpu->pc yield is preserved on
 * return instead of being clobbered to $ra.
 *
 * Register map (MIPS): gpr[19]=s3 packed fmt flags (bit0='l' long,
 * bit2='h' short — matches printf_core's bVar5/bVar6), gpr[17]=s1 arg
 * cursor, gpr[18]=s2, gpr[22]=s6, gpr[23]=s7 fmt char cursor,
 * gpr[29]=sp, gpr[2]=v0, gpr[4]=a0, gpr[7]=a3, gpr[31]=ra.
 */
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "cpu_state.h"

extern void *guest_at(uint32_t addr);
extern uint32_t guest_of(const void *p);
extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);
extern uint8_t  br2_ld8(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st8(uint32_t a, uint8_t v);
extern void     br2_st16(uint32_t a, uint16_t v);
extern int      psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);
extern uint32_t br2_call_generated(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern void     sprintf_core_engine_cps(void);

#define DB16(a) (*(uint16_t *)guest_at(a))
#define DB32(a) (*(uint32_t *)guest_at(a))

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

/* CPS tail-dispatch into a shared printf_core/engine block: identical to
 * the generated `psx_check_interrupts_at(cpu, T); goto block_T` — the
 * check runs, then control leaves this host frame with cpu->pc = T so
 * the dispatcher resumes the generated alias body at that exact block. */
static uint32_t printf_tail_dispatch(CPUState *cpu, uint32_t target)
{
  psx_check_interrupts_at(cpu, target);
  cpu->pc = target;
  return v0;
}

/* ======== 0x8018e86c ======== */

/* printf_core_piece_e86c — mid-body arg-cursor advance piece (5 insns):
 *   s1 += 4; s2 = lw -4(s1); nop;
 *   bne s2,zero -> 0x8018E888 (taken) / 0x8018E880 (not taken), delay nop
 * Fetches the next vararg word into s2 and branches on it into the shared
 * flag-parse blocks. Disasm block_8018E86C (alias body). */
uint32_t printf_core_piece_e86c(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  s1 = s1 + 4;            /* addiu s1,s1,4 */
  s2 = br2_ld32(s1 - 4);  /* lw s2,-4(s1) */
  _bc = (s2 != zero);       /* bne s2,zero (delay: nop) */
  if (_bc) {
    psx_check_interrupts_at(cpu, 0x8018E888u);
    cpu->pc = 0x8018E888u;
  } else {
    psx_check_interrupts_at(cpu, 0x8018E880u);
    cpu->pc = 0x8018E880u;
  }
  return v0;
}

/* ======== 0x8018e8cc ======== */

/* printf_core_piece_e8cc — 'l'-length flag piece-entry: block is a single
 * `ori s3,s3,1` falling through into block_8018E8D0 (no interrupt check
 * on fallthrough — replicated by inlining). The shared block runs the
 * packed-flags width test: v0 = s3&1 (saved cond), delay v0 = s3&4;
 * bne -> 0x8018E8F4 (taken) else -> 0x8018E8DC (not taken).
 * Disasm blocks_8018E8CC/8018E8D0. */
uint32_t printf_core_piece_e8cc(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  s3 = s3 | 0x0001;       /* ori s3,s3,1 (E8CC) */
  /* fall through to block_8018E8D0 */
  v0 = s3 & 0x0001;        /* andi v0,s3,1 */
  _bc = (v0 != zero);         /* save branch cond */
  v0 = s3 & 0x0004;        /* delay: andi v0,s3,4 */
  if (_bc) {
    psx_check_interrupts_at(cpu, 0x8018E8F4u);
    cpu->pc = 0x8018E8F4u;
  } else {
    psx_check_interrupts_at(cpu, 0x8018E8DCu);
    cpu->pc = 0x8018E8DCu;
  }
  return v0;
}

/* ======== 0x8018e8d0 ======== */

/* printf_core_piece_e8d0 — packed-flags width test (alternate entry one
 * insn after the `ori s3,s3,1`): identical flag test as
 * printf_core_piece_e8cc minus the leading ori. Disasm block_8018E8D0. */
uint32_t printf_core_piece_e8d0(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  v0 = s3 & 0x0001;        /* andi v0,s3,1 */
  _bc = (v0 != zero);         /* save branch cond */
  v0 = s3 & 0x0004;        /* delay: andi v0,s3,4 */
  if (_bc) {
    psx_check_interrupts_at(cpu, 0x8018E8F4u);
    cpu->pc = 0x8018E8F4u;
  } else {
    psx_check_interrupts_at(cpu, 0x8018E8DCu);
    cpu->pc = 0x8018E8DCu;
  }
  return v0;
}

/* ======== 0x8018e904 ======== */

/* printf_core_piece_e904 — constant store + flag test (6 insns):
 *   a3 = 0x80125004 (lui 0x8012 / addiu +0x5004); sw a3,72(sp);
 *   fall through into block_8018E910 (no check — inlined). The shared
 *   block runs the same packed-flags width test branching to
 *   0x8018E934 (taken) / 0x8018E91C (not taken).
 * Disasm blocks_8018E904/8018E910. */
uint32_t printf_core_piece_e904(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  a3  = 0x80120000u;                  /* lui a3,0x8012 */
  a3 += 0x5004u;                      /* addiu a3,a3,0x5004 */
  br2_st32(sp + 72, a3);    /* sw a3,72(sp) */
  /* fall through to block_8018E910 */
  v0 = s3 & 0x0001;        /* andi v0,s3,1 */
  _bc = (v0 != zero);         /* save branch cond */
  v0 = s3 & 0x0004;        /* delay: andi v0,s3,4 */
  if (_bc) {
    psx_check_interrupts_at(cpu, 0x8018E934u);
    cpu->pc = 0x8018E934u;
  } else {
    psx_check_interrupts_at(cpu, 0x8018E91Cu);
    cpu->pc = 0x8018E91Cu;
  }
  return v0;
}

/* ======== 0x8018e910 ======== */

/* printf_core_piece_e910 — packed-flags width test (alternate entry
 * after the constant store): same flag test as printf_core_piece_e8d0
 * branching to 0x8018E934 / 0x8018E91C. Disasm block_8018E910. */
uint32_t printf_core_piece_e910(void)
{
  CPUState *cpu = clean_cpu_state();
  int _bc;
  v0 = s3 & 0x0001;        /* andi v0,s3,1 */
  _bc = (v0 != zero);         /* save branch cond */
  v0 = s3 & 0x0004;        /* delay: andi v0,s3,4 */
  if (_bc) {
    psx_check_interrupts_at(cpu, 0x8018E934u);
    cpu->pc = 0x8018E934u;
  } else {
    psx_check_interrupts_at(cpu, 0x8018E91Cu);
    cpu->pc = 0x8018E91Cu;
  }
  return v0;
}

/* ======== 0x8018ebc0 ======== */

/* printf_core_piece_ebc0 — emit-percent tail piece (2 insns): a lone
 * `jal 0x8018EDEC` (console_pct) with ra-link 0x8018EBC8 and a nop delay
 * slot, expressed as the CPS jal tail-dispatch the generated body uses:
 * ra is written before the check so the callee returns to block_8018EBC8.
 * Disasm block_8018EBC0. */
uint32_t printf_core_piece_ebc0(void)
{
  CPUState *cpu = clean_cpu_state();
  ra = 0x8018EBC8u;                  /* jal link */
  return printf_tail_dispatch(cpu, 0x8018EDECu); /* CPS jal -> 0x8018EDEC */
}

/* ======== 0x8018ebd4 ======== */

/* printf_core_piece_ebd4 — format-char advance piece (6 insns):
 *   a3 = lw 56(sp); a0 = lb 0(s7); a3 += 1; sw a3,56(sp);
 *   fall through into block_8018EBE4 (no check — inlined), a lone
 *   `jal 0x8018ECF0` with ra-link 0x8018EBEC.
 * Disasm blocks_8018EBD4/8018EBE4. */
uint32_t printf_core_piece_ebd4(void)
{
  CPUState *cpu = clean_cpu_state();
  a3  = br2_ld32(sp + 56);  /* lw a3,56(sp) */
  a0  = (uint32_t)(int32_t)(int8_t)br2_ld8(s7); /* lb a0,0(s7) */
  a3 += 1;                            /* addiu a3,a3,1 */
  br2_st32(sp + 56, a3);    /* sw a3,56(sp) */
  /* fall through to block_8018EBE4 */
  ra = 0x8018EBECu;                  /* jal link */
  return printf_tail_dispatch(cpu, 0x8018ECF0u); /* CPS jal -> 0x8018ECF0 */
}

/* ======== 0x8018ef6c / 0x8018f220 — sprintf engine entries ======== */

/* sprintf_core_engine — engine entry (guest 0x8018EF6C): the whole 121-
 * block body is already clean-ported as the timing-faithful CPS
 * transliteration sprintf_core_engine_cps (game/recon_8018.c); clean_try_dispatch
 * hands it cpu->pc = 0x8018EF6C (CLEAN_ENT_CPS) and its pc-switch falls
 * through to block_8018EF6C. Same wrapper shape as gfx_emit_p08.c's
 * gpu_pkt_cmd_* piece entries. */
void sprintf_core_engine(void)
{
  sprintf_core_engine_cps();
}

/* sprintf_core_engine_piece_f220 — mid-piece alias entry (guest
 * 0x8018F220): block_8018F220 (`lw v0,528(sp)`; `j 0x8018F244` delay
 * `ori v0,v0,0x20`) is a block leader inside sprintf_core_engine_cps's pc-switch,
 * so the same entry wrapper resumes it directly. */
void sprintf_core_engine_piece_f220(void)
{
  sprintf_core_engine_cps();
}
