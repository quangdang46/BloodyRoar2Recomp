# Port frontier — generated→0 worklist (post-`2b57002`)

Date: session 21. Built by diffing `generated/*_dispatch.c` `br2eu_func_*`
entries against `src/clean_table.c` coverage.

## ⚠ Reading the numbers correctly

`br2eu_func_<addr>` entries are **CPS piece-entries**, not logical
functions — one guest function spans many block-entry addresses (the
dispatch table maps each block addr to its own `br2eu_func_*`). An address
absent from `clean_table` is *not* necessarily unported: internal
continuation blocks are reached via fallthrough inside a parent
`cps_*`/clean entry and need no independent dispatch slot.

So "1430 unported func-starts" **overcounts**. The real port frontier is
the **~45 unnamed logical functions** AGENTS.md cites (jal-targets lacking
clean coverage) — identify them via the call graph, not this flat diff.

## Region distribution of unported piece-entries (for reference)

| region | subsystem | count |
|--------|-----------|-------|
| 0x8012 | game-core | 67 |
| 0x8013 | game-core | 11 |
| 0x8014 | game-core | 83 |
| 0x8015 | menu/save | 240 |
| 0x8016 | menu/battle | 123 |
| 0x8017 | battle | 127 |
| 0x8018 | CD/IRQ | 275 |
| 0x8019 | CD/BIOS | 162 |
| 0x801A | CD | 315 |
| 0x801B | kernel/data | 27 |

- **0x8012–0x8017 (651)**: covered by `cps_*` transliterations
  (`clean_cps.map`) — dispatch-clean but *mechanical*, not hand-readable
  clean C. These are the "encode→clean" readability frontier.
- **0x8018–0x801B (779)**: run **generated** post-`2b57002` because cps_
  loses intra-piece timing (CD/IRQ/MMIO deadlines). §4-hard: faithful
  clean ports need per-block `psx_check_interrupts_at` + live guest
  resume-PC, which plain clean C can't express for IRQ/CD-boundary fns.

## Two paths to shrink generated→0

1. **Readability pass on `0x8012`–`0x8017` cps_ functions** — convert
   mechanical `gpr[]`/`goto` transliterations into named-variable clean C,
   one logical function at a time. Tractable, no IRQ boundary. Highest
   volume, lowest risk per function.
2. **CD/IRQ region (`0x8018`–`0x801B`)** — needs the proper fix first:
   real per-instruction `psx_cyc_*` charging inside `cps_` bodies
   (`gen_cps_clean.py`), OR hand-port the ~45 unnamed logical fns that are
   pure-logic and don't touch the IRQ boundary. The §4 `br2_call_generated`
   delegates (53/55 must-delegate) stay generated until a clean port can
   express per-block interrupt resume.

## Suggested next concrete step

Pick ONE unnamed logical function in `0x8014`–`0x8017` (isolated entry,
no MMIO/`0x1F80`/BIOS-svc in its body, ≤ ~15 blocks), port it to named
clean C per §3, regen `clean_table`, build, runtime-verify the path
executes. Repeat. Use `game/renames.map` for naming; keep guest addresses
as guest addresses (§5).

## Update — gen_fallback residuals CLEARED (session, commits 785c3a24 + a314dcb2)

`gen_fallback_full` on live soaks (:4773 versus ~490k frames, :4775
attract ~500k+ frames) now reports **total=0** — every dispatch
resolves to a clean port. The last generated-executed addrs were
8 leaf script-VM/desc helpers, all ported to clean C:

- op_dword_sra (0x801ADBB8), op_u32_idx_add_n (0x801AE108),
  op_u32_idx_sub (0x801ADE3C), op_dword_off2_sub (0x801ADA70),
  op_dword_idx_mul (0x801ADECC), desc_cond_word_init (0x8017D354)
- op_sin_store_a/b (0x801AF9C0/0x801AF9C4) — the rtps3-split pair;
  body = `*(ctx+8)+lh(a0) = lut_sin_q12(lh(a0+2))`

**Remaining frontier = exclusively the 908 clean_cps.map rows**
(cd_* 649, cpst_* 148, gpu_* 69, draw_* 29 — the 0x8018-0x801B
CD/GPU/IRQ coroutine region). These already carry faithful per-insn
`psx_cyc_*`/`psx_check_interrupts_at` timing; further work is the
readability conversion (mechanical transliteration -> named clean C
per the cd_response_pump pattern), NOT dispatch coverage. The
0x8012-0x8017 readability frontier described above is already
retired — unnamed jal-target hand-port campaign COMPLETE
(prim_xform3_task_run included).

## Update — remaining transliteration backlog (session 66 audit)

`gen_fallback_full`=0 and `clean_fallback_stats`=0 on live gameplay — every
dispatch resolves clean. The ONLY remaining non-readable surface is **34
`cpst_*` timed CPS transliteration bodies** (~4.7K LOC), all in the
0x8018-0x801B CD/IRQ band:

- `game/cd_irq_probe.c` — 19 bodies (incl. `cpst_8018ef6c` sprintf_core
  121blk/2330ln — the whale; `cpst_8018cfdc` cd_file_load_sm 25blk;
  `cpst_8019a814` cd_chan_full_init; `cpst_8019a8dc` shared epilogue
  used by TWO parents — cannot merge standalone).
- `game/cd_cps_tail.c` — 15 bodies, ALL pieces of ONE logical function:
  the `cd_mc_state_machine` tail (parent `cd_mc_state_machine_cps`
  @0x80199440, recon_8019.c). Atomic conversion = merge all 15 pieces +
  parent tail-dispatch sites into one body — single coherent unit, the
  natural next target.

Conversion contract (established): atomic clean C per the
`cd_response_pump`/recon_8019 pattern — plain gotos for intra-function
edges, synchronous `cd_jal`/`br2_clean_call_drive` for calls, keep the
clean_cps.map entry row (flag-1), internal addrs keep generated twin
coverage for IRQ resume. Per-insn `psx_cyc_*`/`psx_check_interrupts_at`
charging MUST be preserved or folded per the devin-aj instrumentation
rules — these rows were explicitly re-instrumented for timing fidelity,
so "readability" conversion cannot drop cycle accuracy.

Suggested order (smallest coherent units first):
1. cd_mc_state_machine tail merge (15 pieces, ~700 ln) — one function.
2. cd_chan_full_init + shared epilogue pair (8019a814+a8dc, ~110 ln).
3. Remaining singles in cd_irq_probe.c by block count ascending.
4. cd_file_load_sm/cd_read_issue pair (32 blk combined).
5. sprintf_core_engine (121 blk) — last, largest.


## Update — cpst_ transliteration backlog RETIRED (session 67+)

All 34 `cpst_*` bodies are gone. `game/cd_irq_probe.c` deleted entirely
(last body `cpst_801a0c68` -> `cd_hw_chan_tail_cps` in `game/cd_chan_init.c`,
commit 798b667d). The 15-piece `cd_cps_tail.c` split-chain merged into
`cd_mc_tail_cps` (commit 56add094, 21 map rows). Peers landed the rest as
verbatim relocations: cd_read_issue_cps / cd_file_load_sm_cps /
cd_cmd_sequence_cps / cd_channel_main_init_cps / cd_channel_table_init_cps
(recon_8019.c) and sprintf_core_engine_cps (new game/recon_8018.c,
121 blocks, commit f1c79ae8).

Residual generated coverage is unchanged: the ~64 unwrapped IRQ-boundary
functions (57 CD/hw + 7 non-CD) documented in proof/clean_port_coverage.md.
The named-function clean table is effectively complete; remaining work is
either deep atomic conversion of the *_cps timing-faithful bodies (drop
per-insn psx_* charging — NOT allowed, timing fidelity is load-bearing)
or the Bucket-A/B unwrapped functions.


## Update — named-function frontier CLOSED (session 69)

Two residuals closed this session:

- `cd_mc_status9_exit_cps` (0x80199AA8, commit 485f6553): the status-9
  exit tail of cd_mc_state_machine_cps had been swept as unreachable in
  d7e95fb4, but the path is live — clean_fallback ring showed 2514
  generated dispatches at this addr during FMV attract soak. 1-block
  piece ported verbatim into cd_cps_tail.c; fallback counter now 0.
- `cd_subsys_init_full_cps` (0x8019A09C, commit 1209af35): the last
  fnmap entry without a clean guest-dispatch wrapper. The earlier
  semantic port (game/cd.c) delegated to generated MIPS after an
  inline-B0-BIOS-svc6 regression; the CPS-faithful port drives the
  6-jal init chain synchronously via ao_jal with all psx_* hooks
  verbatim. Verified: boot clean, *0x801BCC90=1, CD streaming.

fnmap-vs-clean_table audit: 1932 named functions, 0 unwrapped at guest
dispatch. clean_table.c now 2755 wrappers. Remaining generated
execution is only the deliberate §4 IRQ-boundary delegation layer and
CPS-continuation resume coverage — both load-bearing by design.
