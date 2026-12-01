
## UPDATE 2 — scratchpad smoking gun + refined model (from peer :20119 live wedge)
- Live wedged :20119 (fail-fast OFF, limping f65k): CPU parked in BIOS idle func_1FC05C8C; thread_ctx_ring EMPTY (all switching guest-side); irqctx all clean same_thread.
- ctx@0x8D98 VERIFIED HEALTHY (+0=0x80126178). s0 at crash = 0x8D98 = the ctx ptr (a0 is overwritten by `or a0,a1`@0xBFC06688 before jalr — crash-dump a0=0x28 is MEANINGLESS; s0 holds real ctx).
- SCRATCHPAD 0x1F8003D0-3FC contains saved-reg image matching crash EXACTLY: s2=0x10000 s1=0xAE88 s0=0x8D98 ra=0xBFC06694 tail, and 0x1F800028 in a reg slot at ~0x1F8003D4. Guest kernel stages thread ctx saves in scratchpad.
- REFINED MODEL: SwitchThread was called with the CORRECT ctx (s0=0x8D98, +0=valid). The lw t2,0(a0)@0xBFC06670 either (a) was SKIPPED by resume-at-0xBFC06684 (check_interrupts honored on beq-taken path), leaving gpr[10]=stale, or (b) the TCB/ctx restore supplied t2=0x1F800028 from the scratchpad save frame's reg slot. Since guest save is faithful, the stale t2 = value the thread legitimately had at ITS save point — resume_pc/gpr[] PAIRING is broken: resume_pc=0xBFC06684 latched while gpr[] came from a different live point (traps.c:427-439 hazard class). pcctx_ring should show save{resume_pc=0xBFC06684} paired with gpr[10]=0x1F800028-class value.
- NEXT-WEDGE ARMING (already live on :20290 + peer :20118-21): wtrace_trans phys 0x4000-0xA000 (low kernel stack+ctx pool), 0x1D8000-0x1D9000, 0x1FF000-0x200000, 0x1F800000-0x1F801000 (scratchpad save frames!). A write of 0x1F800028 to scratchpad frame slot names the writer PC.

## UPDATE 3 — orchestrator code-read suspects (interrupts.c)
- Honor block ~L1790-1830: `resume_pc = s_last_interrupt_check_pc` saved via `psx_sched_save_context(cpu, from_tcb, resume_pc)` — pairs a LATCHED pc with LIVE gpr[].
- Latch update sites (~L1672/1703/1726): `check_pc = g_dirty_safe_resume_pc ? g_dirty_safe_resume_pc : <arg>` — the latch PREFERS the dirty-RAM interpreter's committed PC over the compiled check_pc arg. g_dirty_safe_resume_pc is set/restored around dirty pump calls (dirty_ram_interp.c:904-912,2202+,2565+). If nonzero/stale when compiled code hits the honor boundary → resume_pc from a DIFFERENT context than gpr[] → EXACTLY the poisoned-pair signature. Check whether g_dirty_safe_resume_pc can be nonzero outside dirty pump scope on the CPS/clean-C path (clean_bridge.c dispatch may set it).
- Defer path ~L2724: restores saved_gpr + sets pc=real_epc + records pending switch; honor later saves {resume_pc=latch-at-that-moment, gpr[]=then-current} — consistent ONLY if latch tracks the same thread's check PC. Nested CPS continuation resumes (cpu->pc=continuation) may call check_interrupts with a PC that isn't a real block leader → latch desync.

## pcctx_ring CAPTURE on :20431 wedge (f2218, FAIL-FAST fired, ring retained 1024 tail)

TAIL ENTRIES — t2 (gpr[10]) DEGRADES across successive exec/SwitchThread calls:
- seq ..919-924: t2=0xBFC0578C (valid BIOS code) stable
- seq 925+:     t2=0x0000FFE7 (-25 signed — smells like event/errcode, NOT a pointer)
- seq ~1030+:   t2=0x00000000
- earlier wild dispatches: t2=0x1F800028 / 0x00080000 / 0x00000001 — ALL small ints

a0 cycles per entry: 0x1F8001F0, 0x801FC6D0, 0x3, 0xA69, 0xA6A... (queue/ctx ptrs)
ALL entries: pc=0xBFC06694, ra=0xBFC06694, in_exc=0, depth=1, tcb=0x00000000

INTERPRETATION:
1. Poison is NOT a one-shot wild write — gpr[10] decays 0xBFC0578C -> 0xFFE7 -> 0 -> wild
   across successive SwitchThread resumes. Each resume loads t2 from a ctx slot that
   holds NON-CODE data (small ints = event flags / queue indices / return codes).
2. tcb=0x00000000 on every entry => these SwitchThread calls run in kernel/idle
   context with NO current TCB — matches peer's :20119 finding (CPU parked in
   BIOS func_1FC05C8C idle loop taking VBlank IRQs). The "thread" being switched
   is a KERNEL ctx, and its saved-gpr image lives in SCRATCHPAD (peer's 0x1F8003D0
   dump = the same image family).
3. Hypothesis to test: ctx struct field OFF-BY-N — the slot exec reads as gpr[10]
   actually holds a small-int field (e.g. status/flag/count) of the scratchpad
   save frame. On real HW the kernel save layout differs from what restore expects,
   OR an IRQ-nested save overwrote the frame between SwitchThread's read of
   entry(+0) and the reg-block restore.
4. NEXT PROBE: on next wedge, dump scratchpad 0x1F8002C0-0x1F800500 AND correlate
   each pcctx_ring entry's seq->cycle against wtrace_trans writes to that region —
   the writer PC that stores 0xFFE7/0x00000000 into the gpr[10] slot is the bug.
   ALSO: verify whether 'tcb' field in pcctx_ring is broken (always 0) — if the
   ring's TCB capture reads the wrong field, fix capture before trusting depth/tcb.

## WEDGE #5 on master :20290 @f3874 (post-merge binary) — LOW-MEM PAGE IS THE FRAME

get_registers at halt: a0(gpr4)=0x28, a1=0x801D1408, t0(gpr8)=0x00080000 (wild target!),
t2(gpr10)=0, s0=0x8D98, s1=0xAE88, s2=0x10000, ra=0xBFC06694, epc=0x8019A648.

dump_ram 0x00000000-0xFF: page 0x00-0x3F is a STRUCT containing every observed wild
target as fields: 0x00080000@0x0C, 0x00000001@0x18+0x24, 0x1F800028@0x34,
0x801FF3E0@0x28, 0x00000003@0x2C. Identical layout family to scratchpad 0x1F8003D0.

MODEL: exec/SwitchThread's ctx arg (a0) arrives as small int 0x28 → lw t2,0(a0)
reads THIS page → t2 = field value = wild dispatch target. The page is the
kernel thread-save/ctx frame; a0 should have been a ctx struct ptr (~0x8D98-family)
but the scheduler/queue handed a corrupt entry. Writer of the corrupt queue slot
= the bug. :20290 relaunched with wtrace_trans on 0x0000-0x0100 (NEW — previous
runs armed only >=0x4000 and MISSED this page), 0x8000-0x9000, scratchpad.
Postmortem: /tmp/wedge_20290_{regs,lowmem,ctx,a1}.json + wtrace dumps.

## exec (OpenBIOS_func_1FC06634) FULL FLOW — confirms IRQ-resume pairing bug

Entry a0 = ctx ptr. Prologue SW's s0/ra/sp/fp/gp → a0+56/52/40/44/48 (writes ctx).
lw t0,28(a0); lw t3,32(a0); beq t0,0→6C; s0=a0 (delay); beq t3,0→84;
  delay slot lw t2,0(a0)@6C-70 — t2 = ctx->entry.
Not-taken: lw t1,36(a0); sp=t3+t1; fp=sp.
0xBFC06684: lw gp,4(a0); a0=a1; jalr ra,t2 (t2 latched _t BEFORE check).
Return path 0xBFC06694: restore ra/sp/fp/gp/s0 from s0(ctx); jr ra.

WEDGE #6 (:20290 f1963, wtrace armed 0x0-0x100): ZERO low-page writes in ALL
431315 entries => exec's prologue sw's NEVER hit low mem => a0 was VALID at entry
and became 0x28 LATER — i.e. during an IRQ honored between entry and 0xBFC06684,
resume_pc=0xBFC06684 came back with a gpr[] image where a0=0x28, t2=0x00080000.
The lw's at 84 (gp,4(a0)→reads lowmem 0x2C=3) and jalr t2 then dispatch wild.
Low page = READ-ONLY victim (static since boot, wtrace confirms no writes).
Scratchpad writes in tail = 0 too — the poisoned image is NOT freshly written;
it's a STALE frame (matches peer's 0x1F8003D0 static image).

DISCRIMINATOR for azc's ring: need entries showing IRQ honor inside
0xBFC06634-0xBFC0668C window with resume_pc=0xBFC06684 AND the restored gpr[]
source (which save slot/frame). pcctx_ring op codes + tcb field should show it.
Also: check whether the IRQ path restores gpr[] from SCRATCHPAD save frame
(0x1F8003D0 family) vs TCB ctx — if scratchpad, find who stages that frame.

## ROOT-CAUSE CANDIDATE (code-level, interrupts.c + dirty_ram_interp.c)

Chain:
1. dirty_ram_pump_boundary (dirty_ram_interp.c:903-913): sets
   g_dirty_safe_resume_pc=committed_pc + g_cosim_dirty_pump_site=site, calls
   psx_check_interrupts, restores BOTH after. If psx_check_interrupts longjmps
   out (deferred-switch honor -> longjmp(g_scheduler_jmpbuf,1) at interrupts.c:1829,
   or RFE escape), the restores at :912-913 are SKIPPED => g_dirty_safe_resume_pc
   stays STALE indefinitely.
2. Every compiled psx_check_interrupts_at afterwards latches
   s_last_interrupt_check_pc = g_dirty_safe_resume_pc (PREFERRED over
   s_compiled_interrupt_resume_pc=arg) at interrupts.c:1670/1701/1724 =>
   permanently wrong resume PC.
3. Deferred-switch honor (interrupts.c:1790-1829): resume_pc =
   s_last_interrupt_check_pc (STALE); psx_sched_save_context(cpu, from_tcb,
   resume_pc) stores LIVE gpr[] under the wrong PC => inconsistent
   resume_pc/gpr[] pair in the TCB ctx.
4. On resume: gpr[] (idle-kernel working regs = small ints like a0=0x28,
   t2=0x00080000) restored + pc=resume_pc=0xBFC06684 => exec's lw gp,4(a0) +
   jalr t2 consume them => wild dispatch. Matches ALL evidence.

FIX DIRECTION (faithful): g_dirty_safe_resume_pc must not outlive its pump.
Options: (a) clear it on every scheduler-escape/RFE longjmp path; (b) gate the
check_pc preference on g_cosim_dirty_pump_site!=0; (c) setjmp in pump boundary.
Confirm with pcctx_ring: honor entries where resume_pc != actual check site.
