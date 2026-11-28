# Full source / function tree map — br2-recomp

Generated: 2026-11-28T15:50:48+00:00 by `tools/tree_map.py`.

This is the coverage map for the clean-room reconstruction. `game/*.c` is the deliverable clean source; `generated/` is the read-only recompiler oracle/fallback; `src/clean_table.c` is the regenerated guest-address dispatch table.

## Coverage snapshot

| Metric | Value |
|---|---|
| Clean-port units done | 2018 |
| Clean-port units todo | 2646 |
| Coverage | 43.27% |
| Load-bearing clean_cps.map rows | 1964 |
| game/*.c files | 66 |
| game/*.c functions | 3498 |
| renames.map entries | 1812 |
| fnmap.c entries | 1833 |
| clean_table wrappers | 3586 |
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
| 0x8012xxxx | 10 | w3_e00.c (10) | ptr_table_80122170 1; main_state_byte_gate 1; display_mode_w320_hf0 1; display_mode_w320_h1e0 1; display_mode_w384_hf0 1 |
| 0x8013xxxx | 521 | cps_clean.c (436), fx_record_update.c (26), task_packet_transform.c (25), w3_e01.c (25), recon_80138.c (6) | cps_801393b8 34; fx_record_update 26; task_packet_transform 25; battle_intro_fsm_alias 23; cps_80139a0c 17 |
| 0x8014xxxx | 22 | w3_e01.c (22) | ev24_fx_spawn_alias 22 |
| 0x8015xxxx | 101 | w3_e03.c (24), w3_e02.c (23), w3_e05.c (17), w3_e06.c (14), game.c (12) | ko_count_announce_cps 22; confirm_bookkeeping_cps 21; confirm_code_entry_cps 14; confirm_code_tail_set 11; cd_file_read_seq_cps 6 |
| 0x8016xxxx | 79 | recon_8016.c (53), w3_e08.c (15), w3_e07.c (11) | battle_slot_draw 53; mc_op_result_poll_alt 10; mc_file_cmd_stable_poll_alt 5; memcard_op_fmt_save 1; memcard_op_fmt_format 1 |
| 0x8017xxxx | 66 | recon_8017b.c (38), desc_leaf.c (18), w3_e09.c (10) | desc_u16pair_dispatch 19; desc_flagcond_store 18; reset_guest_cps 10; desc_f88_sel 3; desc_ret_a2p2_b 1 |
| 0x8018xxxx | 366 | w2_e02.c (74), w2_e04.c (66), w2_e00.c (35), w4_e00.c (33), w2_e09.c (26) | scriptop_bsr_cps 36; fsm_combat_mode_eval 34; scriptop_bra_cps 30; fsm_mode1_eval 28; hitbox_xform_flag_pair 18 |
| 0x8019xxxx | 627 | recon_8019.c (424), cd.c (80), gfx_gpu_d06.c (32), gfx_gpu_d02.c (30), gfx_gpu_d03.c (29) | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39; cd_result_wait_b_cps 37 |
| 0x801Axxxx | 172 | recon_8019.c (149), w5_e01.c (23) | op_verts_a618 24; scene_prim_tag_dispatch 24; cd_chan_cmd_pump_cps 22; op_verts_a7e8 21; prim_emit_xform_a 21 |

## game/*.c file map

| File | LOC | Fns | Done | Todo | CPS rows | Top remaining clusters |
|---|---|---|---|---|---|---|
| cps_clean.c | 65418 | 747 | 0 | 1041 | 436 | cps_801393b8 34; cps_80139a0c 17; cps_8013c5e0 17; cps_80136294 14 |
| recon_8019.c | 13081 | 27 | 14 | 417 | 573 | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39 |
| cd_irq_probe.c | 154835 | 563 | 0 | 563 | 4 | cpst_8018423c 1; cpst_801842bc 1; cpst_8019d508 1; cpst_8019b308 1 |
| w2_e02.c | 2698 | 8 | 0 | 74 | 74 | fsm_combat_mode_eval 34; fsm_mode1_eval 28; fsm_script_vm_gate 6; fsm_mode3_flag1000 2 |
| w2_e04.c | 1079 | 2 | 0 | 66 | 66 | scriptop_bsr_cps 36; scriptop_bra_cps 30 |
| cd.c | 9101 | 317 | 315 | 28 | 80 | cd_intc_dispatch 20; cd_chan_slot_set 20; cd_timer_read_cps 19; cd_response_pump 12 |
| w3_e01.c | 2522 | 3 | 0 | 47 | 47 | battle_intro_fsm_alias 23; ev24_fx_spawn_alias 22; impact_fx_type_alias 2 |
| w2_e00.c | 1047 | 8 | 0 | 35 | 35 | hitbox_xform_flag_pair 18; hitbox_xform_node_commit 6; pair_update_attach_tail 5; hitbox_xform_epilogue 2 |
| w4_e00.c | 595 | 7 | 0 | 34 | 33 | chk_mask_op 10; scriptop_wait_atk3_self 8; chk_atk3_free 8; chk_state20 3 |
| w5_e01.c | 921 | 5 | 0 | 31 | 30 | cd_hw_chan_release_all 12; gpu_state_patch_submit_3w 7; cd_cmd_rec_arm_extent 7; cd_cmd_rec_arm_op 4 |
| recon_8016.c | 751 | 1 | 1 | 0 | 53 | battle_slot_draw 53 |
| w2_e09.c | 593 | 8 | 0 | 26 | 26 | chk_atk1_self 5; chk_atk1_foe 5; chk_atk2_self 4; chk_atk2_foe 3 |
| w3_e03.c | 711 | 2 | 0 | 24 | 24 | confirm_bookkeeping_cps 21; ko_count_announce_cps_e03 3 |
| w3_e02.c | 376 | 3 | 0 | 24 | 23 | ko_count_announce_cps 22; ko_count_announce_alt_1014 1 |
| recon_8017b.c | 522 | 3 | 3 | 0 | 38 | desc_u16pair_dispatch 19; desc_flagcond_store 18; part_field4c_clear 1 |
| w2_e05.c | 781 | 11 | 0 | 20 | 17 | scriptop_ret_cond_0x801835d0 8; scriptop_ret_pop_0x80183594 3; scriptop_bsr_0x80183430 1; scriptop_bsr_0x8018344c 1 |
| w3_e05.c | 193 | 2 | 0 | 17 | 17 | confirm_code_tail_set 11; ptab_ptr_case_set 6 |
| w5_e00.c | 341 | 5 | 0 | 17 | 17 | cd_kobj_b56_commit 6; cd_kobj_b57_commit 6; cd_kobj_param_copy 3; cd_kobj_mcall_58 1 |
| gfx_gpu_d06.c | 463 | 4 | 4 | 0 | 32 | gpu_image_transfer_dma 28; gpu_command_words_send 4 |
| w3_e08.c | 326 | 4 | 0 | 17 | 15 | mc_op_result_poll_alt 10; mc_file_cmd_stable_poll_alt 5 |
| w4_e01.c | 291 | 2 | 0 | 16 | 16 | scriptop_move_ext_cases 10; scriptop_add_src_cases 6 |
| gfx_gpu_d02.c | 376 | 4 | 4 | 0 | 30 | gpu_callback_state_flags 22; gpu_callback_descriptor_match 5; gpu_callback_dispatch 2; gpu_callback_resume_next 1 |
| gfx_gpu_d03.c | 395 | 4 | 4 | 0 | 29 | draw_env_timing_status_store 11; draw_env_timing_span_clamp 10; draw_env_timing_interpolate 6; draw_env_timing_axis_limit 2 |
| w3_e06.c | 1786 | 2 | 0 | 15 | 14 | confirm_code_entry_cps 14 |
| fx_record_update.c | 380 | 1 | 1 | 0 | 26 | fx_record_update 26 |
| w2_e08.c | 210 | 1 | 0 | 13 | 13 | scriptop_chk_state_bits 13 |
| task_packet_transform.c | 635 | 6 | 6 | 0 | 25 | task_packet_transform 25 |
| game.c | 3061 | 86 | 84 | 12 | 12 | cd_file_read_seq_cps 6; cd_chan_attr_issue_cps 6 |
| w3_e04.c | 212 | 5 | 0 | 11 | 11 | page_table_ptr_set_sel 5; battle_state_gate_tail 2; post_battle_dispatch_sel 2; mc_slot_action_case0 1 |
| w3_e07.c | 708 | 11 | 0 | 11 | 11 | memcard_op_fmt_save 1; memcard_op_fmt_format 1; memcard_op_fmt_check 1; memcard_stat_pct_call 1 |
| w3_e00.c | 124 | 10 | 0 | 10 | 10 | ptr_table_80122170 1; main_state_byte_gate 1; display_mode_w320_hf0 1; display_mode_w320_h1e0 1 |
| w3_e09.c | 241 | 1 | 0 | 10 | 10 | reset_guest_cps 10 |
| gfx_emit_p05.c | 1497 | 10 | 0 | 10 | 9 | printf_cps_8018e63c 1; printf_cps_8018e64c 1; printf_cps_8018e654 1; printf_cps_8018e670 1 |
| desc_leaf.c | 382 | 16 | 16 | 0 | 18 | desc_f88_sel 3; desc_ret_a2p2_b 1; desc_ret_a2p4 1; desc_h2_f30_sum 1 |
| w2_e07.c | 2190 | 10 | 0 | 10 | 8 | scriptop_wait_cps_80183964 1; scriptop_wait_cps_8018397c 1; scriptop_wait_cps_80183988 1; scriptop_wait_cps_80183a48 1 |
| w2_e03.c | 430 | 1 | 0 | 8 | 8 | scriptop_bra_subops 8 |
| gfx_emit_p03.c | 333 | 9 | 9 | 0 | 15 | dir_rotate_emit 6; vec2_rot_emit 2; dir_emit_hpair 1; dir_emit_ret_t5 1 |
| gfx_emit_p00.c | 835 | 10 | 10 | 0 | 14 | prim_xform3_task_run_b 14 |
| gfx.c | 12136 | 244 | 244 | 0 | 12 | prim_xform3_task_run 12 |
| recon_80138.c | 1243 | 7 | 6 | 6 | 6 | popup_field_update_cps 6 |
| gfx_emit_p07.c | 105 | 9 | 0 | 9 | 0 |  |
| gfx_emit_p08.c | 106 | 9 | 9 | 0 | 9 | gpu_pkt_cmd_f22c 1; gpu_pkt_cmd_f238 1; gpu_pkt_cmd_f264 1; gpu_pkt_cmd_f2bc 1 |
| gfx_emit_p09.c | 312 | 5 | 5 | 0 | 9 | mdec_parambuf_commit 7; vram_span_set 2 |
| recon_80137.c | 59 | 1 | 0 | 3 | 3 | battle_intro_fsm_tail_cps 3 |
| w2_e06.c | 76 | 6 | 0 | 6 | 0 |  |
| w4_e02.c | 127 | 3 | 0 | 3 | 3 | gte_screen_init_defer_mfhi 1; fixed_point_ret_neg1 1; fixed_recip_neg_exp 1 |
| gfx_emit_p01.c | 214 | 9 | 4 | 5 | 0 |  |
| gfx_gpu_d01.c | 35 | 4 | 0 | 4 | 0 |  |
| gfx_gpu_d07.c | 71 | 4 | 4 | 0 | 3 | vec3_s32_h_normalize_store_tail 2; fixed_rsqrt_q12_zero_result 1 |
| gfx_emit_p06.c | 242 | 10 | 9 | 1 | 0 |  |
| recon_8013.c | 4532 | 10 | 9 | 1 | 0 |  |
| w2_e01.c | 2873 | 1 | 0 | 1 | 0 |  |
| action.c | 1041 | 25 | 25 | 0 | 0 |  |
| action_table.c | 99 | 11 | 11 | 0 | 0 |  |
| ani.c | 348 | 19 | 19 | 0 | 0 |  |
| battle.c | 19448 | 280 | 280 | 0 | 0 |  |
| bind.c | 2737 | 74 | 74 | 0 | 0 |  |
| ev.c | 2992 | 36 | 36 | 0 | 0 |  |
| fight.c | 365 | 13 | 13 | 0 | 0 |  |
| gfx_emit_p02.c | 116 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p04.c | 163 | 12 | 12 | 0 | 0 |  |
| menu.c | 18101 | 303 | 303 | 0 | 0 |  |
| recon_8015.c | 7542 | 35 | 35 | 0 | 0 |  |
| resolve.c | 3459 | 41 | 41 | 0 | 0 |  |
| save.c | 11401 | 338 | 338 | 0 | 0 |  |
| vm.c | 2122 | 61 | 61 | 0 | 0 |  |

## Top remaining CPS clusters

| Rows | Symbol | File | Addr span |
|---|---|---|---|
| 70 | cd_response_process_cps | recon_8019.c | 0x80196370-0x801968B8 |
| 65 | cd_mc_state_machine_cps | recon_8019.c | 0x80199440-0x80199AA4 |
| 53 | battle_slot_draw | recon_8016.c | 0x80166A60-0x80166E88 |
| 53 | cd_cmd_issue_cps | recon_8019.c | 0x80196E14-0x801971F8 |
| 39 | cd_read_step_cb_cps | recon_8019.c | 0x801985C4-0x80198824 |
| 37 | cd_result_wait_b_cps | recon_8019.c | 0x80196B4C-0x80196DE4 |
| 36 | scriptop_bsr_cps | w2_e04.c | 0x80183280-0x8018353C |
| 34 | cps_801393b8 | cps_clean.c | 0x801393B8-0x80139830 |
| 34 | fsm_combat_mode_eval | w2_e02.c | 0x80182118-0x80182EC4 |
| 33 | cd_result_wait_a_cps | recon_8019.c | 0x801968CC-0x80196B1C |
| 30 | scriptop_bra_cps | w2_e04.c | 0x80182F80-0x8018322C |
| 29 | cd_init_session | recon_8019.c | 0x80198AF0-0x80198C7C |
| 28 | fsm_mode1_eval | w2_e02.c | 0x80182CAC-0x80182EE0 |
| 28 | gpu_image_transfer_dma | gfx_gpu_d06.c | 0x80192B80-0x80192DE0 |
| 26 | fx_record_update | fx_record_update.c | 0x8013AE1C-0x8013B074 |
| 25 | cd_read_setup_cps | recon_8019.c | 0x80198C90-0x80198E08 |
| 25 | task_packet_transform | task_packet_transform.c | 0x8013DBD8-0x8013E0C0 |
| 24 | op_verts_a618 | recon_8019.c | 0x801AA618-0x801AA7D0 |
| 24 | scene_prim_tag_dispatch | recon_8019.c | 0x801AFB28-0x801AFD1C |
| 23 | battle_intro_fsm_alias | w3_e01.c | 0x8013738C-0x80137514 |
| 22 | cd_chan_cmd_pump_cps | recon_8019.c | 0x801A0660-0x801A0780 |
| 22 | ev24_fx_spawn_alias | w3_e01.c | 0x801428D4-0x80142A3C |
| 22 | gpu_callback_state_flags | gfx_gpu_d02.c | 0x80191AA4-0x80191B6C |
| 22 | ko_count_announce_cps | w3_e02.c | 0x80150F5C-0x80151128 |
| 21 | confirm_bookkeeping_cps | w3_e03.c | 0x80151170-0x8015130C |
| 21 | op_verts_a7e8 | recon_8019.c | 0x801AA7E8-0x801AA94C |
| 21 | prim_emit_xform_a | recon_8019.c | 0x801A8EE0-0x801A91CC |
| 21 | prim_emit_xform_b | recon_8019.c | 0x801A91E0-0x801A9528 |
| 20 | cd_chan_slot_set | cd.c | 0x8019AABC-0x8019ABE4 |
| 20 | cd_intc_dispatch | cd.c | 0x8019A8EC-0x8019AA9C |
| 19 | cd_timer_read_cps | cd.c | 0x8019A460-0x8019A5C4 |
| 19 | desc_u16pair_dispatch | recon_8017b.c | 0x8017B8D4-0x8017BA34 |
| 18 | cd_read_poll_cps | recon_8019.c | 0x80198E2C-0x80198F10 |
| 18 | desc_flagcond_store | recon_8017b.c | 0x8017E6B0-0x8017E774 |
| 18 | hitbox_xform_flag_pair | w2_e00.c | 0x801802CC-0x80180854 |
| 17 | cps_80139a0c | cps_clean.c | 0x80139A0C-0x80139D68 |
| 17 | cps_8013c5e0 | cps_clean.c | 0x8013C5E0-0x8013C708 |
| 17 | gpu_prim_pkt_emit_cps | recon_8019.c | 0x80192714-0x80192928 |
| 16 | op_verts_a558 | recon_8019.c | 0x801AA558-0x801AA95C |
| 15 | gpu_texprim_pkt_emit_cps | recon_8019.c | 0x80191FC8-0x801921A4 |
| 14 | confirm_code_entry_cps | w3_e06.c | 0x80157948-0x801579E8 |
| 14 | cps_801361bc | cps_clean.c | 0x801361BC-0x8013628C |
| 14 | cps_80136294 | cps_clean.c | 0x80136294-0x80136384 |
| 14 | prim_xform3_task_run_b | gfx_emit_p00.c | 0x801870A4-0x801871B4 |
| 13 | cps_8013638c | cps_clean.c | 0x8013638C-0x80136480 |
| 13 | cps_80136488 | cps_clean.c | 0x80136488-0x8013654C |
| 13 | cps_8013bdc4 | cps_clean.c | 0x8013BDC4-0x8013BF10 |
| 13 | scriptop_chk_state_bits | w2_e08.c | 0x80183D0C-0x80184358 |
| 12 | cd_hw_chan_release_all | w5_e01.c | 0x801A0DDC-0x801A0E80 |
| 12 | cd_response_pump | cd.c | 0x801979F8-0x80197AA4 |
| 12 | cd_seek_complete_poll_cps | recon_8019.c | 0x8019D500-0x8019D590 |
| 12 | cps_8013da40 | cps_clean.c | 0x8013DA40-0x8013DBB0 |
| 12 | cps_8013e874 | cps_clean.c | 0x8013E874-0x8013E9D4 |
| 12 | prim_xform3_task_run | gfx.c | 0x8018B100-0x8018B200 |
| 11 | cd_mode_apply_seq_cps | recon_8019.c | 0x8019E330-0x8019E38C |
| 11 | confirm_code_tail_set | w3_e05.c | 0x80157910-0x801579F0 |
| 11 | cps_801337bc | cps_clean.c | 0x801337BC-0x80133820 |
| 11 | cps_8013b3a8 | cps_clean.c | 0x8013B3A8-0x8013B4E4 |
| 11 | cps_8013c750 | cps_clean.c | 0x8013C750-0x8013C84C |
| 11 | draw_env_timing_status_store | gfx_gpu_d03.c | 0x80191C08-0x80191C78 |
| 10 | chk_mask_op | w4_e00.c | 0x80184110-0x801842B4 |
| 10 | cps_801342d0 | cps_clean.c | 0x801342D0-0x80134398 |
| 10 | cps_80136c28 | cps_clean.c | 0x80136C28-0x80136D04 |
| 10 | cps_80136e98 | cps_clean.c | 0x80136E98-0x80136F3C |
| 10 | cps_8013ac70 | cps_clean.c | 0x8013AC70-0x8013AD84 |
| 10 | draw_env_timing_span_clamp | gfx_gpu_d03.c | 0x80191D0C-0x80191D78 |
| 10 | mc_op_result_poll_alt | w3_e08.c | 0x80168448-0x801684B0 |
| 10 | reset_guest_cps | w3_e09.c | 0x80175944-0x80175A10 |
| 10 | scriptop_move_ext_cases | w4_e01.c | 0x80184620-0x801846E0 |
| 9 | cps_8013eb5c | cps_clean.c | 0x8013EB5C-0x8013ECCC |
| 9 | vsync_wait_n_cps | cd.c | 0x8019A5D8-0x8019A660 |
| 8 | chk_atk3_free | w4_e00.c | 0x80184040-0x8018409C |
| 8 | scriptop_bra_subops | w2_e03.c | 0x80183008-0x8018310C |
| 8 | scriptop_ret_cond_0x801835d0 | w2_e05.c | 0x801835D0-0x8018365C |
| 8 | scriptop_wait_atk3_self | w4_e00.c | 0x80183920-0x80183BB4 |
| 7 | cd_cmd_rec_arm_extent | w5_e01.c | 0x801A2808-0x801A28C8 |
| 7 | cps_80133ce8 | cps_clean.c | 0x80133CE8-0x80133D28 |
| 7 | cps_80139954 | cps_clean.c | 0x80139954-0x80139A08 |
| 7 | gpu_state_patch_submit_3w | w5_e01.c | 0x8019E600-0x8019E65C |
| 7 | mdec_parambuf_commit | gfx_emit_p09.c | 0x8018F910-0x8018F994 |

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
