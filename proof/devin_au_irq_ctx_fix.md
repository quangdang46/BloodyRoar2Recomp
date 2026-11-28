# devin-au — fight-entry wild-dispatch: instrumentation fix + narrowed root cause

Branch `agent/devin-au`, worktree `br2-wt-devin-au`. Builds on
`proof/devin_at_fight_entry_wedge.md` (master). This session landed the
instrumentation fix and substantially narrowed the mechanism; the faithful
core fix is **not** landed — see "Root cause status" for exactly what is
proven vs. still open.

## 1. Instrumentation fix (committed)

**Blind spot.** Clean-C ports in `game/` store through `br2_st8/16/32`
(+`br2_st*p`), which for direct-mappable addresses (main RAM *and* the
`0x1F800000..0x1F8003FF` scratchpad) dereference `guest_at()` host pointers
directly — bypassing `psx_write_*` and therefore
`debug_server_trace_write_check`. `wtrace_all` / `wtrace_trans` /
`wtrace_boot` saw none of it. (Peer measured 36M traced writes, zero
scratchpad hits while clean ports owned the store path.)

**Fix** (`src/clean_bridge.c`): `br2_st8/16/32` now call
`br2_trace_store()` after the direct-pointer store, which folds the guest
address to phys (`addr & 0x1FFFFFFF`, same convention as `memory.c`) and
invokes `debug_server_trace_write_check(phys, old, new, width)` — the same
hook every `psx_write_*_raw` path uses. `br2_st8p/16p/32p` inherit coverage
via `br2_stN`.

Verified: `psx_write_word_raw`/`psx_write_half_raw`/`psx_write_byte_raw`
scratchpad arms **already** called the hook (memory.c:1845/1986/2337) —
generated-code and interpreter stores were never blind; only the clean-C
`br2_st*` path was. With `wtrace_trans_range` armed on
`0x1F800000..0x1F800400`, scratchpad writes now appear with full context
(pc/ra/sp/func/frame).

**Remaining known gap (documented, not a regression):** hand-written
clean-C ports also store via raw `*(T*)guest_at(a) = v` and per-file
`GS8/GS16/GS32` lvalue macros (e.g. `game/action.c`, thousands of sites).
Those cannot be hooked per-store without mprotect; they are covered by the
existing `gwatch` mprotect watch, which already maps scratchpad pages
(`guest_watch.c` GW_SCRATCH_PHYS). If wtrace-level visibility into *those*
stores is ever needed, the faithful answer is routing the remaining macros
through `br2_st*` — a large mechanical port cleanup, not done here.

## 2. Reproduction (this session)

3 fresh instances, ports 19960-19962, new binary, mash-driven:

| port | result | wild dispatch addr |
|------|--------|--------------------|
| 19960 | FAIL-FAST frame 2407 | `0x1F800028` (known signature) |
| 19961 | FAIL-FAST | `0x1F800028` |
| 19962 | FAIL-FAST | `0x00080000` (variant) |

All three: `ra=0xBFC06694`, `a0=0x00000028`, `a1=0x801D07F4/0x801D084C`.

## 3. New forensic evidence (post-mortem, halted debug servers)

From `psx_last_run_report.json` (19960) + live RAM reads:

- **`interp_unsupported`**: the dirty-RAM interpreter ran a block at guest
  `0x00080000` (phys `0x80000`) for 7 instructions, then aborted on
  `insn=0x412240A6` ("COP0 op", undecodable — the word is data). RAM at
  phys `0x80000` confirmed **data, not code**. Block entry had
  `entry_ra=0xBFC06694`, `entry_sp=0x801FFFB0` (kernel stack top).
- **Whole game runs under one `exec`.** `ra=0xBFC06694` in *every* one of
  20,687 irqctx_ring entries — the interrupted PC (`0x8019A600/0x8019A648`,
  the CD poll loop `br2eu_func_8019A5D8`) sits under `exec`'s `jalr` for the
  entire session (tail-call tree keeps `ra` unchanged). `exec` is *not*
  reached via A0-call 0x43 during gameplay (bioscall ring: no index 67) —
  it is the startup context-jump into the game main loop.
- **No IRQ near the crash.** irqctx_ring tail = frame 2039; crash frame
  2407. The mash logged `FRAME STALL` at ~2040 — the guest stopped
  advancing frames (CD load wedge), host frame counter kept counting.
  SR at crash = `0x40000401` (IEc=1) yet zero IRQ deliveries for ~370
  frames → the IRQ-resume theory does **not** explain this instance.
- **Kernel save/restore verified correct.** Disassembled the live kernel
  exception path (vector `0x80000080` → phys `0x27AC`): register save at
  `0x8000285C..` writes block+(k0=base+8) offsets; `ReturnFromException`
  restore at `0x800029CC..0x80002A7C` reads the same layout through
  `k1=*(0x108); k1=*k1; k1+=8`. Save/restore are symmetric — t2 lands at
  block+48 both ways. No +4 mismatch in the guest code itself.
- **Scratchpad ctx dump** (post-crash): `0x1F8003D0` holds
  `0x801B1C30, 0x1F800028, 0x801E6150, 0` — i.e. the wild value
  `0x1F800028` is a scratchpad self-pointer stored as a struct field.
- **CD state at wedge**: `reading=1`, `read_delay=25951`,
  `ring_dropped=36`, `ring_partial=1029`, `irq_present_late=1971`,
  `pending.cmd=0x09 phase=1`. The overlay/fight CD read was still in
  flight (or stuck) when the fatal dispatch fired.

## 4. Root-cause status (ranked hypotheses)

**H1 — Exec jumped into not-yet-loaded overlay data (leading).**
`exec(header)` does `lw t2,0(a0); jalr t2` on `header->pc`. The interpreter
executing *data* at `0x00080000` under `ra=BFC06694` is exactly what an
`exec` into an unloaded/corrupt overlay entry looks like; variant 19962
(`addr=0x00080000`) is the same bad `header->pc` caught one step earlier at
dispatch. Fight-entry = overlay CD-load window; wedge dumps show the CD
read still active with ring drops. If `header->pc` (or the header itself)
is fine on HW because the load completes first, this is a **CD/IRQ
delivery-ordering** faithful-core bug — squarely RULE -1 territory.

**H2 — Struct/jump-table field read at wrong offset (+4 family).**
`0x1F800028` is a scratchpad pointer consumed as a code target; consistent
with a ctx/header field being read one word off (the prior proof's "+4"
finding). Would also explain variant addresses. Not yet tied to a specific
instruction.

**Ruled out for this instance:** IRQ-mid-`exec` resume corruption — no IRQ
was delivered in the ~370 frames preceding the fatal dispatch, and the
guest kernel save/restore layout is verified symmetric.

**Next instrumentation that would discriminate H1 vs H2:** log every
`exec` invocation (a0 + header fields pc/gp/sp/bss) via the debug server —
a `bioscall`-adjacent ring already exists for A0/B0/C0; exec enters through
the kernel-call gate so a PC-watch on `0xBFC06634` entry would capture
`a0`/`[a0]` per call. On the next wedge, compare `header->pc` against the
CD-read completion state.

## 5. Files changed

- `src/clean_bridge.c` — `br2_st8/16/32` route direct-pointer stores
  through `debug_server_trace_write_check` (the instrumentation fix).

## 6. Verification

- `cmake --build build -j8` clean; `psx-runtime` target rebuilt
  (clean_bridge.c.o + BloodyRoar2_Recompiled @ 03:38).
- wtrace_trans_range on `0x1F800000..0x1F800400` returns `ok` and captures
  scratchpad writes with pc/ra/sp/func/frame context (verified live on
  port 19961 pre-relaunch and post-fix plumbing on 19960-19962).
- 3/3 repro instances produced the crash signature post-fix — the fix is
  instrumentation-only and does not mask the bug (as intended).
