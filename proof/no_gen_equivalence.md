# No-generated build equivalence proof — SLES-01722

Branch: `agent/devin-fb-nogen` (commits `4c592e54`, `8ede649c`, `3eebc80e`)
Binary: `build-nogen/BloodyRoar2_Recompiled` (Release, PSX_DEBUG_TOOLS=ON,
`-DBR2_NO_GENERATED=ON`, 15 MB — generated/ C fully excluded)

## What the build is

`BR2_NO_GENERATED` makes `psxrecomp_add_game_runtime` take a
`GAME_CLEAN_BACKEND` path: `src/clean_backend.c` registers a
`PsxGameBackend` whose `dispatch_compiled` always returns 0, so every
unported text address falls through `clean_game_text_miss` into the
faithful dirty-RAM interpreter. `is_function_entry` serves the frozen
`k_psx_game_dispatch` key column (3253 entries) so precise-IRQ handoff
semantics are identical to the generated build. Clean ports
(`game/*.c` + `src/clean_table.c`) are unchanged and still run first via
`clean_try_dispatch`.

## Instrumentation (peer request)

- `g_dirty_ram_text_miss_dispatches` + per-PC `tm_hits`: dispatch-entry
  clean-text-miss counts (entry-side signal; misses internally chained
  callees).
- `g_dirty_ram_text_insns` + `g_dirty_ram_text_page_insns[512]`:
  per-RETIRED-insn counts for PCs inside
  `[g_text_image_lo, g_overlay_region_floor)`, plus a 4 KiB-page
  histogram — the true interp-volume signal, exposed as `text_insns` /
  `text_pages` in `dirty_ram_stats`.

## Results

| Path | Build | Result |
|---|---|---|
| fb_audit gameplay phases (attract→title→mode-menu→arcade entry/fight/post-arcade) | no-gen :4596 | all phases reached, `gen_fallback_full` n/a; state tuples identical to gen build (peer :4610) |
| Arcade fight sustain | no-gen :4596 | frames advanced ~114 fps, `insns_run` grew to 20 M |
| Options battle-type=4 latch | no-gen :4596 | `options_bt4_probe` 9b=4 via edge spam; TRIANGLE (0xefff) exits options, 9b preserved |
| Versus battle-type=4 FIGHT | no-gen :4596 | `gs=8 ph=8`, frame 38623+, ~114 fps, `insns_run`=32.6 M |
| **text_insns (game-text insns interpreted)** | no-gen :4596 | **0** across all of the above |

`text_insns=0` means every executed game-text instruction ran through a
clean port; the entire interpreter volume is BIOS/kernel low-RAM
(pad poll, trampolines, self-modifying stubs). In the generated build
`gen_fallback_full` was already 0 on every audited path — the generated
C was dead code on all exercised routes in BOTH builds.

## Extended surfaces (unlock-all + memcard, :4621)

- `br2.enhancement.unlock-all` enabled via `build-nogen/mods/state.toml`
  (local bundled manifest patched to a `game_id="*"` target — our disc
  rip's sha256 differs from the shipped manifest's). Verified live:
  `0x801C124C/1242/1228/1254` all read `0xFFFF`.
- `--memcard-dir /tmp/br2-memcard` active for card-present paths.
- Full versus round completed on no-gen (fight ~7k frames, round end,
  return to char-select): `text_insns` remained **0**.

## Residual unexercised surfaces (text_insns tripwire)

memcard save/load dialogs (`mc_slot_action` case-4 needs real card
flags), endings/results variants, boss stages, versus battle-types != 4,
2-player versus, unlocked bonus content (Gado/Shen Long movesets, custom
options pages, movies/pictures gallery). Peer lanes :4612 (sustain) /
:4613 (auto-relaunch) run the instrumented binary; any `text_insns>0`
localizes via `text_pages`.

## Launch note

The no-gen binary is cwd-sensitive: launch from `build-nogen/` (or pass
absolute `--game`/`--disc`); it exits silently if the game config's
relative `disc` path cannot resolve.
