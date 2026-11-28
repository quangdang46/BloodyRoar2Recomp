# cpst_80199afc … cpst_801a0c68 — 14 cold CD-band kernel fns, clean CPS batch

Branch: agent/devin-cps-parents (base fb64c8d9). Ports the residual
`gen_fallback_full` cluster on the live :20123 instance — 64 distinct
fallback addrs (65 hits), all n=1 cold hits, every one a dispatch/_cont/jal-resume
row of 14 generated `br2eu_func_*` pieces in the CD kernel band
(0x80199xxx–0x801A3xxx). Same method as the two verified ports
(proof/cd_file_load_sm_cps.md, proof/cd_chan_full_init_cps.md):
`python3 game/gen_cps_clean.py --timing --file <addrs>` verbatim timed
transliterations appended to `game/cd_irq_probe.c`.

## Functions ported (entry → cpst_ sym → dispatch rows)

| guest entry | name (renames.map) | rows | blocks | insns |
|---|---|---|---|---|
| 0x80199AFC | (unnamed) | 1 | 1 | 5 |
| 0x8019A3F0 | cd_kobj_init_a | 7 | 7 | 20 |
| 0x801A1A40 | cd_channel_main_init | 8 | 8 | 43 |
| 0x8019E5CC | cd_kobj_param_copy | 3 | 3 | 11 |
| 0x8019AED4 | (unnamed) | 3 | 3 | 9 |
| 0x8019B308 | cd_ext_init_once | 7 | 7 | 21 |
| 0x8019E4C8 | cd_kobj_b56_commit | 6 | 6 | 32 |
| 0x8019A00C | cd_cmd_sequence | 8 | 8 | 28 |
| 0x801A0BE0 | cd_hw_chan_init | 5 | 5 | 30 |
| 0x8019E55C | cd_kobj_b57_commit | 6 | 6 | 23 |
| 0x8019A378 | cd_kobj_init_b | 6 | 6 | 23 |
| 0x801A36F0 | cd_channel_table_init | 8 | 8 | 82 |
| 0x8019E39C | cd_mode_reset_seq | 5 | 5 | 9 |
| 0x801A0C68 | (split piece of cd_hw_chan_init) | 17 | 17 | 68 |

**90 clean_cps.map rows total** — every dispatch-table row of every
`br2eu_func_*` above (verified mechanically: for each function, dispatch
rows == {entry} ∪ _cont cases == block labels, zero missing/extra).

### The 0x801A0C68 split piece

`br2eu_func_801A0BE0` (cd_hw_chan_init) tail-dispatches
`cpu->pc = 0x801A0C68; return;  /* fallthrough to split piece */` — the
recompiler split the 8× bios_tramp_b008 alloc / b00c free sequence across
two generated functions. The 15 non-entry fallback addrs
(0x801A0C7C…0x801A0DAC) are _cont/jal-resume rows of the C68 piece, NOT
of BE0 — covering them requires emitting cpst_801a0c68 as its own body
(find_body exact-matches `br2eu_func_801A0C68`). BE0's 5 rows +
C68's 17 rows = the whole logical function.

### 0x8019B308 vs the existing 0x8019B310 row

0x8019B310 is a mid-block embedded entry inside block_8019B308 — the
separate guest fn `cd_dma_chan_init` (renames.map:1022) that shares the
B308 coroutine tail. It is already wired `8019b310 → cd_ext_init_once_mid`
(game/recon_8019.c, the truncated-entry transliteration). The new
cpst_8019b308 covers the 7 real dispatch rows (B308 entry executes the
v0 guard load that B310-entry skips); the B310 row is untouched. No
overlap: B310 is not a dispatch-table row of br2eu_func_8019B308.

## Generation & block-exactness

Bodies are NOT hand-written: one `--timing --file` pass emitted all 14
transliterations (per-instruction `psx_slice_block`/`psx_icache_fetch`/
`psx_cyc_step`/`psx_cyc_load_*`/`cpu->write_*`, delay-slot ordering,
branch-cond-before-delay-slot, jal/jalr link-before-delay-slot, CPS
`cpu->pc` tail-dispatch). Prototypes added beside the existing cpst_ set;
bodies appended at EOF of game/cd_irq_probe.c.

**Mechanical verification vs generated twins:**
- Instruction anchors `/* 0xADDR: 0xENC */`: **414/414 identical**
  (5+20+43+11+9+21+32+28+30+23+23+82+9+68) — every (addr,opcode) pair in
  order, zero mismatches.
- `psx_check_interrupts_at` sites per body: 0/7/8/3/3/8/6/8/4/6/6/8/5/18 —
  counts match the generated twins exactly (cpst_80199afc is the only
  IRQ-free leaf; still flag-1 per the CPS tail-dispatch contract).
- `cpu->pc` dispatch edges: counts match (80199AFC's generated double
  stale-static-guard dispatch collapses to one `cpu->pc = 0x80199b10`
  per the transform's established dedup — same as every prior port).
- No lwl/lwr/swl/swr, no COP2, no branch-likely, no unaligned ops in any
  body — nothing unportable.

## Wiring

- `game/clean_cps.map`: +90 rows (appended block at EOF), all flag-1
  CLEAN_ENT_CPS. No conflicts with existing rows.
- `game/gen_clean_table.py`: removed 0x8019E4C8/0x8019E55C/0x8019E5CC from
  `GENERATED_ONLY` — the veto existed because the fnmap delegate ports
  (cd_kobj_b56/b57_commit, cd_kobj_param_copy) cannot supply the CPS
  frame; the clean_cps rows now name timing-faithful cpst_ bodies, so
  the entry wraps emit as flag-1 CPS exactly like the other 11 entries.
  The fnmap ports remain for fn_lookup/direct C callers (they
  call_guest4 → dispatch → cpst_, the established delegate contract).
- `src/clean_table.c`: regenerated — 2596 wrappers (+90), all new rows
  flag 1.
- `game/cd.c`: UNCHANGED — every fnmap'd entry (cd_cmd_sequence,
  cd_kobj_init_a/b, cd_channel_main_init, cd_channel_table_init,
  cd_ext_init_once, cd_mode_reset_seq, cd_hw_chan_init) is already a
  `call_guest4` delegate; dispatch now lands on the cpst_ bodies.
- `game/fnmap.c`: regenerated via gen_fnmap.py — unchanged (cpst_ syms
  carry no addr suffix; canonical names stay for fn_lookup).
- `game/renames.map`: unchanged — all named entries already correct;
  0x80199AFC/0x8019AED4/0x801A0C68 have no known canonical names.
- `docs/project/tree_map.json` + `TREE_MAP.md`: regenerated via
  tools/tree_map.py (99.27% clean-port, 776 CPS rows).

## Coverage vs the :20123 fallback list

All 64 observed `gen_fallback_full` addrs verified programmatically to
map into the 90 rows (0 uncovered): 0x80199AFC×1, 0x8019A0xx
(cmd_sequence) ×8, 0x8019A3xx/0x8019A4xx (kobj_init_a/b) ×4,
0x8019AED4 ×1, 0x8019B3xx
(ext_init_once) ×6, 0x8019E3xx (mode_reset_seq) ×5, 0x8019E4xx
(kobj_b56_commit) ×3, 0x8019E5xx (b57/param_copy) ×4,
0x801A0Bxx-0Dxx (hw_chan_init + C68 split piece) ×20,
0x801A1Axx (channel_main_init) ×8, 0x801A36xx-38xx
(channel_table_init) ×4.

## Verification status

Build-clean (`make -j8`, binary build/BloodyRoar2_Recompiled;
cd_irq_probe.c + clean_table.c compile warning-free). Runtime
verification (gen_fallback_full on a live instance — expect all 65
addrs to drop to zero) is handled by the parent — not run in this
session per task scope.
