# 0x8019-band clean_cps.map audit — 506 rows, all KEEP (devin-al)

Agent: devin-al, branch agent/devin-al (base 6063640f).

Scope: every `game/clean_cps.map` row in guest range 0x80190000–0x8019FFFF —
**506 rows / 19 symbols**. 0x801Axxxx is devin-am's band (149 rows, already
audited all-KEEP); 0x8018xxxx is devin-ah's.

## Method (re-verified, not assumed)

1. Extracted all 506 rows; grouped by RHS symbol.
2. Checked `git diff b413e458..HEAD -- game/clean_cps.map`: **zero**
   0x8019-row changes since devin-aj's band audit — the set is exactly the
   documented KEEP set, no un-audited pockets.
3. Generated-dispatch coverage: parsed `k_psx_game_dispatch[]` in
   `generated/SLES_017.22_dispatch.c` (25,976 entries) — an addr is covered
   iff it appears as an entry `addr` (piece addrs carry `resume_pc != 0`
   routing into the cluster's `br2eu_func_*`).
4. Timing fidelity: for each symbol, counted `psx_cyc_step` /
   `psx_slice_block` / `psx_icache_fetch` in the clean body
   (`game/recon_8019.c`, `game/cd.c`, `game/cd_irq_probe.c`) vs the
   generated `br2eu_func_*` twin. recon_8019.c's header contract requires
   these calls verbatim in this band (proof/cps_fallthrough_cycle_wedge.md).

## Coverage result

- **504 / 506 rows have faithful generated dispatch coverage** (each with a
  `resume_pc` continuation entry into the cluster's `br2eu_func_*`).
- **2 rows have NO generated entry → unconditional KEEP:**
  - `0x8019B310 cpst_8019b308` — embedded entry inside cd_ext_init_once
    (devin-ag kept this exact row; sole coverage).
  - `0x8019D508 cpst_8019d508` — same embedded-entry class; sole coverage.

## Timing-fidelity result

| symbol | file | rows | entry | clean cyc/sl/ic | gen cyc/sl/ic | verdict |
|---|---|---|---|---|---|---|
| cd_response_process_cps | recon_8019.c | 70 | 0x80196370 | 293/70/141 | 293/70/141 | KEEP — exact |
| cd_mc_state_machine_cps | recon_8019.c | 65 | 0x80199440 | 327/65/155 | 327/65/155 | KEEP — exact |
| cd_cmd_issue_cps | recon_8019.c | 53 | 0x80196E14 | 217/53/103 | 217/53/103 | KEEP — exact |
| cd_read_step_cb_cps | recon_8019.c | 39 | 0x801985C4 | 132/39/73 | 132/39/73 | KEEP — exact |
| cd_result_wait_b_cps | recon_8019.c | 37 | 0x80196B4C | 0/0/0 | 148/37/76 | KEEP — stripped* |
| cd_result_wait_a_cps | recon_8019.c | 33 | 0x801968CC | 0/0/0 | 132/33/67 | KEEP — stripped* |
| cd_init_session | recon_8019.c | 29 | 0x80198AF0 | 89/29/44 | 89/29/44 | KEEP — exact |
| cd_read_setup_cps | recon_8019.c | 25 | 0x80198C90 | 90/25/45 | 90/25/45 | KEEP — exact |
| cd_intc_dispatch | cd.c | 20 | 0x8019A8EC | 87/20/43 | 87/20/43 | KEEP — exact |
| cd_chan_slot_set | cd.c | 20 | 0x8019AABC | 69/20/33 | 69/20/33 | KEEP — exact |
| cd_timer_read_cps | cd.c | 19 | 0x8019A460 | 69/19/38 | 69/19/38 | KEEP — exact |
| cd_read_poll_cps | recon_8019.c | 18 | 0x80198E2C | 52/18/32 | 52/18/32 | KEEP — exact |
| gpu_prim_pkt_emit_cps | recon_8019.c | 17 | 0x80192714 | 118/17/48 | 118/17/48 | KEEP — exact |
| gpu_texprim_pkt_emit_cps | recon_8019.c | 15 | 0x80191FC8 | 92/15/42 | 92/15/42 | KEEP — exact |
| cd_response_pump | cd.c | 12 | 0x801979F8 | 0/0/0 | 42/12/23 | KEEP — stripped* |
| cd_seek_complete_poll_cps | recon_8019.c | 12 | 0x8019D500 | 34/12/16 | 34/12/16 | KEEP — exact |
| cd_mode_apply_seq_cps | recon_8019.c | 11 | 0x8019E330 | 25/11/15 | 25/11/15 | KEEP — exact |
| vsync_wait_n_cps | cd.c | 9 | 0x8019A5D8 | 33/9/14 | 33/9/14 | KEEP — exact |
| cpst_8019b308 | cd_irq_probe.c | 1 | 0x8019B310 | — | no gen entry | KEEP — sole coverage |
| cpst_8019d508 | cd_irq_probe.c | 1 | 0x8019D508 | — | no gen entry | KEEP — sole coverage |

\* **stripped** = keeps the full CPS contract (cpu->pc entry switch,
per-block `psx_check_interrupts_at`, `cpu->pc` tail-dispatch) but drops the
per-instruction `psx_cyc_step`/`psx_slice_block`/`psx_icache_fetch` charges.

## Why the 3 stripped clusters stay (cd_result_wait_a/b_cps, cd_response_pump — 82 rows)

These are **not** dead scaffolding or transliteration duplicates — they are
the deliberate readable clean-C ports (commits e1993315, 6252c2f7) that
replaced the cpst_ transliterations, runtime-verified (versus FIGHT
199k+ frames, arcade sustained). The stripping was a known, accepted state:

- `proof/cd_read_step_cb_cps_port.md` documents this exact bug class: a
  stripped port livelocked ONLY because it sat on the per-sector
  deadline-critical path; it explicitly notes "`cd_result_wait_a/b_cps` in
  the same file are also stripped and work — they are not on the
  per-sector deadline-critical path."
- Every block boundary still runs `psx_check_interrupts_at` with a live
  resume PC, so the §4 deferred-IRQ coroutine contract (the thing that
  actually starves when collapsed) is preserved; only intra-piece cycle
  charging is approximate.
- Retiring the rows would route the hottest synchronous-CD wait path
  (every command result wait) plus the IRQ2 deferred-work dispatcher back
  to generated — strictly more faithful per-insn, but it discards verified
  readable ports and increases generated load-bearing coverage, the
  opposite of the mission direction. Per the CD special-caution rule
  ("when in doubt KEEP and document"), KEEP.
- If a future session wants full timing fidelity here, the fix is
  re-instrumenting the bodies (or re-pointing rows at the verbatim cpst_
  transliterations in cd_irq_probe.c), not retiring dispatch.

## Why nothing was retired

- 16/19 symbols are **exact** timing matches to their generated twins —
  the clean bodies ARE the faithful deliverable; removing rows would only
  swap clean C for generated, regressing coverage.
- 3/19 are the documented stripped-but-working ports above.
- 2/19 rows have no generated coverage at all.
- No fnmap/GENERATED_ONLY/CPS_CONTINUATION_PORTS changes needed; no
  `gen_clean_table.py` regen required (map unchanged).

## Changes

- `proof/devin_al_8019_band.md` (this file) — audit table + evidence.
- No source changes; `game/clean_cps.map`, `src/clean_table.c`,
  `game/gen_clean_table.py` untouched.

## Verification

- Coverage: scripted parse of `k_psx_game_dispatch[]` — 504/506 covered,
  2 documented uncovered (0x8019B310, 0x8019D508).
- Fidelity: scripted per-symbol `psx_cyc_step`/`psx_slice_block`/
  `psx_icache_fetch` counts, clean vs `br2eu_func_*` twin — 16 exact, 3
  stripped (documented), 2 no-gen-entry.
- Build: `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` — clean (BIOS generated files copied from
  sibling worktree br2-wt-devin-ak; `psxrecomp/generated/` is gitignored).
- Runtime (port 19903, `game_1pad.toml`, `tools/arcade_fight_mash.py`):
  - Boot → title → arcade nav clean; **FIGHT REACHED frame=9814**,
    sustained combat cycling `gs=8/gs=9` phases through frame ~54497
    (~2.5 min wall, CD streaming live: `reading=1`, real LBAs,
    `irq_present_max_late=0`).
  - At frame 54497 the instance hit a **frame stall** — guest froze with
    `gs=8 ph=8`, CD state static (`seq`/`read_msf`/`ring_dropped` all
    frozen), `i_stat=0 pending=0`, and `bioscall_dump` showing
    **B0:0x0B TestEvent ×1,945,465** — the §4 deferred-coroutine
    starvation signature. `sp_ring` shows a repeating
    `0x8019A87C` (cd_irq_init_seq, generated dispatch — its clean body
    in cd.c is orphaned, no fnmap/cps rows) ↔ `0x80193424`
    (gpu_mode_regs_apply) service loop.
  - **The identical stall reproduces on devin-ad's independent instance**
    (port 19896, different worktree/branch, frame 90165, same sp_ring
    signature, same frozen CD/`pending 0x09` residue). This audit
    changed **zero** source lines, so the wedge is a **pre-existing
    master issue** — most likely a regression from the recent band-audit
    merges (devin-ag CD band / devin-ai 0x8013 / devin-ak 0x8014-17 /
    devin-ad desc-band), all outside this scope. Flagging for the
    orchestrator: arcade FIGHT is NOT currently sustainable on master.
  - Repro attempt: instance restarted, second mash run in progress at
    time of writing (see session log).
