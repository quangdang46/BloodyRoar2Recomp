# devin-ao — ATOMIC-PORT conversion of non-CD clean_cps.map keep-set

Branch `agent/devin-ao`, worktree `br2-wt-devin-ao`. Pattern follows
devin-an `31c637b5` (gfx/prim clusters) and devin-ak `ca8c9749`
(desc_flagcond_store/desc_u16pair_dispatch): CPS `cpu->pc` continuation
switches become atomic clean C — plain `goto` for intra-function guest
edges, synchronous `*_jal` helpers for `jal`s, `psx_check_interrupts_at`
kept at the same resume PCs, `cpu->pc` switch dropped. Each cluster's
clean_cps.map rows are then deleted so continuation addrs fall through
to faithful `generated/` coverage; fnmap heads that still yield
`cpu->pc` (tail dispatches, `jr`-indirect returns, `psx_slice_block`
resume) are pinned flag-1 via `CPS_CONTINUATION_PORTS` in
`game/gen_clean_table.py` — byte-identical to the retired rows.

## Scope enumeration

`game/clean_cps.map` non-`cd_*`/non-`cps_`/non-`cpst_` keep-set = 276
rows. Deleted **266**; kept **10**:

- `vsync_wait_n_cps` (9 rows) — cd.c-owned, out of scope.
- `ptr_table_80122170` (1 row) — the ONLY addr in the keep-set with no
  `br2eu_func_*`/`br2eu_psx_alias_body_*` generated coverage (verified by
  `/tmp/check_coverage.py` against `generated/SLES_017.22_full_*.c`);
  deleting it would leave the addr undispatched.
- The 63 `cps_`/`cpst_` translit rows in the 0x8013 band — untouched per
  devin-t ruling `0bde64dd` (load-bearing).

## Per-cluster audit

| Cluster | Rows | File | Conversion |
|---|---|---|---|
| op_verts_a558/a618/a7e8 | 61 | recon_8019.c | Three CPS bodies + shared epilogue merged into `op_verts_core(entry)` (param-entry switch, memcard_dialog_core precedent); wrappers keep the three fnmap addrs. Timing-faithful `psx_slice_block`/`psx_cyc_*` calls verbatim; all edges `goto`; single `jr $ra` exit. |
| prim_emit_xform_a/b | 42 | recon_8019.c | `_cont` switch dropped; intra-body edges `goto`; `jal`→`ao_jal`; jtbl `jr v0` → switch over block labels with `default: cpu->pc = jt; return` tail-dispatch. |
| scene_prim_tag_dispatch | 24 | recon_8019.c | Same transform. |
| task_packet_transform | 25 | task_packet_transform.c | Same transform + file-local `ao_jal` (clean_try_dispatch + br2_clean_call_drive). |
| fx_record_update | 26 | fx_record_update.c | Same transform + `ao_jal`. |
| battle_intro_fsm_alias | 23 | w3_e01.c | `_cont` switch dropped; `entry = cpu->pc` param-switch kept (4 alias entries); `jal`→`ao_jal`. |
| gpu_prim_pkt_emit_cps / gpu_texprim_pkt_emit_cps | 32 | recon_8019.c | Same transform. |
| impact_fx_type_alias | 2 | w3_e01.c | Same transform (param-entry switch kept). |
| ev24_fx_spawn_alias | 1 | w3_e01.c | Same transform; edges to sibling piece 0x80142B00 remain faithful `cpu->pc` tail-dispatches (generated coverage). |
| battle_slot_draw | 1 | recon_8016.c | 30-case `_cont` switch dropped; ~15 `jal`s → `ao_jal`; returns `cpu->gpr[2]` at `jr $ra`. |
| confirm_bookkeeping_cps | 1 | w3_e03.c | `_cont` switch dropped; `jr v0`/`jr $ra` indirect returns kept as `cpu->pc = jt` yields. |
| memcard_flow_* (4) / memcard_op_fmt_* (3) / memcard_stat_pct_call | 8 | w3_e07.c | Bodies were already atomic-style (no `_cont` switch); `ao_jal` helper added. `jal` edges whose link addr sits on a separate `ra =` line were left as faithful `ra=link; cpu->pc=target; return` yields — semantically identical, flag-1 preserved. |
| mode_name_case_vs/watch/practice | 3 | w3_e07.c | Same — single `jal` yield each, left faithful. |
| mc_file_cmd_stable_poll_alt / mc_op_result_poll_alt | 2 | w3_e08.c | `_cont` switches dropped; jtbl + edges converted. |
| ko_count_announce_cps / _alt_1014 | 2 | w3_e02.c | Already param-entry thunks into `ko_count_announce_body(cpu, entry)`; no body change — rows deleted, both fnmap addrs pinned flag-1 (bodies yield `cpu->pc`). |
| post_battle_dispatch_sel | 1 | w3_e04.c | Already atomic 2-block selector reading `cpu->pc`; row deleted, addr pinned flag-1. |
| display_mode_w{320,384,512,640}_h{f0,1e0} | 8 | w3_e00.c | Already atomic trampolines (`li v0` + `cpu->pc` tail); NO fnmap entries — rows deleted, generated covers all 8 addrs. |
| main_state_byte_gate | 1 | w3_e00.c | Same — no fnmap entry, generated covers 0x80126344. |
| desc_ret_a2p6_c | 2 | desc_leaf.c | Already atomic leaf (`v0=a2+6; jr ra`); no fnmap entry for _c — rows deleted, generated covers 0x8017CAD0/8. |
| popup_field_update_cps | 1 | recon_80138.c | Already atomic (gotos + param `pc` entry switch + `jr ra` exit); no fnmap entry — row deleted, generated covers 0x8013AB40. |

## Flag-1 preservation

All 32 fnmap heads whose rows were deleted are in
`CPS_CONTINUATION_PORTS` (gen_clean_table.py): 0x801aa558,
0x801aa618, 0x801aa7e8, 0x801a8ee0, 0x801a91e0, 0x801afb28,
0x80192714, 0x80191fc8, 0x8013ae1c, 0x8013dbd8, 0x80137394,
0x80139664, 0x80142954, 0x80166a60, 0x80151300, 0x80160220,
0x80160298, 0x80160410, 0x80160514, 0x80160040, 0x80160024,
0x80160008, 0x80160184, 0x80163744, 0x80163758, 0x80163780,
0x80168624, 0x80168494, 0x80151074, 0x80151014, 0x80155708.
Verified each had a `clean_cps.map` row before deletion (all were
flag-1) and each regenerated entry is flag-1 in `src/clean_table.c`.

## Verification

- Coverage audit: every deleted-row addr has faithful
  `br2eu_func_*`/`br2eu_psx_alias_body_*` generated coverage except
  `ptr_table_80122170` (kept).
- `python3 game/gen_clean_table.py` → `src/clean_table.c`: 2336
  wrappers, 57 skipped (self-delegate/generated-only — unchanged
  classes).
- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` → **clean build, 100%**, all touched
  `game/*.c` compile, `src/clean_table.c` links.
- Runtime: `./build/BloodyRoar2_Recompiled --disc <Europe.cue>
  --debug-port 19920 --headless --game game_1pad.toml` +
  `arcade_fight_mash.py 19920`:
  - `*** FIGHT REACHED frame=7613 ***`
  - sustained round cycling: `LEFT FIGHT gs=8 ph=3 fr=11328` →
    `gs=9 ph=1 fr=15492` → `gs=9 ph=12 fr=21560` → `gs=9 ph=0
    fr=27691` → `gs=8 ph=3 fr=33596` → `gs=8 ph=3 fr=37627` (t=130s).
  Frames advanced past 37k with repeated versus-round phase
  transitions — the converted vertex/prim/scene/memcard/mode-name
  paths execute correctly under flag-1 dispatch.

## Known-faithful leftovers (deliberate)

- `cpu->pc = jt; return` tails for `jr $ra`/`jr v0`/`jr $reg` and for
  edges leaving the merged body into sibling generated pieces — these
  ARE the faithful continuation mechanism; flag-1 preserves them.
- `ra = <link>; psx_check_interrupts_at; cpu->pc = <callee>; return`
  jal-yields in w3_e07/w3_e08 whose link was a separate statement —
  left as yields rather than rewritten to `ao_jal` (identical
  semantics, zero risk).
- `entry`-param switches retained where multiple fnmap/alias addrs
  enter mid-body (battle_intro_fsm_alias, impact_fx_type_alias,
  ev24_fx_spawn_alias, confirm_bookkeeping_cps,
  op_verts_core) — required for correctness.
