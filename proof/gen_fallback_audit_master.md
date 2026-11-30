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

## FINAL — first completely-clean audit (0ece72a1, 2026-11-30)

`gen_fallback_full` **total=0 distinct=0 across the entire :4588 run** on
the definitive binary (HEAD + regwin ports + task_cb restore). First audit
with zero generated-fallback dispatches in any phase.

### PC=0 family — CLOSED (three root causes, same bug class)

All three were bad mid-function/CPS-piece callback addresses or ABI
mismatches stored into the task system; each fresh-entered past the
prologue and the shared epilogue popped `ra=0` off the CallCtx stack:

- `4c34d24f` — `task_spawn_var_b` stored CPS tail piece `0x8014aee0`
  instead of entry `0x8014aae0` (sprite-task tick cb).
- `3f4603a2` — `options_menu_alloc` stored piece `0x8015B810` of
  `menu_stepper_row_dispatch`; ported as `task_cb_8015b810` reproducing
  the piece's observable effect (helper call + v0=0).
- `4b7e11f1` — `task_packet_emit` cb typo `0x8014dbd8`→`0x8013dbd8`.
- `c1989f07` — `task_invoke` ABI: `sprite_record_tick` takes guest u32
  `rec`, was missing from the guest-u32 case list → host pointer
  truncation → tag-scan wedge (not PC=0 but same invoke path).

### Residual fallback surface — CLEARED

- `0x8013583C/48/98` regwin gap fns → clean ports `regwin_init_sh2`,
  `regwin_init_0c_dc`, `regwin_init_0c_114` (0ece72a1).
- `0x801AE7F8/0x801AF97C/0x801AF9B0` attract-exit burst → cleared earlier
  by 5d995f53; not observed on any post-fix run.

### Coverage verified on final binary

- fb_audit :4588: attract → title → mode-menu → arcade-fight →
  post-arcade → back-to-menu → options — total=0 everywhere.
- versus fight: full match cycle (versus_nav_final + mash), gs=8 ph=8,
  match completed, total=0.
- options menu: gs=11 system_config_menu_b sustained, piece-cb ticks,
  total=0, no PC=0.
- arcade long-tail (:4595): repeated fight → gs=9 results →
  char-select cycles, total=0 (in progress at write time).

### DIAG cleanup (8b2b0ebc)

VECWR×3 (memory.c) + VECGA (clean_bridge.c) fprintf hunt reverted —
root cause (fighter+0xbc NULL, 5ec74ec5) closed; vector-page
observability remains via debug_server_trace_write_check /
parity_trace_note_write rings. PSX_SHELLWIN_INTERP probe kept dormant
(env-gated, default-off) until class-B exception-return pc=0 is
root-caused.

### Remaining before generated/ removal

Coverage-proven ≠ reachability-proven: generated/ stays linked as the
fallback for unported functions on uncovered paths (boss/ending
sequences, versus battle-type=4, memcard save). Removal is a build-flag
flip once a full-mode sweep shows total=0 everywhere.

### debug_server snprintf smash — CLOSED (e4127011)

Peer root-caused 9 identical SIGSEGVs (PC=LR=0x2c22... = JSON text as
code ptr): every `pos += snprintf(buf+pos, SIZE-pos, ...)` append loop
lacked a bounds clamp — snprintf returns would-be length, so once pos
crossed sizeof(buf) the size arg underflowed and snprintf wrote
unbounded. Stack-buf handlers (kctx_escape/badctx/wildfn_ring) smashed
the stack directly; ~10 malloc'd handlers overflowed the heap. Trigger:
death_dump.py hammering all rings cap=64 on corpses.

Fix: `pos > SIZE - margin) break` guard (existing gp_call_ring idiom)
added to the 10 unbounded accumulators — fntrace_armed, kctx_escape,
badctx, wildfn, ctxepc, gpu_opcodes, gte_state x2, wtrace_ranges,
overlay_dump. Count-proportional mallocs, range-clamped frame handlers,
exact-fit hex buffers, and already-guarded loops audited safe.

Verified: :4600 fresh binary, ~840 ring dumps (30 rounds x ~28 cmds,
cap=64) zero crashes, all valid JSON; wildfn_ring truncates at ~3.8KB.
Peer independently reproduced + confirmed clean. fb_audit re-run on
:4600 (e4127011) in progress — first full-phase audit on the final
binary including the debug-server fix.

## versus battle-type=4 (0x1f80009b=4) — options-write path PROVEN

Instance :4600 (e4127011+), reached OPTIONS (gs=11) via fb_audit-style nav.
Decoded live stepper desc by scanning guest RAM for cb u32 0x8015bdc0
(dialog_sel_dispatch_wide) -> desc @0x1fff40, cb field @+0x0c, max=0xb,
sel parked @+8 ==1, sel==1 counter @+0x14.

Edge injection: press() edges racy (~1-frame window). Deterministic
alternative verified — write_ram the edge word 0x1f80007e directly in a
tight loop; menu polls once/frame so spam lands reliably. Edge 0x2000
(=press-mask 0xDFFF) steps sel1 counter; counter==3 fires dlg_code==3 ->
g[0x9b]=4 WRITE confirmed (state read (11,1,4,0)). gen_fallback_full
total=0 throughout — dialog_sel_dispatch_wide sel1/dlg3 branch executes
clean-source.

Residual gap: options->versus FIGHT entry (gs=8 ph=0xf0) not yet reached.
Poking g+0x68=0xe0 (memcard slot0 flag) + START/CROSS/UP/DOWN edge spam
did not exit options; likely needs row-select+confirm sequence or
versus char-select records. Peer tracing step_arg/wait-loop consumer.
Normal versus fight already covered by versus_fight_mash lane.

## versus battle-type=4 FIGHT — CONFIRMED RUNNING CLEAN (:4600)

Full path executed: options sel1 counter->3 latched g[0x9b]=4 (write_ram
edge injection, deterministic); exited options via rotating real-button
sweep (gs 11->5); attract gs=6 -> START skip -> versus init gs=8
ph=0xf1->4->8 with 9b=4 preserved globally; versus_fight_mash drove
char-select -> FIGHT at frame 331820, sustained ~145fps mashing.
gen_fallback_full total=0 throughout — versus bt=4 fight executes
clean-source.

Correction to earlier note: sel1 arm's (&0xe0)->mc_slot_action+gs8/f0 is
the in-options confirm path needing real memcard/slot1 flags (unreachable
headless); the actual versus entry latches 9b globally then enters via
mode-menu->attract->versus. mc_slot_action case-4 remains the only
uncovered branch in this family (needs slot1 pressed or card flag).
