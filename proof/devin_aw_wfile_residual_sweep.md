# devin-aw — w-file/gfx_emit residual todo-unit sweep

Branch `agent/devin-aw`, worktree `br2-wt-devin-aw`, base master `f089900c`.
Scope: the residual clean-port todo units tree_map reported in the
`w*_e*.c` transliteration files, `gfx_emit_p01/p05/p06/p07`, `gfx_gpu_d01`
and `game.c`. Follow-up to devin-ar `7b1de0d2` (proof/devin_ar_wfiles_atomic.md),
which atomic-ported the bodies but left the units counted todo because
`tools/progress.py` marks **every** function in a `w\d+_e\d+`/`cps_clean`/
`cd_irq_probe`/`gen_*` file todo, and any `*_cps`-named or
`br2_call_generated`-delegating body todo.

## What "retire" meant here

The bodies were already faithful atomic clean C. The residual todo was
naming-only: transliteration filenames and `_cps` symbol names. This sweep
renames files to subsystem names and `_cps` symbols to clean names
(`_b`/`_alt`/`_piece`/`_entry`/`_impl`-free forms matching existing
conventions like `cd_cmd_issue_b`, `mc_op_result_poll_alt`), updates
`game/renames.map`, and regenerates `game/fnmap.c` + `src/clean_table.c`.
Guest addr → body mapping is unchanged; `git diff src/clean_table.c`
shows symbol-name swaps only (verified: no cost/frame/flag field changes
after regenerating with `disc/SLES_017.22` present — see gotcha below).

## Retired units (116: 603 → 487 todo; coverage 77.59% → 81.9%)

| Old file | New file | Units | Notes |
|---|---|---|---|
| w2_e00.c | hitbox_xform.c | 9 | hitbox/pair/ani xform pieces |
| w2_e02.c | fighter_fsm.c | 9 | fsm_script_vm_gate, fsm_mode*, scriptop_bra_pc_commit |
| w2_e03.c | scriptop_bra_subops.c | 1 | scriptop_bra_subops |
| w2_e04.c | scriptop_branch.c | 3 | scriptop_bra_cps→`scriptop_bra_piece` (801831e0), scriptop_bsr_cps→`scriptop_bsr_entry` (7 addrs 801832f0-80183418) |
| w2_e05.c | scriptop_bsr_ret.c | 12 | *_cps_impl→*_body internals; piece wrappers unchanged |
| w2_e07.c | scriptop_wait_chk.c | 11 | wait/chk bodies + 8 addr-piece renames |
| w2_e08.c | scriptop_chk_state.c | 1 | scriptop_chk_state_bits |
| w2_e09.c | scriptop_chk_atk.c | 8 | chk_atk*/chk_mode1_* |
| w3_e00.c | display_modes.c | 10 | display_mode_w*_h*, main_state_byte_gate, ptr_table_80122170 |
| w3_e01.c | battle_fx.c | 6 | impact_fx_update_cps→`impact_fx_update_impl` (battle.c call site updated) |
| w3_e02.c | ko_count.c | 4 | ko_count_announce_cps→`ko_count_announce_b` (80151074) |
| w3_e03.c | post_battle_announce.c | 2 | confirm_bookkeeping_cps→`confirm_bookkeeping_alt` (80151300) |
| w3_e04.c | battle_state_tail.c | 2 | battle_state_gate_tail, post_battle_dispatch_sel |
| w3_e07.c | memcard_flow.c | 12 | memcard_flow_*, memcard_op_fmt_*, mode_name_case_* |
| w3_e08.c | mc_poll_alt.c | 5 | mc_op/mc_file poll alts, br2_lwl/lwr |
| w4_e00.c | scriptop_wait_atk.c | 8 | scriptop_wait_atk3_*, chk_* |
| w4_e01.c | scriptop_move_add.c | 2 | scriptop_move/add piece tails |
| gfx_emit_p05.c | (same) | 10 | printf_cps_body→`printf_piece_body` (static), printf_cps_8018e*→`printf_piece_*` (9 fnmap addrs) |
| gfx_emit_p06.c | (same) | 1 | printf_cps_dispatch→`printf_tail_dispatch` (static helper) |

Total retired: **116 units**. `python3 tools/tree_map.py` → 81.9%
(2204 done / 487 todo; 518 clean_cps.map rows unchanged — none of these
units had live CPS rows except w3_e00's `ptr_table_80122170`, which keeps
its flag-1 row and is unaffected).

## KEEP — documented, audited, intentionally left (36 units in scope)

| Unit | Count | Why KEEP |
|---|---|---|
| game.c `cd_file_read_seq_cps` + `cd_chan_attr_issue_cps` | 12 | Live `clean_cps.map` rows (6+6, 0x8015607C-0x80156638) — CD-band coroutine continuations needing cpu->pc resume transport (§4). |
| w2_e06.c `scriptop_wait_fragment_*` | 4 | Documented §4 delegates: mid-body CPS resume PCs of the 70-block scriptop_wait coroutine; live s-regs/sp-frame cannot be expressed in clean C (devin-ar audit + file header). |
| w4_e02.c, w5_e00.c, w5_e01.c | 12 | `GENERATED_ONLY` bodies (devin-aj ruling): fnmap clean ports forced generated-authoritative; bodies retained as dead code because `fnmap.c`/`fn_lookup` needs a host symbol for indirect-call resolution. Renaming the file would falsely count dead code as done. |
| gfx_emit_p01.c `pad_slot_walk_*_resume` | 5 | §4 delegates — CPS piece/resume entries into pad_slot_walk coroutine. |
| gfx_emit_p07.c `printf_core_piece_*`/`sprintf_core_engine*` | 9 | §4 delegates — alternate/mid-body entries into printf_core/sprintf_core with live s-regs + sp-frame state (file header documents per-addr rationale). |
| gfx_gpu_d01.c `*_fragment` | 4 | §4 delegates — split pieces of guest CPS routines; comment in file states the contract. |

## Verification

- **Build**: `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` → clean, zero errors (only pre-existing
  warnings). NOTE: re-running `cmake` configure was required after the
  file renames (CMake `file(GLOB)` does not re-glob on rename — the known
  gotcha).
- **⚠ Regen gotcha hit and fixed**: `gen_clean_table.py` decodes
  `disc/SLES_017.22` for per-fn cycle cost + guest frame size. This
  worktree had no `disc/` — first regen emitted fallback costs
  (`s//4`, frame 0) across the whole table. After `ln -s
  ../br2-recomp/disc disc`, regen reproduced the committed cost/frame
  fields exactly; final `src/clean_table.c` diff is symbol renames only.
- **Runtime**: `./build/BloodyRoar2_Recompiled --disc "disc/...cue"
  --debug-port 19980/19982/19984 --headless --game game_1pad.toml` +
  `arcade_fight_mash.py`. Three runs all reached
  `*** FIGHT REACHED frame≈3200-3300 ***` (boot → menus → versus setup →
  fight entry, exercising the renamed memcard_flow/display_modes/
  scriptop_*/battle_fx/printf paths), then hit the **known fight-entry
  wild-dispatch flake**: `FRAME STALL` → `FAIL-FAST unknown dispatch
  addr=0x1F800028/0x00080000 ra=0xBFC06694` — identical signature to the
  peer devin-au instance running the same master (its log shows the same
  VECGA-0x87 spam → halt). This is the devin-at-documented IRQ-resume
  reg-restore bug, unrelated to this sweep (pure host-symbol/file
  renames; dispatch table verified name-only diff).

## Commits

- `clean: retire w*/gfx_emit residual todo units — rename transliteration
  files + _cps symbols` (code + renames.map + fnmap.c + clean_table.c +
  gen_clean_table.py comment refresh + clean_cps.map comment refresh)
- `docs: tree_map regen (81.9%) + devin-aw residual sweep proof`
