# devin-aq — impact_fx_update (0x80138CEC) whole-function atomic port

Date: 2026-11-29. Scope: the 61 `8013xxxx` clean_cps.map rows
(`cps_801393b8` ×34, `cps_80139a0c` ×17, `cps_80139954` ×7,
`cps_80139834` ×2, `cps_80139d98` ×1) — mid-function continuations of
`impact_fx_update` @ `0x80138CEC` (function spans ~`0x80138CEC`–`0x80139E0B`,
next fn `impact_fx_emit_tick` @ `0x80139E0C`). Prior audits:
`proof/impact_fx_cluster_audit.md` (devin, all 61 rows load-bearing,
piecemeal unsafe), devin-t @ `0bde64dd`.

## Verdict: PORTABLE as one atomic body — implementing

The audit's "only a whole-function port can retire them" condition is met:
the function is a synchronous per-tick update (no cross-frame coroutine
suspend), all mutable state lives in `cpu->gpr[]`/guest RAM, and a complete
atomic transliteration of the whole function **already exists** in tree:

- `game/w3_e01.c` `impact_fx_type_alias` (fnmap `0x80139664`, flag-1 CPS)
  is a faithful CPS transliteration of generated
  `br2eu_psx_alias_body_80138CEC` — **108 blocks covering
  `0x80138D54`–`0x80139DE8`**, i.e. every block of the function *except*
  the two prologue/dispatch-head blocks. It already uses plain gotos for
  all intra-function edges and synchronous `ao_jal` for all calls.
- `game/recon_8013.c` `impact_fx_update_cps` holds the missing head:
  `block_80138CEC` (64-byte frame, s0–s5+ra saves, `s1=a0`, type read
  `lh(s1+100)`, `<19` guard) and `block_80138D34` (table-1 dispatch
  `jr $v0` @ `0x80120068`). Its other 47 blocks are duplicates of alias
  blocks and are discarded.

## Block / resume-PC inventory

Generated ground truth (union of `br2eu_func_80138CEC` 49 blk,
`br2eu_psx_alias_body_80138CEC` 108 blk, `br2eu_func_801393B8` 34,
`_80139834` 2, `_80139954` 7, `_80139A0C` 17, `_80139D98` 1):
**112 unique guest block addrs.**

Clean coverage after merge: recon-head 49 ∪ w3-alias 108 = **112 — exact
match, zero missing, zero extra** (`gen − clean = ∅`, `clean − gen = ∅`).

- Head-only blocks (not in alias): `0x80138CEC`, `0x80138D34` only.
- `0x801393B8` / `0x80139954` are generated block leaders in the *split*
  partition but mid-block instructions in the alias partition — no guest
  edge targets them as block starts; they exist only as CPS resume PCs.
- **All 61 clean_cps.map rows are generated block leaders** → every row
  addr has faithful generated `br2eu_func_*`/alias coverage for IRQ
  resume after retirement (same contract devin-ao used).

## Yield / handoff points (complete list)

Intra-function `cpu->pc = X; return` edges: **zero** in the alias body —
all are already gotos. The only `cpu->pc` exits in the merged function:

1. `block_80138D34` `jr $v0` (table-1 `0x80120068`, type<19): EXE-dumped
   targets = `{0x80138D54, 0x80138D74, 0x80138E44, 0x80138F18}` — all
   in-function. → `switch` with those cases + `default: cpu->pc = jt;
   return` (faithful yield for unexpected/patched table contents).
2. `block_80138F2C` `jr $v0` (table-2 `0x801200B8`, re-dispatch at
   `0x80138F18`): EXE-dumped targets (idx 0–18) =
   `{0x80139664, 0x80139A74, 0x80139620, 0x8013936C, 0x80138F48,
   0x80139160, 0x80139830, 0x80139560, 0x80139424, 0x80139DE8,
   0x80139504}` — the 15 alias entries. → same switch shape.
3. `block_80139DE8` epilogue `jr $ra` (`cpu->pc = ra; return`) — real
   function return, kept verbatim.

The union of both tables' targets == the 15 generated alias-entry addrs.
`psx_check_interrupts_at` resume PCs: 96 distinct in-function addrs, all
preserved at identical program points; IRQ bail longjmps out and resumes
via generated coverage (rows retired) — faithful per devin-ao contract.

Jals: 11 `ao_jal` sites — `0x801A482C` (task_slot_step), `0x8018D298` /
`0x8018D29C` (lut sin/cos family), `0x80139FD0` (impact_fx_spawn) — all
game-internal, none BIOS/kernel-boundary → synchronous `ao_jal` is the
correct faithful form (NOT the §4-unsafe reconstructed-CPS-frame pattern).
GTE (`psx_gte_stall`/`gte_execute`/`gte_read_data`/`gte_write_data`/
`gte_precision_store_word`/`psx_gte_read`) and muldiv
(`psx_muldiv_set`/`psx_muldiv_stall`/`psx_mult_latency_s` + inline
lo/hi) are already expressed in the alias body.

## Entry wiring

- `0x80138CEC` fnmap → `impact_fx_update` (battle.c C-ABI shim) →
  `impact_fx_update_cps()` — **direct C call, cpu->pc is stale** → must
  enter with explicit `entry = 0x80138CEC`, never `cpu->pc`.
- `0x80139664` fnmap → `impact_fx_type_alias` — flag-1 CPS dispatch,
  `cpu->pc == 0x80139664` guaranteed → `entry = cpu->pc`.
- Both are already in `CPS_CONTINUATION_PORTS` (flag 1) — correct and
  unchanged: flag-1 preserves tail `cpu->pc` yields and sets
  `cpu->pc = addr` on entry.

## Change set

1. `game/w3_e01.c`: `impact_fx_type_alias` → `static impact_fx_run(cpu,
   entry)` holding entry-switch (15 alias cases + `0x80138CEC`) + the 108
   alias blocks + transplanted `block_80138CEC`/`block_80138D34`; the two
   `jr $v0` sites become 15-case switches; epilogue `jr $ra` unchanged.
   Add public `impact_fx_type_alias()` (entry=`cpu->pc`) and
   `impact_fx_update_cps()` (entry=`0x80138CEC`) wrappers.
2. `game/recon_8013.c`: delete `impact_fx_update_cps` (superseded; its
   unique head blocks moved to w3_e01.c).
3. `game/clean_cps.map`: delete the 61 rows.
4. `python3 game/gen_clean_table.py` → regen `src/clean_table.c`
   (removes wrap_801393b8…wrap_80139d98 entries).
5. `game/cps_clean.c` untouched (auto-generated; the 5 cps_ fns become
   dead code — same as devin-ao's 266 retired rows).

## Verification

- Build: `cmake --build build -j8` clean (RelWithDebInfo).
- Runtime: `./build/BloodyRoar2_Recompiled --disc <br2-recomp cue>
  --debug-port 19923 --headless --game game_1pad.toml` +
  `arcade_fight_mash.py 19923`.
  - `*** FIGHT REACHED frame=6572 ***`, then continuous combat cycling
    (gs=8/9 fight phases, frame counter advancing ~4k frames/15 s wall,
    t=302 s+ at last sample) — far past the 120 s bar, no wedge, no
    frame stall, no crash.
  - `clean_stats` on :19923 shows the function's jal callee
    `0x801A482C` (task_slot_step) dispatching (n=567 and growing);
    `0x80138CEC` itself is a direct C call via the battle.c task-callback
    switch + fnmap, so it does not appear in dispatch stats — expected.
- Register-state audit: every guest register in `impact_fx_run` is a
  `cpu->gpr[]` macro (w3_e01.c:24-40) — no C-local caching across
  `psx_check_interrupts_at`, so IRQ service mid-body cannot go stale.
- Exit audit: exactly 3 `cpu->pc` writes in the merged body — two
  dispatch-table `default:` yields (faithful fallback into generated
  coverage) and the epilogue `jr $ra`. All intra-function edges are
  plain gotos; all 134 `psx_check_interrupts_at` sites keep their
  original resume PCs.

## Verdict

PORTED — all 61 clean_cps.map rows in the 0x8013 impact_fx band retired;
`impact_fx_update` @0x80138CEC is one atomic clean body in
`game/w3_e01.c` (`impact_fx_run`), reachable via `impact_fx_update_cps`
(0x80138CEC entry) and `impact_fx_type_alias` (alias-entry dispatch).
