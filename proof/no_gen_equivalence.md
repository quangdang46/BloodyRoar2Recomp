# No-generated build equivalence proof — SLES-01722

Branch: `agent/devin-fb-nogen` (commits `4c592e54`, `8ede649c`, `3eebc80e`)
Binary: `build-nogen/BloodyRoar2_Recompiled` (Release, PSX_DEBUG_TOOLS=ON,
`-DBR2_NO_GENERATED=ON`, 15 MB — generated/ C fully excluded)

## What the build is

`BR2_NO_GENERATED` makes `psxrecomp_add_game_runtime` take a
`GAME_CLEAN_BACKEND` path: `src/clean_backend.c` registers a
`PsxGameBackend` whose `dispatch_compiled` always returns 0, so every
unported text address falls through `clean_game_text_miss` into the
faithful dirty-RAM interpreter. `is_function_entry` serves the frozen
`k_psx_game_dispatch` key column (3253 entries) so precise-IRQ handoff
semantics are identical to the generated build. Clean ports
(`game/*.c` + `src/clean_table.c`) are unchanged and still run first via
`clean_try_dispatch`.

## Instrumentation (peer request)

- `g_dirty_ram_text_miss_dispatches` + per-PC `tm_hits`: dispatch-entry
  clean-text-miss counts (entry-side signal; misses internally chained
  callees).
- `g_dirty_ram_text_insns` + `g_dirty_ram_text_page_insns[512]`:
  per-RETIRED-insn counts for PCs inside
  `[g_text_image_lo, g_overlay_region_floor)`, plus a 4 KiB-page
  histogram — the true interp-volume signal, exposed as `text_insns` /
  `text_pages` in `dirty_ram_stats`.

## Results

| Path | Build | Result |
|---|---|---|
| fb_audit gameplay phases (attract→title→mode-menu→arcade entry/fight/post-arcade) | no-gen :4596 | all phases reached, `gen_fallback_full` n/a; state tuples identical to gen build (peer :4610) |
| Arcade fight sustain | no-gen :4596 | frames advanced ~114 fps, `insns_run` grew to 20 M |
| Options battle-type=4 latch | no-gen :4596 | `options_bt4_probe` 9b=4 via edge spam; TRIANGLE (0xefff) exits options, 9b preserved |
| Versus battle-type=4 FIGHT | no-gen :4596 | `gs=8 ph=8`, frame 38623+, ~114 fps, `insns_run`=32.6 M |
| **text_insns (game-text insns interpreted)** | no-gen :4596 | **0** across all of the above |

`text_insns=0` means every executed game-text instruction ran through a
clean port; the entire interpreter volume is BIOS/kernel low-RAM
(pad poll, trampolines, self-modifying stubs). In the generated build
`gen_fallback_full` was already 0 on every audited path — the generated
C was dead code on all exercised routes in BOTH builds.

## Extended surfaces (unlock-all + memcard, :4621)

- `br2.enhancement.unlock-all` enabled via `build-nogen/mods/state.toml`
  (local bundled manifest patched to a `game_id="*"` target — our disc
  rip's sha256 differs from the shipped manifest's). Verified live:
  `0x801C124C/1242/1228/1254` all read `0xFFFF`.
- `--memcard-dir /tmp/br2-memcard` active for card-present paths.
- Full versus round completed on no-gen (fight ~7k frames, round end,
  return to char-select): `text_insns` remained **0**.

## Residual unexercised surfaces (text_insns tripwire)

memcard save/load dialogs (`mc_slot_action` case-4 needs real card
flags), endings/results variants, boss stages, versus battle-types != 4,
2-player versus, unlocked bonus content (Gado/Shen Long movesets, custom
options pages, movies/pictures gallery). Peer lanes :4612 (sustain) /
:4613 (auto-relaunch) run the instrumented binary; any `text_insns>0`
localizes via `text_pages`.

## Launch note

The no-gen binary is cwd-sensitive: launch from `build-nogen/` (or pass
absolute `--game`/`--disc`); it exits silently if the game config's
relative `disc` path cannot resolve.

## Zero-interpreter milestone (post kernel-bless patch3 + OpenBIOS gate)

Two follow-on fixes removed the last interpreter volume (previously
BIOS/kernel low-RAM only, `text_insns` was already 0):

1. `4250c6b8` — kernel bless patch 3: 6 runtime-installed words baked into
   `openbios.bin` (LOCAL PATCH 3, `bios/OpenBIOS.toml`). `kernel_bless`
   mismatch 9 -> 0; the ~90 M-insn call-gate stub hotspot went native.
2. `c3b3bd5e` — emitter `psx_bios_try_native_call_stub` gained the
   OpenBIOS A0/B0/C0 gate shape (`addiu t0,zero,imm ; jr t0 ; nop ; nop`,
   byte-guarded, fails closed to interp). Covers the residual 0xA0/0xB0/0xC0
   vector-gate interp calls.

### Verified live (build-nogen, fresh emitter, patched openbios.bin)

| Instance | Surface | Result |
|---|---|---|
| :4624 | versus rounds + memcard-dir + unlock-all, f50k+ (`versus_fight_mash`, multiple LEFT FIGHT cycles) | `insns_run=0`, `blocks_run=0`, `text_insns=0`, `per_pc=[]` |
| :4624 | steady-state counters | `kernel_bless` clean=208 mismatch=0 native_hits=6.5M; `dispatch_stats` static_hits=9.7M miss_total=0; `gen_fallback_full` total=0; `dirty_reject_log` total=0; `overlay_loader` inactive |
| :4621 | arcade mode vs AI (`arcade_fight_mash`), LEFT FIGHT gs8/ph3 f10k+ | `insns_run=0`, `text_insns=0` |

`insns_run=0`/`blocks_run=0`/`per_pc=[]` means the dirty-RAM interpreter
executed **zero instructions** — not merely zero game-text insns. Every
exercised dispatch resolved to clean C, recompiled OpenBIOS, or
kernel-blessed native code. The no-gen binary links no generated game C
(`BR2_NO_GENERATED=ON`, zero `br2eu_*` symbols), so there is no generated
fallback to hide behind: an unported executed path would necessarily show
up as interp insns.

### Caveat found during verification

Peer fleet initially showed `insns_run=6.6M` residual — root-caused to a
STALE `psxrecomp-bios` emitter binary (regen reproduced pre-gate
dispatch; per_pc held only 0xA0/0xB0/0xC0 stub rows at 2 insns/hit).
Emitter rebuild -> regen -> `grep -c 24080000 generated/OpenBIOS_dispatch.c`
is the required sequence; entry count alone does not prove regen picked up
template changes.

## Guest-space-pointer audit (host-arith SIGSEGV class)

Two latent wild-store/crash bugs of the same class were found by auditing
host-pointer arithmetic on values that are actually guest-space addresses:

1. `bcb9ecd0` — `battle_hud_draw` (battle.c ~2618): `w0[t8*0x30+CONST]`
   stores used host-pointer arithmetic on `w0`, a guest-register value
   (init NULL, advanced `w1+6` in guest units). Guest relied on 32-bit EA
   wraparound into the `0x801F4F9C` HUD table; host arith produced a
   ~-2.1 GB wild store (`0x3801F505C`). Fixed via
   `br2_gaddr(w0) + idx*4` -> `guest_at(...)`, matching generated
   `read_word` wrap semantics. Found via peer native_bt on :4623
   versus-nav SIGSEGV.

2. `7f08adc8` — `particle_burst_update` (battle.c:14169): `pos` arrives
   guest-space (`br2_gaddr(mat)` from `fighter_trail_emit`, or guest regs
   via fnmap 0x801365a4) but was cast `(uint32_t*)(uintptr_t)pos` straight
   into `gte_rtps_xform3_t`, which host-derefs `rm[]` (the save.c caller
   passes `guest_at()` results — the established convention). Latent
   SIGSEGV on any active particle slot (`_DAT_801f04bc>0`, `*slot!=0`);
   unreached in soak to date. Fixed to `guest_at(pos)`.

### Sweep coverage

- All `(TYPE*)(uintptr_t)EXPR` casts in `game/*.c` where EXPR is not a
  `&DAT_`/`g_DAT_`/`guest_at`/`guest_of`/`br2_gaddr`/`guest_ptr_addr`
  expression: ~30 sites, all verified safe — helpers
  (`guest_memcpy`, `gpu_rect_bounds_dbg`, `gpu_prim_pkt_build`,
  `spr_slot_pkt_submit`, `sprite_rect_pkt_fill`, `cd_arg_ptr`,
  `task_node_alloc`/`task_node_free`, `str_len`, `strchr_bounded`,
  `mem_move`, `u16_step_toward`, `angle_pair_rotmat` callers) either
  resolve via `guest_ptr_addr()` dual-form or receive already-host
  pointers (`&DAT_x`, `guest_at()` results, stack arrays).
- Pointer-typed `guest_at(VAR)` args: only `pending_gate_guest` /
  `pending_action_gate` wrappers — both correctly translate a `uint32_t`
  guest address before calling the host-pointer `pending_gate`.
- `= (TYPE*)0x0` NULL-init-then-arith: only the fixed `w0` site.
- Remaining known-risk surface (deferred, crash-driven): `&DAT_x + idx`
  transliteration idiom (~463 sites) — host arith equals guest EA
  semantics for all valid guest states; diverges only on corrupt state
  (loud SIGSEGV or adjacent-heap read). Not mass-converted.

## Residual interp observation — :4626 2P-mode lane (bounded, one-shot)

At ~f97k the 2P-mode lane (`mode_monitor row3`, dual-pad mash) recorded a
single bounded interpreter burst: `insns_run=48172`, `blocks_run=40413`,
`text_miss_dispatches=40413`. All per_pc rows cluster at phys
`0x001Axxxx`/`0x0017D3xx` (guest `0x801Axxxx`/`0x8017D3xx`) — above the
kernel bless window `[0x500,0x4BA0)`, i.e. game-space code reached via
text-miss dispatch, consistent with a runtime-installed module/overlay
path (rule 18: install-at-runtime RAM is interpreted, faithful).

Counters froze at 48172 across the next ~6k frames (f97k→f103k) while
gameplay continued (`gs=8 dat1=8` fight state live) — a one-shot event,
not steady-state interp. The other four lanes remained literal
`insns_run=0`/`blocks_run=0`/`text_insns=0` throughout
(:4621 arcade f231k, :4622 versus f89k, :4624 versus+bt-sweep f303k,
:4625 options f159k at time of observation).

Interpretation: 2P-mode entry exercised a code path (likely a
mode-specific module or coroutine segment) absent from `fnmap.c`'s
~1,905-entry clean table — dispatch fell back to dirty-RAM interp for
that segment, executed it once, and returned to the native path.
Correctness unaffected (interp is faithful); coverage gap is bounded
and mode-specific. If the burst recurs per 2P match it would indicate
a hot unported loop worth porting; single-shot init/module-load is
acceptable residual.

### :4626 recurrence detail (updated)

The burst is NOT one-shot — `insns_run` resumed growing after a frozen
window: 48172 → 52176 → 60184 across ~3 min of continued 2P-mode play
(~90 insns/sec steady leak, vs ~0 on all other lanes). per_pc refinement:
the hot PCs are **interior blocks** of the GPU packet op-handler region —
phys `0x001AD7D0-0x001AD808` sits inside `op_ctx_fc_set`
(0x801ad6f0..0x801ad810) and phys `0x001AD9B4-0x001AD9D0` inside
`op_gp_deref_store14` (0x801ad994..0x801ad9d4). Neither region is in
`clean_cps.map`. Interpretation: the GPU op-walk dispatch reaches these
handlers at interior/non-entry addresses (op-table jump targets or
shared tails), so `fnmap` entry-dispatch never fires and dirty-RAM interp
executes them — a real but small coverage gap exercised only by the 2P
fight's opcode mix. Porting path: add the interior entry PCs to fnmap
(or fix the op-table dispatch to enter at function heads).

### :4626 burst — ROOT CAUSED + FIXED (39b006ec)

Root cause refined: **104 of 172 generated functions in the
0x801ADxxx op-handler region were absent from `fnmap.c` entirely** —
not just interior PCs. The op-table dispatches at block-leader PCs
that had no fnmap entry, so every packet op walk fell into dirty-RAM
interp for those handlers (~90 insns/sec steady).

Fix: clean-ported the 7 hottest leaf handlers into `game/gfx.c`
(`op_deref14_gate_hadd` 0x801ad7cc, `op_dword_add4_ret` 0x801ad7fc,
`op_hsub_to_deref14` 0x801ad9bc, `op_hsub_hstore` 0x801ada58,
`op_idx_byte_copy` 0x801adcf4, `op_idx2_hsub_hstore` 0x801ade0c,
`op_idx_hadd_hstore` 0x801ae2b8), added fnmap entries + extern decls +
renames.map rows, regenerated `src/clean_table.c` (2761 wrappers).

Verified on relaunched :4626 (new binary): `insns_run=0`,
`blocks_run=0`, `text_miss_dispatches=0`, `dispatch_stats
miss_total=0` with 6.5M+ static hits within ~10k frames of 2P-mode
play — burst eliminated. Remaining unported funcs in the region are
cold; the 104-func gap is tracked as residual coverage debt, exercised
only if their specific opcodes appear.

### Residual decode notes — 4 cold op-handlers (deferred, needs live lane)

Decoded from `generated/SLES_017.22_full_53.c`; all four are
CPS-split multi-block functions (prologue saves s0=a0/ra, `jal
0x801AD284` shared helper, continuation block resumes mid-function) —
NOT self-contained leaf handlers, so a clean-C port must reproduce the
call+resume ABI or go through the `cpst_` CPS-transliteration path.
Deferred because :4626 is down (no live 2P lane to verify against)
and the interp fallback is faithful — porting unverifiable multi-block
CPS continuations risks a subtle mis-port worse than the ~90 insns/sec
cold interp it replaces.

- `0x801AD788` (48B, 2 blocks): `v=ld32(ld32(gp+0x4c)+0x14)`; `bltz v`
  → `0x801AD7B8` tail else `0x801AD7A0`: `*a1 = lhu(a0)+ld32(gp+0x50)`,
  return sum. Sibling of `op_deref14_gate_hadd` (0x801ad7cc) with
  INVERTED branch polarity (bltz vs bgez) and lhu vs lh.
- `0x801AD7B8` (20B, 1 block): `*a1 += 4; return stored` — identical
  body to `op_dword_add4_ret` (0x801ad7fc); reached as 0x801AD788's
  bltz target AND as its own dispatch entry.
- `0x801AE96C` (92B, 2 blocks): frame+save, `a0=ld32(a1)` then
  `jal 0x801AD284`; continuation `0x801AE988` does gp-deref table
  walks (`ld32(gp+0x4c)`, `lh(s0+4)`, `ld32(+8)`).
- `0x801AE9C8` (88B, 2 blocks): same prologue/jal-0x801AD284 shape;
  continuation `0x801AE9E4` table-lookup chain (`ld32(gp+0x4c)`,
  `lh(s0+2)`, `ld32(+8)`, `lh(s0+4)`, index<<2 deref).

## Versus-mode wedge family — forensics + heap_serialize fix (fea2eace)

Three simultaneous live wedges across both builds (:4622 no-gen f88901,
peer :4623 no-gen f151945, peer :4615 gen f137192) — all versus-mode,
all IRQ-storm-correlated, all identical signature: a `call_guest*`
dispatch through a record/table whose fn field held a data value,
fail-fast parked at pc=0 on the IRQ stack (sp=0x801FFFB0,
ra=0xBFC06694). Three DIFFERENT wild-call sites:

- **:4622** — `prim_list_gte_invoke` record walk (battle.c:13114
  `call_guest4(rp[3],rp[2],prim_a1,a2,rp[1])`): ~48 valid
  `prim_emit_*` callbacks then `fn=0x1385DAFC`. Value absent from all
  guest RAM + scratchpad post-mortem except kernel low-mem 0x80000040 —
  consistent with host-stack garbage, not guest data.
- **:4623** — `per_side_setup` (menu.c:4942) dispatch table
  `0x801b1774 + s8(DAT_1f800098)*4`: `fn=0x00D400D4`. Verified
  0x00D400D4x6 at 0x801b17f4-0x801b1808 is NORMAL game data (identical
  on healthy lanes) — the scratchpad char-index byte held ~0x20-0x25,
  out of the 0-8 valid range produced by every in-tree writer
  (menu.c:2137/3615/3618, game.c:2831). Upstream bad-byte writer TBD
  (peer armed wtrace on :4627).
- **:4615** — after `desc_frag_op_dispatch` x4: `fn=0x06000000` (GPU
  command word) with a0=0x1F8002F8 scratchpad — third distinct site.

### heap_serialize scr[] overflow — FIXED (fea2eace)

`heap_serialize` (menu.c:16803, guest 0x8016b7c0) stages emit records
in `uint32_t scr[128]` (32 x 16B) but `emit_n` was **unbounded**: a
serialize pass emitting >32 records made the trailer copy loop read
past the host stack buffer and write host-stack words — including
host-pointer low-32 halves — into guest emit-record fn fields. A
poisoned fn then dispatches wild via `call_guest4` -> pc=0 park,
exactly the :4622 signature (0x1385DAFC is a plausible arm64 user
pointer low word). Versus-mode heap_serialize passes (larger character
data) are the suspected trigger; rarity matches the observed wedge
rate (~3 per ~1M frames).

Fix: `HSER_SCR_CAP=32` guard on all emit sites (B7C0_EMIT macro + the
tag-0x01000000 double-emit path), overflows traced via
`decomp_trace_record` tag 40 instead of smashing the host frame.
Valid runs never exceed the guest's own 16-entry staging bound, so no
faithful behavior changes. Both `build/` and `build-nogen/` rebuilt;
:4622 relaunched on the fixed binary (versus_fight_mash driving).

Status: candidate fix for the :4622 class — unproven until a lane
survives past the previous wedge horizon or tag-40 fires. The :4623
(bad index byte) and :4615 (desc-frag record) classes remain open;
shared trigger environment is the versus CD-IRQ storm driving
IRQ-stack callback walks.

## Versus wedge — per_side_setup OOB dispatch ROOT-CAUSED (byte-exact)

Follow-up forensics closed the :4623/:4624/:4627 class end-to-end.
All three frozen specimens share one mechanism, verified against the
generated guest code (`generated/SLES_017.22_full_*.c` in br2-recomp):

1. **Writer** — `hud_state_machine` @0x8016e21c (game/save.c:5548
   mode2sel, :5525 mode0body tail194; `g = guest_at(0x1f800000)`)
   stores `g[0x98] = *(uint8_t*)guest_at(0x801f4770 +
   to_s16(g[0xa4]))`. Guest instruction verified: `0x8016F1B4:
   sb $v0,0x98($s5)` with `$v0 = lb 0x801F4770+s16($g+0xa4)`. The
   versus tally/results state machine (called from
   battle_flow_state_machine case 0xb, menu.c:961
   `hud_state_machine(1)`) writes scratchpad+0x98 every match tally.

2. **The bad byte** — `0x801f4770` is the 11-entry versus picker
   table (picker_table_shuffle fills `tab_b[n]=n%9`, n<11, and
   resets `ctx+0xa4=0` — but only via `mc_slot_action`, reached
   through `mc_pad_button_handler` on MENU selection, NOT on versus
   rematch). Frozen lanes' `g[0xa4]` = 0x14 (:4623/:4624) and 0x10
   (:4627) index PAST the 11 entries into the bitmask region at
   `0x801f4780` = `{80,00,40,00,20,00,c0,00,08,04,02,00,e0,00,01,00}`.
   `a4=20` → byte `0x20`; `a4=16` → byte `0x80` — EXACT match to the
   frozen `0x1F800098` values on all three specimens.

3. **The consumer** — `per_side_setup` @0x801358e8 (menu.c:4942)
   computes `t = 0x801b1774 + s8(0x1f800098)*4; fn = MB32(t);
   call_guest(fn,...)`. Verified faithful: generated code has NO
   bounds check. Table idx 32-37 = `0x00D400D4` (the wild fn/addr in
   wild_tcb_ring). The tally byte survives to phase-6 battle init
   because `select_phase_update`'s `ctx[0x98]=vb` rewrite is gated
   on `!ctx[0x9b]` — versus keeps `0x9b`=battle-type nonzero, so the
   gate is closed during versus.

4. **a4 accumulation** — `g[0xa4]` grows +1 per tally call while
   `sp24[0xe4] >= sp20[0xe4]` (side round-win counters, verified
   faithful vs generated sltu at 0x8016E434). Live :4629 trajectory:
   7→8→9→10→11→12 across versus AND gs2/gs0/gs4 transitions, never
   resets within a session; resets only on full exit
   (game_globals_reset / picker_table_shuffle). Frozen specimens at
   a4=16/20 ≈ 10-16 chained matches — matches wedge latency
   (f130-170k).

### Fidelity resolution — faithful latent guest bug (high confidence)

Exhaustive `a4`-writer audit (every `guest_at(0x1f8000a4)` /
`+0xa4` store site in game/*.c):

- `picker_table_shuffle` (save.c:1923 `*(int16_t*)(a0+0xa4)=0`) —
  the ONLY gameplay reset. Reached solely via `mc_slot_action`
  (save.c:2025), which is called only from `mc_pad_button_handler`
  (save.c:1724/1736/1745) and `dialog_sel_dispatch_wide` case-1
  (save.c:5644/5647). `mc_pad_button_handler` fires only inside
  `attract_menu_dispatch` mode-select (menu.c:2854-2905, btn 1-5)
  and the system-config menu — i.e. on MODE ENTRY, never mid-versus.
- `game_globals_reset` (game.c:1376) — boot only (game.c:837).
- `select_confirm_handler` (menu.c:3693, char-confirm) does NOT
  touch a4. `select_phase_update` copies a4→a2 but never resets.
- Versus tally→rematch path (`battle_flow_state_machine` case `'\v'`
  → `hud_state_machine(1)` → DAT1=2 → phase-2 → `per_side_setup`)
  goes straight back to battle — no char-select, no mode-select,
  no a4 reset leg exists in the versus rematch cycle.

Conclusion: with every link verified byte-exact against generated
guest code AND no a4-reset reachable from the versus rematch path,
the accumulation is faithful. Real HW versus rematch-spam hits the
same OOB after ~16 chained matches — a genuine latent PS1 bug, not
a port gap. The soak driver's auto-remash simply reaches it far
faster than a human. Faithful reproduction is correct per the
faithful-core rule; the "fix" for soak stability is driver-side
(occasionally exit/re-enter versus to reset a4), not a game-code
patch. Residual uncertainty: a versus post-match-winner/options
screen that routes pad input through `mc_pad_button_handler` would
reset a4 — none was found in the versus flow (vs_confirm_*/
hud_state_machine carry no such call), but a Beetle-oracle versus
soak remains the gold-standard confirmation.

### :4615 fn=0x06000000 — RESOLVED: same consumer family, s8 sign-extension

The third wedge specimen (:4615, GEN build f137192) showed `fn=
0x06000000` after `desc_frag_op_dispatch` x4. Its preserved dump has an
empty call_ring, but the wild-fn value is now explained byte-exact:

**`per_side_setup`'s index is SIGNED.** menu.c:4938 computes
`t = 0x801b1774 + s8(0x98)*4` — bytes >=0x80 index BACKWARD into the
u16-pair struct data below the table. EXE dump of the reachable window
(s8 -128..+127) shows `0x801b1774-112*4 = 0x801b15b4 -> 0x06000000`
EXACTLY — i.e. `0x98 = 0x90` (or 0xDA) produces :4615's wild fn.

**There is a SECOND consumer with the same bug.** `player_light_apply`
@0x8012ecbc (battle.c:657) dispatches `0x801b140c + s8(0x98)*4`
EVERY FRAME during battle — it fires long before per_side_setup's
phase-6 init. For 0x98=0x20/0x40 its OOB reads land on pointers into
the versus UI string region (0x8011fa14 -> "2P_UP"/"FIXED"/"RANKING"
strings) — calling string data as code, same crash class.

**Byte -> wild-fn map (both consumers, from EXE):**

| 0x98  | player_light_apply | per_side_setup |
|-------|--------------------|----------------|
| 0x20  | 0x8011fa14 (str)   | 0x00D400D4     |
| 0x40  | 0x8011fa38 (str)   | NULL (safe)    |
| 0x80  | 0x018d0018         | 0x01000000     |
| 0x90  | 0x01f87820         | **0x06000000** |
| 0xDA  | 0x000000a0         | **0x06000000** |
| 0x50  | **0x06000000**     | 0x00320064     |
| 0x6A  | **0x06000000**     | 0x003f003f     |
| 0xC0  | 0x88c880d0         | 0xfffffe00     |

Live picker_table dump (:4628/:4629, 0x801f4770+160B): layout is
[0-10] shuffled picker, [11-15] zero, [16-47] bitmask
{80,00,40,00,20,00,c0,00,08,04,02,00,e0,00,01,00}x2, [48-58] second
shuffled table (0-10), [59+] zeros. So picker_table[a4] can only
produce {80,40,20,c0,08,04,02,e0,01,00} — it CANNOT produce
0x90/0xDA/0x50/0x6A.

**Implication for :4615:** fn=0x06000000 requires 0x98 in
{90,DA,50,6A} — outside the picker_table OOB set.

**Complete 0x98-writer census** (every store to scratchpad+0x98 in
game/*.c):
1. `game.c:2831` — boot init, writes 0.
2. `save.c:5525/5548` — hud_state_machine tally,
   `g[0x98]=picker_table[a4]` (a4-indexed; OOB bytes limited to the
   bitmask set above).
3. `save.c:3302` — select_phase_update `ctx[0x98]=vb`; vb is the
   unbounded `picker_table[a4]` byte when `ctx[0x9c]!=3`, else the
   bounded `tblB[a4%8]` read — either way a4-capped => small.
4. `menu.c:9052` — battle_frame exit `MW8(0x98, B36_8(0x30))`;
   frame+0x30 = ctx+0x18 (ctx=frame+0x18, T=frame+0x40, ctx record
   array aliases T via ctx+0x30i+0x28==T+0x30i). A battle-context
   byte written by callees — NO range bound. Fires once per
   battle_frame exit (ret==0 path).

Under the driver-side a4-capper writers 2+3 are neutralized, leaving
**menu.c:9052 as the only unbounded producer** — matching peer's
deduction that any high-byte 0x98 write under the capper fingers the
battle_frame +0x30 store. ctx+0x18's value range is unknown
statically (char/stage id, counter, or pointer fragment all
plausible); if it is a pointer low-byte, 0x90/0xDA/0x50/0x6A are all
reachable — :4615 needs no a4 involvement at all. The wedge family
thus has (at least) two faithful producer bugs feeding the same
faithful unchecked-s8-dispatch consumer bug.

### Live writer attribution (:4629, gwatch 0x1F800098 len=1, armed from boot)

First caught writes under the a4-capper (host RIP -> atos on
build-nogen/BloodyRoar2_Recompiled, slide 0x102998000):

| seq | frame | old->new @0x98 | rip (host) | symbol |
|-----|-------|----------------|------------|--------|
| 3260 | 137184 | 04 -> 06 | 0x102F60990 | **select_phase_update** (save.c:3302 `ctx[0x98]=vb`) |
| 3261 | 137232 | 06 -> 06 | 0x102EC3EE4 | **select_screen_tick** (menu.c sel_cursor store) |

Both ra chains root at battle_flow_state_machine (menu.c). Confirms
the census live: under the capper the only observed writers are the
two bounded producers; `store_pc=0xBFC205FC` is stale guest-pc
attribution (pending-window merge), host RIP is authoritative.
Adjacent 0x9D/0x9F churn attributed to post_battle_dispatch
(`MW8(battle+0x9d)`) + fighter_tint_fade — unrelated battle-state
bytes, previously misread as 0x98-adjacent noise.

Watch remains armed; any write with new-byte >= 0x80 (or in the
{90,DA,50,6A} wild set) is by elimination menu.c:9052
battle_frame-exit `MW8(0x98, B36_8(0x30))` = ctx+0x18.

### Sibling-site audit (s8-indexed fn dispatch)

Swept game/*.c for the dangerous idiom — sign/zero-extended guest
byte -> *4 -> MB32 -> call_guest/br2_call_clean/fn_lookup:

- `(x<<24)>>22` / `(x<<0x18)>>0x16` s8*4 idiom: ONLY the two known
  0x98 consumers (battle.c:657, menu.c:4938).
- vm.c EV dispatchers checked: ev4_branch_dispatch op&0x3f bound
  >=27 fail-path (bounded); ev6_guard_sync_dispatch is a switch
  (bounded); ev20_timer_dispatch op<5 bound.
- menu.c:10901 indexed_task_spawn idx&0x7f bound >=3; menu.c:7589
  idx<6 bound + result only compared not called; menu.c:15401
  s8(0x98)*8 row read is data-only (u16 coords, no dispatch).
- Remaining call_guest sites are vtable/struct-field loads
  (*(obj+off)) — memory-corruption class, not index-OOB.

No other scratchpad-byte->s8->fn-dispatch landmines found; the 0x98
pair appears unique. Audit stays crash-driven for anything missed.

### Generated-writer census (gap in clean-C census)

The game/*.c census above covers CLEAN ports only. Sweeping
generated/SLES_*.c for `sb +0x98` stores with scratchpad base:

| store PC | enclosing fn | fnmap | live impl |
|---|---|---|---|
| 0x80129488 | br2eu_func_80129450 | UNMAPPED | generated runs |
| 0x8014F190 | br2eu_func_8014CDD0 battle_frame | clean | menu.c:9052 |
| 0x80150664/688 | br2eu_func_8014F260 select_screen_tick | clean | clean |
| 0x8015A4E4 | br2eu_func_8015A1E4 select_phase_update | clean | save.c:3302 |
| 0x80166EE0 | br2eu_func_80166EB0 fighter_respawn_init | clean | clean |
| 0x80167524 | br2eu_func_80167330 battle_intro_flow | clean | clean |
| 0x8016F1B4 | br2eu_func_8016E21C hud_state_machine | clean | save.c:5525/5548 |
| 0x8017588C | br2eu_func_801757B8 players_ctrl_init | clean | clean |

`br2eu_func_80129450` (124B, CPS-split pair with thunk
0x80129444, adjacent to menu_stepper_state_advance) is a
CPS-iterated struct RESTORE into the scratchpad globals block:
phase 1 copies src->dst 16B per CPS iteration (self tail-jump via
cpu->pc=0x80129444, so no external jal xref exists — entry is
indirect); phase 2 (after jal 0x80128268) writes derived fields:
dst+0x06 = src+0x06-1 clamped to 599 if negative, dst+0x98 byte =
src+0x12, dst+0x99 = src+0x14, dst+0xA0 half = src+0x16. src is a
persisted RECORD struct (save-state / versus-options / memcard
record). src+0x12 is an arbitrary persisted byte — if the record
type is wrong or the field is a char/stage/option id wider than
picker_table, 0x90-class bytes are possible. NOT fnmap-mapped so
the generated body executes — fifth producer class invisible to
the clean-C census, prime suspect for :4615's 0x90-class byte.
It calls debug_server_log_call_entry(0x80129450), so the call-entry
ring on armed lanes gives free attribution if it ever fires.

### Producer narrowing (versus mode)

match_loop (menu.c:619-623) calls battle_frame() ONLY when
DAT_1f80009b==0 (arcade); versus (9b=2/4) routes battle_sides_commit
(menu.c:792). Therefore battle_frame's exit-store menu.c:9052
(ctx+0x18 -> 0x98) NEVER executes in versus — eliminated as the
:4615 producer (which was a versus wedge, fn=0x06000000 via
0x98=0x90/0xDA).

Completeness sweep: generated/ sh/sw stores at +152 (0x98) — only 5
functions, all physics/entity-struct writers (trig_vel_*,
hitbox tests); none reference the 0x1F80 scratchpad base. No
halfword/word writer overlaps byte 0x98.

Remaining versus-reachable 0x98 producers: a4-indexed writers
(hud_state_machine picker_table, select_phase_update tab_b — bounded
to {80,40,20,c0,08,04,02,e0,01}+zeros past idx63), select_screen_tick
(small values 01-08 observed), and br2eu_func_80129450 struct-restore
(src+0x12 — arbitrary persisted byte, the ONLY unbounded producer).
0x90/0xDA-class bytes are reachable ONLY via 0x80129450 => it is the
definitive :4615 suspect; fntrace armed on 0x80129444/0x80129450
across live lanes while options/versus-record flows are driven.

### 0x80129450 identification — victory/record-restore family

br2eu_func_80129450's phase-2 jal targets 0x80128268 =
victory_record_restore (clean menu.c:9901) — the same helper
stage_char_data_load @0x80129218 uses for its identical tail, and
it shares the fingerprint clamp (ret-1 -> +6, <0 -> 0x257). It
sits in the record cluster (victory_record_restore,
stage_char_data_load, engine_tables_restore, versus_stage_commit,
perm_table_apply): bulk-copy a persisted record, then restore
victory/versus fields into the globals block. The +0x98 byte is a
persisted record field.

Trigger hypothesis: versus rematch cycles skip it (zero fntrace
hits on :4629 across f236k, consistent with ret=-1 exits bypassing
the record-restore chain). Likely fires on match-end -> RESULTS ->
versus-record apply, VS-DATA load, or a specific stage/char-data
path — flows our instant-rematch drivers don't exercise.

### 0x80129450 ELIMINATED — dead code (peer proof)

The whole 0x80129248-family (head + CPS pieces incl. 0x80129450) is
UNREACHABLE in SLES_017.22: zero j/jal sites to any entry, zero u32
pointers into 0x80129200-0x80129500, no offset-table form, no
clean_table wrap. Siblings (versus_stage_commit, engine_tables_restore,
stage_char_data_load) all have direct jals; this is an orphaned
alternate loader. fntrace 0 across 5 lanes consistent. CANNOT be
:4615's producer.

### Reopened suspect class — computed block copies

Offset-census (sb/sh/sw at +0x98) cannot see memcpy/lwl-lwr block
copies or computed-dst stores. clean-C mechanism exists:
mode3_dispatch (save.c:2458, fn 0x8016325c) -> mode0
block_copy_ret_len (guest_memcpy dst=a0, len=*(a1+8)) / mode2
lzss_decode — file-load path used by save/continue/VS-DATA flows.
If a loaded record copies into the 0x1f800000 globals block,
0x98 takes arbitrary file bytes. gwatch-0x98 is the detector;
save/continue-load is the highest-value trigger once a real
card save exists (peer landed save blk but dirent registration
still failing — slot status stuck at 3).

### picker_table deep-OOB reachability (live read_ram map, :4628)

Byte-level map of 0x801f4770 region: legit table+bitmask idx0-58,
ALL ZERO idx~59-2047, NONZERO runtime data from idx~2048 (0x80-class
bytes present ~idx4096), sparse to ~8192. a4 grows ~+1/tally
(~1/6800f); :4629 hit a4=18 at f122k. Reaching nonzero region needs
a4>~2048 (~14M frames) — impossible in any lane lifetime; s16
negative-index needs a4>=0x8000. Picker OOB is a real latent bug
(bitmask 0x80/0xc0/0xe0 -> wild fns verified on BOTH consumer
tables) but CANNOT produce :4615's 0x90/0xDA at realistic a4.
Two-producer conclusion stands: a4-picker bug + unidentified
computed-copy/file-load writer for the 0x90-class byte.

### memcard_file_flow reached live (:4636, versus name-entry -> save dialog)

First real memcard dialog exercised end-to-end on the nogen build:
versus player_name_entry DAT1=0xf0 arm -> status_flag_cond_set ->
0x801c15f0=1 -> memcard_poll_frame (gs=5) -> memcard_file_flow(1)
-> stepper desc cb=0x80160598 on guest stack, sprintf'd
"SAVE TO MEMORY CARD SLOT 1 ?" -> "NOW SAVING TO MEMORY CARD
SLOT 1..." -> dlg_state 0x15 -> exited to gs=8 versus setup.

Pad decode for dialog masks (_DAT_1f80007c u16): SQUARE=0x0010,
CROSS=0x0040, TRI=0x0020, CIRCLE=0x0080 (0xe0 mask), START=0x0800
(no-op in dialogs), D-pad 0x0001-0x0400 range.

Result: NO dirent written — card1.mcd md5 unchanged, dir frames
all 0xA0-free, mc_cmds frozen at 190 (186 reads, zero write-phase
SIO cmds). mc_data_write's chan_job path returned early (op_rc
nonzero or versus-record save is check-only); versus-record save
did not produce a loadable file. continue-load remains blocked.

fntrace caveat confirmed live: the entire clean-C save flow ran
with fntrace total=0 — clean->clean fnmap calls never cross
psx_dispatch. fntrace can only see GENERATED-code entries; a
clean-ported restore path is invisible to it by construction.
