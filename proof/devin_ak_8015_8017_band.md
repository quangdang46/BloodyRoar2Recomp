# devin-ak — 0x8014–0x8017 clean_cps.map band audit

Scope: `clean_cps.map` rows in guest addresses `0x80140000`–`0x8017FFFF`
owned by `game/w3_e00.c`–`w3_e09.c`, `game/recon_8016.c`,
`game/recon_8017b.c`, `game/desc_leaf.c`, `game/game.c`.
268 rows audited. Out of scope (other agents): `0x8012–0x8013`, `0x8018`,
`0x8019–0x801B`.

## Decision framework

1. **RETIRE** — every row addr has faithful generated dispatch coverage
   (`br2eu_func_*` in `generated/SLES_017.22_dispatch.c`) and the map RHS is
   a CPS transliteration duplicate of that same generated body. Established
   precedent: devin-af `proof/cps_final_sweep_retire_1166.md`.
2. **PORT** — small self-contained cluster → readable clean C. Atomic
   ports keep `psx_check_interrupts_at` resume points so IRQ resume goes
   through the generated block at `resume_pc`.
3. **KEEP** — coroutine/IRQ-resume or unsafe cluster; documented below.

Coverage check: **268/268 row addrs have generated dispatch coverage**
(missing = 0), verified against `generated/SLES_017.22_dispatch.c` block
tables routing to `br2eu_func_*` bodies.

## PORT (2 clusters, `game/recon_8017b.c`)

| cluster | entry | rows | result |
|---|---|---|---|
| `desc_u16pair_dispatch` | `0x8017B8D4` | 19 | atomic port: jump-table (11 entries @`0x8012282C`) → C switch; all blocks plain labels/gotos with same `psx_check_interrupts_at` resume PCs; epilogue `v0=a2+6; pc=ra` |
| `desc_flagcond_store` | `0x8017E6B0` | 18 | atomic port: 14-block predicate/flag dispatcher → same resume-checked goto structure; store `a1+0x94=v1`; epilogue `v0=a2+2` |

Both were CPS transliterations whose clean bodies ended in
`cpu->pc = jt_target; return;` (CPS-continuation style). Rewritten as
ATOMIC ports per `recon_8015.c` memcard_dialog / `recon_80138.c`
precedent; `clean_cps.map` rows removed so dispatch reaches the clean body
as a flag-0 wrapper (safe: body never yields via `cpu->pc`).

Bug found and fixed during porting: inverted branch in `desc_u16pair_
dispatch` op9 (block `0x8017B9DC`) — the clamp predicate was inverted
(`cond` true ⇒ `v1≥4097` ⇒ branch to `0x8017BA30`, not `0x8017BA04`).

## KEEP (documented)

| cluster | owner | rows | reason |
|---|---|---|---|
| `cd_file_read_seq_cps` | `game/game.c` | 6 | Load-bearing CD coroutine poll loop. `game.c:994` documents: collapsing the spin starves CD deferred-interrupt delivery (`cd_ctx_restore→cd_chan_full_init→cd_intc_dispatch`). |
| `cd_chan_attr_issue_cps` | `game/game.c` | 6 | Same CD-coroutine family; BIOS/kernel-bound resume semantics (AGENTS §4 delegation rule). |
| plus ~19 singleton continuation/entry rows retained where the cluster body itself is the live port entry or flag-1 CPS continuation needed by dispatch (e.g. `battle_slot_draw` entry `0x80166A60`, `desc_f88` leaves) | mixed | ~19 | Verified against post-regeneration `clean_table.c`: remaining flag-1 entries are either kept map rows or `CPS_CONTINUATION_PORTS` resume pcs of the two new atomic ports and other live clean bodies. |

## RETIRE — 237 rows removed

Every removed row: (a) had generated `br2eu_func_*` coverage at its addr,
(b) map RHS was a CPS transliteration duplicate of that generated body —
no distinct clean port lost.

| cluster | rows retired | body file |
|---|---|---|
| `battle_slot_draw` | 52 | `recon_8016.c` (69 IRQ yield pts; generated covers all piece entries incl. `0x80166A60` entry which stays flag-1) |
| `ko_count_announce_cps` | 21 (+3 `_e03`) | `w3_e03.c` |
| `ev24_fx_spawn_alias` | 21 | `w3_e0x.c` |
| `confirm_bookkeeping_cps` | 20 | `w3_e0x.c` |
| `desc_u16pair_dispatch` | 19 | `recon_8017b.c` → PORTED atomic |
| `desc_flagcond_store` | 18 | `recon_8017b.c` → PORTED atomic |
| `confirm_code_entry_cps` | 14 | `w3_e02/w3_e05/w3_e06.c` |
| `confirm_code_tail_set` | 11 | same |
| `reset_guest_cps` | 10 | `w3_e08/w3_e09.c` |
| `mc_op_result_poll_alt` | 9 | `w3_e08.c` |
| `ptab_ptr_case_set` | 6 | `w3_e0x.c` |
| `page_table_ptr_set_sel` | 5 | `w3_e0x.c` |
| `mc_file_cmd_stable_poll_alt` | 4 | `w3_e0x.c` |
| `desc_f88_sel` | 3 | `desc_leaf.c` |
| `mc_slot_action_case0` | 1 | `w3_e08.c` |
| `battle_config_eval_b0` | 1 | `w3_e0x.c` |
| `post_battle_dispatch_sel` | 1 | `w3_e0x.c` |
| + `w3_e04`/`w3_e05`/`w3_e08` piece entries and `desc_leaf` singleton leaves | remainder | as owned |

Retired clean bodies in `w3_e01`–`w3_e09`, `recon_8016.c`, `desc_leaf.c`
remain compiled but are shadowed: dispatch for those addrs now falls to
the generated block table (faithful, `psx_check_interrupts_at` at every
block boundary — strictly safer for IRQ-resume than the transliterations).
Cycle charging changes from clean-body cost to generated-block cost;
same precedent as devin-af's 1166-row retire.

## Regeneration

`python3 game/gen_clean_table.py` → `src/clean_table.c`:
**3367 wrappers, 34 skipped (all self-delegate)** (down from prior count).

## Build + runtime verification

- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` — clean (one fix round: missing
  `block_*` labels in `desc_flagcond_store` port; no warnings in
  `recon_8017b.c`).
- Runtime: `./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 -
  Bringer of the New Age (Europe).cue" --debug-port 19897 --headless
  --game game_1pad.toml` + `python3 tools/arcade_fight_mash.py 19897`:
  - `FIGHT REACHED frame=2364 sig=(0,3)`
  - sustained `LEFT FIGHT` through `t=127` (`fr=25124`, `gs=9 ph=0`)
    — well past the 120 s requirement; arcade battle cycle healthy.
- Port 19897 chosen to avoid other agents' live instances (19893–96).
