# R32+R33 — wrong job-slot cb args (cd_job_submit6, cd_file_open_wait)

## Symptom

Poll-wedge during OpenBIOS BU save-drain: lane pins at frame ~N inside
`chan_job_pump` -> `op_chan_fn_invoke` -> `call_guest` -> `wrap_8019f220`
(cd_job_sm6) -> `bios_svc6` -> OpenBIOS `psxlseek`. 32,607 svc-ring entries
all `B0/0x33 a0=0xFFFFFFFF v0=0xFFFFFFFF`, ra=0x8019AEB0. Job block
@0x801febe0: state=4, `0x801FEBF4`=0xffffffff (invalid fd), slot idx
`0x801be768`=1 with fns `0x8019f6cc`(cd_job_submit6)+`0x8019f220`(sm6),
submit6 pinned at `*s1=0xa`, sm6 at state 0xa.

## Root cause — R32 (cd_job_submit6 case 0)

Port `game/cd.c` `cd_job_submit6` case 0 called
`cd_job_slot_alloc(0x8019f220,0)` — arming sm6 (the lseek/write worker)
IMMEDIATELY, before case 0xa's `psxopen` populated fd `0x801FEBF4`.
sm6's first IRQ-side invocation ran `psxlseek(-1)` -> -1 -> infinite
retry; submit6 never advanced past 0xa.

Generated truth (`generated/SLES_017.22_full_48.c`, guest
`br2eu_func_8019F6CC`): case-0 block `0x8019F70C` does
`lui a0,0x801A` (@F70C) + `addiu a0,a0,-6248` (@F710) -> cb =
0x801A0000-0x1868 = **0x8019E798 = cd_job_poll**, the same pre-open
poll cb submit5 uses. The sm6 cb (0x8019F220, addiu -3552) is armed
only in the post-open blocks (0x8019F76C/770, cases 0xa/0xb) — port
was already correct there.

Intermittency: `0x801FEBF4` usually still holds the prior job's valid
fd, so the premature sm6 lseek succeeds silently; the wedge needs a
release (`cd_pending_release` writes -1) to land in the arm->open
window — a one-IRQ-tick race, hence non-deterministic.

Fix `0f69a826`: case 0 -> `cd_job_slot_alloc(0x8019e798,0)`.

## Root cause — R33 (cd_file_open_wait)

Subagent audit of ALL `cd_job_slot_alloc(0x…)` sites vs generated
found one more mismatch, same class:

Port `game/cd.c` `cd_file_open_wait` (guest 0x8019eda8) armed
`0x8019e700` — an entry inside `br2eu_func_8019E6F0` that NO generated
code ever arms. Generated block `0x8019EE68`: `lui a0,0x801A` +
`addiu a0,a0,-5376` -> cb = **0x8019EB00 = cd_job_exec**.

Fix `8fa7ec57`: cb -> `0x8019eb00`, plus reordered the state stores
to match generated order (EE70 `sw s1,-36(s0)` -> s4[0]=2, EE74/78
`sw zero,4/8(s4)`, EE84 delay-slot `sw s3,-5136(at)` ->
0x801FEBF0=a0 all precede the jal).

## Audit coverage (subagent 10e9e27b)

All 16 port `cd_job_slot_alloc` sites checked against generated:
15 MATCH after R32+R33 (cd_chan_job_submit, cd_chan_job_pump,
cd_job_start_e, cd_submit_check x2, cd_job_submit5 x3,
cd_job_submit6 x3 post-fix, mc_issue x2, mc_file_cmd, plus
cd_job_exec's internal allocs). cb encoding rule: `lui a0,0x801A` +
`addiu a0,-N` -> cb = 0x801A0000-N.
  -6248 -> 0x8019E798 cd_job_poll
  -5376 -> 0x8019EB00 cd_job_exec
  -4052 -> 0x8019F02C cd_job_sm5
  -3552 -> 0x8019F220 cd_job_sm6
  -2956 -> 0x8019F474 cd_job_submit5
  -2356 -> 0x8019F6CC cd_job_submit6

## Supporting fix — debug-port survival (`198acf8e`)

The wedge sat INSIDE `psx_check_interrupts_at`, so the post-check
`debug_server_poll()` was unreachable and post-mortem RAM inspection
was impossible. `br2_irq_poll` now polls BEFORE the IRQ check and
`svc_call` polls at entry (clean-C svc retry loops never reach
br2_irq_poll). Verified: :4740 debug port stayed responsive through
the stall window on the old binary's successor build.

## Verification

- :4740 on R32 binary: frame ~95k+, zero stalls, save drain wrote
  card1.mcd+card2.mcd cleanly through the previously-wedging path.
- :4741 on R32+R33 binary: boot card-check flow (gs11) exercised;
  save_write_probe reached memcard_file_flow but did not land an
  mc_data_write transaction (menu navigation incomplete — probe
  limitation, not a crash).
- Wedged specimens :4731/:4732 killed.
- mc_file_cmd coverage confirmed COMPLETE: guest 0x8019FD94 is
  `addiu sp,sp,0x50` (epilogue) — the port's 0x8019fb9c-0x8019fd94
  range is the whole function. The "second open-wait loop" the audit
  flagged at 0x8019FE58 lives in `br2eu_func_8019FE1C`, a SEPARATE
  guest function (own entry, jal 0x801A0270=bios_tramp_b045 /
  0x8019FA6C=cd_xchg_fec24 prologue) that is not in clean_table and
  therefore runs the faithful generated body — no port gap.
