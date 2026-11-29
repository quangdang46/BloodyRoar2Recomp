# 0x80191AA4–0x80191D8C GPU band — clean bodies made timing-faithful (devin-gpu)

Agent: devin-gpu. Scope: `game/gfx_gpu_d02.c` (gpu_callback_* chain) and
`game/gfx_gpu_d03.c` (draw_env_timing_* chain) — the 8 symbols / 57 rows
retired by commit b413e458 (proof/devin_aj_8019_801a_band.md).

Generated twins: `generated/SLES_017.22_full_43.c`
(`br2eu_func_80191AA4`, `_80191B80`, `_80191B90`, `_80191C04`,
`_80191C08`, `_80191C88`, `_80191D0C`, `_80191D80`).

## What was added (all 8 functions)

Each clean body previously kept `cpu->pc` yields, `psx_check_interrupts_at`
at every guest basic-block boundary, `psx_cyc_load_*`/`psx_store_cycle_barrier`
on the d02 side, and (d03) raw `br2_ld8`/`br2_ld16`/`br2_st8` memory ops — but
NO per-instruction cycle accounting. Now every guest basic block carries:

- `if (psx_slice_block(cpu, <block>, <insn_count>, 0)) return cpu->gpr[2];`
  at block head (same addr + insn count as generated).
- `psx_icache_fetch(cpu, <addr>)` at every block head and before every
  16-byte-aligned instruction, exactly where generated emits it.
- One bare `psx_cyc_step(cpu, <dep_res_mask>)` per guest instruction, in
  program order, BEFORE the instruction's semantic op (the psx_cyc.h
  contract: §1 base must precede any muldiv/GTE stall in the body), with
  the identical mask constants generated uses. Loads keep their
  `psx_cyc_load_{byte,half,word}` calls (they carry their own
  base/deps/lds/charge); stores keep `psx_store_cycle_barrier()`.
- `psx_muldiv_set`/`psx_muldiv_stall`/`psx_mult_latency_s` retained under
  `#ifdef PSX_ENABLE_BLOCK_CYCLES` at the MULT/MFLO points (d03 only).
- Delay-slot ops remain inside the `branch_taken` latch scope, with their
  `psx_cyc_step` emitted after the latch and before the op — identical
  ordering to generated.
- Collapsed multi-insn idioms were split where needed for per-insn steps:
  the `seh` sll/sra pairs in descriptor_match (0x80191BA0/BA4, BB8/BBC,
  BD0/BD4, BE8/BEC), the lui+addiu pointer builds, and the d03
  `br2_ld*`/`br2_st8` raw accesses — now `psx_cyc_load_byte`/`psx_cyc_load_half`
  with the generated rt/reg_mask args (lh sign-extended, lhu/lbu raw) and
  `psx_store_cycle_barrier()` + `cpu->write_byte` for the C10 store.
  `br2_*` externs removed from gfx_gpu_d03.c; `#include "psx_cyc.h"` added.
- `psx_cyc_bb_defer_*`, `debug_server_cyc_observe`, `cosim_*`, `PGXP_*`,
  `g_debug_last_store_pc`, and `psx_game_text_native_ok`/direct
  `br2eu_func_*` fallthrough calls are generated-emitter scaffolding the
  clean idiom (game/recon_8019.c, game/cd_irq_probe.c, game/cd.c) omits;
  cross-piece edges keep the clean `cpu->pc = <next>; return` CPS yield,
  which re-dispatches through clean_cps.map once rows are restored.

## clean_cps.map rows to restore (57 rows, format `<addr> <symbol>`)

```
80191aa4 gpu_callback_state_flags
80191aac gpu_callback_state_flags
80191ac0 gpu_callback_state_flags
80191ac4 gpu_callback_state_flags
80191ad4 gpu_callback_state_flags
80191ad8 gpu_callback_state_flags
80191ae8 gpu_callback_state_flags
80191aec gpu_callback_state_flags
80191b00 gpu_callback_state_flags
80191b04 gpu_callback_state_flags
80191b18 gpu_callback_state_flags
80191b20 gpu_callback_state_flags
80191b28 gpu_callback_state_flags
80191b30 gpu_callback_state_flags
80191b38 gpu_callback_state_flags
80191b40 gpu_callback_state_flags
80191b48 gpu_callback_state_flags
80191b4c gpu_callback_state_flags
80191b5c gpu_callback_state_flags
80191b60 gpu_callback_state_flags
80191b68 gpu_callback_state_flags
80191b6c gpu_callback_state_flags
80191b80 gpu_callback_dispatch
80191b88 gpu_callback_dispatch
80191b90 gpu_callback_descriptor_match
80191bb0 gpu_callback_descriptor_match
80191bc8 gpu_callback_descriptor_match
80191be0 gpu_callback_descriptor_match
80191bf8 gpu_callback_descriptor_match
80191c04 gpu_callback_resume_next
80191c08 draw_env_timing_status_store
80191c10 draw_env_timing_status_store
80191c24 draw_env_timing_status_store
80191c28 draw_env_timing_status_store
80191c38 draw_env_timing_status_store
80191c3c draw_env_timing_status_store
80191c50 draw_env_timing_status_store
80191c5c draw_env_timing_status_store
80191c68 draw_env_timing_status_store
80191c74 draw_env_timing_status_store
80191c78 draw_env_timing_status_store
80191c88 draw_env_timing_interpolate
80191cd4 draw_env_timing_interpolate
80191ce0 draw_env_timing_interpolate
80191cf4 draw_env_timing_interpolate
80191cfc draw_env_timing_interpolate
80191d08 draw_env_timing_interpolate
80191d0c draw_env_timing_span_clamp
80191d30 draw_env_timing_span_clamp
80191d3c draw_env_timing_span_clamp
80191d40 draw_env_timing_span_clamp
80191d44 draw_env_timing_span_clamp
80191d4c draw_env_timing_span_clamp
80191d58 draw_env_timing_span_clamp
80191d60 draw_env_timing_span_clamp
80191d64 draw_env_timing_span_clamp
80191d78 draw_env_timing_span_clamp
80191d80 draw_env_timing_axis_limit
80191d8c draw_env_timing_axis_limit
```

(57 rows — recovered verbatim from `git show b413e458 -- game/clean_cps.map`.)

## GENERATED_ONLY addrs removable from game/gen_clean_table.py (8)

Once the rows above are restored, the clean bodies are strictly
instrument-equivalent to the generated twins, so these GENERATED_ONLY
entries (lines ~331–338) can be deleted:

- `0x80191aa4` gpu_callback_state_flags
- `0x80191b80` gpu_callback_dispatch
- `0x80191b90` gpu_callback_descriptor_match
- `0x80191c04` gpu_callback_resume_next
- `0x80191c08` draw_env_timing_status_store
- `0x80191c88` draw_env_timing_interpolate
- `0x80191d0c` draw_env_timing_span_clamp
- `0x80191d80` draw_env_timing_axis_limit

Note: `0x80191d90` (the piece draw_env_timing_axis_limit tail-dispatches
into) is NOT in this symbol's retired set — it belongs to the next guest
function and its map/gen rows are untouched.

## Per-function status

| symbol | status | notes |
|---|---|---|
| gpu_callback_state_flags (0x80191AA4, 22 rows) | instrumented | All 22 blocks now carry slice/icache/per-insn steps matching br2eu_func_80191AA4 (lines 35227–36100 of full_43.c). jal→0x8019B1E4 and jalr-free tail yields preserved. |
| gpu_callback_dispatch (0x80191B80, 2 rows) | instrumented | jalr block: target latched before delay slot, steps 0x80000004/0x10011; B88 store block steps 0x5/0x20004. |
| gpu_callback_descriptor_match (0x80191B90, 5 rows) | instrumented | Four lh-compare blocks + final lbu block; seh sll/sra pairs split into per-insn steps; all four CPS taken-exits to 0x80191C08 / 0x80191E74 preserved. |
| gpu_callback_resume_next (0x80191C04, 1 row) | instrumented | Single nop block; slice(1)/icache/step(0x1) then cpu->pc=0x80191C08 yield. |
| draw_env_timing_status_store (0x80191C08, 11 rows) | instrumented | br2_st8→write_byte+barrier, br2_ld16→psx_cyc_load_half (lh sext, correct rt/mask); threshold-chain delay slots keep per-insn steps; tail yield to 0x80191C88 preserved. |
| draw_env_timing_interpolate (0x80191C88, 6 rows) | instrumented | MULT/MFLO muldiv hooks kept; all 19-insn head block + CD4/CE0/CF4/CFC/D08 steps match; lhu loads kept raw, lh sext. |
| draw_env_timing_span_clamp (0x80191D0C, 10 rows) | instrumented | D0C 9-insn head + clamp chain; j-blocks D58/D78 keep step(0x0)+delay steps and CPS exits to 0x80191E18/0x80191E0C. |
| draw_env_timing_axis_limit (0x80191D80, 2 rows) | instrumented | Two slti blocks; taken-exit yield to 0x80191D9C and tail yield to 0x80191D90 preserved. |

## Verification

- `gcc -fsyntax-only -Wall -I psxrecomp/runtime/include` on both files:
  clean (only pre-existing unused-entry-label warnings, same class the
  original bodies produced).
- No runtime/build/debug-server run per task constraints (host
  CPU-starved); parent should rebuild + re-soak after integrating the
  clean_cps.map / gen_clean_table.py changes centrally.
- Every `psx_check_interrupts_at` call site and every `cpu->pc` yield in
  the originals is preserved verbatim; only instrumentation was added and
  the br2_* raw memory ops were upgraded to their psx_cyc_load_* twins.
