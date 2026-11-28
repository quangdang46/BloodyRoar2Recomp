# devin-at — versus/arcade fight-entry "CD wedge" = fatal halt on wild ctx dispatch

Date: this session. Branch `agent/devin-at` @ `223290c8` (master HEAD).
Worktree `/Users/tranquangdang21/Projects/br2-wt-devin-at`.

## Verdict (headline)

**There is no CD bug.** The "CD read stuck at sector 0 / stat=0x22 /
pending IRQs=0 / TestEvent spin" signature is the *post-mortem* state of a
`psx_fatal_halt`: the emulator died on

```
FAIL-FAST unknown dispatch: addr=0x1F800028 phys=0x1F800028
    ra=0xBFC06694 a0=0x00000028 a1=0x801D07F4        (instance 19928, frame 2128)
FAIL-FAST unknown dispatch: addr=0x1F800028 phys=0x1F800028
    ra=0xBFC06694 a0=0x00000028 a1=0x801D13B0        (instance 19929, frame 2100)
```

`psx_fatal_halt` (crash_trace.c:1032) freezes emulation and keeps the TCP
debug server alive in a `nanosleep` serve loop — the wedged instances sit
at ~0.6 % CPU (confirmed via `sample`: `task_slot_fns_run → br2_call_clean
→ psx_unknown_dispatch → psx_fatal_halt → nanosleep`). Nothing runs, so the
CD state, IRQ counters, and fn_stats all freeze mid-frame and *look* like a
CD/IRQ wedge. `s_frame_count` stops incrementing → the mash reports a
frame stall.

## Reproduction

Two fresh headless instances (`--debug-port 19928/19929`,
`--headless --game game_1pad.toml` + `tools/versus_fight_mash.py`) both
fatal-halted at FIGHT entry, frames 2128/2100 (~32 s in). A third instance
(19927) stayed healthy past frame 112 k — the crash needs the
versus-fight CD-load/IRQ window, so it is state-gated, not boot-gated.

Wedge dumps: `/tmp/wedge_arcade_19928.json`, `/tmp/wedge_arcade_19929.json`.
Full report: `psx_last_run_report.json` (frame 2128).

**Cross-worktree determinism:** `br2-wt-devin-as/psx_last_run_report.json`
contains the *identical* signature — `addr=0x1F800028 ra=0xBFC06694
a0=0x00000028 a1=0x801D07F4` (frame 2819). Byte-identical a0/a1 across
independent instances/worktrees ⇒ the poisoned ctx contents are
deterministic guest state, not random corruption.

## Mechanism

`func_1FC06634` (`OpenBIOS_full.c`, guest `0xBFC06634`) is the BIOS
**call-with-context** helper: `t2 = *(ctx+0)` is the target fn, `t3 =
*(ctx+32)` the stack base, saved regs at `ctx+40..56`; it ends
`jalr $t2` with `ra = 0xBFC06694` — matching every `sp_ring` entry with
`ra=0xBFC06694` (targets `0x80193424` gpu_mode_regs_apply,
`0x8019A87C`/`0x8019A600` CD thread, kernel `0x27AC`/`0x2924`). It is the
dispatch primitive the low-RAM kernel (interpreted, dirty-RAM) uses for
thread/callback invocation — thousands of clean dispatches per frame.

One invocation read `*(ctx+0) = 0x1F800028` — a pointer into the game's
versus/fight-state block (`0x1F800000+0x28`, the same constant menu.c
passes as a render/fighter arg everywhere) — and dispatched to it. `0x1F800028`
is data, not code → `psx_unknown_dispatch` → fail-fast.

Post-mortem register/stack state (both instances, `get_registers` +
`read_ram`, frozen):

- `ra=0xBFC06694`, `sp=0x801FFFB0`, `fp=0x801FFFF0` — kernel-stack top-of-RAM.
- `s0=0x8D98 s1=0xAE88 s2=0x10000` — identical on both instances; these are
  the persistent exec-path (`func_1FC06C7C`, ctx `0x8D98` = PS-X-EXE-header
  style boot ctx, `fn=0x80126178`) saved regs, i.e. leftover BIOS state,
  not the crash ctx.
- Kernel stack `0x801FFC00–0x80200000` on both instances is ~identical and
  full of nested ctx-save frames carrying the `8d98/ae88/10000/bfc06694`
  motif — the per-dispatch context frames the kernel builds on `KernelSp`.
- The corrupted ctx itself is **gone**: full 2 MiB RAM scan finds
  `0x1F800028` stored only at `0x34` (a BIOS vector), nowhere else — the
  slot was transient (kernel-stack frame) and was overwritten during the
  fail-fast interp probe (`interp_unsupported.pc=0x00080004`,
  `last_store_pc=0x00080000`).

## Relation to prior work

Same failure *family* as `proof/battle_bringup_fatal_halt.md` (wild PC
materializing in a kernel/context dispatch at fight bring-up, ~frame
1560–1750, values `0x0000Exxx` ≈ truncated stack addrs). That doc
essablished the mechanism class: **guest frames on the transient
kernel stack (`sp = KernelSp`, top-of-RAM `0x801FFE…`) collide with the
BIOS exception/context save area** when a nested IRQ/dispatch reuses the
same stack window — the restore/dispatch then reads a spilled data value
as a code pointer. Differences here: the consumer is `func_1FC06634`'s
ctx `fn` field (not `vsync_wait_n`'s saved `$ra`), and the spilled value
is `0x1F800028` (fight-state pointer arg) rather than a T2 timer count.

That doc's last open hypothesis — `cd_ctx_save`/`cd_ctx_restore`
(`0x801bcd50`) resuming the deferred CD coroutine onto the IRQ stack —
is **falsified for this instance**: `0x801bcd50` holds
`ra=0x8019A87C, sp=0x801BDD30` (clean game/CD stack, not `0x801FFE**`).

Also related: devin-as's `vs_battle_entry_frame_fix` documents the same
*bug class one level up* — clean-C ports modelling guest frames via
`guest_at(guest_sp()-N)` without `br2_guest_frame()` let nested calls
overwrite "locals". A clean port running inside a kernel-stack callback
window that writes an unreserved frame could equally smash a BIOS ctx
slot — audit candidate, not yet confirmed as *the* writer here.

## What is NOT the cause (re-confirmed)

- Not the CD MC state machine / `cd_rom_cycles_to_irq` / pending-IRQ
  logic — the CD state is simply frozen post-halt (`stat=0x22`,
  `read_msf=00:00:01`, `sector_read_pos=0` identical on both wedged
  instances and consistent with "halted mid-read", not a stuck command).
- Not devin-ap's `092dae72` CD-band atomic ports per se — the same
  signature appears on `br2-wt-devin-as` at the same master commit, and
  the crash class predates that merge (`battle_bringup_fatal_halt.md`).
- Not input — versus mash only gates *when* the fight-entry IRQ/CD window
  is reached; crash is input-independent once there.

## Faithful-fix status / next step

Unresolved — same standing problem as `battle_bringup_fatal_halt.md`:
the collision is genuine guest stack behavior *given* the IRQ delivery
cycle, so the faithful fix is in IRQ delivery timing / context
management (`interrupts.c`/`traps.c`), most likely a nested IRQ being
delivered at a cycle real hardware would not take it. Decisive next step
(recommended, carried over): `find_first_divergence` vs the Beetle oracle
around the crash frame to compare IRQ delivery cycles, or a conditional
watchpoint on the specific ctx slot once identified (needs the ctx addr —
see below).

### Missing datum for the next session

The bad ctx's address. It is transient on the kernel stack and is
overwritten by the interp probe before post-mortem. Options:

1. Extend `ram_peeks` in `psx_crash_trace_dump` to include a
   `0x801FFC00–0x80200000` stack window + the `unknown_dispatch_tail`
   entry's full gpr set (already partially present) — small diagnostics
   change in `crash_trace.c`, would preserve the ctx frame contents at
   fail-fast time.
2. Arm `wtrace_range`/`gwatch` on `0x801FFC00–0x80200000` filtered to the
   crash window (~frame 2000–2130) on a fresh repro — hit volume is high
   but the value `0x1F800028` is distinctive; a value-filtered watch (if
   added) would name the writer PC directly.
3. `PSX_FAIL_FAST_UNKNOWN_DISPATCH=0` survives-and-logs but leaves stale
   regs (documented diagnostic-only path) — expected to cascade; not a
   fix, do not ship as one.

## Verification status

- Reproduced: 2/2 fresh instances fatal-halt at FIGHT entry (frames
  2128/2100); third instance healthy — intermittent per-instance,
  deterministic signature when it hits.
- No code change made: root cause is the known kernel-stack
  context-collision class whose faithful fix (IRQ delivery timing) is
  still open per `battle_bringup_fatal_halt.md`. This document is the
  deliverable; commits contain only this proof + the AGENTS.md session
  note.

---

## Session 2 forensics (devin-at, continued) — mechanism narrowed further

New repro on port 19931 (frame 2076) with an added `kstack` ram_peek
(`crash_trace.c`: dumps `0x801FFC00–0x80200000` at fail-fast) plus new
debug commands `wtrace_trans_clear` / `wtrace_trans_range` (arm the
value-change ring on arbitrary phys ranges; previously hardcoded to
Tomba-era addrs only).

### What the kstack dump + live ctx read established

- Crash GPRs: `s0=0x8D98` (= entry `a0`, set by `or s0,a0` in the
  `beq` delay slot — so ctx **was** `0x8D98`), `a0=0x28`, `a1=0x801D07F4`
  (post-shuffle `a0←a1`, `a1←a2`), `t2(gpr10)=4`, `t0(gpr8)=0x1F800028`
  = the bad dispatch addr. `ra=0xBFC06694` = return into
  `func_1FC06634` from its `jalr $t2` at `0xBFC0668C`.
- Live `mem_words` on halted 19931 at `0x8D98`: ctx+0 = `0x80126178`
  (**valid** game fn), ctx+4=0, ctx+8=`0x8011E800`, ctx+36=`0x801FFDA8`,
  ctx+40=`0x801FFF00`, ctx+48=`0xBFC07140`, ctx+52=`0x8D98` — a normal
  call-context record.
- `wtrace_trans` armed on `0x8D80–0x8DC0` + `0xAE60–0xAEC0` from ~frame
  <170 through the crash at frame ~2076 (instance 19933): **only 10
  value-change entries total, all frames 170–363** (BIOS
  `func_1FC066B0` ctx-link init + unrelated low-RAM). **No write of
  `0x1F800028` — or anything — to ctx `0x8D98` during the entire run.**

### Consequence — the "corrupted ctx slot" theory is falsified

`func_1FC06634` loads `t2 = lw 0(a0)` once at `0xBFC06670` and jalr's it
at `0xBFC0668C`. Since `*(0x8D98)` was never bad, the bad target did
**not** come from ctx memory. Remaining consistent explanations:

1. **IRQ-resume continuation re-entry**: `psx_check_interrupts_at` fires
   at every branch inside the function; an IRQ taken between
   `0xBFC06670` (lw t2) and `0xBFC0668C` (jalr) resumes at
   `0xBFC06674`, re-entering via the `_cont` switch — which **skips the
   prologue** (`or s0,a0`) and does **not** reload `t2`. The jalr then
   uses whatever `gpr[10]` the exception-return path restored. If that
   restore sources t-regs from a frame that itself held guest data
   (e.g. the BIOS exception save on the same `0x801FFC00` kernel stack
   that shows nested `0xBFC06694` frames), `t2` can materialize as
   `0x1F800028` — matching `t0` also holding it (both regs restored
   from the same poisoned frame). This is the same
   nested-IRQ/kernel-stack collision family as
   `battle_bringup_fatal_halt.md`, now with the victim being the
   *restored register file*, not a spilled stack slot.
2. Entry via `_cont=0xBFC06684` would jalr an incoming `t2` directly —
   same register-restore dependency.

### A/B exonerations (all still crash, byte-identical signature)

| Config | Result |
|---|---|
| default (HLE sched + defer switch) | crash f2076/2128/2100 |
| `PSX_DEFER_SWITCH=0` | crash f1846, identical FAIL-FAST |
| `PSX_HLE_SCHEDULER=0` (LLE fibers) | crash f1791, identical FAIL-FAST |

Byte-identical `addr/a0/a1/ra` across 5 instances ⇒ deterministic guest
state; the corrupting value `0x1F800028` is a fixed scratchpad
(fight-state) word, and the crash lands in the versus CD-load/IRQ
window every time.

### Faithful-fix status

Still the open IRQ-delivery/exception-restore timing problem. New
evidence says the corruption vector is the **exception-return register
restore** (or IRQ-resume continuation) inside `func_1FC06634`'s
`lw t2 → jalr t2` window — NOT guest memory, NOT the deferred switch,
NOT the HLE scheduler. Next step (unchanged, now better targeted):
`find_first_divergence` vs Beetle oracle around frame ~2000 to compare
IRQ delivery + register-restore timing; or arm `wtrace_trans` on the
BIOS exception-save stack area (`0x801FFC00–0x80200000` writes are too
hot for the ring — needs a value-filtered watch on `0x1F800028`).
