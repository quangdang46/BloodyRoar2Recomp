# devin-dh — CPS piece-port fidelity review (22 functions, 4 files)

Read-only adversarial review of the two merged CPS-piece lanes on master
(`4f27ac55`): devin-df's 13 piece ports (gfx_emit_p01.c, gfx_gpu_d01.c,
w2_e06.c — e83e05b8 + flag fix 0ed08aa8) and devin-de's 9 printf/sprintf
piece ports (gfx_emit_p07.c — 768223df). Each clean body was compared
op-by-op against the generated oracle
(`generated/SLES_017.22_full_*.c`, alias bodies preferred where both
`br2eu_func_*` and `br2eu_psx_alias_body_*` exist) plus a reachability
audit of the latent gfx_emit_p06.c flag anomaly.

Method: for every piece, (a) every `cpu->gpr[]` write vs the MIPS ops in
the piece's own block range (right reg, right value, delay-slot ordering),
(b) every `psx_check_interrupts_at`/`cpu->pc` resume target vs the
generated block's actual successor, (c) memory ops via `br2_ld*/br2_st*`
/`guest_at` vs `psx_cyc_load_*/write_*`/`cpu->write_*` (sign/zero
extension, host-vs-guest pointer correctness), (d) dropped/added
instructions vs the generated block range (nop elision is faithful).

## Verdict table

| # | Function (file) | Guest addr | Oracle body / blocks | Verdict |
|---|-----------------|-----------|----------------------|---------|
| 1 | pad_slot_walk_case6_resume (gfx_emit_p01.c:183) | 0x8018BC2C | alias_8018BBA8 block_8018BC2C (full_41.c:23175) | PASS (note 1) |
| 2 | pad_slot_walk_decay_resume (gfx_emit_p01.c:199) | 0x8018BC78 | alias_8018BBA8 block_8018BC78 (full_41.c:23458) | PASS |
| 3 | pad_slot_walk_case2_resume (gfx_emit_p01.c:215) | 0x8018BCB4 | alias_8018BBA8 block_8018BCB4 (full_41.c:23683) | PASS |
| 4 | pad_slot_walk_case01_resume (gfx_emit_p01.c:233) | 0x8018BCD0 | alias_8018BBA8 blocks BCD0+BCE4 fallthrough (full_41.c:23757/23815) | PASS |
| 5 | pad_slot_walk_tail_resume (gfx_emit_p01.c:260) | 0x8018BCE4 | alias_8018BBA8 block_8018BCE4 (full_41.c:23815) | PASS |
| 6 | text_format_copy_byte_fragment (gfx_gpu_d01.c:45) | 0x80190CA4 | alias_80190A14 block_80190CA4 (full_43.c:25107) | PASS |
| 7 | text_format_measure_string_fragment (gfx_gpu_d01.c:66) | 0x80190CC4 | alias_80190A14 block_80190CC4 (full_43.c:25186) | PASS |
| 8 | text_format_width_check_fragment (gfx_gpu_d01.c:87) | 0x80190CE4 | alias_80190A14 blocks CE4+CE8 fallthrough (full_43.c:25277/25299) | PASS |
| 9 | draw_env_field_compare_fragment (gfx_gpu_d01.c:108) | 0x80191A78 | func_80191A78 blocks A78+A8C (full_43.c:35091/35154) | **FAIL — low** (divergence D1) |
| 10 | scriptop_wait_fragment_8018371c (w2_e06.c:58) | 0x8018371C | alias_80183664 block_8018371C (full_38.c:26546) | PASS (note 2) |
| 11 | scriptop_wait_fragment_801837b0 (w2_e06.c:74) | 0x801837B0 | alias_80183664 block_801837B0 (full_38.c:26992) | PASS |
| 12 | scriptop_wait_fragment_801838b0 (w2_e06.c:91) | 0x801838B0 | alias_80183664 block_801838B0 (full_38.c:27690) | PASS (note 2) |
| 13 | scriptop_wait_fragment_801838e8 (w2_e06.c:108) | 0x801838E8 | alias_80183664 block_801838E8 (full_38.c:27877) | PASS (note 2) |
| 14 | printf_core_piece_e86c (gfx_emit_p07.c:90) | 0x8018E86C | alias_8018E590 block_8018E86C (full_42.c:23529) | PASS |
| 15 | printf_core_piece_e8cc (gfx_emit_p07.c:115) | 0x8018E8CC | alias_8018E590 blocks E8CC+E8D0 fallthrough (full_42.c:23909/23932) | PASS |
| 16 | printf_core_piece_e8d0 (gfx_emit_p07.c:139) | 0x8018E8D0 | alias_8018E590 block_8018E8D0 (full_42.c:23932) | PASS |
| 17 | printf_core_piece_e904 (gfx_emit_p07.c:164) | 0x8018E904 | alias_8018E590 blocks E904+E910 fallthrough (full_42.c:24115/24154) | PASS |
| 18 | printf_core_piece_e910 (gfx_emit_p07.c:190) | 0x8018E910 | alias_8018E590 block_8018E910 (full_42.c:24154) | PASS |
| 19 | printf_core_piece_ebc0 (gfx_emit_p07.c:214) | 0x8018EBC0 | alias_8018E590 block_8018EBC0 CPS jal (full_42.c:26721) | PASS |
| 20 | printf_core_piece_ebd4 (gfx_emit_p07.c:228) | 0x8018EBD4 | alias_8018E590 blocks EBD4+EBE4 fallthrough + CPS jal (full_42.c:26790/26834) | PASS |
| 21 | sprintf_core_engine (gfx_emit_p07.c:248) | 0x8018EF6C | -> cpst_8018ef6c (cd_irq_probe.c:122); entry falls through to block_8018EF6C | PASS |
| 22 | sprintf_core_engine_piece_f220 (gfx_emit_p07.c:257) | 0x8018F220 | -> cpst_8018ef6c pc-switch case 0x8018F220 (cd_irq_probe.c:164,870) | PASS |

**Score: 21 PASS, 1 FAIL (low severity).**

## Divergence detail

### D1 — draw_env_field_compare_fragment: dropped IRQ check on inlined checked-edge (LOW)

`game/gfx_gpu_d01.c:120-131`. Generated `br2eu_func_80191A78`
(full_43.c:35140-35152): the A84 `bne v0,v1` **not-taken** edge executes
`psx_check_interrupts_at(cpu, 0x80191A8C); goto block_80191A8C` — a
checked branch edge, NOT a fallthrough. The clean port inlines block
A8C (lhu/lh/sll/sra/beq, all idempotent — no stores) without emitting the
`0x80191A8C` interrupt check. Consequence: an IRQ pending at A8C-entry is
serviced at the next check point (the A9C split, resume AA4/B90) instead
of resuming at A8C — a ~6-instruction IRQ-latency difference only. No
architectural state diverges: the skipped window contains only loads and
ALU ops, both resume paths converge to identical post-compare state.
Faithful fix would be one line: `psx_check_interrupts_at(cpu,
0x80191A8C);` before the inlined block (it longjmps on delivery with the
correct resume, returns otherwise). Every other inlined continuation in
all 22 ports was verified to be a true generated *fallthrough* (no check)
— this is the only checked-edge inline in the set.

### Notes (non-divergences)

- **N1** `pad_slot_walk_case6_resume` comment says "lb v0,0(s2)" but
  opcode 0x92420000 is `lbu`. The `(int8_t)` cast in the `_bc` test is
  harmless: `!= 0` is sign-insensitive, and the delay slot `li v0,1`
  overwrites v0 on both arms. Comment-only inaccuracy.
- **N2** w2_e06 comments mislabel delay-slot addresses: 838B0 says
  "delay slot BCB8" (actual delay instr is 0x801838BC; B8 is the bgez)
  and 838E8 says "delay slot F0" (F0 is the bgez; delay is 0x801838F4).
  Code is correct — `_bc` is latched before the delay-slot `v0=s3+2`
  overwrite, matching generated `_bc` saved before delay.
- All other delay slots verified: p01 BCE4 `addiu s3,s3,16` applied after
  the slt cond is latched (matches generated ordering); p07 ebc0/ebd4
  `jal` link writes precede the delay slot exactly as generated
  ("jal link before delay slot"); CC4's CPS `jal 0x8018E510` keeps
  ra=0x80190CE0.
- Memory ops: all guest accesses use `br2_ld*/br2_st*` with correct
  sign/zero extension (`(int8_t)`/`(int16_t)` casts for lb/lh, bare
  `br2_ld8/16` for lbu/lhu, `br2_ld32` for lw); no host-pointer-where-
  guest-address bugs found. p07's `guest_at`/`DB32` macros unused in the
  new bodies (dead externs, harmless).
- clean_table flags: all 22 entries verified flag=1
  (`CLEAN_ENT_CPS`) in src/clean_table.c — the df fix (0ed08aa8) and de
  entries are correctly emitted; tail-dispatched `cpu->pc` survives
  `clean_try_dispatch` (src/clean_table.c:10925-10926).

## p06 flag anomaly — verdict: LATENT BUG, currently UNREACHABLE (dead entries)

The 9 gfx_emit_p06.c piece entries (0x8018E774/E77C/E784/E7A0/E7A4/E7E8/
E824/E828/E85C) are emitted flag-0 in src/clean_table.c yet their bodies
tail-dispatch `cpu->pc` into shared printf_core blocks. For flag-0,
`clean_try_dispatch` unconditionally executes `cpu->pc = cpu->gpr[31]`
after the body returns (src/clean_table.c:10927-10928), clobbering the
continuation pc — the same defect class fixed for df/de.

**If reached, the corruption is severe**: pc is forced to $ra, so the
printf_core coroutine "returns" to its caller mid-parse with the 0x78-
byte frame still allocated (sp never restored) and s0-s7/fp holding
coroutine values — guaranteed stack/register corruption.

**But they cannot be reached in the default configuration:**

1. All 9 addrs ARE live jump-table targets — verified against the exe
   image (SLES_017.22, taddr 0x8011E800): the spec-dispatch table at
   0x80125018 maps 'h'->E774, 'l'->E77C, 'c'->E784, 'D'->E7A0,
   'd'/'i'->E7A4, 'n'->E7E8, 'O'->E824, 'o'->E828, 'p'->E85C (and the
   p05/p07 piece addrs cover the flag chars and remaining specs).
2. However those pcs are produced ONLY by the printf_core CPS coroutine
   itself (the `jr v0` table walk + CPS splits + IRQ resume pcs). The
   coroutine's sole guest entry, 0x8018E590, is intercepted by
   `wrap_8018e590 -> printf_core()` — a synchronous host implementation
   (game/gfx.c:1480) that never yields cpu->pc. The only `jal 0x8018E590`
   site in generated code (full_42.c:15264, inside func_8018E550) sits
   behind `wrap_8018e550 -> printf_forward_guest()` — also synchronous.
3. No function pointers to 0x8018E590 exist in the exe image (raw scan),
   no `br2_call_generated`/`psx_dispatch_call`/`br2_call_clean` caller
   targets the coroutine or any piece addr, and guest code cannot jal
   into interior coroutine addresses.
4. The piece addrs therefore form a closed set: producible only by a
   coroutine that can never start — circular/unreachable. The p05
   flag-1 pieces (printf_piece_body) and p07 flag-1 pieces are equally
   unreachable; their flag-1 is defensive scaffolding per the devin-ah
   audit comment in gen_clean_table.py ("dead scaffolding... fnmap heads
   still need CLEAN_ENT_CPS").
5. `PSX_NO_CLEAN=1` routes the whole coroutine through generated
   dispatch (clean_try_dispatch skipped at the funnel,
   psx_game_backend.c:196) — the flag-0 wrappers are bypassed, so even
   the diagnostic path is safe.

**Activation conditions** (any one makes it a live HIGH-severity bug):
the host printf_core port removed/regressed to generated; a
savestate/netplay/debug-injected cpu->pc inside the coroutine; or a
future `br2_call_generated(0x8018E590)`/`psx_dispatch_call` into the
coroutine (mixed generated+clean-piece mode is exactly where the
flag-0 clobber fires on the first %d/%s).

**Recommendation** (not applied — read-only review): add the 9 addrs to
`CPS_CONTINUATION_PORTS` in game/gen_clean_table.py, identical to the
df/de fix. Cost is one regen; it converts a landmine into correct
scaffolding. Alternatively delete the p06 wrappers if the pieces are
formally retired — but flag-1 is the conservative choice since the
bodies are already faithful.

## Severity ranking

1. **p06 flag-0 x9** — HIGH if ever reached (control-flow + stack
   corruption), currently unreachable → latent.
2. **D1 draw_env IRQ-check omission** — LOW: IRQ latency jitter only,
   no state divergence.
3. **N1/N2 comment inaccuracies** — cosmetic.
