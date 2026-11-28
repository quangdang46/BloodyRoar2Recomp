# Dead transliteration-body sweep — 1289 cps_/cpst_ + 27 game/ functions removed

Branch: `agent/devin-dead-cps` (pushed to `mine`).

## Method

For every `cps_*`/`cpst_*` function defined in `game/*.c` (1302 total, all in
`game/cps_clean.c` + `game/cd_irq_probe.c`), audited every channel that can
reach the symbol:

1. `game/clean_cps.map` data rows (RHS symbol) — the CPS continuation
   dispatch table consumed by `game/gen_clean_table.py`.
2. `game/fnmap.c` guest-addr→host-fn table (0 cps_/cpst_ entries).
3. `game/renames.map`.
4. Direct C call sites `name(` in `game/`, `src/`, `psxrecomp/` — comments
   stripped first (CPS bodies reference each other in `/* CPS jal -> X */`
   comments but actually dispatch via `cpu->pc = 0xADDR`, i.e. by address,
   not by symbol).
5. Bare-name references (function-pointer tables, `extern` decls) in all of
   the above plus `tools/*.py`, `game/*.map`.
6. `WRAP_OK_DELEGATE` / `CPS_CONTINUATION_PORTS` / `GENERATED_ONLY` sets in
   `game/gen_clean_table.py` — no dead name appears there.

A body is dead iff zero references on every channel. Dead bodies cannot be
reached at runtime: clean_table entries exist only for map/fnmap addrs, and
`cpu->pc = 0xADDR` continuations resolve through those same tables.

## Result — cps_/cpst_

- **1289 / 1302 dead**, deleted with their forward decls:
  `game/cps_clean.c` 65,519 → ~9k lines region removed (736 defs),
  `game/cd_irq_probe.c` (553 defs). Total **−217,296 / +9,254** lines.
- **13 kept live**:
  - map-referenced coroutine pieces: `cps_801393b8`, `cps_80139834`,
    `cps_80139954`, `cps_80139a0c`, `cps_80139d98`, `cpst_8019b308`,
    `cpst_8019d508` (clean_cps.map rows still route here);
  - `cpst_8018ef6c` — called directly by `game/gfx_emit_p08.c`;
  - `cpst_8018bc78`, `cpst_8018e8d0`, `cps_80138cec`, `cps_8017bad4`,
    `cpst_801906e8` — appear in clean_cps.map comments / tools/cps_to_recon.py
    (kept conservatively).
- `src/clean_table.c` needed **no regen** — it never referenced the removed
  symbols (verified: zero `uses: src/clean_table.c` for dead names).

## Result — general game/ dead functions (round 2)

Same audit generalized to all non-static `game/*.c` defs (8440 defs scanned
across game+src+psxrecomp). **27 dead functions removed** (commit 2 on the
branch): `vm_run`, `ev_step`, `gpu_rect`, `cd_reset_chain_a`,
`fighter_script_fsm_cps`, `reset_guest_cps`, `desc_f88_sel`, `act_*`/`ani_*`
accessor families in action_table.c/ani.c, `FUN_80194690`, w2_e01/w3_e03/
w3_e04/w3_e05/w3_e09/w5_e01 recon helpers. One orphaned
`__attribute__((weak))` block in bind.c removed (belonged to FUN_80194690;
had to be dropped or it attached to the following `static` constructor).

psxrecomp/runtime "dead" candidates were **excluded** — runtime internals
use registration/callback patterns outside this audit's confidence level
and are out of scope.

## Verification

- `cmake --build build -j8` clean (RelWithDebInfo), zero new warnings.
- Headless soak 1 (port 19910, cps-deletion build): versus_fight_mash,
  frames past 140k, no wedge.
- Headless soak 2 (port 19911, +27-fn build): frames advancing past 17k+.

## Notes for tree_map/progress regen

`tools/tree_map.py` todo-unit counts for `cps_clean.c`/`cd_irq_probe.c`/
`recon_8019.c` transliteration bodies should drop sharply — most counted
units were these dead bodies. `docs/project/*` regen left to merge owner.
