# Versus passive-fight stall — recurring specimen class (2026-12-03, :4773)

## Specimen

Versus match sat in `gs=8 ph=8` for **~530k frames (~25 min)** without
exiting the fight phase — versus rounds cannot legitimately run that
long. Driver logged `FIGHT REACHED` once, never `LEFT FIGHT`. Driver was
confirmed alive and mashing (attack+dpad) — inputs were being sent.

## Live state (stall2 snapshot + stall3/stall4 follow-ups)

- `0x1f800000` battle block: `gs=8`, `DAT_1f800001=8`, `+0x9b=2`
  (versus), `+0x9c=1`, `+0x92=0x0304` → `post_battle_dispatch` case **4**
  (the fight phase itself — the versus state machine IS running).
- `battle+0x94` (s16, the field `s16_dec_with_floor` decrements and
  case-4 `==0`-gates the HP/winner eval): observed **negative**
  (-244 stall2, -137/-104/-190/-22/-247 across stall3/4 samples).
  Values FLUCTUATE (not monotonic) → at least one writer other than the
  per-frame decrement touches it.
- `battle+0x8c`≈1, deferred-cmd ring `DAT_801f3600` count=0 (drained),
  side records `0x1f8000e8/0x1f8001f0` present, fighter `g+0` state
  byte =1 (alive) both sides.
- `decomp_trace` `evop`: **all op=2** — both motion objects
  (`0x801F5328`/`0x801F5440`) parked at fixed pcs
  (`0x80072D5A`/`0x800D8756`) emitting `op2 -> npc=0`. No combat anims.
- `freeze_check` telemetry during stall3: `pbd_calls`=231k,
  `pbd_phase`=4, `pbd_exit`=14, `bce_cls`=0x300 — dispatch alive.

## Mechanism analysis

- `s16_dec_with_floor` (real guest fn **0x80158D40**, NOT the
  fnmap/renames entry 0x801513c8 which is unrelated mid-function code —
  cosmetic map bug only): guest asm verified — `lh` s16, `beq` skip on
  0, u16 decrement, `slti <-0x100` → store -1. The clean-port C is
  **semantically faithful** (parks at 0, floors cycling below -256).
- Therefore `+0x94 < 0` cannot be produced by the decrement alone — it
  requires either (a) initialization loading a negative s16
  (`menu.c:9615` `MW16(+0x94, cfg[0xe])` / `9941` `MW16(+0x94, rec[2])`),
  or (b) another writer. gwatch on `0x1f800092..0xb7` during stall3
  showed every sampled write attributed `store_pc=0xBFC205FC
  func=0x29CC` — but old/new windows proved those were just the normal
  per-frame -1 decrement (clean-C writes inherit a stale host PC in the
  attribution), NOT BIOS splatter.
- While `+0x94` sits negative the case-4 `==0` winner-eval never runs;
  the only remaining round-end path is KO (`g+0 < 0`), which never
  happens because both fighters are parked in idle anims and not
  fighting.
- Root stall is therefore UPSTREAM of the timer: **fighter action FSMs
  never leave idle despite live pad mashing** — inputs reach
  `battle_input_dispatch` (b92&0xff==4 gate is open) but produce no
  action transitions. Candidates: pad decode path in versus, a
  "wait-for-GO" gate inside the fighter FSMs, or a versus-record field
  pinning both fighters to idle.

## Invalidated specimen (important negative)

A third "stall" on :4773 was **reclassified**: the driver had been
killed during a `--bios` A/B relaunch and never restarted — the emu sat
in no-input attract/idle where `gs=8 ph=8` + op2-only EV is EXPECTED.
Rule: a versus-stall signature is only valid while the driver is
confirmed alive.

## Evidence

- RAM dumps: `/tmp/ram_stall2.bin`, `/tmp/ram_stall3.bin`
- State: `/tmp/stall2_state.json`
- Versus records `0x801C47C0+idx*0x235C` (tag table) still mutate —
  anim frame counters tick; battle sim runs, action FSMs don't.

## Input-pipeline trace (stall4, live)

Traced the full pad→fight chain on the live stall:

- `press` override works (`pad_status` shows slots/buttons cycling).
- `pad_state_refresh` (`menu.c:2976`) decodes `DAT_801befa8`/`ca` →
  writes combined btns to `battle+0x6c` (+0x68 edges). Confirmed live:
  dense manual mashing produced `battle+0x6c=0x20008000`.
- **BUT** `battle_input_dispatch` (`menu.c:5419`) is gated by
  `mode = s8(*(u32*)(battle+0x84))` — live value **mode=0**, and mode
  only leaves 0 via `btn & 0x800` where `btn = cfgfl & 0xffff` and
  `cfgfl = battle_config_eval(sideA)|battle_config_eval(sideB)`.
- `freeze_check` telemetry: `bce_fz0`=428,780 vs `bce_fzN`=**6** —
  `battle_config_eval` returns ~0 on essentially every call even while
  mashing → `cfgfl≈0` → dispatch mask=0 → mode stays 0 → **all pad
  input ignored** → fighters idle.
- Dense 8 s mash test (attack+dpad alternating, both pads): mode stayed
  0, fight stayed parked → **not an input-density problem**.

So the break is at `battle_config_eval`/side-record population: whatever
copies live pad state into the per-side config fields the evaluator
reads is not running (or reads dead fields). Side records
`0x1f8000e8/0x1f8001f0` show almost no per-frame mutation — consistent
with their input/config fields never being refreshed.

## Open questions / next steps

- Find the writer that populates side-record input/config fields consumed
  by `battle_config_eval` (the missing per-frame input poll for versus).
- Determine why fighter FSMs never leave idle — likely downstream of the
  same missing trigger (versus fight-start completion).
- `battle+0x94` negative-writer audit (`menu.c:9615`/`9941` init paths;
  `battle+0xcc -> +0xe` read 0 — suspicious round-time source).
- Note: only OpenBIOS backend is linked in current builds
  (`psx_bios_registry` = OpenBIOS only); SCPH1001 LLE would need a
  separate BIOS-recompile pipeline for a retail-BIOS A/B.

## Correction + new leading hypothesis (post-stall4)

**Telemetry misread corrected**: `bce_fz0`/`bce_fzN` count the `flag`
argument (`flag==0` vs `!=0`), NOT the return value — the "cfgfl≈0"
conclusion above is unsupported. Burst-sampling `battle+0x68/+0x6c`
during driver mashing caught live edge/button values
(`0x80000000`/`0x80002000`), so pad state DOES reach the battle block.

**Timeline correlation**: all stall specimens appeared AFTER `d8632809`
added the ph==6 `pick_n` cursor jiggle (P1 char-select cursor moved
`pick_n%5` right + `(pick_n//5)%4` down each match, pad 0 only). The
long healthy soak (~5.9M frames, zero wild dispatches) predates it.

**Hypothesis**: jiggle moves P1's cursor onto a slot that produces a
malformed versus pairing (e.g. CPU/invalid/duplicate slot) → versus
battle starts with fighter records that never complete the
announce→fight handshake → per-player phase parked at `0x300`
(`+0xb4=+0xb6=0x0300`, `+0x9b=2`) → `battle_config_eval` cls-0x300
sub-state 2 returns `pl+0x68` edges only; nothing advances to 0x700.
Consistent with the known announce-stall family (0x300 has no
self-advancing path — needs an external trigger that never arrives).

**A/B test running**: `JIG` env gate added (`58777ce6`, default OFF =
pre-jiggle behavior). Fresh emu+driver on :4773 soaking with jiggle
disabled. If matches cycle normally → driver bug confirmed, not an emu
defect. If stalls recur → jiggle exonerated, resume upstream hunt
(versus record build / confirm-handshake writers).

## Deterministic repro + mechanism map (fresh-boot A/B, :4773)

The stall reproduces on the **first versus fight of every fresh boot** —
not rare. Eliminated variables:

- `JIG` cursor jiggle: OFF → still stalls (exonerated `d8632809`)
- `DPAD` dpad mashing: OFF earlier → still stalls (exonerated)
- `players` count: `game.toml` (2 pads) → identical stall
- Manual START/attack mash during stall → no effect
- Code regression: only probe/tag/doc commits since the last
  "healthy-looking" soak; the soak metric (wild-dispatch absence) could
  never see this stall — matches may never have completed on ANY recent
  lane. op27's 910 hits were FORCED via `motion+0x84` poke, not natural
  combat.

### Live state at stall (verified twice, both tomls)

- Versus FSM `post_battle_dispatch` (0x80154930) healthy: `+0x92` low
  byte = 4 → case 4 (round-in-progress). Cases 0→3 (intro pan, HUD
  announce, "FIGHT!") all completed — the match legitimately started.
- Per-player phases `+0xb4=+0xb6=0x0300`, `+0x9b=2` (versus mode),
  `+0x9c=1`. gwatch on `0x1f8000b4..b8`: **zero writes** in ~600
  frames — nothing attempts phase advance; consistent with versus
  mode-2 cls-0x300/idx-2 = `L_ret68` (edges only, no transition).
- `battle+0x94` (round timer) stuck in the `s16_dec_with_floor`
  sawtooth: init to -1/negative, decrements to -0x100, snaps to -1.
  Reload path (`menu.c:9615`, `MW16(battle+0x94, rec+0xe)`) never
  delivers a positive round-time → case-4 winner eval
  (`MBS16(+0x94)==0`) can never fire. KO path via `g+0` alive-flags
  remains the only exit — needs fighters to actually fight.
- Fighters: side records `0x1f8000e8/0x1f8001f0` → `+0x38` fighter
  structs `0x801f5328`/`0x801f5440`, `+0x84` motion pcs
  `0x800738ae`/`0x800dbb0e`. EV dispatch telemetry: **op2-only** on
  both motions = idle/wait anim looping. Fighter `+0x60/+0x64`
  position fields frozen; `+0x80=1`.
- Input path verified live: `battle+0x68/+0x6c` show press edges
  (`0x20008000` etc.) during driver mashing. `pad_state_refresh`
  runs. `battle+0x84` → srec `0x801bef90`: mode byte 0.
- **mode record**: `battle_input_dispatch` (only called when
  `(+0x92&0xff)==4`) flips srec mode 0→1 on a `btn&0x800` edge
  (verified: raw bit3 press = driver START mask 0xFFF7 does it;
  posts deferred_cmds 0x400/0xe + 0x201). mode=1 persists, `+0x82=1`,
  but fighters stay frozen — mode=1 routes to `pad_handler_b`
  (menu/announce handler, not fight input). So the 0x800 edge is a
  UI-layer gate, not the fight-start trigger.

### Conclusion

The break is **upstream of fighter action selection**: versus per-
fighter input/command feed never populated. Both humans AND the
CPU-side fighter idle ⇒ shared versus input/AI task path dead or
never scheduled. Candidates: versus-side input-merge coroutine,
per-fighter command queue consumer, or a versus record field that
gates action FSMs (side records show zero per-frame mutation).

Next: find the versus per-fighter input writer (who copies pad/AI
state into the fighter command fields the action FSM reads), or
enumerate guest tasks/coroutines scheduled during versus fight to
find the one that's absent vs story mode.

## Input merge WORKS — break narrowed to request-flag producer (final pass)

On `game.toml` (2-pad) fresh boot, same stall signature but the input
chain is now fully traced:

- `battle+0x68/+0x6c` pad state live during mashing ✓
- **side-block input fields DO populate**: `action_resolve` reads
  `ctrl+0x7c` (btn u16) / `+0x80`/`+0x82`/`+0x84` — sideA
  (`0x1f8000e8`)+0x7c = `battle+0x164` shows live edge values
  (`0x2000`,`0x0020`) mirroring pad presses; sideB+0x7c =
  `battle+0x26c` shows `0x0200`-class values (CPU/AI feed).
- `battle+0x82 = 0` → the `fighter_frame` block in the frame loop
  (`menu.c:807`) RUNS every frame for both sides.
- `action_resolve` (resolve.c:231) branches on `ctrl+0x58` request
  flag word: live values sideA `+0x58=1`, sideB `+0x58=1` — minimal
  idle flag, never gains input-driven bits → resolves `act=1` (idle)
  every frame → EV stream parked dispatching **op2 at a fixed pc**
  (`0x800738ae`/`0x800dbb0e` constant in evop tag-60 records).
- `battle_input_dispatch` mode record (`0x801bef90`): START edge
  (raw bit3) flips mode 0→1 + posts deferred 0x400/0xe + 0x201, but
  mode=1 routes to `pad_handler_b` (menu/announce UI, not fight
  input) and fighters stay frozen — the 0x800 edge is a UI gate,
  unrelated to fight activation.
- `post_battle_side_commit` early-outs (`+0x9c==1`, needs 2) — not
  the writer.

### Precise break location

Per-fighter **request-flag producer** — whatever translates
`ctrl+0x7c..0x84` pad state into `ctrl+0x58`/`+0x5c` action-request
bits — is dead or never scheduled in versus. Both sides affected
(human P1 AND CPU side) → shared versus input task path, likely a
guest coroutine (generated code, not clean-port — invisible to
game/*.c greps; gwatch on the range was too noisy with kernel
SaveContext hits to isolate the writer).

Candidate next instruments: fntrace/fn_entry on the versus frame
path to enumerate which guest functions run per frame vs story
mode; or watchpad-style watch on `ctrl+0x58` filtered to non-kernel
store_pcs.

## Update — request-flag producer identified; stall narrowed to EV op2 gate

Object-model correction: the "ctrl" consumed by `fighter_state_tick` /
`fighter_frame` / `action_resolve` is the **side record** (0x1f8000e8 /
0x1f8001f0), not the 0x801f5328 object (that is `ctrl[0xe]` = st/motion
sub-record). All +0x58/+0x5c/+0x7c fields live on the side record.

Pad path verified LIVE end-to-end on :4773 during stall:
- `battle+0x6c` pad merge pulses with driver mashes (0x4000/0x8000/...)
- side+0x7c/+0x80/+0x82/+0x84 respond on BOTH sides (distinct combos)
- `cmd_input_parse` ungated (side+0x60 == 0, bit 0x40000 clear)
- `wtrace` on 0x1f800140-0x1f800250: ZERO generated writes in 45s —
  side+0x58 is only written on action transitions (none occur)

`side+0x58` = per-action flag word, written by **EV op10 `ev10_flags`**
(ev.c, guest 0x8017ba3c): fields {0x58,0x60,0x5c,0x64,0x68}[op%5] with
SET/AND/OR/XOR/TEST groups. `action_resolve` (resolve.c ~1034) gates ALL
input→action processing on `(int)f58 < 0`.

Poke test: side+0x58 := 0x80000001 (sign bit) on both sides → +0x5c gained
bit 0x1000 on both → resolver reacted → gate confirmed. Sign bit =
"free/cancelable" state; +1 = non-free.

ROOT MECHANISM (live specimen): both fighters' motion streams parked at
**EV op2 `ev2_hitstun_gate` b=-1** — waits for
`motion+0xcc == 0 && motion+0xca <= 0`. Live values never satisfy it:
  A: mo+ca=0x0040 mo+cc=0x0060 | B: mo+ca=0x0310 mo+cc=0x0460
Next stream op (at pc-4 region) is op0a = ev10 flag-set — i.e. the gate
sits immediately before the flag write that would update +0x58.

So: motion delta fields (+0xca/+0xcc, fixed-point move deltas) are stuck
nonzero → entry/walk action's gate never passes → action never completes
→ f58 stays +1 → input processing skipped → permanent idle. The deltas
should decay/complete when the fighter reaches its entry position;
stuck-nonzero means the movement/entry never finishes (position target
unreachable or integrator not advancing them).

Next: find writer/decayer of motion+0xca/+0xcc (keyframe_advance /
motion integrate) and why it doesn't zero them; check fighter world
positions vs versus entry targets (side+0x70/+0x74 fixed-point pos,
ctrl+0x20 obj +0x178 target field read 0xffffff74).

## ROOT CAUSE — CLOSED (corrupt memcard save -> 0xFF system config -> zero frame quantum)

End-to-end chain, all links verified live on :4773:

1. `saves/card1.mcd` had directory entries for `BESLES-01722` / `BESLES-01722BR2`
   but ALL data frames (36+) were 0xFF — dir-without-data corruption (likely
   written by an earlier buggy session; file dated Dec 3).
2. Boot: `guest_main` calls `memcard_info_query` (game.c:625) -> `mc_data_read`
   (0x8016809c) reads the "save" -> BIOS frame checksum passes trivially on
   all-0xFF frames (XOR of 127 0xFF bytes = 0xFF = byte 127) -> 0x414-byte
   blob at 0x801c11e0 lands in guest RAM ~all 0xFF, INCLUDING the system
   config block at 0x801c1200 (blob offset +0x20).
3. `memcard_info_query` returns `*(u8*)(config+0x22)` = 0xFF (nonzero) ->
   `call_ret != 0` -> `apply_saved_settings_or_defaults` (0x80126720) is
   SKIPPED -> defaults from 0x801b1280 never copied -> config+0x26 stays 0xFF
   (defaults blob has 0x04 there).
4. `match_setup_apply` (save.c:~3384): `rules = *(cfg+0xc4)`; `rules+0x26`
   indexes a step-size table; 0xFF >= table size -> else-branch stores 0 to
   BOTH sides' `side+0x86` (verified: live +0x86=+0x88=0 for both fighters).
5. `side+0x86`/`+0x88` = frame-step quantum consumed by `motion_blend_frame`
   via `motion+0xce`. With quantum 0 the keyframe timeline never primes
   `ce`, so `keyframe_advance` never runs -> `motion+0xca/+0xcc` frozen at
   inconsistent values (ce=0 but ca>0, cc>0).
6. EV stream parks at op2 `ev2_hitstun_gate` (b=-1) waiting
   `cc==0 && ca<=0` — never satisfied -> next op (op0a `ev10_flags`, the
   only writer of `side+0x58` action flag word) never runs ->
   `action_resolve` input->action path dead -> fighters idle forever.
   Pad path itself verified fully live (battle+0x6c pulses, side+0x7c/80/82/84
   respond on both sides).

FIX/WORKAROUND: none needed in code — this is faithful hardware behavior on a
corrupt card image (real HW would read the same 0xFF frames and produce the
same 0xFF config). Removed `saves/card{1,2}.mcd` (backed up as
`*.corrupt.bak`); `memcard_init_slots` auto-formats fresh cards on next boot.

VERIFICATION on fresh boot (:4773, same binary):
- `config+0x26 = 0x04`, `side+0x86 = side+0x88 = 0x0010` both fighters.
- ph==4 fight phase: `motion+0xce=0x10`, ca/cc advancing every frame,
  `side+0x5c` state bits evolving, `mo80` transitioning 0x28->0x01
  (walk-in -> idle), driver log shows repeated "LEFT FIGHT" match
  completions. Stall class eliminated.

NOTE: the corrupt .mcd was probably produced by an earlier session's
memcard write-path bug (directory updated, data frames never written).
If saves regress again, audit the McWrite/sector-write path for
partial-write handling. The versus stall was NOT a recomp logic bug.

McWrite AUDIT (closed): the current path is clean — sio.c MC_WRITE_*
states assemble each 128-byte sector, verify the XOR checksum, then
memcard_write_sector + immediate memcard_flush per sector; load requires
a full 128KB fread. Dir-without-data is the signature of a write
sequence that stopped after the directory sectors (1-15) but before the
file-data sectors — exactly what the pre-a5221cb6 memcard ACK stall
(2026-11-30, "ACK the final byte of every memcard read/write op" +
b297f070 GETID ACK) would produce, or a kill mid-save. Both are
historical, not current: any build since Nov 30 ACKs every byte and
flushes per sector. Real hardware reproduces the same card state after
an interrupted save, so the faithful-stall conclusion stands. No code
change needed; watch item only if dir-without-data recurs on a
post-Nov-30 build.

## Correction (session 77h) — battle_input_dispatch is the PAUSE handler, not fight input

Re-reading `battle_input_dispatch` (menu.c:5415+) with the :5031 pause
finding: `mode = s8(*(u32*)(battle+0x84))` is the PAUSE state machine —
mode 0->1 on `btn & 0x800` (START, level-triggered), mode==1 runs
pause-menu nav + `pad_handler_a/b/c`. During a normal fight srec mode
is legitimately **0** — this function is a no-op except pause detection.

=> The stall doc's "mode stays 0 so all pad input ignored" line was a
dead end: fight inputs NEVER flow through battle_input_dispatch. The
real pad path is `pad_state_refresh` (menu.c:2976, called per-frame
from menu.c:2295): writes battle+0x6c (held btns u32 = p0@0x6c/p1@0x6e),
+0x68 (pressed edges u32 = p0@0x68/p1@0x6a), +0x70 (prev), +0x74,
+0x7c/+0x7e/+0x80 combined words. eval's `pl+0x68` return = per-player
edge word; `pl+0x6c`-region = held.

Also confirmed this session: `battle_config_eval` announce paths
(L_B0_774/L_B0_7cc) DO set `ret = *(u16*)(pl+0x68)` before announcing —
so cfgfl is live whenever +0x68 edges exist. The versus stall is
downstream of pad_state_refresh: find which consumer copies
battle+0x68/0x6c into the per-fighter control records
(0x1f8000e8/0x1f8001f0 side blocks, stride 0x108) that fighter_script_fsm
reads. That copy step is the missing link to trace next.

AND: check `*(u16*)0x1f800082` + `*(u8*)0x801bef90` on any future
versus "stall" specimen FIRST — the :5031 pause produced an identical
"fighters idle, inputs ignored" surface.

## Trace progress (session 77i cont.)

- `fighter_pair_update` (battle.c:686) EXONERATED as the pad-copy step —
  it's pure hit detection (hitbox_pair_test/hit_react_apply/hit_elig_check).
- `fighter_frame` (FUN_801787dc, extern, called per-side from the sim
  block) is the remaining per-frame per-fighter candidate — find its
  definition (may be generated/unported) and check whether it reads
  battle+0x68/0x6c pad words into the side-block ctrl records.
- `record_state_stepper` (menu.c, called first in sim block) also
  unexonerated.

## Trace progress 2 — fighter_frame is per-fighter sim, not the pad copy

`fighter_frame` (resolve.c:1578, guest 0x801787dc) reads the fighter's
OWN ctrl+0x6c flag word (gauge/hit-zone logic) — it consumes already-
merged input, doesn't fetch pad words. The pad->ctrl merge step is still
unfound. Remaining candidates: `record_state_stepper` (first call in the
+0x82==0 sim block) or a dedicated input-merge inside
`fighter_script_fsm`/action_enter path. Side-block ctrl records have
their own +0x68/+0x6c fields — find the writer that mirrors
battle+0x68/0x6c into them (likely a per-frame copy gated on the same
sim block or on a versus-vs-arcade mode flag).

## Input chain mapped (session 77i cont.2)

Per-frame fight-input pipeline (all clean-ported):

```
pad_state_refresh (menu.c:2976, per-frame)
  -> battle+0x6c held / +0x68 edges / +0x70 prev / +0x74 repeat / +0x7c-80
fighter_contact_resolve (battle.c:455, sim block, +0x82==0 gate)
  -> fighter_state_tick(f0/f1, battle=0x1f800000, cam)   [battle.c:3316]
       -> pad_hist_record(battle, ctrl[2]=pad-slot, afl) [battle.c:6178]
            reads u16 history ring @DAT_801cf88c via *(u32*)(ctrl_g+0xcc)
            599-entry circular buffer, per-pad stride 0x4b0
       -> fighter_script_fsm(ctrl_g, pad, script, ctx)  [battle.c:6234]
            per-fighter bytecode VM — the action FSM the stall doc saw
            parked at op=2
```

NOTE: pad_hist_record's ctrl_g arg receives `battle` (0x1f800000) —
its +0xcc cell must hold a guest ptr to the per-fighter history array.
If that ptr is null/stale on a stall lane, hist[] reads garbage but
default case still returns flags — unlikely the blocker but worth a
live check: dump *(u32*)(0x1f8000cc) and the ring head on next specimen.

The remaining un-exonerated link is fighter_script_fsm itself (the FSM
that stayed at op=2) — its opcode dispatch table and the "wait-for-GO"
gate the stall doc hypothesized.

## fighter_script_fsm structure (session 78a)

- FSM = giant switch on `script[10]` u16 phase word; phases are
  BITMASK-composed (|1, |8, |0x18, &0xfffe...) not a linear enum.
- Per-frame it writes `script+6` = output flag word (0x400/0x800/
  0x4000/0x4400...) consumed by fighter_state_tick, and advances
  `script[1]` bytecode ip.
- WAIT states simply don't advance ip. The wait conditions poll the
  MOTION/ACTION object `t = *(ctrl_g + 0x2c)`: fields t+0x76 (progress
  counter, compared >0x400), t+0xba (position?), t+0x88 (divisor),
  t+0xb8 (must be !=0 to stay in phase), t+0x58/0x100 flag words.
- CONVERGENCE HYPOTHESIS: FSM parks because the motion object never
  advances — same "task not scheduled / anim pipeline starved" family
  as the arcade spawn-phase wedge (chan_cmd_interp_task). If the
  motion/anim tick task is missing on stall lanes, ALL downstream FSM
  waits park identically. Next live check: on a stall specimen, dump
  the task list (task_node walk) + t+0x76 over time; compare vs healthy.

## +0x82 gate writer audit (session 78a)

Nonzero-gate producers: pause-open (srec0=1), pause-exit countdown
(srec0=0xf6 -> +1/frame for ~10 frames, gate held 1 = exit anim),
state_word_set_ffff (menu.c:7564, battle-end/transition path),
save.c:1558 init-clear. Steady-state writers: battle_input_dispatch
L_7a4 sets gate = srec[0]^srec[1] EVERY frame while it runs
(b[0x92]==4 gate at menu.c:4985/7110) — so a stale nonzero gate
requires EITHER srec[1] nonzero (cursor/sub-state byte; pause code
only ever writes it 0, but it's a struct field other code may touch)
OR dispatch not running at all. stall_dump.py now dumps srec[0..7]
head bytes — next frozen specimen will distinguish: srec0=1 pause,
srec0=0xf6 exit-anim, srec0=0+srec1!=0 stale-substate, gate=0xffff
transition freeze.

## !!! MAJOR RECONTEXTUALIZATION (session 78b) — "stalls" are HALTED EMUs !!!

Log audit /tmp/br2_*.log: lanes 4762-4771 ALL hit
`FAIL-FAST unknown dispatch: addr=0x80122DE8 ra=0xBFC06694
a0=0x1F8001F0` — the KNOWN EV op>=48 wild-jalr: EV script opcode
out-of-range reads past table 0x801B4E68 (48 entries) into the
flag-name STRING table, call_guest4 dispatches "COUNTER" string ptr
(0x80122DE8) as a function -> recompiler has no block -> halt.
Instrumentation exists: decomp_trace_record(75/76) on op>=48,
wildfn_check in clean_bridge.c, byte2_probe_commit fix 4302642b.

=> The versus "passive fight stall" specimens were almost certainly
HALTED EMUs — frozen fighters/timers/tasks = dead CPU, not a game
logic wedge. Post-mortem memory reads looked like a live stall.

:5060 is a SECOND, distinct crash family: interp_unsupported at
pc=0x80000088 insn=0x7D9F0008 ("primary opcode") -> dispatch 0xB0.
0x80000080 region contains guest data ptrs + 0x7F7F7F7F poison on the
halted lane — likely executed-data/wild-jump into low RAM, ra was in
CD-driver code (0x8019A62C), epc=0x8019A648 cause=0x400.

ACTION: any future "stall" specimen — FIRST grep its launch log for
FAIL-FAST/FATAL. A halted emu keeps the debug port + frame counter
alive, mimicking every stall signature. stall_dump.py should also
surface a halt flag if the runtime exposes one.

## :5060 crash mechanism decoded (session 78c)

Dispatch trace: VSync-timeout path in cd.c (bA620 prints "VSync
timeout", bA62C calls bios_table_tramp = B0/0x5b) -> svc_call ->
psx_dispatch_call(cpu, table=0xb0, ra) -> dispatcher looked for a
compiled block at guest 0xB0 -> none -> FAIL-FAST halt.

The B0/A0/C0 call gates are kernel stubs installed in LOW RAM:
healthy lanes show the 3-stub pattern at 0x800000A0/B0/C0
(`802a0824`/`a02a0824`/`c02a0824` + `08000001`). On :5060 the same
offsets are CORRUPTED: `9f7d` insn fragments + `7f7f7f2c`/`7f7f7f7f`
poison bytes — the vector stub array was overwritten before the
BIOS call, so dispatch ran data -> interp unsupported insn
0x7D9F0008 @0x80000088 -> halt.

=> Crash chain: [something scribbles over 0x80000080-0x800000FF]
-> next BIOS svc through A0/B0/C0 -> wild dispatch -> FAIL-FAST.
Intermittent = depends on what allocated/wrote adjacent low RAM.

SUSPECT CLASS: guest-addr vs host-ptr confusion writes landing at
0x800000xx (proof/host_buffer_guest_addr_bugs.md family) — a write
meant for 0x801xxxxx or scratchpad hitting kernel low RAM. The
0x7F7F7F7F poison suggests freed/poison-filled buffer reuse.
NEXT: gwatch 0x80000080-0x80000100 on a fresh lane to catch the
writer red-handed; check whether the corruption predates the VSync
timeout (i.e., timeout is unrelated downstream noise).

## Coverage-gap fix: gwatch armed (session 78d)

wtrace/wtrace_all only see writes that flow through
psx_write_{word,half,byte} — clean-C `*(u32*)guest_at(addr)=v` stores
are RAW HOST POINTER writes into ram[] and bypass every traced path
(only the mprotect gwatch pending-window hook notices them). The
corruption writer is most likely clean-C (all ports write via
guest_at), so wtrace_arm alone would have missed it.

Armed `gwatch addr=0x80000000 len=256` on :5092 — mprotect page trap
catches EVERY store to phys 0x00-0xFF (generated, clean-C raw ptr,
DMA) with host RIP + guest provenance. Verified :5092 vector bytes
still healthy (identical stub pattern to :5050/:4801). Lane runs
~2x slower under trap — acceptable.

Extra lanes :5093/:5094 launched for more lottery tickets.
Watcher /tmp/vector_watch.sh polls gwatch total + emu_halted every
60s -> /tmp/vector_watch.log.
