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

## Specimen 3 (:4706, cycle ~21.06G, frame 31103) — mechanism proven content-independent

Third live wedge, first on the post-battle-patience driver
(`versus_fight_mash_pb.py`, PB_PATIENCE=30 — commits fire readily once
inputs stop skipping post-battle phases; ~300 baseline transitions
produced zero commits, pb lane committed on its first versus cycle).

vrr_trace sequence: `vsc_entry(2)` -> `dec_finish` -> `vrr_entry(idx1)`
-> ~3.5s later `vsc_tail_gate` -> `etr_entry` -> `vrr_entry(idx4)` ->
frame freeze. TWO restores in one versus visit.

Decisive differences vs specimen 2:

- `rrb_entry` seq582 built rec4 at cyc 20.96G with staging+0x1c =
  `0x800DF30E` — a VALID populated heap ptr; rec4 blob == live img
  modulo 3 live-counter bytes. The restored record was HEALTHY.
- Cross-slot rec0-4 blobs all carry populated `0x800dxxxx` ptrs.

=> Record content is NOT the cause. The wedge is structural:

- Healthy in-fight img `0x801F04A8` = LIVE format: `+0x00=0x801c11b0`,
  `+0x08=0x801e3d08`, `+0x10=0x801c4588` (prim-node array base,
  `_DAT_801f04b8`), `+0x14`=node count, `+0x18=0x801c46c8`.
- Blob format ZEROES those header pointers by design (snapshot cannot
  hold live ptrs). Post-restore img == blob on :4706 AND staging
  (they mirror).
- Next battle-render tick runs `prim_task_run(_DAT_801f04b8 + k*0x28,
  k < _DAT_801f04bc)` = `prim_task_run(0 + k*0x28, k < 0x00ff0000)` ->
  `*(0x1c)` wild -> `call_guest4(pi[3]=garbage)` -> wild jalr
  (sp 0x801FFFB0 -> 0x8548, tgt 0x1F6C, ra 0x293C — identical
  signature to specimens 1-2). Deterministic, content-independent.

Post-mortem state on parked :4706:

- `DAT_1f800001` (battle-flow phase) = 8 — fight case still active.
- versus SM phase `battle+0x92` low byte = 0xb — post-battle sequence
  COMPLETE; versus SM finished its side of the transition.
- save-flow ctx `0x1f80008e` (save_load_state_machine phase) = 0 —
  state-0 ("build save image", the blob->live rebuilder that writes
  img+0=0x801c11b0 / img+8=0x801e3d08 / node array) is PENDING, never
  completed. Sole caller chain: save_flow_state_machine st20 <-
  menu_res_load_sm, pumped only by battle-flow cases 0-4 — which phase
  8 no longer visits.
- Heap cursors past reset values = some earlier transition's state-0
  ran; cannot timestamp vs the commit.

Open discrimination for next specimen (:4707 armed):

- (a) versus SM gating bug — re-entry to battle-flow case 0-4 (which
  pumps menu_res_load_sm -> save_load_state_machine state-0) never
  fires after a stage-commit restore, leaving phase 8 rendering blob.
- (b) ordering — state-0 IS reached but its gates
  (attr_records_scan / cd_file_load_sm(a1v+0xa0) / tag allocs)
  return 0 and it retries while the fight render eats blob img.
  gwatch on img+0x10/+0x14 + vrr ring ordering will discriminate:
  live-ptr write after commit cycle but pre-freeze => (b); never
  written => (a).
