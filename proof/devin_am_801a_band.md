# 0x801A0000–0x801BFFFF clean_cps.map band audit — 149 rows, ALL KEEP (devin-am)

Agent: devin-am, branch agent/devin-am. Base: master @ 6063640f.

Scope: every `game/clean_cps.map` row with guest addr in
`0x801A0000 <= addr < 0x801C0000`. Result: **149 rows, all in 0x801Axxxx**
(max addr `0x801AFD1C`; zero rows in 0x801Bxxxx). All 149 map to **7 clean
bodies, all in `game/recon_8019.c`** — no cd_irq_probe/cd.c/gfx/mdec/memcard
rows remain in this band (devin-aj's 0x8019–0x801A sweep and earlier CD-band
audits already dispositioned those).

## Prior-art check (audit, not assume)

`proof/devin_aj_8019_801a_band.md` already classified this exact row set as
the "timing-faithful KEEP" class. This audit independently re-verified the
discriminator on every cluster rather than trusting the prior table:

1. **Generated coverage** — parsed `generated/SLES_017.22_dispatch.c`
   `{addr, resume_pc, …, br2eu_func_*}` rows: **149/149 row addrs have
   faithful generated dispatch coverage** (0 uncovered; cf. devin-aj's two
   uncovered `cpst_` rows which live at 0x8019B310/0x8019D508, outside band).
2. **Timing-faithfulness of the clean RHS** — counted the generated timing
   contract calls inside each `game/recon_8019.c` body vs the generated
   twin's `Blocks:` header:

   | symbol (guest entry) | rows | clean blocks (`psx_slice_block`) | generated `Blocks:` | `psx_check_interrupts_at` | `cpu->pc=` yields |
   |---|---|---|---|---|---|
   | `cd_chan_cmd_pump_cps` (0x801A0660) | 22 | 22 | 22 | 26 | 8 (jal→cd_svc_*) |
   | `op_verts_a558` (0x801AA558) | 16 | 16 | split pieces (10 gen funcs) | 20 | tail→a618/a7e8 |
   | `op_verts_a618` (0x801AA618) | 24 | 24 | 24 | 27 | →0x801AA7E8 |
   | `op_verts_a7e8` (0x801AA7E8) | 21 | 21 | 21 | 23 | →0x801AA95C |
   | `prim_emit_xform_a` (0x801A8EE0) | 21 | 21 | 21 | 26 | jr jt/ra |
   | `prim_emit_xform_b` (0x801A91E0) | 21 | 21 | 21 | 26 | jr jt/ra |
   | `scene_prim_tag_dispatch` (0x801AFB28) | 24 | 24 | 24 | 32 | 1 |

   Every body preserves per-block `psx_slice_block` / `psx_icache_fetch` /
   `psx_cyc_step` / `psx_cyc_load_*` / `psx_check_interrupts_at` with the
   same block PCs, delay-slot handling ("save branch cond before delay
   slot"), and CPS `cpu->pc = X; return` yield/tail-dispatch semantics as its
   `br2eu_func_*` twin — the session-45 "timing-faithful deliverable" class,
   NOT the dropped-instrumentation duplicate class that prior waves retired.

3. **Delta vs generated is observability-only**: clean bodies omit
   `psx_store_cycle_barrier()` (compiles to `{}` unless
   `PSX_OVERLAY_DLL_BUILD`, which this target does not define —
   `psxrecomp/runtime/include/cpu_state.h:79-83`), `g_debug_last_store_pc`,
   `PGXP_*` hooks (no-ops unless the default-off pgxp mod), `cosim_*`, and
   `debug_server_cyc_observe`. None are semantic or cycle-accounting in this
   build. Named-GPR locals (`sp/s0/a0/v1…`) replace `cpu->gpr[]` indexing —
   the session-18 readability pass; semantics unchanged.

## Disposition: KEEP all 149 rows

- **RETIRE rejected**: retirement is coverage-equivalent only when the clean
  RHS is dead scaffolding or a *less*-faithful duplicate. These bodies are
  the clean-C deliverable with the full timing contract; removing the rows
  would regress clean coverage to generated for zero faithfulness gain.
- **PORT rejected (for this sweep)**: all 7 bodies yield/re-enter via
  `cpu->pc` (CPS continuation switch + `cpu->pc = target; return`), so any
  clean port MUST stay flag-1 regardless — the map rows are already the
  correct mechanism. A readable-C rewrite of 270–730-line CPS
  transliterations is future readability-campaign work, not an audit-safe
  mechanical port; no "small self-contained" cluster exists in this band.
- **cd_* caution honored**: `cd_chan_cmd_pump_cps` (22 rows) jal-dispatches
  into the `cd_svc_50/4e/5c/4f` + `cd_bzero` service boundary with up-to-8
  checksum-retry — exactly the deferred-IRQ/BIOS-boundary class AGENTS.md
  §4 warns about. Its clean body is timing-faithful and its continuation
  addrs are live coroutine resume PCs → KEEP, documented.

## Row inventory (all KEEP)

| symbol | rows | addrs |
|---|---|---|
| cd_chan_cmd_pump_cps | 22 | 801a0660 801a069c 801a06b4 801a06c0 801a06cc 801a06d4 801a06e4 801a06ec 801a06f4 801a0700 801a0708 801a0710 801a0720 801a0728 801a0734 801a073c 801a0744 801a0750 801a0758 801a076c 801a077c 801a0780 |
| op_verts_a558 | 16 | 801aa558 801aa55c 801aa594 801aa59c 801aa5a4 801aa5b0 801aa5b8 801aa5c4 801aa5c8 801aa5cc 801aa5d4 801aa5e0 801aa5ec 801aa600 801aa608 801aa95c |
| op_verts_a618 | 24 | 801aa618 801aa628 801aa630 801aa644 801aa658 801aa65c 801aa664 801aa670 801aa674 801aa678 801aa740 801aa750 801aa768 801aa76c 801aa778 801aa780 801aa784 801aa790 801aa7a8 801aa7ac 801aa7b8 801aa7c0 801aa7c4 801aa7d0 |
| op_verts_a7e8 | 21 | 801aa7e8 801aa7f8 801aa808 801aa820 801aa828 801aa840 801aa848 801aa858 801aa868 801aa870 801aa874 801aa884 801aa88c 801aa894 801aa8c4 801aa8cc 801aa8fc 801aa910 801aa914 801aa938 801aa94c |
| prim_emit_xform_a | 21 | 801a8ee0 801a8f04 801a8f28 801a8f2c 801a8f3c 801a8f50 801a8f6c 801a8f7c 801a900c 801a9074 801a9088 801a909c 801a90ac 801a90c0 801a90d4 801a9184 801a918c 801a9194 801a9198 801a919c 801a91cc |
| prim_emit_xform_b | 21 | 801a91e0 801a9204 801a9228 801a922c 801a923c 801a9250 801a926c 801a927c 801a930c 801a9374 801a9388 801a939c 801a93ac 801a93c0 801a93d4 801a94e0 801a94e8 801a94f0 801a94f4 801a94f8 801a9528 |
| scene_prim_tag_dispatch | 24 | 801afb28 801afb60 801afb78 801afb80 801afb88 801afb90 801afb9c 801afba4 801afbac 801afbc4 801afbd8 801afbe0 801afbf8 801afc1c 801afc28 801afc34 801afc58 801afc64 801afc7c 801afc90 801afcb8 801afcd4 801afcf8 801afd1c |

Generated-func coverage per cluster (for the record): `cd_chan_cmd_pump_cps`,
`op_verts_a618`, `op_verts_a7e8`, `scene_prim_tag_dispatch` map 1:1 to their
`br2eu_func_<entry>` twin; `op_verts_a558` spans 10 generated piece-funcs and
`prim_emit_xform_a/b` span 6 each (generated split the same guest functions
at finer CPS boundaries — every row addr still routes faithfully).

## Changes

None to `game/` — audit outcome is KEEP for all rows; `clean_cps.map`,
`gen_clean_table.py`, and `src/clean_table.c` are unchanged. This file is the
only commit.

## Verification

- `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` +
  `cmake --build build -j8` — clean, `[100%] Built target psx-runtime`.
  (Worktree needed `disc -> ../br2-recomp/disc`,
  `generated -> ../br2-recomp/generated`,
  `psxrecomp/generated -> ../../br2-recomp/psxrecomp/generated` symlinks —
  all gitignored codegen outputs.)
- Runtime soak, port 19904:
  `./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 - Bringer of the
  New Age (Europe).cue" --debug-port 19904 --headless --game game_1pad.toml`
  + `python3 tools/arcade_fight_mash.py 19904`:
  - `FIGHT REACHED frame=9684 t=5` (CD streaming + GPU upload live —
    exercises cd_chan_cmd_pump_cps, prim_emit_xform_*, op_verts_*,
    scene_prim_tag_dispatch through real frame advance).
  - `LEFT FIGHT` sustained to **frame 65841 (t=167)**, gs/ph cycling
    8↔9 through round phases (ph 0/1/3/4) — matches the healthy
    devin-aj soak signature; no wedge, no dispatch stall.
