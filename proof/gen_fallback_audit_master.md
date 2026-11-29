# gen_fallback_full audit — master build, all reachable modes

Date: 2026-11-29. Branch: agent/devin-fb-clean (worktree br2-wt-devin-fb,
base master 00fb9d4d). Build: RelWithDebInfo + PSX_DEBUG_TOOLS, EU disc
(SLES-01722), headless, `--game game_1pad.toml`.

## Method

`tools/fb_audit.py <port> <log>` snapshots the `gen_fallback_full`
debug-server histogram per navigation phase and diffs for new generated
addresses. Master build has the 8 `cpst_8019a00c` CPS rows RETIRED
(commit 14cf58af), so every generated fallback observed is residual
surface, not in-flight port work.

## Result

`gen_fallback_full`: **total=10, distinct=9** after ~212k frames:

- `0x8019A00C/038/040/048/050/058/060/074` ×1 each — the retired
  `cpst_8019a00c` (cd_cmd_sequence) piece-entries, dispatched once during
  CD init. Expected residual until the f3117 bail-unwind fix lands and
  the rows are re-enabled.
- `0x000000B0` ×2 — dispatch into the low-memory exception-vector stub
  area (phys 0xB0 = `li t0,0x2AA0; break`-family vector stub written by
  the kernel VECWR path). Both clean and generated dispatch decline it;
  the dirty-RAM interpreter executes the stub faithfully. Benign.

Everything else reached (boot → CD init → attract demo loop) runs clean.
Deeper modes (title → fight) are unreachable on master until the shared
bail-unwind bug is fixed — see below.

## Sharpened metric (commit 7de8a3e1)

`gen_fallback_full` now counts only dispatches that actually executed a
generated `br2eu_func_*` body (`dispatch_compiled` returned 1); clean
declines that fall through to the faithful dirty-RAM interpreter are no
longer counted. Re-run on a fresh boot: **total=8, distinct=8** — exactly
the `cpst_8019a00c` piece entries. The `0xB0` exception-vector stub was
interp-handled all along, not generated fallback. Post-fix goal metric:
`gen_fallback_full` total = 0.

## Attract soft-wedge = f3117 family (shared root cause)

The master build does not hard-crash; it soft-wedges in attract (gs=6,
guest PC parked at BIOS idle 0xBFC05E08, CD ring overflowing with an
unconsumed demo stream). `call_bail` ledger on the wedged instance is
byte-identical to the peer's f3117 signature:

    bail_first=1 first_frame=3117 last_fn=0x80192634 (cd_cmd_queue_load)
    wild_pc=0xBFC06694 site_ra=0x000029CC drops=10 unwinds=1 flattened=1

Bisection on the master build:

- `PSX_NO_CLEAN=1` → zero bails, attract runs normally ⇒ trigger is the
  clean-port surface, not generated code.
- `PSX_NO_CPS=1` (cps_ pieces disabled, named ports still clean) → still
  bails ⇒ trigger is named clean-port dispatch depth, not CPS rows.
- CD-band excludes do not help ⇒ not a single hot function.

## Peer-owned root cause (devin-f3117 lane)

Instrumented bail site shows the contract was
`psx_dispatch_call(entry, ret=0xBFC06694)` and `entry_fn=0x801FF3E0` —
a stack address read as `ctx[0]` by `func_1FC06634` (BIOS SwitchContext)
via its `jalr t2`. Full-RAM scan finds `0x801FF3E0` stored at exactly
one place: phys `0x000028`, inside the low-memory kernel data struct
(vectors begin at 0x80). All static `jal 0xBFC06634` callers pass valid
ctx pointers, so the ctx argument itself was misresolved — a
register/dispatch-side corruption, not a poisoned ctx slot.

Value-filtered `gwatch` (new `vlo`/`vhi` params, commit 0369257a) over
frames 77–4089 recorded every stack-value write to the kernel pages:
only legit IRQ-handler (`0x27AC` via `0xBFC207A8/C`) and kernel
trampoline (`0x2860`/`0x3554`, `0xBFC20834`/`0x2818`) TCB saves — **no
write ever targets a ctx entry slot**, confirming the misresolution
model.

## Clean-C bail discipline audit (this branch)

Audited all 66 `br2_irq_poll` call sites plus every `for(;;)`/`while`
loop containing `br2_call_generated`/`br2_call_clean`: every unbounded
guest-state poll now tests `br2_bail_pending()` and abandons the guest
frame. The single gap found — `scene_node_walk`'s opcode≥17 self-loop in
`game/gfx.c` — is fixed in fdcf414b. Bounded loops (cell counters,
retry counts) terminate regardless of callback no-ops and were verified
case-by-case.

## Rename sweep (this branch)

`game/save.c`: 50 `FUN_<addr>` leaf stubs renamed to semantic names
(`mcslotop_*`, `rec_*`, `mc_*`, `ret_zero_*`…) — commit 296080bd,
`renames.map`/`fnmap.c`/`clean_table.c` regenerated, build+boot verified.
Remaining `FUN_` symbols are deliberate CPS-frame ABI wrappers in
`bind.c` or references to them; `LAB_`/`cps_`/`cpst_` names are
structural (dispatch is address-keyed).

## Update — attract-exit burst cleared (commit 5d995f53)
- Ported op_u32_idx_copy_ctx (0x801AE7F8), op_call_rtps3_t_a/b (0x801AF97C/80) in game/save.c
- 0x801AF9B0 = post-jal continuation inside 0x801AF980 body (no separate port needed)
- Live verify :4490: [after-attract-exit] total=0 distinct=0 — the ×306 burst is GONE
- Also committed 8c4e98ae: regwin_init_40 (0x80135740, twin of regwin_init_dc)
- Remaining observed surface: sprite_record_tick CPS pieces (0x8014AEEC/EF4 — possible mid-fn thread entry, peer investigating); versus/options coverage gated on PC=0 flake fix (peer owns)
