# versus-record-restore wild-jalr wedge — instrumented reproduction (devin lane)

## Symptom

Rare versus-mode wedge: frame counter freezes, `pc=0x0`, `ra=0xBFC06694`,
`epc=0x8019A648`, `gpr10=0x00808080` (GTE fingerprint). Two specimens:

- `:4700` frame 843602 (~80th versus transition, pre-instrumentation build)
- `:4702` frame 415043 (~50th transition, master `a9ee2b5c` + vrr_trace)

`/tmp/wedge_4702.json` holds the full diagnostic dump.

## Captured causal chain (:4702, vrr_trace ring)

All three events at cycle 282571031950, ~66K cycles (~same frame) before the
wild TCB access at cycle 282571098439:

| seq | tag | args | site |
|-----|-----|------|------|
| 0 | `vsc_entry` | stage=2 | `versus_stage_commit(battle,2)` |
| 1 | `dec_finish` | idx=1 | shared commit tail |
| 2 | `vrr_entry` | idx=1, ra=0xBFC06694 | `victory_record_restore` |

`vsc_entry stage=2` pins the caller: `vs_confirm_d` phase-0 arm
(game/menu.c:8099), reached via `post_battle_dispatch` case 9
(menu.c:7342). Retro guest state at wedge: `DAT_1f800001=0x08` (in-fight),
`DAT_1f8000b0=1` (arm fired), subrecord `0300 0200 2f01 ae00 0b00`.

## Mechanism (byte-verified)

1. `versus_stage_commit` → `dec_finish(idx=1)` →
   `victory_record_restore` does `blk_copy(0x801F04A8, rec1+0x1bdc, 0x194)`
   where `rec1 = 0x801C47C0 + 1*0x235C`.
2. Live img region `0x801F04A8` post-restore == record-1 blob, 0x194 bytes
   except two live-updated counter words (+0x44/+0x4c). **Restore is
   faithful — the record content is the problem.**
3. The blob's img-descriptor fields (blob +8/+0x10/+0x18 → live
   `04B0/04B8/04C0`) are **zero in every record slot** — the snapshot
   legitimately zeroes transient img pointers. Every restore therefore
   installs NULL element-table bases.
4. ~same frame, `prim_task_run` (battle.c:14518) walks
   `_DAT_801f04b8 + k*0x28`: `rec+0x1c==0` → `guest_at(0)` = phys0 CD dir
   table → count `*(0x80000000)=0x8FF` → 4th fake record's fn slot
   `ent2+0` → `call_guest4(<wild>)` → pc=0 park. Guest has **no guard**;
   faithful port reproduces it exactly.

## Timing (the exposure window)

- Last legit img populate (gwatch): cyc 277301460610, frame 407303.
- `vrr` commit/restore: cyc 282571031950.
- Wild TCB access: cyc 282571098439, frame 415043 — **~0.1 frame after
  the restore**. There is no multi-frame window: `post_battle_dispatch`
  runs the commit, and the same frame's task processing calls
  `prim_task_run` on the now-blob img. On HW the same task order applies;
  survival requires the confirm-complete state to be unreachable while
  fighters still render, or prim_task_run not being scheduled post-commit.

## Open question

Faithful latent bug vs port divergence:

- (a) HW reaches the same state and would wild-jalr too (retail latent
  bug, needs oracle check) — then correct action is driver-side
  accommodation (precedent: `VERSUS_A4_RESET` in versus_fight_mash.py).
- (b) `versus_stage_commit` completing while `DAT_1f800001=8` is a phase
  real input can't reach — our mash drives an impossible confirm timing.

Discriminator in flight: peer's `ce129f6b` adds `rrb_entry` tags logging
every `results_record_build` (dst=record base, src=idx) so the next
capture shows each slot's last build time vs staging-populate time.
Staging `0x801F54A8` populate = one bulk byte-copy during fight bringup
(~frame+120 after FIGHT REACHED, writer `br2eu_func_801A1230` region,
generated guest code).

## Soak lanes at capture time

- `:4700` — first specimen, parked (pre-instrumentation build)
- `:4701` — soak, older build (no vrr_trace), staging gwatches armed
- `:4702` — second specimen, parked, full vrr+gwatch forensics
- `:4703` — soak on `a9ee2b5c`, vrr_trace + 7 gwatch ranges
  (staging `0x801F54A8/54B0/54B8/54BC` + live `0x801F04B0/04B8/04BC`)
- peer `:19943` — soak on `ce129f6b` (rrb_entry instrumentation)
