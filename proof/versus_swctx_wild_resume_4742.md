# versus :4742 wild-resume wedge — SwitchContext consumed TCB resume 0x040C1C5C

## Specimen

Lane `:4742` (versus_fight_mash_pb.py + VERSUS_A4_RESET=1, R38+cs:1 build,
headless, memcard `/tmp/saves_4742`). Frame counter froze at **1831625**
(~1.83M frames / ~7h soak). Emu pid 35097 stayed alive at 0.7% CPU with
debug port responsive — the debug-port survival patch doing its job.

Full diagnostic bundle: `proof/wedge_versus_swctx_4742_f1831625.json`
(stall-detector auto-dump), `proof/vrr_4742_tail.json` (vrr_trace tail).

## Terminal state (get_registers / freeze_check)

- `pc=0x00000000`, `psx_cycle_count` frozen at 1247013349804,
  `dispatch_count=0`, `paused=0` — terminal park, not a live loop.
- `cop0_epc=0x8019A648` (inside `vsync_wait_n`, cd.c region),
  `cop0_cause=0`, `ra=gpr31=0xBFC06694` (**SwitchContext**),
  `sp=0x801FFFF0`, `hi=0xFFFFFFFF`, `lo=0xFFF66780`.
- `exception_entries == esc_fired == rfe_mark_total == 7878473`
  (~4.3 IRQs/frame — heavy CD streaming rate, versus norm).
- cdrom_state at freeze: `reading=1`, `read_cmd=0x1B`,
  `read_msf=[0,0,4]`, `stat=0x22`, `int1_pended=32083`,
  `int1_pending_now=0` — a sector read was in flight.
- Last event_ring entries: IRQ_DELIVER `istat=0x1 aux=0x8019A648`,
  then DMA_KICK/ENQ/DMA_DONE/DEQ burst, then ~65K cycles of unlogged
  execution to the park.

## Dispatch miss (the kill shot)

`unknown_dispatch_log` — exactly **1** miss ever on this lane:

```
addr=phys=0x040C1C5C  ra=0xBFC06694 (SwitchContext)
a0=0x8000001C  a1=0x801D71C0  frame=1831625
```

`wild_tcb_ring` (1 entry, same cycle/frame): `site=1`
(psx_unknown_dispatch), `pcb=0x00008FD0`, `tcb=0x00008FE0`,
`slot_resume=0x8019A648`, `slot_ra=0xBFC06694`,
`slot_sr=0x40000404`, `slot_cause=0x400`, `epc=0x8019A648`.

So: the guest kernel's SwitchContext restored a thread context whose
resume PC was **0x040C1C5C** — a wild KUSEG value — and the dispatch
miss fail-fast parked the emu. The "current" PCB/TCB chain at
phys 0x108/0x8FD0->0x8FE0 holds small offset-style values, not pointers
(kernel handle encoding; the slot fields still decode sanely:
resume=0x8019A648 = live epc).

## What it is NOT

- **Not the a4/picker latent bug**: `g[0xa4]=0` (A4-CAP reset healthy),
  `g[0x98]=0x05` in-range. The versus_draw accommodation held.
- **Not the record-restore wild-jalr** (`proof/versus_record_restore_wild_jalr.md`):
  vrr_trace tail shows only `rrb_entry` record *builds*; last
  `vrr_entry`/`vsc_entry` was ~90M cycles (~160 frames) before the
  freeze. No `victory_record_restore`/`versus_stage_commit` in the
  window. Different dispatch path too: that bug went through
  `prim_task_run -> call_guest4`; this one went through the kernel
  SwitchContext resume slot.
- **Not an IRQ-loss wedge**: `int1_pending_now=0`, `sio_irq_pending=0`,
  `i_stat=0` — no stuck IRQ at park time.

## Pre-freeze context-switch storm (sp_ring, frames 1831620-1831625)

A 3-hop SwitchContext cycle repeated ~17x (~3-4x/frame):

```
0x801BDD30 -> 0x801FFF60  tgt=0x000027AC ra=0xBFC06694   (IRQ stack top)
0x801FFF60 -> 0x00008548  tgt=0x00001F6C ra=0x0000293C   (low ctx)
0x00008548 -> 0x801BDD30  tgt=0x8019A87C                  (cd_intc_dispatch)
```

The `sp=0x8548 / tgt=0x1F6C / ra=0x293C` hop also appears at frame 502
boot (swctx_ring, tcb=0x801A3108/0x801A31E0 valid ptrs) — likely the
kernel idle/main context, i.e. probably normal. The ring only reaches
back 5 frames; whether the storm is elevated vs baseline is unknown.

## Open questions (peer domain — kernel ctx machinery)

1. Which TCB's save+128 slot held 0x040C1C5C, and who wrote it? The
   value is not in the 0x801A3000-0x801A5000 TCB region (scanned);
   candidates: guest BIOS save path, a game thread-context block, or
   versus/record data splatter.
2. Is 0x040C1C5C recognizable data (record blob / float pair / misaligned
   read of hi/lo slots)? hi=0xFFFFFFFF lo=0xFFF66780 at park don't match.
3. IRQ-storm correlation: 4.3 exceptions/frame is heavy; if the storm is
   abnormally elevated in versus+CD-streaming, an IRQ-reentrancy bug in
   save/restore could be the corruptor.

## Lane actions

- `:4742` emu killed and restarted on the same R38+cs:1 binary;
  driver loop re-spawned. Soak continues.
- `:4740` (arcade+drain) and `:4741` (boot cycles) unaffected — still clean.
