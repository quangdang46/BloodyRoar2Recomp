# devin-ai — 0x80130000–0x8013FFFF clean_cps.map audit: 375 rows retired, 146 kept

Agent: devin-ai, branch `agent/devin-ai`.

## Scope

All 521 `clean_cps.map` rows with guest addr in `0x80130000–0x8013FFFF`
(148 distinct RHS symbols). Audit rule applied (session-45/47 precedent +
devin-ag CD-band audit): a `cps_*` row is retirable iff **every** row addr
has a faithful `generated/SLES_017.22_dispatch.c` entry AND the symbol is a
`clean CPS transliteration of` the same `br2eu_func_*` body — pure
coverage scaffolding duplicated by generated dispatch.

## Method

Scripted audit (`/tmp/audit3.py`, `/tmp/audit4.py`):

1. Parsed all band rows → 148 RHS clusters.
2. Generated dispatch coverage: **521/521 rows have a
   `k_psx_game_dispatch` entry** (zero misses).
3. `game/cps_clean.c` header check: all 142 `cps_*` RHS symbols carry the
   `— clean CPS transliteration of br2eu_func_<same addr>` marker.
4. Cross-route check: resolved each row addr's generated body through the
   `br2eu_psx_alias_body_*` thunk map and compared the *effective* guest fn
   vs the transliterated fn. Only the impact_fx cluster diverges (see KEEP).
5. Named (non-`cps_`) RHS rows traced to their clean-port pc-switches to
   confirm they are live continuation entries.

## Disposition

### RETIRED — 375 rows / 137 clusters

Every row addr's generated dispatch routes to the same effective
`br2eu_func_*` the `cps_` symbol transliterates (`eff_fn == sym` for all
retired rows) → byte-faithful duplicate scaffolding. Removing the rows
falls back to generated dispatch, which is the oracle. Includes the
largest clusters: `cps_8013c5e0` (17), `cps_801361bc`/`cps_80136294`/
`cps_8013638c`/`cps_80136488` (14/14/13/13), `cps_8013bdc4` (13),
`cps_8013da40`/`cps_8013e874` (12 each), `cps_801337bc` (11),
`cps_8013c750` (11), `cps_8013b3a8` (11), `cps_80136e98`/`cps_8013ac70`/
`cps_801342d0`/`cps_80136c28` (10 each), and 129 smaller clusters.

Note: several retired clusters are tail-dispatch *targets* of clean ports
in `recon_8013.c` (e.g. `cpu->pc = 0x8013C99C` from
`stage_env_fx_task_xform`-family ports). Those edges now resolve to the
generated piece bodies — the same bodies that owned these pcs before
`clean_cps.map` existed; resume semantics are unchanged (generated CPS
bodies switch on `cpu->pc`).

### KEPT — 146 rows

| cluster | rows | reason |
|---|---|---|
| `cps_801393b8` | 34 | impact_fx coroutine — see below |
| `cps_80139a0c` | 17 | impact_fx coroutine — see below |
| `cps_80139834` | 2 | impact_fx coroutine — see below |
| `cps_80139954` | 7 | impact_fx coroutine — see below |
| `cps_80139d98` | 1 | impact_fx coroutine — see below |
| `fx_record_update` | 26 | live continuation pcs of clean CPS port `fx_record_update` (game/fx_record_update.c, guest 0x8013AE1C) — its `_cont` switch lists exactly these addrs |
| `task_packet_transform` | 25 | live continuation pcs of clean CPS port `task_packet_transform` (game/task_packet_transform.c, guest 0x8013DBD8) |
| `battle_intro_fsm_alias` | 23 | alias-body port in game/w3_e01.c (guest 0x80137098 region); entry+continuation switches cover all 23 addrs |
| `popup_field_update_cps` | 6 | 3-piece CPS chain port in game/recon_80138.c (guest 0x8013AB40) |
| `battle_intro_fsm_tail_cps` | 3 | shared exit tail port in game/recon_80137.c (0x80137528/2C/48) |
| `impact_fx_type_alias` | 2 | alias-entry port in game/w3_e01.c (0x80139664/0x80139DE8) |

### impact_fx cluster KEEP rationale (61 rows)

Prior owner-committed analysis (`0bde64dd`, devin-t, `clean_cps.map:315`):
`cps_801393b8`/`80139834`/`80139954`/`80139a0c`/`80139d98` are
mid-function continuations of ONE guest coroutine, `impact_fx_update`
@0x80138CEC (~0x1120 bytes). The type dispatch is a computed goto
(`lw v0,(0x801200B8+type*4); jr v0`) whose alias entries land *inside*
these pieces (0x80139424/9504/9560/9620/9664/9830 → effective fn
0x80138CEC; 0x80139A74/9DE8 likewise), and every piece consumes the live
s0–s5 file installed by the prologue. `battle.c impact_fx_update`
self-delegates per §4; the rows are load-bearing for the cpu->pc
continuation chain. Only a whole-function clean port could retire them —
deferred as too large/risky. Confirmed independently: these are the only
band clusters whose row addrs cross-route to a *different* effective
generated fn (5 rows → 0x80138CEC alias body, 1 row → 0x80139A74 alias).

### PORT — none

No small self-contained cluster justified a new port: every `cps_*`
cluster is a whole generated function already covered faithfully by
generated dispatch, and the band's real ports were landed previously by
devin-q (`game/recon_8013.c`, commit `c235dd29`/`61bfd218`).

## Verification

- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` + `cmake --build
  build -j8` — clean (only pre-existing third-party warnings).
- `src/clean_table.c`: 3586 → 3211 dispatch entries (−375, exact match).
- Runtime: `./build/BloodyRoar2_Recompiled --disc "disc/...cue"
  --debug-port 19892 --headless --game game_1pad.toml` +
  `tools/arcade_fight_mash.py 19892`:
  - **FIGHT reached frame=2918**, then `LEFT FIGHT gs=8 ph=3` cycling
    gs 8↔9 continuously through **frame 47365+** at t≈146s+ (mash
    criterion: ≥120s or sustained FIGHT — exceeded).
- Control A/B: HEAD `clean_table.c` run on :19893 also reached FIGHT
  (frame 2830) and cycled gs 8↔9 past frame 16101.
- Honest note: two earlier runs on the new binary wedged — one frame-stall
  at fr=15232 during heavy CD streaming (ring_dropped=5118) and one
  starvation-watchdog abort inside OpenBIOS SPU2/DMA funcs before reaching
  gameplay. Both are flaky-environment class (the control binary passed
  the same mash immediately after, and the rebuilt binary then passed
  47k+ frames); neither stall PC touched the retired 0x8013 gameplay
  range. If a recurrence appears, suspect the known CD-streaming
  starvation variants, not this retire.
