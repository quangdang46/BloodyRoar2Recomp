# devin-ap — CD-band clean_cps.map atomic-port audit

Branch `agent/devin-ap`, worktree `br2-wt-devin-ap`. Scope: the ~568
`clean_cps.map` rows in guest bands 0x80190000–0x801BFFFF (the CD-band
keep-set). Method: devin-ao atomic-port pattern (commit 892fe303) — drop
the `cpu->pc` continuation switch, convert intra-function edges to plain
gotos, run every jal/jalr synchronously through the file's jal helper
(`cd_jal` in cd.c, `ao_jal` in recon_8019.c) which does
`clean_try_dispatch` + `br2_clean_call_drive` for CPS callees and
`psx_dispatch_call` otherwise, preserving ra/pc/sp. Every
`psx_check_interrupts_at` keeps the SAME resume PC it had in the CPS body
(callee addr before the jal, link addr after return). Each ported cluster
keeps its ENTRY row in clean_cps.map so dispatch still lands flag-1
(`cpu->pc = addr` on entry); continuation rows are deleted — an IRQ that
resumes at an internal addr falls through to generated per-block coverage,
which is exactly what devin-ao proved safe at scale.

## Ported clusters (65 rows retired, entry rows kept)

| cluster | rows before → after | file | why portable |
|---|---|---|---|
| cd_response_pump (0x801979F8) | 12 → 1 | game/cd.c | pump loop; single tail-jal to cd_response_process_cps (kept coroutine) + two jalr handler fn-ptrs; all edges goto/cd_jal |
| vsync_wait_n_cps (0x8019A5D8) | 9 → 1 | game/cd.c | frame-count wait is an irqcheck spin (vblank IRQ serviced inside psx_check_interrupts_at); 3 timeout jals → cd_jal |
| cd_irq_init_seq (0x8019A87C) | 8 → 1 | game/cd.c | straight-line 6-jal chain (cd_intc_dispatch, bios/kobj tramps, cpu_critical_enter/exit); each callee keeps its own dispatch frame via cd_jal |
| cd_timer_read_cps (0x8019A460) | 19 → 1 | game/cd.c | seqlock reads + 2 jal vsync_wait_n_cps; A56C sign-flip poll is an irqcheck spin on the HW counter |
| cd_seek_complete_poll_cps (0x8019D500) | 12 → 1 | game/recon_8019.c | 2 jal cd_seek_state_machine; branch/poll edges all goto |
| cd_mode_apply_seq_cps (0x8019E330) | 11 → 1 | game/recon_8019.c | 7-jal chain incl. BIOS/kobj callees — §4 boundary preserved because ao_jal still dispatches each callee through clean_try_dispatch/psx_dispatch_call (they keep their own CPS/generated frames); this body itself sequences no BIOS calls inside a reconstructed frame |

## Kept clusters (documented, load-bearing coroutines)

Per AGENTS.md §4 and prior devin-al/am rulings — these suspend/resume
across IRQ/deferral boundaries and collapsing them starves pending CD
commands (deferred-IRQ starvation). Their `cpu->pc` continuation switch IS
the live-resume mechanism; no atomic port attempted.

- **cd_response_process_cps** (70 rows, 0x80196370): the response state
  machine itself — already proven to wedge attract/boot at ~frame 15k when
  clean-ported (see cd.c comment at cd_response_process delegate). Its
  callees (cd_chan_full_init → cd_intc_dispatch) need generated CPS
  live-resume-PCs. KEEP.
- **cd_mc_state_machine_cps** (65): CD main state machine; mode/session
  transitions yield across command/IRQ completion. KEEP.
- **cd_result_wait_a_cps / cd_result_wait_b_cps** (33+37): result-wait
  coroutines — unbounded waits on IRQ-produced result flags. KEEP.
- **cd_cmd_issue_cps** (53): command-issue coroutine chaining into
  response/result machinery. KEEP.
- **cd_read_step_cb_cps** (39), **cd_read_setup_cps** (25),
  **cd_read_poll_cps** (18): read-path coroutines; read_poll is a named
  keep in the mission brief (cross-frame poll). KEEP.
- **cd_chan_cmd_pump_cps** (22), **cd_chan_slot_set** (20),
  **cd_intc_dispatch** (20): channel/INTC machinery — IRQ-context and
  deferred-work dispatch; prior audits ruled load-bearing. KEEP.
- **cpst_8019b308** (1): only CPS coverage of cd_ext_init_once — the clean
  port already delegates whole-body via call_guest4 because
  OpenEvent/EnableEvent via bios_tramp needs the generated CPS frame.
  KEEP (single row, entry-only by design).
- **cpst_8019d508** (1): cd_seek_step delegates to generated 0x8019d508
  for the TestEvent IRQ-poll spin; row is the recursion-guard entry.
  KEEP.
- **cpst_80198190** (30), **cpst_801a2560** (34): live in
  game/cd_irq_probe.c, a generator-owned file ("Do NOT hand-edit bodies;
  fix gen_cps_clean.py and regenerate"). cpst_80198190 is a file-table
  lookup helper that jals into cd_file_load_sync/cd_file_open — heavy §4
  delegated coroutines; even though the transform would be mechanically
  safe, conversion belongs in gen_cps_clean.py, not a hand edit of a
  generated body. KEEP pending generator support; audited, not load-
  bearing-coroutine but generator-boundary-blocked.

## Verification

- `python3 game/gen_clean_table.py` → 2343 wrappers, 57 skipped.
- `cmake --build build -j8` → clean (RelWithDebInfo).
- Runtime: headless + `--debug-port 19922`, `arcade_fight_mash.py 19922`
  ≥120 s → see session log / FIGHT sustained (result recorded below).
