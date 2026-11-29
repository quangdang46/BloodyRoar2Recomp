# f3117 ADEL wedge — func_1FC06634 nested-resume forensics (devin-di, :20733)

## Fatal signature (unchanged, deterministic)
`FATAL: ADEL: addr=0x20000035 PC=0xBFC06694 ra=0xBFC06694 s0=0x20000001 s1=0x801FEB28 s2=0x801BCD18`

## func_1FC06634 full disasm (openbios.bin @0xBFC06634)
```
entry a0=ctx:
  sw s0,56(a0); sw ra,52(a0); sw sp,40(a0); sw fp,44(a0); sw gp,48(a0)
  lw t0,28(a0)          ; bss word count
  lw t3,32(a0)          ; stack base
  beq t0,zr -> skip     ; delay: or s0,a0  (s0=ctx ALWAYS)
  zero-fill: lw t1,24(a0); clear t0 words
  if t3: t2=lw 0(a0); t1=lw 36(a0); sp=t3+t1; fp=sp
  lw gp,4(a0)
  or a0,a1; or a1,a2     ; arg shift: inner a0 = outer a1
  jalr ra,t2             ; t2=*(ctx+0) -> ra=0xBFC06694
0xBFC06694 epilogue:
  lw ra,52(s0); lw sp,40(s0); lw fp,44(s0); lw gp,48(s0); lw s0,56(s0); jr ra; v0=1
```
func_1FC066B0 @0xBFC066B0 = SaveContext jmp_buf writer (ra@0,sp@4,fp@8,s0..s7@12-40,gp@44).

## Callers of func_1FC06634 (static, complete)
- jal @0xBFC06574 (ret 0xBFC0657C), jal @0xBFC065C0 (ret 0xBFC065C8) — inside
  func_1FC0648C, the kernel debug-monitor ':' command handler; a0=s0=ctx.
  One dispatch case uses FIXED s0=0x8558 (0x10000-31400); other paths set
  s0=v0 from func_1FC06324 lookup (dynamic).
- j-tail @0xBFC06C74 inside func_1FC06C54 (ret would be caller ra=0xBFC07140);
  func_1FC06C54 = {v1=a0; syscall(2); syscall(1); clr scratchpad flag;
  j 0xBFC06634; a0=v1} — sole caller jal @0xBFC07138 passes a0=0x8D98
  (0x10000-29288, phys-style kernel ctx ptr).

## Runtime evidence (:20733, PSX_FN_FILTER=0x1FC06600:0x1FC06700)
fn_entry ring — func_1FC06634 entered exactly TWICE in 3117 frames:
- f170 legit: a0=0x00008D98, ra=0xBFC07140, s0=0x8D98  (matches op1/op11 hot[])
- f3117 BAD:   a0=0x00000028, ra=0xBFC06694, s0=0x20000001
  (+ a func=0x1FC06694 epilogue-entry record, same regs)

swctx hot[]: still ONLY the f170 entries — zero op1/op11 at f3117 despite the
widened [0x1FC06638,0x1FC06694) window. The bad invocation passed NO
psx_check_interrupts_at boundary before the wild jalr.

op7 fires twice at pc=0x801FF3E0 (seq 797400/797402) with ra=0xBFC06694,
a0=0x00000028, s0=0x20000001, sp=0x801FFFB0.

## Interpretation — nested trampoline re-entry
ra=0xBFC06694 at the 0x1FC06634 fn_entry is the epilogue address — only
produced by `jalr ra,t2` @0xBFC0668C (ra=pc+8). So the f3117 "entry" is a
JUMP BACK to func_1FC06634 from an OUTER activation of the same function:

1. Outer func_1FC06634 ran with ctx C1; its `jalr ra,t2` had t2=*(C1+0)
   = 0xBFC06634 — i.e. C1's entry-pc field pointed at the trampoline
   itself (ctx+0 = 0xBFC06634, a LEGIT code addr — invisible to ctxepc's
   table-window value filter).
2. jalr re-enters func_1FC06634 with a0=outer-a1=0x28, ra=0xBFC06694.
3. Inner run: s0=a0=0x28; lw t2,0(0x28) = *(phys 0x28) = 0x801FF3E0
   (confirmed present in post-wedge RAM — a stable low-mem kernel field,
   NOT a poison write) -> jalr ra,t2 -> pc=0x801FF3E0 (op7), ra=0xBFC06694.
4. Data-as-code at 0x801FF3E0..0x801FF404 runs, returns via ra ->
   0xBFC06694 epilogue with s0=0x20000001 (clobbered by wild code).
5. lw ra,52(0x20000001) -> phys 0x20000035 -> ADEL.

## What is phys 0x28 / 0x801FF3E0?
phys 0x28 sits in the kernel low-memory struct area. Value 0x801FF3E0 is a
pointer into the CD record table [0x801FF080..] — present post-wedge and
never written through any funnel (wtrace {0x20,0x44} and {0x8D00,0x8E00}:
ZERO writes all run; ctxepc silent). Two live options:
(a) 0x801FF3E0 is a LEGIT field of the low-mem struct (e.g. current-thread
    pc / heap ptr) and a0=0x28 is simply the WRONG ctx pointer — selection
    bug upstream (TCB/queue field yielded offset 0x28 instead of ctx ptr);
(b) it is stale poison written via guest_at/DB32/raw-ram bypass before
    wtrace armed.

## Write-side status
- wtrace armed {0x8D00,0x8E00} + {0x20,0x44} on :20733: 165 ctx-page writes
  (all pc=0xBFC1FEA0/0xBFC1FEE0 ra=0x4078/0x39C4 — BIOS memcpy-ish, frames
  ~400-445), ZERO to 0x8D98+0 and ZERO to phys 0x20-0x44. The ctx+0 and
  phys-0x28 values were never written via instrumented paths during the run.
- Remaining bypass candidates: guest_at()/DB32() raw pointers in game/*.c,
  memcpy/memset on ram[], DMA. For phys 0x28 specifically, early-boot writes
  may predate arming.

## Next probes
1. Widen fn_entry filter to include 0x1FC06C54 + the module range is N/A
   (interp) — instead catch the OUTER func_1FC06634 activation: fn_entry
   only recorded the inner entry; the outer entry would ALSO be func=0x1FC06634
   — ring shows only ONE f3117 entry, so the outer activation's entry was
   either pre-filter or the same record. Check fn_entry_tail count>50 /
   FN_TRACE_CAP eviction, or add a second filter run PSX_FN_FILTER=0x1FC06634:0x1FC06635
   to isolate.
2. Identify C1 (outer ctx): at the inner entry, a0=0x28=outer-a1. The outer
   ctx C1 had +0=0xBFC06634. Which ctx blocks legitimately hold 0xBFC06634
   at +0? Search RAM post-wedge for value 0xBFC06634 in ctx-shaped structs —
   only jump tables found (0x30C, 0x4758). C1 may be the fixed kernel ctx
   0x8558 or TCB ctx — read_ram 0x8558/0x8FC0 post-wedge next run.
3. The real question reduces to: WHO set outer-a1=0x28 (the next-ctx arg)?
   Trace func_1FC06C54's caller chain or the scheduler's ctx handoff —
   likely a TCB field read that yielded a small offset. pcctx_wild/kctx
   rings around f3117 may name the dispatch site.

## :20735 update — op12 NULL result refines the model
- New swctx op=12 (interp transferred-branch watch on targets in
  [0x1FC06634,0x1FC066B0)) fired ZERO times at the f3117 wedge.
- Main ring tail confirms: no op1/op11/op12 anywhere in the last 512
  events; only op2@0xBFC06694 (suspicious-s0 epilogue) recurring from
  f3115 — the bad-s0 signature predates the fatal wild resume by >1 frame.
- fn_entry (PSX_FN_FILTER=0x1FC06600:0x1FC06700) still shows exactly ONE
  f3117 entry: func=0x1FC06634 {a0=0x28, ra=0xBFC06694, s0=0x20000001}.
- Conclusion: the outer activation is NOT a dirty_ram_interp tail-transfer
  into the trampoline. Remaining candidates: (a) compiled goto-threading
  (j 0xBFC06634 inside func_1FC06C54 emitted as intra-flow — skips
  fn_entry + all swctx checks), or (b) the kernel module running as a
  COMPILED OVERLAY (overlay_loader path — dispatches record fn_entry but
  not psx_check_interrupts_at). Note func_1FC06C54 (0x1FC06C54) was OUTSIDE
  the fn filter window [0x1FC06600,0x1FC06700) — its f3117 entries, if any,
  were never recorded. Next run should widen filter to 0x1FC06000:0x1FC07000.
- The resumed ctx supplied a0=0x28 — consistent with a thread ctx saved
  while pc=0xBFC06634 (trampoline entry) and a0 already 0x28, i.e. a
  saved-mid-trampoline context whose a0 slot is stale/wrong.

## :20736-:20738 — trampoline semantics nailed + C1 reg signature

Generated-C disasm of func_1FC06634 (OpenBIOS_full.c:92931+) gives the EXACT
contract — a0 is a SINGLE ctx used for BOTH save and resume-source:

    sw s0,56(a0); sw ra,52(a0); sw sp,40(a0); sw fp,44(a0); sw gp,48(a0)
    t0=lw 28(a0); t3=lw 32(a0); s0=a0
    if t0: zero-fill s-reg area via lw 24(a0) ptr, count t0
    t2 = lw 0(a0)              ; ctx.epc  (delay slot — ALWAYS loads)
    if t3: t1=lw 36(a0); sp=t3+t1; fp=sp
    gp = lw 4(a0); a0=a1; a1=a2
    jalr ra=0xBFC06694, t2     ; resume at ctx.epc with shifted args

Epilogue (0xBFC06694+) restores regs via s0 (=ctx ptr) — fatal lw ra,52(s0)
means s0 held 0x20000001 at that point.

C1 (the ctx whose epc=0xBFC06634 resumed the inner activation) therefore has:
  +0  epc   = 0xBFC06634
  +4  gp    = ?
  +24 ssave ptr, +28 count, +32 spbase, +36 spoff
  +40 sp, +44 fp, +48 gp, +52 ra=0xBFC06694, +56 s0=0x20000001, +60.. s1..s7
Inner-entry regs = C1's saved a0-a3/t-regs (volatile, meaningless):
  a0=0x28 a1=0x801D051C a2=0x801E17BC a3=0x16 t1=0xFFF — a1/a2 verified as
  DATA pointers (CD-table region), not ctx ptrs.

Post-wedge RAM (:20735 dump): NO block contains epc=0xBFC06634 (only 2
jump-table hits) and NO {ra=0xBFC06694, s0=0x20000001} adjacent pair —
C1's slot was overwritten during the fatal inner activation. phys 0x50-0x60
(0x28+40..56) shows NO inner-prologue stores → inner a0=0x28 arg writes
either dropped (KUSEG decode) or the inner entry took a _cont path.

Kernel save-ctx @phys 0x8FE8 holds C1's s0-s3 (+0x40..+0x4C) and a2/a3
(+0x18/+0x1C) — it is the OUTGOING-save slot written during the fatal inner
activation (SaveContext-style layout, ra@+0=0, NOT trampoline layout).
Stack frame @0x801FFF88 holds same s0-s3 + ra=0xBFC06694@+0x24 — likely
the exception/interrupt save of the faulting context.

ctxepc_ring (:20738, frames 2590-3048 retained): ZERO writes of value
0xBFC06634-class AND zero ctxepc writes at all after frame 3048 (flood
stopped ~f3048, wedge f3117). The C1 epc write is either >500 frames old
(persistent ready-pool ctx — p17's theory) or bypasses the store funnels.

NEXT: fn_entry filter 0x1FC10000-0x1FC18000 to expose kernel-window module
funcs (phys 0x500-0x8500 = ROM 0x1FC10000+ copy; module guest 0x80002xxx).

## :20739 — module identified: kernel-window IRQ/ctx code at phys 0x2000-0x3FFF

fn_entry with PSX_FN_FILTER=0x2000:0x4000 (phys) captures the RAM-resident
kernel module — it runs as COMPILED OVERLAY funcs (native shards), which is
why it was invisible to dirty_ram_interp op12 AND to the 0x1FC0xxxx filter.

Module ctx-RESTORE routine @guest 0x8000296C-0x800029C8 (capstone-verified):
    k0 = *(0x108); k0 = *k0; a0 = 0x4BF8; a0 = *(0x4BF8)   ; current-ctx global
    a1 = 1
    ra = lw (a0)          ; ctx+0 = resume pc
    gp = lw 0x2c(a0); sp = lw 4(a0); fp = lw 8(a0)
    s0..s7 = lw 0xc..0x28(a0)
    v0 = a1; jr ra        ; NOTE: a0-a3,t-regs NOT restored
=> module ctx layout: +0 pc, +4 sp, +8 fp, +0xC s0 ... +0x28 s7, +0x2C gp.
   DIFFERENT from trampoline ctx layout (+0 epc,+4 gp,+40 sp,+44 fp,+48 gp,
   +52 ra,+56 s0...). Two ctx formats coexist.

*(0x4BF8) post-wedge = 0x801BCD50 = idle/main ctx (+0=0x8019A87C epc) — legit.
Module has NO direct j/jal to 0xBFC06634 — reaches trampoline only via
jr ra on a ctx whose +0 = 0xBFC06634 (thread saved mid-trampoline).

f3117 module chain (fn_entry phys 0x2xxx): ...0x2070/0x2074(a0=0x8FD0=PCB)
→0x2610→0x371C→0x3E6C→loop{0x26E4,0x3E6C} ra=0x3F00..0x3F30 stride-0xC
(handler-table iteration)→0x3FDC→0x2610→0x2970/0x296C (CTX RESTORE!)
ra=0x293C→0x2AA0→0x29CC ra=0x8019AA9C (cd_intc_dispatch epilogue)→WEDGE.
The restore at 0x296C ran INSIDE f3117 right before the fatal switch.

Caller context: module funcs 0x2AA0/0x29CC return to 0x8019AA9C =
cd_intc_dispatch EPILOGUE (game/cd.c clean port) — the CD IRQ path.
s0=0x20000001 already present in module entries at f3117 start — likely a
legit kernel constant in this context, not corruption.

OPEN: who writes ctx+0=0xBFC06634 (SaveContext of a thread yielded at
trampoline entry) and who supplies a1=0x28 as next-ctx to the outer call.
NEXT PROBE: gwatch phys 0x4BF8 (current-ctx global) + the TCB ctx-slot
region; and disasm module save-side (pair of 0x296C) + caller at 0x293C.

## :20739 module disasm (capstone, phys 0x2000-0x3FFF = kernel image)

Module = OpenBIOS KERNEL proper (kernel-window copy). Key routines:
- 0x800028C0-0x800028F0: SaveContext — sw t6..t9,gp,sp,fp,mfhi,mflo into
  k0=ctx at +0x38..+0x88 (BIG ~0x90B ctx; pairs with func_0x29CC which
  reads +0x80..+0x90). Third ctx layout variant.
- 0x80002914-0x80002968: handler-callback iteration — walks linked list
  from *(0x100), 4 buckets (s3+=8), per node jalr s1(node+8) then
  jalr s0(node+4) if v0 — registered callback/IRQ-handler dispatch.
- 0x8000296C-0x800029C8: ctx RESTORE (see prior section) — jr ra on
  *(0x4BF8)-ctx, restores ra/gp/sp/fp/s0-s7 only.
- 0x80002A80-0x80002B1C: jump-table dispatchers — jr t2 via tables at
  phys 0x200/0x494C/0x49CC/0x4B7C indexed by t1; 0x2AFC tail-jumps
  0xBFC05C8C (BIOS func). Likely exception/syscall vector tables.
- 0x80002B20+: misc kernel helpers.

f3117 chain ends: ...handler-iter(0x296C region is right after the
callback loop!) → restore → 0x2AA0(table-dispatch) → 0x29CC(big-ctx read)
→ ret to 0x8019AA9C (cd_intc_dispatch) → trampoline wedge.

The callback-iteration loop at 0x2914-0x2968 IMMEDIATELY precedes the
restore routine — the restore is likely the tail of the same dispatcher:
after running callbacks it restores the interrupted ctx and jr ra.
If a callback (CD IRQ handler chain) corrupted the current-ctx or the
ready-queue, the restore picks the bad ctx.

## :20739 module SaveContext fully decoded (0x800027xx-0x800028F0)

Big ~0x94B ctx (EXCEPTION/IRQ frame — saves COP0 too):
  +0x10 a0, +0x14 a1, +0x18 a2, +0x1c a3
  +0x20..+0x34 t0-t5, +0x38 t6, +0x3c t7, +0x40..+0x5c s0-s7
  +0x60 t8, +0x64 t9, +0x6c k1, +0x70 gp, +0x74 sp, +0x78 fp
  +0x80 v1, +0x84 mflo, +0x88 mfhi, +0x8c mfc0(t4), +0x90 mfc0(t5)
(ram/ra/epc fields presumably +0..+0xC stored before 0x2800.)
This is the kernel EXCEPTION ctx — separate from BOTH the trampoline ctx
(+0 epc/+4 gp/+52 ra/+56 s0) and the small restore ctx (+0 pc/+4 sp/+8 fp/
+0xC s0../+0x2C gp). THREE ctx layouts confirmed in kernel+BIOS.

Working model for f3117: CD IRQ at f3117 → cd_intc_dispatch → module
callback-iter runs CD handlers → exception/thread ctx machinery picks a
thread ctx whose epc=0xBFC06634 (saved mid-trampoline, kernel-legit) but
whose volatile a0-a3 are stale (a0=0x28) → nested trampoline re-entry →
*(0x28)=0x801FF3E0 wild resume → ADEL.

## Session 2 update — excursion fully captured (run :20742, swctx_ring)

### Trampoline func_1FC06634 semantics (disasm-verified, generated/OpenBIOS_full.c)
Saves {s0→+56, ra→+52, sp→+40, fp→+44, gp→+48}; optional regfile clear
(t0=*(ctx+28) count, t1=*(ctx+24) ptr, writes 0 to t1..t1+4*count);
if t3=*(ctx+32)!=0: t2=*(ctx+0)=epc, sp=t3+*(ctx+36), fp=sp;
gp=*(ctx+4); a0=a1; a1=a2; jalr ra,t2 (ra=0xBFC06694). Epilogue
0xBFC06694 restores ONLY {ra,sp,fp,gp,s0} then jr ra — NOT a full
thread switch; a0-a3/s1-s7 pass through. So inner a0=outer a1 (arg
shift), NOT a ctx field.

### swctx_ring f3117 capture (seq 797399-797406)
- Every ODD frame f3111/3113/3115: op2@0xBFC06694 epilogue-resume with
  residual a0=0x28 + paired a0=0x801FC6D0/0x1F8001F0/0x0 — ROUTINE,
  survives. ~38 epilogue hits/frame total (op2 needs suspicious s0;
  s0=0x20000001 present since ~f1720 = likely legit kernel value).
- f3117 fatal: op7@pc=0x801FF3E0 (interp executing CD-table-as-code,
  depth=2, tcb=0x801FF3E0) x3 same cycle → op6@0x801FF404 sp=0x74 →
  op2@0xBFC06694 sp=0x20 → op3/op4 halt. t2=*(ctx+0)=0x801FF3E0 was
  loaded ⇒ t3=*(ctx+32)!=0 at that instant (phys 0x48=0 post-wedge —
  later zeroed or timing-dependent).
- fn_entry is BLIND to the excursion: zero game/BIOS func entries
  f3027-3117 under filter [0x100000,0x200000) — IRQ/cont dispatch and
  intra-OpenBIOS gotos bypass fn_entry entirely.
- get_registers at wedge: ra=0xBFC06694 a0=0x28 t0=0x801FF3E0
  sp=fp=0x801FFFF0 pc=0x00000000 cop0_epc=0x8019A648 — matches
  jalr-into-data model.

### RAM forensics (:20741 post-wedge, full 2MB dump /tmp/r41.json)
- ZERO words ==0xBFC06634 anywhere in RAM — poisoned ctx+0 consumed or
  never resided in dumped RAM.
- phys 0x28=0x801FF3E0 (the wild "epc"), 0x40=0, 0x44=0x60621E80,
  0x48-0x4F=0 — pseudo-ctx fields for a0=0x28 all read ~0 post-wedge.
- phys 0x8FE8 = exception-format ctx captured at wedge: regs match
  fn_entry tail exactly (a0=0xB83,a1=0x8000,a2=0x801E17BC,a3=0x16,
  s0=0x20000001,s1=0x801FEB28,s2=0x801BCD18,s3=8). TCB ctx-slot region.
- CD cursors post-wedge: BE7C0(head)=2, BE7D0=0, BE7D4(tail)=1,
  BE7D8=0xFFFFFFFF — consistent with cd_cmd_queue_service having run
  correctly (head=BE7D0+processed). NOT wild.
- gwatch phys 0x8000-0x9FFF: ZERO writes after frame 16 — either ctx
  saves bypass that path or KUSEG/KSEG aliasing hid them.

### Module IRQ handler map (capstone on RAM phys 0x2000-0x3FFF)
- 0x27C0-0x2828: SaveContext part1 + jal 0x279C + jalr 0x3554
  (func_0x3554 = SIO/duplex status check, ends jr k0 ctx-restore).
- 0x285C-0x28F0: SaveContext part2 — full regfile → k0 ctx
  (+0x10 a0..+0x1C a3, +0x20..+0x64 t0-t9, +0x40..+0x5C s0-s7,
  +0x6C k1, +0x70 gp, +0x74 sp, +0x78 fp, +0x7C ra, +0x80..+0x90 cp0/hi/lo).
- 0x28F4: sp=*(0x4B84) kernel saved-sp; s3=*(0x100) bucket table.
- 0x2910-0x296C: callback iter — 4 buckets, node+8=handler jalr,
  node+4=second cb if v0.
- 0x2970-0x29C8: restore-A — a0=*(0x4BF8) current ctx; ra=ctx[0],
  gp=ctx[0x2C], sp=ctx[4], fp=ctx[8], s0-s7=ctx[0xC..0x28]; jr ra.
- 0x29CC-0x2A78: restore-B — full regfile from ctx (+4..+0x7C),
  mtlo/hi, mtc0, jr k0=ctx[0x80] (epc).

### OpenBIOS func_1FC06634 call sites (generated/OpenBIOS_full.c)
- jal @0xBFC06574 and @0xBFC065C0 (inside func_1FC063E4-family):
  a0=s0(dynamic ctx), a1=1 — scheduler thread-switch.
- j @0xBFC06C74 (func_1FC06C54): fixed a0=0x8D98,a1=1,a2=0.
- Fallback fallthrough @92927.
None pass a1=0x28 — the fatal activation's a1=0x28 came from arg
shift of an UNKNOWN caller or a ctx whose epc chained here.

### Working hypothesis (f3117)
A thread ctx legitimately saved mid-trampoline (epc=0xBFC06634,
kernel-nested switch) gets re-selected; trampoline re-enters with
a0=caller-a1. Normally t3=*(a0+32)==0 → t2 stale → harmless epilogue
return (the routine odd-frame a0=0x28 hits). At f3117 the pseudo-ctx
fields at phys 0x40-0x4C transiently held t3!=0 → t2=*(0x28)=
0x801FF3E0 loaded → jalr into CD-table data → interp executes
data-as-code → sp collapse → halt. Trigger = a WRITE to phys
0x40-0x4C (or the ctx ptr itself) in the frames before f3117.

## Session 3 update — survivor run + phys-0x28 block proven boot-static (:20744)

### Survivor run :20744 (PID 35006) — blew past f3117, still running
Launched with gwatch page0 + CD cursors + wtrace phys 0x20-0x80 + TCB
region. Reached f28000+ (frame counter still climbing at last check).
The wedge is STOCHASTIC/timing-dependent, not deterministic per-build:
same binary wedged :20739/:20741/:20742 at exactly f3117 but :20744
survived the same excursion window.

### wtrace_all phys 0x20-0x80 on :20744 (armed ~f0, 236766 writes)
- ONLY phys 0x44 written in the whole range — every frame, pc=0x28F0
  ra=0x293C (module SaveContext tail `sw a0,0x88(k0)` store).
- phys 0x28+0 = 0x801FF3E0 NEVER written post-arm => the low-mem struct
  is BOOT-STATIC kernel data (written before wtrace armed, or via
  DB32/DMA path invisible to wtrace_all). p17's live dump confirms:
  +0=0x801FF3E0 (CD-rec-table ptr), +4=0xB, +0xC=0x1F800028,
  +0x20=0x801E6260, +0x24=1 — a persistent kernel struct, present on
  BOTH survivor and wedged runs.
- Trampoline ctx+0x50..0x78 stores did NOT appear => either the
  odd-frame excursions are far rarer on the survivor (swctx ring held
  only 3 entries: op1@f170, op4+op5@f3118) or interp-side stores bypass
  wtrace_all. Open instrumentation question.

### gwatch 0x9000-0x97FF on :20744
ALL hits at frame 102 (boot thread creation, store_pc 0xBFC207B4-
0xBFC20858 = module code writing ctx saves with epc=0xBFC0574C-class
values). ZERO post-boot writes => per-IRQ ctx saves do NOT target the
0x9000 TCB-pool range; the active IRQ ctx lives at phys 0x8FE8 (0x18
below the originally armed window — now covered by gwatch 0x8FC0+0x140).

### TCB0 post-mortem — all 3 wedged runs BYTE-IDENTICAL (phys 0x8FD0-0x90CF)
TCBH@0x8FD0 -> TCB0@0x8FE0 (single active TCB; TCB1-3 unused).
Exception ctx at 0x8FE8 holds the interrupted context at the fatal IRQ:
  a0=0xB83 a1=0x8000 a2=0x801E17BC a3=0x16
  +0x38=0x8019A5D8  <- vsync_wait_n ENTRY (code, not task ptr)
  ra/epc slots: 0x8019A648 (vsync_wait_n poll-loop head),
                0x8019A53C (cd_timer_read sign-bit check, cd.c:523)
  s0=0x20000001 s1=0x801FEB28 s2=0x801BCD18 s3=8
  sp=0x801FFF60 fp=0x801FFFF0
=> The interrupted thread was in the game's NORMAL vblank/frame-pacing
   wait (vsync_wait_n polls frame counter @0x801BDDE0). Identical across
   :20739/:20741/:20742 = deterministic wedge at same scheduler state.
   Survivor TCB0 (sampled live f28000) shows unrelated mid-IRQ state.

### CD queue state does NOT discriminate
Survivor :20744 live: BE7C0 head=2 > BE7D4 tail=1, BE7D8=0xFFFFFFFF —
byte-identical shape to wedged post-service state. p17's
cd_cmd_queue_drain wild-write theory NOT supported by cursor state;
cursors are legit post-service values on both outcomes.

### Revised model (session 3)
- phys-0x28 block = legit boot-static kernel struct; *(0x28)=0x801FF3E0
  is a stable field (likely "current CD record" ptr — the struct sits
  adjacent to CD queue globals 0x6540/0x4BF8).
- func_1FC06634 invoked with a0=0x28 is ROUTINE (odd-frame epilogue
  returns survive); the trampoline treats it as ctx and jalr's into
  *(0x28)=CD-record data — usually a survivable NOP-sled decode.
- Fatal requires the excursion to actually reach the wild jalr with
  t3=*(0x28+32)=phys 0x48 !=0 at that instant AND unlucky decode —
  OR a nested/second excursion (depth=2 seen on :20742).
- Since survivor ran f3118 excursion (op4+op5) and survived with sp
  restored, the kill condition is transient, not a persistent field.
- Open: WHO legitimately calls func_1FC06634 with a0=0x28 — likely the
  scheduler ctx-lookup returning this kernel struct for a specific
  thread state; and whether phys 0x40-0x4C transiently flip during CD
  DMA (wtrace showed NO writes to 0x40-0x4C post-arm on survivor —
  consistent with "fatal needs a rare transient").

## Session 3b — :20744 survived f3117 then SOFT-LOCKED (~f3118+)

### Post-wedge state (:20744, frames 35000-60000)
- GPU frozen: gp0_writes static at 39428 from ~f3118 onward;
  last_world3d_frame=3118; display disabled=1; only vsync advancing.
- CPU parked at kernel idle: pc=cop0_epc=0xBFC05E08 (exception-stub
  region), i_stat=0, i_mask=0xD — ALL threads asleep.
- CD deferred coroutine ARMED but never resumed: cd_ctx_save frame
  @0x801BCD50 holds ra=0x8019A87C (cd_chan_full_init mid-body,
  cd.c:6601-6614 contract), registered via B0/0x19 -> mem[0x4C18]=
  {0x330C,0x2B5C,0x23,0x23}.
- Resume path needed: CD IRQ -> module ExceptionHandler -> IntRP iter
  -> cd_intc_dispatch(0x8019a8ec) -> cd_ctx_restore(0x8019adcc).

### CD device state during lock (cdrom_trace_dump, 1.4M entries)
- reading=1, read_cmd=0x1B (ReadS), read_delay counts down ~222k
  cycles then RE-ARMS each frame; sector_pos pinned at 0;
  sector_avail=1, resp_read=1; stat=0x22; irq_enable=0x07;
  irq_flag=0x00; pending_cmd=0x09 (Pause, pending=0 = stale).
- Game polls 0x1F801800/803 ~70x/frame — actively driving CD, but
  sector_pos never advances and no command-complete INT2 observed.
- INTC timeout counter @0x801BDDB0 = 0 (mask drains or never sets).

### Interpretation
Two-wall model: wall-1 = f3117 stochastic ADEL wedge (nested
trampoline excursion, depth=2). wall-2 = post-survival CD deferred-
coroutine starvation — the armed cd_chan_full_init never gets its
INT2/resume, game logic deadlocks with only vsync+idle running.
Both consistent with IRQ-timing divergence vs real HW (per-block-edge
checkpoints widen every race window). The CD/IRQ CPS frontier
(768 clean_cps.map rows, ~all 0x8018-0x801A band) is the same code
region as both walls — likely ONE root: IRQ delivery/resume timing
in the CD interrupt path.

## Session 4 — :20744 soft-lock post-mortem (f3118+)

Survivor :20744 passed f3117 AND f3118, then parked: CPU at kernel idle
pc=0xBFC05E08, irqctx_ring repeating `istat=0x4 cdrom_active=0 i_mask=0xD
take_pc=BFC05E08` — INT2 (CD) latched as pending (istat bit2 set = reason
visible) but never delivered to a handler; all threads asleep.

Key corrections vs earlier read:
- NOT a CD IRQ drop in the device/INTC path: sector LBAs advance ~3/frame
  steadily (0x3249F@f61542 -> 0x37FE2@f69290 -> 0x3931C@f70923); INT1 fires
  per sector; CD bit2 present in irqctx ring constantly. The CD stream is
  HEALTHY and the game consumes each sector.
- The wedge is consumer-side: game never finishes whatever it's streaming
  (mode_reg=0xCA = CD-XA; GPU last_world3d_frame frozen at 3118, display off
  => FMV/streamed-audio handoff).
- SPU smoking gun: spu_status cd_on=1, cd_push_frames=70560 (cumulative
  pushes into ring), cd_frames=0 rendered, cd_underflow_frames=20,583,745 —
  the CD-audio ring is empty while cd_on, underflow counted on every audio
  render since early in the run. XA decode path may not be feeding
  spu_cd_audio_push for this stream's coding type, OR the game is waiting on
  an XA data-ready/buffer-level event that never arrives -> all threads
  asleep forever. NEXT: verify xa_coding of streamed sectors vs the decode
  branch in cdrom.c (~line 1537-1606, 2053), and whether game-side waits on
  XA channel ready flags.

## Session 4b — :20744 soft-lock ROOT CAUSE + faithful fixes (cdrom.c)

p17 sector-history forensics + DuckStation cdrom.cpp (master) comparison:

1. EOF ZERO-FILL BUG (fixed): reads with lba >= iso_sector_count (past last
   image segment) fell through to memset(user_data,0) + data_delivered=1 +
   INT1 — the drive fabricated zero sectors forever. :20744 streamed ~12K
   sectors past the last segment while the game waited for a terminator.
   DuckStation: WaitForReadToComplete fail -> StopReadingWithError ->
   async response (stat|ERROR, 0x80 NOT_READY) + INT5 + drive state clear.
   FIX: read_sector_at now detects lba>=iso_sector_count on total read
   failure, pushes (stat_reg|CDSTAT_ERROR, 0x80), set_irq(CDIRQ_ERROR),
   stop_read_stream(), clears READ/PLAY/SEEK (keeps MOTOR), returns 0.
   Trace kind 'E' marks the event. Inter-track gaps (< sector_count) keep
   legacy zero-fill.

2. XA WITHHOLD GATE (fixed): audio+realtime XA sectors were withheld from
   the CPU only when mode bit3 (xa_filter) set. DuckStation withholds
   whenever mode bit6 (xa_enable) && mode2 && realtime && audio — filter
   gates only the SPU path. FIX: condition now (mode_reg & 0x40).
   (For BR2 mode=0xCA both bits set — no behavior change this title, but
   faithful for filter-off titles.)

Verification: build clean (JP+US), run :20750 launched on patched binary.

## Session 5 — trampoline family disasm + parked-descriptor map (:20753/:20754)

Live BIOS disasm pulled via debug read_ram @0xBFC06600 (SCPH1001):

TRAMPOLINE func_1FC06634 (a0=ctx descriptor):
  +0x00 entry(jalr target)  +0x04 gp  +0x18 clear_ptr  +0x1C clear_cnt(words)
  +0x20 stack_size  +0x24 stack_off  +0x28..+0x38 saved{sp,fp,gp}  +0x34 ra  +0x38 s0
  Prologue: saves {s0,ra,sp,fp,gp}->ctx+0x38..0x38, zero-fills cnt words at
  clear_ptr, s0=a0 (delay slot @0xBFC06654 — unconditional), switches
  sp=stack_size+stack_off, fp=sp, gp=ctx[1], a0=a1, a1=a2,
  jalr ra,ctx[0] @0xBFC0668C => ra=0xBFC06694 ALWAYS (PC+8).
  Epilogue @0xBFC06694: lw ra,52(s0)/sp,40/fp,44/gp,48/s0,56; jr ra; v0=1.
  => ra=0xBFC06694 is the NORMAL call link for any thread inside the
     activation window — not itself poison. s0=ctx is guaranteed by prologue;
     epilogue trusts it absolutely.

SAVECTX 0xBFC066B0: stores {ra@0,sp@4,fp@8,s0-s7@12..40,gp@44} = 12 words,
  NO a0-a3, NO epc/pc. RESTCTX 0xBFC066EC: loads same + v0=a1, jr ra
  (ra comes from image[0]).

Parked-descriptor map (full 2MB RAM scan, :20753):
  phys 0x8D98 = static ctx (entry=0x80126178 = kernel-thread bootstrap:
    zero-fill, sp=table[0x80126224+v0*4], gp=0x801CEEDC, jal 0x8018E2F0).
  phys 0x8DA0..0x8DDC = parked thread record: sp fields 0x801FFFF0/
    0x801FFDA8/0x801FFF00, epc=0xBFC07140 (=retaddr of f170 legit tramp
    callsite), back-ptr=0x8D98, +0x40=0x6538, +0x44=0x28.
  phys 0xAE58 = second parked record: epc=0xBFC07124 (matches tramp_ring
    SaveCtx a0=0xAE58 ra=0xBFC07124 @f170 area).
  TCB0 @phys 0x9000 holds faulting thread regs verbatim:
    +0x00 a2=0x801E17BC, +0x04 a3=0x16, +0x28 s0=0x20000001,
    +0x2C s1=0x801FEB28, +0x30 s2=0x801BCD18, +0x34 gp=8,
    +0x5C/+0x60 stack 0x801FFF60..0x801FFFF0.
  0xBFC06694 stored 3x: 0x801FFFAC (kernel-stack ctx image — matches fatal
    regs: neighbors = saved sp 0x801FFFF0, a3=0x16), 0x801FC670 +
    0x801B8470 (both DEAD — zero inbound pointers).
  0x801FF3E0 exists ONLY at phys 0x80000028 (the wild-jalr deref target).

p17 swctx decode (:20754, probe total=797K hits): routine op2@0xBFC06694
  fires ~2/frame with STABLE {ra=0xBFC06694, s0=0x20000001, sp=0x801FFFB0}
  and a0 cycling {0x28,0x801FC6D0,0x1F8001F0,0}; IRQs (op6@0x28F4, in_exc)
  interleave and divert before the epilogue lw retires. f3117 = first
  undiverted execution -> lw ra,52(0x20000001) = ADEL @0x20000035.
  Excursion @0x801FF3E0..404 disasms to NOP sled + 'lb sp,imm(zero)' —
  clobbers sp only, does NOT explain s0 (predates excursion).

OPEN: which save path wrote s0=0x20000001 into the parked ctx (TCB+0x28
  holds the same value — mask/priority field?), and op2.g10b block-leader
  naming the branch site into 0xBFC06694 (p17 probe @f5732f52).

## Session 6 — g10b/op9 decode + cost=0 experiment (:20830/:20840)

- **cost=0 double-charge fix (ea03905f)**: clean_cps.map CPS bodies carry full
  per-insn `psx_cyc_*`/`psx_icache_fetch`/`psx_slice_block` charges identical to
  generated twins; the wrapper's flat `e->cost` double-charged ~780 flag-1 rows
  (+40 self-charging flag-0 ports). `gen_clean_table.py` now emits cost=0 for any
  body with inline cycle markers. Faithful fix kept — **:20840 still wedged f3117
  identically**, so cycle skew is NOT the root cause.
- **op9 decode (:20830, g10b build)**: fatal chain seq797400-797406 —
  op9 pc=0x801FF3E0 g10b=0x80187EE0 (s_prev_pc), then excursion blocks, then
  fatal op2 g10b=0xBFC06694 = epilogue self-loop (jr ra→epilogue, ra from ctx+52).
- **Caveat (verified)**: `s_prev_pc` only updates at `psx_check_interrupts_at`
  boundaries; the syscall/RFE TCB-restore path (`traps.c` ~1408,
  `cpu->pc = saved_epc` + `psx_exception_longjmp`) resumes WITHOUT a boundary —
  so op9's g10b is STALE. The wild `resume_pc=0x801FF3E0` is the restored EPC
  itself: a ctx/TCB whose epc field holds a data-table address.
- **Unified model**: ONE poisoned ctx {epc=0x801FF3E0, ra-slot=0xBFC06694,
  s0-slot=0x20000001} resumed ~2/frame via kernel scheduler; every epilogue
  jr-ra check IRQ-diverted; f3117 = first undiverted pass → `lw ra,52(0x20000001)`
  ADEL. RAM scan: 0x801FF3E0 stored only at phys 0x28 — the live slot is
  consumed/rewritten per resume.
