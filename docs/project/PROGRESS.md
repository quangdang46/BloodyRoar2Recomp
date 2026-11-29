# Progress snapshot — br2-recomp

Live state as of session 30 (master ~75 commits ahead of mine/master,
unpushed). `AGENTS.md` session updates are the authoritative changelog;
this is the one-page dashboard.

## Done

- Faithful runtime: boot → attract → versus combat headless-verified
  (frame counters advancing past 200k, no wedges since session 21).
- Generated-oracle coverage: every dispatch addr routes clean-first;
  `br2_call_generated` call sites = 0 in game/*.c (session 17).
- Readability: all Ghidra identifiers (`local_*`, `in_*`, `undefined*`,
  `byte`/`ushort`/`uint` typedefs) eliminated across game/*.c.
- Hygiene: uninit-local sweep complete (0 warnings); strict
  -Wtautological/-Wtype-limits clean; goto-fold pass removed ~2900
  no-op gotos from cps transliterations.
- ABI audits (3 rounds, subagent-driven): 16 real bugs fixed —
  host-ptr/guest-addr confusions, dropped args/returns, dead-param
  signatures, frame alloc/free imbalance.
- cpst_ unmask sweep started: rotmat family (8 entries, 62 rows)
  now dispatches clean (`ad893e5c`); leaf-safe criterion established.
- Prototype tightening: ~49 extern decls carry real signatures;
  4 deliberate `()` decls documented.

## In progress / remaining

- Per-function hand ports of cps_/cpst_ bodies — the true frontier.
  Structuring proven dead (every block is a pinned `_cont` resume
  target); work = whole-function reconstruction across piece
  boundaries, prioritized by call frequency and size.
  **Unnamed-cluster campaign COMPLETE (session 30)**: all four
  candidates resolved — cps_801587c0 → hud_gauge_frame_emit,
  cps_80161630 → ret_zero_e promoted via addr-encoded adapter,
  cps_80126234 → guest_main wired, prim_xform3_task_run confirmed
  legitimately CPS. Remaining = large named coroutine state
  machines (cps_8012fce0 355a, cps_8015d69c 332a,
  battle_flow_state_machine_alt 223a, cpst_8019dad0 222a,
  cps_8015b190 175a, hit_react_apply_cps 159a,
  player_name_entry_alt 151a, fighter_script_fsm_cps 146a,
  memcard_dialog_cps 145a — 1413 symbols / 9197 rows total).
- Coroutine/IRQ-resume functions (cd_* state machines,
  scene_node_walk, printf/sprintf cores, menu_stepper_sm,
  impact_fx_update self-delegate) legitimately keep CPS bodies —
  document or restructure per-function, not mechanically.
- Phase 5+ from ROADMAP: native engine abstraction, clean-source
  macOS build, validation/release.

## Verification commands

- Build: `cmake --build build -j8`
- Headless: `PSX_FN_FILTER="0x80010000:0x80200000" ./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 - Bringer of the New Age (Europe).cue" --debug-port P --headless --game game_1pad.toml`
- Drive: `python3 tools/versus_fight_mash.py P`; poll `{"cmd":"frame_fingerprint"}` on P.

## Session 2026-11-29 (noon-deadline push) — SHIP STATE

- tree_map regen: **100.0% clean-port units** (3032 done / 0 todo). Zero
  `br2_call_generated` call sites remain (de/df lanes ported final 22
  delegate-thunk pieces; p07 9× + p01/gpu_d01/w2_e06 13×).
- **f3117 boot wedge FIXED**: deterministic `ADEL 0x20000035 PC=0xBFC06694`
  context tear root-caused to clean-CPS body `cpst_8019a00c` (cd_cmd_sequence,
  nested CPS chain under IRQ-off critical section). Retired its 8 clean_cps.map
  rows → generated-authoritative (dc25a152). Verified: boot past f3117,
  :20340 soak f36k+ clean, arcade FIGHT entry, **VERSUS FIGHT VERIFIED**
  (:20342, FIGHT gs=8 ph=8 frames advancing).
- a00c faithful-fix hunt (post-noon backlog): barrier/defer patch
  INSUFFICIENT (still wedged); `PSX_CPS_COST_MUL=0` probe wedged
  IDENTICALLY → flat-cost double-charge EXONERATED. Remaining suspects:
  psx_cyc_step arg drift / icache-slice semantics / CPS continuation-port
  resume mechanics. See proof/devin_dg_f3117_analysis.md +
  proof/devin_dj_cpst_risk_audit.md (62 timing-faithful CPS bodies share
  the e->cost + per-insn psx_cyc_* double-charge shape — audit for
  IRQ-adjacent timing).
- Packaged release verified end-to-end: `release-macos/BloodyRoar2Recomp-
  vdev-macos-arm64.zip`, staged app boots past wedge headless :20410.
  arm64-only; user supplies own disc (game.toml auto-resolves disc+BIOS).
- Soak fleet running :20401-3 + witness :20340/:20342 at time of writing.

## f3117 faithful-fix forensics (post-noon backlog, agent/devin-di @2da93942)

Exonerated by runtime probes: flat e->cost (MUL=1 global), per-row cost=0,
body barrier/defer hand-patch, dispatch-level PSX_CPS_DEFER wrap on all CPS
entries, dispatch-entry IRQ check, call_bail unwind (identical counters both
worlds), IRQ delivery timing (irqctx_ring f3000-3117 histograms+cycles match
within ~4-6). Body is insn-for-insn identical to generated. Conclusion:
guest-STATE divergence — a00c chain leaves a GPR/stack slot wrong
(s0=0x20000001 → +0x34 = 0x20000035 AdEL in BIOS RestoreContext). Lead:
flag-0 clean callees nesting game_jal/call_guest losing callee-saved regs,
or CPS continuation re-entry skipping a restore. See
proof/devin_dj_a00c_forensics.md (experiment branch).

## f3117 fault chain (de403efc, agent/devin-di)

Nailed the fatal path: IRQ at epc=0x8019A648 inside clean CPS body
(cd.c vsync-wait re-poll) → kernel ctx-switch → `OpenBIOS_func_1FC06634`
(LoadContext) executes `lw ra,52(s0)` with s0=a0=ctx=**0x20000001** → AdEL
0x20000035. Both BIOS callers pass FIXED ctx pointers (0x8548 via s0,
0x8DA8 via a0→v1), and psx_syscall cases 1/2 (EnterCritical/ExitCritical)
verified NOT to clobber gpr[3]/gpr[16]. Remaining mechanism: IRQ/exception
restore inside the BIOS ctx-switch window writes a wrong GPR (a0/v1/s0) —
i.e. saved_gpr vs live-gpr divergence in the guest-committed RFE path
(same family p17's traps.c instrumentation targets). Frozen dump:
agent-devin-de/psx_freeze_dump_psx-runtime_1795921694_0.json.

## cond_* readability sweep COMPLETE (session cont., master dae852e9+)

- ~2000 mechanical `cond_*` branch-latch temporaries renamed to semantic
  identifiers across ~30 game/*.c files (4 parallel agents, each
  token-sequence verified identifier-only vs HEAD). Zero `cond_` latch
  temporaries remain; residual grep hits are legit fn names
  (scriptop_ret_cond_*, op_gp_cond_*, chk_cond_name).
- recon_8019.c final clusters converted: cd_mc_state_machine_cps,
  cd_file_rec_lookup, cd_init_session, cd_read_setup_cps, cd_cmd_issue_cps,
  cd_response_process_cps, cd_chan_cmd_pump_cps, cd_read_step_cb_cps,
  cd_result_wait_{a,b}_cps, cd_read_poll_cps → enum-state resume idiom.
- Build green (`psx-runtime-us`); tree_map regen 100% / 768 CPS rows
  (resume rows of legitimately-CPS coroutine bodies, not unported fns).
- a00c rows stay RETIRED (wedge-safe). Coordinator testing bb_defer
  wrapper fix (g_psx_cyc_bb_defer++/-- around clean CPS calls) as the
  faithful re-enable path — mechanism: raw psx_cyc_step services device/
  IRQ deadlines mid-block vs generated's batched-to-flush semantics.

## f3117 RESIDUAL DIVERGENCE CLOSED (b947b584 + d48fd353)

- Root cause of the post-retirement wedge: clean CPS bodies called
  `psx_cyc_step` unwrapped, so charges crossing `psx_next_service_cycle`
  serviced device/IRQ deadlines MID-BLOCK. Generated `br2eu_func_*` twins
  batch all per-insn charges via `psx_cyc_bb_defer_begin/cleanup` and only
  flush before `psx_check_interrupts_at` — IRQ take-points shifted inside
  the piece, opening the IRQ-vs-jr-ra race that parked
  `{s0=0x20000001, ra=0xBFC06694}` (cd_cmd_sequence's own a0/a1 args).
- Fix: `gen_clean_table.py` dispatch template brackets `e->fn(cpu)` with
  `psx_cyc_bb_defer_begin()/end()` for CLEAN_ENT_CPS entries; regen'd
  `src/clean_table.c` (2618 wrappers). `psx_check_interrupts_at` inside
  bodies still flushes on entry — semantics now match generated exactly.
- Verified live: `:20861` with all 8 `cpst_8019a00c` rows RE-ENABLED ran
  past f3117 to f36k+ zero fatals (~11x the wedge frame). Rows stay LIVE.
- Combined with drive-contract fix (076224c3) + cost=0 self-charge fix
  (ea03905f), the full a00c chain now runs clean — no generated fallback
  needed for cd_cmd_sequence.

## GENERATED_ONLY veto LIFTED (f4c01a89) — clean table now covers all fnmap addrs

- All 24 symbols retired by devin-aj's band audit re-instrumented to the
  full timing contract (per-insn psx_cyc_step/psx_cyc_load_*/psx_slice_block/
  psx_icache_fetch + psx_check_interrupts_at at every guest block boundary),
  regenerated via `game/gen_cps_clean.py --timing` or hand-matched to
  generated twins. IRQ-yield counts verified == generated per function.
- 129 clean_cps.map rows restored (144 retired − 15 cd_kobj_* already live
  via cpst_ bodies in cd_irq_probe.c). Zero addr→multi-symbol dups.
- All 20 GENERATED_ONLY addrs removed; set left empty for future vetoes.
- `src/clean_table.c`: **2746 wrappers, 1 skipped** (self-delegate only) —
  generated fallback now covers ZERO fnmap addresses; generated/ is no
  longer dispatch-required for any mapped function.
- Verification: build green; per-function static audits in
  proof/devin_gpu_band_rows.md / devin_gpu_dma_math_rows.md /
  devin_cd_kobj_rows.md. Runtime soak pending — host starvation killed
  two verification instances pre-wedge; peers running equivalent builds.

## f3117 ROOT CAUSE CLOSED + ZERO-FALLBACK GAMEPLAY (ca7a5f78, 21a4f543, 15de8af6)

- **Root cause**: `guest_start` skipped `_start`'s gp-init (`lui $gp,0x801C /
  addiu -4388` = 0x801BEEDC at 0x801261F8). gpr[28] stayed 0 all run; first
  gp-relative consumer (task_slot_fns_run's `0x20(gp)` ctx lookup at attract
  f3117) read lowmem phys → wild fn chain (1×18, 0x801FF3E0, 0xA) + lowmem
  scribble. Clean ports survived 3117 frames on absolute guest_at().
- **Proof**: gp_call_ring (per-call gp/sp) + gp_trans_ring (per-stack-page
  gp-change detector) — trans total=1 all run = gp constant-0, never a
  ctx-restore flip. Four prior A/B fix classes exonerated.
- **Fix**: guest_start sets `c_->gpr[28]=0x801BEEDC`. Verified: wedge gone,
  lldb run to f16697, gp_trans=0 post-fix.
- **a00c re-enable**: cpst_8019a00c rows restored (15de8af6) — the retirement
  blamed this port for f3117; A/B'd EXONERATED for the PC=0 flake too.
- **Zero-fallback verification**: fb_audit drove attract→title→mode-menu→
  arcade-fight-entry→sustain→post-fight with gen_fallback_full=0 at every
  phase. First real fallback census: ~6 generated-only fns in gameplay —
  0x8014AAE0 sprite_record_tick (fight entry), 0x801AE7F8/0x801AF97C/
  0x801AF9B0 (attract-exit ×306 burst), 0x80135740 (×2 rare).
- **PC=0 flake (OPEN, peer's ctx layer)**: nondeterministic "execution
  completed PC=0" exits (~50% of runs, random points: boot/fight/nav).
  PSX_EXIT_HALT=1 caught it live on :4483 — wild_tcb_ring shows thread
  switches delivering the main thread's SPAWN-state ctx (entry=guest_start,
  ra=0) → _start re-executes → runs off end. tcb=0x8FE0 lowmem kernel TCB.
  sp=0x801FFE88 identical across all deaths. Dump: /tmp/dump4483.json.
- Boot flake is scheduler-independent (HLE vs fiber both ~50%).
