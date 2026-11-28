# cpst_8018cfdc / cpst_8018d150 — clean CPS ports of the CD file-load/read coroutine

Branch: agent/devin-cps-parents. Ports the two generated functions that
carried ~1242 `gen_fallback_full` hits/window (~80% of all remaining
fallbacks) on addrs 0x8018CFDC / D0F4 / D0CC / D150 / D180 / D198:

- `br2eu_func_8018CFDC` (generated/SLES_017.22_full_41.c:37631, 25 blocks /
  372B) — guest `cd_file_load_sm`, the per-file CD load state machine.
- `br2eu_func_8018D150` (generated/SLES_017.22_full_41.c:38885, 7 blocks /
  108B) — guest `cd_read_issue`, the read-issue retry-poll helper it calls.

Both are IRQ/call-suspendable coroutines (every jal tail-dispatches through
`cpu->pc` + `psx_check_interrupts_at`), so coverage requires the CPS
contract: entry + every `_cont` block PC routed to one clean body that
resumes on `cpu->pc`. Same shape as the proven `cd_cb7_run` port
(730d578c / proof/cd_cb7_cps.md) and the timed `cpst_*` transliterations
(commit 94f1497a pattern).

## Generation

Bodies are NOT hand-written: `python3 game/gen_cps_clean.py --timing
--file 0x8018CFDC 0x8018D150` emitted verbatim timed transliterations
(per-instruction `psx_slice_block` / `psx_icache_fetch` / `psx_cyc_step` /
`psx_cyc_load_*` / `cpu->write_*` sequence, delay-slot ordering, branch
cond-before-delay-slot, jal link-before-delay-slot, CPS tail dispatch)
appended to `game/cd_irq_probe.c` (the CD/IRQ timed-transliteration file).
Prototypes added beside the existing cpst_ set. The transform resolved
callee names through renames.map (mc_init_reset, cd_init_session,
cd_mode_flag_set, cd_read_poll_cps, cd_read_setup_cps).

## Block coverage

### cpst_8018cfdc — guest 0x8018CFDC (entry + 24 _cont addrs = 25/25 blocks)

8018CFDC (head: sp-=48 frame, filetab lookup `v0 = 0x801B5B94 + a0*8`,
`s1 = *v0`, `s3 = *(v0+4)`, `bgez a0` split), D018 (jal 0x80157368
mc_init_reset, ra=D020 — a0<0 init path), D020 (jal 0x80198AF0
cd_init_session, ra=D028), D028 (a0=14, a1=sp+16, a2=0, sb 128→sp+16,
jal 0x80195D8C cd_mode_flag_set, ra=D040), D040 (poll
`lb 0x801C4580`; bnez → D064 write 0 / D054 write 3 → *0x801F68D8;
*0x801B55EC=0 → D12C ret 0), D074 (`v0=*s1`; ==0 → D084 ret -1; else
`s0=*0x801F68D8`, ==0 → D0A4 / else decrement+store → D12C ret 0),
D0A4 (`a0=*0x801B55EC`, `*0x801C4580=1`; a0!=0 → D0D8 / else jal
0x8018D150(a0=s1,a1=s4,a2=s3) ra=D0CC → *0x801B55EC=1 → ret 0),
D0D8 (a0==2 → D0E4 ret 1 / else a0=1, jal 0x80198E2C cd_read_poll
ra=D0F4, a1=0), D0F4 (`v1=v0`; `slt s0<v1` → ret 0; `bgez v1` → D120
*0x801B55EC=0 ret 1 / else D10C jal 0x8018D150 ra=D118 → ret 0),
D12C (v0=0), D130 (epilogue, jr ra).

### cpst_8018d150 — guest 0x8018D150 (entry + 6 _cont addrs = 7/7 blocks)

D150 (sp-=32 frame; s1=a0, s2=a1, s0=a2; a0=2), D174 (jal 0x80195D8C
cd_mode_flag_set(2,s1,0) ra=D180 — retry loop while v0==0), D188/D18C
(jal 0x80198C90 cd_read_setup_cps(s0,s2,128) ra=D198 — retry loop
while v0==0), D1A0 (v0=s0; epilogue, jr ra). Returns original a2.

## Delegate-contract handling

The §4 delegate thunks are UNCHANGED and still correct:

- `game/game.c` `cd_file_load_sm` → `br2_call_clean(0x8018cfdc,…)` →
  `clean_try_dispatch` → `wrap_8018cfdc` (flag 1) → `cpst_8018cfdc` →
  `br2_clean_call_drive` single-steps `cpu->pc` through
  `psx_dispatch_game_compiled` until `pc==entry_ra`, so the whole
  suspend/resume chain (jal mc_init_reset → cd_init_session →
  cd_mode_flag_set → cd_read_poll_cps → cpst_8018d150 → jr ra) completes
  synchronously and `$v0` returns to the C caller — the same contract the
  generated body had via `psx_dispatch_call`.
- `game/cd.c` `cd_read_issue` → `call_guest4(0x8018d150,…)` → same path
  into `cpst_8018d150`.
- Guest→guest `jal 0x8018CFDC` / `jal 0x8018D150` (and every continuation
  resume `jr ra`→block PC) now dispatch clean via the 32 flag-1 rows;
  each `cpu->pc = <callee>; return` tail lands on the next clean_cps row
  (cd_mode_flag_set/cd_init_session/cd_read_poll_cps/cd_read_setup_cps
  already have their own clean rows, mc_init_reset falls back generated —
  identical to the generated twin's dispatch).

## Wiring

- `game/clean_cps.map`: +32 rows — 25 for cpst_8018cfdc, 7 for
  cpst_8018d150 (entry + every _cont/branch/jal-resume block PC).
- `src/clean_table.c`: regenerated via `game/gen_clean_table.py`
  (2502 wrappers; all 32 rows flag CLEAN_ENT_CPS). The two entry addrs
  previously had no wrapper (self-delegate skip); clean_cps.map rows now
  supersede the fnmap names at 0x8018CFDC/0x8018D150 exactly like the
  cd_init_session/cd_read_poll_cps pattern — `cd_file_load_sm`/
  `cd_read_issue` remain the direct-C-call interfaces.
- `game/fnmap.c`: regenerated via `game/gen_fnmap.py` — unchanged (cpst_
  names carry no addr suffix/@marker; the cd_file_load_sm/cd_read_issue
  rows stay for fn_lookup).
- `game/renames.map`: unchanged — both entry addrs were already correct
  (unlike the AF84→AF7C dead-mid-block case).
- `docs/project/tree_map.json` + `TREE_MAP.md`: regenerated via
  `tools/tree_map.py` (80.93% clean-port, 682 CPS rows left).

## Unportable blocks

None. All 32 blocks transliterated block-exact; every op decodes
(lw/sw/lb/sb/ll-nothing exotic — no lwl/lwr/swl/swr, no COP2, no branch-
likely). The only external callees are plain `jal` tail-dispatches handled
by the CPS `cpu->pc` contract.

## Verification status

Build-clean (`cmake --build build -j8`, binary
`build/BloodyRoar2_Recompiled`; cd_irq_probe.c + clean_table.c compile
warning-free). Runtime verification (clean_stats / gen_fallback_full on a
live instance — expect the ~1242 hits/window on the 6 hot addrs to drop
to zero) is handled by the parent — not run in this session per task
scope.

## Runtime verification (parent, :20122 arcade mash, f13k+)

- `clean_stats`: 0x8018CFDC n=865, D0F4 n=804, D0CC/D150/D180/D198 n=48 each — all CLEAN dispatches.
- `gen_fallback_full`: ZERO hits on the entire 0x8018CFxx-0x8018D1xx cluster.
- Delegate contract confirmed live: br2_call_clean(0x8018cfdc) / call_guest4(0x8018d150) now drive the clean CPS coroutine end-to-end.
- Residual fallback ≈ 0 for the CD read path — the ~1242 hits/window delegate cluster is eliminated.
