# Full source / function tree map — br2-recomp

Generated: 2026-12-04T01:08:47+00:00 by `tools/tree_map.py`.

This is the coverage map for the clean-room reconstruction. `game/*.c` is the deliverable clean source; `generated/` is the read-only recompiler oracle/fallback; `src/clean_table.c` is the regenerated guest-address dispatch table.

## Coverage snapshot

| Metric | Value |
|---|---|
| Clean-port units done | 3130 |
| Clean-port units todo | 0 |
| Coverage | 100.0% |
| Load-bearing clean_cps.map rows | 885 |
| game/*.c files | 63 |
| game/*.c functions | 2318 |
| renames.map entries | 1970 |
| fnmap.c entries | 1932 |
| clean_table wrappers | 2753 |
| generated br2eu_func_* unique | 3876 |
| generated alias bodies unique | 0 |
| generated dispatch case labels | 0 |

## Source tree map

| Path | Role |
|---|---|
| `game/*.c`, `game/*.h` | Clean C deliverable: gameplay, CD, save, menu, battle, gfx, VM, resolution, recon ports |
| `game/renames.map` | Guest address → canonical clean name authority |
| `game/fnmap.c` | Auto-generated guest address → host function map |
| `game/clean_cps.map` | Guest continuation/piece addresses → CPS/CPS-continuation clean bodies |
| `src/clean_table.c` | Auto-generated clean dispatch wrappers; regenerate only |
| `generated/SLES_017.22_*` | Read-only MIPS→C oracle/fallback; never hand-edit |
| `psxrecomp/` | Faithful PS1 runtime: CPU, memory, GPU, SPU, CD-ROM, DMA, IRQ, debug server |
| `tools/` | Runtime probes, mode sweeps, progress/tree-map generators |
| `proof/` | Audit/verification evidence per subsystem and session |

## Remaining CPS frontier by guest band

| Band | Rows | Top owner files | Top clusters |
|---|---|---|---|
| 0x8012xxxx | 1 | display_modes.c (1) | ptr_table_80122170 1 |
| 0x8015xxxx | 2 | game.c (2) | cd_file_read_seq_b 1; cd_chan_attr_issue 1 |
| 0x8018xxxx | 32 | recon_8019.c (32) | cd_file_load_sm_cps 25; cd_read_issue_cps 7 |
| 0x8019xxxx | 732 | recon_8019.c (421), cd.c (167), gfx_gpu_d06.c (32), gfx_gpu_d02.c (30), gfx_gpu_d03.c (29) | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_job_exec 50; cd_job_poll 43 |
| 0x801Axxxx | 118 | recon_8019.c (77), w5_e01.c (23), cd_chan_init.c (18) | cd_cmd_rx_state_default 34; cd_chan_cmd_pump_cps 22; cd_hw_chan_tail_cps 17; cd_hw_chan_release_all 12; cd_channel_main_init_cps 8 |

## game/*.c file map

| File | LOC | Fns | Done | Todo | CPS rows | Top remaining clusters |
|---|---|---|---|---|---|---|
| recon_8019.c | 18072 | 45 | 546 | 0 | 530 | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39 |
| cd.c | 11912 | 322 | 476 | 0 | 167 | cd_job_exec 50; cd_job_poll 43; cd_intc_dispatch 20; cd_chan_slot_set 20 |
| gfx_gpu_d06.c | 768 | 4 | 34 | 0 | 32 | gpu_image_transfer_dma 28; gpu_command_words_send 4 |
| gfx_gpu_d02.c | 595 | 4 | 30 | 0 | 30 | gpu_callback_state_flags 22; gpu_callback_descriptor_match 5; gpu_callback_dispatch 2; gpu_callback_resume_next 1 |
| w5_e01.c | 782 | 4 | 30 | 0 | 30 | cd_hw_chan_release_all 12; gpu_state_patch_submit_3w 7; cd_cmd_rec_arm_extent 7; cd_cmd_rec_arm_op 4 |
| gfx_gpu_d03.c | 635 | 4 | 29 | 0 | 29 | draw_env_timing_status_store 11; draw_env_timing_span_clamp 10; draw_env_timing_interpolate 6; draw_env_timing_axis_limit 2 |
| cd_cps_tail.c | 599 | 1 | 22 | 0 | 22 | cd_mc_tail_cps 22 |
| cd_chan_init.c | 628 | 4 | 20 | 0 | 19 | cd_hw_chan_tail_cps 17; cd_chan_full_init_cps 1; cd_hw_chan_init_cps 1 |
| w5_e00.c | 490 | 5 | 17 | 0 | 17 | cd_kobj_b56_commit 6; cd_kobj_b57_commit 6; cd_kobj_param_copy 3; cd_kobj_mcall_58 1 |
| gfx_gpu_d07.c | 121 | 2 | 3 | 0 | 3 | vec3_s32_h_normalize_store_tail 2; fixed_rsqrt_q12_zero_result 1 |
| w4_e02.c | 156 | 3 | 3 | 0 | 3 | gte_screen_init_defer_mfhi 1; fixed_point_ret_neg1 1; fixed_recip_neg_exp 1 |
| game.c | 3108 | 87 | 87 | 0 | 2 | cd_file_read_seq_b 1; cd_chan_attr_issue 1 |
| display_modes.c | 124 | 10 | 10 | 0 | 1 | ptr_table_80122170 1 |
| action.c | 1041 | 25 | 25 | 0 | 0 |  |
| action_table.c | 61 | 4 | 4 | 0 | 0 |  |
| ani.c | 272 | 10 | 10 | 0 | 0 |  |
| battle.c | 19463 | 280 | 280 | 0 | 0 |  |
| battle_fx.c | 2586 | 6 | 6 | 0 | 0 |  |
| battle_state_tail.c | 136 | 2 | 2 | 0 | 0 |  |
| bind.c | 2737 | 72 | 72 | 0 | 0 |  |
| desc_leaf.c | 358 | 16 | 16 | 0 | 0 |  |
| ev.c | 3007 | 35 | 35 | 0 | 0 |  |
| fight.c | 370 | 13 | 13 | 0 | 0 |  |
| fighter_fsm.c | 2487 | 9 | 9 | 0 | 0 |  |
| fx_record_update.c | 440 | 2 | 2 | 0 | 0 |  |
| gfx.c | 12646 | 300 | 300 | 0 | 0 |  |
| gfx_emit_p00.c | 920 | 13 | 13 | 0 | 0 |  |
| gfx_emit_p01.c | 343 | 10 | 10 | 0 | 0 |  |
| gfx_emit_p02.c | 150 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p03.c | 367 | 10 | 10 | 0 | 0 |  |
| gfx_emit_p04.c | 163 | 12 | 12 | 0 | 0 |  |
| gfx_emit_p05.c | 1461 | 11 | 11 | 0 | 0 |  |
| gfx_emit_p06.c | 276 | 10 | 10 | 0 | 0 |  |
| gfx_emit_p07.c | 295 | 10 | 10 | 0 | 0 |  |
| gfx_emit_p08.c | 140 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p09.c | 388 | 6 | 6 | 0 | 0 |  |
| gfx_gpu_d01.c | 149 | 5 | 5 | 0 | 0 |  |
| hitbox_xform.c | 1108 | 9 | 9 | 0 | 0 |  |
| ko_count.c | 406 | 4 | 4 | 0 | 0 |  |
| mc_poll_alt.c | 348 | 5 | 5 | 0 | 0 |  |
| memcard_flow.c | 748 | 12 | 12 | 0 | 0 |  |
| menu.c | 18536 | 313 | 313 | 0 | 0 |  |
| post_battle_announce.c | 390 | 2 | 2 | 0 | 0 |  |
| recon_8013.c | 3775 | 11 | 11 | 0 | 0 |  |
| recon_80137.c | 240 | 9 | 9 | 0 | 0 |  |
| recon_80138.c | 1246 | 12 | 12 | 0 | 0 |  |
| recon_8015.c | 7566 | 35 | 35 | 0 | 0 |  |
| recon_8016.c | 798 | 2 | 2 | 0 | 0 |  |
| recon_8017b.c | 458 | 3 | 3 | 0 | 0 |  |
| recon_8018.c | 2385 | 1 | 1 | 0 | 0 |  |
| resolve.c | 3475 | 41 | 41 | 0 | 0 |  |
| save.c | 11805 | 367 | 367 | 0 | 0 |  |
| scriptop_bra_subops.c | 399 | 1 | 1 | 0 | 0 |  |
| scriptop_branch.c | 1045 | 3 | 3 | 0 | 0 |  |
| scriptop_bsr_ret.c | 778 | 12 | 12 | 0 | 0 |  |
| scriptop_chk_atk.c | 495 | 8 | 8 | 0 | 0 |  |
| scriptop_chk_state.c | 195 | 1 | 1 | 0 | 0 |  |
| scriptop_move_add.c | 270 | 2 | 2 | 0 | 0 |  |
| scriptop_wait_atk.c | 574 | 8 | 8 | 0 | 0 |  |
| scriptop_wait_chk.c | 2083 | 11 | 11 | 0 | 0 |  |
| task_packet_transform.c | 681 | 7 | 7 | 0 | 0 |  |
| vm.c | 1888 | 60 | 60 | 0 | 0 |  |
| w2_e06.c | 129 | 5 | 5 | 0 | 0 |  |

## Top remaining CPS clusters

| Rows | Symbol | File | Addr span |
|---|---|---|---|
| 70 | cd_response_process_cps | recon_8019.c | 0x80196370-0x801968B8 |
| 65 | cd_mc_state_machine_cps | recon_8019.c | 0x80199440-0x80199AA4 |
| 53 | cd_cmd_issue_cps | recon_8019.c | 0x80196E14-0x801971F8 |
| 50 | cd_job_exec | cd.c | 0x8019EB00-0x8019ED94 |
| 43 | cd_job_poll | cd.c | 0x8019E798-0x8019EA84 |
| 39 | cd_read_step_cb_cps | recon_8019.c | 0x801985C4-0x80198824 |
| 37 | cd_result_wait_b_cps | recon_8019.c | 0x80196B4C-0x80196DE4 |
| 34 | cd_cmd_rx_state_default | recon_8019.c | 0x801A2560-0x801A27C0 |
| 33 | cd_result_wait_a_cps | recon_8019.c | 0x801968CC-0x80196B1C |
| 30 | cd_file_rec_lookup | recon_8019.c | 0x80198190-0x80198404 |
| 29 | cd_init_session | recon_8019.c | 0x80198AF0-0x80198C7C |
| 28 | gpu_image_transfer_dma | gfx_gpu_d06.c | 0x80192B80-0x80192DE0 |
| 25 | cd_file_load_sm_cps | recon_8019.c | 0x8018CFDC-0x8018D130 |
| 25 | cd_read_setup_cps | recon_8019.c | 0x80198C90-0x80198E08 |
| 22 | cd_chan_cmd_pump_cps | recon_8019.c | 0x801A0660-0x801A0780 |
| 22 | cd_mc_tail_cps | cd_cps_tail.c | 0x80199AFC-0x80199D44 |
| 22 | gpu_callback_state_flags | gfx_gpu_d02.c | 0x80191AA4-0x80191B6C |
| 20 | cd_chan_slot_set | cd.c | 0x8019AABC-0x8019ABE4 |
| 20 | cd_intc_dispatch | cd.c | 0x8019A8EC-0x8019AA9C |
| 18 | cd_read_poll_cps | recon_8019.c | 0x80198E2C-0x80198F10 |
| 17 | cd_hw_chan_tail_cps | cd_chan_init.c | 0x801A0C68-0x801A0DAC |
| 16 | cd_cb7_run | cd.c | 0x8019AF7C-0x8019B0D8 |
| 12 | cd_hw_chan_release_all | w5_e01.c | 0x801A0DDC-0x801A0E80 |
| 11 | cd_dma_chan_reset | cd.c | 0x8019B7E0-0x8019B88C |
| 11 | draw_env_timing_status_store | gfx_gpu_d03.c | 0x80191C08-0x80191C78 |
| 10 | draw_env_timing_span_clamp | gfx_gpu_d03.c | 0x80191D0C-0x80191D78 |
| 8 | cd_channel_main_init_cps | recon_8019.c | 0x801A1A40-0x801A1AE0 |
| 8 | cd_channel_table_init_cps | recon_8019.c | 0x801A36F0-0x801A382C |
| 8 | cd_cmd_sequence_cps | recon_8019.c | 0x8019A00C-0x8019A074 |
| 8 | cd_ext_init_once_mid | recon_8019.c | 0x8019B308-0x8019B368 |
| 7 | cd_cmd_rec_arm_extent | w5_e01.c | 0x801A2808-0x801A28C8 |
| 7 | cd_read_issue_cps | recon_8019.c | 0x8018D150-0x8018D1A0 |
| 7 | gpu_state_patch_submit_3w | w5_e01.c | 0x8019E600-0x8019E65C |
| 6 | cd_kobj_b56_commit | w5_e00.c | 0x8019E4C8-0x8019E548 |
| 6 | cd_kobj_b57_commit | w5_e00.c | 0x8019E55C-0x8019E5B8 |
| 6 | draw_env_timing_interpolate | gfx_gpu_d03.c | 0x80191C88-0x80191D08 |
| 5 | gpu_callback_descriptor_match | gfx_gpu_d02.c | 0x80191B90-0x80191BF8 |
| 4 | cd_cmd_rec_arm_op | w5_e01.c | 0x801A2EC8-0x801A2F44 |
| 4 | gpu_command_words_send | gfx_gpu_d06.c | 0x80192E38-0x80192E70 |
| 3 | cd_kobj_param_copy | w5_e00.c | 0x8019E5CC-0x8019E5F8 |
| 2 | draw_env_timing_axis_limit | gfx_gpu_d03.c | 0x80191D80-0x80191D8C |
| 2 | gpu_callback_dispatch | gfx_gpu_d02.c | 0x80191B80-0x80191B88 |
| 2 | vec3_s32_h_normalize_store_tail | gfx_gpu_d07.c | 0x8019466C-0x80194678 |
| 1 | cd_chan_attr_issue | game.c | 0x8015607C-0x8015607C |
| 1 | cd_chan_epilogue_24 | cd.c | 0x8019A8DC-0x8019A8DC |
| 1 | cd_chan_epilogue_64 | cd.c | 0x80199D4C-0x80199D4C |
| 1 | cd_chan_full_init_cps | cd_chan_init.c | 0x8019A814-0x8019A814 |
| 1 | cd_file_read_seq_b | game.c | 0x801565EC-0x801565EC |
| 1 | cd_hw_chan_init_cps | cd_chan_init.c | 0x801A0BE0-0x801A0BE0 |
| 1 | cd_irq_init_seq | cd.c | 0x8019A87C-0x8019A87C |
| 1 | cd_kobj_init_a_cps | recon_8019.c | 0x8019A3F0-0x8019A3F0 |
| 1 | cd_kobj_init_b_cps | recon_8019.c | 0x8019A378-0x8019A378 |
| 1 | cd_kobj_mcall_58 | w5_e00.c | 0x8019A350-0x8019A350 |
| 1 | cd_kobj_mcall_5c | w5_e00.c | 0x8019A364-0x8019A364 |
| 1 | cd_mode_apply_seq_cps | recon_8019.c | 0x8019E330-0x8019E330 |
| 1 | cd_mode_reset_seq_cps | recon_8019.c | 0x8019E39C-0x8019E39C |
| 1 | cd_response_pump | cd.c | 0x801979F8-0x801979F8 |
| 1 | cd_seek_complete_poll_cps | recon_8019.c | 0x8019D500-0x8019D500 |
| 1 | cd_seek_step | recon_8019.c | 0x8019D508-0x8019D508 |
| 1 | cd_tbl8_slot_update | cd.c | 0x8019AED4-0x8019AED4 |
| 1 | cd_timer_read_b | cd.c | 0x8019A460-0x8019A460 |
| 1 | fixed_point_ret_neg1 | w4_e02.c | 0x80194614-0x80194614 |
| 1 | fixed_recip_neg_exp | w4_e02.c | 0x80194940-0x80194940 |
| 1 | fixed_rsqrt_q12_zero_result | gfx_gpu_d07.c | 0x8019457C-0x8019457C |
| 1 | gpu_callback_resume_next | gfx_gpu_d02.c | 0x80191C04-0x80191C04 |
| 1 | gte_screen_init_defer_mfhi | w4_e02.c | 0x80194470-0x80194470 |
| 1 | op_deref14_gate_hadd_inv | recon_8019.c | 0x801AD7A0-0x801AD7A0 |
| 1 | op_row4_tbl_fetch | recon_8019.c | 0x801AEB40-0x801AEB40 |
| 1 | op_tblwalk_store | recon_8019.c | 0x801AE988-0x801AE988 |
| 1 | op_tblwalk_store_b | recon_8019.c | 0x801AE9E4-0x801AE9E4 |
| 1 | ptr_table_80122170 | display_modes.c | 0x80122170-0x80122170 |
| 1 | scene_prim_tag_dispatch | recon_8019.c | 0x801AFB24-0x801AFB24 |
| 1 | vsync_wait_n_b | cd.c | 0x8019A5D8-0x8019A5D8 |

## Active parallel lanes

| Lane | Worktree | Scope | Debug port |
|---|---|---|---|
| devin-ah | br2-wt-devin-ah | 0x8018xxxx script-VM/GPU emit band | 19891 |
| devin-ai | br2-wt-devin-ai | 0x8013xxxx CPS residual/ports | 19892 |
| devin-aj | br2-wt-devin-aj | 0x8019xxxx-0x801Axxxx CD/GPU/text band | 19893 |
| devin-ak | br2-wt-devin-ak | 0x8014xxxx-0x8017xxxx menu/battle/descriptor band | 19894 |

## Verification commands

```bash
cmake --build build -j8
./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 - Bringer of the New Age (Europe).cue" --debug-port 19890 --headless --game game_1pad.toml
python3 tools/arcade_fight_mash.py 19890
python3 tools/progress.py
python3 tools/tree_map.py
```

## Completion criteria

- All guest-reachable functions have clean C bodies or documented faithful CPS-continuation ports.
- `generated/` is not load-bearing for game code at runtime.
- macOS native build runs boot → attract → versus/arcade combat without wedges.
- Every port is runtime-verified, not merely compile-clean.
