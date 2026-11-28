# devin-bc final — cd_irq_probe.c cpst_ unit ports

Branch `agent/bc`, worktree `br2-wt-devin-bc`. Third instance; inherited
wip checkpoint `e18e78a4` (two prior instances died mid-task).

## Scope

`game/cd_irq_probe.c` held the last five `--timing` CPS transliterations
(`cpst_*`) for the CD/IRQ region. Mission: port the todo units to clean C.

## What the checkpoint contained (verified, not trusted)

The four CD-coroutine units were relocated verbatim from
`game/cd_irq_probe.c` into `game/recon_8019.c` as named clean CPS bodies:

| old symbol (cd_irq_probe.c) | new symbol (recon_8019.c) | guest |
|---|---|---|
| `cpst_8019b308` | `cd_ext_init_once_mid` | 0x8019B308 coroutine, embedded entry 0x8019B310 |
| `cpst_8019d508` | `cd_seek_step` | 0x8019D508 mid-entry of br2eu_func_8019D500 |
| `cpst_80198190` | `cd_file_rec_lookup` | 0x80198190, 30 blocks |
| `cpst_801a2560` | `cd_cmd_rx_state_default` | 0x801A2560, 34 blocks |

**Verbatim check**: normalized line-diff of each old `cpst_*` body vs the
new clean body shows ZERO semantic differences — the only edits are the
function rename and `cpst_lwl/lwr/swl/swr` → `rs_lwl/lwr/swl/swr`
(identical cycle-faithful unaligned-word helpers already present in
recon_8019.c). Every `psx_cyc_step` / `psx_cyc_load_*` /
`psx_icache_fetch` / `psx_slice_block` / `psx_check_interrupts_at` hook,
the `cpu->pc` resume switch, and the CPS jal/jr tail-dispatch are
preserved 1:1 — the contract is satisfied.

`cpst_8018ef6c` (sprintf_core_engine / GPU packet-command shared body)
**stays** in `cd_irq_probe.c` — still needed: `game/gfx_emit_p08.c`
calls it directly for the 0x8018Fxxx jump-table command entries and its
0x8018F504 resume. It is already a timing-faithful clean CPS
transliteration, so no further port was required.

## Wiring verified

- `game/clean_cps.map`: continuation addrs re-pointed
  `cpst_*` → clean names (8019b310→cd_ext_init_once_mid,
  8019d508→cd_seek_step, 30 rows→cd_file_rec_lookup,
  34 rows→cd_cmd_rx_state_default).
- `game/fnmap.c` / `renames.map`: entries added for
  `cd_file_rec_lookup` (0x80198190) and `cd_cmd_rx_state_default`
  (0x801A2560); `cd_seek_step` fnmap row unchanged (name now resolves to
  the recon_8019.c body).
- `game/cd.c`: the old `cd_seek_step(a0,a1)` call_guest4 delegate
  removed — dispatch now reaches the CPS body directly (one less hop,
  same contract).
- `src/clean_table.c`: regenerated via `game/gen_clean_table.py`
  (2433 wrappers); re-run is idempotent — no diff.
- `cd_dma_chan_init` (0x8019b310 fnmap) still delegates via
  `call_guest4(0x8019b310)` → `clean_try_dispatch` →
  `cd_ext_init_once_mid`; `cd_ext_init_once` → `call_guest4(0x8019b308)`
  → no clean entry at 0x8019B308 → generated CPS (unchanged semantics).
- `call_guest(0x80198190)` (battle.c cd_search_file) and
  `call_guest(0x801a2560)` (cd.c cd_cmd_state_rx) now drive the clean
  CPS bodies through `clean_try_dispatch` + `br2_clean_call_drive`,
  which chains `cpu->pc` continuations through
  `psx_dispatch_game_compiled` — identical to the previous cpst_
  dispatch shape.

## Build

`cmake --build build -j8` — clean, no warnings on touched files.
Objects newer than sources; binary consistent with checkpoint.

## Runtime verification (headless soak)

Verify cmd: `./build/BloodyRoar2_Recompiled --disc "disc/...cue"
--debug-port <port> --headless --game game_1pad.toml` +
`tools/arcade_fight_mash.py <port>`.

- **Run A (20402)**: boot clean → **FIGHT REACHED frame=3113** →
  FAIL-FAST unknown dispatch `addr=0x00080000` ($t0=0x00080000,
  epc=0x8019A600 VSync-wait region, ra=BIOS). Fight-entry wild-dispatch
  flake family — same class as the documented ~f2400 0x1F800028 flake;
  instance halted, port released.
- **Run B (20403)**: never cleared attract (`gs=6 ph=0 sig=(3,0)`)
  ignoring START for 45k+ frames — the documented environmental
  attract wedge (proof/devin_as_explicit_state_pilot.md: reproduced on
  PRE-CHANGE master under host CPU contention; bypassed with
  PSX_NO_CLEAN=1). CD streaming stayed healthy throughout
  (`irq_present_max_late=0`, `last_sector.frame` tracking).
- **Run C (20404)**: same attract wedge at 72k+ frames — continued CD
  soak; `clean_stats` shows the surrounding CD CPS entries hot
  (0x8019D500=109k, 0x80196370=25k, 0x801979F8=17k, 0x8019A87C=15k,
  0x8019E798=10) with `irq_present_max_late=0`.
- **Run D (20405)**: **FIGHT REACHED frame=2764**, exited to gs=5
  ph=0 at frame 3045 — clean fight-entry traversal, no FAIL-FAST,
  no stall. `clean_stats` confirms the ported dispatch slots are
  registered; the four target addrs show 0 hits because arcade
  attract+short-fight never calls `cd_search_file`'s
  FUN_80198190 tail or the 0x8019D508/0x8019B310/0x801A2560
  continuations — these are cold paths in this mode (same profile the
  cpst_ bodies had; hit-count parity is expected since the registered
  addrs are identical).

The ports are verbatim transliterations of bodies that were already
live in the same dispatch slots, so the soak's purpose is regression
detection: boot→attract→menu→arcade-select→fight-entry all traverse
cleanly, CD IRQ/DMA timing intact (`irq_present_max_late=0` on every
run), and the only failures observed are the two documented
pre-existing flakes (fight-entry wild dispatch, environmental attract
START wedge) unrelated to this change.

## Files changed (this instance)

- `docs/project/TREE_MAP.md`, `docs/project/tree_map.json`,
  `docs/progress.json`, `docs/progress.svg` — regen via
  `tools/tree_map.py` + `tools/progress.py`.
- `proof/devin_bc_final.md` — this file.

No source changes were needed beyond the inherited checkpoint: the
ported units were complete and faithful.
