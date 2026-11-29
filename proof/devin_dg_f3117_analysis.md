# devin-dg — frame-3117 `ADEL addr=0x20000035 PC=0xBFC06694` root-cause analysis

Scope: read-only investigation of the four bisected CPS bodies
(`0x8019A00C`, `0x8019A378`, `0x8019A3F0`, timer body `0x8019A460`) plus the
dispatch/cycle machinery they run under. No runtime behavior changed.

## Mechanism recap (verified in source)

- `clean_try_dispatch` (`src/clean_table.c`) runs ONE clean piece per call.
  Postlude unconditionally does `if (e->cost) psx_advance_cycles(e->cost)`
  where `e->cost = clean_cost(addr)` — a flat whole-function
  instruction+memory estimate decoded from the EXE (`gen_clean_table.py:124`).
- Generated CPS pieces pay **only** their per-instruction
  `psx_cyc_step`/`psx_cyc_load_*`/`psx_cyc_store` charges — there is no flat
  per-dispatch charge on the generated path.
- The flat cost exists for charge-**stripped** clean ports (game-logic
  `cps_*` bodies that drop `psx_cyc_*` entirely — see
  `proof/cps_fallthrough_cycle_wedge.md`). For those it *is* the whole
  cycle accounting.
- **Every `--timing` body keeps its per-instruction charges.** Therefore
  every dispatch of a timing-faithful CPS body pays flat `e->cost` **on top
  of** the real per-insn cycles → systematic guest-cycle over-charge.

## Per-body verdicts

### 1. `cpst_8019a00c` — cd_cmd_sequence — **FAITHFUL**

`game/cd_irq_probe.c:3789` vs `br2eu_func_8019A00C`
(`generated/SLES_017.22_full_46.c:20375`, 8 blocks / 144 B).

- pc-switch case sets identical (8 entries).
- All 14 `psx_check_interrupts_at`/`cpu->pc` events identical in order and
  argument (7 jal tail-dispatches: `0x8019A3F0`, `0x8018E300`,
  `0x8019A378`, `0x8018E310`, `0x80199FE0`, `0x8019A194`, `0x8019A320`,
  plus epilogue `jr $ra` via latched `jt`).
- Head and tail blocks verified insn-by-insn: prologue spills, arg shuffles
  (`s0=a0, s1=a1, s2=a2, s3=a3` delay slot), `jal` link values, epilogue
  `lw ra/s3/s2/s1/s0, sp+=0x28, jr $ra` — all match.

### 2. `cpst_8019a378` — cd_kobj_init_b — **FAITHFUL**

`game/cd_irq_probe.c:4194` vs `br2eu_func_8019A378`
(`full_46.c:23330`, 6 blocks). Exhaustive per-insn comparison: identical
block set, gpr indices, memory addresses/widths, `psx_cyc_step` masks,
branch conditions saved before delay slots, jal/jalr link latches,
resume_pc args, pc-switch cases. Only expected instrumentation deltas
(PGXP/cosim/debug/`psx_cyc_bb_defer_*`/`psx_store_cycle_barrier`).

### 3. `cpst_8019a3f0` — cd_kobj_init_a — **FAITHFUL**

`game/cd_irq_probe.c:3067` vs `br2eu_func_8019A3F0`
(`full_46.c:23689`, 6 blocks). Same exhaustive result — every gpr write,
mem access, cyc arg, control transfer, and pc-switch entry identical.

### 4. `cd_timer_read_b` — "timer body" `0x8019A460` — **per-block faithful, structurally divergent**

`game/cd.c:581-927` vs `br2eu_func_8019A460` (`full_46.c:24035`, 19
blocks). All 19 blocks semantically identical insn-by-insn, **but** the
port is the devin-ap "atomic" rewrite, not a CPS twin:

- **D1 — `jal vsync_wait_n` sites are synchronous `cd_jal` calls**, not
  the generated `cpu->pc = 0x8019A5D8; return` CPS tail-yield
  (`cd.c:762-763, 791-792`). When `0x8019A5D8` resolves clean
  (`vsync_wait_n_b`), `cd_jal`→`clean_try_dispatch` is a direct C call —
  same `g_psx_dispatch_depth`, near-equivalent. When filtered
  (`PSX_CPS_KEEP`/`PSX_NO_CPS`), it goes `psx_dispatch_call` → depth++ →
  IRQs inside the callee see `at_outermost=false` and may defer thread
  switches generated would honor immediately (`interrupts.c:~2644`).
- **D2 — extra IRQ checks**: `psx_check_interrupts_at(c, 0x8019A518)` /
  `(c, 0x8019A53C)` after each `cd_jal` (`cd.c:765, 794`) — generated has
  no check between callee-return and next block. Normally dedup'd/no-op,
  but a genuine extra yield point ~9 insns early.
- **D3 — `gpr[31]` window**: `cd_jal` restores caller-ra after each callee;
  generated leaves `ra=0x8019A518`/`0x8019A53C` live through the post-wait
  blocks. Nothing in-function reads live ra before the epilogue reload —
  benign unless an IRQ service inspects interrupted `$ra`.
- **D4 — `cd_jal` bail clobber (latent contract bug)**: on
  `g_psx_call_bail`, `cd_jal` still restores `gpr[31]`/`cpu->pc`
  (`cd.c:64-65,71-72`), unlike `call_guest4` which skips restore on bail
  (`clean_bridge.c:573-576`). Wild-flow `cpu->pc` gets overwritten →
  CPS postlude resumes at caller-ra instead of the bail target.
- pc-switch intentionally dropped; continuation addrs
  `0x8019A484..0x8019A5C4` are unregistered → resume lands in generated
  `br2eu_func_8019A460`'s switch. Verified safe mixed execution.

## PRIME SUSPECT — systematic flat-cost double-charge (all timing CPS bodies)

Every `--timing` body preserves per-insn `psx_cyc_*` accounting **and**
pays `e->cost` per dispatch:

| entry | e->cost | body | per-insn charges |
|---|---|---|---|
| 0x8019A00C | 36 | cpst_8019a00c | yes (all 8 pieces) |
| 0x8019A378 | 28 | cpst_8019a378 | yes |
| 0x8019A3F0 | 26 | cpst_8019a3f0 | yes |
| 0x8019A460 | 94 | cd_timer_read_b | yes (all 19 blocks) |
| 0x8019A5D8 | 38 | vsync_wait_n_b | yes |
| 0x8019A8EC | **116** | cd_intc_dispatch | yes — IRQ-hot path |
| continuations | 8 each | all cpst_ pieces | yes |

Continuation pieces get `cost=8` (the `fn_size` miss default —
`fn_size` is keyed by function *start* addr only).

**Effect**: guest `psx_cycle_count` advances ~2-3× faster than
instructions retire across every clean-covered CD/IRQ dispatch. Device
deadlines (VBlank frame counter `*0x801bdde0`, CD DMA, INTC) are absolute
cycle targets → they fire after *fewer* executed instructions → IRQs
deliver at shifted guest pcs → the IRQ-resume/thread-switch machinery
(`interrupts.c` TCB commit, `at_outermost` defer gate) sees a different
interleaving than the generated-calibrated baseline.

**Why it matches the bisect**:
- WEDGED on every single-body keep — each kept addr adds its own
  per-dispatch inflation on whatever path executes it.
- NON-MONOTONIC survival (`a378+a3f0+timer` clean, `a00c` generated,
  survives f64k+) — the fatal IRQ needs to land inside a specific
  poisoned window; cumulative drift shifts it chaotically, not
  monotonically. More coverage ≠ strictly worse.
- `NO_CPS`/keep-nothing survive — zero inflation.
- Deterministic frame ~3117 — first point where the drifted IRQ stream
  hits the vulnerable resume/switch window (likely first heavy CD/IRQ
  traffic of the attract sequence).

**Blast radius**: all 40 `cpst_*` bodies in `game/cd_irq_probe.c`, all 15
in `game/cd_cps_tail.c`, and the `_b` ports in `game/cd.c`
(`cd_timer_read_b`, `vsync_wait_n_b`, `cd_intc_dispatch`, `cd_cb7_run`,
`cd_chan_slot_set`, …) — every `clean_cps.map` row whose body preserves
`psx_cyc_*`. Introduced by the `--timing` transliteration batches
(`fe6cb915`, `3a744e09`, `99783367` et al.) — the flat-cost model
predates them and was designed for charge-stripped bodies.

## SECONDARY SUSPECT — dropped cycle-batch defer in all clean bodies

Generated functions wrap their body in
`psx_cyc_bb_defer_begin()` + `cleanup(psx_cyc_bb_defer_end)` and call
`psx_cyc_bb_defer_flush()` before every `psx_check_interrupts_at`
(`full_46.c:23691-23694` etc.). Clean bodies emit **none** of these
(`grep psx_cyc_bb_defer game/*.c` → 0 hits; `gen_cps_clean.py` explicitly
drops them, comment at `gen_cps_clean.py:53`).

Effect: with `g_psx_cyc_bb_defer==0`, `psx_cyc_charge` publishes the batch
at `min(room-to-next-service, 64)` granularity — device scheduled events
service **mid-block-run** at their deadlines. Generated accumulates the
whole piece and publishes only at branch-boundary flushes, so the same
events service at the next control-flow check. Same total cycles, same
events — different guest-time attribution relative to intervening
main-RAM reads (MMIO reads sync via `psx_devices_mmio_sync` in both).
Arguably *more* HW-faithful than generated, but divergent from the
semantics the IRQ-resume path was calibrated against. Contributes to the
same coverage-dependent timing shift; cannot corrupt state by itself.

## Minimal fix description (NOT applied — analysis only)

1. **Primary**: make `e->cost == 0` for clean CPS entries whose bodies
   self-account cycles. In `gen_clean_table.py`, emit `0` instead of
   `clean_cost(addr)` when `addr in cps_addrs` (or add an explicit
   timing-body marker set), then regenerate `src/clean_table.c`.
   **Precondition to verify first**: audit every remaining
   `clean_cps.map` symbol — if any charge-*stripped* CPS body still
   exists it would under-charge to zero; sampled bodies
   (cd_irq_probe/cd_cps_tail/cd.c `_b` ports) all preserve `psx_cyc_*`,
   so cost=0 is likely correct for the whole map, but confirm per-symbol.
   Decisive experiment: this one-line change + rebuild should move the
   wedge if the double-charge is the cause.
2. **Secondary (faithfulness)**: teach `gen_cps_clean.py --timing` (and
   the `_b` hand ports) to emit `psx_cyc_bb_defer_begin()` +
   `cleanup(psx_cyc_bb_defer_end)` at function top and
   `psx_cyc_bb_defer_flush()` before each `psx_check_interrupts_at`,
   matching generated batching exactly.
3. **Latent**: fix `cd_jal` to skip the `gpr[31]/pc/sp` restore when
   `g_psx_call_bail` is set (mirror `call_guest4`).

## Honest residual uncertainty

The double-charge is a proven systematic divergence and the best
explanation for the coverage-dependent signature, but it is a *timing*
defect — the actual corruption (s0=0x20000001 in BIOS ctx dispatch) is
presumed downstream of shifted IRQ/thread-switch timing. If cost=0 does
not move the wedge, the fallback hypothesis is a latent resume-path bug
(e.g., a resume pc that isn't re-dispatchable, or a TCB commit window)
that good timing merely avoids — the bisect's non-monotonicity is also
consistent with that. The per-body insn audit found no wrong resume
target, no dropped gpr, and no pc-switch fallthrough in the four
bisected bodies.
