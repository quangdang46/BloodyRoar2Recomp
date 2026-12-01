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

## R31 REPRODUCED + narrowed (frame 194697, :4724 run 2)

Identical signature: `$ra=0xBFC00E66`, `pc=0`, `t9=0xB0`, `a0=0xF4000001`,
`sp=0x801FEC38`, `COP0_EPC=0xBFC0766C`, `SR=0x40000401`. Crash report
`build-macos/psx_last_run_report.json` (copied `/tmp/r31_repro_report.json`).

**Fatal site decoded (openbios.bin disasm):**
- `0xBFC07604` = BU event-service fn: `addiu sp,-0x20; sw ra,0x1c(sp)` @0x610
  → writes ra=0xBFC00E64 to phys 0x1FEC34 (wtrace seq1586, frame 194695 ✓).
  `jal 0xBFC07578` @0x624; epilogue `lw ra,0x1c(sp)` @0x630 → `jr ra` @0x638.
- `0xBFC07578` region: `jalr $s0` @0xBFC075B8 with `s0=0xB0`, `a0=0xF4000001`
  (matches fatal regs t9=0xB0, a0=0xF4000001) — the A0/B0/C0 kernel-gate call.
  `last_store_pc=0xBFC075A8`, `last_func_addr=0x1FC0762C`.
- rwpc: `lw ra` @func 0x1FC0762C read phys 0x1FEC34 = **0xBFC00E66** (frame 194697).

**Writer exclusion (key narrowing):** armed-range wtrace ring (cap 262144,
only 1590 range-matching entries total) shows the LAST write to 0x1FEC34 was
the legit prologue `sw ra` = 0xBFC00E64. **No cpu->write_word/half/byte store
ever wrote 0xBFC00E66.** The +2 appeared via an UNTRACED path:
clean-C `guest_at()` port stores (bypass cpu->write_word — see crash_trace.c
comment), overlay/loader RAM installs, or host-side helpers.

**Repro #2 armed:** gwatch (mprotect page watch — sees clean-C writes with
host RIP + guest store_pc/ra) on guest 0x801FEC34 + rwatchpc rt=31 +
wtrace range + fatal_watch v3 (now dumps gwatch). Lane restarted; drain
driven by /tmp/repro_4724.py (cfg+0x22 gate + slot cells + flag).

## R31 repro #2 captured + instrumentation root-caused (frame 43143, :4724 run 3)

Second fatal, identical signature. Postmortem
`/tmp/fatal_postmortem_4724.json` (223KB). New evidence:

- wtrace ring (256 newest) shows the LAST traced write to 0x1FEC34 was still
  the legit `sw ra`=0xBFC00E64 by pc=0xBFC07610 (seq 572, func 0x1FC07604,
  sp=0x801FEC18) — the pump frame setup. The +2 store is again absent from
  every cpu->write_word path → writer is clean-C `guest_at()`, DMA memcpy,
  or another host-side RAM path.
- gwatch was armed=1 but **total=0, oor=242,816,182**: armed by
  /tmp/gs5_strike_4724.py at the SAME frame the fatal hit (gs==5 detected at
  frame 43143 = drain already in progress). ~90 frames too late — the
  corrupting window had passed before mprotect went up. lldb attach attempt
  for a host watchpoint hung on arm64 (killed, 0 CPU after 3min).

## New gate discovered: system_config+0x22

`memcard_poll_frame` (game.c:1534) early-outs unless
`*(char*)(_g_system_config_ptr+0x22) != 0`. On :4724 run 3 the byte at
0x801C1222 read **0x00** — flag=1 pending forever, drain cannot fire even at
gs5. Poking it to 0x01 reopens the gate (verified). auto_poke/flag pokes never
touched it — explains post-restart drains that "didn't fire". Versus lanes
never reach this path so the byte's provenance (config load? card-state
writeback?) is open.

## Instrumentation now armed for decisive capture (:4724, pre-next-gs5)

- `gwatch` {addr:0x801FEC00,len:256} — mprotect watch on the whole pump-frame
  page region; catches EVERY host writer (compiled sw, clean-C guest_at,
  DMA memcpy, memset) with host RIP + full guest reg context + ra_chain
  unwind. This is the only observability that sees clean-C stores.
- `rwatchpc_arm` lo=0x1FEC00 hi=0x1FEC80 rt=31 — reload-side watch.
- `wtrace_arm` lo=0x1FEC00 hi=0x1FEC80 — traced-path writes in frame region.
- `pin_4724.py` holds cfg+0x22=1 and flag=1 continuously; `fatal_watch`
  re-armed (freeze → full postmortem incl. gwatch ring via crash_trace).
- :4730 co-armed as secondary (gs5+flag1+gate open but drain not firing —
  its gs5 context may differ; deprioritized).

Expected outcomes: (a) gwatch entry names host RIP of the +2 writer →
`atos`/`nm` attribution → port bug vs runtime path; (b) zero in-range hits
while rwatchpc still sees the bad load → value arrives via non-store path
(context-restore struct copy, stale shadow buffer) → narrows to
psx_restore_state_escape / jmpbuf machinery.

## R31 ROOT CAUSE (repro#3 + frame-1217 deterministic repro, commits pending)

**Deterministic fast repro**: fresh boot fatal at frame 1217 (~90s) — no drain
needed; boot-time card init reaches buWriteTOCInternal -> mcWaitForStatus.
Signature identical: misaligned target 0xBFC00E66, $ra=0xBFC00E66,
COP0_EPC=0xBFC0766C.

**Frame math proven** (peer subagent + generated code):
- mcWaitForStatus = OpenBIOS_func_1FC07604, frame 32B, `sw ra,28(sp)`;
  post-prologue sp=0x801FEC18 -> ra slot = phys 0x1FEC34 EXACTLY.
- Caller buWriteTOCInternal = OpenBIOS_func_1FC00D60; jal site 0xBFC00E5C
  -> ra 0xBFC00E64 (only site producing that value).
- 0xBFC00E66 & 3 = 2 -> provably NOT a valid ra (all jal/jalr links are
  pc+8 on 4-aligned pc) -> corruption confirmed, not legit spill.

**gwatch repro#3 (armed frame ~6842, 232 entries)**:
- Only legit stores to 0x1FEC34: seq225/226 = sw ra 0xBFC00E54->0xBFC00E64
  via cpu->write_word (host rip -> psx_write_word_raw+0x6b4, slide 0xFE40000).
- NO recognized store ever wrote 0xBFC00E66 -> writer is untraced class:
  guest_at()/br2_st32/DB32 store, DMA memcpy, or pending-window-merged insn.
- Entries to 0x1FEC30 every frame resolve (slide 0xFE40000) to
  _br2eu_func_8015768C+0x1130 = GENERATED body region of guest 0x8015768C
  (frame 0x430) — clean port datetime_confirm_b EXONERATED (writes only to
  0x801bef60 dialog block). Generated prologue spills are faithful; +0x1130
  may be off-by-one-function (mc_confirm_dispatch/memcard_tick neighbors).

**CONFIRMED ROOT-CAUSE DEFECT — br2_guest_frame over-reservation:**
- mc_data_write (game/save.c:3929, guest 0x80167D7C): reserves
  br2_guest_frame(0x1100)=4352B; REAL prologue addiu sp,-240 (0xF0)
  (generated/SLES_017.22_full_27.c:19980). Over by ~0x1010.
- mc_data_read (game/save.c:4048, guest 0x8016809C): reserves
  0x488+asz+0x20 (~0x700+); REAL prologue addiu sp,-64 (0x40)
  (generated/SLES_017.22_full_27.c:22460+51). Over by ~0x6C0+.
- Effect: every call pushes guest $sp ~4KB deeper than HW -> nested BIOS
  frames (incl. mcWaitForStatus ra slot) land inside fixed cell region
  0x801FEBE0-0x801FEEA0 written every frame by untraced guest_at stores
  -> ra slot overwritten -> wild jr. Explains: no cpu->write_* trace,
  game-side writer, incrementing low-byte values (per-frame counter cell
  RMW aliasing the dword: 0xBFC00E64->65->66).

**gwatch blind spot documented**: kernel stack page 0x1FE000 is ultra-hot
(oor=12.3M faults/run); unrecognized insns (stp/rep-movs/SIMD) open
pending windows that merge in-range writes under first-writer rip;
global vfilter then rejects on first-word value. total=0 despite armed.
Peer implementing guest_at()-level write hook (clean_bridge.c) to catch
the untraced-writer class directly.

**Fix direction (Rule -1 faithful)**: real frame sizes + buffers at true
guest addresses (audit generated body — 0x1080 b40 cannot be stack in a
0xF0 frame; likely absolute BSS global). ~89 br2_guest_frame sites under
sweep audit vs generated prologues (peer subagent).

## RESOLUTION — commit 7dac66a8 (R31 fixed)

Faithful fix applied per generated-code buffer maps:

- `mc_data_write` @0x80167d7c (save.c): `br2_guest_frame(0x1100)` ->
  `br2_guest_frame(0xF0)` (real `addiu sp,-0xF0`, generated full_27:19980).
  Buffers remapped to real layout: `in`@fr+0xF4 (caller_sp+4, 12-word arg
  block p1..p12 — was only writing 8 words), `buf18`@fr+0x18 (0x28),
  `b40`@fr+0x40 (0x80), `bc0`@fr+0xC0 (8B). `mc_job_a_result_poll` arg5
  corrected to constant 0x80 (was slot word — semantic bug).
- `mc_data_read` @0x8016809c (save.c): `br2_guest_frame(0x488+asz+0x20)` ->
  `br2_guest_frame(0x40+asz)` (real `addiu sp,-0x40` + dynamic `sp-=asz`).
  `buf`@fr+0x18, `in`@fr+fn+4 = caller_sp+4, `buf-8` = real outgoing arg5
  slot fr+0x10. Slot-index bug fixed: `0x801b43e8+(chan&4)` ->
  `+((port!=0)?4:0)` (chan&4 was always 0). `memset(in,0,0x470)` dropped —
  the guest reads the arg area as-is.

Net effect: ~5.2KB of over-reservation removed; nested BIOS frames no
longer reach the 0x801FEBE0-0x801FEEA0 cell region.

### Verification (:4724, binary with fix)

- Lane rebooted pid 88332 (`PSX_STARVATION_TIMEOUT_US=0` — host loadavg
  ~115/10 cores was tripping the 4s starvation watchdog during boot;
  guest was executing fine, just starved).
- Save drain ran CLEAN: pin log `FLAG-CONSUMED drain started frame=8838`,
  card1.mcd + card2.mcd both written 22:38, lane continued to frame ~31K
  with zero fatal (previously R31 killed mid-drain).
- gwatch re-armed on 0x801FEC34 len=4 vlo/vhi=BIOS range; running binary
  includes peer's clean-store tap (cs:1) so any recurrence names writer.
- Status: soak continuing — R31 was non-deterministic; recurring drains
  via auto re-arm provide continued verification.
