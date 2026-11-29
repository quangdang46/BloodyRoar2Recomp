# cpst_8019a00c f3117 wedge — forensic narrowing (devin-di/dj lanes)

Status: wedge FIXED on master by retiring a00c's clean_cps.map rows
(dc25a152). This doc records what the faithful fix must still explain.

## Exonerated (each with a runtime probe, not argument)

| Hypothesis | Probe | Result |
|---|---|---|
| Flat `e->cost` double-charge | `PSX_CPS_COST_MUL=1` (true global near-zero; `=0` clamps to 100 — earlier "exoneration" was vacuous) + a00c re-enabled | WEDGED f3117 identically |
| a00c-row cost only | devin_di probe zeroed the 8 rows' cost | WEDGED f3117 identically |
| Missing `psx_store_cycle_barrier`/`defer` in body | hand-patch full generated pattern on cpst_8019a00c | WEDGED f3117 identically |
| Per-piece defer batching at dispatch | `PSX_CPS_DEFER=1`: env-gated `psx_cyc_bb_defer_begin/end` around `e->fn` for ALL CLEAN_ENT_CPS entries (gen_clean_table.py) | WEDGED f3117 identically |
| Dispatch-entry IRQ check asymmetry | code audit | Symmetric — both paths call `psx_check_interrupts_dispatch_entry` |
| Body instruction semantics | full insn-level diff vs `br2eu_func_8019A00C` | Identical: blocks, delay slots, jal links, epilogue latch, cyc masks, pc-switch tables |
| `_framed` sp double-subtract | code audit (p17) | `_framed` already `!_cps`-gated; a00c row frame=0 anyway |
| call_bail unwind | `call_bail` debug cmd on wedged :19996 vs surviving :19998/:20340 | IDENTICAL counters (bail_flattened=1, drops=10, unwinds=1, last_fn=0x80192634) — routine BIOS event, happens in both worlds (f3117 vs f3118) |

## What the rings show

- `irqctx_ring` f3000–3117, wedged vs surviving (bigring build, cap 32768):
  take_pc histograms essentially identical (0x8019A648/0x8019A600 CD-handler
  cadence, same per-frame counts, cycles within ~4–6). **IRQ delivery timing
  is NOT the divergence.** No take_pc inside 0x8019A00C–A098 in either run.
- Wedged post-mortem: `FATAL ADEL addr=0x20000035 PC=0xBFC06694`,
  `s0=0x20000001`. Note `0x20000001 + 0x34 == 0x20000035` — the faulting
  BIOS load is `lw rx, 0x34(s0)`-class; s0 came from the exception-frame
  restore = the interrupted context's s0 (or a corrupted save slot).
- `call_bail` fires the same routine unwind in both worlds, one frame apart
  (f3117 wedged / f3118 surviving) — the wedge is a **phase-alignment**
  event: identical streams, but a00c-clean shifts guest state by one frame
  and the f3117 alignment corrupts.

## Live hypotheses (ranked for the faithful fix)

1. **Guest-state (not timing) divergence inside cpst_8019a00c's chain.**
   IRQ stream + cycles match, so the corruption is a VALUE: some callee in
   a00c→A3F0→critical_enter(0x8018E300)→A378→critical_exit(0x8018E310)→
   tramps leaves a guest GPR/stack slot wrong (s0=0x20000001 candidate).
   Bodies are insn-identical, so suspect the CPS *continuation/yield*
   path: re-entry at a pc-switch case may skip a register restore that
   generated's shared-parent-block structure performs implicitly, or a
   flag-0 clean callee (`cd_subchan_table_install`, `bios_tramp_*`,
   `bios_table_tramp`) internally `game_jal`s into clean targets and loses
   s0 across the nested host call (subagent suspect H4 — audit pending).
2. **sp_ring domain transitions** — surviving run uses new_sp=0x801FFD68 /
   ra=0xBFC05E00 vs wedged 0x801FFFB0/0x801FFF60 / ra=0xBFC06694. Different
   exception-stack top = different BIOS path taken at the fatal moment;
   worth a same-window sp_ring diff (ring only retains ~170 frames; needs
   the big-ring build + tight poll, partially attempted).
3. `g_psx_dispatch_depth` bookkeeping asymmetry (clean dispatch doesn't
   increment) — probably masked (at_outermost unreachable in-game) but is
   a real faithfulness gap.

## Artifacts

- Experiment branch `agent/devin-di` (this worktree): a00c rows retired
  (surviving config), `PSX_CPS_DEFER` probe in gen_clean_table.py,
  IRQCTX_RING_CAP 4096→32768 in interrupts.c + debug_server.c caps.
- Ring dumps: /tmp/irqctx_wedged_full.json (wedged f3000–3117),
  /tmp/irqctx_survive_win.json (surviving same window),
  /tmp/spring_19996.json, /tmp/spring_survive_win.json.
- Prior proofs: devin_dg_f3117_analysis.md, devin_di_costmul_probe.md,
  devin_dj_cpst_risk_audit.md, devin_f3117_wedge_bisect.md (p17).
