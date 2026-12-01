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

## Refinement (session cont.) — crash window is POST-confirm, PRE-stage-advance

Fourth specimen (:4708, pb lane) died mid-wedge; GW stdout stream showed the
save-flow rebuild (save_load_state_machine state-0 via menu_res_load_sm,
match-loop case 4, menu.c:739-740) ran ONCE at bringup and NEVER again —
zero post-restore writes to 0x801F04A8. Variant (a) confirmed: the versus
SM never advanced DAT_1f800001 off 8, so the rebuild leg never fired.

Post-mortem battle fields (read_ram on frozen specimens):

- :4706 `battle+0x92=0x0b` TERMINAL, `+0x8c=0`, `+0xb0=1` — versus confirm
  COMPLETED (vs_confirm_d exit arm wrote 0xb at menu.c:8106/8128). The
  wild-jalr lands AFTER confirm completion, BEFORE match-loop stage
  advance — i.e. within the same stage-8 frame or the next.
- :4707 `+0x92=0x0a`, `+0x8c=1` — froze 1 tick post-commit mid-confirm.

Frame order inside match-loop stage 8 (menu.c L_dat1_8, ~795-941):
post_battle_dispatch -> record_state_stepper -> fighter updates ->
battle_hud_draw/camera -> fighter_trail_emit (gate: cmd_rec+2 bit3,
menu.c:922) -> frame_tick. fighter_trail_emit (battle.c:11329) walks
DAT_801f04a8 per-spec and calls prim_task_run on _DAT_801f04b0/+0xc0
table pointers — blob format post-restore => wild record walk. All
specimens have battle+0x9f=1 => the +0x9f!=0 branch
(prim_task_run(_DAT_801f04c0+t3*0x28) / +0xa0) is the consumer.

wild_tcb_ring: crash inside a TASK context (epc 0x8019A648, kernel
dispatch ra 0xBFC06694, cause 0x400) — the prim walk runs under a
resumed TCB, not synchronously in match_loop. vs_confirm_d's teardown
(task_table_init(1) game.c:2060 + clear_f0300_records game.c:2944)
re-registers aux tables / clears 0x801f0300 records but does NOT
itself deschedule TCBs — open question whether the walker task should
have been removed from the ready queue before it consumed blob img.

Reachability: commits ARE hardware-reachable — pb driver
(tools/versus_fight_mash_pb.py, PB_PATIENCE input suppression after
LEFT FIGHT) produced a commit on its FIRST versus cycle (:4706,
~90s post-boot). Baseline mash lanes: 300+ versus transitions, zero
commits. versus_full.py linger driver (:4709, ~110k frames): zero
commits so far — commits may need full match completion (winner
decided), not just versus-mode presence.

Open: on HW the same same-frame blob window exists unless (i) trail	emit is not armed that frame (cmd_rec+2 bit3 — frame-command
dependent), or (ii) the versus confirm completion is only reachable
in versus phases where no live prim specs exist. 4/4 observed commits
wedged => ordering is deterministic on our build; suspect faithful-core
divergence in task/phase gating rather than a game bug.

## Refinement 2 — specimen-5 byte diff (mid-write claim retracted below); commit gate = decisive win

Specimen #5 (:4710, versus_win driver, committed `2c44689b`):
versus_stage_commit idx1 wedged at frame 67636. Byte diff of
/tmp/wedge_4710_idx1.json vs the record blob:

- img+0x00..0x1b == rec1bdc blob EXACTLY (header +0x00/+0x10 still zero).
- img+0x1c..0x27 OVERWRITTEN post-restore with live heap ptrs
  (0x800d85ca@+0x1e, 0x800d85f0@+0x22 == stg+0x24 value).

=> The blob->live REBUILD was IN PROGRESS, writing tail fields before
header fields, when the prim consumer walked the img. Rebuild loses a
race to prim consumers; idx0 commit on the same lane survived = timing
luck, not content.

Control case (:4710 idx0 + :4711): img returned to LIVE format while
DAT_1f800001 stage byte stayed 08 => the versus flow re-brings-up the
fight WITHIN stage 8 (rematch/next-round). Rebuild is downstream of
versus_stage_commit in the versus SM itself, NOT gated on match-loop
stage advance or menu_res_load_sm case-4 pump. save_load_state_machine
state-0 (the blob->live rebuilder) identity TBD via gwatch store_pc on
img+0x1c..0x27.

Suppression arms eliminated:
- battle+0x9e arm (vs_confirm_d:8118): DEAD — blk_a[2]=0 -> class 0 ->
  attr_fl=0 -> +0x9e=0 on all specimens.
- +0x9f!=0 branch IS the consumer path (prim_task_run +0xc0/+0xa0
  tables) — confirmed live on specimens.

Commit gate discovered: versus_stage_commit only fires on DECISIVE win
(fight cls 9/a). Baseline/pb mash lanes produce draws/losses -> zero
commits in 300+ transitions. versus_win.py (pad0 attacks only -> side-A
decisive) commits every match: :4710 idx0 survive, idx1 wedge; :4711
survived first commits (frame 48k+, healthy).

Open hypotheses for the race:
(a) rebuild spans multiple task slices (yields on cd_file_load_sm
    pending -> Sleep -> consumer scheduled inside window; CD-latency
    divergence stretches window across frames);
(b) HW gates consumers via a flag set by commit that our port misses;
(c) rebuild is one unsliced task quantum on HW but our scheduler
    preempts it.
Measure: gwatch cycles for img+0x1c..0x27 writes vs vrr_entry cycle;
rebuild span in frames for wedged vs surviving commits.

## Correction — specimen-5 "mid-write" inference was wrong

Full 0x40 re-read from frozen :4710 (img @0x801F04A8 vs rec1bdc
@0x801C86F8): img+0x20=0x800d85ca / img+0x24=0x800d85f0 are RECORD
CONTENT — rec+0x20/+0x24 hold identical values. The record's img
section stores those pointer-valued fields verbatim; they are NOT
post-restore writes. True diffs in the 0x40 window: only +0x1e-0x1f
(img 0x7fe7 vs rec 0x801f) and +0x3c-0x3f (img 0x1c5 vs rec 0x1ef) —
live-field drift, not rebuild activity.

=> img at freeze = essentially pure blob (zeroed +0x00/+0x10 headers)
+ two drifting fields. The race is simply: victory_record_restore
blk_copy -> blob img -> prim consumer walks it before
save_load_state_machine state-0 rewrites the live header pointers.
Whether state-0 is mid-write or not-yet-started is undecidable from
these bytes; gwatch store_pc timeline on a live commit is the
decisive instrument (armed on :4711, full img +0x00..0x2f coverage).

img+0x1e/+0x21/+0x22 are written by per_side_setup (menu.c:4926-4938)
during versus bringup — a separate populate leg from state-0.

## Refinement 3 — consumer gate = LIVE PAD BIT; populate is atomic

Peer finding (verified): cmd_rec == pad_buf (game.c:606/729,
pad_buf = guest_at(mn_frm+0x10) -> battle_flow_state_machine arg).
menu.c:923 trail-emit gate `*(u16*)(cmd_rec+2)>>3&1` = LIVE PAD
button bit. versus_win holds pad0-attack constantly => trail_emit
armed EVERY frame => maximal blob exposure; pb lanes release input
post-battle => gates closed => their commits survive. Wedge itself
proves bit3 was set at freeze (wild jalr IS the trail-emit prim walk).

save_load_state_machine state-0 structure (save.c:6804+): init label
is ONE straight-line block; only early-outs are attr_records_scan(0,0x17)
and cd_file_load_sm(a1v+0xa0) returning 0 -> whole init retries next
pump. Once CD data is ready the ENTIRE img populate completes in a
single ~5-8K-cycle burst (gwatched on :4711: full live header
+0x00=0x801c11b0/+0x08=0x801e3d08/+0x10=0x801c4588/+0x14=count/
+0x18=0x801c46c8/+0x1c=5 written atomically, same frame).

=> Exposure window = task/pump gap between victory_record_restore's
blk_copy(blob) and the next state-0 pump completing init. If our
cd_file_load_sm stays pending longer than HW (CD latency) the gap
stretches across frames and trail_emit eats blob every frame.
idx0-vs-idx1 survival = whether needed CD sectors were cached.

Instrument notes: gwatch store_pc is stale (0xBFC205FC) for clean-C
writers — host rip->atos is the real attribution (populate chain
showed op_guarded_call/op_field_store_idx/cd_file_pump callers).
Per-frame spam fillers (img+0x1e counter, stg+0x14/+0x18) saturate
the 32K ring in ~25s — watch img header ranges only.

## Refinement 4 — MEASURED commit->populate gap: ~560-730 frames (~10s)

Clean gwatch capture on :4711 (narrow header-only ranges; the earlier
0x801F04C4+4 arm self-inflicted 0x801F04C6 slot-churn flood — C6 sits
inside C4-C7 — dropped it):

- vrr_entry seq5108 @cyc 93096502388, frame 136741 — img+0 written 0
  (record content) SAME cycle; second img+0=0 @f136904 (idx1 restore).
- POPULATE @cyc 93590782442, frame 137467: img+0=0x801c11b0,
  +8=0x801e3d08, +0x10=0x801c4588, +0x14, +0x18=0x801c46c8 — atomic,
  same cycle, store_pc 0xBFC205FC (BIOS CopyMem / blk_copy leg).
- GAP = ~726 frames / ~494M cycles (~12s) after restore#1,
  ~563 frames after #2. Populate cadence otherwise ~7K frames
  (every versus stage bringup).

=> img holds RECORD BYTES for ~10s post-commit, NOT a same-frame
race. Exposure = any trail_emit consumer pass (pad bit3 gate,
+0x9f gate, tp+0x3c>0 always true on records) during that window.
versus_win attack-mash keeps bit3 frequent => per-commit survival
is luck-of-the-draw across ~600 frames, matching observed
idx0-survive/idx1-wedge splits.

Commit frequency revised UP: vrr ctx on fresh :4711 shows
vsc_entry(stage=2, vs_confirm_d family) -> dec_finish -> vrr_entry
triples every ~2-5K frames on versus_win lanes. Commits are common;
wedge needs the unlucky frame-8 pass inside the blob window.

Open discriminator (peer): does DAT_1f800001 stage leave 8 during
the blob window on survivors (deterministic safety) vs stay 8
(wedge = re-entering fight render on stale img)? 0x1F800001 len1
now armed on all 6 lanes alongside img header ranges.

## Refinement 5 — survivor pattern is DETERMINISTIC; wedge = no-populate commit path

Phase-byte watch (0x1F800001, the versus SM phase counter) across two
full commit cycles on :4711 shows an IDENTICAL timeline both times:

  restore img+0=0 (x2, ~200f apart) -> phase churn 01/00/f0/f1/ff/00/
  02/03/04 -> POPULATE (img+0=0x801c11b0 header set, atomic) ->
  ~222f later phase bytes 06/07/08 (fight render resumes).

=> On survivors, populate lands ~222 frames BEFORE phase-8 re-entry,
every cycle. img is live before fight render resumes — deterministic,
not luck.

Wedged specimens confirm the inverse: :4706 frozen with phase=08
(fight render ACTIVE) + img=blob (zeros), vrr tail shows commit ->
restore src1 -> vsc_tail_gate -> etr -> vrr src4 and NO populate ever
after the commit. :4710 emu halted cleanly on wild fetch 0x04071800.

=> Wedge = a commit path that reaches phase-8 fight render WITHOUT an
intervening stage-load populate — i.e. versus rematch/same-stage
progression where the stage object is not reloaded. versus_win's
decisive side-A wins apparently always force stage change -> populate
-> survive; pb-mash lanes (:4706/:4707, draw/rematch prone) wedge
repeatedly, consistent.

Faithful-bug sharpening: guest code is identical either way; the only
divergence axis left is TIMING (populate is downstream of stage-load
CD completion). If same-stage rematch never triggers save_load state-0
on HW either, HW wedges too => latent GAME bug (versus rematch crash),
not a recomp defect. Open check: does versus SM ever reach phase-8 on
blob img on real HW — needs HW test or Beetle oracle replay of a
same-stage-rematch commit.

## Refinement 6 — RETRACTED: tail_gate is part of every commit, not the discriminator

Initial read claimed :4706's vsc_tail_gate+etr_entry+vrr src4 tail was
the divergent wedge path. WRONG — :4711 survivor commits show the
IDENTICAL tail on all 3 commits (vsc_entry -> dec_finish -> vrr srcN ->
~200f -> vsc_tail_gate + etr_entry + vrr src4 = engine_tables_restore
leg of the normal commit flow). :4711 survived all of them.

Standing discriminator: :4706 never received a populate after its
commit; :4711 always did (~500f post-restore, ~222f before phase-8).
Open question = what triggers save_load state-0 (stage reload) and why
:4706's versus path skipped it — same-stage rematch vs stage change.

## Refinement 7 — populate lives INSIDE phase-4 window; wedge = pipeline bypass

Phase pipeline (menu.c ~8264+, B36 ctx SM, guest 0x8014dxxx) writes
0x1f800001 through cases: 1->2->3->(4|5)->6->7->8->9/f0/f1.
battle_flow_state_machine case-4 (menu.c:734-748) pumps
menu_res_load_sm while phase==4; menu_res_load_sm's st20 calls
save_load_state_machine -> state-0 img populate.

Survivor timeline confirms: PH=04 write -> ~80f -> POPULATE (atomic)
-> ~225f -> PH=06/07/08. Populate is INSIDE the phase-4 window —
fully deterministic per bringup.

=> Wedge requires the pipeline to reach 8 WITHOUT passing phase 4.
Phase 7 is written only by L_st2 (menu.c:8732, conditional on
T+0x24==2 && T+0x54==T+0x24 inside the record-walk loop); phase 8 only
by case7. A versus path that enters the pipeline at 7/8 — or writes
phase directly — skips the load window entirely => img stays blob
=> trail_emit consumes record bytes => wild jalr. Candidates: versus
rematch/cancel path posting a deferred_cmd or phase write that
short-circuits case45. battle+0x8c=0 at :4706 freeze (not the
'already-done' marker), so menu_res_load_sm would NOT have early-outed
had phase-4 been reached — its phase machine likely never hit 4.

## Refinement 8 — img0 lifecycle measured: blob window IS normal intermission

Full 461-entry gwatch ring on :4711 (commit seq 11024, frames
~110K-296K) gives the complete per-cycle img+0 (0x801F04A8) timeline:

- phase-4 window: img+0 -> 0x801C11B0 (populated pointer) — every cycle
- MATCH-END commit (~phase 8): img+0 -> 0x00000000 TWICE ~170f apart
  (two writers: commit + engine_tables_restore leg), phase stays 8
- ~700f later, next bringup's phase-4 window repopulates img+0

=> The blob/zero window is NORMAL every-cycle versus intermission
state, ~700f long, entirely inside phase 8. :4711 survives it every
time; :4706 froze inside it (phase=8, img0=0, no populate pending).

REVISED WEDGE MODEL: not "phase pinned at 8 forever" but "trail_emit
consumes img0=0/blob DURING the normal phase-8 intermission window".
The only variable = consumer gates during that window:

- menu.c:922 — fighter_trail_emit gated on cmd_rec+2 bit3 (render rec)
- battle.c:11367 — entire particle block gated on spec+0x9e==0
  (battle+0x9e; vs_confirm_d:8115 writes it from attr_fl&0xe8==0xe0)
- battle.c:11534-11539 — spec+0x98 byte indexes table 0x801b1734
  UNCHECKED -> _tf guest ptr -> br2_call_clean (wild-jalr candidate)
- battle.c:11491/11512 — _DAT_801f04b0/_DAT_801f04c0 are POINTERS
  inside the img block; blob img => wild t4 -> prim_task_run wild

versus_win survives because it releases attack during intermission
(bit3 duty ~0). pb-mash keeps bit3 pulsing => wedge. Faithful
question: does retail trail_emit run during versus intermission at
all (fighter-despawn state), or does retail pad never produce bit3
there? Definitive test = Beetle-oracle replay of pb-style versus
session; diff gate state (spec+0x9e/0x98, cmd_rec bit3, tp+0x3c)
at equivalent frames. Consumer img-validity guard would violate
RULE -1; faithful fix = whatever gate HW actually has.

## Refinement 9 — gate dump: survivor window is deterministically safe

Live gate poller on :4711 caught a full img0=0 window (phase 8,
b92 0x0903->0x0d03 versus commit phases, ~14s):

- battle+0x9e = 0x00  -> spec+0x9e==0, fighter_trail_emit outer gate OPEN
- battle+0x98 = 0x03  -> spec+0x98 table index valid
- cmd_rec u16 @+2 = 0x0914 -> bit3 = 0 -> trail_emit SKIPPED entire window
- img0 stayed 0x00000000 the whole window; repopulated at next phase-4

=> Survival is DETERMINISTIC, not luck: the render record's
trail-active bit (cmd_rec+2 bit3, menu.c:922) is clear during versus
intermission because fighters are idle/despawned. The wedge requires
bit3=1 during the blob window — trail-active fighter state persisting
into intermission. pb-mash (continuous attack input) is the candidate
producer; versus_win releases attack -> bit3 stays 0 -> always survives.

Faithful question narrows to: what sets/clears cmd_rec+2 bit3 (the
trail-active render flag), and does retail clear it on round end where
our fighter-record restore leaves it set? If ours diverges -> port bug;
if retail also leaves it -> latent game bug needing Beetle proof.

## Refinement 10 — cmd_rec is ALSO record-restored; bit3 gate is record-luck

cmd_rec = 0x801f5258 — itself a victory_record_restore blk_copy
target (rec+0x1b0c, 0x90 bytes, menu.c:9908). During the intermission
blob window BOTH the img block (0x801f04a8 <- rec+0x1bdc) and the
render record (0x801f5258 <- rec+0x1b0c) hold versus-record bytes.

The trail_emit gate (menu.c:922, u16 @cmd_rec+2 bit3) is therefore
record-CONTENT dependent: the captured survivor window had
u16=0x0914 (record byte 0x14, bit3=0) — safe by record luck, not by
design. A versus record whose byte lands bit3=1 makes trail_emit run
against blob img -> wild via _DAT_801f04b0/c0 in-img pointers or the
spec+0x98 -> 0x801b1734 unchecked dispatch.

Explains rarity (record/character-specific) and keeps faithful bug
plausible: HW sees the same record bytes -> same bit3 -> same crash,
UNLESS our results_record_build writes divergent bytes (port bug in
the record layout) or HW trail_emit state differs. Next checks:
(a) compare live 0x801f5258/0x801f04a8 bytes vs the versus record
source on a wedged specimen; (b) audit results_record_build's
+0x1b0c/+0x1bdc section writers for port divergence vs disasm.

## Refinement 11 — reproduction strategy: record-byte diversity

versus_win lanes produce IDENTICAL record bytes every commit (same
characters + same decisive-win history -> cmd_rec always 0x0914,
bit3=0) -> can never wedge. The bit3=1 window needs diverse versus
record slots/bytes, which come from varied match outcomes (draws,
losses, different record-slot resolution in dec_walk).

Deployed versus_draw.py on :4716 (sparse random taps both pads ->
timeouts/draws -> diverse record history). pb-mash lanes remain the
natural wedge family (blind input -> varied outcomes). Gate pollers
on all lanes capture the first bit3=1 window with full gate state.

## Refinement 12 — :4706 byte-verified: trail_emit was NOT the killer; full alias map

Peer byte-verified frozen :4706: cmd_rec@0x801f5258 == rec+0x1b0c for all
3 record slots, and cmd_rec+2 = 0x0914 -> bit3=0 -> trail_emit gated OFF
for the entire post-restore window (copy order menu.c:9908 cmd_rec
BEFORE img @9909, so bit3 is record-fixed once img is blob). The
trail_emit/record-luck model (Refinements 9-11) explains A wedge family
but NOT :4706.

Deeper alias map from victory_record_restore (menu.c:9901): it restores
TEN live structures, not just img+cmd_rec:
  - 0x1f8000e8  <- rec+0x16cc, 0x210  (P1 fighter CTRL STRUCT itself)
  - 0x801f5328  <- rec+0x18dc, 0x230  (ctrl_a+0x38 table)
  - 0x801f5258  <- rec+0x1b0c, 0x90   (P1 control DESCRIPTOR table —
                  players_ctrl_init game.c:2810 stores it at ctrl+0x28;
                  also pad_buf/cmd_rec triple-alias)
  - 0x801f52e8  <- rec+0x1b9c, 0x40   (action.c:327 indexes via ctrl+0x14)
  - 0x801f04a8  <- rec+0x1bdc, 0x194  (img/particle table)
  - 0x801ffb0/0x801f0db0/0x801f0ae0/0x801f4d70/0x801f4e2c
  - 0x801e1b3c+bit*2160 / 0x801e2c1c+bit*2160 <- rec+4/+0x874, 0x870 each
                  (full 2160-byte fighter state records, both players)
  - 0x801e0f6c/+0x10e4, 0x801e1554/+0x13d8 (756/0x2f4 sub-blobs)

:4706 post-freeze RAM (read_ram still live): img = sparse-ZERO (not
dense record bytes — differs from survivor window expectation),
ctrlA/ctrlB/tblA/tblB = record bytes, fstate blobs restored, phase=8,
battle+0x92=0x030b. ent_bc=0x801f0270 same as survivor.

Refined exposure model: wedge = ANY per-frame consumer iterating the
restored fighter/control structures while versus SM hasn't yet
re-driven bringup/despawn — fighter-active state is the second gate.
On :4711 survivor the same record bytes sit in tblA/ctrlA benignly
because no consumer runs them in that phase window. Discriminator for
next wedge vs survivor: fighter-slot active flags + which consumer pc
was live. Deep-window dumps armed (/tmp/deep_window.py on :4711/:4712/
:4718) capturing img+tbl+ctrl+fstate at img0==0.

## Refinement 13 — ROOT CAUSE FOUND: results_record_build snapshot sources wrong (port bug, disasm-verified)

Ghidra was down; dumped live code bytes via read_ram on :4711 and
disassembled with capstone. results_record_build @0x80127c60 HW copy map:

  rec+0x16cc <- 0x1f8000e8  (0x210)
  rec+0x18dc <- 0x801f5328  (0x230)
  rec+0x1b0c <- 0x801f5258  (0x90)
  rec+0x1b9c <- 0x801f52e8  (0x40)
  rec+0x1bdc <- 0x801f04a8  (0x194)   <- PORT HAD 0x801f54a8 (dead buf)
  rec+0x1d70 <- 0x801ffb0   (0x108)   <- PORT HAD 0x801f0fb0 (live slot tbl!)
  rec+0x1e78 <- 0x801f0db0  (0x200)
  rec+0x2078 <- 0x801f0ae0  (0x2d0)
  rec+0x2348 <- 0x801f4d70  (8)
  rec+0x2350 <- 0x801f4e2c  (8)

victory_record_restore @0x80128268 verified correct in port (all ten
targets + lengths match disasm, incl. 0x190-loop + tail words).

Impact: every versus record build snapshotted img from DEAD 0x801f54a8
(never written anywhere in the game -> zeros/stale) instead of live
0x801f04a8, and snapshotted 0x801f0fb0 (live 0x84-stride slot table)
instead of 0x801ffb0. Restore then wrote that sparse garbage into live
img -> img's node-array ptrs/count fields = stale/zero -> any consumer
reaching them during the intermission window = wild. Explains:
- sparse img on :4706 (faithful copy of wrongly-sourced record bytes)
- rarity (needs consumer gate 'active' on garbage fields)
- why :4706's trail_emit was off yet it still wedged (other img
  consumers: _DAT_801f04bc loop bound, _DAT_801f04b8 prim ptrs)
- why versus_win 'survived': gates happened to read inactive

FIXED in both trees: br2-recomp game/menu.c:5248-5249 and
br2-wt-devin-fb game/menu.c:5246-5247 -> 0x801f04a8 / 0x801ffb0.
Commit 876e8307 (master). build-macos rebuilt; verification lane :4720
booted on fixed binary with versus_win driver.

## Refinement 14 — FIX VERIFIED at runtime: records now carry live img

Fixed-binary lane :4719 (pb-mash, the original wedge family): vrr_trace
shows 6 vrr_entry restores + 3 versus_stage_commit + 3 etr_entry, frame
advancing, NO wedge. Record inspection: rec+0x1bdc img section head =
`b0111c80 01000000 083d1e80 ...` — byte-identical to live img
0x801f04a8, img+0 = 0x801c11b0 (VALID, never 0). The blob-img exposure
window is eliminated at the source: restore now writes real img state.

Detection note: img0==0 window trigger no longer fires on fixed binary
(records hold valid img+0) — expected; verification switched to direct
record-vs-live byte comparison.

Baseline for contrast (old binary :4711 window): img section 121/404
nonzero, head zeroed — corrupt snapshot. stage_char_data_load
@0x80129218 disasm-audited clean (K=idx*23140, all three bulk copies
src/dst/len exact). Audit of the full record-family blk_copy set shows
build/restore now perfectly symmetric.

Extra fixed lanes :4721/:4722 booted on fixed binary + pb-mash
watchdogs for soak coverage.

## Methodology note — live-code disasm fallback

When the Ghidra MCP is unavailable, guest code bytes can be dumped via
the runtime debug server (`read_ram` on any live lane at the function
address) and disassembled locally with capstone
(CS_ARCH_MIPS/CS_MODE_MIPS32|LITTLE_ENDIAN). This carried the
results_record_build verification end-to-end: full copy map, loop
bounds, tail-word handling, stride math, and flag packing were all
checked against real guest bytes. Tools used: /tmp/rrb.bin,
/tmp/vrr.bin, /tmp/scdl.bin dumps + one-off capstone scripts.

## Refinement 15 — WEDGE SPECIMEN :4718 (buggy binary) — mechanism proven end-to-end

:4718 (pb-mash, old binary) froze at frame 98214 during versus
intermission. Postmortem RAM:

- img (0x801f04a8) = sparse garbage, img+0 = 0 — NOT live img
- img bytes == record idx1's rec+0x1bdc section with only 3 field
  diffs (offsets 68/69/76 = post-restore live updates) => restore
  faithfully wrote the CORRUPT record section
- rec img sections nz=113-124/404, matching dead-buffer 0x801f54a8
  nz=123 — records were built from the dead snapshot source exactly
  as R13 diagnosed
- tblA/tblB = record bytes 130f14090d... + heap ptrs (same family
  as :4706)
- pcctx rings show BIOS/kernel spin morphology identical to :4706
  (op=1 IRQ dispatch noise at 0xBFC07xxx)

This is the third wedge specimen (:4706 spin, :4707, :4718) and the
first with full record-vs-img byte lineage proving the corrupt
snapshot -> restore -> consume chain. Fixed binary makes img+0 =
0x801c11b0 always, eliminating the exposure.

Full dump: /tmp/wedge_4718_full.json (+ /tmp/wedge_4718_state.json).

## Refinement 16 — specimens :4717/:4718 terminal morphology = FAIL-FAST unknown dispatch; :4717 is 4th specimen

Correction to R15: :4718 did not spin — emu_4718.log shows
`FATAL: FAIL-FAST unknown dispatch: addr=0x1422A780 ra=0xBFC06694`
(emu halted, debug port stayed live; "frozen frame 98214" was the
halt). :4717 (pb-mash, buggy binary, started 08:50 pre-rebuild)
terminated identically at frame 165071:

- `addr=0x15C48C44 phys=0x15C48C44 ra=0xBFC06694 a1=0x801E82D4`
- $v0 = wild target (dispatch trampoline at ra=BFC06694)
- record img sections still sparse-corrupt postmortem:
  idx0-3 rec+0x1bdc nz = 140/141/134/132 of 0x194 — dead-buffer
  pattern, live img head zeroed (nonzero=139)
- rec+0x1d70 sections show the OTHER bad snapshot's signature
  (small counters 0x0400/0x0204/0x023b vs live 0x801ffb0 zeros)
- needle 0x15C48C44 absent from all of 0x80100000-0x80200000
  postmortem — target was consumed/derived, not a stored literal

Specimen count on buggy binary: :4706 (spin), :4707, :4718
(fail-fast 0x1422A780), :4717 (fail-fast 0x15C48C44). Two distinct
terminal morphologies (spin-wedge vs fail-fast wild dispatch),
same versus pb-mash driver family, same corrupt-record postmortem.
Fixed binary: :4719-:4722 + peer :19943, zero wedges.

Lane bookkeeping: halted :4717/:4718 emus were restarted on the
FIXED build-macos binary (buggy binary no longer exists on disk;
peer's :19943 remains the buggy control). fn_filter armed
0x80128b00-0x80129300 on all fixed lanes to test whether the
unmapped persist fn 0x80128fb8 ever enters during versus cycles.

## Refinement 17 — record-lifecycle phase trace on fixed binary: rec+0x1bdc = live img through every ph=8 window

1 Hz phase sampler on :4720 (versus_win, fixed binary, ~7.5 min,
~20 round transitions): gs=8 ph cycles {0,1,3,4,240,255}->8.
rec idx0 +0x1bdc head vs live img 0x801f04a8 head:

- ph=8 (fight + post-commit intermission — the wedge window):
  rec0img = b0111c80 (=0x801c11b0, live img+0) in EVERY sample,
  with only momentary 00000000 blips during rebuild (~1s)
- ph=3/0/1/255/240: rec0img = b0111c80 (committed snapshot state)
- ph=4 (~1s, once per transition): rec0img cycles through
  e8684d88 / ff32fd01 / 24411420 / 0e2b1dcc / 00000000 —
  deterministic per-transition values

The ph=4 values are NOT corruption: the 0x235c record slot is
dual-purpose — during fight/char-data phases +0x1bdc holds fight-
record content (stage_char_data_load / per-round reload), and the
img-section interpretation only applies after
results_record_build snapshots live img at match end. Cross-lane
check: identical ph=4 values appear on :4719/:4717 (pb-mash) —
deterministic transition states, not lane-specific garbage.

Conclusion: on the fixed binary the record table carries valid
live img (img+0 = 0x801c11b0, never persistently 0) through every
phase where victory_record_restore can consume it. The exposure
window is eliminated at the source; remaining transient rewrites
complete before the next restore.

Sampler: /tmp/phase_trace.py (log /tmp/phase_4720.log).

## Erratum — 0x80128fb8 is a 28-byte record accessor, not a persist fn

Correction to R16/R17 wording: generated/SLES_017.22_full_01.c shows
br2eu_func_80128FB8 is only 7 instructions — a leaf helper that
loads a0+0xcc, increments a2, reads lh(v0+2), and returns
0x801C0000+0x47C0 = &record_table[0]. It is a record-slot accessor,
not a record->card persist function. fntrace total=0 on all lanes is
expected and non-probative: the clean-ported versus paths
(dec_walk/dec_wrap/victory_record_restore in menu.c) implement the
same walks inline in C and never dispatch to the guest helper.
Versus records remain session-RAM rematch state; no card persist
path exists for them.

## Refinement 18 — specimen wave: :4712/:4714/:4715 fail-fast + watchdog aborts :4711/:4713/:4716

Buggy-binary control lanes kept dying through the soak (~6h in):

- :4712 FAIL-FAST misaligned dispatch 0x90631801 (frame 1112530)
- :4714 FAIL-FAST unknown dispatch 0x1E6CC400 ra=BFC06694 (frame 903050)
- :4715 FAIL-FAST (frame 477337); postmortem live img HEAD ZEROED
  (nz=7/32) — the wild-jalr exposure state itself
- :4714 postmortem: all 4 rec imgsecs sparse ~135/404 zeroed heads
  = dead-buffer corrupt pattern
- :4711/:4713/:4716 starvation_watchdog aborts after ~7s heartbeat
  loss; GW tails show BIOS event-loop PCs (BFC205FC/BFC06694) =
  wedge-spin morphology starving the heartbeat

Specimen tally on buggy binary: :4706, :4707, :4711, :4712, :4713,
:4714, :4715, :4716, :4717, :4718 — ~10 lanes, two morphologies
(spin-wedge, fail-fast wild dispatch), zero on 7 fixed lanes
(6 versus + 1 arcade :4724). Buggy binary no longer exists on disk;
dead lanes were restarted on the fixed build. Peer's :19943 is the
sole remaining buggy control.

## Refinement 19 — flip call + soak tail + CONTINUE-load status

Soak tail (post-fix, fixed binary): 12 versus lanes (:4711–:4722,
versus_win / versus_full / versus_draw / versus_fight_mash_pb) +
arcade lane :4724 — tens of millions of frames, multiple versus
commits/intermissions per lane, ZERO wedge recurrence. Buggy-binary
specimen rate was ~10 lanes in ~6h (~1.5/hour). Statistical closure
called: peer's :19943 (sole remaining buggy control) flipped to the
fixed binary for extra soak coverage.

CONTINUE-load verification — BLOCKED, root reason documented: every
lane reports mc_cmds=114 / mc_reads=111 — the boot-time card TOC
scan only. Versus records are session-RAM rematch state (no card
persist path exists for them), and neither versus_* nor
arcade_fight_mash drivers reach any gameplay event that queues card
work (_DAT_801c15f0 pending-work flag is only set by save-related
scene transitions the drivers never hit). saves/card*.mcd remain
valid-format but empty. Producing a real BR2 save requires either
story-mode progression to a save point or memcard-manager menu
navigation — neither driver exists yet. The card-write path itself
was previously verified on :4651 via tools/card_load_probe.py with a
fabricated BESLES-01722BR2 dirent.

## Refinement 20 — save-path investigation (CONTINUE-load unblock attempt)

PS1 MC format decoded (dirent: [0]=0x51/52/53/A0 state, [4:8]=size,
[8:10]=next-block link, [10:30]=name; file = SC title frame + 3 icon
frames + data, 8KB blocks chained via dir frames 1-15).

memcard_file_flow (save.c) state machine mapped: dlg_state 0 = 4-item
menu, 0x10 = dispatch, 0x11 = YES/NO (ow_flag: confirm&0xe0 proceeds
when ow_flag==0, &0x10 cancels to 0x20, &0xa000 toggles), 0x12/13 =
banner, 0x14 = op dispatch, 0x15 = result, 0x16 = post. dlg_type:
0=LOAD(mc_data_read), 1=SAVE(mc_data_write), 2=FORMAT, 3=read_queue,
4=CHECK(mc_op_dispatch_b), 5=card-changed. Strings verified live:
"SAVE TO MEMORY CARD %s ?" YES/NO @0x8012181c/20.

Interactive findings (:4730, tools/save_write_probe.py):
- gs=11 sel7 -> card-manager row -> memcard_file_flow(0); cursor_idx
  at desc+8, dlg_state at desc+3 (find_desc magic 0x80165698).
- Item confirm: CROSS(0xbfff) at YES/NO proceeds to op; TRI(0xefff)
  and CIRCLE(0xdfff) cancel. DPAD cluster does nothing at 0x11.
- CHECK item ran ~150 card reads, found no BR2 data -> no save offer.
- mc_data_write stalls in card-job poll if entered on dirty
  card-manager state (post-CHECK abort) — needs clean flow entry.

Auto-save path: _DAT_801c15f0 (pending-work flag) + gate byte
config+0x22 (@0x801c1222) -> memcard_poll_frame -> flow(1) ->
dlg_type=1 SAVE directly. Flag drains ONLY in gs5 loop (never during
gs8 fights). Poking both on :4730 produced card reads + a modal
prompt at gs5ph0 that only TRI dismisses — no file written (save
buffers likely unpopulated at title; real trigger is gameplay
progress events).

KEY: :4724 arcade lane has flag=1 pending from REAL gameplay
(config gate was 0). Gate poked -> watcher /tmp/save_watch_4724.py
armed for drain window -> real save write would land BESLES-01722BR2
on saves/card*.mcd.

## Refinement 21 — :4724 auto-save drain: CHECK outcome, no write

:4724 arcade lane carried flag=1 (pending work) from real gameplay;
gate poked -> drained at first gs5ph0 window after fight end.
mc_cmds 114->152 = ~38 card READS (TOC/file scan), ZERO write cmds,
no BESLES dirent on either card. gs5ph0 modal prompt appeared;
SQ+CROSS dismissed it -> attract. No save file produced.

Interpretation: _DAT_801c15f0 pending work resolved as card CHECK /
notify ("no BR2 data on card" path), not a save write — the flag
alone does not carry save intent; the flow's dlg_type is chosen by
card-content scan outcome. Real BR2 saves are written at story-mode
save points where the save-data staging buffers
(DAT_801b45f4..DAT_801b4618 + DAT_801c11e0) are populated by
gameplay progress — versus records are session-RAM (proven R17/R19),
arcade_fight_mash never reaches a campaign save point.

CONTINUE-load remains BLOCKED on producing a genuine save: requires
story-mode progression driver to a save point (arcade campaign
milestones), not versus/arcade-mash coverage. Card WRITE path itself
verified previously on :4651 via fabricated dirent.

## Refinement 22 — pad-word decode + modal resists all probed inputs

_DAT_1f80007c is the ACTIVE-HIGH pad word (1=pressed, same bit
positions as the active-low injection masks): verified live —
CROSS hold shows 0x4000. Menu bit semantics at dlg_state 0x11:
&0xe0 = dpad RIGHT/DOWN/LEFT = confirm, &0x10 = dpad UP = cancel,
&0xa000 = CIRCLE/SQ = YES/NO toggle.

On :4724 the flag re-arms on every arcade char-select exit (watcher
confirms repeated drains). Each drain produces ~38 card reads then a
gs5ph0 modal (dlg byte3=0x11) that resisted CROSS/DPAD/R/D/L singles,
SQ+CIRCLE toggles, shoulders, START, SELECT — only TRI dismisses to
title and SQ+CROSS dismisses to attract, neither producing writes.
Most likely the auto flow resolves as card-CHECK/notify (empty card
-> "no BR2 data" path) rather than offering SAVE; or the YES/NO needs
a button outside the probed set. mc_cmds static throughout = zero
write commands issued.

CONTINUE-load stays BLOCKED: needs either a populated save staging
buffer (story save point) or the actual YES-confirm sequence.

## Refinement 23 — modal dismissed (CIRCLE+RIGHT) — still no write

The gs5ph0 modal on :4724 finally yielded: CIRCLE(0xdfff) toggle +
RIGHT(0xffdf) dpad-confirm exited to gs5ph2 mode menu. mc_cmds stayed
190 — zero write commands. Third independent drain (flag re-arms every
arcade char-select exit) all resolve check-only: the auto-save flow
never reaches mc_data_write because the card has no existing BR2 file
and/or the save staging buffers carry no save-worthy delta at these
transitions.

CONTINUE-load final status: BLOCKED on real save production. All
instrumentation mapped; watcher /tmp/save_watch_4724.py remains armed
for any organic BESLES-01722BR2 write (would need story-mode save
point or versus-record persistence — latter proven session-RAM).

## Refinement 24 — auto-save instant-abort root cause: slot-state cells = 3

Live observation on :4724 caught the full auto-save drain:
dlg_state walked 0x14 (op dispatch) -> 0x20 (exit) with mc_cmds FROZEN
at 190 — the op issued ZERO card commands. mc_data_write aborts before
probe stage when its entry gates fail.

Root cause found: guest slot-state cells 0x801b43e8/0x801b43ec (per
memcard slot) both read 3 = "card needs recheck" — written by
mc_op_result_poll on ret 3/4 and consumed by mc_data_write/read as a
hard error (slot==3 -> return 0xf / op_rc!=0 -> flow exits to 0x20).
Boot-time card CHECK on the empty saves/card*.mcd almost certainly
marks both slots 3 ("card changed / no BR2 data"), so EVERY auto-save
drain dies instantly at the op — explaining all prior check-only
outcomes (the ~38 reads in R21 were the flow-entry TOC scan, not the
op itself).

memcard_poll_frame (game.c:1530) drains _DAT_801c15f0 -> flow(1) once
per gs5 outer-loop frame (state5_match_frame, between match_loop
returns) — flag clears BEFORE flow runs, so a failed op does not
re-arm; re-arms come only from gameplay progress events (arcade
char-select exit on :4724, never on versus/title lanes).

INTERVENTION: slot cells cleared to 0 on :4724 and :4730 via write_ram;
flag re-armed on :4730 (won't drain — title screen never returns to
state5_match_frame; needs a match cycle like :4724's). New watcher
/tmp/slot_watch_4724.py logs slot cells + flag + mc_cmds every 3s.
Next organic drain on :4724 is the decisive test: if slots stay 0 and
mc_cmds grows with WRITE commands + BESLES dirent lands, CONTINUE-load
unblocks; if slots re-mark 3 before the op, the empty card itself is
the blocker and a synthetic BESLES-01722BR2 card image is required
(dirent format decoded; file payload = 0x200 hdr + 0x480 data + 0x80
XOR-checksum frame per mc_data_write stage2).

## Refinement 25 — BREAKTHROUGH: full auto-save drain driven to op completion

Three stacked blockers found and cleared on :4724:

1. Slot-state cells 0x801b43e8/ec = 3 ("needs recheck") -> cleared (R24).
2. Channel-job block 0x801febe0 stuck st[0]=2 with NO cd/mc traffic —
   a leaked job starving cd_chan_job_submit. Manual clear let
   chan_job_pump complete it; st[0] returned to 0 and STAYED 0.
3. _DAT_1f80007c (the pad word memcard_file_flow polls) is FROZEN at
   0 during the blocking flow — pad_state_refresh lives in frame_tick
   which the flow starves. Live pad is at 0x1f800084. Workaround:
   write_ram 0x1f80007c directly — 0xaae0 (toggle+confirm in one word)
   advanced the parked 0x11 YES/NO prompt.

RESULT: drain ran mc_data_write path — mc_cmds 190->266 (+38 read
scans, +5 non-read cmds), flow walked 0x11->op->0x20/0x21 exit.
However NO BESLES dirent landed on card1/card2 (block0 all-free,
12-byte diff vs card2 = backup-dir timestamp only). The op issued
commands but the save file did not materialize — either the write
stage failed silently (card busy/dirty at SIO level) or op_rc!=0
after the read scans (e.g. mc_file_cmd_stable_poll ret 4 retry ->
error). mc_read_done(254) < mc_reads(261): 7 reads never completed.

NEXT: next organic drain on :4724 now runs with clean slots+channel;
watch for dirent. If writes still absent, instrument which
mc_data_write stage returns nonzero (mc_file_cmd_stable_poll /
mc_job_b_result_poll / mc_op_seq_probe) — candidates: card dirty
flag, free-block scan finding 0 blocks, or SIO write NAK.

## Refinement 26 — drain pattern fully characterized; write-path wall localized

Every auto-save drain on :4724 now reproduces identically (3 observed):
flag arm -> gs5 match boundary -> flow(1) -> ~38 card READS (TOC/dir
scan) -> a card op returns result 3/4 -> slot cell 0x801b43e8 re-marks
3 -> flow re-prompts dlg_state 0x11 as dlg_type=5 ("MEMORY CARD
CHANGED" save offer) -> auto_poker confirms (0x1f80007c=0xaae0 poke)
-> dlg_type=1 SAVE -> mc_data_write -> SAME result 3/4 -> slot=3 ->
exit 0x20/0x21. mc_cmds +38/drain, mc_reads track cmds (~5 non-read
= sector probes), ZERO file writes, no dirent.

The 3/4 is the BIOS card-op job result (cd_job_result sp14 <-
0x801febd4 <- chan_job_pump completion <- card-op callback return).
Reads succeed; the op that would create/write the file returns
retryable-error. Slot=3 marker is written for BOTH ret==3 and ret==4
branches so the exact code is ambiguous, but both are "card busy/
changed, recheck" class — NOT "no card" (reads prove presence) and
NOT checksum-bad (would be a different path).

Channel-job block 0x801febe0 re-wedges to st[0]=1/2 during each drain
(leaked job again) — cleared manually twice; the drain's own op
probably submits then the completion never lands, which may BE the
3/4 cause: the card op times out waiting for a completion that the
starved chan_job_pump can't deliver. CHICKEN-AND-EGG candidate: if
chan_job_pump isn't running during the modal flow (same starvation
class as the frozen pad word), EVERY card op result reads stale/3/4.

NEXT HYPOTHESIS (highest value): chan_job_pump (0x801a0110, registered
via cd_chan_block_init(7,...)) is a per-frame channel callback — if
the gs5 memcard_file_flow blocking loop starves the CD/channel pump
that invokes it, card ops can't complete -> result 3/4 -> save
impossible by construction in this state. Verify: does the channel
pump run during flow? If not, the fix is pumping it inside the flow
loop (faithful: guest would have the same structure — check whether
guest flow calls the pump or whether IRQ-driven completion is what's
missing in clean port).

## Refinement 27 — save blocked INSIDE OpenBIOS BU layer: "Access Denied. : system busy"

Full drain decode via hle_dump (records every A0/B0/C0 kernel call with
args+ra) + card_txn_dump (full SIO byte streams) on :4724:

Per-drain BIOS call sequence (seq ~37392-37724):
1. B0/0x4F x35 — sector reads a1=0..0x23, buf 0x4D28 = buInit card scan
   (header + 15 dirents + 20 broken-table sectors). All succeed.
2. B0/0x42 a0=0x801FED60 a1=0x801FED80 a2=0x4E93 — cd_file_record_lookup.
3. B0/0x32 a0=0x801FED80 a1=1 a2=0x32 — file open attempt #1.
   0x801FED80 region contains the built name "BESLES-01722".
4. A0/0x3F x4 + B0/0x32 a0=0x801FED80 a1=0x00010200 a2=0xBFC0973B —
   open attempt #2 with mode 0x00010200 (high16=1 block = "1 BLOCK
   REQUIRED" dialog text matches).
5. A0/0x3F x4 more, then B0/0x35 printf spam: a1=0x801F68F0 =
   "Access Denied. : system busy\r\n" — rep counts up to 95M (hot
   retry loop inside the game/BIOS file layer).

SIO side: 342 txns total, cmd histogram = 336x 0x52 (read) + 6x 0x57
(write) — ALL writes are sector 0x003F only, end_reason=success.
Sector 0x3F = OpenBIOS buInit header-backup slot (backupunit.c:222
`syscall_mcWriteSector(deviceId, 0x3f, buffer)`); payloads evolve per
drain (fe f9 00 02 0a...) = the card flag/info record cardInfo
maintains. ZERO dirent (sectors 1-15) or data (>=0x40) writes ever.

Root-cause localization: the file open is denied by the OpenBIOS BU
layer because a backup-unit operation never completes —
dev_bu_open's `if (g_buOperation[port] != 0) return 1` (device.c)
fires forever. g_buOperation is set by cardInfo (=1) / buReadTOC (=4)
and cleared only by buFinishAndTrigger inside buLowLevelOpCompleted —
i.e. the async card op's completion path. Reads complete (sync wait
loop works); the op that sticks is the cardInfo/flag or write op whose
completion callback never runs. Suspect: SIO card-done IRQ -> BIOS
card driver -> buLowLevelOpCompleted chain has a gap for the op type
issued during the save flow (faithful-core IRQ/event-delivery area,
NOT a game-port bug).

Flow-level semantics confirmed (save.c): auto-save a0=1 skips the 0x11
prompt (ow_flag=-1), runs mc_data_write -> op_rc=3 -> dlg_type=5
"MEMORY CARD CHANGED" prompt -> ANY confirm -> dlg_state=0x20 -> a0=1
-> EXIT. The save can never proceed past op_rc=3 in this state; on
real HW op_rc=3 wouldn't occur because the BU layer wouldn't be stuck.

NEXT: identify which async op leaves g_buOperation set (read the
kernel global live during a drain) and trace its completion path —
check whether the card-done IRQ for that op type fires
(sio_irq_ring / event_ring) vs the op being issued on a channel the
driver doesn't service.

## Refinement 28 — "system busy" = orphaned channel-job state (counter=-1, sblk=1)

Correction to R27: "Access Denied. : system busy" is a GAME string
(libmcrd error table @0x80125ce8+, found live at 0x80125e8c), printed by
the game's own channel-job guards — NOT an OpenBIOS message.

Mechanism (all disasm-verified ports in game/cd.c, game/save.c):
- Shared job state block @0x801febe0: [0]=state (>0 = busy).
  Guards in mc_issue / mc_file_cmd / cd_mc_op_wait / cd_chan_job_pump /
  cd_job_start_e / cd_submit_check all print "system busy" /
  "event multiple open" and bail when [0]>0.
- Job slots: fn ptrs @0x801fef60+idx*4, 16B entries @0x801fef20+idx*0x10,
  allocator counter @0x801be768 (cd_job_slot_alloc: idx=ctr+1, ctr<4).
- chan_job_pump (0x801a0110, registered via cd_chan_block_init(7,...),
  runs every frame — +0x50/+0x54 counters verified advancing):
  only when sign(ctr)==0 does it op_chan_fn_invoke() the LIFO slot fn
  (0x8019eb00 cd_job_exec coroutine or 0x8019e798); on ctr->-1 it
  completes: clears sblk[0], moves results to 0x801febd0/d4, calls
  blk+0x44 fn.
- op_chan_fn_invoke decrements ctr only when the coroutine returns
  nonzero (done). Coroutines yield 0 while waiting.

Live state on :4724 (frozen): ctr=0xffffffff (-1), sblk[0]=1,
fn[0]=0x8019eb00 fn[1]=0x8019e798, entries {type 0x1f, type 0xb}.
Both slots consumed (ctr=-1) but sblk[0] never cleared — the
sign-transition completion was never observed inside chan_job_pump
(last decrement must have run outside its sign==0 window, or the
completing coroutine re-armed sblk via a path that skipped alloc).
chan_job_pump now skips forever (sign!=0) -> permanent "system busy".

Poked ctr=0 live: coroutine type-0x1f re-dispatches to b_qaread ->
cd_queue_a_read() = packed marks @0x801fef90-a c — ALL ZERO and
cd_pending_args_pump clears them every call. Marks are set by
cd_queue_a/b_mark (0x801a0b10/0x801a0b60) = the 8 hw-chan object
callbacks allocated in cd_hw_chan_init via bios_tramp_b008
(objects 0xf1000000-7, pending args @0x801fef70-8c = those handles).
The object callbacks fire on BIOS event delivery for channel ops.

=> The card FILE op's completion event never reaches the game's
channel object -> queue never marks -> coroutine waits -> job orphan.
Reads (336x cmd 0x52 + 6x 0x57 sector-0x3F writes, all SIO-success)
are synchronous BIOS calls that don't need this path. The async file
op (B0/0x32 opens seen in hle_dump, mode 0x00010200) is the one whose
completion event is missing — points at HLE-BIOS event delivery for
the file/device service, faithful-core territory.

## Refinement 29 — full causal chain: orphan job -> queue-A wait -> B0/0x32 open fails err 0x13

Live pokes on :4724: write_ram is SINGLE-BYTE (val&0xff) — counter
@0x801be768 needed 4 byte-writes. After ctr=0 the stale fn[0]
(0x8019eb00 = cd_job_exec) re-dispatches each chan_job_pump tick;
type-0x1f coroutine correctly waits on queue-A marks (returns 0,
ctr stays 0) — i.e. the channel machine is now in its faithful
"waiting for event" state. sblk[0]=1 remains until the event arrives.

Kernel/BIOS layer fully mapped this session:
- B0 dispatch: vector stub @0xB0 -> B0Handler @0x2aa0 -> B0table
  @0x000049cc (96 entries, mixed RAM/ROM targets).
- B0/0x32 @0xBFC046C0 = file-open dispatcher: path parser
  @0xBFC043D0 (splits "name:rest", strips trailing digits as unit
  number), device lookup @0xBFC041D0 walks device table
  @0x5f18..0x6238 stride 0x50 calling A0/0x17 strcmp per entry.
- Registered devices (live dump): "tty", "cdrom", "bu" — memcard =
  "bu" (backup unit). Unknown-device path prints "%s is not known
  device"/"Known devices are:" (the A0/0x3F calls in hle_dump).
- lasterr cell @0x4bf0 = 0x13 -> open failed at the parse/device
  stage (err 0x13 stored when parser returns -1).
- Path construction (game): template "bu00:" @0x80125f6c, bytes 2/3
  overwritten with hi/lo nibble digits of chan; chan = p0?0x10:0
  (save.c mc_data_write) -> slot1 path = "bu10:BESLES-01722...".
- EVENT_BU class = 0xF4000001 (confirmed: kernel undeliver fn
  @0xBFC07570 calls B0/0x20 x4 specs {4,0x8000,0x2000,0x100} —
  exactly the game's queue-A EvCB specs; queue-B class 0xF0000011
  delivered from card driver @0x3a44).
- buFinishAndTrigger-equivalent @~0xBFC00E80: clears per-port cells
  (@0x4ba4/0x4c80/0x4c78 + port*4 — all read 0 = BU layer idle, NOT
  busy) then tail-calls deliverEvent(EVENT_BU, spec=a1) via B0/0x07.
- DeliverEvent deliveries observed in hle ring: (0xF4000001,4) x12,
  (0xF0000009,0x20) x1235, (0xF0000003,0x40) x514 — NO BU file-op
  spec ever delivered => the BU file operation never completes
  (or never starts) => game's queue-A never marks => job waits
  forever => "system busy".

Open question narrowed to: does B0/0x32 reach dev_bu_open, and does
the "bu10" unit parse produce a valid port? If dev_bu_open runs and
returns error/busy, g_buOperation (int[2], pcsx-redux backupunit.c)
is the next cell to read — candidates @0x4bxx-0x4cxx all zero, so
the BU layer looks idle; the failure may be in the path/unit parse
or a missing device registration for the "bu10" form.

## Refinement 30 — ROOT CAUSE: port wrote MC path into state block, not path buffer (fix 240c6c59)

hle_dump ring + live RAM + guest disasm converged on the real bug —
it was never a BIOS/BU-layer stall. "Access Denied. : system busy"
(guest printf 0x80125e8c) fired because the port corrupted the mc
state block itself:

Guest mc_file_cmd @0x8019fb9c builds the path "bu%02x:<name>" into
its STACK frame (sp+0x10) via cd_file_header_copy(0x801a01bc)+
cd_strcat_guard(0x801a0530), then B0/0x32(sp+0x10, mode). The state
block 0x801FEBE0 is separate and only holds job state.

Port bugs (both trees, save.c):
- mc_file_cmd: header_copy+strcat targeted cblk=0x801febe0 instead
  of fr+0x10. Consequences: (a) "bu10:" + filename overwrote
  cblk[0..1] -> cblk[0]=0x30317562 >0 -> every subsequent
  `if (cblk[0])` busy-check printed "system busy" and returned -1
  (the 95M-print hot loop); (b) BIOS B0/0x32 received UNINITIALIZED
  fr+0x10 -> device parse failed -> lasterr 0x13 + "X is not known
  device" + "Known devices are: tty cdrom bu" (observed live in the
  hle ring at seq ~37658-37740).
- mc_issue/mc_job_issue_a/b: guest writes path into sblk+0x24
  (0x801FEC04, the embedded cmd blk, verified @0x8019f3ec/0x8019f644);
  port wrote to sblk base -> same state corruption + empty cmd blk.

Runtime evidence chain: ring showed B0/0x32 a0=0x801FED80 (=fr+0x10,
uninitialized frame garbage containing stale "BESLES-01722") ->
A0/0x3F "%s is not known device" -> device list dump -> repeat.
BIOS cells 0x4ba4 (g_buOperation) all zero — BU layer was idle all
along; DeliverEvent spec=4 x12 were normal card-scan events.

Fix: header_copy/strcat now target the same buffer the BIOS call
receives — fr+0x10 for mc_file_cmd, sblk+0x24 for mc_issue.
Built build-macos (ninja clean), committed 240c6c59, pushed;
:4724 restarted on fixed binary with all watchers/drivers re-armed.
