#include <stdint.h>
#include "cpu_state.h"

extern uint32_t br2_call_generated(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);

/*
 * KEEP — documented CPS split-piece / mid-body resume entries (devin-be
 * audit, proof/devin_be_misc.md). Each addr is an interior basic block of
 * a larger generated CPS coroutine, not a standalone function:
 *
 *   0x80190CA4 / 0x80190CC4 / 0x80190CE4 — mid-body pieces of
 *     text_format_run (guest 0x80190A14, ~70 blocks). The parent entry is
 *     clean-ported ATOMICALLY in recon_8019.c (no cpu->pc resume switch),
 *     so these resume PCs are unreachable while the clean parent runs;
 *     they read live s-regs/sp-frame state that only the generated CPS
 *     frame supplies (AGENTS.md §4). If a resume ever lands here the
 *     generated alias body reproduces the exact guest semantics.
 *   0x80191A78 — 2-block split piece of the draw_env field-compare loop;
 *     reads live s1 and tail-dispatches to gpu_callback_state_flags
 *     (0x80191AA4, GENERATED_ONLY). Same §4 contract.
 *
 * gen_clean_table.py skips these self-delegates, so dispatch is unchanged:
 * the addrs stay generated-authoritative. The wrappers exist so the
 * addresses have a clean-tree identity (renames.map / fnmap.c).
 */
uint32_t text_format_copy_byte_fragment(uint32_t a0, uint32_t a1,
                                        uint32_t a2, uint32_t a3)
{
  return br2_call_generated(0x80190ca4u, a0, a1, a2, a3);
}

uint32_t text_format_measure_string_fragment(uint32_t a0, uint32_t a1,
                                             uint32_t a2, uint32_t a3)
{
  return br2_call_generated(0x80190cc4u, a0, a1, a2, a3);
}

uint32_t text_format_width_check_fragment(uint32_t a0, uint32_t a1,
                                          uint32_t a2, uint32_t a3)
{
  return br2_call_generated(0x80190ce4u, a0, a1, a2, a3);
}

uint32_t draw_env_field_compare_fragment(uint32_t a0, uint32_t a1,
                                         uint32_t a2, uint32_t a3)
{
  return br2_call_generated(0x80191a78u, a0, a1, a2, a3);
}
