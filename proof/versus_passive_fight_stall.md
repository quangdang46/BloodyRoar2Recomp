# Versus passive-fight stall — second stall class (2026-12-03, :4773)

## Specimen

Fresh versus match (post-restart, dpad-mash driver `cd059583`) sat in
`gs=8 ph=8` for **~530k frames (~25 min game time)** without exiting the
fight phase — versus rounds cannot legitimately run that long. The
driver logged `FIGHT REACHED` once and never `LEFT FIGHT`.

Distinct from `versus_announce_stall_4773.md`: that specimen froze at
battle-config announce (`+0xb4=+0xb6=0x0300`, `DAT1=8`). This one has
`gs=8 ph=8`, `sig=(2,1)`, `+0xb4..+0xb7` zero — the battle phase is
"active" but both fighters are passive.

## Signature

- `decomp_trace` `evop` (tag 60): **49,116 consecutive entries, ALL
  op=2** over ~2M ring entries — both motion objects
  (`0x801F5328`, `0x801F5440`) emit a single parked `op2 -> npc=0`
  dispatch per call at fixed pcs (`0x80072D5A`, `0x800D8756`). No
  attack/hit/walk animation ops at all.
- Versus records (`0x801C47C0+idx*0x235C`) still mutate: per-fighter
  anim frame counters at ~`+0x1BFA` wrap normally, first-u32 fields
  tick — the battle sim runs; the fighters' action state machines do
  not advance.
- `0x1f800000` state block actively changes (double-buffered record
  ptrs at +4/+8, camera/pos floats +0x28..+0x44) — game loop healthy,
  frame counter advancing (~350 fps). Not a CPU wedge; a logic stall.

## Evidence

- RAM dump: `/tmp/ram_stall2.bin` (2 MB, captured at frame 618532)
- State snapshot: `/tmp/stall2_state.json`
- Prior stall dump: `/tmp/wedge_4773.json` (unrelated frame_stall from
  poke-induced op>=48 OOB — see ev_op27 proof)

## Assessment

- **Not poke-induced**: the op2-only state was observed ~60 s after
  `FIGHT REACHED`, before any memory pokes on that instance.
- **Not obviously the announce class**: different phase signature.
- Candidates: (a) another faithful-wait for an external trigger the
  clean port doesn't reproduce (same family as announce stall);
  (b) dpad-mash inputs steering both fighters into a cornered/stalemate
  state the AI-vs-AI... no — versus is 2 human pads, no AI;
  (c) a genuine clean-port divergence in fight-end detection
  (timer/KO check never fires).
- op27 verification pokes on the PREVIOUS instance are unrelated —
  this stall developed naturally.

## Next steps

- Fresh soak (:4773, same binary + dpad driver) running — watch whether
  ph=8 stalls recur and how quickly.
- If recurrent: diff versus records vs a healthy fight to find the
  stalled state-machine field (round timer, hit-connect flags,
  action-state ids at record+0x1BFA region).
- The op2-only parked stream itself is worth decoding: which anim id
  owns pc `0x80072D5A`-class entries, and what should advance it.
