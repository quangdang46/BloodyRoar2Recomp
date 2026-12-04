# Spawn-phase wedge — channel-script task frozen at script start

Status: **root cause localized to the per-frame channel-command task
`LAB_80137acc` (`0x80137ACC`) — its script cursor + tick are frozen, so the
intro/fight timeline never reaches the phase-advance command.**

## Where the game is stuck (all verified live, port 9850)

- `DAT_1f800001 = 3` → `battle_frame` (`0x8014CDD0`) `for(;;)` dispatcher,
  `st==3` → `L_case3` → `fighter_spawn_setup(...)` → `goto L_tail` every frame.
- `fighter_spawn_setup` (`menu.c:3772`) spawn-commit predicate:
  `*(u32*)(rec+0x10)==1 && (phase & 0xf00)==0x700` per player. Phase words
  `0x1f8000b4/0x1f8000b6 = 0x0300` — **never reach 0x700**.
- `battle_config_eval` (`menu.c:4012`) at cls `0x300` → `L_state3`→`L_B0`→
  announce only (`stage_fight_announce`); **it does not self-advance 0x300**.
  `bce_calls=198856`, `bce_cls=0x300`, `bce_fzN=0` (always param_3==0).
- The `0x300→0x700` advance must come from the intro/fight **timeline script**,
  driven by the task pools ticked in `battle_frame` `L_tail`
  (`task_pools_tick(1)` + `task_pools_tick(2)`).

## Task-pool state at the wedge (decisive)

Heads `pool1 @0x801FF3E0`, `pool2 @0x801FF428` (16 sub-list heads each,
stride computed `param*0x48 - 0x7fe00c68`):

- **pool2: completely empty.**
- **pool1: exactly ONE active node** — sub-list 6 head → state block
  `0x801D0228` running callback `0x80137ACC` = `LAB_80137acc`
  (the *channel command interpreter task*).
- The intro driver tasks are **absent**: `battle_intro_fsm`
  (`0x80137098`, allocs task `0x80137590`→pool1 sub9) is gated behind
  `param_4+0xb1<0` and the per-player update that only runs at `st>=6`
  — never reached at `st==3`. `_DAT_801f0738 = 0` confirms it never ran.
  `script_stream_tick` (`0x80137824`, `task_alloc_wrap_d`) likewise absent.
- `tpool_fail_count=0`, `tpool_bad_count=0` — allocation is healthy; the
  intro tasks simply were never scheduled on this path.

## The frozen channel-script state (smoking gun)

`LAB_80137acc(param_1)` state block @ guest `0x801D0228`
(`tramp_last_node=0x801D0228`, `tramp_calls≈107k` and climbing ~1/frame):

| node+off | field | value | meaning |
|---|---|---|---|
| +0x08 | `param_1[2]` script cursor | `0x801B2784` | **frozen at script start** |
| +0x0c | `param_1[3]` handler table | `0x801B2764` | |
| +0x10 | `param_1[4]` tick (`*psVar5`) | `0x00000000` | **frozen at 0** |

Sampled repeatedly over minutes: cursor and tick **never change** while the
function is invoked every frame. `LAB_80137acc` is a *timeline* interpreter:
`*psVar5` (tick @ node+0x10) increments once per call; script entries fire
when their leading s16 timestamp `== *psVar5`, then the cursor
(`param_1[2]`) advances +6 per entry. With tick stuck at 0 only the
leading tick-0 entries can fire → the "FIGHT"/phase-advance command is
never reached → phase stays `0x300` → spawn never commits → `DAT1=3` forever.

## Why the tick/cursor don't advance — candidate mechanisms (unresolved)

`LAB_80137acc` (`game/battle.c:16740`) structure:

1. `if (_DAT_1f800082 != 0) return;` — **ruled out**: `_DAT_1f800082` is a
   u16 sim/pause gate; live `*(u16*)0x1f800082 = 0x0000` (gate open).
   (Prior u32-vs-u16 misread already fixed; see comment `battle.c:171-177`.)
2. `sVar2==0x4000` → `task_slot_step(); return;` — **skips `*psVar5++`**.
   But `*psVar3 = *(s16*)0x801B2784 = 0x0000`, not `0x4000`.
3. Dispatch path `LAB_80137c14`: `if (*psVar5==*psVar3)` (0==0 true) → runs
   `handler_table[psVar3[2]]` handlers → advances cursor → `*psVar5++` →
   `return`. **The unconditional `*psVar5++` is not landing** → the only
   remaining explanations:
   - the dispatched **handler longjmps/bails** (`br2_bail_pending` unwind)
     before `*psVar5++`, every frame — handler_table[0]=`0x8014BFE4`
     (`options_pages_reset` per renames.map — possibly mislabeled);
   - an inner `do/while` control-op cycle (0x1000/0x2000/0x3000) loops
     without reaching the increment (would hang the frame — frames DO
     advance, so unlikely);
   - `param_1` state block is reset/realloc'd each frame (fresh tick=0) —
     but node addr is stable `0x801D0228`.

## Exonerated (do NOT re-chase)

CD device/IRQ/event/doorbell, INTC, OpenBIOS EvCB delivery, SIO/controller
input, cdrom.c ring/BFRD flow control, decompression (finished seq 213 —
legit sparse `-1` slots), `cd_file_load_sm`/`cd_mc_state_machine` (frozen
counters = done, not called), kernel thread/event waits (subagent
`b01e1fe8`: faithful, no parked thread — CD idles healthily),
`battle_intro_fsm`/`script_stream_tick` (never scheduled at st=3).

## Next decisive step

Instrument `LAB_80137acc` to record **which exit path** each call takes
(`_DAT_1f800082` early-return vs `0x4000` slot-step vs normal dispatch) and
whether the dispatched handler sets `br2_bail_pending`. Then read the
generated disasm of `0x80137ACC` + handler_table[0] `0x8014BFE4` to find the
faithful fix (likely a clean-port bail/unwind or a handler that should
advance the timeline but is gated on a flag that never sets).

## Instrumentation landed (session 77h)

`chan_cmd_interp_task` exit paths now counted — exposed via
`freeze_check` JSON as `cit_*` fields (globals g_cit_* in
psxrecomp/runtime/src/interrupts.c, increments in game/battle.c):

- `cit_gate` — early return on `_DAT_1f800082 != 0` (pause/sim gate)
- `cit_bail_top` / `cit_bail_mid` — `br2_bail_pending()` unwind returns
- `cit_slot` — op 0x4000 `task_slot_step()` terminator
- `cit_dispatch` — normal `*opp++` timeline advance (the tick that was
  frozen at 0 on the wedge specimen)
- `cit_last_op` / `cit_last_fn` — last dispatched script op + handler
  guest addr (handler_table[rec[2]] target)

Healthy baseline (:5071 arcade fight, post-nav): `cit_dispatch=174`,
`cit_slot=3`, all gate/bail counters 0, `cit_last_fn=0x8014CDBC`.
A recurrence will name its blocker directly: dispatch stuck at ~0 with
cit_gate/cit_bail_*/cit_slot dominating identifies the exit path.

## LIVE SPECIMEN :5060 (session 78a) — same family, task-starvation variant

Lane :5060 (no input driver, binary HEAD~): gs=8 ph=8 static 30s+,
battle struct 2 bytes/16KB/5s, b94=0xffff static, b92=0x0001 (vs
healthy versus 0x0403 — battle_input_dispatch gate b[0x92]==4 NOT
met), b9b=0 (vs 2). gate+0x82=0, srec=0 — NOT the pause family.

Task pools (heads pool1@0x801FF3E0 pool2@0x801FF428):
- :5060 pool1: ONLY sublists 0,6 active (nodes 0x801d4568 cb
  0x8014aae0, 0x801d1cc4 cb 0x80137680=chan_script_cursor_task).
  Sublists 7-11 EMPTY.
- :5050 healthy versus: sublists 6,7,8,9,10,11 all active.
- Both state blocks on :5060 STATIC over 4s (script cursors frozen);
  :5050's chan_cmd_interp state @0x801d0228 LIVE.

=> Bring-up allocated the sub6 cursor task but the sub7-11 fight
tasks (incl. gte_copctrl_reload sub9 @ battle.c:9787, chan_cmd_interp
sub6 @ battle.c:9932) were never scheduled — spawn sequence died
between sub6 alloc and the rest. b92=0001 says battle_input_dispatch
never armed either. This is the same "phase never reaches 0x700 /
timeline frozen" wedge, caught live.

## :5060 deep-dive (session 78a cont.)

- `_DAT_801f0738`=3 on BOTH lanes -> fight-init block (battle.c:~9786,
  allocs sub9 gte_copctrl_reload) DID run on :5060; its node is now
  absent -> allocated-then-freed OR pool-walk blind spot.
- `DAT_1f800001`=8 on both (battle_frame stage machine; wedge doc's
  earlier specimen had st==3). :5060 is in a DIFFERENT stage than the
  documented st==3 spawn-setup loop.
- Phase words `battle+0xb4/b6`: :5060 = 0x300/0x000 (p1 never seeded!),
  healthy = 0x300/0x300. record+0x10 arm: :5060 = 0, healthy = 1.
- `DAT_1f800098`: :5060 = 3, healthy versus = 5/2 (stage/match cfg).
- chan_script_cursor_task (0x80137680, sub6) IS scheduled on :5060 but
  its state block is STATIC — cursor never advances, same frozen-
  timeline signature as the documented chan_cmd_interp freeze.

OPEN: which battle_frame st==8 path should advance phase 0x300->0x700
and arm record+0x10, and what producer is missing on :5060. The
sub7-11 task absence + frozen cursor + unarmed record + p1 phase=0
all point to the timeline script never firing its commands.

## !!! RECONTEXTUALIZATION — :5060 was an EMULATOR HALT, not a game stall !!!

/tmp/br2_5060.log tail: `FATAL: FAIL-FAST unknown dispatch:
addr=0x000000B0 phys=0x000000B0 ra=0x8019A62C a0=0x1 a1=0x801F68F0`.
Report build/psx_last_run_report.json (frame 113293):
- `interp_unsupported`: pc=0x80000088, insn=0x7D9F0008, reason
  "primary opcode", block_entry=0x80000080, entry_ra=0,
  insns_into_block=2 — the dirty-RAM interpreter hit an unsupported
  instruction at 0x80000088, then dispatch to 0xB0 fail-fasted.
- cpu.epc=0x8019A648, cause=0x400 — exception path while ra was in
  CD-driver code (0x8019A62C region).
- Guest CPU is DEAD — "emulation halted; TCP debug server stays live".
  Every frozen signature (tasks, battle struct, inputs, timers) is just
  a stopped CPU. Frame counter still advances host-side.

=> ALL prior "stall" readings on :5060 (task pools, cursors, phase
words, tramp_calls=479 frozen at rec2 op 0x001e) are POST-MORTEM state,
not a live wedge. The interp task didn't "freeze at record 2" — the CPU
halted while/around there.

OPEN: (a) what lives at guest 0x80000080-0x800000B0 (kernel low-RAM
trampoline? exception path? game-installed handler?) and whether
0x7D9F0008 is a real insn the interp lacks or data executed via bad
dispatch; (b) re-audit OTHER stall specimens (:4773 versus, 9850 spawn
wedge, :5031-postmortem) for the same halt signature — a halted emu
mimics every game stall.
