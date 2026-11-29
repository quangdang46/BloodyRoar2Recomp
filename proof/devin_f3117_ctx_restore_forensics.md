# f3117 wedge — ctx-restore forensics (devin-de, post-noon)

Status: wedge STILL reproduces on agent/devin-di worktree build with
cpst_8019a00c clean rows re-enabled (deterministic FATAL f3117,
ADEL addr=0x20000035 PC=0xBFC06694 s0=0x20000001 s1=0x801FEB28
s2=0x801BCD18 s3=0x00000008).

## What is proven

1. **Poisoned slot located.** Frozen wedged RAM dump (:19994/:19998)
   TCB @ phys 0x8FE0, save area = tcb+8 = 0x8FE8 (gpr[i] @ +i*4,
   ra @ +124 = 0x9064, epc @ +128 = 0x9068). Survivor instances
   (:20340/:20401/:20410, a00c generated) show the SAME layout with
   sane values. Crash regs s0-s3 = EXACTLY the words at
   0x9028/0x902C/0x9030/0x9034 = gpr[16..19] slots of this TCB image:
   s0=0x20000001, s1=0x801FEB28, s2=0x801BCD18, s3=8.
   epc slot = 0x8019A648 (vsync_wait_n_b continuation, generated
   region), ra slot = 0xBFC06694.

2. **Store side exonerated.** gwatch on 0x9028 armed at boot on :19999
   (wedged f3117): ALL ~25k writes to the s0 slot come from guest
   store_pc=0x2888 (kernel SaveContext trampoline, func=0x3554),
   s0=0x20000001 live — i.e. the game thread's REAL s0 (cd_timer_read
   counter sample `*(*0x801bcca8)` deref). The TCB image is faithful;
   0x20000001 is a legit counter value, not wild data.

3. **Resume used ra-slot semantics.** Crash pc = 0xBFC06694 = the ctx's
   RA slot (save+124), not its epc slot (0x8019A648). OpenBIOS
   func_1FC06634 (SaveContext/LoadContext-ish): prologue stores
   s0/ra/sp/fp/gp into ctx+56/52/40/44/48, s0=a0(ctx), jalr t2=*(ctx),
   epilogue @0xBFC06694 does `lw ra,52(s0); lw sp,40(s0); ... lw s0,56(s0);
   jr ra`. For s0 to be 0x20000001 there, either a0 was already poisoned
   at entry, or s0 was clobbered during the nested jalr-t2 run (s0 is
   callee-saved; a mid-frame thread-switch restore delivering the
   thread's working s0 instead of the frame's ctx-s0 produces exactly
   this).

4. **g_clean_call_depth fix tested — INSUFFICIENT.** Worktree already
   carried the honor-gate wiring (interrupts.c at_outermost +
   defer-honor pending branch, traps.c landing reset, clean_table.c
   e->fn bump). Added br2_unit_enter/leave (same counter) around
   call_guest/call_guest4/br2_call_clean/br2_call_generated dispatch
   windows + frm_depth/frm_sp exposure in call_bail. Rebuilt, ran
   :20002 — wedged IDENTICALLY at f3117. IRQ exits f3098-3114 all
   reason=1 same=1 restored=1 (routine). bail ledger: drops=10,
   unwinds=1, last_fn=0x80192634 (cd_cmd_queue_load, CLEAN),
   site_ra=0x000029CC (guest RFE trampoline), wild_pc=0xBFC06694.
   frm_depth=0 at halt.

## Round 2 — fix probes (all still wedge identically @f3117)

- `g_clean_call_depth` unit-marker (br2_unit_enter/leave around
  call_guest/call_guest4/br2_call_clean/br2_call_generated + existing
  clean_try_dispatch bump; PSX_CLEAN_UNIT_DEFER default on): :20002
  FATAL same signature. Switch-truncation-inside-clean-call FALSIFIED
  as sole cause (hazard real, not this bug).
- `br2_guest_frame_reset()` (g_frm_depth=0) at psx_scheduler_run escape
  landing, alongside existing g_clean_call_depth/g_call_unit_depth
  resets; weak stubs for bind.c/debug_server.c link variants: :20004
  FATAL same signature, call_bail identical (drops=10 unwinds=1
  last_fn=0x80192634 site_ra=0x29CC wild=0xBFC06694, frm_depth=0,
  frm_sp stale {0x801FFFF0,0x00000020,0x801BDD08,0x801BDD08}).
- Ported p17's guest_sp()->live cpu->gpr[29] preference + kept
  frame reset + unit depth: :20005 FATAL same signature. Independently
  confirmed by p17 on master (:20601, all 8 cpst_8019a00c rows + both
  fixes) — frame-mirror/desync class FALSIFIED for this bug.

## Round 3 — surviving hypothesis: mixed-moment TCB save

The TCB image {epc=A648 (vsync_wait re-poll, the every-frame steady
value), gpr[31]=BFC06694, s0=counter} cannot come from one guest
execution point UNLESS vsync_wait_n_b was tail-entered (ra preserved
through an all-jr chain from LoadContext's jalr t2). Two live
mechanisms for the mix:

1. **Two-phase guest SaveContext + host escape mid-pass.** The kernel
   trampoline (~0x27BC-0x2900, interpreted RAM) writes gpr[4..31]
   (~0x285C-0x28DC) and epc/hi/lo/sr/cause (~0x28E4+) in separate
   store groups. A host longjmp (defer-honor / exception / bail)
   landing between phases leaves new gpr[] + stale epc — and A648 is
   the steady per-frame epc so the stale half looks fresh. Open
   question: can any escape fire while the kernel save runs (SR.IEc
   should be 0 inside ChangeThread — verify our check honors it).
2. **Faithful tail-chain** — vsync_wait_n_b entered via jr-chain with
   ra=BFC06694 legitimately; then the poison is purely READ-side
   (epilogue s0-restore slot holds counter spill — needs the
   sp+frame dump at the exact epilogue, not the frozen post-crash
   image).

## gwatch operational note

gwatch ring is FIFO cap 32768 — boot-time kernel ctx-save burst fills
it by ~f185 (dropped=394k, oor=2.1M on :20003). To catch the f3117
poison write: gwatch_reset + re-arm around f3000, or arm narrow range
late. :20003 data covered boot only — writer still unnamed.

## Interpretation

The bail ledger is the remaining lead: a call dispatched from the
guest RFE trampoline (ra=0x29CC) produced wild_pc=0xBFC06694 — i.e.
the guest RFE resumed a thread AT the LoadContext epilogue return
point, and the resumed image had s0=thread-working-value instead of
ctx-ptr. Consistent with a SHIFTED ctx restore: if the guest IRQ/
exception frame on the kernel stack (~0x1FFF70 region — a second ctx
image with ra-slot=BFC06694 was found at phys 0x1FFFAC) is built or
read at a skewed $sp, the RFE loads epc from the ra slot and s0 from
a neighboring slot. sp-skew sources already exonerated: _framed
(CPS-excluded, PSX_CLEAN_FRAME off), svc_call/cd_jal bail clobber
(fix applied, wedge identical), flat cost/defer/barrier.

Open: (a) who writes the kernel-stack ctx frame at 0x1FFF70-0x1FFFB0
and with what sp base — gwatch that range next wedge run; (b) whether
guest_sp/gpr[29] diverges across the IRQ->ChangeThread->resume cycle
(sp_ring diff wedged-vs-surviving at f3117); (c) bail unwind inside
cd_cmd_queue_load — does the flatten restore cpu->pc/sp correctly or
re-publish a stale frame?

## Artifacts

- proof/devin_dj_cpst_risk_audit.md (62-body CPS audit)
- RAM dump analysis: /tmp/wedged_ram.json (2MB frozen :19994)
- gwatch dump: /tmp/gwatch_dump.json (:19999, 2048 entries f2954-3117)
- irqctx tail: /tmp/irqctx_20002.json (:20002 post-fix wedge)

## Round 4 — semantic-path ra-link fix (falsified as wedge cause, kept as faithful fix)

Subagent caller audit found semantic `cd_timer_read` (game/cd.c ~L519) reaches
`vsync_wait_n_b` via `call_guest4(0x8019a5d8)` WITHOUT writing the guest jal's
ra link — it forwards whatever gpr[31] is live (e.g. LoadContext's
0xBFC06694 on a freshly resumed thread). Faithful guest `jal` would leave
ra=A518/A53C. Fix applied: gpr[31] set to the faithful link around both
call_guest4 sites (save/restore). Test :20701 (a00c clean enabled): still
wedges f3117 IDENTICAL — so the wedged thread's {epc=A648, ra=BFC06694}
image does NOT come through the semantic path; consistent with p17's
finding that ra=BFC06694 is the legit jalr-t2 link live across the whole
CPS tail-chain (no jal between LoadContext and the IRQ check). The ra-link
fix is still correct faithfulness (semantic port must emulate jal) and is
kept; the wedge mechanism remains the read-side/parked-stack-slot class
p17 is pursuing (saved-s0 slot overwritten during park / resume skipping
a restore).

## Round 5 — negative-space forensics: guest state is IDENTICAL survivor vs wedged

Controlled comparison, same disc/config-family, frame-matched:
- WEDGED a00c-clean :20700 @f3117 vs SURVIVOR ship :20703 @f3114-3117:
  TCB ctx 0x80008FC0-0x80009080 BYTE-IDENTICAL — including the "poison"
  {s0=0x20000001, ra=0xBFC06694, epc=0x8019A648, sp=0x801FFF60}.
- Kernel stack 0x801FFF00-0x801FFFF0 BYTE-IDENTICAL (incl. 0x20000001
  @0x801FFF88 and BFC06694 @0x801FFFA8).
- defer_state IDENTICAL: vblank_raise=3117 deliver=2947 ack=2950
  exception_entries=27634.

Conclusion: the TCB image and stack are the NORMAL parked state of this
thread — faithful, present in the healthy run. Every image/stack/IRQ-count
poison theory is dead. The divergence is 100% host-side: a clean-C port in
the a00c chain preserves or restores a callee-saved register (s0=gpr[16])
differently than the generated path across the IRQ/escape boundary, and it
only surfaces at the LoadContext epilogue (lw ra,52(s0) with s0=counter).
Resume at epc=A648 executes generated blocks in BOTH builds, so the bad
register value was baked in during earlier clean-C execution of the same
guest path. vsync_wait_n_b itself verified faithful (sp-0x20, sw ra,24(sp)
in beq delay slot, bounded irqcheck spin, cd_jal for timeout jals).

## Round 6 — disc exonerated, frame_reset exonerated, ship-regression bisect

- Disc: Europe's Game.bin is a symlink to bloody-roar-2/Game.bin (md5
  e7117935 identical, same SLES_017.22). :20704 (a00c clean, Europe cue)
  wedged f3117 identical — disc is not a variable.
- frame_reset: :20704 also ran with the escape-landing br2_guest_frame_reset
  call disabled — still wedged f3117 identical. The reset is exonerated as
  the a00c wedge cause (consistent with p17's :20601 master test).
- Ship regression data point: master build :20703 (6b2ab78b + read-only azc
  probes) wedged f3117 on the same exe that :20600 (same fixes, earlier
  build) has survived to f162k+. Delta is instrumentation-only; p17
  bisecting with HEAD-minus-frame_reset + swctx_ring builds.
- cpst_8019a00c body audited: faithful 150-line CPS transliteration,
  gpr macros direct, 7 callee targets {0x8019A3F0, 0x8018E300,
  0x8018E310, 0x8019A378, 0x80199FE0, 0x8019A194, 0x8019A320}.

## Round 7 — swctx_ring capture on a00c+master-HEAD build (:20705)

Build = master 70314aad (swctx_ring) + a00c rows re-enabled, wedged f3117
identical. swctx_ring (op=2 = IRQ-check site at resume_pc=BFC06694 with
suspicious s0): 784k records, ring window frames 3031-3117 — EVERY record
has s0=0x20000001. The counter-s0 at the LoadContext epilogue approach is
STEADY STATE for 86+ frames pre-death, not a one-time poison.

Per-frame pattern is a periodic triple of SwitchThread epilogue approaches
(3 threads cycling). At f3117 the third approach (the 0x801FC6D0/0x801968CC
thread class) shows aux=gpr[29]=0x00000020 — WILD sp — vs steady
0x801FFF90/0x801FFFB0 all prior frames, with tcb=0x801FF3E0. The fatal
resume delivered a live sp=0x20 (size/index-class value, not an address),
then s0=counter -> 'lw ra,52(s0)' AdEL 0x20000035. New leading question:
which ctx-restore path put 0x20 into gpr[29] — wrong save-slot index, or a
stack slot overwritten between save and restore.

## Round 8 — wild-sp op=3 probe (:20706): sp=0x20 present at BFC06694 check, in_exc=0

Added swctx op=3 (gpr[29]<0x1000 at IRQ-check sites, once per episode;
0x10000 threshold flooded on legit kernel exception sp=0x8548 — fixed to
0x1000). Result: the single true hit seq798168 @f3117, resume_pc=
BFC06694, in_exc=0, gpr[29]=0x00000020, s0=0x20000001 — wild sp live in
the thread context at the SAME epilogue-approach site where all prior
frames showed sp=0x801FFFB0. The 0x20 arrived via ctx-restore (TCB/RFE
guest path) or earlier in the thread's execution — the check site itself
is innocent. wild_tcb_ring tail: last wild dispatch addr=0x801FF3E0
(stack-as-code) at f3117 site=2 with slot_resume=0x8019A648.
Next discriminator: p17's IRQ-entry saved_gpr op=3 (6a0c585f) — if an
IRQ-entry snapshot catches gpr[29]=0x20 before this check, the poison
entered via IRQ save; if not, it came through guest ctx restore.

## Round 9 — IRQ-entry op=3 (:20707, both probes armed): poison live at IRQ snapshot

Build = worktree + cherry-picked 6a0c585f (IRQ-entry saved_gpr[29]<0x1000
→ op=3, pc=g_exception_real_epc) alongside check-site op=3. Wedged f3117
identical. swctx_ring tail: exactly ONE op=3 in last 512 entries —
seq784634 @f3117, epc=0xBFC06694, sp=0x20, s0=0x20000001. The IRQ-entry
snapshot saw gpr[29]=0x20 ALREADY — the wild sp was live in the interrupted
context before this IRQ; it was not introduced between IRQ save and the
BFC06694 check. Combined with round-5 byte-identical TCB/stack: the 0x20
most plausibly arrives via the guest exception-return (RFE/eret) restore
reading a poisoned save slot, or a ctx slot outside the compared TCB
window. Next probe: watch guest writes of small values to the IRQ
save-area sp slot / RFE gpr[29] restore source.

## Round 10 — interp writer probe (:20708): f3117 anomaly is a WHOLE-CTX corruption into stack-as-code

Added op=6 (renumbered from 4 — p17 owns op4/5): dirty_ram_interp
exec_one_fetched_inner checks gpr[29]<0x1000 at each interpreted insn
entry; logs previous executed pc+insn via swctx_ring. Also: 240 benign
op-entries @pc=0x28F4 in_exc=1 are the kernel exception prologue's
`lui sp,0` (0x3C1D0000) — transient legit, re-arms each frame.

DECISIVE entry seq797398 @f3117 (in_exc=0, depth=2):
  pc=0x801FF404 — INTERPRETED EXECUTION ON THE STACK (stack-as-code)
  sp=0x00000074, s0=0x20000001, ra=0xBFC06694, a0=0x28,
  gpr8(tcb proxy)=0x801FF3E0 — a STACK address where steady-state frames
  show real TCBs (0x8018CFDC/0x80196E14/0x801968CC).
Followed by op2/op3 @BFC06694 sp=0x20 tcb=0x801FF3E0 → FATAL.

Interpretation: at f3117 the resumed context is wholesale wrong — epc
points into the kernel stack, sp=0x74→0x20, s0=counter, gpr8=stack ptr,
a0=0x28 (the epilogue's lw-offset constant). Registers look like CTX
STRUCT FIELDS read at wrong offsets, i.e. the resume consumed a ctx
pointer that is itself a stack/TCB-interior address, OR the current-TCB
pointer (PCB[0]) went wild and ctx loads read stack slots as gpr[].
Not a single-register clobber — a bad ctx base.

## Round 11 — all probes (:20709): p17 op4/5 bracket + op6 interp writer

:20709 reproduces identical wedge. Tail sequence @f3117:
  op6 pc=0x801FF404 sp=0x74 s0=counter ra=BFC06694 a0=0x28 gpr8=0x801FF3E0
      (interpreted stack-as-code, whole-ctx garbage)
  op3 IRQ-entry epc=BFC06694 sp=0x20 (wild already live)
  op4 block-boundary transition g10b(prev resume_pc)=0x80187EE0
  op2 approach BFC06694 sp=0x20 → FATAL.

Caveat on op4 attribution: 0x80187EE0 is the last COMPILED-block boundary
before the wild state was observed; the actual sp writes (0x74→0x20)
occurred while executing interpreted stack data at 0x801FF404+, which
has no block boundaries — so the true writer is UPSTREAM of that:
the resume that delivered {epc=stack, sp=0x74, s0=counter, gpr8=stack}
as a unit. That signature = LoadContext/SwitchThread consuming a ctx
pointer that addresses stack/TCB-interior memory (ctx fields read as
gpr slots: a0=0x28 = the epilogue's own lw-offset constant). Next: log
op1 (func_1FC06634 entry) filtered to suspicious a0, or watch who writes
the current-ctx pointer the switch consumes.

## Round 12 — 0x801FFxxx identified: CD channel record table (0xf0-stride @0x801ff080)

Post-mortem RAM dumps on :20709:
- 0x801BE780 driver fn-ptr table CLEAN: BE780=0x801A38B8(drain),
  BE784=3850, BE788=39BC, BE78C=3A78, BE790=3CF4, BE794=3D2C,
  BE798=3D84, BE79C=41D8, BE7A0=3E94, BE7A4=39AC — all legit code;
  BE7B4=0x801FF080 table base correct; BE7AC/BE7B0 armed-slots =0.
- f3117 anomaly pc=0x801FF404 = channel record #3 (base 0x801FF350)
  +0xB4; gpr8=0x801FF3E0 = rec3+0x90. CPU executed record interior;
  first "insn" fetched = table pointer 0x801D020C.
- Record field refs: cd.c:2583 documents lbu(rec+0xE3)/lbu(rec+0xE9)/
  lhu(rec+0xEC); flush paths jalr BE798(*(rec+12),a1) sub-record chains.
Theory: an indirect call/jump consumed a record-interior address —
either *(rec+12) sub-ptr chain resolving into the table, or a fn-ptr
slot read at wrong record offset by a clean CD port. The a00c CD-IRQ
drain path (cpst_8019a00c→cd_cmd_sequence→queue drain/flush) is the
prime suspect since the wedge is CD-IRQ deterministic.

## Round 13 — s4-s7 bridge preservation (:20713): FALSIFIED for f3117

Extended br2_call_generated/br2_call_clean s0-s3 save/restore to full
s0-s7 (gpr[16-23]) and added s0-s7 preservation to call_guest/call_guest4
(previously saved no s-regs at all). Faithful per MIPS callee-saved ABI —
clean ports DO use gpr[20-23] as live s4-s7 (bind.c:1847-49/2326-29
scratchpad+frame spills, battle.c:7651-54, cd.c CPS tails). Result: :20713
wedged f3117 IDENTICAL (ADEL 0x20000035, PC=ra=BFC06694, s0=0x20000001).
s4-s7 leak class EXONERATED as the wedge mechanism (fix kept — faithful).
Also: badctx tripwire EMPTY again (:20710) — manual-RFE + scheduler-latch
paths don't commit the bad ctx. gwatch on epc/sp slots kills the process
(mprotect trap storm vs starvation watchdog) — not viable on hot slots.
Remaining: guest-kernel ChangeThread/RFE jr-k0 chain writing the bad epc,
or *(rec+0xC)/idx*240 sub-record walk in dev_cmd_seq (save.c:10685).

## Round 14 — func_1FC06634 disassembled + op=7 table-pc watch (:20716)

openbios.bin disasm of the wedge PC:
  BFC06634: sw s0,56(a0); sw ra,52(a0); sw sp,40(a0); sw fp,44(a0); sw gp,48(a0)
  BFC06648: lw t0,28(a0); lw t3,32(a0)         # zero-region count/ptr
  BFC06650: beq t0,zr -> 66C ; delay: s0 = a0  # s0 = ctx for epilogue
  BFC06658-68: zero *(ctx+24) region, t0 words
  BFC0666C: beq t3,zr -> 684 ; delay: lw t2,0(a0)  # t2 = *(ctx+0) = ENTRY PC
  BFC06674: lw t1,36(a0); add sp,t3,t1; fp=sp   # sp = ctx[32]+ctx[36]
  BFC06684: lw gp,4(a0); a0=a1; jalr ra,t2; a1=a2 (delay)
  BFC06694: lw ra,52(s0); lw sp,40(s0); lw fp,44(s0); lw gp,48(s0);
            lw s0,56(s0); jr ra; v0=1
=> ctx-switch trampoline: saves caller regs into ctx, loads entry/sp/gp
   from ctx, jalr *(ctx+0). Only static jal sites are BFC06574/BFC065C0
   (OpenBIOS shell loop) — gameplay calls arrive via indirect path.

f3117 signature reinterpreted: the "whole-ctx garbage" is DATA-AS-CODE —
an interpreted excursion into the CD record table (0x801FFxxx) trashes
gpr[] naturally; first observed insn 0x801D020C = `lb sp,0x20C(zr)` which
loads sp from absolute 0x20C — plausibly the direct sp=0x20 writer. The
jump itself is the remaining unknown: jalr t2 (trampoline) vs guest
jalr/jr vs scheduler resume (badctx EMPTY argues against host paths).

Probes on :20716 (merged master: wildfn_ring + badctx scheduler latch +
my op7): swctx op=7 fires on FIRST interpreted insn with pc in
0x801FE000-0x80200000 — ungated per-insn hook in exec_one_fetched_inner
(dispatch-entry IRQ poll is 1/64-gated and missed it on :20714) plus an
ungated tbl_pc force at interp dispatch entry. Logs pre-exec regs:
s0=ctx ptr / t2=jump target / ra=BFC06694 if trampoline-sourced.
