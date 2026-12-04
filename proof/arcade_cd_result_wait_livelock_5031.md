# :5031 freeze specimen — arcade-mode gs=8/ph=8, CD result-wait livelock

Date: session 73, HEAD `046fa15f` (includes `cd_kobj_init_b_cps`
yield-preserving re-land `62434a4b`). Headless lane `:5031`,
`versus_fight_mash_pb.py` driver (mis-navigated to **arcade/1P** — see
§6), `VERSUS_A4_RESET=1`.

Full dump: `/tmp/wedge_5031_manual.json` (all debug-server rings).

## TL;DR

Versus-style frozen-fight specimen **in arcade mode** (`sig=0x00,0x00`,
NOT versus `0x02,0x01`): `gs=8 ph=8` for 25+ min, fighters' 0x200-byte
ctrl structs **byte-identical** across samples (healthy lanes show
50–98 diffs/1.5 s), `battle+0x94` round timer frozen at 2782 with **zero**
gwatch writes. Frames advance at full speed; vblank/CD IRQs fire.

Main thread (TCB `0x00008FE0`) is **livelocked in the CD deferred
coroutine**: `sp_ring` shows an identical 3-switch loop every frame —
game stack `0x801BDD30` ↔ kernel idle `0x8548` ↔ back — resuming at
**`0x8019A87C` (`cd_irq_init_seq` entry)** each iteration. Stack residue
decodes the parked call chain (youngest→oldest):

```
cd_result_wait_a+0x170 (0x80196A3C)   <- parked: CD result wait
cd_cmd_issue+0xc8        (0x80196EDC)
cd_read_step_cb+0x260    (0x80198824)
cd_response_pump+0x3c    (0x80197A34)
cd_dma_chan_reset+0xac   (0x8019B88C)
cd_chan_full_init        (0x8019A814)  <- atomic port, on stack residue
cd_state_blk_restore     (0x8019AC04)
cd_state_blk_save        (0x8019ACA4)
cd_chan_cb_set           (0x8019B0FC)
cd_dma_chan_reset        (0x8019B7E0)
cd_irq_init_seq+0x10     (0x8019A88C)
cd_intc_dispatch+0xdc    (0x8019A9C8)
chan_job_pump            (0x801A0110)
```

`phase_hot{set:static}` window: **85% of wall time at `0x000029CC`** —
the kernel low-RAM context-restore (full GPR reload + `jr ra`), i.e.
constant SwitchContext ping-pong, matching the scheduler-spin signature.

## CD device state at freeze

- `pending.cmd=0x09` (Pause) `active=0 pending=0` — the Pause INT2
  **completed device-side** (`process_pending` ran: `pending.pending=0`).
- `reading=1 read_cmd=0x1B` — read stream still flagged (pause_drain
  path keeps `reading` until `pause_drain_finish`).
- `int1_lost=1`, `ring_dropped=91667`.
- Guest **still issues CD commands every frame** (cmd history tail:
  Setloc/ReadN/Setmode/Getloc exec+queued pairs at ~1–2/frame through
  kernel funcs `0x000029CC`/`0x00002970`) — the low-RAM CD driver pump
  is alive; only the game-side result consumer is parked.
- `I_STAT=0x2/0x3` (GPU+VBLANK only — **CDROM bit2 never pending**),
  `I_MASK=0xD`, `in_service=0x0001`, `maskC=0xae68`.

## Mechanism hypothesis

Same family as `cd_versus_consumer_stall.md` /
`arcade_spawn_phase_starvation.md` / `kernel_thread_wait_wedge.md`:
the Pause(0x09) completion INT2 fired device-side, but the notification
never satisfied the flag `cd_result_wait_a` polls — either the CDROM IRQ
(bit2) was lost between `fire_cdrom_irq` and guest INTC (I_STAT shows it
consumed or never presented), or `cd_intc_dispatch`'s handler chain
dropped it before the game's result flag. `cd_result_wait_a` then parks
the coroutine forever; battle state machine starves as downstream
symptom. NOT a `game/*.c` port defect per prior sessions' ruling.

## Relation to session-73 ports

`cd_chan_full_init` (0x8019A814, atomic port) appears in the stack
residue — expected: it is a normal frame in the CD pump call chain on
every healthy lane too. `cd_irq_init_seq` is the per-frame coroutine
entry (resume target), not evidence of mis-porting. The init_b CPS
re-land (`62434a4b`) runs once at CD init, ~15 min before the freeze —
timing argues against causation; the stall class predates it on older
builds (versus specimens :4773/:4742).

## §6 driver note

`versus_fight_mash_pb.py` reached `gs=8 ph=8` but `sig=0x00,0x00` — it
drove **arcade/1P**, not versus. The menu gate (`sig==(2,1)` → START)
is racy: sig bytes at `0x1f80009B/9C` are menu-cursor state during
`gs=5 ph=2`, not the mode selector, so START can fire with the default
arcade item still selected. :5004 (same script) DID land versus
(`sig=02,01`) — outcome is timing-dependent. Arcade coverage is still
valid; versus coverage lives on :5004.

## Healthy controls (same binary, same window)

| lane | mode | P1 struct diffs/1.5s |
|------|------|---------------------|
| :5004 | versus (sig 02,01) | 54 |
| :4801 | gs=8 ph=8 | 73 |
| :4895 | gs=8 ph=8 | 10 |
| :4899 | gs=8 ph=8 | 40 |
| :5031 | arcade freeze | **0** |
