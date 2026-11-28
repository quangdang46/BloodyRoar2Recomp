/* w2_e01.c — clean CPS ports of fighter_script_fsm piece-entries
 * (guest 0x80181FF8/0x80182090/0x801822D0/0x801823BC/0x80182690/
 *  0x80182740/0x8018287C/0x80182960, SLES_017.22_full_38.c).
 *
 * All eight addrs are CPS piece-entries inside the fighter_script_fsm
 * (guest 0x80181F20) continuation surface — reached via `cpu->pc = <addr>`
 * coroutine/branch dispatches, NOT ordinary `jr $ra` function entries.
 * They share ONE generated body (br2eu_func_80181F20 /
 * br2eu_psx_alias_body_80181F20, 215 blocks), so they share ONE clean
 * body below: fighter_script_fsm_cps() carries the full block_* / cpu->pc
 * continuation switch and is faithful op-by-op to the generated
 * transliteration (same guest ops, order, yield points; minus cycle/
 * icache/cosim/debug instrumentation). The eight guest addrs are routed
 * to it through game/clean_cps.map as CLEAN_ENT_CPS entries.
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

/* fighter_script_fsm_cps — clean CPS transliteration of br2eu_func_80181F20 (guest 0x80181f20)
 * from SLES_017.22_full_37.c. */
