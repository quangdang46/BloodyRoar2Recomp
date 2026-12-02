# versus :4742 wild-resume wedge — SwitchContext consumed TCB resume 0x040C1C5C

## Specimen

Lane `:4742` (versus_fight_mash_pb.py + VERSUS_A4_RESET=1, R38+cs:1 build,
headless, memcard `/tmp/saves_4742`). Frame counter froze at **1831625**
(~1.83M frames / ~7h soak). Emu pid 35097 stayed alive at 0.7% CPU with
debug port responsive — the debug-port survival patch doing its job.

Full diagnostic bundle: `proof/wedge_versus_swctx_4742_f1831625.json`
(stall-detector auto-dump), `proof/vrr_4742_tail.json` (vrr_trace tail).

## Terminal state (get_registers / freeze_check)

- `pc=0x00000000`, `psx_cycle_count` frozen at 1247013349804,
  `dispatch_count=0`, `paused=0` — terminal park, not a live loop.
- `cop0_epc=0x8019A648` (inside `vsync_wait_n`, cd.c region),
  `cop0_cause=0`, `ra=gpr31=0xBFC06694` (**SwitchContext**),
  `sp=0x801FFFF0`, `hi=0xFFFFFFFF`, `lo=0xFFF66780`.
- `exception_entries == esc_fired == rfe_mark_total == 7878473`
  (~4.3 IRQs/frame — heavy CD streaming rate, versus norm).
- cdrom_state at freeze: `reading=1`, `read_cmd=0x1B`,
  `read_msf=[0,0,4]`, `stat=0x22`, `int1_pended=32083`,
  `int1_pending_now=0` — a sector read was in flight.
- Last event_ring entries: IRQ_DELIVER `istat=0x1 aux=0x8019A648`,
  then DMA_KICK/ENQ/DMA_DONE/DEQ burst, then ~65K cycles of unlogged
  execution to the park.

## Dispatch miss (the kill shot)

`unknown_dispatch_log` — exactly **1** miss ever on this lane:

```
addr=phys=0x040C1C5C  ra=0xBFC06694 (SwitchContext)
a0=0x8000001C  a1=0x801D71C0  frame=1831625
```

`wild_tcb_ring` (1 entry, same cycle/frame): `site=1`
(psx_unknown_dispatch), `pcb=0x00008FD0`, `tcb=0x00008FE0`,
`slot_resume=0x8019A648`, `slot_ra=0xBFC06694`,
`slot_sr=0x40000404`, `slot_cause=0x400`, `epc=0x8019A648`.

So: the guest kernel's SwitchContext restored a thread context whose
resume PC was **0x040C1C5C** — a wild KUSEG value — and the dispatch
miss fail-fast parked the emu. The "current" PCB/TCB chain at
phys 0x108/0x8FD0->0x8FE0 holds small offset-style values, not pointers
(kernel handle encoding; the slot fields still decode sanely:
resume=0x8019A648 = live epc).

## What it is NOT

- **Not the a4/picker latent bug**: `g[0xa4]=0` (A4-CAP reset healthy),
  `g[0x98]=0x05` in-range. The versus_draw accommodation held.
- **Not the record-restore wild-jalr** (`proof/versus_record_restore_wild_jalr.md`):
  vrr_trace tail shows only `rrb_entry` record *builds*; last
  `vrr_entry`/`vsc_entry` was ~90M cycles (~160 frames) before the
  freeze. No `victory_record_restore`/`versus_stage_commit` in the
  window. Different dispatch path too: that bug went through
  `prim_task_run -> call_guest4`; this one went through the kernel
  SwitchContext resume slot.
- **Not an IRQ-loss wedge**: `int1_pending_now=0`, `sio_irq_pending=0`,
  `i_stat=0` — no stuck IRQ at park time.

## Pre-freeze context-switch storm (sp_ring, frames 1831620-1831625)

A 3-hop SwitchContext cycle repeated ~17x (~3-4x/frame):

```
0x801BDD30 -> 0x801FFF60  tgt=0x000027AC ra=0xBFC06694   (IRQ stack top)
0x801FFF60 -> 0x00008548  tgt=0x00001F6C ra=0x0000293C   (low ctx)
0x00008548 -> 0x801BDD30  tgt=0x8019A87C                  (cd_intc_dispatch)
```

The `sp=0x8548 / tgt=0x1F6C / ra=0x293C` hop also appears at frame 502
boot (swctx_ring, tcb=0x801A3108/0x801A31E0 valid ptrs) — likely the
kernel idle/main context, i.e. probably normal. The ring only reaches
back 5 frames; whether the storm is elevated vs baseline is unknown.

## Open questions (peer domain — kernel ctx machinery)

1. Which TCB's save+128 slot held 0x040C1C5C, and who wrote it? The
   value is not in the 0x801A3000-0x801A5000 TCB region (scanned);
   candidates: guest BIOS save path, a game thread-context block, or
   versus/record data splatter.
2. Is 0x040C1C5C recognizable data (record blob / float pair / misaligned
   read of hi/lo slots)? hi=0xFFFFFFFF lo=0xFFF66780 at park don't match.
3. IRQ-storm correlation: 4.3 exceptions/frame is heavy; if the storm is
   abnormally elevated in versus+CD-streaming, an IRQ-reentrancy bug in
   save/restore could be the corruptor.

## Lane actions

- `:4742` emu killed and restarted on the same R38+cs:1 binary;
  driver loop re-spawned. Soak continues.
- `:4740` (arcade+drain) and `:4741` (boot cycles) unaffected — still clean.

## ERRATUM (peer 027f61f7 machinery audit, post-capture)

The "TCB resume slot held wild value" framing above is likely WRONG.
`wild_tcb_ring` snapshots the CURRENT TCB (0x8FE0) synchronously at the
miss — its slot_resume=0x8019A648 was SANE. The wild 0x040C1C5C was
never in TCB0+0x88. Reframe: **f3117 wrong-object family** —
func_1FC06634 (OpenBIOS SwitchThread) does `jalr t2` on `ctx[0]` where
ctx=a0; the wild value was consumed from a NON-TCB ctx object
(trampoline ctx pool 0x8548/0x8D88-class phys, module ctx, or
misidentified struct). Host ctx-save exonerated (resume_pc+ra written
atomically; slot_resume==slot_ra invariant held). Corruption is
UPSTREAM: the ctx pointer a0 or the ctx object's entry field.
Sibling specimen :4710 wedged on 0x04071800 — both share 0x04xx
high-u16 pattern = structured versus/fight data pair; versus supplies
the data, kernel machinery supplies the wrong pointer.

## Next-specimen instrumentation (armed on restarted :4742)

- `swctx_ring` (always-on, f3117 probes): op1 logs a0=ctx at every
  SwitchThread restore (phys 0x1FC06634); op2 suspicious-s0 epilogue;
  op4/op5 wild-sp transition brackets the corrupting block.
- `wtrace_trans` armed phys **0x8000-0x9120** (slots 1+2) — covers the
  whole low kernel page: ctx pool 0x8548/0x8D88, PCB 0x8FD0, TCB 0x8FE0,
  resume slot 0x9068. Value-change-only, 1M cap, records writer pc/ra/sp.
- `wild_tcb_ring`, `unknown_dispatch_log`, `freeze_check`, vrr_trace —
  all live.
- Record-blob scan on fresh boot: 0x040C1C5C/0x04071800 absent from
  0x801C4000+40KB (expected — poison is transient at wedge time).

## ADDENDUM 2 (post-restart, live-lane state)

- **Guest-side provenance grep**: `0x040C1C5C` exists NOWHERE in
  `psxrecomp/generated/` or `game/` sources — only in this doc, the
  crash dump, and AGENTS.md notes. The wild value is runtime data,
  never an immediate in code. Consistent with the structured-data-pair
  hypothesis (sibling `0x04071800`; hi u16 ~0x040x, lo u16 varying).
- **wtrace_trans confirmed live** on restarted `:4742`: 3 ranges armed,
  3.1M value-change transitions already captured (ring cap 1M). Early
  entries show BIOS code at `pc=0xBFC205Fx` writing ctx-pool words in
  phys 0x852x-0x85xx — the same region tramp_ring reports as ctx a0.
- **`g_async_rfe_resume_pc` is a DEAD LATCH** (audit, reported to peer):
  latched at dirty-safe exception entries but NO setter exists in the
  current tree; `async_rfe_set=0/fire=0` empirically over 1.8M frames.
  The async-RFE resume path (sentinel `0x80000048`, `in_exc==0`) is
  therefore INERT — a real async RFE would fall through both gates to
  pc=0 park. Latent-only for BR2 (never fires); loaded gun for other
  titles on this runtime. Also NOT in the sched_escape landing cleanup
  list — moot while dead, must be wired if the setter is ever restored.
- Latch family (`g_dirty_safe_resume_pc` skip-on-longjmp at 7 sites)
  downgraded to latent: stale-but-SANE guest PCs, cannot produce
  0x040C1C5C — unless desync corrupts ctx selection (unproven).

## Investigation synthesis (round 2)

~20 subagent reports converge. The func_1FC06634 = OpenBIOS `exec` /
`SwitchThread` path is now byte-exact mapped; the poison model is a
TCB pairing corruption, not a stale slot.

### 1. Identity

- `func_1FC06634` = OpenBIOS `exec` (scheduler thread-resume /
  switch). Byte-exact verified against `psxrecomp/generated/
  OpenBIOS_full.c:92931-93341`.
- Consume site = `jalr t2` at **0xBFC0668C**.
- Scheduler re-entry path `func_1FC06C7C` runs ~3-4x/frame during
  versus (matches the swctx_ring storm). **exec-proper is NOT called
  during gameplay** — the wild resume goes through the save/restore
  inside the 0xBFC06674/0xBFC06684 path, not a fresh exec call.

### 2. Byte-exact resume map

| addr | action |
|---|---|
| 0xBFC06634/6658/665C/666C | reload ctx regs from the TCB |
| 0xBFC06674 | resume point 1 — consumes restored gpr[10] |
| 0xBFC06684 | resume point 2 — **sticky-hot epc** in the specimen; consumes restored gpr[10] |
| jalr t2 @ 0xBFC0668C | t2 loaded in beq delay slot — executes once |

Both post-load resume points read the TCB-restored gpr10; whichever
epc lands, the restored gpr10 (0x040C1C5C-class) is what `jalr t2`
walks into.

### 3. Value provenance

- `0x040C1C5C` / `0x04071800` = versus **fighter position u16 pairs**
  — `0x040C1C5C` = `fighter MotionState + 0xd4` (u16 pair); same
  high-u16 `0x04xx` pattern on both specimens.
- The poison value is structured versus gameplay data, delivered via
  a wrong-object ctx/TCB, not an immediate and not record-blob data
  (grep clean: no `0x040C1C5C`/`0x04071800` literal in generated or
  game sources).

### 4. TCB layout (verified symmetric for both TCBs)

| field | offset |
|---|---|
| gpr[10] (t2) | TCB + 0x30 |
| ra (gpr31) | TCB + 0x7C |
| EPC | TCB + 0x88 |
| SR | TCB + 0x94 |
| Cause | TCB + 0x98 |

Layout symmetry holds — the save and restore walk the same slots, so
a mid-write escape corrupts a *coherent-looking* pairing rather than
scrambled fields.

### 5. Poison-pairing model

- `TCB[0] = 0x8FE0` = main thread. Specimen pairing: `{epc=0xBFC06684
  sticky-hot, gpr10=live game value}` — epc sane-sticky while gpr10 is
  foreign data.
- Writer candidates:
  - **(A) host defer-save** at `interrupts.c:2127` — live-gpr +
    latched-PC snapshot path; saves current gpr10 (versus position
    data) alongside a latched PC, **no ctx_gen guard**.
  - **(B) guest two-phase SaveContext** — a SaveContext that escapes
    mid-write (IRQ inside exec — IRQ delivery inside exec is
    FAITHFUL, not itself a bug) leaves a half-paired TCB.
- Either way the result is the same: TCB[0].gpr10 holds versus
  position data while epc stays on the sticky resume path.

### 6. Discriminator table

| probe | A (host defer-save) | B (guest two-phase) |
|---|---|---|
| `wedge_ctx_ring` site=1 | nonzero — host wrote it | zero |
| `kctx_escape_ring` | zero | nonzero — guest escape observed |
| TCB[0]+0x30 / +0x88 dump | gpr10=game value, epc=0xBFC06684 | same pairing, but mid-write evidence |
| `g_pcctx_ring` op3 | gpr10 vs gpr10b mismatch shows host-vs-guest divergence | coherent guest write sequence |

### 7. Fixes landed / hypotheses exonerated

Landed: `662e9566` (CD ch3 cursor latch), `7f91369e` (exception-exit
latch clear), `7ddf17a3` (bind.c handle cell), `e3ceca39` (residual
latch holes + SYS1).

Exonerated for THIS specimen:

- memory splatter at this consumer (the wild value is paired, not
  scattered), recompiler `jalr` site semantics,
  `kern_malloc`, IntRP this specimen, device drivers,
  torn TCB writes, and epilogue-`jr ra` paths — all ruled out by
  the byte-exact resume map + symmetric TCB layout.

### 8. Open items

- Hole B handler-window plain checks (mid-SaveContext IRQ escape
  window) — instrumentation in flight.
- `func_1FC06C7C` next-Thread selection — subagent still in flight;
  determines whether TCB[0] is genuinely next or a mis-selection.
- Guest SaveContext IRQ masking semantics — whether the documented
  PSX kernel masks IRQs across the two-phase save.
- Check-granularity fidelity — whether the host defer-save fires at
  a granularity that can't produce a coherent pairing.
