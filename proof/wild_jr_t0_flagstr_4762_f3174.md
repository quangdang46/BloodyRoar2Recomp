# Wild `jr/jalr t0` specimen — lane :4762, frame 3174 (attract mode)

Date: 2026-12-03. Self-launched lane (peer offline): `build/BloodyRoar2_Recompiled
--disc "../disc/Bloody Roar 2 - Bringer of the New Age (Europe).cue"
--debug-port 4762 --headless --game ../game_1pad.toml`. NO versus driver —
crash occurred in normal boot/attract flow at **frame 3174** (~2 min in).

## Crash

```
FATAL: FAIL-FAST unknown dispatch: addr=0x80122DE8 phys=0x00122DE8
ra=0xBFC06694 a0=0x1F8001F0 a1=0x801F5440
```

Post-mortem state (`build/psx_last_run_report.json` + debug server):

- `pc=0` (fail-fast), `epc=0x8019A600`, `last_func_addr=0x000029CC` (guest RFE),
  `last_store_pc=0xBFC205FC` (exceptionHandler).
- **`gpr[8] (t0) = 0x80122DE8` — the wild value.** Consume register = t0.
- `gpr[10] (t2) = 0x800E0D32` — matches last `emit_t2_ring` entry
  (fn=0x8017CF6C left t2=0x800E0D32); exec's `jalr t2` is RULED OUT as the
  jumping instruction (target would have been 0x800E0D32, and its delay slot
  cannot rewrite t2 before the dispatch check).
- `ra=0xBFC06694` is therefore a **restored/stale ra**, not the jumping jalr's
  link — TCB slot_ra also holds it (saved image legitimately contains it).
- `gpr[16] (s0) = 0x00008D98` — the exec ctx arg from the caller map.
- `gpr[26] (k0) = 0x8019A600` = epc (exception-saved PC convention).

## wild_tcb_ring capture (site=1)

```
addr=0x80122DE8  pcb=0x8FD0  tcb=0x8FE0
slot_resume=0x8019A600  slot_gpr10=0x00000000  slot_ra=0xBFC06694
slot_sr=0x40000404  slot_cause=0x00000400
live_gpr10=0x800E0D32  live_gpr31=0xBFC06694  live_gpr4=0x1F8001F0
live_gpr16=0x00008D98  epc=0x8019A600  cause=0
```

TCB saved image: resume=0x8019A600 (CD deferred-IRQ coroutine region),
gpr10=0 — the poison did NOT arrive via TCB gpr10 this time.

## The wild value's identity

`0x80122DE8` = **pointer to the string `"COUNTER"`** in the EXE text-segment
string table. Verified against `disc/SLES_017.22` (t_addr=0x8011E800):

- `0x80122DE0`="BREAK", `0x80122DE8`="COUNTER", `0x80122DF0`="NOGUARD",
  `0x80122E00`="OIUCHI" — debug flag-name strings.
- Region `0x8011E800–0x80126170` (~31 KB) has **ZERO generated dispatch
  entries** — it is pure data (string pool), not code. Any jump into it is
  definitionally wild.
- The pointer lives in the **debug flag-name tables** `0x801B4F28+grp*0x80`
  (see `game/save.c` `flag_table_dump` @0x8017f13c, tabs[6]={0x801b4f28,
  0x801b4fa8, 0x801b5028, 0x801b50a8, 0x801b5128, 0x801b51a8}). Hits:
  `0x801B50E8` and `0x801B5194` (inside tabs[3]=0x801b50a8 and tabs[4]=
  0x801b5128 windows). Two table copies, consistent — not splatter shape.

## Consume-site candidates

`jr cpu->gpr[8]` sites in generated game code (only 4, all `jr` not `jalr`
— consistent with ra being stale):

- `0x8018B098`, `0x8018B0F8` (full_41) — GTE/versus region
- `0x8018D43C`, `0x8018D530` (full_42) — GTE/versus region

Plus any `jr/jalr t0` in the interpreted kernel module (phys 0x1000–0x3000,
not in generated code) — the IRQ-side exec-caller audit region.

Note: `jr` (not `jalr`) matches ra staying 0xBFC06694.

## Interpretation

A `jr/jalr t0` consumed a **debug flag-name string pointer** as a code target.
Candidate mechanisms (not yet discriminated):

1. **Resume-pairing (same family as versus wild-resume)**: IRQ at ~frame
   3166 delivered to 0x8019A648 (event_ring IRQ_DELIVER aux); RFE at 0x29CC
   restored an image whose t0 held a flag-name ptr transient from an
   unrelated flag-dump/string path, paired with a CD-coroutine epc where a
   `jr t0` executes. Requires the interrupted code to legitimately hold
   t0=string-ptr at a pc that reaches jr t0 — implausible faithfully, so
   pairing mismatch remains prime.
2. **Wrong base/index**: consume site's `lw t0, table[i]` read the flag-name
   table instead of a function table (corrupted index/base upstream).
3. **Faithful latent bug**: would crash on HW too — unlikely for a shipped
   game but BR2 has documented latent bugs (A4 counter).

## Artifacts preserved

- `/tmp/ram_4762_crash.bin` — full 2 MB guest RAM at crash
- `/tmp/sp_4762_crash.bin` — scratchpad 16 KB
- `/tmp/t2trip_4762.json`, `/tmp/tcb0_4762.txt`, `/tmp/wctx_4762.json`
- `build/psx_last_run_report.json`

## Next instrumentation gap

`t2trip_ring` covers specific consume sites (v0/v1/a0/s0/s1/t2 classes) but
NOT `t0`. The 4 generated `jr t0` sites + kernel-module `jr/jalr t0` are
uncovered — a `t0`-class tripwire (or generic "any indirect jump whose
target is in the data region 0x8011E800–0x80126170" check at dispatch)
would catch the next specimen with its consume PC named.

## Follow-up (:4766-:4770, commit 3b84c2ee)

- wildtgt_ring armed at EVERY cpu->pc producer: compiled `_at`, both
  interpreters' JR/JALR/J/JAL, traps resolvers, syscall-return
  saved_epc/EPC, async-RFE latch, scheduler run_pc, exception_real_epc,
  data_shards publish-ra, and `psx_restore_context_from_tcb` (TCB k0 slot).
- 5 identical reproductions (ports 4766-4770): `wildtgt total=0` every
  time — the wild cpu->pc write bypasses all instrumented producers.
- Crash-state refinement: `gpr[8]=t0=0x80122DE8` is the consumed wild
  value (not t2); last dispatched func = `0x000029CC` = kernel
  RestoreContext (`jr $k0; rfe` at BFC20A4C/50, k0=ctx+128). The poison
  t0 was restored FROM the TCB save area — i.e. the saved context
  itself carried the string pointer in the t0 slot.
- Remaining uninstrumented producers: 383 generated `publish $ra`
  sites (`cpu->pc = cpu->gpr[31]`, no `_at` by design — ra would have
  to equal the wild target, inconsistent with ra=0xBFC06694) and any
  cpu->pc write via aliased struct/pointer not matching `cpu->pc =`.
