# devin-ay — final residual CPS-unit sweep

Branch `agent/devin-ay`, worktree `br2-wt-devin-ay`, base master `f57ce1f7`.
Scope: every remaining clean-port todo unit EXCEPT `recon_8019.c` (366,
owned by another agent) and `cd_irq_probe.c` (71, generator-owned).
47 units triaged across game.c, cd.c, gfx_emit_p07/p01, gfx_gpu_d01,
w2_e06, w4_e02, w5_e00, w5_e01, recon_80137, recon_80138.

## Result: scope fully retired — game.c and cd.c now 100%

`python3 tools/tree_map.py` after the sweep: **82.51% clean-port,
508 CPS rows left**. `tools/progress.py`: `game 87/0 todo`,
`cd 320/0 todo`, `recon_80137 0 todo`, `recon_80138 0 todo`.
The only todo units left in the tree are recon_8019.c (366) and
cd_irq_probe.c (71) — both explicitly out of scope.

## Per-cluster disposition

### Atomic ports (the only bodies that needed work)

`game/game.c` — devin-ak's KEEP note was superseded; these two were
atomic-portable and are now ported per the devin-ap pattern:

- `cd_file_read_seq_cps` → **`cd_file_read_seq_b`** (0x801565EC)
- `cd_chan_attr_issue_cps` → **`cd_chan_attr_issue`** (0x8015607C)

Changes: `cpu->pc` continuation switch dropped; every former block
boundary keeps the same `psx_check_interrupts_at` resume PC; all jal
targets run synchronously through a new `game_jal` helper (clone of
cd.c's `cd_jal`: saves ra/pc/sp, `clean_try_dispatch` +
`br2_clean_call_drive` for CPS callees, `psx_dispatch_call` else).
`clean_cps.map`: 5+5 continuation rows deleted; entry rows kept
flag-1 (`CLEAN_ENT_CPS`) so dispatch still lands on the clean entry.
`cd_chan_attr_issue` resolves via renames.map so fnmap gained the
0x8015607C entry.

`game/cd.c` — already atomic (devin-ap); rename-only:

- `cd_timer_read_cps` → **`cd_timer_read_b`** (0x8019A460)
- `vsync_wait_n_cps` → **`vsync_wait_n_b`** (0x8019A5D8)

Rows kept entry-only flag-1 by design (the `_cps` suffix was the only
todo marker; bodies already note atomic + `cd_jal`).

`game/recon_80137.c` — `battle_intro_fsm_tail_cps` →
**`battle_intro_fsm_tail`** (0x80137528); dead pc-switch dropped
(body was already atomic-style).

`game/recon_80138.c` — `popup_field_update_cps` →
**`popup_field_update`** (0x8013AB40). Dead pc-switch dropped. The
def previously never resolved an addr (renames.map canonical name
existed but no fnmap row), so the port was dead code — regen revived
the fnmap entry: `fnmap.c: { 0x8013ab40, popup_field_update }`.

### Documented KEEP (no code change)

- **§4 self-delegate / unreachable-mid-body units** (~22): w2_e06,
  gfx_emit_p07, gfx_emit_p01, gfx_gpu_d01, w4_e02 delegate pieces —
  bodies only reachable via `br2_call_generated` self-delegation or
  mid-body entries that can't be expressed as clean entries; renaming
  would falsely count dead code as done (devin-aw ruling).
- **GENERATED_ONLY-set units** (~12): w5_e00, w5_e01 — same ruling;
  units exist only to pin generated coverage, KEEP as todo.

`gen_clean_table.py` regen: 2330 wrappers, 57 skipped
(self-delegate 34, generated-only 23, no-def 1 — counts shifted by 2
vs the 2328/58 pre-regen run because the two recon renames resolved).

## Verification

- Build clean (`cmake --build build -j8`, no warnings on touched files).
- Runtime: `./build/BloodyRoar2_Recompiled --disc "disc/...Europe).cue"
  --debug-port 19995 --headless --game game_1pad.toml` +
  `tools/arcade_fight_mash.py 19995`.
- Dispatch proof (clean_stats on live run):
  `0x801565EC cd_file_read_seq_b` = 10 hits,
  `0x8019A460 cd_timer_read_b` = 40876 hits,
  `0x8019A5D8 vsync_wait_n_b` = 5356 hits.
  (`cd_chan_attr_issue` / `popup_field_update` had 0 hits — neither
  path is exercised in attract mode; both are fnmap/clean-table
  reachable.)
- Game reaches gs=6 attract-demo state, frame counter advancing —
  identical observable state to base.

## Pre-existing wedge found (NOT a regression — A/B proven)

Both this branch AND base `f57ce1f7` wedge identically in attract
demo: `gs=6 ph=0`, `0x1f800000` battle-state block frozen (byte-identical
across 3s samples), frames still advancing, `clean_trace` spinning on
CD-band coroutine entries (0x80196370, 0x8019A9C8, 0x801979F8,
0x8019A87C, 0x801AA2AC — the recon_8019.c/cd.c CPS coroutines),
cdrom `reading:1` with ring_dropped climbing. Pad input ignored →
attract never exits → arcade_fight_mash cannot reach FIGHT.

A/B method: `git checkout f57ce1f7 -- game/ src/clean_table.c`,
rebuild, same disc/port/mash — base reproduced the identical
signature (run4: gs=6 frozen at frame ~97k, same clean_trace PCs).
Conclusion: the attract wedge exists on master before this sweep;
it lives in the CD-coroutine band that is recon_8019.c / cd_irq_probe.c
scope (other agent / generator). Reaching a live FIGHT is blocked
for BOTH base and this branch; parity up to the wedge is the
achievable verification. Suggested next step for the recon_8019 owner:
`PSX_NO_CPS=1` A/B to localize whether the spin is CPS-coroutine
specific.

Also observed once on base: fight-entry wild-dispatch flake at
frame 3273 (the known ~1800-2200 flake family) — frame froze solid;
restart cleared it. Unrelated per mission notes.

## Commits

- `07563dd8` port: atomic-port game.c CD pair + rename _cps stragglers
  (10 files: game.c, cd.c, recon_80137.c, recon_80138.c,
  clean_cps.map, renames.map, fnmap.c, clean_table.c, TREE_MAP.*)
- (this commit) proof + regenerated tree_map
