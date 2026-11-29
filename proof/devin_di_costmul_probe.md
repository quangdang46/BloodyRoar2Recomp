# devin-di — flat-cost double-charge probe: EXONERATED

Experiment branch `agent/devin-di` off master (post-dc25a152). Re-enabled
`cpst_8019a00c`'s 8 `clean_cps.map` rows (recovered verbatim from
`dc25a152^`), regenerated `src/clean_table.c`, built, ran two headless
instances on the Europe cue.

## Matrix

| Instance | Port | a00c rows | e->cost for a00c rows | Result |
|---|---|---|---|---|
| baseline | 19990 | clean | 47 head + 8×7 cont (unchanged) | **WEDGED f3117** — `FATAL: ADEL addr=0x20000035 PC=ra=0xBFC06694 v0=0x4000 a0=0x28 s0=0x20000001` (identical post-mortem to master report) |
| probe | 19991 | clean | **0** for all 8 rows (gen_clean_table.py probe patch) | **WEDGED f3117** — byte-identical FATAL signature |

Cost=0 was verified in the generated table (`0x8019a00c …, 0u`).

## Verdict

**The flat `e->cost` double-charge is EXONERATED as the f3117 wedge
cause.** Removing ~103 phantom cycles per a00c activation changed nothing
— same frame, same registers, same PC. The divergence is NOT
cycle-accounting drift; it is a deterministic semantic divergence that
fires at a specific guest state around frame 3117.

This also weakens (but does not fully kill) the "accumulated timing
drift exposes latent bug" framing: if ~100 cycles/call of inflation were
the mechanism, zeroing it should have moved the wedge. The identical
post-mortem state suggests the corrupting event is a specific
IRQ-resume/thread-switch at a deterministic point, not gradual drift.

## Narrowed suspect list (what remains)

Insn-level audit already cleared: every gpr write, mem access, branch
cond, delay slot, jal link, `psx_check_interrupts_at` resume_pc arg, and
pc-switch case for `cpst_8019a00c`/`a378`/`a3f0` (devin-dg analysis,
`proof/devin_dg_f3117_analysis.md`). With cost and (per the dc25a152-era
hand-patch) defer/barrier also exonerated, remaining divergence classes:

1. **Extra dispatch-entry IRQ check (clean-only)**:
   `clean_try_dispatch` calls `psx_check_interrupts_dispatch_entry(cpu,
   addr)` before EVERY clean piece (`src/clean_table.c:10883`); the
   generated path (`psx_game_backend.c:187` → `be->dispatch_compiled`)
   has no entry check — generated pieces first check at their first
   branch. Each a00c activation therefore has up to 8 extra IRQ-delivery
   opportunities at piece heads vs generated. Re-entrant in principle
   (block-leader resume), but it changes *when* IRQs are taken relative
   to the CPS chain — a candidate for the "IRQ inside critical-section
   chain" divergence dc25a152 noted (critical_enter@0x8018E300 /
   a378 / critical_exit@0x8018E310).
2. **Cycle-batch publication granularity** (defer dropped in clean
   bodies): same totals, device events service mid-block-run vs
   branch-boundary. Hand-patch on a00c alone didn't fix — may need to be
   applied to the whole chain or may be irrelevant.
3. **Resume-into-clean-callee interaction**: a00c's jal targets
   (0x8018E300/0x8018E310 critical_enter/exit, 0x8019A378, 0x80199FE0,
   0x8019A194, 0x8019A320) — if any is clean-covered on master, an IRQ
   resume landing on its entry dispatches the clean port; the wedge
   needs a00c *specifically* because only its chain produces the
   resume-at-that-pc with the poisoned register window. Audit those
   callees' clean bodies next (they are outside the four bisected
   bodies).
4. **`cpu->pc`/continuation edge cases**: e.g., IRQ taken between
   `psx_check_interrupts_at` and `cpu->pc = target; return` — both are
   adjacent C statements; an interrupt *delivered* inside the check
   longjmps away before `cpu->pc` is set, so the resume uses
   `s_compiled_interrupt_resume_pc` (the arg) — correct — but any code
   reading `cpu->pc` post-delivery sees the pre-branch value. Same in
   generated, so likely symmetric — listed for completeness.

## Recommended next probes

- Instrument (debug-server command, not fprintf): log every IRQ delivery
  whose take_pc ∈ {0x8019A000..0x8019A0A0, 0x8018E300, 0x8018E310,
  0x8019A378} in the ~200 frames before f3117, baseline-vs-a00c-clean —
  the first divergent take_pc is the defect site.
- A/B: `PSX_CPS_KEEP` a00c rows + force the five jal-target callees to
  generated (they may already be clean on master) to isolate whether the
  poison is inside a00c's own blocks or a clean callee it resumes into.
- Test the dispatch-entry-check asymmetry: add an env-gated skip of
  `psx_check_interrupts_dispatch_entry` for CLEAN_ENT_CPS entries and
  rerun — if the wedge moves, lead #1 is confirmed.

## Artifacts

- Re-enable + probe patch live on `agent/devin-di` (experiment branch,
  not for merge): `game/clean_cps.map` (+8 rows), `game/gen_clean_table.py`
  (cost=0 for the 8 a00c addrs), regenerated `src/clean_table.c`.
- Instances on 19990/19991 killed post-mortem.
