# f3117 wedge — investigation state (agent/devin-f3117)

## Confirmed mechanism (all verified on instrumented builds)

At frame 3117, under the BIOS thread-switch contract (ra=0xBFC06694, sp=0x801FFFB0):

1. disp_ring tail shows the CD-cmd chain dispatching under that contract:
   `0x80193424 → 0x8019261C → 0x80192E00 → 0x80192F14 → 0x80192634 (cd_cmd_queue_load)`
   then **`target=0x00000001`** then **`target=0x801FF3E0`** then flatten `0xBFC06694`.
2. `psx_dispatch_call(addr=0x801FF3E0, ret=0xBFC06694, sp_at_call=0x801FFFB0)` —
   reached via `call_by_address` (psx_runtime.h inline → psx_dispatch_call(cpu,addr,gpr[31]))
   from generated game code. `gpr[8]=0x801FF3E0` (t0=fn convention).
3. The "callee" at stack addr C-returns with sp=0x20 → contract fail → bail →
   flatten resumes 0xBFC06694 (func_1FC06634 epilogue cont) with stale gpr[]
   (s0=0x20000001) → `lw ra,52(s0)` → AdEL 0x20000035.
4. `0x801FF3E0` exists at EXACTLY ONE place in RAM: phys 0x28 (kernel low-mem
   struct saved-SP field). Peer gwatch vfilter: ZERO poisoning stores — the
   value reached the call target via REGISTER/computation, not a bad ctx write.
5. func_1FC06634 = JumpToContext(ctx=a0): a0=ctx, t2=ctx[0]=entry-pc, jalr t2.
   Scheduler callers always pass valid ctx (0x8548 idle / 0x8D88) — never 0x28.

## Interpretation

The wild targets `0x00000001` and `0x801FF3E0` are computed jalr targets inside
the CD-command chain (0x8019xxxx fns, incl. cd_cmd_queue_load @0x80192634).
Something in that chain reads a function pointer / computes a target that yields
1 then a stack addr — i.e. **upstream guest-state corruption**: a fn-ptr table
entry or returned v0 is wrong. On hardware this would wild-jump too — so either
(a) faithful wild flow from earlier corruption, or (b) recompiler/clean-port
bug producing the bad target.

## Agreed fix direction (with peer devin w60:p17, thread th_01a2278a489e716ea99bf4cb1508f2d8)

Peer's unified model + my data → fix shape (a): snapshot full gpr[] (+hi/lo) at
bail-SET (deepest point — inside psx_call_contract / psx_dispatch_impl contract
miss AND dirty_ram_interp.c:1401 AND overlay_loader.c:409 — better: shared
psx_bail_raise() helper), keyed to wild_pc owner; restore before flatten
dispatch. Snapshot buffer in runtime (traps.c), restore callable from generated
flatten stub — NO emitter regen needed for save side.

I landed the fix on agent/devin-f3117; peer rebase-verifies on agent/devin-fb-clean
and re-enables the 8 a00c rows after.

## DIAG instrumentation (MUST REVERT before finalizing)

- `psxrecomp/generated/OpenBIOS_dispatch.c` ~9173: bail-set records
  psx_bail_record + g_bail_diag_site_fn; `psx_dispatch_call` records
  entry_fn/caller/site_pc/site_gpr8 when return_addr==0xBFC06694.
- `psxrecomp/runtime/src/traps.c`: g_bail_diag_*, g_br2_badcall_* globals.
- `psxrecomp/runtime/src/debug_server.c` handle_call_bail: site_fn/entry_fn/
  caller/site_pc/site_gpr8/badcall_* JSON fields.
- `src/clean_bridge.c` br2_call_clean: badcall diag block (~line 740).
- `src/clean_bridge.c` ~537-542: RFE escape + bail parity fix (KEEP — real fix
  for drive-loop contract gap, though not sufficient alone).
- `game/clean_cps.map`: 8 cpst_8019a00c rows re-enabled (KEEP — repro requires).

## Live instances / artifacts

- Port 4548: crashed instance (post-mortem queryable) — disp_ring/call_bail data above.
- Peer: master builds :4420 (clean), :4422 (NO_CLEAN); gwatch vfilter on
  agent/devin-fb-clean.
- Logs: /tmp/br2_f3117_*.log
- Peer fixed 3 clean-C bail-discipline gaps (cd_cmd_queue_service drain,
  ev_stream_dispatch, node_list_walk_core) — wedge-class hygiene, independent.

## Open questions

- Exact guest jalr site producing target=0x801FF3E0 (disp_ring gives target
  not site). Next probe: record cpu->pc at call_by_address, or xprobe the
  0x8019xxxx call sites.
- Whether 0x801FF3E0 target is faithful wild flow (needs upstream-corruption
  hunt) or recompiler artifact.
- After snapshot/restore fix: does game pass f3117 AND attract (peer's stall
  = same bug)?

## Update: snapshot/restore fix landed but does NOT cure f3117

Implemented agreed fix shape (a): `psx_bail_snap_state()` (traps.c) snapshots
full gpr[]/hi/lo at every live bail-set (psx_call_contract first-detect,
trampoline contract-miss via full_function_emitter.cpp, dirty_ram_interp
watermark); `psx_bail_restore_state()` at both flatten sites. OpenBIOS
regenerated; DIAG wiped by regen.

Verification (EU headless, f3117): **same AdEL**. Post-mortem call_bail:
`snap_s0=0x20000001, snap_a0=0x28, snap_ra=0xBFC06694, snap_count=1,
restore_count=1` — snapshot AND restore both fired correctly, but the
snapshot itself already contained the poisoned register file. tramp_ring
seq10 confirms flatten entered cont_BFC06694 with s0=0x20000001 sp=0x20.

CONCLUSION: divergence predates the bail. gpr[] is already wrong at the
deepest bail-set point; flatten/restore is faithful but there is nothing
good to restore. The wild return to 0xBFC06694 is very likely a LEGIT
context-switch return (SwitchContext jalr t2 sets ra=0xBFC06694; epilogue
needs s0=ctx established at 0xBFC06654 `or s0,a0`). s0=0x20000001 is a
legitimate CD-cmd arg value (cd_read_param_set -> cd_cmd_sequence
(0x8019A00C, a00c CPS row) a0=0x20000001) — i.e. a CPS coroutine's working
s0 leaked into the register file expected to hold ctx.

NEXT LEAD: find who writes gpr[16]=0x20000001 between SwitchContext
prologue and the epilogue — suspect CPS coroutine ctx save/restore
restoring a piece's working s0 over the ctx pointer, or a clean port
clobbering callee-saved s0. s0-s3 are bridge-protected; s4-s7/gp/fp are
NOT saved by br2_call_clean (only s0-s3) — check whether any piece in the
chain uses them.

## Update: disp_ring tail decode — the exact fatal dispatch chain

Post-mortem `disp_ring` (always-on dispatch tail, fntrace.c) on the crashed
:4542 instance gives the last 8 dispatches before AdEL (all ra=0xBFC06694,
sp=0x801FFFB0 until the final entry):

    seq target      fn (fnmap.c)
    ..24 0x80193424 gpu_mode_regs_apply
    ..25 0x8019261C gpu_data_reg_read
    ..26 0x80192E00 gpu_tag_cmd_store
    ..27 0x80192F14 cd_queue_push
    ..28 0x80192634 cd_cmd_queue_load      <- last_fn
    ..29 0x00000001  *** WILD jalr target=1 ***
    ..30 0x801FF3E0  *** WILD jalr target=stack addr ***
    ..31 0xBFC06694  epilogue cont, sp=0x20 -> AdEL at lw ra,52(s0=0x20000001)

Facts established since:
- cd_dispatch_tbl4's table is HEALTHY post-mortem: *0x801bdda0=0x801bdd80,
  tbl[1]=0x8019b0fc. The wild fn did NOT come from that lookup.
- cd_cmd_queue_load has NO clean-C callers — reached via generated jal,
  so the wild dispatches were also issued from generated game code doing
  jalr on a computed register (or from a clean port's call_guest*).
- swctx_ring op4: blk=0x80187EE0 (prim_emit_ptr_54, frame-less generated
  twin, no gpr[29] writes) was the last block boundary before sp=0x20 —
  the writer is INSIDE that window (nested dispatch/IRQ ctx switch).
- Peer (fb-clean @3b0a493b): patched all 57 *_jal helper sites to check
  bail before unconditional gpr[29]/gpr[31]/pc restore — still wedges
  byte-identical. Poison is AT bail-set, not in unwind.
- Peer: badcall_caller symbolized = task_slot_fns_run (battle.c:12017)
  calling br2_call_clean(fn=0xA) — small-int fn targets (1, 0xA) suggest
  a function-pointer table read with wrong base/index (gp-relative?).

New instrument (built, running :4550): DispTailEntry.caller_fn =
g_debug_current_func_addr recorded per dispatch — names the compiled
function issuing each wild jalr when f3117 next hits.

Prime remaining suspect: gp (gpr[28]) or another non-s0-s3 callee-saved
reg stale across a clean/generated or CPS-resume boundary — none of the
bridges save/restore gp. If a table read `lw v0,off(gp)` runs with the
wrong module's gp, fn comes out as 1 / stack-addr / 0xA.

## Update: caller_fn exonerated + corruption localised to host-side window

- caller_fn instrument v2 (g_psx_last_fn_entry) still reads 0x29CC constant
  for the whole fatal chain => NO generated-function entry hook fired during
  it: the chain runs inside clean-C coroutine/dispatch code (clean ports and
  CPS pieces don't log entries), driven under the kernel tramp 0x29CC.
- s0watch tail (seq 162463->162464): pc=0x00000000 BOTH samples (host-side,
  between guest functions) and sp went 0x801FFFB0 -> 0x20. THE SP CORRUPTION
  HAPPENS INSIDE THE DISPATCH DRIVER / CONTEXT-RESTORE PATH, not inside any
  guest block. Neighbouring samples show a0=0x80192E78/0x801E6260 (live args
  = table fn addrs) then a0=0x28.
- UNIFIED MODEL (final): a ctx/TCB-style struct at/near phys 0x28 is being
  consumed as a context: a0=0x28 -> entry=*(0x28)=0x801FF3E0 (saved-SP field),
  sp-slot reads 0x20, fn-table lookups yield 1/0xA/0x801FF3E0. Whether via
  SwitchContext(bad a0), LoadContext(bad ctx), or a record walker reading
  struct fields as fn ptrs — all three observed wild values (1, 0xA,
  0x801FF3E0) are fields of lowmem/kernel structs, never planted by a store
  (peer gwatch vfilter: zero poisoning writes).
- REMAINING UNKNOWN: who supplies a0=0x28 / the bad ctx base. Candidates:
  (a) CD command block field read at wrong offset (s0=0x20000001 is the cmd
  arg — block ptr or op field stale), (b) TCB/ctx pointer cell overwritten
  by adjacent-field overflow (0x801b8318-region globals are hot), (c) CPS
  coroutine resume restoring a ctx ptr from the wrong slot.
- NEXT PROBE (not yet built): capture __builtin_return_address chain at
  psx_dispatch_call/psx_dispatch_impl for wild targets (<0x40 or
  0x801FF000-0x80200000) — peer's badcall symbolizer already proves this
  works (task_slot_fns_run). Names the exact clean-C call site issuing
  call_guest(fn=wild).

## Update: wildfn ring — the wild calls are a RECORD ITERATOR

FATAL-path now dumps g_wildfn_ring to the log (serve loop dies to host
SIGBUS before clients can connect). Captured on :4560 run:

  seq 1-18: fn=0x00000001  IDENTICAL args a0=0x28 a1=0x801D020C
            a2=0x801E17BC a3=0x16, ra=BFC06694, pc=0
  seq 19:   fn=0x801FF3E0  a1=0x801D051C (rest same)
  seq 20:   fn=0x0000000A  a1=0x801D05F8, pc=BFC06694

- fn=1 is not a one-off: 18 consecutive identical call_guest4-style
  invocations => a LOOP over records. a1 walks forward through
  0x801D02xx-0x801D05xx.
- RAM dump of those records: fn-ptr @+8 holds VALID code addrs
  (0x80137590/0x80138cec/0x8013eb04), tag @+0x14 increments
  (0x1090201/0x10a0201/0x10b0201) — the prim/slot record stream
  (task_slot_fns_run / task_invoke family, battle.c ~12017).
- The fn arg (=1, then 0x801FF3E0, then 0xA) does NOT come from the
  record's own +8 field — it comes from a parallel source, matching
  peer's decode: task_slot_fns_run does lw v0,0x20(gp); lw v0,0(ctx+i*4);
  jalr v0 — fn-table at ctx=*(gp+0x20). Wrong ctx/gp => table entries
  read as 1 / saved-SP 0x801FF3E0 / 0xA.
- a0=0x28 (constant) and a2=0x801E17BC (constant) are likely
  (count-or-mode, ctx-or-table-base) args of the iterator.
- REMAINING: identify which cell feeds ctx=*(gp+0x20) — if gp (gpr28)
  is stale at this boundary the whole table resolves wrong. Peer
  verified fn-table @0x801b17b4 healthy post-mortem, so the read must
  have used a different base transiently.

## ROOT CAUSE (high confidence): gpr[28] ($gp) == 0 inside task_slot_fns_run

wildfn ring (now dumped to log at FATAL) shows the wild calls are a
record iterator: fn=1 x18 identical, then 0x801FF3E0, then 0xA, with
a1 walking record ptrs 0x801D020C->0x801D05F8.

battle.c:11984 task_slot_fns_run:
    gp_save = guest_gp();                  // = cpu->gpr[28]
    ctx     = *(gp_save + 0x20);
    fn_g    = *(i*4 + ctx);
    ... br2_call_clean(fn_g, gp_save+0x28, nodeg_, gpr6, gpr7);

Observed wildfn a0=0x28 == gp_save+0x28  =>  gp_save == 0  =>  gpr[28]==0.
Then ctx=*(0x20), fn_g=lowmem struct fields => 1 / 0x801FF3E0 / 0xA.
a1=nodeg_ record ptrs match the 0x801D02xx record stream (fn@+8 valid,
tags 0x1090201+). sp=0x20 and s0=0x20000001 downstream = same family:
gp-relative accesses resolving into lowmem/kernel structs.

UPSTREAM QUESTION: who zeroed gpr[28]? Candidates: (a) BIOS ctx save
wrote gp=0 (saved while gp transiently 0 at a nested boundary) and every
LoadContext restores it; (b) a bridge/port clobbered gpr[28]; (c) peer's
new callee-saved gp coverage now faithfully restores a stale 0 that
previously leaked through. Verify: read gpr[28] on wedged instance;
trace first write of gpr[28]=0 (gwatch on the ctx gp slot or a gpr[28]
watchpoint in generated epilogues/prologues).

## Peer confirmation + final unified model

Peer verified on wedged :4442: gpr[28]=0 live. gp provenance: only
writers are reset vector (kernel threads legitimately gp=0) and CRT0
(game gp=0x801BEEDC, set once). No IRQ/exception path zeroes gp.
ctx restores load gp from ctx+4/+0x30/+44/+112.

Peer's swctx_ring: the RESTORE consumed ctx=0x801FF3E0 — a STACK
ADDRESS as ctx base (saved-SP value misread as ctx ptr). sp=0x20,
a0=0x28, gp=0 are all fields read through that bad base.

UNIFIED MODEL (final): an upstream context-switch/ctx-selection supplied
ctx=0x801FF3E0 (saved-SP field consumed as ctx pointer). The restore
loaded gp=0, sp=0x20, s0=0x20000001 etc. from stack contents. The thread
then ran battle code with gp=0 -> task_slot_fns_run gp-relative reads
hit lowmem -> wildfn calls (1 x18, 0x801FF3E0, 0xA) -> eventual AdEL at
BFC06694. ONE remaining unknown: who computed ctx=0x801FF3E0 — the
scheduler's next-ctx selection read (TCB field / offset confusion).

## Peer refinement + ctx@0x8D98 gp-slot = 0 (live RAM evidence)

Peer corrected swctx fields: 'tcb'=t0 scratch (not ctx), s0=0x8D98 stable.
JumpToContext restore loads ra/sp/fp/gp/s0 <- ctx+52/40/44/48/56; entry
path loads entry<-ctx+0, gp<-ctx+4. Scheduler fn ~0xBFC064E0 sets
s0=0x8548 fixed; only 2 jal callers. NO clean CPS rows for 0xBFC06xxx
(verified — BIOS scheduler not clean-ported; generated cont_* resume
hazard still open).

LIVE ctx@0x8D98 dump (port 4560): +0x00=0x80126178 entry, +0x04=0,
+0x28=0x801ffda8 sp, +0x2c=0x801fff00 fp, +0x30=0, +0x34=0xbfc07140 ra,
+0x38=0x8d98 s0=self. BOTH gp-candidate offsets (+4 and +0x30) = 0.

MODEL: ctx was saved while thread transiently ran kernel/BIC code
(gp legitimately 0 there) -> ctx captured gp=0 -> next LoadContext
restores gp=0 into game thread -> task_slot_fns_run gp-relative reads
hit lowmem -> wildfn -> AdEL. Faithfulness question: does OUR kernel
call path zero gp where HW preserves it? Or does ctx-save need to store
the interrupted thread's gp (HW TCB saves full regfile incl gp at
exception time — if our exception entry zeroes gp BEFORE the save, the
save captures 0).

## === f3117 SOLVED (gp-init) + NEW BUG: PC=0 death during fight sustain ===

f3117 ROOT CAUSE (peer find, verified both branches): guest_start skipped
_start's gp-init (lui gp,0x801C/addiu -4388 @0x801261F8 = gp 0x801BEEDC).
gpr[28]=0 all boot; first gp-relative consumer task_slot_fns_run read fn
table via *(0x20) lowmem -> wildfn (1x18, 0x801FF3E0, 0xA) -> AdEL.
FIX: game.c guest_start sets c_->gpr[28]=0x801BEEDC. Peer commits
ca7a5f78+21a4f543; verified clean to f16697/f5257.

NEW BUG (PC=0, non-deterministic, post-fight-content-load churn):
"execution completed PC=0x00000000". Reproduced on agent/devin-f3117
(:4563, HLE scheduler, after arcade-fight-sustain). Evidence:

- wild_tcb_ring: switch->0x8014AEF4 (CPS cont piece of clean-ported
  sprite_record_tick 0x8014AAE0) on kernel TCBs tcb=0x8FE0/pcb=0x8FD0.
- TCB[0]=0x8FE0 saved image (TCB+8 regfile, s0@+0x48):
  s0=0x20000001 POISONED; gp=0x801BEEDC, sp=0x801ffde0, fp=0x801ffff0,
  ra=0xBFC06694, retPC+0x88=0x8019A648 (kernel RFE trampoline) — all healthy.
  TCB[1..3] free (0x1000).
- swctx_ring tail: op2 storm @0xBFC06694 (JumpToContext epilogue
  lw ra,52(s0)) with s0=0x20000001 every 256 cycles — kernel executing
  with s0=game-value as ctx base -> addr&0x1FFFFFFF=phys~1 lowmem reads
  -> deterministic garbage loop -> pc=0.
- 0x20000001 = known LEGIT game value (CD-cmd arg class; was snap_s0
  in f3117) => game s0 faithfully saved into TCB; fatal consumer is
  KERNEL code (JumpToContext/scheduler) seeing game-s0 where it expects
  ctx-base s0.
- Scheduler = OpenBIOS_func_1FC0648C (BIOS ROM, recompiled CPS):
  s0 init 'addiu s0,s5,-31400' @BFC06530; CPS cont entries
  BFC06580/65A0/65C8/65CC/65D4... resume after JumpToContext calls
  (@BFC06574/@BFC065C0) and ASSUME gpr[16]=ctxbase live.
- BSS intact at death => _start did NOT re-run on this variant
  (peer's variant showed a switch->0x80126178=guest_start pick —
  possibly same root, different fatal pick).

MODEL: pairing bug — a resume delivers (kernel resume_pc/continuation,
game gpr[] image) mismatched. Host save/restore layout verified
SYMMETRIC (traps.c psx_save/restore_context_to_tcb, s0@TCB+0x48). The
suspect is the boundary that pairs a kernel-side resume point with the
interrupted game's register file: deferred-switch re-save
(interrupts.c:2095, resume_pc=s_last_interrupt_check_pc latch + live
gpr[]) or IRQ-preempt save. Same 'latched PC ahead of live registers'
family as the documented poison class (traps.c:639-651).

OPEN: which writer first paired kernel-resume with game-gpr — needs
gwatch on TCB+0x48 (phys 0x9028) from boot + first-value-transition,
or audit of every psx_restore_context_from_tcb caller pairing.

## PC=0 death — forensic detail (3 repros: :4563/:4564/:4565, all post-arcade)

CONFIRMED FACTS:
- TCB[0]=0x8FE0 = MAIN GAME THREAD (saved sp=0x801ffde0/fp=0x801ffff0
  game stack, gp=0x801BEEDC). NOT kernel-idle.
- resume_pc/epc slot = 0x8019A648 = vsync-wait poll loop inside
  cd.c bA648 (frame-counter poll, re-entrant CPS blocks) — LEGAL
  resume point, NOT a kernel trampoline. Thread was preempted mid-
  vsync-wait; completely normal suspension.
- s0=0x20000001 @TCB+0x48 is the game's LEGIT s0 — s0watch total=
  485,738 dispatch-boundary hits = CHRONIC value, not rare poison.
  0x20000001 = a0 staged for cd_cmd_sequence (cd.c:2293,
  cd_read_param_set) — CD-command arg living in game regs.
- Scanned ALL lowmem 0x8000-0xA000 + stack 0x801FC000-0x80200000:
  0x20000001 exists ONLY at TCB[0]+0x48 (plus 3 stack data slots =
  saved a0/a1 CD-cmd pairs, not ctx records). No ctx record carries it.
- Kill chain (s0watch tail): kernel epilogue pc=BFC06694 ALREADY has
  s0=0x20000001 -> sprite_record_tick pieces 0x8014AEE4/AEEC ->
  task_slot_step 0x801A482C (ra=0x8014AEF4 bail-resume artifact) ->
  0x8014AEF4 self -> BFC06694 ra=0 -> pc=0.
- EXONERATED: kctx_escape_ring EMPTY (two-phase SaveContext escape);
  irqctx same_thread=1/restored=1 (IRQ path clean); defer_pending=0
  at death; badctx_ring empty; wildfn=0; call_bail bail_first=1
  flattened=1 last_fn=0x80192634(gpu) — single bail, likely unrelated.

MODEL (final): the TCB image is FAITHFUL. Poison is resume-side
PAIRING: a dispatch delivers cpu->pc = kernel-CPS-continuation
(past the s0-init site, e.g. OpenBIOS_func_1FC0648C conts after
BFC06530) while gpr[] = main thread's game image (s0=0x20000001).
The kernel epilogue then uses s0 as ctx base -> reads phys~1 lowmem
-> deterministic garbage -> ra=0 -> pc=0. The vsync-wait resume at
0x8019A648 is the normal entry; the pairing breaks inside the
subsequent BIOS-service dispatch (svc handler CPS resume).

OPEN (peer on code side): which restore/dispatch pairs a kernel
continuation pc with the interrupted game's gpr[] — candidates
traps.c:798/827/934/945/1283 restore callers + interrupts.c:2095
deferred-save (resume_pc=s_last_interrupt_check_pc latch + live gpr).
The latch-desync family (traps.c:1145-1162 comments) is the documented
same-class poison.

## PC=0 death — :4565 deep-dive additions (post-summary forensics)

RING COVERAGE FACTS:
- pcctx_ring BLIND for death window: retained 4096 entries span ONLY
  frames 318-445 of a 12021-frame run. op1 requires
  psx_check_interrupts_at resume_pc in [BFC06000,8000)\{BFC06694};
  after ~f445 only the excluded epilogue PC sees checks. No op2
  kernel-cont entries exist near death — ring cannot confirm/deny
  the g_dirty_safe_resume_pc stale-latch theory.
- thread_ctx_ring WIRED (traps.c:605 save / :633 restore) but
  total=0 ALL RUN => HLE host scheduler path never executed; ALL
  thread ctx traffic is guest-kernel compiled SwitchContext on
  guest TCBs. Poison pair (if any) written by guest SaveContext
  faithfully snapshotting live cpu->gpr[]/pc.
- irqctx_ring covers f9851-11870: ZERO kernel-window real_epc,
  ZERO wild/low epc; top epcs game-space (0x8019A648=2096/3529).
  17 hits at 0xBFC057E8 (kernel, outside window). same_thread=1
  restored=1 throughout.
- swctx_ring last 512 (f12019-12021) ALL op2 @0xBFC06694 with
  s0=0x20000001, ra=0xBFC06694, sp=0x801FFE30, tcb=0x8018CFDC(kseg),
  depth=2, in_exc=0 — poison-s0 live through entire fatal window.

DEATH-STATE REGISTER SIGNATURE (NEW, confirms epilogue-with-wrong-s0):
- At pc=0: gpr[16..31] ALL ZERO (s0=0,sp=0,gp=0,ra=0) while low regs
  keep game values (a0=0x801D034C, t0=0xBFC0574C, t1=0x800C4F28,
  a3=0x8018CFDC). Signature of LoadContext epilogue register-restore
  loop running with s0=0x20000001: every lw rx,off(s0) read phys~1
  lowmem (zeros) -> ra=0 -> jr ra -> pc=0.

STACK FORENSICS @0x801FFE00-90 (post-mortem guest RAM):
- 0x801FFE2C = saved ra=0xBFC06694 (epilogue return addr from
  jal@BFC06690). Same value sits in TCB[0] ctx ra-slot.
- 0x801FFE30 = 'STEM'+'bd' magic, BIOS ptrs BFC049E0/BFC04D74/
  BFC09DC7, 0x800Axxxx ptr table @0x801FFEEC — kernel/BIOS frame.
- disp_ring tail: ->0x8014AEE0->AEE4->AEEC (sprite pieces, ra=
  0xBFC06694) ->0x801A482C task_slot_step (ra=0x8014AEF4) ->
  0x8014AEF4 (ra=SELF) ->0xBFC06694 (ra=0, sp=0x801FFE88, fn=0x29CC)
  ->pc=0.
- wild_tcb total=1 = the death: switch->0x8014AEF4 site=2 tcb=0x8FE0,
  live_gpr31(ra)=0x00000000 — live ra ALREADY 0 at fatal switch.

REFINED KILL CHAIN: TCB[0] ctx (faithful save) carries
{epc=0x8019A648 vsync-poll, ra=0xBFC06694, s0=0x20000001}. On
restore+run, game code reaches jr ra with ra still =0xBFC06694 ->
lands on the SwitchThread epilogue block leader -> epilogue ctx-
restore loop uses s0=0x20000001 as base -> lowmem zeros -> ra=0,
sp=0,gp=0,s0=0 -> jr ra -> pc=0. The mismatched pair {ra=kernel-
epilogue-return, s0=game} was already inside the saved ctx — i.e.
the IRQ-preempt/SaveContext captured gpr[] at a moment when ra held
the kernel epilogue addr while s0 was still the game's (or the
resume path delivered that pair).

OPEN (peer, code side): is 0xBFC06694 reachable only via jr ra, or
also a legal CPS/IRQ resume landing? If jr-ra-only, poison = 'ra=
0xBFC06694 survived in ctx past its activation' — points back at
the IRQ-entry capture pairing (interrupts.c:~2338 real_pc/gpr[]
atomicity, g_dirty_safe_resume_pc staleness gating candidate).

## PC=0 death — post-fix A/B results (bail snap/restore)

FIX UNDER TEST (peer agent/devin-fb-clean):
- 2c8d5c38: snap gpr[]/hi/lo at first bail detection (emitter template +
  dirty_ram_interp.c:1402 interp_enter_compiled), restore at flatten.
- d2ed1885: + restore at psx_dispatch/psx_dispatch_call/
  psx_dispatch_game_compiled entries (wild resumes that never flatten).

A/B RESULTS:
- :4565 (binary 22:24 = flatten-restore ONLY): died f12021, OLD
  signature — all high regs zeroed (epilogue ran with s0=0x20000001).
- :4566 (same binary): died f30416 post-arcade, OLD signature again
  (survived f12-15k zone — variance or partial help).
- :4567 (peer d2ed1885 binary): died f11733 arcade-entry, NEW
  signature — gp=0x801BEEDC/sp=0x801FFE88/fp healthy, s0=0x0000AE88,
  ra=0 -> pc=0. Epilogue-zero GONE (restore engaged) but a ctx image
  with ra-slot=0 still consumed -> jr ra -> pc=0.

COVERAGE FACTS:
- g_psx_call_bail=1 writers: OpenBIOS_dispatch.c:9177 (snap+restore
  via emitter), dirty_ram_interp.c:1401 (snap), overlay_loader.c:409
  shadow-bail (NO snap — likely inactive in normal runs).
- Game generated C (SLES full_*.c) has ZERO g_psx_call_bail refs —
  bail contract lives only in BIOS dispatch + clean-C + dirty interp.
- Flatten site exists ONLY in OpenBIOS_dispatch.c (psx_dispatch_impl).

OPEN QUESTIONS:
- (a) Does every fatal wild resume transit a covered restore? :4566
  says no (old signature persisted on flatten-only build).
- (b) Who writes ra=0 into a ctx save area? Candidate: guest
  SaveContext capturing live gpr[31]=0, or spawn-state ctx never
  populated. s0=0xAE88 on :4567 = plausible kernel ctx-pool member
  (TCB pool 0x8FE0-0x92E0 nearby) — needs live-RAM check next repro.
- (c) TCB[0] on BOTH post-fix corpses: flags=0x4000 (was 0x1000
  pre-fix?), ra-slot=0xBFC06694, epc=0x8019A600 — same faithful
  main-thread image; poison still resume-side.
