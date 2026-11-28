# cd_job_poll — clean CPS port of guest 0x8019E798

Port of the CD channel-job coroutine `br2eu_func_8019E798`
(generated/SLES_017.22_full_48.c ~line 10926, 43 blocks / 768 bytes)
into `game/cd.c` as `cd_job_poll`, following the `cd_job_exec`
(commit 4650e6b5) / `cd_dma_chan_reset` explicit-state CPS template.

Prior classification: `proof/full_range_fallback_histogram.md` flagged
0x8019E798 (768B, 42 continuation cases, 12 jal into the CD band) as
**CPS coroutine class** — "not atomic-portable; path is the
clean_cps.map CPS port lane". No KEEP/delegate ruling covered this
addr (`devin_ap_cd_band_atomic.md`, `cps_parents_batch23.md` audit the
CFDC/D0F4 delegate cluster, not this coroutine).

## Identity / callers

Registered as a job callback via `cd_job_slot_alloc(0x8019e798, a0)`:

- `game/cd.c` `cd_job_start_e` (~line 6099) — the per-job starter
- `game/cd.c` ~line 6866 (`cd_job_submit5` case-0 arm)
- `game/cd.c` `cd_job_exec` EB40/EB78 handler tail — jal
  `cd_job_slot_alloc` with `a0 = 0x8019E798` (the job-exec coroutine
  re-arms this poll coroutine as a follow-up job)

`gen_fallback_full` showed ~10 lifetime fallback hits on the CD path.

## Guest semantics (decoded block-exact from generated body)

Entry `block_8019E798`: `sp -= 32`; saves `s1@20(sp)`, `ra@24(sp)`,
`s0@16(sp)`; `s1 = a0` (job descriptor ptr); `s0 = 10`;
`v1 = *s1` (job state word); delay slot `v0 = (v1 < 11)`.
`beq v1,s0 -> E800` (state 10 skips the range checks).

State dispatch on `v1 = *s1`:

- `v1 == 10` -> `E800` directly.
- `v1 == 0` -> `E7EC`: `*0x801BEBB4 = 0`, `*0x801BEBB0 = 0`,
  `*s1 = 10`, fall through to `E800`.
- `v1 < 11, != 0, != 10` -> `EA74`: `a0 = 0x80125D10`,
  `jal 0x8018E550` (printf_forward_guest — bad-state report), ret 0.
- `v1 == 11` -> `E850`: `jal 0x801A1148` (cd_queue_a_read, ra=E858).
- `v1 == 21` -> `EA34`: `jal 0x801A1184` (cd_queue_b_read, ra=EA3C).
- all other `v1` -> `EA74` (same printf + ret 0).

State-10 body (`E800`, also reached via `E7EC` fallthrough):
`s0 = 0x801BEBF0`; `idx = (*s0 >> 4) << 2`;
`entry = 0x801BEC30 + idx` (s0+64 table2); `v1 = *entry`; `*entry = 0`;
`*0x801BE748 = v1`; `jal 0x801A0E90` (cd_pending_args_pump, ra=E830)
-> `E830`: `a0 = *s0`; `jal 0x801A05E0` (bios_tramp_a0ab, ra=E83C)
-> `E83C`: `(*s1)++`; `j EA80` -> `v0=0`, ret 0 (yield/reschedule).

State-11 path (queue-a status machine): `cd_queue_a_read`; `v0==0`
-> ret 0. Else `cd_queue_a_status` -> `E868`: `v1 = status`;
`*0x801BEBB4 = status`; `a2 = 1` (channel bit); `beq v1==1 -> E9E0`;
delay `v0 = (v1 < 2)`.

- `status == 1` -> `E9E0`: `*0x801BEBB0++`; `newval < 9` -> `EA04`
  (`*s1 = s0 = 10`, ret 0 yield); `>= 9` -> `EA0C`.
- `status == 0` (`v1==0` at `E888`) -> `E90C`: `s0 = 0x801BEBEC`;
  `v0 = a2 << (*0x801BEBF0 & 31)`; `v1 = *0x801BEBEC & v0`;
  `v1 != 0` -> `E934` (delay `v0=4`); `v1 == 0` -> `E92C`:
  `*0x801BEBB4 = 4` -> `E934`.
- `status == 2` (`v1==v0` at `E898`) -> `E96C`: `*0x801BEBB0++`;
  `newval < 4` -> `EA04` (yield); `>= 4` -> `E990`.
- `status == 4` (`v1==v0` at `E8A0` fallthrough) -> `E8A8`:
  `s0 = 0x801BEBF0`; `entry = 0x801BEC28 + idx*4` (s0+56 table1);
  `*entry != 0` -> `EA0C`; else `E8D4`:
  `*0x801BE748 >= 128` -> `EA0C`; else `E8EC`: `*entry = 0` (delay
  slot of jal), `jal cd_pending_args_pump` (ra=E8F4) ->
  `a0 = *s0`; `jal cd_svc_dual` (ra=E900) -> `*s1 = 21`, ret 0.
- other status -> `EA0C`.

Status-map tails:

- `EA0C`: `a0 = *0x801BEBB4`; `jal cd_status_map` (ra=EA1C) ->
  `*0x801BEBE4 = result`; `v0 = 1`; ret 1.
- `E934`: `a0 = *0x801BEBB4`; `jal cd_status_map` (ra=E944) ->
  `*0x801BEBE4 = result`; `v0 = 1`; clear table1 entry
  (`sw zero,0x3C(a0)` where `a0 = s0 + idx*4`, s0=0x801BEBEC ->
  `0x801BEC28+idx*4`); ret 1.
- `E990` (status==2 exhausted): `table1[idx] = a2 (=1)`;
  `*0x801BEBEC &= ~(1 << *0x801BEBF0)`; `jal cd_status_map(a0=2)`
  (ra=E9D0) -> `*0x801BEBE4 = result`; `v0 = 1`; ret 1.

State-21 path (queue-b): `cd_queue_b_read`; `v0==0` -> ret 0. Else
`cd_queue_b_status` -> `EA4C`: `v1 = 0x801BEBF0`;
`entry = 0x801BEC30 + idx*4`; `*entry = 0`; `*s1 = 0` (delay slot);
ret 0 (job complete).

Epilogue `EA84`: restore `ra/s1/s0` from frame, `sp += 32` (delay
slot of `jr ra`). `EA80` (`v0=0`) is the shared yield tail.

All `jal` targets tail-dispatch via `c->pc = target; return;` with
`c->gpr[31]` = guest return addr; `psx_check_interrupts_at` at every
branch/jump/jal target, exactly like the generated CPS twin.

## Semantic subtleties preserved

- `s0` is dual-purpose: constant `10` during state dispatch, then a
  pointer (`0x801BEBF0` / `0x801BEBEC` / `0x801BEBE0`) inside bodies.
  `EA04` stores `s0` back to `*s1` — on the yield paths s0 is still
  `10`, so the job re-arms state 10.
- Delay-slot register writes are ordered before the branch resolves
  (`v0=11` at E7C0 feeds the E7D4 compare; `v0=21` at E7D8 feeds E7DC;
  `v0=2`/`v0=4` at E884/E89C feed E898/E8A0; `a0=2` at E9CC is the
  cd_status_map arg; table-entry stores at E8F0/E968/EA30/E9DC/EA70
  are j/jal delay slots).
- `E8EC` re-stores `0` to the table1 entry that `E8A8` already
  verified == 0 (redundant but faithful).
- `E944` clears table1 via `s0=0x801BEBEC` base + 0x3C = 0x801BEC28,
  same table `E8A8`/`E990` index.

## Wiring

- `game/renames.map`: `8019e798 cd_job_poll`
- `game/clean_cps.map`: 43 rows — entry `8019e798` + all 42
  continuation addrs from `br2eu_func_8019E798`'s `_cont` switch ->
  `cd_job_poll`. Verified no pre-existing rows for any
  0x8019e7xx–0x8019eaxx addr; no peer-port shadowing.
- `game/fnmap.c`: `extern void cd_job_poll(void);` +
  `{ 0x8019e798, (void *)cd_job_poll }`.
- `python3 game/gen_clean_table.py`: 2433 wrappers (+43); all
  `wrap_8019e7*/8019e8*/8019e9*/8019ea*` emitted, CPS flag set.
- `cd build && make -j8`: clean build.

## Verification status

Static: block-by-block transliteration verified against
`br2eu_func_8019E798` (cycle steps, icache fetches, store barriers,
delay-slot ordering, jal/jr link values copied verbatim). Runtime:
pending — needs a live run to confirm the ~10 lifetime fallback hits
on the CD path drop to zero.
