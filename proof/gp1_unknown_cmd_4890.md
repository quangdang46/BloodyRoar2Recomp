# GP1 cmd-0x09 write — lane :4890 (frame 61799) — RESOLVED

Lane :4890 (build/ binary) halted with:

```
FATAL: GPU GP1 unknown command 0x09 (word 0x89460123)
```

Lane state at death: `gs=8 ph=3`, `clean_fallback_stats`/`gen_fallback_full`
clean — NOT a clean-port regression; genuine guest→GP1 traffic.

## What the gp1_dump fields actually mean (correction)

`pc`/`func` in gp1_dump entries are `g_debug_last_store_pc` /
last-func **globals** — the most recent unrelated store, NOT the
instruction that wrote GP1. `pc=0xBFC205FC` disassembles to
`sw $s0, 16($sp)` inside OpenBIOS `deliverEvent` (generated/
OpenBIOS_full.c:220581) — a stack store, meaningless here.
`func=0x00002970` likewise stale.

The reliable fields:

| field | value | meaning |
|---|---|---|
| val   | `0x88460123` / `0x04000000` / `0x08462123` / `0x89460123` | GP1 word |
| cpu_pc| `0x801931C4` | `cd_queue_drain` — the deferred-call queue pump (game/cd.c:10696) |
| ra    | `0x8019B024` | `cd_cb7_run` continuation — DMA-done callback context |
| epc   | `0x8019A600`/`0x8019A648` | inside `vsync_wait_n` — VSync IRQ was in flight |
| a0/a1 | `0x801FB5FC`+0x60 stride | queue ring entries @0x801fae70 (stride 96) |

So: the game's deferred GPU-command queue (`cd_queue_push`/`cd_queue_drain`,
ring @0x801fae70 stride 96, fn/data/arg + payload) was being drained from
the CD DMA-done callback while a VSync IRQ was parked in `vsync_wait_n`.
Queued fns observed in `gp_call_ring` at the same frame:
`gpu_draw_env_dma` (0x80192944), `gpu_tag_cmd_store` (0x80192E00,
a0=0x05000800), `gpu_reg_cells_init` (0x80192E78), `cd_queue_push`,
`gpu_mode_regs_apply` (0x80193424).

## The words decode as real GP1 commands

cmd = bits 24-29 (`& 0x3F`, matches HW 6-bit field; bits 30-31 ignored):

- `0x88_460123` → cmd 0x08 = display mode (VALID; bit31 is outside the
  command field — masked off, same as HW)
- `0x04_000000` → cmd 0x04 = DMA direction (VALID)
- `0x08_462123` → cmd 0x08 (VALID)
- `0x89_460123` → cmd **0x09** = **GP1(09h) Set VRAM Size (v2 GPU)** — a
  REAL defined command, not corruption. param bit0 = 1 → requests 2MB
  VRAM mapping.

Per psx-spx/psx.wiki: GP1(09h) exists only on the v2 (208-pin) GPU —
which is what we emulate (`gp1_get_info` case 7 returns version 2).
Retail consoles have 1MB VRAM; no released game meaningfully addresses
VRAM Y>=512, so the flag is observability-only for now.

Writes clustered frames 61235, 61797-61799 (~35 anomalous writes) — a
per-queue-item display reconfig burst right before the fatal. The
0x08↔0x09 cmd difference is bit24 — one bit of a computed/paked word,
consistent with a queue element whose top byte carries flags+cmd.

## Resolution

`psxrecomp/runtime/src/gpu.c` `gpu_write_gp1`:

- Added `case 0x09: gp1_vram_size(val)` — records `gp1_vram_2mb = val&1`
  (new static, documented; 1MB mirror indexing unchanged since retail
  HW has 1MB VRAM and Y>=512 is never meaningfully addressed).
- `default:` changed from `psx_fatal_halt` to **ignore** — undefined
  GP1 commands (0x0A-0x0F, 0x20-0x3F incl. the v1-only GP1(20h)) have
  no hardware effect; the GPU has no fault path. The gp1_dump MMIO ring
  still records every write, so genuinely corrupt streams (e.g. the
  earlier 0xBFC053C4 pointer-leak crash, N+201) remain auditable
  post-mortem — the fatal added no observability the ring lacks.

Build: `build/` make clean. Lanes on the old binary can still hit this
fatal; :4890 stays dead (debug server live, ring intact).

## Related dead lane

:4893 — different signature: `FAIL-FAST unknown dispatch:
addr=0x03E00008 ra=0xBFC06694` at boot (OpenBIOS dispatch-seed gap,
pre-dates today's ports).
