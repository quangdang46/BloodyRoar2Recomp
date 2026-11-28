# devin — CPS-parents batches 2+3: multi-entry prim emit aliases + CD delegate verdict

Branch `agent/devin-cps-parents`. Scope: residual hot fallback-ring addrs
in the 0x8018 gfx band queued by the orchestrator after the op-helpers
leaf batches.

## Pattern discovered: 5-entry stub families

The 0x8018B/0x8018A "sibling entry" residuals are NOT continuation pcs —
they are alternate ENTRY STUBS of already-ported multi-entry guest fns.
Each stub is 4 instructions: `li t6`, `li t7`, `li t8` (with the t8 li in
the j delay slot), then `j <shared body>`. The shared body is identical
for all entries; only the three constants differ. Mid-body block leaders
(IRQ resume pcs) are separate dispatch rows that must stay
generated-authoritative.

Port shape (gfx.c): body extracted to `static ..._core(void)`; a
`..._entry(t6,t7,t8)` helper sets gpr[14]/[15]/[24] and calls the core;
one thin exported wrapper per guest entry addr carries that stub's
constants. All wrappers are flag-0 (synchronous ports, no cpu->pc
switch). renames.map rows + `gen_fnmap.py` + `gen_clean_table.py`.

### Batch 2 — 0x8018B band (commit 3bf74753)

| guest fn | entries (t6,t7,t8) | clean names |
|---|---|---|
| br2eu_func_8018B380 (NCLIP cull emit, t4 base 24) | B380(24,72,4) B390(20,64,4) B3A0(28,80,8) B3B0(32,88,8) B3C0(40,104,12) | prim_nclip_cull_emit_{48,40,50,58,68} |
| br2eu_func_8018B4B8 (RTPS cull emit, t4 base 32) | B4B8(28,88,4) B4C8(24,80,4) B4D8(36,104,8) B4E8(40,112,8) B4F8(52,136,12) | prim_rtps_cull_emit_{58,50,68,70,88} |

Constants verified insn-by-insn against
`generated/SLES_017.22_full_41.c` (PGXP_ALU li immediates per stub).

### Batch 3 — 0x8018A band (commit 47ec415b)

| guest fn | entries (t6,t7,t8) | clean names |
|---|---|---|
| br2eu_func_8018A59C (persp cull emit, t4 base 24) | A59C(24,72,4) A5AC(20,64,4) A5BC(28,80,8) A5CC(32,88,8) A5DC(40,104,12) | prim_persp_cull_emit_{48,40,50,58,68} |
| br2eu_func_8018A6D4 (persp + RTPS secondary vertex, t4 base 32) | A6D4(28,88,4) A6E4(24,80,4) A6F4(36,104,8) A704(40,112,8) A714(52,136,12) | prim_persp_rtps_cull_emit_{58,50,68,70,88} |

The second family was renamed `prim_persp_cull_emit_58` →
`prim_persp_rtps_cull_emit_*` (head included): both families share the
`prim_persp_cull_emit_<stride>` suffix space and would collide; the RTPS
infix matches the `prim_rtps_cull_emit_*` sibling and its body
(gte_execute 0x180001 RTPS secondary vector).

## Runtime verification

Headless + `--debug-port 19919`, `tools/versus_fight_mash.py 19919`,
FIGHT sustained past frame ~12k. `clean_fallback_stats` ring:

- Batch 2 addrs (B380/390/3A0/3B0/3C0, B4B8/4C8/4D8/4E8/4F8): **0 hits**
  (previously ~50/window on B390/B4C8).
- Batch 3 addrs (A59C/5AC/5BC/5CC/5DC, A6D4/6E4/6F4/704/714): **0 hits**
  (previously ~40/window on the A704 cluster).

## Verdict: 0x8018CFDC/D0CC/D0F4/D150/D180/D198 — delegated, KEEP

These addrs are all dispatch rows of generated fn 2639
(`br2eu_func_8018CFDC`, 24-block CPS coroutine) = the
`cd_file_load_sm` (0x8018CFDC head) / `cd_read_issue` (0x8018D150 piece)
CD read-path state machine. Both clean names are deliberate delegates:

- `cd_file_load_sm` — game/game.c:1925, `br2_call_clean(0x8018cfdc,…)`
  after the dst host-pointer livelock post-mortem.
- `cd_read_issue` — game/cd.c:212, `call_guest4(0x8018d150,…)`.

Neither has a clean_table wrapper row (self-delegate thunks are skipped
by gen_clean_table.py), so EVERY entry/continuation dispatch runs
generated — the ~42/window `clean_fallback_stats` hits are the delegate
contract executing, not an unported gap.

Porting this coroutine clean is the AGENTS.md §4 deferred-IRQ starvation
class: it suspends/resumes across CD command/IRQ completion and its poll
loops need live guest `$ra`/resume-PC + per-block
`psx_check_interrupts_at`. devin-ap's CD-band atomic audit
(proof/devin_ap_cd_band_atomic.md) already ruled the whole read-path
cluster KEEP for exactly this reason (cd_read_step_cb, cd_read_setup,
cd_read_poll, cd_cmd_issue, …). Faithful coverage = whole-coroutine CPS
port preserving the cpu->pc continuation switch — same mechanism as
`cd_irq_init_seq`, but on the load-bearing read path; not attempted here.

The 5 cold CD-band singles (0x8019B024/B88C/B7FC/B7E0/AF7C, ~8/window)
remain inside devin-ap's merged audit scope.
