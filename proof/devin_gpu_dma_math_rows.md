# devin gpu_dma_math rows — timing-faithful clean CPS ports

Scope: the 7 clean-body groups retired by b413e458 in
`game/gfx_gpu_d06.c`, `game/gfx_gpu_d07.c`, `game/w4_e02.c`.

Method: bodies regenerated with `python3 game/gen_cps_clean.py --timing
--file <entry>` (the same transform that produced game/cd_irq_probe.c) and
spliced into the existing files under their clean_cps.map symbol names.
The `--timing` form keeps every per-instruction `psx_cyc_step` /
`psx_cyc_load_*` / `psx_icache_fetch` / `psx_slice_block` call and every
`psx_check_interrupts_at` yield of the generated `br2eu_func_*` twin;
only cosim/debug/PGXP/`psx_cyc_bb_defer_*` instrumentation is dropped
(the defer is supplied by `clean_try_dispatch` for CLEAN_ENT_CPS entries —
`psx_cyc_bb_defer_begin/end` wrap `e->fn(cpu)` in src/clean_table.c).
Signatures changed `uint32_t name(void)` -> `void name(void)` on the four
gfx_gpu_d06/d07 ports to match the generated twin exactly (all `return;`
sites are bare CPS yields; fnmap.c already declares them `extern void`).

## gpu_image_transfer_dma — guest 0x80192B80 (br2eu_func_80192B80, 640 B, 28 blocks)

Status: **instrumented** (was non-timing-faithful CPS duplicate).

File: `game/gfx_gpu_d06.c` (`void gpu_image_transfer_dma(void)`).

Instrumentation now carried verbatim vs generated twin
(generated/SLES_017.22_full_44.c:8303):
- 28x `psx_slice_block(cpu, <block>, <bcyc>, 0)` block-leader guards
- 56x `psx_icache_fetch` (incl. delay-slot fetches at 0x80192B90/BA0/BC0/
  BD0/C00/C30/C70/CC0/CD0/CE0/D00/D10/D20/D50/D80/DA0/DB0/DC0/DD0)
- 124x `psx_cyc_step` with the generated register-dep masks
- 36x `psx_cyc_load_word`/`psx_cyc_load_half` (MMIO-aware load path,
  incl. the `(int32_t)(int16_t)` LH sign-extends)
- `psx_muldiv_set(cpu, psx_mult_latency_s(v1))` after the MULT at
  0x80192C28 and `psx_muldiv_stall(cpu)` at the MFLO 0x80192C30 — both
  UNGUARDED, matching generated (the old clean body had wrongly wrapped
  them in `#ifdef PSX_ENABLE_BLOCK_CYCLES`)
- stores via `cpu->write_word`/`cpu->write_half` (MMIO-aware, as
  generated) replacing the old `br2_st32`/`br2_st16`
- all 35 `psx_check_interrupts_at` yields preserved at identical resume
  PCs (verified count == generated: 35)

clean_cps.map rows to restore (28, all RHS `gpu_image_transfer_dma`):
```
80192b80 80192ba8 80192bb8 80192bd4 80192bdc 80192be0 80192bf0
80192c10 80192c18 80192c1c 80192c20 80192c4c 80192c54 80192c80
80192c84 80192c8c 80192c94 80192cb4 80192d2c 80192d30 80192d38
80192d40 80192d60 80192d70 80192d90 80192d98 80192ddc 80192de0
```
(0x80192C8C / 0x80192D38 are the post-`jal cd_pump_watchdog` resume PCs —
they were retired rows too and are required: the `_cont` switch in the
body covers all 27 continuation cases.)

GENERATED_ONLY removal: `0x80192b80` (game/gen_clean_table.py:339).

## gpu_command_words_send — guest 0x80192E38 (br2eu_func_80192E38, 64 B, 4 blocks)

Status: **instrumented**.

File: `game/gfx_gpu_d06.c` (`void gpu_command_words_send(void)`).
4x slice_block, 6x icache_fetch, 13x cyc_step, 3x cyc_load_word; 5 IRQ
yields preserved (== generated). Stores via `cpu->write_word`.

clean_cps.map rows to restore (4, RHS `gpu_command_words_send`):
```
80192e38 80192e50 80192e54 80192e70
```

GENERATED_ONLY removal: `0x80192e38` (gen_clean_table.py:340).

## fixed_rsqrt_q12_zero_result — guest 0x8019457C (br2eu_func_8019457C, 8 B, 1 block)

Status: **instrumented**.

File: `game/gfx_gpu_d07.c` (`void fixed_rsqrt_q12_zero_result(void)`).
Added slice_block(2)/icache_fetch(0x8019457C + delay-slot 0x80194580)/
cyc_step(0x80000001 + 0x5); `jt_8019457C` delay-slot latch +
`psx_check_interrupts_at(cpu, jt_8019457C)` + `cpu->pc = jt_...; return;`
verbatim. 1 IRQ yield (== generated).

clean_cps.map row to restore:
```
8019457c fixed_rsqrt_q12_zero_result
```

GENERATED_ONLY removal: `0x8019457c` (gen_clean_table.py:341).

## fixed_point_ret_neg1 — guest 0x80194614 (br2eu_func_80194614, 8 B, 1 block)

Status: **instrumented**.

File: `game/w4_e02.c` (`void fixed_point_ret_neg1(void)` — already void).
Added slice_block(2)/icache_fetch/cyc_step(0x80000001 + 0x5); jr $ra via
`jt_80194614` latch. 1 IRQ yield (== generated).

clean_cps.map row to restore:
```
80194614 fixed_point_ret_neg1
```

GENERATED_ONLY removal: `0x80194614` (gen_clean_table.py:342).

## vec3_s32_h_normalize_store_tail — guest 0x8019466C (br2eu_func_8019466C, 36 B, 2 blocks)

Status: **instrumented**.

File: `game/gfx_gpu_d07.c` (`void vec3_s32_h_normalize_store_tail(void)`).
Block 0x8019466C: slice_block(3)/icache/cyc_step(0x80000081 + 0x80000000 +
0x1), jal link `ra = 0x80194678`, yield `psx_check_interrupts_at(cpu,
0x80194690)` -> `cpu->pc = 0x80194690; return` (CPS jal ->
gte_vec3_normalize). Block 0x80194678 (resume via `_cont` case):
slice_block(6)/icache x4/cyc_step x9, three `cpu->write_half` stores,
`ra = a3` restore, jr $ra via `jt_80194688`. 2 IRQ yields (== generated).

clean_cps.map rows to restore (2, RHS `vec3_s32_h_normalize_store_tail`):
```
8019466c 80194678
```

GENERATED_ONLY removal: `0x8019466c` (gen_clean_table.py:343).

## fixed_recip_neg_exp — guest 0x80194940 (br2eu_func_80194940, 12 B, 1 block)

Status: **instrumented**.

File: `game/w4_e02.c` (`void fixed_recip_neg_exp(void)`).
Added slice_block(3)/icache_fetch/cyc_step(0x201 + 0x80000001 + 0x2204);
`t1 = zero - t1`, delay-slot `v0 = (uint32_t)t5 >> (t1 & 0x1F)`, jr $ra
via `jt_80194944`. 1 IRQ yield (== generated).

clean_cps.map row to restore:
```
80194940 fixed_recip_neg_exp
```

GENERATED_ONLY removal: `0x80194940` (gen_clean_table.py:344).

## gte_screen_init_defer_mfhi — guest 0x80194470 (br2eu_func_80194470, 8 B, 1 block)

Status: **instrumented** — row WAS restorable: a CPS symbol exists
(`gte_screen_init_defer_mfhi` in w4_e02.c; the fnmap entry at 0x80194470
names the sibling port `gte_screen_init_hi_entry` in gfx_gpu_d06.c, but a
clean_cps.map row overrides `_by_addr` in gen_clean_table.py:50-56).

File: `game/w4_e02.c` (`void gte_screen_init_defer_mfhi(void)`).
Added slice_block(2)/icache_fetch/cyc_step(0x4000 for MFHI + 0x11 for the
nop); `t6 = cpu->hi` + UNGUARDED `psx_muldiv_stall(cpu)` (generated has it
unguarded — the old w4_e02 body already had it); fallthrough
`cpu->pc = 0x80194478u; return;` -> gte_screen_init_defer. 0 IRQ yields
(== generated; not a jr block).

clean_cps.map row to restore:
```
80194470 gte_screen_init_defer_mfhi
```

GENERATED_ONLY: **no change needed** — 0x80194470 is not in the set.

## Integration notes for parent

- gen_clean_table.py GENERATED_ONLY: remove 0x80192b80, 0x80192e38,
  0x8019457c, 0x80194614, 0x8019466c, 0x80194940 (6 entries). With the
  clean_cps.map rows restored and GENERATED_ONLY cleared, every piece addr
  emits a flag-1 (CLEAN_ENT_CPS) wrap_<addr> calling the named symbol —
  `cpu->pc = addr` on entry, tail-dispatch preserved, defer bracketed.
- 0x80194470 needs NO GENERATED_ONLY edit; the restored map row simply
  overrides the fnmap-derived wrap to call `gte_screen_init_defer_mfhi`
  (flag 1). `gte_screen_init_hi_entry` (gfx_gpu_d06.c) loses its dispatch
  wrapper but stays defined — it is the non-timing fnmap port; flag-0
  wrapper for it was already clobbering its `cpu->pc = 0x80194478`
  fallthrough, so the CPS row is strictly more correct. Consider whether
  hi_entry should also be retired/instrumented or left as dead fnmap code.
- `gpu_tag_cmd_byte_get` (0x801FAD68 tag read, gfx_gpu_d06.c) was NOT in
  the retired set and is untouched (still `uint32_t`, no CPS rows).
- Unused externs left in place (harmless): br2_ld32/br2_st32/br2_ld16/
  br2_st16 in gfx_gpu_d06.c (br2_ld8 still used by gpu_tag_cmd_byte_get);
  the GTE helper externs in w4_e02.c.
- GPR-name #define blocks (zero..ra) added to gfx_gpu_d06.c and
  gfx_gpu_d07.c to match the --timing output convention (w4_e02.c already
  had them).
- Verification done: `gcc -fsyntax-only -std=gnu11 -I
  psxrecomp/runtime/include` clean on all three files; IRQ-yield counts
  per function verified == generated twins (35/5/0/1/1/2/1). No build or
  runtime run per host constraints — parent should rebuild + spot-check
  dispatch.
