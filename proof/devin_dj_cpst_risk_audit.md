# devin-dj — CLEAN_ENT_CPS (flag-1) cycle-accounting risk audit

Read-only static audit of every flag-1 dispatch entry in
`src/clean_table.c` on master @ b5290f77. No code changed.

Context: `proof/devin_dg_f3117_analysis.md` established the f3117 wedge
mechanism — `clean_try_dispatch` unconditionally charges flat `e->cost`
(`psx_advance_cycles`, src/clean_table.c:10910-10916) on top of whatever
the body self-accounts. `--timing` CPS bodies keep per-instruction
`psx_cyc_*` charges → **double-charge**; charge-stripped bodies rely on
the flat charge as their *only* accounting → flat-estimate exposure.
`cpst_8019a00c` was retired to generated (dc25a152); this audit covers
the remaining flag-1 population.

## Population

- **915 flag-1 entries** = 768 `clean_cps.map` rows + 147
  `CPS_CONTINUATION_PORTS` addrs (verified: flag1 set == map ∪ ports,
  no overlap, no extras).
- **208 unique implementing bodies** across game/*.c.

## Classification (per body)

| class | definition | syms | entries | charge model |
|---|---|---|---|---|
| **A — --timing faithful** | body retains per-insn `psx_cyc_step`/`psx_cyc_load_*`/`psx_cyc_store`/`psx_icache_fetch`/`psx_check_interrupts_at` | 62 | **769** | flat `e->cost` **+** per-insn → **DOUBLE-CHARGE** |
| **B — stripped transliteration** | enum-state-machine CPS body (`_state_of`/`switch(st)`/`block_*` comments) with all `psx_cyc_*` dropped | 43 | 43 | flat `e->cost` only → estimate exposure |
| **C — hand port** | hand-written CPS/atomic/goto/`cd_jal`/`call_guest` bodies, piece ports, and plain clean fn ports flagged-1 incidentally | 103 | 103 | flat `e->cost` only → estimate exposure |

Class-C sub-breakdown: 58 gfx/w2/gpu_d01 piece ports (p01/p03/p05/p06/
p07, w2_e06, gfx_gpu_d01 — the df/de/dh lanes), 20 CPS-ish hand ports
(e.g. `cd_response_pump`, `cd_irq_init_seq` — devin-ap atomic ports),
25 plain clean function ports (scriptop_*, memcard_*, hitbox_*,
battle_*) that carry flag-1 but never yield — flat cost is their whole
accounting, same exposure class as B.

### Cost semantics (verified in gen_clean_table.py:124-141, clean_table.c:10898-10916)

- `e->cost = clean_cost(addr)` = whole-function insn+mem estimate decoded
  from EXE text; continuation addrs miss `fn_size` → **cost=8**.
- Result: multi-addr CPS clusters pay `whole_fn_cost` once at the entry
  addr + `8` per continuation dispatch. For class A that is *on top of*
  real per-insn cycles; for B/C it is the only charge.
- IRQ-interrupted dispatches longjmp out of `e->fn` **before** the
  postlude → flat cost skipped. Class A keeps per-insn charges (≈correct);
  class B/C pieces that ran partially charge **zero** → under-charge
  bursts concentrated exactly on IRQ-heavy paths.

## Hotness cross-reference

IRQ-context bodies (run inside exception dispatch — highest risk):
`cd_intc_dispatch` is the kernel INTC dispatcher itself (INTC cause →
11 handlers @0x801bcd1c, cd.c:10637-10680); `cd_cb7_run` is an INTC
handler (CD DMA-done, tbl8 slot3 → 0x8019AF7C); `cd_response_pump` is
INTC handler[2] (CDROM status, IRQ2 context) and calls
`cd_response_process` in its drain loop.

Per-frame bodies: `vsync_wait_n_b`/`cd_timer_read_b` spin on the VBlank
counter `*0x801bdde0`; `cd_job_poll`/`cd_job_exec` pump the CD job queue
during streaming; the six GPU-emit `*_cps` bodies (recon_8019.c) run on
the render path every 3D frame; the scriptop/hitbox class-C ports run
per-frame during fights.

## Top-risk bodies (ranked: IRQ-context > per-frame > streaming > render > init > cold)

| # | body (sym @ file:line) | addr span | entries | class | cost profile | why it could wedge |
|---|---|---|---|---|---|---|
| 1 | `cd_intc_dispatch` cd.c:10736 | 0x8019A8EC–0x8019AA9C | 20 | A | 158 + 19×8 | THE IRQ dispatcher — every interrupt pays flat+per-insn; drift shifts every subsequent IRQ delivery point |
| 2 | `cd_response_process_cps` recon_8019.c:8582 | 0x80196370–0x801968B8 | 70 | A | 427 + 69×8 | largest cluster; runs inside IRQ2 handler drain loop — double-charge *in IRQ context* |
| 3 | `cd_cb7_run` cd.c:9904 | 0x8019AF7C–0x8019B0D8 | 16 | A | 124 + 15×8 | INTC handler (CD DMA-done) — IRQ-context double-charge on every CD DMA completion |
| 4 | `cd_response_pump` cd.c:1613 | 0x801979F8 | 1 | C | 72 flat | IRQ2 handler itself; flat-only → IRQ-interrupted pieces charge zero; synchronous cd_jal chain diverges from generated CPS yields (dg D1-D4) |
| 5 | `vsync_wait_n_b` cd.c:1021 | 0x8019A5D8 | 1 | A | 46 | per-frame VBlank wait; over-charge makes guest clock race ahead of the counter it polls |
| 6 | `cd_timer_read_b` cd.c:581 | 0x8019A460 | 1 | A | 125 | dg-verified per-block faithful but atomic-rewrite; 19 blocks × flat+per-insn every call |
| 7 | `cd_job_poll` cd.c:8562 | 0x8019E798–0x8019EA84 | 43 | A | 239 + 42×8 | CD job pump polled every frame during streaming |
| 8 | `cd_job_exec` cd.c:7613 | 0x8019EB00–0x8019ED94 | 50 | A | 206 + 49×8 | job executor — same pump path |
| 9 | `cd_mc_state_machine_cps` recon_8019.c:11311 | 0x80199440–0x80199AA4 | 65 | A | 544 + 64×8 | CD main state machine — every CD transaction |
| 10 | `cd_cmd_issue_cps` recon_8019.c:10085 | 0x80196E14–0x801971F8 | 53 | A | 324 + 52×8 | command issue — every CD command |
| 11 | `gpu_prim_pkt_emit_cps` recon_8019.c:12768 | 0x80192714 | 1 | A | 187 | GPU packet emit — per-frame render path |
| 12 | `gpu_texprim_pkt_emit_cps` recon_8019.c:13211 | 0x80191FC8 | 1 | A | 181 | textured-prim emit — per-frame render path |
| 13 | `prim_emit_xform_a` recon_8019.c:2675 | 0x801A8EE0 | 1 | A | 268 | prim transform emit — per-frame |
| 14 | `prim_emit_xform_b` recon_8019.c:3348 | 0x801A91E0 | 1 | A | 302 | prim transform emit — per-frame |
| 15 | `scene_prim_tag_dispatch` recon_8019.c:4084 | 0x801AFB24–0x801AFB28 | 2 | A | 194 + 4 | scene prim dispatch — per-frame |
| 16 | `op_row4_tbl_fetch` recon_8019.c:14373 | 0x801AEB24–0x801AEB40 | 2 | A | 64 + 8 | opcode row4 fetch — render inner loop |
| 17 | `cd_read_step_cb_cps` recon_8019.c:7752 | 0x801985C4–0x80198824 | 39 | A | 194 + 38×8 | read-step callback — every sector during streaming |
| 18 | `cd_result_wait_b_cps` recon_8019.c:6947 | 0x80196B4C–0x80196DE4 | 37 | A | 228 + 36×8 | result wait — blocks on CD IRQ updates |
| 19 | `cd_cmd_rx_state_default` recon_8019.c:15481 | 0x801A2560–0x801A27C0 | 34 | A | 221 + 33×8 | cmd-RX default state — CD response path |
| 20 | `cd_result_wait_a_cps` recon_8019.c:6217 | 0x801968CC–0x80196B1C | 33 | A | 206 + 32×8 | result wait — same class as #18 |
| 21 | `cd_file_rec_lookup` recon_8019.c:14845 | 0x80198190–0x80198404 | 30 | A | 217 + 29×8 | file-record lookup — every file open |
| 22 | `cd_init_session` recon_8019.c:205 | 0x80198AF0–0x80198C7C | 29 | A | 126 + 28×8 | session init — boot/stream start |
| 23 | `cd_read_setup_cps` recon_8019.c:747 | 0x80198C90–0x80198E08 | 25 | A | 134 + 24×8 | read setup — every read stream |
| 24 | `cpst_8018cfdc` cd_irq_probe.c:2368 | 0x8018CFDC–0x8018D130 | 25 | A | 119 + 24×8 | CD file-load/read coroutine pair w/ cpst_8018d150 |
| 25 | `cd_chan_cmd_pump_cps` recon_8019.c:1245 | 0x801A0660–0x801A0780 | 22 | A | 99 + 21×8 | channel command pump — CD channel ops |
| 26 | `cd_chan_slot_set` cd.c:9477 | 0x8019AABC–0x8019ABE4 | 20 | A | 107 + 19×8 | channel slot set — CD channel config |
| 27 | `cd_read_poll_cps` recon_8019.c:13648 | 0x80198E2C–0x80198F10 | 18 | A | 84 + 17×8 | read poll — streaming inner loop |
| 28 | `cpst_801a0c68` cd_irq_probe.c:4679 | 0x801A0C68–0x801A0DAC | 17 | A | 101 + 16×8 | CD channel/init transliteration |
| 29 | `cd_dma_chan_reset` cd.c:7260 | 0x8019B7E0–0x8019B88C | 11 | A | 57 + 10×8 | DMA channel reset — CD DMA setup |
| 30 | `cpst_801a36f0` cd_irq_probe.c:4321 | 0x801A36F0–0x801A382C | 8 | A | 118 + 7×8 | channel-table init (handler-pair install region) |

Also-rans (class A, lower hotness): `cpst_801a1a40` (8), `cpst_8018d150`
(7), `cpst_8019a3f0`/`cpst_8019b308`/`cpst_8019a378` (7/7/6 — the
dg-bisected trio minus retired a00c), `cpst_8019e4c8`/`cpst_8019e55c`
(6), `cd_cps_tail.c` cpst_80199* fragments (~15 entries total),
`cd_ext_init_once_mid`/`cd_seek_step`/`cd_mode_apply_seq_cps` (1 each).

Class B/C exposures worth noting outside the top-30: the fight-script
cluster (`scriptop_wait_atk3_*`, `scriptop_chk_state_bits`,
`chk_mode1_*`, `fsm_script_vm_gate`, `hitbox_xform_*`, `ani_cat_tail_*`)
runs per-frame in battle at flat cost=8 — likely **under-charge** vs the
generated per-insn twin (~15-40 cyc/piece); `cd_irq_init_seq` (IRQ/init,
flat 30) and `memcard_flow_*`/`mode_name_*`/`mc_*` (menu-cold) are
lower risk. The 58 gfx/w2 piece ports (class C) mostly carry cost=8 for
4-8-insn pieces → systematic under-charge on pad/script/gfx resume
paths during gameplay.

## Systematic fix direction (NOT implemented)

Per-class cost policy in `gen_clean_table.py` / `clean_cost` emission:

1. **Class A → cost=0.** Timing-faithful bodies self-account every
   instruction; the flat charge is pure double-count. Emit cost=0 for
   any addr whose wrapper resolves to a body containing `psx_cyc_*`
   charges (a symbol→class table generated alongside fnmap, or a
   `/* CPS_TIMING */` marker convention scanned from game/*.c).
2. **Class B/C → keep flat cost** (it is their only accounting), but the
   flat estimate should be per-*piece* not per-*function*: continuation
   addrs currently default to 8 regardless of piece size. Options:
   decode cost from the piece's own block range (the addrs ARE block
   leaders — `fn_size` could key off block spans, not just function
   starts), or retire stripped transliterations to `--timing` bodies so
   they self-account like class A.
3. The IRQ-interrupted-dispatch asymmetry (flat skipped on longjmp)
   disappears for class A once cost=0; for B/C it argues for
   per-piece flat charges applied inside the body at yield points
   rather than once per dispatch in the postlude.

## Counts recap

- flag-1 entries: **915** (768 map + 147 ports)
- class A (--timing, double-charge): **62 bodies / 769 entries**
- class B (stripped transliteration): **43 bodies / 43 entries**
- class C (hand port / piece / plain): **103 bodies / 103 entries**
- Top risk concentration: IRQ-context trio (cd_intc_dispatch,
  cd_cb7_run, cd_response_process_cps) + IRQ2 handler cd_response_pump
  + per-frame VBlank/job/render bodies — all class A except the pump.
