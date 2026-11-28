/* w3_e05.c — clean CPS ports of the page_table_ptr_set / confirm_code_select
 * alias piece-entries (worktree orch/w3/e05).
 *
 * All eleven guest addrs are ALTERNATE ENTRIES into shared generated bodies
 * ("overlapping-alias" entries), not standalone functions:
 *
 *  - 0x80156864/0x80156870/0x80156888/0x80156894 enter the body of
 *    page_table_ptr_set (guest 0x801566D4, already clean in menu.c). Each
 *    stub loads a2 = 0x801B0000 + <DAT offset> then joins the shared tail
 *    block_801568E4 -> block_801568EC which stores a2 into the pointer table
 *    at guest 0x801F35E0 + a1*4 and returns (jr $ra). Faithful CPS
 *    transliteration of generated/SLES_017.22_full_19.c
 *    br2eu_psx_alias_body_801566D4.
 *
 *  - 0x80157910/18/20/28/30/38/40 enter the body of confirm_code_select
 *    (guest 0x8015787C, already clean in save.c). Each stub loads a1 = N
 *    then joins block_80157964 (a1 += 20) -> block_801579E4 (a0 = a1) ->
 *    block_801579E8 (ra = 0x801579F0, a1 = 1, jal 0x801577BC =
 *    mc_confirm_dispatch) -> block_801579F0 epilogue (lw ra,16(sp); jr ra;
 *    sp += 24). Faithful CPS transliteration of
 *    generated/SLES_017.22_full_20.c br2eu_psx_alias_body_8015787C.
 *
 * Continuation addrs 0x801568E4/0x801568EC and 0x80157964/0x801579E4/
 * 0x801579E0/0x801579F0 are registered in game/clean_cps.map so a yield inside
 * psx_check_interrupts_at re-dispatches back into these bodies with
 * cpu->pc == that addr (the CLEAN_ENT_CPS contract: cpu->pc preset to the
 * dispatched addr, tail-dispatch preserved, no forced jr-$ra epilogue).
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);

/* ======== ptab_ptr_case_set ========
 * Shared CPS body for the four page_table_ptr_set alias entries
 * (0x80156864/0x80156870/0x80156888/0x80156894) plus the shared-tail
 * continuation addrs 0x801568E4/0x801568EC.
 *
 * Each entry:  lui   v0,0x801B            ; v0 = 0x801B0000
 *              j     0x801568E4
 *              addiu a2,v0,<off>         ; delay slot: a2 = &DAT_801b<off>
 * block_801568E4: lui v1,0x801F ; addiu v1,v1,0x35E0 (delay) -> v1=0x801F35E0
 * block_801568EC: sll v0,a1,2 ; addu v0,v0,v1 ; jr ra
 *              sw   a2,0(v0)            ; delay slot: table[a1] = a2
 * Offsets: 0x80156864->0x38D0, 0x80156870->0x3968, 0x80156888->0x3A84,
 *          0x80156894->0x3B08 (the DAT_801b38d0/3968/3a84/3b08 case arms). */

/* ======== confirm_code_tail_set ========
 * Shared CPS body for the seven confirm_code_select alias entries
 * (0x80157910/18/20/28/30/38/40) plus continuation addrs
 * 0x80157964/0x801579E0/0x801579E4/0x801579F0.
 *
 * Each entry:  j     0x80157964
 *              li    a1,N                  ; delay slot
 * block_80157964: j 0x801579E4 ; addiu a1,a1,20 (delay) -> check -> E4
 * block_801579E0: addiu a1,a1,10           ; sibling +10 path (generated
 *              entries 0x8015799C-DC only; kept for yield-resume fidelity)
 * block_801579E4: move a0,a1               ; fallthrough, no IRQ check
 * block_801579E8: ra = 0x801579F0 (jal link); li a1,1 (delay);
 *              jal 0x801577BC = mc_confirm_dispatch
 * block_801579F0: lw ra,16(sp) ; nop ; jr ra ; addiu sp,sp,24 (delay)
 * a1 constants: 910->0, 918->1, 920->2, 928->5, 930->3, 938->6, 940->4
 * (dispatch arg a0 = N + 20, matching confirm_code_select's code += 0x14). */
