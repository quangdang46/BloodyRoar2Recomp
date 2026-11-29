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
