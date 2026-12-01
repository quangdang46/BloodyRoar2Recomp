# R31 — Save path (post-R30): BIOS card-event pump hits wild dispatch `0xBFC00E66`

## Status
:4724 (arcade lane, R30-fixed binary `240c6c59`) drove the auto-save drain end-to-end
through the corrected `bu00:BESLES-01722` path. File open proceeded past the old
err-0x13 wall; card scan + `B0/0x32` opens + `B0/0x4D` reads + `B0/0x07`/`0x20`
event traffic all flowed (mc_cmds 114→155). Then the emulator **fatal-halted**:

```
FATAL: DISPATCH FATAL: misaligned target 0xBFC00E66
  aligned form: 0xBFC00E64
  cpu->pc:      0x00000000   $ra: 0xBFC00E66   $t9: 0x000000B0
  $a0: 0xF4000001  $a1: 0x00000100  $a3: 0x00004000
  COP0_EPC:     0xBFC0766C   COP0_SR: 0x40000401
```

Host stack at halt: `memcard_file_flow → mc_data_write → mc_file_cmd →
bios_svc6 → psx_dispatch_impl → psx_unknown_dispatch → psx_fatal_halt`.

## What the BIOS was doing
OpenBIOS (runtime BIOS = `build-macos/bios/openbios.bin`, not SCPH1001):

- `0xBFC07604` = BU card-event wait/pump: spins on `*(0x4C00)` pending flag,
  scans 4-slot queue `0xAE9C..0xAEAC`, calls `0xBFC07578` per entry.
- `0xBFC07578` = `mcResetStatus`-class helper: `undeliverEvent(0xF4000001,
  {4,0x8000,0x2000,0x100})` ×4 via `jalr $s0`(=0xB0, t1=0x20).
- `0xBFC00D60` = BU file-op pump: iterates 16 slots @`0x4E28` (0x20 stride),
  per-slot predicate `jalr $s4` (fixed cbs `0xBFC00514`='R'/`0xBFC00520`='W'
  xori tests), issues `B0/0x4E` (mcAllowNewCard) + `B0/0x4D` (mcReadSector via
  `0xBFC00CFC` which sets `g_buOperation[port@0x4BA4]=1` first), services the
  event wait between slots. Callers `jal` at `0xBFC0178C`/`0xBFC017A4`.
- dispatch_tail ends inside `firstStageCardAction`'s undeliverEvent block —
  i.e. the fatal fired while the BIOS was mid card-event bookkeeping, with
  a0/a1 still holding the last `undeliverEvent(0xF4000001, 0x100)` args.

## The corruption
`0xBFC00E66 = 0xBFC00E64 + 2`. `0xBFC00E64` is the correct return address for
`jal 0xbfc07604` at `0xBFC00E5C` inside `0xBFC00D60`. The bad value sits in a
guest stack slot (`RAM[0x801FEC34]`); the kernel copy holds the correct
`0xBFC00E64` (`RAM[0x80009064]`). COP0_EPC parked at the wait-loop scan
(`0xBFC0766C`) — i.e. an IRQ/exception interrupted the spin, and the
resume/return path produced ra+2 → wild `jr ra` → misaligned dispatch fatal.

## Assessment
Same failure *class* as the versus-record wild-jalr wedge (context/IRQ-path
state corruption → wild control transfer), different surface: here it is the
BIOS kernel's exception/event return inside the card pump, not game record
restore. SIO state at halt was quiescent (pace_state all-idle, i_stat=0,
5 reads short of done) — the corruption is upstream of any further card I/O.
Whether it is (a) a residual of the IRQ-globals/ctx-gen machinery fixed for
the versus wedge, or (b) a distinct BIOS-path bug, is open. :4730 ran the same
card traffic (mc_cmds=190) without fataling — not deterministic on this path.

## Next
- Restart :4724 on the same binary; drive the drain again to test
  reproducibility of the wild dispatch.
- If it reproduces: capture the exception/return path (EPC/SR/ra chain) at the
  moment ra picks up +2 — suspect the exception-resume or IntRP dispatch.

## Lead: HLE DeliverEvent nested-call ra redirect (bios_hle.c:237-256)
The HLE tier services `deliverEvent` (B0/0x07) itself. For EVMD_CALLBACK
EvCBs it does a nested guest call: `cpu->gpr[31] =
psx_bios_image.deliver_event_ret` (the kernel's real post-jalr site), then
`psx_dispatch_call(cpu, func, deliver_event_ret)`, then restores saved_ra.
If `deliver_event_ret` is miscomputed, or the nested callback's return
interleaves badly with the surrounding LLE BIOS execution, ra can pick up a
wrong value — a +2-class corruption matching 0xBFC00E66. The fatal fired in
the LLE BU pump right after firstStageCardAction's undeliverEvent block —
the same event-delivery neighborhood. Repro will confirm whether the wild
ra originates in this HLE->LLE handoff.
