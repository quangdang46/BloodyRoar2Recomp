# devin-av — explicit-state conversion of ALL recon_8019.c CPS-coroutine bodies

Branch `agent/devin-av`, worktree `br2-wt-devin-av`, base `f089900c` (= master
HEAD at session start). Scope: `game/recon_8019.c` ONLY. Template:
`proof/devin_as_explicit_state_pilot.md` + the `game/cd.c` rewrite
(`cd_intc_dispatch`, `cd_chan_slot_set`, commit `c384fa05`).

## What was converted

Every function in `game/recon_8019.c` that resumes on `cpu->pc` via the
`if (cpu->pc != 0u) { _cont = cpu->pc; switch (_cont) { case …: goto
block_… } }` entry dispatch — **all 11 of them**:

| function | blocks | resume cases | commit |
|---|---|---|---|
| op_row4_tbl_fetch | 2 | 2 | 7cfcb584 |
| cd_read_poll_cps | 18 | 17 | 5edef2c0 |
| cd_chan_cmd_pump_cps | 22 | 21 | 517ff001 |
| cd_read_setup_cps | 25 | 24 | 517ff001 |
| cd_init_session | 29 | 28 | d46725b5 |
| cd_result_wait_a_cps | 33 | 32 | 1891d9c0 |
| cd_result_wait_b_cps | 37 | 36 | 1891d9c0 |
| cd_read_step_cb_cps | 39 | 38 | cc1ca614 |
| cd_response_process_cps | 70 | 69 | c7cf092a |
| cd_cmd_issue_cps | 53 | 52 | c7cf092a |
| cd_mc_state_machine_cps | 65 | 64 | c7cf092a |

Total: **365 continuation blocks / 364 resume cases** — the entire
recon_8019.c CPS band (the deferred CD/IRQ coroutine cluster).

## What was NOT converted (and why)

The remaining `goto block_*` sites (~250) live in the **ATOMIC ports** —
`op_verts_core`, `prim_emit_xform_a/b`, `scene_prim_tag_dispatch`,
`text_win_emit`, `text_format_run`, `gpu_prim_pkt_emit_cps`,
`gpu_texprim_pkt_emit_cps`, `cd_seek_complete_poll_cps`,
`cd_mode_apply_seq_cps`. These bodies have NO `cpu->pc` resume switch
(devin-ap already dropped it; jal edges run synchronously through
`rs_jal`/`ao_jal`). Their gotos are plain intra-function control flow —
there is no continuation-switch left to make explicit, so the pilot
transformation does not apply. Left untouched.

## Transformation (mechanical, scripted)

A Python transformer (`/tmp/xform_recon8019.py`, session tooling) rewrote
each body:

- entry `if (cpu->pc != 0u) { _cont…; switch(_cont){ case ADDR: goto
  block_X; … default: break; } }` →
  `enum <FN>_state st; st = <FN>_state_of(cpu->pc); cpu->pc = 0;
  for (;;) { switch (st) {`
- `block_<ADDR>:` label → `case <FN>_B<ADDR>:`; the entry block stacks
  `case <FN>_ENTRY:` + its own B-state (default→ENTRY reproduces the old
  switch's `default: break` → entry fallthrough for fresh dispatch and
  stale/unknown pc).
- every `goto block_X;` → `st = <FN>_B<X>; break;` (same successor block,
  trailing comments preserved).
- every fall-through edge → appended `st = <FN>_B<succ>; break;` where
  `<succ>` is resolved from (a) `/* fall through to block_X */`, (b) bare
  `/* fall through */` → next label in file order, or (c) the resume-PC
  argument of the block's last `psx_check_interrupts_at` mapped through
  the addr→label table (this covers the `if(cond){check;goto T}else{
  check(F)}` and `{ int _bc … }` wrapped variants used by the
  hand-ported cd_result_wait bodies).
- `<FN>_state_of(pc)` maps exactly the old switch's case addrs → block
  states; `default:` → ENTRY.

`cpu->pc` remains the resume transport verbatim: still written by
`clean_try_dispatch`/wrap thunks on re-entry, still read once per entry,
still written by every yield/tail-jal exit (`psx_check_interrupts_at(…);
cpu->pc = target; return;` untouched). `clean_cps.map` rows all kept —
the bodies still consume `cpu->pc` as resume transport; retiring rows is
the later wave after the IRQ fix lands. `generated/`,
`src/clean_table.c`, `game/clean_cps.map`, `game/fnmap.c`, `game/cd.c`
untouched; no regen needed (names/addrs/rows identical).

## Faithfulness verification (mechanical, per function)

`/tmp/verify_xform.py` extracts each function body from `git show
HEAD:game/recon_8019.c` and the new file, strips ALL mechanical lines
(entry `if (cpu->pc != 0u)` block, `block_*:` labels, `goto block_*;`,
`case`/`st = …; break;`/`for(;;)`/`switch(st)` scaffolding) and requires
the remaining line sequence to be **byte-identical**:

```
op_row4_tbl_fetch:            IDENTICAL (97 lines)
cd_read_poll_cps:             IDENTICAL (262 lines)
cd_chan_cmd_pump_cps:         IDENTICAL (316 lines)
cd_read_setup_cps:            IDENTICAL (379 lines)
cd_init_session:              IDENTICAL (407 lines)
cd_result_wait_a_cps:         IDENTICAL (274 lines)
cd_result_wait_b_cps:         IDENTICAL (293 lines)
cd_read_step_cb_cps:          IDENTICAL (587 lines)
cd_response_process_cps:      IDENTICAL (1193 lines)
cd_cmd_issue_cps:             IDENTICAL (895 lines)
cd_mc_state_machine_cps:      IDENTICAL (1301 lines)
```

This covers every `psx_slice_block`/`psx_icache_fetch`/`psx_cyc_step`/
`psx_cyc_load_*`/`psx_cyc_lwc2_*`/`psx_gte_*` call, every
`psx_check_interrupts_at` resume-PC argument, every `cpu->gpr[]`/GPR-macro
assignment, every `cpu->write_*`/`read_*`, and every tail
`cpu->pc = target; return;` — in identical order. The only differences
are the control-flow encoding itself.

Edge-case audit performed before scripting:

- all `goto` targets are `block_*` labels inside the same function (848
  sites file-wide; zero cross-function or computed gotos);
- zero `while`/`for`/`continue` inside CPS bodies → `break` always binds
  to `switch (st)`;
- the only inner `switch` statements in the file are the entry
  `switch (_cont)` (removed) and the `rs_lwl/lwr/swl/swr` helpers'
  `switch (addr & 3u)` (outside the CPS bodies, untouched);
- exactly one else-branch `goto` exists file-wide and it is inside an
  ATOMIC port (op_verts_core), not a converted body;
- every function's last block terminates in `return`/`cpu->pc = …;
  return` — no fall-off-end semantics changed;
- `jt_*`/`_jt` indirect `jr $ra` tails kept verbatim.

## Build

`cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` (after symlinking
`generated -> ../br2-recomp/generated` and
`psxrecomp/generated -> ../../br2-recomp/psxrecomp/generated`, matching the
other agent worktrees) + `cmake --build build -j8` → clean after every
cluster commit; only pre-existing `ld: warning: ignoring duplicate
libraries: 'recomp-net/librecomp_net.a'`.

## Runtime verification

Headless + debug server, real disc:

```
./build/BloodyRoar2_Recompiled \
  --disc "/Users/tranquangdang21/Projects/bloody-roar-2/Game.cue" \
  --debug-port 19970 --headless --game game_1pad.toml
python3 -u tools/arcade_fight_mash.py 19970
```

- Boot clean; `cdrom_state` healthy throughout: `stat=0x22`,
  `irq_present_max_late=0`, `last_sector.frame` tracking emu frame
  (CD streaming uninterrupted through the transformed coroutines).
- Frame counter advanced past **185,000 frames** (~30 min wall) with zero
  stalls — the game sits in the ATTRACT demo (gs=6 ph=0, sig=(3,0)) which
  plays real versus-style fights with live CD streaming, i.e. the
  converted `cd_response_process`/`cd_result_wait_*`/`cd_cmd_issue`/
  `cd_mc_state_machine`/`cd_read_*`/`cd_chan_*` paths are being exercised
  continuously across IRQ yield boundaries.
- `cdrom_command_history`: 1956 CD commands exec/queued with
  `stat=0x22`, `irq_flag` cycling, `pending`/`queued` draining normally.
- `cdrom_state`: `irq_present_max_late=0`, `last_sector.frame` tracking
  emu frame (CD streaming uninterrupted).
- `fn_stats`: `direct_seen` = 57M+ clean dispatches and climbing.
- fntrace/pc_probe armed on `0x80196370` (cd_response_process) and
  `0x80199440` (cd_mc_state_machine) record 0 entries — expected
  false-negative for clean-C bodies (same blind spot the pilot documented:
  probes hook the generated dispatch path, not host-C clean ports). The
  liveness proof is the uninterrupted 185k-frame run itself: any broken
  state edge in these bodies would hang the first CD command and wedge
  boot around frame ~2000.
- The known fight-entry wild-dispatch flake (~frame 1800-2200,
  FAIL-FAST 0x1F800028) was NOT hit on this instance.
- arcade_fight_mash.py ran the whole window without a FRAME STALL /
  WEDGE / EMULATOR UNREACHABLE report (it only prints on FIGHT reach or
  stall events; attract demo kept cycling gs=6 fights the entire window).

Note: this is a semantics-preserving transliteration-shape change —
`cpu->pc` is still the resume transport and `cpu->gpr[]`/guest RAM remain
the only cross-yield state, exactly as in the generated CPS twin and the
devin-as pilot. The explicit-state form exists to make the ~365
continuation blocks readable/auditable; it does not change dispatch.

## Files changed

- `game/recon_8019.c` — 11 CPS-coroutine bodies rewritten to explicit-state
  form (+11 `enum <FN>_state` + 11 `<FN>_state_of` helpers). No other
  files touched.
