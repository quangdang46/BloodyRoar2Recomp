# Peer forensics update (fold into your audit)

The scratchpad frame at 0x1F8003C0-0x1F8003FC is NOT a kernel ctx — it is the
GAME's GTE task-runner scratch save, reproduced by clean port
FUN_8018b100/prim_xform3_task_run (game/bind.c ~L1790-1900). Layout match:
[3E0-3FC]=caller s0-s6+ra via br2_st32, [3C0-3DC]=live t4-t8 + GTE MAC1-3.
Dump: 3FC=0xBFC06694(ra), 3F8=0x8D98, 3F4=0xAE88, 3D4=0x1F800028(=MAC1 slot!),
3D0=0x801B1FE0(=t5 slot). So the trampoline consumed a ctx pointer INTO the
game's GTE scratch area (0x1F8003xx), +4 read field[1]=MAC1=0x1F800028.
Deterministic: versus stage-load runs prim_xform3_task_run every entry.

AUDIT: whether BIOS exception/ctx-save aliases scratchpad 0x1F8003C0+ (game
GTE scratch) — aliasing between guest scratch use and kernel ctx area is the
faithful-fix class. traps.c psx_save_context_to_tcb layout: save=tcb+8,
resume_pc@+128 -> k0 slot. Evidence: /tmp/wedge_19946_scratchpad_full.json,
/tmp/wedge_19946_scratch_ctx.json.

## UPDATE 2 — SwitchThread decode + bidirectional aliasing

func_1FC06634 = OpenBIOS SwitchThread: saves s0/ra/sp/fp/gp into ctx(+56/+52/+40/+44/+48), loads t0=ctx[7]@+28, t3=ctx[8]@+32, gp=ctx[1]@+4, sp=t3+ctx[9]@+36, lw t2=ctx[0], jalr (ra=0xBFC06694 restore path). a0=ctx+4 → 'entry'=ctx[1]=GP field.

On :19946, ra@0x1F8003FC=0xBFC06694 proves the frame was written WHILE gpr[31] held the trampoline's jalr link — i.e. prim_xform3_task_run WAS the dispatched thread entry, and it faithfully reproduced guest scratchpad saves INTO the same 0x1F8003C0-3FC window the BIOS ctx uses. Bidirectional aliasing confirmed: game GTE scratch occupies the BIOS active-ctx window.

KEY AUDIT: where does OpenBIOS allocate the ACTIVE ctx? If scratchpad 0x1F8003C0+, then the game's br2_st32 scratch reproduction is guest-faithful and the bug is BIOS-side ctx PLACEMENT vs real hardware (check psx_bios_disasm.txt kernel memory map / PSX-SPX: does the real kernel keep current ctx in scratchpad or RAM?). If real HW puts ctx elsewhere, our BIOS/runtime is misplacing it.

## UPDATE 3 — ctx source narrowed

Both jal sites in func_1FC0648C use a0=s0=0x8558 (fixed low-mem kernel ctx, s5=0x10000-31400) — NOT scratchpad. Bad a0 (~0x1F8003D4) came via func_1FC06C54 syscall-wrapper path (ctx from arg) or a service-table lookup returning a scratchpad pointer. Game legitimately uses 0x1F8003C0 as GTE param/scratch — if a service/TCB table entry holds a scratchpad pointer where a ctx pointer is expected, dispatch reads game scratch as ctx. NEXT AUDIT: func_1FC06C54 caller chain (func_1FC06C7C <- func_1FC07390) + what table supplies the ctx arg — poison is a scratchpad POINTER in a ctx slot, not scratch data corruption.

## UPDATE 4 — REVISED MODEL: wild write into fixed kernel ctx

Live read on healthy :19948: func_1FC06C54 ctx arg = FIXED low-mem 0x8D98
(0x10000-29288; matches crash-reg s0=0x8D98). ctx[0]=0x80126178 valid entry.
On wedge, ctx[0]@(0x8D98) was OVERWRITTEN with 0x1F800028 — a wild write into
the kernel ctx slot, NOT pointer arithmetic. 0x1F800028 is a legit game
scratchpad/fighter-ctrl pointer (0x1F8000E8/1F0 family). NEXT: wtrace_all
filtered 0x8D90-0x8DB0 (main RAM — traceable unlike scratchpad) names writer PC.

## UPDATE 5 — wild-write DEAD; surviving model: ctx POINTER into game scratch

Wedge :19949 full dumps killed two models: (1) ctx[0]@0x8D98 on wedged = 0x80126178 IDENTICAL to healthy — slot never corrupted (wtrace_all 0x8D90-0x8DB0: zero writes ever). (2) scratchpad stores bypass trace hook even for armed ranges (structural blind spot). SURVIVING: the dispatch ctx POINTER itself = scratchpad 0x1F8003D0-ish; entry reads game GTE scratch ([0]=0x801B1C30 at some wedges, [1]=0x1F800028 at +4 at others — explains BOTH deterministic values). All known dispatch paths use fixed low-mem ctx (0x8558/0x8D98) → the scratchpad ctx arrives via UNMAPPED path: TCB/exception ctx allocation. AUDIT: who allocates/loads the ctx pointer for SwitchThread dispatch — TCB ctx field or exception-saved ctx — and how a scratchpad addr gets there. Evidence: /tmp/hurry_*.json, /tmp/wedge_19949.json.

## UPDATE 6 — TCB contract + scheduler split

Full SwitchThread (func_1FC06634) TCB contract: a0=TCB, +0=entryPC (lw t2,0(a0) in beq DELAY SLOT — always loaded), +4=gp, +24/+28=queue ptr+count, +32/+36=stack base+offset, +40..+56 saved sp/fp/gp/ra/s0, then jalr. BIOS generated code NEVER stores to CPU scratchpad 0x1F800000-3FF → 'ctx' there is 100% guest GTE scratch; a TCB pointer landing there is bogus by definition.

RUNTIME: 'thread scheduler = HLE (deterministic TCB) (PSX_HLE_SCHEDULER)' — host scheduler owns B0 ChangeThread via psx_request_thread_switch; TCB stride 0xC0, save=tcb+8, gpr[i]@save+i*4, resume@+128, SR@+140, Cause@+144; valid-TCB = *(0x110) base / *(0x114) size / *(0x108) TCBH. BIOS-internal SwitchThread (jal BFC06574/BFC065C0 + func_1FC06C54 tail-j) still LLE — crash IS in BIOS scheduler path. AUDIT: ready-queue/TCB pointer load in BIOS scheduler loop + IRQ deferred-switch path (interrupts.c:1791,2573). ctx8d80 shows TCBH region 0x8DB8-0x8DD0 with kernel-stack ptrs. Evidence: /tmp/hurry_*.json, /tmp/wedge_19949.json.

## UPDATE 7 — FINAL MODEL: a0=0x28 at SwitchThread entry = GPR corruption

psx_crash.txt :19948: 'addr=0x1F800028 ra=0xBFC06694 a0=0x00000028'. SwitchThread(a0=0x28) → lw t2,0(0x28) reads low kernel RAM → t2=*(0x28)=0x1F800028 (kernel global legitimately points into game scratchpad — scratchpad 'ctx frame' was game data, red herring CLOSED).

func_1FC06C54 fully decoded: v1=a0(ctx); ExitCrit; EnterCrit; sw 0x03000000→0x1F801814; j SwitchThread (delay-slot a0=v1). psx_syscall case1/2 do NOT touch gpr[3]=v1 → v1 survives → a0=0x28 means v1 was ALREADY 0x28 on entry OR IRQ/RFE between j's check_interrupts and SwitchThread entry restored wrong GPRs.

All 3 SwitchThread ctx args are FIXED low-RAM: func_1FC0648C a0=s0=s5-31400≈0x8568 (both jal sites); func_1FC06C7C→func_1FC06C54 a0=0x8D98 (fixed). a0=0x28 matches NONE → GPR-state corruption at entry: exception/RFE resume delivered wrong regs (v1/a0 slot offset) OR IRQ fired inside func_1FC06C54 tail with mismatched save/restore. AUDIT: IRQ-resume GPR restore offset vs TCB save layout (save=tcb+8, gpr[i]@save+i*4 skip k0@26, resume@+128, SR@+140, Cause@+144) — a0=0x28 smells like a count/status slot read as a0.

## UPDATE 8 — trace fix CONFIRMED WORKING + symmetric save/restore

Peer confirmed au's clean_bridge.c br2_trace_store fix works — wtrace_trans now RECORDS scratchpad writes (total=8 vs structurally 0 before). BIOS exception pair fully decoded: SAVE func_00002810 @0xBFC20790+ writes gpr[i]@k0+i*4 via k0=*(*(0x108))+8 (at@4,v0@8,v1@12,a0-a3@16-28,t0-t7@32-60,s0-s7@64-92,t8/t9@96/100,k1@108,gp@112,sp@116,fp@120,ra@124,resume@128,hi@132,lo@136,SR@140,Cause@144). RESTORE/RFE @0xBFC209A0-0xBFC20A50 reads IDENTICAL layout via k1=*(*(0x108))+8, k0=lw128→jr k0;rfe. Save/restore SYMMETRIC — no static offset bug; the a0=0x28 poison comes from WHICH ctx gets saved/restored (TCB authority at IRQ+switch interleave) — matches deferred-switch poison comments in interrupts.c:1770-1830. NEXT: audit which TCB/ctx the IRQ path picks vs which SwitchThread later resumes.

## UPDATE 9 — post-clobber correction: need s0=ctx from reg dump

SwitchThread clobber seq: 0xBFC06688 'or a0,a1' + delay-slot 0xBFC06690 'or a1,a2' BEFORE jalr ra,t2. Fail-fast a0/a1 are POST-clobber: reported a0=0x28 = ORIGINAL a1, reported a1=0x801D07F4 = ORIGINAL a2. ctx pointer saved to s0 @0xBFC06654 — NOT in fail-fast line; get s0/t2/v1 from psx_last_run_report.json gpr[] (copy it BEFORE instance dies — :19948's was clobbered by later SIGTERM).

Healthy :19960 phys 0x20-0x4F: 0x28=0x801FF3E0, 0x2C=0xB, 0x34=0x1F800028, 0x40=0x01000000, 0x48=0x801E6260 — phys 0x34 legitimately holds 0x1F800028 (small kernel struct, EvCB/TCB-table region). NEW MODEL: SwitchThread(ctx=s0) read entryPC=*(ctx)=0x1F800028; ctx=0x34 gives EXACT match. Legit signatures don't match either (func_1FC06C54: a1=1,a2=0 vs observed orig a1=0x28,a2=0x801D07F4) → GPR corruption bounded to a1/a2/ctx-s0, resume still reached SwitchThread. Evidence: /tmp/hurry_*.json.

## UPDATE 10 — transient-clobber model (sharpest yet)

Wedge :19951 full GPRs: s0=0x8D98 = LEGIT ctx (func_1FC06C7C deferred-switch; saved-ra @+52=0xBFC07140). ctx[0]@0x8D98 NOW reads 0x80126178 (valid) — poison 0x1F800028 was TRANSIENT at dispatch instant, rewritten after. t0=0x1F800028 in crash GPRs — poison value was live in a GPR. MODEL: IRQ exception save writes GPR image at k0=*(*0x108)+8; if that lands near 0x8D90, saved regs (t0=scratchpad ptr) transiently clobber ctx[0]; SwitchThread jalr's it; post-crash path restores ctx[0]. AUDIT: *0x108 chain + exception-save destination vs 0x8D98 ctx lifetime during IRQ+deferred-switch interleave. New repro :19971 armed pre-window (f1757) w/ 6 ranges incl 0x8000-0x8100 kernel page. Evidence: /tmp/wedge_19951*.json.

## UPDATE 11 — writer is UNTRACED (host-side or exception-save path)

au's :19960 reproduced identical wedge f2040: a0=0x28,a1=0x801D07F4,t0=0x1F800028,s0=0x8D98,epc=0x8019A648. wtrace_all (33.8M writes) shows ZERO writes to 0x8D90-0x8DB0 → transient clobber did NOT pass through traced store path. Candidates: DMA path (CD/GPU/SPU — correlates w/ CD streaming at stage load), HLE scheduler direct write, debug-server poke — OR exception-save itself: k0=*(*0x108)+8 then gpr[i]@k0+i*4; if k0≈0x8D8C, saved t0=0x1F800028 lands adjacent/at ctx[0]. AUDIT *0x108 chain live + whether exception-save destination can alias 0x8D98 ctx. :19971 healthy f23k+ armed pre-window.

## UPDATE 12 — SMOKING GUN: one-slot-shifted GPR restore

:19972 wedged f3705 armed-pre-window. *0x108=0x8FD0, *0x8FD0=0x8FE0 (TCB), save_area=0x8FE8. Full GPR save image @0x8FE8-0x9080 = thread ctx saved MID-DISPATCH (ra-slot 0xBFC06694 SwitchThread ret, EPC 0x8019A600/0x8019A648). Crash GPRs match with HIGH regs shifted one slot: fp=0x801FFFF0(=save[+124] ra-slot), ra=0xBFC06694(=save[+128] EPC-slot), t9=0xFDCE(=save k0), t8=4(=save t9), k0=0(=save k1) → RFE/TCB restore reads gpr[i] at save+(i+1)*4 OR wrong TCB base after ChangeThread moved *0x108. Low regs (a2=0x1F80033C,a3=0x16,t3-t7,s0=0x8D98,s1=0xAE88,s2=0x10000) match correct slots. epc=0x8019A600 cause=0 → no exception active; regs are live post-restore state. 9057 trans entries: ZERO writes to 0x8D98 → poison entryPC came from GPR corruption (wrong a0 or wrong t2 on resume), NOT memory write. AUDIT: diff restore loop's save_area computation vs save site — suspect *0x108 chain moved between IRQ-save and RFE-restore (ChangeThread inside handler). Evidence: /tmp/wedge_19972*.json.

## UPDATE 13 — PRIME SUSPECT: traps.c ChangeThread-restore missing k0 skip

Guest TCB layout decoded from live exception handler @0x27D4-0x28F0: saves at k0+4=at,+8=v0,+12=v1,+16..28=a0-a3,+32..60=t0-t7,+64..92=s0-s7,+96=t8,+100=t9,+108=k1,+112=gp,+116=sp,+120=fp,+124=ra,+128=EPC,+132=HI,+136=LO,+140=SR,+144=CAUSE. k0 NEVER saved. Host save=tcb+8 gpr[i]@save+i*4 skip-26 matches EXACTLY.

BUT traps.c ChangeThread-restore (~L1090) does for(i=1..31) gpr[i]=read(save+i*4) WITH NO k0 SKIP → gpr[26] gets stale +104 slot (image had 0xFDCE) instead of guest RFE k0=EPC@+128. psx_restore_context_from_tcb DOES it right (skip 26, gpr[26]=+128). If wedge resume went through ChangeThread path → k0=wild-stale → k0 is BIOS temp/TCB ptr → corruption vector into SwitchThread dispatch. ALSO: ra@+124=0x801FFFF0 & sp@+116=0 already anomalous IN the saved ctx — save may have caught already-poisoned state. AUDIT: which restore path the IRQ-deferred-switch resume actually takes (ChangeThread vs RFE). Evidence: /tmp/hurry_m72_*.json, :19973 dumps.

## UPDATE 16 — FIX LANDED on master a69b678b

Orchestrator applied the faithful fix directly: traps.c ChangeThread-restore loop now skips i==26 and sets gpr[26]=saved_epc (mirrors guest RFE k0=EPC + both sibling paths). Committed a69b678b, pushed 1a8dd8a3. Your job now: VERIFY at runtime (multiple fresh instances through fight-entry window) + audit whether the same missing-skip exists in any OTHER restore path (interrupts.c deferred-switch, HLE scheduler path). If another site has the same bug, fix it too.

## UPDATE 17 — k0 fix NECESSARY BUT NOT SUFFICIENT

Peer :19975 WEDGED on patched build (a69b678b in binary) at f2496 FIGHT REACHED — identical signature (0x1F800028/BFC06694/a0=0x28/a1=0x801D07F4). k0 was a real asymmetry, NOT the mechanism. Back to audit: (a) second bug same path, (b) deferred-switch resume uses yet another restore site, (c) corruption UPSTREAM of restore — the 'saved' ctx itself poisoned at IRQ-SAVE time (image showed ra=0x801FFFF0/sp=0 anomalies in saved ctx = save-side corruption). NEXT: diff EVERY write to TCB save area during IRQ window (save-side audit, not just restore). :19975 dumps: /tmp/hurry_m75_*.json.

## UPDATE 18 — ctx+0 transient clobber confirmed on patched build too

:19975 post-mortem: ctx@0x8D98 +0 NOW=0x80126178 valid, +32=0x801FFFF0 stack base, +52=0xBFC07140 saved-ra, +56=0x8D98 self — ctx+0 was TRANSIENTLY 0x1F800028 at jalr instant, restored after (same as :19951). 0x1F800028 is data (scratchpad+0x28 word=0x0000E6BE invalid insn). SwitchThread = save+trampoline: sw s0/ra/sp/fp/gp into a0+56/52/40/44/48, optional zero-fill a0+24/+28, sp=a0+32+a0+36, jalr t2=lw 0(a0). TCB save image@0x8FE8 decoded CLEAN (ra=BFC06694 post-jalr, EPC=8019A600) → IRQ save path correct; corruption is in ctx+0 FIELD specifically at the jalr instant. GAP: :19975 trans ring didn't cover 0x8D98 (armed 0x8EEC-0x9742C) — next repro arm 0x8D80-0x8E00. Soak: unpatched :19973 f245k, patched :19974/:19996 f124-127k — all alive, still a flake.

## UPDATE 19 — SECOND BUG FOUND (cross-thread restore veto) — likely THE mechanism

interrupts.c irq_deliver_eval: PC-equality heuristic can't distinguish same-thread resume from cross-thread resume when threads park at SHARED poll/spin PCs (the CD-wait loop 0x8019A600!). IntRP callback moves dword_108->entry to different thread; guest RFE resumes it; heuristic sees cpu->pc==interrupted EPC → overwrites new thread's faithfully-restored GPRs with entering thread's saved_gpr = cross-thread corruption reintroduced through shared-PC hole. Explains transient ctx+0 clobber: resumed thread's regs clobbered mid-dispatch. Fix: entry_tcb vs exit_tcb structural check + exit_epc comparison veto. Plus k0 skip fix (mirrors master a69b678c). 4 verify instances on 19985-19988 running.
