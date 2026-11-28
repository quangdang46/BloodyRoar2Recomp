# devin-ah — 0x80180000–0x8018FFFF clean_cps.map band audit

Agent: devin-ah, branch `agent/devin-ah` (worktree br2-wt-devin-ah).
Scope: all `game/clean_cps.map` rows with guest addrs in
0x80180000–0x8018FFFF, owned by w2_e00–e09, w4_e00–e02, gfx_emit_p00/p03/
p05/p08/p09, gfx.c, vm.c ScriptVM primaries.

## Verdict: 366 rows audited → 331 RETIRED, 35 KEPT, 0 PORTED

Every one of the 366 row addrs has faithful generated dispatch coverage
in `generated/SLES_017.22_dispatch.c` (verified programmatically: 0
missing; all route to `br2eu_func_*` / `br2eu_psx_alias_body_*` with
live `cpu->gpr[]` state). 83 unique addrs are also fnmap entries; the
79 of those in retired clusters were compensated via
`CPS_CONTINUATION_PORTS` (see below).

### KEEP (35 rows) — live CPS coroutine clusters

Rows are the resume mechanism of genuinely live CPS coroutines: the
clean ports keep `cpu->pc`-switch continuations and CPS tail-dispatch
(`cpu->pc = callee; return`) that a flag-0 wrapper would clobber to
`$ra`. Per AGENTS.md these need real CPS continuation semantics.

| symbol | rows | file | why kept |
|---|---|---|---|
| `prim_xform3_task_run` | 12 | game/gfx.c:11969 | live transform task; cpu->pc pc-switch + IRQ-resume |
| `prim_xform3_task_run_b` | 14 | game/gfx_emit_p00.c | second transform task variant, same contract |
| `mdec_parambuf_commit` | 7 | game/gfx_emit_p09.c | MDEC param-buffer commit coroutine |
| `vram_span_set` | 2 | game/gfx_emit_p09.c:260 | VRAM span task coroutine |

### RETIRE (331 rows) — dead CPS scaffolding in synchronous clean ports

Each cluster's parent function is already a synchronous, readable clean
C port, so the mid-body CPS piece rows are unreachable while clean code
runs (same disposition as prior commits 4558f64c / devin-ag CD-band and
the `cpst_8018e590_8018ef6c_retire.md` precedent):

- **ScriptVM op cluster** (`scriptop_bra_*`, `scriptop_bsr_*`,
  `scriptop_wait_*`, `scriptop_chk_*`, `scriptop_move/add_src_cases`,
  `scriptop_ret_*`, `chk_*`, `fsm_*` — w2_e02/e03/e04/e05/e07/e08/e09,
  w4_e00/e01, ~270 rows): parents `scriptop_bra/bsr/wait/chk/move`
  (game/vm.c) and `fighter_script_fsm` (game/battle.c) are synchronous
  clean ports — cond-table piece addrs never execute.
- **Anim/hitbox/pair-update cluster** (`hitbox_xform_*`,
  `pair_update_attach_tail`, `ani_cat_tail_*` — w2_e00, ~33 rows):
  parents `hitbox_corners_xform`, `fighter_pair_update`,
  `ani_fixup_guest` are synchronous clean ports.
- **printf/sprintf piece cluster** (`printf_cps_*` — gfx_emit_p05, 10
  rows): parent `printf_core` (game/gfx.c:1482) synchronous; same
  argument as devin-r's cpst_8018e590 retirement.
- **GPU packet cmd cluster** (`gpu_pkt_cmd_f22c…f608` — gfx_emit_p08,
  10 rows): wrappers only tail-dispatch `cpst_8018ef6c` into generated;
  dead once sprintf engine entry is clean.
- **gfx_emit_p03 emit pieces** (`dir_*`, `vec2_rot_*`, `emit_tail_*`,
  `range_circle_test_tail`, `rotmat2_build_s16`,
  `angle_pair_rotmat_unpack`, ~14 rows): parents `rotmat2_build`,
  `angle_pair_rotmat`, `range_circle_test`, `dir_rotate_pair`,
  `vec2_rot_lut` (game/battle.c / game/gfx.c) all synchronous.
- **Transliteration duplicates** (`cpst_8018423c`, `cpst_801842bc`,
  cd_irq_probe.c): duplicate transliterations of
  `br2eu_func_80183C30`; the map rows pointed at CPS scaffolding while
  fnmap already routes the real port.

### fnmap-overlap compensation (the flag-1 hazard)

79 retired addrs are also fnmap entries. Deleting their clean_cps.map
rows alone would flip their `clean_table.c` wrappers from CLEAN_ENT_CPS
(flag 1) to flag 0, silently clobbering the `cpu->pc` continuation edges
their bodies still contain. They were added to
`CPS_CONTINUATION_PORTS` in `game/gen_clean_table.py`, which ORs into
the CLEAN_ENT_CPS flag — byte-identical dispatch semantics to the
retired rows (flag 1, CPS frame contract). NOT added to
`WRAP_OK_DELEGATE` (different semantics: permits indirect-delegate
wrapping).

## Verification

- `python3 game/gen_clean_table.py` → `src/clean_table.c`: **3334
  wrappers, 34 self-delegate skips** (was 3586 wrappers; delta = 252
  retired addrs with no fnmap entry now fall through to generated
  dispatch — intended).
- Post-regen audit: 378 band entries in clean_table.c — 114 flag-1
  (35 kept rows + 79 CPS_CONTINUATION_PORTS) + 264 flag-0; all 35 kept
  map rows present flag-1; 0 map rows missing a wrapper.
- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` → clean build (only pre-existing warnings).
- Runtime: `./build/BloodyRoar2_Recompiled --disc "disc/...Europe).cue"
  --debug-port 19891 --headless --game game_1pad.toml` +
  `python3 tools/arcade_fight_mash.py 19891` — **FIGHT reached
  frame=2180 t=16s**, fight sustained through the mash window (see
  session log; ports 19893/19894/19896 owned by other agents were
  avoided).

## Files changed

- `game/clean_cps.map` — 331 rows removed, 35 kept.
- `game/gen_clean_table.py` — 79 addrs added to `CPS_CONTINUATION_PORTS`
  with explanatory comment.
- `src/clean_table.c` — regenerated (not hand-edited).
- `proof/devin_ah_8018_band.md` — this note.
