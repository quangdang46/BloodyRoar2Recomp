# devin-bb final — recon_8019.c units guest 0x80190000–0x80198000

Branch `agent/devin-bb`, base wip checkpoint `282372e0` (two prior instances
died mid-task; all inherited work was already committed).

## Inherited state verification

- `cmake --build build -j8` — clean build, `[100%] Built target psx-runtime`.
- Headless soak: `./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2
  - Bringer of the New Age (Europe).cue" --debug-port 20400 --headless
  --game game_1pad.toml` + `tools/arcade_fight_mash.py 20400`.
  - Frame counter advanced past 32,000 with no FAIL-FAST / livelock.
  - `cdrom_state`: active reads (`reading:1`, `last_sector.lba:102768`,
    `irq_present_max_late:0`, `int1_lost:0`) — the CD command/response path
    that exercises this band's coroutines is healthy.

## Range audit — all units already faithful

Every recon_8019.c unit whose guest span falls inside
0x80190000–0x80198000 was audited against its generated `br2eu_func_*`
twin (per-block `psx_slice_block`/`psx_cyc_step`/`psx_icache_fetch`
counts) and against `game/clean_cps.map` row coverage:

| unit | guest span | CPS rows | slice blocks | verdict |
|---|---|---|---|---|
| gpu_texprim_pkt_emit_cps | 0x80191FC8– | 0 (atomic CPS goto-form) | 15 | faithful — cyc/sl/ic parity with gen twin (92/15/42) |
| gpu_prim_pkt_emit_cps | 0x80192714– | 0 (atomic CPS goto-form) | 17 | faithful — parity (118/17/48) |
| cd_response_process_cps | 0x80196370–0x801968B8 | 70 | 70 unique | faithful — 70/70 map rows, parity (294/70/142 vs gen 293/70/141; +1s are header-comment mentions, real insn counts exact) |
| cd_result_wait_a_cps | 0x801968CC–0x80196B1C | 33 | 33 | faithful — wip `282372e0` restored per-instruction form; exact parity (132/33/67) |
| cd_result_wait_b_cps | 0x80196B4C–0x80196DE4 | 37 | 37 | faithful — same wip restoration; exact parity (148/37/76) |
| cd_cmd_issue_cps | 0x80196E14–0x801971F8 | 53 | 53 unique | faithful — parity (217/53/103) |
| cd_response_pump (cd.c) | 0x801979F8 | 1 | — | already clean CPS port (cd.c:1613) |
| text_win_emit / text_format_run | 0x801906E8 / 0x80190A14 | atomic | — | clean-named atomic ports (recon_8019.c:4552/5259) |

Notes:

- The two `*_cps` names are load-bearing: `game/renames.map` assigns the
  clean names (`cd_response_process`, `cd_cmd_issue`, …) to the thin
  cd.c dispatch wrappers; the recon_8019.c `*_cps` bodies are the CPS
  coroutine implementations the `clean_cps.map` continuation rows route
  to. Renaming would collide — the `_cps` suffix IS the clean name here
  (same convention as `cd_init_session` where no wrapper exists).
- `grep br2_call_generated|TODO|FIXME` over recon_8019.c: zero hits.
- All 194 `clean_cps.map` rows with addr < 0x80198000 are accounted for
  by the five recon_8019.c symbols + the single cd.c `cd_response_pump`
  row above.

## Remaining recon_8019.c todo units — all outside this lane

Per `docs/project/TREE_MAP.md`, recon_8019.c's remaining CPS clusters
start at 0x80198190+ (`cpst_80198190` cd_irq_probe, `cd_read_step_cb_cps`
0x801985C4, `cd_read_setup_cps` 0x80198C90, `cd_init_session` 0x80198AF0,
`cd_read_poll_cps` 0x80198E2C, `cd_mc_state_machine_cps` 0x80199440, …)
— devin-bd owns 0x80198000–0x801A0000; the 0x801A+ clusters are other
lanes'. Nothing in 0x80190000–0x80198000 remains to port.

## Commits this session

- `282372e0` (inherited wip, verified + runtime-proven):
  cd_result_wait_a/b_cps simplified explicit-state bodies restored to
  per-instruction timing-faithful CPS form (+1569/−554 lines).
