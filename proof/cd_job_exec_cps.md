# cd_job_exec — clean CPS port of guest 0x8019EB00

Port of the CD channel-job coroutine `br2eu_func_8019EB00`
(generated/SLES_017.22_full_48.c, 48 blocks / 680 bytes) plus its two
embedded alias entries into `game/cd.c` as `cd_job_exec`, following the
`cd_dma_chan_reset` / `cd_chan_slot_set` explicit-state CPS template.

## Identity / callers

Registered as a job callback via `cd_job_slot_alloc(0x8019eb00, arg)`:

- `game/cd.c` `cd_chan_job_submit` (~line 3765)
- `game/cd.c` channel teardown path (~line 3907)
- `game/save.c` (~line 9885)

`gen_fallback_full` showed 0x8019EB00 / 0x8019EC50 / 0x8019EC48 hot on
the CD job path, declining to generated.

## Guest semantics (decoded block-exact from generated + alias bodies)

Entry `block_8019EB00`: `s0 = a0` (job descriptor ptr), `sp -= 32`,
saves `s0@16(sp)`, `s1@20(sp)`, `ra@24(sp)`. `v1 = *s0` is the job
opcode; `v1 >= 51` -> `ED90` (return 0). Otherwise `v0 = v1<<2`,
`at = 0x80120000 + v0`, `v0 = lw 0x5D18(at)` i.e. jump table
`0x80125D18[idx]`, `jr v0` (`block_8019EB28`).

In-range handlers (all inside this function's byte range, reached via
the table or as coroutine re-entry addrs):

- `EB40`/`EB78`: clear job cells `*0x801BEBB8/C0/C4/C8/BC = 0`,
  `*s0 += 1`, `a0 = 0x8019E798`, `jal 0x801A0A10` (cd_job_slot_alloc,
  ra=EB84) -> `EB84: v0=10 -> ED8C`.
  `EB78` is an alias-only entry (mid-block instruction anchor inside
  the EB40 block in the main decode; a real 3-insn block in
  `br2eu_psx_alias_body_8019EB00`) that skips the cell clears and goes
  straight to the slot-alloc jal.
- `EB8C`: `s1 = 0x801BEBE4`, `v1 = *s1`, `a1 = 1`;
  `v1==1 -> ECCC` (ret 1); else `v0 = (v1<2)`;
  `v0==0 (v1>=2) -> EBBC: v1!=3 -> ECCC (ret 1)`;
  `v1==3 -> EBC4`: `*0x801BEBC8 = 1`,
  `*(s1+8) |= 1 << *0x801BEBE0` (sllv by `lw 0xC(s1)`),
  `jal 0x801A0E90` (cd_pending_args_pump, ra=EBE8),
  then `jal 0x801A0620` (cd_svc_dual, ra=EBF4) -> `v0=21 -> ED8C`.
  `v1==0 -> EBFC: v0=30 -> ED8C`; other `v1<2` (v1==1 handled above)
  falls to `EBB4: ret 1`.
- `EC04`/`EC24`: `jal 0x801A1184` (cd_queue_b_read, ra=EC0C);
  `v0==0 -> ED90` (ret 0); else `jal 0x801A1070`
  (cd_queue_b_status, ra=EC1C), `*s0 = 30`,
  `jal 0x801A0E90` (cd_pending_args_pump, ra=EC2C),
  `jal 0x801A05F0` (bios_tramp_a0ac, a0=`*0x801BEBF0`, ra=EC3C)
  -> `*s0 += 1 -> ED8C` (ret 0, reschedule).
  `EC24` is the alias-only entry for the pump jal alone.
- `EC48`/`ED48`: `jal 0x801A1148` (cd_queue_a_read, ra=EC50/ED50);
  `v0==0 -> ED94` (ret 0); else `jal 0x801A0F98`
  (cd_queue_a_status, ra=EC60/ED60), `*0x801BEBC4 = status`;
  `status==1 -> ECFC`: `*0x801BEBBC += 1`, `<9 -> ED20` else `v0=30`;
  `status==2 -> *0x801BEBE4 = 4, ret 1`; `status==4 -> ECD4`:
  `jal 0x801A0E90` + `jal 0x801A05E0` (bios_tramp_a0ab,
  a0=`*0x801BEBF0`) -> `v0=50 -> ED8C`; other -> `ED20`.
- `ED20`: `a0 = *0x801BEBC4`, `jal 0x801A00BC` (cd_status_map,
  ra=ED30) -> `*0x801BEBE4 = mapped, v0=1, ret 1`.
- `ED60` (second queue_a arm): `status==0 -> v0=1 ret 1`;
  else `*0x801BEBE4 = 4, v0=1 ret 1`.

Status tail: `ED8C: *s0 = v0`; `ED90: v0 = 0`; `ED94`: restore
`s0/s1/ra`, `sp += 32` (delay slot of `jr ra`).

All `jal` targets are tail-dispatched via `c->pc = target; return;`
with `c->gpr[31]` = the guest return addr, exactly like the generated
CPS twin; `psx_check_interrupts_at` is invoked at every branch/jump
target and jal target.

## Embedded entries / shared blocks

`br2eu_psx_alias_body_8019EB00` lists 8 entries: EB40, EB78, EB8C,
EC04, EC24, EC48, ED48, ED90. Six coincide with main-body blocks
(identical decode — verified insn-by-insn). Two are alias-only:

- `0x8019EB78`: mid-block anchor inside main `block_8019EB40`; alias
  decode is a real 3-insn block (lui a0 / jal cd_job_slot_alloc /
  addiu delay). Ported as `CD_JOB_EXEC_AL78`.
- `0x8019EC24`: mid-block anchor inside main `block_8019EC1C`; alias
  decode is a 2-insn block (jal cd_pending_args_pump / nop). Ported
  as `CD_JOB_EXEC_QPALIAS`.

Neither addr appears in either `_cont` switch, so they can only arrive
as fresh dispatches (`cpu->pc == addr`); dedicated states are safe.
For `0x8019EB40`/`0x8019EC1C` the port uses the main-body merged-block
decode (17/4 insns); the alias entry path differs only in
`psx_slice_block` grouping (14+3 / 2+2), identical gpr/cycle effects.

## Wiring

- `game/renames.map`: `8019eb00 cd_job_exec`
- `game/clean_cps.map`: 51 rows — entry `8019eb00` + all 48
  continuation addrs from `br2eu_func_8019EB00`'s `_cont` switch +
  alias entries `8019eb78`, `8019ec24` -> `cd_job_exec`.
  No pre-existing rows for any 0x8019ebxx–0x8019edxx addr (verified);
  no peer-port shadowing.
- `game/fnmap.c`: `extern void cd_job_exec(void);` +
  `{ 0x8019eb00, (void *)cd_job_exec }`.
- `python3 game/gen_clean_table.py`: 2390 wrappers; all 51
  `wrap_8019e*` entries emitted with `flags=1` (CLEAN_ENT_CPS).
- `cd build && make -j8`: clean build, no warnings in cd.c.

## Verification status

Static: block-by-block transliteration verified against
`br2eu_func_8019EB00` and `br2eu_psx_alias_body_8019EB00` (cycle
steps, icache fetches, store barriers, delay-slot ordering, jal/jr
link values all copied verbatim). Runtime: pending — needs a live
run to confirm the CD job path no longer falls back to generated.
