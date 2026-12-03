# Versus announce-phase stall specimen (:4773, frame ~394k)

## Signature (identical to proof/battle_announce_phase_300_to_700_audit.md arcade specimen)
- `DAT_1f800001 = 8`, `gs=8`, versus sig `(0x9b,0x9c)=(2,1)`
- `+0xb4 = +0xb6 = 0x0300` — BOTH players pinned at announce class
- `+0x92 = 0x0100`, `+0xa4 = 0`, static for 12+s+ sampled windows
- Fighter ctrls cross-linked correctly (P1.+0x2c=0x1F8001F0,
  P2.+0x2c=0x1F8000E8) but P1 ctrl = 0 diffbytes/10s, P2 = 5
- EV ops still dispatch ~1.8/frame (two alternating HUD streams
  0x80079CDA/0x800DCB06) — game loop alive, battle logic waiting
- vrr rrb_entry cycling 0x801C47C0/6B1C/8E78 continuously — versus
  record/ghost machinery alive
- No LEFT FIGHT for ~35 min wall time; frames advance (not fatal halt)

## Forensics captured
- /tmp/wedge_4773_manual.json (rings + state)
- /tmp/ram_4773_announce_stall.bin (full 2MB guest RAM)

## Disposition
Rare stall — fresh reboot of same binary+driver cycled matches
normally (LEFT FIGHT every ~4s driver-time). NOT a clean-port
regression from the byte2 fix or instrumentation. Consistent with
the audit's "faithful wait / missing external trigger" verdict —
the 0x300→0x700 announce exit needs an external agent (task/script
op or post_battle_dispatch path) that occasionally never fires.

## Tag collision found during this hunt
My ev_op_oob/ev_op27 probes used decomp tags 70/71 — COLLIDED with
menu.c battle-frame probes (70=DAT1 probe, 71=0xdead, 72=0xbeef,
73=0xcafe, 74=0xf00d). Renumbered to 75/76 (commit c02a4fdf).
