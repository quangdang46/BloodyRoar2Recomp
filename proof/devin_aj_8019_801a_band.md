# 0x8019–0x801A band audit — 144 rows retired, 655 kept (devin-aj)

Agent: devin-aj, branch agent/devin-aj.

Scope: all 799 `game/clean_cps.map` rows in guest range 0x80190000–0x801AFFFF
(every row in the band maps to an in-scope file: recon_8019.c, cd_irq_probe.c,
cd.c, gfx_gpu_d02/d03/d06/d07.c, w5_e00.c, w5_e01.c, w4_e02.c).

## Mechanism recap

`clean_cps.map` rows emit `CLEAN_ENT_CPS` (flag-1) wrappers: `cpu->pc = addr`
on entry (pc-switch selects the continuation block) and a non-`$ra` `cpu->pc`
is preserved on return so CPS `cpu->pc = X; return` yields/tail-dispatches
survive. Removing every row of a cluster un-shadows the addrs; the fnmap
port then decides the flag — flag-0 would clobber `cpu->pc` to `$ra` and
truncate yields (the §4 / CPS_CONTINUATION_PORTS hazard), so clusters whose
clean body yields need either `CPS_CONTINUATION_PORTS` (flag-1, clean entry
+ generated continuations) or `GENERATED_ONLY` (fully generated).

Retirement is coverage-equivalent only when **every** row addr has a
`generated/SLES_017.22_dispatch.c` entry routing to the faithful
`br2eu_func_*` body (session-45 audit rule, proof/cd_band_cps_audit.md).

## Coverage audit (all 799 rows)

Parsed `generated/SLES_017.22_dispatch.c` table rows (`{addr, resume_pc, …}`):

- **797 / 799 rows have generated dispatch coverage.**
- **2 rows have NO generated entry → KEPT unconditionally:**
  - `0x8019B310 cpst_8019b308` — embedded cd_dma_chan_init entry inside
    cd_ext_init_once (devin-ag already kept this exact row).
  - `0x8019D508 cpst_8019d508` — same embedded-entry class; sole coverage.

## Faithfulness audit (the 797 covered rows)

For each candidate cluster the clean body was compared against its generated
twin (`generated/SLES_017.22_full_*.c`, same block PCs, same continuation
switch). Discriminator used: does the clean body preserve the generated
per-instruction timing instrumentation (`psx_slice_block` / `psx_icache_fetch`
/ `psx_cyc_step` / `psx_cyc_load_*` / `psx_store_cycle_barrier`)?

- **Timing-faithful ports — KEEP (655 rows).** Bodies preserve the full
  generated timing contract; they are the clean-C deliverable, not
  scaffolding:
  - `game/recon_8019.c` — 573 rows / 21 symbols: cd_response_process_cps (70),
    cd_mc_state_machine_cps (65), cd_cmd_issue_cps (53), cd_read_step_cb_cps
    (39), cd_result_wait_b_cps (37), cd_result_wait_a_cps (33), cd_init_session
    (29), cd_read_setup_cps (25), op_verts_a618/a7e8/a558, prim_emit_xform_a/b,
    scene_prim_tag_dispatch, gpu_prim_pkt_emit_cps, gpu_texprim_pkt_emit_cps,
    cd_chan_cmd_pump_cps, cd_mode_apply_seq_cps, cd_read_poll_cps,
    cd_seek_complete_poll_cps. Mission-protected; untouched.
  - `game/cd.c` — 80 rows / 5 symbols: cd_chan_slot_set (20), cd_intc_dispatch
    (20), cd_response_pump (12), cd_timer_read_cps (19), vsync_wait_n_cps (9).
    All documented "block-exact transliteration … preserving every
    psx_slice_block / psx_icache_fetch / psx_cyc_step / psx_cyc_load_word /
    psx_check_interrupts_at call" — timing-faithful. Untouched.
  - `game/cd_irq_probe.c` — 2 rows (the uncovered cpst_ entries above).
- **Non-timing-faithful CPS duplicates — RETIRE (144 rows / 24 symbols).**
  Clean bodies keep `cpu->pc` yields and (at most) `psx_check_interrupts_at` +
  partial load/store barriers, but drop the per-insn `psx_cyc_step` /
  `psx_slice_block` / `psx_icache_fetch` charges generated carries — strictly
  less faithful than the generated twin, i.e. redundant coverage scaffolding
  (same class as the 1252 cps_/cpst_ rows retired in sessions 45/47/48).
  EXE decode of every candidate function found **zero** LWL/LWR/SWL/SWR and
  **zero** COP0/COP1/COP2 opcodes — the known generated-bug classes
  (dropped psx_swl stores, coproc gaps) do not apply in this set.

## Retired clusters

| file | symbol | rows | entry addr | post-retire dispatch |
|---|---|---|---|---|
| w4_e02.c | fixed_point_ret_neg1 | 1 | 0x80194614 | generated (GENERATED_ONLY) |
| w4_e02.c | fixed_recip_neg_exp | 1 | 0x80194940 | generated (GENERATED_ONLY) |
| w4_e02.c | gte_screen_init_defer_mfhi | 1 | 0x80194470 | generated (no fnmap entry) |
| w5_e00.c | cd_kobj_b56_commit | 6 | 0x8019E4C8 | generated (GENERATED_ONLY) |
| w5_e00.c | cd_kobj_b57_commit | 6 | 0x8019E55C | generated (GENERATED_ONLY) |
| w5_e00.c | cd_kobj_mcall_58 | 1 | 0x8019A350 | generated (GENERATED_ONLY) |
| w5_e00.c | cd_kobj_mcall_5c | 1 | 0x8019A364 | generated (GENERATED_ONLY) |
| w5_e00.c | cd_kobj_param_copy | 3 | 0x8019E5CC | generated (GENERATED_ONLY) |
| w5_e01.c | cd_cmd_rec_arm_extent | 7 | 0x801A2808 | generated (GENERATED_ONLY) |
| w5_e01.c | cd_cmd_rec_arm_op | 4 | 0x801A2EC8 | generated (GENERATED_ONLY) |
| w5_e01.c | cd_hw_chan_release_all | 12 | 0x801A0DDC | generated (GENERATED_ONLY) |
| w5_e01.c | gpu_state_patch_submit_3w | 7 | 0x8019E600 | generated (GENERATED_ONLY) |
| gfx_gpu_d02.c | gpu_callback_state_flags | 22 | 0x80191AA4 | generated (GENERATED_ONLY) |
| gfx_gpu_d02.c | gpu_callback_dispatch | 2 | 0x80191B80 | generated (GENERATED_ONLY) |
| gfx_gpu_d02.c | gpu_callback_descriptor_match | 5 | 0x80191B90 | generated (GENERATED_ONLY) |
| gfx_gpu_d02.c | gpu_callback_resume_next | 1 | 0x80191C04 | generated (GENERATED_ONLY) |
| gfx_gpu_d03.c | draw_env_timing_status_store | 11 | 0x80191C08 | generated (GENERATED_ONLY) |
| gfx_gpu_d03.c | draw_env_timing_interpolate | 6 | 0x80191C88 | generated (GENERATED_ONLY) |
| gfx_gpu_d03.c | draw_env_timing_span_clamp | 10 | 0x80191D0C | generated (GENERATED_ONLY) |
| gfx_gpu_d03.c | draw_env_timing_axis_limit | 2 | 0x80191D80 | generated (GENERATED_ONLY) |
| gfx_gpu_d06.c | gpu_image_transfer_dma | 28 | 0x80192B80 | generated (GENERATED_ONLY) |
| gfx_gpu_d06.c | gpu_command_words_send | 4 | 0x80192E38 | generated (GENERATED_ONLY) |
| gfx_gpu_d07.c | fixed_rsqrt_q12_zero_result | 1 | 0x8019457C | generated (GENERATED_ONLY) |
| gfx_gpu_d07.c | vec3_s32_h_normalize_store_tail | 2 | 0x8019466C | generated (GENERATED_ONLY) |

`GENERATED_ONLY` (game/gen_clean_table.py) was chosen over
`CPS_CONTINUATION_PORTS` because the clean bodies are duplicates, not the
deliverable ports: forcing the whole function generated-authoritative gives
uniform per-insn timing (the clean entry piece would otherwise run without
`psx_slice_block`/`psx_cyc_step` while its continuations ran generated).
Bodies remain compiled as dead code — same disposition as the retired
cpst_* clusters (proof/cd_band_cps_audit.md).

The w5 CD-kobj / CD-channel rows (cd_kobj_*, cd_hw_chan_release_all,
cd_cmd_rec_arm_*, gpu_state_patch_submit_3w) sit on the CD kernel/BIOS
boundary, but their bodies are verbatim CPS transliterations — they
reconstruct no guest frame and sequence no BIOS calls in clean C; the B0/C0
kernel-object traffic is a plain `cpu->pc = target` tail-dispatch identical
to generated. devin-ag retired the same class (cpst_8019a378 cd_kobj_init_b,
cpst_8019a3f0 cd_kobj_init_a) on identical reasoning.

## Changes

- `game/clean_cps.map`: −144 rows (799 → 655 in band).
- `game/gen_clean_table.py`: +23 `GENERATED_ONLY` addrs (all retired
  fnmap-entry addrs except 0x80194470 which has no fnmap entry).
- `src/clean_table.c` regenerated: **3599 → 3443 wrappers** (57 skipped:
  34 self-delegate + 23 generated-only).

## Verification

- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` — clean (RelWithDebInfo keeps the TCP debug
  server; PSX_DEBUG_TOOLS on).
- Runtime soak, port 19893:
  `./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 - Bringer of the
  New Age (Europe).cue" --debug-port 19893 --headless --game game_1pad.toml`
  + `python3 tools/arcade_fight_mash.py 19893`:
  - `FIGHT REACHED frame=3047 t=13` (CD streaming + GPU upload path live —
    exercises gpu_image_transfer_dma / draw_env_timing / gpu_callback_*).
  - `LEFT FIGHT` sustained: frame 6659 (t=74) → 10716 (t=135) →
    **14771+ (t=170)**, gs=8 ph=3 cycling — matches the healthy
    devin-ag soak signature (gs 8↔9 round cycling).

## Residual / notes

- The 655 kept rows are the timing-faithful deliverable class; retiring them
  would regress clean coverage, not reduce scaffolding.
- The retired clean bodies remain in game/*.c as dead code (recoverable);
  a future readability pass could promote any of them to true named-port
  status if desired, but generated is strictly more faithful today.
- Memcard-specific SIO paths are not exercised by arcade_fight_mash; the
  retired set contains no SIO/dev_cmd functions (dev_cmd_* rows were already
  handled by devin-ag and are outside this band audit).
