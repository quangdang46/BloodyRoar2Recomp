# gs=4 scene_entry wedge — root cause & resolution

## Symptom
Lanes stuck at `gs=4 ph=0` for 800K+ frames: `scene_entry(0x80010000,0,1)`
(game/game.c:1824) demo/attract loop never exits. CD streams XA audio
(mode 0xE0, seek 46:26:29 loop) but the channel-table consumer never
completes.

## Evidence chain (lane :4818, pre-fix binary)
- `blk_io_retry` -> `mc_date_serial_cmp` -> `cd_channel_poll` waits for
  entry[0x801fc6ac=0] state==2; entry0 frozen at state=3 (>30 min).
- Channel table @0x801fc6c0: a4=a8=30 entries queued; entry[30] (write
  cursor) state=0 — `cd_mc_state_machine_cps` re-initializes it every
  frame (~55 Hz, 2.7M clean_stats hits) but never activates it;
  `cd_dir_entry_finalize` fired only 6 times ever.
- wtrace: SM stores entry30 template each frame (ra=0x80199698), then
  issues CD/device regs *0x1f801018=0x20020843, *0x1f801020=0x1325 —
  command completion never arrives.
- `pad_state_refresh` never runs (0x1f80006c stays 0): the loop never
  reaches `display_frame_present`, so demo-exit pad check
  (`0x1f80007c & 0x850`) can never fire — input cannot unstick it.
- Only `build/` (HEAD) lanes wedged; `build-macos/` lanes passed gs=4.

## Root cause
`cd_mc_tail_cps` entry switch routed `cpu->pc=0x80199B10` dispatches
through `bAFC`, re-executing the 0x80199AFC block before B10's status
store. Direct B10 dispatch happens on IRQ resume inside AFC — a
timing-dependent corruption that wedged the memcard-status path
(0x801BCC88) and starved channel-entry completion.

## Fix
Commit `2e7f5a36` — route 0x80199B10 entries to `bB10` directly.
Peer-verified: fresh lane reached gs=6/ph=1 in ~2 min.

## Resolution
Rebuilt `build/`; relaunched :4818/:4819/:4890/:4899 on fixed binary.
