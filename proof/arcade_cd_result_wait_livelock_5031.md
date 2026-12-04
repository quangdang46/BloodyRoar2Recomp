# :5031 freeze specimen — arcade-mode gs=8/ph=8, CD result-wait livelock

Date: session 73, HEAD `046fa15f` (includes `cd_kobj_init_b_cps`
yield-preserving re-land `62434a4b`). Headless lane `:5031`,
`versus_fight_mash_pb.py` driver (mis-navigated to **arcade/1P** — see
§6), `VERSUS_A4_RESET=1`.

Full dump: `/tmp/wedge_5031_manual.json` (all debug-server rings).

## TL;DR

Versus-style frozen-fight specimen **in arcade mode** (`sig=0x00,0x00`,
NOT versus `0x02,0x01`): `gs=8 ph=8` for 25+ min, fighters' 0x200-byte
ctrl structs **byte-identical** across samples (healthy lanes show
50–98 diffs/1.5 s), `battle+0x94` round timer frozen at 2782 with **zero**
gwatch writes. Frames advance at full speed; vblank/CD IRQs fire.

Main thread (TCB `0x00008FE0`) is **livelocked in the CD deferred
coroutine**: `sp_ring` shows an identical 3-switch loop every frame —
game stack `0x801BDD30` ↔ kernel idle `0x8548` ↔ back — resuming at
**`0x8019A87C` (`cd_irq_init_seq` entry)** each iteration. Stack residue
decodes the parked call chain (youngest→oldest):

```
cd_result_wait_a+0x170 (0x80196A3C)   <- parked: CD result wait
cd_cmd_issue+0xc8        (0x80196EDC)
cd_read_step_cb+0x260    (0x80198824)
cd_response_pump+0x3c    (0x80197A34)
cd_dma_chan_reset+0xac   (0x8019B88C)
cd_chan_full_init        (0x8019A814)  <- atomic port, on stack residue
cd_state_blk_restore     (0x8019AC04)
cd_state_blk_save        (0x8019ACA4)
cd_chan_cb_set           (0x8019B0FC)
cd_dma_chan_reset        (0x8019B7E0)
cd_irq_init_seq+0x10     (0x8019A88C)
cd_intc_dispatch+0xdc    (0x8019A9C8)
chan_job_pump            (0x801A0110)
```

`phase_hot{set:static}` window: **85% of wall time at `0x000029CC`** —
the kernel low-RAM context-restore (full GPR reload + `jr ra`), i.e.
constant SwitchContext ping-pong, matching the scheduler-spin signature.

## CD device state at freeze

- `pending.cmd=0x09` (Pause) `active=0 pending=0` — the Pause INT2
  **completed device-side** (`process_pending` ran: `pending.pending=0`).
- `reading=1 read_cmd=0x1B` — read stream still flagged (pause_drain
  path keeps `reading` until `pause_drain_finish`).
- `int1_lost=1`, `ring_dropped=91667`.
- Guest **still issues CD commands every frame** (cmd history tail:
  Setloc/ReadN/Setmode/Getloc exec+queued pairs at ~1–2/frame through
  kernel funcs `0x000029CC`/`0x00002970`) — the low-RAM CD driver pump
  is alive; only the game-side result consumer is parked.
- `I_STAT=0x2/0x3` (GPU+VBLANK only — **CDROM bit2 never pending**),
  `I_MASK=0xD`, `in_service=0x0001`, `maskC=0xae68`.

## Mechanism hypothesis

Same family as `cd_versus_consumer_stall.md` /
`arcade_spawn_phase_starvation.md` / `kernel_thread_wait_wedge.md`:
the Pause(0x09) completion INT2 fired device-side, but the notification
never satisfied the flag `cd_result_wait_a` polls — either the CDROM IRQ
(bit2) was lost between `fire_cdrom_irq` and guest INTC (I_STAT shows it
consumed or never presented), or `cd_intc_dispatch`'s handler chain
dropped it before the game's result flag. `cd_result_wait_a` then parks
the coroutine forever; battle state machine starves as downstream
symptom. NOT a `game/*.c` port defect per prior sessions' ruling.

## Relation to session-73 ports

`cd_chan_full_init` (0x8019A814, atomic port) appears in the stack
residue — expected: it is a normal frame in the CD pump call chain on
every healthy lane too. `cd_irq_init_seq` is the per-frame coroutine
entry (resume target), not evidence of mis-porting. The init_b CPS
re-land (`62434a4b`) runs once at CD init, ~15 min before the freeze —
timing argues against causation; the stall class predates it on older
builds (versus specimens :4773/:4742).

## §6 driver note

`versus_fight_mash_pb.py` reached `gs=8 ph=8` but `sig=0x00,0x00` — it
drove **arcade/1P**, not versus. The menu gate (`sig==(2,1)` → START)
is racy: sig bytes at `0x1f80009B/9C` are menu-cursor state during
`gs=5 ph=2`, not the mode selector, so START can fire with the default
arcade item still selected. :5004 (same script) DID land versus
(`sig=02,01`) — outcome is timing-dependent. Arcade coverage is still
valid; versus coverage lives on :5004.

## Healthy controls (same binary, same window)

| lane | mode | P1 struct diffs/1.5s |
|------|------|---------------------|
| :5004 | versus (sig 02,01) | 54 |
| :4801 | gs=8 ph=8 | 73 |
| :4895 | gs=8 ph=8 | 10 |
| :4899 | gs=8 ph=8 | 40 |
| :5031 | arcade freeze | **0** |

## Session-76 deep-dive addendum — the wedge is NOT in cd_result_wait_a

fntrace is blind on this path (clean-table dispatch bypasses psx_dispatch
instrumentation — 0 hits even for task_pools_tick which runs every frame
on healthy lanes). clean_trace (512-entry clean-dispatch ring) + sp_ring +
stack RAM forensics replace it.

### Live dispatch set (56 unique targets over ~5 s ≈ 300 frames)

ONLY: prim_emit_*/GTE batch (render submit), CD deferred-coroutine chain
(cd_irq_init_seq → cd_intc_dispatch → cd_cb8_run_param → cd_response_pump
→ cd_response_process), cd_cmd_* byte-protocol machinery
(dev_cmd_seq/round_dispatch/byte_send, cd_cmd_queue_service/drain/
rec_scan/state_rx/state_commit/issue_poll/flush_a/flush_b/data_byte/
rec_clear/qbyte_take/ctx_fn_send), chan_job_pump, gpu reg helpers,
vsync_wait_n, cd_result_wait_a (~28 calls, all reaching +0x148 result
check), cd_timer_read, cd_intc_busy_read.

**ZERO game-logic dispatches**: battle_frame, task_pools_tick,
script_stream_tick, chan_cmd_interp_task, fighter_spawn_setup — none.
The per-frame L_tail that prior sessions proved drives task_pools_tick
is not reached: the main game loop is absent, not merely stalled.

### Stack forensics (sp ≈ 0x801BDD30 service stack)

Live return-address chain (innermost→outermost):
cd_result_wait_a+0x170 ← cd_cmd_issue+0xC8 ← cd_read_step_cb+0x260 ←
cd_dma_chan_reset+0xAC ← cd_response_pump+0x3C ← cd_cb8_run_param+0x40 ←
cd_intc_dispatch+0xDC ← cd_irq_init_seq+0x10; sibling frames:
cd_chan_cb_set / cd_chan_slot_set / cd_chan_full_init /
cd_state_blk_restore / cd_state_blk_save / cd_dma_chan_reset /
chan_job_pump. The 0x801AD650-0x801B17B4 sequential values are the
op_*-handler jump table (data), and 0x80117464/0x80125B48 are data
pointers (verified: bytes at 0x80117464 disassemble to garbage + zero
fill — below all generated text).

### State cells

- scratchpad 0x1f8000b4 = 0x0300 — spawn phase pinned, same signature as
  proof/cd_versus_consumer_stall.md / downstream_spawn_wedge.md
  (fighter_spawn_setup needs phase==0x700 && record+0x10==1)
- CD result triple 0x801bcb24-27 = {02 01 00 00} — CB24=2 is the SUCCESS
  value per cd_result_wait_exit_predicate.md; waits DO complete
- 0x801bde40 = 0 — the channel doorbell flag still clear
- chan_job_pump job block *0x801febe0 = NULL (queue empty)
- cdfn_dump counters ALL frozen (file_load_sm=890 etc.) — no load pending
- cdrom: commands still issued ~1/frame (Setloc/ReadN/Pause cycling,
  read_msf non-monotonic = re-reads), pending.cmd=0x09 residue,
  irq_flag toggling normally, stat=0x22 mode=0xCA

### Interpretation

The CD deferred-coroutine service chain owns the thread: it re-runs its
per-frame service sequence (IRQ dispatch → response pump → channel/job
machinery → sync result waits) indefinitely and never yields back to
the game loop. cd_result_wait_a exits cleanly each call (CB24==2), so
the livelock is upstream: whatever job/step the chain is serving never
reaches its completion predicate, so the pump re-issues CD work forever.
Consistent with the spawn-phase wedge family: the script-VM task that
advances phase 0x300→0x700 is never scheduled because the thread never
returns to battle_frame's L_tail.

### Open question (next step)

Identify which job the CD channel machinery is serving: dump the
cd_cmd_* record queue (0x801be7xx cursor block / rec slots) and the
cd_read_step_cb continuation to see what completion it awaits. The
non-monotonic read_msf suggests a read job re-seeking — possibly a
streaming read whose "sector consumed" doorbell (0x801bde40 / event
0xF1000008 family) never fires, so each step re-issues from scratch.

## CORRECTION — not a deterministic regression; b4=0x300 is not the wedge signal

Follow-up verification on fresh HEAD lanes overturns two inferences above:

1. **b4=0x300 is a NORMAL fighting phase**, not the stall marker. Fresh
   lane :5040 (HEAD, `nav_arcade.py`) reached arcade `gs=8 ph=8`, phases
   advanced 8→9→4, `b4=0x0300` — and fighter ctrls MUTATE every sample
   (P1 12 / P2 21 byte diffs). Versus lane :4801 (HEAD, versus driver)
   shows the same: `b4=00030003`, ctrls live (24/21 diffs). The real
   wedge discriminator is **fighter-ctrl liveness** (0 byte diffs over
   seconds = dead battle), not the phase cell.

2. **fntrace blindness explained**: generated code emits CPS jal
   (`cpu->pc=target; return`) so every dispatch DOES pass the clean table
   — but only for addresses registered there. Game-logic functions called
   via direct C fallthrough / non-clean paths don't record. The "zero
   game-logic dispatches" observation is therefore WEAK evidence, not
   proof the game loop is absent. (The fighter-liveness check is the
   reliable signal.)

3. **:5031 remains a genuine freeze specimen** — arcade battle entered
   cleanly but fighter ctrls froze at 0 diffs, CD service chain cycling
   per frame, spawn-phase script task never advancing. This is the
   known INTERMITTENT CD deferred-coroutine stall family
   (cd_deferred_coroutine_starvation / versus_consumer_stall /
   downstream_spawn_wedge), not a new deterministic regression: two
   fresh HEAD lanes (:4801 versus, :5040 arcade) both run live combat.

### Revised interpretation

During battle bringup a race leaves the spawn-phase script-VM task
unscheduled/starved while the CD deferred-coroutine keeps servicing
per-frame. The thread never returns to battle_frame's L_tail often
enough (or at all) for task_pools_tick to run the script task that
would advance the phase cells. :5031 lost that race; :5040/:4801 won it.

Repro attempt: lanes :5041/:5042 launched on HEAD + nav_arcade to try to
catch a second specimen for diffing.

## UPDATE 7 — wedge re-characterized: +0xb6 (CPU-side phase) never seeded; CD/IRQ ambient exonerated

Deeper live forensics on the frozen :5031 specimen (frame ~320k, still wedged):

### Exonerated (identical on healthy lanes :5040/:5043/:5050)
- **MSF-0 SetLoc/ReadS pump**: every lane cycles `SetMode→SetLoc(0,0,0)→ReadS→GetStat→GetlocL` with `seek=[0,0,0]`, `read_msf` restarting ~[0,0,0] each cycle, `ring_dropped` ~400-500k, `pending_cmd=0x09 phase=1`, negative-LBA zero-data sectors. This is ambient background streaming, NOT the wedge. (:5050 versus shows real SetLoc params only during actual file loads.)
- **EvCB table** (`evcb_snapshot`): byte-identical on :5031/:5040/:5050 — all 9 entries status=0x2000, incl. `0xF0000009` CD-event flag with fhandler=0.
- **Guest CD cells** `0x801BDEE0..0x801BE00F`: identical across lanes; `*0x801BDEE8=0` → `cd_dma_chan_reset` takes the DeliverEvent(0xF0000009) path whenever it runs.
- **B0/0x17 kernel bottom-half** hot in `bios_svc_trace` on BOTH wedged and healthy lanes — ambient VBLANK/IRQ servicing.
- `bfrd_set/bfrd_clear` "imbalance" is a counter artifact: set counts every REQUEST-write with bit7, clear only counts inside `clear_sector_buffer()` (per read-stream start) — not paired events.

### The actual wedge cell
Battle struct @ `0x1f800000` on :5031 (arcade, gs=8 ph=8 frozen):
- `+0x92 = 0x0104` (phase class **0x100**), `+0x94 = 0x0ade`, `+0x9b = 0` (arcade), `+0x9c = 0`
- `+0xb4 = 0x0300` (slot-0 phase OK), **`+0xb6 = 0x0000` (slot-1/CPU phase NEVER SEEDED)**
- vs healthy versus :4801/:5050: `+0xb6 = 0x0300`, `+0x92 = 0x0304`

Frame loop is ALIVE: `DAT_801bdde0` frame counter advances ~97/s, `vsync_wait_n` epc=0x8019A648 is the normal per-frame park point, emu frame counter advances. The game thread is not blocked — the battle logic itself is stuck because the CPU side's phase cell is 0.

### Seed-path analysis (clean tree)
- `mc_pad_button_handler` (save.c:1718) **zeroes +0xb4..+0xb7 every call**, then `mc_slot_action` re-seeds `+0xb4+2*a1 = 0x100` only on a `0x840` pad edge for that slot — pad-2 edge required for +0xb6. No CPU synth found (generated grep also negative).
- `battle_state_init` (menu.c:4740) only *preserves* a valid class: `if (select_phase_gate(battle_g,1)==0) +0xb6 = (old&0xf000)|0x300` — gate requires `+0xb6&0xf00 ∈ {100,200,300,400,700}`; **0 fails the gate → stays 0** (chicken-and-egg).
- `vs_confirm_b` (menu.c ~9650+, dispatch on +0x9c=0 → L_case0 → ph class 0x100 → L_100 counter path) does not write +0xb6 on this path.
- `side_phase_advance` L_300 writes `+0xb6 |= 0x900` preserving hi-nibble — unreachable at class 0x100 and 0x900 is not a gate-valid class anyway.

### Open question
On real arcade hardware +0xb6 reaches a valid class with no pad-2 — the seeder is either (a) a generated/unported function not yet identified, or (b) a clean path gated on a condition that diverged on this lane (timing race during select→battle transition). Healthy arcade comparison sample pending on lane :5060 (nav_arcade → fight, then read +0xb6/+0x92 live).

## UPDATE 8 — CORRECTION: +0xb6=0 is NORMAL for arcade; real discriminator = missing fight tasks

Healthy arcade control sample on lane :5060 (nav_arcade → gs=8 ph=8, phases cycling = live fight):

- Battle cells **identical** to :5031: `+0x92=0x0104`, `+0xb4=0x0300`, **`+0xb6=0x0000`**, `+0x9b=0`, `+0x9c=0`. Arcade mode does NOT use the +0xb6 slot-1 phase cell (that's versus/pad-2 machinery). The +0xb6 lead is dead.
- Task-pool slot heads (fn @ node+0x08) differ decisively:
  - **:5060 healthy fight** has fight-active tasks: `quad_fx_update`(0x80141610), `confetti_burst_update`(0x8013d7e4), `keyframe_cursor_search`(0x801a972c), `chan_cmd_interp_task`(0x80137acc), `prim_emit_tri_tex_ot`(0x801a88dc) — plus shared ambient tasks.
  - **:5031 wedged** has ONLY ambient/render tasks: `script_stream_tick`, `scene_node_walk`, `xform_accum_tick`, `gte_copctrl_reload_task`, `impact_fx_update`, `prim_emit_quad_tex_ot`, `gte_xform_packet`, `prim_group_gc`. **Zero fight-effect/fighter tasks spawned.**

### Refined verdict
:5031 froze during **battle bring-up / spawn phase**: the battle struct and slot-0 phase reached fight state, but the per-fighter/per-fx task spawn never completed (or spawned tasks exited immediately). This is the same family as `arcade_spawn_phase_starvation.md` / `downstream_spawn_wedge.md` — the spawn chain depends on CD asset-stream completion (fighter models/anim chunks), and the deferred-coroutine/DeliverEvent producer intermittently fails to wake the consumer.

The frame loop, VBLANK IRQ delivery, ambient CD pump, and EvCB state are all healthy — the missing piece is specifically the **spawn-phase progression signal** (whatever flag/callback the battle bring-up waits on after fighter assets stream in).

### Forensics state
- :5031 kept frozen as specimen; :5060 healthy arcade fight soaking (may itself wedge — would give a second specimen for diff).
- Next instrument: find the spawn-phase wait — likely a task-slot spawn call gated on a "assets ready" flag written by the CD-stream completion path (`cd_cb7_run`/`cd_dma_chan_reset` DeliverEvent chain or the game's own stream-task counter).

## UPDATE 9 — ROOT CAUSE FOUND: pause gate +0x82 stuck, NOT a CD stall

The :5031 "freeze" was the **pause menu open**, not a CD/deferred-coroutine
stall. Evidence chain:

- `battle+0x82` (u16 sim/pause gate, scratchpad 0x1f800082) read **0x0001**
  on :5031 vs **0x0000** on every healthy lane (:5060/:5050/:4801).
- battle.c:171-174 documents this exact cell: u16 gate; when nonzero every
  `if (_DAT_1f800082 == 0)` check fails → `chan_cmd_interp_task`,
  `fighter_pair_update`, `record_state_stepper`, `fighter_contact_resolve`
  all skip → "ROUND-FIGHT phase never advances past 0x300" — the observed
  symptom verbatim.
- Pause state record `srec = *(u32*)(battle+0x84)` = 0x801BEF90:
  :5031 srec[0]=0x01 (mode=1, pause menu ACTIVE); healthy lanes srec[0]=0.
- Writer: `battle_input_dispatch` (menu.c:5415+) — mode==0 && btn&0x800
  (START edge) opens pause; `MW16(battle+0x82, srec[0]^srec[1])` at L_7a4.
  A stray START edge during battle bring-up opened pause; with no further
  input the game sat paused indefinitely → looked like a hang.

**Live unstick test:** `press START` on :5031 → +0x82=0x0000, srec[0]
counted 0x90→0x00 (pause-exit anim), fighter-ctrl bytes went from 0 diff
(25+ min frozen) to 4-6 diff/3s — sim ticking again. Remaining bring-up
delta vs healthy :5060: +0x92 lo 0x04 vs 0x00, +0x9a 0x03 vs 0x00,
+0xb2 0 vs 0x31f — battle_sides_commit case-4 tail / round-start
sequence still completing (or needs the fight to re-trigger).

**Recomp-bug verdict:** pause itself is legitimate game behavior — the
open question is whether the stray START edge was (a) an input-injection
artifact of nav/mash drivers (most likely — timing race with bring-up),
or (b) a real edge-detection bug delivering a phantom START. All prior
"CD stall" forensics on :5031 (BFRD counts, ring_dropped, pending_cmd=9,
EvCB state) were ambient noise also present on healthy lanes — consistent
with this being a paused game, not a CD wedge.

**Diagnostic lesson:** check `*(u16*)0x1f800082` and `*(u8*)0x801bef90`
FIRST on any future "freeze" specimen — a paused game mimics every
stall signature (frame loop alive, CD idle, tasks frozen).
