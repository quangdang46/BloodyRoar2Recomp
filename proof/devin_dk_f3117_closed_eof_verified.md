# devin_dk — f3117 wedge closed + past-EOF CD verification

## f3117 wedge — CLOSED (commit 0209dc52)

Root cause: the re-enabled `cpst_8019a00c` CPS rows in `game/clean_cps.map`.

- The "poisoned" register pair `{ra=0xBFC06694, s0=0x20000001}` was never
  corruption — it is the live register file of the `cd_cmd_sequence`
  (guest 0x8019A00C) coroutine. `cd_read_param_set` (game/cd.c:2283-2316)
  calls `cd_jal(0x8019A00C, 0x80199F64)` with `a0=0x20000001` (flag) and
  `a1=0x801FEB28`; those exact values appear in the parked ctx slots
  (scratchpad 0x1F8003F8/3FC = real save, 0x801FFF88 = mirror).
- With the a00c rows CPS-enabled, the coroutine's IRQ/resume timing
  diverged: it got resumed at the wrong continuation, eventually reaching
  the OpenBIOS trampoline epilogue (`func_1FC06634`, jr-ra @0xBFC066A8)
  with s0=0x20000001 live → `lw ra,52(s0)` at 0x20000035 → ADEL at f3117.
- Re-retiring the 8 rows (0x8019a00c/038/040/048/050/058/060/074) restored
  correct coroutine semantics. Verification: :20860 sailed past f3117 to
  f67689+ (~11 min gameplay, live CD streaming, zero fatals).

### Side findings (all committed)

- `ea03905f` — clean_table cost=0 for self-charging CPS bodies: CPS
  transliterations already charge per-insn `psx_cyc_*`, so flat `e->cost`
  double-charged them (780 CPS rows + 40 port wrappers zeroed). Kept as a
  faithfulness fix even though it was NOT the wedge cause.
- `0e57110b` — cherry-pick of p17's f5732f52 swctx op2 gpr10b call-site
  stash, merged with my op11/op3/op7 probes in interrupts.c.
- Scratchpad note: parked ctx lives at 0x1F8003F8/3FC; mprotect-based
  gwatch only covers main RAM (0x1F800*** invisible) — explains gwatch
  TOTAL=0 on the poison slots.

### Open debt

The CPS IRQ-timing divergence that made the a00c rows un-portable is
UNRESOLVED — p17 spawned a divergence-hunt agent diffing
CPS-vs-generated IRQ semantics (check placement / resume coverage) for
the faithful fix. Until then the rows stay retired.

## Past-EOF CD read — VERIFIED faithful (6958abb8)

Live injection on scratch instance :20870 (same build, headless):

1. `write_ram` SetLoc 99:59:59 → lba = (99*60+59)*75+59-150 = **449834**
   (far past disc end; BR2 EU ≈ 270K sectors).
2. `write_ram` ReadS (0x1B) → command history shows `0x02` exec @f8767,
   `0x1B` exec @f8781.
3. First `read_sector_at` at lba 449834: `iso_read_sector` fails,
   `lba >= iso_sector_count` → error path:
   - `response_push(stat|CDSTAT_ERROR)`, `response_push(0x80 NOT_READY)`
   - `set_irq(CDIRQ_ERROR)` → **irq_flag observed 0x05 (INT5)** in
     cdrom_trace_dump @f8781
   - `stop_read_stream()` → `reading:0`, `read_cmd:0x00`,
     stat cleared READ|SEEK|PLAY → stat=0x02 (MOTOR only)
4. **No fabricated sector**: cdrom_sector_history shows zero entries at
   lba>400K — nothing zero-filled into the data ring.
5. Game's CD driver consumed the 2-byte error response (resp_read=2) and
   acked INT5 via 0x1F801803 idx1 — normal hardware error handling.
6. Instance kept running to f17640+ — no wedge from the error path.

Contrast with pre-fix behavior (:20744): zero-fill+INT1 let the game
stream ~12K sectors past disc end forever → soft-lock.

XA withhold gate (mode bit6 xa_enable, cdrom.c:1664) is exercised
continuously: sector history shows `xa_file=1, xa_submode=0x64,
xa_coding=0x01` sectors with `data_delivered=0, skip_reason=1` —
audio+realtime XA sectors correctly withheld from the CPU ring while
mode=0xCA (bit6 set).

## Runtime instances

- :20860 — primary survivor, frame 67689+ and climbing (detached).
- :20870 — EOF-verification scratch, frame 17640+, healthy post-injection.
