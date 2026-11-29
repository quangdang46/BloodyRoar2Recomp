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
