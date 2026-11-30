# devin-p21 — explicit-state conversion COMPLETE + LAB_ naming sweep

Branch `agent/devin-p21-sweep`, base master `eadb2ab0`. Lane split with
peer w60:p17 (master soak/verify); this lane = port/sweep.

## Scope

Finish the devin-as/devin-av explicit-state campaign: every remaining
mechanical `cpu->pc` continuation-switch CPS body in `game/*.c`.

## Converted (21 bodies, commits 5cb515fe + d7d00cca)

| file | bodies |
|---|---|
| gfx_gpu_d02.c | gpu_callback_state_flags, gpu_callback_dispatch, gpu_callback_descriptor_match |
| gfx_gpu_d03.c | draw_env_timing_status_store/_interpolate/_span_clamp/_axis_limit |
| gfx_gpu_d06.c | gpu_image_transfer_dma, gpu_command_words_send |
| gfx_gpu_d07.c | vec3_s32_h_normalize_store_tail |
| w5_e00.c | cd_kobj_b56_commit, cd_kobj_b57_commit, cd_kobj_param_copy |
| w5_e01.c | gpu_state_patch_submit_3w, cd_hw_chan_release_all, cd_cmd_rec_arm_extent, cd_cmd_rec_arm_op |
| recon_8019.c | cd_ext_init_once_mid, cd_seek_step, cd_file_rec_lookup, cd_cmd_rx_state_default (devin-av stragglers) |

Transform = scripted devin-av pattern (`/tmp/xform_explicit.py`,
session tooling): entry `if (cpu->pc != 0u) { _cont/continuation switch }`
→ `enum <FN>_state` + `<FN>_state_of(pc)` + `for(;;) switch(st)`;
`goto block_X` → `st = <FN>_B<X>; break;`; fall-through edges resolved
from `/* fall through [to block_X] */` comments or next-label order.
`cpu->pc` remains the resume transport verbatim; every
`psx_check_interrupts_at` resume PC and `cpu->pc = target; return;`
yield untouched; all clean_cps.map rows kept (bodies still consume
`cpu->pc` on entry).

## Audited and correctly SKIPPED

- `scriptop_wait_chk.c`, `scriptop_bsr_ret.c`, `gfx_emit_p05.c` —
  `cpu->pc` switches are ATOMIC entry-selects (fnmap piece entries
  only; mid-body PCs covered by generated dispatch). devin-av ruling.
- `cd_irq_probe.c` cpst_ bodies — already generated in explicit-state
  form by `gen_cps_clean.py --timing`.
- `cd.c` / `recon_8019.c` coroutine bodies — already explicit-state
  (devin-as pilot + devin-av).

**Result: zero `_cont = cpu->pc` / `continuation = cpu->pc` CPS
continuation switches remain in game/*.c.**

## Verification

- Mechanical: `/tmp/verify_xform.py` strips all scaffolding and
  requires byte-identical semantic line sequences — all 21 bodies
  IDENTICAL (every psx_* timing call, gpr update, cond_/jt_ latch,
  yield tail in identical order).
- Build: `build-macos` (PSX_DEBUG_TOOLS=ON) clean.
- Runtime: `arcade_fight_mash.py` on :19940 and :19941 — FIGHT reached
  ~frame 4-5k, sustained fight→results cycles past 40-45k frames,
  `gen_fallback_full` total=0 throughout.

## LAB_ naming sweep (commit b6b77060)

Last 7 `LAB_<addr>` task bodies in battle.c renamed per their header
docs; 2 battle_state_tail names registered in renames.map. fnmap.c +
clean_table.c regenerated (gen_fnmap.py + gen_clean_table.py).
fnmap addrs lacking renames.map entries: 9 → 0.

Remaining `FUN_<addr>` references (~65 sites) audited: deliberate
weak ABI wrappers in bind.c (CPS-frame/guest-ABI adapters, convention
keeps FUN_ names) and `PTR_FUN_*`/`g_PTR_FUN_*` guest function-pointer
data symbols — not naming gaps.

## Frontier after this

All CPS bodies are explicit-state; `generated/` is not dispatch-
required (gen_fallback_full=0). Remaining readability work is semantic:
per-function hand ports collapsing gpr[]/psx_cyc_* transliterations
into named locals/structured C — requires §4 IRQ-timing analysis per
function (yield points are load-bearing for CD/DMA/coroutine resume).
