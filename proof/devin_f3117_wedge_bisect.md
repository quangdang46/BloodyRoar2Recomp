# f3117 wedge — root cause isolation + fix (devin, runtime lane)

## Symptom

Deterministic FATAL on boot/attract ~frame 3117 (range 3117–3839 on some
builds):

```
FATAL: ADEL: addr=0x20000035 PC=0xBFC06694 ra=0xBFC06694
       a0=0x00000028 s0=0x20000001
```

PC=ra=0xBFC06694 is the epilogue of OpenBIOS `func_1FC06634` (kernel
ctx-dispatch `jalr $t2` return site). The AdEL address decomposes as
`s0(0x20000001) + 0x34` — the interrupted context held a flag word in s0,
i.e. a guest TCB ctx image was torn upstream (IRQ/exception save-restore
family), not a dispatch-table gap.

## Bisect (PSX_CPS_KEEP, corrected `0x` syntax)

CPS bodies in `0x8019A000–0x8019B000` were the poison band
(`PSX_NO_CPS=1` and `PSX_NO_CLEAN=1` survive; named ports exonerated).

| Run | KEEP range (clean set) | a00c | Result |
|---|---|---|---|
| :20317 | A000–A460 | clean | WEDGE f3117 |
| :20318 | A000–A3F0 + A460–A5D8 | clean | WEDGE f3117 |
| :20319 | A000–A370 + A3F0–A5D8 | clean | WEDGE f3117 |
| :20320 | A370–A5D8 | **generated** | **SURVIVE f227k+** |
| peer :20140 | A000–A5D8 (all 4 clean) | clean | WEDGE f3117 |
| peer :20141 | A5D8–A700 (vsync only) | generated | SURVIVE |
| :20337 | A000–A070 (**a00c only**) | clean | **WEDGE f3138** |

`cpst_8019a00c` (cd_cmd_sequence, 8 rows `0x8019A00C–A098`) is
**necessary and sufficient**. vsync_wait_n_b, cpst_8019a378,
cpst_8019a3f0, cd_timer_read_b all exonerated (generated in every wedged
run). Earlier bare-hex KEEP runs (:20310–13) silently parsed as zero
keeps = all-clean control; discarded.

## Body

cd_cmd_sequence: prologue (sp-=40, save s0–s3/ra) → jal `0x8019A3F0` →
jal cpu_critical_enter `0x8018E300` → jal `0x8019A378` (inside IRQ-off
critical section) → jal cpu_critical_exit `0x8018E310` → jal
bios_table_tramp `0x80199FE0` → jal cd_subchan_table_install
`0x8019A194` → restore args → jal bios_tramp_b015 `0x8019A320` →
epilogue `jr ra`. Nested CPS dispatch chain.

## Faithful-port status

- Instruction-for-instruction identical to `br2eu_func_8019A00C`
  (same 7 `_cont` cases, same 31 `psx_cyc_step` / 8
  `psx_check_interrupts_at` / 8 `psx_slice_block`, same delay slots,
  same GPR macros).
- Exonerated experimentally: flat `e->cost` charge
  (`PSX_CPS_COST_MUL=1` still wedges), per-piece `psx_cyc_bb_defer`
  batching (`PSX_CPS_DEFER=1` still wedges), hand-added
  `psx_store_cycle_barrier`+`defer` patch (still wedges f3117).
- Remaining suspects (dispatch/wrapper-level): `guest_sp_set` /
  `clean_bridge_set_cpu` state around each CPS dispatch, or a
  `psx_cyc_step`/`psx_cyc_load_word` argument drift vs generated.
  See `proof/devin_di_costmul_probe.md`, coordinator's irqctx/sp ring
  diff vs surviving run.

## Fix shipped (dc25a152)

Retired the 8 `clean_cps.map` rows for cpst_8019a00c → dispatch falls to
generated `br2eu_func_8019A00C` (sanctioned faithful fallback, not an
adapter). Body remains in `game/cd_irq_probe.c` as dead code pending
the deeper emitter/dispatch fix. Re-verify before re-enabling rows.

## Verification

- Patched build: attract soak **f237k+ zero FATAL** (:20340),
  packaged-.app binary **f190k+** (:20410), soak fleet 3× **f200k+**
  (:20401-03).
- Versus/2P fight entry verified live: `versus_nav_final.py` reached
  `FIGHT gs=8 ph=8`, frames advancing in combat (:20342, f21k+).
  The old `0x80122DC8` versus crash is a rodata/data-corruption
  signature already fixed upstream — not a dispatch gap.
- macOS artifact: `release-macos/BloodyRoar2Recomp-vdev-macos-arm64.zip`
  + staged `.app` (ad-hoc signed, self-contained, OpenBIOS bundled,
  all release gates passed).

## Addendum — dispatch/wrapper-level analysis (post-retirement forensics)

Verified cpst_8019a00c body structure (game/cd_irq_probe.c:3791):
- 8 CPS blocks; prologue `sp -= 40`, saves s0-s3 @sp+16..28, ra @sp+32;
  s0=a0, s1=a1, s2=a2, s3=a3 (args live in s-regs for the whole call).
- Jal chain: A3F0 -> 8018E300 crit_enter -> A378 -> 8018E310 crit_exit
  -> 80199FE0 bios_table_tramp -> A194 cd_subchan_table_install
  -> A320 bios_tramp_b015; epilogue reloads s0-s3/ra from stack, sp+=40, jr ra.
- s0 is NEVER dereferenced inside a00c — the AdEL addr=0x20000035
  (s0+0x34, s0=0x20000001) fires in a DIFFERENT context. s0=0x20000001
  in the interrupted ctx means some callee left gpr[16] dirty, or the
  ctx save itself was shifted.

Wrapper facts (src/clean_table.c:10808 clean_try_dispatch):
- `_framed = (!_cps && _clean_frame_en && e->frame)`; _clean_frame_en
  defaults OFF (PSX_CLEAN_FRAME=1 opt-in; comment: enabling livelocks
  CD path — ports calibrated frame-less).
- cd_subchan_table_install row = {38, frame=24, flag=0} → runs with
  sp 24 HIGHER than HW throughout body + nested bios_svc/BIOS calls.
- CPS entries own gpr[29] end-to-end; non-CPS save/restore sp around fn.
- On non-CPS return: cpu->pc forced = gpr[31] unconditionally.
- psx_check_interrupts_dispatch_entry(cpu, addr) runs BEFORE every
  dispatch (CPS + non-CPS) — IRQ can fire at every continuation row.

psx_slice_block is parked OFF (g_psx_precise_slice=0 default) → no-op.

Open question narrowed to: which callee in the a00c chain leaves
gpr[16]=0x20000001 (or shifts ctx save). Candidates audited:
- bios_svc/bios_svc6/br2_bios_tramp (src/clean_bridge.c:311,759-830):
  save ra/pc/sp only; do NOT save s0-s7 — relies on BIOS code
  preserving them (same as generated path). gpr[8..10] overwritten
  with table/svc — caller-saved, OK.
- cd_subchan_table_install (game/cd.c:2582): host-local s0, no gpr[16]
  writes; calls FUN_8018e300/FUN_8018e310 + bios_tramp_c003/c002.
- cpu_critical_enter/exit (game/cd.c:2547/2554): TBD — next audit.

## f3117 nested-trampoline resolution (session 2, master @ cb6d0f21)

Root cause narrowed to ctx-SELECTION, not write-side poison:

- func_1FC06634 (BIOS ctx trampoline): saves s0/ra/sp/fp/gp into
  ctx+{56,52,40,44,48}; t2=lw 0(ctx); gp=lw 4(ctx); a0=a1,a1=a2;
  jalr ra=0xBFC06694,t2. Single ctx for save+resume.
- fn_entry (PSX_FN_FILTER) caught exactly 2 entries all run:
  f170 legit (a0=0x8D98, ra=0xBFC07140 via func_1FC06C54 tail-j)
  and f3117 "entry" (a0=0x28, ra=0xBFC06694 = jalr artifact) =
  trampoline SELF-RESUME: *(ctx+0)=0xBFC06634 sent jalr back to
  its own entry pc.
- phys 0x28 stably holds 0x801FF3E0 (CD record-table ptr) — a LEGIT
  low-mem kernel/task-struct field, NOT a poison write. ctxepc/wtrace
  confirm zero writes to it all run.
- Outer activation invisible to fn_entry/op12 => ran via module
  restore path (phys 0x2000-0x3FFF OpenBIOS kernel image, compiled-
  overlay): SaveContext@0x800028C0 (3rd ctx layout ~0x90B),
  callback-iter@0x80002914 (jalr node+8/node+4 handlers),
  Restore@0x8000296C: a0=*(0x4BF8) current-ctx, jr ra=ctx[0].
- Kernel callback registry *(0x100)=0x8DE0, 4 buckets; GAME handlers:
  0x801A189C = cd_cmd_queue_service (record-table drain!),
  0x801A1834 = op_flag_fn_check (read-only + call_guest(fp@0x801BE7A8)
  — exonerated, wildfn_ring empty).
- Write-side capability found: cd_cmd_queue_drain (cd.c:11668) uses
  head=BE7C0 UNBOUNDED vs tail BE7D4 only -> rec=0x801ff080+head*240
  wraps anywhere; selector==0 path DB32(0x801be7d8+head*4)=0 wild
  zero-write; callees deref rec. All DB32/guest_at = ctxepc gap.
  BE7C0 writers: only cd.c:11642/11687; BE7D0/D4 generated-managed.
- Routine-vs-fatal: a0=0x28 epilogue returns fire EVERY ODD FRAME
  (f3111/3113/3115) and survive; f3117 fatal needs 2nd condition
  (depth=2 nested?). s0=0x20000001 is routine residual.
- C1 (the self-resume ctx) is persistent ready-pool, epc write >500f
  old; slot consumed/overwritten post-wedge.

Probes landed (master): wildfn_ring cc6463fa, ctxepc_ring
cc8e7c89+631edb0e+3b6c22a1, swctx hot[] 19e70332+8abf6710+cb6d0f21.
Coordinator branch: op7/op8/op9/op11/op12, PSX_FN_FILTER runs.

## Kernel data map (live RAM, :20744 survivor f23000+)

- phys 0x00-0x1FF = kernel globals: dword_100@0x100=0x8DE0 (IntRP
  queues), dword_108@0x108=0x8FD0 (TCBH, 1 entry), dword_110@0x110=
  0x8FE0 (TCB table, 4x192B -> 0x8FE0-0x92E0), dword_124@0x120=0x8E08
  (EvCB). TCB1-3 unused; only TCB0 active (game runs single kernel
  thread; game threads are user-space).
- phys 0x28 block = boot-static kernel struct (wtrace_all: only
  phys 0x44 written per-frame by module SaveContext tail pc=0x28F0
  ra=0x293C; +0=0x801FF3E0 NEVER written post-arm => static since
  boot, legit kernel data NOT poison). +0=0x801FF3E0 (CD-rec ptr),
  +4=0xB, +0xC=0x1F800028, +0x20=0x801E6260.
- phys 0x400+ = ExceptionStub copies (0xBFC05E6C).
- phys 0x6538/6540/6544 = module queue sentinel/head/tail
  (head=0x92E0, tail=0x801FF658 live).
- phys 0x4BF8 = 0x801BCD50 (current-ctx ptr, Restore@0x8000296C src).
- phys 0x4B84 = IRQ sp-save slot (module lw sp,0x4b84(sp) entry).

## Wedged-vs-survivor diffs (:20739/:20742 vs :20744)

- phys 0x40-0x4C: survivor {01000000,1,801E6260,1} vs wedged zeros —
  likely POST-FAULT zeroing, not causal.
- TCB0 reg-save @0x8FE0: wedged holds excursion-adjacent values
  (+0x20=0x801E17BC=a2, +0x24=0x16=a3, +0x28=0x8019A5D8=swctx-tcb)
  but NOT the fatal regs (no 0xBFC06694/0x28) — it's the last
  HANDLED exception (CD IRQ/VBLANK), not the fatal AdEL.
- jalr target 0x801FF3E0 bytes IDENTICAL all instances (zero
  NOP-sled + ptrs 801d05b0/801d0238/801d020c/801d051c/801d05f8).

## Revised model

ctx=0x28 excursion is ROUTINE but frequency varies by run: survivor
fired ONCE (f3118, recovered via func_1FC06C54 return 0xBFC07140);
wedged runs fired EVERY ODD FRAME (thread yield-looping). Fatal =
unlucky pass: either depth=2 nested excursion or transient record
bytes mid-CD-DMA. Upstream suspect: whatever makes a thread yield
every odd frame + CD command possibly never completing.

## Mechanism synthesis (session 2 cont.)

- Trampoline = exception-return longjmp: BIOS ExceptionHandler tail
  sets a0=EntryInt(jmp_buf*), a1=1, ra=JB_PC, jr ra — matches
  generated callers passing a1=1 and a0=ctx.
- Module Restore@0x8000296C restores ra/gp/sp/fp/s0-s7, NOT a0-a3
  (doc's ExceptionHandler DOES set a0=EntryInt,a1=1 — different path).
- phys-0x28 block is NOT a valid ctx under EITHER layout:
  thread-ctx layout gives gp=0xB (absurd); jmp_buf gives JB_SP=0xB.
  => wrong-object dispatch confirmed: a kernel-data struct is being
  consumed as a ctx.
- Epcl discriminator (coordinator): ctx.epc=0xBFC06634 (saved at
  trampoline-entry block edge) => fatal re-entry; epc=0xBFC06694
  (epilogue) => safe. Recomp exposes EVERY block edge to IRQ checks
  => wider window than HW => stochastic wedge.
- Ctx origin chain: func_1FC063E4/1FC0637C -> svc@0xB0 (176B TCB
  alloc) + func_1FC06324 -> memcpy 60B template -> ctx blocks.
  Template src offset needs re-derivation (0x85A8 was kernel-offset;
  phys candidate 0x8AA8).
- vsync_wait_n (0x8019A5D8) confirmed = routine frame-pacing poll
  on *0x801BDDE0; interrupted thread state is NORMAL, not stuck.

## EntryInt / jmp_buf confirmed (module disasm, live :20744)

- phys 0x4BF8 = EntryInt storage (doc dword_75D0 == 0x4BF8 this build).
  Module restore @0x80002970: k0=*(0x108)=TCBH->entry=TCB;
  a0=*(0x4BF8); a1=1; ra=JB_PC(+0), sp=+4, fp=+8, s0-s7=+0xC..0x28,
  gp=+0x2C, v0=1, jr ra. jmp_buf = 48B {PC,SP,FP,S0-7,GP}.
- LIVE *(0x4BF8)=0x801BCD50 = game-hooked jmp_buf:
  JB_PC=0x8019A87C (game CD-cmd routine — cluster 0x8019ADxx/
  AExx/AFxx + 0x801Cxxxx globals), JB_SP=0x801FFFF0,
  JB_FP=0x801BCD18. Game uses HookEntryInt to continue CD ops
  across exceptions.
- Legit thread-ctx slots: 0x8598 (func_1FC0648C: s0=0x10000-31400)
  and 0x8D98 (func_1FC06C54 fixed a0). Neither yields 0x28.
- Bad entry signature {a0=0x28, ra=0xBFC06694} = trampoline
  self-resume: outer ctx.epc=0xBFC06634 -> jalr t2 re-enters
  prologue; inner a0 = outer-a1 (pre-jalr shift a0=a1,a1=a2).
- phys-0x28 block fails both ctx layouts => wrong-object.
- NEXT PROBE: ctxepc value filter widen to 0xBFC00000-0xC0000000
  to catch the ctx.epc=0xBFC06634 WRITE (code addr, currently
  outside [0x1FF000,0x1FFF00) window).

## Scheduler + complete recipe (session 2 final)

- SaveCtx = func@0xBFC066B0 (stores ra@0,sp@4,fp@8,s0-7@12-40,gp@44);
  ALL 10 scheduler call sites inside func_1FC06C7C (Exec/thread
  dispatch 0xBFC06C7C-0xBFC071C8+); 11th in func_1FC0175C (create).
- RestoreCtx-ish = func@0xBFC066EC (2 callers: 0xBFC00E3C,0xBFC04340).
- Trampoline callers CONFIRMED fixed-ctx only: func_1FC0648C
  (s0=0x8598) + func_1FC06C54 (a0=0x8D98) + self-resume jalr.
- f3117 recipe: IRQ at trampoline-entry edge -> TCB epc=0xBFC06634
  -> IntRP cb (CD complete) reschedules -> func_1FC06C7C SaveCtx
  parks thread w/ entry-epc -> module-Restore resumes w/ stale
  a0-a3 (skips them) -> *(stale-a0)=wild. a0=0x28 = scheduler
  leftover (index/count), not a pointer.
- C1 scan: 0xBFC06634 absent in all 2MB on survivor => poison ctx
  transient; epilogue-epc (0xBFC06694) sites found at 0x801B8470/
  0x801FC670/0x801FFD78/0x801FFFAC (stack frames, one refs 0x8D98).
- Faithfulness note: recomp exposes EVERY block edge to IRQ checks;
  trampoline prologue window (~10 insns) is the lottery.

## Session 3 — trampoline re-identified + svc-table map + CD-ROM root causes

### CORRECTIONS to session-2 model
- func_1FC06634 is NOT a thread-ctx restore — full disasm shows a
  bounded-stack indirect-call SERVICE: entry saves {s0,ra,sp,fp,gp}
  into ctx+40..56, optional zero-fill (count@+28, ptr@+24), sp=+32++36,
  fp=sp, gp=+4, then a0=a1,a1=a2 and `jalr *(ctx+0)` returning to
  epilogue 0xBFC06694 which restores {ra,sp,fp,gp,s0} from ctx+40..56.
  ctx = per-callsite FRAME DESCRIPTOR {entry@0,gp@4,clear@24/28,
  stack@32/36} — NOT a jmp_buf/TCB.
- func_1FC0648C ctx = phys 0x8568 (s5=0x10000, -31400), NOT 0x8598.
  Live 0x8568 region = zeros on survivor (inactive/cleared).
- func_1FC06C54 = tail-call WRAPPER: syscall x2 + GPU write
  *(0x1F801814)=0x3000000, then `j 0xBFC06634` with a0=INCOMING a0.
  Its only caller 0xBFC07138 (inside func_1FC06C7C scheduler) passes
  fixed a0=0x8D98. So 0x8D98 is caller-supplied, not intrinsic.
- func_1FC06324 = svc@0xB0(a1=0x8598,a2=0x800) + memcpy(dst=caller_a1,
  src=phys 0x85A8, 60). phys 0x85A8 = kernel named-object table
  ('ALI','ASC','BAK','BUS','CMN','EFT','GAD'...) — NOT a ctx template.
  Thread-birth-via-template theory dead for this path.
- LIVE ctx 0x8D98 decode (survivor): +0=0x80126178 (game entry),
  +36=0x801FFDA8 (sp — matches op5 EXACT), +32=0, +24=0, +28=0x801FFFF0,
  +40..56 = stale save-slots. Value 0x28 present at +0x40 as a legit
  field but outside the descriptor's used range.

### Service-table architecture (live :20742)
- Game-facing dispatchers @phys 0x2A80(A0)/0x2AA0(B0)/0x2AC0(C0)/0x2AE0:
  `t2=t1*4+table_base; t2=*(t2); t0=table_id; jr t2` — svc# in t1.
- Tables: A0@phys 0x200, C0@0x494C, B0@0x49CC, ToT@0x4B7C.
- Kernel-INTERNAL BIOS table @phys 0x4680-0x4900 (~160 entries):
  [6]=0xBFC066B0 SaveCtx, [7]=0xBFC066EC RestoreCtx,
  [52]=0xBFC0637C, [53]=0xBFC063E4 (ctx helpers),
  [54]=0xBFC06634 TRAMPOLINE @phys 0x4758, [68]=0xBFC0648C.
- Stubs @phys 0xA0/0xB0/0xC0 = `li t0,dispatcher; jr t0`.

### Caller elimination for a0=0x28 entry
- Only 4 static call sites exist (2x jal in 648C fixed 0x8568,
  j-tail in 6C54 passthrough, jal 6C54 fixed 0x8D98) — none yields 0x28.
- IntRP dispatch (module 0x2914-0x2968): nodes {next@0,fnB@4,fnA@8};
  `jalr fnA` runs with STALE a0 (never set!), then if v0&&fnB:
  `a0=v0; jalr fnB`. Live nodes on :20742 hold only module fns
  (0x1A74/0x1BD0/0x16E4/0x1F6C) — no 0xBFC06634. Hypothesis weakened
  but stale-a0 propagation is a real mechanism.
- bioscall ring (A0/B0/C0 dispatches): ZERO trampoline hits in
  retained window — fatal path is kernel-internal, not game svc.
- op1 (resume_pc==0xBFC06634) fired ONCE all run on :20742 (f170,
  legit 0x8D98) — fatal did NOT come via context-switch resume.
- CONCLUSION: a0=0x28 entry comes via indirect jalr/jr inside
  kernel/module code with a corrupted or misindexed target/arg.
  ONLY decisive probe left: entry-hook on 0xBFC06634 logging
  {a0, ra=gpr31} — ra names the caller instruction.

### CD-ROM root causes (my sector_history forensics -> coordinator fixes)
- :20742 wedged run: reads HEALTHY to f3116 — valid XA realtime
  stereo sectors (file=1,ch=0,submode=0x64,coding=0x01) streaming;
  withheld from data+SPF per filter rules. Wedge is IRQ-timing
  lottery DURING heavy valid XA stream, unrelated to read errors.
- :20744 survivor: stream ran PAST Game.bin EOF (553,651,392B =
  ~235,396 sectors; lba reached 247,643) -> iso_read fails ->
  read_sector_at memset zeros + data_delivered=1 + INT1 forever.
  FAITHFUL BUG: out-of-range reads must error, not zero-fill.
- Coordinator shipped both fixes (DuckStation-verified):
  (a) XA-data withhold gate corrected bit3->bit6 (xa_enable);
  (b) lba>=sector_count now pushes stat|CDSTAT_ERROR reason 0x80 +
  CDIRQ_ERROR + stop_read_stream. Verification run :20750.
- fn_entry_tail on :20742 decoded a full IRQ excursion (f3028):
  exception entry -> IntRP 4-bucket iter -> module handlers ->
  Restore -> game resume (SIO call ra=0x8019AA9C). No trampoline
  entry in window — consistent with indirect-call theory.

## IRQ->EPC->TCB poison path CONFIRMED (interrupts.c)

The epc=0xBFC06634 ctx is born at the jal boundary, not mid-prologue:

1. Generated code emits `psx_check_interrupts_at(cpu, 0xBFC06634)`
   BEFORE `cpu->pc = 0xBFC06634` at every `jal` site
   (OpenBIOS_full.c:92209, 92462; tail-j site 92922-92928).
2. `psx_check_interrupts_at` latches `s_compiled_interrupt_resume_pc =
   resume_pc` (interrupts.c:3150-3152).
3. If IRQ taken at that check: `real_pc = s_compiled_interrupt_resume_pc`
   (interrupts.c:2292-2293) -> `COP0_EPC = 0xBFC06634`,
   `g_exception_real_epc = 0xBFC06634` (interrupts.c:2328-2334).
   resume_in_rom gate passes (0xBFC06634 is dispatchable).
4. Recompiled exception handler saves EPC into interrupted thread's
   TCB -> if ChangeThread suspends it there, ctx.epc = trampoline ENTRY.
5. Resume: RestoreCtx loads {ra,sp,fp,s0-s7,gp} — NOT a0-a3 (verified:
   SaveCtx 0xBFC066B0 / RestoreCtx 0xBFC066EC save-set excludes arg
   regs; doc's a0=EntryInt/a1=1 special-case applies ONLY to the
   exception-return path, which I verified IS faithful at module
   restore@0x2970). Re-entered prologue sees a0 = resumer's leftover
   (0x28 observed) -> `jalr *(0x28)` wild.

Every trampoline invocation (~2/frame, a0 cycling ctx pool) is a
lottery ticket: IRQ pending exactly at the jal-boundary check ->
epc=entry ctx. f3117 = the hit; depth=2 = nested dispatch context.
This is architecturally faithful to HW (IRQ between jal and target
first-insn sets EPC=target on real silicon too) — the divergence
candidate is narrower: whether real kernel resume preserves a0-a3
(TCB save-set) or never resumes at epc=entry in practice.

## tramp_ring probe (0c77346c, mine/master)

Always-on ring in debug_server_log_call_entry fires on EVERY
func_1FC06634 entry via any dispatch path (jal/jalr/j/svc), records
{seq,frame,a0-a3,ra,sp,s0,gp,t1,t2,in_exc} + a028 counter. ra
discriminates: 0xBFC0657C/0xBFC065C8 = static jal sites in 648C;
0xBFC07140 = via 6C54 tail-j; 0xBFC06694-ish/stale = resume-path;
0x8000xxxx/0x801xxxxx = kernel-module or game caller. 4K entries ≈
last ~2K frames. Coordinator cherry-picked into :20752 build.

## :20752 FATAL CAPTURE (tramp_ring v1, total=2 all run)

- f170 legit: a0=0x8D98 a1=1 a2=0 a3=8 ra=0xBFC07140 sp=0x801FFDA8
  s0=0x8D98 t2=0xBFC04D1C exc=0 — via 6C54 tail-j path.
- f3117 FATAL: a0=0x28 a1=0x801D051C a2=0x801E17BC a3=0x16
  ra=0xBFC06694 sp=0x801FFFF0 s0=0x20000001 gp=0x8 t1=0xFFF t2=0
  exc=0.

Decode:
- sp=0x801FFFF0 = top-of-RAM KERNEL stack; s0=0x20000001 matches TCB0
  post-mortem mask => fatal thread is a KERNEL thread.
- a1/a2 = game-RAM ptrs = plausible leftover args; only a0 (descriptor)
  is poison.
- ra=0xBFC06694 = epilogue = EITHER fresh arrival via jalr $t2
  (@0xBFC0668C, ra-link 0xBFC06694) with t2=0xBFC06634, OR inherited
  poisoned ra in a resumed thread.
- exc=0: not inside exception handler.
- total=2 => trampoline body ran only twice; the ~2/frame
  op2@0xBFC06694 swctx records are resume_pc=0xBFC06694 checks from
  `psx_check_interrupts_at(cpu,gpr[31])` in ANY function whose live ra
  =0xBFC06694 — i.e. poisoned-ra propagation, NOT activations.

Epilogue correction (generated code): restores via $s0
(lw ra,52(s0)/sp,40(s0)/fp,44(s0)/gp,48(s0)/s0,56(s0)); jalr is
`jalr $ra,$t2` with entry preloaded in t2 — ctx ptr lives in s0 for
the activation's duration.

Model: kernel-thread ctx image {entry@0} doubles as trampoline
descriptor; thread suspended at epc=0xBFC06634 (jal-boundary IRQ)
resumed via path that leaves a0-a3 = scheduler leftovers (SaveCtx/
RestoreCtx preserve only callee-saved) => inner prologue derefs
*(0x28). TCB full-reg save protects USER threads; kernel-thread
switch does not.

## tramp_ring v2 (f1b5302a)

Covers {0x1FC06634, 0x1FC066B0 SaveCtx, 0x1FC066EC RestoreCtx} +
records func + cpu->pc (block-leader target; cont_ entries expose
mid-function arrivals). RestoreCtx a0 = resumed ctx slot. Next run
names resumer + ctx identity.

## :20753 v2 capture + live post-mortem (halted, rings+RAM live)

tramp_ring v2 (11 entries): seq0-8 SaveCtx(0x1FC066B0) a0=0xAE58 const
from scheduler func_1FC06C7C sites (ra=0xBFC06E8C/6EC8/6F2C/6F4C/7170/
71C0/6FCC/706C/7124); seq9 legit tramp f170; seq10 FATAL
func=0x1FC06634 pc=0xBFC06694 (EPILOGUE arrival, not entry).
ZERO RestoreCtx entries all run — kernel resume does NOT use 0x1FC066EC.

swctx tail decode (seq797382-797406):
- Routine per-frame: op6@0x28F4 IRQ entry + 2x op2@0xBFC06694 with
  STABLE ra=0xBFC06694, s0=0x20000001, sp=0x801FFFB0, a0 cycling
  {0x28,0x801FC6D0,0x1F8001F0,0x0}. Survive via IRQ diversion.
- f3117: op7@0x801FF3E0 wild jalr (t2=*(0x28)=0x801FF3E0, only copy
  in RAM) -> excursion NOP-sled+`lb sp,imm(zero)` clobbers sp
  FB0->74->20 (does NOT touch s0) -> returns to epilogue ->
  `lw ra,52(s0=0x20000001)` unaligned 0x20000035 -> ADEL halt.
- ra=0xBFC06694 = NORMAL jalr link (coordinator disasm: jalr ra,t2
  @0x8C always links epilogue). Poison is s0, not ra.
- suspicious_s0 = s0<0x80000000 && >=0x10000 (ctx ptrs <0x10000 excl).

Halted regs: a0=0x28 a1=0x801D051C a2=0x801E17BC a3=0x16 t0=0x801FF3E0
t1=0xFFF s0=0x20000001 s1=0x801FEB28 s2=0x801BCD18 sp=fp=0x801FFFF0
ra=0xBFC06694 cop0_epc=0x8019A648 (game vsync_wait_n poll) — s1/s2
match game-thread TCB0 => poison pair lives in GAME thread ctx.

Ctx layouts (live RAM):
- 0x8D98 tramp descriptor: entry@0=0x80126178, ra@+0x34(52)=0xBFC07140,
  s0@+0x38(56)=0x8D98 self, sp@+0x28=0x801FFDA8.
- 0xAE58 SaveCtx image: ra@0=0xBFC07124, sp@4=0x801FFDA8, fp@8,
  s0@+0xC=0x8D98 — thread parked INSIDE tramp call.
- 0xBFC06694 found only at 0x801fffac(crash frame)/0x801fc670/
  0x801b8470 — all dead, no live ctx holds it post-mortem.

REFINED MODEL: epilogue `lw ra,52(s0)` trusts ctx+52 as return addr.
If a descriptor's +52 ever =0xBFC06694 (prologue ran with caller-ra=
0xBFC06694 = nested tramp re-entry via ctx.entry=0xBFC06634 self-ref,
itself produced by an epc-poisoned thread image), epilogue restores
ra=EPILOGUE -> jr ra re-enters -> 2nd pass s0=restored game-s0=
0x20000001 -> unaligned lw -> ADEL. Poison pair {ra=0xBFC06694,
s0=0x20000001} = post-epilogue leaked state in game-thread ctx.

Probes shipped: tramp_ring v2 @f1b5302a (family+cpu->pc),
swctx op2 call-site @f5732f52 (gpr10b=cpu->pc block entry).

=== SESSION 6-7 UPDATE (unified model + g10b payoff) ===

- g10b (op2 call-site = cpu->pc at check) on :20830: dominant site
  0x8018CFDC = game fn (device/cmd submit+poll class), clean s0
  handling, entered via j/b tail-chain — poison pair live at ITS
  entry => upstream.
- op9 excursion attribution CAVEAT (coordinator + verified):
  s_prev_pc updates only at psx_check_interrupts_at boundaries;
  RestoreCtx/syscall-RFE path (traps.c:~1403 cpu->pc=saved_epc +
  psx_exception_longjmp) bypasses => g10b=0x80187EE0 (prim_emit_ptr_54,
  clean port, NO guest indirect branches) is STALE last-boundary,
  not the jumper.
- UNIFIED MODEL: ONE poisoned ctx {epc=0x801FF3E0, ra-slot=
  0xBFC06694, s0-slot=0x20000001} resumed ~2/frame by kernel
  scheduler; survives via IRQ diversion at epilogue-exit check
  (OpenBIOS_full.c:93338 psx_check_interrupts_at(gpr[31]) —
  resume_pc=ctx[52]=0xBFC06694, s0 already=ctx[56]=mask =>
  EPC=epilogue + TCB s0=mask => ReturnFromException re-poisons).
  f3117 = first frame IRQ did NOT divert => epilogue ran with
  s0=0x20000001 => lw ra,52(0x20000001) unaligned => ADEL 0x20000035.
- psxsetjmp CANNOT mint ra=0xBFC06694 (always jal-link). Pair needs
  live {ra=epilogue, s0=mask} inside jalr excursion window (service
  fn installed own s0) captured by TCB-save / IRQ / module
  SaveContext @0x800028C0 (game-kernel ctx writer, NOT in
  OpenBIOS_full.c).
- Parked image @0x801FFF88-0x801FFFAC layout = ra-LAST
  {s0@0,s1@4,s2@8,gp@0xC,...,sp@0x20,ra@0x24} — NOT psxsetjmp
  format => written by game-kernel/module SaveContext. Byte-identical
  across ALL 6 wedged runs = deterministic parked ctx.
- phys 0x28 = 0x801FF3E0 on BOTH wedged AND survivor :20800;
  0x801FF3E0 contents = zeros + ptr table (0x801D05B0, 0x801D0238,
  0x801D020C, 0x801D051C, 0x801D05F8) = DATA page not code =>
  excursion-into-it is routine dormant-ctx noise on all runs.
  Coordinator: phys 0x20-0x40 = {+8:0x801FF3E0,+0xC:0xB,
  +0x14:0x1F800028 spad ptr} => kernel IRQ scratch frame / stale
  residue, possibly NOT a live descriptor.
- cost=0 double-charge fix (ea03905f) = faithful but wedge-NEUTRAL
  (:20840 wedged identically) — timing skew theory dead.
- OPEN: who writes s0=0x20000001 into parked ctx slot 0x801FFF88.
  gwatch armed :20851 (coordinator build) on 0x801FFF88+40 from
  ~f200 + desc28 poll — will name writer PC at poison transition.

=== ROOT CAUSE (session 7, coordinator + gwatch) ===
- Poison pair = cd_cmd_sequence's OWN ARGS: guest 0x8019A014-24 does
  s0=a0,s1=a1,s2=a2,s3=a3. Caller cd_read_param_set (0x80199F30)
  invokes with a0=0x20000001, a1=0x801FEB28 => {s0=0x20000001,
  s1=0x801FEB28} = "poison" is the coroutine's legit live regs,
  parked mid-body. NOT memory corruption.
- cpst_8019a00c clean_cps.map rows were RETIRED for this exact
  signature (f3117 ADEL 0x20000035 PC=ra=0xBFC06694 a0=0x28
  s0=0x20000001) but re-enabled by probe experiment => wedge =
  known bisect result recurring. Re-retired (8 rows), regen 2611
  wrappers, rebuild pending :20860 verdict.
- gwatch evidence (:20851/:20852, coordinator build): poison live
  in regs by ~f1100-1776; ALL 0x801FFF88-window + spad 0x1F8003F8
  writes = routine prologue sw / ctx-save mirrors of live regs
  (store_pc 0xBFC04978/0xBFC205FC/0xBFC057D4) — mirror-not-source.
- spad 0x1F8003F8/3FC = authoritative parked slot, written ~5x/frame
  by ctx saves; 0x801FFF88 = stack-frame mirror.
- phys 0x28 entry=0x801FF3E0 identical healthy+wedged; 0x801FF3E0 =
  stack-range addr holding zeros+ptr table = dormant excursion noise.
- REMAINING: root-cause the CPS timing divergence that forced the
  8019a00c retirement (the real fix), then mode sweep + long run.

=== RESIDUAL DIVERGENCE — defer mechanism (session 7 late) ===
- Drive-contract fix (br2_clean_call_drive_at replicating
  psx_dispatch_impl) = necessary but INSUFFICIENT: a00c re-enable
  still wedged byte-identical (:20894). Enum-state idiom body also
  wedges identically (:20894 on 2060aa49) => body semantics exonerated.
- ROOT CAUSE CANDIDATE (verified in psx_cyc.h): psx_cyc_charge with
  g_psx_cyc_bb_defer>0 batches UNCONDITIONALLY into g_psx_cyc_batch
  (no psx_next_service_cycle limit, no psx_devices_service_to_now);
  generated br2eu_func_* wraps each fn in psx_cyc_bb_defer_begin +
  flush-before-every-check => ALL device/IRQ servicing deferred to
  block boundaries. Raw CPS psx_cyc_step hits psx_advance_cycles
  mid-block when batch crosses next_service_cycle => IRQ/timer/CD
  deadlines service INSIDE the block = IRQ-inside-critical-section
  divergence. psx_check_interrupts_at flushes batch on entry anyway
  => explicit generated flush is redundant => wrapping clean CPS
  body calls in defer_begin/defer_end = identical timing, ONE-POINT
  fix in the dispatch wrapper (gen_clean_table.py / clean_try_dispatch).
- Prior PSX_CPS_DEFER=1 test wrapped the WHOLE call (wrong
  granularity); per-block defer inside body is the generated semantic.
