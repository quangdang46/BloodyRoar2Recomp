# cd_dma_chan_reset — clean CPS port of guest 0x8019B7E0

Branch: agent/devin-cps-parents. Replaces the earlier synchronous
`cd_dma_chan_reset`, which was registered at dead mid-block addr
0x8019B7E8 (renames.map/fnmap.c) and could never see entry or
continuation dispatches — every call fell through to generated.

## Guest body (generated br2eu_func_8019B7E0, 11 blocks / 188B)

- `v0 = *0x801BDF00` (DMA callback-arm cell); `sp -= 24`, save ra.
- if `v0 == 0`: `jal cd_delay_3c` (ra = 0x8019B7FC).
- B7FC: `a0 = *0x801BDEB0` (channel blk ptr); `sh(a0+0x1AA) &= ~0x30`;
  bounded poll `v1 < 3841` re-reading `lh(a0+0x1AA) & 0x30` (MMIO
  0x1AA status bits via CDMMIO16), two `v1++` per iter matching the
  generated block split (POLLINC/POLLCMP/POLLSTAT).
- done: `v0 = *0x801BDEE8` (direct cb cell), `a0 = 0xF0000000`.
  - `v0 == 0` → `jal cd_bios_svc_07` DeliverEvent(0xF0000009, 0x20),
    ra = 0x8019B88C.
  - else → `jalr v0`, ra = 0x8019B878 → j epilogue.
- B88C: restore ra, `sp += 24`, `jr ra`. a0 never read by the body.

## Wiring

- `game/renames.map`: `8019b7e8` → `8019b7e0` (real entry).
- `game/clean_cps.map`: 11 rows (entry + 10 continuation block addrs)
  → `cd_dma_chan_reset`.
- `game/fnmap.c`: entry addr updated to 0x8019B7E0.
- `src/clean_table.c`: regenerated via `game/gen_clean_table.py`
  (2349 wrappers; all 11 rows flagged CLEAN_ENT_CPS).
- `game/cd.c`: `enum cd_dma_rst_state` + `cd_dma_rst_state_of()` +
  `void cd_dma_chan_reset(void)` CPS driver — per-block
  `psx_slice_block`/`psx_icache_fetch`/`psx_cyc_step`/
  `psx_cyc_load_*`/`psx_check_interrupts_at`, store barrier, and
  tail-dispatch via `cpu->pc` for the jalr callback, matching the
  generated coroutine contract (clean_bridge.c CPS path).

## Runtime verification

Headless `--debug-port 20110`, `tools/versus_fight_mash.py 20110`,
build = this tree merged with master 59605485 (veto+k0 stack).

`clean_stats` lifetime hits at f58k (attract→versus navigation in
progress, zero wedges):

- `0x8019B7E0` entry: **38**
- `0x8019B7FC` post-delay continuation: **38**
- `0x8019B88C` epilogue: **38**

38/38 clean round-trips; B7F4 (delay_3c gate) 0 hits = *0x801BDF00
nonzero every call this window (faithful — gate not forced).
`gen_fallback_full` lifetime histogram: zero 0x8019B7xx/0x8019B8xx
declines — generated no longer sees this function at all.
Sibling fallbacks 0x8019AF7C/0x8019B024 (cd_file_load_sm delegate
coroutine) unchanged, as designed.

## Notes

- The poll bound (3841) and two-increment structure are block-exact
  from the generated listing; status re-reads go through the real MMIO
  path so CD IRQ timing is preserved.
- DeliverEvent path goes through clean-registered `cd_bios_svc_07`;
  direct-cb path tail-dispatches `cpu->pc = *0x801BDEE8` so arbitrary
  guest callbacks still run generated.
