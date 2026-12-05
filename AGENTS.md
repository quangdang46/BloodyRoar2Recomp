# AGENTS.md — Bloody Roar 2 clean-room RE mission

> Read `psxrecomp/CLAUDE.md` first — it is the faithful-core constitution
> (Architecture A locked, no interpreter, no stubs, LLE baseline). This file
> is the **project mission + workflow** that sits above it.
> Canonical objective docs: `docs/project/GOALS.md`, `ROADMAP.md`,
> `PROGRESS.md` — read them for the *what/why*; this file is the *how*.

---

## 0. THE MISSION (non-negotiable)

**Reverse-engineer Bloody Roar 2 (PSX / SLES-01722) into ONE clean,
readable, fully-working C source tree.**

The deliverable is **clean source code** — real filenames, real function
names, real types, readable control flow — that reproduces the game exactly
and **runs every feature**. It is NOT:

- ❌ the raw recompiler output in `generated/` (that is "encode" — machine
  transliteration, not a source you can read or maintain),
- ❌ documentation/markdown instead of code,
- ❌ stubs, `return 0` guesses, or half-ported functions,
- ❌ a second parallel source tree — there is **ONE** source of truth.

`generated/` is a **temporary authoritative fallback** only for functions
not yet faithfully ported to clean C. The long-term goal is to drive
`generated/` to zero load-bearing coverage by porting every subsystem into
`game/*.c`.

---

## 1. SOURCE LAYOUT — know which tree is which

| Path | Role | Editable? |
|------|------|-----------|
| `game/*.c`, `game/*.h` | **THE clean source.** The deliverable. Real names (`cd_file_pump`, `action_commit`, `anim_lerp_vec3`…). | ✅ yes — this is the work |
| `generated/SLES_017.22_full_*.c` | Recompiler raw output (MIPS→C). NOT the deliverable. | ❌ never hand-edit (fix the recompiler, not the output) |
| `src/clean_table.c` | Auto-generated dispatch: guest addr → clean fn. | ⚠️ regenerate only, never hand-edit |
| `game/fnmap.c` | Auto-generated guest-addr → host-fn map. | ⚠️ regenerate only |
| `game/renames.map` | guest addr → clean name (`80126870 cd_file_pump`). | ✅ the naming authority |
| `psxrecomp/` | The recomp runtime + recompiled BIOS + hardware sim. | per CLAUDE.md |

`game/` currently holds ~63K LOC of clean C across the subsystems:
`action.c`, `ani.c`, `battle.c`, `bind.c`, `cd.c`, `ev.c`, `fight.c`,
`fnmap.c`, `game.c`, `gfx.c`, `menu.c`, `resolve.c`, `save.c`, `vm.c`.

---

## 2. MANDATORY: ALWAYS SPAWN SUBAGENTS IN PARALLEL

**Every RE task is parallelized across subagents. Do not serialize work
that can run concurrently.** The user has explicitly required this — it is
the default, not an optimization.

### How to orchestrate

- **Partition by disjoint scope** so subagents never write the same file:
  one subagent per subsystem file (`cd.c`, `battle.c`, `save.c`, `ev.c`,
  `vm.c`, `gfx.c`, `menu.c`, `ani.c`, `action.c`, `fight.c`), or by guest
  address range, or by task type ("port clean" vs "runtime-verify").
- **Launch them in parallel** (`run_subagent` with `is_background=true`),
  then collect results. Keep scopes non-overlapping.
- **Each subagent prompt must be self-contained** — they cannot see this
  conversation. Always include:
  - the exact guest address(es) / function(s) to port,
  - the target `game/*.c` file and the naming convention (`renames.map`),
  - the build command and the headless debug command,
  - the delegation rule (§4) and the no-stub rule (§5),
  - that `generated/` is read-only reference, and
  - that they must verify at runtime, not just compile.

### Suggested parallel workstreams (pick per session)

1. **Port-clean sweeps** — one subagent per `game/*.c` subsystem, converting
   remaining `FUN_`/`LAB_`/`DAT_` bodies to faithful clean C.
2. **Runtime-verification agents** — one per subsystem, driving the headless
   debug server to prove the ported path actually executes (frame advance,
   correct MMIO, IRQ delivery, no livelock).
3. **Debugger/diagnosis agents** — one per active stall (e.g. the current
   CD seek-complete wait), tracing the exact guest path with the debug
   commands in §6.

---

## 3. THE CLEAN-PORT WORKFLOW (the established pattern)

For each guest function you port:

1. **Find the guest address** — `game/renames.map` and `game/fnmap.c` map
   addresses ↔ names. `generated/SLES_017.22_full_*.c` has the raw body for
   reference (read-only).
2. **Write clean C** in the right `game/*.c` file. Use a real name, real
   types, real control flow. Match surrounding conventions (the file already
   uses `guest_at`, `DB32`, `br2_st32`, `call_guest`, `bios_svc`, etc.).
3. **If the body can't yet be faithful** — a blocking wait, live guest `sp`,
   IRQ-timing, or deferred-coroutine interaction — **delegate the whole body
   to generated** instead of guessing (see §4).
4. **Regenerate the dispatch table:**
   ```
   python3 game/gen_clean_table.py     # rewrites src/clean_table.c
   ```
   It auto-skips any address whose clean body calls `br2_call_generated`,
   so generated callers dispatch straight to the generated body (no
   wrap→clean→generated recursion).
5. **Build:**
   ```
   cd build && cmake --build . -j8
   ```
6. **Verify at runtime** (§6) — compile-clean is NOT proof. The game must
   actually run the path.

---

## 4. THE DELEGATION RULE (why `br2_call_generated` exists)

When clean C cannot yet reproduce the guest semantics faithfully, the
correct move is **not** a guessed port — it is:

```c
uint32_t my_fn(uint32_t a0, uint32_t a1)
{
    return br2_call_generated(0x<guest_addr>, a0, a1, 0, 0);
}
```

This is already the established pattern for the hard cases:
`cd_init_session`, `cd_cmd_issue`, `cd_result_wait_a/b`, `cd_read_open`,
`cd_file_load_sm`, `cd_file_read_seq`, `cd_seek_complete_poll`,
`cd_mode_apply_deferred`, …

**Why it works:** the generated body runs real MIPS→C with
`psx_check_interrupts_at` at every basic-block boundary and a live guest
resume PC. Clean-C `while`+`br2_irq_poll` loops cannot supply that resume
PC, so the **deferred-interrupt coroutine starves** (CD `cd_ctx_restore→
cd_chan_full_init→cd_intc_dispatch`, kernel threads, etc.) and BIOS event
flags never get delivered → infinite `TestEvent` spins. Delegation is the
faithful choice until the clean port can express the same per-block
interrupt/guest-state behavior.

A delegated function is **not finished** — it is "generated-authoritative,
clean wrapper pending". Track it for later faithful porting.

> **⚠ UNSAFE PORT PATTERN — do not reconstruct guest CPS frames around BIOS
> services.** A clean port that rebuilds a whole guest function's prologue
> (DI/EI crit sections, `$ra`-cell saves, kernel-object setup) and then
> tail-calls BIOS services via `bios_svc6(...)` + `call_guest(0x80199fe0)`
> + a synthetic `br2_guest_ra_set(<jal-link>)` token is **NOT faithful** and
> has broken versus boot twice (commit `13576ce` reverted `cd_cmd_sequence`,
> `cd_kobj_init_a/b`, `cd_subsys_init_full`, `cd_mode_reset_seq`,
> `cd_mode_apply_seq`, `cd_chan_init_trio`). The generated CPS frame supplies
> a live `$ra` caller-token **and** live `a0–a3` forwarding that clean C
> cannot reproduce; OpenBIOS kernel-object/event services (`B0/0x57`,
> `B0/0x15`, `B0/0x12`, event flags) reject or misbehave → deterministic
> `FAIL-FAST unknown dispatch` or a `TestEvent` livelock. **Rule:** a port is
> safe only if it is (a) pure guest logic with no BIOS/kernel boundary, or
> (b) a *thin* trampoline that forwards straight to `bios_svc6` exactly like
> the guest `FUN_…` trampoline does (see `game/bind.c` `FUN_8019b380` =
> `bios_svc6(0xb0,0x08,…)`, and `bind_bios_call_live` which manages
> `cpu->gpr[31]` per-jal). Anything that *sequences* BIOS kernel calls inside
> a reconstructed guest frame stays `br2_call_generated`.

---

## 5. NO STUBS — the constitution applies here too

- Never `return 0;`, `return 1;`, `// TODO`, `// FIXME`, `// for now`.
- A function is either faithful clean C or an explicit
  `br2_call_generated` delegation. Nothing in between.
- Never write a "host pointer where a guest address is expected" port —
  `guest_at(x)` returns a **host arena pointer**, but generated callees and
  `cd_cmd_issue`-style functions treat the value as a **guest address**.
  Passing `guest_at(...)` into generated code reads garbage (this caused
  the `[0,0,0]` SetLoc livelock). Keep guest addresses as guest addresses
  end-to-end, or delegate.
- MMIO cells (`0x1F801xxx`, `0x1F8010C0`-family DMA regs) must go through
  `br2_ld*`/`br2_st*`/`br2_st32p`, never raw `guest_at` double-deref (the
  flat `0x1f800xxx` scratch mirror is not hardware).

---

## 6. RUNTIME VERIFICATION — the only proof

Compile-clean ≠ working. Verify against the real disc:

```
./build/BloodyRoar2_Recompiled \
    --disc /Users/tranquangdang21/Projects/bloody-roar-2/Game.cue \
    --debug-port 4370 --headless
```

Debug server `127.0.0.1:4370` (JSON lines). High-value commands:

- `frame`, `cdrom_state`, `cdrom_command_history`, `cdrom_trace_dump`,
  `cdrom_timing_dump` — CD path
- `bioscall_dump`, `bios_svc_trace` — BIOS syscall histogram (e.g. B0:11
  TestEvent spin vs B0:07 DeliverEvent)
- `mem_words {"addr":"0x801bcb24","count":8}` — guest RAM
- `sp_ring`, `dispatch_tail`, `fn_entry_tail`, `fn_stats` — call stacks /
  hot functions
- `irq_state`, `fntrace_arm`/`fntrace_dump`, `pc_probe_arm` — IRQ + PC probes

A port is **done** only when the game observably advances through it
(frames increase, correct sectors/data, no command storm, reaches the next
phase). "It compiled" and "it returns plausible values" are not done.

---

## 7. GIT

- Writable remote: **`mine`** → `github.com/quangdang46/BloodyRoar2Recomp.git`
  (`git push mine master`). `origin` is upstream reference — do not push.
- Commit real implementation changes; keep copyrighted disc assets out of
  the repo (see `ASSET_POLICY.md`).
- Match existing commit style: concise message focused on **why**.

---

## 8. CURRENT STATE & PRIORITIES

- `game/` clean tree is substantial (~63K LOC) but `generated/` is still
  load-bearing for many paths — **expanding clean coverage is the mission.**
- CD-ROM path delivers byte-exact Mode-2/XA data (right LBA/mode/sector slices
  verified vs `Game.bin`). **FMV/streaming wedge FIXED** (commit `be17669`,
  `proof/cd_dispatch_localization.md`): the tile/FMV stream and transient file
  loads SHARE the CD scratch arena `0x80010000`. `tile_stream_open`→
  `cd_dir_table_set` puts the 32-slot channel-entry table there; file loads
  (`cd_file_load_sm`→`cd_read_issue`→`cd_read_setup`→`bcb84`) DMA payload into
  the same arena and overwrite live descriptor `+4`/`+6` sequence tags →
  `cd_mc_state_machine`'s `u16@+6==u16@+4+1` gate never passes → producer
  starves → MDEC/FMV wedges. Root cause was NOT the arena sharing (intentional)
  nor delivery (byte-exact) — it was `cdrom_cycles_to_irq()` under-advertising
  the armed i_stat-bit2 presentation deadline to the fast chunker: it tested
  live `irq_flag`, but `present_cdrom_irq()` raises for `s_irq_i_stat_reason`
  while `s_irq_i_stat_armed`. A HINTSTS ack inside the 5000-cycle present
  window zeroed `irq_flag` without cancelling the owed presentation → chunks
  stepped up to `PSX_DEADLINE_HARD_CAP` (16384) cycles over the CD IRQ boundary
  → the deferred command-issue/stream-completion path missed its doorbell.
  Fix: deadline predicate now matches `present_cdrom_irq` exactly, plus
  due-now coverage (queued cmd / XA+CD-DA data-end / lid) and `cdda_delay`.
  Verified: `irq_present_max_late` 15539→0 cycles; fast instances clean past
  the ~frame-5556 wedge (75k+ frames) matching conservative control.
  `cd_response_pump` pc_probe "0 hits" was a FALSE NEGATIVE (clean-ported
  host C); `cd_result_wait_b` does the same callback dispatch synchronously.
- After CD stabilizes: continue clean-port sweeps across fighters,
  animation (`.ANI`/`.ACT`), the event/script VM, combat, input, memory
  card, and timing — until `generated/` is no longer required at runtime.

### Session update (arcade combat + delegation audit)

- **Arcade combat is REAL** (`proof/arcade_combat_verified.md`): P2 fighter
  ctrl (`0x1f8001f0`, stride `0x108`, `FC_FOE=+0x2c` cross-linked to P1
  `0x1f8000e8`) mutates every frame with ZERO pad-2 input → CPU-driven live
  fighter. `battle+0xb6==0` is the arcade single-player-vs-CPU phase
  encoding, NOT a missing opponent (versus uses the same ctrls/engine).
  Versus instance cycles real round phases (`b4b6` `00030003`→`00050014`→
  `00010011`). Earlier "no CPU-input synthesizer" proofs applied to the
  pre-fix hard-wedge, now resolved.
- **Bug fix `475e316`**: `player_name_entry` called `intro_movie_state()`
  with no arg; guest passes `a0=0`. Dropped param → returned 0 forever →
  `gs=9` wedge. Now name-entry progresses and arcade battles cycle
  `gs=8→9→5→8`.
- **Delegation audit** (`proof/delegation_wrapper_audit.md`): all 55
  whole-function `br2_call_generated` wrappers classified — 53/55 correctly
  MUST-DELEGATE per §4; only 2 borderline CD candidates (`cd_channel_table_
  init` `0x801A36F0`, `cd_dma_xfer_start` `0x8019b89c`), both complex MMIO/
  table fns that work correctly delegated. **Easy-wrapper surface exhausted.**
- **Real frontier** (corrected measure): the ~2586 raw `br2eu_func_*`
  generated entries are mostly CPS **split-fragments**, not logical fns.
  The true unported surface = **~101 `jal`-target fns** lacking clean_table
  coverage: ~55 correctly-delegated IRQ/CD/device fns + **~45 unnamed fns**
  (the real port targets). Easy unnamed leaves now ported; remaining are
  large (38-67 blk) or IRQ/CD-bound. Attack per-subsystem, NOT wrappers.
- **⚠ Background subagents stall on exec approvals** — `is_background=true`
  auto-denies tool approval, so build/launch/debug-server work hangs. Run
  port/verify sweeps as FOREGROUND (`is_background=false`) or do them
  directly. (Two bg agents produced zero output over many turns.)
- **Kill orphaned headless instances** — dozens of `BloodyRoar2_Recompiled`
  zombies (old `disc/` path, hours-old) starve the CPU and crawl build/
  verify cycles. Check `ps aux | grep BloodyRoar` and kill stale PIDs.

### Session update 2 (mode wedges SOLVED + versus combat restored)

- **Mode sweep** (`proof/non_arcade_mode_sweep.md`): ATTRACT demo + OPTIONS
  menu healthy. Corrected active-low pad map (old notes hit L1/L2/R1/R2):
  UP `0xFFEF` DOWN `0xFFBF` LEFT `0xFF7F` RIGHT `0xFFDF` SELECT `0xFFFE`.
- **WEDGE-A SOLVED `e9be0fe`**: `hud_state_machine` poll loop passed
  `frame_tick((intptr_t)guest_at(0x1f800000))` — a HOST pointer that
  `frame_tick` re-resolves via `guest_at()` → pad edge words wrote to a
  phantom slot → `afterdraw` gate never saw input → infinite poll. THE
  guest-vs-host pointer bug class (see §5). Fixed: pass guest const
  `0x1f800000`. NOTE: `pending {cmd:0x09,phase:1}` in cdrom_state is a
  COMPLETED Pause's stale residue (`active=0`), NOT a stuck command.
- **WEDGE-B / versus regression SOLVED `d20db90`**: `apply()` in action.c
  ran `.ACT` once-relocation BEFORE cursor-share; generated does it AFTER.
  Wrong order corrupted `field1` count → broke `ev5_action_select` gate →
  infinite `[EV5][EV2][EV1]` event loop → `gs=8 ph=8` freeze. Reordered to
  match generated. **Versus combat restored: 157k+ frames real fight**
  (was wedged ~frame 52k). `9c92faf` also added faithful `motion+0x84`
  next-pc mirror in ev_stream_dispatch.
- **Ports landed**: `cmd_queue_slot_next`, `scroll_offset_y_get`,
  `task_packet_emit`, `empty_leaf_e`, EV46 camera-op family (13 fns),
  `ev_stream_dispatch` +0x84. clean_table now ~1342 wrappers.
- **Remaining known issue**: mode `(1,4)` may still hit a separate CD
  `pending 0x09` starvation variant (`proof/cd_deferred_coroutine_
  starvation.md`) — distinct from the solved frame_tick wedge; needs its
  own look. Versus/arcade/attract/options are the verified-good modes.

### Session update 3 (coverage + faithfulness sweep — ROW5/ATTRACT fixed)

- **Mode sweep re-verified** (`proof/post_d11b51d_mode_verify.md`):
  VERSUS, ARCADE, row1, OPTIONS, ATTRACT all WORK on current master.
  ATTRACT reached 184k+ frames no freeze (f1d0894/800e54c foe-NULL +
  guard-removal fixes hold). ROW5 select now completes (records +0x24
  promote 0→1→2). **Only ROW3 `(1,4)` still wedges.**
- **Faithfulness bug class — defensive guards the guest lacks.** Clean
  ports added NULL/zero guards on guest pointers/values the generated MIPS
  dereferences unconditionally → divergence → freezes. `guest_at(x)` NEVER
  returns NULL (guest addr 0 = arena base = guest RAM[0]). Two sub-patterns:
  dead `if(guest_at()==NULL)` (benign) vs LIVE `x ? guest_at(x) : NULL` /
  `if(x==0)return` on a guest-address u32 the guest derefs anyway (BUG).
  Audited ani/cd/gfx/resolve/fight/game — all suspects verified FAITHFUL
  (guest libc string/memset fns DO have real arg null-checks; confirmed vs
  generated). The foe-NULL `.ACT` corruption (f1d0894) was the real instance.
- **Faithfulness bug class — MIPS `div` vs C `/`.** Guest `div` by zero
  yields LO=(dividend<0)?1:-1, NO trap; C `/` SIGFPEs. Added
  `mips_div_lo(num,den)` helper in `game/resolve.c` and applied at
  `keyframe_blend_apply` (@0x801859F8) + 8 `trig_*` sites (divisor
  `field24+4000`). Idiom elsewhere: `den!=0 ? n/den : (n>=0?-1:1)`.
  Verify each `/` site against generated before assuming it's a guest div.
- **ROW5 wedge FIXED `d11b51d`**: `fighter_spawn_setup` mode-3 had inverted
  compare — guest `beq +0x24==0 → merge`, clean had `!=0`. Pad-bit merge
  never ran → rec+0x24 never seeded → select deadlock.
- **ROW3 wedge — RESOLVED, was a REAL bug `b88ea82`** (supersedes the earlier
  "faithful, input-layer gap" verdict in `proof/hud_state_machine_row3_wedge.md`
  and `proof/row3_b6_phase_arm_trace.md` — those were WRONG): `hud_state_machine`
  `mode1body` (game/save.c) was missing the guest's unconditional `mode=2`
  delay-slot store at `0x8016F100` (`sw $t5,0x98($sp)`); clean wrote `mode=0`
  only on the `sp48!=0` path, so `sp48==0` left `mode==1` → infinite
  `modechk→mode1body` loop at tally `dat1=0x0b`. Fix: `mode=2` before the
  sp48 test → `mode2sel→fp=0xf0→fp=0xff→return`. Verified: tally cycles
  `03→04→08→0b→03`. See `proof/mode_1_4_resolution.md`.
- **Mode (1,4) match-end — FAITHFUL, no bug** (`proof/mode_1_4_matchend.md`,
  `8a219f5`): matches DO end via `case 11` (menu.c ~7177), NOT the
  `vs_confirm_c` tail gate (menu.c ~7888) which legitimately never runs in
  the CPU/demo path. rounds-to-win=2 (`MB8(MB32(0x1f8000c0)+4)`); full cycle
  1-1→2-2 draw→3-2→tiebreak→victory seq→results→next match. `gs=8` persisting
  = versus-attract demo loop, correct. **ALL 6 menu modes now verified WORKING.**
- **Ports landed `1d252aa`**: `cd_dir_scan` (0x80197E28 — replaces live
  call_guest on media-rescan path), `gte_rtps3_sxy_pack_ctrl` (0x80194F40
  GTE leaf), `op_tag_F_set`/`op_tag_K_set`/`op_node_rebucket` (0x801A
  task/record region). clean_table ~1347 wrappers.
- **Port frontier now small** (per `a587b873` manifest): remaining =
  0x801A GTE cluster (54F8/5698/5878/5A0C — lwc2/swC2 bulk loops),
  0x801A2808/0x801A2EC8 (jalr fn-ptr via 0x801BE79C), delegates
  0x8013C9CC/0x801587C0 (large CPS emitters), 0x801A0520/05E0 (BIOS
  trampolines — §4 risk, skip). Easy surface essentially exhausted.
- **§4 UNLOCKED for two classes (session 5, through `4d347c4`)** — the
  "EXHAUSTED" verdict above was too pessimistic. Two mechanisms are now
  PROVEN faithful and portable a real class of delegates:
  1. **Poll loops**: `while(cond){ if(br2_bail_pending())return <ret>;
     br2_irq_poll(); <guest stores> }` — `br2_irq_poll` (clean_bridge.c:308)
     advances 256 guest cycles + fires pending IRQs, so IRQ/device-deadline
     completion IS delivered. Ports: `cd_cmd_state_reset` (145a52d),
     `cd_cmd_issue_b`/`cd_cmd_issue_c` (753d03d).
  2. **Nested `jal`**: `call_guest4(fn,a0,a1,a2,a3)` / `call_guest` /
     `br2_call_generated` reproduce a guest `jal` (a0-a3 + `$t0=fn` +
     nested `psx_dispatch_call`; callee `jr $ra` returns to the boundary →
     back to clean caller). Same mechanism battle.c uses for prim_task_run
     jalr. Ports: `cd_timer_read` (8663946), `cd_busy_wait` (9091c92 — even
     reproduces a guest printf frame via br2_guest_frame).
  clean_table was 1356 wrappers after those two unlocks.
- **§4 UNLOCKED for a THIRD class + the cascade (session 6, through
  `08f68a2`)** — the unlocks compound: as callees get clean-ported, their
  callers' `jal` targets become all-clean → more delegates become portable.
  Two more mechanisms proven:
  3. **Live `a1-a3` `jal` forwarding — `cd_jal(link,fn)`** (cd.c:63, static;
     clone of bind.c `bind_jal`): sets `gpr[31]=link`, dispatches via
     `clean_try_dispatch`→`psx_dispatch_call`, does NOT restore arg regs
     (callee leftovers preserved like real MIPS `jal`), no `$t0` write
     (correct for `jalr $v0`). Solves the case where a `jal` must forward
     live caller registers the callee will consume. `call_guest`/`call_guest4`
     restore args — use `cd_jal` when the guest relies on leftover a1-a3.
  4. **Live `cpu->gpr[]` as DATA** — clean C CAN read/write the guest
     register file for register-file→memory ops (e.g. `cd_ctx_save` stores
     gpr[16-31] to a ctx struct). The "no guest register file" assumption was
     wrong; `clean_cpu_state()->gpr[N]` is live at the call boundary.
     Port: `cd_ctx_save` (ee1d892). The paired `cd_ctx_restore` is NOT
     portable (needs `jr $ra`→mid-fn PC via `psx_restore_state_escape`).
  **Cascade ports landed (~20 this session)**: cd_cmd_state_reset,
  cd_cmd_issue_b/c, cd_timer_read, cd_busy_wait, cd_ctx_save,
  cd_mode_set_0e, cd_reg_bit40_ctrl, mc_date_serial_cmp, cd_cmd_queue_load,
  cd_queue_push, cd_queue_drain, cd_reg_stream_push, cd_read_open,
  cd_read_param_set, cd_cb8_dispatch, cd_chan_init_trio, cd_reg_window_op,
  cd_mode_apply_deferred. clean_table now **1370 wrappers / 39 delegates**.
- **⚠ INSN-BY-INSN RE-DECODE before porting (session 6 lesson)**: two
  transcription bugs slipped past review and only runtime caught them —
  (a) `cd_cmd_queue_load` wrote `*cell = *cell2 + n*4 - 4` but guest computes
  `param_1 + param_2*4 - 4` (wild pointer → heap-PC dispatch 0x27AC);
  (b) `cd_queue_push` full-test is `(head+1)&0x3f==tail` not raw compare;
  (c) `cd_mode_apply_deferred` `0x10000-ent` not `-ent` (underflow → 4M
  iters). ALWAYS re-decode the generated block offsets/masks/shifts exactly.
- **Remaining ~39 delegates = the TRUE §4 hard class** (verified from every
  angle): BIOS/kernel-boundary ($ra-inspecting B0/C0 trampolines, e.g.
  cd_kobj_init_a/b, cd_dma_chan_init, cd_seek_step), fn-ptr `jalr`
  (op_cb*_store_ctx8, impact_fx_update), live `cpu->gpr` coroutine-resume
  (cd_ctx_restore, cd_read_poll, the 0x801BCBA4 done-flag wait family:
  cd_init_session/cd_read_setup/cd_read_step_cb/cd_result_wait_a/b/
  cd_cmd_issue/cd_response_process/pump/cd_file_load_sm/cd_file_read_seq/
  cd_read_issue/cd_mc_state_machine/cd_chan_full_init/cd_intc_dispatch/
  cd_chan_slot_set/cd_ext_init_once/cd_chan_cmd_pump/cd_hw_chan_init/
  cd_channel_main_init/cd_channel_table_init/cd_cmd_sequence/
  cd_subsys_init_full/vsync_wait_n/cd_mode_apply*/cd_seek_complete_poll/
  cd_dma_chan_init/dev_byte_xfer), and the big state machines
  (ret_zero_e, impact_fx_update). That is a runtime/recompiler capability
  gap (§4) — coroutine-ification or a scheduler-aware clean-call bridge —
  NOT incremental porting.
- **★ PROFILE-DRIVEN PORTING — the methodology that broke the delegate
  wall (session 6, through `98c0bc7`)**: static delegate-triage was
  exhausted, but profiling the fn_entry ring revealed the REAL hot
  generated surface is **unnamed per-frame game functions**, not the CD
  delegates. Recipe (reusable):
  1. Launch `PSX_FN_FILTER="0x80010000:0x80200000" ./build/BloodyRoar2_Recompiled
     --disc "disc/…cue" --debug-port P --headless --game game_1pad.toml`.
     `func_addr` is GUEST VIRTUAL (0x80xxxxxx), NOT physical — the
     `0x0000xxxx`/`0x1FCxxxxx` entries are kernel/BIOS (always-generated
     faithful core, ignore them; game range is 0x80010000–0x80200000).
  2. Drive gameplay: `python3 tools/versus_fight_mash.py P` (versus combat
     = heaviest per-frame coverage) or let attract play.
  3. `{"cmd":"fn_stats"}` then `{"cmd":"fn_entry_dump","seq_lo":S,"seq_hi":E,"count":N}`
     in chunks; aggregate `func` counts → hot-body histogram. Group
     `br2eu_psx_alias_body_*` entries (CPS aliases share one body).
  4. The ring holds last 262144 entries — kernel/BIOS IRQ noise floods it,
     so the game-range FN_FILTER is REQUIRED or you get 0 game hits.
  - Clean-ported fns are INVISIBLE to fn_entry (host C doesn't fire
    debug_server_log_call_entry) — so the histogram shows ONLY generated.
  - **Result**: ported ~50 hot unnamed fns this way — the whole
    `0x80187xxx`/`0x80188xxx` GTE `prim_emit_*`/`prim_cull*_emit` family,
    `prim_tri_batch_rtpt`, `desc_frag_*`, `op_dword_*`, `dev_byte_xfer`,
    `cd_seek_complete_poll`, `bios_tramp_b00a`, etc. Per-frame render/
    combat/game code is now CLEAN; the only hot generated left is the
    CD coroutine/BIOS/fn-ptr §4 class + `_start` boot artifact (2048×2
    `0x80126188/94` = BSS-clear loop, boot-only, ignore) + `0x801AA1E4`
    callback aliases (0x801AA244/2AC = mid-function alternate entries,
    need RECOMPILER alternate-entry support, not clean_table).
  - **Remaining generated hot = §4 CD coroutine**: cd_response_process
    (1372B/70blk), cd_response_pump (has jalr×2 + BIOS jals), cd_intc_
    dispatch, cd_read_step_cb, vsync_wait_n, cd_file_load_sm, cd_read_poll,
    cd_result_wait_a/b, cd_cmd_issue, cd_read_issue/setup, cd_file_read_seq.
    All confirmed coroutine-resume/BIOS-frame/fn-ptr — the §4 wall.
- **`cd_read_poll` PROVEN MUST-DELEGATE** (`4d347c4`,
  `proof/cd_read_poll_wedge.md`): faithful CFG port wedged the CD file-load
  path twice — the clean poll can't give the INT2 completion coroutine a
  live guest resume PC, so `cd_ctx_restore→cd_chan_full_init→cd_intc_dispatch`
  resumes against stale `cpu->gpr` → truncated host pointers at `0x801B563C`
  → tag-table load corrupts → `vsync_wait_n` spins at `0x8019A600`,
  `DAT_801bdde0` stalls. Needs a RUNTIME mechanism (re-enter generated
  dispatch for the IRQ window), not more clean-C restructuring.
- **The real "generated→zero" blocker is now NARROW**: not "all delegates"
  but specifically the deferred-coroutine-resume + BIOS-frame + fn-ptr-jalr
  subset. That is a runtime/recompiler capability gap (§4). Everything
  poll-shaped or simple-nested-call-shaped is now portable and largely ported.
- **§4 mechanism — precise wall (session 5 analysis)**: cooperative thread
  switch `psx_request_thread_switch` (traps.c:726) does
  `psx_save_context_to_tcb(current, gpr[31])` then `longjmp(g_scheduler_jmpbuf)`
  to `psx_scheduler_run` — it **abandons the ENTIRE host call stack**. The
  invariant (traps.c:721): "all guest thread context lives in CPUState/RAM/TCB
  — never in a host stack." So a clean-C `br2_irq_poll` loop CANNOT be the
  preempted thread: if its IRQ fires ChangeThread, the longjmp destroys the
  clean frame and the thread resumes at guest `$ra` in generated code, never
  returning to the clean fn. IRQ handlers DEFER the switch to the next dispatch
  boundary, so clean polls survive ONLY when completion needs no OTHER thread.
  `cd_read_poll` needs the CD INT2 coroutine thread to run → deadlock. The fix
  is coroutine-ification of clean code (or a scheduler-aware clean-call bridge)
  — a dedicated runtime-design effort, NOT incremental porting.
- **BIOS trampolines already done**: `cd_mode_apply`/`cd_mode_apply_wrap`
  (0x8019E400/410) are weak `br2_bios_tramp(0xb0,0x4a/0x4b)` forwards in
  bind.c (the §4-rule-b thin-trampoline pattern) — they show "unwrapped" in
  clean_table only because bind.c is excluded from gen_fnmap. True delegate
  count ≈ 51, all hard class.

### Session update (16c4e96 CD-port REGRESSION found + reverted `402925b`)

- **⚠ `16c4e96` faithfully ported 4 CD functions that WEDGE the game** —
  `cd_response_process` (0x80196370), `cd_response_pump` (0x801979f8),
  `cd_read_step_cb` (0x801985c4), `cd_intc_dispatch` (0x8019a8ec). Symptom:
  attract/boot stalls ~frame 15k — `cdrom_state.seq` freezes, `gs` stays 0,
  frames keep advancing (pending CD cmd `0x0A` phase-1 `active:0` starvation,
  the deferred-coroutine pattern). Bisected: `e8fd9ce`+`23dd2af` healthy to
  200k+ frames/3M+ seq; `16c4e96` wedges. **All four reverted to
  `br2_call_generated` delegates** — the response-path coroutine pair
  genuinely needs generated CPS live-resume-PC (§4), and the IRQ-dispatch/
  read-step ports are entangled in the same deferred-command activation.
  The agent's "verified 24k frames" claim was insufficient (didn't reach/
  survive the wedge mode). `vsync_wait_n` (23dd2af) port retained —
  verified healthy in the same run.
- **`cd_intc_dispatch` (0x8019a8ec) RE-CONFIRMED unsafe in isolation** —
  re-added alone (other 3 stayed delegated) and it wedged identically
  (seq froze ~5777, gs=0 ~frame 12k). The IRQ-dispatch itself needs the
  generated CPS per-block interrupt-check/resume contract — it is NOT
  safe even though its body is mechanical. Reverted; all four stay
  delegated. **Do NOT re-attempt any of these four (or cd_intc_dispatch_b)
  as clean ports** without a scheduler-aware clean-call bridge — the whole
  CD IRQ/response dispatch path is confirmed §4.
- **`cd_intc_dispatch_b` (0x8019a87c) port attempt ABANDONED** (was never
  committed healthy): first version wrote stage results to absolute
  `0x801c0014/0x801c0004` instead of `(*(0x801bdda0))+20/+4` (pointer
  deref) — corrupted CD state. Fixed version exists only in git stash;
  left generated-authoritative pending proper §4 review.
- **⚠ subagent_explore can't see generated/** (gitignored) — its NULL-guard
  audit produced false-positive UNCERTAINs; only foreground/general agents
  or direct work can diff vs generated. Prefer foreground for anything
  needing generated verification.

### Session update 7 (profile-driven porting round 2 — gameplay generated ≈ §4 CD only)

clean_table **1361 → 1461 wrappers**. Continued the profile→port loop; each
cycle re-profiled versus combat (`PSX_FN_FILTER` + `versus_fight_mash.py` +
`fn_entry_dump` histogram) and ported the new hot set. All pushed through
`0c4e7b8`. **The per-frame render/combat/game/op/scene code is now fully
clean C** — remaining generated gameplay traffic is ~90% the §4 CD coroutine
subsystem.

- **★ `fn-ptr jalr` IS portable via `call_guest4`** — corrected an over-
  broad §4 classification. `scene_node_walk` (`0x801B0DB8`, gfx.c:4497) was
  ~60% of ALL generated gameplay traffic (fn_entry ~20k/capture): a
  scene-graph dispatcher doing `type&0xFF`→handler-table→`jalr`. The jalr
  target is a dynamic guest addr — `call_guest4(handler,a0-a3)` handles it
  (saves gpr[31]/pc/v0, sets `BR2_NESTED_RA`, restores on `jr $ra`); the
  "continuation" is clean control flow, not a guest `$ra` jump. Multi-entry
  CPS families port as ONE clean body at the canonical entry.
- **Ports landed**: `scene_node_walk`, `gte_xform_packet` (0x801AAE08,
  ~2000 calls — GTE matrix/vertex transform-packet executor), `part_skin_
  emit` (0x801864DC), `prim_emit_{tri,quad}_{ot,fix}` + `prim_emit_{tri,
  quad}_tex_ot` + `gpu_draw_env_dma` (GTE polygon emitters), 18 BIOS kernel-
  vector trampolines + DI/EI + `cd_extent_len`, `elem_pair_field_set_alt`/
  `elem_flag1` (0x801AA244/2AC — mid-function ALIAS entries, BIOS CD
  sub-channel callbacks), 18 `op_*`/scene-handler leaves (0x801B0xxx +
  0x801ADxxx/0x801AFxxx).
- **New mechanisms**: `ARG_GPRS` in `gen_clean_table.py` (~line 353) marshals
  live `cpu->gpr[]` for functions entered via fn-ptr with non-standard
  register state (v0/v1 carry data) — e.g. `0x801aa244:(2,4,5,6,7)`.
- **★ `clean_trace` debug cmd + `CLEAN_RANGES`/`CLEAN_EXCLUDE` env vars** —
  THE verification probe for clean ports. fntrace/pc_probe show 0 for clean
  fns (they bypass `psx_dispatch_impl`); `clean_trace` records every
  `clean_try_dispatch` hit into a 512-ring. `CLEAN_RANGES` isolates a subset
  to clean while rest stays generated = ground-truth A/B.
- **Multi-entry check (learned hard way)**: before porting, grep
  `generated/SLES_017.22_dispatch.c` for MULTIPLE entry addrs → same
  `br2eu_func_*`. `gpu_img_boot_copy` (0x8019E5CC had entries E5CC/E0/F8)
  wedged at frame 195 when ported single-entry — reverted. CPS split
  fragments (cpu->pc= within one logical fn) are fine as one clean body;
  independent jal-targets to fragments are NOT.
- **§4-unsafe BIOS-frame pattern**: clean ports that rebuild a guest CPS
  prologue (DI/EI crit, $ra-cell saves) then sequence `bios_svc6`+`call_guest`
  tail-calls BREAK (cd_chan_signal_all, cd_ctx_cmd_submit_b/c reverted).
  Prefer `br2_call_generated` for BIOS-sequencing fns.
- **Final versus-combat fn_entry hot list** (all §4 CD coroutine):
  vsync_wait_n 0x8019A5D8, cd_intc_dispatch 0x8019A8EC/87C,
  cd_response_process 0x80196370, cd_response_pump 0x801979F8,
  cd_read_step_cb 0x80196718/85C4, cd_file_load_sm/read_poll/result_wait_*/
  cmd_issue/read_setup/file_read_seq + `_start` BSS artifact (0x80126188/94,
  boot-only) + tiny jalr stragglers (0x801421C4 battle, 0x8017DB88 event).

### Session update 8 (non-CD straggler sweep COMPLETE — only §4 CD remains)

- **16c4e96 CD-port regression confirmed + fixed `402925b`**: all 4 CD ports
  (cd_response_process/pump, cd_read_step_cb, cd_intc_dispatch) wedge the
  game ~frame 15k (pending cmd 0x0A starvation). Bisected: `cd_intc_dispatch`
  ALONE also wedges — the IRQ-dispatch itself needs generated CPS
  interrupt-check/resume. ALL reverted to `br2_call_generated` delegates;
  do NOT re-attempt any of them (or cd_intc_dispatch_b) as clean ports
  without a scheduler-aware clean-call bridge. `vsync_wait_n` (23dd2af) is
  the ONE retained CD-adjacent port — it polls IRQ-updated `*0x801BDDE0`
  VBlank counter via `br2_irq_poll` (safe: IRQ-handler-updated flags are
  portable; coroutine-resume is not).
- **Non-CD straggler sweep — DONE** (clean_table 1462→1471 wrappers):
  - `op_*` leaf helpers 0x801ad964/96c (hword/dword clear, v0 passthrough),
    0x801ae65c/801ae68c (gp-deref s16 add) → `game/gfx.c`.
  - `byte2_probe_commit` 0x8017cf6c → `game/menu.c`.
  - `desc_cmd_interp` 0x8017db88 (~91-block descriptor command-stream
    interpreter, 3 jump-table dispatches) → `game/menu.c:13161`.
  - `ev24_fx_spawn` 0x801421c4 cluster (~2400B CPS fn covering
    0x801421C4/42A40/42B0C + alias bodies) → `game/ev.c:1653`.
  - `prim_poly_emit_6c`/`prim_poly_emit_88` 0x80188510/0x80188754 (GTE
    polygon emitters) → `game/gfx.c`.
- **★ `resolve.c` EV-opcode dispatch unlock**: `ev_stream_dispatch` opcode
  ≥24 now uses `call_guest4(h,…)` (clean-table-first + generated fallback)
  instead of `br2_call_generated` — ALL EV opcodes can now be clean-ported
  incrementally. This is the template for unlocking other fn-ptr dispatch
  tables.
- **CPS multi-function clusters**: big generated "functions" like
  0x801421C4 are ONE logical fn split across `br2eu_func_*`+`br2eu_psx_
  alias_body_*` entries sharing a frame. Port as ONE clean body with an
  `entry` param (`ev24_cluster(entry)`), register only real jal-target
  entries in renames.map. Interior CPS pc-switch cases are suspend
  continuations — no clean suspend points needed.
- **Verified**: every port runtime-verified (versus FIGHT + 172k-360k
  frames gs=8 cycling, CD seq climbing). Final versus fn_entry game-range
  hot set = ~85-90% §4 CD coroutine family + kernel/BIOS low-addr
  dispatches (0x2xxx runtime layer, not game code).

**Bottom line: parallel subagents, clean named C in `game/`, generated only
as a temporary faithful fallback, runtime-verified, one unified source.**

**generated→zero status: ALL tractable non-CD gameplay code is now clean C.
The only remaining load-bearing generated coverage is the §4 CD
IRQ/coroutine/response subsystem (~90% of versus generated traffic) plus
the kernel/BIOS runtime layer. Reaching generated→zero requires the
psxrecomp scheduler-aware clean-call bridge (coroutine-ification) — a
deliberate runtime-architecture project, not incremental porting.**

### Session update 9 (refined §4 mechanism model — for the future bridge)

Investigation this session refined WHY the CD ports wedge — it is NOT a
simple "clean C can't yield" limitation:

- **`psx_fiber_*` already preserves native stacks** — `psx_change_thread_fiber`
  (traps.c) → `psx_fiber_switch` suspends/resumes the WHOLE host call stack
  (ucontext on POSIX). A clean C frame on a BIOS thread's fiber survives a
  cooperative thread switch intact.
- **`br2_irq_poll` already does the full interrupt check** — it calls
  `psx_advance_cycles(256)` + `psx_check_interrupts_at(cpu, gpr[31])`, the
  SAME entry generated code uses at every CPS block boundary. So clean C
  CAN trigger IRQ delivery AND cooperative thread-switch/fiber-switch.
- **The real blocker is guest `resume_pc` tracking.** When a thread yields,
  `psx_save_context_to_tcb` stores a GUEST resume PC (TCB+128) that the
  scheduler uses to re-dispatch. Generated CPS code maintains `cpu->pc` per
  basic block so the resume PC is always a valid continuation. Clean C does
  not advance `cpu->pc` per-step — after a yield+resume, the guest-level
  continuation is stale/wrong even though the host stack survives. The
  deferred-CD-command doorbell needs that guest resume PC to re-enter the
  coroutine at the exact CPS block → starvation.
- **Implication for the bridge**: making clean C a coroutine citizen means
  tracking a guest-visible resume point per yield (a "clean CPS" — either a
  guest-PC sentinel the scheduler recognizes, or converting clean wait-loops
  into explicit guest-resumable states). This is the scoped runtime work.
- **Confirmed safe discriminator still holds**: functions that only POLL an
  IRQ-handler-updated flag and return (vsync_wait_n) port fine; functions
  that ARE the scheduled coroutine (cd_response_process/pump,
  cd_intc_dispatch, cd_read_step_cb, file-load chain, cd_mc_state_machine)
  do not — they must yield at guest-tracked points.
- **Cold tail confirmed cold**: remaining unwrapped `br2eu_func_*` (~2444)
  are CPS split-fragments + boot `_start` region (0x80126xxx) — not
  independently portable and not hot. Attract+versus profiles agree.

### Session update 10 (CPS-transform approach CHOSEN for §4 CD — user decision)

User selected **CPS-transform clean CD functions** (keep deterministic
scheduler; hand-write coroutines as guest-resumable CPS). Scoping findings:

- **Yield is implicit**: CD coroutines have NO explicit switch call — they
  yield inside `psx_check_interrupts_at` at every CPS block boundary when
  the scheduler picks a target (e.g. `cd_response_pump` 0x801979F8 has 14
  such checks, 0 explicit switches).
- **★ resume-PC registration is the crux**: generated code passes EACH
  block's own next-block guest addr to `psx_check_interrupts_at(cpu, pc)`
  as the resume PC; on yield the scheduler longjmps then re-dispatches at
  that guest addr. `br2_irq_poll` instead passes stale `cpu->gpr[31]` —
  WRONG for CPS. A clean CPS port must call
  `psx_advance_cycles` + `psx_check_interrupts_at(cpu, <next-block-guest-addr>)`
  directly, AND every yield-capable block-leader guest addr must be
  registered in clean_table → a clean continuation that resumes at the
  right block with all state read back from `cpu->gpr[]`/guest RAM (host
  C locals die on the longjmp — keep ALL mutable state guest-visible).
- **Pattern**: per function = clean dispatcher reading `cpu->pc` (or entry
  param) → `block_*` labels + `goto` (like `desc_cmd_interp`/`ev24_cluster`)
  + per-yield-point resume-addr registration. Consider ONE clean fn per
  function taking a resume-block selector, with renames.map entries for
  each block-leader addr → thin wrappers passing that selector.
- **Start with `cd_response_pump` 0x801979F8** (simplest — pump loop around
  cd_response_process) before the 1372B `cd_response_process` state machine.
- **Verify each**: versus FIGHT + attract must stay healthy; a wedge means
  a resume-addr missed a yield point → bisect.

### Session update 11 (CPS-transform PROVEN — cd_irq_init_seq clean + versus FIGHT)

The CPS-transform mechanism is **implemented and runtime-verified**.
`cd_irq_init_seq` (0x8019A87C) is now a clean CPS function and versus
reaches/sustains FIGHT (`gs=8`, frame 659k, CD `seq` climbing). Committed
`6a5a388`.

**The mechanism (gen_clean_table.py + clean_cps.map):**
- New `game/clean_cps.map` — `addr name` lines for CPS functions AND their
  continuation addrs (continuations aren't in fnmap.c, so this file is the
  only way to get wrappers for them). Each addr → its own `wrap_<addr>`.
- `CleanDispatchEnt` gained a 5th field `flags`; `CLEAN_ENT_CPS=1` set for
  every addr in clean_cps.map.
- `clean_try_dispatch`: `if (_cps) cpu->pc = addr;` BEFORE `e->fn(cpu)` —
  routes the continuation addr in (generated sets `cpu->pc=entry->resume_pc`
  the same way). On return: `if (_cps) { if (cpu->pc==addr) cpu->pc=gpr[31]; }`
  else unconditional `cpu->pc=gpr[31]` — so a clean CPS fn's deliberate
  `cpu->pc=callee; return` tail-dispatch survives, while a normal return
  still jr-ra's. Non-CPS entries are byte-identical (setting cpu->pc for all
  1471 wrappers broke boot — BIOS/kernel services read it).
- All nested-call helpers (`call_guest`, `call_guest4`, `br2_call_generated`,
  `cd_jal`, `bind_jal`) save/restore `cpu->pc` around dispatches, so
  `cpu->pc==addr` after return reliably means "no tail-dispatch".

**Clean CPS fn recipe (verified):**
```c
uint32_t my_cps(void) {
  CPUState *c = clean_cpu_state();
  switch (c->pc) {            /* cpu->pc = the addr we were dispatched at */
    case 0xADDR_CONT1: goto bCONT1; ...
    default: goto bENTRY;
  }
bENTRY: /* entry block */ ...
bCONT1: /* continuation block */ ...
  /* tail-call a callee: */
  c->gpr[31] = NEXT_CONT;                 /* jal link = continuation */
  psx_check_interrupts_at(c, CALLEE);     /* yield check, resume=callee  */
  c->pc = CALLEE; return c->gpr[2];       /* tail-dispatch -> next fn   */
}
```
- `psx_check_interrupts_at` needs `extern void ...(CPUState*,uint32_t)` —
  declared locally (it's in psxrecomp/runtime/src/interrupts.h).
- Tail-dispatch targets can be generated fns (they re-enter via dispatch) or
  other clean CPS fns (registered in clean_cps.map).
- **★ STORE COMPLETENESS IS LOAD-BEARING**: the generated body hides `sw`/`sh`
  stores inside `_pgx` instrumentation braces — a filtered read drops them.
  `cd_irq_init_seq`'s four stores write INTC/init results into the CD
  context block; omitting them starved pending CD commands → `gs=0` wedge.
  ALWAYS dump the RAW generated ops (no filter) and transliterate EVERY
  gpr write AND every memory store/load.
- State must live in `cpu->gpr[]`/guest RAM — host C locals die on the
  scheduler longjmp. Registers s0-s3 etc. are read live from `c->gpr[]`.

**Next targets** (biggest §4 hot set): `cd_response_pump` 0x801979F8 (14
yield pts), `cd_response_process` state machine, `cd_read_step_cb`,
file-load chain. Same recipe; register every yield-capable block-leader addr.

### Session update 12 (cd_response_pump clean CPS + ★ sp-ownership fix)

Second clean CPS coroutine landed and verified: `cd_response_pump`
(0x801979F8, INTC handler[2] @0x801bcd1c) — the hot CD deferred-work pump.
12 blocks, guest 0x28 frame, drives already-clean `cd_response_process`,
two runtime fn-ptr `jalr` handlers. Replaces its §4 delegate. Versus
reaches/sustains FIGHT (`gs=8`, frame 199k). Committed `6252c2f`.

**★ CPS dispatch bug fixed — coroutines must OWN gpr[29].**
`clean_try_dispatch` saved `gpr[29]` before every wrapper and restored it
after (`cpu->gpr[29]=_saved_sp`) to emulate a skipped MIPS prologue. For a
CPS coroutine that manages its own frame this is fatal: the entry's
`sp-=40` was undone on return, and the epilogue's `sp+=40` + frame-slot
reads (`[sp+16..32]` for s0-s3/ra) hit wrong addresses -> `jr $ra` to
garbage -> deterministic boot crash (PC=0, ~4.1M insns). `cd_irq_init_seq`
survived only because it's a leaf that never touches sp.
Fix in `gen_clean_table.py`: `_cps` entries skip BOTH the frame
decrement AND the sp restore — `gpr[29]` is guest state that persists
across yields like every other `gpr[]`. Ordinary clean fns unchanged.
**Rule for CPS ports: if the generated body has a stack frame
(`sp±N`/`sw s-reg`/`lw s-reg`), the wrapper MUST NOT touch gpr[29] — the
coroutine owns it. Verify the prologue/epilogue restore offsets match the
generated saves exactly.**

**Indirect `jalr` in CPS:** a fn-ptr call is `gpr[31]=continuation;
psx_check_interrupts_at(c, target); c->pc=target; return` where target =
the live `c->gpr[rs]` — same tail-dispatch as a fixed jal, callee returns
to the continuation block via `jr ra`.

### Session update 13 (mechanical CPS transformer built + fragment-isolation finding)

Built `game/gen_cps_clean.py` — a source-to-source transformer that converts a
generated `br2eu_func_*`/`br2eu_psx_alias_body_*` CPS body into a clean
`game/cps_clean.c` coroutine. The generated CPS code is already the right shape
(pc-switch prologue, `block_*` labels + `goto`, `psx_check_interrupts_at` yield
checks, `cpu->pc=X; return` tail-dispatches), so the transform is:

- keeps `cpu->gpr[]`/`cpu->pc`/`psx_check_interrupts_at`/`goto`/`case` verbatim,
- drops ALL cycle/icache/cosim/debug/PGXP instrumentation + `#ifdef` guards,
- unwraps `{ uint32_t _pgx* = ...; REAL_OP; PGXP_*(...); }` temporaries,
- emits `void cps_<addr>(void)` + `CPUState *cpu = clean_cpu_state();`.

**★ MMIO-safe memory ops (critical correctness fix):** do NOT map
`psx_cyc_load_*`/`cpu->write_*` to `br2_ld*`/`br2_st*`. `br2_ld32`→`guest_at`
aliases `0x1F801xxx` hardware regs into low main RAM (WRONG for CD/DMA regs).
Instead map `psx_cyc_load_word/half/byte(cpu,A,rt,c)` → `cpu->read_word/
read_half/read_byte(A)` and keep `cpu->write_word/half/byte` verbatim — these
are function pointers bound to the MMIO-aware `psx_*` accessors, correct for
BOTH main RAM and hardware. Verified: `cps_clean.c` compiles clean incl. the
70-block `cd_response_process`.

**★ FRAGMENT-ISOLATION FINDING (why bulk CPS transform is not yet safe):**
CPS "functions" are often FRAGMENTS of a larger multi-fragment coroutine, not
self-contained units. Experiment: transformed `cd_chan_full_init` (0x8019A814,
3 blocks) + registered its 3 addrs in clean_cps.map → **CD starvation wedge**
(seq stalled ~6138, pending cmd 0x09). Root cause: `cd_chan_full_init` is "the
resumable half" of the `cd_ctx_restore→cd_chan_full_init→cd_intc_dispatch`
chain — a segment of a bigger coroutine whose resume graph spans sibling
`br2eu_func_*` fragments. Reverting restored health (seq 2.0M+).

**Rule: only transform SELF-CONTAINED coroutine clusters** — a `br2eu_func_*`
whose CPS continuation `case` addrs AND internal resume graph close entirely
within itself (like `cd_irq_init_seq` 8-addr and `cd_response_pump` 12-addr,
both verified). A fragment that is entered/resumed as part of a parent's
coroutine must be transformed TOGETHER with the whole connected cluster, or
left generated. The named multi-block CD fns (`cd_chan_full_init`,
`cd_read_poll`, `cd_intc_dispatch`, `cd_cmd_issue`, `cd_mc_state_machine`,
`cd_response_process`, …) are almost all `br2_call_generated` SELF-DELEGATES
(§4 BIOS/kernel boundary) AND/OR coroutine fragments — they are NOT safe
isolated-transform targets.

**Target landscape (CD range 0x8018–0x801B):** ~461 uncovered CPS `br2eu_func_*`
— 296 tiny (1–4 blk), 133 medium (5–19), 32 large (20+). Most named entries are
§4 self-delegates; the rest are fragments. Next step is cluster-level analysis:
identify self-contained coroutine clusters (closed resume graph) before
transforming — do NOT transform individual fragments.

### Session update 14 (clean-CPS sweep — CD coroutines landed; math batch REVERTED)

The "fragment-isolation" worry above was **overstated**: the real discriminator
is not fragment-vs-whole but **WHO owns the resume graph**. `cd_chan_full_init`
starved because it is the *resumable half* of the `cd_ctx_save→cd_ctx_restore`
KERNEL coroutine — the kernel snapshots the live `cpu->gpr` file via B0/0x19 and
`cd_ctx_restore` reloads + re-enters with `v0!=0`, a DIFFERENT resume mechanism
than `psx_check_interrupts_at`. Normal jal'd CPS subroutines and INTC-handler
roots resume via `psx_check_interrupts_at` and transform cleanly. `cd_mc_file_cmd`
(108 blk, 43 yields) confirmed CD command coroutines are in the safe domain.

**Genuinely landed (cps_ replaces br2_call_generated DELEGATES or fills a
no-clean-def gap — clean_table 1491→1744):**
- `cd_response_process` (70 blk), `cd_mc_state_machine` (19 split pieces/91
  addrs), `cd_read_poll`, `cd_read_step_cb` — all were §4 delegates.
- `cd_mc_file_cmd` (108 blk) + `cd_status_raw`/`cd_mode_byte_read`/
  `cd_param_buf_get` — no clean def.

**★ REVERTED (commit c0c611e) — the math/renderer batch was a FALSE-POSITIVE:**
I transformed 72 "pure-generated" math/GTE/renderer fns (`fixed_point_divide`,
`vec3_step_toward*`, `rtps_*`, `gte_*`, `prim_*`, allocators, `op_wrap_*`…) but a
narrow def-regex missed non-`uint32_t` return types, so they looked uncovered.
They were ALL already hand-ported in `battle.c`/`gfx.c`/`resolve.c`/etc. Since
`clean_cps.map` OVERWRITES the fnmap entry per-addr, the `cps_` transliterations
SHADOWED 62 working clean impls — faithful but a readability regression. All
batch entries removed; hand-port routing restored (`wrap_8018d300`→
`fixed_point_divide` again).

**★ RULE — verify a fn truly lacks a clean def before transforming.** Defs use
many return types (`bool`, `ushort *`, `undefined2`, `uint16_t`…), not just
`uint32_t`/`void`. `clean_cps.map` shadows, never complements — registering a
cps_ addr for an already-covered fn orphans its clean impl.

**Transformer now handles:** `psx_lwl/lwr/swl/swr`→`br2_*` MMIO-safe inlines;
split-piece `br2eu_func_X(cpu)` fallthroughs→`cps_X()` + forward prototypes;
`psx_game_text_native_ok` stale-static guards dropped; **COP2 lwc2/swc2** —
`unwrap_pgx_group` records `_pgxa/_pgxv` block-temp exprs (resolving earlier
temps, `psx_cyc_lwc2_read`→`cpu->read_word`) and substitutes them into the
surviving `cpu->gte_data`/`gte_write_data`/`cpu->write_word`/
`gte_precision_store_word` real ops. `gte_*`/`psx_gte_*`/`psx_muldiv_*`/
`psx_mult_latency_*` kept verbatim (declared in `cpu_state.h`).

**SAFE transform domain (verified):** normal jal'd CPS subroutines +
INTC-handler roots resumed via `psx_check_interrupts_at`, incl. CD command
coroutines. **UNSAFE (stay delegated/generated):** `cd_ctx_save`/`cd_ctx_restore`
kernel coroutines + chain members (`cd_chan_full_init` 0x8019A814 — verified
starvation), BIOS-boundary (`jr 0xB0` svc), `cd_result_wait_a/b`,
`cd_init_session`, `cd_read_setup`, `cd_cmd_issue_sync`, `cd_intc_busy_read`,
`ev_*` event coroutines (IRQ/coroutine risk — not proven safe).

**How to port a new batch (CORRECTED):**
1. Candidates = fns whose clean def is a `br2_call_generated` DELEGATE, or that
   have NO clean def at all. Detect defs with a BROAD return-type regex — do NOT
   trust a `uint32_t|void`-only scan. Exclude `cd_ctx_*`/BIOS/`ev_*`/INTC.
2. Compute each fn's **fallthrough-closure piece set** (follow ONLY
   `br2eu_func_X(cpu)` same-fn split calls + internal `cpu->pc` split-dispatches,
   NOT jal subroutine calls — scope `gpr[31]` per basic block). Require CLOSED.
3. `python3 game/gen_cps_clean.py --file <all piece entry addrs>` →
   `game/cps_clean.c` (single accumulation point — pass ALL kept entries).
4. Append `addr cps_<entry>` for EVERY case addr of EVERY piece to
   `game/clean_cps.map`; `python3 game/gen_clean_table.py`; rebuild; verify.
5. **cmake `file(GLOB)` caches** — re-run cmake configure when adding .c files.

**Remaining surface:** the named functions are now essentially all either
hand-ported, correctly-delegated (§4), or the risky `ev_*`/`cd_ctx`/INTC set.
The ~400 unnamed CPS fragments are mostly split-pieces of covered functions —
lower value, higher analysis cost.

### Session update 15 (mass clean-CPS sweep — 100% piece-entry coverage)

The §4 "must-delegate" barrier FELL: delegates failed *hand-porting* (no live
resume PC / `$v0` handle / gpr snapshot) but the CPS transform preserves
`psx_check_interrupts_at`+resume_pc+exact gpr mechanically — so IRQ-wait,
BIOS `jr 0xB0` boundary, ctx-init, AND kernel gpr-snapshot coroutines ALL
transform correctly. Key: register EVERY case/resume addr so kernel
`cd_ctx_restore→resume_pc` lands on a `cps_` whose `_cont` switch re-enters
the right block.

**clean_table 1709 → 8953 wrappers; `cps_clean.c` = 1281 faithful CPS fns.**
Batches: CD delegates (~30), `impact_fx_update` cluster, 0x8017 (95),
0x8014–18 (144), 0x8012–13 core (589), 0x8019–0x801b boundary (385), and the
final 4 kernel coroutines (`cd_result_wait_a/b`, `cd_chan_full_init`,
`cd_intc_dispatch`).

**Piece-entry CPS coverage = 100%.** Sole uncovered entry: `cd_ext_init_once`
(0x8019b308) — correctly `br2_call_generated` delegate per §4. The 17k
"case addrs" are intra-function block labels (goto-reached), not dispatch
entries — generated fallback covers them faithfully regardless.

Transformer notes: `psx_ws_cull_sltiu`+`psx_restore_state_escape` externs in
FILE_HDR; covered-fallthrough targets emit `cpu->pc=addr;return` (NOT `cps_X()`
— they'd shadow clean defs); dedupe piece-closures before registering.

### Session update 16 (embedded entries + absolute-zero uncovered)

Pushed coverage to literal zero at the dispatch level:
- `cd_ext_init_once` (0x8019b308) → cps_ (BIOS boundary, proven safe)
- `cd_dma_chan_init` (0x8019b310) → `_cont` injection: it's an alternate
  jal-entry inside ext_init_once's piece (unconditional-init variant
  skipping the guard-load). Added `block_8019B310` label + case.
- `cd_seek_step` (0x8019d508) → new `cps_8019d508`: shared-body entry
  inside hand-ported `cd_seek_complete_poll`'s piece; faithful copy
  minus the flag-load preamble (seek_step uses caller gpr[2]).

**Verified zero uncovered:** 0 named addrs, 0 piece entries, 0 delegate
targets missing from clean_table (8973 wrappers). `generated/` is now
load-bearing ONLY for ~87 `br2_call_generated` sub-calls inside clean
fn bodies — deliberate §4 delegations (BIOS svc, MMIO sequences,
coroutine ops needing live guest state). Those need per-function §4
hand-analysis, not transformation.

### Session update 17 (ZERO br2_call_generated call sites — all clean-first)

Converted the entire `br2_call_generated` call surface in `game/*.c`:

- **`call_guest4` bail-parity fix** (`1a93b83`): it had NO `g_psx_call_bail`
  handling — would restore pc/ra/sp after a callee began a wild-flow unwind,
  clobbering the resume target (same wedge class `br2_call_generated`
  prevents). Added pre-dispatch drop + post-dispatch skip-restore; unified
  the two identical reg-restore blocks. Latent bug for existing jalr users.
- **35 literal sites → `call_guest4`** (`9e4efec`): cd/battle/bind/game/save.
- **New `br2_call_clean`** (`cb0c8d1`): clean-first variant of
  `br2_call_generated` with the IDENTICAL register/bail contract — saves/
  restores ra/sp/pc/s0-s3, leaves a0-a3 callee-clobbered (faithful jalr
  chaining for `c->gpr[5..7]` forwards), honors bail, sets `t0=fn` per
  `jalr $ra,$t0`. `call_guest4` was REJECTED for these: its arg-reg restore
  breaks the chaining contract.
- **37 dynamic jalr sites → `br2_call_clean`** (`cb0c8d1`): battle/bind/
  game/menu/save. These manually set `gpr[31]`=link PC and forward live
  arg regs — needed the preserved contract, not call_guest4.

**Result: `game/*.c` has ZERO `br2_call_generated` call sites.** Every
guest call now routes clean-first (`br2_call_clean`/`call_guest`/`call_guest4`/
`gpu_invoke`/`svc_call`) with generated only as identical fallback.

**Runtime proof (`dispatch_stats`):** `static_hits=4,135,916`,
`miss_total=0`, `miss_unique=0` — every game-code dispatch hits the clean
table; `generated/` game code is never reached. `clean_trace` shows game
fns (0x80126178/88) running clean when called from BIOS. The only
generated dispatches left are `0x1FC0xxxx`/`0xBFC0xxxx` = the recompiled
BIOS (phys≥0x1FC00000 = BIOS ROM), which is legitimately generated per
psxrecomp architecture (BIOS = recomp target #1). **Game-side `generated/`
is dead code at runtime.** Verified: 44k+ frames, zero errors.

### ⚠ TOOLING LIMITATION — `read_ram` is faithful; the game is WEDGED (CD starvation)

**CORRECTED twice:** (1) NOT an overlay/paging bug — `read_ram`,
`write_ram`, `mem_words`, `guest_at`, `cpu->write_word`, and
`psx_read/write_*` ALL share the SAME backing with identical phys mapping
(`guest_at`→`memory_get_ram_ptr()`, `cpu.write_word=psx_write_word`,
`psx_phys_addr`/`br2_phys` both 2MB; scratchpad `0x1F800000` is a separate
`scratchpad[]` array that `psx_read_byte` DOES resolve). (2) NOT "idle" —
the headless instance is **wedged in the documented CD deferred-coroutine /
BIOS-event starvation** (`proof/arcade_residual_wedge.md`,
`proof/cd_deferred_coroutine_starvation.md`): main thread TCB `0x00008FE0`
(= live `s0`) is parked in a BIOS event wait; `bioscall_dump` shows
**1.36M historical `B0/0x11 TestEvent`** calls (frozen — thread now asleep,
woken only by VBlank); `card_mgr_trace` shows 2.78M historical card calls;
`get_registers` frozen at `ra=0xBFC05E00`/`sp=0x801FFD68`; `gwatch` on
`0x801FF000`/`0x1F800000` captured ZERO writes; `clean_trace` shows only
BIOS-called memset pieces; scratchpad `gs`/`ph` never written; pad START
presses do not wake it. **Consequence:** versus/state tools can't confirm
combat/memcard headless because the game never progresses past the
starvation wedge unattended — a KNOWN hard frontier (§4 deferred-coroutine
IRQ granularity), not a `read_ram` bug and not benign idle. Do NOT "fix"
`read_ram`; it reads correctly. The real unblock is the deferred-coroutine
DeliverEvent path — see the wedge proofs. Write-path probes that don't
need idle-memory reads: `gwatch`, `fntrace`, `clean_trace`,
`bioscall_dump`, `cdrom_state`, `dispatch_stats`, `card_mgr_trace`.

### Session update 18 (readability pass — named GPRs in cps_clean.c)

Mechanical readability win on the transliteration bulk: all **65,600**
`cpu->gpr[N]` refs in `game/cps_clean.c` now use standard MIPS register
names via file-local `#define` aliases (`zero/at/v0/v1/a0-a3/t0-t9/s0-s7/
k0/k1/gp/sp/fp/ra`). Purely cosmetic — macros expand back to identical
`cpu->gpr[N]`, so semantics/dispatch are byte-identical. Verified: clean
build, boot healthy, 0 dispatch misses. Mirrored in `gen_cps_clean.py`
(GPR_NAMES + `_GPR_RE` in emit_fn + #define block in FILE_HDR) so future
regens emit named regs.

**Readability frontier status:** operand-level readability is now good —
`sw $zero,0($v0); addiu $v0,$v0,4; sltiu $at,$v0,$v1` reads as real MIPS.
What remains is STRUCTURAL: cps_clean.c is CPS-fragmented (each "function"
is dozens of 4-40B basic-block pieces chained by `cpu->pc` returns +
`psx_check_interrupts_at` yield points), so reconstructing whole readable
functions requires decompiling the piece-CFG back into coherent control
flow — the true hand-port frontier, large and per-function. The named
cps_-routed fns are almost all correctly-transliterated CD/kernel
coroutines (§4 — can't safely hand-port); math fns (angle_*,
keyframe_cursor_search) are already hand-ported. Memory accessors
(`cpu->read_word` etc.) intentionally NOT aliased — they don't map
cleanly to signed/unsigned MIPS load names.

### Session update 19 (boot wedge ROOT-CAUSED to cps_ transliterations)

**The "frames advance = healthy" assumption was masking a deterministic
early-boot wedge on current master.** Fresh instances park identically:
scratchpad `0x1F800000` all zeros (`gs`/`ph` never written), main thread
TCB `0x8FE0` in BIOS `TestEvent` wait (`ra=0xBFC05E00`), ~2.78M BIOS
memcard-manager calls (`0x1FC0957C`/`0x1FC091E0`/`0x1FC08360`) — the §4
deferred-coroutine DeliverEvent starvation class. `read_ram`/scratchpad
nonzero is the real health signal, NOT frame count.

**A/B isolation (committed diagnostics):** `PSX_NO_CLEAN=1` (all generated)
and `PSX_NO_CPS=1` (named clean ports, all `cps_`→generated) both boot to
title; default wedges. **=> the `cps_` transliterations in `cps_clean.c`/
`gen_cps_clean.py` contain the boot-wedging defect** — coverage was proven,
correctness was not.

**Commit bisect:** `c0c611e` boots, `e00e5c6` boots, `5edaca1` wedges =>
first-bad `5edaca1`; function-bisect within it isolated `cps_801a0660`
(`cd_chan_cmd_pump`). On master the culprit moved/evolved (later commits
added ~1200 more cps_ fns).

**Master narrowing + its limit:** `PSX_CPS_KEEP` region bisect bounds the
bug to "reachable downstream of `0x80126178`" (the BIOS-called memset at
`0xBFC06694` head of the `0x8012` init fallthrough chain) — but direct
`cps_Y()` fallthrough calls bypass `clean_try_dispatch`, so region keeps
do NOT isolate cleanly. `clean_trace` shows the last clean dispatches are
`0x80126178`/`0x80126188`; the buggy fn runs later via untracked
fallthrough. Verified faithful: `cd_chan_cmd_pump` (63 instrs) + the
`0x80126178-9c` memset cluster incl. GPR dest regs. `PSX_CPS_COST_MUL=300`
does NOT fix => not flat cycle under-charge.

**Next:** fallthrough-aware isolation (route `cps_Y()` through dispatch, or
physically delete map ranges + regen per candidate); arm `fntrace`/
`pc_probe` to catch the last game PC before the BIOS park. Full writeup:
`proof/cps_boot_wedge_master_localization.md`.

### Session update 20 (boot wedge SOLVED — two cooperating cps_ defects, `2b57002`)

The deterministic early-boot wedge is **fixed and verified** (gs cycles
3/5/6 title/attract, frame 141k+, no BIOS park). Two cooperating defects in
`cps_*` transliterations starved IRQ/device deadlines; BOTH were required:

1. **Piece-boundary collapse (all regions).** Split-piece/next-function
   fallthroughs were bare `cps_X()` direct C calls → a piece chain ran in ONE
   `clean_try_dispatch` → cost charged once, `cpu->pc` stale → per-piece cycle
   accounting collapsed. `gen_cps_clean.py` now emits `cpu->pc=<piece>;return`
   (generated tail-dispatch) for all 721 sites; `cps_clean.c` regenerated.
2. **Intra-piece timing loss (`0x8018`–`0x801B` CD/IRQ/kernel).** A `cps_`
   piece runs its whole block with a frozen cycle counter; MMIO/BIOS-boundary
   fns never see the interrupt that breaks their wait. Removed those 2976
   transliterations from `clean_cps.map` → they run **generated** (§4-faithful).
   Kept game-logic `0x8012`–`0x8017` + hand-ported coroutines (`cd_irq_init_seq`,
   `cd_response_pump`).

Also fixed: `gen_clean_table.py` self-delegate detection now scans ALL bridge
calls (`call_guest`/`call_guest4`/`br2_call_clean`/`psx_dispatch_call`), not
just `br2_call_generated` — the 27 CD/IRQ §4 delegates forwarding via
`call_guest4(<own addr>)` are skipped → generated, no wrap→self recursion.
`src/clean_table.c`: 6003 wrappers, 27 self-delegate skips.

**A/B proof** (`proof/cps_fallthrough_cycle_wedge.md`): restricted-map alone
wedges; yields alone (full map) wedges; BOTH together boot. The proper
long-term fix is real per-instruction cycle charging inside `cps_` bodies so
the CD/IRQ region can be transliterated safely; until then the region split
is the correct conservative boundary. **Versus/arcade/attract gameplay
RE-VERIFIED on the fixed build** (session 21 below) — CD-heavy paths now run
generated and hold up under real combat + streaming.

### Session update 21 (gameplay re-verified + mode (1,4) RESOLVED — no wedges remain)

Post-`2b57002` runtime sweep on current master (`proof/arcade_combat_verified.md`,
`proof/mode_1_4_resolved_2p.md`):

- **VERSUS** `(2,1)`: sustained `gs=8` combat 125s+, live fighter ctrl-block
  mutation — real fighting.
- **ARCADE**: `gs=9` fight phases cycling (`0904→0901→0900`).
- **ATTRACT**: demo active — `P1ani`/`P2ani` changing, heap churning = CD
  asset streaming through the generated CD path works.
- **MODE (1,4)** `(1,4)`: **RESOLVED — was never a wedge.** It is a **2P
  versus mode**; single-pad confirm leaves side1 `+0xb6` unarmed → parks at
  results tally `dat1=0b` = *faithful* wait-for-P2. `tools/row3_twopad.py`
  (both pads confirm) → continuous match loop ~100 matches/111s, `e4`
  climbing `00/00→03/02` each match. Match-end phase `p92=0x0e` fires
  correctly. Earlier "open question" answered: versus-attract loops forever
  by design. Match/mode-flow is clean-ported `menu.c`/`save.c`, unaffected
  by the cps_ change.

- **INTRO FMV / MDEC**: plays ~40s of continuous decode (`command
  0x32000880`, `decode_macroblocks`≈325/frame, `output_size` varying per
  frame, `dma_in/out_words` live) then reaches title — **no ~87%
  truncation stall**. The `cd_deferred_coroutine_starvation.md` unified
  cause is resolved by the same fix: CD on generated restores
  `psx_check_interrupts_at` + per-instruction cycle advance, so the
  deferred CD coroutine resumes and streaming/FMV completes.

**No known mode wedges remain.** All selectable modes boot and run.

### Session update 22 (readability campaign — ev.c / cps_clean band / resolve.c)

Clean-room readability passes on `orch/w4/e02` (all build-clean,
headless-verified):

- **`game/ev.c`** (`281f1fc`): Ghidra-isms renamed in the 4 remaining
  functions (`ev5_action_select`, `ev_spark_spawn`, `ev_cmd_dispatch`,
  `ev24_fx_spawn`) — `param_*`/`uVar*`/`iVar*`/`puVar*` → role names.
  `g_DAT_*`/`PTR_FUN_*` externs kept (shared symbols, bind.c-owned).
- **`game/cps_clean.c` band 0x80190000–0x80197fff** (`f15413f`,
  `e90d657`, `db91115`, `e0b95f6`): 231 dead duplicate dispatch lines
  removed; `lui`+`addiu` and `<<16`/`>>16` sign-extend idioms folded;
  all 54 band bodies carry semantic `note:` comments. The 10 large
  entangled bodies stay in CPS transliteration form — restructuring
  them safely needs the `gen_cps_clean.py` template, not hand edits.
- **`game/resolve.c`** (31 commits): complete readability pass —
  ~1900 mechanical identifiers renamed, all 39 functions doc'd with
  `FUN_<addr>` guest addresses (renames.map-sourced), field-offset
  map in header, consolidated real prototypes, compound-assignment
  idioms normalized, 39 dead `DAT_`/`_DAT_` aliases + 3 dead extern
  fns + 2 dead extern globals + 0 unused prototypes removed.
- **Real bug found & fixed** (`3e904b2`): `action_commit` steering
  gate had `*ctrl < '\0'` — always false under unsigned `byte`;
  guest `lb`/`bltz` sign test restored as `(*ctrl & 0x80) != 0`
  (file's own convention). Found via `-Wtautological-compare`.
- **Verification method that worked**: strict-warning sweeps
  (gcc `-Wall -Wextra -Wshadow -Wmissing-prototypes
  -Wdeclaration-after-statement -Wtautological-compare
  -Wtype-limits`, clang bug-catchers + `--analyze`) caught the only
  real defect; peer-commit mining surfaced the team idiom set
  (`x = x op y`→`op=`, `+1`→`++`, `FUN_<addr>` doc annotations,
  dead-decl sweeps). Final headless verify post-all-commits:
  frames 23,681→50,872, no crash.

**Convention notes for future passes**: guest addresses stay as
`LAB_*`/`DAT_*`/`FUN_*` on this branch (peer branches rename them
semantically — merge will reconcile); `DAT_X` vs `_DAT_X` spellings
are both live (`&DAT_X` = host ptr to cell, `_DAT_X` = value);
register-model temps (`s0`–`s6`, `m0`–`m2`, `r1`–`r6`) and
`goto LAB_*` structure are deliberate faithful-port artifacts.

### Session update 23 (uninit-local sweep COMPLETE + Ghidra-ism rename campaign)

- **Uninitialized-local sweep finished** (commits `51d8e99f`..`1e4a12ab`):
  strict `-Wconditional-uninitialized`/`-Wuninitialized` went 32+14 -> 0
  across all of `game/`. Several were REAL bugs, not cosmetics:
  `results_scoreboard` tally state lost across per-frame calls (now
  `br2_guest_frame(0x88)` slots); `prim_list_gte_invoke` merged two guest
  counters (`num_out`=$s3 vs `num_in`=$s6) truncating the outer list loop;
  `vec3_step_toward`/`_spd` result-pack high halves are genuinely stale
  guest stack (never written) — backed by `br2_guest_frame` halfword
  slots; `slot_height_proj at_val` round-trips the live GTE regfile.
- **Ghidra-ism identifier sweep COMPLETE** in game/*.c: `local_*`/`param_*`/
  `uVar*`/`iVar*`/`in_*`/`unaff_*` live uses are now zero outside
  provenance comments. Renames landed: `memcard_file_flow` stepper desc
  (`3f5921c3`), `select_screen_tick` (`6b449d99`), `results_scoreboard`
  tally (`a56fdb1f`), `battle_flow_state_machine` two step_desc blocks —
  same `local_*` names reused per block, renamed per-block to
  `desc_a_fNN`/`desc_b_fNN` offset names (`41cbcd25`),
  `player_name_entry` string slots (`0704e504`), battle.c `in_*`/`unaff_*`
  spill locals -> `cop2_idxN`/`sN_in`/`gp_in` (`31542ea2`).
- **Deliberately kept**: `in_stride`/`out_stride` (gfx.c) and `in_g`/`out_g`
  (bind.c) — meaningful in/out pairs, not opaque temporaries.
- **Coverage re-verified**: 0 dispatch functions lack clean_table
  coverage; `cd_irq_probe.c` (`gen_cps_clean.py --timing`, 1116 bodies)
  already carries the §4-faithful CD/IRQ transliterations.
- **Remaining frontier**: the ~10 large entangled `cps_` bodies in
  cps_clean.c (largest `cps_8012fce0` 4767 lines) need gen_cps_clean.py
  template work to restructure into named clean C.
- **Ghidra typedefs ELIMINATED** (commits `7f851184`..`84440f27`):
  `undefined`/`undefined1`/`undefined2`/`undefined4`/`undefined8`,
  `byte`, `ushort`, `uint`, `ulonglong`, `longlong`, `code`,
  `int32_t_ghidra` typedefs deleted from battle.c/menu.c/resolve.c/ev.c/
  gfx_emit_p04.c — all uses substituted with the real stdint types
  (byte->uint8_t in battle/resolve/ev, ->int8_t in menu/gfx_emit_p04 —
  per-file signedness preserved). ~4700 sites, pure alias substitution,
  build clean. `CONCAT11/12/22/44` macros kept (locally defined,
  functional). Two -Wshadow warnings remain (isqrt_refine inner `n`,
  menu.c `f1c`) — deliberate faithful-port temp reuse, not defects.
- **-Wmissing-prototype warnings are DELIBERATE debt**: save.c's
  `name()` extern decls (~line 315) are intentionally unprototyped —
  Ghidra defs disagree with call sites on arg counts/types; tightening
  needs a per-callsite ABI audit (in-file comment says do NOT "fix"
  without one). Do not auto-generate prototypes. Same caution likely
  applies to menu.c (19) / battle.c (2) hits.
- **REAL BUG fixed** (`fac04fd9`): save.c op_dbg_dump* passed
  `(const char*)guest_at(0x80126xxx)` as text_win_printf arg0 — a host
  pointer truncated into int32_t `sel` — where the guest jal sets
  a0 = the guest ADDRESS (verified vs br2eu_func_801ACF34). Callee
  dual-uses sel (out-of-range => fmt guest addr via guest_at(sel)),
  so host ptr decoded to garbage. Fixed all 16 sites + tightened the
  extern + padded missing a2/a3 with faithful stale gpr[6]/gpr[7].
  ABI-audit notes: arg-count audit showed mc_data_*/mc_read_queue are
  really 13-param (earlier '7' was regex truncation); ret_one(void)
  called with args and mc_state_init/save_blk_cmp32 edge sites are
  harmless guest-sloppiness; angle_pair_rotmat '4-arg' was a
  multiline-parse artifact. print_dispatch/hud_text_b/
  announce_param_block_init take HOST string pointers — guest_at()
  args there are CORRECT (callee guest_of()s them internally).
- Headless verify post-commits: frame 33,915+ advancing, no crash.
  master ~35 ahead of mine/master, unpushed.
- **Session 24 — ABI + frame-discipline audits (subagent-driven)**:
  - save.c unprototyped-extern ABI audit COMPLETE: 4 REAL LP64
    pointer-truncation bugs fixed (`4f11c496`) — rotmat2_build,
    rotmat_rtps_build, angle_vec_build, angle_pair_rotmat declared
    `extern int` but return `uint32_t*`; op_wrap_* fed truncated
    (void*) into clean_table guest_of() wraps -> corrupt v0.
    prim_group_build tightened too.
  - guest-frame audit (`1daa6a3c`): results_scoreboard bail exit
    LEAKED its 0x88 frame (no free/abandon) -> sp drift; 10 sites in
    cd.c/save.c used free() on bail exits (over-restores sp) -> all
    converted to br2_guest_frame_abandon(). RULE: on
    br2_bail_pending() exits inside a br2_guest_frame scope ALWAYS
    abandon(), never free(), never bare return.
  - Return-type audit (`7d0660da`): latent-trap decls tightened
    (guest_memcpy, prim_list_gte/gte_invoke returns, euler_rotmat,
    gte_op_a00428). task_node_alloc left uint32_t deliberately —
    returns guest-address-valued pointer. fnmap.c `extern void
    name(void)` block is auto-generated + address-taken only = safe.
  - battle.c vec3 out-buffers uint8_t[8]->uint32_t[2] (`d87999cc`),
    hitres u16 casts (`b19a0114`). Uninit strict sweep still clean.
  - text_win_printf arg0 bug (`fac04fd9`) verified vs generated
    br2eu_func_801ACF34; printf-family callers audited consistent.
- Headless verify: frames 40k->67k advancing post-fixes, no crash.
  master ~42 ahead of mine/master, unpushed.
- **cps_ structuring FEASIBILITY PROVEN** (analysis, no code yet):
  SCC analysis of the 10 largest cps_ bodies shows the intra-function
  CFG is essentially a DAG — cps_8012fce0 (355 blocks) has ZERO
  non-trivial SCCs, 8015d69c (332) zero, most others 0-4 tiny SCCs
  (max 7). "Loops" run through cpu->pc self-dispatch across
  invocations (the coroutine model — semantically REQUIRED, IRQ
  yield points), not intra-function gotos. So classic reducible-
  flow structuring (Phoenix-style if/else intervals) applies almost
  everywhere; only the dispatch exits + _cont resume switch must
  stay. Much more tractable than decompiler-grade CFG recovery.
- versus_fight_mash.py driving headless build for deep-path
  verification of the session-24 fixes (frame 300k+ and climbing).

### Session update 25 (cps_clean goto-fold + full regen)

- `fold_fallthrough_gotos()` added to `game/gen_cps_clean.py` and
  `cps_clean.c` regenerated wholesale (743 unique `cps_*` addrs —
  extract via `grep -oE '^void cps_[0-9a-f]+\(void\)' | sort -u`,
  protos+defs double-count otherwise). Removes `goto block_X;` when
  block_X is the next block_ label in layout order and only
  braces/else/comments intervene — 1503 no-op fallthrough gotos
  deleted. Conservative: any executable line between goto and next
  label keeps the goto.
- Regen also picked up `fix_label_decls` `;` insertion (539 -> 0
  -Wc23-extensions warnings) and canonical renames.map names in
  dispatch comments. Verified regen-vs-prior diff was comments/`;`/
  gotos ONLY — zero semantic changes.
- `fix_label_decls` now skips comment lines when scanning for a
  following declaration (7 residual label->decl sites).
- cps_clean.c gotos: 7119 -> 5620. Build clean, zero warnings on the
  file. Headless verified (frame_fingerprint advancing ~1300fps).
- Structuring path confirmed next: with fallthrough gotos gone, the
  remaining `goto block_` sites are the real CFG edges — Phoenix-style
  region analysis on the DAG is the next generator milestone.

### Session update 25b (fold rollout + pointer-cast audit)

- `fold_fallthrough_gotos` rolled out beyond cps_clean.c/cd_irq_probe.c:
  - cd_irq_probe.c regenerated --timing: 2743 gotos removed (`ad16bdf1`).
  - 29 ad-hoc transliteration files (w2_*/w3_*/w4_*/w5_*/gfx_*/recon_*/
    ev.c) post-processed with the same rule: 1092 gotos (`13b4626c`).
  - Second pass with comment/string-aware brace matching (col-0 `}`
    bare-block style in menu.c/w3_e06/w3_e08 truncated pass 1): +165
    (`a0fdec9a`). Fold is idempotent; remaining `goto block_` are all
    load-bearing forward edges.
- Structuring rescope: 84% of all 4550 cps_clean blocks are `_cont`
  resume entries (even cps_8012fce0: 354/355) — labels are intrinsic to
  the coroutine model, not accidental mess. Phoenix-style nesting can't
  remove them; true readability = reconstructing whole guest functions
  across piece boundaries (the per-function hand-port frontier).
- Warning audit (`3d379871`): **real bug** — confetti_burst_update
  else-branch did `*(uint16_t*)(guest_addr_int)` raw host derefs (3
  sites) -> wrapped in guest_at; generated uses psx_cyc_load_half.
  All -Wint-to-pointer/-Wpointer-to-int sites now audited: remaining
  are the verified guest-address-valued pointer convention
  (br2_gaddr round-trips guest addrs; (u32)(intptr_t) containers).
  -Wpointer-sign (~28) are pointee-signedness mismatches, benign.

### Session update 26 (unprototyped-extern ABI audit — 6 real bugs fixed)

- Background audit of zero-arg/unprototyped `extern` call sites across
  menu.c/game.c found 6 REAL-BUGS; all fixed in `e07d53ea`, build clean,
  headless verified (frames 17k->26k advancing).
- `cd_stream_mode_init` (menu.c): param byte was a HOST stack buffer
  passed as guest addr through cd_mode_flag_set->cd_cmd_issue (LP64
  truncation + wild guest pointer). Now br2_guest_frame(0x28) backing,
  byte written at fr+16 = guest sp+16 (disasm 0x80159CF0-0x80159CFC).
- `deferred_cmd_drain()` called with 0 args at frame_tick (game.c:1536),
  frame_present (game.c:1958), display_frame_present (menu.c:2243):
  callee reads a1 uninitialized on undispatched cmd classes -> spurious
  record clear + counter decrement. Now passes live
  clean_cpu_state()->gpr[4]/gpr[5] (stale-arg convention).
- `confirm_code_select(0x1f800000)` missing a1 at menu.c:755/2160:
  a1 feeds mc_confirm_dispatch when sel_mode not in {0,1}. Guest sets
  a1=$s2/$s3=0x1f8000e8 before jal (full_27@12722, full_31@3692/14444)
  -> pass 0x1f8000e8 literal; extern tightened to (uint32_t,uint32_t).
- Earlier same-session fixes already committed: cd_chan_attr_push
  (0x801f2650), sprite_desc_table_init(1), hit_chain/pending_hit
  guest_at(obj) wraps.
- Verification method that worked: map clean call site -> fnmap guest
  addr -> find `CPS jal -> 0xADDR` in generated/SLES_017.22_full_*.c ->
  read last cpu->gpr[5] write before jal for true a1.

### Session update 27 (ABI audit round 2 + structuring negative result)

- Audit round 2 (subagent, all 51 unprototyped externs x call sites):
  5 more REAL-BUGs fixed in `4a8d53fc` — cd_dir_read_wrap host-ptr-as-
  guest-addr + discarded return value, cd_stamp_to_sector uint32_t*
  arithmetic 4x overshoot, mc_data_* p11 host-ptr truncation (3 sites),
  menu.c FUN_8018b100 macro shadowing the real 6-arg CPS-frame wrapper
  (all args silently dropped!), battle.c task_alloc_wrap_c payload
  truncation. Build clean, versus-mash verified frames advancing.
- **cps_ structuring: NEGATIVE RESULT — approach dead.** Implemented
  `structure_regions()` (Phoenix-style single-predecessor inlining,
  SCC bail, pinned=_cont-case targets) in gen_cps_clean.py, ran full
  regen over all 743 cps_ + sampled 400/518 cpst_ addrs: **inlined=0
  everywhere**. Root cause measured: EVERY non-first block in EVERY
  multi-block function is a `_cont` switch case target — the CPS
  coroutine model calls psx_check_interrupts_at before every dispatch
  with resume=next-block, so every block is a pinned resume point.
  Label-inlining can never fire; the labels ARE the continuation
  table. Reverted the pass (dead code). Only cycles found were
  self-loops (`if(c) goto self` poll spins) — not multi-node SCCs.
- True remaining frontier for cps_ readability: per-function hand
  ports reconstructing whole guest functions across piece boundaries
  (the established clean-port workflow), not CFG structuring.

### Session update 28 (cpst_ unmask sweep + prototype tightening)

- **Rotmat family unmapped** (`ad893e5c`): the batch-24 timed-coverage
  sweep had routed 8 rotmat entries (euler_rotmat_unpack/neg/core,
  rotmat_rtps_build_half, rotmat2_pair_build_word,
  angle_vec_build_half, rotmat_half_euler_a/b) to cpst_ bodies even
  though complete clean defs existed — the deferred "peer ports win"
  question from proof/cd_irq_timing_cps.md batch-24 audit. Verified
  leaf-safe (no calls needing CPS resume, ~300cyc IRQ granularity
  bound, same exposure as already-clean GTE prim_* family) and that
  euler_rotmat_core @0x8018DC20's only entries are wrapper tail-jumps
  + DC18 fallthrough, all with t7=LUT preset — clean forward is
  semantically identical. Removed 62 clean_cps.map rows; cpst_
  bodies remain as dead code (batch-44 precedent).
- **scene_node_walk stays masked**: 47 _cont rows + guest call_guest
  handler dispatch = the coroutine/IRQ-resume class from
  proof/masked_function_override_audit.md — single clean C fn can't
  express mid-body resume. Same for all cd.c cpst_ entries (§4).
- **Prototype tightening** (`44a92a6a`): applied the audited safe list
  (~49 decls across save/menu/battle/game) matching def signatures;
  held 4 category-B () decls (ret_one/ret_stub_b/noop_fn/
  cd_subsys_reset_wrap — args provably dead, prototype would be a
  constraint violation). -Wmissing-prototype/-Wdeprecated-non-prototype
  on touched files now down to those 4 deliberate sites.
- **Two REAL BUGS caught by the tightening**:
  - dialog_sel_dispatch_wide case 6 called u16_counter_step_pad_a
    with 2 args — guest jal actually targets 0x80129B48 =
    u16_counter_step_pad_b(a0+0x1e,8). Wrong callee, wrong
    counter-wrap semantics. Fixed.
  - cd_result_wait_b_fwd dropped cd_result_wait_b's v0 (guest jr ra
    passthrough; save.c:546 consumes cd_rc). Now returns uint32_t.
- **Pointer-convention audit** (`6788b9a2`): 4 sites where a guest
  address loaded from guest RAM was cast to a pointer for a callee
  that derefs it as host ptr — pair_depth_set x2 (camera_track_shot),
  impact_fx_spawn x2 (spark_trail_task_update, LAB_80140510). All
  guest_at()-wrapped.
- Method note: `psx_slice_block` is PARKED OFF by default
  (g_psx_precise_slice=0) — cpst_ yield checks are no-ops unless
  PSX_PRECISE_SLICE=1; the live mechanism is psx_check_interrupts_at
  per-block IRQ delivery.

### Session update 29 (first whole-function cps_ hand ports)

- **cps_8013c9cc → `stage_env_task_spawn`** (`3e714244`, game/battle.c):
  ev24 env-FX task spawner. task_node_alloc(1,2,10,0x8013B72C,0,7200)
  then two 2496-byte regions of 48×52-byte GPU packet records via
  gpu_pkt_tag_0c3c/prim_group_build/fighter_chan_delta_accum/
  prim_attr_word_set/task_node_free (all already clean). 80 map rows
  removed.
- **cps_801468ec → `fighter_emit_state_run`** (`95c56376`,
  battle.c): 67-addr/284-instr fighter emit state machine — GTE CT0-7
  matrix load, mode normalize via jr table @0x801202CC {0,4,2,6,1,7},
  three bit-selected emit sections walking 4-byte record lists off
  FighterCtrl, jal waypoint stubs 0x80136F70/80/78 via new file-local
  `br2_waypoint_jal` (same contract as bind.c bind_jal: ra/pc/sp
  save-restore around clean_try_dispatch→psx_dispatch_call). menu.c
  call sites (63/929/932) repointed; bind.c FUN_801468ec body deleted.
  renames.map:322 + fnmap.c entry; 138 clean_cps.map rows removed.
- **★ self-delegate trap + fix**: a clean port that calls its OWN
  guest addr through ANY bridge (br2_call_generated/br2_call_clean/
  psx_dispatch_call/call_guest*) makes gen_clean_table.py skip the
  wrapper (recursion through clean_try_dispatch). The no-cpu fallback
  `if (!c)` in fighter_emit_state_run was provably dead — every bridge
  no-ops on NULL cpu (clean_cpu_state()==g_clean_cpu) — replaced with
  `return 0`. Rule: never self-address a bridge call in a promotable
  port; if a fallback is needed it must not name the own addr.
- **v0 subtlety handled**: on the "bit1 ran incl. 0x2000 leaf_c, bit2
  clear" path guest v0 = (s6>>2)&1 = 0 (overwritten @0x80146C24/C28),
  NOT the leaf_c result — port returns 0 there explicitly.
- Verification: gen_clean_table 10636 wrappers/0 skipped; build clean;
  headless versus_fight_mash frames advancing (36k+).
- Frontier: cps_801587c0 (46a/337i, callees hud_text_d/spr_attr_alloc_*
  clean), cps_80161630 (74a/337i, largest), cps_80126234 (guest main,
  2 blocks) — analysis agents spawned.

### Session update 30 (cps_ frontier: 801587c0 ported, 80161630 promoted)

- **cps_801587c0 → `hud_gauge_frame_emit`** (`c1e0eb25`+`de1dac85`,
  menu.c ~11615): 46-block synchronous HUD gauge/frame emitter —
  "L:"/"R:" labels (rodata @0x80120DC0/C4, verified in disc) +
  mode-selected sprite emit. variant bits[7:4] = layout
  {0x00 quad bar via spr_attr_alloc_a, 0x10/0x20 strips via
  spr_attr_alloc_c with box-edge patches}, bits[3:0] = color index
  into 5-entry table @0x80120DCC (live-in regs when >=5). Metrics
  m0..m3 = MB32(0x801F46F8/36E8/36E4/46F0)*t0>>15; t0 = 128/208/
  live-in-$t0 by mode. **Callee contract fix**: spr_attr_alloc_c
  guest v0 = record guest-addr on success / 0 on failure (was
  inverted 0/-1) — its only caller dereferences rec+14/+22.
- **★ exit-$v0 is load-bearing**: sole generated caller
  (0x8015DED0 site) does `beq v0,zero`. Port returns uint32_t with
  per-path scratch verified against CPS tail blocks: invalid mode
  ->32, alloc_c fail ->0, mode 0x10 -> untruncated rec+22 sum,
  mode 0x20 -> m3>>3, mode 0x00 -> 4th alloc_a return. RULE: for
  synchronous ports, trace v0 through EVERY exit path — the CPS
  `jr ra` leaves whatever scratch the last block computed.
- **cps_80161630 → ret_zero_e promotion** (`2573eae2`): the ~290-line
  bind.c port was already complete (all 21 callees clean). bind.c is
  skipped by gen_fnmap, so added `ret_zero_e_entry_0x80161630`
  (save.c:6008) — addr-encoded `_0x<8hex>$` name suffix gives fnmap
  an entry automatically; forwards a0, returns flag as $v0. All 74
  clean_cps.map rows retired (10589->10516 wrappers). Mid-fn addrs
  still resolve via generated dispatch if ever reached.
- **Pipeline order matters**: gen_fnmap.py BEFORE gen_clean_table.py
  (clean_table parses fnmap.c + real prototypes for arg marshalling —
  got the 5-arg/stack-arg5 ABI right automatically).
- Verification: both headless versus_fight_mash verified (frames
  advancing 70k+/300k+). 120 clean_cps.map rows retired total.
- Remaining unnamed-cps frontier: only prim_xform3_task_run
  (0x8018b100, 12a named) + flat-region 1-2-addr fragments (port as
  part of parent). The whole-function hand-port campaign for
  unnamed jal-targets is effectively COMPLETE.

### Session update 31 (shadow-row audit + camera-piece retirement)

- **battle_camera_step CPS pieces retired** (`561b4cfb`): the 355-block
  `cps_8012fce0` cluster + siblings (`cps_8012fb54/fb58/fcd0/fcd8/
  31f48/31f4c`) are NOT standalone functions — they are the continuation
  pieces of guest fn 0x8012FB10, already clean-ported as
  `battle_camera_step` (battle.c:1266). All 383 clean_cps.map rows
  removed; mid-fn resume addrs now fall back to the generated alias
  body (better per-block cycle accounting than frozen-cycle cps_).
  RULE: a `cps_*` symbol whose addr range sits inside an already-ported
  fnmap function's span is residual CPS coverage, not a port target —
  retire the rows, don't port the piece.
- **Shadow-row audit verdicts** (fnmap addr ∩ clean_cps.map LHS,
  RHS != fnmap symbol, ~65 rows): the map row SHADOWS fnmap, never
  complements. KEEP ~44 — all CD/IRQ `cpst_` rows whose fnmap bodies
  are call_guest4/br2_call_clean delegates (removing reintroduces the
  §4 wedge class); sprintf_core_engine + text_format fragments same.
  REMOVED 16 provably-dead resume PCs (pad_slot_walk x5,
  scriptop_wait_fragment x4, printf_core_piece x7) — fnmap
  self-delegates fall to generated, faithful. STILL OPEN: 3
  VERIFY-RUNTIME conflicts where fnmap and map-RHS are BOTH clean
  impls of the same guest fn — 0x80188200/0x80188308
  (prim_quad_emit vs prim_poly_emit_*a CPS twins in w4_e02.c) and
  0x80194470 (gte_screen_init_hi_entry vs _defer_mfhi). Need
  insn-level diff to pick authoritative.
- **cps_8015b190 feasibility** (menu stepper row/callback dispatch,
  175 blocks): FEASIBLE, moderate. Selector compare chain + four
  bounded jump tables (0x80121158/198/1D8/1F0, all <15/<6 bounds).
  All callees clean. Dual ABI: callers pass host desc ptr via
  fn_lookup OR guest addr via call_guest — use br2_gaddr() normalize
  (pattern: dialog_sel_dispatch save.c:3583). u16_counter_step_pad_a
  and mode_string_dispatch want GUEST addrs; print path prefers host
  print_dispatch_selfdesc. Return v0=0. Next port candidate.
- **cps_8015d69c DEFERRED** (save/media stepper, 332 blocks): feasible
  but high-risk — menu_sprite_load_sm -> cd_file_load_sm is a
  deliberately-delegated IRQ path; synchronous port needs
  br2_guest_frame + br2_bail_pending checks around the sprite-load/
  cd_timer_read retry loop or it reintroduces the starvation wedge.
  Also documented dormant in observed traces — low runtime payoff.
- clean_cps.map now ~10100 wrappers; session total ~520 rows retired.

### Session update 32 (cps_8015b190 ported + committed)

- **cps_8015b190 -> menu_stepper_row_dispatch** (`3345663e`): the 175-block
  menu stepper row/callback dispatcher is now a clean C port in
  game/save.c (~5798-5936, beside dialog_sel_dispatch_wide). Dual-ABI a0
  normalized via br2_gaddr; sel = a1 & 0xffff. Covers sel 1-17 counter
  steps (u16_counter_step_pad_a), 0x100+ print paths (varargs marshaled
  identically to wrap_8012cf64: a2/a3 = live gpr[6]/gpr[7], stack words
  sp+0x10..0x1c), four guest jump tables @0x80121158/198/1D8/1F0
  (bounds 15/6, verified against disc/SLES_017.22 EXE), sel 0x10e
  config-string path, sel-14 MMIO/scratchpad commit path. All paths
  return 0. All 175 clean_cps.map rows retired; renames.map:541;
  clean_table regenerated (wrap_8015b190 -> clean call, gpr[4]/gpr[5]
  args, gpr[2] v0). Headless versus_fight_mash verified frames
  33k->44k.
- **Cluster audit in flight**: hit_react_apply_cps (~165 rows,
  battle.c:3722 port already live — likely pure deletion),
  memcard_dialog_cps (~145 rows, save.c:320 memcard_tick port — delete
  after save/load dialog runtime pass), fighter_script_fsm_cps
  (~146 rows — HOLD pending battle.c:6031 audit + coverage check).
- **3 verify-runtime conflicts** under insn-level diff
  (0x80188200/0x80188308 prim twins, 0x80194470 gte_screen_init).
- **3 verify-runtime conflicts RESOLVED** (`517946b9`, `4156e34b`):
  insn-level diff proved the non-timing CPS transformer was silently
  dropping psx_swl/swr (keep_re whitelist) — prim_poly_emit_54a/5ca +
  prim_point_emit_48a CPS bodies lost their OT-link stores. Retired 21
  map rows + stale renames; fnmap now routes 0x80188200/0x80188308 to
  prim_quad_emit_54/5c and 0x80188434 to prim_emit_48 (previously
  unregistered). 0x80194470 gte_screen_init_defer_mfhi map row KEPT —
  CLEAN_ENT_CPS is required for the cpu->pc=0x80194478 fallthrough.
- **GENERATOR BUG FIXED** (`b82af604`): keep_re in
  gen_cps_clean.py unwrap_pgx_group now whitelists
  psx_(lwl|lwr|swl|swr); cps_clean.c regenerated restoring 152 dropped
  br2_swl/br2_swr stores (76+76). Sweep proved no other live CPS body
  affected: cd_irq_probe.c TIMING mode always emitted cpst_*, and no
  w*.c/recon CPS body covers a generated func containing psx_swl/swr
  (the only victims were the dead prim trio).
- **hit_react_apply_cps RETIRED** (`191559da`): full coordinated
  deletion — 165 map rows + 6 alt fnmap/renames + w3_e02.c body
  (~2900 lines). Clean port battle.c:3722 already covers all semantics.
- **8 _alt/_alias clusters RETIRED** (`ac607b52`): 729 map rows +
  16 renames + ~11k lines of w3 CPS bodies (battle_flow_state_machine_
  alt, player_name_entry_alt, hud_score_draw_alt, action_from_input_
  alias, ev_cmd_dispatch_alias, hud_announce_cps, cmd_input_parse_*,
  battle_bringup_a_*). All were residual scaffolding inside already-
  clean-ported fn spans; piece addrs now fall back to generated alias
  bodies. battle_slot_draw stays (deliberate IRQ-yield CPS port).
- clean_cps.map now ~7894 rows (was 8623 at session start);
  clean_table 9031 wrappers.

### Session update 33 (cps_8017caf4 hand port — fighter_motion_step)

- **cps_8017caf4 → fighter_motion_step** (`ec53156a`): hand port of the
  55-block CPS cluster @0x8017CAF4 into battle.c (~140 lines). Per-
  fighter motion integrator: mode = s8(param_h0>>8) selects 1 of 4 arms
  over the state record's halfword channels (+172/+176 bounds,
  +192/+200/+202/+204 channels, +258/+260/+262 counters, +214/+216
  velocities); shared commit tail runs the battle_reset_tail-style
  conditional reset (deferred_cmd_post + fighter_reset_fx + slot_apply_
  guest + 3 hit clears). Uses br2_ld8/16/32 + br2_st8/16 guest-access
  helpers; arm 2 faithfully models cpu->lo low-word muldiv semantics.
  55 map rows retired; headless versus_fight_mash verified (26k→65k).
- **Frontier rescanned**: ~700 cps_ clusters remain. Top-of-list audit
  (3 background agents) classifying the biggest clusters as RETIRE
  (residual pieces of already-clean ports, like battle_camera_step)
  vs PORT (genuine unported) vs KEEP (IRQ/coroutine). Notable: many
  cluster bases sit 0x80–0x600 bytes after a named renames.map entry —
  strong residual-piece smell.
- **cps_801393b8 scoping** (34 rows, 1148B): GTE-using FX sprite
  placement routine, SPLIT across ≥3 clusters (801393b8→80139834→
  80139d98/impact_fx_type_alias) with gte_execute/rtps coord transforms
  + signed-div-8/div-4 halfword smoothing. Multi-cluster port — NOT a
  quick win; defer unless audits clear the field.
- **0x80126xxx region**: ~200 tiny clusters (1–6 rows) — init/atexit
  trampolines + small system fns (bzero wrapper → tail-jump chains).
  Low per-port value; batch candidate only if a shared convention
  emerges.

### Session update 34 (hit_react_apply crash fix + 246-row retire batch + wedge bisect)

- **REAL BUG FIXED** (`b3317582`): `hit_react_apply` passed
  `(uint8_t*)(intptr_t)def` — a guest ctrl address — as the HOST
  motion pointer to `trig_lut_read`/`trig_vel_flat`/`trig_up`/`trig_diag`
  (resolve.c callers pass an already-translated host ptr). Host deref
  at literal guest addr `0x1f8xxxxx` → SIGSEGV `KERN_INVALID_ADDRESS
  at 0x1f8002a2` on the battle_intro_flow → fighter_pair_update →
  hit_react_apply path. Found via `PSX_NO_CPS=1` runtime. ALSO fixed
  earlier this session (same commit chain): `hitres0`/`hitres1`
  redeclared `short[4]` — decompiler split each 8-uint8 slot into
  2-short + scalar; index-2 writes smashed `fighter_pair_update`'s
  saved x28 → garbage a3 → same crash class.
- **246 rows retired** (`d8a82e03`): audit-verified RETIRE spans —
  script_stream_tick (23), LAB_80137acc+LAB_80137cd0 opcode-dispatch
  (45), camera_track_shot (26), intro_movie_state (46),
  slot_attr_packet_build (87), fighter_atk_dir head (19).
  **display_page_commit span (19 rows, cps_8015e8bc) KEPT** — audit
  flagged its entry piece carries a prologue (possible alternate call
  entry); zero-cost insurance pending runtime smoke.
- **Boot wedge bisected to 0x80194000–0x801A0000**: `PSX_CPS_KEEP`
  env filter (clean_table.c:~34651, ranges of `lo-hi` keep cps_ ONLY
  inside; generated for the rest; named ports never filtered).
  Results: keep-80190000-801A8000 → WEDGED (gs=0, state
  `0000000020621280`); keep-complement-of-80194000-801A0000 →
  progressed (`...a0401e80`); keep-80198000-801A0000 → all-zeros
  (AMBIGUOUS — log shows stall in early VECWR/kernel-init, likely
  sparse-cps config hits a different early path or needs longer than
  the 120s probe). Region contents: the CD-driver coroutine cluster —
  ~1291 rows, mostly `cpst_*` timing variants (cpst_8019dad0 alone 222,
  cpst_80199440/cdst_80196370/cdst_80196e14 ~50-70 each) + named
  cd_irq_init_seq/cd_response_pump/cd_kobj_*. **`PSX_NO_CPS=1` runs
  the full game on generated paths — every RETIRE verdict is safe by
  construction; use it to verify any future mass-retire before commit.**
  Next step for wedge: per-FUNCTION isolation inside the region —
  bisect by retiring map-row ranges for the big cpst_ entries
  (rebuild-per-test), or extend PSX_CPS_KEEP granularity.
- **Pending audit PORT candidates** (9d974fa9): task fn @0x8013f828
  (~46 rows, KEEP→PORT as one fn — live task callback, GTE);
  cps_8013dbd8 (25, ends task_packet_emit @0x8013e0f0, GTE);
  cps_8013ae1c (26, ends fx_record_alloc @0x8013b088, jump-table
  @0x80120158); cps_80134c30 + continuation pieces (port as one fn
  ending @0x80134e44); cps_8014c324 (20, ends resource_rebuild_b
  @0x8014c76c). KEEP (do not touch): cps_8017b8d4, cps_8017e4d4,
  cps_8017e6b0, cps_8013c5e0 (unported generated gaps).

### Session update 34b — WEDGE ROOT-CAUSED (region proven, removal puzzle open)

- **Wedge mechanism fully diagnosed**: all-cps boot wedges at gs=0 with
  an **IRQ storm** — `i_stat bit0` (VBLANK) pending forever,
  `vblank_deliver`≈6.8M vs `vblank_ack`=6 (handler never acks). CPU
  spins in `cd_cmd_issue` (0x80196E14, 191M clean hits) ↔
  `cd_result_wait_a` (0x801968CC, 31M) — a CD command returns v0=-2
  forever; take_pc/epc pinned at 0x80196E14, ra=0x80126220 (post-
  `jal guest_main` break). Region = the CD-driver CPS/cpst_
  transliteration cluster.
- **PROVEN FIX (runtime)**: `PSX_CPS_KEEP="0x80120000-0x80194000,
  0x801A8000-0x801C0000"` (generated for 0x80194000–0x801A8000) →
  boot reaches **gs=06**, VBlank ack≈deliver (no storm), CD active,
  state evolving, versus-mash compatible. Bug lives in cps_/cpst_
  transliterations inside **0x80194000–0x801A8000** (~80KB, 1904
  clean_cps.map rows / 239 fns; biggest: cpst_8019dad0 cd_chan_attr_
  push 222, cpst_8019d740 75, cpst_80196370 73, cpst_80199440 65,
  cpst_801a8410 65, cpst_80196e14 cd_cmd_issue 53).
- **⚠ REMOVAL ≠ FILTER puzzle (next session's first task)**: deleting
  the same 1904 rows from clean_cps.map + regen → build crashes to
  PC=0 in early boot (`execution completed`, ~4M insns), EVEN with
  PSX_CPS_KEEP set. KEEP-filtering the identical addresses works.
  clean_find is exact-match so both paths return 0 → generated — yet
  outcomes differ. Hypothesis: some region addresses are cps_-only
  piece/resume PCs with NO generated block entry; KEEP-filtered
  entries still exist so a *different* dispatch (e.g. fnmap/call_
  generated wrappers, or the cpu->pc self-dispatch resume path)
  handles them, while table-absent addresses hit a null path. Find
  the first PC=0 crash addr (clean_trace/dispatch_tail before exit)
  to identify the gap. Alternative: keep rows but force generated via
  a build-time flag mirroring KEEP semantics exactly.
- **Half-region tests inconclusive**: generating only
  0x80194000-0x80198000 or only 0x80198000-0x801A8000 both stall
  early (VECWR/VECGA kernel-init, ~30-line logs) — likely the
  cps_↔generated boundary itself needs BOTH halves consistent, or
  early-boot IRQ handlers in the kept half break. Only FULL-region
  generated is proven.
- **Named fns in region** (renames.map, NOT cps_ rows — unaffected
  by row removal): cd_intc_dispatch 0x8019A8EC, cd_chan_attr_push
  0x8019DAD0, cd_cmd_issue 0x80196E14, cd_result_wait_a 0x801968CC,
  chan_job_pump 0x801A0110, cd_queue_a_read 0x801A1148,
  cd_cb8_dispatch 0x8019AE68, bios_tramp_b017 0x8019AD60 — the CD
  driver proper. The buggy transliteration is probably one of the
  cpst_ timing variants of these.

### Session update 35 (wedge puzzle SOLVED + frame-1467 crash root-caused to cpst_8018cfdc)

- **Removal-vs-KEEP puzzle RESOLVED**: deleting the 1924 clean_cps.map rows
  in 0x80194000–0x801A8000 is dispatch-equivalent to the proven
  `PSX_CPS_KEEP` config — PROVIDED every fnmap-named addr the cps rows
  shadowed is force-generated. `gen_clean_table.py` gained a
  `GENERATED_ONLY` set (47 addrs = every deleted row that also had a
  renames.map entry; the original 22 was incomplete — cd_cmd_issue
  0x80196E14, cd_result_wait_a 0x801968cc etc. were missing and their
  flag-0 clean wrappers ran where generated CPS frames were required).
- **NEW deterministic crash found + fixed**: `DISPATCH FATAL: misaligned
  target 0x00120201` at ~frame 1412–1467, ra=0x80126220 = the
  post-`jal guest_main` break — i.e. guest_main RETURNED via the
  bail-unwind path. **Pre-existing under PSX_CPS_KEEP** (old table +
  env reproduces identically); the earlier "proven fix" only fixed the
  gs=0 boot wedge, nobody ran it past ~frame 1412. Bisected with
  PSX_CPS_KEEP ranges (~3 min per probe): culprit = the
  **cpst_8018cfdc coroutine (cd_file_load_sm, 25 map rows)** — its clean
  CPS transliteration corrupts flow on file loads (~frame 1467 CD
  activity). `PSX_NO_CPS=1` never crashed (45k+ frames) confirming
  generated is authoritative for this fn — consistent with §4
  (cd_file_load_sm is already a delegated port calling
  `br2_call_clean(0x8018cfdc)`; with the rows gone it falls through to
  `psx_dispatch_call` generated).
- **Fix**: retired all 25 cpst_8018cfdc rows. Verified: boot healthy
  (gs=06, vblank ack≈deliver), 63k+ frames no crash, versus_fight_mash
  driving. NOTE: bisect configs were MIXED (entry piece clean + tail
  pieces ≥0x8018d000 generated) — every crash config had the entry clean;
  every clean config had all 25 generated, so the fully-clean coroutine
  is itself buggy, not just the boundary.
- **Watch for siblings**: other cpst_/cps_ auto-transliterations may
  have the same latent bug — whack-a-mole via the same KEEP-bisect if a
  new frame-N crash appears. `tools/bisect_keep.sh` +
  `tools/wedge_test.sh` are the probe harness.

### Session update 36 (ATTRACT-EXIT regression ROOT-CAUSED to guest_main clean port)

- **Symptom**: master @bbbd6966 boots to attract (gs=6) but NEVER exits —
  pad input dead everywhere (title/versus unreachable). Old commit
  d11b51d0 (pre-clean-port era) verified working.
- **A/B isolation**:
  - `PSX_NO_CLEAN=1` (all generated) → attract exits on START, reaches
    title gs=5 → mode menu → gs=8 versus flow. **Clean layer is the bug.**
  - `PSX_NO_CPS=1` (CPS transliterations off, named ports stay) → still
    stuck in attract. **CPS transliterations exonerated.**
- **Bisect** (`tools/bisect_clean_named.py` + `tools/attract_exit_test.py`;
  `CLEAN_EXCLUDE` + `PSX_NO_CPS=1`, ~2.5 min/probe): narrowed 1555 named
  clean entries → 51 addr clusters → single entry:
  **`0x80126234` = `guest_main` clean port** (wrap_80126234, committed
  cf3dea17). Excluding ONLY it (generated main) restores pad/attract.
- **Call-graph audit PASSED**: extracted every jal target from generated
  `br2eu_func_80126328` (the state-machine body the clean port merged)
  and matched all 7 states' call sequences 1:1 — no missing/extra calls.
  Entry chain 80126234→80126170→boot→loop is faithful.
- **Runtime evidence**: channel records @0x801ff080/170/260 (0xf0 stride)
  show runtime fields (+0x24,+0x34,+0x44,+0x54,+0x60) populated on the
  working build, zeroed on broken — pad/device channel poll starved.
  IRQ state identical both builds (vblank deliver≈ack, same masks);
  SIO tx_writes massive on both. Attr records 0x801befa8/ca stay template
  in BOTH builds during menu/attract — they are battle-path only, NOT
  the menu input source (menu reads `_g_pad_buffer` = scePadRead output).
- **Prime suspects** (unresolved): (a) IRQ/interrupt-check cadence —
  generated checks `psx_check_interrupts_at` at EVERY basic-block
  boundary; the merged clean mega-loop only polls via `br2_irq_poll`
  inside frame_tick (2x/frame) + per-dispatch entry checks — a
  sub-frame device deadline (SIO/channel timer) may starve;
  (b) guest-frame/sp discipline across the never-returning mega-loop;
  (c) a state byte the generated chain updates that clean doesn't.
- **Next**: instrument the channel-poll fn ptr (record+0x00 table,
  ~0x801d9xxx code ptrs seen in rec3) with pc_probe on both builds to
  confirm the poll never runs vs runs-and-finds-inactive records; then
  audit guest_main for the per-frame yield/BIOS-call boundary the
  generated chain hit that the clean loop misses.

### Session update 36b (guest_main bug narrowed to channel-slot ARM path)

Follow-up probes on the attract/pad regression (culprit = guest_main clean
port @0x80126234, proven by CLEAN_EXCLUDE bisect):

- **Channel queue service RUNS on broken build**: clean_stats shows
  cd_cmd_queue_service (0x801a189c) 440k hits, op_flag_fn_check
  (0x801a1834) 1.7M hits — the IntRP handlers dispatch fine as clean
  ports. pc_probe 0-counts were a false signal (clean dispatches don't
  hit generated block leaders).
- **Queue gates all pass**: BE7B8=1, BE7D4(1)>=BE7D0(0), table base
  BE7B4=0x801ff080 identical both builds; drain fns 0x801a1b50/0x801a1e84
  fire on both.
- **Slot records never ARM**: 0x801ff080/170 runtime fields (+0x24
  active=1, +0x2c, +0x34, +0x44, +0x54=0101010101, +0x60) populated on
  working, all-zero on broken. Slots hold ptrs to pad report bufs
  0x801befa8/ca at +0x30 (written by cd_channel_table_init — identical).
- **fn-ptr table @0x801c4784 DIFFERS between builds**:
  BROKEN=0x8003FD44, WORK=0x80047968 (both in low 0x8003-0x8004 region,
  not 0x801a game code — likely kernel/2nd-segment pointers whose value
  depends on init order/state). cd_channel_main_init does "two jalr
  calls through fn slot @0x801c4784 on channel bases 0x801ff080/+0xf0"
  — the slot ARM calls. Prime suspect: those jalr targets (or the
  table contents) diverge because guest_main's clean init path leaves
  different state when cd_channel_init_seq runs.
- **Caveat**: record diffs were captured WORK=title(gs5) vs
  BROKEN=attract(gs6) — partially state-confounded; the +0x24 active
  flag pattern is still the best lead. Attr records 0x801befa8/ca are
  battle-path only (template in menus on BOTH builds) — menu input is
  `_g_pad_buffer` (scePadRead output), a separate path also starved.
- **Next**: identify what writes 0x801c4784 (fn-ptr table install in
  cd_channel_table_init/cd_handler_*_install) and why the value differs;
  trace the two channel-init jalr calls in generated 0x801a1a40.

### Session update 36c (pad-path forensics — records vs pad_buf)

- cd_channel_main_init's two jalr calls go through fn ptr **0x801BE784**
  (=0x801a3850 `cd_cmd_rec_clear`, a record scrub — NOT the arm path;
  earlier 0x801c4784 lead was a different table, red herring). Fn table
  @0x801be780-0x801be79f is byte-identical on both builds.
- pad_buf located: `7f1c` signature at **0x801fffd0** both builds
  (pad_buf[1]=0x1c7f init). After a 60-frame START press the buffer
  shows NO button data on EITHER build — scePadRead either isn't the
  menu source or writes elsewhere/format differs.
- Attr records 0x801befa8/ca compared in SAME state (both gs=6
  attract): WORK=`00 41 ff ff` pattern, BROKEN=`ff 00 00 00` — real
  divergence in the pad-report records, written by the channel pad-job
  completion (SIO read → report buf). The poster of pad-channel jobs
  is still unidentified — channel_script_emit* family is battle-side
  (hit FX), not pad.
- SIO itself is healthy on broken (tx_writes millions, pad_buttons
  register on emulator side). The missing link is specifically the
  pad-channel JOB that fetches reports into 0x801befa8/ca.
- Open question for next session: which guest function posts the
  periodic pad-read job into the 0x801ff080 queue (likely a per-frame
  driver inside the match/attract path or an IntRP-driven coroutine),
  and why guest_main's clean loop prevents it.

### Session update 37 (ROOT CAUSE FOUND + FIXED — ctx_fn_send arg forwarding)

- **The attract/pad regression is SOLVED.** Culprit was NOT guest_main —
  it was `ctx_fn_send` (0x801a30c0, game/save.c) dropping arguments on
  its fn-ptr jalr.
- Mechanism: ctx_fn_send resolved the channel fn-ptr via `fn_lookup`
  and called the clean port with ONE arg (`fn(guest_of(a0))`), dropping
  a1-a3 and the $t0 link target. The callee (cd_cmd_state_commit,
  0x801a3d84 via 0x801be798) ran with a garbage a1 → the channel-record
  ARM chain never completed → slot records @0x801ff080 never got
  +0x24 active flag / command words → pad report buffers starved →
  attract could not exit on START.
- Fix: route through `br2_call_clean(fn_g, a0..a3)` which forwards all
  four arg regs + sets $t0 — faithful to the guest jalr.
- Bisect path: `tools/arm_bisect.py` polls slot-ARM
  (0x801ff080+0x24 active, +0x40 cmd44=0405ff00) — ~100s/probe.
  Narrowed 1555 entries → cluster 46 → sub13 → 5 candidates
  {0x801a30c0, 0x801a3108, 0x801a31e0, 0x801a328c, 0x801a3350};
  excluding 0x801a30c0 alone restored ARM.
- **guest_main (0x80126234) clean port RESTORED** — the earlier
  bisect attribution was a false positive (the same ctx_fn_send defect
  was still live; excluding guest_main perturbed dispatch enough to
  mask it). Removed from GENERATED_ONLY in gen_clean_table.py; note
  the subagent structural concerns (no CPS IRQ-boundary checks, stale
  resume PC, unset s-regs) remain VALID for future hardening but are
  not currently breaking anything.
- Verified (commit 7210f213, port 19681): slot ARMED cmd44=0405ff00,
  attract exits (5,0)→(5,1) title→(5,2) mode menu→(8,x) versus flow→
  (3,x) gameplay states — full menu/versus navigation works.
- **Lesson for future bisects**: an exclusion that "fixes" a symptom
  may only perturb timing — always confirm the true culprit by fixing
  the mechanism, not just excluding the site.

### Session update 38 (F1 menu-callback fix + asset-extraction fleet + audit round 3)

- **F1 latent bug FIXED (9e2eff75)**: menu-stepper callbacks dispatched via
  `fn_lookup` + direct C call staged NO guest arg regs — a clean cb reading
  cpu->gpr[4]/[5] saw the outer fn's stale values instead of the jalr args
  (desc guest addr, row code). Fixed at menu.c:3062/4819/5284 (CB_CALL macro)
  and game.c menu_stepper_redraw by staging gpr[4]/[5] before each direct cb
  call; gpr[6]/[7] already carry the live a2/a3 passthrough. Verified: boot
  ARMED, attract exits → (5,1) title.
- **Agent fleet (user-directed parallel RE)**: worktrees
  br2-wt-devin-a (CPS cluster 0x8013f828), br2-wt-droid-b (cps_8013dbd8 +
  cps_8013ae1c), br2-wt-droid-c (cps_80134c30 + cps_8014c324 — in progress),
  br2-wt-devin-d (indirect-call audit completion: resolve.c:3283 a3=0,
  cd.c trace-callback family ~5355-7530, battle.c:18634/18711, gpu_invoke).
- **Asset extraction workspace**: ~/Projects/br2-assets/ (NOT this repo —
  game data never committed per ASSET_POLICY.md). catalog/catalog.json +
  REPORT.md: all 302 cd/ files verified against ISO9660 (301 files, 0
  missing, ~481MB). formats/ has FORMATS_ACT_ANI.md + FORMATS_DAT.md +
  parse_act/parse_ani/dump_dat.py. In flight: audio (.SND/.XA/.STR→wav),
  stage/UI/common formats, character .DAT section decode.

### Session update 38b (droid-b merge + CMake GLOB gotcha)

- **Merged `agent/droid-b` (`08fa9faa`)**: clean ports
  `task_packet_transform` (0x8013dbd8, 634 LoC) + `fx_record_update`
  (0x8013ae1c, 380 LoC) in new files `game/task_packet_transform.c` /
  `game/fx_record_update.c`; 51 clean_cps.map rows retired. Build +
  headless boot verified (attract ARMED).
- **⚠ CMake GLOB gotcha**: `game/*.c` is `file(GLOB)` at configure time —
  agents adding NEW .c files must re-run `cmake -S . -B build` before
  `cmake --build`, else link fails with undefined `_<newfn>` symbols.
- Master @ `068c0036`. Remaining fleet: devin-a (anim workblock port,
  recon_80138.c +1134), droid-c (cps_80134c30+cps_8014c324, verifying),
  devin-d (indirect-call audit r3, 7 files).
### Session update 38c (droid-c merge — two CPS clusters promoted)

- **`cps_80134c30` → `channel_script_emit_slot_cycle`** in `game/battle.c`.
  Reassembled the five generated pieces ending at `0x80134e44`; preserves
  the four primitive-task emissions, the halfword phase advance, the
  sprite-slot commit selector, its live fifth stack argument on the two
  arms that do not store it, and the guest stack frame.
- **`cps_8014c324` → `resource_task_prepare`** in `game/menu.c`.
  Reassembled the 20-block resource/task setup ending at the separate
  `resource_rebuild_b` entry `0x8014c76c`; preserves task creation,
  descriptor-copy gates and byte/halfword stores, stack frame, and return
  `$v0`. Removed all 20 CPS map rows.
- Added both names to `renames.map`, regenerated `fnmap.c` and
  `src/clean_table.c`; no `clean_cps.map` rows remain for either cluster.
- RelWithDebInfo build succeeds. Headless run reaches attract and the
  title/mode menu, then Options, with frames advancing and no crash.
  The lifetime `clean_stats` sample did not show either new entry, so
  that navigation is boot/regression evidence, not proof those two
  target paths executed.


### Session update 38d (ALL 4 agent branches merged + verified)

- **Merged `agent/droid-c` (`b524eb00`)**: `channel_script_emit_slot_cycle`
  (cps_80134c30→0x80134e44, battle.c) + `resource_task_prepare`
  (cps_8014c324→0x8014c76c, menu.c); ~52 rows retired. Agent hit droid
  rate-limit at commit time — orchestrator committed staged work.
- **Merged `agent/devin-a` (`c25fe49a`)**: `anim_workblock_tick`
  (0x8013f828 cluster, 65 rows) — per-frame GTE vertex-transform task
  callback, +1134 LoC in recon_80138.c.
- **Merged `agent/devin-d` (`40a25692`)**: indirect-call audit round 3 —
  ~30 sites across battle/cd/game/save/resolve/bind/clean_bridge now
  forward live arg regs (jr-vs-jalr semantics verified vs generated).
- **clean_table.c merge conflicts resolved by REGEN**
  (`python3 game/gen_clean_table.py`) — never hand-merge generated files.
- **Verified on merged master (`c49caf96`)**: build clean, attract exits
  → title → mode menu → **VERSUS FIGHT gs=8 ph=8 sustained 90s+** with
  anim_workblock_tick live (per-frame task). All 5 pending-audit PORT
  clusters now landed.
- **Next wave launched**: devin-e (0x8012 small cps_ clusters batch),
  devin-f (0x8014–0x8017 self-contained clusters). droid CLI is
  rate-limited ~4.5h — use devin -p for new spawns.

### Session update 39 (wave-2 merged + frontier RE-MEASURED — static jal coverage ~DONE)

- **Merged `agent/devin-e` (`1ca60cfe`)**: 10 blk=2 "candidates" were ALL
  dead CPS residue inside already-ported fns — 58 clean_cps.map rows
  retired; only real entry was alias `0x801289F0` → `ret_t0_lo16`
  (battle.c). KEY LESSON: worklist blk/ext filter surfaces intra-fn
  residue; pre-filter candidates with an EXE jal/j-target scan
  (/tmp/jal2.py pattern) before porting.
- **Merged `agent/devin-f` (`934d2020`)**: 4 ports — `desc_param_bytes_
  dispatch` (0x8017d6ac, menu.c), `slot_flags_patch` (0x801484e8),
  `entry_rate_seed` (0x80175a18, action.c), `desc_f88_sel` (0x8017a990,
  desc_leaf.c CPS-idiom); +40 residual rows retired.
- **FRONTIER RE-MEASURED (new tools, reusable)**:
  - `src/clean_table.c` covered-set vs EXE `jal` targets: **only 3
    uncovered jal targets outside GENERATED_ONLY** (0x8018cfdc =
    cd_file_load_sm known-delegated, 0x80198190, 0x801a2560). Static
    jal coverage in 0x8012–0x8017 is effectively COMPLETE.
  - Runtime fn_entry trace during versus FIGHT (`fn_filter` +
    `fn_entry_dump` windows; tools pattern in /tmp/fn_collect.py): only
    ~30 unique entries execute, ALL in the 0x8018–0x801A CD band.
  - **The hot path IS the generated CD-driver region** — commit
    `bbbd6966` deliberately deleted 1924 clean_cps.map rows in
    0x80194000–0x801A8000 (cps_/cpst_ transliterations wedged); those
    pieces + the ~47 GENERATED_ONLY addrs now run generated BY DESIGN.
    cd_irq_probe.c cpst_ defs for those addrs are currently unreferenced.
  - **True remaining frontier = the §4 class**: GENERATED_ONLY fns +
    the 0x80194000–0x801A8000 band, all needing cd_response_pump-style
    internal cpu->pc continuation ports. Everything else is either
    ported or dead residue.
- **Wave 3 launched**: devin-g (§4 spike — one GENERATED_ONLY clean
  port, ports 19780), devin-h (0x8015–0x8017 cps_ batch w/ jal-scan
  pre-filter, port 19781). Asset subagents: model50 face/prim stream,
  stage/effect + .ANI record grammar (br2-assets).

### Session update 40 (GENERATED_ONLY restoration proven + wave-3/4 fleet)

- **GENERATED_ONLY restoration WORKS** — devin-g restored
  `cd_kobj_param_copy` (0x8019E5CC): re-added its 3 clean_cps.map rows +
  dropped the GENERATED_ONLY entry → clean CPS dispatch, verified versus
  fight 152k+ frames. Proof: proof/cd_kobj_param_copy_restore.md.
  This converts the §4 frontier from "needs hand ports" into "mechanical
  row-restore + runtime verify" for every addr whose cpst_ body exists.
- **devin-i (GENERATED_ONLY sweep) died mid-batch-1** (~16:03, process
  gone, uncommitted work left). Relaunched as devin-i2 with resume
  prompt; it wrote /tmp/verify_batch.sh (boot→attract→versus mash ~160s
  per batch) and is verifying batch-1 (cd_kobj_mcall_58/5c) on :19783.
  LESSON: `devin -p` agents can die silently — always check `pgrep -f
  br2-wt-<name>` AND look for spawned game/mash processes as liveness
  proof; keep batches small + commit per batch.
- **Merged `agent/devin-h` (`89924819` → `31b8750a`)**: 6 descriptor-op
  ports in 0x8017 band (desc_s12_cond_store, desc_flagword_b27_clear/set,
  desc_op7_dispatch 7-op live-$v1 table, desc_ret_empty_c,
  desc_ret_a2p4_c); 26 rows retired. Note: desc_op7_dispatch reads live
  $v1 via clean_cpu_state()->gpr[3] — mid-function entry pattern.
- **Wave-4 launched**: devin-j on 0x8014–0x8016 cps_ readability band
  (worktree br2-wt-devin-j, port 19784), same pre-filter rules.
- **Asset side (br2-assets)**: model50 H-tag family (`0x010000xx`)
  SOLVED — they are Gouraud normals+positions (RTPT pos pass + MVMVA
  normal pass → IR1/2/3), NOT UVs. htags.py decodes all files;
  .faces.obj now 627 faces/0 unresolved per char. Real UVs live in
  texpage sections (sec04/05) — open item. .ANI EV event streams fully
  disassembled (90,924 records, 100% branch-validated).
- Master verify: versus fight mash on :19790 sustained deep into CD
  loads, zero wedge (binary 2743ddb9, pre-devin-h merge).

### Session update 41 (GENERATED_ONLY sweep ~50% + 0x8014-16 band EXHAUSTED + model50 UVs SOLVED)

- **devin-i sweep status**: 21/46 GENERATED_ONLY addrs restored and
  merged (master `79d4c890`). Big wins: `cd_response_pump` (0x801979F8,
  372k hits in versus CD streaming now clean-CPS), `cd_cmd_sequence`,
  `cd_subsys_init_full`, `cd_kobj_init_a/b`, `cd_kobj_b56/b57_commit`,
  `cd_kobj_mcall_58/5c`, `gpu_state_patch_submit_3w`,
  `cd_hw_chan_release_all`, `cd_cmd_rec_arm_{extent,op}`, first
  `--timing` cpst_ transliterations (`cpst_801990f0`, `cpst_8019a6e0`).
  First wedge-class revert hasn't happened yet — every restored batch
  verified 200s versus mash, miss_total=0. Currently on the heavy
  cd_timer_read/vsync_wait_n batch.
- **devin-j band done**: 0x8014–0x8016 exhausted — 9 ports + 63 dead
  rows retired (`gpu_pkt_grid_build` was the only real fn left).
  Remaining there: only the 3 forbidden coroutines + KEEP rows.
- **br2-assets model50 COMPLETE**: UVs were hiding in plain sight —
  textured tags (09/0d/11/15 + 0x40049/4d/51/55) carry GP0 texcoord
  words in the attr stream; H-family textured tags map to FT3/GT3/
  FT4/GT4. faces.py now emits v/vt/vn/f — 202 files regenerated,
  57,854 texcoords, ~84% faces textured. Earlier "no UVs" verdict was
  a misread of the gte_cc normal loads.
- Worktrees: master + br2-wt-devin-i only.

### Session update 42 (devin-k — GENERATED_ONLY wedge-class restore SOLVED via CPS call-drive fix)

- **3 wedge-class addrs restored + verified** (`6aadac3c`):
  `cd_chan_full_init` 0x8019A814 (3 rows), `cd_chan_slot_set`
  0x8019AABC (20 rows), `cd_ext_init_once` 0x8019B308 (7 rows) — all
  rows verbatim from `bbbd6966^`, bodies already generator-current.
  0x8019B310 cd_dma_chan_init stays GENERATED_ONLY (faithful
  cpst_8019b310 embedded-entry body now exists in cd_irq_probe.c).
- **ROOT CAUSE of the restore wedge — class-level bug, now FIXED**:
  synchronous clean-first call sites ran `clean_try_dispatch` exactly
  ONCE. A CPS piece ending in tail jal/jr leaves the chain pending in
  `cpu->pc`; the helper restored pc and returned → callee truncated
  after piece 1. cd_ext_init_once set @0x801BDEA0=1 but
  cpu_critical_enter/cd_ext_table_init/OpenEvent never ran → BIOS
  TestEvent spin, gs=00 livelock. This is the likely systemic blocker
  behind MOST remaining GENERATED_ONLY "wedge-class" addrs.
- **Fix**: `br2_clean_call_drive()` (src/clean_bridge.c) — after a
  successful clean_try_dispatch, single-steps pending cpu->pc through
  `psx_dispatch_game_compiled` until the chain returns to entry $ra.
  Wired into all 8 call sites: call_guest, call_guest4, br2_call_clean
  (clean_bridge.c), cd_jal (cd.c), bind_jal (bind.c),
  br2_waypoint_jal (battle.c), br2_jal (ev.c), wb_jal (recon_80138.c).
  NOT psx_dispatch_call — its sp_at_call contract assumes pre-prologue
  entry and would misread mid-frame sp as recursion.
- **Verified**: two headless runs — 0x8019b308 alone 218k+ frames
  versus; all three 197k+ frames versus, multiple rounds, zero wedge.
  Proof: proof/generated_only_cd_irq_restore.md.
- **NEXT**: the remaining GENERATED_ONLY wedge-class addrs should now
  be retried — the call-drive fix likely unblocks them. devin-i's
  sweep may hit/confirm this independently.

### Session update 43 (GENERATED_ONLY = 0 — sweep COMPLETE + 3 coroutine ports)

- **GENERATED_ONLY sweep FINISHED — 0 remaining.** All 46 bbbd6966-collateral
  addrs restored to clean CPS dispatch. Final addr `cpst_8019e39c` restored
  directly on master (ac8fc840) after devin-m proved the rest.
- **devin-m: 18/18 wedge-class addrs restored** in 4 verified batches
  (78eef5b1, adf17186, 0b777509, bc367643) — the `br2_clean_call_drive` fix
  unblocked ALL of them, zero wedges. Notable: `0x8019b310` cd_dma_chan_init
  restored via its embedded entry `cpst_8019b308`; cdrom read/chan/init
  cluster fully clean now.
- **devin-l: 3 largest remaining coroutines hand-ported** —
  options_menu_stepper_cb (0x8015EE40, 96 rows), screen_menu_stepper_cb
  (0x80160A64, 133), save_menu_stepper_cb (0x8015D69C, 332) → ~4700 LoC in
  game/recon_8015.c. Jump tables verified against live guest RAM.
  CAVEAT: menu-only paths — fight mash doesn't invoke them; statically
  validated, no regression proven.
- **devin-i killed + worktree cleaned** — its sweep was subsumed (was
  wedge-looping on old base without the drive fix).
- **clean_table.c: 6316 wrappers, 17 skipped (all self-delegate).**
- **NEXT frontier**: ~1900 residual cps_ piece-rows → next targets are
  memcard_dialog_cps (146 rows, w3_e06.c) and fighter_script_fsm_cps
  (146 rows, piece-entries inside already-ported battle.c fn) — devin-n/o.
- Tooling note: tools/versus_fight_mash.py cannot exit attract (no gs==6
  handler) — use arcade_fight_mash.py for verify.

### Session update 44 (parallel fleet wave — 8 lanes, retire-vs-port triage)

- **Fleet**: devin-q/r/s/t/u/v/w/x spawned on disjoint clean_cps.map
  clusters (~1600 rows). Ports 19860-19867.
- **devin-t merged (`82bc591c`)**: desc_flagbit_dispatch→vm.c (41 rows)
  + 40 dead EV14 dispatcher rows retired.
- **devin-r merged (`e2f4239a`)**: 262 rows RETIRED not ported —
  cpst_8018e590/8018ef6c are intra-function CPS pieces inside already-
  clean printf_core/sprintf_core (generated bodies unreachable);
  cpst_801b0db8 was shadowing clean scene_node_walk. Proof:
  proof/cpst_8018e590_8018ef6c_retire.md. Lesson: run the shadow-audit
  (jal-reachability + clean-entry check) BEFORE porting cpst_ clusters.
- **devin-v merged (`f823e5bc`)**: 8 cpst_ clusters → NEW FILE
  game/recon_8019.c (4149 LoC), 187 rows. Bodies keep timing-faithful
  form (all psx_cyc_step/lwc2/gte calls verbatim) + CPS resume-switch
  contract. Verify: FIGHT 57k+ frames.
- **⚠ Build gotcha**: `cmake -DCMAKE_BUILD_TYPE=Release` defaults
  PSX_DEBUG_TOOLS=OFF → no TCP debug server, mash scripts silently
  fail. Configure worktrees with `-DCMAKE_BUILD_TYPE=RelWithDebInfo`
  (or `-DPSX_DEBUG_TOOLS=ON`) or the debug port never opens.
- **Progress**: 31.18% clean-port; ~4400 CPS rows remain.

### Session update 45 (devin-ab — straggler sweep: 3 ports + 228 retire rows)

- **Ports (verified)**:
  - `desc_u16pair_dispatch` (0x8017B8D4, 19 rows) + `desc_flagcond_store`
    (0x8017E6B0, 18 rows) → game/recon_8017b.c — commit `343bb249`.
  - `op_verts_a558` (0x801AA558, merged 9 cpst_ pieces + 0x801AA95C
    epilogue, 16 rows) → game/recon_8019.c — commit `f92ff9fb`.
- **Retires (verified)**:
  - 23 residual rows inside clean `midpoint_angles_set` — `0dc36092`.
  - **NEW AUDIT RULE**: a cps_/cpst_ cluster is retirable when EVERY row
    addr has a `generated/SLES_017.22_dispatch.c` entry routing to the
    faithful `br2eu_func_*` body AND the cps_ source is a transliteration
    of that same function (check the `— clean CPS transliteration of`
    comment). The CPS layer was coverage scaffolding; where generated
    dispatch covers all piece-entries the rows are pure duplicates.
    Scriptable check: row addr ∈ dispatch table.
  - 120 rows (9 clusters, 0x8017/0x8018/0x8019-gfx/0x801A) — `0dc107a4`.
  - 85 rows (8 unclaimed 0x8012-band clusters) — `a2affa4a`.
  - clean_table.c: 5375 → 5185 wrappers.
- **Deliberately NOT touched**: 5 CD-subsystem cpst_ clusters
  (cpst_80198e2c/80192714/80191fc8/8019d500/8019e330, 73 rows — all have
  generated coverage too, but §4 CD wedge history warrants dedicated
  audit); cps_801337bc + all 0x8013 band (devin-q); named/ported
  clusters.
- **Verify**: RelWithDebInfo build clean; arcade_fight_mash FIGHT at
  frames 6600–9308 across runs, LEFT FIGHT gs=8/9 cycling, 34k–52k+
  frames sustained on ports 19874/19875.
- **Tooling hazard**: `python3 game/gen_clean_table.py` writes relative
  to CWD — running it from the wrong tree (br2-recomp master, which was
  mid-merge) clobbered an unmerged src/clean_table.c; restored via
  `git checkout -m`. Always `cd` into the worktree first.

### Session update 46 (devin-q merge — 0x8013 cluster + CPS continuation flag)

- **devin-q merged (`61bfd218`)**: 5 ports → NEW FILE game/recon_8013.c
  (sprite_kind_emit_dispatch, stage_env_fx_task_xform, stage_env_fx_task_emit,
  emit_fx_task_update, impact_fx_update_cps) — 337 clean_cps.map rows retired.
  Verify: frame 110k+ stable, ~8 arcade matches, past both prior crash frames.
- **⚠ NEW MECHANISM — `CPS_CONTINUATION_PORTS`** (game/gen_clean_table.py):
  clean_try_dispatch flag-0 treats entries as atomic and clobbers cpu->pc to
  $ra on return — WRONG for ports that transliterate multi-piece CPS clusters
  and yield via `cpu->pc = X; return`. Any port keeping non-ra cpu->pc yields
  MUST be listed in CPS_CONTINUATION_PORTS so its entry emits flag=1
  (CLEAN_ENT_CPS). Current members: 0x80134648, 0x8013B844, 0x8013BF2C,
  0x8013CE68, 0x80138CEC. Bug symptom: truncated task chains → wild
  jalr/jr FAIL-FAST crashes ~frame 31k/38k.
- **Merge gotcha hit**: new game/*.c file needs `cmake -S . -B build`
  re-configure BEFORE `cmake --build` (GLOB) — link fails with undefined
  _wrap_*/_<fn> symbols otherwise.
- Progress: 37.71% clean-port; ~3334 CPS rows remain.
### Session update 47 (devin-af — final unclaimed cps_/cpst_ sweep: 1166 rows retired)

- **Scripted shadow-audit over all 732 unclaimed cps_/cpst_ symbols**
  (2119 rows): retirable iff EVERY row addr has a generated
  `SLES_017.22_dispatch.c` entry to a faithful `br2eu_func_*` body AND
  the symbol comment is `clean CPS transliteration of ...`. Result:
  557 symbols / **1166 rows RETIRED** in one verified batch — bands
  0x8012 x639, 0x8017 x120, 0x8018 x45, 0x8019 x10, 0x801A x321,
  0x801B x31. clean_table.c 5185 → **4013 wrappers**. Commit `a18dc8db`,
  proof `proof/cps_final_sweep_retire_1166.md`.
- **Ports: none needed** — every other unowned cluster either retired or
  is CD-band (generated fallback already faithful).
- **Deliberately left**: 14 CD/dev_cmd transliteration clusters (77
  rows — cd_read_issue, cd_cmd_sequence, cd_subsys_init_full,
  cd_kobj_init_a/b, cd_chan_full_init [devin-k restored], cd_mode_reset_seq,
  cd_hw_chan_init, cd_channel_main_init, dev_cmd_seq,
  dev_cmd_round_dispatch, cd_channel_table_init, cd_dir_entry_finalize,
  cd_dispatch_tbl4) — pass the audit mechanically but carry §4 CD
  wedge history; needs the CD-band owner's dedicated audit. Plus
  cpst_8019b308 (8 rows — no generated coverage for embedded entry).
- **Verify**: RelWithDebInfo build clean; arcade_fight_mash port 19875 —
  FIGHT frame 4268, sustained 38k+ frames, gs 8↔9 cycling.

### Session update 48 (devin-ag — CD/dev_cmd CPS-band audit: 86 rows retired, 1 kept)

- **Audited all 14 clusters devin-af left + cpst_8019b308 (87 rows)** —
  commit `2daca1b4`, proof `proof/cd_band_cps_audit.md`.
- **Disposition**: every `cpst_*` body is a transliteration of the same
  `br2eu_func_*` generated body; generated dispatch has continuation
  entries for every piece addr → retirement is coverage-equivalent.
  Post-retire targets: generated for self-delegate/indirect-delegate
  skips (10 clusters), flag-0 clean ports for cd_dir_entry_finalize,
  cd_dispatch_tbl4, dev_cmd_seq, dev_cmd_round_dispatch (all synchronous,
  no yield escape; dev_cmd ports already WRAP_OK_DELEGATE-listed).
- **Kept**: only `0x8019B310` row — sole coverage for the embedded
  cd_dma_chan_init entry (no generated dispatch entry; FAIL-FAST
  otherwise).
- **Verify**: two soaks — batch A 58k+ frames, batch B (dev_cmd ports
  live on hot SIO path) **75k+ frames**, gs 8↔9 cycling. clean_table.c
  3681 → 3599 wrappers.
- **Residual**: memcard-specific dev_cmd paths not exercised by the mash;
  cpst_* bodies remain as dead code except cpst_8019b308.

### Session update 49 (wave ah–ak + ad merged — 50.27% clean-port, 879 CPS rows left; wave al/am/an spawned)

- **Merged 5 branches**: devin-ah `3f45b06b` (331 dead rows retired in
  0x8018, 79 addrs added to CPS_CONTINUATION_PORTS, 35 live coroutines
  kept), devin-ad `a1937a37` (desc-band stragglers: desc_condbit_eval,
  desc_pair_s16_commit/_b, desc_op7_gate/dispatch, desc_delta_gate/
  dispatch, desc_subattr_dispatch, desc_ret_a2p6_c ports), devin-ai
  `4b36cba7` (375 rows retired in 0x8013, 146 kept — impact_fx coroutine
  clusters + live clean-port continuation rows), devin-ak `ca8c9749`
  (2 ATOMIC ports — desc_flagcond_store + desc_u16pair_dispatch with a
  real inverted-branch fix at 0x8017B9DC — plus 237 rows retired,
  31 kept), devin-aj `b413e458` (144 rows/24 syms, 655 timing-faithful
  rows kept).
- **Merge mechanics**: `src/clean_table.c` + `game/fnmap.c` conflicts
  resolved by regenerating (`game/gen_fnmap.py` then
  `game/gen_clean_table.py` from repo root) — never hand-edit.
  `game/clean_cps.map` resolved per-addr 3-way: keep ours for
  already-ported CPS continuations, take theirs for new ports'
  continuation rows (e.g. 0x8017CAD0/CAD8 -> desc_ret_a2p6_c).
- **Coverage**: 43.62% -> **50.27% clean-port**; CPS rows 1964 -> **879**
  (cps_clean.c 803 todo units, cd_irq_probe 563, recon_8019 417).
  clean_table.c wrappers 3599 -> 2609.
- **Verify**: master arcade_fight_mash port 19902 — FIGHT frame 3297,
  LEFT FIGHT cycling sustained to frame 52803+ at t=159s, zero
  stall/crash. The earlier frame-3885 FAIL-FAST did not reproduce.
- **Wave 2 spawned**: devin-al (0x8019, 506 rows), devin-am (0x801A,
  149 rows), devin-an (re-audit keep-set 0x8012-0x8018, 232 rows —
  prefer ATOMIC ports per ak pattern). Debug ports 19903/19904/19905.
- **Residual risk**: remaining rows are mostly documented KEEP sets
  (CD coroutine polls, impact_fx, 0x8018 coroutines); wave-2 agents are
  instructed to re-audit for stragglers and convert keeps to atomic
  ports where safe. cps_clean.c/cd_irq_probe.c transliteration bodies
  remain as dead code until their rows fully retire.

### Session update 50 (wave-2 merged + dead-body sweep — 74.17% clean-port, 836 CPS rows left)

- **Wave-2 audits all landed**: devin-al `65916c6f` (0x8019: all 506 rows
  KEEP — timing-faithful recon_8019/CD CPS bodies, proof
  `proof/devin_al_8019_band.md`), devin-am `1c785171` (0x801A: all 149
  rows KEEP, proof `proof/devin_am_801a_band.md`), devin-an `31c637b5`
  (6 ATOMIC ports — popup_field_update, battle_intro_fsm_tail,
  vram_span_set, mdec_parambuf_commit, prim_xform3_task_run/_b — ~44
  rows retired; orchestrator-verified FIGHT sustained to frame 35997
  t=173s on port 19912).
- **Dead-body sweep (peer agent)**: `d7e95fb4` + `7098368f` +
  `a047ac71` — removed 1289 unreachable cps_/cpst_ transliteration
  bodies (-217k lines) + 27 dead game/ fns; kept 13 live. tree_map
  todo units collapsed (cps_clean.c 803->67). Versus soaks healthy
  (150k+ frames).
- **Coverage**: 50.27% -> **74.17% clean-port**; CPS rows 879 -> **836**
  (mostly CD keep-set coroutines + impact_fx + 0x8018 coroutines +
  remaining non-CD keep clusters).
- **Known intermittent issue**: FAIL-FAST `unknown dispatch` with
  ra=0x80126220 (wild pc in $t0, e.g. 0x11D85F0C) reproduced once at
  frame ~3803 post-merge; same signature predates this wave. Also a
  fast-reproducing TestEvent-spin wedge at fight entry seen by devin-al
  on TWO instances (CD frozen) — under investigation; may be
  CPU-contention-related (multiple agents+soaks) or a real regression.
- **Next lanes**: devin-ao atomic-porting remaining non-CD keep-set
  clusters (op_verts_*, prim_emit_xform_*, scene_prim_tag_dispatch,
  task_packet_transform, fx_record_update, battle_intro_fsm_alias,
  gpu_*_pkt_emit); peer on unnamed jal-target port frontier
  (proof/port_frontier_worklist.md, ~45 unnamed logical fns).

### Session update 51 (devin-at — versus "CD wedge" = fatal halt, NOT a CD bug)

- **Root cause identified**: the versus/arcade fight-entry "CD read stuck
  at sector 0 / stat=0x22 / pending IRQs=0" signature is the post-mortem
  state of `psx_fatal_halt` — `FAIL-FAST unknown dispatch:
  addr=0x1F800028 ra=0xBFC06694` inside BIOS `func_1FC06634`
  (call-with-context helper; `t2=*(ctx+0)` = target fn). Wedged instances
  sit at ~0.6% CPU in the halt-serve `nanosleep` loop — nothing runs, so
  CD/IRQ/fn_stats all freeze and *look* like a CD wedge.
- **Repro**: 2/2 fresh instances (ports 19928/19929) fatal-halted at
  FIGHT entry frames 2128/2100; third instance healthy past 112k frames.
  Byte-identical signature also in `br2-wt-devin-as` report (frame 2819)
  → deterministic guest state, state-gated on the versus CD-load/IRQ
  window.
- **Mechanism**: same family as `proof/battle_bringup_fatal_halt.md` —
  guest frames on the transient kernel stack (`sp=KernelSp`,
  `0x801FFE…`) collide with BIOS context-save/dispatch ctx slots; a
  spilled fight-state pointer (`0x1F800028`) lands in a ctx `fn` field.
  `cd_ctx` saved-SP hypothesis from that doc FALSIFIED here
  (`0x801bcd50` holds clean `sp=0x801BDD30`).
- **Forensics added**: full register/stack dumps on both halted instances
  (kernel stack `0x801FFC00–0x80200000` ~identical, nested ctx frames);
  `wtrace_all` scan — bad ctx slot is transient/persistent-early, not in
  retained window. Missing datum = bad ctx address (needs value-filtered
  watch or crash-time stack-window peek — see proof doc).
- **Proof**: `proof/devin_at_fight_entry_wedge.md`. No code change —
  faithful fix remains the open IRQ-delivery-timing problem documented
  in `battle_bringup_fatal_halt.md` (Beetle `find_first_divergence`
  recommended next step).
- **Session-2 narrowing** (commits 83701cb7+c0e73a95): added `kstack`
  ram_peek + `wtrace_trans_clear`/`wtrace_trans_range` debug cmds.
  ctx `0x8D98` proven CLEAN (live mem_words + armed trans-watch, zero
  bad writes all run) => bad `jalr $t2` target did NOT come from ctx
  memory; vector is IRQ-resume `_cont` re-entry restoring poisoned `t2`
  (exception-return register restore). `PSX_DEFER_SWITCH=0` and
  `PSX_HLE_SCHEDULER=0` both still crash byte-identically -> deferred
  switch + HLE scheduler exonerated. Signature byte-identical across
  5 instances = deterministic guest state.

### Session update 52 (delegate-thunk sweep COMPLETE — tree_map 100%, f3117 wedge under bisect)

- **Last 22 `br2_call_generated` units retired** via the p06 CPS-piece
  pattern (op-by-op entry-block transcription + `psx_check_interrupts_at`
  / `cpu->pc` tail-dispatch into shared parent blocks): devin-de
  `768223df` ported gfx_emit_p07's 9 printf/sprintf pieces (merged
  `7ff5620a`); devin-df `e83e05b8`+`0ed08aa8` ported 13 pieces across
  gfx_emit_p01/gfx_gpu_d01/w2_e06 AND flagged all 13 CLEAN_ENT_CPS
  (flag-0 wrappers force `pc=$ra` on return and would clobber the
  tail-dispatch — caught in review before merge; merged `4f27ac55`).
- **tree_map = 100.0% clean-port** (3032 done / 0 todo, commit
  `e196d3ff`); zero `br2_call_generated(` call sites remain in game/*.c.
  Residual = 776 load-bearing clean_cps.map rows (CD/IRQ coroutine
  transliterations, the §4-hard frontier).
- **⚠ KNOWN MASTER REGRESSION — f3117 fatal halt**: every fresh
  headless instance deterministically dies at frame ~3117 with
  `FATAL: ADEL addr=0x20000035 PC=0xBFC06694` (OpenBIOS ctx dispatch,
  corrupted `s0=0x20000001`). Reproduced on unmodified master, HLE
  on/off, PSX_HLE_SCHEDULER=0, 8728514c reverted. NOT caused by the
  delegate sweep (pre-dates it; verified identical before merges).
  Bisect via PSX_CPS_KEEP isolates points at coverage-dependent IRQ
  resume across bodies in 0x8019A000-0x8019A5D8 (cpst_8019a00c,
  a378, a3f0, timer) — non-monotonic survival, no single poison body.
- **Latent flag anomaly flagged for follow-up**: gfx_emit_p06's 9
  printf pieces are flag-0 yet tail-dispatch cpu->pc (same clobber
  hazard as df's pre-fix state) — likely dead/unreached entries, under
  review (proof/devin_dh_cps_fidelity_review.md pending).
- Orchestration: herdr panes w80:p1 (devin-de→dg wedge analysis),
  w91:p1 (devin-df→dh fidelity review); peer w60:p17 owns runtime
  bisect lane. Roster/log: data/orchestrator/.

### Session update 53 (devin-p21 — explicit-state sweep COMPLETE + LAB_ naming)

- **Peer split**: w60:p17 owns master soak/verify (build-macos,
  PSX_DEBUG_TOOLS=ON, port 4700, versus_fight_mash clean ~2.8M frames);
  this lane (agent/devin-p21-sweep) took port/sweep. Probe branches stay
  off master.
- **Explicit-state conversion finished tree-wide**: the last 17
  mechanical `cpu->pc` continuation-switch bodies outside
  recon_8019/cd — gpu_callback_* (gfx_gpu_d02), draw_env_timing_*
  (d03), gpu_image_transfer_dma + gpu_command_words_send (d06),
  vec3_s32_h_normalize_store_tail (d07), cd_kobj_b56/b57_commit +
  cd_kobj_param_copy (w5_e00), gpu_state_patch_submit_3w /
  cd_hw_chan_release_all / cd_cmd_rec_arm_* (w5_e01) — converted via a
  scripted devin-av-pattern transform (`/tmp/xform_explicit.py`,
  session tooling; semantic lines verified byte-identical per body).
  Plus 4 recon_8019 stragglers devin-av missed: cd_ext_init_once_mid,
  cd_seek_step, cd_file_rec_lookup, cd_cmd_rx_state_default.
  scriptop_wait_chk/bsr_ret/gfx_emit_p05 `cpu->pc` switches are ATOMIC
  entry-selects (piece entries only) — correctly left alone.
  cd_irq_probe.c cpst_ bodies were already generated in explicit-state
  form. **No `_cont`-style CPS switches remain in game/*.c.**
- **LAB_ naming sweep**: last 7 LAB_ task fns in battle.c renamed
  (gte_copctrl_reload_task, chan_script_cursor_task/_b,
  chan_cmd_interp_task, speech_print_task_update,
  speech_effect_emit_task, hit_spark_seq_task_update) + 2
  battle_state_tail names registered; fnmap/clean_table regenerated.
  fnmap addrs without renames.map entries: now 0 (was 9).
- **Verify**: build-macos clean; arcade_fight_mash :19940/:19941
  sustained 40-45k+ frames fight→results cycles, gen_fallback_full=0.
- **Commits**: 5cb515fe, d7d00cca, b6b77060 on agent/devin-p21-sweep.
- **Frontier now**: all CPS bodies are explicit-state; remaining
  readability work = semantic hand-ports (gpr[]/psx_cyc_* → named
  locals/structured C) per-function with §4 IRQ-timing analysis, plus
  FUN_<addr> reference naming (~78 sites, many bind.c trampolines).

### Session update 54 (devin-p21 — explicit-state frontier CLOSED tree-wide)

- **CD-side hand-port sweep complete** (batches 8-11 on
  agent/devin-p21-sweep): cd_cps_tail.c (5 cpst_80199*), cd.c (6:
  cd_dma_chan_reset, cd_job_exec, cd_job_poll, cd_chan_slot_set,
  cd_cb7_run, cd_intc_dispatch), cd_irq_probe.c (17 cpst_*; largest
  cpst_8018ef6c = 121 blocks/120 resume PCs), recon_8019.c (15:
  cd_init_session, read_setup, chan_cmd_pump, result_wait_a/b,
  read_step_cb, response_process 69PC, cmd_issue 52PC,
  mc_state_machine 64PC, read_poll, op_row4_tbl_fetch,
  ext_init_once_mid, seek_step, file_rec_lookup, cmd_rx_state_default).
- **Zero `enum *_state` + `_state_of` + `switch(st)` idioms remain in
  game/*.c** — every CPS body is now `if (cpu->pc == addr) goto
  label` + inline labels with verbatim psx_* timing calls.
- Transform notes: scripted per-file (cd_cps_tail/cd_irq_probe share
  the ENTRY+B<entry> stacked-case idiom; cd.c/recon_8019 use
  semantic/addr-suffix consts and two-line `st=;break;` endings;
  recon_8019 has uint32_t-returning fns and 2 mid-entry pieces whose
  entry PC is itself a resume point — needed explicit entry labels).
- Verify per batch: cmake --build build-macos clean; versus_fight_mash
  :19943 clean ~6k frames each. Peer merged through fccaab6d and is
  running extended :4700 soak (versus+arcade+fb_audit) on the final
  build — CD coroutines are the hottest path.
- **Commits**: e1f0055e, 19499991, 34e66705, fccaab6d.
- **Frontier now**: semantic hand-ports only (gpr[]/psx_cyc_* → named
  locals/structured C, per-function §4 IRQ-timing analysis) +
  FUN_<addr> reference naming (~65 sites, mostly bind.c trampolines).

### Session update 55 (devin — wedge/frame-fidelity audit wave: R31–R38 all closed)

- **Poll-wedge root cause (R32 `0f69a826`)**: `cd_job_submit6` case 0 armed
  cb `0x8019F220` (cd_job_sm6) but generated `0x8019F70C` arms
  `0x8019E798` = **cd_job_poll**. sm6's IRQ-side `psxlseek` ran before
  case `0xa`'s `psxopen` filled fd `0x801FEBF4` → `lseek(-1)` retry
  forever. Intermittent: stale prior fd masked it. Case `0xa`/`0xb`
  correctly keep `0x8019f220`.
- **Phantom cb (R33 `8fa7ec57`)**: `cd_file_open_wait` armed
  `0x8019E700` — no generated code ever uses it. Correct: `0x8019EB00`
  (cd_job_exec) + store ordering per generated `0x8019EE68`. Full audit:
  **16/16 `cd_job_slot_alloc` cb args byte-exact** vs generated
  (`proof/job_slot_cb_arg_wedge.md`).
- **Frame-size lies (R34–R36 `8843369f`/`c338bfb2`/`d9947986`)**:
  `br2_guest_frame` reservations vs real `addiu sp,-N` prologues —
  memcard_block_verify 0x80→0xA8, sprite_slot_commit 0x20→0x38,
  heap_record_emit 0x10→0x50, cd_dir_read 0x10→0x40 (+s1p quirk),
  cd_chan_job_pump 0x60→0x90, cd_file_load_sync 0x10→0x28.
- **Frame-offset lies (R37 `c9eeabb0`)**: right size, wrong fr+X —
  cd_file_load_sync buf→fr+0x10, memcard_block_verify gbuf→fr+0x10,
  heap_record_emit count cell→fr+0x20, cd_dir_read cmd→fr+0x10/
  resp→fr+0x18 (= $s1 cell) + `$s2=1` unconditional (guest delay-slot
  @0x80195948).
- **8-mod-16 skew class (R38 `1bac6244`)**: guest frame N≡8 (mod 16)
  rounds the reservation up 8 → fr sits 8 below guest sp → every fr+X
  needs +8. 9 sites fixed; only real-exposure = `mc_op_dispatch_b`
  (wrong size 0x60 vs real 0x58 AND BIOS-boundary buffers).
  `spr_rect_frame_emit` generalized: `roff = 0x10 + skew(frame)`.
- **arg5+ staging audit**: all 8 explicit staging sites MATCH; staging
  keys off live `gpr[29]` so skew doesn't break arg slots. Residual =
  dynamic jalr/vtable arity (runtime-only; sentinel idea parked).
- **Debug survival `198acf8e`**: `debug_server_poll` before IRQ check +
  at svc entry — wedges stay inspectable. Proof:
  `proof/guest_frame_fidelity_audit.md` (`189bc9c3`).
- **Soak**: :4740 >1.6M frames clean, :4741 50+ boot-drain cycles on
  R38, :4742 versus restarted on R38 with LEFT FIGHT record-restores
  cycling. NOTE: an orphaned emu holding :4741 made cycle "alive"
  checks query a stale process — killed; per-cycle frames now real.
- **Frontier**: static fidelity surface exhausted (cb-args, frame
  sizes, offsets, arg5+, guest_sp sites). Remaining: soak tail, peer
  sweep-table diff (03dee2d7), SHELLWIN_INTERP/oracle (peer),
  crash-driven .grestore remainder.

### Session update 56 (devin — :4742 wild-resume wedge specimen + wrong-object track)

- **New wedge class on R38+cs:1** (`:4742` @frame 1831625, ~1.83M frames
  / ~7h soak): kernel SwitchThread path consumed wild dispatch target
  `0x040C1C5C` (ra=0xBFC06694 SwitchContext) → unknown_dispatch
  fail-fast → pc=0 park; debug port stayed alive (survival patch paid
  off — full forensics captured post-mortem).
- **Specimen committed**: `proof/versus_swctx_wild_resume_4742.md` +
  `wedge_versus_swctx_4742_f1831625.json` + `vrr_4742_tail.json`
  (`515d797d`, erratum `0092a0b1`).
- **Ruled out**: a4/picker (cap held), record-restore (vrr silent ~160
  frames prior — only rrb_entry builds), IRQ-loss (int1_pending=0).
- **ERRATUM/reframe (peer 027f61f7)**: wild value was NEVER in
  TCB+0x88 — slot_resume was sane at consume time. This is the **f3117
  wrong-object family**: func_1FC06634 SwitchThread does `jalr t2` on
  `ctx[0]` where ctx=a0 — wild value came from a NON-TCB ctx object
  (trampoline ctx pool 0x8548/0x8D88-class phys). Host ctx-save
  exonerated. Sibling specimen :4710 wild=0x04071800 — both share 0x04xx
  high-u16 = structured versus data; versus supplies data, kernel
  machinery supplies wrong pointer.
- **Latch audit (mine)**: all 7 `g_dirty_safe_resume_pc` set-sites in
  dirty_ram_interp.c share skip-on-longjmp shape (pump_boundary:907
  worst — loses prev AND both restores); escapes not via g_sched_escape
  landing bypass cleanup. Downgraded to latent after wrong-object reframe.
- **`g_async_rfe_resume_pc` = DEAD LATCH**: declared+consumed by two
  sentinel gates, NO setter anywhere in tree (even vendor commit
  edf01bb3). Async-RFE resume path (Tomba2 frame-1997 fix) is INERT —
  latent loaded-gun for other titles; BR2 never fired it (set=0/fire=0
  over 1.8M frames). `g_pczero_*` confirmed diagnostic-only.
- **Next-specimen instrumentation armed on restarted :4742**:
  `wtrace_trans` phys 0x8000-0x9120 (ctx pool + PCB + TCB + resume
  slot; value-change ring w/ writer pc) + `tramp_ring` (a0=ctx at
  SwitchThread entry, func 0x1FC06634/6B0/6EC) + `swctx_ring`
  op1/op2/op4-5 + wild_tcb/unknown_dispatch/freeze_check. thread_trace
  event-99 stays 0 by design (internal BIOS->BIOS calls bypass
  psx_dispatch).
- **Static surface**: triple-verified (78-site frame sweep + R34-R38 +
  arg5+ audits); peer killed sweep subagent 03dee2d7 — frame-size
  family CLOSED.
- **Lanes**: :4740 @4.09M frames clean, :4741 cycle 185 zero-DIED,
  :4742 rebooted post-wedge, versus flow resumed ~172k frames.

### Session update 57 (devin — FUN_ naming CLOSED; CPS structured-C pilot: atomic-vs-coroutine split)

- **FUN_<addr> canonical naming: COMPLETE** (`c4ab2ada`). Audited all 15
  `FUN_*` defs in bind.c — every trampoline now carries the
  "canonical guest name: X (renames.map)" annotation; the ~60 call-site
  references already had semantic context. No mass-rename: FUN_ symbols
  are the addr-keyed CPS-frame ABI wrappers and must stay.
- **CPS semantic hand-port pilot** (`07bba680`, `83f00523`): converted
  `cd_mode_apply_seq_cps` (0x8019E330) and `cd_seek_complete_poll_cps`
  (0x8019D500) from block_/goto transliteration to structured C.
  Method that worked: entry addr is the ONLY clean_cps.map row → labels
  are intra-function flow only → safe to restructure; every psx_*
  timing call kept verbatim+ordered; per-edge psx_check_interrupts_at
  resume PCs unchanged (edge-keyed, asymmetric by design — e.g. the
  0x8019D588 store path reaches the epilogue with NO check at 0x8019D590);
  retry loop → for(;;)+continue; shared tails → named forward gotos.
  Verified live: seek_poll fired 166k+ times on :4781 in ~12k frames.
- **⚠ Atomic-vs-coroutine split (key scoping fact)**: of the 13 `_cps`
  bodies in recon_8019.c, only 3 are ATOMIC ports (no `cpu->pc ==`
  resume-switch, ao_jal callees): the two converted + `gpu_texprim_
  pkt_emit_cps` (397L) and `gpu_prim_pkt_emit_cps` (456L) remaining.
  The other 9 cd_* bodies (cd_read_poll/cd_chan_cmd_pump/cd_read_setup/
  cd_result_wait_a/b/cd_read_step_cb/cd_response_process/cd_cmd_issue/
  cd_mc_state_machine) are COROUTINE ports — 17-69 cpu->pc resume
  entries each + CPS tail-dispatch (`cpu->pc = target; return`). Their
  block labels ARE guest resume points; they are already in the
  canonical explicit-state form and should NOT be goto-structured —
  semantic work there = naming/comments only, or a real state-machine
  rewrite (high risk, needs dedicated analysis per function).
- **gen_fallback_full = 0** on all soak lanes (:4773 versus ~1.4M fr,
  :4775 attract ~1.1M, :4776 arcade ~880k, :4780/:4781 new-binary
  lanes). op_sin_store_a verified firing (2 hits :4775).

### Session update 58 (devin — gpu_texprim_pkt_emit_cps structured-C)

- Converted `gpu_texprim_pkt_emit_cps` (0x80191FC8, `a1f72d7a`):
  15 blocks -> structured C. Linear jal-chain helpers kept as sequence;
  tex-flag vertex-emit skip -> single `epi_21a4` forward goto;
  X clamp + Y clamp -> nested if/else 3-ways; shared epilogue.
  All `psx_*` timing calls verbatim in guest order; edge-keyed
  `psx_check_interrupts_at` resume PCs unchanged. Build clean.
- Runtime verify pending: :4782 soak lane running; function is a GPU
  textured-prim emitter — needs 3D scenes, may take a while for a
  natural hit in attract mode. `gen_fallback=0`, frames advancing.
- Atomic CPS remaining: `gpu_prim_pkt_emit_cps` (456L, recon_8019.c
  ~12884, CFG sibling of texprim — same clamp/emit pattern), then
  `prim_emit_xform_a/b` ~700L each, `cd_job_poll` 882L (cd.c),
  `op_verts_core` 1085L. Each needs a dedicated context window.

### Session update 59 (devin — gpu_prim_pkt_emit_cps structured-C)

- Converted `gpu_prim_pkt_emit_cps` (0x80192714, `88e04d1a`) — CFG
  sibling of texprim: X/Y clamps as nested if/else 3-ways (delay-slot
  bound values preserved), code-field dispatch via emit_normal /
  emit_offscreen / submit_pkt forward gotos matching original j edges.
  Verified live on :4783 — entry fired naturally, fb=0.
- Atomic CPS remaining: `prim_emit_xform_a/b` (~700L each,
  recon_8019.c ~2696-3402), `cd_job_poll` (882L, cd.c ~8504),
  `op_verts_core` (1085L, recon_8019.c ~1607). `op_verts_a558/
  a618/a7e8` are one-line wrappers into op_verts_core.
- Soak lanes: :4773 versus, :4775 attract, :4776 arcade (older
  binaries), :4782/:4783 on newest build.

### Session update 60 (devin — prim_emit_xform_a structured-C, hardest conversion)

- Converted `prim_emit_xform_a` (0x801A8EE0, `e5019691`) — first
  atomic CPS with a REAL loop + indirect jr dispatch. Method:
  for(;;) with guest back-edge as continue; guards -> epi_91cc;
  vert4/dispatch forward gotos for the 3v/4v GTE bodies;
  switch(jt) trimmed to the 5 verified 0x80126100 table targets
  ([9198,909C,9194,918C,9194] read live via debug server) +
  faithful default cpu->pc=jt;return (safe: ALL state lives in
  cpu->gpr[] macros so generated fallback resumes exactly).
  GTE clip chain inlined as nested if/else; advance tails as
  fallthrough labels. Build clean; :4784 healthy, natural hit
  pending (GTE path — needs 3D-heavy scenes).
- Atomic CPS remaining: prim_emit_xform_b (~860B sibling, same
  table/loop shape — can reuse this exact method), cd_job_poll
  (882L, cd.c), op_verts_core (1085L).
- Score: 5/6 recon_8019 atomic CPS converted; xform_b is the
  last recon_8019 one.

### Session update 61 (devin — prim_emit_xform_b structured-C; recon_8019 atomic CPS DONE)

- Converted `prim_emit_xform_b` (0x801A91E0) — same method as
  xform_a; own jump table 0x80126118 verified live
  ([94F4,939C,94E0,94E8,94F0]); variant-B strides preserved.
  Build clean, :4785 healthy.
- **recon_8019.c atomic CPS surface: COMPLETE** — all 6
  convertible bodies now structured C (cd_mode_apply_seq,
  cd_seek_complete_poll, gpu_texprim_pkt_emit, gpu_prim_pkt_emit,
  prim_emit_xform_a/b). The 9 cd_* coroutine bodies remain in
  canonical explicit-state form by design.
- Remaining atomic CPS tree-wide: cd_job_poll (882L, cd.c),
  op_verts_core (1085L, recon_8019.c ~1607).

### Session update 62 (devin — op_verts_core structured-C; atomic CPS campaign COMPLETE)

- Converted `op_verts_core` (entries 0x801AA558/618/7E8, 1085L, 61
  blocks) -> structured C: entry-param switch, `for(;;)` vertex-record
  dispatch loop, named labels for prim-classify/div/emit regions,
  shared `epi` epilogue. Commit c803c8bd. Build clean, 0 block_ refs.
- **cd_job_poll reclassified**: it has a full `c->pc` resume-switch
  (42 continuation addrs = every block head is an IRQ/jal resume
  point) -> coroutine-style CPS body, already canonical explicit-state
  form. Structured-C would gain nothing and risk 42 resume points.
- **ATOMIC CPS CAMPAIGN COMPLETE tree-wide**: all truly-atomic bodies
  (no c->pc resume-switch) are now structured C — cd_mode_apply_seq,
  cd_seek_complete_poll, gpu_texprim_pkt_emit, gpu_prim_pkt_emit,
  prim_emit_xform_a/b, op_verts_core. Remaining _cps bodies are all
  coroutine-style by design.
- Runtime verify of op_verts_core pending: versus lane :4773 to be
  relaunched on c803c8bd (peer killed soak lanes for app-launch verify).

### Session update 62b (devin — op_verts_core reachability finding)

- `op_verts_core` entries 0x801AA558/618/7E8 are MID-FUNCTION CPS
  resume points of guest fn 0x801AA4FC = `tween_seq_step` (battle.c,
  semantic clean port, fnmap+clean_table registered). The live entry
  is 0x801AA4FC; mid entries only dispatch if guest pc lands there
  (IRQ resume / direct jump) — versus mode never does (0 hits on
  :4773 after full fights; whole 0x801AA band cold).
- tween_seq_step itself also 0 hits in versus — the vertex-tween path
  is story-mode/cutscene territory. op_verts_core verification is
  structural (CFG-faithful, build clean); runtime hit needs story
  mode or attract demo.
- Watchdog bug found: /tmp/mash_watchdog.sh pgrep pattern matches
  its own bash -c wrapper cmdlines -> driver never relaunched after
  emu restart. Driver manually relaunched; watchdog still unreliable.

### Session update 63 (devin — app "no picture" root-caused to display-disable, NOT boot)

- User report: .app shows no picture. Investigation via debug server:
  - App instance (:4370) reaches TITLE fine: battle state gs=6 ph=2.
    Headless repro lanes (:4786 build-macos binary, :4787/:4788
    ./build binary + bundled disc) all boot to gs=6 title in
    ~60-90k frames — earlier "CD-load stall" reading was wrong;
    title-screen CD polling is normal idle behavior.
  - REAL issue: `gpu_state.disabled=1` + `get_frame.display.disabled=1`
    on the app instance — GP1 display-enable never asserted, so
    framebuffer stays at clear color (peer screenshots: flat
    RGB(96,88,80)/(8,56,40)). GPU command stream is healthy
    (1.6M ring entries, draw ops flowing) — game submits work,
    display path is what's off.
  - gp1_dump tail: per-frame GP1 writes 0x04000002/0x05000800 come
    from OpenBIOS funcs (pc 0xBFC205FC, ra 0xBFC06694) — suspect
    HLE boot-skip left display state the game doesn't re-init, or
    a GP1 display-on command is being consumed incorrectly.
  - A/B verified: bundled disc files are byte-identical to repo disc
    (md5 Game.bin/SLES_017.22/SYSTEM.CNF/.cue all match); configs
    identical; bios identical. No binary/env difference — pure
    display-enable issue.
- Lanes soaking on c153b470: :4773 versus (driver+watchdog),
  :4777 arcade mash, :4778 attract idle, :4788 title idle.
  gen_fallback_full=0 everywhere.

### Session update 64 (devin — GP1-reset bug traced to BIOS psxwrite mid-entry; HLE exonerated)

- Continued display-disable investigation on title-idle lane :4788
  (reproduces app's no-picture state headless).
- gp1_dump/mmio_dump: periodic bursts of GP1 cmd00 "reset" writes
  (val 0x00000100/0x00000200, w=4) at title/attract ONLY — versus and
  arcade in-fight lanes show ZERO. ~10-24 writes/frame in bursts every
  ~1000-2000 frames.
- Trace attribution is EXACT (generated code sets g_debug_last_store_pc
  before write_word): pc=0xBFC04A1C = psxwrite's `sw $s1,0xc($s0)`
  (file->count = size store). For it to hit GP1, s0 must = 0x1F801808.
- psxwrite = OpenBIOS BIOS write() (file I/O exports @0xBFC22A68+).
  Reached via exec() @0xBFC06634 (ra=0xBFC06694). Normal entry sets
  s0=getFileFromHandle(fd)=0x6238+fd*0x2C — verified live file table is
  sane, can NEVER yield 0x1F801808.
- ⇒ psxwrite is entered MID-FUNCTION at label_BFC04A18 (a real CPS
  continuation case) with foreign s0-s2, OR register state is corrupted.
  0x1F801808 looks like a device base (+8=GP0, +0xC=GP1).
- pcsx-redux source confirms: psxwrite stores file->buffer(+8)/
  file->count(+0xC); exec is the A0 game-loader; kernel has real threads
  (openThread/changeThread B0 calls) — t2trip_ring shows scheduler
  @0x00002934 dispatching constantly.
- **A/B: bios_hle=false (full LLE real boot, lane :4790) shows the SAME
  242 cmd00 writes at pc=0xBFC04A1C** → HLE boot-skip EXONERATED; bug is
  in LLE/OpenBIOS runtime/dispatch path, not boot config.
- Handed full chain to peer (runtime/dispatch scope). gameMainThunk in
  pcsx-redux main.c writes GPU_STATUS=0x03000000 (display ON) before
  exec — display-enable IS issued by BIOS; the periodic GP1(00h) resets
  afterwards are what keep killing it.

### Session update 65 (devin — DISPLAY BUG ROOT-CAUSED + FIXED: sign-extension cell bug in clean port)

- **ROOT CAUSE**: `gpu_draw_env_dma` (game/gfx.c, clean port of
  0x80192944) hardcoded register-cell addresses as `0x801c8424-34` —
  concatenating `lui 0x801C` with the raw 16-bit offset. But offsets
  0x83xx/0x84xx are NEGATIVE int16 (0x8428 = -0x7BD8), so the real
  cells are `0x801C0000-0x7Cxx` = **0x801B8424-34** (the valid
  GP0/GP1/DMA pointer table, contents 0x1F801810/14/0A0/A4/A8).
- Same bug in `gpu_flag_8322_read` (0x801c8322→0x801b8322) and the
  screen-dim bound words (0x801c8324/26→0x801b8324/26).
- **Failure chain**: wrong cells → garbage status poll + env DMA to
  unmapped space → `cd_pump_watchdog` trips → its INTENTIONAL GP1
  reset writes (0x200/0x100 via the CORRECT 0x801B8428=GP1 cell) →
  `gp1_reset` → `display_disabled=1` flapping. The cmd00 bursts that
  looked like OpenBIOS psxwrite corruption were actually the game's
  own watchdog firing because the clean port starved it of real GPU
  status. psxwrite/exec/kernel-thread theories all exonerated.
- **Fix**: 9cdf822e — all 8 addresses corrected per generated disasm.
- **Verified on :4791** (new binary): frames ~83k, ZERO cmd00 resets
  post-boot-init (was 10-44/burst every ~1k frames), disabled=0
  stable, gp0_env=38407 (env DMA now actually reaches GPU — was dead
  before), gp0_draw climbing, display 512x476.
- One watchdog pair remains at f352 during GPU init (cpu_pc=0x80193574)
  — single legitimate trip during hardware init, then recovered.
- Peer (app lane) notified; rebuilding .app with fix.

### Session update 66 (devin — GOAL VERIFIED END-TO-END: .app boots straight into playable battle state)

- **User goal**: double-click `.app` → straight into playable game, no
  launcher, fully clean source. **Entry/experience half is DONE +
  verified live**: `dist/Bloody Roar II Recompiled.app` (EU, self-
  contained — bundled disc via `cp -RL` deref + fresh settings.toml
  `skip_launcher=true`) boots title → START inject → gs 6→5→8.
- **gs=8 = `battle_flow_state_machine(pad_buf)`** (game/game.c case 8)
  — the real battle/fight state machine, sustained with CD streaming +
  live render (640x426→512x476→364x476 across scenes). Peer lane
  independently sat at gs=8/ph=8 ~4M frames (attract/demo combat is
  CPU-driven, no pad-2 needed — see CPU-INPUT notes above).
- **Display bug fully closed**: zero GP1 cmd00 resets on fixed binary,
  `gpu_state.disabled=0` stable, screenshots show real content.
- **Coverage on live app instance** (:4370, gs=8): `gen_fallback_full`
  total=0, `clean_fallback_stats` count=0 — every dispatch on the
  gameplay path resolves to clean ports; `clean_stats` 386 nonzero
  slots all hitting (GPU emit family 0x80187-0x8018A, CD/IRQ 0x8019A-9D,
  script-VM 0x801AD-AF all live).
- **Debug tooling added** (bb6e4e98): `g_clean_cur_func` attribution
  for clean-C MMIO writes (the probe that nailed gpu_draw_env_dma),
  GP1 ring entries snapshot last-4 fn_entry records (fe_func/fe_ra/
  fe_a0/fe_a1), `BR2_CLEAN_PORTS` guard fixes USA/universal link.
- **Housekeeping**: killed all orphaned peer soak lanes (peer agent
  done); only the .app instance (pid on :4370) remains.
- **Remaining frontier** (unchanged): ~908 clean_cps.map transliteration
  rows in 0x8018-0x801B (already dispatch-clean + timed; work is
  readability conversion), plus ~45 unnamed logical fns per
  proof/port_frontier_worklist.md. Emit family 0x80189xxx fully ported.

### Session update 67 (devin — env-DMA port had 3 bugs total; story-mode path unlocked)

- User: "chưa xong đâu làm tiếp đi" → resumed verification beyond title.
- Relaunched 3 soak lanes on fixed binary: :4801 versus mash, :4802
  arcade mash, :4803 attract→story probe.
- **Story-mode probe** (new tools/nav_mode.py, mode-menu DOWN×2):
  reached gs=8 ph=0 sig=(1,4), MDEC decoded 646 FMV frames, then
  **FATAL: GPU GP1 unknown command 0x09 (word 0x09FF2042)** at frame
  44555 — emu halted, cpu_pc=0x80192944 = gpu_draw_env_dma.
- :4802 arcade ALSO FATAL'd same way at frame 57590 (word 0x09260122)
  → env-DMA path fires on scene transitions generally, not story-only.
- **Root cause — 2 MORE port bugs in gpu_draw_env_dma** (on top of the
  cell-address fix):
  1. chunks!=0 tail: `br2_st32(cell, br2_ld32(cell)|2)` — read GPUSTAT
     via GP1 cell then wrote it back as a GP1 command. Generated truth:
     `lui v1,0x0400; ori v1,2` = constant **0x04000002**.
  2. GP0 stream word `0xa0000000` → generated `lui a0,0xB000` =
     **0xB0000000**.
- Audit: CPS transliterations (gfx_gpu_d0x.c) keep signed offsets
  (`v0 + -31704`) — faithful by construction; only the old hand-written
  gfx.c ports had the bug class. All 0x801c8xxx addresses fixed.
- Fix commit ca15bb7d; build/, build-macos/, dist .app all rebuilt.
- Verified: :4803 story mode ran 344k+ frames past crash, disabled=0,
  zero cmd00, gp0_env=760k (env DMA flowing), gp0_draw climbing.
- :4801 versus + :4802 arcade relaunched on fixed binary, fights cycling.

### Session update 68 — clean-CPS sweep: CD band cpst_ transliterations cleared

- Attract "stall" at gs=6 ph=240 EXONERATED twice: (a) c3082d0b
  (cd_ext_init_once_mid routing) proven semantic no-op — normalized diff
  vs deleted cpst_8019b308 shows identical psx_* hooks/resume set;
  (b) ph=240 is the LONG attract demo — CD read_msf keeps advancing,
  frame counter ticks; earlier "wedged" lanes were just slow demos +
  9 emulators contending for CPU. No regression.
- Relocated 5 cpst_ transliterations verbatim from cd_irq_probe.c to
  recon_8019.c under semantic names (cd_read_poll_cps precedent —
  CPS yields preserved for IRQ service between poll attempts):
  cd_read_issue_cps (8018D150, 7 blocks, commit 22ee8611),
  cd_file_load_sm_cps (8018CFDC, 25 blocks, 8962decc),
  cd_cmd_sequence_cps (8019A00C, 8 blocks, 529ad1be),
  cd_channel_main_init_cps (801A1A40, 8 blocks, ac1c8d71),
  cd_channel_table_init_cps (801A36F0, 8 blocks, 7189d26a).
- Moved cpst_8018ef6c (sprintf_core_engine, 121 blocks / 2164B) out of
  cd_irq_probe.c into NEW game/recon_8018.c as sprintf_core_engine_cps;
  updated ~16 call sites in gfx_emit_p07.c/p08.c piece wrappers. NOTE:
  new game/*.c files need a cmake re-configure (file(GLOB) is
  configure-time) before ninja picks them up.
- clean_cps.map now routes ZERO cpst_ symbols: the last body
  cpst_801a0c68 landed as cd_hw_chan_tail_cps in cd_chan_init.c and
  game/cd_irq_probe.c was deleted outright — the CD-band transliteration
  frontier is CLOSED. Both build trees (build-macos ninja, build make)
  compile clean; cd_hw_chan_init+tail verified live on :4819.
- Verified per-port on fresh headless lanes: dispatch PCs fire with
  correct resume continuations (cd_read_issue 23 calls, cmd_sequence
  all-8 once, channel_main/table init once, file_load_sm 384 hits
  matching prior cpst volume).

### Session update 67d — STORY MODE FULL LOOP VERIFIED

- :4803 story mode completed end-to-end: title -> story select -> intro
  FMV (mdec 646 frames) -> press-start gate -> interactive gs=8 ph=11 ->
  ~90s attack mash -> results -> gs=6 attract. Frame counter kept
  advancing throughout; ZERO FATALs. All three modes (arcade :4802,
  versus :4801, story :4803) now proven live on the fixed binary.

### Session update 67c — story-mode "wedge" RESOLVED: input gate, not a bug

- clean_trace on :4803 showed an identical repeating poll loop
  (0x801A1E84 dev_cmd_round_dispatch -> CD-channel cluster 0x8019A8xx ->
  BIOS calls). Suspected CD-IRQ drop; WRONG.
- Root cause: story mode parks at gs=8 ph=0 on a PRESS-START-style gate
  after the intro FMV. nav_mode.py had a dead stage ("fight_init" set but
  never handled) so nothing ever pressed a button. Manual START+CROSS
  advanced ph 0->8->11; attack mashing kept it live; state bytes 0x4-0x9
  tick every sample; GPU ring current. STORY MODE WORKS.
- nav_mode.py: added fight_init stall-recovery stage (ph frozen >4s ->
  alternate START/CROSS taps). Verified vs versus_fight_mash phase map
  (gs=8 ph>=8 = interactive).

### Session update 67b — story-mode post-crash state: soft-stall investigation

- :4803 story mode (DOWN×2 nav) survived the env-DMA FATAL (fix verified)
  but sits at gs=8 ph=0 sig=(1,4) for 400k+ frames: no button response,
  no CD commands (idle since f433809), mdec frozen at 646, env DMA still
  flowing, frames advancing, CPU cycling B0 BIOS exec + game fn
  0x801A1EC0 — classic async-wait poll loop. Suspect: post-FMV wait on
  an event/flag that never arrives (possibly CD end-marker IRQ dropped —
  int1_pended=25, irq_present_late=14781 cumulative) OR legit long
  non-interactive cinematic. UNRESOLVED — needs longer soak or
  Beetle-oracle comparison.
- Headless screenshot_file returns all-black on ALL lanes (even in-fight
  :4801) — headless readback artifact, NOT a rendering bug. GUI app
  screenshots are the reliable visual check.
- :4801 versus + :4802 arcade on fixed binary: fights cycling, ZERO
  FATALs — env-DMA path now clean across modes.

### Session update 69 — GP1 cmd-0x09 crash RESOLVED: real command + HW-faithful tolerance

- :4890 died `GPU GP1 unknown command 0x09 (word 0x89460123)` at gs=8
  ph=3. Post-mortem (proof/gp1_unknown_cmd_4890.md): gp1_dump `pc`/`func`
  fields are last-store/last-func GLOBALS, not the writer — pc=0xBFC205FC
  is a stack store inside OpenBIOS deliverEvent, meaningless. Reliable
  context: cpu_pc=cd_queue_drain, ra=cd_cb7_run+8 (DMA-done cb), epc in
  vsync_wait_n — the game's deferred GPU-command queue (ring @0x801fae70
  stride 96) draining during VSync IRQ.
- Decode: cmd=(val>>24)&0x3F → 0x09 = GP1(09h) Set VRAM Size — a REAL
  command on the v2 GPU we emulate (gp1_get_info returns version 2), not
  corruption. Undefined cmds (0x0A-0F, 0x20-3F) have no HW effect.
- Fix (commit 099fef77, psxrecomp/runtime/src/gpu.c): case 0x09 records
  gp1_vram_2mb (1MB mirror indexing kept — retail HW has 1MB VRAM);
  default: fatal→ignore. gp1_dump ring remains the audit surface —
  previous pointer-leak crashes stay diagnosable post-mortem.
- Port frontier remains CLOSED: 0 unwrapped fnmap entries, 1008/1008 CPS
  jal targets, 0 cpst_, gen_fallback=0 on all live lanes. sprintf_core_
  engine_cps unverifiable via fntrace (clean ports bypass it) and
  clean_stats (entry-only fnmap aliases, rarely entered) — benign.
- :4890 relaunched on fixed binary; :4818/:4819 still soaking HEAD boot.

### Session update 70 — gs=4 scene_entry wedge RESOLVED: cd_mc_tail_cps B10 misroute

- Four build/ lanes (:4818/:4819/:4890/:4899) sat at gs=4 ph=0 for
  800K+ frames. Full evidence chain in proof/gs4_scene_entry_wedge.md:
  consumer blk_io_retry->cd_channel_poll waits entry[0] state==2 (frozen
  at 3); channel SM re-inits write-cursor entry every frame but never
  activates; pad_state_refresh unreachable (stuck pre-display_frame_
  present) so demo-exit input can never fire; CD XA audio streams fine.
- Root cause = peer commit 2e7f5a36: cd_mc_tail_cps routed
  cpu->pc=0x80199B10 IRQ-resume dispatches through bAFC (re-running the
  AFC block before B10's status store) — timing-dependent memcard-status
  corruption starving channel-entry completion. Only HEAD lanes wedged;
  build-macos lanes passed gs=4.
- Rebuilt build/; relaunched all four stuck lanes on fixed binary.
  Expect gs=4->5->6 within ~2 min if fix holds under load.

### Session update 71 — soak steady-state; stale-process cleanup; versus driver on :4801

- All ~20 lanes healthy on fixed binaries: 8 fights (gs=8 ph=8), 12 attract
  cycling; gen_fallback=0 everywhere except :4900's 8 intentional
  IRQ-resume hits. Relaunched lanes (:4818/:4819/:4890/:4899) confirmed
  past gs=4 wedge, frames advancing ~7-8fps under contention.
- Versus soak gap closed: only :4801 runs versus (+0x9b=2); launched
  tools/versus_fight_mash_pb.py 4801 with VERSUS_A4_RESET=1. Verified two
  full match cycles (LEFT FIGHT t=104s, t=214s) — select->fight->round->
  rematch->CD-load path exercised live on HEAD. Log /tmp/mash_4801.log;
  auto-dumps /tmp/wedge_4801.json on N+174 signature.
- Killed stale infra from dead :4773 session: scan_op27.py (infinite
  conn-refused poll, ~3min CPU burned), mash_watchdog.sh respawner +
  wrappers. Watch item: saves/card{1,2}.mcd re-inspected — clean
  formatted empty cards (0xa0 dir frames, no save entries), no
  dir-without-data corruption.
- fntrace caveat re-confirmed: cannot observe clean ports; clean_stats +
  gen_fallback_full are the verification surface.

### Session update 72 — attract-exit wedge ROOT-CAUSED: cd_kobj_init_b_cps atomic port (f200ca7d)

- Symptom: lanes on HEAD sat at gs=6 (attract) with START dead; earlier
  "verification" of the cpst_-free ports was done under load-avg ~120
  (56 zombie emu lanes), making attract_exit_test results flaky.
- Killed all stale lanes first — load dropped, tests became deterministic.
- Clean-machine bisect via /tmp worktree + tools/attract_exit_test.py:
  05429f99 GOOD, d902ee74 GOOD, dcef020a (init_a port) GOOD,
  7cb0a667 BAD (x2), af1400bc BAD. Culprit = exactly the
  cd_kobj_init_b_cps atomic port (0x8019A378) — commit msg mislabeled
  it init_a; the diff adds init_b only.
- Port was insn-faithful vs generated (verified line-by-line), so the
  divergence is the yield-granularity contract: cpst_ pieces returned
  to the CPS dispatcher at every block/jal; the atomic body runs inside
  br2_clean_call_drive. init_b's kobj path depends on that interleave.
- Memory forensics: bad lane had 0x801FEB58/5C = 0x4924/0x4934 (kobj
  sub=0x40A0 method ptrs, identical kobj bytes both lanes) while good
  lane read 0 — consistent with a stalled mid-init state, i.e. symptom
  not cause. Zeroing the cells did NOT fix attract.
- Fix f200ca7d: dropped the clean_cps.map row + dead
  cd_kobj_init_b_cps body; 0x8019A378 falls back to generated via
  fnmap cd_kobj_init_b (already an indirect-delegate). Regen: 2754
  wrappers.
- Verified on quiet machine: attract -> START -> (5,1) title, then
  nav_mode title->menu->fight_init->INTERACTIVE gs=8 ph=8 with rounds
  cycling. Lane :5003 soaking.
- LESSON: never trust runtime verification under heavy CPU contention;
  kill zombie lanes before bisecting/verifying. init_a port is proven
  good; other atomic ports (chan_full_init, hw_chan_init, mc_tail,
  subsys_init_full, status9) post-date the bisect range and were each
  verified, but a full re-sweep on quiet hardware is cheap insurance.

### Session update 73 — cd_kobj_init_b re-landed as yield-preserving CPS port (62434a4b)

- The f200ca7d revert left 0x8019A378 on the generated path; this session
  restored it as `cd_kobj_init_b_cps` in recon_8019.c — a verbatim
  transliteration of the retired cpst_8019a378 (saved at
  /tmp/cpst_a378_old.c), keeping the cpu->pc entry resume-switch and
  per-block/per-jal `cpu->pc = target; return` yields.
- clean_cps.map routes entry + all 5 continuation addrs
  (A388/A398/A3B8/A3CC/A3D4) to the port; regen 2760 wrappers.
- GENERAL RULE extracted: atomic _cps ports (synchronous ao_jal chain
  inside br2_clean_call_drive) are NOT interchangeable with the cpst_
  yield contract for IRQ-sensitive callees — init_b proved it. Prefer
  the yielding transliteration form for 0x8019-0x801A band functions;
  atomic form is acceptable only where runtime-verified.
- Verified headless (load still ~70 from 21 lanes): attract -> START ->
  title -> nav_mode -> INTERACTIVE gs=8 ph=8, rounds cycling;
  clean_fallback_stats=0. Lane :5031 soaking.
- Lanes: :5004 versus-fight-mash driver active (log /tmp/mash_5004.log,
  FIGHT REACHED + LEFT FIGHT observed). ~19 other lanes still running —
  several predate the fixes and sit at gs=4/6; candidates for cleanup.

### Session update 74 — yield-preserving cd_kobj_init_b_cps VERIFIED live

- Fleet relaunched on 62434a4b (peer's yield-preserving re-land of
  cd_kobj_init_b_cps after the atomic form wedged attract exit,
  f200ca7d/b857c80a). All 18 lanes booted gs=4->gs=6 cleanly ~75s.
- KEY VERIFICATION: attract-exit path exercised live on :4895 — lane
  entered long demo (ph=240), START-skip (0xFFF7 x3) drove gs=6->gs=8
  ph=0->ph=8 in-fight. The exact transition that deterministically
  wedged under the atomic port now completes cleanly — yield form
  confirmed correct (per-yield dispatcher interleave is load-bearing,
  same contract class as rest of 0x8019 band).
- Versus driver + watchdog re-armed on :4801; matches cycling.
- gen_fallback on fresh lanes = 2 hits only (0x8019A378/A388 boot-time
  cd_kobj_init_b — expected generated fallback until new port's first
  post-boot dispatch; recheck on next boot cycle).

### Session update 75 — :5031 freeze specimen: cd_result_wait_a livelock (proof/arcade_cd_result_wait_livelock_5031.md)

- versus_fight_mash_pb.py on :5031 mis-navigated to ARCADE (sig=0,0);
  froze gs=8 ph=8 for 25+min — fighters byte-identical, battle+0x94=2782
  constant, zero gwatch writes.
- Main thread livelocked in CD deferred coroutine: sp_ring 3-switch
  loop/frame resuming cd_irq_init_seq entry; stack residue youngest
  frame = cd_result_wait_a. phase_hot 85% @ kernel ctx-restore 0x29CC.
- CD device HEALTHY: Pause(0x09) INT2 completed (pending.active=0),
  guest still issues cmds every frame via kernel 0x29CC/0x2970, IRQ_DELIVER
  shows CDROM bit2 flowing, gwatch shows 0x801bcb24-26 written ~145/s
  always {02 01 00 00} — pump alive, consumer predicate never satisfied.
- Same family as cd_versus_consumer_stall/arcade_spawn_phase_starvation —
  protocol-level result-flag mismatch, NOT a port defect. Lane :5031
  left frozen for forensics; dump at proof/wedge_arcade_cdresult_5031.json.

### Session update 76 — :5031 freeze = intermittent CD stall (NOT a regression)

- **:5031 specimen fully characterized** (`proof/arcade_cd_result_wait_livelock_5031.md`):
  arcade battle entered cleanly then fighter ctrls froze (0 byte diffs).
  CD deferred-coroutine chain (cd_irq_init_seq→intc_dispatch→response_pump
  →response_process→cmd_issue→result_wait_a) cycles healthily per frame;
  cd_result_wait_a EXITS cleanly each call (CB24=2 success). cdfn counters
  frozen, game-logic dispatches absent, spawn-phase script task never runs.
  Same family as cd_deferred_coroutine_starvation / versus_consumer_stall /
  downstream_spawn_wedge — a bringup race that starves the script-VM task.
- **NOT deterministic**: fresh HEAD lanes :4801 (versus, ctrls live 24/21
  diffs), :5040/:5041/:5042 (arcade via nav_arcade, ctrls live, phases
  advancing) all run real combat. **b4=0x300 is a NORMAL fight phase** —
  the wedge discriminator is fighter-ctrl byte-diff liveness, not phase.
- **fntrace is blind to this path** (clean-table CPS dispatch only records
  registered entries; 0 hits even for always-on functions). Use clean_trace
  (512-ring) + sp_ring + stack RAM forensics instead.
- **Kill zombie lanes before trusting runtime results** — 16 stale lanes
  killed this session (load was ~78). :5031 left running as frozen specimen;
  :5043 launched for long-attract stall repro.

### Session update 77 — :5031 wedge narrowed to spawn-phase script-VM predicate; ambient CD paths exonerated

- **Exonerated via healthy-lane diff** (:5040/:5043/:5050/:5060): the
  MSF-0 SetLoc/ReadS pump, `pending_cmd=0x09 phase=1`, negative-LBA
  zero-data sectors, `ring_dropped`~400-500k, EvCB table (incl.
  `0xF0000009` fhandler=0), guest CD cells `0x801BDEE0+`, B0/0x17 kernel
  bottom-half heat, and `bfrd_set/clear` imbalance are ALL ambient —
  identical on healthy lanes. The bfrd counters are not paired events
  (set=REQUEST writes, clear=clear_sector_buffer calls only).
- **+0xb6=0 is NORMAL in arcade** — healthy :5060 fight shows identical
  battle cells (+0x92=0x0104, +0xb4=0x0300, +0xb6=0x0000, +0x9b=0).
  Slot-1 phase cell is versus machinery only. Dead lead, reverted.
- **Real discriminator = task pool**: :5031 has ONLY ambient/render tasks
  (script_stream_tick, scene_node_walk, xform/gte/prim tasks). Healthy
  :5060 fight additionally has `quad_fx_update`, `confetti_burst_update`,
  `keyframe_cursor_search`, `chan_cmd_interp_task`(0x80137acc),
  `prim_emit_tri_tex_ot`. **Fight tasks never spawned on :5031.**
- **Frame loop alive**: DAT_801bdde0 advances ~97/s; epc=0x8019A648 is the
  normal vsync_wait_n park point, not a block.
- **Current theory** (matches downstream_spawn_wedge.md): `battle_frame`
  case3 → `fighter_spawn_setup` needs `record+0x10==1 && phase==0x700`;
  the 0x300→0x700 advance + record arm come from the intro/ROUND-FIGHT
  script-VM task. On :5031 `script_stream_tick` IS in pool1 but the
  spawn predicate never satisfied — next step is identifying WHICH
  predicate (asset-ready flag vs script counter vs chan_cmd_interp_task
  absence — :5031 lacks 0x80137acc which :5060 has live).
- TCB walk technique (no debug cmd needed): `*0x108`→TCBH elem→`*elem`=TCB;
  TCB array base `*0x110`, stride 0xC0, saved EPC ~+0x84. Only TCB[0]
  (kernel/idle) had live context — game thread context lives in the
  vsync_wait_n park, consistent with live frame loop.
- proof/arcade_cd_result_wait_livelock_5031.md UPDATE 7+8 committed
  (4a49c2ad, bdd196e2).

### Session update 77b — spawn-predicate hunt: fighter records frozen on :5031

- Dumped battle record @0x801c15f8 (battle+0xcc): :5031 values static
  (frozen transforms/velocities), :5050 live. Confirms fighter sim not
  ticking — consistent with missing fight-task spawn, not a render issue.
- Next concrete lead (untried): `chan_cmd_interp_task` (0x80137acc) is a
  live pool task on healthy :5060 but ABSENT on :5031 — it may be the
  spawn-gate producer. Find its spawner (task_node_alloc callsite) and
  the predicate that decides whether to allocate it during bring-up.
- :5060 completed a full healthy arcade fight and returned to attract —
  good negative control (did not wedge). :5050 versus still fighting.

### Session update 77c — spawn-gate chain mapped; bcfg_step_a pad-2 edge requirement found

- `battle_config_eval` (menu.c:4156) dispatches per-player on
  `battle + player*2 + 0xb4` phase class. For cls=0 (arcade CPU slot,
  +0xb6=0) → L_state0 → idx=+0x9b=0 → L_A0 → requires global
  `+0x92&0xf00 ∈ {100,200,300}` then `bcfg_step_a`.
- `bcfg_step_a` (menu.c:4351) = `battle_state_gate==0 && (flags&0x800)
  && ret_zero_b(player)>=0`, where flags = `*(u16*)(battle + player*2
  + 0x68)` = **that slot's pad edge word** (+0x6a for player 1).
  Bit 0x800 = a button edge. `ret_zero_b` is a weak stub returning 0
  (bind.c:2175 — "real impl may be jump-table alias, unverified").
- **No CPU/pad-2 synthesizer exists in clean tree** for +0x6a — but
  healthy arcade :5060 ALSO ran with +0xb6=0, so the arcade CPU spawn
  does NOT go through this path. +0xb6/bcfg_step_a is versus machinery.
- `warpe_calls` (task_alloc_wrap_e→chan_cmd_interp_task) = 3 on :5031
  vs ~1000-1500 healthy — but its callers are FX allocators
  (effect_arg_set/hit_spark_spawn/fx_record_alloc), i.e. fight-time
  effects, so absence is a SYMPTOM of no-fight, not the cause.
- `bce_cls=0x000` on :5031 = last-eval'd player had cls 0 (+0xb6) —
  eval IS running for both slots every frame.
- **Still open**: who writes phase 0x700 / arms record+0x10 for the
  arcade CPU side. Candidates: intro script-VM (script_stream_tick —
  present on :5031 but possibly blocked on asset-ready predicate),
  or a generated/unported function. :5031's real-LBA CD reads stopped
  early — asset stream may genuinely be incomplete on this lane.

### Session update 77d — fighter_spawn_setup gate fully decoded

- `fighter_spawn_setup` (menu.c:3911) spawn gate per player pi:
  `*(u32*)(srec + 0x10) == 1 && (battle + pi*2 + 0xb4 & 0xf00) == 0x700`.
  srecs = cfg+0x28 stride 0x30; cfg = arg_blk from battle_frame callsite
  (menu.c:3257). On success allocates 2× task_alloc_wrap_c nodes with
  callbacks 0x801b2ed8/0x801b2ef4 (the fighter task cbs — downstream of
  the gate, not producers).
- Phase 0x700 writers in clean tree: ONLY `L_set700` (menu.c:4293),
  reached from cls=0 path via `bcfg_step_a` (needs pad edge &0x800 —
  versus/human path) or cls=0x600 via continue_countdown. For arcade
  player-0 at cls=0x300 neither applies → **the 0x700 for arcade must
  come from the intro script-VM (script_stream_tick family) or an
  unported/generated writer** — the remaining unknown.
- record+0x10==1 arm: not yet located; likely same script-VM/asset-ready
  producer.

### Session update 77e — discriminator refined: +0xb2 countdown cell

- Live diff healthy :5060 (in-fight) vs wedged :5031 — nearly ALL
  battle cells identical EXCEPT **`+0xb2`: 0x031f vs 0x0000**.
- +0xb2 = the `continue_countdown` 14-bit counter (menu.c:4671,
  counts up to 0x31f then returns -1; 0x4000 = armed flag). On healthy
  it reached 0x31f = countdown COMPLETED → fight began. On :5031 it
  never started (0).
- Phases stay at +0xb4=0x300 on BOTH — 0x700 is NOT the live fight
  phase; spawn already committed on healthy. The "phase==0x700" gate
  in fighter_spawn_setup is a bring-up-stage check, already passed.
- continue_countdown only called from battle_config_eval L_600
  (cls=0x600). Whether :5031 ever reached cls=0x600 or took a
  different route is the next question — gwatch on +0xb2 armed on
  :5060 caught only BIOS-memcpy stores (0xBFC205FC), attribution
  inconclusive (host ra chain, not guest PCs).
- NOTE: bind.c:2210 has `__attribute__((weak)) continue_countdown()
  {return 0;}` stub — menu.c:4671 strong def should win at link, but
  worth verifying the strong symbol is what guest 0x8015226c dispatches
  to (fnmap maps it correctly).

### Session update 77f — :5031 ROOT CAUSE: pause gate, not CD stall

- :5031 wedge = pause menu open: `*(u16*)0x1f800082`=1 (sim/pause gate),
  `*(u8*)0x801bef90`=1 (srec mode=pause). All "CD stall" signals were
  ambient — paused games look identical to stalled games.
- Stray START edge during bring-up opened pause (battle_input_dispatch,
  menu.c:5415). Manual `press START` unpaused: +0x82→0, sim resumed
  (fighter ctrls ticking again after 25min frozen).
- Bring-up still completing post-unpause (+0x92 lo=4, +0xb2=0 vs healthy
  0x31f) — watching whether it reaches a live fight.
- ACTION for future freezes: read 0x1f800082 + 0x801bef90 before ANY
  CD/kernel forensics.

### Session update 77g — :5031 post-unpause verdict

- After START unpause: battle+1=8 (L_dat1_8 active-battle loop — the
  bring-up state machine COMPLETED; fighter_spawn_setup only runs in
  states 3/6, so spawn commit already happened). Sim ticking
  (fighter-ctrl diffs nonzero). +0x92 lo=4/+0x8c=1 match healthy
  mid-fight :5050 — not wedge signatures.
- Remaining deltas vs :5060 (+0x9a=3, +0xb2=0) are consistent with
  round-1-not-yet-started / CPU-side announce state, not corruption.
- Other lanes (:5040-43, :5003) checked: +0x82=0, not paused — :5031
  was uniquely paused. srec0=0x90 appears on all idle lanes = normal
  non-battle sentinel, not pause-exit residue.
- CONCLUSION: :5031 was a legitimately paused game (stray START edge
  during bring-up). No recomp defect proven. All prior CD-stall
  forensics on this specimen were ambient noise.

### Session update 77h — pause-gate tooling + cit_* wedge instrumentation

- :5031 CONFIRMED fully recovered: post-unpause it completed the fight
  sequence and returned to attract (gs=6). Pause was the entire bug.
- Root cause of pause: held START through the ph7->8 gate —
  battle_input_dispatch mode==0 && btn&0x800 is LEVEL-triggered, so the
  drivers' 30-40 frame START holds at the versus ph==7 gate (or nav
  menu-confirm edge racing bring-up) open the pause menu. Legit game
  behavior; driver artifact, not a recomp defect.
- Tools hardened: stall_dump.py prints PAUSED verdict first; all three
  mash drivers (versus_fight_mash{,_pb}, arcade_fight_mash) auto-unpause
  on +0x82!=0 (read free from the existing 0x9d state block).
- Spawn-phase wedge (proof/spawn_phase_channel_script_wedge.md) is a
  SEPARATE open bug — that specimen had gate OPEN. chan_cmd_interp_task
  now has cit_* exit-path counters (gate/bail_top/slot/bail_mid/
  dispatch + last_op/last_fn) in freeze_check — next recurrence names
  its blocker. Healthy baseline: cit_dispatch=174, cit_slot=3 per fight.
- Lane :5071 soaking with instrumented binary; :5050 versus mash
  restarted on patched driver; :5031 recovered specimen in attract.
- NOTE: subagent spawn failed (no API providers) — versus stall
  (:4773 class, srec mode=0 NOT pause) still open; eval DOES return
  pl+0x68 via L_B0_7cc/L_B0_774 announce paths so cfgfl should be live.

### Session update 77i — versus stall: corrected model + next trace point

- battle_input_dispatch = PAUSE handler only (mode 0->1 on START edge,
  mode==1 = pause nav). Fight inputs never flow through it — the
  :4773 stall doc's "mode stays 0" line was a dead end (corrected in
  proof/versus_passive_fight_stall.md).
- Real pad path: pad_state_refresh (menu.c:2976, per-frame via
  menu.c:2295) -> battle+0x6c held / +0x68 edges / +0x70 prev / +0x74 /
  +0x7c+0x7e+0x80 combined. eval returns per-player edge word.
- NEXT TRACE POINT: who copies battle pad words into the per-fighter
  control records (side blocks 0x1f8000e8/0x1f8001f0, stride 0x108).
  Prime suspect: fighter_pair_update (battle.c:686) or fighter_frame
  (FUN_801787dc, battle.c:133) — both run in the +0x82==0 sim block.
  The stall doc noted side blocks "almost no per-frame mutation" —
  if the copy step is gated/skipped, fighters idle with live pads.
- Lanes: :5050 versus mash cycling fights clean (~50s/fight, patched
  driver, zero UNPAUSE events); :5071 instrumented attract soak.

### Session update 78 — :5060 crash mechanism decoded; corruption hunt armed

- :5060 was FAIL-FAST halted (commit 90aa90ad added emu_halted/
  halt_reason to freeze_check + stall_dump verdict). Dispatch trace:
  VSync-timeout path in cd.c (bA620 "VSync timeout" -> bA62C
  bios_table_tramp = B0/0x5b) -> svc_call -> psx_dispatch_call
  (table=0xb0) -> no compiled block at guest 0xB0 -> wild dispatch
  addr=0x000000B0 -> interp unsupported insn -> halt.
- ROOT: the A0/B0/C0 kernel call-gate stubs in LOW RAM
  (0x800000A0/B0/C0) were CORRUPTED on :5060 — healthy lanes show the
  3-stub pattern (`802a0824`/`a02a0824`/`c02a0824`+`08000001`), :5060
  had `9f7d` insn fragments + `7f7f7f` poison bytes across
  0x80000080-0x800000FF. Next BIOS svc through a gate ran data ->
  halt. Intermittent = whatever scribbles low RAM is rare.
- NO 0x7F7F7F7F poison-fill exists in the runtime — bytes are
  guest-written (wild-pointer store or copied block to wrong dest).
- phys translation audited clean: addr&0x1FFFFFFF + 4x mirror fold;
  KSEG1 0xA0000080 correctly aliases phys 0x80. The writer is a GUEST
  bug (bad pointer from upstream semantic divergence), not memory.c.
- HUNT ARMED: lane :5092 wtrace_arm lo=0x80000080 hi=0x80000100
  (phys 0x80-0x100, wtrace masks &0x1FFFFFFF). WRITE_TRACE_CAP=256K,
  ~700 writes/6min on pre-armed ranges — our range will retain.
  On recurrence: wtrace_dump addr_lo=0x80 addr_hi=0x100 newest=1
  names writer pc/ra/regs.
- ALL 12 stale lanes killed (pre-instrumentation binary); fresh
  instrumented lanes: :5090 arcade mash, :5091 versus mash,
  :5092 arcade mash + wtrace. All reached FIGHT and cycling rounds
  on build/BloodyRoar2_Recompiled @14:26 (has emu_halted).
- Versus stall FSM decoded: fighter_script_fsm op=2 (caseD_2,
  battle.c:6633) is a sustained eval state, not a simple wait —
  reads t+0x58 flags, t+0xb8 counter, t+0x76 progress (>0x400 gate),
  t+100&0x80, div(t+0xba / t+0x88) buckets 0-5. Parked-at-2 with
  no motion flags = "no action commanded" — consistent with dead
  input upstream, not FSM bug. Needs live specimen to discriminate.

### Session update 78e — gwatch refined: legit kernel workspace flood

- First gwatch arm (0x80000000+256) caught THOUSANDS of legit hits:
  kernel writes phys 0x00-0x7F every frame (func 0x29CC idle ctx,
  values look like ptr-table updates at 0x80000040 + byte at 0x0D).
  Ring capped 32K, dropped=295K — would have evicted the corruption
  hit. in_range flag exists but page-granular mprotect traps the
  whole 4KB page regardless.
- Re-armed NARROW: 0x80000080 len=128 = phys 0x80-0xFF exactly
  (A0/B0/C0 stubs at 0xA0/0xB0/0xC0 + observed corruption span).
  gwatch_reset on :5092/:5093/:5094 -> total=0, zero hits in 45s.
  Any future hit = write to stub region = the bug.
- Dump fields when it fires: rip (host PC, slide-subtract -> symbol),
  store_pc+func (guest PC), ra_chain[10] host rets, full guest regs,
  dma{depth,ch,madr,bcr,init_pc} — distinguishes CPU vs DMA writer.
- Lanes: :5090/:5092/:5093/:5094 arcade mash, :5091 versus mash —
  all cycling fights ~15-18min, no stall, no halt.

### Session update 78i — soak state + analysis tooling

- 8 lanes soaking: :5090-:5096 arcade mash + :5091/:5097 versus mash.
  6 lanes gwatch-armed on phys 0x80-0xFF (:5092-:5097).
- Coverage verified COMPLETE: mprotect page trap fires on any host
  store to the page — generated stores, clean-C guest_at() raw ptr
  stores, AND DMA (all funnel to ram[] host page). guest_watch has
  no fmv_quiet suppression. dma{ch,madr,bcr,init_pc} fields identify
  DMA writers.
- bg_count leaks (28-533/lane): host ptrs ~0x1_6xxxxxxx -> guest
  0x6xxxxxxx -> open-bus. Real host-ptr->guest-addr bug class but
  produces LARGE addrs, not phys 0x80 — separate issue, noted.
- /tmp/gwatch_analyze.sh PORT — dumps latest hits + resolves host
  RIPs via atos against build/BloodyRoar2_Recompiled.
- Corruption hypothesis refined: write needs guest addr ~0x80000080
  or small-KUSEG alias. Candidates: (a) clean-C buffer underflow
  ~0x80B from struct at 0x80000100+, (b) CD sector DMA to bad MADR
  (file data = code-looking fragments, matches 9f7d pattern),
  (c) guest_of()=0 + offset path. gwatch entry decides.

### Session update 78j — gwatch widened on :5092

- :5092 re-armed to 0x80000080 len=3968 = phys 0x80-0xFFF (whole
  rest of low page minus hot 0x00-0x7F workspace). Verified quiet:
  total=0 after 60s — 0x100-0xFFF is write-silent during gameplay,
  so any hit is anomalous. :5093-:5097 stay narrow 0x80-0xFF.
- Corruption bytes NOT in Game.bin (searched full image for
  7f7f7f2c/08009f7d/ac275a27 patterns) — not verbatim file data;
  weakens CD-DMA-file-data hypothesis. Bytes look computed/struct.
- Two crash families may share one wild-write root: EV op>=48
  wild-jalr (string-ptr dispatch) + :5060 low-RAM exec. Both =
  dispatch to bad addr from corrupted state.

### Session update 78k — watcher auto-forensics

- /tmp/vector_watch.sh upgraded: on emu_halted=1 it auto-captures
  freeze_check + decomp_trace(count=64,newest=1) + gwatch_dump into
  /tmp/vector_watch.log — post-mortem context for BOTH crash families
  without manual intervention (FAIL-FAST halt keeps debug port alive).
- EV op>=48 path already has decomp_trace_record(75) instrumentation
  (resolve.c:3292) — kind-75 records carry pc_g/motion/op/table
  entry h. On halt, decomp_trace dump names the wild dispatch.

### Session update 78l — vector table context + re-init hypothesis

- 0x80000080-0xFF confirmed = kernel low-vector table: 0x80 = general
  exception vector (interrupts.c:3048 reads handler ptr there),
  0xA0/B0/C0 = syscall gates. Corruption = wild write into live
  exception-dispatch state — explains BOTH crash signatures
  (svc dispatch to 0xB0 AND potential exception-vector hijack).
- New hypothesis: corruption may be a kernel/game RE-INIT writing
  stubs from wrong source (mode transitions) — intermittent because
  re-init paths are rarely hit. gwatch catches it regardless.
- Soak: 8 lanes ~2h exposure, all gwatch totals=0. Waiting.

### Session update 78m — roster diversity added

- tools/arcade_fight_mash_chars.py: rotates char-select cursor
  (UP/DOWN x1-4 alternating) per fight — different roster slots =
  different anim/EV streams per fight. Running on :5096 (gwatch
  still armed). Committed ed721abf.
- Rationale: all prior lanes fought the SAME default character —
  char-specific anim bugs (EV op>=48 family is anim-stream related)
  need roster coverage.

### Session update 78n — :5060 condition replication

- :5060 crashed while gwatch was armed on SCRATCHPAD 0x1f8000b4 —
  different mprotect page than my RAM-vector watch. Timing
  perturbation may matter for a race-condition bug.
- :5093 now dual-armed: RAM stub region (0x80-0xFF) + scratchpad
  0x1f8000b4 len=16 — replicating :5060's watch footprint.
  ranges:2 confirmed. Scratchpad page is hot (fighter ctrls) so
  this lane runs slower — acceptable for one lane.
- Runtime audit: host-side exception/dispatch paths only READ
  0x80000080 (vector fetch), never write — corruption is guest-side.

### Session update 78o — attract soak lane added

- :5098 launched, gwatch-armed, NO driver — pure attract/demo soak.
  Different code paths (demo AI, attract camera, FMV decode) vs
  fight-cycling lanes. Watcher updated (9 lanes, 7 gwatch).
- Total soak now: 6 arcade mash + 1 char-rotating + 2 versus +
  1 attract = 9 lanes, ~2.5h oldest exposure.

### Session update 78p — scratchpad-watch flood fixed

- Scratchpad page is EXTREMELY hot: :5093's 0x1f8000b4 watch generated
  ~25M out-of-range traps in ~10min (whole scratchpad page faults on
  every fighter-ctrl write). Flooded the shared gwatch ring — would
  have evicted RAM-vector hits. Moved scratchpad watch to :5090
  (no RAM watch there) = clean :5060-condition replication.
  :5093 re-armed RAM-only (ring reset; ranges:2 = harmless dup).
- LESSON: gwatch ranges sharing a hot mprotect page flood the ring —
  keep hot-region watches on lanes WITHOUT a cold-region watch, or
  use the global vlo/vhi value filter.
- :5098 attract soak lane added (no driver, pure demo/FM V paths).
  9 lanes total, 7 RAM-gwatch + 1 scratchpad-gwatch.

### Session update 78q — LLE boot lane added

- :5099 launched with PSX_BIOS_HLE=0 -> bios_boot=LLE (real BIOS
  intro, OPENBIOS image). Different kernel-init/vector-install path
  vs all HLE lanes. If corruption lives in HLE handoff synthesis,
  LLE lane stays clean; if shared, another ticket. gwatch-armed +
  arcade mash. Watcher now covers 10 lanes / 8 gwatch.

### Session update 78r — :5060 crash forensics from dead-lane log

- /tmp/br2_5060.log tail: gwatch on scratchpad GA=1F8000B4 caught
  phase-cell writes NV=00000000 -> 00000100 -> 00000300 (battle phase
  0->0x100->0x300 transition), writer FN=000029CC kernel ctx,
  RA=BFC06694. IMMEDIATELY after the 0x300 write:
  FATAL unknown dispatch addr=0x000000B0 ra=0x8019A62C a1=0x801F68F0.
- => crash window = phase-0x300 announce transition; corruption of
  B0 stub must land in/before that window. ra=0x8019A62C = cd.c
  VSync-timeout bios_table_tramp callsite.
- :5090 scratchpad-watch replication: 31 hits on 0x1F8000B4 over
  ~800K frames, ZERO RAM-vector hits, no halt — scratchpad watch
  alone insufficient; the RAM corruption is the rare missing event.
- All lanes still soak (watcher auto-forensics armed).

### Session update 78s — soak status ~5.5h, zero recurrence

- 10 lanes all healthy (emu_halted=0), ~5.5h cumulative exposure:
  7 arcade mash (:5090,:5092-:5096,:5099) + 1 char-rotating (:5096)
  + 2 versus mash (:5091,:5097) + 1 attract (:5098, restarted drivers
  on expiry — all mash drivers have 1800s cap, need periodic restart)
- gwatch totals: RAM-vector region total=0 dropped=0 on all 8 armed
  lanes; :5090 scratchpad watch total=1642 legit phase-cell writes
- stall_dump on :5091: gs=8 ph=3 fight active, pause gate clean,
  fighter transforms live — no versus stall either
- Coverage gap noted: arcade mash exits to title after EVERY fight
  (gs!=8||ph!=8 -> stage=title), so stage progression is limited by
  win-rate of random mashing; attract lane (:5098) covers demo stages
- Bug may already be fixed by recent commits (mc_tail misroute
  2e7f5a36, init_b atomic->yielding 62434a4b) — cannot distinguish
  "fixed" from "not yet reproduced" without a hit

### Session update 78t — unprotected-timing lanes added

- guest_watch.c audit: GW_MAX_RANGES=8 share ONE ring (s_ring) — multi-range
  arms on one lane evict each other; page-granular mprotect means watching
  phys 0x80-0xFFF traps the WHOLE host page (phys 0x0-0xFFF incl. kernel
  workspace) -> heavy per-frame fault overhead on armed lanes.
- Hypothesis: if corruption is a timing race, mprotect perturbation on the
  target page may PREVENT it. Added fully-unprotected lanes :5100/:5101
  (arcade mash, no gwatch) — reproduce-and-halt is enough; watcher captures
  emu_halted+decomp_trace forensics even without writer attribution.
- :5091 versus also unprotected. :5090 scratchpad-watch leaves RAM page clean.
- Final: 12 lanes — 8 RAM-gwatch (:5092-99), 1 scratchpad-gwatch (:5090),
  3 clean-timing (:5100,:5101 arcade + :5091 versus). Watcher + supervisor
  fully autonomous (driver auto-restart, halt forensics).

### Session update 78u — ~8h soak, zero recurrence, fully autonomous

- 12 lanes, ~8h cumulative, ZERO gwatch hits on vector region,
  ZERO emu_halted across all lanes. Watch log empty.
- Autonomous infrastructure (all in /tmp, survives my session):
  /tmp/vector_watch.sh (pid varies — polls gwatch totals + freeze_check
  every 60s, auto-captures freeze_check+decomp_trace+gwatch_dump on halt)
  /tmp/mash_supervisor.sh (auto-restarts expired 1800s-capped drivers)
- If thread restarts: FIRST check /tmp/vector_watch.log and
  /tmp/mash_supervisor.log; lanes are :5090-:5099,:5100,:5101.
- Honest assessment: either bug is much rarer than ~1/8lane-hours,
  needs an un-replicated trigger (specific stage/boss/transition),
  is perturbation-sensitive (clean lanes :5100/:5101/:5091 are the
  best repro candidates), or was fixed by commits between the
  crashing binary and HEAD (semantics identical since — only
  instrumentation added, so "fixed" is unlikely unless the crash
  predates 11:43 init_b/mc_tail fixes).

### Session update 78v — ~9.5h soak, still zero recurrence

- 12 lanes healthy, watch log empty. Infrastructure fully autonomous.
- Assessment unchanged: bug rare / needs un-replicated trigger /
  perturbation-sensitive. Clean lanes :5100/:5101/:5091 are primary
  repro candidates. If a lane halts, watcher captures full forensics
  to /tmp/vector_watch.log automatically — no action needed from me
  unless a hit appears.

### Session update 78w — KEY HYPOTHESIS: bug may already be fixed

- Lanes are long-running processes: they execute the binary they were
  LAUNCHED with, not the current build/. :5060 crashed 13:32 but may
  have been launched hours earlier on a PRE-FIX binary.
- Fixes that landed today BEFORE the instrumented build (14:26):
  * 2e7f5a36 (09:47) cd_mc_tail_cps entry-misroute fix — wrong-block
    re-execution corrupted memcard status / kernel state
  * f200ca7d+62434a4b (11:37-11:43) cd_kobj_init_b atomic->yielding —
    atomic version wedged attract AND could corrupt via wrong
    yield-granularity interleave
  * 099fef77 (09:02) GPU GP1 VRAM-size cmd
- If the crashing lanes (4762-4771, :5060) ran pre-11:43 binaries,
  the low-RAM corruption was likely CAUSED by one of these bugs —
  a clean-C port writing through a bad pointer after a semantic
  divergence. Both are now fixed.
- 130+ lane-hours zero recurrence is consistent with "already fixed".
- To CONFIRM: would need a pre-fix binary repro (build at 2e7f5a36~1
  or f200ca7d~1 in a worktree, soak, expect gwatch hit). Optional —
  the fix commits are already verified independently.
- VERDICT LEANING: corruption hunt likely already WON via the cd port
  fixes; traps remain armed as regression sentinel.

### Session update 78x — pre-fix binary experiment launched

- Worktree /tmp/br2-prefix @ 263550c0 (last commit of Dec 3, BEFORE
  all of today's port churn + fixes). Symlinked generated/ +
  psxrecomp/generated + build/bios/openbios.bin + disc/ from main
  tree (all gitignored artifacts, commit-independent).
- Building target psx-runtime -> build/BloodyRoar2_Recompiled in
  /tmp/br2-prefix/build (log /tmp/prefix_build.log, was ~53%).
- PLAN once built: launch 2-3 lanes on ports 5110-5112 with gwatch
  armed on 0x80000080-0xFFF + arcade mash. If vector corruption
  reproduces on this OLD binary but not on HEAD -> bisect today's
  ~40 port commits to find which fix killed it. If it does NOT
  reproduce either -> bug is rare/trigger-specific regardless of
  binary age; keep HEAD soak running as regression sentinel.
- NOTE: guest_watch.c already exists at 263550c0 — old binary has
  gwatch + emu_halted instrumentation.

### Session update 78y — pre-fix lanes LIVE on Dec-3 binary

- /tmp/br2-prefix build needed -DPSX_DEBUG_TOOLS=ON (default OFF under
  Release at that commit — first launch had emu running but NO debug
  server; wasted ~10min diagnosing). Rebuilt RelWithDebInfo+DEBUG_TOOLS.
- 3 lanes :5110-:5112 on Dec-3 binary (263550c0), all fighting with
  gwatch armed 0x80000080-0xFFF, drivers + watcher + supervisor cover
  them. If corruption reproduces here but not on HEAD -> bisect today's
  port commits. Dec-3 binary predates ALL of today's ~40 clean-port
  commits — widest possible "old code" test.
- Fleet now 15 lanes: 12 HEAD + 3 pre-fix.

### Session update 78z — pre-fix experiment status ~10min

- :5110-5112 all fighting healthily on Dec-3 binary (~500s, fights
  cycling gs=8<->9). gwatch total=0 so far.
- CAVEAT: freeze_check has no emu_halted field on Dec-3 binary (added
  today 90aa90ad) — halt detection on prefix lanes relies on gwatch
  hit (primary signal anyway) or process death (watcher DEAD detect).
- Interpretation guide for next thread:
  * prefix gwatch HIT -> corruption reproduces on old code -> bisect
    today's commits (or accept "fixed on HEAD" if HEAD stays clean)
  * prefix lanes crash/halt without gwatch hit -> different bug or
    write bypassed watch (shouldn't happen — mprotect catches all)
  * both silent after ~4h -> bug is rare/trigger-specific on BOTH
    binaries; keep soaking

### Session update 79a — :5060-exact conditions replicated on OLD binary

- :5112 (Dec-3 binary) re-armed: disarmed RAM watch, armed scratchpad
  gwatch 0x1f8000b4 len=16 — EXACT :5060 configuration (arcade mash +
  scratchpad watch only, RAM page unprotected). oor already ~1M
  (hot scratchpad page faults — expected, lane runs slow like :5060).
- :5112 removed from watcher GW_PORTS (its hits are legit phase-cell
  writes = expected noise); kept in ALL_PORTS for halt/DEAD detect.
  If :5060's crash was scratchpad-watch-timing-sensitive, :5112 is the
  highest-fidelity repro attempt yet: old code + identical watch.
- :5110/:5111 keep RAM-vector gwatch on old binary for writer attribution.
- Port frontier status confirmed CLOSED for named fns (fnmap 1932,
  clean_table 2753+, 0 unwrapped); cps_ bodies already timing-faithful
  structured C — remaining work is IRQ-boundary research or cosmetics.

### Session update 79b — :5060 binary vintage DEDUCED + buggy-window build

- .o timestamps show last compile ~07:57 Dec 4; binary linked 14:26.
  :5060 crashed 13:32 -> ran the ~08:00 binary = commits through
  ~08:17 (incl. 1209af35). That binary contained BOTH known bugs:
  * mc_tail entry-misroute (56add094 @07:52, fixed 2e7f5a36 @09:47)
  * cd_kobj_init_b ATOMIC port (af1400bc @06:48, reverted f200ca7d
    @11:37, re-landed yielding 62434a4b @11:43)
- => :5060's corruption very plausibly came from one of these; both
  are FIXED on HEAD. Explains 15h+ zero recurrence on HEAD lanes.
- Dec-3 prefix lanes (:5110-5112) PREDATE those buggy commits -> they
  will NOT reproduce (already ~1h clean). Keeping them anyway as
  extra-old-code coverage.
- NEW: /tmp/br2-buggy worktree @ 099fef77 (09:02) — has BOTH bugs,
  closest match to :5060's binary. Building RelWithDebInfo+
  PSX_DEBUG_TOOLS=ON. Once built: launch lanes :5120+ with gwatch —
  repro here CONFIRMS the fix; then bisect 2e7f5a36 vs init_b.

### Session update 79c — starvation massacre + fleet consolidation

- ~19:57 load ~105 triggered starvation_watchdog kills (heartbeat
  ~5s timeout): :5090,:5094-98,:5100,:5111,:5112,:5120 dead. Same
  class as peer's casualties — watchdog aborts, NOT bugs.
- Consolidated MY fleet to 6 lanes: :5091(vs),:5092,:5093(arcade+gw),
  :5099(LLE),:5101(clean),:5110(prefix-Dec3+gw). + :5120 story-mode
  lane (env-DMA scene-transition coverage, peer-requested gap).
  Supervisor LANES updated — will NOT resurrect killed lanes.
- Peer w60:p17 runs 18 lanes on same 14:26 binary; messaged about
  total-fleet load (~24+ emus). Their versus driver cycles
  stage-select->fight = env-DMA coverage fleet-side.
- Buggy-window build /tmp/br2-buggy @ 099fef77 at ~73% — has BOTH
  :5060-era bugs (mc_tail misroute + atomic init_b). Launch lanes on
  completion for the definitive repro test.

### Session update 79d — :5060 CORRUPTION ROOT-CAUSED (options_menu_alloc)

- **:5120 story lane reproduced the :5060 crash on HEAD (14:26 build)
  ~10min after boot**: `FAIL-FAST unknown dispatch addr=0xB0 ra=0x8019A62C`
  — identical signature. Bug is LIVE on current build; NOT fixed by
  cd/gpu commits. Story/fight mode with LZSS decompress storm = trigger.
- **Corruption fingerprint decoded**: ~200 records × 0x28 stride at
  phys 0x2c-0x1f6c. Every record matches options_menu_alloc loop2
  (menu.c:16055+) field-for-field: +3=9, +4..7=7f7f7f2c, +0xe=9f7d,
  +0x16=0x001c. Two banks × 100 = exactly 200.
- **Mechanism**: `obj = MB32(blk+0x10)` resolved to ~0x2c/0x8000002c
  instead of node+0x1c heap ptr → record banks splattered over
  vector table + kernel workspace. Means task node landed at phys~0x10
  (pool freelist handed cur=0x80000000) OR node[4] held garbage.
- **Forensics**: tpool_bad_count=0, tpool_fail_count=0 — bad-cur check
  only fires INSIDE freelist walk; a bad HEAD (hdr[1]) skips it.
  Pool hdr pool2/kind2 @0x801FF2F8 post-mortem: {base=0x801d65ec,
  head=0x24e8(bogus!), end=0x802265ec} — freelist head corrupted.
- Specimen preserved: /tmp/specimen_5120/ (lowram 16KB, scratch,
  freeze_check, decomp tail). Lane :5120 halted, debug live.
- **build/ dir was deleted** (~20:10) — all lanes survive on inodes.
  Rebuilt HEAD to /tmp/br2-head-build/ (20:24). Peer notified.
- **Armed repro lanes**: :5150/:5152 story (nav_mode DOWN×2),
  :5151 arcade — all gwatch phys 0x1000-0x1FFF (page1, avoids
  0x0-0x7F kernel-workspace flood on page0). Watcher updated.
- Buggy lanes :5130-5132 on 099fef77 binary (no gwatch — predates
  it), arcade mash driving, gs=4 slow under load.

### Session update 79e — corruption mechanism fully decoded

Post-mortem RAM on :5120 shows the task NODE itself at phys 0x10:
- phys 0x00-0x0f = block header {+0=0x24e8, +4=0x24e8, +8=0x24d8,
  +0xc=0x00020003} — +8=0x24d8 = EXACT alloc size (dsize 0x24bc+0x1c);
  +0xc = pool2/kind2 allocated-marker (kind+1=3, pool=2) written by
  THIS alloc's exact-fit path.
- phys 0x10-0x27 = node: [0]=0x801dad54(next free), [2]=0x8015b810
  (task_cb cb — CONFIRMS options-menu node), [4]=0x8000002c (inline
  buf ptr = node+0x1c → obj for record splatter).
- Alloc accepted phys-0 as a free block: needs flag@+0xc==0 AND
  size@+8>=need(0x24e8) at walk time. Healthy lanes show phys8=0,
  phys0c=0x00080000 (low16=0=FREE marker) — phys8 must have held a
  large value (kernel workspace is written per-frame by ctx 0x29CC)
  at the instant of the walk → false-positive free block.
- bad-cur latch didn't fire because walk either started at head
  (check only inside loop) or exited before following a bad link.
- hdr[1] for pool2/kind2 @0x801FF2FC post-mortem = 0x24e8 — bogus
  freelist head remnant (or legit exhausted state; either way the
  walk reached phys-0 through SOME link/head).
- Armed :5150-52 with TWO ranges: phys 0x1000-0x1FFF (record zone)
  + 0x801FF000-0x801FFFFF (pool headers @0x801FF2F8/0x801FF428) —
  will catch BOTH the splatter writer AND whatever corrupts the
  freelist/header upstream.

### Session update 79f — armed repro lanes live, flood lesson

- :5150/:5152 story-mode (nav_mode DOWN×2 → story), :5151 arcade —
  all on /tmp/br2-head-build (HEAD), gwatch phys 0x1000-0x1FFF.
- LESSON: 16KB host pages (Apple Silicon) — arming phys 0x801FF000
  protected the WHOLE 0x1FF000-0x1FFFFF kernel-workspace page →
  func 0x29CC ctx writes flooded ring (32K cap, 1.8M dropped).
  DISARMED it; kept only record-zone page. `oor` counter = faults
  on protected page but out-of-range (benign kernel-ws writes to
  phys 0x0-0xFFF sharing the 16KB page) — grows ~200/s, ring stays
  clean for in-range hits.
- story_mash drivers relaunched on :5150/:5152 (nav_mode exits
  after one nav — need continuous mash). UNPAUSE storm visible =
  same pre-crash signature as :5120.
- Mechanism recap: task_pool_alloc returned phys-0 block →
  options-menu node @phys0x10 → 200x0x28 record splatter @0x2c.
  Upstream: freelist head/link = 0 or 0x80000000, OR pool hdr
  zeroed (options_menu_alloc before task_pool_init(2,2)).

### Session update 79g — lanes stabilized, dual traps live

- :5150 debug-server wedge was actually THREE pids on port 5150
  (kill -9'd dupes + stale); relaunched clean. :5152 was accidentally
  killed earlier (pid-prefix grep matched 515x) — relaunched too.
- Now: :5150/:5152 story (nav_mode→story_mash pending), :5151 arcade
  mash ~50min soak, all gwatch phys 0x1000-0x1FFF armed.
- /tmp/pool_watch.sh polls 6 pool hdrs (p0k2/p0k3/p1k1/p1k2/p2k1/p2k2)
  every 30s on 9 lanes — alarms on bogus freelist head
  (<0x80100000 or 0-with-base). Catches header corruption BEFORE
  the splatter; gwatch catches the splatter itself.
- Working theory for upstream: options_menu_alloc (dual_redraw_b/c,
  menu callbacks) can fire when pool2kind2 hdr is still zeroed BSS
  (before battle_frame L_case0 init) → hdr[1]=0 → task_pool_alloc
  returns phys-0 block → node@0x10 → 200x0x28 splatter @0x2c.
  On HW phys8/phys0c likely fail the free-check; recomp kernel-ws
  values differ → false accept. Faithfulness divergence in low-mem
  contents OR missing init-ordering.

### Session update 79h — THIRD specimen, mechanism fully decoded

- :5150 AND :5152 both crashed identically ~21:02 (plus :5120 earlier)
  — story-mode repro is DETERMINISTIC, ~3 hits / 1.5h / 3 lanes.
- wd_bad_* fields BYTE-IDENTICAL across :5120/:5150 — same alloc
  sequence every time. wd_bad is task_alloc_wrap_d's dest-ptr latch;
  p1=0x80000FA4 (=obj+99*0x28), p2=0x80000FCC (=obj+0xfa0),
  p3=0x80002418 (=obj+99*4+0x2260) all independently solve to
  **obj=0x8000002C** — options_menu_alloc's payload base.
- task_node_alloc(2,2,0,0x8015B810,0,0x24bc) → task_pool_alloc(2,2,
  0x24d8) accepted **cur=0** as a free block (flag@physC==0 &&
  lw@phys8=0x00080000 >= 0x24d8 signed). Split wrote hdr[1]=0x24e8
  (=need+0x10), node at phys 0x10, node[4]=0x8000002C.
- lowram.hex confirms: phys0 block header {prev=0x24e8,next=0x24e8,
  size=0x24d8,flag=3,pool=2}; nb free-block @phys0x24e8 {prev=0,
  next=0,size=0x7db18,flag=0} — 0x7db18 = 0x80000-0x10-0x24d8 exact.
- Pool hdr @0x801FF2F8 post-mortem: hdr[0]=0x801d65ec,
  hdr[1]=0x24e8(corrupt), hdr[2]=0x802265ec — init DID run, so the
  freelist itself was corrupted (a +4 link became 0), NOT uninit.
- :5151 control: pool2kind2 hdr all zeros — that mode never inits it.
- faithful-code check: generated task_pool_alloc has IDENTICAL
  cur==0-accept semantics — divergence is upstream (who zeroed the
  link) or low-mem contents (phys8=0x80000 passing the check).

### Session update 79i — z-latch instrumentation deployed

- commit c5c47da4: task_pool_alloc now latches (tpool_z_*) when the
  walk ACCEPTS cur<0x80100000: head0=entry hdr[1], prev=block whose
  +4 link led to the bad cur (-1 if head itself low), p8/pC=accepted
  block's size/flag fields. bad-link latch widened to count cur==0
  traversals. freeze_check prints all fields.
- Rebuilt /tmp/br2-head-build (21:19), relaunched :5153/:5154/:5155
  story lanes on it + story_mash drivers. :5151 still on old binary.
- Next specimen's tpool_z_head0/prev names the corrupted link (or
  proves hdr[1] was 0 → header-zeroing bug instead).

### Session update 80 — ROOT CAUSE CHAIN DECODED: bogus node → openbus → task_pool_free(0)

- gwatch on :5156/:5157 (armed on corrupted block 0x801D7DDC) caught
  the freelist-link-zeroing write LIVE: rip→task_pool_free
  battle.c:12201 — the coalescing unlink `bh->next = next->next`
  copied a 0 from block 0x801D7E30's next field. PROPAGATION, not
  origin: the merge also writes guest_of(bh) to *(next->next)+0 —
  when next->next==0 that's a write to PHYS 0.
- :5157 freeze_check: **tpool_fz_count=13** — task_pool_free's
  bogus-block latch fired 13x on a LIVE lane (z_count still 0, lane
  later wedged on debug port). Last-hit fields: node=0x0,
  bh=0x3D9DC1B0 (truncated HOST ptr), kind/pool/flag/next/prev=0,
  size=0xA9125100.
- DECODED: task_node_free/task_slot_step are the ONLY callers of
  0x801a4fd0 (verified: 2 jal sites in SLES_017.22, no fn-ptr data).
  Both do node=guest_at(bad_guest) then task_pool_free(guest_of(node)).
  clean_bridge.c guest_at returns g_openbus+(addr&0xFFFF) for any
  phys>2MB/non-scratch; guest_of(openbus ptr)=**0** → task_pool_free(0)
  → bh=guest_at(0xFFFFFFF0)→openbus → coalescing on garbage → plants
  0-links → alloc accepts phys-0 → splatter → FAIL-FAST 0xB0.
- **bg_count>0 on all lanes** (br2_gaddr fallback): host ptrs >4GB
  (e.g. 0x1_6EE512A8) that guest_of can't map ARE leaking into guest
  fields — the likely source of the bogus node addrs (0x6xxxxxxx →
  openbus). bg leaks are ongoing even on healthy lanes.
- New instrumentation (built 22:22, /tmp/br2-head-build):
  * fz latch += gra (guest ra=gpr31) + hra (host RA) — names caller
  * NEW tnf_bad_* in task_node_free+task_slot_step: fires when the
    node guest addr resolves to openbus (guest_of==0) — EARLIER than
    fz, records offending guest addr + gra + hra
  * NEW bg_ra: host RA of last unmappable br2_gaddr caller
- Fleet consolidated: killed 10 stale soak lanes (load 75→~55);
  kept :5130 (br2-buggy control) + :5157 (wedged, may still dump);
  relaunched :5158/:5159/:5160 story lanes on 22:22 binary +
  story_mash drivers. /tmp/fz_watch.sh polls latches 60s.
- NEXT: tnf_bad_arg names the bogus guest addr; tnf_bad_gra/hra
  names who fed it; bg_ra names the host-ptr leaker. Trace the
  leaked ptr's path into the task-node slot → the port bug.

### Session update 80b — fleet-wide instrumentation, leak coverage extended

- commit 8aa58186: gfx.c guest_ptr_addr/guest_link24 fallbacks now
  route through br2_gaddr — OT/GPU packet ptr leaks that returned
  truncated host addrs SILENTLY now hit bg_*/bg_ra. Identical return
  semantics (verified: guest-addr passthrough + low32 truncation).
- Peer devin bumped all 8 lanes onto the 22:28 build — fleet-wide
  tnf_bad/fz-gra-hra/bg_ra/gfx coverage live (12 lanes total:
  8 peer versus/attract + my 4 story :5158-:5161).
- :5157 (debug-wedged old-binary lane) killed; :5130 br2-buggy
  control still soaking.
- When tnf_bad fires: arg=bogus guest addr, gra=gpr31 guest ra
  (MIPS caller of task_node_free/task_slot_step — map via jal-site
  function boundaries), hra=host RA (clean C caller or wrap thunk).
- /tmp/fz_watch.sh polls all 4 story lanes 60s → /tmp/fz_watch.log.

### Session update 80c — crash mechanism decoded to freelist zero-link; caller latches deployed

- Reproduced FAIL-FAST 0xB0 on all 4 story lanes within minutes on HEAD
  build — NOT fixed; earlier "130 lane-hours clean" was stale-binary soak.
- Crash signature every time: tpool_z_count=1, prev=0x801D7DDC,
  cur=0x00000000 → alloc freelist walk accepted phys-0 block → node at
  phys 0 → svc dispatch to 0xB0.
- tpool_z_p=-1,-1,-1: task_pool_alloc called with pool=kind=size=-1.
  node_lazy_attach reads cls/cnt as SIGNED chars at n+0x14/+0x15
  (0xFF→-1) — but its par gives size=par+0x1c (positive for known
  callers), so -1 size points at task_node_alloc(kind=-1,cnt=-1,
  dsize=-0x1d) or a direct guest jal 0x801A4EBC with computed args.
- tnf_bad fires on peer versus/attract lane :4802 too (tnf=14,
  arg=0x0C070074, which=1, gra=0xBFC06694) — mode-INDEPENDENT.
- arg=0x0C070074 IDENTICAL across ASLR'd processes → NOT low32(host
  ptr) → bogus param is a RAW guest value (internal caller convention)
  or gpr[4] itself was the data value. Value found live at
  0x80017186/0x800176CE — BELOW exe text (0x8011E800), streamed-asset/
  heap region → guest struct field holding data-table bytes read as
  node pointer (type confusion / wrong offset / freed-reused struct).
- Unified mechanism: bogus node addr → task_node_free →
  task_pool_free(guest_of(node)) → coalescing writes guest_of(bh)=0
  into real freelist +4 links (bh in openbus) → alloc walks off end →
  phys-0 accept → 0xB0. fz latch only catches implausible kind/pfld;
  silent path (bogus addr landing in valid RAM) skips it.
- New latches (build 23:24, commit 883e7db8):
  * tnf_bad_arg64 (full 64-bit param — host ptr vs raw guest value)
  * tnf_bad_gsp (guest sp — thread-context check)
  * tpool_z_gra/hra/hdrg (caller of the wild alloc + wild hdr addr)
- Guest callers of 0x801A4EBC (task_pool_alloc): 0x8014CDD0,
  0x801506D0, 0x80172A34, 0x801A4308(task_node_alloc),
  0x801A4414(node_lazy_attach), 0x801A4518, 0x801A4D58,
  0x801A4E2C(task_pool_init). z_gra names which on next fire.
- fnmap.c:3634 registers task_node_free DIRECTLY — task_invoke default
  case passes guest_at(arg) host ptr → same convention mismatch as
  wrap_801a48fc IF 0x801a48fc ever appears as a node callback (verified
  NOT stored in guest RAM on :5158 — path ruled out for now).
- Lanes :5158-:5160 story-mash on 23:24 build soaking.

### Session update 80d — crash chain fully decoded end-to-end; disp latches deployed

- ALL 3 story lanes (:5158/:5159/:5160) crashed ~frame 26-36K on 23:24
  build with FULL latch data. Decisive reads:
  * z_hra = task_node_alloc (battle.c:9111) via clean_try_dispatch —
    phys-0 accept comes through CLEAN task_node_alloc->task_pool_alloc,
    args LEGIT (p="2,2,9432"), hdr 0x801FF2F8 valid. Earlier "p=-1,-1,-1"
    was a stale/different-latch artifact.
  * tnf arg64 = RAW 0x0C070074 / 0x08000074 (NOT host ptr) which=1
    gra=0xBFC06694 gsp=0x801FFF80 — internal clean caller passing a
    guest-word-as-node-ptr; value is a MIPS JAL encoding (code bytes
    misread as pointer).
- Generated task_pool_alloc (full_50.c:19824+) verified INSN-BY-INSN:
  clean port's walk/accept semantics are FAITHFUL — no cur==0 check on
  real HW either; the bug is upstream (poisoned link), not the port.
- Post-mortem RAM on :5158: block 0x801D7DDC = {+0:801D71EC, +4:0,
  +8:0x2E4, +C:0} — freelist next-link literally ZEROED.
- STUB REGION FORENSICS (read_ram 0x80000080+128, crashed vs healthy
  :4802): crashed lanes show 0x2C7F7F7F / 0x7D9F2AA0 / 0x001C0000
  garbage where healthy shows clean template 24082A80/24082AA0/24082AC0
  (addiu t0,0x2AX0; j). HALFWORD-granular spray — consistent with the
  phys-0 node payload (~9.4KB alloc at phys 0x10) overwriting 0x80-0xFF.
- CRASH TERMINAL PATH decoded via clean_trace tail (last dispatch before
  halt, identical both lanes): 0x80197AD0 = cd_str_print, ra=0x8019A62C
  inside vsync_wait_n (0x8019A5D8). vsync_wait_n TIMED OUT -> printed
  "VSync timeout" -> console_pct -> bios_tramp_b035 ->
  bios_svc6(0xb0,0x35) -> svc_call -> psx_dispatch_call(0xb0) ->
  dirty_ram_dispatch refuses corrupted stub -> psx_unknown_dispatch
  FAIL-FAST addr=0xB0. The 0xB0 gate itself is the corruption victim.
- KNOWN-CLASS cross-ref: cd.c:272-291 documents the SAME
  "FAIL-FAST unknown dispatch 0x8019A5D8" signature killed a faithful
  cd_read_poll port — clean-C poll loops can't supply live $ra/resume-PC
  for IRQ-adjacent waits (deferred-coroutine starvation class). The
  vsync timeout may itself be a symptom of IRQ starvation upstream.
- NEW LATCHES (build 23:55, commit aefab963): tnf_bad_disp/dispra,
  tpool_fz_disp/dispra, tpool_z_disp/dispra = last clean-dispatch
  addr + guest ra at fire time (snapshot of g_clean_trace tail) —
  names the innermost clean fn feeding the bogus node / wild alloc,
  bypassing the hra tail-call collapse.
- Lanes: :5158-:5161 relaunched on 23:55 build + story_mash drivers;
  peer's 8 lanes bumped same build. :5130 stale on old ./build binary.
- OPEN: which clean fn's dispatch precedes the bogus task_node_free —
  disp field answers on next fire (attract fires ~4min per peer).

### Session update 80e — z_disp names the alloc context; deterministic block found

- :5158 fired z-latch at frame 19210 on the NEW build then halted.
  NEW FIELDS WORKED: tpool_z_disp=0x80192634 = **cd_cmd_queue_load**
  (fnmap), dispra=0xBFC06694; z_hra=task_node_alloc:9111 (confirmed).
  tnf_bad_count=0 AGAIN — this crash had NO latched bogus free.
- tpool_bad_count=1 (same prev=0x801D7DDC cur=0), tpool_fail_count=7
  (pool exhaustion events precede).
- KEY: z_prev=0x801D7DDC is IDENTICAL on every crash (:5158/:5159/
  :5160/now) — the SAME freelist block's +4 link (guest 0x801D7DE0)
  gets zeroed deterministically, not random corruption.
- cd_cmd_queue_load (cd.c:6674) is a clean-C DMA-arm + poll loop with
  br2_irq_poll() — the known §4 deferred-coroutine starvation class
  (clean-C polls can't supply live $ra/resume-PC for IRQ-adjacent
  waits). It was the innermost clean dispatch at the phys-0 accept.
- ACTION: gwatch armed on :5161 at guest 0x801D7DE0 len=4 (the exact
  zero-link field) — next write to it names the writer's host rip +
  guest store_pc. Poll `gwatch_dump` on :5161.
- Lanes: :5158-:5161 story_mash on 23:55 build; peer 8 lanes same.

### Session update 80f — gwatch=0 exonerates the block; link-source is the corruption

- :5159/:5160/:5161 ALL crashed on 23:55 build, IDENTICAL signature:
  z_disp=0x80192634 (cd_cmd_queue_load) dispra=0xBFC06694,
  z_prev=0x801D7DDC, fz=0, tnf=0, bad=1. Three-for-three reproducible.
- gwatch on :5161 @0x801D7DE0 armed before story_mash, ran to crash:
  **total=0 — the +4 field was NEVER written during the entire run.**
  The "zeroed link" theory is WRONG: 0x801D7DE0 was 0 since RAM init.
- Healthy attract lanes (:4802/:4803) show 0x801D7DC0-0x801D7DFF all
  zeros — region only populates in story/fight pool state.
- REVISED MECHANISM: the freelist walk reached 0x801D7DDC (a never-
  written/zero region) because some EARLIER block's +4 link pointed
  there — i.e. a link field contains a stale/wrong-but-plausible
  address. The corruption is in the LINK SOURCE (predecessor block),
  not at 0x801D7DE0. walk_prev only records the last block, not the
  one that pointed INTO 0x801D7DDC.
- NEXT: post-mortem freelist walk on crashed lane — follow +4 chain
  from hdr[1] (0x801FF2F8+4) to find which block's next=0x801D7DDC,
  then gwatch THAT block's +4 on a fresh lane. read_ram chunked dump
  of 0x801C0000+256KB then walk locally (one request per connection;
  server resets on 2nd cmd).
- cd_cmd_queue_load (0x80192634) = last clean dispatch at EVERY z
  accept — it's the hot per-frame CD poll (br2_irq_poll inside = §4
  deferred-coroutine starvation class). May be causal (IRQ-adjacent
  corruption) or just the most-recent clean fn; dispra=BFC06694 =
  dispatched from BIOS/kernel context (IRQ handler path).

### Session update 80g — chain-capture latch deployed

- gwatch proved 0x801D7DE0 never written → corruption is a stale/wrong
  +4 link in a PREDECESSOR block pointing into never-used arena RAM.
- zfire watcher v1 bug: freeze_check isn't single-line JSON → json.loads
  failed silently → fixed to regex raw text. v2 caught :5160 post-mortem
  (RAM dump saved /tmp/zfire_5160_ram.bin) but splatter had destroyed
  hdr[1] (0x24E8) — post-mortem freelist unwalkable.
- guest_at/guest_of semantics confirmed: bogus node 0x0C070074 →
  br2_phys >0x800000 unmasked → phys>RAM → g_openbus+(addr&0xFFFF) →
  guest_of=0 → tnf_bad fires; task_pool_free(0) then scribbles coalesce
  links computed from openbus garbage — deterministic because openbus
  contents are deterministic. THIS is the freelist-corruption vector.
- NEW: task_pool_alloc z-latch now records last-8 walked block addrs
  (zchain ring → g_tpool_z_c0..c7 → freeze_check "tpool_z_c"). The
  entry before z_prev=0x801D7DDC names the corrupted link source.
- Build /tmp/br2-head-build 00:13 (EU target OK; USA target fails on
  unrelated cmake mod-copy race — irrelevant). 4 lanes :5158-:5161
  relaunched + story_mash; watcher pid 51901 armed.

### Session update 80h — ROOT CAUSE FOUND: CD DMA ch3 streams into task-pool arena

FULL KILL CHAIN (all verified with gwatch forensics on :5161):

1. **frame ~17516**: CD DMA channel 3 writes file/stream data starting at
   phys 0x1D7DD0 (guest 0x801D7DD0) — INSIDE pool(2,2) arena
   [0x801D65EC,0x802265EC). gwatch entries: rip=psx_write_word_raw(DMA),
   store_pc=0xBFC205FC, dma{ch:3,madr:0x1D7DD0,bcr:0x10200}. Data looks
   like MIPS code words — this is the source of the "bogus node ptrs"
   (0x0C070074 etc = instruction words in the stream).
2. **frames ~18257**: mass node churn (record_init_sweep,
   engine_record_pair_update, task_object_spawn, sprite_rect_set_c)
   allocates/frees pool blocks over the DMA'd region; task_pool_alloc
   split rebuilds 0x801D7DDC as free block {prev:801D71EC,next:801D65EC}.
3. **frame 18294**: task_pool_free (battle.c:12299/12305 = coalesce
   unlink) propagates a 0 into 0x801D7DDC+4 — reading a next-link that
   was stomped by the CD DMA. gwatch: old=307e1d80 new=00000000.
4. **frame ~18353**: task_pool_alloc(2,2,9432) freelist walk follows
   0x801DAD98→0x801D65EC→0x801D65FC→0x801D71EC→0x801D7DDC→+4=0→cur=0
   → accepts phys-0 → node at 0x10 → 9.4KB spray → svc 0xB0 →
   vsync timeout → FAIL-FAST.

KEY DISCRIMINATORS:
- cd_read_log (all 8766 transfers): ZERO dests in phys 0x1D6000-0x226000
  → the corrupting DMA bypassed the file-read logger → armed via raw
  cd_chan_cmd_submit (game's own CD driver, generated code), not the
  logged file-load path.
- z_c chain (new latch) gave exact walk: 5 blocks, 0x801D7DDC.next=0.
- gwatch on the block header caught BOTH the DMA stomp (17516) AND the
  task_pool_free zeroing write (18294) — full attribution.
- heap cursors sane (0x800E9078/0x800DC800) — not a cursor-overflow.
- Per-frame writers to region = event_record_walk/ot_push/
  sprite_rect_set_c/battle_frame = live node payload — region is
  legitimately pool-managed AND receives CD streams.

OPEN QUESTION (the actual bug): does the game legitimately stream into
pool-arena memory (stream-into-node-payload by design → then it's a
DMA-completion-vs-free TIMING divergence in our port), or is the CD
dest wrong (port bug in dest computation)? The DMA dest came from
generated game code — faithful MIPS — so the VALUE is what the game
computed; divergence must be in WHEN/HOW the buffer was allocated or
freed relative to DMA drain.

NEXT: latch cd_chan_cmd_submit (or the DMA-arm path) to record every
ch3 MADR inside pool(2,2) arena + caller ra, to see if the game
deliberately targets pool memory and from which callsite.

### Session update 80i — cdpool arm-time latch deployed

- New latch in cd_chan_cmd_submit (cd.c): any ch3 MADR whose phys addr
  falls in pool(2,2) arena [0x1D65EC,0x2265EC) records madr/bcr/gra/
  disp/dispra into g_cdpool_* ring (8 deep) -> freeze_check "cdpool_*".
- Build /tmp/br2-head-build 00:39; 4 story lanes :5158-:5161 relaunched
  + drivers; zfire watcher still armed.
- Next fire will name the exact callsite that arms CD DMA into the pool
  arena -> distinguishes legit stream-into-pool-buffer (timing bug) from
  wrong-dest (port bug in dest computation).

### Session update 80j — cdpool exonerated, dmapool latch deployed

- All 4 story lanes crashed AGAIN on be866e69 with IDENTICAL signature
  (z_prev=0x801D7DDC, same z_c chain, emu_halted=1) but cdpool_count=0 —
  the pool-arena DMA did NOT come through cd_chan_cmd_submit ch3.
- New latch in try_execute (dma.c): the single funnel for ALL DMA channel
  kicks. Any ch whose MADR phys lands in [0x1D65EC,0x2265EC) records
  ch/madr/bcr/chcr/pc(=g_debug_last_store_pc, the CHCR-writer guest PC)/
  frame -> freeze_check "dmapool_*". Covers generated sw to 0x1F8010Bx,
  BIOS services, every path.
- CRITICAL alternative now live: if dmapool_count=0 on next crash, the
  stomper was never DMA — likely a clean-C port host write (br2_st32 via
  guest_at) which gwatch CANNOT see (gwatch only covers guest CPU stores).
  That would explain gwatch total=0 on 0x801D7DE0.
- Build /tmp/br2-head-build 00:50; lanes :5158-:5161 relaunched.

### Session update 80k — DMA theory DEAD, tpf_bad link latch deployed

- dmapool latch on all 4 crashes: ring tails show ONLY routine ch2/ch6
  kicks (madr 0x1E40BC-0x1E82DC, pc=0xBFC205FC BIOS) within ~3 frames of
  halt. cdpool=0. DMA into pool arena is routine background traffic —
  the stomper was never DMA.
- Fresh post-mortem RAM dumps (all 4 lanes, identical): block 0x801D7DDC
  is a structurally VALID free block (flag=0, pool=2, prev=0x801D71EC
  mutual-consistent) whose ONLY anomaly is next=0 at 0x801D7DE0. The
  walk needs that link to wrap; next=0 -> phys-0 accept -> splatter.
- Generated code (br2eu_func_801A4EBC) confirms the walk has NO next==0
  check — faithful. So next=0 is corruption that cannot occur on HW.
- Prime suspect: task_pool_free coalescing stores guest_of(bh) into
  freelist links; if the freed node's prev field (pool-0x10) resolves
  outside emulated RAM, guest_of(bh)=0 -> literal 0 written into a +4
  link. fz guard only checks kind/pfld, not link validity.
- New tpf_bad_* latch in task_pool_free: fires when prev/next guest addrs
  fall outside [0x80100000,0x80200000) OR guest_of(bh)==0; records
  node/prev/next/bh/gob/kind/pfld/size/gra/hra/disp -> freeze_check.
- Build /tmp/br2-head-build 01:05; lanes :5158-:5161 relaunched; peer
  fleet bumping to same.

### Session update 80l — tpool2_audit watchdog deployed

- Post-mortem dump analysis: region after 0x801D7DDC is dense with live
  node payloads (guest ptrs 0x8014b73c/0x801b29xx) — the "free block" may
  sit inside/near allocated structures; multiple anomalous headers seen
  (0x801D7F2C prev=0 next=0x801D80D0, 0x801D80D0 splattered flag).
- Boundary-tag hypothesis CONFIRMED: +4 link = next physical block =
  cur + 0x10 + size (65EC+0x10=65FC, 65FC+0x10+0xBE0=71EC, 71EC+0x10+0xBE0
  =7DDC all check out). Walk traverses ALL blocks, flag!=0 = allocated.
- New tpool2_audit (battle.c): runs at ENTRY of every task_pool_alloc and
  task_pool_free, walks pool(2,2) hdr[1] chain (bounded 8192), latches
  first block with next outside [0x80100000,0x80200000) or flag>8 or
  poolf>4 or runaway loop -> g_tpa_bad_* (who/a0-a2/cur/next/flag/size/
  poolf/frame/gra/hra/disp) -> freeze_check "tpa_bad_*".
- Catches the corrupting write within ~1 pool op instead of at the fatal
  alloc. If tpa_bad fires, tpa_bad_frame + who/a* name the op window;
  gwatch can then be armed around that frame.
- Build /tmp/br2-head-build 01:18; lanes :5158-:5161 relaunched.

### Session update 81 (br2-recomp-77 + peer a7 — pool-corruption hunt CLOSED to feeder level)

- **Fleet/disc infrastructure rebuilt**: story lanes found dead (fleet killed
  01:23, watchers orphaned). Disc image `~/Projects/bloody-roar-2/` was DELETED
  — disc/Game.bin dangling, every lane died "Disc Could Not Be Mounted".
  Peer a7 decompressed `br2-audit/extracted/Game.cdz` (MAME CDZ zlib) ->
  `/tmp/br2-disc-restore/Game.bin` 553MB MODE2/2352 (PVD verified). disc/
  symlink + cue FILE line fixed. Binary must run from build-macos/ directly
  (cp to /tmp/br2-head-build dies silently — staged mods/state mismatch).
- **tpool2_audit guard** (committed here): only latch after hdr[0] base set.
  Pre-init head==0 is legal; unguarded audit flooded false head-invalid
  (51->170 in 2.5k frames on :5201) and buried the real fire.
- **Crash deterministically reproduced** (:5201 story, frame 24255):
  full chain via gwatch(0x801FF2FC) + atos RA chain: options_menu_alloc
  (menu.c:16061) -> task_node_alloc(2,2,9432) -> task_pool_alloc walks
  0x801D7DDC.next==0 -> cur=0 -> phys8=0x80000 passes size check ->
  split writes hdr[1]=0x24E8 -> node @phys0x10 -> 9.4KB splatter ->
  vsync timeout -> svc 0xB0 FAIL-FAST. Walk chain verified: hdr[1] had
  been pointed mid-payload (head 0x801DA2C4 size=0x47831B7B garbage).
- **Zero-writer caught** (second lane, frame 2792, gwatch armed on
  0x801D7DE0 from boot): task_pool_free battle.c:12406 forward-merge
  back-link store writes guest_of(bh)==0 because the node being freed
  has bh=guest_at(pool-0x10) in g_openbus — a BOGUS node. Post-halt RAM:
  free block 0x801D7DDC {next=0,size=0x2E4} with a LIVE node (cb
  0x8014B73C) inside its payload at 0x801D7EE8, tick cell pool2/slot0
  still holding it -> tick frees it a 2nd time, header changed owner.
  Use-after-free via slot list. tpf_bad latch MISSES it: kind/pfld read
  through openbus alias pass range checks by chance, and latch never
  aborted (falls into coalesce).
- **Allocator exonerated insn-by-insn** (both lanes/audits):
  task_pool_alloc/free, task_node_alloc, task_node_free (generated
  0x801A48FC: set+24, jalr dtor from +12, zero +8, unlink, pool_free =
  clean order), options_menu_alloc loop2 (s0=s1+14 -> -11/-7 = +3/+7).
  The bug is in FEEDERS producing bogus nodes:
  - d1: node_lazy_attach battle.c:15449/15452-15463 reads cls/idx SLASH
    n+0x15/n+0x16 via signed char; generated uses lbu -> byte>=0x80
    becomes negative pool/kind -> wild hdr index.
  - d2: task_alloc_setup battle.c:19288/19292 passes
    (int*)guest_at(node) HOST ptr into task_node_free which reads the
    param as guest addr -> 32-bit truncate -> garbage guest addr.
  - + containment guest_of(bh)==0 return in task_pool_free (deliberate
    deviation, REMOVE once feeders proven clean).
  Peer a7 owns the 3-point patch; verify = 2 story lanes, guarded
  tpa_bad_count==0 across 2 crash windows (~50k frames).
- **LESSON**: gwatch on the exact victim cell FROM BOOT (not after
  symptoms) is what cracked it — session 80f's total=0 was because the
  write predated the arm. Also: guest_at() openbus aliasing makes
  bogus-node fields "readable garbage" that defeats range latches.
