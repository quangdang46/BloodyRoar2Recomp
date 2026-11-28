/* cps_clean.c — AUTO-GENERATED clean CPS transliterations.
 * Regenerate:  python3 game/gen_cps_clean.py --file 0xADDR [0xADDR...]
 * Do NOT hand-edit — fix game/gen_cps_clean.py and regenerate.
 *
 * Each cps_<addr> is a faithful CPS transliteration of the generated
 * br2eu_func_* body: identical guest ops/order/yield points, minus cycle/
 * icache/cosim/debug instrumentation. Memory ops use the cpu->read_word /
 * cpu->write_word accessor family (MMIO-aware) so both main RAM and
 * 0x1F801xxx hardware regs resolve correctly. Dispatch addrs are registered
 * in game/clean_cps.map.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern int  psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);
extern void psx_restore_state_escape(void);

/* MIPS unaligned word accessors — faithful to psx_lwl/lwr/swl/swr but on the
 * MMIO-aware cpu read/write accessor path (no per-access cycle charge). */
static inline uint32_t br2_lwl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return (rt_value & 0x00FFFFFFu) | (word << 24);
        case 1: return (rt_value & 0x0000FFFFu) | (word << 16);
        case 2: return (rt_value & 0x000000FFu) | (word << 8);
        default: return word;
    }
}
static inline uint32_t br2_lwr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return word;
        case 1: return (rt_value & 0xFF000000u) | (word >> 8);
        case 2: return (rt_value & 0xFFFF0000u) | (word >> 16);
        default: return (rt_value & 0xFFFFFF00u) | (word >> 24);
    }
}
static inline void br2_swl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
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
static inline void br2_swr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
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
void cps_80138cec(void);
void cps_801393b8(void);
void cps_80139834(void);
void cps_80139954(void);
void cps_80139a0c(void);
void cps_80139d98(void);
void cps_8017bad4(void);

/* cps_80126178 — clean CPS transliteration of br2eu_func_80126178 (guest 0x80126178)
 * from SLES_017.22_full_00.c. */

/* cps_80126188 — clean CPS transliteration of br2eu_func_80126188 (guest 0x80126188)
 * from SLES_017.22_full_00.c. */

/* cps_80126194 — clean CPS transliteration of br2eu_func_80126194 (guest 0x80126194)
 * from SLES_017.22_full_00.c. */

/* cps_80126198 — clean CPS transliteration of br2eu_func_80126198 (guest 0x80126198)
 * from SLES_017.22_full_00.c. */

/* cps_8012619c — clean CPS transliteration of br2eu_func_8012619C (guest 0x8012619c)
 * from SLES_017.22_full_00.c. */

/* cps_801261c4 — clean CPS transliteration of br2eu_func_801261C4 (guest 0x801261c4)
 * from SLES_017.22_full_00.c. */

/* cps_801261d8 — clean CPS transliteration of br2eu_func_801261D8 (guest 0x801261d8)
 * from SLES_017.22_full_00.c. */

/* cps_801261f8 — clean CPS transliteration of br2eu_func_801261F8 (guest 0x801261f8)
 * from SLES_017.22_full_00.c. */

/* cps_8012621c — clean CPS transliteration of br2eu_func_8012621C (guest 0x8012621c)
 * from SLES_017.22_full_00.c. */

/* cps_80126220 — clean CPS transliteration of br2eu_func_80126220 (guest 0x80126220)
 * from SLES_017.22_full_00.c. */

/* cps_80126228 — clean CPS transliteration of br2eu_func_80126228 (guest 0x80126228)
 * from SLES_017.22_full_00.c. */

/* cps_80126234 — clean CPS transliteration of guest_main (br2eu_func_80126234) (guest 0x80126234)
 * from SLES_017.22_full_00.c. */

/* cps_8012625c — clean CPS transliteration of br2eu_func_8012625C (guest 0x8012625c)
 * from SLES_017.22_full_00.c. */

/* cps_80126260 — clean CPS transliteration of br2eu_func_80126260 (guest 0x80126260)
 * from SLES_017.22_full_00.c. */

/* cps_80126290 — clean CPS transliteration of br2eu_func_80126290 (guest 0x80126290)
 * from SLES_017.22_full_00.c. */

/* cps_801262c0 — clean CPS transliteration of br2eu_func_801262C0 (guest 0x801262c0)
 * from SLES_017.22_full_00.c. */

/* cps_801262c4 — clean CPS transliteration of br2eu_func_801262C4 (guest 0x801262c4)
 * from SLES_017.22_full_00.c. */

/* cps_801262f4 — clean CPS transliteration of br2eu_func_801262F4 (guest 0x801262f4)
 * from SLES_017.22_full_00.c. */

/* cps_80126324 — clean CPS transliteration of br2eu_func_80126324 (guest 0x80126324)
 * from SLES_017.22_full_00.c. */

/* cps_80126328 — clean CPS transliteration of br2eu_func_80126328 (guest 0x80126328)
 * from SLES_017.22_full_00.c. */

/* cps_80126348 — clean CPS transliteration of br2eu_func_80126348 (guest 0x80126348)
 * from SLES_017.22_full_00.c. */

/* cps_80126350 — clean CPS transliteration of br2eu_func_80126350 (guest 0x80126350)
 * from SLES_017.22_full_00.c. */

/* cps_80126358 — clean CPS transliteration of br2eu_func_80126358 (guest 0x80126358)
 * from SLES_017.22_full_00.c. */

/* cps_80126388 — clean CPS transliteration of br2eu_func_80126388 (guest 0x80126388)
 * from SLES_017.22_full_00.c. */

/* cps_801263bc — clean CPS transliteration of br2eu_func_801263BC (guest 0x801263bc)
 * from SLES_017.22_full_00.c. */

/* cps_801263c0 — clean CPS transliteration of br2eu_func_801263C0 (guest 0x801263c0)
 * from SLES_017.22_full_00.c. */

/* cps_801263ec — clean CPS transliteration of br2eu_func_801263EC (guest 0x801263ec)
 * from SLES_017.22_full_00.c. */

/* cps_80126420 — clean CPS transliteration of br2eu_func_80126420 (guest 0x80126420)
 * from SLES_017.22_full_00.c. */

/* cps_80126450 — clean CPS transliteration of br2eu_func_80126450 (guest 0x80126450)
 * from SLES_017.22_full_00.c. */

/* cps_80126484 — clean CPS transliteration of br2eu_func_80126484 (guest 0x80126484)
 * from SLES_017.22_full_00.c. */

/* cps_801264b4 — clean CPS transliteration of br2eu_func_801264B4 (guest 0x801264b4)
 * from SLES_017.22_full_00.c. */

/* cps_801264e8 — clean CPS transliteration of br2eu_func_801264E8 (guest 0x801264e8)
 * from SLES_017.22_full_00.c. */

/* cps_801264ec — clean CPS transliteration of br2eu_func_801264EC (guest 0x801264ec)
 * from SLES_017.22_full_00.c. */

/* cps_80126518 — clean CPS transliteration of br2eu_func_80126518 (guest 0x80126518)
 * from SLES_017.22_full_00.c. */

/* cps_8012651c — clean CPS transliteration of br2eu_func_8012651C (guest 0x8012651c)
 * from SLES_017.22_full_00.c. */

/* cps_8012652c — clean CPS transliteration of br2eu_func_8012652C (guest 0x8012652c)
 * from SLES_017.22_full_00.c. */

/* cps_80126548 — clean CPS transliteration of br2eu_func_80126548 (guest 0x80126548)
 * from SLES_017.22_full_00.c. */

/* cps_8012654c — clean CPS transliteration of br2eu_func_8012654C (guest 0x8012654c)
 * from SLES_017.22_full_00.c. */

/* cps_80126550 — clean CPS transliteration of br2eu_func_80126550 (guest 0x80126550)
 * from SLES_017.22_full_00.c. */

/* cps_8012657c — clean CPS transliteration of br2eu_func_8012657C (guest 0x8012657c)
 * from SLES_017.22_full_00.c. */

/* cps_801265ac — clean CPS transliteration of br2eu_func_801265AC (guest 0x801265ac)
 * from SLES_017.22_full_00.c. */

/* cps_801265b8 — clean CPS transliteration of br2eu_func_801265B8 (guest 0x801265b8)
 * from SLES_017.22_full_00.c. */

/* cps_801265c0 — clean CPS transliteration of br2eu_func_801265C0 (guest 0x801265c0)
 * from SLES_017.22_full_00.c. */

/* cps_801265dc — clean CPS transliteration of br2eu_func_801265DC (guest 0x801265dc)
 * from SLES_017.22_full_00.c. */

/* cps_801265e0 — clean CPS transliteration of br2eu_func_801265E0 (guest 0x801265e0)
 * from SLES_017.22_full_00.c. */

/* cps_801265e4 — clean CPS transliteration of br2eu_func_801265E4 (guest 0x801265e4)
 * from SLES_017.22_full_00.c. */

/* cps_80126610 — clean CPS transliteration of br2eu_func_80126610 (guest 0x80126610)
 * from SLES_017.22_full_00.c. */

/* cps_8012661c — clean CPS transliteration of br2eu_func_8012661C (guest 0x8012661c)
 * from SLES_017.22_full_00.c. */

/* cps_80126640 — clean CPS transliteration of br2eu_func_80126640 (guest 0x80126640)
 * from SLES_017.22_full_00.c. */

/* cps_80126670 — clean CPS transliteration of br2eu_func_80126670 (guest 0x80126670)
 * from SLES_017.22_full_00.c. */

/* cps_80126674 — clean CPS transliteration of br2eu_func_80126674 (guest 0x80126674)
 * from SLES_017.22_full_00.c. */

/* cps_801266a0 — clean CPS transliteration of br2eu_func_801266A0 (guest 0x801266a0)
 * from SLES_017.22_full_00.c. */

/* cps_801266a4 — clean CPS transliteration of br2eu_func_801266A4 (guest 0x801266a4)
 * from SLES_017.22_full_00.c. */

/* cps_801266b4 — clean CPS transliteration of br2eu_func_801266B4 (guest 0x801266b4)
 * from SLES_017.22_full_00.c. */

/* cps_801266d4 — clean CPS transliteration of br2eu_func_801266D4 (guest 0x801266d4)
 * from SLES_017.22_full_00.c. */

/* cps_801266d8 — clean CPS transliteration of br2eu_func_801266D8 (guest 0x801266d8)
 * from SLES_017.22_full_00.c. */

/* cps_801266f0 — clean CPS transliteration of br2eu_func_801266F0 (guest 0x801266f0)
 * from SLES_017.22_full_00.c. */

/* cps_801266f8 — clean CPS transliteration of br2eu_func_801266F8 (guest 0x801266f8)
 * from SLES_017.22_full_00.c. */

/* cps_80126704 — clean CPS transliteration of br2eu_func_80126704 (guest 0x80126704)
 * from SLES_017.22_full_00.c. */

/* cps_80126734 — clean CPS transliteration of br2eu_func_80126734 (guest 0x80126734)
 * from SLES_017.22_full_00.c. */

/* cps_80126740 — clean CPS transliteration of br2eu_func_80126740 (guest 0x80126740)
 * from SLES_017.22_full_00.c. */

/* cps_80126764 — clean CPS transliteration of br2eu_func_80126764 (guest 0x80126764)
 * from SLES_017.22_full_00.c. */

/* cps_80126794 — clean CPS transliteration of br2eu_func_80126794 (guest 0x80126794)
 * from SLES_017.22_full_00.c. */

/* cps_801267c8 — clean CPS transliteration of br2eu_func_801267C8 (guest 0x801267c8)
 * from SLES_017.22_full_00.c. */

/* cps_801267cc — clean CPS transliteration of br2eu_func_801267CC (guest 0x801267cc)
 * from SLES_017.22_full_00.c. */

/* cps_801267f8 — clean CPS transliteration of br2eu_func_801267F8 (guest 0x801267f8)
 * from SLES_017.22_full_00.c. */

/* cps_801267fc — clean CPS transliteration of br2eu_func_801267FC (guest 0x801267fc)
 * from SLES_017.22_full_00.c. */

/* cps_80126814 — clean CPS transliteration of br2eu_func_80126814 (guest 0x80126814)
 * from SLES_017.22_full_00.c. */

/* cps_80126828 — clean CPS transliteration of br2eu_func_80126828 (guest 0x80126828)
 * from SLES_017.22_full_00.c. */

/* cps_80126840 — clean CPS transliteration of br2eu_func_80126840 (guest 0x80126840)
 * from SLES_017.22_full_00.c. */

/* cps_80126854 — clean CPS transliteration of br2eu_func_80126854 (guest 0x80126854)
 * from SLES_017.22_full_00.c. */

/* cps_80126858 — clean CPS transliteration of br2eu_func_80126858 (guest 0x80126858)
 * from SLES_017.22_full_00.c. */

/* cps_80126888 — clean CPS transliteration of br2eu_func_80126888 (guest 0x80126888)
 * from SLES_017.22_full_00.c. */

/* cps_801268b8 — clean CPS transliteration of br2eu_func_801268B8 (guest 0x801268b8)
 * from SLES_017.22_full_00.c. */

/* cps_801268bc — clean CPS transliteration of br2eu_func_801268BC (guest 0x801268bc)
 * from SLES_017.22_full_00.c. */

/* cps_801268c4 — clean CPS transliteration of br2eu_func_801268C4 (guest 0x801268c4)
 * from SLES_017.22_full_00.c. */

/* cps_801268e8 — clean CPS transliteration of br2eu_func_801268E8 (guest 0x801268e8)
 * from SLES_017.22_full_00.c. */

/* cps_80126918 — clean CPS transliteration of br2eu_func_80126918 (guest 0x80126918)
 * from SLES_017.22_full_00.c. */

/* cps_8012691c — clean CPS transliteration of br2eu_func_8012691C (guest 0x8012691c)
 * from SLES_017.22_full_00.c. */

/* cps_80126948 — clean CPS transliteration of br2eu_func_80126948 (guest 0x80126948)
 * from SLES_017.22_full_00.c. */

/* cps_80126978 — clean CPS transliteration of br2eu_func_80126978 (guest 0x80126978)
 * from SLES_017.22_full_00.c. */

/* cps_801269a8 — clean CPS transliteration of br2eu_func_801269A8 (guest 0x801269a8)
 * from SLES_017.22_full_00.c. */

/* cps_801269d8 — clean CPS transliteration of br2eu_func_801269D8 (guest 0x801269d8)
 * from SLES_017.22_full_00.c. */

/* cps_80126a08 — clean CPS transliteration of br2eu_func_80126A08 (guest 0x80126a08)
 * from SLES_017.22_full_00.c. */

/* cps_80126a38 — clean CPS transliteration of br2eu_func_80126A38 (guest 0x80126a38)
 * from SLES_017.22_full_00.c. */

/* cps_80126ea8 — clean CPS transliteration of br2eu_func_80126EA8 (guest 0x80126ea8)
 * from SLES_017.22_full_00.c. */

/* cps_80126ee0 — clean CPS transliteration of br2eu_func_80126EE0 (guest 0x80126ee0)
 * from SLES_017.22_full_00.c. */

/* cps_80126ee8 — clean CPS transliteration of br2eu_func_80126EE8 (guest 0x80126ee8)
 * from SLES_017.22_full_00.c. */

/* cps_80126eec — clean CPS transliteration of br2eu_func_80126EEC (guest 0x80126eec)
 * from SLES_017.22_full_00.c. */

/* cps_801279c0 — clean CPS transliteration of br2eu_func_801279C0 (guest 0x801279c0)
 * from SLES_017.22_full_00.c. */

/* cps_80127b4c — clean CPS transliteration of br2eu_func_80127B4C (guest 0x80127b4c)
 * from SLES_017.22_full_00.c. */

/* cps_80128428 — clean CPS transliteration of br2eu_func_80128428 (guest 0x80128428)
 * from SLES_017.22_full_00.c. */

/* cps_8012844c — clean CPS transliteration of br2eu_func_8012844C (guest 0x8012844c)
 * from SLES_017.22_full_00.c. */

/* cps_80128458 — clean CPS transliteration of br2eu_func_80128458 (guest 0x80128458)
 * from SLES_017.22_full_00.c. */

/* cps_801284ac — clean CPS transliteration of br2eu_func_801284AC (guest 0x801284ac)
 * from SLES_017.22_full_00.c. */

/* cps_801284b4 — clean CPS transliteration of br2eu_func_801284B4 (guest 0x801284b4)
 * from SLES_017.22_full_00.c. */

/* cps_80128504 — clean CPS transliteration of br2eu_func_80128504 (guest 0x80128504)
 * from SLES_017.22_full_00.c. */

/* cps_80128520 — clean CPS transliteration of br2eu_func_80128520 (guest 0x80128520)
 * from SLES_017.22_full_00.c. */

/* cps_80128558 — clean CPS transliteration of br2eu_func_80128558 (guest 0x80128558)
 * from SLES_017.22_full_00.c. */

/* cps_80128588 — clean CPS transliteration of br2eu_func_80128588 (guest 0x80128588)
 * from SLES_017.22_full_00.c. */

/* cps_801285f4 — clean CPS transliteration of br2eu_func_801285F4 (guest 0x801285f4)
 * from SLES_017.22_full_00.c. */

/* cps_80128624 — clean CPS transliteration of br2eu_func_80128624 (guest 0x80128624)
 * from SLES_017.22_full_00.c. */

/* cps_80128660 — clean CPS transliteration of br2eu_func_80128660 (guest 0x80128660)
 * from SLES_017.22_full_00.c. */

/* cps_801286cc — clean CPS transliteration of br2eu_func_801286CC (guest 0x801286cc)
 * from SLES_017.22_full_00.c. */

/* cps_80128738 — clean CPS transliteration of br2eu_func_80128738 (guest 0x80128738)
 * from SLES_017.22_full_00.c. */

/* cps_801287a4 — clean CPS transliteration of br2eu_func_801287A4 (guest 0x801287a4)
 * from SLES_017.22_full_00.c. */

/* cps_80128814 — clean CPS transliteration of br2eu_func_80128814 (guest 0x80128814)
 * from SLES_017.22_full_00.c. */

/* cps_80128880 — clean CPS transliteration of br2eu_func_80128880 (guest 0x80128880)
 * from SLES_017.22_full_00.c. */

/* cps_801288f0 — clean CPS transliteration of br2eu_func_801288F0 (guest 0x801288f0)
 * from SLES_017.22_full_00.c. */

/* cps_80128960 — clean CPS transliteration of br2eu_func_80128960 (guest 0x80128960)
 * from SLES_017.22_full_00.c. */

/* cps_801289d0 — clean CPS transliteration of br2eu_func_801289D0 (guest 0x801289d0)
 * from SLES_017.22_full_00.c. */

/* cps_801289f8 — clean CPS transliteration of br2eu_func_801289F8 (guest 0x801289f8)
 * from SLES_017.22_full_00.c. */

/* cps_80128a44 — clean CPS transliteration of br2eu_func_80128A44 (guest 0x80128a44)
 * from SLES_017.22_full_00.c. */

/* cps_80128a54 — clean CPS transliteration of br2eu_func_80128A54 (guest 0x80128a54)
 * from SLES_017.22_full_00.c. */

/* cps_80128ab4 — clean CPS transliteration of br2eu_func_80128AB4 (guest 0x80128ab4)
 * from SLES_017.22_full_00.c. */

/* cps_80128ac0 — clean CPS transliteration of br2eu_func_80128AC0 (guest 0x80128ac0)
 * from SLES_017.22_full_01.c. */

/* cps_80128b9c — clean CPS transliteration of br2eu_func_80128B9C (guest 0x80128b9c)
 * from SLES_017.22_full_01.c. */

/* cps_80128c0c — clean CPS transliteration of br2eu_func_80128C0C (guest 0x80128c0c)
 * from SLES_017.22_full_01.c. */

/* cps_80128c10 — clean CPS transliteration of br2eu_func_80128C10 (guest 0x80128c10)
 * from SLES_017.22_full_01.c. */

/* cps_80128c68 — clean CPS transliteration of br2eu_func_80128C68 (guest 0x80128c68)
 * from SLES_017.22_full_01.c. */

/* cps_80128c88 — clean CPS transliteration of br2eu_func_80128C88 (guest 0x80128c88)
 * from SLES_017.22_full_01.c. */

/* cps_80128cf8 — clean CPS transliteration of br2eu_func_80128CF8 (guest 0x80128cf8)
 * from SLES_017.22_full_01.c. */

/* cps_80128cfc — clean CPS transliteration of br2eu_func_80128CFC (guest 0x80128cfc)
 * from SLES_017.22_full_01.c. */

/* cps_80128d00 — clean CPS transliteration of br2eu_func_80128D00 (guest 0x80128d00)
 * from SLES_017.22_full_01.c. */

/* cps_80128d04 — clean CPS transliteration of br2eu_func_80128D04 (guest 0x80128d04)
 * from SLES_017.22_full_01.c. */

/* cps_80128d18 — clean CPS transliteration of br2eu_func_80128D18 (guest 0x80128d18)
 * from SLES_017.22_full_01.c. */

/* cps_80128d5c — clean CPS transliteration of br2eu_func_80128D5C (guest 0x80128d5c)
 * from SLES_017.22_full_01.c. */

/* cps_80128d74 — clean CPS transliteration of br2eu_func_80128D74 (guest 0x80128d74)
 * from SLES_017.22_full_01.c. */

/* cps_80128d78 — clean CPS transliteration of br2eu_func_80128D78 (guest 0x80128d78)
 * from SLES_017.22_full_01.c. */

/* cps_80128d7c — clean CPS transliteration of br2eu_func_80128D7C (guest 0x80128d7c)
 * from SLES_017.22_full_01.c. */

/* cps_80128dcc — clean CPS transliteration of br2eu_func_80128DCC (guest 0x80128dcc)
 * from SLES_017.22_full_01.c. */

/* cps_80128dec — clean CPS transliteration of br2eu_func_80128DEC (guest 0x80128dec)
 * from SLES_017.22_full_01.c. */

/* cps_80128e54 — clean CPS transliteration of br2eu_func_80128E54 (guest 0x80128e54)
 * from SLES_017.22_full_01.c. */

/* cps_80128e64 — clean CPS transliteration of br2eu_func_80128E64 (guest 0x80128e64)
 * from SLES_017.22_full_01.c. */

/* cps_80128e74 — clean CPS transliteration of br2eu_func_80128E74 (guest 0x80128e74)
 * from SLES_017.22_full_01.c. */

/* cps_80128eb4 — clean CPS transliteration of br2eu_func_80128EB4 (guest 0x80128eb4)
 * from SLES_017.22_full_01.c. */

/* cps_80128edc — clean CPS transliteration of br2eu_func_80128EDC (guest 0x80128edc)
 * from SLES_017.22_full_01.c. */

/* cps_80128ee4 — clean CPS transliteration of br2eu_func_80128EE4 (guest 0x80128ee4)
 * from SLES_017.22_full_01.c. */

/* cps_80128f50 — clean CPS transliteration of br2eu_func_80128F50 (guest 0x80128f50)
 * from SLES_017.22_full_01.c. */

/* cps_80128f58 — clean CPS transliteration of br2eu_func_80128F58 (guest 0x80128f58)
 * from SLES_017.22_full_01.c. */

/* cps_80128f9c — clean CPS transliteration of br2eu_func_80128F9C (guest 0x80128f9c)
 * from SLES_017.22_full_01.c. */

/* cps_80128fa0 — clean CPS transliteration of br2eu_func_80128FA0 (guest 0x80128fa0)
 * from SLES_017.22_full_01.c. */

/* cps_80128fa4 — clean CPS transliteration of br2eu_func_80128FA4 (guest 0x80128fa4)
 * from SLES_017.22_full_01.c. */

/* cps_80128fa8 — clean CPS transliteration of br2eu_func_80128FA8 (guest 0x80128fa8)
 * from SLES_017.22_full_01.c. */

/* cps_80128fac — clean CPS transliteration of br2eu_func_80128FAC (guest 0x80128fac)
 * from SLES_017.22_full_01.c. */

/* cps_80128fb0 — clean CPS transliteration of br2eu_func_80128FB0 (guest 0x80128fb0)
 * from SLES_017.22_full_01.c. */

/* cps_80128fb8 — clean CPS transliteration of br2eu_func_80128FB8 (guest 0x80128fb8)
 * from SLES_017.22_full_01.c. */

/* cps_80128fd4 — clean CPS transliteration of br2eu_func_80128FD4 (guest 0x80128fd4)
 * from SLES_017.22_full_01.c. */

/* cps_80128ff8 — clean CPS transliteration of br2eu_func_80128FF8 (guest 0x80128ff8)
 * from SLES_017.22_full_01.c. */

/* cps_80129050 — clean CPS transliteration of br2eu_func_80129050 (guest 0x80129050)
 * from SLES_017.22_full_01.c. */

/* cps_801290cc — clean CPS transliteration of br2eu_func_801290CC (guest 0x801290cc)
 * from SLES_017.22_full_01.c. */

/* cps_80129148 — clean CPS transliteration of br2eu_func_80129148 (guest 0x80129148)
 * from SLES_017.22_full_01.c. */

/* cps_80129190 — clean CPS transliteration of br2eu_func_80129190 (guest 0x80129190)
 * from SLES_017.22_full_01.c. */

/* cps_801291c8 — clean CPS transliteration of br2eu_func_801291C8 (guest 0x801291c8)
 * from SLES_017.22_full_01.c. */

/* cps_801291e4 — clean CPS transliteration of br2eu_func_801291E4 (guest 0x801291e4)
 * from SLES_017.22_full_01.c. */

/* cps_80129248 — clean CPS transliteration of br2eu_func_80129248 (guest 0x80129248)
 * from SLES_017.22_full_01.c. */

/* cps_801292c8 — clean CPS transliteration of br2eu_func_801292C8 (guest 0x801292c8)
 * from SLES_017.22_full_01.c. */

/* cps_80129348 — clean CPS transliteration of br2eu_func_80129348 (guest 0x80129348)
 * from SLES_017.22_full_01.c. */

/* cps_801293c4 — clean CPS transliteration of br2eu_func_801293C4 (guest 0x801293c4)
 * from SLES_017.22_full_01.c. */

/* cps_801293cc — clean CPS transliteration of br2eu_func_801293CC (guest 0x801293cc)
 * from SLES_017.22_full_01.c. */

/* cps_801293f4 — clean CPS transliteration of br2eu_func_801293F4 (guest 0x801293f4)
 * from SLES_017.22_full_01.c. */

/* cps_80129444 — clean CPS transliteration of br2eu_func_80129444 (guest 0x80129444)
 * from SLES_017.22_full_01.c. */

/* cps_80129450 — clean CPS transliteration of br2eu_func_80129450 (guest 0x80129450)
 * from SLES_017.22_full_01.c. */

/* cps_801294d4 — clean CPS transliteration of br2eu_func_801294D4 (guest 0x801294d4)
 * from SLES_017.22_full_01.c. */

/* cps_80129558 — clean CPS transliteration of br2eu_func_80129558 (guest 0x80129558)
 * from SLES_017.22_full_01.c. */

/* cps_801295bc — clean CPS transliteration of br2eu_func_801295BC (guest 0x801295bc)
 * from SLES_017.22_full_01.c. */

/* cps_801295e0 — clean CPS transliteration of br2eu_func_801295E0 (guest 0x801295e0)
 * from SLES_017.22_full_01.c. */

/* cps_801295f0 — clean CPS transliteration of br2eu_func_801295F0 (guest 0x801295f0)
 * from SLES_017.22_full_01.c. */

/* cps_8012960c — clean CPS transliteration of br2eu_func_8012960C (guest 0x8012960c)
 * from SLES_017.22_full_01.c. */

/* cps_80129610 — clean CPS transliteration of br2eu_func_80129610 (guest 0x80129610)
 * from SLES_017.22_full_01.c. */

/* cps_80129628 — clean CPS transliteration of br2eu_func_80129628 (guest 0x80129628)
 * from SLES_017.22_full_01.c. */

/* cps_80129640 — clean CPS transliteration of br2eu_func_80129640 (guest 0x80129640)
 * from SLES_017.22_full_01.c. */

/* cps_80129648 — clean CPS transliteration of br2eu_func_80129648 (guest 0x80129648)
 * from SLES_017.22_full_01.c. */

/* cps_80129664 — clean CPS transliteration of br2eu_func_80129664 (guest 0x80129664)
 * from SLES_017.22_full_01.c. */

/* cps_801296f0 — clean CPS transliteration of br2eu_func_801296F0 (guest 0x801296f0)
 * from SLES_017.22_full_01.c. */

/* cps_80129750 — clean CPS transliteration of br2eu_func_80129750 (guest 0x80129750)
 * from SLES_017.22_full_01.c. */

/* cps_80129778 — clean CPS transliteration of br2eu_func_80129778 (guest 0x80129778)
 * from SLES_017.22_full_01.c. */

/* cps_8012977c — clean CPS transliteration of br2eu_func_8012977C (guest 0x8012977c)
 * from SLES_017.22_full_01.c. */

/* cps_80129788 — clean CPS transliteration of br2eu_func_80129788 (guest 0x80129788)
 * from SLES_017.22_full_01.c. */

/* cps_8012979c — clean CPS transliteration of br2eu_func_8012979C (guest 0x8012979c)
 * from SLES_017.22_full_01.c. */

/* cps_801297b0 — clean CPS transliteration of br2eu_func_801297B0 (guest 0x801297b0)
 * from SLES_017.22_full_01.c. */

/* cps_80129800 — clean CPS transliteration of br2eu_func_80129800 (guest 0x80129800)
 * from SLES_017.22_full_01.c. */

/* cps_8012987c — clean CPS transliteration of br2eu_func_8012987C (guest 0x8012987c)
 * from SLES_017.22_full_01.c. */

/* cps_8012988c — clean CPS transliteration of br2eu_func_8012988C (guest 0x8012988c)
 * from SLES_017.22_full_01.c. */

/* cps_80129890 — clean CPS transliteration of br2eu_func_80129890 (guest 0x80129890)
 * from SLES_017.22_full_01.c. */

/* cps_801298bc — clean CPS transliteration of br2eu_func_801298BC (guest 0x801298bc)
 * from SLES_017.22_full_01.c. */

/* cps_801298f8 — clean CPS transliteration of br2eu_func_801298F8 (guest 0x801298f8)
 * from SLES_017.22_full_01.c. */

/* cps_801298fc — clean CPS transliteration of br2eu_func_801298FC (guest 0x801298fc)
 * from SLES_017.22_full_01.c. */

/* cps_80129918 — clean CPS transliteration of br2eu_func_80129918 (guest 0x80129918)
 * from SLES_017.22_full_01.c. */

/* cps_801299a8 — clean CPS transliteration of br2eu_func_801299A8 (guest 0x801299a8)
 * from SLES_017.22_full_01.c. */

/* cps_80129a38 — clean CPS transliteration of br2eu_func_80129A38 (guest 0x80129a38)
 * from SLES_017.22_full_01.c. */

/* cps_80129a3c — clean CPS transliteration of br2eu_func_80129A3C (guest 0x80129a3c)
 * from SLES_017.22_full_01.c. */

/* cps_80129ac8 — clean CPS transliteration of br2eu_func_80129AC8 (guest 0x80129ac8)
 * from SLES_017.22_full_01.c. */

/* cps_80129ae0 — clean CPS transliteration of br2eu_func_80129AE0 (guest 0x80129ae0)
 * from SLES_017.22_full_01.c. */

/* cps_80129b58 — clean CPS transliteration of br2eu_func_80129B58 (guest 0x80129b58)
 * from SLES_017.22_full_01.c. */

/* cps_80129be8 — clean CPS transliteration of br2eu_func_80129BE8 (guest 0x80129be8)
 * from SLES_017.22_full_01.c. */

/* cps_80129bec — clean CPS transliteration of br2eu_func_80129BEC (guest 0x80129bec)
 * from SLES_017.22_full_01.c. */

/* cps_80129c7c — clean CPS transliteration of br2eu_func_80129C7C (guest 0x80129c7c)
 * from SLES_017.22_full_01.c. */

/* cps_80129c80 — clean CPS transliteration of br2eu_func_80129C80 (guest 0x80129c80)
 * from SLES_017.22_full_01.c. */

/* cps_80129c9c — clean CPS transliteration of br2eu_func_80129C9C (guest 0x80129c9c)
 * from SLES_017.22_full_01.c. */

/* cps_80129cbc — clean CPS transliteration of br2eu_func_80129CBC (guest 0x80129cbc)
 * from SLES_017.22_full_01.c. */

/* cps_80129d10 — clean CPS transliteration of br2eu_func_80129D10 (guest 0x80129d10)
 * from SLES_017.22_full_01.c. */

/* cps_80129d14 — clean CPS transliteration of br2eu_func_80129D14 (guest 0x80129d14)
 * from SLES_017.22_full_01.c. */

/* cps_80129d1c — clean CPS transliteration of br2eu_func_80129D1C (guest 0x80129d1c)
 * from SLES_017.22_full_01.c. */

/* cps_80129d3c — clean CPS transliteration of br2eu_func_80129D3C (guest 0x80129d3c)
 * from SLES_017.22_full_01.c. */

/* cps_80129da8 — clean CPS transliteration of br2eu_func_80129DA8 (guest 0x80129da8)
 * from SLES_017.22_full_01.c. */

/* cps_80129dac — clean CPS transliteration of br2eu_func_80129DAC (guest 0x80129dac)
 * from SLES_017.22_full_01.c. */

/* cps_80129dd8 — clean CPS transliteration of br2eu_func_80129DD8 (guest 0x80129dd8)
 * from SLES_017.22_full_01.c. */

/* cps_80129ed8 — clean CPS transliteration of br2eu_func_80129ED8 (guest 0x80129ed8)
 * from SLES_017.22_full_01.c. */

/* cps_80129ef0 — clean CPS transliteration of br2eu_func_80129EF0 (guest 0x80129ef0)
 * from SLES_017.22_full_01.c. */

/* cps_80129f70 — clean CPS transliteration of br2eu_func_80129F70 (guest 0x80129f70)
 * from SLES_017.22_full_01.c. */

/* cps_80129fa8 — clean CPS transliteration of br2eu_func_80129FA8 (guest 0x80129fa8)
 * from SLES_017.22_full_01.c. */

/* cps_8012a00c — clean CPS transliteration of br2eu_func_8012A00C (guest 0x8012a00c)
 * from SLES_017.22_full_01.c. */

/* cps_8012a0a8 — clean CPS transliteration of br2eu_func_8012A0A8 (guest 0x8012a0a8)
 * from SLES_017.22_full_01.c. */

/* cps_8012a144 — clean CPS transliteration of br2eu_func_8012A144 (guest 0x8012a144)
 * from SLES_017.22_full_01.c. */

/* cps_8012a1e4 — clean CPS transliteration of br2eu_func_8012A1E4 (guest 0x8012a1e4)
 * from SLES_017.22_full_01.c. */

/* cps_8012a284 — clean CPS transliteration of br2eu_func_8012A284 (guest 0x8012a284)
 * from SLES_017.22_full_01.c. */

/* cps_8012a328 — clean CPS transliteration of br2eu_func_8012A328 (guest 0x8012a328)
 * from SLES_017.22_full_01.c. */

/* cps_8012a3c8 — clean CPS transliteration of br2eu_func_8012A3C8 (guest 0x8012a3c8)
 * from SLES_017.22_full_01.c. */

/* cps_8012a470 — clean CPS transliteration of br2eu_func_8012A470 (guest 0x8012a470)
 * from SLES_017.22_full_01.c. */

/* cps_8012a514 — clean CPS transliteration of br2eu_func_8012A514 (guest 0x8012a514)
 * from SLES_017.22_full_01.c. */

/* cps_8012a5bc — clean CPS transliteration of br2eu_func_8012A5BC (guest 0x8012a5bc)
 * from SLES_017.22_full_01.c. */

/* cps_8012a664 — clean CPS transliteration of br2eu_func_8012A664 (guest 0x8012a664)
 * from SLES_017.22_full_01.c. */

/* cps_8012a668 — clean CPS transliteration of br2eu_func_8012A668 (guest 0x8012a668)
 * from SLES_017.22_full_01.c. */

/* cps_8012a6a4 — clean CPS transliteration of br2eu_func_8012A6A4 (guest 0x8012a6a4)
 * from SLES_017.22_full_01.c. */

/* cps_8012a6bc — clean CPS transliteration of br2eu_func_8012A6BC (guest 0x8012a6bc)
 * from SLES_017.22_full_01.c. */

/* cps_8012a710 — clean CPS transliteration of br2eu_func_8012A710 (guest 0x8012a710)
 * from SLES_017.22_full_01.c. */

/* cps_8012a720 — clean CPS transliteration of br2eu_func_8012A720 (guest 0x8012a720)
 * from SLES_017.22_full_01.c. */

/* cps_8012a724 — clean CPS transliteration of br2eu_func_8012A724 (guest 0x8012a724)
 * from SLES_017.22_full_01.c. */

/* cps_8012a7bc — clean CPS transliteration of br2eu_func_8012A7BC (guest 0x8012a7bc)
 * from SLES_017.22_full_01.c. */

/* cps_8012a868 — clean CPS transliteration of br2eu_func_8012A868 (guest 0x8012a868)
 * from SLES_017.22_full_01.c. */

/* cps_8012a918 — clean CPS transliteration of br2eu_func_8012A918 (guest 0x8012a918)
 * from SLES_017.22_full_01.c. */

/* cps_8012a92c — clean CPS transliteration of br2eu_func_8012A92C (guest 0x8012a92c)
 * from SLES_017.22_full_01.c. */

/* cps_8012a944 — clean CPS transliteration of br2eu_func_8012A944 (guest 0x8012a944)
 * from SLES_017.22_full_01.c. */

/* cps_8012a94c — clean CPS transliteration of br2eu_func_8012A94C (guest 0x8012a94c)
 * from SLES_017.22_full_01.c. */

/* cps_8012a9cc — clean CPS transliteration of br2eu_func_8012A9CC (guest 0x8012a9cc)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa00 — clean CPS transliteration of br2eu_func_8012AA00 (guest 0x8012aa00)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa28 — clean CPS transliteration of br2eu_func_8012AA28 (guest 0x8012aa28)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa44 — clean CPS transliteration of br2eu_func_8012AA44 (guest 0x8012aa44)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa4c — clean CPS transliteration of br2eu_func_8012AA4C (guest 0x8012aa4c)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa58 — clean CPS transliteration of br2eu_func_8012AA58 (guest 0x8012aa58)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa7c — clean CPS transliteration of br2eu_func_8012AA7C (guest 0x8012aa7c)
 * from SLES_017.22_full_01.c. */

/* cps_8012aa8c — clean CPS transliteration of br2eu_func_8012AA8C (guest 0x8012aa8c)
 * from SLES_017.22_full_01.c. */

/* cps_8012aac0 — clean CPS transliteration of br2eu_func_8012AAC0 (guest 0x8012aac0)
 * from SLES_017.22_full_01.c. */

/* cps_8012aad4 — clean CPS transliteration of br2eu_func_8012AAD4 (guest 0x8012aad4)
 * from SLES_017.22_full_01.c. */

/* cps_8012aadc — clean CPS transliteration of br2eu_func_8012AADC (guest 0x8012aadc)
 * from SLES_017.22_full_01.c. */

/* cps_8012ab30 — clean CPS transliteration of br2eu_func_8012AB30 (guest 0x8012ab30)
 * from SLES_017.22_full_01.c. */

/* cps_8012abbc — clean CPS transliteration of br2eu_func_8012ABBC (guest 0x8012abbc)
 * from SLES_017.22_full_01.c. */

/* cps_8012abc0 — clean CPS transliteration of br2eu_func_8012ABC0 (guest 0x8012abc0)
 * from SLES_017.22_full_01.c. */

/* cps_8012abe8 — clean CPS transliteration of br2eu_func_8012ABE8 (guest 0x8012abe8)
 * from SLES_017.22_full_01.c. */

/* cps_8012aca0 — clean CPS transliteration of br2eu_func_8012ACA0 (guest 0x8012aca0)
 * from SLES_017.22_full_01.c. */

/* cps_8012acec — clean CPS transliteration of br2eu_func_8012ACEC (guest 0x8012acec)
 * from SLES_017.22_full_01.c. */

/* cps_8012ad04 — clean CPS transliteration of br2eu_func_8012AD04 (guest 0x8012ad04)
 * from SLES_017.22_full_01.c. */

/* cps_8012ad58 — clean CPS transliteration of br2eu_func_8012AD58 (guest 0x8012ad58)
 * from SLES_017.22_full_01.c. */

/* cps_8012ad8c — clean CPS transliteration of br2eu_func_8012AD8C (guest 0x8012ad8c)
 * from SLES_017.22_full_01.c. */

/* cps_8012adc0 — clean CPS transliteration of br2eu_func_8012ADC0 (guest 0x8012adc0)
 * from SLES_017.22_full_01.c. */

/* cps_8012add8 — clean CPS transliteration of br2eu_func_8012ADD8 (guest 0x8012add8)
 * from SLES_017.22_full_01.c. */

/* cps_8012ae14 — clean CPS transliteration of br2eu_func_8012AE14 (guest 0x8012ae14)
 * from SLES_017.22_full_01.c. */

/* cps_8012aed4 — clean CPS transliteration of br2eu_func_8012AED4 (guest 0x8012aed4)
 * from SLES_017.22_full_01.c. */

/* cps_8012af90 — clean CPS transliteration of br2eu_func_8012AF90 (guest 0x8012af90)
 * from SLES_017.22_full_01.c. */

/* cps_8012af94 — clean CPS transliteration of br2eu_func_8012AF94 (guest 0x8012af94)
 * from SLES_017.22_full_01.c. */

/* cps_8012afb0 — clean CPS transliteration of br2eu_func_8012AFB0 (guest 0x8012afb0)
 * from SLES_017.22_full_01.c. */

/* cps_8012afd4 — clean CPS transliteration of br2eu_func_8012AFD4 (guest 0x8012afd4)
 * from SLES_017.22_full_01.c. */

/* cps_8012b048 — clean CPS transliteration of br2eu_func_8012B048 (guest 0x8012b048)
 * from SLES_017.22_full_01.c. */

/* cps_8012b054 — clean CPS transliteration of br2eu_func_8012B054 (guest 0x8012b054)
 * from SLES_017.22_full_01.c. */

/* cps_8012b06c — clean CPS transliteration of br2eu_func_8012B06C (guest 0x8012b06c)
 * from SLES_017.22_full_01.c. */

/* cps_8012b118 — clean CPS transliteration of br2eu_func_8012B118 (guest 0x8012b118)
 * from SLES_017.22_full_01.c. */

/* cps_8012b154 — clean CPS transliteration of br2eu_func_8012B154 (guest 0x8012b154)
 * from SLES_017.22_full_01.c. */

/* cps_8012b15c — clean CPS transliteration of br2eu_func_8012B15C (guest 0x8012b15c)
 * from SLES_017.22_full_01.c. */

/* cps_8012b1dc — clean CPS transliteration of br2eu_func_8012B1DC (guest 0x8012b1dc)
 * from SLES_017.22_full_01.c. */

/* cps_8012b1e0 — clean CPS transliteration of br2eu_func_8012B1E0 (guest 0x8012b1e0)
 * from SLES_017.22_full_01.c. */

/* cps_8012b21c — clean CPS transliteration of br2eu_func_8012B21C (guest 0x8012b21c)
 * from SLES_017.22_full_01.c. */

/* cps_8012b2a4 — clean CPS transliteration of br2eu_func_8012B2A4 (guest 0x8012b2a4)
 * from SLES_017.22_full_01.c. */

/* cps_8012b2dc — clean CPS transliteration of br2eu_func_8012B2DC (guest 0x8012b2dc)
 * from SLES_017.22_full_01.c. */

/* cps_8012b300 — clean CPS transliteration of br2eu_func_8012B300 (guest 0x8012b300)
 * from SLES_017.22_full_01.c. */

/* cps_8012b36c — clean CPS transliteration of br2eu_func_8012B36C (guest 0x8012b36c)
 * from SLES_017.22_full_01.c. */

/* cps_8012b398 — clean CPS transliteration of br2eu_func_8012B398 (guest 0x8012b398)
 * from SLES_017.22_full_01.c. */

/* cps_8012b438 — clean CPS transliteration of br2eu_func_8012B438 (guest 0x8012b438)
 * from SLES_017.22_full_01.c. */

/* cps_8012b44c — clean CPS transliteration of br2eu_func_8012B44C (guest 0x8012b44c)
 * from SLES_017.22_full_01.c. */

/* cps_8012b504 — clean CPS transliteration of br2eu_func_8012B504 (guest 0x8012b504)
 * from SLES_017.22_full_01.c. */

/* cps_8012b5d4 — clean CPS transliteration of br2eu_func_8012B5D4 (guest 0x8012b5d4)
 * from SLES_017.22_full_01.c. */

/* cps_8012b604 — clean CPS transliteration of br2eu_func_8012B604 (guest 0x8012b604)
 * from SLES_017.22_full_01.c. */

/* cps_8012b6a4 — clean CPS transliteration of br2eu_func_8012B6A4 (guest 0x8012b6a4)
 * from SLES_017.22_full_01.c. */

/* cps_8012b6bc — clean CPS transliteration of br2eu_func_8012B6BC (guest 0x8012b6bc)
 * from SLES_017.22_full_01.c. */

/* cps_8012b700 — clean CPS transliteration of br2eu_func_8012B700 (guest 0x8012b700)
 * from SLES_017.22_full_01.c. */

/* cps_8012b778 — clean CPS transliteration of br2eu_func_8012B778 (guest 0x8012b778)
 * from SLES_017.22_full_01.c. */

/* cps_8012b7a4 — clean CPS transliteration of br2eu_func_8012B7A4 (guest 0x8012b7a4)
 * from SLES_017.22_full_01.c. */

/* cps_8012b7cc — clean CPS transliteration of br2eu_func_8012B7CC (guest 0x8012b7cc)
 * from SLES_017.22_full_01.c. */

/* cps_8012b7ec — clean CPS transliteration of br2eu_func_8012B7EC (guest 0x8012b7ec)
 * from SLES_017.22_full_01.c. */

/* cps_8012b7f0 — clean CPS transliteration of br2eu_func_8012B7F0 (guest 0x8012b7f0)
 * from SLES_017.22_full_01.c. */

/* cps_8012b804 — clean CPS transliteration of br2eu_func_8012B804 (guest 0x8012b804)
 * from SLES_017.22_full_01.c. */

/* cps_8012b834 — clean CPS transliteration of br2eu_func_8012B834 (guest 0x8012b834)
 * from SLES_017.22_full_01.c. */

/* cps_8012b850 — clean CPS transliteration of br2eu_func_8012B850 (guest 0x8012b850)
 * from SLES_017.22_full_01.c. */

/* cps_8012b864 — clean CPS transliteration of br2eu_func_8012B864 (guest 0x8012b864)
 * from SLES_017.22_full_01.c. */

/* cps_8012b928 — clean CPS transliteration of br2eu_func_8012B928 (guest 0x8012b928)
 * from SLES_017.22_full_01.c. */

/* cps_8012b9fc — clean CPS transliteration of br2eu_func_8012B9FC (guest 0x8012b9fc)
 * from SLES_017.22_full_01.c. */

/* cps_8012bae0 — clean CPS transliteration of br2eu_func_8012BAE0 (guest 0x8012bae0)
 * from SLES_017.22_full_02.c. */

/* cps_8012bae4 — clean CPS transliteration of br2eu_func_8012BAE4 (guest 0x8012bae4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb10 — clean CPS transliteration of br2eu_func_8012BB10 (guest 0x8012bb10)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb50 — clean CPS transliteration of br2eu_func_8012BB50 (guest 0x8012bb50)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb58 — clean CPS transliteration of br2eu_func_8012BB58 (guest 0x8012bb58)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb60 — clean CPS transliteration of br2eu_func_8012BB60 (guest 0x8012bb60)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb68 — clean CPS transliteration of br2eu_func_8012BB68 (guest 0x8012bb68)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb70 — clean CPS transliteration of br2eu_func_8012BB70 (guest 0x8012bb70)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb78 — clean CPS transliteration of br2eu_func_8012BB78 (guest 0x8012bb78)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb80 — clean CPS transliteration of br2eu_func_8012BB80 (guest 0x8012bb80)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb88 — clean CPS transliteration of br2eu_func_8012BB88 (guest 0x8012bb88)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb8c — clean CPS transliteration of br2eu_func_8012BB8C (guest 0x8012bb8c)
 * from SLES_017.22_full_02.c. */

/* cps_8012bb90 — clean CPS transliteration of br2eu_func_8012BB90 (guest 0x8012bb90)
 * from SLES_017.22_full_02.c. */

/* cps_8012bbc0 — clean CPS transliteration of br2eu_func_8012BBC0 (guest 0x8012bbc0)
 * from SLES_017.22_full_02.c. */

/* cps_8012bca4 — clean CPS transliteration of br2eu_func_8012BCA4 (guest 0x8012bca4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bcd4 — clean CPS transliteration of br2eu_func_8012BCD4 (guest 0x8012bcd4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bce4 — clean CPS transliteration of br2eu_func_8012BCE4 (guest 0x8012bce4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bd88 — clean CPS transliteration of br2eu_func_8012BD88 (guest 0x8012bd88)
 * from SLES_017.22_full_02.c. */

/* cps_8012bd90 — clean CPS transliteration of br2eu_func_8012BD90 (guest 0x8012bd90)
 * from SLES_017.22_full_02.c. */

/* cps_8012bd98 — clean CPS transliteration of br2eu_func_8012BD98 (guest 0x8012bd98)
 * from SLES_017.22_full_02.c. */

/* cps_8012bd9c — clean CPS transliteration of br2eu_func_8012BD9C (guest 0x8012bd9c)
 * from SLES_017.22_full_02.c. */

/* cps_8012bda0 — clean CPS transliteration of br2eu_func_8012BDA0 (guest 0x8012bda0)
 * from SLES_017.22_full_02.c. */

/* cps_8012be70 — clean CPS transliteration of br2eu_func_8012BE70 (guest 0x8012be70)
 * from SLES_017.22_full_02.c. */

/* cps_8012be94 — clean CPS transliteration of br2eu_func_8012BE94 (guest 0x8012be94)
 * from SLES_017.22_full_02.c. */

/* cps_8012bee4 — clean CPS transliteration of br2eu_func_8012BEE4 (guest 0x8012bee4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bef4 — clean CPS transliteration of br2eu_func_8012BEF4 (guest 0x8012bef4)
 * from SLES_017.22_full_02.c. */

/* cps_8012bf04 — clean CPS transliteration of br2eu_func_8012BF04 (guest 0x8012bf04)
 * from SLES_017.22_full_02.c. */

/* cps_8012bf58 — clean CPS transliteration of br2eu_func_8012BF58 (guest 0x8012bf58)
 * from SLES_017.22_full_02.c. */

/* cps_8012c008 — clean CPS transliteration of br2eu_func_8012C008 (guest 0x8012c008)
 * from SLES_017.22_full_02.c. */

/* cps_8012c048 — clean CPS transliteration of br2eu_func_8012C048 (guest 0x8012c048)
 * from SLES_017.22_full_02.c. */

/* cps_8012c06c — clean CPS transliteration of br2eu_func_8012C06C (guest 0x8012c06c)
 * from SLES_017.22_full_02.c. */

/* cps_8012c138 — clean CPS transliteration of br2eu_func_8012C138 (guest 0x8012c138)
 * from SLES_017.22_full_02.c. */

/* cps_8012c168 — clean CPS transliteration of br2eu_func_8012C168 (guest 0x8012c168)
 * from SLES_017.22_full_02.c. */

/* cps_8012c228 — clean CPS transliteration of br2eu_func_8012C228 (guest 0x8012c228)
 * from SLES_017.22_full_02.c. */

/* cps_8012c270 — clean CPS transliteration of br2eu_func_8012C270 (guest 0x8012c270)
 * from SLES_017.22_full_02.c. */

/* cps_8012c2b8 — clean CPS transliteration of br2eu_func_8012C2B8 (guest 0x8012c2b8)
 * from SLES_017.22_full_02.c. */

/* cps_8012c2f4 — clean CPS transliteration of br2eu_func_8012C2F4 (guest 0x8012c2f4)
 * from SLES_017.22_full_02.c. */

/* cps_8012c320 — clean CPS transliteration of br2eu_func_8012C320 (guest 0x8012c320)
 * from SLES_017.22_full_02.c. */

/* cps_8012c330 — clean CPS transliteration of br2eu_func_8012C330 (guest 0x8012c330)
 * from SLES_017.22_full_02.c. */

/* cps_8012c350 — clean CPS transliteration of br2eu_func_8012C350 (guest 0x8012c350)
 * from SLES_017.22_full_02.c. */

/* cps_8012c354 — clean CPS transliteration of br2eu_func_8012C354 (guest 0x8012c354)
 * from SLES_017.22_full_02.c. */

/* cps_8012c358 — clean CPS transliteration of br2eu_func_8012C358 (guest 0x8012c358)
 * from SLES_017.22_full_02.c. */

/* cps_8012c418 — clean CPS transliteration of br2eu_func_8012C418 (guest 0x8012c418)
 * from SLES_017.22_full_02.c. */

/* cps_8012c4f8 — clean CPS transliteration of br2eu_func_8012C4F8 (guest 0x8012c4f8)
 * from SLES_017.22_full_02.c. */

/* cps_8012c4fc — clean CPS transliteration of br2eu_func_8012C4FC (guest 0x8012c4fc)
 * from SLES_017.22_full_02.c. */

/* cps_8012c510 — clean CPS transliteration of br2eu_func_8012C510 (guest 0x8012c510)
 * from SLES_017.22_full_02.c. */

/* cps_8012c514 — clean CPS transliteration of br2eu_func_8012C514 (guest 0x8012c514)
 * from SLES_017.22_full_02.c. */

/* cps_8012c52c — clean CPS transliteration of br2eu_func_8012C52C (guest 0x8012c52c)
 * from SLES_017.22_full_02.c. */

/* cps_8012c544 — clean CPS transliteration of br2eu_func_8012C544 (guest 0x8012c544)
 * from SLES_017.22_full_02.c. */

/* cps_8012c64c — clean CPS transliteration of br2eu_func_8012C64C (guest 0x8012c64c)
 * from SLES_017.22_full_02.c. */

/* cps_8012c7c4 — clean CPS transliteration of br2eu_func_8012C7C4 (guest 0x8012c7c4)
 * from SLES_017.22_full_02.c. */

/* cps_8012c824 — clean CPS transliteration of br2eu_func_8012C824 (guest 0x8012c824)
 * from SLES_017.22_full_02.c. */

/* cps_8012ca34 — clean CPS transliteration of br2eu_func_8012CA34 (guest 0x8012ca34)
 * from SLES_017.22_full_02.c. */

/* cps_8012ca84 — clean CPS transliteration of br2eu_func_8012CA84 (guest 0x8012ca84)
 * from SLES_017.22_full_02.c. */

/* cps_8012caf0 — clean CPS transliteration of br2eu_func_8012CAF0 (guest 0x8012caf0)
 * from SLES_017.22_full_02.c. */

/* cps_8012cb64 — clean CPS transliteration of br2eu_func_8012CB64 (guest 0x8012cb64)
 * from SLES_017.22_full_02.c. */

/* cps_8012cb88 — clean CPS transliteration of br2eu_func_8012CB88 (guest 0x8012cb88)
 * from SLES_017.22_full_02.c. */

/* cps_8012cb90 — clean CPS transliteration of br2eu_func_8012CB90 (guest 0x8012cb90)
 * from SLES_017.22_full_02.c. */

/* cps_8012ce10 — clean CPS transliteration of br2eu_func_8012CE10 (guest 0x8012ce10)
 * from SLES_017.22_full_02.c. */

/* cps_8012ea9c — clean CPS transliteration of br2eu_func_8012EA9C (guest 0x8012ea9c)
 * from SLES_017.22_full_03.c. */

/* cps_8012edf4 — clean CPS transliteration of br2eu_func_8012EDF4 (guest 0x8012edf4)
 * from SLES_017.22_full_03.c. */

/* cps_8012ee40 — clean CPS transliteration of br2eu_func_8012EE40 (guest 0x8012ee40)
 * from SLES_017.22_full_03.c. */

/* cps_8012f160 — clean CPS transliteration of br2eu_func_8012F160 (guest 0x8012f160)
 * from SLES_017.22_full_03.c. */

/* cps_8012f188 — clean CPS transliteration of br2eu_func_8012F188 (guest 0x8012f188)
 * from SLES_017.22_full_03.c. */

/* cps_8012f1b0 — clean CPS transliteration of br2eu_func_8012F1B0 (guest 0x8012f1b0)
 * from SLES_017.22_full_03.c. */

/* cps_8012fb54 — clean CPS transliteration of br2eu_func_8012FB54 (guest 0x8012fb54)
 * from SLES_017.22_full_03.c. */

/* cps_8012fb58 — clean CPS transliteration of br2eu_func_8012FB58 (guest 0x8012fb58)
 * from SLES_017.22_full_03.c. */

/* cps_8012fcd0 — clean CPS transliteration of br2eu_func_8012FCD0 (guest 0x8012fcd0)
 * from SLES_017.22_full_04.c. */

/* cps_8012fce0 — clean CPS transliteration of br2eu_func_8012FCE0 (guest 0x8012fce0)
 * from SLES_017.22_full_05.c. */

/* cps_80131f48 — clean CPS transliteration of br2eu_func_80131F48 (guest 0x80131f48)
 * from SLES_017.22_full_05.c. */

/* cps_80131f4c — clean CPS transliteration of br2eu_func_80131F4C (guest 0x80131f4c)
 * from SLES_017.22_full_05.c. */

/* cps_80132864 — clean CPS transliteration of br2eu_func_80132864 (guest 0x80132864)
 * from SLES_017.22_full_05.c. */

/* cps_80132868 — clean CPS transliteration of br2eu_func_80132868 (guest 0x80132868)
 * from SLES_017.22_full_05.c. */

/* cps_801329a8 — clean CPS transliteration of br2eu_func_801329A8 (guest 0x801329a8)
 * from SLES_017.22_full_05.c. */

/* cps_801329ac — clean CPS transliteration of br2eu_func_801329AC (guest 0x801329ac)
 * from SLES_017.22_full_05.c. */

/* cps_80132b50 — clean CPS transliteration of br2eu_func_80132B50 (guest 0x80132b50)
 * from SLES_017.22_full_05.c. */

/* cps_80132ba0 — clean CPS transliteration of br2eu_func_80132BA0 (guest 0x80132ba0)
 * from SLES_017.22_full_05.c. */

/* cps_8013309c — clean CPS transliteration of br2eu_func_8013309C (guest 0x8013309c)
 * from SLES_017.22_full_05.c. */

/* cps_80133164 — clean CPS transliteration of br2eu_func_80133164 (guest 0x80133164)
 * from SLES_017.22_full_05.c. */

/* cps_801332f0 — clean CPS transliteration of br2eu_func_801332F0 (guest 0x801332f0)
 * from SLES_017.22_full_05.c. */

/* cps_80133428 — clean CPS transliteration of br2eu_func_80133428 (guest 0x80133428)
 * from SLES_017.22_full_05.c. */

/* cps_80133450 — clean CPS transliteration of br2eu_func_80133450 (guest 0x80133450)
 * from SLES_017.22_full_05.c. */

/* cps_8013345c — clean CPS transliteration of br2eu_func_8013345C (guest 0x8013345c)
 * from SLES_017.22_full_05.c. */

/* cps_80133488 — clean CPS transliteration of br2eu_func_80133488 (guest 0x80133488)
 * from SLES_017.22_full_06.c. */

/* cps_80133550 — clean CPS transliteration of br2eu_func_80133550 (guest 0x80133550)
 * from SLES_017.22_full_06.c. */

/* cps_80133554 — clean CPS transliteration of br2eu_func_80133554 (guest 0x80133554)
 * from SLES_017.22_full_06.c. */

/* cps_80133578 — clean CPS transliteration of br2eu_func_80133578 (guest 0x80133578)
 * from SLES_017.22_full_06.c. */

/* cps_80133588 — clean CPS transliteration of br2eu_func_80133588 (guest 0x80133588)
 * from SLES_017.22_full_06.c. */

/* cps_8013358c — clean CPS transliteration of br2eu_func_8013358C (guest 0x8013358c)
 * from SLES_017.22_full_06.c. */

/* cps_80133768 — clean CPS transliteration of br2eu_func_80133768 (guest 0x80133768)
 * from SLES_017.22_full_06.c. */

/* cps_80133794 — clean CPS transliteration of br2eu_func_80133794 (guest 0x80133794)
 * from SLES_017.22_full_06.c. */

/* cps_8013379c — clean CPS transliteration of br2eu_func_8013379C (guest 0x8013379c)
 * from SLES_017.22_full_06.c. */

/* cps_801337ac — clean CPS transliteration of br2eu_func_801337AC (guest 0x801337ac)
 * from SLES_017.22_full_06.c. */

/* cps_801337b4 — clean CPS transliteration of br2eu_func_801337B4 (guest 0x801337b4)
 * from SLES_017.22_full_06.c. */

/* cps_801337bc — clean CPS transliteration of br2eu_func_801337BC (guest 0x801337bc)
 * from SLES_017.22_full_06.c. */

/* cps_801338ac — clean CPS transliteration of br2eu_func_801338AC (guest 0x801338ac)
 * from SLES_017.22_full_06.c. */

/* cps_801338b4 — clean CPS transliteration of br2eu_func_801338B4 (guest 0x801338b4)
 * from SLES_017.22_full_06.c. */

/* cps_801338b8 — clean CPS transliteration of br2eu_func_801338B8 (guest 0x801338b8)
 * from SLES_017.22_full_06.c. */

/* cps_801338bc — clean CPS transliteration of br2eu_func_801338BC (guest 0x801338bc)
 * from SLES_017.22_full_06.c. */

/* cps_801338fc — clean CPS transliteration of br2eu_func_801338FC (guest 0x801338fc)
 * from SLES_017.22_full_06.c. */

/* cps_80133900 — clean CPS transliteration of br2eu_func_80133900 (guest 0x80133900)
 * from SLES_017.22_full_06.c. */

/* cps_8013390c — clean CPS transliteration of br2eu_func_8013390C (guest 0x8013390c)
 * from SLES_017.22_full_06.c. */

/* cps_80133928 — clean CPS transliteration of br2eu_func_80133928 (guest 0x80133928)
 * from SLES_017.22_full_06.c. */

/* cps_8013392c — clean CPS transliteration of br2eu_func_8013392C (guest 0x8013392c)
 * from SLES_017.22_full_06.c. */

/* cps_8013393c — clean CPS transliteration of br2eu_func_8013393C (guest 0x8013393c)
 * from SLES_017.22_full_06.c. */

/* cps_80133c9c — clean CPS transliteration of br2eu_func_80133C9C (guest 0x80133c9c)
 * from SLES_017.22_full_06.c. */

/* cps_80133ce8 — clean CPS transliteration of br2eu_func_80133CE8 (guest 0x80133ce8)
 * from SLES_017.22_full_06.c. */

/* cps_80133d68 — clean CPS transliteration of br2eu_func_80133D68 (guest 0x80133d68)
 * from SLES_017.22_full_06.c. */

/* cps_80133d74 — clean CPS transliteration of br2eu_func_80133D74 (guest 0x80133d74)
 * from SLES_017.22_full_06.c. */

/* cps_80133ebc — clean CPS transliteration of br2eu_func_80133EBC (guest 0x80133ebc)
 * from SLES_017.22_full_06.c. */

/* cps_80133ef0 — clean CPS transliteration of br2eu_func_80133EF0 (guest 0x80133ef0)
 * from SLES_017.22_full_06.c. */

/* cps_80134080 — clean CPS transliteration of br2eu_func_80134080 (guest 0x80134080)
 * from SLES_017.22_full_06.c. */

/* cps_801340a8 — clean CPS transliteration of br2eu_func_801340A8 (guest 0x801340a8)
 * from SLES_017.22_full_06.c. */

/* cps_801340b4 — clean CPS transliteration of br2eu_func_801340B4 (guest 0x801340b4)
 * from SLES_017.22_full_06.c. */

/* cps_801340c4 — clean CPS transliteration of br2eu_func_801340C4 (guest 0x801340c4)
 * from SLES_017.22_full_06.c. */

/* cps_801342d0 — clean CPS transliteration of br2eu_func_801342D0 (guest 0x801342d0)
 * from SLES_017.22_full_06.c. */

/* cps_80134648 — clean CPS transliteration of br2eu_func_80134648 (guest 0x80134648)
 * from SLES_017.22_full_06.c. */

/* cps_80134c30 — clean CPS transliteration of br2eu_func_80134C30 (guest 0x80134c30)
 * from SLES_017.22_full_06.c. */

/* cps_80134df4 — clean CPS transliteration of br2eu_func_80134DF4 (guest 0x80134df4)
 * from SLES_017.22_full_06.c. */

/* cps_80134e0c — clean CPS transliteration of br2eu_func_80134E0C (guest 0x80134e0c)
 * from SLES_017.22_full_06.c. */

/* cps_80134e20 — clean CPS transliteration of br2eu_func_80134E20 (guest 0x80134e20)
 * from SLES_017.22_full_06.c. */

/* cps_80134e28 — clean CPS transliteration of br2eu_func_80134E28 (guest 0x80134e28)
 * from SLES_017.22_full_06.c. */

/* cps_80135238 — clean CPS transliteration of br2eu_func_80135238 (guest 0x80135238)
 * from SLES_017.22_full_06.c. */

/* cps_80135298 — clean CPS transliteration of br2eu_func_80135298 (guest 0x80135298)
 * from SLES_017.22_full_06.c. */

/* cps_801352a0 — clean CPS transliteration of br2eu_func_801352A0 (guest 0x801352a0)
 * from SLES_017.22_full_06.c. */

/* cps_80135314 — clean CPS transliteration of br2eu_func_80135314 (guest 0x80135314)
 * from SLES_017.22_full_06.c. */

/* cps_8013531c — clean CPS transliteration of br2eu_func_8013531C (guest 0x8013531c)
 * from SLES_017.22_full_06.c. */

/* cps_80135320 — clean CPS transliteration of br2eu_func_80135320 (guest 0x80135320)
 * from SLES_017.22_full_06.c. */

/* cps_80135630 — clean CPS transliteration of br2eu_func_80135630 (guest 0x80135630)
 * from SLES_017.22_full_06.c. */

/* cps_801356c0 — clean CPS transliteration of br2eu_func_801356C0 (guest 0x801356c0)
 * from SLES_017.22_full_06.c. */

/* cps_80135740 — clean CPS transliteration of br2eu_func_80135740 (guest 0x80135740)
 * from SLES_017.22_full_06.c. */

/* cps_80135768 — clean CPS transliteration of br2eu_func_80135768 (guest 0x80135768)
 * from SLES_017.22_full_06.c. */

/* cps_801357dc — clean CPS transliteration of br2eu_func_801357DC (guest 0x801357dc)
 * from SLES_017.22_full_06.c. */

/* cps_80135804 — clean CPS transliteration of br2eu_func_80135804 (guest 0x80135804)
 * from SLES_017.22_full_06.c. */

/* cps_8013580c — clean CPS transliteration of br2eu_func_8013580C (guest 0x8013580c)
 * from SLES_017.22_full_06.c. */

/* cps_8013583c — clean CPS transliteration of br2eu_func_8013583C (guest 0x8013583c)
 * from SLES_017.22_full_06.c. */

/* cps_80135848 — clean CPS transliteration of br2eu_func_80135848 (guest 0x80135848)
 * from SLES_017.22_full_06.c. */

/* cps_80135898 — clean CPS transliteration of br2eu_func_80135898 (guest 0x80135898)
 * from SLES_017.22_full_06.c. */

/* cps_80135bd0 — clean CPS transliteration of br2eu_func_80135BD0 (guest 0x80135bd0)
 * from SLES_017.22_full_06.c. */

/* cps_80135bf8 — clean CPS transliteration of br2eu_func_80135BF8 (guest 0x80135bf8)
 * from SLES_017.22_full_06.c. */

/* cps_80135c3c — clean CPS transliteration of br2eu_func_80135C3C (guest 0x80135c3c)
 * from SLES_017.22_full_06.c. */

/* cps_80135d14 — clean CPS transliteration of br2eu_func_80135D14 (guest 0x80135d14)
 * from SLES_017.22_full_06.c. */

/* cps_80135de4 — clean CPS transliteration of br2eu_func_80135DE4 (guest 0x80135de4)
 * from SLES_017.22_full_06.c. */

/* cps_80135de8 — clean CPS transliteration of br2eu_func_80135DE8 (guest 0x80135de8)
 * from SLES_017.22_full_06.c. */

/* cps_80135fb8 — clean CPS transliteration of br2eu_func_80135FB8 (guest 0x80135fb8)
 * from SLES_017.22_full_06.c. */

/* cps_80135ff0 — clean CPS transliteration of br2eu_func_80135FF0 (guest 0x80135ff0)
 * from SLES_017.22_full_06.c. */

/* cps_8013602c — clean CPS transliteration of br2eu_func_8013602C (guest 0x8013602c)
 * from SLES_017.22_full_06.c. */

/* cps_80136074 — clean CPS transliteration of br2eu_func_80136074 (guest 0x80136074)
 * from SLES_017.22_full_06.c. */

/* cps_8013610c — clean CPS transliteration of br2eu_func_8013610C (guest 0x8013610c)
 * from SLES_017.22_full_06.c. */

/* cps_801361a4 — clean CPS transliteration of br2eu_func_801361A4 (guest 0x801361a4)
 * from SLES_017.22_full_06.c. */

/* cps_801361a8 — clean CPS transliteration of br2eu_func_801361A8 (guest 0x801361a8)
 * from SLES_017.22_full_06.c. */

/* cps_801361bc — clean CPS transliteration of br2eu_func_801361BC (guest 0x801361bc)
 * from SLES_017.22_full_06.c. */

/* cps_80136294 — clean CPS transliteration of br2eu_func_80136294 (guest 0x80136294)
 * from SLES_017.22_full_06.c. */

/* cps_8013638c — clean CPS transliteration of br2eu_func_8013638C (guest 0x8013638c)
 * from SLES_017.22_full_06.c. */

/* cps_80136488 — clean CPS transliteration of br2eu_func_80136488 (guest 0x80136488)
 * from SLES_017.22_full_06.c. */

/* cps_80136578 — clean CPS transliteration of br2eu_func_80136578 (guest 0x80136578)
 * from SLES_017.22_full_06.c. */

/* cps_80136680 — clean CPS transliteration of br2eu_func_80136680 (guest 0x80136680)
 * from SLES_017.22_full_07.c. */

/* cps_80136944 — clean CPS transliteration of br2eu_func_80136944 (guest 0x80136944)
 * from SLES_017.22_full_07.c. */

/* cps_80136950 — clean CPS transliteration of br2eu_func_80136950 (guest 0x80136950)
 * from SLES_017.22_full_07.c. */

/* cps_80136970 — clean CPS transliteration of br2eu_func_80136970 (guest 0x80136970)
 * from SLES_017.22_full_07.c. */

/* cps_80136974 — clean CPS transliteration of br2eu_func_80136974 (guest 0x80136974)
 * from SLES_017.22_full_07.c. */

/* cps_80136978 — clean CPS transliteration of br2eu_func_80136978 (guest 0x80136978)
 * from SLES_017.22_full_07.c. */

/* cps_801369d4 — clean CPS transliteration of br2eu_func_801369D4 (guest 0x801369d4)
 * from SLES_017.22_full_07.c. */

/* cps_80136a34 — clean CPS transliteration of br2eu_func_80136A34 (guest 0x80136a34)
 * from SLES_017.22_full_07.c. */

/* cps_80136a7c — clean CPS transliteration of br2eu_func_80136A7C (guest 0x80136a7c)
 * from SLES_017.22_full_07.c. */

/* cps_80136a90 — clean CPS transliteration of br2eu_func_80136A90 (guest 0x80136a90)
 * from SLES_017.22_full_07.c. */

/* cps_80136b18 — clean CPS transliteration of br2eu_func_80136B18 (guest 0x80136b18)
 * from SLES_017.22_full_07.c. */

/* cps_80136b2c — clean CPS transliteration of br2eu_func_80136B2C (guest 0x80136b2c)
 * from SLES_017.22_full_07.c. */

/* cps_80136b34 — clean CPS transliteration of br2eu_func_80136B34 (guest 0x80136b34)
 * from SLES_017.22_full_07.c. */

/* cps_80136b70 — clean CPS transliteration of br2eu_func_80136B70 (guest 0x80136b70)
 * from SLES_017.22_full_07.c. */

/* cps_80136b78 — clean CPS transliteration of br2eu_func_80136B78 (guest 0x80136b78)
 * from SLES_017.22_full_07.c. */

/* cps_80136b80 — clean CPS transliteration of br2eu_func_80136B80 (guest 0x80136b80)
 * from SLES_017.22_full_07.c. */

/* cps_80136c28 — clean CPS transliteration of br2eu_func_80136C28 (guest 0x80136c28)
 * from SLES_017.22_full_07.c. */

/* cps_80136e98 — clean CPS transliteration of br2eu_func_80136E98 (guest 0x80136e98)
 * from SLES_017.22_full_07.c. */

/* cps_80136f88 — clean CPS transliteration of br2eu_func_80136F88 (guest 0x80136f88)
 * from SLES_017.22_full_07.c. */

/* cps_80136f90 — clean CPS transliteration of br2eu_func_80136F90 (guest 0x80136f90)
 * from SLES_017.22_full_07.c. */

/* cps_80136f98 — clean CPS transliteration of br2eu_func_80136F98 (guest 0x80136f98)
 * from SLES_017.22_full_07.c. */

/* cps_80136fa0 — clean CPS transliteration of br2eu_func_80136FA0 (guest 0x80136fa0)
 * from SLES_017.22_full_07.c. */

/* cps_80136fa8 — clean CPS transliteration of br2eu_func_80136FA8 (guest 0x80136fa8)
 * from SLES_017.22_full_07.c. */

/* cps_80137074 — clean CPS transliteration of br2eu_func_80137074 (guest 0x80137074)
 * from SLES_017.22_full_07.c. */

/* cps_80137088 — clean CPS transliteration of br2eu_func_80137088 (guest 0x80137088)
 * from SLES_017.22_full_07.c. */

/* cps_80137528 — clean CPS transliteration of battle_intro_fsm_tail_cps (br2eu_func_80137528) (guest 0x80137528)
 * from SLES_017.22_full_07.c. */

/* cps_8013752c — clean CPS transliteration of br2eu_func_8013752C (guest 0x8013752c)
 * from SLES_017.22_full_07.c. */

/* cps_80137548 — clean CPS transliteration of br2eu_func_80137548 (guest 0x80137548)
 * from SLES_017.22_full_07.c. */

/* cps_8013783c — clean CPS transliteration of br2eu_func_8013783C (guest 0x8013783c)
 * from SLES_017.22_full_07.c. */

/* cps_8013784c — clean CPS transliteration of br2eu_func_8013784C (guest 0x8013784c)
 * from SLES_017.22_full_07.c. */

/* cps_80137868 — clean CPS transliteration of br2eu_func_80137868 (guest 0x80137868)
 * from SLES_017.22_full_07.c. */

/* cps_80137878 — clean CPS transliteration of br2eu_func_80137878 (guest 0x80137878)
 * from SLES_017.22_full_07.c. */

/* cps_80137abc — clean CPS transliteration of br2eu_func_80137ABC (guest 0x80137abc)
 * from SLES_017.22_full_07.c. */

/* cps_80137afc — clean CPS transliteration of br2eu_func_80137AFC (guest 0x80137afc)
 * from SLES_017.22_full_07.c. */

/* cps_80137b58 — clean CPS transliteration of br2eu_func_80137B58 (guest 0x80137b58)
 * from SLES_017.22_full_07.c. */

/* cps_80137b74 — clean CPS transliteration of br2eu_func_80137B74 (guest 0x80137b74)
 * from SLES_017.22_full_07.c. */

/* cps_80137bb8 — clean CPS transliteration of br2eu_func_80137BB8 (guest 0x80137bb8)
 * from SLES_017.22_full_07.c. */

/* cps_80137bc4 — clean CPS transliteration of br2eu_func_80137BC4 (guest 0x80137bc4)
 * from SLES_017.22_full_07.c. */

/* cps_80137bc8 — clean CPS transliteration of br2eu_func_80137BC8 (guest 0x80137bc8)
 * from SLES_017.22_full_07.c. */

/* cps_80137bd4 — clean CPS transliteration of br2eu_func_80137BD4 (guest 0x80137bd4)
 * from SLES_017.22_full_07.c. */

/* cps_80137c04 — clean CPS transliteration of br2eu_func_80137C04 (guest 0x80137c04)
 * from SLES_017.22_full_07.c. */

/* cps_80137c14 — clean CPS transliteration of br2eu_func_80137C14 (guest 0x80137c14)
 * from SLES_017.22_full_07.c. */

/* cps_80137cb4 — clean CPS transliteration of br2eu_func_80137CB4 (guest 0x80137cb4)
 * from SLES_017.22_full_07.c. */

/* cps_80137d28 — clean CPS transliteration of br2eu_func_80137D28 (guest 0x80137d28)
 * from SLES_017.22_full_07.c. */

/* cps_80137e60 — clean CPS transliteration of br2eu_func_80137E60 (guest 0x80137e60)
 * from SLES_017.22_full_07.c. */

/* cps_80138074 — clean CPS transliteration of br2eu_func_80138074 (guest 0x80138074)
 * from SLES_017.22_full_07.c. */

/* cps_80138100 — clean CPS transliteration of br2eu_func_80138100 (guest 0x80138100)
 * from SLES_017.22_full_07.c. */

/* cps_80138174 — clean CPS transliteration of br2eu_func_80138174 (guest 0x80138174)
 * from SLES_017.22_full_07.c. */

/* cps_80138248 — clean CPS transliteration of br2eu_func_80138248 (guest 0x80138248)
 * from SLES_017.22_full_07.c. */

/* cps_801385b0 — clean CPS transliteration of br2eu_func_801385B0 (guest 0x801385b0)
 * from SLES_017.22_full_07.c. */

/* cps_801388dc — clean CPS transliteration of br2eu_func_801388DC (guest 0x801388dc)
 * from SLES_017.22_full_07.c. */

/* cps_801388ec — clean CPS transliteration of br2eu_func_801388EC (guest 0x801388ec)
 * from SLES_017.22_full_07.c. */

/* cps_8013890c — clean CPS transliteration of br2eu_func_8013890C (guest 0x8013890c)
 * from SLES_017.22_full_07.c. */

/* cps_80138910 — clean CPS transliteration of br2eu_func_80138910 (guest 0x80138910)
 * from SLES_017.22_full_07.c. */

/* cps_8013892c — clean CPS transliteration of br2eu_func_8013892C (guest 0x8013892c)
 * from SLES_017.22_full_07.c. */

/* cps_80138cec — clean CPS transliteration of impact_fx_update (br2eu_func_80138CEC) (guest 0x80138cec)
 * from SLES_017.22_full_07.c. */
void cps_80138cec(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x80138D6Cu: goto block_80138D6C;
            case 0x80138FC4u: goto block_80138FC4;
            case 0x80138D34u: goto block_80138D34;
            case 0x80138D54u: goto block_80138D54;
            case 0x80138D64u: goto block_80138D64;
            case 0x80138D74u: goto block_80138D74;
            case 0x80138D84u: goto block_80138D84;
            case 0x80138DA0u: goto block_80138DA0;
            case 0x80138DCCu: goto block_80138DCC;
            case 0x80138DD4u: goto block_80138DD4;
            case 0x80138DD8u: goto block_80138DD8;
            case 0x80138E04u: goto block_80138E04;
            case 0x80138E0Cu: goto block_80138E0C;
            case 0x80138E10u: goto block_80138E10;
            case 0x80138E3Cu: goto block_80138E3C;
            case 0x80138E44u: goto block_80138E44;
            case 0x80138E54u: goto block_80138E54;
            case 0x80138E70u: goto block_80138E70;
            case 0x80138E9Cu: goto block_80138E9C;
            case 0x80138EA4u: goto block_80138EA4;
            case 0x80138EA8u: goto block_80138EA8;
            case 0x80138ED4u: goto block_80138ED4;
            case 0x80138EDCu: goto block_80138EDC;
            case 0x80138EE0u: goto block_80138EE0;
            case 0x80138F0Cu: goto block_80138F0C;
            case 0x80138F14u: goto block_80138F14;
            case 0x80138F18u: goto block_80138F18;
            case 0x80138F24u: goto block_80138F24;
            case 0x80138F2Cu: goto block_80138F2C;
            case 0x80138F48u: goto block_80138F48;
            case 0x80138F8Cu: goto block_80138F8C;
            case 0x801390D0u: goto block_801390D0;
            case 0x801390D8u: goto block_801390D8;
            case 0x801390DCu: goto block_801390DC;
            case 0x8013914Cu: goto block_8013914C;
            case 0x80139154u: goto block_80139154;
            case 0x80139158u: goto block_80139158;
            case 0x80139160u: goto block_80139160;
            case 0x801391D4u: goto block_801391D4;
            case 0x801391ECu: goto block_801391EC;
            case 0x801392DCu: goto block_801392DC;
            case 0x801392E4u: goto block_801392E4;
            case 0x801392E8u: goto block_801392E8;
            case 0x80139358u: goto block_80139358;
            case 0x80139360u: goto block_80139360;
            case 0x80139364u: goto block_80139364;
            case 0x8013936Cu: goto block_8013936C;
            case 0x8013937Cu: goto block_8013937C;
            default: break;
        }
    }
    /* Address: 0x80138CEC, Size: 1740 bytes, Blocks: 49 */

block_80138CEC:
    sp -= 64;  /* 0x80138CEC: 0x27BDFFC0 */
    cpu->write_word(sp + 44, s3);  /* 0x80138CF0: 0xAFB3002C */
    s3 = 0x1F800000u;  /* 0x1F800000 */  /* 0x80138CF4: 0x3C131F80 */
    s3 |= 0x03FC;  /* 0x80138CF8: 0x367303FC */
    cpu->write_word(sp + 52, s5);  /* 0x80138CFC: 0xAFB50034 */
    s5 = 0x1F800000u;  /* 0x1F800000 */  /* 0x80138D00: 0x3C151F80 */
    s5 |= 0x03F8;  /* 0x80138D04: 0x36B503F8 */
    cpu->write_word(sp + 36, s1);  /* 0x80138D08: 0xAFB10024 */
    s1 = a0;  /* 0x80138D0C: 0x00808821 */
    cpu->write_word(sp + 56, ra);  /* 0x80138D10: 0xAFBF0038 */
    cpu->write_word(sp + 48, s4);  /* 0x80138D14: 0xAFB40030 */
    cpu->write_word(sp + 40, s2);  /* 0x80138D18: 0xAFB20028 */
    cpu->write_word(sp + 32, s0);  /* 0x80138D1C: 0xAFB00020 */
    v1 = (int32_t)(int16_t)cpu->read_half(s1 + 100);  /* 0x80138D20: 0x86230064 */
    /* nop */  /* 0x80138D24: 0x00000000 */
    v0 = v1 < (uint32_t)19;  /* 0x80138D28: 0x2C620013 */
    int cond_80138D2C = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    s4 = 0x1F800000u;  /* 0x1F800000 */  /* 0x80138D30: 0x3C141F80 */
    if (cond_80138D2C) {
        psx_check_interrupts_at(cpu, 0x80138F24u);
        goto block_80138F24;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138D34u);
    }

block_80138D34:
    v0 = 0x80120068u;  /* 0x80120000 104 */  /* 0x80120000 */  /* 0x80138D34: 0x3C028012 */  /* 0x80138D38: 0x24420068 */
    v1 <<= 2;  /* 0x80138D3C: 0x00031880 */
    v1 += v0;  /* 0x80138D40: 0x00621821 */
    v0 = cpu->read_word(v1);  /* 0x80138D44: 0x8C620000 */
    /* nop */  /* 0x80138D48: 0x00000000 */
    uint32_t jt_80138D4C = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D50: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_80138D4C);
    cpu->pc = jt_80138D4C; return;  /* CPS: jr v0 */

block_80138D54:
    v0 = cpu->read_word(s1 + 80);  /* 0x80138D54: 0x8E220050 */
    /* nop */  /* 0x80138D58: 0x00000000 */
    int cond_80138D5C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D60: 0x00000000 */
    if (cond_80138D5C) {
        psx_check_interrupts_at(cpu, 0x80138F18u);
        goto block_80138F18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138D64u);
    }

block_80138D64:
    ra = 0x80138D6Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D68: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x801A482Cu);
    cpu->pc = 0x801A482Cu; return;  /* CPS jal -> task_slot_step (0x801A482C) */

block_80138D6C:
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D70: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x80139DE8u);
    cpu->pc = 0x80139DE8u; return;  /* CPS j: split -> impact_fx_type_alias (0x80139DE8) */

block_80138D74:
    v0 = cpu->read_half(s4 + 130);  /* 0x80138D74: 0x96820082 */
    v1 = cpu->read_word(s1 + 96);  /* 0x80138D78: 0x8E230060 */
    int cond_80138D7C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D80: 0x00000000 */
    if (cond_80138D7C) {
        psx_check_interrupts_at(cpu, 0x80138F18u);
        goto block_80138F18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138D84u);
    }

block_80138D84:
    v0 = cpu->read_half(v1);  /* 0x80138D84: 0x94620000 */
    /* nop */  /* 0x80138D88: 0x00000000 */
    v0--;  /* 0x80138D8C: 0x2442FFFF */
    cpu->write_half(v1, (uint16_t)v0);  /* 0x80138D90: 0xA4620000 */
    v0 <<= 16;  /* 0x80138D94: 0x00021400 */
    int cond_80138D98 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138D9C: 0x00000000 */
    if (cond_80138D98) {
        psx_check_interrupts_at(cpu, 0x80138D64u);
        goto block_80138D64;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138DA0u);
    }

block_80138DA0:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138DA0: 0x8E82000C */
    /* nop */  /* 0x80138DA4: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138DA8: 0x00021880 */
    v1 += v0;  /* 0x80138DAC: 0x00621821 */
    v1 <<= 3;  /* 0x80138DB0: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138DB4: 0x02231821 */
    a0 = cpu->read_byte(v1 + 4);  /* 0x80138DB8: 0x90640004 */
    /* nop */  /* 0x80138DBC: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138DC0: 0x2C820008 */
    int cond_80138DC4 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138DC8: 0x2482FFF8 */
    if (cond_80138DC4) {
        psx_check_interrupts_at(cpu, 0x80138DD4u);
        goto block_80138DD4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138DCCu);
    }

block_80138DCC:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 4, (uint8_t)zero);  /* 0x80138DD0: 0xA0600004 */
    psx_check_interrupts_at(cpu, 0x80138DD8u);
    goto block_80138DD8;  /* j */

block_80138DD4:
    cpu->write_byte(v1 + 4, (uint8_t)v0);  /* 0x80138DD4: 0xA0620004 */
    /* fall through to block_80138DD8 */

block_80138DD8:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138DD8: 0x8E82000C */
    /* nop */  /* 0x80138DDC: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138DE0: 0x00021880 */
    v1 += v0;  /* 0x80138DE4: 0x00621821 */
    v1 <<= 3;  /* 0x80138DE8: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138DEC: 0x02231821 */
    a0 = cpu->read_byte(v1 + 5);  /* 0x80138DF0: 0x90640005 */
    /* nop */  /* 0x80138DF4: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138DF8: 0x2C820008 */
    int cond_80138DFC = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138E00: 0x2482FFF8 */
    if (cond_80138DFC) {
        psx_check_interrupts_at(cpu, 0x80138E0Cu);
        goto block_80138E0C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138E04u);
    }

block_80138E04:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 5, (uint8_t)zero);  /* 0x80138E08: 0xA0600005 */
    psx_check_interrupts_at(cpu, 0x80138E10u);
    goto block_80138E10;  /* j */

block_80138E0C:
    cpu->write_byte(v1 + 5, (uint8_t)v0);  /* 0x80138E0C: 0xA0620005 */
    /* fall through to block_80138E10 */

block_80138E10:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138E10: 0x8E82000C */
    /* nop */  /* 0x80138E14: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138E18: 0x00021880 */
    v1 += v0;  /* 0x80138E1C: 0x00621821 */
    v1 <<= 3;  /* 0x80138E20: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138E24: 0x02231821 */
    a0 = cpu->read_byte(v1 + 6);  /* 0x80138E28: 0x90640006 */
    /* nop */  /* 0x80138E2C: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138E30: 0x2C820008 */
    int cond_80138E34 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138E38: 0x2482FFF8 */
    if (cond_80138E34) {
        psx_check_interrupts_at(cpu, 0x80138F0Cu);
        goto block_80138F0C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138E3Cu);
    }

block_80138E3C:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 6, (uint8_t)v0);  /* 0x80138E40: 0xA0620006 */
    psx_check_interrupts_at(cpu, 0x80138F18u);
    goto block_80138F18;  /* j */

block_80138E44:
    v0 = cpu->read_half(s4 + 130);  /* 0x80138E44: 0x96820082 */
    v1 = cpu->read_word(s1 + 96);  /* 0x80138E48: 0x8E230060 */
    int cond_80138E4C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138E50: 0x00000000 */
    if (cond_80138E4C) {
        psx_check_interrupts_at(cpu, 0x80138F18u);
        goto block_80138F18;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138E54u);
    }

block_80138E54:
    v0 = cpu->read_half(v1 + 8);  /* 0x80138E54: 0x94620008 */
    /* nop */  /* 0x80138E58: 0x00000000 */
    v0--;  /* 0x80138E5C: 0x2442FFFF */
    cpu->write_half(v1 + 8, (uint16_t)v0);  /* 0x80138E60: 0xA4620008 */
    v0 <<= 16;  /* 0x80138E64: 0x00021400 */
    int cond_80138E68 = ((int32_t)v0 <= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138E6C: 0x00000000 */
    if (cond_80138E68) {
        psx_check_interrupts_at(cpu, 0x80138D64u);
        goto block_80138D64;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138E70u);
    }

block_80138E70:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138E70: 0x8E82000C */
    /* nop */  /* 0x80138E74: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138E78: 0x00021880 */
    v1 += v0;  /* 0x80138E7C: 0x00621821 */
    v1 <<= 3;  /* 0x80138E80: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138E84: 0x02231821 */
    a0 = cpu->read_byte(v1 + 4);  /* 0x80138E88: 0x90640004 */
    /* nop */  /* 0x80138E8C: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138E90: 0x2C820008 */
    int cond_80138E94 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138E98: 0x2482FFF8 */
    if (cond_80138E94) {
        psx_check_interrupts_at(cpu, 0x80138EA4u);
        goto block_80138EA4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138E9Cu);
    }

block_80138E9C:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 4, (uint8_t)zero);  /* 0x80138EA0: 0xA0600004 */
    psx_check_interrupts_at(cpu, 0x80138EA8u);
    goto block_80138EA8;  /* j */

block_80138EA4:
    cpu->write_byte(v1 + 4, (uint8_t)v0);  /* 0x80138EA4: 0xA0620004 */
    /* fall through to block_80138EA8 */

block_80138EA8:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138EA8: 0x8E82000C */
    /* nop */  /* 0x80138EAC: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138EB0: 0x00021880 */
    v1 += v0;  /* 0x80138EB4: 0x00621821 */
    v1 <<= 3;  /* 0x80138EB8: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138EBC: 0x02231821 */
    a0 = cpu->read_byte(v1 + 5);  /* 0x80138EC0: 0x90640005 */
    /* nop */  /* 0x80138EC4: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138EC8: 0x2C820008 */
    int cond_80138ECC = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138ED0: 0x2482FFF8 */
    if (cond_80138ECC) {
        psx_check_interrupts_at(cpu, 0x80138EDCu);
        goto block_80138EDC;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138ED4u);
    }

block_80138ED4:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 5, (uint8_t)zero);  /* 0x80138ED8: 0xA0600005 */
    psx_check_interrupts_at(cpu, 0x80138EE0u);
    goto block_80138EE0;  /* j */

block_80138EDC:
    cpu->write_byte(v1 + 5, (uint8_t)v0);  /* 0x80138EDC: 0xA0620005 */
    /* fall through to block_80138EE0 */

block_80138EE0:
    v0 = cpu->read_word(s4 + 12);  /* 0x80138EE0: 0x8E82000C */
    /* nop */  /* 0x80138EE4: 0x00000000 */
    v1 = v0 << 2;  /* 0x80138EE8: 0x00021880 */
    v1 += v0;  /* 0x80138EEC: 0x00621821 */
    v1 <<= 3;  /* 0x80138EF0: 0x000318C0 */
    v1 = s1 + v1;  /* 0x80138EF4: 0x02231821 */
    a0 = cpu->read_byte(v1 + 6);  /* 0x80138EF8: 0x90640006 */
    /* nop */  /* 0x80138EFC: 0x00000000 */
    v0 = a0 < (uint32_t)8;  /* 0x80138F00: 0x2C820008 */
    int cond_80138F04 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = a0 + -8;  /* 0x80138F08: 0x2482FFF8 */
    if (cond_80138F04) {
        psx_check_interrupts_at(cpu, 0x80138F14u);
        goto block_80138F14;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80138F0Cu);
    }

block_80138F0C:
    /* delay slot (always executes) */
    cpu->write_byte(v1 + 6, (uint8_t)zero);  /* 0x80138F10: 0xA0600006 */
    psx_check_interrupts_at(cpu, 0x80138F18u);
    goto block_80138F18;  /* j */

block_80138F14:
    cpu->write_byte(v1 + 6, (uint8_t)v0);  /* 0x80138F14: 0xA0620006 */
    /* fall through to block_80138F18 */

block_80138F18:
    v1 = (int32_t)(int16_t)cpu->read_half(s1 + 100);  /* 0x80138F18: 0x86230064 */
    /* nop */  /* 0x80138F1C: 0x00000000 */
    v0 = v1 < (uint32_t)19;  /* 0x80138F20: 0x2C620013 */
    /* fall through to block_80138F24 */

block_80138F24:
    ;
    int cond_80138F24 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x80138F28: 0x3C028012 */
    if (cond_80138F24) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x80138F2Cu);
    }

block_80138F2C:
    v0 += 184;  /* 0x80138F2C: 0x244200B8 */
    v1 <<= 2;  /* 0x80138F30: 0x00031880 */
    v1 += v0;  /* 0x80138F34: 0x00621821 */
    v0 = cpu->read_word(v1);  /* 0x80138F38: 0x8C620000 */
    /* nop */  /* 0x80138F3C: 0x00000000 */
    uint32_t jt_80138F40 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138F44: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_80138F40);
    cpu->pc = jt_80138F40; return;  /* CPS: jr v0 */

block_80138F48:
    v0 = s1 + 88;  /* 0x80138F48: 0x26220058 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v0)));  /* 0x80138F4C: 0xC8400000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v0 + 4))));  /* 0x80138F50: 0xC8410004 */
    /* nop */  /* 0x80138F54: 0x00000000 */
    /* nop */  /* 0x80138F58: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x80138F5C: 0x4A180001 */
    
    psx_gte_stall(cpu);
    cpu->write_word((s3), (cpu->gte_data[14]));  /* 0x80138F60: 0xEA6E0000 */
    gte_precision_store_word((s3), 14);
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x80138F64: 0x480C9800 */
    /* nop */  /* 0x80138F68: 0x00000000 */
    t4 = (int32_t)t4 >> 2;  /* 0x80138F6C: 0x000C6083 */
    cpu->write_word(s5, t4);  /* 0x80138F70: 0xAEAC0000 */
    a0 = cpu->read_word(s5);  /* 0x80138F74: 0x8EA40000 */
    /* nop */  /* 0x80138F78: 0x00000000 */
    v0 = a0 + -4;  /* 0x80138F7C: 0x2482FFFC */
    v0 = v0 < (uint32_t)2059;  /* 0x80138F80: 0x2C42080B */
    int cond_80138F84 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80138F88: 0x00000000 */
    if (cond_80138F84) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x80138F8Cu);
    }

block_80138F8C:
    v0 = cpu->read_half(s4 + 36);  /* 0x80138F8C: 0x96820024 */
    v1 = cpu->read_word(s1 + 84);  /* 0x80138F90: 0x8E230054 */
    v0 = (int32_t)(int16_t)v0;  /* 0x80138F94: 0x00021400 */  /* 0x80138F98: 0x00021403 */
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));  /* 0x80138F9C: 0x00620018 */
    v1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80138FA0: 0x00001812 */
    v0 = a0 << 2;  /* 0x80138FA4: 0x00041080 */
    /* nop */  /* 0x80138FA8: 0x00000000 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)v1 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)v1 % (int32_t)v0); } else { cpu->lo = ((int32_t)v1 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)v1; }
    psx_muldiv_set(cpu, 37u);  /* 0x80138FAC: 0x0062001A */
    s0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80138FB0: 0x00008012 */
    v0 = 0x801F0000u;  /* 0x801F0000 */  /* 0x80138FB4: 0x3C02801F */
    a0 = (int32_t)(int16_t)cpu->read_half(v0 + 664);  /* 0x80138FB8: 0x84440298 */
    ra = 0x80138FC4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    a0 += 160;  /* 0x80138FC0: 0x248400A0 */
    psx_check_interrupts_at(cpu, 0x8018D29Cu);
    cpu->pc = 0x8018D29Cu; return;  /* CPS jal -> lut_sin_q12 (0x8018D29C) */

block_80138FC4:
    a0 = cpu->read_word(s4 + 12);  /* 0x80138FC4: 0x8E84000C */
    /* nop */  /* 0x80138FC8: 0x00000000 */
    v1 = a0 << 2;  /* 0x80138FCC: 0x00041880 */
    v1 += a0;  /* 0x80138FD0: 0x00641821 */
    v1 <<= 3;  /* 0x80138FD4: 0x000318C0 */
    v1 += s1;  /* 0x80138FD8: 0x00711821 */
    a0 = cpu->read_half(s3);  /* 0x80138FDC: 0x96640000 */
    a1 = (uint32_t)s0 >> 31;  /* 0x80138FE0: 0x00102FC2 */
    { int64_t result = (int64_t)(int32_t)s0 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s0));  /* 0x80138FE4: 0x02020018 */
    a1 = s0 + a1;  /* 0x80138FE8: 0x02052821 */
    a1 = (int32_t)a1 >> 1;  /* 0x80138FEC: 0x00052843 */
    a0 -= a1;  /* 0x80138FF0: 0x00852023 */
    cpu->write_half(v1 + 8, (uint16_t)a0);  /* 0x80138FF4: 0xA4640008 */
    a0 = cpu->read_word(s4 + 12);  /* 0x80138FF8: 0x8E84000C */
    /* nop */  /* 0x80138FFC: 0x00000000 */
    v1 = a0 << 2;  /* 0x80139000: 0x00041880 */
    v1 += a0;  /* 0x80139004: 0x00641821 */
    v1 <<= 3;  /* 0x80139008: 0x000318C0 */
    v1 += s1;  /* 0x8013900C: 0x00711821 */
    a0 = cpu->read_half(s3 + 2);  /* 0x80139010: 0x96640002 */
    v0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139014: 0x00001012 */
    a3 = (int32_t)v0 >> 12;  /* 0x80139018: 0x00023B03 */
    v0 = (uint32_t)v0 >> 31;  /* 0x8013901C: 0x000217C2 */
    v0 = a3 + v0;  /* 0x80139020: 0x00E21021 */
    a2 = (int32_t)v0 >> 1;  /* 0x80139024: 0x00023043 */
    a0 -= a2;  /* 0x80139028: 0x00862023 */
    cpu->write_half(v1 + 10, (uint16_t)a0);  /* 0x8013902C: 0xA464000A */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139030: 0x8E83000C */
    /* nop */  /* 0x80139034: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139038: 0x00031080 */
    v0 += v1;  /* 0x8013903C: 0x00431021 */
    v0 <<= 3;  /* 0x80139040: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x80139044: 0x96630000 */
    v0 += s1;  /* 0x80139048: 0x00511021 */
    v1 -= a1;  /* 0x8013904C: 0x00651823 */
    v1 += s0;  /* 0x80139050: 0x00701821 */
    cpu->write_half(v0 + 16, (uint16_t)v1);  /* 0x80139054: 0xA4430010 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139058: 0x8E83000C */
    /* nop */  /* 0x8013905C: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139060: 0x00031080 */
    v0 += v1;  /* 0x80139064: 0x00431021 */
    v0 <<= 3;  /* 0x80139068: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x8013906C: 0x96630002 */
    v0 += s1;  /* 0x80139070: 0x00511021 */
    v1 -= a2;  /* 0x80139074: 0x00661823 */
    cpu->write_half(v0 + 18, (uint16_t)v1);  /* 0x80139078: 0xA4430012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013907C: 0x8E83000C */
    /* nop */  /* 0x80139080: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139084: 0x00031080 */
    v0 += v1;  /* 0x80139088: 0x00431021 */
    v0 <<= 3;  /* 0x8013908C: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x80139090: 0x96630000 */
    v0 += s1;  /* 0x80139094: 0x00511021 */
    v1 -= a1;  /* 0x80139098: 0x00651823 */
    cpu->write_half(v0 + 24, (uint16_t)v1);  /* 0x8013909C: 0xA4430018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801390A0: 0x8E83000C */
    /* nop */  /* 0x801390A4: 0x00000000 */
    v0 = v1 << 2;  /* 0x801390A8: 0x00031080 */
    v0 += v1;  /* 0x801390AC: 0x00431021 */
    v0 <<= 3;  /* 0x801390B0: 0x000210C0 */
    a0 = v0 + s1;  /* 0x801390B4: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x801390B8: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x801390BC: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x801390C0: 0x00031C00 */  /* 0x801390C4: 0x00031C03 */
    int cond_801390C8 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a2;  /* 0x801390CC: 0x00661823 */
    if (cond_801390C8) {
        psx_check_interrupts_at(cpu, 0x801390D8u);
        goto block_801390D8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801390D0u);
    }

block_801390D0:
    /* delay slot (always executes) */
    v0 = v1 + a2;  /* 0x801390D4: 0x00661021 */
    psx_check_interrupts_at(cpu, 0x801390DCu);
    goto block_801390DC;  /* j */

block_801390D8:
    v0 = v1 + a3;  /* 0x801390D8: 0x00671021 */
    /* fall through to block_801390DC */

block_801390DC:
    cpu->write_half(a0 + 26, (uint16_t)v0);  /* 0x801390DC: 0xA482001A */
    v0 = cpu->read_word(s4 + 12);  /* 0x801390E0: 0x8E82000C */
    v1 = cpu->read_half(s3);  /* 0x801390E4: 0x96630000 */
    a0 = v0 << 2;  /* 0x801390E8: 0x00022080 */
    a0 += v0;  /* 0x801390EC: 0x00822021 */
    a0 <<= 3;  /* 0x801390F0: 0x000420C0 */
    a0 += s1;  /* 0x801390F4: 0x00912021 */
    v0 = (uint32_t)s0 >> 31;  /* 0x801390F8: 0x001017C2 */
    v0 = s0 + v0;  /* 0x801390FC: 0x02021021 */
    v0 = (int32_t)v0 >> 1;  /* 0x80139100: 0x00021043 */
    v1 -= v0;  /* 0x80139104: 0x00621823 */
    v1 += s0;  /* 0x80139108: 0x00701821 */
    cpu->write_half(a0 + 32, (uint16_t)v1);  /* 0x8013910C: 0xA4830020 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139110: 0x8E83000C */
    /* nop */  /* 0x80139114: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139118: 0x00031080 */
    v0 += v1;  /* 0x8013911C: 0x00431021 */
    v0 <<= 3;  /* 0x80139120: 0x000210C0 */
    a1 = v0 + s1;  /* 0x80139124: 0x00512821 */
    v0 = (uint32_t)a3 >> 31;  /* 0x80139128: 0x000717C2 */
    v0 = a3 + v0;  /* 0x8013912C: 0x00E21021 */
    a0 = (int32_t)v0 >> 1;  /* 0x80139130: 0x00022043 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139134: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x80139138: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x8013913C: 0x00031C00 */  /* 0x80139140: 0x00031C03 */
    int cond_80139144 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a0;  /* 0x80139148: 0x00641823 */
    if (cond_80139144) {
        psx_check_interrupts_at(cpu, 0x80139154u);
        goto block_80139154;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8013914Cu);
    }

block_8013914C:
    /* delay slot (always executes) */
    v0 = v1 + a0;  /* 0x80139150: 0x00641021 */
    psx_check_interrupts_at(cpu, 0x80139158u);
    goto block_80139158;  /* j */

block_80139154:
    v0 = v1 + a3;  /* 0x80139154: 0x00671021 */
    /* fall through to block_80139158 */

block_80139158:
    /* delay slot (always executes) */
    cpu->write_half(a1 + 34, (uint16_t)v0);  /* 0x8013915C: 0xA4A20022 */
    psx_check_interrupts_at(cpu, 0x80139A0Cu);
    cpu->pc = 0x80139A0Cu; return;  /* CPS j: split -> cps_80139a0c */

block_80139160:
    v0 = s1 + 88;  /* 0x80139160: 0x26220058 */
    v1 = cpu->read_word(s1 + 96);  /* 0x80139164: 0x8E230060 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v0)));  /* 0x80139168: 0xC8400000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v0 + 4))));  /* 0x8013916C: 0xC8410004 */
    /* nop */  /* 0x80139170: 0x00000000 */
    /* nop */  /* 0x80139174: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x80139178: 0x4A180001 */
    
    psx_gte_stall(cpu);
    cpu->write_word((s3), (cpu->gte_data[14]));  /* 0x8013917C: 0xEA6E0000 */
    gte_precision_store_word((s3), 14);
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x80139180: 0x480C9800 */
    /* nop */  /* 0x80139184: 0x00000000 */
    t4 = (int32_t)t4 >> 2;  /* 0x80139188: 0x000C6083 */
    cpu->write_word(s5, t4);  /* 0x8013918C: 0xAEAC0000 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v1)));  /* 0x80139190: 0xC8600000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v1 + 4))));  /* 0x80139194: 0xC8610004 */
    /* nop */  /* 0x80139198: 0x00000000 */
    /* nop */  /* 0x8013919C: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x801391A0: 0x4A180001 */
    v0 = sp + 24;  /* 0x801391A4: 0x27A20018 */
    
    psx_gte_stall(cpu);
    cpu->write_word((v0), (cpu->gte_data[14]));  /* 0x801391A8: 0xE84E0000 */
    gte_precision_store_word((v0), 14);
    a0 = (int32_t)(int16_t)cpu->read_half(s3);  /* 0x801391AC: 0x86640000 */
    v1 = (int32_t)(int16_t)cpu->read_half(sp + 24);  /* 0x801391B0: 0x87A30018 */
    v0 = cpu->read_half(s3 + 2);  /* 0x801391B4: 0x96620002 */
    a2 = a0 - v1;  /* 0x801391B8: 0x00833023 */
    v0 = (int32_t)(int16_t)v0;  /* 0x801391BC: 0x00021400 */  /* 0x801391C0: 0x00021403 */
    v1 = (int32_t)(int16_t)cpu->read_half(sp + 26);  /* 0x801391C4: 0x87A3001A */
    a0 = cpu->read_half(s3);  /* 0x801391C8: 0x96640000 */
    int cond_801391CC = ((int32_t)a2 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    t0 = v0 - v1;  /* 0x801391D0: 0x00434023 */
    if (cond_801391CC) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x801391D4u);
    }

block_801391D4:
    v0 = cpu->read_word(s5);  /* 0x801391D4: 0x8EA20000 */
    /* nop */  /* 0x801391D8: 0x00000000 */
    v0 -= 4;  /* 0x801391DC: 0x2442FFFC */
    v0 = v0 < (uint32_t)2059;  /* 0x801391E0: 0x2C42080B */
    int cond_801391E4 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    a1 = (uint32_t)a2 >> 31;  /* 0x801391E8: 0x00062FC2 */
    if (cond_801391E4) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x801391ECu);
    }

block_801391EC:
    a1 = a2 + a1;  /* 0x801391EC: 0x00C52821 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801391F0: 0x8E83000C */
    a1 = (int32_t)a1 >> 1;  /* 0x801391F4: 0x00052843 */
    v0 = v1 << 2;  /* 0x801391F8: 0x00031080 */
    v0 += v1;  /* 0x801391FC: 0x00431021 */
    v0 <<= 3;  /* 0x80139200: 0x000210C0 */
    v0 += s1;  /* 0x80139204: 0x00511021 */
    v1 = a0 - a1;  /* 0x80139208: 0x00851823 */
    cpu->write_half(v0 + 8, (uint16_t)v1);  /* 0x8013920C: 0xA4430008 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139210: 0x8E83000C */
    a0 = cpu->read_half(s3 + 2);  /* 0x80139214: 0x96640002 */
    v0 = v1 << 2;  /* 0x80139218: 0x00031080 */
    v0 += v1;  /* 0x8013921C: 0x00431021 */
    v0 <<= 3;  /* 0x80139220: 0x000210C0 */
    v0 += s1;  /* 0x80139224: 0x00511021 */
    v1 = (uint32_t)t0 >> 31;  /* 0x80139228: 0x00081FC2 */
    v1 = t0 + v1;  /* 0x8013922C: 0x01031821 */
    a3 = (int32_t)v1 >> 1;  /* 0x80139230: 0x00033843 */
    a0 -= a3;  /* 0x80139234: 0x00872023 */
    cpu->write_half(v0 + 10, (uint16_t)a0);  /* 0x80139238: 0xA444000A */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013923C: 0x8E83000C */
    /* nop */  /* 0x80139240: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139244: 0x00031080 */
    v0 += v1;  /* 0x80139248: 0x00431021 */
    v0 <<= 3;  /* 0x8013924C: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x80139250: 0x96630000 */
    v0 += s1;  /* 0x80139254: 0x00511021 */
    v1 -= a1;  /* 0x80139258: 0x00651823 */
    v1 += a2;  /* 0x8013925C: 0x00661821 */
    cpu->write_half(v0 + 16, (uint16_t)v1);  /* 0x80139260: 0xA4430010 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139264: 0x8E83000C */
    /* nop */  /* 0x80139268: 0x00000000 */
    v0 = v1 << 2;  /* 0x8013926C: 0x00031080 */
    v0 += v1;  /* 0x80139270: 0x00431021 */
    v0 <<= 3;  /* 0x80139274: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139278: 0x96630002 */
    v0 += s1;  /* 0x8013927C: 0x00511021 */
    v1 -= a3;  /* 0x80139280: 0x00671823 */
    cpu->write_half(v0 + 18, (uint16_t)v1);  /* 0x80139284: 0xA4430012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139288: 0x8E83000C */
    /* nop */  /* 0x8013928C: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139290: 0x00031080 */
    v0 += v1;  /* 0x80139294: 0x00431021 */
    v0 <<= 3;  /* 0x80139298: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x8013929C: 0x96630000 */
    v0 += s1;  /* 0x801392A0: 0x00511021 */
    v1 -= a1;  /* 0x801392A4: 0x00651823 */
    cpu->write_half(v0 + 24, (uint16_t)v1);  /* 0x801392A8: 0xA4430018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801392AC: 0x8E83000C */
    /* nop */  /* 0x801392B0: 0x00000000 */
    v0 = v1 << 2;  /* 0x801392B4: 0x00031080 */
    v0 += v1;  /* 0x801392B8: 0x00431021 */
    v0 <<= 3;  /* 0x801392BC: 0x000210C0 */
    a0 = v0 + s1;  /* 0x801392C0: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x801392C4: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x801392C8: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x801392CC: 0x00031C00 */  /* 0x801392D0: 0x00031C03 */
    int cond_801392D4 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a3;  /* 0x801392D8: 0x00671823 */
    if (cond_801392D4) {
        psx_check_interrupts_at(cpu, 0x801392E4u);
        goto block_801392E4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801392DCu);
    }

block_801392DC:
    /* delay slot (always executes) */
    v0 = v1 + a3;  /* 0x801392E0: 0x00671021 */
    psx_check_interrupts_at(cpu, 0x801392E8u);
    goto block_801392E8;  /* j */

block_801392E4:
    v0 = v1 + t0;  /* 0x801392E4: 0x00681021 */
    /* fall through to block_801392E8 */

block_801392E8:
    cpu->write_half(a0 + 26, (uint16_t)v0);  /* 0x801392E8: 0xA482001A */
    v0 = cpu->read_word(s4 + 12);  /* 0x801392EC: 0x8E82000C */
    v1 = cpu->read_half(s3);  /* 0x801392F0: 0x96630000 */
    a0 = v0 << 2;  /* 0x801392F4: 0x00022080 */
    a0 += v0;  /* 0x801392F8: 0x00822021 */
    a0 <<= 3;  /* 0x801392FC: 0x000420C0 */
    a0 += s1;  /* 0x80139300: 0x00912021 */
    v0 = (uint32_t)a2 >> 31;  /* 0x80139304: 0x000617C2 */
    v0 = a2 + v0;  /* 0x80139308: 0x00C21021 */
    v0 = (int32_t)v0 >> 1;  /* 0x8013930C: 0x00021043 */
    v1 -= v0;  /* 0x80139310: 0x00621823 */
    v1 += a2;  /* 0x80139314: 0x00661821 */
    cpu->write_half(a0 + 32, (uint16_t)v1);  /* 0x80139318: 0xA4830020 */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013931C: 0x8E83000C */
    /* nop */  /* 0x80139320: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139324: 0x00031080 */
    v0 += v1;  /* 0x80139328: 0x00431021 */
    v0 <<= 3;  /* 0x8013932C: 0x000210C0 */
    a1 = v0 + s1;  /* 0x80139330: 0x00512821 */
    v0 = (uint32_t)t0 >> 31;  /* 0x80139334: 0x000817C2 */
    v0 = t0 + v0;  /* 0x80139338: 0x01021021 */
    a0 = (int32_t)v0 >> 1;  /* 0x8013933C: 0x00022043 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139340: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x80139344: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x80139348: 0x00031C00 */  /* 0x8013934C: 0x00031C03 */
    int cond_80139350 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a0;  /* 0x80139354: 0x00641823 */
    if (cond_80139350) {
        psx_check_interrupts_at(cpu, 0x80139360u);
        goto block_80139360;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139358u);
    }

block_80139358:
    /* delay slot (always executes) */
    v0 = v1 + a0;  /* 0x8013935C: 0x00641021 */
    psx_check_interrupts_at(cpu, 0x80139364u);
    goto block_80139364;  /* j */

block_80139360:
    v0 = v1 + t0;  /* 0x80139360: 0x00681021 */
    /* fall through to block_80139364 */

block_80139364:
    /* delay slot (always executes) */
    cpu->write_half(a1 + 34, (uint16_t)v0);  /* 0x80139368: 0xA4A20022 */
    psx_check_interrupts_at(cpu, 0x80139A0Cu);
    cpu->pc = 0x80139A0Cu; return;  /* CPS j: split -> cps_80139a0c */

block_8013936C:
    v0 = cpu->read_half(s4 + 130);  /* 0x8013936C: 0x96820082 */
    /* nop */  /* 0x80139370: 0x00000000 */
    int cond_80139374 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = s1 + 88;  /* 0x80139378: 0x26220058 */
    if (cond_80139374) {
        psx_check_interrupts_at(cpu, 0x80139834u);
        cpu->pc = 0x80139834u; return;  /* CPS taken: split -> cps_80139834 */
    } else {
        psx_check_interrupts_at(cpu, 0x8013937Cu);
    }

block_8013937C:
    a1 = cpu->read_word(s1 + 96);  /* 0x8013937C: 0x8E250060 */
    v0 = cpu->read_half(s1 + 88);  /* 0x80139380: 0x96220058 */
    v1 = cpu->read_half(a1);  /* 0x80139384: 0x94A30000 */
    /* nop */  /* 0x80139388: 0x00000000 */
    v0 += v1;  /* 0x8013938C: 0x00431021 */
    cpu->write_half(s1 + 88, (uint16_t)v0);  /* 0x80139390: 0xA6220058 */
    v0 = cpu->read_half(s1 + 90);  /* 0x80139394: 0x9622005A */
    v1 = cpu->read_half(a1 + 2);  /* 0x80139398: 0x94A30002 */
    /* nop */  /* 0x8013939C: 0x00000000 */
    v0 += v1;  /* 0x801393A0: 0x00431021 */
    cpu->write_half(s1 + 90, (uint16_t)v0);  /* 0x801393A4: 0xA622005A */
    v0 = cpu->read_half(s1 + 92);  /* 0x801393A8: 0x9622005C */
    v1 = cpu->read_half(a1 + 4);  /* 0x801393AC: 0x94A30004 */
    /* nop */  /* 0x801393B0: 0x00000000 */
    v0 += v1;  /* 0x801393B4: 0x00431021 */
    cpu->pc = 0x801393b8u; return;  /* fallthrough to split piece -> cps_801393b8 */
}

/* cps_801393b8 — clean CPS transliteration of br2eu_func_801393B8 (guest 0x801393b8)
 * from SLES_017.22_full_08.c. */
void cps_801393b8(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x8013946Cu: goto block_8013946C;
            case 0x801393CCu: goto block_801393CC;
            case 0x801393D0u: goto block_801393D0;
            case 0x801393E8u: goto block_801393E8;
            case 0x801393ECu: goto block_801393EC;
            case 0x80139404u: goto block_80139404;
            case 0x80139408u: goto block_80139408;
            case 0x80139424u: goto block_80139424;
            case 0x80139434u: goto block_80139434;
            case 0x80139450u: goto block_80139450;
            case 0x801394B8u: goto block_801394B8;
            case 0x801394BCu: goto block_801394BC;
            case 0x801394D4u: goto block_801394D4;
            case 0x801394D8u: goto block_801394D8;
            case 0x801394F0u: goto block_801394F0;
            case 0x801394F4u: goto block_801394F4;
            case 0x80139504u: goto block_80139504;
            case 0x80139514u: goto block_80139514;
            case 0x80139560u: goto block_80139560;
            case 0x80139570u: goto block_80139570;
            case 0x801395D4u: goto block_801395D4;
            case 0x801395D8u: goto block_801395D8;
            case 0x801395E8u: goto block_801395E8;
            case 0x80139608u: goto block_80139608;
            case 0x8013960Cu: goto block_8013960C;
            case 0x80139620u: goto block_80139620;
            case 0x801397ACu: goto block_801397AC;
            case 0x801397B4u: goto block_801397B4;
            case 0x801397B8u: goto block_801397B8;
            case 0x8013981Cu: goto block_8013981C;
            case 0x80139824u: goto block_80139824;
            case 0x80139828u: goto block_80139828;
            case 0x80139830u: goto block_80139830;
            default: break;
        }
    }
    /* Address: 0x801393B8, Size: 1148 bytes, Blocks: 34 */

block_801393B8:
    cpu->write_half(s1 + 92, (uint16_t)v0);  /* 0x801393B8: 0xA622005C */
    v0 = (int32_t)(int16_t)cpu->read_half(a1);  /* 0x801393BC: 0x84A20000 */
    v1 = cpu->read_half(a1);  /* 0x801393C0: 0x94A30000 */
    int cond_801393C4 = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801393C8: 0x00000000 */
    if (cond_801393C4) {
        psx_check_interrupts_at(cpu, 0x801393D0u);
        goto block_801393D0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801393CCu);
    }

block_801393CC:
    v0 += 7;  /* 0x801393CC: 0x24420007 */
    /* fall through to block_801393D0 */

block_801393D0:
    v0 = (int32_t)v0 >> 3;  /* 0x801393D0: 0x000210C3 */
    a0 = (int32_t)(int16_t)cpu->read_half(a1 + 2);  /* 0x801393D4: 0x84A40002 */
    a2 = cpu->read_half(a1 + 2);  /* 0x801393D8: 0x94A60002 */
    v0 = v1 - v0;  /* 0x801393DC: 0x00621023 */
    int cond_801393E0 = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(a1, (uint16_t)v0);  /* 0x801393E4: 0xA4A20000 */
    if (cond_801393E0) {
        psx_check_interrupts_at(cpu, 0x801393ECu);
        goto block_801393EC;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801393E8u);
    }

block_801393E8:
    a0 += 7;  /* 0x801393E8: 0x24840007 */
    /* fall through to block_801393EC */

block_801393EC:
    v0 = (int32_t)a0 >> 3;  /* 0x801393EC: 0x000410C3 */
    v1 = (int32_t)(int16_t)cpu->read_half(a1 + 4);  /* 0x801393F0: 0x84A30004 */
    a0 = cpu->read_half(a1 + 4);  /* 0x801393F4: 0x94A40004 */
    v0 = a2 - v0;  /* 0x801393F8: 0x00C21023 */
    int cond_801393FC = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(a1 + 2, (uint16_t)v0);  /* 0x80139400: 0xA4A20002 */
    if (cond_801393FC) {
        psx_check_interrupts_at(cpu, 0x80139408u);
        goto block_80139408;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139404u);
    }

block_80139404:
    v1 += 7;  /* 0x80139404: 0x24630007 */
    /* fall through to block_80139408 */

block_80139408:
    v0 = (int32_t)v1 >> 3;  /* 0x80139408: 0x000310C3 */
    v1 = cpu->read_half(a1 + 2);  /* 0x8013940C: 0x94A30002 */
    v0 = a0 - v0;  /* 0x80139410: 0x00821023 */
    cpu->write_half(a1 + 4, (uint16_t)v0);  /* 0x80139414: 0xA4A20004 */
    v1++;  /* 0x80139418: 0x24630001 */
    /* delay slot (always executes) */
    cpu->write_half(a1 + 2, (uint16_t)v1);  /* 0x80139420: 0xA4A30002 */
    psx_check_interrupts_at(cpu, 0x80139830u);
    goto block_80139830;  /* j */

block_80139424:
    v0 = cpu->read_half(s4 + 130);  /* 0x80139424: 0x96820082 */
    /* nop */  /* 0x80139428: 0x00000000 */
    int cond_8013942C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = s1 + 88;  /* 0x80139430: 0x26220058 */
    if (cond_8013942C) {
        psx_check_interrupts_at(cpu, 0x80139834u);
        cpu->pc = 0x80139834u; return;  /* CPS taken: split -> cps_80139834 */
    } else {
        psx_check_interrupts_at(cpu, 0x80139434u);
    }

block_80139434:
    s0 = cpu->read_word(s1 + 96);  /* 0x80139434: 0x8E300060 */
    /* nop */  /* 0x80139438: 0x00000000 */
    v0 = cpu->read_word(s0 + 12);  /* 0x8013943C: 0x8E02000C */
    v1 = 3;  /* 0x80139440: 0x24030003 */
    v0++;  /* 0x80139444: 0x24420001 */
    int cond_80139448 = (v0 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_word(s0 + 12, v0);  /* 0x8013944C: 0xAE02000C */
    if (cond_80139448) {
        psx_check_interrupts_at(cpu, 0x8013946Cu);
        goto block_8013946C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139450u);
    }

block_80139450:
    a0 = s1 + 88;  /* 0x80139450: 0x26240058 */
    a1 = 15;  /* 0x80139454: 0x2405000F */
    a2 = zero;  /* 0x80139458: 0x00003021 */
    a3 = a2;  /* 0x8013945C: 0x00C03821 */
    cpu->write_word(s0 + 12, zero);  /* 0x80139460: 0xAE00000C */
    ra = 0x8013946Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    cpu->write_word(sp + 16, zero);  /* 0x80139468: 0xAFA00010 */
    psx_check_interrupts_at(cpu, 0x80139FD0u);
    cpu->pc = 0x80139FD0u; return;  /* CPS jal -> impact_fx_spawn (0x80139FD0) */

block_8013946C:
    v0 = cpu->read_half(s1 + 88);  /* 0x8013946C: 0x96220058 */
    v1 = cpu->read_half(s0);  /* 0x80139470: 0x96030000 */
    /* nop */  /* 0x80139474: 0x00000000 */
    v0 += v1;  /* 0x80139478: 0x00431021 */
    cpu->write_half(s1 + 88, (uint16_t)v0);  /* 0x8013947C: 0xA6220058 */
    v0 = cpu->read_half(s1 + 90);  /* 0x80139480: 0x9622005A */
    v1 = cpu->read_half(s0 + 2);  /* 0x80139484: 0x96030002 */
    /* nop */  /* 0x80139488: 0x00000000 */
    v0 += v1;  /* 0x8013948C: 0x00431021 */
    cpu->write_half(s1 + 90, (uint16_t)v0);  /* 0x80139490: 0xA622005A */
    v0 = cpu->read_half(s1 + 92);  /* 0x80139494: 0x9622005C */
    v1 = cpu->read_half(s0 + 4);  /* 0x80139498: 0x96030004 */
    /* nop */  /* 0x8013949C: 0x00000000 */
    v0 += v1;  /* 0x801394A0: 0x00431021 */
    cpu->write_half(s1 + 92, (uint16_t)v0);  /* 0x801394A4: 0xA622005C */
    v0 = (int32_t)(int16_t)cpu->read_half(s0);  /* 0x801394A8: 0x86020000 */
    v1 = cpu->read_half(s0);  /* 0x801394AC: 0x96030000 */
    int cond_801394B0 = ((int32_t)v0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x801394B4: 0x00000000 */
    if (cond_801394B0) {
        psx_check_interrupts_at(cpu, 0x801394BCu);
        goto block_801394BC;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801394B8u);
    }

block_801394B8:
    v0 += 3;  /* 0x801394B8: 0x24420003 */
    /* fall through to block_801394BC */

block_801394BC:
    v0 = (int32_t)v0 >> 2;  /* 0x801394BC: 0x00021083 */
    a0 = (int32_t)(int16_t)cpu->read_half(s0 + 2);  /* 0x801394C0: 0x86040002 */
    a1 = cpu->read_half(s0 + 2);  /* 0x801394C4: 0x96050002 */
    v0 = v1 - v0;  /* 0x801394C8: 0x00621023 */
    int cond_801394CC = ((int32_t)a0 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(s0, (uint16_t)v0);  /* 0x801394D0: 0xA6020000 */
    if (cond_801394CC) {
        psx_check_interrupts_at(cpu, 0x801394D8u);
        goto block_801394D8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801394D4u);
    }

block_801394D4:
    a0 += 3;  /* 0x801394D4: 0x24840003 */
    /* fall through to block_801394D8 */

block_801394D8:
    v0 = (int32_t)a0 >> 2;  /* 0x801394D8: 0x00041083 */
    v1 = (int32_t)(int16_t)cpu->read_half(s0 + 4);  /* 0x801394DC: 0x86030004 */
    a0 = cpu->read_half(s0 + 4);  /* 0x801394E0: 0x96040004 */
    v0 = a1 - v0;  /* 0x801394E4: 0x00A21023 */
    int cond_801394E8 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(s0 + 2, (uint16_t)v0);  /* 0x801394EC: 0xA6020002 */
    if (cond_801394E8) {
        psx_check_interrupts_at(cpu, 0x801394F4u);
        goto block_801394F4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801394F0u);
    }

block_801394F0:
    v1 += 3;  /* 0x801394F0: 0x24630003 */
    /* fall through to block_801394F4 */

block_801394F4:
    v0 = (int32_t)v1 >> 2;  /* 0x801394F4: 0x00031083 */
    v0 = a0 - v0;  /* 0x801394F8: 0x00821023 */
    /* delay slot (always executes) */
    cpu->write_half(s0 + 4, (uint16_t)v0);  /* 0x80139500: 0xA6020004 */
    psx_check_interrupts_at(cpu, 0x80139830u);
    goto block_80139830;  /* j */

block_80139504:
    v0 = cpu->read_half(s4 + 130);  /* 0x80139504: 0x96820082 */
    /* nop */  /* 0x80139508: 0x00000000 */
    int cond_8013950C = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = s1 + 88;  /* 0x80139510: 0x26220058 */
    if (cond_8013950C) {
        psx_check_interrupts_at(cpu, 0x80139834u);
        cpu->pc = 0x80139834u; return;  /* CPS taken: split -> cps_80139834 */
    } else {
        psx_check_interrupts_at(cpu, 0x80139514u);
    }

block_80139514:
    a0 = cpu->read_word(s1 + 96);  /* 0x80139514: 0x8E240060 */
    v0 = cpu->read_half(s1 + 88);  /* 0x80139518: 0x96220058 */
    v1 = cpu->read_half(a0);  /* 0x8013951C: 0x94830000 */
    /* nop */  /* 0x80139520: 0x00000000 */
    v0 += v1;  /* 0x80139524: 0x00431021 */
    cpu->write_half(s1 + 88, (uint16_t)v0);  /* 0x80139528: 0xA6220058 */
    v0 = cpu->read_half(s1 + 90);  /* 0x8013952C: 0x9622005A */
    v1 = cpu->read_half(a0 + 2);  /* 0x80139530: 0x94830002 */
    /* nop */  /* 0x80139534: 0x00000000 */
    v0 += v1;  /* 0x80139538: 0x00431021 */
    v1 = cpu->read_half(s1 + 92);  /* 0x8013953C: 0x9623005C */
    cpu->write_half(s1 + 90, (uint16_t)v0);  /* 0x80139540: 0xA622005A */
    v0 = cpu->read_word(s1 + 84);  /* 0x80139544: 0x8E220054 */
    a0 = cpu->read_half(a0 + 4);  /* 0x80139548: 0x94840004 */
    v0 += 16;  /* 0x8013954C: 0x24420010 */
    v1 += a0;  /* 0x80139550: 0x00641821 */
    cpu->write_word(s1 + 84, v0);  /* 0x80139554: 0xAE220054 */
    /* delay slot (always executes) */
    cpu->write_half(s1 + 92, (uint16_t)v1);  /* 0x8013955C: 0xA623005C */
    psx_check_interrupts_at(cpu, 0x80139830u);
    goto block_80139830;  /* j */

block_80139560:
    v0 = cpu->read_half(s4 + 130);  /* 0x80139560: 0x96820082 */
    /* nop */  /* 0x80139564: 0x00000000 */
    int cond_80139568 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = s1 + 88;  /* 0x8013956C: 0x26220058 */
    if (cond_80139568) {
        psx_check_interrupts_at(cpu, 0x80139834u);
        cpu->pc = 0x80139834u; return;  /* CPS taken: split -> cps_80139834 */
    } else {
        psx_check_interrupts_at(cpu, 0x80139570u);
    }

block_80139570:
    a0 = cpu->read_word(s1 + 96);  /* 0x80139570: 0x8E240060 */
    v0 = cpu->read_half(s1 + 88);  /* 0x80139574: 0x96220058 */
    v1 = cpu->read_half(a0);  /* 0x80139578: 0x94830000 */
    /* nop */  /* 0x8013957C: 0x00000000 */
    v0 += v1;  /* 0x80139580: 0x00431021 */
    cpu->write_half(s1 + 88, (uint16_t)v0);  /* 0x80139584: 0xA6220058 */
    v0 = cpu->read_half(s1 + 90);  /* 0x80139588: 0x9622005A */
    v1 = cpu->read_half(a0 + 2);  /* 0x8013958C: 0x94830002 */
    /* nop */  /* 0x80139590: 0x00000000 */
    v0 += v1;  /* 0x80139594: 0x00431021 */
    cpu->write_half(s1 + 90, (uint16_t)v0);  /* 0x80139598: 0xA622005A */
    v0 = cpu->read_half(s1 + 92);  /* 0x8013959C: 0x9622005C */
    v1 = cpu->read_half(a0 + 4);  /* 0x801395A0: 0x94830004 */
    /* nop */  /* 0x801395A4: 0x00000000 */
    v0 += v1;  /* 0x801395A8: 0x00431021 */
    cpu->write_half(s1 + 92, (uint16_t)v0);  /* 0x801395AC: 0xA622005C */
    v0 = cpu->read_half(a0 + 2);  /* 0x801395B0: 0x94820002 */
    /* nop */  /* 0x801395B4: 0x00000000 */
    v0 += 2;  /* 0x801395B8: 0x24420002 */
    cpu->write_half(a0 + 2, (uint16_t)v0);  /* 0x801395BC: 0xA4820002 */
    v1 = cpu->read_word(s1 + 84);  /* 0x801395C0: 0x8E230054 */
    /* nop */  /* 0x801395C4: 0x00000000 */
    v0 = (int32_t)v1 < 51;  /* 0x801395C8: 0x28620033 */
    int cond_801395CC = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = v1 + -1;  /* 0x801395D0: 0x2462FFFF */
    if (cond_801395CC) {
        psx_check_interrupts_at(cpu, 0x801395D8u);
        goto block_801395D8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801395D4u);
    }

block_801395D4:
    cpu->write_word(s1 + 84, v0);  /* 0x801395D4: 0xAE220054 */
    /* fall through to block_801395D8 */

block_801395D8:
    v0 = (int32_t)(int16_t)cpu->read_half(s1 + 90);  /* 0x801395D8: 0x8622005A */
    /* nop */  /* 0x801395DC: 0x00000000 */
    int cond_801395E0 = ((int32_t)v0 < 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = s1 + 88;  /* 0x801395E4: 0x26220058 */
    if (cond_801395E0) {
        psx_check_interrupts_at(cpu, 0x80139834u);
        cpu->pc = 0x80139834u; return;  /* CPS taken: split -> cps_80139834 */
    } else {
        psx_check_interrupts_at(cpu, 0x801395E8u);
    }

block_801395E8:
    v0 = cpu->read_half(a0 + 2);  /* 0x801395E8: 0x94820002 */
    /* nop */  /* 0x801395EC: 0x00000000 */
    v0 <<= 16;  /* 0x801395F0: 0x00021400 */
    v1 = (int32_t)v0 >> 16;  /* 0x801395F4: 0x00021C03 */
    v0 = (uint32_t)v0 >> 31;  /* 0x801395F8: 0x000217C2 */
    v0 = v1 + v0;  /* 0x801395FC: 0x00621021 */
    int cond_80139600 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    a1 = (int32_t)v0 >> 1;  /* 0x80139604: 0x00022843 */
    if (cond_80139600) {
        psx_check_interrupts_at(cpu, 0x8013960Cu);
        goto block_8013960C;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139608u);
    }

block_80139608:
    v1 += 3;  /* 0x80139608: 0x24630003 */
    /* fall through to block_8013960C */

block_8013960C:
    v0 = (int32_t)v1 >> 2;  /* 0x8013960C: 0x00031083 */
    v0 = a1 + v0;  /* 0x80139610: 0x00A21021 */
    v0 = zero - v0;  /* 0x80139614: 0x00021023 */
    /* delay slot (always executes) */
    cpu->write_half(a0 + 2, (uint16_t)v0);  /* 0x8013961C: 0xA4820002 */
    psx_check_interrupts_at(cpu, 0x80139830u);
    goto block_80139830;  /* j */

block_80139620:
    v1 = cpu->read_word(s1 + 96);  /* 0x80139620: 0x8E230060 */
    /* nop */  /* 0x80139624: 0x00000000 */
    v0 = cpu->read_word(v1);  /* 0x80139628: 0x8C620000 */
    /* nop */  /* 0x8013962C: 0x00000000 */
    v0 = cpu->read_half(v0);  /* 0x80139630: 0x94420000 */
    /* nop */  /* 0x80139634: 0x00000000 */
    cpu->write_half(s1 + 88, (uint16_t)v0);  /* 0x80139638: 0xA6220058 */
    v0 = cpu->read_word(v1);  /* 0x8013963C: 0x8C620000 */
    /* nop */  /* 0x80139640: 0x00000000 */
    v0 = cpu->read_half(v0 + 4);  /* 0x80139644: 0x94420004 */
    /* nop */  /* 0x80139648: 0x00000000 */
    cpu->write_half(s1 + 90, (uint16_t)v0);  /* 0x8013964C: 0xA622005A */
    v0 = cpu->read_word(v1);  /* 0x80139650: 0x8C620000 */
    /* nop */  /* 0x80139654: 0x00000000 */
    v0 = cpu->read_half(v0 + 8);  /* 0x80139658: 0x94420008 */
    /* nop */  /* 0x8013965C: 0x00000000 */
    cpu->write_half(s1 + 92, (uint16_t)v0);  /* 0x80139660: 0xA622005C */
    v0 = s1 + 88;  /* 0x80139664: 0x26220058 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v0)));  /* 0x80139668: 0xC8400000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v0 + 4))));  /* 0x8013966C: 0xC8410004 */
    /* nop */  /* 0x80139670: 0x00000000 */
    /* nop */  /* 0x80139674: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x80139678: 0x4A180001 */
    
    psx_gte_stall(cpu);
    cpu->write_word((s3), (cpu->gte_data[14]));  /* 0x8013967C: 0xEA6E0000 */
    gte_precision_store_word((s3), 14);
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x80139680: 0x480C9800 */
    /* nop */  /* 0x80139684: 0x00000000 */
    t4 = (int32_t)t4 >> 2;  /* 0x80139688: 0x000C6083 */
    cpu->write_word(s5, t4);  /* 0x8013968C: 0xAEAC0000 */
    v0 = cpu->read_half(s4 + 36);  /* 0x80139690: 0x96820024 */
    v1 = cpu->read_word(s1 + 84);  /* 0x80139694: 0x8E230054 */
    v0 = (int32_t)(int16_t)v0;  /* 0x80139698: 0x00021400 */  /* 0x8013969C: 0x00021403 */
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));  /* 0x801396A0: 0x00620018 */
    v0 = cpu->read_word(s5);  /* 0x801396A4: 0x8EA20000 */
    v1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x801396A8: 0x00001812 */
    v0 <<= 2;  /* 0x801396AC: 0x00021080 */
    /* nop */  /* 0x801396B0: 0x00000000 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)v1 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)v1 % (int32_t)v0); } else { cpu->lo = ((int32_t)v1 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)v1; }
    psx_muldiv_set(cpu, 37u);  /* 0x801396B4: 0x0062001A */
    s0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x801396B8: 0x00008012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801396BC: 0x8E83000C */
    a0 = cpu->read_half(s3);  /* 0x801396C0: 0x96640000 */
    v0 = v1 << 2;  /* 0x801396C4: 0x00031080 */
    v0 += v1;  /* 0x801396C8: 0x00431021 */
    v0 <<= 3;  /* 0x801396CC: 0x000210C0 */
    v0 += s1;  /* 0x801396D0: 0x00511021 */
    v1 = (uint32_t)s0 >> 31;  /* 0x801396D4: 0x00101FC2 */
    v1 = s0 + v1;  /* 0x801396D8: 0x02031821 */
    a1 = (int32_t)v1 >> 1;  /* 0x801396DC: 0x00032843 */
    a0 -= a1;  /* 0x801396E0: 0x00852023 */
    cpu->write_half(v0 + 8, (uint16_t)a0);  /* 0x801396E4: 0xA4440008 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801396E8: 0x8E83000C */
    /* nop */  /* 0x801396EC: 0x00000000 */
    v0 = v1 << 2;  /* 0x801396F0: 0x00031080 */
    v0 += v1;  /* 0x801396F4: 0x00431021 */
    v0 <<= 3;  /* 0x801396F8: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x801396FC: 0x96630002 */
    v0 += s1;  /* 0x80139700: 0x00511021 */
    v1 -= a1;  /* 0x80139704: 0x00651823 */
    cpu->write_half(v0 + 10, (uint16_t)v1);  /* 0x80139708: 0xA443000A */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013970C: 0x8E83000C */
    /* nop */  /* 0x80139710: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139714: 0x00031080 */
    v0 += v1;  /* 0x80139718: 0x00431021 */
    v0 <<= 3;  /* 0x8013971C: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x80139720: 0x96630000 */
    v0 += s1;  /* 0x80139724: 0x00511021 */
    v1 -= a1;  /* 0x80139728: 0x00651823 */
    v1 += s0;  /* 0x8013972C: 0x00701821 */
    cpu->write_half(v0 + 16, (uint16_t)v1);  /* 0x80139730: 0xA4430010 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139734: 0x8E83000C */
    /* nop */  /* 0x80139738: 0x00000000 */
    v0 = v1 << 2;  /* 0x8013973C: 0x00031080 */
    v0 += v1;  /* 0x80139740: 0x00431021 */
    v0 <<= 3;  /* 0x80139744: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139748: 0x96630002 */
    v0 += s1;  /* 0x8013974C: 0x00511021 */
    v1 -= a1;  /* 0x80139750: 0x00651823 */
    cpu->write_half(v0 + 18, (uint16_t)v1);  /* 0x80139754: 0xA4430012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139758: 0x8E83000C */
    /* nop */  /* 0x8013975C: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139760: 0x00031080 */
    v0 += v1;  /* 0x80139764: 0x00431021 */
    v0 <<= 3;  /* 0x80139768: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x8013976C: 0x96630000 */
    v0 += s1;  /* 0x80139770: 0x00511021 */
    v1 -= a1;  /* 0x80139774: 0x00651823 */
    cpu->write_half(v0 + 24, (uint16_t)v1);  /* 0x80139778: 0xA4430018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013977C: 0x8E83000C */
    /* nop */  /* 0x80139780: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139784: 0x00031080 */
    v0 += v1;  /* 0x80139788: 0x00431021 */
    v0 <<= 3;  /* 0x8013978C: 0x000210C0 */
    a0 = v0 + s1;  /* 0x80139790: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139794: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x80139798: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x8013979C: 0x00031C00 */  /* 0x801397A0: 0x00031C03 */
    int cond_801397A4 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a1;  /* 0x801397A8: 0x00651823 */
    if (cond_801397A4) {
        psx_check_interrupts_at(cpu, 0x801397B4u);
        goto block_801397B4;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801397ACu);
    }

block_801397AC:
    /* delay slot (always executes) */
    v0 = v1 + a1;  /* 0x801397B0: 0x00651021 */
    psx_check_interrupts_at(cpu, 0x801397B8u);
    goto block_801397B8;  /* j */

block_801397B4:
    v0 = v1 + s0;  /* 0x801397B4: 0x00701021 */
    /* fall through to block_801397B8 */

block_801397B8:
    v1 = (uint32_t)s0 >> 31;  /* 0x801397B8: 0x00101FC2 */
    v1 = s0 + v1;  /* 0x801397BC: 0x02031821 */
    cpu->write_half(a0 + 26, (uint16_t)v0);  /* 0x801397C0: 0xA482001A */
    v0 = cpu->read_word(s4 + 12);  /* 0x801397C4: 0x8E82000C */
    a1 = (int32_t)v1 >> 1;  /* 0x801397C8: 0x00032843 */
    a0 = v0 << 2;  /* 0x801397CC: 0x00022080 */
    a0 += v0;  /* 0x801397D0: 0x00822021 */
    a0 <<= 3;  /* 0x801397D4: 0x000420C0 */
    v0 = cpu->read_half(s3);  /* 0x801397D8: 0x96620000 */
    a0 += s1;  /* 0x801397DC: 0x00912021 */
    v0 -= a1;  /* 0x801397E0: 0x00451023 */
    v0 += s0;  /* 0x801397E4: 0x00501021 */
    cpu->write_half(a0 + 32, (uint16_t)v0);  /* 0x801397E8: 0xA4820020 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801397EC: 0x8E83000C */
    /* nop */  /* 0x801397F0: 0x00000000 */
    v0 = v1 << 2;  /* 0x801397F4: 0x00031080 */
    v0 += v1;  /* 0x801397F8: 0x00431021 */
    v0 <<= 3;  /* 0x801397FC: 0x000210C0 */
    a0 = v0 + s1;  /* 0x80139800: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139804: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x80139808: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x8013980C: 0x00031C00 */  /* 0x80139810: 0x00031C03 */
    int cond_80139814 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a1;  /* 0x80139818: 0x00651823 */
    if (cond_80139814) {
        psx_check_interrupts_at(cpu, 0x80139824u);
        goto block_80139824;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8013981Cu);
    }

block_8013981C:
    /* delay slot (always executes) */
    v0 = v1 + a1;  /* 0x80139820: 0x00651021 */
    psx_check_interrupts_at(cpu, 0x80139828u);
    goto block_80139828;  /* j */

block_80139824:
    v0 = v1 + s0;  /* 0x80139824: 0x00701021 */
    /* fall through to block_80139828 */

block_80139828:
    /* delay slot (always executes) */
    cpu->write_half(a0 + 34, (uint16_t)v0);  /* 0x8013982C: 0xA4820022 */
    psx_check_interrupts_at(cpu, 0x80139D98u);
    cpu->pc = 0x80139D98u; return;  /* CPS j: split -> cps_80139d98 */

block_80139830:
    v0 = s1 + 88;  /* 0x80139830: 0x26220058 */
    cpu->pc = 0x80139834u; return;  /* fallthrough to split piece -> cps_80139834 */
}

/* cps_80139834 — clean CPS transliteration of br2eu_func_80139834 (guest 0x80139834)
 * from SLES_017.22_full_08.c. */
void cps_80139834(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x80139874u: goto block_80139874;
            default: break;
        }
    }
    /* Address: 0x80139834, Size: 288 bytes, Blocks: 2 */

block_80139834:
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v0)));  /* 0x80139834: 0xC8400000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v0 + 4))));  /* 0x80139838: 0xC8410004 */
    /* nop */  /* 0x8013983C: 0x00000000 */
    /* nop */  /* 0x80139840: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x80139844: 0x4A180001 */
    
    psx_gte_stall(cpu);
    cpu->write_word((s3), (cpu->gte_data[14]));  /* 0x80139848: 0xEA6E0000 */
    gte_precision_store_word((s3), 14);
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x8013984C: 0x480C9800 */
    /* nop */  /* 0x80139850: 0x00000000 */
    t4 = (int32_t)t4 >> 2;  /* 0x80139854: 0x000C6083 */
    cpu->write_word(s5, t4);  /* 0x80139858: 0xAEAC0000 */
    a0 = cpu->read_word(s5);  /* 0x8013985C: 0x8EA40000 */
    /* nop */  /* 0x80139860: 0x00000000 */
    v0 = a0 + -4;  /* 0x80139864: 0x2482FFFC */
    v0 = v0 < (uint32_t)2059;  /* 0x80139868: 0x2C42080B */
    int cond_8013986C = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139870: 0x00000000 */
    if (cond_8013986C) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x80139874u);
    }

block_80139874:
    v0 = cpu->read_half(s4 + 36);  /* 0x80139874: 0x96820024 */
    v1 = cpu->read_word(s1 + 84);  /* 0x80139878: 0x8E230054 */
    v0 = (int32_t)(int16_t)v0;  /* 0x8013987C: 0x00021400 */  /* 0x80139880: 0x00021403 */
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));  /* 0x80139884: 0x00620018 */
    v1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139888: 0x00001812 */
    v0 = a0 << 2;  /* 0x8013988C: 0x00041080 */
    /* nop */  /* 0x80139890: 0x00000000 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)v1 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)v1 % (int32_t)v0); } else { cpu->lo = ((int32_t)v1 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)v1; }
    psx_muldiv_set(cpu, 37u);  /* 0x80139894: 0x0062001A */
    s0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139898: 0x00008012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013989C: 0x8E83000C */
    a0 = cpu->read_half(s3);  /* 0x801398A0: 0x96640000 */
    v0 = v1 << 2;  /* 0x801398A4: 0x00031080 */
    v0 += v1;  /* 0x801398A8: 0x00431021 */
    v0 <<= 3;  /* 0x801398AC: 0x000210C0 */
    v0 += s1;  /* 0x801398B0: 0x00511021 */
    v1 = (uint32_t)s0 >> 31;  /* 0x801398B4: 0x00101FC2 */
    v1 = s0 + v1;  /* 0x801398B8: 0x02031821 */
    a1 = (int32_t)v1 >> 1;  /* 0x801398BC: 0x00032843 */
    a0 -= a1;  /* 0x801398C0: 0x00852023 */
    cpu->write_half(v0 + 8, (uint16_t)a0);  /* 0x801398C4: 0xA4440008 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801398C8: 0x8E83000C */
    /* nop */  /* 0x801398CC: 0x00000000 */
    v0 = v1 << 2;  /* 0x801398D0: 0x00031080 */
    v0 += v1;  /* 0x801398D4: 0x00431021 */
    v0 <<= 3;  /* 0x801398D8: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x801398DC: 0x96630002 */
    v0 += s1;  /* 0x801398E0: 0x00511021 */
    v1 -= a1;  /* 0x801398E4: 0x00651823 */
    cpu->write_half(v0 + 10, (uint16_t)v1);  /* 0x801398E8: 0xA443000A */
    v1 = cpu->read_word(s4 + 12);  /* 0x801398EC: 0x8E83000C */
    /* nop */  /* 0x801398F0: 0x00000000 */
    v0 = v1 << 2;  /* 0x801398F4: 0x00031080 */
    v0 += v1;  /* 0x801398F8: 0x00431021 */
    v0 <<= 3;  /* 0x801398FC: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x80139900: 0x96630000 */
    v0 += s1;  /* 0x80139904: 0x00511021 */
    v1 -= a1;  /* 0x80139908: 0x00651823 */
    v1 += s0;  /* 0x8013990C: 0x00701821 */
    cpu->write_half(v0 + 16, (uint16_t)v1);  /* 0x80139910: 0xA4430010 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139914: 0x8E83000C */
    /* nop */  /* 0x80139918: 0x00000000 */
    v0 = v1 << 2;  /* 0x8013991C: 0x00031080 */
    v0 += v1;  /* 0x80139920: 0x00431021 */
    v0 <<= 3;  /* 0x80139924: 0x000210C0 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139928: 0x96630002 */
    v0 += s1;  /* 0x8013992C: 0x00511021 */
    v1 -= a1;  /* 0x80139930: 0x00651823 */
    cpu->write_half(v0 + 18, (uint16_t)v1);  /* 0x80139934: 0xA4430012 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139938: 0x8E83000C */
    /* nop */  /* 0x8013993C: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139940: 0x00031080 */
    v0 += v1;  /* 0x80139944: 0x00431021 */
    v0 <<= 3;  /* 0x80139948: 0x000210C0 */
    v1 = cpu->read_half(s3);  /* 0x8013994C: 0x96630000 */
    v0 += s1;  /* 0x80139950: 0x00511021 */
    cpu->pc = 0x80139954u; return;  /* fallthrough to split piece -> cps_80139954 */
}

/* cps_80139954 — clean CPS transliteration of br2eu_func_80139954 (guest 0x80139954)
 * from SLES_017.22_full_08.c. */
void cps_80139954(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x8013998Cu: goto block_8013998C;
            case 0x80139994u: goto block_80139994;
            case 0x80139998u: goto block_80139998;
            case 0x801399FCu: goto block_801399FC;
            case 0x80139A04u: goto block_80139A04;
            case 0x80139A08u: goto block_80139A08;
            default: break;
        }
    }
    /* Address: 0x80139954, Size: 184 bytes, Blocks: 7 */

block_80139954:
    v1 -= a1;  /* 0x80139954: 0x00651823 */
    cpu->write_half(v0 + 24, (uint16_t)v1);  /* 0x80139958: 0xA4430018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x8013995C: 0x8E83000C */
    /* nop */  /* 0x80139960: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139964: 0x00031080 */
    v0 += v1;  /* 0x80139968: 0x00431021 */
    v0 <<= 3;  /* 0x8013996C: 0x000210C0 */
    a0 = v0 + s1;  /* 0x80139970: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139974: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x80139978: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x8013997C: 0x00031C00 */  /* 0x80139980: 0x00031C03 */
    int cond_80139984 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a1;  /* 0x80139988: 0x00651823 */
    if (cond_80139984) {
        psx_check_interrupts_at(cpu, 0x80139994u);
        goto block_80139994;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8013998Cu);
    }

block_8013998C:
    /* delay slot (always executes) */
    v0 = v1 + a1;  /* 0x80139990: 0x00651021 */
    psx_check_interrupts_at(cpu, 0x80139998u);
    goto block_80139998;  /* j */

block_80139994:
    v0 = v1 + s0;  /* 0x80139994: 0x00701021 */
    /* fall through to block_80139998 */

block_80139998:
    v1 = (uint32_t)s0 >> 31;  /* 0x80139998: 0x00101FC2 */
    v1 = s0 + v1;  /* 0x8013999C: 0x02031821 */
    cpu->write_half(a0 + 26, (uint16_t)v0);  /* 0x801399A0: 0xA482001A */
    v0 = cpu->read_word(s4 + 12);  /* 0x801399A4: 0x8E82000C */
    a1 = (int32_t)v1 >> 1;  /* 0x801399A8: 0x00032843 */
    a0 = v0 << 2;  /* 0x801399AC: 0x00022080 */
    a0 += v0;  /* 0x801399B0: 0x00822021 */
    a0 <<= 3;  /* 0x801399B4: 0x000420C0 */
    v0 = cpu->read_half(s3);  /* 0x801399B8: 0x96620000 */
    a0 += s1;  /* 0x801399BC: 0x00912021 */
    v0 -= a1;  /* 0x801399C0: 0x00451023 */
    v0 += s0;  /* 0x801399C4: 0x00501021 */
    cpu->write_half(a0 + 32, (uint16_t)v0);  /* 0x801399C8: 0xA4820020 */
    v1 = cpu->read_word(s4 + 12);  /* 0x801399CC: 0x8E83000C */
    /* nop */  /* 0x801399D0: 0x00000000 */
    v0 = v1 << 2;  /* 0x801399D4: 0x00031080 */
    v0 += v1;  /* 0x801399D8: 0x00431021 */
    v0 <<= 3;  /* 0x801399DC: 0x000210C0 */
    a0 = v0 + s1;  /* 0x801399E0: 0x00512021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x801399E4: 0x96630002 */
    v0 = cpu->read_byte(s4 + 21);  /* 0x801399E8: 0x92820015 */
    v1 = (int32_t)(int16_t)v1;  /* 0x801399EC: 0x00031C00 */  /* 0x801399F0: 0x00031C03 */
    int cond_801399F4 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v1 -= a1;  /* 0x801399F8: 0x00651823 */
    if (cond_801399F4) {
        psx_check_interrupts_at(cpu, 0x80139A04u);
        goto block_80139A04;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x801399FCu);
    }

block_801399FC:
    /* delay slot (always executes) */
    v0 = v1 + a1;  /* 0x80139A00: 0x00651021 */
    psx_check_interrupts_at(cpu, 0x80139A08u);
    goto block_80139A08;  /* j */

block_80139A04:
    v0 = v1 + s0;  /* 0x80139A04: 0x00701021 */
    /* fall through to block_80139A08 */

block_80139A08:
    cpu->write_half(a0 + 34, (uint16_t)v0);  /* 0x80139A08: 0xA4820022 */
    cpu->pc = 0x80139a0cu; return;  /* fallthrough to split piece -> cps_80139a0c */
}

/* cps_80139a0c — clean CPS transliteration of br2eu_func_80139A0C (guest 0x80139a0c)
 * from SLES_017.22_full_08.c. */
void cps_80139a0c(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x80139BC4u: goto block_80139BC4;
            case 0x80139C00u: goto block_80139C00;
            case 0x80139C3Cu: goto block_80139C3C;
            case 0x80139C78u: goto block_80139C78;
            case 0x80139CB4u: goto block_80139CB4;
            case 0x80139CF0u: goto block_80139CF0;
            case 0x80139D2Cu: goto block_80139D2C;
            case 0x80139D68u: goto block_80139D68;
            case 0x80139A74u: goto block_80139A74;
            case 0x80139AB8u: goto block_80139AB8;
            case 0x80139AC8u: goto block_80139AC8;
            case 0x80139AECu: goto block_80139AEC;
            case 0x80139AF0u: goto block_80139AF0;
            case 0x80139B78u: goto block_80139B78;
            case 0x80139BACu: goto block_80139BAC;
            case 0x80139BB8u: goto block_80139BB8;
            default: break;
        }
    }
    /* Address: 0x80139A0C, Size: 908 bytes, Blocks: 17 */

block_80139A0C:
    v0 = cpu->read_word(s4 + 12);  /* 0x80139A0C: 0x8E82000C */
    a0 = cpu->read_word(s4 + 8);  /* 0x80139A10: 0x8E840008 */
    v1 = v0 << 2;  /* 0x80139A14: 0x00021880 */
    v1 += v0;  /* 0x80139A18: 0x00621821 */
    v1 <<= 3;  /* 0x80139A1C: 0x000318C0 */
    v0 = cpu->read_word(s5);  /* 0x80139A20: 0x8EA20000 */
    v1 += s1;  /* 0x80139A24: 0x00711821 */
    v0 <<= 2;  /* 0x80139A28: 0x00021080 */
    v0 += a0;  /* 0x80139A2C: 0x00441021 */
    v0 = cpu->read_word(v0);  /* 0x80139A30: 0x8C420000 */
    a0 = 0x09000000u;  /* 0x09000000 */  /* 0x80139A34: 0x3C040900 */
    v0 |= a0;  /* 0x80139A38: 0x00441025 */
    cpu->write_word(v1, v0);  /* 0x80139A3C: 0xAC620000 */
    v1 = cpu->read_word(s5);  /* 0x80139A40: 0x8EA30000 */
    v0 = cpu->read_word(s4 + 8);  /* 0x80139A44: 0x8E820008 */
    a0 = cpu->read_word(s4 + 12);  /* 0x80139A48: 0x8E84000C */
    v1 <<= 2;  /* 0x80139A4C: 0x00031880 */
    v1 += v0;  /* 0x80139A50: 0x00621821 */
    v0 = a0 << 2;  /* 0x80139A54: 0x00041080 */
    v0 += a0;  /* 0x80139A58: 0x00441021 */
    v0 <<= 3;  /* 0x80139A5C: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139A60: 0x02221021 */
    v0 <<= 8;  /* 0x80139A64: 0x00021200 */
    v0 = (uint32_t)v0 >> 8;  /* 0x80139A68: 0x00021202 */
    /* delay slot (always executes) */
    cpu->write_word(v1, v0);  /* 0x80139A70: 0xAC620000 */
    psx_check_interrupts_at(cpu, 0x80139DE8u);
    cpu->pc = 0x80139DE8u; return;  /* CPS j: split -> impact_fx_type_alias (0x80139DE8) */

block_80139A74:
    v0 = s1 + 88;  /* 0x80139A74: 0x26220058 */
    
    psx_gte_stall(cpu);
    cpu->gte_data[0] = (cpu->read_word((v0)));  /* 0x80139A78: 0xC8400000 */
    
    psx_gte_stall(cpu);
    gte_write_data(cpu, 1, (cpu->read_word((v0 + 4))));  /* 0x80139A7C: 0xC8410004 */
    /* nop */  /* 0x80139A80: 0x00000000 */
    /* nop */  /* 0x80139A84: 0x00000000 */
    gte_execute(cpu, 0x0180001);  /* gte cmd 0x01 */  /* 0x80139A88: 0x4A180001 */
    
    psx_gte_stall(cpu);
    cpu->write_word((s3), (cpu->gte_data[14]));  /* 0x80139A8C: 0xEA6E0000 */
    gte_precision_store_word((s3), 14);
    
    psx_gte_read(cpu, 12);
    t4 = gte_read_data(cpu, 19);  /* mfc2 */  /* 0x80139A90: 0x480C9800 */
    /* nop */  /* 0x80139A94: 0x00000000 */
    t4 = (int32_t)t4 >> 2;  /* 0x80139A98: 0x000C6083 */
    cpu->write_word(s5, t4);  /* 0x80139A9C: 0xAEAC0000 */
    v0 = cpu->read_word(s5);  /* 0x80139AA0: 0x8EA20000 */
    /* nop */  /* 0x80139AA4: 0x00000000 */
    v0 -= 4;  /* 0x80139AA8: 0x2442FFFC */
    v0 = v0 < (uint32_t)2059;  /* 0x80139AAC: 0x2C42080B */
    int cond_80139AB0 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139AB4: 0x00000000 */
    if (cond_80139AB0) {
        psx_check_interrupts_at(cpu, 0x80139DE8u);
        cpu->pc = 0x80139DE8u; return;  /* CPS taken: split -> impact_fx_type_alias (0x80139DE8) */
    } else {
        psx_check_interrupts_at(cpu, 0x80139AB8u);
    }

block_80139AB8:
    v0 = cpu->read_half(s4 + 130);  /* 0x80139AB8: 0x96820082 */
    s2 = cpu->read_word(s1 + 96);  /* 0x80139ABC: 0x8E320060 */
    int cond_80139AC0 = (v0 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139AC4: 0x00000000 */
    if (cond_80139AC0) {
        psx_check_interrupts_at(cpu, 0x80139B78u);
        goto block_80139B78;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139AC8u);
    }

block_80139AC8:
    a0 = cpu->read_half(s2 + 2);  /* 0x80139AC8: 0x96440002 */
    v0 = cpu->read_half(s2);  /* 0x80139ACC: 0x96420000 */
    v1 = a0;  /* 0x80139AD0: 0x00801821 */
    v0 += a0;  /* 0x80139AD4: 0x00441021 */
    v1 -= 50;  /* 0x80139AD8: 0x2463FFCE */
    cpu->write_half(s2 + 2, (uint16_t)v1);  /* 0x80139ADC: 0xA6430002 */
    v1 <<= 16;  /* 0x80139AE0: 0x00031C00 */
    int cond_80139AE4 = ((int32_t)v1 >= 0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(s2, (uint16_t)v0);  /* 0x80139AE8: 0xA6420000 */
    if (cond_80139AE4) {
        psx_check_interrupts_at(cpu, 0x80139AF0u);
        goto block_80139AF0;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139AECu);
    }

block_80139AEC:
    cpu->write_half(s2 + 2, (uint16_t)zero);  /* 0x80139AEC: 0xA6400002 */
    /* fall through to block_80139AF0 */

block_80139AF0:
    v0 = cpu->read_word(s1 + 84);  /* 0x80139AF0: 0x8E220054 */
    /* nop */  /* 0x80139AF4: 0x00000000 */
    v0 += 4;  /* 0x80139AF8: 0x24420004 */
    cpu->write_word(s1 + 84, v0);  /* 0x80139AFC: 0xAE220054 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139B00: 0x8E83000C */
    /* nop */  /* 0x80139B04: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139B08: 0x00031080 */
    v0 += v1;  /* 0x80139B0C: 0x00431021 */
    v0 <<= 3;  /* 0x80139B10: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139B14: 0x02221021 */
    v1 = cpu->read_byte(v0 + 4);  /* 0x80139B18: 0x90430004 */
    /* nop */  /* 0x80139B1C: 0x00000000 */
    v1 -= 24;  /* 0x80139B20: 0x2463FFE8 */
    cpu->write_byte(v0 + 4, (uint8_t)v1);  /* 0x80139B24: 0xA0430004 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139B28: 0x8E83000C */
    /* nop */  /* 0x80139B2C: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139B30: 0x00031080 */
    v0 += v1;  /* 0x80139B34: 0x00431021 */
    v0 <<= 3;  /* 0x80139B38: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139B3C: 0x02221021 */
    v1 = cpu->read_byte(v0 + 5);  /* 0x80139B40: 0x90430005 */
    /* nop */  /* 0x80139B44: 0x00000000 */
    v1 -= 24;  /* 0x80139B48: 0x2463FFE8 */
    cpu->write_byte(v0 + 5, (uint8_t)v1);  /* 0x80139B4C: 0xA0430005 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139B50: 0x8E83000C */
    /* nop */  /* 0x80139B54: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139B58: 0x00031080 */
    v0 += v1;  /* 0x80139B5C: 0x00431021 */
    v0 <<= 3;  /* 0x80139B60: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139B64: 0x02221021 */
    v1 = cpu->read_byte(v0 + 6);  /* 0x80139B68: 0x90430006 */
    /* nop */  /* 0x80139B6C: 0x00000000 */
    v1 -= 24;  /* 0x80139B70: 0x2463FFE8 */
    cpu->write_byte(v0 + 6, (uint8_t)v1);  /* 0x80139B74: 0xA0430006 */
    /* fall through to block_80139B78 */

block_80139B78:
    v0 = cpu->read_half(s4 + 36);  /* 0x80139B78: 0x96820024 */
    v1 = cpu->read_word(s1 + 84);  /* 0x80139B7C: 0x8E230054 */
    v0 = (int32_t)(int16_t)v0;  /* 0x80139B80: 0x00021400 */  /* 0x80139B84: 0x00021403 */
    { int64_t result = (int64_t)(int32_t)v1 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(v1));  /* 0x80139B88: 0x00620018 */
    v0 = cpu->read_word(s5);  /* 0x80139B8C: 0x8EA20000 */
    t0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139B90: 0x00004012 */
    v1 = cpu->read_byte(s4 + 21);  /* 0x80139B94: 0x92830015 */
    v0 <<= 2;  /* 0x80139B98: 0x00021080 */
    if (v0 != 0) { cpu->lo = (uint32_t)((int32_t)t0 / (int32_t)v0); cpu->hi = (uint32_t)((int32_t)t0 % (int32_t)v0); } else { cpu->lo = ((int32_t)t0 >= 0) ? 0xFFFFFFFF : 1; cpu->hi = (uint32_t)t0; }
    psx_muldiv_set(cpu, 37u);  /* 0x80139B9C: 0x0102001A */
    s0 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139BA0: 0x00008012 */
    int cond_80139BA4 = (v1 != zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    s5 = s0;  /* 0x80139BA8: 0x0200A821 */
    if (cond_80139BA4) {
        psx_check_interrupts_at(cpu, 0x80139BB8u);
        goto block_80139BB8;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x80139BACu);
    }

block_80139BAC:
    v0 = (uint32_t)s0 >> 31;  /* 0x80139BAC: 0x001017C2 */
    v0 = s0 + v0;  /* 0x80139BB0: 0x02021021 */
    s5 = (int32_t)v0 >> 1;  /* 0x80139BB4: 0x0002A843 */
    /* fall through to block_80139BB8 */

block_80139BB8:
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139BB8: 0x86440000 */
    ra = 0x80139BC4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139BC0: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018D298u);
    cpu->pc = 0x8018D298u; return;  /* CPS jal -> lut_cos_q12 (0x8018D298) */

block_80139BC4:
    { int64_t result = (int64_t)(int32_t)s0 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s0));  /* 0x80139BC4: 0x02020018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139BC8: 0x8E83000C */
    /* nop */  /* 0x80139BCC: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139BD0: 0x00031080 */
    v0 += v1;  /* 0x80139BD4: 0x00431021 */
    v0 <<= 3;  /* 0x80139BD8: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139BDC: 0x02221021 */
    v1 = cpu->read_half(s3);  /* 0x80139BE0: 0x96630000 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139BE4: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139BE8: 0x00092303 */
    v1 += a0;  /* 0x80139BEC: 0x00641821 */
    cpu->write_half(v0 + 8, (uint16_t)v1);  /* 0x80139BF0: 0xA4430008 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139BF4: 0x86440000 */
    ra = 0x80139C00u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139BFC: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018D298u);
    cpu->pc = 0x8018D298u; return;  /* CPS jal -> lut_cos_q12 (0x8018D298) */

block_80139C00:
    { int64_t result = (int64_t)(int32_t)s0 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s0));  /* 0x80139C00: 0x02020018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139C04: 0x8E83000C */
    /* nop */  /* 0x80139C08: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139C0C: 0x00031080 */
    v0 += v1;  /* 0x80139C10: 0x00431021 */
    v0 <<= 3;  /* 0x80139C14: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139C18: 0x02221021 */
    v1 = cpu->read_half(s3);  /* 0x80139C1C: 0x96630000 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139C20: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139C24: 0x00092303 */
    v1 -= a0;  /* 0x80139C28: 0x00641823 */
    cpu->write_half(v0 + 32, (uint16_t)v1);  /* 0x80139C2C: 0xA4430020 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139C30: 0x86440000 */
    ra = 0x80139C3Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139C38: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018D29Cu);
    cpu->pc = 0x8018D29Cu; return;  /* CPS jal -> lut_sin_q12 (0x8018D29C) */

block_80139C3C:
    { int64_t result = (int64_t)(int32_t)s5 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s5));  /* 0x80139C3C: 0x02A20018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139C40: 0x8E83000C */
    /* nop */  /* 0x80139C44: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139C48: 0x00031080 */
    v0 += v1;  /* 0x80139C4C: 0x00431021 */
    v0 <<= 3;  /* 0x80139C50: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139C54: 0x02221021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139C58: 0x96630002 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139C5C: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139C60: 0x00092303 */
    v1 += a0;  /* 0x80139C64: 0x00641821 */
    cpu->write_half(v0 + 10, (uint16_t)v1);  /* 0x80139C68: 0xA443000A */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139C6C: 0x86440000 */
    ra = 0x80139C78u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x80139C74: 0x00000000 */
    psx_check_interrupts_at(cpu, 0x8018D29Cu);
    cpu->pc = 0x8018D29Cu; return;  /* CPS jal -> lut_sin_q12 (0x8018D29C) */

block_80139C78:
    { int64_t result = (int64_t)(int32_t)s5 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s5));  /* 0x80139C78: 0x02A20018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139C7C: 0x8E83000C */
    /* nop */  /* 0x80139C80: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139C84: 0x00031080 */
    v0 += v1;  /* 0x80139C88: 0x00431021 */
    v0 <<= 3;  /* 0x80139C8C: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139C90: 0x02221021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139C94: 0x96630002 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139C98: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139C9C: 0x00092303 */
    v1 -= a0;  /* 0x80139CA0: 0x00641823 */
    cpu->write_half(v0 + 34, (uint16_t)v1);  /* 0x80139CA4: 0xA4430022 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139CA8: 0x86440000 */
    ra = 0x80139CB4u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    a0 += 1024;  /* 0x80139CB0: 0x24840400 */
    psx_check_interrupts_at(cpu, 0x8018D298u);
    cpu->pc = 0x8018D298u; return;  /* CPS jal -> lut_cos_q12 (0x8018D298) */

block_80139CB4:
    { int64_t result = (int64_t)(int32_t)s0 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s0));  /* 0x80139CB4: 0x02020018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139CB8: 0x8E83000C */
    /* nop */  /* 0x80139CBC: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139CC0: 0x00031080 */
    v0 += v1;  /* 0x80139CC4: 0x00431021 */
    v0 <<= 3;  /* 0x80139CC8: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139CCC: 0x02221021 */
    v1 = cpu->read_half(s3);  /* 0x80139CD0: 0x96630000 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139CD4: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139CD8: 0x00092303 */
    v1 += a0;  /* 0x80139CDC: 0x00641821 */
    cpu->write_half(v0 + 16, (uint16_t)v1);  /* 0x80139CE0: 0xA4430010 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139CE4: 0x86440000 */
    ra = 0x80139CF0u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    a0 += 1024;  /* 0x80139CEC: 0x24840400 */
    psx_check_interrupts_at(cpu, 0x8018D298u);
    cpu->pc = 0x8018D298u; return;  /* CPS jal -> lut_cos_q12 (0x8018D298) */

block_80139CF0:
    { int64_t result = (int64_t)(int32_t)s0 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s0));  /* 0x80139CF0: 0x02020018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139CF4: 0x8E83000C */
    /* nop */  /* 0x80139CF8: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139CFC: 0x00031080 */
    v0 += v1;  /* 0x80139D00: 0x00431021 */
    v0 <<= 3;  /* 0x80139D04: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139D08: 0x02221021 */
    v1 = cpu->read_half(s3);  /* 0x80139D0C: 0x96630000 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139D10: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139D14: 0x00092303 */
    v1 -= a0;  /* 0x80139D18: 0x00641823 */
    cpu->write_half(v0 + 24, (uint16_t)v1);  /* 0x80139D1C: 0xA4430018 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139D20: 0x86440000 */
    ra = 0x80139D2Cu;  /* jal link before delay slot */
    /* delay slot (always executes) */
    a0 += 1024;  /* 0x80139D28: 0x24840400 */
    psx_check_interrupts_at(cpu, 0x8018D29Cu);
    cpu->pc = 0x8018D29Cu; return;  /* CPS jal -> lut_sin_q12 (0x8018D29C) */

block_80139D2C:
    { int64_t result = (int64_t)(int32_t)s5 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s5));  /* 0x80139D2C: 0x02A20018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139D30: 0x8E83000C */
    /* nop */  /* 0x80139D34: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139D38: 0x00031080 */
    v0 += v1;  /* 0x80139D3C: 0x00431021 */
    v0 <<= 3;  /* 0x80139D40: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139D44: 0x02221021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139D48: 0x96630002 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139D4C: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139D50: 0x00092303 */
    v1 += a0;  /* 0x80139D54: 0x00641821 */
    cpu->write_half(v0 + 18, (uint16_t)v1);  /* 0x80139D58: 0xA4430012 */
    a0 = (int32_t)(int16_t)cpu->read_half(s2);  /* 0x80139D5C: 0x86440000 */
    ra = 0x80139D68u;  /* jal link before delay slot */
    /* delay slot (always executes) */
    a0 += 1024;  /* 0x80139D64: 0x24840400 */
    psx_check_interrupts_at(cpu, 0x8018D29Cu);
    cpu->pc = 0x8018D29Cu; return;  /* CPS jal -> lut_sin_q12 (0x8018D29C) */

block_80139D68:
    { int64_t result = (int64_t)(int32_t)s5 * (int64_t)(int32_t)v0; cpu->lo = (uint32_t)result; cpu->hi = (uint32_t)(result >> 32); }
    psx_muldiv_set(cpu, psx_mult_latency_s(s5));  /* 0x80139D68: 0x02A20018 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139D6C: 0x8E83000C */
    /* nop */  /* 0x80139D70: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139D74: 0x00031080 */
    v0 += v1;  /* 0x80139D78: 0x00431021 */
    v0 <<= 3;  /* 0x80139D7C: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139D80: 0x02221021 */
    v1 = cpu->read_half(s3 + 2);  /* 0x80139D84: 0x96630002 */
    t1 = cpu->lo;
    psx_muldiv_stall(cpu);  /* 0x80139D88: 0x00004812 */
    a0 = (int32_t)t1 >> 12;  /* 0x80139D8C: 0x00092303 */
    v1 -= a0;  /* 0x80139D90: 0x00641823 */
    cpu->write_half(v0 + 26, (uint16_t)v1);  /* 0x80139D94: 0xA443001A */
    cpu->pc = 0x80139d98u; return;  /* fallthrough to split piece -> cps_80139d98 */
}

/* cps_80139d98 — clean CPS transliteration of br2eu_func_80139D98 (guest 0x80139d98)
 * from SLES_017.22_full_08.c. */
void cps_80139d98(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    /* Address: 0x80139D98, Size: 116 bytes, Blocks: 1 */

block_80139D98:
    v1 = cpu->read_word(s4 + 12);  /* 0x80139D98: 0x8E83000C */
    a0 = 0x09000000u;  /* 0x09000000 */  /* 0x80139D9C: 0x3C040900 */
    v0 = v1 << 2;  /* 0x80139DA0: 0x00031080 */
    v0 += v1;  /* 0x80139DA4: 0x00431021 */
    v1 = cpu->read_word(s4 + 8);  /* 0x80139DA8: 0x8E830008 */
    v0 <<= 3;  /* 0x80139DAC: 0x000210C0 */
    v1 = cpu->read_word(v1 + 12);  /* 0x80139DB0: 0x8C63000C */
    v0 += s1;  /* 0x80139DB4: 0x00511021 */
    v1 |= a0;  /* 0x80139DB8: 0x00641825 */
    cpu->write_word(v0, v1);  /* 0x80139DBC: 0xAC430000 */
    v1 = cpu->read_word(s4 + 12);  /* 0x80139DC0: 0x8E83000C */
    /* nop */  /* 0x80139DC4: 0x00000000 */
    v0 = v1 << 2;  /* 0x80139DC8: 0x00031080 */
    v0 += v1;  /* 0x80139DCC: 0x00431021 */
    v0 <<= 3;  /* 0x80139DD0: 0x000210C0 */
    v0 = s1 + v0;  /* 0x80139DD4: 0x02221021 */
    v0 <<= 8;  /* 0x80139DD8: 0x00021200 */
    v1 = cpu->read_word(s4 + 8);  /* 0x80139DDC: 0x8E830008 */
    v0 = (uint32_t)v0 >> 8;  /* 0x80139DE0: 0x00021202 */
    cpu->write_word(v1 + 12, v0);  /* 0x80139DE4: 0xAC62000C */
    ra = cpu->read_word(sp + 56);  /* 0x80139DE8: 0x8FBF0038 */
    s5 = cpu->read_word(sp + 52);  /* 0x80139DEC: 0x8FB50034 */
    s4 = cpu->read_word(sp + 48);  /* 0x80139DF0: 0x8FB40030 */
    s3 = cpu->read_word(sp + 44);  /* 0x80139DF4: 0x8FB3002C */
    s2 = cpu->read_word(sp + 40);  /* 0x80139DF8: 0x8FB20028 */
    s1 = cpu->read_word(sp + 36);  /* 0x80139DFC: 0x8FB10024 */
    s0 = cpu->read_word(sp + 32);  /* 0x80139E00: 0x8FB00020 */
    uint32_t jt_80139E04 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    sp += 64;  /* 0x80139E08: 0x27BD0040 */
    psx_check_interrupts_at(cpu, jt_80139E04);
    cpu->pc = jt_80139E04; return;  /* CPS: jr $ra */
}

/* cps_80139f1c — clean CPS transliteration of br2eu_func_80139F1C (guest 0x80139f1c)
 * from SLES_017.22_full_08.c. */

/* cps_80139f20 — clean CPS transliteration of br2eu_func_80139F20 (guest 0x80139f20)
 * from SLES_017.22_full_08.c. */

/* cps_80139f28 — clean CPS transliteration of br2eu_func_80139F28 (guest 0x80139f28)
 * from SLES_017.22_full_08.c. */

/* cps_80139f40 — clean CPS transliteration of br2eu_func_80139F40 (guest 0x80139f40)
 * from SLES_017.22_full_08.c. */

/* cps_80139f58 — clean CPS transliteration of br2eu_func_80139F58 (guest 0x80139f58)
 * from SLES_017.22_full_08.c. */

/* cps_80139f68 — clean CPS transliteration of br2eu_func_80139F68 (guest 0x80139f68)
 * from SLES_017.22_full_08.c. */

/* cps_80139f78 — clean CPS transliteration of br2eu_func_80139F78 (guest 0x80139f78)
 * from SLES_017.22_full_08.c. */

/* cps_80139f8c — clean CPS transliteration of br2eu_func_80139F8C (guest 0x80139f8c)
 * from SLES_017.22_full_08.c. */

/* cps_80139f90 — clean CPS transliteration of br2eu_func_80139F90 (guest 0x80139f90)
 * from SLES_017.22_full_08.c. */

/* cps_80139fb0 — clean CPS transliteration of br2eu_func_80139FB0 (guest 0x80139fb0)
 * from SLES_017.22_full_08.c. */

/* cps_80139fb8 — clean CPS transliteration of br2eu_func_80139FB8 (guest 0x80139fb8)
 * from SLES_017.22_full_08.c. */

/* cps_8013a468 — clean CPS transliteration of br2eu_func_8013A468 (guest 0x8013a468)
 * from SLES_017.22_full_08.c. */

/* cps_8013a470 — clean CPS transliteration of br2eu_func_8013A470 (guest 0x8013a470)
 * from SLES_017.22_full_08.c. */

/* cps_8013a4e4 — clean CPS transliteration of br2eu_func_8013A4E4 (guest 0x8013a4e4)
 * from SLES_017.22_full_08.c. */

/* cps_8013a514 — clean CPS transliteration of br2eu_func_8013A514 (guest 0x8013a514)
 * from SLES_017.22_full_08.c. */

/* cps_8013a9a8 — clean CPS transliteration of br2eu_func_8013A9A8 (guest 0x8013a9a8)
 * from SLES_017.22_full_08.c. */

/* cps_8013ab40 — clean CPS transliteration of popup_field_update (br2eu_func_8013AB40) (guest 0x8013ab40)
 * from SLES_017.22_full_08.c. */

/* cps_8013ab68 — clean CPS transliteration of br2eu_func_8013AB68 (guest 0x8013ab68)
 * from SLES_017.22_full_08.c. */

/* cps_8013ab7c — clean CPS transliteration of br2eu_func_8013AB7C (guest 0x8013ab7c)
 * from SLES_017.22_full_08.c. */

/* cps_8013ac6c — clean CPS transliteration of br2eu_func_8013AC6C (guest 0x8013ac6c)
 * from SLES_017.22_full_08.c. */

/* cps_8013ac70 — clean CPS transliteration of br2eu_func_8013AC70 (guest 0x8013ac70)
 * from SLES_017.22_full_08.c. */

/* cps_8013ad9c — clean CPS transliteration of br2eu_func_8013AD9C (guest 0x8013ad9c)
 * from SLES_017.22_full_08.c. */

/* cps_8013adf0 — clean CPS transliteration of br2eu_func_8013ADF0 (guest 0x8013adf0)
 * from SLES_017.22_full_08.c. */

/* cps_8013ae1c — clean CPS transliteration of br2eu_func_8013AE1C (guest 0x8013ae1c)
 * from SLES_017.22_full_08.c. */

/* cps_8013b1a4 — clean CPS transliteration of br2eu_func_8013B1A4 (guest 0x8013b1a4)
 * from SLES_017.22_full_09.c. */

/* cps_8013b1d8 — clean CPS transliteration of br2eu_func_8013B1D8 (guest 0x8013b1d8)
 * from SLES_017.22_full_09.c. */

/* cps_8013b334 — clean CPS transliteration of br2eu_func_8013B334 (guest 0x8013b334)
 * from SLES_017.22_full_09.c. */

/* cps_8013b39c — clean CPS transliteration of br2eu_func_8013B39C (guest 0x8013b39c)
 * from SLES_017.22_full_09.c. */

/* cps_8013b3a8 — clean CPS transliteration of br2eu_func_8013B3A8 (guest 0x8013b3a8)
 * from SLES_017.22_full_09.c. */

/* cps_8013b508 — clean CPS transliteration of br2eu_func_8013B508 (guest 0x8013b508)
 * from SLES_017.22_full_09.c. */

/* cps_8013b544 — clean CPS transliteration of br2eu_func_8013B544 (guest 0x8013b544)
 * from SLES_017.22_full_09.c. */

/* cps_8013b548 — clean CPS transliteration of br2eu_func_8013B548 (guest 0x8013b548)
 * from SLES_017.22_full_09.c. */

/* cps_8013b578 — clean CPS transliteration of br2eu_func_8013B578 (guest 0x8013b578)
 * from SLES_017.22_full_09.c. */

/* cps_8013b72c — clean CPS transliteration of br2eu_func_8013B72C (guest 0x8013b72c)
 * from SLES_017.22_full_09.c. */

/* cps_8013b844 — clean CPS transliteration of br2eu_func_8013B844 (guest 0x8013b844)
 * from SLES_017.22_full_09.c. */

/* cps_8013bdc4 — clean CPS transliteration of br2eu_func_8013BDC4 (guest 0x8013bdc4)
 * from SLES_017.22_full_09.c. */

/* cps_8013bf20 — clean CPS transliteration of br2eu_func_8013BF20 (guest 0x8013bf20)
 * from SLES_017.22_full_09.c. */

/* cps_8013bf2c — clean CPS transliteration of br2eu_func_8013BF2C (guest 0x8013bf2c)
 * from SLES_017.22_full_09.c. */

/* cps_8013c50c — clean CPS transliteration of br2eu_func_8013C50C (guest 0x8013c50c)
 * from SLES_017.22_full_09.c. */

/* cps_8013c510 — clean CPS transliteration of br2eu_func_8013C510 (guest 0x8013c510)
 * from SLES_017.22_full_09.c. */

/* cps_8013c540 — clean CPS transliteration of br2eu_func_8013C540 (guest 0x8013c540)
 * from SLES_017.22_full_09.c. */

/* cps_8013c578 — clean CPS transliteration of br2eu_func_8013C578 (guest 0x8013c578)
 * from SLES_017.22_full_09.c. */

/* cps_8013c5e0 — clean CPS transliteration of br2eu_func_8013C5E0 (guest 0x8013c5e0)
 * from SLES_017.22_full_09.c. */

/* cps_8013c750 — clean CPS transliteration of br2eu_func_8013C750 (guest 0x8013c750)
 * from SLES_017.22_full_09.c. */

/* cps_8013c898 — clean CPS transliteration of br2eu_func_8013C898 (guest 0x8013c898)
 * from SLES_017.22_full_09.c. */

/* cps_8013c89c — clean CPS transliteration of br2eu_func_8013C89C (guest 0x8013c89c)
 * from SLES_017.22_full_09.c. */

/* cps_8013c8a0 — clean CPS transliteration of br2eu_func_8013C8A0 (guest 0x8013c8a0)
 * from SLES_017.22_full_09.c. */

/* cps_8013c984 — clean CPS transliteration of br2eu_func_8013C984 (guest 0x8013c984)
 * from SLES_017.22_full_09.c. */

/* cps_8013c99c — clean CPS transliteration of br2eu_func_8013C99C (guest 0x8013c99c)
 * from SLES_017.22_full_09.c. */

/* cps_8013c9cc — clean CPS transliteration of stage_env_task_spawn (br2eu_func_8013C9CC) (guest 0x8013c9cc)
 * from SLES_017.22_full_09.c. */

/* cps_8013ce68 — clean CPS transliteration of br2eu_func_8013CE68 (guest 0x8013ce68)
 * from SLES_017.22_full_09.c. */

/* cps_8013da40 — clean CPS transliteration of br2eu_func_8013DA40 (guest 0x8013da40)
 * from SLES_017.22_full_09.c. */

/* cps_8013dbd8 — clean CPS transliteration of br2eu_func_8013DBD8 (guest 0x8013dbd8)
 * from SLES_017.22_full_09.c. */

/* cps_8013e654 — clean CPS transliteration of br2eu_func_8013E654 (guest 0x8013e654)
 * from SLES_017.22_full_09.c. */

/* cps_8013e71c — clean CPS transliteration of br2eu_func_8013E71C (guest 0x8013e71c)
 * from SLES_017.22_full_09.c. */

/* cps_8013e72c — clean CPS transliteration of br2eu_func_8013E72C (guest 0x8013e72c)
 * from SLES_017.22_full_09.c. */

/* cps_8013e778 — clean CPS transliteration of br2eu_func_8013E778 (guest 0x8013e778)
 * from SLES_017.22_full_09.c. */

/* cps_8013e784 — clean CPS transliteration of br2eu_func_8013E784 (guest 0x8013e784)
 * from SLES_017.22_full_09.c. */

/* cps_8013e788 — clean CPS transliteration of br2eu_func_8013E788 (guest 0x8013e788)
 * from SLES_017.22_full_09.c. */

/* cps_8013e790 — clean CPS transliteration of br2eu_func_8013E790 (guest 0x8013e790)
 * from SLES_017.22_full_09.c. */

/* cps_8013e7d0 — clean CPS transliteration of br2eu_func_8013E7D0 (guest 0x8013e7d0)
 * from SLES_017.22_full_09.c. */

/* cps_8013e7dc — clean CPS transliteration of br2eu_func_8013E7DC (guest 0x8013e7dc)
 * from SLES_017.22_full_09.c. */

/* cps_8013e800 — clean CPS transliteration of br2eu_func_8013E800 (guest 0x8013e800)
 * from SLES_017.22_full_09.c. */

/* cps_8013e80c — clean CPS transliteration of br2eu_func_8013E80C (guest 0x8013e80c)
 * from SLES_017.22_full_09.c. */

/* cps_8013e818 — clean CPS transliteration of br2eu_func_8013E818 (guest 0x8013e818)
 * from SLES_017.22_full_09.c. */

/* cps_8013e820 — clean CPS transliteration of br2eu_func_8013E820 (guest 0x8013e820)
 * from SLES_017.22_full_09.c. */

/* cps_8013e82c — clean CPS transliteration of br2eu_func_8013E82C (guest 0x8013e82c)
 * from SLES_017.22_full_09.c. */

/* cps_8013e850 — clean CPS transliteration of br2eu_func_8013E850 (guest 0x8013e850)
 * from SLES_017.22_full_09.c. */

/* cps_8013e858 — clean CPS transliteration of br2eu_func_8013E858 (guest 0x8013e858)
 * from SLES_017.22_full_09.c. */

/* cps_8013e86c — clean CPS transliteration of br2eu_func_8013E86C (guest 0x8013e86c)
 * from SLES_017.22_full_09.c. */

/* cps_8013e874 — clean CPS transliteration of br2eu_func_8013E874 (guest 0x8013e874)
 * from SLES_017.22_full_10.c. */

/* cps_8013ead4 — clean CPS transliteration of br2eu_func_8013EAD4 (guest 0x8013ead4)
 * from SLES_017.22_full_10.c. */

/* cps_8013eb0c — clean CPS transliteration of br2eu_func_8013EB0C (guest 0x8013eb0c)
 * from SLES_017.22_full_10.c. */

/* cps_8013eb5c — clean CPS transliteration of br2eu_func_8013EB5C (guest 0x8013eb5c)
 * from SLES_017.22_full_10.c. */

/* cps_8013ecdc — clean CPS transliteration of br2eu_func_8013ECDC (guest 0x8013ecdc)
 * from SLES_017.22_full_10.c. */

/* cps_8013ecf0 — clean CPS transliteration of br2eu_func_8013ECF0 (guest 0x8013ecf0)
 * from SLES_017.22_full_10.c. */

/* cps_8013ed10 — clean CPS transliteration of br2eu_func_8013ED10 (guest 0x8013ed10)
 * from SLES_017.22_full_10.c. */

/* cps_8013ed24 — clean CPS transliteration of br2eu_func_8013ED24 (guest 0x8013ed24)
 * from SLES_017.22_full_10.c. */

/* cps_8013ed50 — clean CPS transliteration of br2eu_func_8013ED50 (guest 0x8013ed50)
 * from SLES_017.22_full_10.c. */

/* cps_8013ed80 — clean CPS transliteration of br2eu_func_8013ED80 (guest 0x8013ed80)
 * from SLES_017.22_full_10.c. */

/* cps_8013f828 — clean CPS transliteration of br2eu_func_8013F828 (guest 0x8013f828)
 * from SLES_017.22_full_10.c. */

/* cps_8013f888 — clean CPS transliteration of br2eu_func_8013F888 (guest 0x8013f888)
 * from SLES_017.22_full_10.c. */

/* cps_8013f904 — clean CPS transliteration of br2eu_func_8013F904 (guest 0x8013f904)
 * from SLES_017.22_full_10.c. */

/* cps_8013f914 — clean CPS transliteration of br2eu_func_8013F914 (guest 0x8013f914)
 * from SLES_017.22_full_10.c. */

/* cps_8013fc38 — clean CPS transliteration of br2eu_func_8013FC38 (guest 0x8013fc38)
 * from SLES_017.22_full_10.c. */

/* cps_8013fd2c — clean CPS transliteration of br2eu_func_8013FD2C (guest 0x8013fd2c)
 * from SLES_017.22_full_10.c. */

/* cps_8013fd48 — clean CPS transliteration of br2eu_func_8013FD48 (guest 0x8013fd48)
 * from SLES_017.22_full_10.c. */

/* cps_8013fea0 — clean CPS transliteration of br2eu_func_8013FEA0 (guest 0x8013fea0)
 * from SLES_017.22_full_10.c. */

/* cps_80140198 — clean CPS transliteration of br2eu_func_80140198 (guest 0x80140198)
 * from SLES_017.22_full_10.c. */

/* cps_80140c98 — clean CPS transliteration of br2eu_func_80140C98 (guest 0x80140c98)
 * from SLES_017.22_full_10.c. */

/* cps_80142a40 — clean CPS transliteration of br2eu_func_80142A40 (guest 0x80142a40)
 * from SLES_017.22_full_11.c. */

/* cps_80142b0c — clean CPS transliteration of br2eu_func_80142B0C (guest 0x80142b0c)
 * from SLES_017.22_full_11.c. */

/* cps_80142c38 — clean CPS transliteration of br2eu_func_80142C38 (guest 0x80142c38)
 * from SLES_017.22_full_11.c. */

/* cps_80142c50 — clean CPS transliteration of br2eu_func_80142C50 (guest 0x80142c50)
 * from SLES_017.22_full_11.c. */

/* cps_80142e2c — clean CPS transliteration of br2eu_func_80142E2C (guest 0x80142e2c)
 * from SLES_017.22_full_11.c. */

/* cps_80142e60 — clean CPS transliteration of br2eu_func_80142E60 (guest 0x80142e60)
 * from SLES_017.22_full_11.c. */

/* cps_80142e64 — clean CPS transliteration of br2eu_func_80142E64 (guest 0x80142e64)
 * from SLES_017.22_full_11.c. */

/* cps_80142e70 — clean CPS transliteration of br2eu_func_80142E70 (guest 0x80142e70)
 * from SLES_017.22_full_11.c. */

/* cps_80142ec8 — clean CPS transliteration of br2eu_func_80142EC8 (guest 0x80142ec8)
 * from SLES_017.22_full_11.c. */

/* cps_80143ce8 — clean CPS transliteration of br2eu_func_80143CE8 (guest 0x80143ce8)
 * from SLES_017.22_full_11.c. */

/* cps_80143d08 — clean CPS transliteration of br2eu_func_80143D08 (guest 0x80143d08)
 * from SLES_017.22_full_11.c. */

/* cps_80143d30 — clean CPS transliteration of br2eu_func_80143D30 (guest 0x80143d30)
 * from SLES_017.22_full_11.c. */

/* cps_8014592c — clean CPS transliteration of br2eu_func_8014592C (guest 0x8014592c)
 * from SLES_017.22_full_12.c. */

/* cps_801468ec — clean CPS transliteration of fighter_emit_state_run (br2eu_func_801468EC) (guest 0x801468ec)
 * from SLES_017.22_full_13.c. */

/* cps_801478b0 — clean CPS transliteration of br2eu_func_801478B0 (guest 0x801478b0)
 * from SLES_017.22_full_13.c. */

/* cps_80147de4 — clean CPS transliteration of br2eu_func_80147DE4 (guest 0x80147de4)
 * from SLES_017.22_full_13.c. */

/* cps_80147dec — clean CPS transliteration of br2eu_func_80147DEC (guest 0x80147dec)
 * from SLES_017.22_full_13.c. */

/* cps_801484e8 — clean CPS transliteration of br2eu_func_801484E8 (guest 0x801484e8)
 * from SLES_017.22_full_13.c. */

/* cps_80148e60 — clean CPS transliteration of br2eu_func_80148E60 (guest 0x80148e60)
 * from SLES_017.22_full_14.c. */

/* cps_80148e64 — clean CPS transliteration of br2eu_func_80148E64 (guest 0x80148e64)
 * from SLES_017.22_full_14.c. */

/* cps_80148e68 — clean CPS transliteration of br2eu_func_80148E68 (guest 0x80148e68)
 * from SLES_017.22_full_14.c. */

/* cps_8014b810 — clean CPS transliteration of br2eu_func_8014B810 (guest 0x8014b810)
 * from SLES_017.22_full_14.c. */

/* cps_8014c324 — clean CPS transliteration of br2eu_func_8014C324 (guest 0x8014c324)
 * from SLES_017.22_full_15.c. */

/* cps_8014cd48 — clean CPS transliteration of br2eu_func_8014CD48 (guest 0x8014cd48)
 * from SLES_017.22_full_15.c. */

/* cps_8014cd68 — clean CPS transliteration of br2eu_func_8014CD68 (guest 0x8014cd68)
 * from SLES_017.22_full_15.c. */

/* cps_8014cd88 — clean CPS transliteration of br2eu_func_8014CD88 (guest 0x8014cd88)
 * from SLES_017.22_full_15.c. */

/* cps_8014cda8 — clean CPS transliteration of br2eu_func_8014CDA8 (guest 0x8014cda8)
 * from SLES_017.22_full_15.c. */

/* cps_8014cdbc — clean CPS transliteration of br2eu_func_8014CDBC (guest 0x8014cdbc)
 * from SLES_017.22_full_15.c. */

/* cps_8015607c — clean CPS transliteration of cd_chan_attr_issue (br2eu_func_8015607C) (guest 0x8015607c)
 * from SLES_017.22_full_19.c. */

/* cps_801565ec — clean CPS transliteration of cd_file_read_seq (br2eu_func_801565EC) (guest 0x801565ec)
 * from SLES_017.22_full_19.c. */

/* cps_801587c0 — clean CPS transliteration of hud_gauge_frame_emit (br2eu_func_801587C0) (guest 0x801587c0)
 * from SLES_017.22_full_20.c. */

/* cps_8015ace4 — clean CPS transliteration of menu_stepper_sm (br2eu_func_8015ACE4) (guest 0x8015ace4)
 * from SLES_017.22_full_21.c. */

/* cps_8015b190 — clean CPS transliteration of menu_stepper_row_dispatch (br2eu_func_8015B190) (guest 0x8015b190)
 * from SLES_017.22_full_21.c. */

/* cps_8015d69c — clean CPS transliteration of br2eu_func_8015D69C (guest 0x8015d69c)
 * from SLES_017.22_full_22.c. */

/* cps_8015e8bc — clean CPS transliteration of br2eu_func_8015E8BC (guest 0x8015e8bc)
 * from SLES_017.22_full_23.c. */

/* cps_8015ee40 — clean CPS transliteration of br2eu_func_8015EE40 (guest 0x8015ee40)
 * from SLES_017.22_full_23.c. */

/* cps_80160a64 — clean CPS transliteration of br2eu_func_80160A64 (guest 0x80160a64)
 * from SLES_017.22_full_24.c. */

/* cps_80161630 — clean CPS transliteration of ret_zero_e (br2eu_func_80161630) (guest 0x80161630)
 * from SLES_017.22_full_24.c. */

/* cps_80163ddc — clean CPS transliteration of br2eu_func_80163DDC (guest 0x80163ddc)
 * from SLES_017.22_full_25.c. */

/* cps_80163e28 — clean CPS transliteration of br2eu_func_80163E28 (guest 0x80163e28)
 * from SLES_017.22_full_25.c. */

/* cps_80166a60 — clean CPS transliteration of battle_slot_draw (br2eu_func_80166A60) (guest 0x80166a60)
 * from SLES_017.22_full_27.c. */

/* cps_80168838 — clean CPS transliteration of mc_job_a_result_poll (br2eu_func_80168838) (guest 0x80168838)
 * from SLES_017.22_full_27.c. */

/* cps_80172a2c — clean CPS transliteration of br2eu_func_80172A2C (guest 0x80172a2c)
 * from SLES_017.22_full_32.c. */

/* cps_80175a18 — clean CPS transliteration of br2eu_func_80175A18 (guest 0x80175a18)
 * from SLES_017.22_full_32.c. */

/* cps_801796e4 — clean CPS transliteration of br2eu_func_801796E4 (guest 0x801796e4)
 * from SLES_017.22_full_34.c. */

/* cps_80179a5c — clean CPS transliteration of br2eu_func_80179A5C (guest 0x80179a5c)
 * from SLES_017.22_full_34.c. */

/* cps_80179a60 — clean CPS transliteration of part_field4c_clear (br2eu_func_80179A60) (guest 0x80179a60)
 * from SLES_017.22_full_34.c. */

/* cps_8017a6e0 — clean CPS transliteration of desc_ret_empty_a (br2eu_func_8017A6E0) (guest 0x8017a6e0)
 * from SLES_017.22_full_34.c. */

/* cps_8017a990 — clean CPS transliteration of br2eu_func_8017A990 (guest 0x8017a990)
 * from SLES_017.22_full_34.c. */

/* cps_8017a9b8 — clean CPS transliteration of desc_f88_get (br2eu_func_8017A9B8) (guest 0x8017a9b8)
 * from SLES_017.22_full_34.c. */

/* cps_8017a9c4 — clean CPS transliteration of desc_f88_set_a2p2 (br2eu_func_8017A9C4) (guest 0x8017a9c4)
 * from SLES_017.22_full_34.c. */

/* cps_8017a9d0 — clean CPS transliteration of br2eu_func_8017A9D0 (guest 0x8017a9d0)
 * from SLES_017.22_full_34.c. */

/* cps_8017a9fc — clean CPS transliteration of desc_ret_a2p2 (br2eu_func_8017A9FC) (guest 0x8017a9fc)
 * from SLES_017.22_full_34.c. */

/* cps_8017aa04 — clean CPS transliteration of desc_ret_zero (br2eu_func_8017AA04) (guest 0x8017aa04)
 * from SLES_017.22_full_34.c. */

/* cps_8017ab30 — clean CPS transliteration of br2eu_func_8017AB30 (guest 0x8017ab30)
 * from SLES_017.22_full_34.c. */

/* cps_8017ab5c — clean CPS transliteration of desc_f84_f90_commit (br2eu_func_8017AB5C) (guest 0x8017ab5c)
 * from SLES_017.22_full_34.c. */

/* cps_8017ac44 — clean CPS transliteration of desc_ret_a2p4 (br2eu_func_8017AC44) (guest 0x8017ac44)
 * from SLES_017.22_full_34.c. */

/* cps_8017ac4c — clean CPS transliteration of br2eu_func_8017AC4C (guest 0x8017ac4c)
 * from SLES_017.22_full_34.c. */

/* cps_8017ad78 — clean CPS transliteration of br2eu_func_8017AD78 (guest 0x8017ad78)
 * from SLES_017.22_full_34.c. */

/* cps_8017adb8 — clean CPS transliteration of br2eu_func_8017ADB8 (guest 0x8017adb8)
 * from SLES_017.22_full_34.c. */

/* cps_8017ae00 — clean CPS transliteration of desc_h2_f30_sum (br2eu_func_8017AE00) (guest 0x8017ae00)
 * from SLES_017.22_full_34.c. */

/* cps_8017ae10 — clean CPS transliteration of desc_ret_empty_b (br2eu_func_8017AE10) (guest 0x8017ae10)
 * from SLES_017.22_full_34.c. */

/* cps_8017b5f4 — clean CPS transliteration of br2eu_func_8017B5F4 (guest 0x8017b5f4)
 * from SLES_017.22_full_35.c. */

/* cps_8017b648 — clean CPS transliteration of desc_ret_a2p4_b (br2eu_func_8017B648) (guest 0x8017b648)
 * from SLES_017.22_full_35.c. */

/* cps_8017b650 — clean CPS transliteration of br2eu_func_8017B650 (guest 0x8017b650)
 * from SLES_017.22_full_35.c. */

/* cps_8017b664 — clean CPS transliteration of br2eu_func_8017B664 (guest 0x8017b664)
 * from SLES_017.22_full_35.c. */

/* cps_8017b668 — clean CPS transliteration of br2eu_func_8017B668 (guest 0x8017b668)
 * from SLES_017.22_full_35.c. */

/* cps_8017b860 — clean CPS transliteration of br2eu_func_8017B860 (guest 0x8017b860)
 * from SLES_017.22_full_35.c. */

/* cps_8017b8b4 — clean CPS transliteration of desc_ret_a2p6 (br2eu_func_8017B8B4) (guest 0x8017b8b4)
 * from SLES_017.22_full_35.c. */

/* cps_8017b8bc — clean CPS transliteration of br2eu_func_8017B8BC (guest 0x8017b8bc)
 * from SLES_017.22_full_35.c. */

/* cps_8017b8d0 — clean CPS transliteration of br2eu_func_8017B8D0 (guest 0x8017b8d0)
 * from SLES_017.22_full_35.c. */

/* cps_8017b8d4 — clean CPS transliteration of br2eu_func_8017B8D4 (guest 0x8017b8d4)
 * from SLES_017.22_full_35.c. */

/* cps_8017ba3c — clean CPS transliteration of br2eu_func_8017BA3C (guest 0x8017ba3c)
 * from SLES_017.22_full_35.c. */

/* cps_8017baac — clean CPS transliteration of desc_ret_a2p6_b (br2eu_func_8017BAAC) (guest 0x8017baac)
 * from SLES_017.22_full_35.c. */

/* cps_8017bab4 — clean CPS transliteration of br2eu_func_8017BAB4 (guest 0x8017bab4)
 * from SLES_017.22_full_35.c. */

/* cps_8017bac8 — clean CPS transliteration of br2eu_func_8017BAC8 (guest 0x8017bac8)
 * from SLES_017.22_full_35.c. */

/* cps_8017bad0 — clean CPS transliteration of br2eu_func_8017BAD0 (guest 0x8017bad0)
 * from SLES_017.22_full_35.c. */

/* cps_8017bad4 — clean CPS transliteration of desc_flagbit_dispatch (br2eu_func_8017BAD4) (guest 0x8017bad4)
 * from SLES_017.22_full_35.c. */
void cps_8017bad4(void)
{
  CPUState *cpu = clean_cpu_state();
  if (!cpu) return;

    if (cpu->pc != 0u) {
        uint32_t _cont = cpu->pc; cpu->pc = 0;
        switch (_cont) {
            case 0x8017BAF0u: goto block_8017BAF0;
            case 0x8017BB0Cu: goto block_8017BB0C;
            case 0x8017BB24u: goto block_8017BB24;
            case 0x8017BB3Cu: goto block_8017BB3C;
            case 0x8017BB4Cu: goto block_8017BB4C;
            case 0x8017BB58u: goto block_8017BB58;
            case 0x8017BB60u: goto block_8017BB60;
            case 0x8017BB68u: goto block_8017BB68;
            case 0x8017BB70u: goto block_8017BB70;
            case 0x8017BB78u: goto block_8017BB78;
            case 0x8017BB8Cu: goto block_8017BB8C;
            case 0x8017BBA0u: goto block_8017BBA0;
            case 0x8017BBB4u: goto block_8017BBB4;
            case 0x8017BBC8u: goto block_8017BBC8;
            case 0x8017BBDCu: goto block_8017BBDC;
            case 0x8017BBF0u: goto block_8017BBF0;
            case 0x8017BC04u: goto block_8017BC04;
            case 0x8017BC18u: goto block_8017BC18;
            case 0x8017BC2Cu: goto block_8017BC2C;
            case 0x8017BC40u: goto block_8017BC40;
            case 0x8017BC54u: goto block_8017BC54;
            case 0x8017BC68u: goto block_8017BC68;
            case 0x8017BC7Cu: goto block_8017BC7C;
            case 0x8017BC90u: goto block_8017BC90;
            case 0x8017BCA4u: goto block_8017BCA4;
            case 0x8017BCB0u: goto block_8017BCB0;
            case 0x8017BCBCu: goto block_8017BCBC;
            case 0x8017BCC8u: goto block_8017BCC8;
            case 0x8017BCD4u: goto block_8017BCD4;
            case 0x8017BCE0u: goto block_8017BCE0;
            case 0x8017BCE8u: goto block_8017BCE8;
            case 0x8017BCFCu: goto block_8017BCFC;
            case 0x8017BD10u: goto block_8017BD10;
            case 0x8017BD24u: goto block_8017BD24;
            case 0x8017BD30u: goto block_8017BD30;
            case 0x8017BD38u: goto block_8017BD38;
            case 0x8017BD4Cu: goto block_8017BD4C;
            case 0x8017BD60u: goto block_8017BD60;
            case 0x8017BD74u: goto block_8017BD74;
            case 0x8017BD80u: goto block_8017BD80;
            case 0x8017BD84u: goto block_8017BD84;
            default: break;
        }
    }
    /* Address: 0x8017BAD4, Size: 696 bytes, Blocks: 42 */

block_8017BAD4:
    v0 = cpu->read_half(a2);  /* 0x8017BAD4: 0x94C20000 */
    /* nop */  /* 0x8017BAD8: 0x00000000 */
    v0 = (uint32_t)v0 >> 8;  /* 0x8017BADC: 0x00021202 */
    v1 = v0 & 0x003F;  /* 0x8017BAE0: 0x3043003F */
    v0 = v1 < (uint32_t)35;  /* 0x8017BAE4: 0x2C620023 */
    int cond_8017BAE8 = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = 0x80120000u;  /* 0x80120000 */  /* 0x8017BAEC: 0x3C028012 */
    if (cond_8017BAE8) {
        psx_check_interrupts_at(cpu, 0x8017BD84u);
        goto block_8017BD84;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8017BAF0u);
    }

block_8017BAF0:
    v0 += 10332;  /* 0x8017BAF0: 0x2442285C */
    v1 <<= 2;  /* 0x8017BAF4: 0x00031880 */
    v1 += v0;  /* 0x8017BAF8: 0x00621821 */
    v0 = cpu->read_word(v1);  /* 0x8017BAFC: 0x8C620000 */
    /* nop */  /* 0x8017BB00: 0x00000000 */
    uint32_t jt_8017BB04 = v0;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x8017BB08: 0x00000000 */
    psx_check_interrupts_at(cpu, jt_8017BB04);
    cpu->pc = jt_8017BB04; return;  /* CPS: jr v0 */

block_8017BB0C:
    v1 = cpu->read_half(a3 + 134);  /* 0x8017BB0C: 0x94E30086 */
    v0 = cpu->read_byte(a3 + 5);  /* 0x8017BB10: 0x90E20005 */
    cpu->write_word(a3 + 88, a0);  /* 0x8017BB14: 0xACE40058 */
    v0 &= 0x0001;  /* 0x8017BB18: 0x30420001 */
    int cond_8017BB1C = (v0 == zero);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    cpu->write_half(a3 + 136, (uint16_t)v1);  /* 0x8017BB20: 0xA4E30088 */
    if (cond_8017BB1C) {
        psx_check_interrupts_at(cpu, 0x8017BD84u);
        goto block_8017BD84;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8017BB24u);
    }

block_8017BB24:
    v0 = a0;  /* 0x8017BB24: 0x00801021 */
    v1 = 0xC0000000u;  /* 0xC0000000 */  /* 0x8017BB28: 0x3C03C000 */
    v0 &= v1;  /* 0x8017BB2C: 0x00431024 */
    v1 = 0x80000000u;  /* 0x80000000 */  /* 0x8017BB30: 0x3C038000 */
    int cond_8017BB34 = (v0 != v1);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    v0 = 190;  /* 0x8017BB38: 0x240200BE */
    if (cond_8017BB34) {
        psx_check_interrupts_at(cpu, 0x8017BD84u);
        goto block_8017BD84;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8017BB3Cu);
    }

block_8017BB3C:
    v1 = (int32_t)(int16_t)cpu->read_half(a1 + 128);  /* 0x8017BB3C: 0x84A30080 */
    /* nop */  /* 0x8017BB40: 0x00000000 */
    int cond_8017BB44 = (v1 == v0);  /* save branch cond before delay slot */
    /* delay slot (always executes) */
    /* nop */  /* 0x8017BB48: 0x00000000 */
    if (cond_8017BB44) {
        psx_check_interrupts_at(cpu, 0x8017BD84u);
        goto block_8017BD84;  /* taken */
    } else {
        psx_check_interrupts_at(cpu, 0x8017BB4Cu);
    }

block_8017BB4C:
    v0 = cpu->read_half(a3 + 252);  /* 0x8017BB4C: 0x94E200FC */
    /* delay slot (always executes) */
    cpu->write_half(a3 + 136, (uint16_t)v0);  /* 0x8017BB54: 0xA4E20088 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB58:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 96, a0);  /* 0x8017BB5C: 0xACE40060 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB60:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 92, a0);  /* 0x8017BB64: 0xACE4005C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB68:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 100, a0);  /* 0x8017BB6C: 0xACE40064 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB70:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 104, a0);  /* 0x8017BB74: 0xACE40068 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB78:
    v0 = cpu->read_word(a3 + 88);  /* 0x8017BB78: 0x8CE20058 */
    /* nop */  /* 0x8017BB7C: 0x00000000 */
    v0 &= a0;  /* 0x8017BB80: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 88, v0);  /* 0x8017BB88: 0xACE20058 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BB8C:
    v0 = cpu->read_word(a3 + 96);  /* 0x8017BB8C: 0x8CE20060 */
    /* nop */  /* 0x8017BB90: 0x00000000 */
    v0 &= a0;  /* 0x8017BB94: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 96, v0);  /* 0x8017BB9C: 0xACE20060 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BBA0:
    v0 = cpu->read_word(a3 + 92);  /* 0x8017BBA0: 0x8CE2005C */
    /* nop */  /* 0x8017BBA4: 0x00000000 */
    v0 &= a0;  /* 0x8017BBA8: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 92, v0);  /* 0x8017BBB0: 0xACE2005C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BBB4:
    v0 = cpu->read_word(a3 + 100);  /* 0x8017BBB4: 0x8CE20064 */
    /* nop */  /* 0x8017BBB8: 0x00000000 */
    v0 &= a0;  /* 0x8017BBBC: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 100, v0);  /* 0x8017BBC4: 0xACE20064 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BBC8:
    v0 = cpu->read_word(a3 + 104);  /* 0x8017BBC8: 0x8CE20068 */
    /* nop */  /* 0x8017BBCC: 0x00000000 */
    v0 &= a0;  /* 0x8017BBD0: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 104, v0);  /* 0x8017BBD8: 0xACE20068 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BBDC:
    v0 = cpu->read_word(a3 + 88);  /* 0x8017BBDC: 0x8CE20058 */
    /* nop */  /* 0x8017BBE0: 0x00000000 */
    v0 |= a0;  /* 0x8017BBE4: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 88, v0);  /* 0x8017BBEC: 0xACE20058 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BBF0:
    v0 = cpu->read_word(a3 + 96);  /* 0x8017BBF0: 0x8CE20060 */
    /* nop */  /* 0x8017BBF4: 0x00000000 */
    v0 |= a0;  /* 0x8017BBF8: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 96, v0);  /* 0x8017BC00: 0xACE20060 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC04:
    v0 = cpu->read_word(a3 + 92);  /* 0x8017BC04: 0x8CE2005C */
    /* nop */  /* 0x8017BC08: 0x00000000 */
    v0 |= a0;  /* 0x8017BC0C: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 92, v0);  /* 0x8017BC14: 0xACE2005C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC18:
    v0 = cpu->read_word(a3 + 100);  /* 0x8017BC18: 0x8CE20064 */
    /* nop */  /* 0x8017BC1C: 0x00000000 */
    v0 |= a0;  /* 0x8017BC20: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 100, v0);  /* 0x8017BC28: 0xACE20064 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC2C:
    v0 = cpu->read_word(a3 + 104);  /* 0x8017BC2C: 0x8CE20068 */
    /* nop */  /* 0x8017BC30: 0x00000000 */
    v0 |= a0;  /* 0x8017BC34: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 104, v0);  /* 0x8017BC3C: 0xACE20068 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC40:
    v0 = cpu->read_word(a3 + 88);  /* 0x8017BC40: 0x8CE20058 */
    /* nop */  /* 0x8017BC44: 0x00000000 */
    v0 ^= a0;  /* 0x8017BC48: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 88, v0);  /* 0x8017BC50: 0xACE20058 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC54:
    v0 = cpu->read_word(a3 + 96);  /* 0x8017BC54: 0x8CE20060 */
    /* nop */  /* 0x8017BC58: 0x00000000 */
    v0 ^= a0;  /* 0x8017BC5C: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 96, v0);  /* 0x8017BC64: 0xACE20060 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC68:
    v0 = cpu->read_word(a3 + 92);  /* 0x8017BC68: 0x8CE2005C */
    /* nop */  /* 0x8017BC6C: 0x00000000 */
    v0 ^= a0;  /* 0x8017BC70: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 92, v0);  /* 0x8017BC78: 0xACE2005C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC7C:
    v0 = cpu->read_word(a3 + 100);  /* 0x8017BC7C: 0x8CE20064 */
    /* nop */  /* 0x8017BC80: 0x00000000 */
    v0 ^= a0;  /* 0x8017BC84: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 100, v0);  /* 0x8017BC8C: 0xACE20064 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BC90:
    v0 = cpu->read_word(a3 + 104);  /* 0x8017BC90: 0x8CE20068 */
    /* nop */  /* 0x8017BC94: 0x00000000 */
    v0 ^= a0;  /* 0x8017BC98: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 104, v0);  /* 0x8017BCA0: 0xACE20068 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BCA4:
    v0 = cpu->read_word(a3 + 88);  /* 0x8017BCA4: 0x8CE20058 */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BCAC: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BCB0:
    v0 = cpu->read_word(a3 + 96);  /* 0x8017BCB0: 0x8CE20060 */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BCB8: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BCBC:
    v0 = cpu->read_word(a3 + 92);  /* 0x8017BCBC: 0x8CE2005C */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BCC4: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BCC8:
    v0 = cpu->read_word(a3 + 100);  /* 0x8017BCC8: 0x8CE20064 */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BCD0: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BCD4:
    v0 = cpu->read_word(a3 + 104);  /* 0x8017BCD4: 0x8CE20068 */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BCDC: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BCE0:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 108, a0);  /* 0x8017BCE4: 0xACE4006C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BCE8:
    v0 = cpu->read_word(a3 + 108);  /* 0x8017BCE8: 0x8CE2006C */
    /* nop */  /* 0x8017BCEC: 0x00000000 */
    v0 &= a0;  /* 0x8017BCF0: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 108, v0);  /* 0x8017BCF8: 0xACE2006C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BCFC:
    v0 = cpu->read_word(a3 + 108);  /* 0x8017BCFC: 0x8CE2006C */
    /* nop */  /* 0x8017BD00: 0x00000000 */
    v0 |= a0;  /* 0x8017BD04: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 108, v0);  /* 0x8017BD0C: 0xACE2006C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD10:
    v0 = cpu->read_word(a3 + 108);  /* 0x8017BD10: 0x8CE2006C */
    /* nop */  /* 0x8017BD14: 0x00000000 */
    v0 ^= a0;  /* 0x8017BD18: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 108, v0);  /* 0x8017BD20: 0xACE2006C */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD24:
    v0 = cpu->read_word(a3 + 108);  /* 0x8017BD24: 0x8CE2006C */
    /* delay slot (always executes) */
    v0 &= a0;  /* 0x8017BD2C: 0x00441024 */
    psx_check_interrupts_at(cpu, 0x8017BD80u);
    goto block_8017BD80;  /* j */

block_8017BD30:
    /* delay slot (always executes) */
    cpu->write_word(a3 + 84, a0);  /* 0x8017BD34: 0xACE40054 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD38:
    v0 = cpu->read_word(a3 + 84);  /* 0x8017BD38: 0x8CE20054 */
    /* nop */  /* 0x8017BD3C: 0x00000000 */
    v0 &= a0;  /* 0x8017BD40: 0x00441024 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 84, v0);  /* 0x8017BD48: 0xACE20054 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD4C:
    v0 = cpu->read_word(a3 + 84);  /* 0x8017BD4C: 0x8CE20054 */
    /* nop */  /* 0x8017BD50: 0x00000000 */
    v0 |= a0;  /* 0x8017BD54: 0x00441025 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 84, v0);  /* 0x8017BD5C: 0xACE20054 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD60:
    v0 = cpu->read_word(a3 + 84);  /* 0x8017BD60: 0x8CE20054 */
    /* nop */  /* 0x8017BD64: 0x00000000 */
    v0 ^= a0;  /* 0x8017BD68: 0x00441026 */
    /* delay slot (always executes) */
    cpu->write_word(a3 + 84, v0);  /* 0x8017BD70: 0xACE20054 */
    psx_check_interrupts_at(cpu, 0x8017BD84u);
    goto block_8017BD84;  /* j */

block_8017BD74:
    v0 = cpu->read_word(a3 + 84);  /* 0x8017BD74: 0x8CE20054 */
    /* nop */  /* 0x8017BD78: 0x00000000 */
    v0 &= a0;  /* 0x8017BD7C: 0x00441024 */
    /* fall through to block_8017BD80 */

block_8017BD80:
    cpu->write_word(a1 + 148, v0);  /* 0x8017BD80: 0xACA20094 */
    /* fall through to block_8017BD84 */

block_8017BD84:
    ;
    uint32_t jt_8017BD84 = ra;  /* latch indirect target before delay slot */
    /* delay slot (always executes) */
    v0 = a2 + 6;  /* 0x8017BD88: 0x24C20006 */
    psx_check_interrupts_at(cpu, jt_8017BD84);
    cpu->pc = jt_8017BD84; return;  /* CPS: jr $ra */
}

/* cps_8017bd8c — clean CPS transliteration of desc_ret_a2p2_b (br2eu_func_8017BD8C) (guest 0x8017bd8c)
 * from SLES_017.22_full_35.c. */

/* cps_8017c35c — clean CPS transliteration of br2eu_func_8017C35C (guest 0x8017c35c)
 * from SLES_017.22_full_35.c. */

/* cps_8017c3b4 — clean CPS transliteration of br2eu_func_8017C3B4 (guest 0x8017c3b4)
 * from SLES_017.22_full_35.c. */

/* cps_8017c3bc — clean CPS transliteration of br2eu_func_8017C3BC (guest 0x8017c3bc)
 * from SLES_017.22_full_35.c. */

/* cps_8017c3d0 — clean CPS transliteration of br2eu_func_8017C3D0 (guest 0x8017c3d0)
 * from SLES_017.22_full_35.c. */

/* cps_8017c5b8 — clean CPS transliteration of br2eu_func_8017C5B8 (guest 0x8017c5b8)
 * from SLES_017.22_full_35.c. */

/* cps_8017c600 — clean CPS transliteration of br2eu_func_8017C600 (guest 0x8017c600)
 * from SLES_017.22_full_35.c. */

/* cps_8017c608 — clean CPS transliteration of br2eu_func_8017C608 (guest 0x8017c608)
 * from SLES_017.22_full_35.c. */

/* cps_8017c61c — clean CPS transliteration of br2eu_func_8017C61C (guest 0x8017c61c)
 * from SLES_017.22_full_35.c. */

/* cps_8017c7b0 — clean CPS transliteration of br2eu_func_8017C7B0 (guest 0x8017c7b0)
 * from SLES_017.22_full_35.c. */

/* cps_8017c818 — clean CPS transliteration of br2eu_func_8017C818 (guest 0x8017c818)
 * from SLES_017.22_full_35.c. */

/* cps_8017c840 — clean CPS transliteration of br2eu_func_8017C840 (guest 0x8017c840)
 * from SLES_017.22_full_35.c. */

/* cps_8017c850 — clean CPS transliteration of br2eu_func_8017C850 (guest 0x8017c850)
 * from SLES_017.22_full_35.c. */

/* cps_8017c898 — clean CPS transliteration of br2eu_func_8017C898 (guest 0x8017c898)
 * from SLES_017.22_full_35.c. */

/* cps_8017c900 — clean CPS transliteration of br2eu_func_8017C900 (guest 0x8017c900)
 * from SLES_017.22_full_35.c. */

/* cps_8017c928 — clean CPS transliteration of br2eu_func_8017C928 (guest 0x8017c928)
 * from SLES_017.22_full_35.c. */

/* cps_8017c938 — clean CPS transliteration of br2eu_func_8017C938 (guest 0x8017c938)
 * from SLES_017.22_full_35.c. */

/* cps_8017c9bc — clean CPS transliteration of br2eu_func_8017C9BC (guest 0x8017c9bc)
 * from SLES_017.22_full_35.c. */

/* cps_8017ca84 — clean CPS transliteration of br2eu_func_8017CA84 (guest 0x8017ca84)
 * from SLES_017.22_full_35.c. */

/* cps_8017cad0 — clean CPS transliteration of br2eu_func_8017CAD0 (guest 0x8017cad0)
 * from SLES_017.22_full_35.c. */

/* cps_8017cad8 — clean CPS transliteration of br2eu_func_8017CAD8 (guest 0x8017cad8)
 * from SLES_017.22_full_35.c. */

/* cps_8017caec — clean CPS transliteration of br2eu_func_8017CAEC (guest 0x8017caec)
 * from SLES_017.22_full_35.c. */

/* cps_8017caf4 — clean CPS transliteration of br2eu_func_8017CAF4 (guest 0x8017caf4)
 * from SLES_017.22_full_35.c. */

/* cps_8017d1d0 — clean CPS transliteration of br2eu_func_8017D1D0 (guest 0x8017d1d0)
 * from SLES_017.22_full_35.c. */

/* cps_8017d23c — clean CPS transliteration of br2eu_func_8017D23C (guest 0x8017d23c)
 * from SLES_017.22_full_35.c. */

/* cps_8017d244 — clean CPS transliteration of br2eu_func_8017D244 (guest 0x8017d244)
 * from SLES_017.22_full_35.c. */

/* cps_8017d258 — clean CPS transliteration of br2eu_func_8017D258 (guest 0x8017d258)
 * from SLES_017.22_full_35.c. */

/* cps_8017d25c — clean CPS transliteration of br2eu_func_8017D25C (guest 0x8017d25c)
 * from SLES_017.22_full_35.c. */

/* cps_8017d354 — clean CPS transliteration of br2eu_func_8017D354 (guest 0x8017d354)
 * from SLES_017.22_full_35.c. */

/* cps_8017d55c — clean CPS transliteration of br2eu_func_8017D55C (guest 0x8017d55c)
 * from SLES_017.22_full_35.c. */

/* cps_8017d5c0 — clean CPS transliteration of br2eu_func_8017D5C0 (guest 0x8017d5c0)
 * from SLES_017.22_full_35.c. */

/* cps_8017d5c8 — clean CPS transliteration of br2eu_func_8017D5C8 (guest 0x8017d5c8)
 * from SLES_017.22_full_35.c. */

/* cps_8017d5dc — clean CPS transliteration of br2eu_func_8017D5DC (guest 0x8017d5dc)
 * from SLES_017.22_full_35.c. */

/* cps_8017d5e0 — clean CPS transliteration of br2eu_func_8017D5E0 (guest 0x8017d5e0)
 * from SLES_017.22_full_35.c. */

/* cps_8017d6ac — clean CPS transliteration of br2eu_func_8017D6AC (guest 0x8017d6ac)
 * from SLES_017.22_full_35.c. */

/* cps_8017d71c — clean CPS transliteration of br2eu_func_8017D71C (guest 0x8017d71c)
 * from SLES_017.22_full_35.c. */

/* cps_8017d724 — clean CPS transliteration of br2eu_func_8017D724 (guest 0x8017d724)
 * from SLES_017.22_full_35.c. */

/* cps_8017d72c — clean CPS transliteration of br2eu_func_8017D72C (guest 0x8017d72c)
 * from SLES_017.22_full_35.c. */

/* cps_8017d754 — clean CPS transliteration of br2eu_func_8017D754 (guest 0x8017d754)
 * from SLES_017.22_full_35.c. */

/* cps_8017d758 — clean CPS transliteration of br2eu_func_8017D758 (guest 0x8017d758)
 * from SLES_017.22_full_35.c. */

/* cps_8017d7ec — clean CPS transliteration of br2eu_func_8017D7EC (guest 0x8017d7ec)
 * from SLES_017.22_full_35.c. */

/* cps_8017d9dc — clean CPS transliteration of br2eu_func_8017D9DC (guest 0x8017d9dc)
 * from SLES_017.22_full_36.c. */

/* cps_8017da44 — clean CPS transliteration of br2eu_func_8017DA44 (guest 0x8017da44)
 * from SLES_017.22_full_36.c. */

/* cps_8017da4c — clean CPS transliteration of br2eu_func_8017DA4C (guest 0x8017da4c)
 * from SLES_017.22_full_36.c. */

/* cps_8017da60 — clean CPS transliteration of br2eu_func_8017DA60 (guest 0x8017da60)
 * from SLES_017.22_full_36.c. */

/* cps_8017da64 — clean CPS transliteration of br2eu_func_8017DA64 (guest 0x8017da64)
 * from SLES_017.22_full_36.c. */

/* cps_8017da68 — clean CPS transliteration of br2eu_func_8017DA68 (guest 0x8017da68)
 * from SLES_017.22_full_36.c. */

/* cps_8017e4cc — clean CPS transliteration of br2eu_func_8017E4CC (guest 0x8017e4cc)
 * from SLES_017.22_full_36.c. */

/* cps_8017e4d4 — clean CPS transliteration of br2eu_func_8017E4D4 (guest 0x8017e4d4)
 * from SLES_017.22_full_36.c. */

/* cps_8017e628 — clean CPS transliteration of br2eu_func_8017E628 (guest 0x8017e628)
 * from SLES_017.22_full_36.c. */

/* cps_8017e68c — clean CPS transliteration of br2eu_func_8017E68C (guest 0x8017e68c)
 * from SLES_017.22_full_36.c. */

/* cps_8017e694 — clean CPS transliteration of br2eu_func_8017E694 (guest 0x8017e694)
 * from SLES_017.22_full_36.c. */

/* cps_8017e6a8 — clean CPS transliteration of br2eu_func_8017E6A8 (guest 0x8017e6a8)
 * from SLES_017.22_full_36.c. */

/* cps_8017e6ac — clean CPS transliteration of br2eu_func_8017E6AC (guest 0x8017e6ac)
 * from SLES_017.22_full_36.c. */

/* cps_8017e6b0 — clean CPS transliteration of br2eu_func_8017E6B0 (guest 0x8017e6b0)
 * from SLES_017.22_full_36.c. */

/* cps_8017f97c — clean CPS transliteration of br2eu_func_8017F97C (guest 0x8017f97c)
 * from SLES_017.22_full_36.c. */

/* cps_8017fae4 — clean CPS transliteration of br2eu_func_8017FAE4 (guest 0x8017fae4)
 * from SLES_017.22_full_36.c. */

/* cps_8017faf8 — clean CPS transliteration of br2eu_func_8017FAF8 (guest 0x8017faf8)
 * from SLES_017.22_full_36.c. */

/* cps_8017fb00 — clean CPS transliteration of br2eu_func_8017FB00 (guest 0x8017fb00)
 * from SLES_017.22_full_36.c. */

/* cps_801835d0 — clean CPS transliteration of scriptop_ret_cond_0x801835d0 (br2eu_func_801835D0) (guest 0x801835d0)
 * from SLES_017.22_full_38.c. */

/* cps_80195cf0 — clean CPS transliteration of br2eu_func_80195CF0 (guest 0x80195cf0)
 * from SLES_017.22_full_45.c. */

/* cps_801a8ee0 — clean CPS transliteration of br2eu_func_801A8EE0 (guest 0x801a8ee0)
 * from SLES_017.22_full_51.c. */
