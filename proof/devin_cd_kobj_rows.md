# devin — w5_e00/w5_e01 clean-port CPS bodies made timing-faithful

Scope: `game/w5_e00.c` (5 fns), `game/w5_e01.c` (4 fns). Goal: restore the
per-instruction cycle accounting the b413e458 audit found missing
(`psx_cyc_step` / `psx_cyc_load_*` / `psx_icache_fetch` / `psx_slice_block`),
so these bodies can replace generated code under clean_cps.map rows.

## Method

Bodies were regenerated with the established tool, not hand-edited:

    python3 game/gen_cps_clean.py --timing 0x<entry> [...]

`--timing` emits the same goto-label CPS form the w5 bodies already used
(`if (cpu->pc != 0) switch(_cont)` + `block_*:` labels + `goto`), with the
generated twin's instrumentation kept verbatim: `psx_slice_block` guard per
block leader, `psx_icache_fetch` per fetch, `psx_cyc_step(cpu, <dep/res mask>)`
per insn, `psx_cyc_load_{word,half,byte}` for every guest load. Output was
spliced into the w5 files under the canonical symbol names (the cpst_ names
would collide with the cpst_ bodies already in `game/cd_irq_probe.c`).

Verified post-splice:

- `gcc -fsyntax-only -I psxrecomp/runtime/include -I .` clean on both files.
- `psx_check_interrupts_at` count identical old vs new (w5_e00: 18, w5_e01: 35);
  `cpu->pc = ...; return` dispatch count identical (11 / 20).
- `case`/`goto`/`block_` label sets byte-identical to HEAD — zero yield-point
  or block-structure drift. Only renames (`jr_target` → `jt_<addr>`) and
  comment enrichment (`-> cpu_critical_enter (0x8018E300)` etc.).
- No `cpu->read_*` remain — every guest load routes through `psx_cyc_load_*`.
- Stores stay `cpu->write_*` preceded by `psx_cyc_step`, matching the
  committed cpst_ convention (the generated `_pgx` store groups'
  `psx_store_cycle_barrier`/`g_debug_last_store_pc`/`PGXP_STORE`/`cosim_instr`
  instrumentation is dropped by the transform — same as every cpst_ body in
  cd_irq_probe.c; the barrier is `overlay_flush_cycles()`, a no-op outside
  overlay builds).

## Per-symbol status

### game/w5_e00.c

| symbol | guest | blocks | status |
|---|---|---|---|
| cd_kobj_mcall_58 | 0x8019A350 | 1 | instrumented (was faithful ops, no timing) |
| cd_kobj_mcall_5c | 0x8019A364 | 1 | instrumented |
| cd_kobj_b56_commit | 0x8019E4C8 | 6 | instrumented |
| cd_kobj_b57_commit | 0x8019E55C | 6 | instrumented |
| cd_kobj_param_copy | 0x8019E5CC | 3 | instrumented |

### game/w5_e01.c

| symbol | guest | blocks | status |
|---|---|---|---|
| gpu_state_patch_submit_3w | 0x8019E600 | 7 | instrumented |
| cd_hw_chan_release_all | 0x801A0DDC | 12 | instrumented |
| cd_cmd_rec_arm_extent | 0x801A2808 | 7 | instrumented |
| cd_cmd_rec_arm_op | 0x801A2EC8 | 4 | instrumented |

`cd_cmd_rx_state_default` (0x801A2560) is NOT in w5_e01.c (comment-only there);
its body lives in `game/recon_8019.c:16195` and is already timing-faithful.
Its 34 clean_cps.map rows (lines ~7492-7525) are already registered — no
action needed.

## Rows to restore (exact, from `git show b413e458 -- game/clean_cps.map`)

None of these rows exist in clean_cps.map today (verified by grep). All were
removed by b413e458; no later commit removed additional rows for these syms
(`git log -p --all -S <sym>` checked).

```
# w5_e00.c — cd_kobj_mcall_58 / cd_kobj_mcall_5c (single-block tail-dispatch;
# entry addr is the only row — jr target leaves the piece entirely)
8019a350 cd_kobj_mcall_58
8019a364 cd_kobj_mcall_5c

# w5_e00.c — cd_kobj_b56_commit (0x8019E4C8, 6 blocks)
8019e4c8 cd_kobj_b56_commit
8019e4d8 cd_kobj_b56_commit
8019e4e8 cd_kobj_b56_commit
8019e524 cd_kobj_b56_commit
8019e53c cd_kobj_b56_commit
8019e548 cd_kobj_b56_commit

# w5_e00.c — cd_kobj_b57_commit (0x8019E55C, 6 blocks)
8019e55c cd_kobj_b57_commit
8019e56c cd_kobj_b57_commit
8019e57c cd_kobj_b57_commit
8019e598 cd_kobj_b57_commit
8019e5b0 cd_kobj_b57_commit
8019e5b8 cd_kobj_b57_commit

# w5_e00.c — cd_kobj_param_copy (0x8019E5CC, 3 blocks)
8019e5cc cd_kobj_param_copy
8019e5e0 cd_kobj_param_copy
8019e5f8 cd_kobj_param_copy

# w5_e01.c — gpu_state_patch_submit_3w (0x8019E600, 7 blocks)
8019e600 gpu_state_patch_submit_3w
8019e610 gpu_state_patch_submit_3w
8019e620 gpu_state_patch_submit_3w
8019e634 gpu_state_patch_submit_3w
8019e64c gpu_state_patch_submit_3w
8019e654 gpu_state_patch_submit_3w
8019e65c gpu_state_patch_submit_3w

# w5_e01.c — cd_hw_chan_release_all (0x801A0DDC, 12 blocks)
801a0ddc cd_hw_chan_release_all
801a0dec cd_hw_chan_release_all
801a0dfc cd_hw_chan_release_all
801a0e0c cd_hw_chan_release_all
801a0e1c cd_hw_chan_release_all
801a0e2c cd_hw_chan_release_all
801a0e3c cd_hw_chan_release_all
801a0e4c cd_hw_chan_release_all
801a0e5c cd_hw_chan_release_all
801a0e6c cd_hw_chan_release_all
801a0e78 cd_hw_chan_release_all
801a0e80 cd_hw_chan_release_all

# w5_e01.c — cd_cmd_rec_arm_extent (0x801A2808, 7 blocks)
801a2808 cd_cmd_rec_arm_extent
801a2824 cd_cmd_rec_arm_extent
801a2834 cd_cmd_rec_arm_extent
801a2848 cd_cmd_rec_arm_extent
801a2850 cd_cmd_rec_arm_extent
801a2858 cd_cmd_rec_arm_extent
801a28c8 cd_cmd_rec_arm_extent

# w5_e01.c — cd_cmd_rec_arm_op (0x801A2EC8, 4 blocks)
801a2ec8 cd_cmd_rec_arm_op
801a2efc cd_cmd_rec_arm_op
801a2f04 cd_cmd_rec_arm_op
801a2f44 cd_cmd_rec_arm_op
```

Row addrs == the `_cont` switch cases + entry of each new body (verified
1:1), so every CPS yield/resume point is covered.

## GENERATED_ONLY removals (game/gen_clean_table.py)

Current GENERATED_ONLY entries for this band (lines ~336-355):

- `0x8019a350` (cd_kobj_mcall_58) — REMOVE once rows above are restored.
- `0x8019a364` (cd_kobj_mcall_5c) — REMOVE once rows restored.
- `0x8019e600` (gpu_state_patch_submit_3w) — REMOVE once rows restored.
- `0x801a0ddc` (cd_hw_chan_release_all) — REMOVE once rows restored.
- `0x801a2808` (cd_cmd_rec_arm_extent) — REMOVE once rows restored.
- `0x801a2ec8` (cd_cmd_rec_arm_op) — REMOVE once rows restored.

NOTE on ordering: GENERATED_ONLY forces generated dispatch; restoring rows
while the addr is still in GENERATED_ONLY is harmless (the veto wins) but the
clean bodies stay unreachable — remove the GENERATED_ONLY entry in the same
integration commit as the rows.

## The three cd_kobj commit functions — already covered, action optional

`0x8019E4C8` / `0x8019E55C` / `0x8019E5CC` are NOT in GENERATED_ONLY (removed
earlier — see the comment at gen_clean_table.py:348-352) and their dispatch
is ALREADY timing-faithful: clean_cps.map rows at lines 7707-7725 and
7744-7749 name `cpst_8019e5cc` / `cpst_8019e4c8` / `cpst_8019e55c`, the
`--timing` transliterations committed by 99783367 ("13 cold CD-band fns")
living in `game/cd_irq_probe.c` (cpst_8019e5cc @3751, cpst_8019e4c8 @4077,
cpst_8019e55c @4563). b413e458 did not touch those cpst_ rows.

Consequence: the rows listed above for these three symbols are OPTIONAL —
dispatch already reaches faithful code via cpst_. The w5_e00.c
`cd_kobj_b56_commit`/`cd_kobj_b57_commit`/`cd_kobj_param_copy` bodies are now
also timing-faithful (this change), so they are correct under BOTH paths:

- fnmap flag-0 direct calls (fnmap.c:3478-3480) now run full cycle
  accounting instead of frozen-counter blocks.
- If the parent prefers ONE canonical body per guest fn, the cpst_ rows
  could be re-pointed at `cd_kobj_*` and the cpst_ bodies left as dead code
  (or vice versa) — either is faithful; do NOT register both syms for the
  same addr (duplicate rows for one addr are ambiguous).

## References checked (no edits made)

- `game/recon_8019.c:14935-14977` — `ao_jal(0x8019E5CC/0x8019E4C8/0x8019E55C)`
  dispatch by guest addr → resolves via clean_cps.map (cpst_ rows). Unaffected.
- `game/recon_8019.c:16818` — `jal 0x801A2808 cd_cmd_rec_arm_extent` inside
  cd_cmd_rx_state_default's generated-faithful body; dispatch by addr.
  Unaffected; becomes clean once the arm_extent rows are restored.
- `game/bind.c:2648` `FUN_8019a364`, `:2659` `FUN_8019e600` — standalone
  CPS-frame ABI wrappers used by the bind/selftest path; they do NOT call the
  w5 symbols (FUN_8019e600 reimplements inline). Pre-existing, out of scope.
- `game/fnmap.c` externs + entries for all 9 syms — unchanged; flag-0 wrappers
  now invoke timing-faithful bodies.

## Caveats / notes for integration

- Static verification only (host CPU-starved): syntax-checked, structure and
  yield-point diffed vs HEAD. Runtime A/B against generated twins still
  required before flipping dispatch — recommend the usual
  `PSX_CPS_KEEP`/bisect harness on the CD-kobj path (recon_8019.c jal sites
  above are the exercise path).
- `psx_slice_block` guards are emitted with the generated block's `bcyc`
  literal (insn-count-style arg, e.g. `4u`/`15u`) — copied verbatim, do not
  "fix".
- Single-block pieces (mcall_58/5c) carry no `_cont` switch — correct: the
  only exit is the indirect `jr t1` tail-dispatch; a precise-slice resume
  re-enters at the entry addr which IS the block leader.
