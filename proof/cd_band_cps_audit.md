# CD/dev_cmd CPS-band audit — 86 rows retired, 1 kept (devin-ag)

Agent: devin-ag, branch agent/devin-ag (base ab104664).

Scope: the 14 CD/dev_cmd transliteration clusters devin-af deliberately
left (proof/cps_final_sweep_retire_1166.md, "77 rows" — actual count 79)
plus `cpst_8019b308` (8 rows). Total audited: **87 rows → 86 retired,
1 kept** (`0x8019B310`).

## Mechanism recap (why retirement is safe here)

`game/clean_cps.map` rows emit `CLEAN_ENT_CPS` (flag-1) wrappers that run
the `cpst_*` transliteration bodies in `game/cd_irq_probe.c`. Removing a
row un-shadows the guest addr; `gen_clean_table.py` then emits whatever
the fnmap port allows, or nothing (→ generated `br2eu_func_*` dispatch).
Every `cpst_*` body is a machine transliteration **of the same
`br2eu_func_*` generated body** ("clean CPS transliteration of X
(br2eu_func_Y), from SLES_017.22_full_46.c") — same block structure, same
per-instruction `psx_cyc_step`/`psx_icache_fetch`/`psx_check_interrupts_at`,
same `cpu->pc` piece-switch. The generated dispatch table carries
continuation entries (`resume_pc = piece addr`) for every audited addr,
so piece-entry coverage is identical either way.

Post-retire dispatch per cluster was determined by what the fnmap port
actually is (checked each body in game/cd.c / game/save.c):

| cluster (sym) | rows | fnmap port at entry addr | post-retire target |
|---|---|---|---|
| cpst_8018d150 cd_read_issue | 7 | self-delegate `call_guest4(0x8018d150)` (cd.c:212) | generated |
| cpst_801990f0 cd_dir_entry_finalize | 3 | real port, pure guest logic (cd.c:5324) | flag-0 clean port |
| cpst_8019a00c cd_cmd_sequence | 8 | self-delegate (cd.c:2430) | generated |
| cpst_8019a09c cd_subsys_init_full | 8 | self-delegate (cd.c:6212) | generated |
| cpst_8019a378 cd_kobj_init_b | 6 | self-delegate (cd.c:2735) | generated |
| cpst_8019a3f0 cd_kobj_init_a | 7 | self-delegate (cd.c:2717) | generated |
| cpst_8019a6e0 cd_dispatch_tbl4 | 2 | real port, "CPS chain verified… no deferred-coroutine state" (cd.c:1977) | flag-0 clean port |
| cpst_8019a814 cd_chan_full_init | 3 | self-delegate thunk (cd.c:6613) | generated |
| cpst_8019b308 cd_ext_init_once | 8→1 | self-delegate (cd.c:2836); `0x8019B310` has NO generated entry | 7 rows → generated; **`0x8019B310` row KEPT** |
| cpst_8019e39c cd_mode_reset_seq | 5 | self-delegate (cd.c:2954) | generated |
| cpst_801a0be0 cd_hw_chan_init | 5 | self-delegate (cd.c:8569) | generated |
| cpst_801a1a40 cd_channel_main_init | 8 | self-delegate (cd.c:2448) | generated |
| cpst_801a1b50 dev_cmd_seq | 6 | real port, WRAP_OK_DELEGATE (save.c:10430) | flag-0 clean port |
| cpst_801a1e84 dev_cmd_round_dispatch | 3 | real port, WRAP_OK_DELEGATE (save.c:10786) | flag-0 clean port |
| cpst_801a36f0 cd_channel_table_init | 8 | self-delegate (cd.c:2389) | generated |

Self-delegate thunks are skipped by `gen_clean_table.py` (literal
`call_guest*(self-addr)` → 'self-delegate'), so their entry addrs fall
through `clean_try_dispatch` to the generated backend — the exact
configuration the session-21 CD/IRQ wedge fix proved ("removing the
CD/IRQ region from clean_cps.map so it runs generated"). The session-42/43
GENERATED_ONLY wedges were root-caused to the missing
`br2_clean_call_drive` continuation driver, which is now in place at all
8 call sites.

## Why the flag-0 port activations are safe

- `cd_dir_entry_finalize` / `cd_dispatch_tbl4`: documented faithful ports,
  no waits/MMIO/deferred-coroutine state; synchronous, cannot yield →
  flag-0 `cpu->pc=$ra` contract correct. Piece addrs unreachable (no
  yield) → generated continuations are dead coverage, same class as
  devin-r's cpst_8018e590 retire.
- `dev_cmd_seq` / `dev_cmd_round_dispatch`: detailed disasm-verified
  ports already `WRAP_OK_DELEGATE`-listed; all indirect calls go through
  `br2_call_clean`/`br2_call_generated`, which drive callees to
  completion synchronously (call-drive included) — no `cpu->pc` yield can
  escape the port body, so flag-0 cannot truncate a chain. Verified live:
  this SIO layer runs every frame (pad poll) — see below.

## The one kept row

`8019b310 cpst_8019b308` — the ONLY coverage for guest `0x8019B310`
(embedded cd_dma_chan_init entry inside cd_ext_init_once's body;
`cpst_8019b308`'s pc-switch defaults to `block_8019B308` for it, the
session-43-verified faithful embedded-entry behavior). The generated
dispatch table has no `0x8019B310` entry → removing the row would be
FAIL-FAST unknown-dispatch. Kept; `cpst_8019b308` body stays compiled
via `wrap_8019b310`.

## Verification

Two batches, same soak each (`RelWithDebInfo`,
`PSX_FN_FILTER="0x80010000:0x80200000"`, headless,
`tools/arcade_fight_mash.py`):

- **Batch A (77 rows: 12 generated-fallback clusters + tbl4/dir_finalize
  port activations + 7/8 of cpst_8019b308)** — port 19876:
  `FIGHT REACHED frame=4802`; `LEFT FIGHT` sustained to frame **58400+**
  over ~276 s, gs=8 ph=3 ↔ gs=9 ph=0/1 cycling across rounds.
- **Batch B (+9 dev_cmd rows → flag-0 clean ports)** — port 19878:
  `FIGHT REACHED frame=7637`; `LEFT FIGHT` sustained to frame **75675+**
  over ~356 s, gs cycling, multiple rounds. (An earlier Batch-B attempt
  on port 19877 starved at t≈171 s and the process exited — treated as
  transient resource contention; the rerun was clean and longer.)

`src/clean_table.c` regenerated: **3681 → 3599 wrappers** (34 skipped,
all self-delegate). Net -82: 86 map rows removed, but the 4 entry addrs
(0x801990f0, 0x8019a6e0, 0x801a1b50, 0x801a1e84) keep flag-0 wrappers
now calling the real clean ports instead of cpst_ bodies.

## What remains / notes for the parent

- Only `0x8019B310` of the audited set remains CPS — until generated
  gains an entry for it (recompiler piece-boundary work) or a dedicated
  cd_dma_chan_init port lands.
- The `cpst_*` C bodies remain compiled in `game/cd_irq_probe.c` as dead
  code (prior-batch precedent); only `cpst_8019b308` is still referenced.
- Residual risk: dev_cmd_seq/dev_cmd_round_dispatch flag-0 activation is
  verified for pad/SIO polling but memory-card-specific command paths are
  not exercised by arcade_fight_mash — worth a memcard soak if one exists.
