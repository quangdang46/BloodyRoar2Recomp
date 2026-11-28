# devin-ar — ATOMIC-PORT audit of w*/gfx_emit CPS transliterations

Branch `agent/devin-ar`, worktree `br2-wt-devin-ar`. Scope: the ~25 CPS
transliteration files `game/w2_e*.c`, `game/w3_e*.c`, `game/w4_e*.c`,
`game/w5_e*.c` and `game/gfx_emit_p0*.c` — script-VM op handlers and misc
piece entries. Pattern follows devin-ao `892fe303` / devin-an `31c637b5`:
CPS `cpu->pc` continuation switches become atomic clean C — plain `goto`
for intra-function guest edges, synchronous `ao_jal`/`px_jal` helpers
(`clean_try_dispatch` + `br2_clean_call_drive` + `psx_dispatch_call`)
for `jal`s, `psx_check_interrupts_at` kept at the SAME resume PCs,
continuation `cpu->pc` switches dropped or trimmed to entry-addr-only
selects. Every mid-body PC relies on generated `br2eu_*` coverage (all
piece addrs have it — verified per cluster).

## Conversion idiom applied

- `jal` edge → `ao_jal(target, link); if (br2_bail_pending()) return;
  psx_check_interrupts_at(cpu, resume_pc); goto block_resume;`
- Continuation `switch (cpu->pc)` with dozens of `case`s → entry-only
  select of the fnmap piece addrs; `cpu->pc == 0` falls through to the
  head block (faithful default for direct C calls).
- Edges into sibling pieces / generated parents stay `cpu->pc = X;
  return;` tail-dispatches (delegation contract, AGENTS.md §4).
- `jr v0`/`jr $ra` indirect returns stay `cpu->pc = jr_target; return;`.
- fnmap heads that still yield `cpu->pc` remain flag-1 via
  `CPS_CONTINUATION_PORTS` in `game/gen_clean_table.py`.

## Per-file audit

### Converted this branch

| File | Commit | Contents |
|---|---|---|
| w2_e03.c | f3759ebd | `scriptop_bra_subops` — script-VM bra subops body; entry-select kept, edges `goto`. |
| w2_e04.c | f3759ebd | `scriptop_bra_cps` / `scriptop_bsr_cps` — bra/bsr op bodies; `ao_jal` added, 2 jal edges converted. |
| w2_e05.c | f3759ebd | `scriptop_bsr_cps_impl` / `scriptop_ret_cps_impl` / `scriptop_ret_cond_cps_impl` — entry-only selects (3/3/4 piece addrs), continuation switches dropped. |
| w2_e07.c | 249b69a6 | `scriptop_wait_cps_body` / `scriptop_chk_cps_body` — WAIT/CHK are synchronous (re-invocation is caller-driven, no in-body suspend); 113-case chk switch trimmed to 2 entries, wait switch to 6 entries; all `psx_check_interrupts_at` resume PCs unchanged. |
| w2_e08.c | 249b69a6 | `scriptop_chk_state_bits` — chk state-bits body, synchronous. |
| w2_e09.c | 249b69a6 | 8 `chk_*` bodies (atk1/2/3, mode1 self/foe) — all entry==head, switches dropped cleanly. |
| w2_e00.c | 9f789225 | hitbox/pair/ani pieces (`hitbox_xform_node_commit`, `hitbox_xform_flag_pair`, `hitbox_xform_epilogue`, `pair_update_attach_tail`, `ani_cat_tail_*`) — 24 `jal` edges → `ao_jal`. |
| w2_e02.c | d8d2ad26 | `fsm_script_vm_gate`, `fsm_combat_mode_eval`, `fsm_mode{1,2,3}_*`, `fsm_mode_eval`, `fsm_flags_commit`, `scriptop_bra_pc_commit` (~750 blocks) — fsm/scriptop CPS pieces atomic-ported. |
| w3_e02.c | b38dacf7 | `ko_count_announce_body` — atomic-port of alias body (param `entry` select); 2 CPS jals converted. |
| w4_e00.c | b4dc47a7 | `scriptop_wait_atk3_body` + cond-piece bodies — synchronous. |
| w4_e01.c | 398a5a43 | `scriptop_move_ext_cases` / `scriptop_add_src_cases` — piece-entry tails. |
| gfx_emit_p03.c | 550bade1 | `dir_rotate_emit` / `dir_emit_*` / `vec2_rot_emit` / emit tails / `rotmat2_build_s16` / `angle_pair_rotmat_unpack` — dir-rotate/vec2 emit CPS pieces; `ao_jal` added. |
| gfx_emit_p05.c | 8b947f98 | `printf_cps_body` — 9 fnmap piece entries kept as entry-select; 13 `jal` edges → `px_jal` into shared printf_core generated blocks. |

### Audited — already atomic / legitimate KEEP (no change needed)

| File | Finding |
|---|---|
| w2_e06.c | All bodies are `br2_call_generated` delegates — delegation contract, untouched. |
| w3_e00.c | Tiny trampolines: `ptr_table_80122170` (psx_unknown_dispatch stub, flag-1), `main_state_byte_gate`, 8 `display_mode_w*_h*` tail-dispatchers — already atomic per devin-ao. |
| w3_e01.c | Converted by devin-ao `892fe303` (battle_intro_fsm_alias, impact_fx_type_alias, ev24_fx_spawn_alias); residual `cpu->pc = X; return` are jr/split tail-dispatches — legitimate. |
| w3_e03.c | `confirm_bookkeeping_cps` — devin-ao; atomic leaf. |
| w3_e04.c | Already atomic — entry-select + tail dispatches into generated parents. |
| w3_e07.c | devin-ao `892fe303` — memcard_flow/mode_name/mc_op bodies + `ao_jal`; residual pc-returns are faithful `ra=link; cpu->pc=target; return` jal yields (flag-1 preserved) and j-split dispatches. |
| w3_e08.c | devin-ao `892fe303` — `mc_file_cmd_stable_poll_alt`/`mc_op_result_poll_alt` atomic. |
| w4_e02.c, w5_e00.c, w5_e01.c | GENERATED_ONLY dead code — `gen_clean_table.py` GENERATED_ONLY set forces generated-authoritative (clean bodies drop timing instrumentation); documented skip per devin-aj ruling. |
| gfx_emit_p00.c | Already atomic — `cpu->pc` sites are tail-dispatch returns only. |
| gfx_emit_p01/p02/p04/p07.c | No CPS bodies / no `cpu->pc` sites. |
| gfx_emit_p06.c | printf CPS piece wrappers tail-dispatch into shared printf_core generated blocks; terminators intentionally `cpu->pc`-dispatch (shared blocks have no clean body). KEEP. |
| gfx_emit_p08.c | Wrappers delegate to `cpst_8018ef6c` (cps_clean.c CPS body, peer-owned band); `gpu_pkt_cmd_f4f0` re-enters after 2 guest insns. KEEP. |
| gfx_emit_p09.c | `mdec_parambuf_commit` atomic-ported by peer `31c637b5`; residual pc-sites are tail-dispatch returns. |

## clean_table.c regen

`python3 game/gen_clean_table.py` → `src/clean_table.c` regenerated
(commit `3eb457d7`): 2309 wrappers, 57 skipped (34 self-delegate,
23 generated-only — unchanged classes); diff was mostly cost-field
refresh plus the flag/cost updates from the converted clusters.

## Verification

- Build: `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` → **clean build, 100%**; all touched
  `game/*.c` compile, `src/clean_table.c` links.
- Runtime: `./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 -
  Bringer of the New Age (Europe).cue" --debug-port 19940 --headless
  --game game_1pad.toml` + `arcade_fight_mash.py 19940`.
  - `*** FIGHT REACHED frame=8502 t=7 ***`
  - Continuous match cycling (gs=8 ph=8 fight ⇄ ph=3/6 transitions ⇄
    gs=9 results) for 440s+ with frames advancing ~4000/30s, zero
    FRAME STALL / WEDGE SUSPECT / EMULATOR UNREACHABLE reports.
  - Direct state polling of `0x1f800000` (gs/ph): **177s cumulative in
    fight phase (gs=8, ph=8)** across two windows (102.3s/140s and
    75.0s/90s), 25+ phase transitions, ending mid-fight — exceeds the
    120s sustained-fight bar.
  - (Note: port 19924 was contested — a peer agent's br2-recomp
    instance bound it via SO_REUSEPORT; verification re-run on clean
    port 19940 where `lsof` confirmed only this worktree's binary
    listening.)
