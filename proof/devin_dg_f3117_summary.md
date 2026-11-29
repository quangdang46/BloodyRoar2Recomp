# devin-dg summary — f3117 ADEL analysis

**Question**: why does master deterministically `FATAL: ADEL
addr=0x20000035 PC=0xBFC06694` at frame ~3117, coverage-dependent on the
four bisected CPS bodies?

**Per-body verdicts** (all compared insn-by-insn vs
`generated/SLES_017.22_full_46.c`):

- `cpst_8019a00c` (cd_cmd_sequence): **faithful** — identical blocks,
  resume pcs, jal links, epilogue.
- `cpst_8019a378` (cd_kobj_init_b): **faithful**.
- `cpst_8019a3f0` (cd_kobj_init_a): **faithful**.
- `cd_timer_read_b` (0x8019A460 "timer"): **per-block faithful but
  structurally divergent** — synchronous `cd_jal` instead of CPS
  tail-yield at both `vsync_wait_n` jals, extra post-jal IRQ checks,
  dropped pc-switch (by design), latent `cd_jal` bail-pc clobber. Near-
  equivalent under default registration; not sufficient alone to wedge
  (a00c-free combos containing it survive).

**Prime suspect — systematic, not a single poison body**: every
`--timing` clean CPS body keeps per-insn `psx_cyc_*` charges **and**
pays the flat `e->cost` in `clean_try_dispatch`'s postlude
(`src/clean_table.c`). Generated pays only per-insn. Result: ~2-3×
guest-cycle inflation per clean CPS dispatch across the whole CD/IRQ
region (cd_irq_probe.c ×40, cd_cps_tail.c ×15, cd.c `_b` ports incl.
IRQ-hot `cd_intc_dispatch` cost=116, `cd_timer_read_b` cost=94,
`vsync_wait_n_b` cost=38). Device/IRQ deadlines fire after fewer
executed instructions → shifted IRQ-resume/thread-switch timing →
coverage-dependent wedge. Matches every bisect observation incl.
non-monotonic survival.

**Secondary**: all clean bodies drop `psx_cyc_bb_defer_*` → cycle batch
publishes at device-deadline granularity mid-block-run vs generated's
branch-boundary flush (same totals, different event timing attribution).

**Minimal fix (not applied)**: emit `cost=0` for `clean_cps.map` rows in
`gen_clean_table.py` (audit first that no charge-stripped CPS body
remains), regenerate `src/clean_table.c`, rebuild, rerun — decisive
experiment. Optionally also restore defer scaffolding in
`gen_cps_clean.py --timing` output and fix `cd_jal`'s bail-restore.

Full detail: `proof/devin_dg_f3117_analysis.md`.
