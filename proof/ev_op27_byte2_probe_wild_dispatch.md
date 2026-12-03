# EV op 27 (byte2_probe_commit) wrong-return -> wild dispatch 0x80122DE8

## Specimen
FAIL-FAST `unknown dispatch: addr=0x80122DE8 phys=0x00122DE8 ra=0xBFC06694`
(reproduced on :4771, frame ~3174-class versus mash).

## Root cause — clean-port misread of guest delay slot
`byte2_probe_commit` (game/menu.c, guest @0x8017CF6C, EV op-table
0x801B4E68 slot 27) returned `0x801F0000` on every path. Disasm
(disc/SLES_017.22, mipsel-none-elf-objdump) shows ALL paths converge on
`0x8017CFD8: jr ra` whose **delay slot is `addiu v0,a2,2`** — the real
return is `a2+2` (2-byte op advance). The `lui v0,0x801F` values are
store bases for `sh -> 0x801F02F4/0x801F02F6`, clobbered by the delay
slot. An earlier port mistook the lui base for the return value.

Second port bug: operand byte. Guest `lhu v0,0(a2); sll16; sra v1,24`
extracts `sx8(pc[1])`; the port read `MBS8(desc+2)` (pc[2]) — wrong
sub-op dispatch AND wrong store target.

## Kill chain (all verified live on :4771)
1. ev_stream_dispatch reads op=27 at stream pc 0x800E0D38
   (decomp_trace evop mode=27, motion=0x801F5440).
2. Port returns npc_g=0x801F0000; dispatcher stores it to
   motion+0x84 and continues (guest-faithful loop).
3. Next iteration reads op = *(0x801F0000) = 0xA0 = 160.
4. Guest op table 0x801B4E68 has exactly 48 entries ending at
   0x801B4F28, where the 192-entry flag-name string-pointer table
   begins (EXE-verified, RAM matches EXE — no corruption).
   table[160] @0x801B50E8 = 0x80122DE8 = "COUNTER" string ptr.
5. `call_guest4(0x80122DE8, ctrl=0x1F8001F0, motion=0x801F5440,
   pc_g=0x801F0000, a3=0)` — wildfn_check did not flag the string
   pool; gpr[8]=fn explains crash-time t0=0x80122DE8.
   psx_dispatch_call -> FAIL-FAST unknown dispatch.

This also explains why wildtgt_ring stayed empty: the wild value
entered via call_guest4's `fn` argument -> psx_dispatch_call, not via
any instrumented `cpu->pc` producer.

## Evidence
- decomp_trace seq 7355/7356 on :4771: `evop mode=27 dst=0x800E0D38
  len=0x801F0000` then `ev_op_oob mode=160 dst=0x801F0000
  len=0x80122DE8`.
- wildfn_ring seq0: fn=0x80122DE8 ra=0xBFC06694 pc=0 a0=0x1F8001F0
  a1=0x801F5440 a2=0x801F0000.
- RAM dump /tmp/ram_4762_crash.bin: 0x801B50E8/0x801B5194 hold
  0x80122DE8 inside the contiguous 192-word string-ptr table
  0x801B4F28..0x801B5228; EXE bytes identical (no splatter).
- Stream bytes @0x800E0D38: `1b 01 00 02 ...` -> op=0x1B, sub=0x01.

## Fix
game/menu.c byte2_probe_commit rewritten to the verified semantics:
sub=sx8(desc+1); arg==1 stores MB16(rec+36) to 0x801F02F4 iff
MBS8(0x1F8000B1)==0; arg==0 stores (MBS16(rec+36)+15 if neg)>>4 to
0x801F02F6; every path returns desc+2.

## Instrumentation added (kept)
- src/clean_bridge.c wildfn_check: flag fn in SLES string-pool phys
  range 0x11E800-0x126170 (call_guest4 data-target tripwire).
- game/resolve.c ev_stream_dispatch: op>=48 (past the 48-entry guest
  table) records decomp_trace tag 75 "ev_op_oob" {pc_g, motion, op, h} (renumbered from 70 — collided with menu.c battle-frame probe)
  before dispatch.
- event_ring.c: tag 75 name; op27 result probe = tag 76 "ev_op27" (renumbered from 71 — same collision).

## Post-fix verification
- Headless versus soak :4772 (pre-disc-packaging binary with fix):
  frame ~5.86M, zero wild dispatches (pre-fix died at ~7.3k decomp
  entries). op27 is scenario-rare; direct re-fire not yet observed but
  the port now returns desc+2 per disasm.
- GUI .app (dist/Bloody Roar II Recompiled.app, packaged via
  scripts/package_macos_app.sh + settings.toml skip_launcher=true):
  boots straight into game, no launcher; stable at frame ~875k+.

## Runtime verification (2026-12-03, :4773)

op27 never fires under combat-only versus mashing — the sig stream
`1b 01 00 02 03 01 12 10/11...` exists in EVERY roster .ANI file at the
same relative offset (verified: all 44 char files in Game.bin, e.g.
MAR1P.ANI+0x3c4) but belongs to an animation the fight driver never
reaches. Two verification routes were used:

1. **Memory-poke dispatch** — located the two live motion objects via
   `evop` tag-60 records (src=motion), found the op27 sig in each
   fighter's loaded blob by scanning guest RAM for the byte pattern,
   then spam-wrote motion+0x84 (MO_STREAM) via write_ram so
   ev_stream_dispatch re-entered the stream at the op27 byte.

2. **Result — fix confirmed at runtime.** decomp_trace captured
   `ev_op27`/`evop` mode=27 entries, ~910 hits in one window:
   `dst=0x80072C18 -> len=0x80072C1A` = **npc_g == desc+2** exactly as
   the port specifies. The following ops decoded cleanly
   (op0 branch -> 0x80072D3C -> ops 7/10/10/4/5/12 -> op2 end), i.e.
   the dispatcher advanced normally and the injected stream ran to
   completion with zero wild npc_g and zero ev_op_oob. Pre-fix the
   same dispatch returned 0x801F0000 and died two ops later.

Caveat: the poke is artificial (real gameplay reaches this anim only
rarely), but it exercises the exact same code path — same
byte2_probe_commit port, same ev_stream_dispatch loop, same guest
stream bytes — so the return-value fix is now runtime-proven, not just
disasm-proven. The earlier op>=48 OOB seen during poking (op=180 ->
table[180]=0x80122E9C) was poke-induced garbage-stream decode, not a
new bug; ev_op_oob tripwire caught it as designed.

## NATURAL-FIRE VERIFICATION (post-card-fix soak, :4773, frame ~183k)

After the versus stall root cause was fixed (corrupt .mcd -> 0xFF config,
commit dc4a7dbf), versus matches actually complete and the fighters cycle
real anim streams — giving op27 its first NATURAL fires (no poking):

- **80 `ev_op27` hits** in the decomp ring scan, **zero** `ev_op_oob`,
  `wildfn_check`, or `wildtgt` events.
- Every hit returns sane stream pcs: `dst`/`len` pairs in the real EV
  stream region (0x80073110, 0x80077DEC, 0x800D0A1C, 0x800D67D8,
  0x800D6818, ...) with `len == dst + 2` — exactly the `a2+2` /
  `desc+2` semantics of the fixed port. `src` = the live motion objects
  0x801F5328 / 0x801F5440.
- Pre-fix the same dispatch returned 0x801F0000 and died two ops later
  via OOB table read -> call_guest4(0x80122DE8) -> FAIL-FAST.

The byte2_probe_commit fix is now verified under natural gameplay
conditions, not only via the artificial motion+0x84 poke. The versus
mode is healthy end-to-end: matches run to completion ("LEFT FIGHT"
cycling in the driver log) with op27 firing repeatedly and cleanly.
