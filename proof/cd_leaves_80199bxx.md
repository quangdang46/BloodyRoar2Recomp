# CD-tail CPS pieces 0x80199B10–0x80199D4C — clean coverage proof

## What was asked vs what the code actually is

The task listed seven "small synchronous leaf functions" to port as
flag-0 clean C (`renames.map` + `fnmap.c` + `gen_clean_table.py`).
Instruction-level decode of `disc/SLES_017.22` shows that premise is
wrong for every one of them:

- **0x80199B10, 0x80199B74, 0x80199BB8, 0x80199CCC, 0x80199CF0,
  0x80199D4C** are not leaves — they are split-piece continuations of the
  `cd_mc_state_machine` coroutine (guest head 0x80199440, already ported
  as `cd_mc_state_machine_cps` in `game/recon_8019.c`). The generated
  recompiler split the logical function into `br2eu_func_*` pieces at
  every CPS boundary (branch / j / jal / fallthrough). The parent CPS
  body yields `cpu->pc = 0x80199B10` / `0x80199D4C` expecting
  `cpst_80199b10` / `cpst_80199d4c` continuations that were never
  written — hence the `gen_fallback_full` hits.
- **0x8019E858** is a mid-coroutine block of `br2eu_func_8019E798`
  (`cd_job_poll`, already clean-ported in commit `c9e62fc8` with
  clean_cps.map rows for all 43 blocks). It needed **no work** — see
  verification below.

A flag-0 `fnmap`/`renames.map` port is provably incorrect here:

1. `clean_try_dispatch` forces `cpu->pc = cpu->gpr[31]` on return for
   flag-0 entries — it would truncate the piece chain (B10 falls through
   to B30 … D4C is the shared `lw ra,56(sp); sp+=64; jr ra` epilogue).
2. The flag-0 wrapper unconditionally restores `cpu->gpr[29]` to its
   entry value — the D4C epilogue's `sp += 64` would be undone,
   corrupting the caller's guest frame by 64 bytes.
3. These pieces carry live state in `v0/v1/a0-a3/t0` and the guest
   stack frame (`sp+16/20/24` arg saves, `ra@sp+56`) — only the CPS
   contract (state in `cpu->gpr[]` + guest RAM, `cpu->pc` resume-switch,
   per-block `psx_check_interrupts_at`) reproduces it. This is exactly
   the §4 delegation/CPS rule, not a stub.

## What was done (the established batch14 pattern, commit 99996576)

`game/gen_cps_clean.py --timing` transliterates each generated
`br2eu_func_*` piece 1:1 — same guest ops, delay slots, jal links,
`psx_cyc_step`/`psx_cyc_load_*`/`psx_slice_block`/`psx_icache_fetch`/
`psx_check_interrupts_at` timing calls — into `cpst_<addr>` bodies.

New file **`game/cd_cps_tail.c`** (717 lines, 15 bodies) — kept out of
`cd_irq_probe.c` per task constraint; identical preamble/contract
(GPR-name macros over `cpu->gpr[]`, `clean_cpu_state()`,
`psx_check_interrupts_at` extern). Bodies:

| cpst_ sym        | guest pieces covered (clean_cps.map rows)                    |
|------------------|--------------------------------------------------------------|
| cpst_80199b10    | 80199b10                                                     |
| cpst_80199b30    | 80199b30                                                     |
| cpst_80199b74    | 80199b74                                                     |
| cpst_80199b9c    | 80199b9c                                                     |
| cpst_80199bb8    | 80199bb8                                                     |
| cpst_80199bc8    | 80199bc8, 80199bd8, 80199bf0                                 |
| cpst_80199c0c    | 80199c0c, 80199c14                                           |
| cpst_80199c30    | 80199c30                                                     |
| cpst_80199c50    | 80199c50                                                     |
| cpst_80199c54    | 80199c54                                                     |
| cpst_80199c78    | 80199c78, 80199c8c                                           |
| cpst_80199c94    | 80199c94, 80199cb0                                           |
| cpst_80199ccc    | 80199ccc                                                     |
| cpst_80199cf0    | 80199cf0, 80199d30, 80199d44                                 |
| cpst_80199d4c    | 80199d4c                                                     |

All 22 rows appended to `game/clean_cps.map`; `python3
 game/gen_clean_table.py` regenerated `src/clean_table.c` (2455
wrappers; all new entries flag `CLEAN_ENT_CPS` = 1, correct for
coroutine pieces).

Scope note: the 6 requested tail addrs were extended to **all 15**
generated pieces in the tail (0x80199B10–0x80199D4C). Porting only the
observed hits would just relocate the `gen_fallback_full` hit one
piece downstream (e.g. cpst_80199b10 tail-dispatches `cpu->pc=B30`),
so the whole CPS boundary set of this logical function was covered —
same faithful boundary the generated code itself uses. Internal jals
to 0x80199D5C (`cd_copy_u32`), 0x80199D88 (`cd_chan_cmd_submit`),
0x801990F0 (`cd_dir_entry_finalize`) remain fnmap clean ports —
already covered.

## Verification (headless, live disc)

```
./build/BloodyRoar2_Recompiled \
  --disc "disc/Bloody Roar 2 - Bringer of the New Age (Europe).cue" \
  --debug-port 4370 --headless
```

- Frames advanced 3463 → 8314+ with no wedge; `cdrom_state` shows live
  reads (seq 194226, stat 0x22).
- `gen_fallback_full`: **zero hits** at 0x80199B10/B30/B74/B9C/BB8/BC8/
  C0C/C14/C30/C50/C54/C78/C8C/C94/CB0/CCC/CF0/D30/D44/D4C and
  0x8019E858. (Remaining 0x80199AFC ×2 is a head-region piece outside
  this task's scope.)
- `clean_stats` hit counters prove the bodies actually ran clean:
  B10×8, B30×8, B74×10, BB8×10, BC8×10, C30×2, C54×2, C78×8, CCC×8,
  CF0×10, D4C×10; **0x8019E858 ×7 via the pre-existing cd_job_poll**.

## Files

- `game/cd_cps_tail.c` — new, 15 timed CPS bodies.
- `game/clean_cps.map` — +22 dispatch rows.
- `src/clean_table.c` — regenerated (2455 wrappers).
- `proof/cd_leaves_80199bxx.md` — this file.
