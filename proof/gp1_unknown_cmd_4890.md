# GP1 unknown-command FATAL — post-mortem of lane :4890 (frame 61799)

Lane :4890 (build/ binary, started 06:15) halted with:

```
FATAL: GPU GP1 unknown command 0x09 (word 0x89460123)
```

Lane state at death: `gs=8 ph=3` (battle/transition zone), frame frozen
at 61799, `clean_fallback_stats`/`gen_fallback_full` clean — NOT a
clean-port regression; the write is genuine guest→GP1 traffic.

## Call chain (gp1_dump ring, newest-first)

Every anomalous GP1 write shares one signature:

| field | value | meaning |
|---|---|---|
| val   | `0x88460123` / `0x04000000` / `0x08462123` / `0x89460123` | GP1 payload |
| pc    | `0xBFC205FC` | store PC — inside OpenBIOS `deliverEvent` (seed label @ `0xBFC205E4`) |
| func  | `0x00002970` | fn attribution (vs `0x29CC` for normal BIOS display writes) |
| ra    | `0x8019B024` | return addr = `cd_cb7_run` block `0x8019B01C` — the `jalr v0` DMA-channel-done handler callback (game/cd.c:10014) |

Normal per-frame BIOS traffic (func `0x29CC`, ra `0xBFC06694`) writes
`0x05000800` (display mode) + `0x04000002` (DMA dir) — unaffected.

## Pattern

Anomalous writes cluster at frames 61235, 61797, 61798, 61799 — a burst
immediately before the fatal. They alternate:

- `0x88460123` → GP1 cmd `0x08` = display_mode (VALID), payload `0x460123`
- `0x04000000` → GP1 cmd `0x04` = dma_direction (VALID)
- `0x08462123` → cmd `0x08` (VALID), payload `0x462123`
- `0x89460123` → cmd `0x09` (**INVALID** → `psx_fatal_halt`, gpu.c:6142)

The `0x88`/`0x89` pair differs by ONE bit (bit 24, cmd field lsb). The
low payload bytes vary (`0x460123`, `0x462123`, `0x5C0123` seen) — look
like packed display coordinates, i.e. the game is programming display
parameters through a BIOS service invoked from the CD DMA-done handler
callback.

## Interpretation

- This is NOT a clean-C port bug: the store executes inside OpenBIOS
  (`deliverEvent` path) on behalf of a game callback; game-side state was
  healthy (CD streaming, zero fallbacks).
- Two candidate root causes, unresolved:
  1. **OpenBIOS forwards a game-supplied value to GP1 without encoding
     the command field** — real SCPH1001 BIOS would mask/encode it;
     OpenBIOS writes it raw, and a data bit leaks into bits 24-29.
  2. Genuine guest bug / rare race producing `0x89` — but the alternating
     valid/invalid pattern over ~35 writes suggests systematic, not random.
- Real hardware ignores undefined GP1 commands; our `gpu_write_gp1`
  fail-fasts (deliberate, per session-67 convention — that crash WAS a
  real bug). Whether cmd `0x09` should be tolerated here is a runtime
  faithfulness question, not a game-port question.

## Reproduction difficulty

Rare: 1 fatal write in ~35 anomalous writes over 4 frames; requires the
same gs=8 ph=3 path (versus/battle transition with memcard/SIO activity —
gp_call_ring shows `dev_cmd_round_dispatch` SIO polling at death).
Lane is dead but debug server stays live; gp1_dump ring retains the
full 126,877-write history (`newest:1` for tail).

## Related dead lane

:4893 also dead — different signature: `FAIL-FAST unknown dispatch:
addr=0x03E00008 ra=0xBFC06694` at boot (OpenBIOS dispatch-seed gap,
pre-dates today's ports).
