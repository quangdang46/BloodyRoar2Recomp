# Guest-frame fidelity audit — sizes, offsets, arg5+ staging (R34–R38)

Audit of every `br2_guest_frame(N)` reservation and every
`br2_call_clean`/`br2_call_generated`/`call_guest4` stack-arg staging
site, verified byte-exact against the generated recompiled guest code
(`generated/SLES_017.22_full_*.c` prologues `addiu sp,-N` and sp-relative
accesses).

## Mechanism

`br2_guest_frame(size)` (`src/clean_bridge.c:436`):
`ns = (sp - ((size+15)&~15)) & ~15`; returns `ns` (= post-prologue `$sp`
when `size` is 16-aligned). Two skew cases:

- **size < real frame** → port under-reserves; nested generated calls
  overwrite the port's locals (the R31 wild-jr class).
- **size ≡ 8 (mod 16)** → reservation rounds UP 8; `fr` sits 8 below the
  guest's true post-prologue `sp`, so every `fr+X` access needs a `+8`
  skew to land on guest `sp+X`.

Arg5+ staging keys off **live `gpr[29]`** at the call, so the skew does
NOT break outgoing arg slots — only absolute buffer offsets matter.

## Fixes landed

| Commit | Site | Bug |
|---|---|---|
| `8843369f` R34 | `memcard_block_verify` (menu.c) | frame 0x80 → real 0xA8 |
| `c338bfb2` R35 | `sprite_slot_commit` 0x20→0x38, `heap_record_emit` 0x10→0x50 | wrong sizes |
| `d9947986` R36 | `cd_dir_read` 0x10→0x40 (+s1p quirk), `cd_chan_job_pump` 0x60→0x90, `cd_file_load_sync` 0x10→0x28 | wrong sizes |
| `c9eeabb0` R37 | `cd_file_load_sync` buf fr→fr+0x10; `memcard_block_verify` gbuf fr→fr+0x10; `heap_record_emit` count cell fr→fr+0x20; `cd_dir_read` cmd fr→fr+0x10, resp fr+8→fr+0x18, `$s2=1` unconditional (guest delay-slot @0x80195948) | right size, wrong offsets |
| `1bac6244` R38 | 8-mod-16 skew class, 9 sites: `mc_op_dispatch_b` (real frame 0x58 not 0x60 — only real-exposure: buffers cross BIOS boundary), `print_dispatch_selfdesc`, `system_config_menu_b`, `cd_stream_mode_init`, `save_flow_state_machine`, `memcard_block_verify` (gbuf →fr+0x18), `vec3_step_toward_spd`, `spr_rect_frame_emit` (generalized `roff = 0x10 + skew(frame)`), `scene_emit_xform` (sp base +8) | missing +8 skew |

## Verified clean (no change needed)

- All 16 `cd_job_slot_alloc` callback args byte-exact vs generated
  (`proof/job_slot_cb_arg_wedge.md`, commits `0f69a826`/`8fa7ec57`).
- 78-site `br2_guest_frame` size sweep: every remaining site exact.
- ~60 offset-audited sites MATCH, incl. full drain chain
  (`memcard_file_flow` 0xf8, `mc_data_write` 0xF0, `mc_data_read`
  dynamic 0x40+asz, `mc_file_cmd` 0x50, all state machines).
- arg5+ staging: all 8 explicit staging sites MATCH (waypoint_jal ×8,
  `fighter_trail_emit`, `BR2_TAG5/7`, `cd_busy_wait`, `FUN_8018b100`
  fallback, `bind_jal` announce/hud paths).
- Intentional arg-staging scratch frames (NOT bugs): `fighter_trail_emit`,
  `NM`/`BR2_TAG*` macros, `FUN_8018b100`/`FUN_80195370` bind.c wrappers —
  callee runs faithful generated code; the 0x20 reservation is just the
  outgoing-arg window.

## Residual (runtime-only, not statically verifiable)

Dynamic jalr/vtable call targets with unknowable arity:
`dev_cmd_seq`/`dev_cmd_round_dispatch` drain callbacks (`*0x801BE7A0/A4`,
`*0x801C0000+idx*4`, `*0x801BE780`), `SCN_CALL` scene callbacks,
`gpu_invoke` table calls, battle.c `fn_g` sites. Correct iff targets
take ≤4 args or guest staged equivalently. Instrumentation path if a
stall ever points here: snapshot `gpr[29]`+`sp+0x10..0x28` around dynamic
calls, diff vs oracle (peer `w60:p21` owns; agreed not to build
speculatively).

## Soak coverage at audit close

- `:4740` arcade+save-drain: >1.5M frames, periodic clean drains
- `:4741` boot card-check cycle: 49+ clean drain cycles on R38 binary
- `:4742` versus mash (`A4_RESET=1`): >900k frames, matches cycling
