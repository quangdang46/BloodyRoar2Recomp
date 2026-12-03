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
