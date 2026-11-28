# cd_cb7_run — clean CPS port of guest 0x8019AF7C

Branch: agent/devin-cps-parents. Replaces the earlier synchronous
`cd_cb7_run(uint32_t a0)`, which was registered at the dead mid-block addr
0x8019AF84 (renames.map/fnmap.c) — same failure shape as
cd_dma_chan_reset @0x8019B7E8 — and could never see entry or
IRQ-resume dispatches. The function is interruptible mid-flight (two jal
tail-dispatches + one jalr callback all pass through
`psx_check_interrupts_at`), so coverage requires the CPS coroutine
contract: entry + every `_cont` block PC routed to one clean body that
resumes on `cpu->pc`.

## Guest body (generated br2eu_func_8019AF7C, 16 blocks / 384B,
generated/SLES_017.22_full_46.c:32686)

CD DMA-done INTC handler — reached via CD INTC tbl8 slot 3
(`cd_init_stage_b` -> `cd_dispatch_tbl8(3,0x8019af7c)`, game/cd.c:5897).

- `v0 = *0x801BDDF0` (DICR pointer cell -> 0x1F8010F4); `sp -= 48`;
  save ra@40, s5@36, s4@32, s3@28, s2@24, s1@20, s0@16.
- `v0 = *v0` (DICR); `s1 = (v0 >> 24) & 0x7F` — done-channel mask.
  `beq s1,zero -> B058` (skip walk -> error check).
- AFBC: `s4=1; s3=0x00FFFFFF; s5=0x801BDDF4` (handler table base).
- AFD0 loop head: `s0=0` (delay slot, always); `s1==0 -> B034` reload.
- AFD8: `s2 = s5` — handler-table MOVING CURSOR (advances +4 per
  channel at B024; reads `*cursor`, never `tbl[idx]`).
- AFDC: `v0 = (s0 < 7)`; delay `v0 = s1 & 1` (always);
  `s0 >= 7 -> B034` (scan exhausted -> reload mask).
- AFE8: `(s1 & 1) == 0 -> B024` (skip bit); delay `v0 = s0 + 24`.
- AFF0: `a0 = *0x801BDDF0`; `v0 = s4 << (s0+24)` = `1<<(s0+24)`;
  `v1 = *a0` (DICR); `v0 |= s3`; `*a0 = v1 & v0` — clears every done
  bit EXCEPT this channel's; `v0 = *s2` (handler ptr); `v0==0 -> B024`.
- B01C: `jalr v0`, ra = 0x8019B024, delay nop — arbitrary guest
  callback, CPS tail dispatch via `cpu->pc`; returns into B024.
- B024: `s2 += 4`; `s1 >>= 1`; delay `s0 += 1` (always);
  `s1 != 0 -> AFDC` else `-> B034`.
- B034: reload `s1 = (*(*0x801BDDF0) >> 24) & 0x7F`; `s1 != 0 -> AFD0`.
- B058: `a1 = *0x801BDDF0`; `v0 = *a1 & 0xFF000000`;
  `== 0x80000000 -> B090` (DMA error dump) else `-> B07C`.
- B07C: `v0 = *a1 & 0x8000`; `== 0 -> B0D8` (epilogue) else `-> B090`.
- B090: `a0 = 0x80125BB8` (fmt); `a1 = *a1` (DICR); `s0 = 0` (delay);
  `jal 0x8018E550` printf_forward_guest, ra = 0x8019B0A4.
- B0A4: `a0 = 0x80125BD4` (fmt); `a1 = s0`; `v0 = *0x801BDE14`
  (dma_base table); `a2 = *(dma_base + s0*16)`; `s0 += 1` (delay);
  `jal 0x8018E550`, ra = 0x8019B0CC.
- B0CC: `s0 < 7 -> B0A4` loop else `-> B0D8`.
- B0D8: restore ra/s5/s4/s3/s2/s1/s0; `jr ra`; delay `sp += 48`.

`a0` is an INTC-dispatch leftover and is never read (verified
insn-by-insn — no block touches gpr[4] as an input; AFF0/B090/B0A4
only WRITE a0). The old sync port's decoded semantics agree on every
point checked (mask source, moving cursor, DICR clear mask
`0x00FFFFFF | 1<<(s0+24)`, error-dump gates) — generated twin is
authoritative and the CPS body is block-exact vs it, including every
`psx_slice_block`/`psx_icache_fetch`/`psx_cyc_step`/`psx_cyc_load_word`
sequence and delay-slot ordering.

## Wiring

- `game/renames.map`: `8019af84 cd_cb7_run` -> `8019af7c cd_cb7_run`
  (real entry; AF84 was a dead mid-block addr).
- `game/clean_cps.map`: 16 rows (entry 0x8019AF7C + all 15 `_cont`
  addrs) -> `cd_cb7_run`.
- `game/fnmap.c`: regenerated via `game/gen_fnmap.py` —
  `{0x8019af7c, cd_cb7_run}`; the AF84 row is gone.
- `src/clean_table.c`: regenerated via `game/gen_clean_table.py`
  (2470 wrappers; all 16 rows flagged CLEAN_ENT_CPS).
- `game/cd.c`: `enum cd_cb7_state` + `cd_cb7_state_of()` +
  `void cd_cb7_run(void)` CPS driver — per-block
  `psx_slice_block`/`psx_icache_fetch`/`psx_cyc_step`/
  `psx_cyc_load_word`/store barrier, `psx_check_interrupts_at` at every
  block boundary (both branch outcomes), and tail dispatch via
  `cpu->pc` for the jalr handler and both jal printf_forward_guest
  calls — matching the generated coroutine contract.
- `docs/project/tree_map.json` + `TREE_MAP.md` regenerated via
  `tools/tree_map.py`.

## Coverage

Entry + continuations: 0x8019AF7C, AFBC, AFD0, AFD8, AFDC, AFE8, AFF0,
B01C, B024, B034, B058, B07C, B090, B0A4, B0CC, B0D8 — all 16 dispatch
rows of generated fn 3097.

## Verification status

Build-clean (`cmake --build build -j8`, binary
`build/BloodyRoar2_Recompiled`). Runtime verification (clean_stats /
gen_fallback_full on a live instance) is handled by the parent — not
run in this session per task scope.

## Notes

- The jalr handler target is arbitrary guest code (per-channel CD
  callbacks, e.g. ch4 -> 0x8019B7E0 cd_dma_chan_reset); it is
  tail-dispatched through `cpu->pc` with ra = 0x8019B024 so the
  callback's `jr ra` re-enters this coroutine at CD_CB7_NEXT.
- The two `jal 0x8018E550` sites target clean-registered
  `printf_forward_guest`; ra lands on B0A4 / B0CC continuations.
- DICR writes go through `c->write_word` on the live pointer cell
  (*0x801BDDF0 -> 0x1F8010F4 MMIO), preserving the hardware path —
  no host-pointer leak (§5 rule).

## Runtime verification (parent, :20121 arcade mash, f2.6k+)

- `clean_stats`: 0x8019AF7C n=41, 0x8019B024 n=41 clean dispatches.
- `gen_fallback_full`: ZERO fallback hits across all 16 covered addrs
  (AF7C/AFBC/AFD0/AFD8/AFDC/AFE8/AFF0/B01C/B024/B034/B058/B07C/B090/B0A4/B0CC/B0D8).
- The 41/41 counts match the pre-port fallback histogram exactly — same
  INTC-handler traffic now flows through the CPS coroutine.
