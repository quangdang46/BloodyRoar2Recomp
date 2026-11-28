# cpst_8019a814 / cpst_8019a8dc — clean CPS ports of cd_chan_full_init + shared CD epilogue

Branch: agent/devin-cps-parents. Ports the two generated functions behind
the residual `gen_fallback_full` hot cluster (7 hits each) on the live
:20122 instance:

- `br2eu_func_8019A814` (generated/SLES_017.22_full_46.c:26919, 3 blocks /
  104B) — guest `cd_chan_full_init` (game/renames.map:982; fnmap.c
  0x8019a814 → cd_chan_full_init thunk).
- `br2eu_func_8019A8DC` (generated/SLES_017.22_full_46.c:27557, 1 block /
  16B) — unnamed shared epilogue piece between cd_irq_init_seq
  (0x8019A87C) and cd_intc_dispatch (0x8019A8EC).

Both are CPS-suspendable (A814 has a conditional CPS split to A8DC plus
two `jal` tail-dispatches; A8DC ends in `psx_check_interrupts_at` +
`jr $ra`), so coverage requires the CPS coroutine contract: entry + every
`_cont`/branch/jal-resume block PC routed to one clean body that resumes
on `cpu->pc`. Same shape as `cd_cb7_run` (proof/cd_cb7_cps.md) and the
timed `cpst_*` transliterations (proof/cd_file_load_sm_cps.md, commit
fe6cb915).

## Guest semantics (verified insn-by-insn vs generated twin)

### cpst_8019a814 — guest 0x8019A814 (entry + 2 cont addrs = 3/3 blocks)

- A814: `sp -= 24`; `sw s0,16(sp)`; `s0 = 0x801C0000 - 13032`
  (= 0x801CCD18 CD status block); `sw ra,20(sp)`;
  `v0 = lh 0(s0)`; delay `v0 = 0`.
- A830: `bnez v0` → **A8DC** (CPS split, resume_pc A8DC) — status
  nonzero means the deferred-coroutine frame is live; else → A838.
- A838: `v1 = *(0x801C0000-8796)` (INTC mask ptr cell), `v0 =
  *(0x801C0000-8792)` (channel reg ptr cell); `sh 0,(v0)`;
  `v0 = lh (v0)`; `a1 = 0x33333333`; `sh v0,(v1)`;
  `v0 = *(0x801C0000-8788)`; `a0 = s0`; `sw a1,(v0)`;
  `ra = A874`, delay `a1 = 1050` → **jal 0x8019AD1C
  (cd_guest_zero32_a)**.
- A874 (jal-resume): `ra = A87C`, delay `a0 = s0 + 56` → **jal
  0x8019AD90 (cd_ctx_save)** — returns into 0x8019A87C =
  cd_irq_init_seq entry, chaining the deferred-coroutine init sequence.

### cpst_8019a8dc — guest 0x8019A8DC (1 block, CPS `jr $ra` tail)

- A8DC: `lw ra,20(sp)`; `lw s0,16(sp)`; latch `jt = ra` before delay
  slot; delay `sp += 24`; `psx_check_interrupts_at(jt)`; `cpu->pc = jt`.

**Reachability:** 0x8019A8DC is the shared epilogue of the
cd_chan_full_init/cd_irq_init_seq pair — entered from A814's A830 branch
AND from cd_irq_init_seq's clean b8D8 fallthrough
(`c->pc = 0x8019A8DC`, game/cd.c:1593). It restores the frame A814 built
(sp-24, ra@+20, s0@+16) and returns to A814's caller. It is NOT a trivial
leaf that flag-0 could cover: it sits on a `psx_check_interrupts_at`
CPS boundary and is a live `cpu->pc` resume target, so it gets a
flag-1 clean_cps.map row → cpst_8019a8dc (timed transliteration, not a
hand port).

## Generation

Bodies are NOT hand-written: `python3 game/gen_cps_clean.py --timing
--file 0x8019A814 0x8019A8DC` emitted verbatim timed transliterations
(per-instruction `psx_slice_block` / `psx_icache_fetch` / `psx_cyc_step`
/ `psx_cyc_load_*` / `cpu->write_*` sequence, delay-slot ordering,
branch-cond-before-delay-slot, jal link-before-delay-slot, CPS tail
dispatch). Appended to `game/cd_irq_probe.c` (the CD/IRQ
timing-faithful transliteration file); prototypes added beside the
existing cpst_ set. Callee names resolved via renames.map
(cd_guest_zero32_a, cd_ctx_save).

**Block-exactness verified mechanically:** the (addr, opcode) insn
sequence of each emitted body was diffed against the generated twin —
23/23 insns for A814, 3/3 for A8DC, identical; every
`psx_check_interrupts_at` resume PC and every `cpu->pc` CPS edge
matches (A8DC, A838, AD1C, AD90 for A814; jt for A8DC).

## Wiring

- `game/clean_cps.map`: +4 rows —
  `8019a814/8019a838/8019a874 → cpst_8019a814`,
  `8019a8dc → cpst_8019a8dc`. Two stale "stays generated" comments on
  the cd_irq_init_seq rows updated.
- `game/cd.c`: `cd_chan_full_init` thunk KEPT as the direct-C-call
  interface (same contract as cd_file_load_sm/cd_read_issue) —
  `call_guest4(0x8019a814,…)` now dispatches through clean_try_dispatch
  into cpst_8019a814 via the flag-1 row. Comment updated.
- `src/clean_table.c`: regenerated via `game/gen_clean_table.py` —
  4 new flag-1 (CLEAN_ENT_CPS) rows: wrap_8019a814 (cost 36, frame 24),
  wrap_8019a838, wrap_8019a874, wrap_8019a8dc.
- `game/fnmap.c`: regenerated via `game/gen_fnmap.py` — unchanged
  (cpst_ syms carry no addr suffix; cd_chan_full_init row stays for
  fn_lookup).
- `game/renames.map`: unchanged — both entry addrs already correct.
- `docs/project/tree_map.json` + `TREE_MAP.md`: regenerated via
  `tools/tree_map.py` (80.81% clean-port, 686 CPS rows left).

## Coverage

Entry + continuations: 0x8019A814, 0x8019A838, 0x8019A874 (all 3
dispatch rows of generated fn at A814) + 0x8019A8DC (the single-block
shared epilogue). The A830 CPS-taken edge lands on the A8DC row; the
two jal resume edges land on A874 (→ block_8019A874 inside
cpst_8019a814) and A87C (→ cd_irq_init_seq, already CPS); the callee
entries 0x8019AD1C/0x8019AD90 are fnmap clean ports dispatched
normally — identical to the generated twin's dispatch.

## Unportable blocks

None. All 4 blocks transliterated block-exact; every op decodes (lh/sh/
lw/sw/addiu/ori/move/nop/bnez/jal/jr — no lwl/lwr/swl/swr, no COP2, no
branch-likely, no COP0). The only external callees are plain `jal`
tail-dispatches handled by the CPS `cpu->pc` contract.

## Verification status

Build-clean (`make -j8` in build/, binary
`build/BloodyRoar2_Recompiled`; cd_irq_probe.c + clean_table.c compile
warning-free). Runtime verification (clean_stats / gen_fallback_full on
a live instance — expect the 7+7 hits/window on 0x8019A814/A838/A874/
A8DC to drop to zero) is handled by the parent — not run in this
session per task scope.

## Runtime verification (:20123, feaa846e build)

Fresh instance `--debug-port 20123`, PSX_FAIL_FAST_UNKNOWN_DISPATCH=0, arcade mash,
wtrace armed (scratchpad / 0x4000-0xA000 kill zone / kstack top / ctx pool / 0x1D8000).
gen_fallback_full @ ~f17k: total=65, zero entries at 0x8019A814/A838/A874/A8DC —
previously 7+7 hits/window on the clean build. Watcher /tmp/watch20123.py armed.
