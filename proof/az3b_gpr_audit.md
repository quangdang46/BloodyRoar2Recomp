# az3b — GPR / TCB / SwitchThread-caller audit for the CD wedge

Mission: find a host-side `cpu->gpr[]` bulk-writer, CPS register-transport, or
TCB slot bug that produces the wild `jalr ra,t2` dispatches
(`ra=0xBFC06694`, targets `0x1F800028 / 0x00080000 / 0x00000001`).

**Verdict: no slot-layout or memcpy-size bug found.** All bulk save/restore
paths audited are internally symmetric and match the guest kernel TCB layout.
The residual mechanism is the already-suspected IRQ-resume class, now narrowed
to a concrete continuation hazard inside `func_1FC06634` itself (below).

---

## 1. TCB save/restore slot audit — CLEAN

Host layout (`psxrecomp/runtime/src/traps.c`):

- Save `psx_save_context_to_tcb` traps.c:384-397 — base `tcb+8`,
  `gpr[1..31]` minus k0(26) at `save + i*4`, `+128`=resume_pc(EPC),
  `+132`=HI, `+136`=LO, `+140`=SR, `+144`=CAUSE.
- Restore `psx_restore_context_from_tcb` traps.c:399-425 — exact inverse;
  `gpr[26] = save+128` (k0 = BIOS restore-jump register, per comment).
- Guest-emulated RFE mirror traps.c:1073-1125 — `save_area =
  *(*(0x108)) + 8`, `gpr[i]` at `save_area + i*4`, EPC at `+128`, HI `+132`,
  LO `+136`, SR `+140`; `gpr[26] = saved_epc`. Same layout. One asymmetry:
  the guest-RFE path does **not** restore CAUSE (`+144`) while the host
  restore does (`cpu->cop0[13]`, traps.c:418). Harmless — CAUSE is recomputed
  by `psx_irq_refresh_cause_ip2()` anyway, but noted.

Cross-check vs `docs/psx_bios_disasm.txt` ExceptionHandler (0xC80,
disasm ~line 1197): Sony kernel saves `TCB_Entry->reg[R_*]` — an array
indexed by MIPS reg number with `R_EPC`/`R_HI`/`R_LO`/`R_SR`/`R_CAUSE`
following `R_RA`. With `reg[]` at TCB+8 and EPC at index 32, EPC lands at
TCB+8+128 = TCB+0x88 — exactly what traps.c:1079 reads (`save_area+128`
with `save_area=tcb+8`). Layout confirmed faithful. (Doc is SCPH1001; the
runtime links OpenBIOS — no contradicting evidence found in
`generated/OpenBIOS_full.c`.)

TCB validity gating: scheduler/fiber paths check `psx_is_valid_tcb`
(tcb in `[*(0x110), *(0x110)+*(0x114))` = `[0x8FE0, 0x92E0)`), so a NULL or
wild `current_tcb` cannot reach `psx_save_context_to_tcb` through them.
`g_tcbsave_zero_*` latch (traps.c:370-383) exists precisely because a
`resume_pc==0` save was seen once — worth checking its latched values in a
wedge dump (`g_tcbsave_zero_tcb/_pc/_func/_inexc/_depth`).

## 2. GPR bulk writers outside interrupts.c — CLEAN

- `saved_gpr[32]` snapshot/restore in interrupts.c (~2123-2127, 2497-2527,
  2724): symmetric 32-word copy, hi/lo separate fields. No size bug.
- `psx_interpreter.c:139,152` — entry snapshot / restore, symmetric.
- `boot_state.c:301,540` — pst save/load loops `gpr[0..31]`, symmetric.
- `traps.c:1105-1108` guest-RFE restore loop — verified above.
- `overlay_loader.c:4791`, `psx_selfcheck.c`, `cosim/netplay/debug` —
  read-only copies or test harnesses, not on the dispatch path.
- Clean-C ports (`game/recon_8019.c` `rs_jal`/`ao_jal` lines 42-91,
  `game/cd.c` `cd_jal` lines 50-74, `src/clean_bridge.c`): save/restore
  `ra/pc/sp` around dispatch and restore `sp` only on the
  `psx_dispatch_call` path. s-regs are callee-saved per ABI and clean ports
  that use them save/restore them in their prologues — no asymmetric bulk
  write found. `vsync_wait_n_b` CPS port vs generated twin
  (`generated/SLES_017.22_full_46.c:25152`): no scratch-reg clobber across
  the yield boundary found; CPS ports write gpr[] only via the same
  `cpu->gpr[N]` aliases the generated code uses.

## 3. SwitchThread caller chain — mechanism narrowed

`func_1FC06634` (OpenBIOS_full.c ~93140-93290):

```
0xBFC0666C  beq t3,zero -> 0xBFC06684        ; t3 = ctx->stacksize-ish field
0xBFC06670  lw  t2, 0(a0)          (delay slot — ALWAYS executes)
0xBFC06674  lw  t1, 36(a0) ... sp = t3+t1; fp=sp      (not-taken path)
0xBFC06684  lw  gp, 4(a0); a0 = a1
0xBFC0668C  jalr ra, t2             ; ra = 0xBFC06694  <- crash site
0xBFC06690  a1 = a2                 (delay slot)
```

**Continuation hazard (concrete):** the function-entry `_cont` switch has
`case 0xBFC06684` → `label_BFC06684`. The beq-taken path calls
`psx_check_interrupts_at(cpu, 0xBFC06684u)` *before* `goto
label_BFC06684` (~line 93170). If an IRQ is honored there, the exception
resume PC is `0xBFC06684`, and on RFE the dispatch re-enters at
`label_BFC06684` — **skipping `lw t2,0(a0)` at 0xBFC06670**. `t2` is then
whatever the exception round-trip left in `gpr[10]`:

- same-thread resume → `saved_gpr[10]` = correct (snapshot is taken after
  the lw retired, so t2 is already the ctx entry PC) — safe;
- cross-thread / deferred-switch resume → `gpr[10]` = the value in the
  TCB slot last written for that thread. T-regs are caller-saved; a TCB
  saved while the thread was inside BIOS/kernel code can legitimately hold
  scratch values such as `0x1F800028` (scratchpad pointer — a very common
  BIOS t-reg leftover) or small constants like `0x00080000`/`1`.

This is exactly the "poisoned TCB context (latched PC ahead of live
registers)" failure class documented at traps.c:427-439, now with a named
re-entry point: **resume PC `0xBFC06684` is a mid-function block leader
whose correctness depends on `gpr[10]` surviving the IRQ round-trip.**

Provenance of the ctx pointer: `func_1FC06C7C` is called only from
`func_1FC07390` at `0xBFC073D8` with `a0 = sp+16`, `a1 = sp+96` — two ctx
records built on the stack by `func_1FC06A8C`/`func_1FC06AA8`
(OpenBIOS_full.c:105292-105581). Inside `func_1FC06C7C`, the
`func_1FC06C54(ctx=0x8D98, a1=1, a2=0)` call site (~0xBFC07138) passes a
persistent kernel ctx object — `0x8D98` is a real TCB-adjacent kernel
structure, not a wild pointer. The wild values are therefore **not** a bad
`a0`; they are stale `gpr[10]` used as the jump target after the
`0xBFC06684` re-entry.

Phys 0x00-0x40 decode (WEDGE_HINT3): values at 0x0C/0x1C/0x34 are
consecutive save-image slots ~4 regs apart — consistent with a low-mem
kernel context/save frame the *game* kernel owns (kernel workspace
0x00-0x200 per clean_bridge.c notes), read as data, never written by the
wedge. Exonerated as a corruption source.

## 4. Wrong-size / wrong-TCB memcpy — none found

Every `gpr[]` bulk copy enumerated in §2 uses `sizeof(gpr)` = 128 bytes or
explicit 32-iteration loops. No path restores from a TCB other than the one
selected by `psx_current_tcb_ptr` / the `*(0x108)` chain.

## Top-3 suspects (ranked)

1. **Stale-`gpr[10]` resume at `0xBFC06684`** — IRQ honored at the
   `psx_check_interrupts_at(0xBFC06684)` checkpoint forces re-entry past
   `lw t2,0(a0)`. Faithful on hardware only because the exception handler
   saves/restores the full file; any host path that resumes this thread
   with a TCB slot written at a *different* live-PC point (deferred-switch
   honor at interrupts.c ~1790-1830 saving `resume_pc =
   s_last_interrupt_check_pc` while `gpr[]` belongs to a nested dispatch)
   delivers a foreign `t2`. The `g_tcbsave_zero_*` latch and
   `thread_ctx_ring_log` (traps.c:395,422) already record every
   save/restore — a wedge dump's ctx ring will show whether the
   `0xBFC06684` resume was paired with a mismatched save PC.
2. **Nested-IRQ poisoned TCB save** — IRQ inside the BIOS exception
   handler or inside a nested `psx_dispatch` while `cpu->pc`/`gpr[]` are
   split across host frames; the save captures `resume_pc` from one
   context and `gpr[]` from another (traps.c:427-439 comment describes
   exactly this hazard; the defer mechanism mitigates but the honor block
   at interrupts.c ~1790-1830 re-saves with `s_last_interrupt_check_pc`,
   which is only correct if no deeper check PC overwrote it).
3. **`func_1FC06C7C` stack-ctx lifetime** — `a0=sp+16`/`a1=sp+96` ctx
   records live on `func_1FC07390`'s stack; if a deferred switch saves
   `func_1FC06C7C`'s frame and resumes it after the stack was reused by
   another thread's deeper call, `ctx+0` reads stale stack data. Lower
   probability (stack regions are per-thread) but unverified.

## Recommended next instrumentation (no fix committed — none proven faithful)

- Dump `thread_ctx_ring` + `g_tcbsave_zero_*` + `g_badctx_ring` at wedge:
  confirm whether a `0xBFC06684` resume was preceded by a save whose
  `resume_pc` ≠ the live check PC (suspect 1/2 discriminator).
- Add a one-shot assert in `OpenBIOS_func_1FC06634` re-entry:
  when `_cont == 0xBFC06684`, verify `gpr[10]` is a sane code pointer
  (`0x80000000-0xBFCFFFFF`); log `gpr[10]` + last ctx-ring entry on
  violation. This pinpoints whether the poison arrives via TCB restore
  (value = a saved-context leftover) vs same-thread `saved_gpr`.
