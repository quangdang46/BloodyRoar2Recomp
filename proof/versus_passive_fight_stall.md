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

## Open questions / next steps

- Identify the writer that puts `+0x94` negative (init path audit:
  `menu.c:9615`/`9941` callers; versus round-time config source
  `battle+0xcc -> +0xe` read 0 in stall3 — suspicious).
- Determine why fighter FSMs ignore pad input in case 4 — compare a
  HEALTHY versus fight's per-fighter action-state field vs stalled.
- Note: only OpenBIOS backend is linked in current builds
  (`psx_bios_registry` = OpenBIOS only); SCPH1001 LLE would need a
  separate BIOS-recompile pipeline for a retail-BIOS A/B.
