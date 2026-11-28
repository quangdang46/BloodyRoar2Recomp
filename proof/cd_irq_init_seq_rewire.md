# cd_irq_init_seq (0x8019A87C) re-wire — hottest generated dispatch -> clean

Branch: `agent/devin-cdirq-wiring` @ b11f60fc (+ proof commit).

## Finding

`clean_fallback_stats` on the three long-soak headless instances showed the
CD-band generated-fallback ring was ~100% a single address:

- port 19910: count=2,459,322 — ring all `0x8019A87C`
- port 19911: count=1,523,385 — ring `0x8019A87C` + bursts of `0x8018A704`
- port 19912: count=325,390   — ring all `0x8019A87C`

`0x8019A87C` is the per-CD-IRQ trampoline (BIOS EntryInt restore ->
`jal cd_intc_dispatch` -> ReturnFromException; see
`proof/cd_deferred_coroutine_starvation.md` "CORRECTION" note). It is called
on essentially every CD interrupt — millions of dispatches per session.

## Root cause — wiring gap, not a missing port

`game/cd.c:1502` contains a complete hand-written clean CPS port,
`cd_irq_init_seq`, with the full `cpu->pc` continuation switch for all 8
blocks (entry 0x8019A87C + continuations 0x8019A884/88C/8A4/8B0/8C0/8D0/8D8).
But it was unreachable:

1. **No `renames.map` row** -> `gen_fnmap.py` could not resolve the guest
   addr, so `game/fnmap.c` had no entry.
2. **No `clean_cps.map` rows** — commit `bbbd6966` ("Retire buggy CPS rows
   in CD-driver region") deleted all 8 rows as collateral of the
   0x80194000-0x801A8000 band retirement aimed at the `cpst_*`
   transliterations that caused the gs=0 IRQ-storm wedge. The hand port is
   clean C, not a transliteration, but its rows went with the band.

Result: every IRQ trampoline call fell through to `br2eu_func_8019A87C`
generated — the dominant untimed dispatch in the band.

## Fix

- `game/renames.map`: `8019a87c cd_irq_init_seq`
- `game/clean_cps.map`: 8 rows, entry + 7 continuations -> `cd_irq_init_seq`
  (flag-1 CLEAN_ENT_CPS, same contract as `cd_response_pump`)
- regenerated `game/fnmap.c` (+1 entry) and `src/clean_table.c`
  (+8 wrappers, all flag 1; entry block count 30)

## Same-commit dead-body sweep (round 3)

Full `game/*.c` def audit (defs vs fnmap/cpsmap/renames/callers) found 13
more zero-ref bodies; deleted ~1,080 lines:

- `cpst_801906e8` transliteration body (783 lines, `game/cd_irq_probe.c`)
- `vm_step` script-VM interpreter + `host_rand` (superseded by the
  `script_op_dispatch` opcode-handler ports in the same file)
- `ani_header`/`ani_sec`/`ani_stream_off` + `rd16`/`rd32` accessor chain
  (`game/ani.c`; `ani.h` types still used by `action.c`/mods — kept)
- `act_records` (`game/action_table.c`)
- `scriptop_wait_fragment_80183920`/`80183948` delegation stubs
  (`game/w2_e06.c`; siblings 171c/37b0/38b0/38e8 remain wired)

Kept: `cd_feb00_trace_dump/total`, `cd_seek_dump/total` — weak-linked
hooks consumed by `psxrecomp/runtime/src/debug_server.c` debug commands.

## Runtime verification

Fresh headless instance (`--debug-port 19913`, `game_1pad.toml`,
RelWithDebInfo build of the branch):

- frame counter passed 52,480 and climbing — beyond both the historical
  boot IRQ-storm wedge and the frame-1467 `cd_file_load_sm` crash point.
- `clean_stats`: `0x8019A87C` = 41,191 hits, callee `0x8019A8EC`
  (cd_intc_dispatch) = 41,190 hits — the IRQ path now runs fully clean.
  Continuation addrs 8A4-8D8 each hit once = the init sequence ran its
  READY path exactly once at CD init, then steady-state IRQ polling.
- `clean_fallback_stats`: zero `0x8019A87C` in the ring (previously ~100%
  of ~4.3M hits). Remaining ring entries are scattered low-count retired
  `cpst_` addrs (0x8018CFDC etc.).

Follow-up verification on the final branch build (all sweeps included,
second instance `--debug-port 19914`): frame 17,051+, `0x8019A87C` clean
hits 51,544, fallback ring still zero `0x8019A87C`. First instance
(`:19913`) passed frame 147,000.

## Follow-on sweeps (same branch)

- `1d128b5b` — stripped 1,288 orphaned transliteration comment stubs
  (~5.7k lines) left behind by earlier body sweeps in `cps_clean.c` /
  `cd_irq_probe.c`.
- `67a59d2c` — dead-body round 4: `cps_8017bad4`, `cpst_8018bc78`,
  `cpst_8018e8d0`, `confirm_code_entry_cps`, `memcard_dialog_cps` (rows
  retired by atomic-port merges); `game/w3_e06.c` deleted as a
  preamble-only shell.
- `0650afe4` — `gen_cps_clean.py --file` warns on dead-on-arrival
  transliterations (no clean_cps.map RHS rows and no C callers).
