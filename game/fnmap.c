/* Auto-generated guest-code-address -> host-function map.
 * Regenerate: scan src-dir sources for non-static FUN_/LAB_ defs and @0x
 * marker defs (excludes bind.c weak stubs). Do not edit by hand. */

#include <stdint.h>

extern void action_commit(void);
extern void action_enter_fwd(void);
extern void action_from_input(void);
extern void action_resolve(void);
extern void action_switch_guest(void);
extern void always_one(void);
extern void angle_from_xy(void);
extern void angle_gte_vec(void);
extern void angle_pair_rotmat(void);
extern void angle_pair_rotmat_unpack(void);
extern void angle_vec_build(void);
extern void angle_vec_build_half(void);
extern void ani_cat_tail_nine(void);
extern void ani_cat_tail_ret(void);
extern void ani_cat_tail_v2(void);
extern void ani_cat_tail_zero(void);
extern void ani_fixup_guest(void);
extern void anim_angle_approach(void);
extern void anim_lerp_aux(void);
extern void anim_lerp_packed3(void);
extern void anim_lerp_packed4(void);
extern void anim_lerp_scalar(void);
extern void anim_lerp_vec3(void);
extern void anim_lerp_vec3_raw(void);
extern void anim_node_alloc(void);
extern void anim_ret_nop(void);
extern void anim_vec3_normalize(void);
extern void anim_wb_init_gate(void);
extern void anim_workblock_init(void);
extern void anim_workblock_tick(void);
extern void announce_param_block_init(void);
extern void announce_param_block_init_alt(void);
extern void announce_param_block_init_b(void);
extern void apply_guest(void);
extern void atan2_lut(void);
extern void attr_flag_mask(void);
extern void attr_records_scan(void);
extern void attr_word_decode(void);
extern void attract_menu_dispatch(void);
extern void attract_stage_load_step(void);
extern void audio_seq_reset(void);
extern void aux_tbl_store_a(void);
extern void aux_tbl_store_b(void);
extern void banner_stripe_scroll(void);
extern void battle_bringup_a(void);
extern void battle_bringup_b(void);
extern void battle_camera_step(void);
extern void battle_config_eval(void);
extern void battle_field_set(void);
extern void battle_flow_state_machine(void);
extern void battle_frame(void);
extern void battle_frame_tick(void);
extern void battle_hud_draw(void);
extern void battle_init(void);
extern void battle_input_dispatch(void);
extern void battle_intro_flow(void);
extern void battle_intro_fsm(void);
extern void battle_intro_fsm_alias(void);
extern void battle_intro_fsm_tail(void);
extern void battle_math_init(void);
extern void battle_reset_tail(void);
extern void battle_round_init(void);
extern void battle_session_arm(void);
extern void battle_side_flag_prop(void);
extern void battle_sides_commit(void);
extern void battle_slot_draw(void);
extern void battle_state_gate(void);
extern void battle_state_gate_tail(void);
extern void battle_state_init(void);
extern void battle_struct_init(void);
extern void battle_subrecord_reset(void);
extern void battle_subrecord_set1(void);
extern void battle_subrecord_set2(void);
extern void bcd_time_frame_print(void);
extern void bcfg_step_a(void);
extern void bcfg_step_b(void);
extern void bcfg_step_c(void);
extern void bcfg_step_d(void);
extern void bios_call_a0(void);
extern void bios_kobj_tramp(void);
extern void bios_table_tramp(void);
extern void bios_tramp_a033(void);
extern void bios_tramp_a044(void);
extern void bios_tramp_a070(void);
extern void bios_tramp_a072(void);
extern void bios_tramp_a0ab(void);
extern void bios_tramp_a0ac(void);
extern void bios_tramp_b008(void);
extern void bios_tramp_b009(void);
extern void bios_tramp_b00a(void);
extern void bios_tramp_b00c(void);
extern void bios_tramp_b012(void);
extern void bios_tramp_b013(void);
extern void bios_tramp_b014(void);
extern void bios_tramp_b015(void);
extern void bios_tramp_b017(void);
extern void bios_tramp_b018(void);
extern void bios_tramp_b019(void);
extern void bios_tramp_b032(void);
extern void bios_tramp_b033(void);
extern void bios_tramp_b034(void);
extern void bios_tramp_b035(void);
extern void bios_tramp_b036(void);
extern void bios_tramp_b042(void);
extern void bios_tramp_b043(void);
extern void bios_tramp_b045(void);
extern void bios_tramp_b04c(void);
extern void bios_tramp_c002(void);
extern void bios_tramp_c003(void);
extern void bitfield_or_write(void);
extern void blk_1f26c0_init(void);
extern void blk_1f26c0_init_b(void);
extern void blk_1f26c0_init_c(void);
extern void blk_io_retry(void);
extern void block_copy_ret_len(void);
extern void boot(void);
extern void boot_globals_init(void);
extern void brightness_commit(void);
extern void brightness_packet_send(void);
extern void buf_cmp_next(void);
extern void buf_cmp_range(void);
extern void burst_slot_active(void);
extern void button_cond_eval(void);
extern void byte2_probe_commit(void);
extern void camera_aim_offset(void);
extern void camera_scroll_adjust(void);
extern void camera_state_cache(void);
extern void camera_track_shot(void);
extern void camera_track_step(void);
extern void card_fade_sm(void);
extern void card_sprite_load_sm(void);
extern void cd_bios16_status(void);
extern void cd_bios_cmd20(void);
extern void cd_bios_cmd40(void);
extern void cd_bios_cmd40_b(void);
extern void cd_bios_svc_07(void);
extern void cd_bios_svc_16(void);
extern void cd_bitstream_decode(void);
extern void cd_blk14_copy(void);
extern void cd_blk5c_copy(void);
extern void cd_block7_init(void);
extern void cd_busy_wait(void);
extern void cd_busy_wait_fwd(void);
extern void cd_bzero(void);
extern void cd_cb7_run(void);
extern void cd_cb8_dispatch(void);
extern void cd_cb8_run_param(void);
extern void cd_chan_attr_apply(void);
extern void cd_chan_attr_issue(void);
extern void cd_chan_attr_push(void);
extern void cd_chan_block_boot(void);
extern void cd_chan_block_init(void);
extern void cd_chan_boot_fwd(void);
extern void cd_chan_boot_init(void);
extern void cd_chan_cb_set(void);
extern void cd_chan_cmd_burst(void);
extern void cd_chan_cmd_pump_cps(void);
extern void cd_chan_cmd_submit(void);
extern void cd_chan_flags_to_dir(void);
extern void cd_chan_full_init(void);
extern void cd_chan_init_trio(void);
extern void cd_chan_init_wrap(void);
extern void cd_chan_job_pump(void);
extern void cd_chan_job_submit(void);
extern void cd_chan_mode_apply(void);
extern void cd_chan_mode_set(void);
extern void cd_chan_reg_init(void);
extern void cd_chan_reset_b(void);
extern void cd_chan_reset_fwd(void);
extern void cd_chan_reset_seq(void);
extern void cd_chan_slot_set(void);
extern void cd_channel_init(void);
extern void cd_channel_init_seq(void);
extern void cd_channel_main_init(void);
extern void cd_channel_poll(void);
extern void cd_channel_table_init(void);
extern void cd_cmd_bytes(void);
extern void cd_cmd_data_byte(void);
extern void cd_cmd_dispatch3(void);
extern void cd_cmd_flush_a(void);
extern void cd_cmd_flush_b(void);
extern void cd_cmd_issue(void);
extern void cd_cmd_issue_async(void);
extern void cd_cmd_issue_b(void);
extern void cd_cmd_issue_c(void);
extern void cd_cmd_issue_poll(void);
extern void cd_cmd_issue_sync(void);
extern void cd_cmd_queue_drain(void);
extern void cd_cmd_queue_load(void);
extern void cd_cmd_queue_service(void);
extern void cd_cmd_rec_arm_extent(void);
extern void cd_cmd_rec_arm_op(void);
extern void cd_cmd_rec_clear(void);
extern void cd_cmd_rec_init(void);
extern void cd_cmd_rec_scan(void);
extern void cd_cmd_reset_wrap(void);
extern void cd_cmd_retry(void);
extern void cd_cmd_rx_state_default(void);
extern void cd_cmd_sequence(void);
extern void cd_cmd_state_commit(void);
extern void cd_cmd_state_reset(void);
extern void cd_cmd_state_rx(void);
extern void cd_coord_pack_entry(void);
extern void cd_copy_u32(void);
extern void cd_crit_c003(void);
extern void cd_ctx_cb_4d(void);
extern void cd_ctx_cb_scan(void);
extern void cd_ctx_cmd_fwd(void);
extern void cd_ctx_cmd_submit(void);
extern void cd_ctx_field_get(void);
extern void cd_ctx_save(void);
extern void cd_ctx_set_28_34(void);
extern void cd_ctx_set_fwd(void);
extern void cd_ctx_status_map(void);
extern void cd_curve_lookup(void);
extern void cd_delay_3c(void);
extern void cd_dir_clear(void);
extern void cd_dir_entry_finalize(void);
extern void cd_dir_entry_probe(void);
extern void cd_dir_entry_store(void);
extern void cd_dir_read(void);
extern void cd_dir_read_wrap(void);
extern void cd_dir_reset(void);
extern void cd_dir_scan(void);
extern void cd_dir_table_set(void);
extern void cd_dispatch_tbl4(void);
extern void cd_dispatch_tbl8(void);
extern void cd_dispatch_tblc(void);
extern void cd_dma_chan_init(void);
extern void cd_dma_chan_reset(void);
extern void cd_dma_xfer_mode(void);
extern void cd_dma_xfer_start(void);
extern void cd_dma_xfer_start_b(void);
extern void cd_drain_dispatch(void);
extern void cd_ext_init_once(void);
extern void cd_ext_table_init(void);
extern void cd_extent_len(void);
extern void cd_field_copy_gated(void);
extern void cd_file_header_copy(void);
extern void cd_file_load_sm(void);
extern void cd_file_load_sync(void);
extern void cd_file_open(void);
extern void cd_file_open_b(void);
extern void cd_file_open_seq(void);
extern void cd_file_open_wait(void);
extern void cd_file_pump(void);
extern void cd_file_read_seq(void);
extern void cd_file_rec_find(void);
extern void cd_file_rec_lookup(void);
extern void cd_file_record_lookup(void);
extern void cd_fileop_dispatch(void);
extern void cd_fileop_forward(void);
extern void cd_fileop_reset(void);
extern void cd_gpu_call_18(void);
extern void cd_gpu_call_18_b(void);
extern void cd_gpu_call_1c(void);
extern void cd_gpu_call_20(void);
extern void cd_gpu_call_2c(void);
extern void cd_gpu_call_34(void);
extern void cd_gpu_call_3c(void);
extern void cd_gpu_call_8(void);
extern void cd_gpu_call_8b(void);
extern void cd_gpu_callpair_a(void);
extern void cd_gpu_defer_set(void);
extern void cd_gpu_rect_draw(void);
extern void cd_guest_zero32_a(void);
extern void cd_guest_zero32_b(void);
extern void cd_guest_zero32_c(void);
extern void cd_handler_pair_install(void);
extern void cd_handler_triple_install(void);
extern void cd_hdr_clear(void);
extern void cd_hdr_clear_fixed(void);
extern void cd_hw_chan_init(void);
extern void cd_hw_chan_release_all(void);
extern void cd_ind_dispatch_10(void);
extern void cd_ind_dispatch_14(void);
extern void cd_ind_dispatch_18(void);
extern void cd_init_done_cb(void);
extern void cd_init_mode_dispatch(void);
extern void cd_init_session(void);
extern void cd_init_stage_a(void);
extern void cd_init_stage_b(void);
extern void cd_intc_busy_read(void);
extern void cd_intc_dispatch(void);
extern void cd_irq_init_seq(void);
extern void cd_job_exec(void);
extern void cd_job_poll(void);
extern void cd_job_result(void);
extern void cd_job_slot_alloc(void);
extern void cd_job_slots_reset(void);
extern void cd_job_sm5(void);
extern void cd_job_sm6(void);
extern void cd_job_start_e(void);
extern void cd_job_submit5(void);
extern void cd_job_submit6(void);
extern void cd_kobj_b56_commit(void);
extern void cd_kobj_b57_commit(void);
extern void cd_kobj_init_a(void);
extern void cd_kobj_init_b(void);
extern void cd_kobj_mcall_58(void);
extern void cd_kobj_mcall_5c(void);
extern void cd_kobj_param_copy(void);
extern void cd_mc_op_wait(void);
extern void cd_mc_sm_wrap(void);
extern void cd_mc_state_machine(void);
extern void cd_mmio_bit_wait(void);
extern void cd_mmio_strobe_20(void);
extern void cd_mmio_strobe_22(void);
extern void cd_mode_apply(void);
extern void cd_mode_apply_deferred(void);
extern void cd_mode_apply_seq_cps(void);
extern void cd_mode_apply_wrap(void);
extern void cd_mode_byte_read(void);
extern void cd_mode_flag_set(void);
extern void cd_mode_reset_seq(void);
extern void cd_mode_set_0e(void);
extern void cd_mode_store(void);
extern void cd_param_buf_get(void);
extern void cd_pending_args_pump(void);
extern void cd_pending_release(void);
extern void cd_prim_emit_a(void);
extern void cd_prim_list_a(void);
extern void cd_prim_list_b(void);
extern void cd_probe_retry(void);
extern void cd_pump_watchdog(void);
extern void cd_queue_a_mark(void);
extern void cd_queue_a_read(void);
extern void cd_queue_a_status(void);
extern void cd_queue_b_mark(void);
extern void cd_queue_b_read(void);
extern void cd_queue_b_status(void);
extern void cd_queue_drain(void);
extern void cd_queue_poll(void);
extern void cd_queue_push(void);
extern void cd_queue_push_wrap(void);
extern void cd_range_table_member(void);
extern void cd_read_finish_cb(void);
extern void cd_read_issue(void);
extern void cd_read_open(void);
extern void cd_read_param_block(void);
extern void cd_read_param_set(void);
extern void cd_read_params_store(void);
extern void cd_read_poll_cps(void);
extern void cd_read_setup_cps(void);
extern void cd_read_step_cb(void);
extern void cd_ready_probe(void);
extern void cd_reg_bit40_ctrl(void);
extern void cd_reg_indexed_rw(void);
extern void cd_reg_init_seq(void);
extern void cd_reg_rw_d2(void);
extern void cd_reg_stream_push(void);
extern void cd_reg_win_rmw_cc_cd(void);
extern void cd_reg_window_op(void);
extern void cd_reg_window_rmw(void);
extern void cd_reg_window_u16(void);
extern void cd_reg_window_u16_wrap(void);
extern void cd_reg_window_update(void);
extern void cd_reset_trio(void);
extern void cd_response_process(void);
extern void cd_response_pump(void);
extern void cd_result_wait_a(void);
extern void cd_result_wait_b(void);
extern void cd_result_wait_b_fwd(void);
extern void cd_search_file(void);
extern void cd_sector_debug_dump(void);
extern void cd_seek_complete_poll_cps(void);
extern void cd_seek_param_issue(void);
extern void cd_seek_param_issue_clamped(void);
extern void cd_seek_state_machine(void);
extern void cd_seek_step(void);
extern void cd_stamp_to_sector(void);
extern void cd_state9_store(void);
extern void cd_state_blk_restore(void);
extern void cd_state_blk_save(void);
extern void cd_state_clear(void);
extern void cd_state_store(void);
extern void cd_status_bcc90(void);
extern void cd_status_map(void);
extern void cd_status_raw(void);
extern void cd_status_shifted_read(void);
extern void cd_str_print(void);
extern void cd_strcat_guard(void);
extern void cd_strcmp(void);
extern void cd_stream_mode_init(void);
extern void cd_strncmp(void);
extern void cd_strncmp12_eq(void);
extern void cd_subchan_table_install(void);
extern void cd_submit5(void);
extern void cd_submit6(void);
extern void cd_subsys_boot(void);
extern void cd_subsys_init_full(void);
extern void cd_subsys_reset_wrap(void);
extern void cd_subsystem_init(void);
extern void cd_subsystem_reset(void);
extern void cd_svc_4e(void);
extern void cd_svc_4f(void);
extern void cd_svc_50(void);
extern void cd_svc_5c(void);
extern void cd_svc_dual(void);
extern void cd_sync_wait_a(void);
extern void cd_sync_wait_b(void);
extern void cd_sync_wait_c(void);
extern void cd_tail_call_a(void);
extern void cd_tail_call_b(void);
extern void cd_tail_call_c(void);
extern void cd_tbl4_dispatch3(void);
extern void cd_tbl8_dispatch9(void);
extern void cd_timeout_arm(void);
extern void cd_timer_read(void);
extern void cd_u16_swap_store(void);
extern void cd_u16_table_store(void);
extern void cd_vcall_10(void);
extern void cd_vcall_14(void);
extern void cd_vcall_18(void);
extern void cd_vcall_38(void);
extern void cd_vcall_4(void);
extern void cd_vcall_8(void);
extern void cd_vcall_c(void);
extern void cd_win_shift_op(void);
extern void cd_xchg_bc850(void);
extern void cd_xchg_bde20(void);
extern void cd_xchg_fec24(void);
extern void cd_xchg_fefb4(void);
extern void cd_xchg_fefb8(void);
extern void centered_sprite_emit(void);
extern void champion_win_announce(void);
extern void chan_attr_block_write(void);
extern void chan_attr_rec_a(void);
extern void chan_attr_rec_b(void);
extern void chan_blocks_reset(void);
extern void chan_cmd_interp_task(void);
extern void chan_flag_toggle(void);
extern void chan_flag_toggle_entry(void);
extern void chan_job_pump(void);
extern void chan_reset_clear(void);
extern void chan_reset_register(void);
extern void chan_script_cursor_task(void);
extern void chan_script_cursor_task_b(void);
extern void chan_sweep_flag100(void);
extern void chan_sweep_flag200(void);
extern void channel_script_emit(void);
extern void channel_script_emit_chain(void);
extern void channel_script_emit_chain_gate(void);
extern void channel_script_emit_chain_tick(void);
extern void channel_script_emit_chain_triple(void);
extern void channel_script_emit_pair(void);
extern void channel_script_emit_pair_2gate(void);
extern void channel_script_emit_pair_gated(void);
extern void channel_script_emit_slot_cycle(void);
extern void channel_script_emit_triple(void);
extern void chk_atk1_foe(void);
extern void chk_atk1_self(void);
extern void chk_atk2_foe(void);
extern void chk_atk2_self(void);
extern void chk_atk3_foe(void);
extern void chk_atk3_free(void);
extern void chk_atk3_self(void);
extern void chk_distx(void);
extern void chk_mask_op(void);
extern void chk_mode1_foe(void);
extern void chk_mode1_self(void);
extern void chk_state20(void);
extern void clear_battle_counters(void);
extern void clear_f0300_records(void);
extern void clear_f4ee8_u16s(void);
extern void cmd_input_parse(void);
extern void cmd_queue_push(void);
extern void cmd_queue_slot_next(void);
extern void color_rec_table_init(void);
extern void cond_triple_spawn(void);
extern void condition_word_dispatch(void);
extern void confetti_burst_spawn(void);
extern void confetti_burst_update(void);
extern void confirm_bookkeeping(void);
extern void confirm_bookkeeping_alt(void);
extern void confirm_code_select(void);
extern void console_emit(void);
extern void console_pct(void);
extern void continue_countdown(void);
extern void cop2_clz(void);
extern void corner_emit_cond_offset(void);
extern void corner_emit_variant(void);
extern void countdown_display_sm(void);
extern void counter_step_pad_c(void);
extern void cpu_critical_enter(void);
extern void cpu_critical_exit(void);
extern void cpu_regs_snapshot(void);
extern void ctr_clamp(void);
extern void ctx_flag_set(void);
extern void ctx_fn_send(void);
extern void ctype_adj_m32(void);
extern void ctype_adj_p32(void);
extern void cursor_advance_thunk(void);
extern void cursor_sprite_anim(void);
extern void data_relocate(void);
extern void datetime_confirm_a(void);
extern void datetime_confirm_b(void);
extern void dbg_marker_mode_set(void);
extern void dbg_marker_mode_set_clear(void);
extern void dbg_marker_mode_set_clr_gate(void);
extern void dbg_marker_mode_set_dispatch(void);
extern void debug_line_flush(void);
extern void debug_line_putc(void);
extern void debug_stat_print(void);
extern void debug_strike_fx_a(void);
extern void debug_strike_fx_b(void);
extern void deferred_cmd_drain(void);
extern void deferred_cmd_exec(void);
extern void deferred_cmd_post(void);
extern void deferred_cmd_reset(void);
extern void deref_u32_a0(void);
extern void desc_analog_dispatch(void);
extern void desc_cmd_interp(void);
extern void desc_cmd_map(void);
extern void desc_condbit_eval(void);
extern void desc_cursor_advance(void);
extern void desc_cursor_select(void);
extern void desc_delta_dispatch(void);
extern void desc_delta_gate(void);
extern void desc_f84_f90_commit(void);
extern void desc_f88_get(void);
extern void desc_f88_set_a2p2(void);
extern void desc_flagbit_dispatch(void);
extern void desc_flagbit_mode_gate(void);
extern void desc_flagcond_store(void);
extern void desc_flagword_b27_clear(void);
extern void desc_flagword_b27_set(void);
extern void desc_frag_op_dispatch(void);
extern void desc_frag_scale_store(void);
extern void desc_frag_sum_store(void);
extern void desc_frag_tail(void);
extern void desc_fslot_field_dispatch(void);
extern void desc_h2_f30_sum(void);
extern void desc_op7_dispatch(void);
extern void desc_op7_gate(void);
extern void desc_opcode_dispatch(void);
extern void desc_pair_s16_commit(void);
extern void desc_pair_s16_commit_b(void);
extern void desc_param_bytes_dispatch(void);
extern void desc_ret_a2p2(void);
extern void desc_ret_a2p2_b(void);
extern void desc_ret_a2p4(void);
extern void desc_ret_a2p4_b(void);
extern void desc_ret_a2p4_c(void);
extern void desc_ret_a2p6(void);
extern void desc_ret_a2p6_b(void);
extern void desc_ret_a2p6_c(void);
extern void desc_ret_empty_a(void);
extern void desc_ret_empty_b(void);
extern void desc_ret_empty_c(void);
extern void desc_ret_zero(void);
extern void desc_s12_cond_store(void);
extern void desc_slot_alloc(void);
extern void desc_slot_fill_x15(void);
extern void desc_state_commit(void);
extern void desc_subattr_dispatch(void);
extern void desc_transform_dispatch(void);
extern void desc_u16pair_dispatch(void);
extern void descblk_variant_a(void);
extern void descblk_variant_b(void);
extern void descblk_variant_c(void);
extern void descblk_variant_d(void);
extern void descblk_variant_e(void);
extern void descblk_variant_f(void);
extern void descriptor_fetch(void);
extern void descriptor_quad_dispatch(void);
extern void dev_byte_xfer(void);
extern void dev_cmd_byte_send(void);
extern void dev_cmd_commit(void);
extern void dev_cmd_process(void);
extern void dev_cmd_round_dispatch(void);
extern void dev_cmd_seq(void);
extern void dev_stat_bit1_wait(void);
extern void dialog_mode_mirror(void);
extern void dialog_msg_dispatch(void);
extern void dialog_sel_dispatch(void);
extern void dialog_sel_dispatch_wide(void);
extern void dir_emit_hpair(void);
extern void dir_emit_ret_t5(void);
extern void dir_rotate_acc(void);
extern void dir_rotate_emit(void);
extern void dir_rotate_pair(void);
extern void dir_rotate_set(void);
extern void dir_rotate_wrap(void);
extern void display_cur_invalidate(void);
extern void display_flag_100_set(void);
extern void display_flag_200_set(void);
extern void display_flag_400_set(void);
extern void display_frame_present(void);
extern void display_list_poke_redraw(void);
extern void display_mode_setup(void);
extern void display_page_commit_a(void);
extern void display_page_commit_b(void);
extern void display_pair_invalidate(void);
extern void draw_env_field_compare_fragment(void);
extern void draw_env_timing(void);
extern void draw_env_timing_axis_limit(void);
extern void draw_env_timing_interpolate(void);
extern void draw_env_timing_span_clamp(void);
extern void draw_env_timing_status_store(void);
extern void dual_axis_coord_xform(void);
extern void dual_entry_attr_bump(void);
extern void dual_mode_announce(void);
extern void dual_redraw_a(void);
extern void dual_redraw_b(void);
extern void dual_redraw_c(void);
extern void dual_sprite_attr_emit(void);
extern void dual_target_track(void);
extern void dual_target_track_b(void);
extern void effect_arg_set(void);
extern void elapsed_tick_clamp(void);
extern void elem_field_set(void);
extern void elem_field_set_wrap(void);
extern void elem_flag1(void);
extern void elem_flag100(void);
extern void elem_flag100_wrap(void);
extern void elem_flag8(void);
extern void elem_flag8_wrap(void);
extern void elem_pair_field_set(void);
extern void elem_pair_field_set_alt(void);
extern void elem_pair_field_set_wrap(void);
extern void elem_pair_flag100(void);
extern void elem_pair_flag100_wrap(void);
extern void elem_pair_flag8(void);
extern void elem_pair_flag8_wrap(void);
extern void emit_fx_task_update(void);
extern void emit_tail_ra(void);
extern void emit_tail_zero(void);
extern void emit_task_spawn(void);
extern void emit_task_spawn_b(void);
extern void emitter_30_teardown(void);
extern void empty_leaf_a(void);
extern void empty_leaf_b(void);
extern void empty_leaf_c(void);
extern void empty_leaf_d(void);
extern void empty_leaf_e(void);
extern void empty_ret(void);
extern void engine_record_pair_update(void);
extern void engine_tables_restore(void);
extern void entry_attr_bump_loop(void);
extern void entry_rate_seed(void);
extern void entry_setup_guest(void);
extern void euler_rotmat(void);
extern void euler_rotmat_core(void);
extern void euler_rotmat_neg(void);
extern void euler_rotmat_unpack(void);
extern void ev20_timer_dispatch(void);
extern void ev24_fx_spawn(void);
extern void ev24_fx_spawn_alias(void);
extern void ev2_hitstun_gate_dispatch(void);
extern void ev4_branch_dispatch(void);
extern void ev5_action_select(void);
extern void ev6_guard_sync_dispatch(void);
extern void ev_aux_byte_op(void);
extern void ev_cam_op00(void);
extern void ev_cam_op01(void);
extern void ev_cam_op02(void);
extern void ev_cam_op03(void);
extern void ev_cam_op04(void);
extern void ev_cam_op05(void);
extern void ev_cam_op06(void);
extern void ev_cam_op07(void);
extern void ev_cam_op08(void);
extern void ev_cam_op09(void);
extern void ev_cam_param_dispatch(void);
extern void ev_cam_ret_pc2(void);
extern void ev_cmd_dispatch(void);
extern void ev_spark_spawn(void);
extern void ev_stream_dispatch(void);
extern void event_record_walk(void);
extern void fifo_space_check(void);
extern void fifo_space_sample(void);
extern void fight_timer_announce(void);
extern void fighter_anim_advance(void);
extern void fighter_anim_table_init(void);
extern void fighter_atk_dir(void);
extern void fighter_attach_run(void);
extern void fighter_chan_delta_accum(void);
extern void fighter_combat_reset(void);
extern void fighter_contact_resolve(void);
extern void fighter_emit_state_run(void);
extern void fighter_flash_update(void);
extern void fighter_frame(void);
extern void fighter_frame_triple_emit(void);
extern void fighter_height_check(void);
extern void fighter_height_track(void);
extern void fighter_hud_emit_pair(void);
extern void fighter_link_init(void);
extern void fighter_motion_step(void);
extern void fighter_pair_update(void);
extern void fighter_range_code(void);
extern void fighter_rec_fetch_apply(void);
extern void fighter_record_apply(void);
extern void fighter_record_build(void);
extern void fighter_reinit_tail(void);
extern void fighter_reset_fx(void);
extern void fighter_respawn_init(void);
extern void fighter_script_fsm(void);
extern void fighter_spawn_setup(void);
extern void fighter_spawn_tail(void);
extern void fighter_state_tick(void);
extern void fighter_tint_fade(void);
extern void fighter_trail_emit(void);
extern void file_op_dispatch(void);
extern void file_rec_size_get(void);
extern void file_rec_size_get_zero(void);
extern void file_state_bit24_query(void);
extern void file_state_bit29_query(void);
extern void firework_spawn(void);
extern void firework_task_update(void);
extern void fixed_approach_s16(void);
extern void fixed_point_divide(void);
extern void fixed_point_ret_neg1(void);
extern void fixed_recip_lut(void);
extern void fixed_recip_neg_exp(void);
extern void fixed_rsqrt_q12(void);
extern void fixed_rsqrt_q12_ex(void);
extern void fixed_rsqrt_q12_zero_result(void);
extern void flag_801b55d0_set(void);
extern void flag_table_dump(void);
extern void fld_36e8_publish(void);
extern void fld_fe_nibble_rw(void);
extern void flow_cfg_init(void);
extern void frame_advance_helper(void);
extern void frame_counter_bump(void);
extern void frame_divisor_get(void);
extern void frame_present(void);
extern void frame_stage_09_set(void);
extern void frame_stage_f0_set(void);
extern void frame_tick(void);
extern void fsm_combat_mode_eval(void);
extern void fsm_flags_commit(void);
extern void fsm_mode1_eval(void);
extern void fsm_mode2_flag4000(void);
extern void fsm_mode3_flag1000(void);
extern void fsm_mode_eval(void);
extern void fsm_script_vm_gate(void);
extern void fx_group_alloc(void);
extern void fx_record_alloc(void);
extern void fx_record_init(void);
extern void fx_record_update(void);
extern void game_globals_reset(void);
extern void gate_read_ec(void);
extern void gauge_leaf_update(void);
extern void gauge_scale_fixed(void);
extern void gfx_tbls_init(void);
extern void gp_20_store(void);
extern void gp_20_store_default(void);
extern void gp_bde20_read(void);
extern void gp_slot24_set(void);
extern void gp_slot48_set(void);
extern void gpu_bits_pack_a(void);
extern void gpu_callback_descriptor_match(void);
extern void gpu_callback_dispatch(void);
extern void gpu_callback_resume_next(void);
extern void gpu_callback_state_flags(void);
extern void gpu_clear_image_cmd(void);
extern void gpu_clear_image_cmd2(void);
extern void gpu_clear_otag_r(void);
extern void gpu_command_words_send(void);
extern void gpu_coord_clamp_a(void);
extern void gpu_coord_clamp_b(void);
extern void gpu_coord_pack(void);
extern void gpu_coord_pack_b(void);
extern void gpu_data_reg_read(void);
extern void gpu_disp_mask_set(void);
extern void gpu_draw_env_dma(void);
extern void gpu_draw_env_put(void);
extern void gpu_draw_otag(void);
extern void gpu_draw_sync(void);
extern void gpu_flag_8322_read(void);
extern void gpu_graph_reset(void);
extern void gpu_image_transfer_dma(void);
extern void gpu_load_image_cmd(void);
extern void gpu_mode_regs_apply(void);
extern void gpu_pkt_attr_set(void);
extern void gpu_pkt_cmd_f22c(void);
extern void gpu_pkt_cmd_f238(void);
extern void gpu_pkt_cmd_f264(void);
extern void gpu_pkt_cmd_f2bc(void);
extern void gpu_pkt_cmd_f3dc(void);
extern void gpu_pkt_cmd_f4dc(void);
extern void gpu_pkt_cmd_f4f0(void);
extern void gpu_pkt_cmd_f4fc(void);
extern void gpu_pkt_cmd_f608(void);
extern void gpu_pkt_field2_get(void);
extern void gpu_pkt_grid_build(void);
extern void gpu_pkt_low24_or(void);
extern void gpu_pkt_merge24(void);
extern void gpu_pkt_pack(void);
extern void gpu_pkt_tag_0c3c(void);
extern void gpu_pkt_tag_60(void);
extern void gpu_pkt_tag_74(void);
extern void gpu_pkt_unlink_n(void);
extern void gpu_prim8_emit(void);
extern void gpu_prim_pkt_build(void);
extern void gpu_prim_pkt_emit_cps(void);
extern void gpu_rect_bounds_dbg(void);
extern void gpu_reg_cells_init(void);
extern void gpu_reg_cmd_commit(void);
extern void gpu_side_packet_emit(void);
extern void gpu_sprite_rect_emit(void);
extern void gpu_sprite_rect_emit_mode(void);
extern void gpu_stat_sign(void);
extern void gpu_state_patch_defer(void);
extern void gpu_state_patch_submit_3w(void);
extern void gpu_status_cmd(void);
extern void gpu_tag_cmd_byte_get(void);
extern void gpu_tag_cmd_store(void);
extern void gpu_texclut_pkt(void);
extern void gpu_texpage_pack(void);
extern void gpu_texprim_pkt_emit_cps(void);
extern void group_fx_spawn(void);
extern void gte_avsz3_wrap(void);
extern void gte_avsz4_wrap(void);
extern void gte_copctrl_reload_task(void);
extern void gte_cw_d000_set(void);
extern void gte_dpcl_vec3(void);
extern void gte_dpct_vec3(void);
extern void gte_intpl_vec3(void);
extern void gte_light_load(void);
extern void gte_light_set(void);
extern void gte_light_set_q4(void);
extern void gte_lwc2_r0_r1(void);
extern void gte_mat_vec_swap(void);
extern void gte_matrix_base_set(void);
extern void gte_mvmva_add(void);
extern void gte_mvmva_vec3(void);
extern void gte_ofs_set(void);
extern void gte_op_a00428(void);
extern void gte_op_vec3_a(void);
extern void gte_op_vec3_b(void);
extern void gte_persp_batch(void);
extern void gte_points_xform(void);
extern void gte_quad_attr_emit(void);
extern void gte_rot_load(void);
extern void gte_rtps3_sxy_pack(void);
extern void gte_rtps3_sxy_pack_ctrl(void);
extern void gte_rtps_vec3(void);
extern void gte_rtps_xform1(void);
extern void gte_rtps_xform1_raw(void);
extern void gte_rtps_xform3(void);
extern void gte_rtps_xform3_t(void);
extern void gte_screen_init_defer(void);
extern void gte_screen_init_hi_entry(void);
extern void gte_sqr_vec3_b(void);
extern void gte_tr_load(void);
extern void gte_vec3_normalize(void);
extern void gte_vec_transform_emit(void);
extern void gte_xform1_ir(void);
extern void gte_xform3_ip(void);
extern void gte_xform3_nold(void);
extern void gte_xform3_t_ip(void);
extern void gte_xform_accum(void);
extern void gte_xform_add_off(void);
extern void gte_xform_norm3pts(void);
extern void gte_xform_packet(void);
extern void guard_callee_a0(void);
extern void guard_callee_a1(void);
extern void guard_callee_b0(void);
extern void guard_callee_b1(void);
extern void guard_callee_c0(void);
extern void guard_callee_c1(void);
extern void guard_callee_d0(void);
extern void guard_callee_d1(void);
extern void guard_dispatch_a(void);
extern void guard_dispatch_b(void);
extern void guard_dispatch_c(void);
extern void guard_dispatch_d(void);
extern void guest_bzero(void);
extern void guest_main(void);
extern void guest_memcpy(void);
extern void guest_memset(void);
extern void guest_memset_b(void);
extern void guest_noop(void);
extern void guest_start(void);
extern void heap_ptr_fixup(void);
extern void heap_record_emit(void);
extern void heap_serialize(void);
extern void heap_serialize_tag_01000000(void);
extern void heap_serialize_tag_01000008(void);
extern void heap_serialize_tag_01000009(void);
extern void heap_serialize_tag_0100000a(void);
extern void heap_serialize_tag_0100000c(void);
extern void heap_serialize_tag_0100000d(void);
extern void heap_serialize_tag_0100000e(void);
extern void heap_serialize_tag_01000010(void);
extern void heap_serialize_tag_01000011(void);
extern void heap_serialize_tag_01000012(void);
extern void heap_serialize_tag_01000014(void);
extern void heap_serialize_tag_01000015(void);
extern void heap_serialize_tag_01000016(void);
extern void heap_serialize_tag_08(void);
extern void heap_serialize_tag_0a(void);
extern void heap_serialize_tag_0c(void);
extern void heap_serialize_tag_0e(void);
extern void heap_serialize_tag_10(void);
extern void heap_serialize_tag_12(void);
extern void heap_serialize_tag_14(void);
extern void heap_serialize_tag_16(void);
extern void heap_serialize_tag_40048(void);
extern void heap_serialize_tag_40049(void);
extern void heap_serialize_tag_4004c(void);
extern void heap_serialize_tag_4004d(void);
extern void heap_serialize_tag_40050(void);
extern void heap_serialize_tag_40051(void);
extern void heap_serialize_tag_40054(void);
extern void heap_serialize_tag_40055(void);
extern void hit_chain_clear(void);
extern void hit_elig_check(void);
extern void hit_pose_swap(void);
extern void hit_react_apply(void);
extern void hit_scale_calc(void);
extern void hit_spark_seq_task_update(void);
extern void hit_spark_spawn(void);
extern void hitbox_corners_xform(void);
extern void hitbox_pair_test(void);
extern void hitbox_wall_collide(void);
extern void hitbox_xform_epilogue(void);
extern void hitbox_xform_flag_pair(void);
extern void hitbox_xform_node_commit(void);
extern void hitrec_table_clear(void);
extern void hp_bar_tick(void);
extern void hud_announce(void);
extern void hud_cell_frame_set(void);
extern void hud_digits_color(void);
extern void hud_gauge_frame_emit(void);
extern void hud_gauge_render(void);
extern void hud_name_fixup(void);
extern void hud_prim_init(void);
extern void hud_slot_blitter(void);
extern void hud_sprite_desc_init(void);
extern void hud_state_machine(void);
extern void hud_text_a(void);
extern void hud_text_b(void);
extern void hud_text_blk(void);
extern void hud_text_blk_alt(void);
extern void hud_text_c(void);
extern void hud_text_d(void);
extern void hud_time_score_draw(void);
extern void impact_fx_emit_tick(void);
extern void impact_fx_spawn(void);
extern void impact_fx_type_alias(void);
extern void impact_fx_update(void);
extern void indexed_desc_dispatch(void);
extern void indexed_task_spawn(void);
extern void intro_movie_state(void);
extern void iris_wipe_spawn(void);
extern void iris_wipe_update(void);
extern void isqrt(void);
extern void isqrt_refine(void);
extern void job_counter_sign(void);
extern void job_pump_filter(void);
extern void job_result_poll_stable(void);
extern void job_state_query(void);
extern void job_wait_pump(void);
extern void job_wait_pump_b(void);
extern void keyframe_advance(void);
extern void keyframe_blend_apply(void);
extern void keyframe_cursor_search(void);
extern void ko_count_announce(void);
extern void ko_count_announce_alt_1014(void);
extern void ko_count_announce_b(void);
extern void launch_vel_update(void);
extern void lazy_node_wrap(void);
extern void lut_cos_q12(void);
extern void lut_mask_clear(void);
extern void lut_mask_or(void);
extern void lut_q12_tail_pos(void);
extern void lut_sat_sign(void);
extern void lut_sin_q12(void);
extern void lut_tail_neg(void);
extern void lut_tail_pos(void);
extern void lzss_decode(void);
extern void lzss_trap(void);
extern void mat3x3_build(void);
extern void mat3x3_build_wrap(void);
extern void match_end_check(void);
extern void match_loop(void);
extern void match_mode_set(void);
extern void match_setup_apply(void);
extern void matrix_vec3_apply(void);
extern void mc_action_dispatch(void);
extern void mc_action_dispatch_b(void);
extern void mc_bright_reload(void);
extern void mc_busy_flag_get(void);
extern void mc_chan_job_stable_poll(void);
extern void mc_cmd_byte_get(void);
extern void mc_confirm_dispatch(void);
extern void mc_data_read(void);
extern void mc_data_write(void);
extern void mc_date_serial_cmp(void);
extern void mc_dialog_bit4(void);
extern void mc_file_cmd(void);
extern void mc_file_cmd_stable_poll(void);
extern void mc_file_cmd_stable_poll_alt(void);
extern void mc_init_reset(void);
extern void mc_job_a_result_poll(void);
extern void mc_job_b_result_poll(void);
extern void mc_job_issue_a(void);
extern void mc_job_issue_b(void);
extern void mc_mode_nibble_rw(void);
extern void mc_op_dispatch(void);
extern void mc_op_dispatch_b(void);
extern void mc_op_result_poll(void);
extern void mc_op_result_poll_alt(void);
extern void mc_op_seq_probe(void);
extern void mc_op_wait_stable(void);
extern void mc_pad_button_handler(void);
extern void mc_read_queue(void);
extern void mc_session(void);
extern void mc_session_b(void);
extern void mc_slot_action(void);
extern void mc_state_flag_nudge(void);
extern void mc_state_init(void);
extern void mcslotop_noop_a(void);
extern void mcslotop_noop_b(void);
extern void mcslotop_ret0_60(void);
extern void mcslotop_ret0_70(void);
extern void mcslotop_ret0_78(void);
extern void mcslotop_ret0_80(void);
extern void mcslotop_ret0_88(void);
extern void mcslotop_ret0_90(void);
extern void mcslotop_ret0_a8(void);
extern void mcslotop_ret0_b0(void);
extern void mcslotop_ret0_b8(void);
extern void mcslotop_ret0_c0(void);
extern void mcslotop_ret_neg99(void);
extern void mdec_decode_issue(void);
extern void mdec_error_reset(void);
extern void mdec_parambuf_commit(void);
extern void mdec_parambuf_restore(void);
extern void mdec_pump_a(void);
extern void mdec_pump_b(void);
extern void mdec_stat_wait_a(void);
extern void mdec_stat_wait_b(void);
extern void mdec_status_read(void);
extern void mem_move(void);
extern void memcard_block_verify(void);
extern void memcard_dialog_80157ad0(void);
extern void memcard_dialog_80157b14(void);
extern void memcard_dialog_80157b20(void);
extern void memcard_dialog_80157b74(void);
extern void memcard_dialog_80157bc4(void);
extern void memcard_dialog_80157c00(void);
extern void memcard_dialog_80157ca0(void);
extern void memcard_dialog_80157cdc(void);
extern void memcard_dialog_80157d10(void);
extern void memcard_dialog_80157d28(void);
extern void memcard_dialog_80157d84(void);
extern void memcard_dialog_80157d9c(void);
extern void memcard_dialog_80157dc8(void);
extern void memcard_dialog_80157de0(void);
extern void memcard_dialog_80157ec4(void);
extern void memcard_dialog_80157f0c(void);
extern void memcard_dialog_80157f18(void);
extern void memcard_dialog_80157f6c(void);
extern void memcard_dialog_80157fbc(void);
extern void memcard_dialog_80158000(void);
extern void memcard_dialog_80158058(void);
extern void memcard_dialog_80158070(void);
extern void memcard_dialog_8015813c(void);
extern void memcard_dialog_80158170(void);
extern void memcard_dialog_80158188(void);
extern void memcard_dialog_801581e4(void);
extern void memcard_dialog_801581fc(void);
extern void memcard_dialog_80158228(void);
extern void memcard_dialog_80158230(void);
extern void memcard_err_sentinel(void);
extern void memcard_file_flow(void);
extern void memcard_flow_arm_flag(void);
extern void memcard_flow_poll_node(void);
extern void memcard_flow_state_dispatch(void);
extern void memcard_flow_triage(void);
extern void memcard_info_query(void);
extern void memcard_op_fmt_check(void);
extern void memcard_op_fmt_format(void);
extern void memcard_op_fmt_save(void);
extern void memcard_poll_frame(void);
extern void memcard_slot_poll(void);
extern void memcard_stat_pct_call(void);
extern void memcard_tick(void);
extern void memmap_debug_dump(void);
extern void menu_noop(void);
extern void menu_quad_reset_redraw(void);
extern void menu_res_load_sm(void);
extern void menu_row_paint(void);
extern void menu_row_paint_b(void);
extern void menu_sprite_load_sm(void);
extern void menu_step_a(void);
extern void menu_step_b(void);
extern void menu_stepper_button_wait(void);
extern void menu_stepper_input(void);
extern void menu_stepper_masked_sweep(void);
extern void menu_stepper_redraw(void);
extern void menu_stepper_row_dispatch(void);
extern void menu_stepper_sm(void);
extern void menu_stepper_state_advance(void);
extern void midpoint_angles_set(void);
extern void mode3_dispatch(void);
extern void mode_flag_pair_set(void);
extern void mode_name_announce(void);
extern void mode_name_case_practice(void);
extern void mode_name_case_vs(void);
extern void mode_name_case_watch(void);
extern void mode_select_commit(void);
extern void mode_select_wrapper(void);
extern void mode_string_dispatch(void);
extern void motion_blend_frame(void);
extern void motion_integrator_tail(void);
extern void motion_turn_update(void);
extern void name_rec_gate(void);
extern void name_rec_insert(void);
extern void node_distance_check(void);
extern void node_lazy_attach(void);
extern void node_list_collect(void);
extern void node_list_walk_a(void);
extern void node_list_walk_b(void);
extern void node_list_walk_c(void);
extern void node_list_walk_d(void);
extern void node_list_walk_e(void);
extern void node_param_quad_set(void);
extern void node_table_lookup_emit(void);
extern void node_translate_tree(void);
extern void node_tree_free(void);
extern void node_xform_apply(void);
extern void noop_a(void);
extern void noop_b(void);
extern void noop_c(void);
extern void noop_d(void);
extern void noop_e(void);
extern void noop_f(void);
extern void noop_fn(void);
extern void noop_fn_b(void);
extern void oam_list_rebuild(void);
extern void obj_flag34_clear(void);
extern void obj_flag34_set(void);
extern void offset_table_lookup(void);
extern void one_shot_init(void);
extern void op_ad38c_ctx_store(void);
extern void op_ad38c_store(void);
extern void op_anim_delta_walk(void);
extern void op_cached_lookup(void);
extern void op_cached_lookup_b(void);
extern void op_cached_lookup_c(void);
extern void op_cached_node_alloc(void);
extern void op_call_38040(void);
extern void op_call_a984c(void);
extern void op_call_a99e0(void);
extern void op_call_ad38c(void);
extern void op_call_rtps3_a(void);
extern void op_call_rtps3_b(void);
extern void op_call_rtps3_t_a(void);
extern void op_call_rtps3_t_b(void);
extern void op_cb1_store_ctx8(void);
extern void op_cb2_store_ctx8(void);
extern void op_cb4_store_ctx8(void);
extern void op_chan_fn_invoke(void);
extern void op_cond_call_store(void);
extern void op_ctx8_cell_free(void);
extern void op_ctx8_cell_free_b(void);
extern void op_ctx8_lazy_fill(void);
extern void op_ctx_chain3(void);
extern void op_ctx_fc_set(void);
extern void op_ctx_guard_call(void);
extern void op_ctx_node_attach(void);
extern void op_ctx_validate_call(void);
extern void op_dbg_dump4(void);
extern void op_dbg_dump5(void);
extern void op_dbg_dump_node(void);
extern void op_dbg_dump_ring(void);
extern void op_dbg_dump_tbl(void);
extern void op_deref14_gate_hadd(void);
extern void op_deref14_gate_hadd_inv(void);
extern void op_dword_add4(void);
extern void op_dword_add4_entry(void);
extern void op_dword_add4_ret(void);
extern void op_dword_add4_ret_b(void);
extern void op_dword_add_field2(void);
extern void op_dword_add_idx2(void);
extern void op_dword_and_store(void);
extern void op_dword_clear(void);
extern void op_dword_mul_store(void);
extern void op_dword_shl_field(void);
extern void op_field_store_idx(void);
extern void op_flag_fn_check(void);
extern void op_frame_advance(void);
extern void op_g4c_bval_store(void);
extern void op_g4c_cnt_gate_store(void);
extern void op_gbase_i16_store(void);
extern void op_gbase_i16b_store(void);
extern void op_gbase_pair_init(void);
extern void op_globals_reset_shift(void);
extern void op_gp_cond_add(void);
extern void op_gp_cond_store(void);
extern void op_gp_deref18_add_s16(void);
extern void op_gp_deref8_s16_add(void);
extern void op_gp_deref_store14(void);
extern void op_gp_dword_sub(void);
extern void op_gp_indexed_byte_store(void);
extern void op_gpf14_a72a0(void);
extern void op_gpf14_a72a0_b(void);
extern void op_gpf14_anim_alloc(void);
extern void op_gpf14_anim_alloc_b(void);
extern void op_guarded_call(void);
extern void op_hmask_and_store(void);
extern void op_hpair_accum(void);
extern void op_hpair_store_0e_36(void);
extern void op_hpair_store_16_3e(void);
extern void op_hsub_hstore(void);
extern void op_hsub_to_deref14(void);
extern void op_hword_clear(void);
extern void op_hword_pair_add(void);
extern void op_idx2_hsub_hstore(void);
extern void op_idx_byte_copy(void);
extern void op_idx_hadd_hstore(void);
extern void op_job_alloc_init(void);
extern void op_job_submit_ab(void);
extern void op_job_submit_init(void);
extern void op_list_head_reset(void);
extern void op_mat3_build_opt(void);
extern void op_node_alloc_init(void);
extern void op_node_attach_store(void);
extern void op_node_count16(void);
extern void op_node_count_flagged(void);
extern void op_node_rebucket(void);
extern void op_node_register(void);
extern void op_pair_f0f8_store(void);
extern void op_pair_rec_init(void);
extern void op_pair_store(void);
extern void op_pick_a74xx(void);
extern void op_ptr_advance4(void);
extern void op_rand_i8(void);
extern void op_row4_tbl_fetch(void);
extern void op_s16_d298_store(void);
extern void op_s16_d29c_store(void);
extern void op_s16_store14(void);
extern void op_set_gp14(void);
extern void op_set_gp14_alias(void);
extern void op_slot_free(void);
extern void op_state_dispatch(void);
extern void op_tag_E_set(void);
extern void op_tag_F_set(void);
extern void op_tag_G_set(void);
extern void op_tag_K_set(void);
extern void op_tag_L_set(void);
extern void op_tag_dispatch(void);
extern void op_tbl_elem_copy(void);
extern void op_tblwalk_store(void);
extern void op_tblwalk_store_b(void);
extern void op_trace_print_a(void);
extern void op_trace_print_b(void);
extern void op_u16_idx_copy(void);
extern void op_u16_idx_set(void);
extern void op_u16_off2_copy(void);
extern void op_u32_idx_copy_ctx(void);
extern void op_u32_idx_copy_n(void);
extern void op_dword_sra(void);
extern void op_u32_idx_add_n(void);
extern void op_u32_idx_sub(void);
extern void op_dword_off2_sub(void);
extern void op_dword_idx_mul(void);
extern void desc_cond_word_init(void);
extern void op_sin_store_a(void);
extern void op_sin_store_b(void);
extern void op_u32_idx_zero(void);
extern void op_u32_idx_zero_n(void);
extern void op_u32_off2_copy(void);
extern void op_verts_a558(void);
extern void op_verts_a618(void);
extern void op_verts_a7e8(void);
extern void op_walk_dispatch_a(void);
extern void op_walk_dispatch_b(void);
extern void op_walk_dispatch_c(void);
extern void op_walk_dispatch_d(void);
extern void op_walk_dispatch_e(void);
extern void op_walk_dispatch_f(void);
extern void op_wrap_8da2c_a(void);
extern void op_wrap_8da2c_b(void);
extern void op_wrap_8dac0_a(void);
extern void op_wrap_8dac0_b(void);
extern void op_wrap_8de6c_a(void);
extern void op_wrap_8de6c_b(void);
extern void op_wrap_8e028_a(void);
extern void op_wrap_8e028_b(void);
extern void op_wrap_a73e4(void);
extern void op_wrap_a7498(void);
extern void op_wrap_a74f0(void);
extern void op_wrap_ac9b8(void);
extern void op_wrap_acb08(void);
extern void options_menu_alloc(void);
extern void options_menu_stepper_cb(void);
extern void options_page_dispatch(void);
extern void options_pages_reset(void);
extern void options_state_machine(void);
extern void orbit_fx_spawn(void);
extern void ot_packet_chain_fixup(void);
extern void packed_field_store(void);
extern void packed_u16_expand(void);
extern void packet_timer_update(void);
extern void pad_edge_scan(void);
extern void pad_handler_a(void);
extern void pad_handler_b(void);
extern void pad_handler_c(void);
extern void pad_hist_record(void);
extern void pad_record_init(void);
extern void pad_slot_state_walk(void);
extern void pad_slot_walk_case01_resume(void);
extern void pad_slot_walk_case2_resume(void);
extern void pad_slot_walk_case6_resume(void);
extern void pad_slot_walk_decay_resume(void);
extern void pad_slot_walk_tail_resume(void);
extern void pad_state_refresh(void);
extern void page_table_ptr_set(void);
extern void pair_depth_set(void);
extern void pair_update_attach_tail(void);
extern void paired_task_cb(void);
extern void palette_attr_record_write(void);
extern void part_desc_clear(void);
extern void part_desc_clear_gate(void);
extern void part_field4c_clear(void);
extern void part_flag100_set(void);
extern void part_link_tail(void);
extern void part_link_unlink(void);
extern void part_matrix_compute(void);
extern void part_record_reset(void);
extern void part_skin_emit(void);
extern void particle_burst_spawn(void);
extern void particle_burst_update(void);
extern void peak_track(void);
extern void pending_gate_guest(void);
extern void pending_hit_a_clear(void);
extern void pending_hit_b_clear(void);
extern void pending_work_drain(void);
extern void per_side_setup(void);
extern void perm_table_apply(void);
extern void perm_table_load(void);
extern void picker_table_shuffle(void);
extern void player_light_apply(void);
extern void player_name_entry(void);
extern void players_ctrl_init(void);
extern void please_wait_announce(void);
extern void popup_field_update(void);
extern void popup_spawn(void);
extern void pose_chain_build(void);
extern void post_battle_dispatch(void);
extern void post_battle_dispatch_sel(void);
extern void post_battle_side_commit(void);
extern void post_confirm_config_build(void);
extern void prim_attr_repack(void);
extern void prim_attr_word_set(void);
extern void prim_avsz3_cull_emit_58(void);
extern void prim_batch_emit(void);
extern void prim_cull2_emit_30(void);
extern void prim_cull3_emit_40(void);
extern void prim_cull3_emit_48(void);
extern void prim_cull3_emit_50(void);
extern void prim_cull3_emit_58(void);
extern void prim_cull3_emit_68(void);
extern void prim_depth_shade_emit(void);
extern void prim_depth_shade_emit_40(void);
extern void prim_depth_shade_emit_50(void);
extern void prim_depth_shade_emit_58(void);
extern void prim_depth_shade_emit_68(void);
extern void prim_depth_shade_emit_70(void);
extern void prim_depth_shade_emit_88(void);
extern void prim_depth_shade_emit_a854(void);
extern void prim_depth_shade_emit_a9d8(void);
extern void prim_depth_shade_emit_a9f8(void);
extern void prim_emit_3c(void);
extern void prim_emit_48(void);
extern void prim_emit_4c(void);
extern void prim_emit_5c(void);
extern void prim_emit_60(void);
extern void prim_emit_64(void);
extern void prim_emit_6c(void);
extern void prim_emit_74(void);
extern void prim_emit_78(void);
extern void prim_emit_80(void);
extern void prim_emit_80b(void);
extern void prim_emit_8c(void);
extern void prim_emit_98(void);
extern void prim_emit_a8(void);
extern void prim_emit_ptr_50(void);
extern void prim_emit_ptr_54(void);
extern void prim_emit_ptr_68(void);
extern void prim_emit_quad_ot_fix(void);
extern void prim_emit_quad_ot_idx(void);
extern void prim_emit_quad_tex_ot(void);
extern void prim_emit_ret_a0(void);
extern void prim_emit_ret_v0(void);
extern void prim_emit_tail_advance(void);
extern void prim_emit_tri_ot_fix(void);
extern void prim_emit_tri_ot_idx(void);
extern void prim_emit_tri_tex_ot(void);
extern void prim_emit_xform_a(void);
extern void prim_emit_xform_b(void);
extern void prim_group_alloc(void);
extern void prim_group_build(void);
extern void prim_group_gc(void);
extern void prim_list_gte_invoke(void);
extern void prim_list_persp_step(void);
extern void prim_nclip_cull_emit_40(void);
extern void prim_nclip_cull_emit_48(void);
extern void prim_nclip_cull_emit_50(void);
extern void prim_nclip_cull_emit_58(void);
extern void prim_nclip_cull_emit_68(void);
extern void prim_nclip_emit_4c(void);
extern void prim_nclip_emit_50(void);
extern void prim_nclip_emit_5c(void);
extern void prim_nclip_emit_60(void);
extern void prim_nclip_emit_64(void);
extern void prim_nclip_emit_6c(void);
extern void prim_nclip_emit_74(void);
extern void prim_nclip_emit_80(void);
extern void prim_nclip_emit_80b(void);
extern void prim_nclip_emit_8c(void);
extern void prim_nclip_emit_98(void);
extern void prim_nclip_emit_a8(void);
extern void prim_packet_init(void);
extern void prim_packet_init_tex(void);
extern void prim_persp_cull_emit_40(void);
extern void prim_persp_cull_emit_48(void);
extern void prim_persp_cull_emit_50(void);
extern void prim_persp_cull_emit_58(void);
extern void prim_persp_cull_emit_68(void);
extern void prim_persp_emit_78(void);
extern void prim_persp_ot_emit(void);
extern void prim_persp_ot_emit_112(void);
extern void prim_persp_ot_emit_50(void);
extern void prim_persp_ot_emit_58(void);
extern void prim_persp_ot_emit_68(void);
extern void prim_persp_ot_emit_70(void);
extern void prim_persp_ot_emit_88(void);
extern void prim_persp_ot_emit_var(void);
extern void prim_persp_ot_emit_var_112(void);
extern void prim_persp_rtps_cull_emit_50(void);
extern void prim_persp_rtps_cull_emit_58(void);
extern void prim_persp_rtps_cull_emit_68(void);
extern void prim_persp_rtps_cull_emit_70(void);
extern void prim_persp_rtps_cull_emit_88(void);
extern void prim_point_emit_48(void);
extern void prim_poly_emit_3c(void);
extern void prim_poly_emit_50(void);
extern void prim_poly_emit_54(void);
extern void prim_poly_emit_54b(void);
extern void prim_poly_emit_5c(void);
extern void prim_poly_emit_64(void);
extern void prim_poly_emit_64_vs(void);
extern void prim_poly_emit_68(void);
extern void prim_poly_emit_6c(void);
extern void prim_poly_emit_6c_tex(void);
extern void prim_poly_emit_6cb(void);
extern void prim_poly_emit_6cc(void);
extern void prim_poly_emit_78(void);
extern void prim_poly_emit_78b(void);
extern void prim_poly_emit_88(void);
extern void prim_poly_emit_88b(void);
extern void prim_quad_emit_54(void);
extern void prim_quad_emit_5c(void);
extern void prim_rtps_cull_emit_50(void);
extern void prim_rtps_cull_emit_58(void);
extern void prim_rtps_cull_emit_68(void);
extern void prim_rtps_cull_emit_70(void);
extern void prim_rtps_cull_emit_88(void);
extern void prim_tag_set(void);
extern void prim_task_run(void);
extern void prim_tri_batch_rtpt(void);
extern void prim_vert3_ot_emit_40(void);
extern void prim_vert3_ot_emit_58(void);
extern void prim_vert3_ot_emit_60(void);
extern void prim_vert3_ot_emit_78(void);
extern void prim_xform3_task_run(void);
extern void prim_xform3_task_run_b(void);
extern void prim_xform_emit(void);
extern void prim_xform_emit_104(void);
extern void prim_xform_emit_64(void);
extern void prim_xform_emit_80(void);
extern void prim_xform_emit_88(void);
extern void print_dispatch_guest(void);
extern void print_dispatch_selfdesc_guest(void);
extern void print_mode_dispatch_b(void);
extern void print_mode_dispatch_guest(void);
extern void printf_arg_byte(void);
extern void printf_arg_dec(void);
extern void printf_arg_dec_l(void);
extern void printf_arg_hex(void);
extern void printf_arg_oct(void);
extern void printf_arg_oct_l(void);
extern void printf_arg_word(void);
extern void printf_core(void);
extern void printf_core_piece_e86c(void);
extern void printf_core_piece_e8cc(void);
extern void printf_core_piece_e8d0(void);
extern void printf_core_piece_e904(void);
extern void printf_core_piece_e910(void);
extern void printf_core_piece_ebc0(void);
extern void printf_core_piece_ebd4(void);
extern void printf_flags_h_set(void);
extern void printf_flags_l_set(void);
extern void printf_forward_guest(void);
extern void printf_piece_8018e63c(void);
extern void printf_piece_8018e64c(void);
extern void printf_piece_8018e654(void);
extern void printf_piece_8018e670(void);
extern void printf_piece_8018e678(void);
extern void printf_piece_8018e680(void);
extern void printf_piece_8018e708(void);
extern void printf_piece_8018e710(void);
extern void printf_piece_8018e76c(void);
extern void proj_coord_gte_emit(void);
extern void pt_box_radius_test(void);
extern void qbyte_take(void);
extern void quad_fx_spawn(void);
extern void quad_fx_update(void);
extern void quad_gauge_emit(void);
extern void quad_redraw_flag(void);
extern void quad_strip_emit_a(void);
extern void quad_strip_emit_b(void);
extern void queue_slot_peek(void);
extern void radial_glow_draw(void);
extern void rand_lcg(void);
extern void rand_lo16_store(void);
extern void rand_seed(void);
extern void rand_word_store(void);
extern void range_circle_test(void);
extern void range_circle_test_tail(void);
extern void rec16_copy_exit(void);
extern void rec16_fill(void);
extern void rec_chase_head(void);
extern void rec_chase_miss_a(void);
extern void rec_chase_miss_b(void);
extern void rec_chase_next(void);
extern void rec_clear_irq(void);
extern void rec_copy_init(void);
extern void rec_f8_scan(void);
extern void rec_f8_scan_miss(void);
extern void rec_f8_scan_next(void);
extern void rec_f8_scan_ret(void);
extern void rec_fa0_clear(void);
extern void rec_fa0_noop(void);
extern void rec_fa0_set(void);
extern void rec_fa0_set_or_ff(void);
extern void rec_fa0_sub_clamp(void);
extern void rec_fec_clear(void);
extern void rec_fec_inc(void);
extern void rec_find_ge_e(void);
extern void rec_find_lt_f8(void);
extern void rec_flag1_set(void);
extern void rec_flag_scan(void);
extern void rec_flag_scan_next(void);
extern void rec_hibyte_pair_swap(void);
extern void rec_noop_a(void);
extern void rec_noop_b(void);
extern void rec_slot_scan(void);
extern void rec_sorted_lookup(void);
extern void rec_tbl_copy_a0_a3(void);
extern void rec_tbl_copy_a0_t0(void);
extern void rec_tbl_copy_a3_a0(void);
extern void rec_tbl_copy_dfl_a0(void);
extern void rec_tbl_copy_t0_a0(void);
extern void rec_timer_pair_clear(void);
extern void rec_u32_store(void);
extern void record_copy_1a(void);
extern void record_field_step(void);
extern void record_flag_byte_clear(void);
extern void record_flag_byte_set(void);
extern void record_init_sweep(void);
extern void record_state_stepper(void);
extern void record_struct_dump(void);
extern void record_table_expand_a(void);
extern void record_table_expand_b(void);
extern void record_table_select(void);
extern void rect_prim_spawn(void);
extern void rect_prim_tick(void);
extern void rectbl_entry_resolve(void);
extern void regwin_init_0c(void);
extern void regwin_init_0c_114(void);
extern void regwin_init_0c_dc(void);
extern void regwin_init_40(void);
extern void regwin_init_68(void);
extern void regwin_init_dc(void);
extern void regwin_init_sh(void);
extern void regwin_init_sh2(void);
extern void reset_combat_record(void);
extern void reset_combat_slots(void);
extern void reset_guest(void);
extern void reset_sprite_ot_block(void);
extern void resource_rebuild_a(void);
extern void resource_rebuild_b(void);
extern void resource_task_prepare(void);
extern void results_record_build(void);
extern void results_scoreboard(void);
extern void ret_nop(void);
extern void ret_one(void);
extern void ret_one_b(void);
extern void ret_one_c(void);
extern void ret_one_d(void);
extern void ret_stub_b(void);
extern void ret_stub_c(void);
extern void ret_stub_d(void);
extern void ret_t0_lo16(void);
extern void ret_zero_a(void);
extern void ret_zero_b(void);
extern void ret_zero_c(void);
extern void ret_zero_d(void);
extern void ret_zero_e_entry_0x80161630(void);
extern void ret_zero_f(void);
extern void ret_zero_g(void);
extern void ret_zero_h(void);
extern void rgb_triple_store(void);
extern void ring_effect_task_update(void);
extern void rotate_xy_pairs(void);
extern void rotmat2_build(void);
extern void rotmat2_build_s16(void);
extern void rotmat2_pair_build(void);
extern void rotmat2_pair_build_word(void);
extern void rotmat_half_euler_a(void);
extern void rotmat_half_euler_b(void);
extern void rotmat_rtps_build(void);
extern void rotmat_rtps_build_half(void);
extern void round_announce_block(void);
extern void round_banner_draw(void);
extern void rtps_basis_xform(void);
extern void rtps_point_xform(void);
extern void rtps_point_xform2(void);
extern void rtps_pt_xform(void);
extern void s16_dec_with_floor(void);
extern void save_blk_cmp32(void);
extern void save_block_init(void);
extern void save_channel_init_commit(void);
extern void save_defaults_fill(void);
extern void save_flow_state_machine(void);
extern void save_load_state_machine(void);
extern void save_menu_stepper_cb(void);
extern void save_rec_table_copy(void);
extern void save_slot_state_fixup(void);
extern void save_state_machine_alt(void);
extern void save_tables_commit(void);
extern void scene_cursor_set(void);
extern void scene_emit_setup(void);
extern void scene_emit_xform(void);
extern void scene_entry(void);
extern void scene_leaf_ret(void);
extern void scene_node_walk(void);
extern void scene_op_flush(void);
extern void scene_op_next(void);
extern void scene_op_step(void);
extern void scene_op_tick(void);
extern void scene_prim_tag_dispatch(void);
extern void scratch_013_set(void);
extern void scratch_zero_reset(void);
extern void scratchpad_pair_init(void);
extern void screen_flow_state_machine(void);
extern void screen_menu_stepper_cb(void);
extern void script_ctx28_clear(void);
extern void script_entry_walk(void);
extern void script_move_timer_eval(void);
extern void script_op_dispatch(void);
extern void script_stream_tick(void);
extern void scriptop_add(void);
extern void scriptop_add_src_cases(void);
extern void scriptop_bra(void);
extern void scriptop_bra_pc_commit(void);
extern void scriptop_bra_piece(void);
extern void scriptop_bra_subops(void);
extern void scriptop_bsr(void);
extern void scriptop_bsr_0x80183430(void);
extern void scriptop_bsr_0x8018344c(void);
extern void scriptop_bsr_0x80183514(void);
extern void scriptop_bsr_entry(void);
extern void scriptop_camera(void);
extern void scriptop_chk(void);
extern void scriptop_chk_80183ce4(void);
extern void scriptop_chk_80183cf0(void);
extern void scriptop_chk_state_bits(void);
extern void scriptop_cmp(void);
extern void scriptop_div(void);
extern void scriptop_end(void);
extern void scriptop_gpad(void);
extern void scriptop_move(void);
extern void scriptop_move_ext_cases(void);
extern void scriptop_mul(void);
extern void scriptop_ret(void);
extern void scriptop_ret_cond_0x801835d0(void);
extern void scriptop_ret_cond_0x801835e8(void);
extern void scriptop_ret_cond_0x80183600(void);
extern void scriptop_ret_cond_0x80183618(void);
extern void scriptop_ret_pop_0x80183594(void);
extern void scriptop_sflag(void);
extern void scriptop_sub(void);
extern void scriptop_wait(void);
extern void scriptop_wait_80183964(void);
extern void scriptop_wait_8018397c(void);
extern void scriptop_wait_80183988(void);
extern void scriptop_wait_80183a48(void);
extern void scriptop_wait_80183a74(void);
extern void scriptop_wait_80183aa4(void);
extern void scriptop_wait_atk3_foe(void);
extern void scriptop_wait_atk3_self(void);
extern void scriptop_wait_fragment_8018371c(void);
extern void scriptop_wait_fragment_801837b0(void);
extern void scriptop_wait_fragment_801838b0(void);
extern void scriptop_wait_fragment_801838e8(void);
extern void scroll_attr_100_update(void);
extern void scroll_cfg_set(void);
extern void scroll_offset_accumulate(void);
extern void scroll_offset_set(void);
extern void scroll_offset_y_get(void);
extern void se_value_select(void);
extern void seg_sphere_hit(void);
extern void select_confirm_handler(void);
extern void select_cursor_step(void);
extern void select_phase_gate(void);
extern void select_phase_update(void);
extern void select_screen_tick(void);
extern void selection_stat_bump(void);
extern void set_graph_debug(void);
extern void side_flag_merge(void);
extern void side_phase_advance(void);
extern void side_phase_commit(void);
extern void skeleton_init(void);
extern void skeleton_pose_step(void);
extern void slot_action_dump(void);
extern void slot_apply_guest(void);
extern void slot_attr_packet_build(void);
extern void slot_byte_commit(void);
extern void slot_display_pos(void);
extern void slot_field_clear(void);
extern void slot_field_clear_wrap(void);
extern void slot_flags_patch(void);
extern void slot_height_proj(void);
extern void slot_icon_nibble_resolve(void);
extern void slot_mark2_set(void);
extern void slot_name_measure(void);
extern void slot_status_fill(void);
extern void slot_triple_set(void);
extern void slot_triple_tick(void);
extern void spark_trail_task_update(void);
extern void speech_bubble_spawn(void);
extern void speech_effect_emit_task(void);
extern void speech_print_task_update(void);
extern void sphere_pt_hit(void);
extern void spr_attr_alloc_a(void);
extern void spr_attr_alloc_b(void);
extern void spr_attr_alloc_c(void);
extern void spr_desc_a(void);
extern void spr_desc_b(void);
extern void spr_desc_c(void);
extern void spr_desc_slot_alloc(void);
extern void spr_desc_slot_alloc_commit(void);
extern void spr_desc_tbl_a_init(void);
extern void spr_desc_tbl_b_init(void);
extern void spr_draw_cond(void);
extern void spr_draw_off(void);
extern void spr_draw_pair(void);
extern void spr_pool_a_alloc(void);
extern void spr_pool_a_alloc_commit(void);
extern void spr_pool_b_alloc(void);
extern void spr_pool_b_commit(void);
extern void spr_prim_tag_a(void);
extern void spr_prim_tag_b(void);
extern void spr_slot_pkt_submit(void);
extern void spr_tbl_init_a(void);
extern void spr_tbl_init_b(void);
extern void sprintf_core_engine(void);
extern void sprintf_core_engine_piece_f220(void);
extern void sprintf_core_guest(void);
extern void sprite_9slice_build(void);
extern void sprite_anim_chain_build(void);
extern void sprite_attr_init_a(void);
extern void sprite_attr_init_b(void);
extern void sprite_blit_center_a(void);
extern void sprite_blit_center_b(void);
extern void sprite_burst_spawn(void);
extern void sprite_desc_table_init(void);
extern void sprite_kind_emit_dispatch(void);
extern void sprite_node_alloc(void);
extern void sprite_node_alloc_commit(void);
extern void sprite_node_emit_a(void);
extern void sprite_node_emit_b(void);
extern void sprite_obj_alloc_emit(void);
extern void sprite_place_centered(void);
extern void sprite_prim_build(void);
extern void sprite_prim_update(void);
extern void sprite_quad_emit(void);
extern void sprite_record_tick(void);
extern void sprite_rect_pkt_fill(void);
extern void sprite_rect_set_a(void);
extern void sprite_rect_set_b(void);
extern void sprite_rect_set_c(void);
extern void sprite_rect_table_init(void);
extern void sprite_slot_commit(void);
extern void sprite_strip_draw_dual(void);
extern void stage_char_data_load(void);
extern void stage_env_fx_task_emit(void);
extern void stage_env_fx_task_xform(void);
extern void stage_env_task_spawn(void);
extern void stage_fight_announce(void);
extern void stat_counter_accum(void);
extern void stat_field_dispatch(void);
extern void state_pair_init(void);
extern void state_word_set_ffff(void);
extern void status_flag_cond_set(void);
extern void status_text_display(void);
extern void status_text_dump(void);
extern void str_len(void);
extern void strchr_bounded(void);
extern void stream_block_decode(void);
extern void string_pair_emit(void);
extern void subrecord_u16_rw(void);
extern void system_config_menu_a(void);
extern void system_config_menu_b(void);
extern void system_tick_frame(void);
extern void table_1f0ae0_clear(void);
extern void table_byte_next_a(void);
extern void table_byte_next_b(void);
extern void tag_table_get(void);
extern void target_angles_depth_set(void);
extern void target_angles_set(void);
extern void target_depth_set(void);
extern void task_alloc_setup(void);
extern void task_alloc_wrap_a(void);
extern void task_alloc_wrap_b(void);
extern void task_alloc_wrap_c(void);
extern void task_alloc_wrap_d(void);
extern void task_alloc_wrap_e(void);
extern void task_alloc_wrap_f(void);
extern void task_cb_8015b810(void);
extern void task_cb_voice_line(void);
extern void task_heads_clear(void);
extern void task_node_alloc(void);
extern void task_node_alloc_init(void);
extern void task_node_cb_noop_a(void);
extern void task_node_cb_noop_b(void);
extern void task_node_cb_noop_c(void);
extern void task_node_free(void);
extern void task_object_spawn(void);
extern void task_packet_emit(void);
extern void task_packet_transform(void);
extern void task_pool_alloc(void);
extern void task_pool_free(void);
extern void task_pool_init(void);
extern void task_pools_tick(void);
extern void task_slot_fns_run(void);
extern void task_slot_step(void);
extern void task_spawn_flag(void);
extern void task_spawn_var_a(void);
extern void task_spawn_var_b(void);
extern void task_table_init(void);
extern void terrain_packet_gen(void);
extern void text_format_copy_byte_fragment(void);
extern void text_format_measure_string_fragment(void);
extern void text_format_run(void);
extern void text_format_width_check_fragment(void);
extern void text_line_select(void);
extern void text_render_full(void);
extern void text_render_simple(void);
extern void text_widget_alloc(void);
extern void text_win_emit(void);
extern void text_win_init(void);
extern void text_win_printf_guest(void);
extern void tile_decode_wait(void);
extern void tile_stream_job_init(void);
extern void tile_stream_open(void);
extern void tile_stream_pump(void);
extern void transition_screen_flow(void);
extern void trig_cos(void);
extern void trig_lut_read(void);
extern void trig_sin(void);
extern void trig_sin_lookup(void);
extern void trig_vel_diag(void);
extern void trig_vel_flat(void);
extern void trig_vel_up(void);
extern void triple_track_spawn(void);
extern void tween_apply(void);
extern void tween_chan_alloc(void);
extern void tween_dur_spread(void);
extern void tween_ensure(void);
extern void tween_seek(void);
extern void tween_seq_alloc(void);
extern void tween_seq_step(void);
extern void tween_track_alloc(void);
extern void u16_counter_step_pad_a(void);
extern void u16_counter_step_pad_b(void);
extern void u16_lut_lookup(void);
extern void u16_lut_slot_clear(void);
extern void u16_lut_slot_set(void);
extern void u16_pair_store_2c(void);
extern void u16_step_toward(void);
extern void u16_tbl_copy(void);
extern void u16_wrap_counter_step(void);
extern void u8_wrap_counter_step(void);
extern void unlock_progress_scene_entry(void);
extern void vec2_rot(void);
extern void vec2_rot_emit(void);
extern void vec2_rot_lut(void);
extern void vec3_approach_step(void);
extern void vec3_midpoint_angles(void);
extern void vec3_s16_normalize(void);
extern void vec3_s32_h_normalize(void);
extern void vec3_s32_h_normalize_store_tail(void);
extern void vec3_s32_normalize(void);
extern void vec3_step_toward(void);
extern void vec3_step_toward_q(void);
extern void vec3_step_toward_q_spd(void);
extern void vec3_step_toward_spd(void);
extern void vec_emit_spawn(void);
extern void versus_stage_commit(void);
extern void versus_stage_commit_b(void);
extern void versus_state_init(void);
extern void verts_add_apply(void);
extern void verts_offset_apply(void);
extern void verts_rgb_apply(void);
extern void verts_sub_apply(void);
extern void victory_jingle_schedule(void);
extern void victory_record_restore(void);
extern void voice_desc_fill(void);
extern void vram_span_set(void);
extern void vram_span_set_max(void);
extern void vram_tile_decode(void);
extern void vs_confirm_a(void);
extern void vs_confirm_b(void);
extern void vs_confirm_c(void);
extern void vs_confirm_d(void);
extern void vs_confirm_e(void);
extern void vsync_wait_n(void);
extern void width3_num_format(void);
extern void width3_num_space_pad(void);
extern void width3_num_zero_pad(void);
extern void xform_accum_spawn(void);
extern void xform_accum_tick(void);
typedef struct { uint32_t addr; void *fn; } Br2FnEnt;

const Br2FnEnt fn_table[] = {
  { 0x80120948, (void *)battle_state_gate_tail },
  { 0x80126170, (void *)empty_leaf_e },
  { 0x80126178, (void *)guest_start },
  { 0x80126234, (void *)guest_main },
  { 0x80126720, (void *)versus_state_init },
  { 0x801267dc, (void *)cd_channel_init_seq },
  { 0x80126848, (void *)scratch_zero_reset },
  { 0x80126870, (void *)cd_file_pump },
  { 0x80126f04, (void *)boot },
  { 0x8012708c, (void *)display_mode_setup },
  { 0x80127424, (void *)oam_list_rebuild },
  { 0x8012748c, (void *)frame_advance_helper },
  { 0x801274c4, (void *)frame_counter_bump },
  { 0x801274d8, (void *)scratch_013_set },
  { 0x801274e8, (void *)dialog_mode_mirror },
  { 0x801274fc, (void *)rgb_triple_store },
  { 0x80127524, (void *)gfx_tbls_init },
  { 0x8012755c, (void *)clear_battle_counters },
  { 0x80127574, (void *)game_globals_reset },
  { 0x80127680, (void *)tag_table_get },
  { 0x8012768c, (void *)memmap_debug_dump },
  { 0x801279c8, (void *)ret_stub_b },
  { 0x801279d0, (void *)status_flag_cond_set },
  { 0x801279f4, (void *)stat_counter_accum },
  { 0x80127ae0, (void *)record_field_step },
  { 0x80127b64, (void *)selection_stat_bump },
  { 0x80127be4, (void *)reset_sprite_ot_block },
  { 0x80127c60, (void *)results_record_build },
  { 0x80128268, (void *)victory_record_restore },
  { 0x80128898, (void *)record_state_stepper },
  { 0x801289b4, (void *)pad_hist_record },
  { 0x801289f0, (void *)ret_t0_lo16 },
  { 0x80128b28, (void *)battle_subrecord_reset },
  { 0x80128bec, (void *)battle_subrecord_set1 },
  { 0x80128bfc, (void *)battle_subrecord_set2 },
  { 0x80128c18, (void *)versus_stage_commit },
  { 0x80128d98, (void *)versus_stage_commit_b },
  { 0x80128ef0, (void *)engine_tables_restore },
  { 0x80128f98, (void *)subrecord_u16_rw },
  { 0x80129218, (void *)stage_char_data_load },
  { 0x801294cc, (void *)menu_stepper_state_advance },
  { 0x80129540, (void *)menu_stepper_button_wait },
  { 0x80129660, (void *)menu_stepper_redraw },
  { 0x80129710, (void *)menu_stepper_masked_sweep },
  { 0x801297dc, (void *)menu_stepper_input },
  { 0x80129910, (void *)menu_row_paint },
  { 0x80129944, (void *)menu_row_paint_b },
  { 0x80129978, (void *)u16_counter_step_pad_a },
  { 0x80129a6c, (void *)u16_wrap_counter_step },
  { 0x80129b48, (void *)u16_counter_step_pad_b },
  { 0x80129c10, (void *)counter_step_pad_c },
  { 0x80129d5c, (void *)u8_wrap_counter_step },
  { 0x80129e40, (void *)menu_step_a },
  { 0x80129f1c, (void *)mode_string_dispatch },
  { 0x80129f64, (void *)mode_flag_pair_set },
  { 0x80129f78, (void *)table_byte_next_a },
  { 0x80129fc4, (void *)table_byte_next_b },
  { 0x80129ff4, (void *)perm_table_load },
  { 0x8012a030, (void *)perm_table_apply },
  { 0x8012a088, (void *)debug_stat_print },
  { 0x8012a0f0, (void *)sprite_rect_table_init },
  { 0x8012a30c, (void *)ot_packet_chain_fixup },
  { 0x8012a4b4, (void *)queue_slot_peek },
  { 0x8012a4dc, (void *)cmd_queue_slot_next },
  { 0x8012a504, (void *)sprite_slot_commit },
  { 0x8012a5b8, (void *)cmd_queue_push },
  { 0x8012a650, (void *)attr_word_decode },
  { 0x8012a72c, (void *)pad_state_refresh },
  { 0x8012a884, (void *)cursor_sprite_anim },
  { 0x8012aa6c, (void *)scroll_cfg_set },
  { 0x8012aaa8, (void *)frame_divisor_get },
  { 0x8012aab8, (void *)empty_ret },
  { 0x8012aae4, (void *)system_tick_frame },
  { 0x8012adf8, (void *)elapsed_tick_clamp },
  { 0x8012ae3c, (void *)battle_session_arm },
  { 0x8012aeec, (void *)frame_tick },
  { 0x8012b23c, (void *)frame_present },
  { 0x8012b46c, (void *)state_pair_init },
  { 0x8012b488, (void *)state_word_set_ffff },
  { 0x8012b49c, (void *)flow_cfg_init },
  { 0x8012b55c, (void *)battle_input_dispatch },
  { 0x8012ba04, (void *)slot_attr_packet_build },
  { 0x8012bf0c, (void *)banner_stripe_scroll },
  { 0x8012c0b4, (void *)intro_movie_state },
  { 0x8012c374, (void *)hud_gauge_render },
  { 0x8012cbc0, (void *)print_mode_dispatch_b },
  { 0x8012cc6c, (void *)print_dispatch_guest },
  { 0x8012cd9c, (void *)scroll_offset_set },
  { 0x8012cdd8, (void *)scroll_offset_accumulate },
  { 0x8012ce20, (void *)scroll_offset_y_get },
  { 0x8012ce30, (void *)print_mode_dispatch_guest },
  { 0x8012cf64, (void *)print_dispatch_selfdesc_guest },
  { 0x8012d090, (void *)sprite_desc_table_init },
  { 0x8012d154, (void *)text_render_full },
  { 0x8012dce4, (void *)text_render_simple },
  { 0x8012e078, (void *)hud_text_blk_alt },
  { 0x8012e100, (void *)hud_text_blk },
  { 0x8012e184, (void *)hud_text_a },
  { 0x8012e214, (void *)descblk_variant_a },
  { 0x8012e2a0, (void *)descblk_variant_b },
  { 0x8012e334, (void *)announce_param_block_init_b },
  { 0x8012e3c4, (void *)descblk_variant_e },
  { 0x8012e45c, (void *)descblk_variant_c },
  { 0x8012e4f4, (void *)descblk_variant_f },
  { 0x8012e58c, (void *)announce_param_block_init },
  { 0x8012e61c, (void *)hud_text_b },
  { 0x8012e6a8, (void *)announce_param_block_init_alt },
  { 0x8012e73c, (void *)hud_text_c },
  { 0x8012e7cc, (void *)hud_text_d },
  { 0x8012e85c, (void *)descblk_variant_d },
  { 0x8012e8e8, (void *)round_announce_block },
  { 0x8012e97c, (void *)rec_copy_init },
  { 0x8012ea18, (void *)slot_triple_set },
  { 0x8012eaa8, (void *)dual_axis_coord_xform },
  { 0x8012eb74, (void *)proj_coord_gte_emit },
  { 0x8012ecbc, (void *)player_light_apply },
  { 0x8012ee0c, (void *)rec_flag1_set },
  { 0x8012ee48, (void *)camera_state_cache },
  { 0x8012ef6c, (void *)battle_math_init },
  { 0x8012f024, (void *)battle_struct_init },
  { 0x8012f164, (void *)status_text_dump },
  { 0x8012f2a8, (void *)menu_step_b },
  { 0x8012fb04, (void *)battle_field_set },
  { 0x8012fb10, (void *)battle_camera_step },
  { 0x80132084, (void *)target_angles_set },
  { 0x80132128, (void *)vec3_midpoint_angles },
  { 0x80132224, (void *)target_depth_set },
  { 0x8013237c, (void *)pair_depth_set },
  { 0x8013258c, (void *)target_angles_depth_set },
  { 0x801326d4, (void *)midpoint_angles_set },
  { 0x801329d8, (void *)dual_target_track },
  { 0x80132d70, (void *)dual_target_track_b },
  { 0x80132fdc, (void *)camera_track_shot },
  { 0x80133328, (void *)camera_track_step },
  { 0x80133708, (void *)node_distance_check },
  { 0x80133828, (void *)u16_step_toward },
  { 0x801338c4, (void *)fixed_approach_s16 },
  { 0x80133944, (void *)vec3_approach_step },
  { 0x80133aa0, (void *)vec3_step_toward },
  { 0x80133c08, (void *)vec3_step_toward_spd },
  { 0x80133db0, (void *)vec3_step_toward_q },
  { 0x80133f30, (void *)vec3_step_toward_q_spd },
  { 0x801340f0, (void *)mode_select_wrapper },
  { 0x80134128, (void *)channel_script_emit_pair_2gate },
  { 0x801341a0, (void *)channel_script_emit_triple },
  { 0x80134234, (void *)channel_script_emit_chain_triple },
  { 0x801343bc, (void *)fighter_hud_emit_pair },
  { 0x80134648, (void *)sprite_kind_emit_dispatch },
  { 0x80134b34, (void *)channel_script_emit_chain_tick },
  { 0x80134c30, (void *)channel_script_emit_slot_cycle },
  { 0x80134e44, (void *)channel_script_emit_chain },
  { 0x80134f2c, (void *)channel_script_emit_chain_gate },
  { 0x80135078, (void *)channel_script_emit_pair },
  { 0x801350dc, (void *)channel_script_emit_pair_gated },
  { 0x8013514c, (void *)channel_script_emit },
  { 0x80135180, (void *)fighter_trail_emit },
  { 0x80135724, (void *)burst_slot_active },
  { 0x80135740, (void *)regwin_init_40 },
  { 0x80135768, (void *)regwin_init_68 },
  { 0x801357dc, (void *)regwin_init_dc },
  { 0x80135804, (void *)regwin_init_sh },
  { 0x8013580c, (void *)regwin_init_0c },
  { 0x8013583c, (void *)regwin_init_sh2 },
  { 0x80135848, (void *)regwin_init_0c_dc },
  { 0x80135898, (void *)regwin_init_0c_114 },
  { 0x801358e8, (void *)per_side_setup },
  { 0x80135a14, (void *)terrain_packet_gen },
  { 0x80136090, (void *)record_table_select },
  { 0x801360cc, (void *)clear_f0300_records },
  { 0x80136114, (void *)particle_burst_spawn },
  { 0x801365a4, (void *)particle_burst_update },
  { 0x80136b64, (void *)slot_height_proj },
  { 0x80136d28, (void *)record_copy_1a },
  { 0x80136ddc, (void *)hud_sprite_desc_init },
  { 0x80136f70, (void *)empty_leaf_a },
  { 0x80136f78, (void *)empty_leaf_b },
  { 0x80136f80, (void *)empty_leaf_c },
  { 0x80136fb0, (void *)task_table_init },
  { 0x80137048, (void *)vec_emit_spawn },
  { 0x80137098, (void *)battle_intro_fsm },
  { 0x80137394, (void *)battle_intro_fsm_alias },
  { 0x80137528, (void *)battle_intro_fsm_tail },
  { 0x80137570, (void *)always_one },
  { 0x80137578, (void *)rec16_fill },
  { 0x80137590, (void *)gte_copctrl_reload_task },
  { 0x801375e8, (void *)slot_mark2_set },
  { 0x80137600, (void *)node_list_walk_a },
  { 0x80137680, (void *)chan_script_cursor_task },
  { 0x80137824, (void *)script_stream_tick },
  { 0x80137acc, (void *)chan_cmd_interp_task },
  { 0x80137cd0, (void *)chan_script_cursor_task_b },
  { 0x80137e70, (void *)task_alloc_wrap_c },
  { 0x80137f0c, (void *)task_alloc_wrap_d },
  { 0x80137fb8, (void *)task_alloc_wrap_e },
  { 0x80138040, (void *)task_alloc_wrap_f },
  { 0x801380e4, (void *)radial_glow_draw },
  { 0x801385dc, (void *)orbit_fx_spawn },
  { 0x801387dc, (void *)node_list_walk_b },
  { 0x8013885c, (void *)slot_triple_tick },
  { 0x8013893c, (void *)xform_accum_tick },
  { 0x80138a24, (void *)triple_track_spawn },
  { 0x80138b00, (void *)xform_accum_spawn },
  { 0x80138c6c, (void *)node_list_walk_c },
  { 0x80138cec, (void *)impact_fx_update },
  { 0x80139664, (void *)impact_fx_type_alias },
  { 0x80139e0c, (void *)impact_fx_emit_tick },
  { 0x80139fd0, (void *)impact_fx_spawn },
  { 0x8013a9d8, (void *)spark_trail_task_update },
  { 0x8013ab40, (void *)popup_field_update },
  { 0x8013ab8c, (void *)popup_spawn },
  { 0x8013adb4, (void *)fx_record_init },
  { 0x8013ae1c, (void *)fx_record_update },
  { 0x8013b088, (void *)fx_record_alloc },
  { 0x8013b12c, (void *)iris_wipe_update },
  { 0x8013b5a8, (void *)iris_wipe_spawn },
  { 0x8013b844, (void *)stage_env_fx_task_xform },
  { 0x8013bf2c, (void *)stage_env_fx_task_emit },
  { 0x8013c9cc, (void *)stage_env_task_spawn },
  { 0x8013cde8, (void *)node_list_collect },
  { 0x8013ce68, (void *)emit_fx_task_update },
  { 0x8013d6b0, (void *)emit_task_spawn },
  { 0x8013d7e4, (void *)confetti_burst_update },
  { 0x8013da2c, (void *)confetti_burst_spawn },
  { 0x8013dbd8, (void *)task_packet_transform },
  { 0x8013e0f0, (void *)task_packet_emit },
  { 0x8013e374, (void *)node_list_walk_d },
  { 0x8013e3f4, (void *)paired_task_cb },
  { 0x8013e558, (void *)speech_print_task_update },
  { 0x8013eb04, (void *)speech_effect_emit_task },
  { 0x8013ed98, (void *)emit_task_spawn_b },
  { 0x8013ee40, (void *)debug_strike_fx_b },
  { 0x8013f034, (void *)debug_strike_fx_a },
  { 0x8013f178, (void *)speech_bubble_spawn },
  { 0x8013f490, (void *)task_alloc_setup },
  { 0x8013f5f8, (void *)effect_arg_set },
  { 0x8013f648, (void *)task_cb_voice_line },
  { 0x8013f714, (void *)task_node_alloc_init },
  { 0x8013f7a0, (void *)empty_leaf_d },
  { 0x8013f7a8, (void *)node_list_walk_e },
  { 0x8013f828, (void *)anim_workblock_tick },
  { 0x801401c8, (void *)anim_wb_init_gate },
  { 0x801401d0, (void *)anim_workblock_init },
  { 0x80140510, (void *)hit_spark_seq_task_update },
  { 0x80140518, (void *)script_entry_walk },
  { 0x80140710, (void *)hit_spark_spawn },
  { 0x80140718, (void *)indexed_task_spawn },
  { 0x801407cc, (void *)ring_effect_task_update },
  { 0x80140b18, (void *)sprite_burst_spawn },
  { 0x80140b20, (void *)hud_prim_init },
  { 0x80140c90, (void *)noop_fn },
  { 0x80140c98, (void *)noop_fn_b },
  { 0x80140ca0, (void *)fighter_reset_fx },
  { 0x80140ca8, (void *)cond_triple_spawn },
  { 0x80140d38, (void *)firework_task_update },
  { 0x80141050, (void *)firework_spawn },
  { 0x801411e8, (void *)emitter_30_teardown },
  { 0x8014140c, (void *)color_rec_table_init },
  { 0x80141610, (void *)quad_fx_update },
  { 0x80141814, (void *)quad_fx_spawn },
  { 0x80141b78, (void *)ev_spark_spawn },
  { 0x80141d2c, (void *)ev_cmd_dispatch },
  { 0x80141d34, (void *)desc_opcode_dispatch },
  { 0x80142108, (void *)group_fx_spawn },
  { 0x801421c4, (void *)ev24_fx_spawn },
  { 0x80142954, (void *)ev24_fx_spawn_alias },
  { 0x80142b3c, (void *)angle_from_xy },
  { 0x80142c5c, (void *)reset_combat_record },
  { 0x80142c9c, (void *)hitrec_table_clear },
  { 0x80142cd8, (void *)table_1f0ae0_clear },
  { 0x80142d20, (void *)hit_chain_clear },
  { 0x80142d58, (void *)reset_combat_slots },
  { 0x80142da0, (void *)pending_hit_a_clear },
  { 0x80142dd8, (void *)pending_hit_b_clear },
  { 0x80142df4, (void *)pad_edge_scan },
  { 0x80142f3c, (void *)action_from_input },
  { 0x801434d4, (void *)cmd_input_parse },
  { 0x80143ac8, (void *)attr_flag_mask },
  { 0x80143bb8, (void *)fighter_range_code },
  { 0x80143c6c, (void *)hit_scale_calc },
  { 0x80143d38, (void *)hit_react_apply },
  { 0x80144f8c, (void *)trig_lut_read },
  { 0x8014512c, (void *)trig_vel_flat },
  { 0x801451d4, (void *)trig_vel_up },
  { 0x801452d0, (void *)trig_vel_diag },
  { 0x801453a0, (void *)sphere_pt_hit },
  { 0x801454f0, (void *)seg_sphere_hit },
  { 0x801458ac, (void *)hit_elig_check },
  { 0x80145924, (void *)ret_zero_g },
  { 0x80145968, (void *)ret_nop },
  { 0x80145970, (void *)hitbox_pair_test },
  { 0x80145c90, (void *)pt_box_radius_test },
  { 0x80145d84, (void *)camera_aim_offset },
  { 0x8014642c, (void *)hitbox_wall_collide },
  { 0x801468ec, (void *)fighter_emit_state_run },
  { 0x80146e38, (void *)attract_stage_load_step },
  { 0x80147034, (void *)match_loop },
  { 0x8014751c, (void *)attract_menu_dispatch },
  { 0x801478b0, (void *)gpu_pkt_grid_build },
  { 0x801479c4, (void *)gpu_prim8_emit },
  { 0x80147bb4, (void *)sprite_blit_center_b },
  { 0x80147cdc, (void *)sprite_blit_center_a },
  { 0x80147de4, (void *)ret_stub_c },
  { 0x80147dec, (void *)ret_stub_d },
  { 0x80147df4, (void *)battle_bringup_b },
  { 0x80148170, (void *)battle_bringup_a },
  { 0x801484e8, (void *)slot_flags_patch },
  { 0x80148528, (void *)select_confirm_handler },
  { 0x801487ac, (void *)fighter_spawn_setup },
  { 0x80148cb0, (void *)width3_num_format },
  { 0x80148d80, (void *)width3_num_space_pad },
  { 0x80148e00, (void *)width3_num_zero_pad },
  { 0x80148e70, (void *)sprite_place_centered },
  { 0x80148edc, (void *)packed_u16_expand },
  { 0x80148f30, (void *)packed_field_store },
  { 0x80148f58, (void *)palette_attr_record_write },
  { 0x80149114, (void *)post_confirm_config_build },
  { 0x8014950c, (void *)record_init_sweep },
  { 0x8014a5bc, (void *)side_flag_merge },
  { 0x8014a6a8, (void *)ctx_flag_set },
  { 0x8014a708, (void *)engine_record_pair_update },
  { 0x8014a804, (void *)victory_jingle_schedule },
  { 0x8014a918, (void *)gpu_side_packet_emit },
  { 0x8014aae0, (void *)sprite_record_tick },
  { 0x8014af04, (void *)task_node_cb_noop_a },
  { 0x8014af0c, (void *)task_spawn_var_b },
  { 0x8014afc0, (void *)event_record_walk },
  { 0x8014b2c4, (void *)task_node_cb_noop_b },
  { 0x8014b2cc, (void *)task_spawn_var_a },
  { 0x8014b37c, (void *)script_move_timer_eval },
  { 0x8014b73c, (void *)task_node_cb_noop_c },
  { 0x8014b744, (void *)task_object_spawn },
  { 0x8014b810, (void *)scroll_attr_100_update },
  { 0x8014b938, (void *)options_menu_alloc },
  { 0x8014bb34, (void *)options_page_dispatch },
  { 0x8014bfe4, (void *)options_pages_reset },
  { 0x8014c00c, (void *)dual_redraw_c },
  { 0x8014c0e0, (void *)quad_redraw_flag },
  { 0x8014c1d8, (void *)task_spawn_flag },
  { 0x8014c258, (void *)dual_redraw_a },
  { 0x8014c324, (void *)resource_task_prepare },
  { 0x8014c76c, (void *)resource_rebuild_b },
  { 0x8014c8d4, (void *)resource_rebuild_a },
  { 0x8014ca34, (void *)indexed_desc_dispatch },
  { 0x8014cab4, (void *)desc_slot_fill_x15 },
  { 0x8014cb64, (void *)menu_quad_reset_redraw },
  { 0x8014cc00, (void *)dual_redraw_b },
  { 0x8014ccd0, (void *)display_list_poke_redraw },
  { 0x8014cd48, (void *)display_flag_100_set },
  { 0x8014cd68, (void *)display_flag_200_set },
  { 0x8014cd88, (void *)display_flag_400_set },
  { 0x8014cda8, (void *)frame_stage_09_set },
  { 0x8014cdbc, (void *)frame_stage_f0_set },
  { 0x8014cdd0, (void *)battle_frame },
  { 0x8014f1c8, (void *)select_cursor_step },
  { 0x8014f260, (void *)select_screen_tick },
  { 0x801506d0, (void *)battle_init },
  { 0x80150f04, (void *)ko_count_announce },
  { 0x80151014, (void *)ko_count_announce_alt_1014 },
  { 0x80151074, (void *)ko_count_announce_b },
  { 0x8015113c, (void *)confirm_bookkeeping },
  { 0x80151300, (void *)confirm_bookkeeping_alt },
  { 0x80151328, (void *)battle_state_init },
  { 0x801513c8, (void *)s16_dec_with_floor },
  { 0x801513fc, (void *)slot_name_measure },
  { 0x8015143c, (void *)hud_announce },
  { 0x80151cd0, (void *)champion_win_announce },
  { 0x80151dc8, (void *)stage_fight_announce },
  { 0x8015200c, (void *)fight_timer_announce },
  { 0x801521a4, (void *)battle_state_gate },
  { 0x80152260, (void *)ret_one_b },
  { 0x80152264, (void *)noop_d },
  { 0x8015226c, (void *)continue_countdown },
  { 0x801524b0, (void *)please_wait_announce },
  { 0x80152548, (void *)bcfg_step_b },
  { 0x801525c4, (void *)rec_timer_pair_clear },
  { 0x801525d0, (void *)dual_mode_announce },
  { 0x8015260c, (void *)mc_slot_action },
  { 0x8015279c, (void *)bcfg_step_c },
  { 0x80152878, (void *)bcfg_step_d },
  { 0x8015297c, (void *)side_phase_advance },
  { 0x80152bdc, (void *)vs_confirm_b },
  { 0x801531ec, (void *)side_phase_commit },
  { 0x80153264, (void *)mc_pad_button_handler },
  { 0x801533e0, (void *)bcfg_step_a },
  { 0x8015343c, (void *)gate_read_ec },
  { 0x80153484, (void *)select_phase_gate },
  { 0x80153534, (void *)ret_zero_h },
  { 0x8015353c, (void *)noop_e },
  { 0x80153544, (void *)battle_config_eval },
  { 0x80153984, (void *)post_battle_side_commit },
  { 0x80153ab0, (void *)vs_confirm_a },
  { 0x80153dec, (void *)battle_side_flag_prop },
  { 0x80153ee8, (void *)vs_confirm_c },
  { 0x80154368, (void *)vs_confirm_d },
  { 0x801545d0, (void *)vs_confirm_e },
  { 0x80154930, (void *)post_battle_dispatch },
  { 0x80155708, (void *)post_battle_dispatch_sel },
  { 0x80155c14, (void *)battle_sides_commit },
  { 0x80155dd0, (void *)blk_1f26c0_init_b },
  { 0x80155e30, (void *)blk_1f26c0_init },
  { 0x80155e6c, (void *)blk_1f26c0_init_c },
  { 0x80155edc, (void *)se_value_select },
  { 0x80155f64, (void *)boot_globals_init },
  { 0x80156048, (void *)gauge_scale_fixed },
  { 0x8015607c, (void *)cd_chan_attr_issue },
  { 0x801560f8, (void *)match_mode_set },
  { 0x80156114, (void *)brightness_packet_send },
  { 0x801561c8, (void *)brightness_commit },
  { 0x801561f0, (void *)deferred_cmd_reset },
  { 0x80156220, (void *)rec_slot_scan },
  { 0x80156290, (void *)chan_sweep_flag200 },
  { 0x801562e0, (void *)chan_sweep_flag100 },
  { 0x80156344, (void *)rec_clear_irq },
  { 0x80156404, (void *)chan_attr_block_write },
  { 0x8015643c, (void *)attr_records_scan },
  { 0x80156458, (void *)rec_flag_scan },
  { 0x80156470, (void *)rec_flag_scan_next },
  { 0x8015647c, (void *)ret_one_d },
  { 0x80156484, (void *)fighter_record_build },
  { 0x801565ec, (void *)cd_file_read_seq },
  { 0x80156650, (void *)fighter_rec_fetch_apply },
  { 0x801566a0, (void *)fighter_record_apply },
  { 0x801566d4, (void *)page_table_ptr_set },
  { 0x801568fc, (void *)deferred_cmd_exec },
  { 0x80156c60, (void *)mc_action_dispatch },
  { 0x80156cf4, (void *)mc_action_dispatch_b },
  { 0x80156d88, (void *)ret_one },
  { 0x80156d90, (void *)ret_one_c },
  { 0x80156d98, (void *)deferred_cmd_drain },
  { 0x80156ef4, (void *)deferred_cmd_post },
  { 0x80156ff0, (void *)memcard_slot_poll },
  { 0x80157188, (void *)voice_desc_fill },
  { 0x801572c0, (void *)chan_attr_rec_a },
  { 0x801572f8, (void *)chan_attr_rec_b },
  { 0x80157334, (void *)cd_reg_window_u16_wrap },
  { 0x80157358, (void *)mc_busy_flag_get },
  { 0x80157368, (void *)mc_init_reset },
  { 0x801573dc, (void *)mc_cmd_byte_get },
  { 0x801573ec, (void *)mc_state_init },
  { 0x80157444, (void *)mc_bright_reload },
  { 0x80157458, (void *)mc_mode_nibble_rw },
  { 0x801574b4, (void *)mc_dialog_bit4 },
  { 0x801574cc, (void *)fld_fe_nibble_rw },
  { 0x801574fc, (void *)one_shot_init },
  { 0x80157574, (void *)mc_state_flag_nudge },
  { 0x801575bc, (void *)datetime_confirm_a },
  { 0x8015768c, (void *)datetime_confirm_b },
  { 0x801577bc, (void *)mc_confirm_dispatch },
  { 0x8015787c, (void *)confirm_code_select },
  { 0x80157a00, (void *)memcard_tick },
  { 0x80157ad0, (void *)memcard_dialog_80157ad0 },
  { 0x80157b14, (void *)memcard_dialog_80157b14 },
  { 0x80157b20, (void *)memcard_dialog_80157b20 },
  { 0x80157b74, (void *)memcard_dialog_80157b74 },
  { 0x80157bc4, (void *)memcard_dialog_80157bc4 },
  { 0x80157c00, (void *)memcard_dialog_80157c00 },
  { 0x80157ca0, (void *)memcard_dialog_80157ca0 },
  { 0x80157cdc, (void *)memcard_dialog_80157cdc },
  { 0x80157d10, (void *)memcard_dialog_80157d10 },
  { 0x80157d28, (void *)memcard_dialog_80157d28 },
  { 0x80157d84, (void *)memcard_dialog_80157d84 },
  { 0x80157d9c, (void *)memcard_dialog_80157d9c },
  { 0x80157dc8, (void *)memcard_dialog_80157dc8 },
  { 0x80157de0, (void *)memcard_dialog_80157de0 },
  { 0x80157ec4, (void *)memcard_dialog_80157ec4 },
  { 0x80157f0c, (void *)memcard_dialog_80157f0c },
  { 0x80157f18, (void *)memcard_dialog_80157f18 },
  { 0x80157f6c, (void *)memcard_dialog_80157f6c },
  { 0x80157fbc, (void *)memcard_dialog_80157fbc },
  { 0x80158000, (void *)memcard_dialog_80158000 },
  { 0x80158058, (void *)memcard_dialog_80158058 },
  { 0x80158070, (void *)memcard_dialog_80158070 },
  { 0x8015813c, (void *)memcard_dialog_8015813c },
  { 0x80158170, (void *)memcard_dialog_80158170 },
  { 0x80158188, (void *)memcard_dialog_80158188 },
  { 0x801581e4, (void *)memcard_dialog_801581e4 },
  { 0x801581fc, (void *)memcard_dialog_801581fc },
  { 0x80158228, (void *)memcard_dialog_80158228 },
  { 0x80158230, (void *)memcard_dialog_80158230 },
  { 0x80158244, (void *)audio_seq_reset },
  { 0x80158274, (void *)chan_flag_toggle_entry },
  { 0x8015827c, (void *)chan_flag_toggle },
  { 0x801582c0, (void *)chan_reset_register },
  { 0x80158358, (void *)chan_reset_clear },
  { 0x801583cc, (void *)peak_track },
  { 0x80158514, (void *)fld_36e8_publish },
  { 0x80158528, (void *)quad_gauge_emit },
  { 0x80158698, (void *)spr_attr_alloc_c },
  { 0x801587c0, (void *)hud_gauge_frame_emit },
  { 0x80158da8, (void *)bcd_time_frame_print },
  { 0x80158e5c, (void *)cd_sector_debug_dump },
  { 0x80159028, (void *)scene_entry },
  { 0x801594a4, (void *)display_frame_present },
  { 0x80159734, (void *)tile_stream_job_init },
  { 0x801597e0, (void *)u16_pair_store_2c },
  { 0x801597ec, (void *)tile_stream_open },
  { 0x80159864, (void *)tile_stream_pump },
  { 0x8015986c, (void *)hp_bar_tick },
  { 0x80159a14, (void *)blk_io_retry },
  { 0x80159ab4, (void *)mc_date_serial_cmp },
  { 0x80159c24, (void *)tile_decode_wait },
  { 0x80159ce4, (void *)cd_stream_mode_init },
  { 0x80159d78, (void *)slot_icon_nibble_resolve },
  { 0x80159dac, (void *)gauge_leaf_update },
  { 0x80159eec, (void *)ctr_clamp },
  { 0x80159f44, (void *)rec_fa0_set_or_ff },
  { 0x80159f54, (void *)rec_fa0_set },
  { 0x80159f58, (void *)rec_fa0_noop },
  { 0x80159f60, (void *)rec_fa0_sub_clamp },
  { 0x80159f7c, (void *)rec_fa0_clear },
  { 0x80159f84, (void *)picker_table_shuffle },
  { 0x8015a1dc, (void *)noop_f },
  { 0x8015a1e4, (void *)select_phase_update },
  { 0x8015a584, (void *)fighter_link_init },
  { 0x8015a614, (void *)string_pair_emit },
  { 0x8015a69c, (void *)match_setup_apply },
  { 0x8015ab4c, (void *)save_defaults_fill },
  { 0x8015ab88, (void *)u16_tbl_copy },
  { 0x8015abc0, (void *)menu_sprite_load_sm },
  { 0x8015ace4, (void *)menu_stepper_sm },
  { 0x8015b190, (void *)menu_stepper_row_dispatch },
  { 0x8015b810, (void *)task_cb_8015b810 },
  { 0x8015b9a0, (void *)system_config_menu_b },
  { 0x8015bdc0, (void *)dialog_sel_dispatch_wide },
  { 0x8015c754, (void *)system_config_menu_a },
  { 0x8015caa8, (void *)dialog_msg_dispatch },
  { 0x8015d420, (void *)save_flow_state_machine },
  { 0x8015d69c, (void *)save_menu_stepper_cb },
  { 0x8015e87c, (void *)display_cur_invalidate },
  { 0x8015e88c, (void *)display_pair_invalidate },
  { 0x8015e8a4, (void *)display_page_commit_a },
  { 0x8015e8c4, (void *)mode_select_commit },
  { 0x8015e9fc, (void *)display_page_commit_b },
  { 0x8015ebf8, (void *)options_state_machine },
  { 0x8015ee40, (void *)options_menu_stepper_cb },
  { 0x8015f590, (void *)memcard_info_query },
  { 0x8015f644, (void *)memcard_poll_frame },
  { 0x8015f64c, (void *)pending_work_drain },
  { 0x8015f6a0, (void *)memcard_file_flow },
  { 0x80160008, (void *)memcard_op_fmt_save },
  { 0x80160024, (void *)memcard_op_fmt_format },
  { 0x80160040, (void *)memcard_op_fmt_check },
  { 0x80160184, (void *)memcard_stat_pct_call },
  { 0x80160220, (void *)memcard_flow_triage },
  { 0x80160298, (void *)memcard_flow_arm_flag },
  { 0x80160410, (void *)memcard_flow_state_dispatch },
  { 0x80160514, (void *)memcard_flow_poll_node },
  { 0x80160598, (void *)dialog_sel_dispatch },
  { 0x8016088c, (void *)screen_flow_state_machine },
  { 0x80160a64, (void *)screen_menu_stepper_cb },
  { 0x80161630, (void *)ret_zero_e_entry_0x80161630 },
  { 0x80161c54, (void *)pad_handler_a },
  { 0x80162280, (void *)pad_handler_b },
  { 0x80162838, (void *)pad_handler_c },
  { 0x80163154, (void *)stream_block_decode },
  { 0x801631b4, (void *)rec_chase_head },
  { 0x801631d0, (void *)rec_chase_next },
  { 0x801631fc, (void *)rec_chase_miss_a },
  { 0x80163204, (void *)offset_table_lookup },
  { 0x80163220, (void *)rectbl_entry_resolve },
  { 0x80163248, (void *)rec_chase_miss_b },
  { 0x80163250, (void *)deref_u32_a0 },
  { 0x8016325c, (void *)mode3_dispatch },
  { 0x801632e4, (void *)block_copy_ret_len },
  { 0x80163314, (void *)lzss_trap },
  { 0x80163320, (void *)lzss_decode },
  { 0x8016347c, (void *)match_end_check },
  { 0x80163520, (void *)slot_display_pos },
  { 0x8016362c, (void *)menu_noop },
  { 0x80163634, (void *)mode_name_announce },
  { 0x80163744, (void *)mode_name_case_vs },
  { 0x80163758, (void *)mode_name_case_watch },
  { 0x80163780, (void *)mode_name_case_practice },
  { 0x80163840, (void *)mcslotop_noop_a },
  { 0x80163848, (void *)mcslotop_noop_b },
  { 0x80163850, (void *)ret_zero_a },
  { 0x80163858, (void *)mcslotop_ret_neg99 },
  { 0x80163860, (void *)mcslotop_ret0_60 },
  { 0x80163868, (void *)memcard_err_sentinel },
  { 0x80163870, (void *)mcslotop_ret0_70 },
  { 0x80163878, (void *)mcslotop_ret0_78 },
  { 0x80163880, (void *)mcslotop_ret0_80 },
  { 0x80163888, (void *)mcslotop_ret0_88 },
  { 0x80163890, (void *)mcslotop_ret0_90 },
  { 0x80163898, (void *)ret_zero_b },
  { 0x801638a0, (void *)ret_zero_c },
  { 0x801638a8, (void *)mcslotop_ret0_a8 },
  { 0x801638b0, (void *)mcslotop_ret0_b0 },
  { 0x801638b8, (void *)mcslotop_ret0_b8 },
  { 0x801638c0, (void *)mcslotop_ret0_c0 },
  { 0x801638c8, (void *)save_rec_table_copy },
  { 0x80163940, (void *)rec16_copy_exit },
  { 0x80163948, (void *)rec_tbl_copy_a0_a3 },
  { 0x80163990, (void *)rec_tbl_copy_a3_a0 },
  { 0x801639d8, (void *)rec_tbl_copy_a0_t0 },
  { 0x80163a20, (void *)rec_tbl_copy_t0_a0 },
  { 0x80163a68, (void *)rec_tbl_copy_dfl_a0 },
  { 0x80163ab4, (void *)save_tables_commit },
  { 0x80163b08, (void *)rec_find_lt_f8 },
  { 0x80163b10, (void *)rec_f8_scan },
  { 0x80163b20, (void *)rec_f8_scan_ret },
  { 0x80163b28, (void *)rec_f8_scan_next },
  { 0x80163b40, (void *)rec_f8_scan_miss },
  { 0x80163b48, (void *)rec_sorted_lookup },
  { 0x80163b7c, (void *)rec_noop_a },
  { 0x80163b84, (void *)rec_find_ge_e },
  { 0x80163bb8, (void *)rec_noop_b },
  { 0x80163bc0, (void *)rec_u32_store },
  { 0x80163bf4, (void *)name_rec_insert },
  { 0x80163cbc, (void *)name_rec_gate },
  { 0x80163d7c, (void *)hud_name_fixup },
  { 0x80163e38, (void *)hud_time_score_draw },
  { 0x80164668, (void *)results_scoreboard },
  { 0x80164ea4, (void *)player_name_entry },
  { 0x80165908, (void *)card_sprite_load_sm },
  { 0x80165cb4, (void *)transition_screen_flow },
  { 0x801660c0, (void *)card_fade_sm },
  { 0x80166398, (void *)fighter_spawn_tail },
  { 0x8016642c, (void *)battle_round_init },
  { 0x80166544, (void *)battle_frame_tick },
  { 0x80166a60, (void *)battle_slot_draw },
  { 0x80166eb0, (void *)fighter_respawn_init },
  { 0x80166f64, (void *)fighter_reinit_tail },
  { 0x80166f6c, (void *)fighter_frame_triple_emit },
  { 0x8016700c, (void *)save_slot_state_fixup },
  { 0x801670c8, (void *)round_banner_draw },
  { 0x801672a0, (void *)dual_sprite_attr_emit },
  { 0x80167330, (void *)battle_intro_flow },
  { 0x80167840, (void *)unlock_progress_scene_entry },
  { 0x80167a64, (void *)save_block_init },
  { 0x80167ae8, (void *)save_blk_cmp32 },
  { 0x80167b00, (void *)buf_cmp_next },
  { 0x80167b20, (void *)buf_cmp_range },
  { 0x80167b34, (void *)mc_op_dispatch },
  { 0x80167bd8, (void *)mc_op_dispatch_b },
  { 0x80167ce4, (void *)mc_read_queue },
  { 0x80167d7c, (void *)mc_data_write },
  { 0x8016809c, (void *)mc_data_read },
  { 0x8016827c, (void *)memcard_block_verify },
  { 0x8016831c, (void *)mc_op_seq_probe },
  { 0x80168380, (void *)job_pump_filter },
  { 0x80168424, (void *)mc_op_result_poll },
  { 0x80168494, (void *)mc_op_result_poll_alt },
  { 0x801684c8, (void *)mc_op_wait_stable },
  { 0x8016850c, (void *)mc_chan_job_stable_poll },
  { 0x801685b4, (void *)mc_file_cmd_stable_poll },
  { 0x80168624, (void *)mc_file_cmd_stable_poll_alt },
  { 0x80168648, (void *)job_result_poll_stable },
  { 0x80168700, (void *)job_state_query },
  { 0x80168720, (void *)job_wait_pump },
  { 0x801687ac, (void *)job_wait_pump_b },
  { 0x80168838, (void *)mc_job_a_result_poll },
  { 0x801688f0, (void *)mc_job_b_result_poll },
  { 0x801689a8, (void *)cd_subsys_boot },
  { 0x801689d0, (void *)heap_serialize_tag_08 },
  { 0x80168ae0, (void *)heap_serialize_tag_10 },
  { 0x80168c20, (void *)heap_serialize_tag_0c },
  { 0x80168d90, (void *)heap_serialize_tag_14 },
  { 0x80168f60, (void *)record_table_expand_a },
  { 0x801690fc, (void *)record_table_expand_b },
  { 0x801692d8, (void *)quad_strip_emit_a },
  { 0x8016951c, (void *)quad_strip_emit_b },
  { 0x801697f4, (void *)heap_serialize_tag_0a },
  { 0x8016991c, (void *)heap_serialize_tag_0e },
  { 0x80169aa4, (void *)heap_serialize_tag_12 },
  { 0x80169c08, (void *)heap_serialize_tag_16 },
  { 0x80169dfc, (void *)heap_serialize_tag_40048 },
  { 0x80169ee0, (void *)heap_serialize_tag_4004c },
  { 0x80169fe4, (void *)heap_serialize_tag_40050 },
  { 0x8016a0f8, (void *)heap_serialize_tag_40054 },
  { 0x8016a23c, (void *)heap_serialize_tag_40049 },
  { 0x8016a384, (void *)heap_serialize_tag_40051 },
  { 0x8016a50c, (void *)heap_serialize_tag_4004d },
  { 0x8016a674, (void *)heap_serialize_tag_40055 },
  { 0x8016a82c, (void *)heap_serialize_tag_01000000 },
  { 0x8016a8ec, (void *)heap_serialize_tag_01000008 },
  { 0x8016a9ac, (void *)heap_serialize_tag_0100000c },
  { 0x8016aaa4, (void *)heap_serialize_tag_01000009 },
  { 0x8016abb4, (void *)heap_serialize_tag_0100000d },
  { 0x8016ad04, (void *)heap_serialize_tag_0100000a },
  { 0x8016addc, (void *)heap_serialize_tag_0100000e },
  { 0x8016aeec, (void *)heap_serialize_tag_01000010 },
  { 0x8016afc8, (void *)heap_serialize_tag_01000014 },
  { 0x8016b0f8, (void *)heap_serialize_tag_01000011 },
  { 0x8016b234, (void *)heap_serialize_tag_01000015 },
  { 0x8016b3c4, (void *)heap_serialize_tag_01000012 },
  { 0x8016b4c4, (void *)heap_serialize_tag_01000016 },
  { 0x8016b618, (void *)entry_attr_bump_loop },
  { 0x8016b6bc, (void *)dual_entry_attr_bump },
  { 0x8016b7c0, (void *)heap_serialize },
  { 0x8016cb20, (void *)heap_ptr_fixup },
  { 0x8016cc5c, (void *)heap_record_emit },
  { 0x8016cd8c, (void *)fighter_flash_update },
  { 0x8016d244, (void *)fighter_tint_fade },
  { 0x8016d478, (void *)sprite_anim_chain_build },
  { 0x8016dadc, (void *)ret_zero_d },
  { 0x8016ddf8, (void *)countdown_display_sm },
  { 0x8016e21c, (void *)hud_state_machine },
  { 0x8016f2c4, (void *)clear_f4ee8_u16s },
  { 0x8016f30c, (void *)hud_slot_blitter },
  { 0x8016f588, (void *)status_text_display },
  { 0x8016fbfc, (void *)scratchpad_pair_init },
  { 0x8016fc74, (void *)chan_blocks_reset },
  { 0x8016fca8, (void *)rec_fec_clear },
  { 0x8016fcb0, (void *)rec_fec_inc },
  { 0x8016fcc4, (void *)battle_flow_state_machine },
  { 0x801709fc, (void *)menu_res_load_sm },
  { 0x80170d38, (void *)save_channel_init_commit },
  { 0x80170fe0, (void *)save_load_state_machine },
  { 0x80171890, (void *)save_state_machine_alt },
  { 0x80172100, (void *)centered_sprite_emit },
  { 0x801721a4, (void *)sprite_strip_draw_dual },
  { 0x801725a4, (void *)task_alloc_wrap_a },
  { 0x80172640, (void *)task_alloc_wrap_b },
  { 0x801726ec, (void *)hud_cell_frame_set },
  { 0x801727b8, (void *)hud_digits_color },
  { 0x80172a04, (void *)fighter_height_check },
  { 0x80172a34, (void *)fighter_anim_table_init },
  { 0x801737ec, (void *)battle_hud_draw },
  { 0x801756b0, (void *)sprite_rect_set_a },
  { 0x80175708, (void *)sprite_rect_set_b },
  { 0x80175760, (void *)sprite_rect_set_c },
  { 0x801757b8, (void *)players_ctrl_init },
  { 0x80175898, (void *)reset_guest },
  { 0x80175a18, (void *)entry_rate_seed },
  { 0x80175a7c, (void *)entry_setup_guest },
  { 0x80175e08, (void *)slot_apply_guest },
  { 0x80175fec, (void *)action_enter_fwd },
  { 0x80176248, (void *)action_resolve },
  { 0x80178664, (void *)pending_gate_guest },
  { 0x80178754, (void *)fighter_combat_reset },
  { 0x801787dc, (void *)fighter_frame },
  { 0x80179478, (void *)launch_vel_update },
  { 0x80179638, (void *)fighter_height_track },
  { 0x801796cc, (void *)part_flag100_set },
  { 0x801796ec, (void *)motion_turn_update },
  { 0x80179964, (void *)part_link_unlink },
  { 0x80179a0c, (void *)part_link_tail },
  { 0x80179a60, (void *)part_field4c_clear },
  { 0x80179a6c, (void *)part_record_reset },
  { 0x80179ae0, (void *)skeleton_init },
  { 0x8017a05c, (void *)apply_guest },
  { 0x8017a6a8, (void *)part_desc_clear_gate },
  { 0x8017a6b4, (void *)part_desc_clear },
  { 0x8017a6e0, (void *)desc_ret_empty_a },
  { 0x8017a6e8, (void *)action_switch_guest },
  { 0x8017a818, (void *)gte_quad_attr_emit },
  { 0x8017a8b4, (void *)desc_cursor_select },
  { 0x8017a9b8, (void *)desc_f88_get },
  { 0x8017a9c4, (void *)desc_f88_set_a2p2 },
  { 0x8017a9fc, (void *)desc_ret_a2p2 },
  { 0x8017aa04, (void *)desc_ret_zero },
  { 0x8017aa0c, (void *)ev2_hitstun_gate_dispatch },
  { 0x8017ab5c, (void *)desc_f84_f90_commit },
  { 0x8017ab74, (void *)ev4_branch_dispatch },
  { 0x8017ac44, (void *)desc_ret_a2p4 },
  { 0x8017ae00, (void *)desc_h2_f30_sum },
  { 0x8017ae10, (void *)desc_ret_empty_b },
  { 0x8017ae18, (void *)ev5_action_select },
  { 0x8017b0d4, (void *)ev6_guard_sync_dispatch },
  { 0x8017b1ec, (void *)desc_transform_dispatch },
  { 0x8017b648, (void *)desc_ret_a2p4_b },
  { 0x8017b668, (void *)desc_analog_dispatch },
  { 0x8017b8b4, (void *)desc_ret_a2p6 },
  { 0x8017b8d4, (void *)desc_u16pair_dispatch },
  { 0x8017ba3c, (void *)desc_flagbit_mode_gate },
  { 0x8017baac, (void *)desc_ret_a2p6_b },
  { 0x8017bad4, (void *)desc_flagbit_dispatch },
  { 0x8017bd8c, (void *)desc_ret_a2p2_b },
  { 0x8017bd94, (void *)stat_field_dispatch },
  { 0x8017bfb8, (void *)desc_slot_alloc },
  { 0x8017c61c, (void *)desc_s12_cond_store },
  { 0x8017c66c, (void *)desc_state_commit },
  { 0x8017c7b0, (void *)desc_pair_s16_commit },
  { 0x8017c850, (void *)desc_flagword_b27_clear },
  { 0x8017c898, (void *)desc_pair_s16_commit_b },
  { 0x8017c938, (void *)desc_flagword_b27_set },
  { 0x8017c97c, (void *)slot_byte_commit },
  { 0x8017c9d4, (void *)ev20_timer_dispatch },
  { 0x8017ca84, (void *)desc_ret_a2p6_c },
  { 0x8017caec, (void *)desc_ret_empty_c },
  { 0x8017caf4, (void *)fighter_motion_step },
  { 0x8017cf14, (void *)descriptor_fetch },
  { 0x8017cf6c, (void *)byte2_probe_commit },
  { 0x8017cfe0, (void *)cursor_advance_thunk },
  { 0x8017d008, (void *)descriptor_quad_dispatch },
  { 0x8017d0b0, (void *)desc_frag_op_dispatch },
  { 0x8017d198, (void *)desc_frag_scale_store },
  { 0x8017d19c, (void *)desc_frag_sum_store },
  { 0x8017d1c4, (void *)desc_frag_tail },
  { 0x8017d1d0, (void *)desc_op7_gate },
  { 0x8017d25c, (void *)desc_op7_dispatch },
  { 0x8017d378, (void *)condition_word_dispatch },
  { 0x8017d55c, (void *)desc_delta_gate },
  { 0x8017d5c0, (void *)desc_ret_a2p4_c },
  { 0x8017d5e0, (void *)desc_delta_dispatch },
  { 0x8017d6ac, (void *)desc_param_bytes_dispatch },
  { 0x8017d7f4, (void *)button_cond_eval },
  { 0x8017d9dc, (void *)desc_subattr_dispatch },
  { 0x8017db88, (void *)desc_cmd_interp },
  { 0x8017e138, (void *)desc_cmd_map },
  { 0x8017e46c, (void *)desc_cursor_advance },
  { 0x8017e4d4, (void *)desc_fslot_field_dispatch },
  { 0x8017e628, (void *)desc_condbit_eval },
  { 0x8017e6b0, (void *)desc_flagcond_store },
  { 0x8017e77c, (void *)battle_reset_tail },
  { 0x8017e840, (void *)ev_cam_param_dispatch },
  { 0x8017e87c, (void *)ev_cam_op00 },
  { 0x8017e88c, (void *)ev_cam_op01 },
  { 0x8017e8b4, (void *)ev_cam_op02 },
  { 0x8017e8e0, (void *)ev_cam_op03 },
  { 0x8017e908, (void *)ev_cam_op04 },
  { 0x8017e930, (void *)ev_cam_op05 },
  { 0x8017e960, (void *)ev_cam_op06 },
  { 0x8017e970, (void *)ev_cam_op07 },
  { 0x8017e980, (void *)ev_cam_op08 },
  { 0x8017e990, (void *)ev_cam_op09 },
  { 0x8017e9ec, (void *)ev_cam_ret_pc2 },
  { 0x8017e9f4, (void *)ev_aux_byte_op },
  { 0x8017ea7c, (void *)ev_stream_dispatch },
  { 0x8017eb10, (void *)hit_pose_swap },
  { 0x8017eb78, (void *)action_commit },
  { 0x8017f13c, (void *)flag_table_dump },
  { 0x8017f398, (void *)fighter_contact_resolve },
  { 0x8017f7c4, (void *)fighter_atk_dir },
  { 0x8017fb34, (void *)fighter_state_tick },
  { 0x8017fe60, (void *)hitbox_corners_xform },
  { 0x801800a4, (void *)hitbox_xform_node_commit },
  { 0x801802cc, (void *)hitbox_xform_flag_pair },
  { 0x8018098c, (void *)hitbox_xform_epilogue },
  { 0x801809c8, (void *)fighter_pair_update },
  { 0x80181000, (void *)pair_update_attach_tail },
  { 0x8018106c, (void *)record_struct_dump },
  { 0x8018123c, (void *)slot_action_dump },
  { 0x80181db8, (void *)ani_fixup_guest },
  { 0x80181ee8, (void *)ani_cat_tail_zero },
  { 0x80181ef0, (void *)ani_cat_tail_v2 },
  { 0x80181f10, (void *)ani_cat_tail_nine },
  { 0x80181f18, (void *)ani_cat_tail_ret },
  { 0x80181f20, (void *)fighter_script_fsm },
  { 0x80182a58, (void *)fsm_script_vm_gate },
  { 0x80182ac0, (void *)fsm_combat_mode_eval },
  { 0x80182cac, (void *)fsm_mode1_eval },
  { 0x80182d14, (void *)fsm_mode3_flag1000 },
  { 0x80182d1c, (void *)fsm_mode2_flag4000 },
  { 0x80182d24, (void *)fsm_mode_eval },
  { 0x80182ee4, (void *)fsm_flags_commit },
  { 0x80182f3c, (void *)scriptop_end },
  { 0x80182f48, (void *)scriptop_bra },
  { 0x80182ff0, (void *)scriptop_bra_pc_commit },
  { 0x80183008, (void *)scriptop_bra_subops },
  { 0x801831e0, (void *)scriptop_bra_piece },
  { 0x80183248, (void *)scriptop_bsr },
  { 0x80183418, (void *)scriptop_bsr_entry },
  { 0x80183430, (void *)scriptop_bsr_0x80183430 },
  { 0x8018344c, (void *)scriptop_bsr_0x8018344c },
  { 0x80183514, (void *)scriptop_bsr_0x80183514 },
  { 0x80183558, (void *)scriptop_ret },
  { 0x80183594, (void *)scriptop_ret_pop_0x80183594 },
  { 0x801835c4, (void *)script_ctx28_clear },
  { 0x801835d0, (void *)scriptop_ret_cond_0x801835d0 },
  { 0x801835e8, (void *)scriptop_ret_cond_0x801835e8 },
  { 0x80183600, (void *)scriptop_ret_cond_0x80183600 },
  { 0x80183618, (void *)scriptop_ret_cond_0x80183618 },
  { 0x80183664, (void *)scriptop_wait },
  { 0x8018371c, (void *)scriptop_wait_fragment_8018371c },
  { 0x801837b0, (void *)scriptop_wait_fragment_801837b0 },
  { 0x801838b0, (void *)scriptop_wait_fragment_801838b0 },
  { 0x801838e8, (void *)scriptop_wait_fragment_801838e8 },
  { 0x80183920, (void *)scriptop_wait_atk3_self },
  { 0x80183948, (void *)scriptop_wait_atk3_foe },
  { 0x80183964, (void *)scriptop_wait_80183964 },
  { 0x8018397c, (void *)scriptop_wait_8018397c },
  { 0x80183988, (void *)scriptop_wait_80183988 },
  { 0x80183a48, (void *)scriptop_wait_80183a48 },
  { 0x80183a74, (void *)scriptop_wait_80183a74 },
  { 0x80183aa4, (void *)scriptop_wait_80183aa4 },
  { 0x80183bd0, (void *)scriptop_sflag },
  { 0x80183c30, (void *)scriptop_chk },
  { 0x80183ce4, (void *)scriptop_chk_80183ce4 },
  { 0x80183cf0, (void *)scriptop_chk_80183cf0 },
  { 0x80183d0c, (void *)scriptop_chk_state_bits },
  { 0x80183dc8, (void *)chk_atk2_self },
  { 0x80183df4, (void *)chk_atk2_foe },
  { 0x80183e20, (void *)chk_atk1_self },
  { 0x80183e5c, (void *)chk_atk1_foe },
  { 0x80183e98, (void *)chk_atk3_self },
  { 0x80183ec4, (void *)chk_atk3_foe },
  { 0x80183ef0, (void *)chk_mode1_self },
  { 0x80183efc, (void *)chk_mode1_foe },
  { 0x80184018, (void *)chk_state20 },
  { 0x80184040, (void *)chk_atk3_free },
  { 0x80184110, (void *)chk_mask_op },
  { 0x80184210, (void *)chk_distx },
  { 0x80184378, (void *)scriptop_cmp },
  { 0x8018444c, (void *)scriptop_move },
  { 0x801846e0, (void *)scriptop_move_ext_cases },
  { 0x80184710, (void *)scriptop_add },
  { 0x801847f0, (void *)scriptop_add_src_cases },
  { 0x80184810, (void *)scriptop_sub },
  { 0x80184890, (void *)scriptop_mul },
  { 0x80184914, (void *)scriptop_div },
  { 0x8018499c, (void *)packet_timer_update },
  { 0x80184aa0, (void *)scriptop_gpad },
  { 0x80184d3c, (void *)scriptop_camera },
  { 0x80184f28, (void *)script_op_dispatch },
  { 0x80185048, (void *)part_matrix_compute },
  { 0x801851d8, (void *)anim_vec3_normalize },
  { 0x80185290, (void *)gte_mat_vec_swap },
  { 0x80185404, (void *)trig_cos },
  { 0x80185408, (void *)trig_sin },
  { 0x80185444, (void *)anim_ret_nop },
  { 0x8018544c, (void *)skeleton_pose_step },
  { 0x80185568, (void *)anim_lerp_scalar },
  { 0x801855b4, (void *)anim_lerp_vec3 },
  { 0x80185680, (void *)anim_lerp_vec3_raw },
  { 0x8018572c, (void *)anim_lerp_packed3 },
  { 0x801857f0, (void *)anim_lerp_packed4 },
  { 0x801858f8, (void *)anim_angle_approach },
  { 0x8018594c, (void *)anim_lerp_aux },
  { 0x80185998, (void *)keyframe_blend_apply },
  { 0x80185c70, (void *)motion_integrator_tail },
  { 0x80185ddc, (void *)keyframe_advance },
  { 0x80185e6c, (void *)fighter_anim_advance },
  { 0x80185f64, (void *)motion_blend_frame },
  { 0x801862a8, (void *)pose_chain_build },
  { 0x801863ac, (void *)guest_noop },
  { 0x801863b4, (void *)node_table_lookup_emit },
  { 0x801864dc, (void *)part_skin_emit },
  { 0x8018694c, (void *)sprite_prim_update },
  { 0x80186aa8, (void *)gte_vec_transform_emit },
  { 0x80186b2c, (void *)fighter_attach_run },
  { 0x80186bfc, (void *)camera_scroll_adjust },
  { 0x80186d20, (void *)rtps_basis_xform },
  { 0x80186e64, (void *)gte_xform3_ip },
  { 0x80186f5c, (void *)gte_xform3_t_ip },
  { 0x801870a4, (void *)prim_xform3_task_run_b },
  { 0x801871bc, (void *)prim_list_gte_invoke },
  { 0x801872cc, (void *)prim_emit_4c },
  { 0x80187378, (void *)prim_emit_5c },
  { 0x8018743c, (void *)prim_emit_6c },
  { 0x80187504, (void *)prim_emit_8c },
  { 0x801875fc, (void *)prim_emit_60 },
  { 0x801876bc, (void *)prim_emit_78 },
  { 0x80187794, (void *)prim_emit_80 },
  { 0x8018786c, (void *)prim_emit_a8 },
  { 0x80187980, (void *)prim_emit_64 },
  { 0x80187a48, (void *)prim_emit_74 },
  { 0x80187b20, (void *)prim_emit_80b },
  { 0x80187c10, (void *)prim_emit_98 },
  { 0x80187d14, (void *)prim_tri_batch_rtpt },
  { 0x80187dcc, (void *)gte_persp_batch },
  { 0x80187e18, (void *)prim_emit_3c },
  { 0x80187ee0, (void *)prim_emit_ptr_54 },
  { 0x80187ffc, (void *)prim_emit_ptr_50 },
  { 0x801880d4, (void *)prim_emit_ptr_68 },
  { 0x80188200, (void *)prim_quad_emit_54 },
  { 0x80188308, (void *)prim_quad_emit_5c },
  { 0x80188434, (void *)prim_emit_48 },
  { 0x80188510, (void *)prim_poly_emit_6c },
  { 0x8018866c, (void *)prim_poly_emit_64 },
  { 0x80188754, (void *)prim_poly_emit_88 },
  { 0x801888c0, (void *)prim_poly_emit_6c_tex },
  { 0x801889f4, (void *)prim_poly_emit_78 },
  { 0x80188b5c, (void *)prim_xform_emit },
  { 0x80188c34, (void *)prim_nclip_emit_50 },
  { 0x80188d2c, (void *)prim_nclip_emit_4c },
  { 0x80188dcc, (void *)prim_nclip_emit_5c },
  { 0x80188e88, (void *)prim_nclip_emit_6c },
  { 0x80188f40, (void *)prim_nclip_emit_8c },
  { 0x8018902c, (void *)prim_nclip_emit_60 },
  { 0x801890dc, (void *)prim_persp_emit_78 },
  { 0x801891a4, (void *)prim_nclip_emit_80 },
  { 0x8018926c, (void *)prim_nclip_emit_a8 },
  { 0x80189360, (void *)prim_nclip_emit_64 },
  { 0x80189428, (void *)prim_nclip_emit_74 },
  { 0x80189500, (void *)prim_nclip_emit_80b },
  { 0x801895f8, (void *)prim_nclip_emit_98 },
  { 0x80189704, (void *)prim_poly_emit_3c },
  { 0x801897b0, (void *)prim_poly_emit_54 },
  { 0x801898a0, (void *)prim_poly_emit_50 },
  { 0x8018995c, (void *)prim_poly_emit_68 },
  { 0x80189a60, (void *)prim_poly_emit_54b },
  { 0x80189b50, (void *)prim_poly_emit_5c },
  { 0x80189c4c, (void *)prim_point_emit_48 },
  { 0x80189d08, (void *)prim_poly_emit_6cb },
  { 0x80189e2c, (void *)prim_poly_emit_64_vs },
  { 0x80189efc, (void *)prim_poly_emit_88b },
  { 0x8018a030, (void *)prim_poly_emit_6cc },
  { 0x8018a14c, (void *)prim_poly_emit_78b },
  { 0x8018a27c, (void *)prim_xform_emit_64 },
  { 0x8018a28c, (void *)prim_xform_emit_80 },
  { 0x8018a29c, (void *)prim_xform_emit_88 },
  { 0x8018a2ac, (void *)prim_xform_emit_104 },
  { 0x8018a340, (void *)prim_persp_ot_emit_50 },
  { 0x8018a350, (void *)prim_persp_ot_emit_68 },
  { 0x8018a360, (void *)prim_persp_ot_emit_70 },
  { 0x8018a370, (void *)prim_persp_ot_emit_88 },
  { 0x8018a424, (void *)prim_vert3_ot_emit_40 },
  { 0x8018a434, (void *)prim_vert3_ot_emit_58 },
  { 0x8018a444, (void *)prim_vert3_ot_emit_60 },
  { 0x8018a454, (void *)prim_vert3_ot_emit_78 },
  { 0x8018a4f8, (void *)prim_task_run },
  { 0x8018a59c, (void *)prim_persp_cull_emit_48 },
  { 0x8018a5ac, (void *)prim_persp_cull_emit_40 },
  { 0x8018a5bc, (void *)prim_persp_cull_emit_50 },
  { 0x8018a5cc, (void *)prim_persp_cull_emit_58 },
  { 0x8018a5dc, (void *)prim_persp_cull_emit_68 },
  { 0x8018a6d4, (void *)prim_persp_rtps_cull_emit_58 },
  { 0x8018a6e4, (void *)prim_persp_rtps_cull_emit_50 },
  { 0x8018a6f4, (void *)prim_persp_rtps_cull_emit_68 },
  { 0x8018a704, (void *)prim_persp_rtps_cull_emit_70 },
  { 0x8018a714, (void *)prim_persp_rtps_cull_emit_88 },
  { 0x8018a844, (void *)prim_depth_shade_emit_40 },
  { 0x8018a854, (void *)prim_depth_shade_emit_a854 },
  { 0x8018a864, (void *)prim_depth_shade_emit_58 },
  { 0x8018a874, (void *)prim_depth_shade_emit_68 },
  { 0x8018a9c8, (void *)prim_depth_shade_emit_50 },
  { 0x8018a9d8, (void *)prim_depth_shade_emit_a9d8 },
  { 0x8018a9e8, (void *)prim_depth_shade_emit },
  { 0x8018a9f8, (void *)prim_depth_shade_emit_a9f8 },
  { 0x8018ab84, (void *)prim_cull2_emit_30 },
  { 0x8018ac54, (void *)prim_cull3_emit_48 },
  { 0x8018ac64, (void *)prim_cull3_emit_40 },
  { 0x8018ac74, (void *)prim_cull3_emit_50 },
  { 0x8018ac84, (void *)prim_cull3_emit_58 },
  { 0x8018ac94, (void *)prim_cull3_emit_68 },
  { 0x8018ad80, (void *)prim_depth_shade_emit_70 },
  { 0x8018aee8, (void *)prim_depth_shade_emit_88 },
  { 0x8018b050, (void *)vec2_rot },
  { 0x8018b0a0, (void *)angle_gte_vec },
  { 0x8018b100, (void *)prim_xform3_task_run },
  { 0x8018b208, (void *)prim_list_persp_step },
  { 0x8018b380, (void *)prim_nclip_cull_emit_48 },
  { 0x8018b390, (void *)prim_nclip_cull_emit_40 },
  { 0x8018b3a0, (void *)prim_nclip_cull_emit_50 },
  { 0x8018b3b0, (void *)prim_nclip_cull_emit_58 },
  { 0x8018b3c0, (void *)prim_nclip_cull_emit_68 },
  { 0x8018b4b8, (void *)prim_rtps_cull_emit_58 },
  { 0x8018b4c8, (void *)prim_rtps_cull_emit_50 },
  { 0x8018b4d8, (void *)prim_rtps_cull_emit_68 },
  { 0x8018b4e8, (void *)prim_rtps_cull_emit_70 },
  { 0x8018b4f8, (void *)prim_rtps_cull_emit_88 },
  { 0x8018b628, (void *)prim_avsz3_cull_emit_58 },
  { 0x8018b738, (void *)prim_persp_ot_emit_var },
  { 0x8018b748, (void *)prim_persp_ot_emit_var_112 },
  { 0x8018b76c, (void *)prim_persp_ot_emit },
  { 0x8018b884, (void *)prim_emit_tail_advance },
  { 0x8018b88c, (void *)prim_emit_ret_a0 },
  { 0x8018b894, (void *)prim_persp_ot_emit_58 },
  { 0x8018b98c, (void *)prim_persp_ot_emit_112 },
  { 0x8018babc, (void *)dbg_marker_mode_set },
  { 0x8018bae8, (void *)prim_emit_ret_v0 },
  { 0x8018baf0, (void *)dbg_marker_mode_set_dispatch },
  { 0x8018bb38, (void *)flag_801b55d0_set },
  { 0x8018bb48, (void *)dbg_marker_mode_set_clr_gate },
  { 0x8018bb4c, (void *)dbg_marker_mode_set_clear },
  { 0x8018bba8, (void *)pad_slot_state_walk },
  { 0x8018bc2c, (void *)pad_slot_walk_case6_resume },
  { 0x8018bc78, (void *)pad_slot_walk_decay_resume },
  { 0x8018bcb4, (void *)pad_slot_walk_case2_resume },
  { 0x8018bcd0, (void *)pad_slot_walk_case01_resume },
  { 0x8018bce4, (void *)pad_slot_walk_tail_resume },
  { 0x8018bd24, (void *)rec_hibyte_pair_swap },
  { 0x8018bd40, (void *)bitfield_or_write },
  { 0x8018bd50, (void *)gpu_pkt_unlink_n },
  { 0x8018bda4, (void *)corner_emit_cond_offset },
  { 0x8018be28, (void *)corner_emit_variant },
  { 0x8018bec0, (void *)spr_draw_cond },
  { 0x8018bf40, (void *)spr_draw_off },
  { 0x8018bfcc, (void *)spr_draw_pair },
  { 0x8018c034, (void *)spr_desc_tbl_a_init },
  { 0x8018c0a8, (void *)spr_pool_b_alloc },
  { 0x8018c0f8, (void *)spr_pool_b_commit },
  { 0x8018c118, (void *)spr_desc_tbl_b_init },
  { 0x8018c18c, (void *)spr_desc_slot_alloc },
  { 0x8018c1d4, (void *)spr_desc_slot_alloc_commit },
  { 0x8018c1f4, (void *)sprite_9slice_build },
  { 0x8018c31c, (void *)sprite_quad_emit },
  { 0x8018c578, (void *)sprite_prim_build },
  { 0x8018c71c, (void *)spr_attr_alloc_b },
  { 0x8018c824, (void *)spr_slot_pkt_submit },
  { 0x8018c92c, (void *)sprite_node_emit_b },
  { 0x8018ca8c, (void *)sprite_obj_alloc_emit },
  { 0x8018cb98, (void *)spr_tbl_init_a },
  { 0x8018cbfc, (void *)spr_pool_a_alloc },
  { 0x8018cc4c, (void *)spr_pool_a_alloc_commit },
  { 0x8018cc6c, (void *)spr_attr_alloc_a },
  { 0x8018cd94, (void *)spr_tbl_init_b },
  { 0x8018cdf8, (void *)sprite_node_alloc },
  { 0x8018ce50, (void *)sprite_node_alloc_commit },
  { 0x8018ce70, (void *)sprite_node_emit_a },
  { 0x8018cfb4, (void *)file_rec_size_get },
  { 0x8018cfd4, (void *)file_rec_size_get_zero },
  { 0x8018cfdc, (void *)cd_file_load_sm },
  { 0x8018d150, (void *)cd_read_issue },
  { 0x8018d1bc, (void *)atan2_lut },
  { 0x8018d244, (void *)trig_sin_lookup },
  { 0x8018d27c, (void *)lut_tail_neg },
  { 0x8018d284, (void *)lut_sat_sign },
  { 0x8018d290, (void *)lut_tail_pos },
  { 0x8018d298, (void *)lut_cos_q12 },
  { 0x8018d29c, (void *)lut_sin_q12 },
  { 0x8018d2d8, (void *)lut_q12_tail_pos },
  { 0x8018d2e0, (void *)gte_light_set_q4 },
  { 0x8018d2ec, (void *)gte_light_set },
  { 0x8018d300, (void *)fixed_point_divide },
  { 0x8018d3b4, (void *)dir_rotate_emit },
  { 0x8018d408, (void *)dir_rotate_pair },
  { 0x8018d444, (void *)dir_rotate_acc },
  { 0x8018d468, (void *)dir_rotate_set },
  { 0x8018d474, (void *)dir_emit_hpair },
  { 0x8018d47c, (void *)dir_emit_ret_t5 },
  { 0x8018d484, (void *)dir_rotate_wrap },
  { 0x8018d49c, (void *)vec2_rot_emit },
  { 0x8018d4fc, (void *)vec2_rot_lut },
  { 0x8018d538, (void *)rtps_point_xform },
  { 0x8018d540, (void *)rtps_point_xform2 },
  { 0x8018d568, (void *)gte_xform_add_off },
  { 0x8018d5b4, (void *)rtps_pt_xform },
  { 0x8018d5fc, (void *)gte_lwc2_r0_r1 },
  { 0x8018d618, (void *)range_circle_test },
  { 0x8018d668, (void *)emit_tail_ra },
  { 0x8018d670, (void *)range_circle_test_tail },
  { 0x8018d694, (void *)emit_tail_zero },
  { 0x8018d69c, (void *)prim_attr_repack },
  { 0x8018d700, (void *)node_translate_tree },
  { 0x8018d788, (void *)node_xform_apply },
  { 0x8018d8e4, (void *)pad_record_init },
  { 0x8018da28, (void *)rotmat2_build_s16 },
  { 0x8018da2c, (void *)rotmat2_build },
  { 0x8018dab4, (void *)angle_pair_rotmat_unpack },
  { 0x8018dac0, (void *)angle_pair_rotmat },
  { 0x8018dbe4, (void *)euler_rotmat_unpack },
  { 0x8018dc00, (void *)euler_rotmat_neg },
  { 0x8018dc18, (void *)euler_rotmat },
  { 0x8018dc20, (void *)euler_rotmat_core },
  { 0x8018de68, (void *)rotmat_rtps_build_half },
  { 0x8018de6c, (void *)rotmat_rtps_build },
  { 0x8018def4, (void *)rotmat2_pair_build_word },
  { 0x8018df00, (void *)rotmat2_pair_build },
  { 0x8018e024, (void *)angle_vec_build_half },
  { 0x8018e028, (void *)angle_vec_build },
  { 0x8018e0b0, (void *)rotmat_half_euler_a },
  { 0x8018e1d0, (void *)rotmat_half_euler_b },
  { 0x8018e2f0, (void *)guest_bzero },
  { 0x8018e300, (void *)cpu_critical_enter },
  { 0x8018e310, (void *)cpu_critical_exit },
  { 0x8018e320, (void *)u16_lut_slot_set },
  { 0x8018e3bc, (void *)u16_lut_lookup },
  { 0x8018e3f4, (void *)lut_mask_or },
  { 0x8018e424, (void *)lut_mask_clear },
  { 0x8018e458, (void *)u16_lut_slot_clear },
  { 0x8018e490, (void *)guest_memcpy },
  { 0x8018e4d0, (void *)rand_lcg },
  { 0x8018e500, (void *)rand_seed },
  { 0x8018e510, (void *)str_len },
  { 0x8018e550, (void *)printf_forward_guest },
  { 0x8018e590, (void *)printf_core },
  { 0x8018e63c, (void *)printf_piece_8018e63c },
  { 0x8018e64c, (void *)printf_piece_8018e64c },
  { 0x8018e654, (void *)printf_piece_8018e654 },
  { 0x8018e670, (void *)printf_piece_8018e670 },
  { 0x8018e678, (void *)printf_piece_8018e678 },
  { 0x8018e680, (void *)printf_piece_8018e680 },
  { 0x8018e708, (void *)printf_piece_8018e708 },
  { 0x8018e710, (void *)printf_piece_8018e710 },
  { 0x8018e76c, (void *)printf_piece_8018e76c },
  { 0x8018e774, (void *)printf_flags_h_set },
  { 0x8018e77c, (void *)printf_flags_l_set },
  { 0x8018e784, (void *)printf_arg_byte },
  { 0x8018e7a0, (void *)printf_arg_dec_l },
  { 0x8018e7a4, (void *)printf_arg_dec },
  { 0x8018e7e8, (void *)printf_arg_word },
  { 0x8018e824, (void *)printf_arg_oct_l },
  { 0x8018e828, (void *)printf_arg_oct },
  { 0x8018e85c, (void *)printf_arg_hex },
  { 0x8018e86c, (void *)printf_core_piece_e86c },
  { 0x8018e8cc, (void *)printf_core_piece_e8cc },
  { 0x8018e8d0, (void *)printf_core_piece_e8d0 },
  { 0x8018e904, (void *)printf_core_piece_e904 },
  { 0x8018e910, (void *)printf_core_piece_e910 },
  { 0x8018ebc0, (void *)printf_core_piece_ebc0 },
  { 0x8018ebd4, (void *)printf_core_piece_ebd4 },
  { 0x8018ec30, (void *)ctype_adj_m32 },
  { 0x8018ec64, (void *)ctype_adj_p32 },
  { 0x8018eca0, (void *)strchr_bounded },
  { 0x8018ecf0, (void *)console_emit },
  { 0x8018edec, (void *)console_pct },
  { 0x8018edf4, (void *)debug_line_flush },
  { 0x8018ee28, (void *)debug_line_putc },
  { 0x8018ef50, (void *)bios_tramp_b035 },
  { 0x8018ef60, (void *)sprintf_core_guest },
  { 0x8018ef6c, (void *)sprintf_core_engine },
  { 0x8018f220, (void *)sprintf_core_engine_piece_f220 },
  { 0x8018f22c, (void *)gpu_pkt_cmd_f22c },
  { 0x8018f238, (void *)gpu_pkt_cmd_f238 },
  { 0x8018f264, (void *)gpu_pkt_cmd_f264 },
  { 0x8018f2bc, (void *)gpu_pkt_cmd_f2bc },
  { 0x8018f3dc, (void *)gpu_pkt_cmd_f3dc },
  { 0x8018f4dc, (void *)gpu_pkt_cmd_f4dc },
  { 0x8018f4f0, (void *)gpu_pkt_cmd_f4f0 },
  { 0x8018f4fc, (void *)gpu_pkt_cmd_f4fc },
  { 0x8018f608, (void *)gpu_pkt_cmd_f608 },
  { 0x8018f7e0, (void *)mem_move },
  { 0x8018f850, (void *)cd_fileop_reset },
  { 0x8018f884, (void *)mdec_parambuf_restore },
  { 0x8018f910, (void *)mdec_parambuf_commit },
  { 0x8018f9a8, (void *)gpu_pkt_field2_get },
  { 0x8018f9b4, (void *)gpu_pkt_attr_set },
  { 0x8018fa30, (void *)cd_fileop_forward },
  { 0x8018fa50, (void *)file_state_bit29_query },
  { 0x8018fa8c, (void *)file_state_bit24_query },
  { 0x8018fac8, (void *)file_op_dispatch },
  { 0x8018faec, (void *)cd_fileop_dispatch },
  { 0x8018fb10, (void *)mdec_pump_a },
  { 0x8018fc00, (void *)mdec_decode_issue },
  { 0x8018fc90, (void *)mdec_pump_b },
  { 0x8018fd1c, (void *)mdec_stat_wait_a },
  { 0x8018fdb0, (void *)mdec_stat_wait_b },
  { 0x8018fe44, (void *)mdec_status_read },
  { 0x8018fe5c, (void *)mdec_error_reset },
  { 0x8018fee0, (void *)vram_span_set },
  { 0x8018ff00, (void *)vram_span_set_max },
  { 0x8018ff10, (void *)cd_bitstream_decode },
  { 0x80190228, (void *)cpu_regs_snapshot },
  { 0x80190260, (void *)vram_tile_decode },
  { 0x80190350, (void *)text_line_select },
  { 0x80190390, (void *)text_win_init },
  { 0x80190430, (void *)text_widget_alloc },
  { 0x801906e8, (void *)text_win_emit },
  { 0x80190a04, (void *)text_win_printf_guest },
  { 0x80190a14, (void *)text_format_run },
  { 0x80190ca4, (void *)text_format_copy_byte_fragment },
  { 0x80190cc4, (void *)text_format_measure_string_fragment },
  { 0x80190ce4, (void *)text_format_width_check_fragment },
  { 0x80190dd0, (void *)guest_memset_b },
  { 0x80190e00, (void *)gpu_graph_reset },
  { 0x80190f74, (void *)set_graph_debug },
  { 0x80190fd0, (void *)cd_gpu_call_34 },
  { 0x80191074, (void *)gpu_flag_8322_read },
  { 0x80191084, (void *)cd_gpu_defer_set },
  { 0x801910e4, (void *)gpu_disp_mask_set },
  { 0x8019117c, (void *)gpu_draw_sync },
  { 0x80191184, (void *)cd_gpu_call_3c },
  { 0x801911e4, (void *)gpu_rect_bounds_dbg },
  { 0x80191300, (void *)gpu_clear_image_cmd },
  { 0x80191390, (void *)gpu_clear_image_cmd2 },
  { 0x80191428, (void *)gpu_load_image_cmd },
  { 0x80191488, (void *)cd_gpu_call_8 },
  { 0x801914e8, (void *)cd_gpu_rect_draw },
  { 0x801915a0, (void *)cd_prim_list_a },
  { 0x801915a8, (void *)cd_prim_list_b },
  { 0x80191668, (void *)gpu_clear_otag_r },
  { 0x80191670, (void *)cd_gpu_call_2c },
  { 0x80191714, (void *)cd_gpu_callpair_a },
  { 0x80191770, (void *)gpu_draw_otag },
  { 0x80191778, (void *)cd_gpu_call_8b },
  { 0x801917e0, (void *)gpu_draw_env_put },
  { 0x801918a0, (void *)cd_prim_emit_a },
  { 0x80191978, (void *)cd_blk5c_copy },
  { 0x801919ac, (void *)draw_env_timing },
  { 0x80191a78, (void *)draw_env_field_compare_fragment },
  { 0x80191aa4, (void *)gpu_callback_state_flags },
  { 0x80191b80, (void *)gpu_callback_dispatch },
  { 0x80191b90, (void *)gpu_callback_descriptor_match },
  { 0x80191c04, (void *)gpu_callback_resume_next },
  { 0x80191c08, (void *)draw_env_timing_status_store },
  { 0x80191c88, (void *)draw_env_timing_interpolate },
  { 0x80191d0c, (void *)draw_env_timing_span_clamp },
  { 0x80191d80, (void *)draw_env_timing_axis_limit },
  { 0x80191ea4, (void *)cd_blk14_copy },
  { 0x80191ed8, (void *)gpu_stat_sign },
  { 0x80191ee0, (void *)cd_vcall_38 },
  { 0x80191f08, (void *)sprite_rect_pkt_fill },
  { 0x80191f88, (void *)cd_coord_pack_entry },
  { 0x80191fc8, (void *)gpu_texprim_pkt_emit_cps },
  { 0x801921c0, (void *)gpu_prim_pkt_build },
  { 0x80192430, (void *)gpu_pkt_pack },
  { 0x80192450, (void *)gpu_coord_clamp_a },
  { 0x801924e8, (void *)gpu_coord_clamp_b },
  { 0x80192580, (void *)gpu_coord_pack },
  { 0x8019259c, (void *)gpu_texpage_pack },
  { 0x8019261c, (void *)gpu_data_reg_read },
  { 0x80192634, (void *)cd_cmd_queue_load },
  { 0x80192714, (void *)gpu_prim_pkt_emit_cps },
  { 0x80192944, (void *)gpu_draw_env_dma },
  { 0x80192b80, (void *)gpu_image_transfer_dma },
  { 0x80192e00, (void *)gpu_tag_cmd_store },
  { 0x80192e24, (void *)gpu_tag_cmd_byte_get },
  { 0x80192e38, (void *)gpu_command_words_send },
  { 0x80192e78, (void *)gpu_reg_cells_init },
  { 0x80192ec0, (void *)gpu_reg_cmd_commit },
  { 0x80192ef0, (void *)cd_queue_push_wrap },
  { 0x80192f14, (void *)cd_queue_push },
  { 0x801931c4, (void *)cd_queue_drain },
  { 0x80193424, (void *)gpu_mode_regs_apply },
  { 0x80193574, (void *)cd_queue_poll },
  { 0x801936b0, (void *)cd_timeout_arm },
  { 0x801936e4, (void *)cd_pump_watchdog },
  { 0x80193828, (void *)gpu_status_cmd },
  { 0x801938c8, (void *)cd_gpu_call_20 },
  { 0x801939b4, (void *)cd_gpu_call_1c },
  { 0x80193aa0, (void *)cd_gpu_call_18_b },
  { 0x80193be4, (void *)cd_gpu_call_18 },
  { 0x80193ce0, (void *)cd_drain_dispatch },
  { 0x80193d08, (void *)guest_memset },
  { 0x80193d30, (void *)bios_call_a0 },
  { 0x80193d40, (void *)gpu_sprite_rect_emit_mode },
  { 0x80193e30, (void *)gpu_sprite_rect_emit },
  { 0x80193ea0, (void *)sprite_attr_init_a },
  { 0x80193f60, (void *)sprite_attr_init_b },
  { 0x80193fa0, (void *)gpu_bits_pack_a },
  { 0x80193fe0, (void *)gpu_coord_pack_b },
  { 0x80194000, (void *)gpu_pkt_merge24 },
  { 0x80194040, (void *)gpu_pkt_low24_or },
  { 0x80194060, (void *)spr_desc_b },
  { 0x80194090, (void *)spr_desc_c },
  { 0x801940c0, (void *)spr_prim_tag_a },
  { 0x801940e0, (void *)spr_desc_a },
  { 0x80194100, (void *)gpu_pkt_tag_0c3c },
  { 0x80194120, (void *)gpu_pkt_tag_74 },
  { 0x80194140, (void *)gpu_pkt_tag_60 },
  { 0x80194160, (void *)spr_prim_tag_b },
  { 0x80194180, (void *)gpu_texclut_pkt },
  { 0x801941e0, (void *)prim_packet_init_tex },
  { 0x80194280, (void *)isqrt_refine },
  { 0x801943d4, (void *)isqrt },
  { 0x80194470, (void *)gte_screen_init_hi_entry },
  { 0x80194478, (void *)gte_screen_init_defer },
  { 0x80194500, (void *)fixed_rsqrt_q12 },
  { 0x8019457c, (void *)fixed_rsqrt_q12_zero_result },
  { 0x80194590, (void *)fixed_rsqrt_q12_ex },
  { 0x80194614, (void *)fixed_point_ret_neg1 },
  { 0x8019461c, (void *)vec3_s32_h_normalize },
  { 0x80194630, (void *)vec3_s32_normalize },
  { 0x80194660, (void *)vec3_s16_normalize },
  { 0x8019466c, (void *)vec3_s32_h_normalize_store_tail },
  { 0x80194690, (void *)gte_vec3_normalize },
  { 0x80194750, (void *)gte_xform_norm3pts },
  { 0x80194840, (void *)gte_xform_accum },
  { 0x801948c0, (void *)fixed_recip_lut },
  { 0x80194940, (void *)fixed_recip_neg_exp },
  { 0x80194960, (void *)gte_rtps_xform3 },
  { 0x80194a70, (void *)gte_rtps3_sxy_pack },
  { 0x80194b60, (void *)gte_xform3_nold },
  { 0x80194c50, (void *)gte_rtps_xform3_t },
  { 0x80194db0, (void *)gte_mvmva_add },
  { 0x80194f10, (void *)gte_xform1_ir },
  { 0x80194f40, (void *)gte_rtps3_sxy_pack_ctrl },
  { 0x80195050, (void *)matrix_vec3_apply },
  { 0x80195160, (void *)gte_rtps_xform1_raw },
  { 0x801951b0, (void *)gte_rtps_xform1 },
  { 0x80195210, (void *)gte_rot_load },
  { 0x80195240, (void *)gte_light_load },
  { 0x80195270, (void *)gte_tr_load },
  { 0x80195290, (void *)gte_ofs_set },
  { 0x801952b0, (void *)gte_cw_d000_set },
  { 0x801952c0, (void *)gte_mvmva_vec3 },
  { 0x801952e8, (void *)gte_dpcl_vec3 },
  { 0x80195310, (void *)gte_dpct_vec3 },
  { 0x8019534c, (void *)gte_intpl_vec3 },
  { 0x80195370, (void *)gte_sqr_vec3_b },
  { 0x80195398, (void *)gte_op_a00428 },
  { 0x801953c0, (void *)gte_avsz3_wrap },
  { 0x801953e0, (void *)gte_avsz4_wrap },
  { 0x80195404, (void *)gte_op_vec3_a },
  { 0x8019545c, (void *)gte_op_vec3_b },
  { 0x801954b4, (void *)cop2_clz },
  { 0x801954d0, (void *)gte_rtps_vec3 },
  { 0x80195500, (void *)gte_points_xform },
  { 0x80195570, (void *)rotate_xy_pairs },
  { 0x80195710, (void *)gpu_state_patch_defer },
  { 0x801957f0, (void *)bios_tramp_a044 },
  { 0x80195800, (void *)cd_dir_table_set },
  { 0x80195830, (void *)cd_dir_read_wrap },
  { 0x80195854, (void *)cd_dir_read },
  { 0x80195a80, (void *)cd_probe_retry },
  { 0x80195b10, (void *)cd_ready_probe },
  { 0x80195b4c, (void *)cd_bios_cmd20 },
  { 0x80195b74, (void *)cd_bios_cmd40 },
  { 0x80195b9c, (void *)cd_bios_cmd40_b },
  { 0x80195bd0, (void *)cd_bios_svc_07 },
  { 0x80195be0, (void *)cd_status_raw },
  { 0x80195bf0, (void *)cd_mode_byte_read },
  { 0x80195c10, (void *)cd_param_buf_get },
  { 0x80195c1c, (void *)cd_init_mode_dispatch },
  { 0x80195c88, (void *)cd_cmd_reset_wrap },
  { 0x80195ca8, (void *)cd_xchg_bc850 },
  { 0x80195d24, (void *)cd_sync_wait_a },
  { 0x80195d44, (void *)cd_result_wait_b_fwd },
  { 0x80195d64, (void *)mc_session },
  { 0x80195d78, (void *)mc_session_b },
  { 0x80195d8c, (void *)cd_mode_flag_set },
  { 0x80195ec8, (void *)cd_cmd_issue_async },
  { 0x80195ffc, (void *)cd_cmd_issue_sync },
  { 0x80196148, (void *)cd_cmd_retry },
  { 0x80196168, (void *)cd_sync_wait_b },
  { 0x80196188, (void *)cd_sync_wait_c },
  { 0x801961a8, (void *)cd_cmd_dispatch3 },
  { 0x801961cc, (void *)cd_busy_wait_fwd },
  { 0x801961ec, (void *)cd_file_open },
  { 0x801962f0, (void *)cd_stamp_to_sector },
  { 0x80196370, (void *)cd_response_process },
  { 0x801968cc, (void *)cd_result_wait_a },
  { 0x80196b4c, (void *)cd_result_wait_b },
  { 0x80196e14, (void *)cd_cmd_issue },
  { 0x80197220, (void *)cd_cmd_bytes },
  { 0x801972a8, (void *)cd_cmd_state_reset },
  { 0x8019737c, (void *)cd_reg_init_seq },
  { 0x8019746c, (void *)cd_chan_reset_b },
  { 0x801974b8, (void *)cd_subsystem_init },
  { 0x80197698, (void *)cd_busy_wait },
  { 0x80197800, (void *)cd_cmd_issue_b },
  { 0x80197900, (void *)cd_cmd_issue_c },
  { 0x8019799c, (void *)cd_mmio_bit_wait },
  { 0x801979f8, (void *)cd_response_pump },
  { 0x80197ad0, (void *)cd_str_print },
  { 0x80197b30, (void *)cd_search_file },
  { 0x80197e08, (void *)cd_strncmp12_eq },
  { 0x80197e28, (void *)cd_dir_scan },
  { 0x801980ec, (void *)cd_file_rec_find },
  { 0x80198190, (void *)cd_file_rec_lookup },
  { 0x8019842c, (void *)cd_file_load_sync },
  { 0x801984a0, (void *)cd_strcmp },
  { 0x80198510, (void *)cd_strncmp },
  { 0x80198590, (void *)cd_init_done_cb },
  { 0x801985c4, (void *)cd_read_step_cb },
  { 0x80198838, (void *)cd_read_finish_cb },
  { 0x80198908, (void *)cd_read_open },
  { 0x80198af0, (void *)cd_init_session },
  { 0x80198c90, (void *)cd_read_setup_cps },
  { 0x80198e2c, (void *)cd_read_poll_cps },
  { 0x80198f60, (void *)cd_mode_set_0e },
  { 0x80198fe4, (void *)cd_mc_sm_wrap },
  { 0x80199010, (void *)cd_dir_reset },
  { 0x80199070, (void *)cd_subsystem_reset },
  { 0x801990f0, (void *)cd_dir_entry_finalize },
  { 0x80199100, (void *)cd_dir_entry_store },
  { 0x8019917c, (void *)cd_file_open_b },
  { 0x80199184, (void *)cd_file_open_seq },
  { 0x801991e0, (void *)cd_read_params_store },
  { 0x80199270, (void *)cd_dir_entry_probe },
  { 0x80199320, (void *)cd_dir_clear },
  { 0x80199360, (void *)cd_channel_poll },
  { 0x80199420, (void *)cd_read_param_block },
  { 0x80199440, (void *)cd_mc_state_machine },
  { 0x80199d5c, (void *)cd_copy_u32 },
  { 0x80199d88, (void *)cd_chan_cmd_submit },
  { 0x80199f30, (void *)cd_read_param_set },
  { 0x80199f7c, (void *)cd_bios16_status },
  { 0x80199fa4, (void *)cd_chan_reset_fwd },
  { 0x80199fd0, (void *)cd_bios_svc_16 },
  { 0x80199fe0, (void *)bios_table_tramp },
  { 0x80199ffc, (void *)cd_status_bcc90 },
  { 0x8019a00c, (void *)cd_cmd_sequence },
  { 0x8019a09c, (void *)cd_subsys_init_full },
  { 0x8019a12c, (void *)cd_chan_init_trio },
  { 0x8019a15c, (void *)cd_chan_reset_seq },
  { 0x8019a194, (void *)cd_subchan_table_install },
  { 0x8019a20c, (void *)cd_crit_c003 },
  { 0x8019a244, (void *)cd_hdr_clear_fixed },
  { 0x8019a24c, (void *)cd_hdr_clear },
  { 0x8019a2f0, (void *)bios_tramp_b012 },
  { 0x8019a300, (void *)bios_tramp_b013 },
  { 0x8019a310, (void *)bios_tramp_b014 },
  { 0x8019a320, (void *)bios_tramp_b015 },
  { 0x8019a330, (void *)bios_tramp_c002 },
  { 0x8019a340, (void *)bios_tramp_c003 },
  { 0x8019a350, (void *)cd_kobj_mcall_58 },
  { 0x8019a364, (void *)cd_kobj_mcall_5c },
  { 0x8019a378, (void *)cd_kobj_init_b },
  { 0x8019a3f0, (void *)cd_kobj_init_a },
  { 0x8019a460, (void *)cd_timer_read },
  { 0x8019a5d8, (void *)vsync_wait_n },
  { 0x8019a670, (void *)bios_kobj_tramp },
  { 0x8019a680, (void *)cd_dispatch_tblc },
  { 0x8019a688, (void *)cd_vcall_c },
  { 0x8019a6b0, (void *)cd_dispatch_tbl8 },
  { 0x8019a6b8, (void *)cd_vcall_8 },
  { 0x8019a6e0, (void *)cd_dispatch_tbl4 },
  { 0x8019a6e8, (void *)cd_vcall_4 },
  { 0x8019a710, (void *)cd_ind_dispatch_14 },
  { 0x8019a744, (void *)cd_chan_block_init },
  { 0x8019a74c, (void *)cd_vcall_14 },
  { 0x8019a774, (void *)cd_ind_dispatch_10 },
  { 0x8019a77c, (void *)cd_vcall_10 },
  { 0x8019a7a4, (void *)cd_ind_dispatch_18 },
  { 0x8019a7ac, (void *)cd_vcall_18 },
  { 0x8019a7d4, (void *)cd_intc_busy_read },
  { 0x8019a7fc, (void *)cd_u16_swap_store },
  { 0x8019a814, (void *)cd_chan_full_init },
  { 0x8019a87c, (void *)cd_irq_init_seq },
  { 0x8019a8ec, (void *)cd_intc_dispatch },
  { 0x8019aabc, (void *)cd_chan_slot_set },
  { 0x8019ac04, (void *)cd_state_blk_restore },
  { 0x8019aca4, (void *)cd_state_blk_save },
  { 0x8019ad1c, (void *)cd_guest_zero32_a },
  { 0x8019ad48, (void *)bios_tramp_a072 },
  { 0x8019ad60, (void *)bios_tramp_b017 },
  { 0x8019ad70, (void *)bios_tramp_b018 },
  { 0x8019ad80, (void *)bios_tramp_b019 },
  { 0x8019ad90, (void *)cd_ctx_save },
  { 0x8019ae10, (void *)cd_init_stage_a },
  { 0x8019ae68, (void *)cd_cb8_dispatch },
  { 0x8019ae70, (void *)cd_cb8_run_param },
  { 0x8019af00, (void *)cd_guest_zero32_b },
  { 0x8019af30, (void *)cd_init_stage_b },
  { 0x8019af7c, (void *)cd_cb7_run },
  { 0x8019b0fc, (void *)cd_chan_cb_set },
  { 0x8019b1a8, (void *)cd_guest_zero32_c },
  { 0x8019b1d0, (void *)cd_xchg_bde20 },
  { 0x8019b1e4, (void *)gp_bde20_read },
  { 0x8019b200, (void *)cd_chan_boot_fwd },
  { 0x8019b220, (void *)cd_chan_boot_init },
  { 0x8019b308, (void *)cd_ext_init_once },
  { 0x8019b310, (void *)cd_dma_chan_init },
  { 0x8019b380, (void *)bios_tramp_b008 },
  { 0x8019b390, (void *)bios_tramp_b00c },
  { 0x8019b3a0, (void *)cd_chan_reg_init },
  { 0x8019b620, (void *)cd_reg_stream_push },
  { 0x8019b7e0, (void *)cd_dma_chan_reset },
  { 0x8019b89c, (void *)cd_dma_xfer_start },
  { 0x8019b8a4, (void *)cd_dma_xfer_start_b },
  { 0x8019b944, (void *)cd_reg_window_op },
  { 0x8019bbc4, (void *)cd_seek_param_issue },
  { 0x8019bc48, (void *)cd_win_shift_op },
  { 0x8019bcac, (void *)cd_u16_table_store },
  { 0x8019bcf0, (void *)cd_reg_indexed_rw },
  { 0x8019be28, (void *)cd_mmio_strobe_20 },
  { 0x8019be50, (void *)cd_mmio_strobe_22 },
  { 0x8019be78, (void *)cd_delay_3c },
  { 0x8019bee0, (void *)cd_ext_table_init },
  { 0x8019bf10, (void *)cd_chan_mode_set },
  { 0x8019c060, (void *)cd_range_table_member },
  { 0x8019c0f0, (void *)cd_chan_mode_apply },
  { 0x8019c5d0, (void *)cd_field_copy_gated },
  { 0x8019caa0, (void *)cd_chan_flags_to_dir },
  { 0x8019cb20, (void *)cd_reg_win_rmw_cc_cd },
  { 0x8019cb50, (void *)cd_reg_window_rmw },
  { 0x8019ce10, (void *)cd_mode_apply_deferred },
  { 0x8019cfb0, (void *)bios_tramp_b00a },
  { 0x8019cfc0, (void *)cd_dma_xfer_mode },
  { 0x8019d030, (void *)cd_reg_bit40_ctrl },
  { 0x8019d170, (void *)cd_reg_rw_d2 },
  { 0x8019d1b0, (void *)cd_state9_store },
  { 0x8019d1f0, (void *)cd_tbl8_dispatch9 },
  { 0x8019d220, (void *)cd_reg_window_u16 },
  { 0x8019d3e0, (void *)cd_reg_window_update },
  { 0x8019d410, (void *)cd_seek_param_issue_clamped },
  { 0x8019d470, (void *)cd_status_shifted_read },
  { 0x8019d4d0, (void *)cd_mode_store },
  { 0x8019d500, (void *)cd_seek_complete_poll_cps },
  { 0x8019d508, (void *)cd_seek_step },
  { 0x8019d5b0, (void *)cd_seek_state_machine },
  { 0x8019d5c0, (void *)cd_state_store },
  { 0x8019d5f0, (void *)cd_chan_attr_apply },
  { 0x8019da44, (void *)slot_status_fill },
  { 0x8019dad0, (void *)cd_chan_attr_push },
  { 0x8019e0d0, (void *)cd_curve_lookup },
  { 0x8019e2d0, (void *)cd_subsys_reset_wrap },
  { 0x8019e320, (void *)bios_tramp_a070 },
  { 0x8019e330, (void *)cd_mode_apply_seq_cps },
  { 0x8019e39c, (void *)cd_mode_reset_seq },
  { 0x8019e3d4, (void *)ret_zero_f },
  { 0x8019e400, (void *)cd_mode_apply },
  { 0x8019e410, (void *)cd_mode_apply_wrap },
  { 0x8019e420, (void *)bios_tramp_b04c },
  { 0x8019e4c8, (void *)cd_kobj_b56_commit },
  { 0x8019e55c, (void *)cd_kobj_b57_commit },
  { 0x8019e5cc, (void *)cd_kobj_param_copy },
  { 0x8019e600, (void *)gpu_state_patch_submit_3w },
  { 0x8019e680, (void *)cd_chan_block_boot },
  { 0x8019e6f0, (void *)cd_block7_init },
  { 0x8019e730, (void *)cd_job_start_e },
  { 0x8019e798, (void *)cd_job_poll },
  { 0x8019ea98, (void *)cd_chan_job_submit },
  { 0x8019eb00, (void *)cd_job_exec },
  { 0x8019eda8, (void *)cd_file_open_wait },
  { 0x8019ef30, (void *)cd_pending_release },
  { 0x8019ef74, (void *)cd_submit5 },
  { 0x8019f02c, (void *)cd_job_sm5 },
  { 0x8019f168, (void *)cd_submit6 },
  { 0x8019f220, (void *)cd_job_sm6 },
  { 0x8019f35c, (void *)mc_job_issue_a },
  { 0x8019f474, (void *)cd_job_submit5 },
  { 0x8019f5b4, (void *)mc_job_issue_b },
  { 0x8019f6cc, (void *)cd_job_submit6 },
  { 0x8019f80c, (void *)cd_chan_job_pump },
  { 0x8019fa6c, (void *)cd_xchg_fec24 },
  { 0x8019fa80, (void *)cd_job_result },
  { 0x8019fb9c, (void *)mc_file_cmd },
  { 0x8019ff4c, (void *)cd_mc_op_wait },
  { 0x801a00bc, (void *)cd_status_map },
  { 0x801a0110, (void *)chan_job_pump },
  { 0x801a01bc, (void *)cd_file_header_copy },
  { 0x801a0220, (void *)bios_tramp_b032 },
  { 0x801a0230, (void *)bios_tramp_b033 },
  { 0x801a0240, (void *)bios_tramp_b034 },
  { 0x801a0250, (void *)bios_tramp_b036 },
  { 0x801a0260, (void *)bios_tramp_b043 },
  { 0x801a0270, (void *)bios_tramp_b045 },
  { 0x801a0280, (void *)cd_file_record_lookup },
  { 0x801a0520, (void *)bios_tramp_b042 },
  { 0x801a0530, (void *)cd_strcat_guard },
  { 0x801a05e0, (void *)bios_tramp_a0ab },
  { 0x801a05f0, (void *)bios_tramp_a0ac },
  { 0x801a0600, (void *)cd_svc_4e },
  { 0x801a0610, (void *)cd_svc_50 },
  { 0x801a0620, (void *)cd_svc_dual },
  { 0x801a0660, (void *)cd_chan_cmd_pump_cps },
  { 0x801a07a4, (void *)cd_chan_cmd_burst },
  { 0x801a09b0, (void *)cd_bzero },
  { 0x801a09e0, (void *)cd_svc_4f },
  { 0x801a09f0, (void *)cd_svc_5c },
  { 0x801a0a00, (void *)cd_job_slots_reset },
  { 0x801a0a10, (void *)cd_job_slot_alloc },
  { 0x801a0a8c, (void *)op_chan_fn_invoke },
  { 0x801a0af8, (void *)job_counter_sign },
  { 0x801a0b10, (void *)cd_queue_a_mark },
  { 0x801a0b60, (void *)cd_queue_b_mark },
  { 0x801a0bb0, (void *)cd_reset_trio },
  { 0x801a0be0, (void *)cd_hw_chan_init },
  { 0x801a0dbc, (void *)cd_tail_call_a },
  { 0x801a0ddc, (void *)cd_hw_chan_release_all },
  { 0x801a0e90, (void *)cd_pending_args_pump },
  { 0x801a0e98, (void *)op_globals_reset_shift },
  { 0x801a0f98, (void *)cd_queue_a_status },
  { 0x801a1070, (void *)cd_queue_b_status },
  { 0x801a1148, (void *)cd_queue_a_read },
  { 0x801a1184, (void *)cd_queue_b_read },
  { 0x801a11c0, (void *)bios_tramp_b009 },
  { 0x801a11e4, (void *)cd_xchg_fefb4 },
  { 0x801a11f8, (void *)cd_xchg_fefb8 },
  { 0x801a120c, (void *)cd_tbl4_dispatch3 },
  { 0x801a1230, (void *)cd_tail_call_b },
  { 0x801a1250, (void *)cd_chan_init_wrap },
  { 0x801a1270, (void *)cd_tail_call_c },
  { 0x801a12dc, (void *)cd_ctx_status_map },
  { 0x801a13a8, (void *)cd_ctx_field_get },
  { 0x801a161c, (void *)cd_ctx_cmd_fwd },
  { 0x801a169c, (void *)cd_ctx_set_fwd },
  { 0x801a1808, (void *)cd_handler_pair_install },
  { 0x801a1834, (void *)op_flag_fn_check },
  { 0x801a189c, (void *)cd_cmd_queue_service },
  { 0x801a1a2c, (void *)cd_state_clear },
  { 0x801a1a40, (void *)cd_channel_main_init },
  { 0x801a1b0c, (void *)cd_channel_init },
  { 0x801a1b50, (void *)dev_cmd_seq },
  { 0x801a1e84, (void *)dev_cmd_round_dispatch },
  { 0x801a1f74, (void *)dev_byte_xfer },
  { 0x801a2184, (void *)dev_cmd_byte_send },
  { 0x801a23fc, (void *)dev_cmd_commit },
  { 0x801a248c, (void *)dev_stat_bit1_wait },
  { 0x801a24c0, (void *)cd_ctx_set_28_34 },
  { 0x801a24dc, (void *)op_tag_dispatch },
  { 0x801a2560, (void *)cd_cmd_rx_state_default },
  { 0x801a27d0, (void *)cd_extent_len },
  { 0x801a2808, (void *)cd_cmd_rec_arm_extent },
  { 0x801a2d7c, (void *)cd_ctx_cmd_submit },
  { 0x801a2de4, (void *)cd_ctx_cb_4d },
  { 0x801a2e00, (void *)cd_ctx_cb_scan },
  { 0x801a2ec8, (void *)cd_cmd_rec_arm_op },
  { 0x801a2fb4, (void *)op_state_dispatch },
  { 0x801a3014, (void *)cd_cmd_rec_init },
  { 0x801a3034, (void *)op_tag_E_set },
  { 0x801a3048, (void *)op_tag_L_set },
  { 0x801a3068, (void *)op_tag_F_set },
  { 0x801a3088, (void *)op_tag_G_set },
  { 0x801a30a8, (void *)op_tag_K_set },
  { 0x801a30c0, (void *)ctx_fn_send },
  { 0x801a3108, (void *)cd_cmd_flush_a },
  { 0x801a31e0, (void *)cd_cmd_flush_b },
  { 0x801a328c, (void *)cd_cmd_issue_poll },
  { 0x801a3350, (void *)dev_cmd_process },
  { 0x801a36f0, (void *)cd_channel_table_init },
  { 0x801a3850, (void *)cd_cmd_rec_clear },
  { 0x801a38b8, (void *)cd_cmd_queue_drain },
  { 0x801a39ac, (void *)qbyte_take },
  { 0x801a39bc, (void *)cd_cmd_data_byte },
  { 0x801a3a78, (void *)cd_cmd_rec_scan },
  { 0x801a3d50, (void *)cd_handler_triple_install },
  { 0x801a3d84, (void *)cd_cmd_state_commit },
  { 0x801a3e94, (void *)cd_cmd_state_rx },
  { 0x801a40f8, (void *)op_frame_advance },
  { 0x801a4210, (void *)fifo_space_sample },
  { 0x801a4230, (void *)fifo_space_check },
  { 0x801a42d0, (void *)task_heads_clear },
  { 0x801a4308, (void *)task_node_alloc },
  { 0x801a4414, (void *)node_lazy_attach },
  { 0x801a46c8, (void *)op_node_rebucket },
  { 0x801a482c, (void *)task_slot_step },
  { 0x801a48fc, (void *)task_node_free },
  { 0x801a49d0, (void *)task_pools_tick },
  { 0x801a4aa0, (void *)gp_20_store },
  { 0x801a4aac, (void *)task_slot_fns_run },
  { 0x801a4be8, (void *)op_node_register },
  { 0x801a4c60, (void *)record_flag_byte_clear },
  { 0x801a4c74, (void *)record_flag_byte_set },
  { 0x801a4cd8, (void *)op_node_count16 },
  { 0x801a4e2c, (void *)task_pool_init },
  { 0x801a4ebc, (void *)task_pool_alloc },
  { 0x801a4fd0, (void *)task_pool_free },
  { 0x801a50d8, (void *)op_dbg_dump_node },
  { 0x801a5160, (void *)op_dbg_dump5 },
  { 0x801a51d0, (void *)op_dbg_dump_tbl },
  { 0x801a536c, (void *)op_node_count_flagged },
  { 0x801a53e8, (void *)op_dbg_dump_ring },
  { 0x801a54c8, (void *)bios_tramp_a033 },
  { 0x801a54f8, (void *)prim_emit_tri_ot_idx },
  { 0x801a5698, (void *)prim_emit_quad_ot_idx },
  { 0x801a5878, (void *)prim_emit_tri_ot_fix },
  { 0x801a5a0c, (void *)prim_emit_quad_ot_fix },
  { 0x801a5bd0, (void *)guard_callee_a0 },
  { 0x801a5d90, (void *)guard_callee_b0 },
  { 0x801a5f50, (void *)guard_callee_c0 },
  { 0x801a6150, (void *)guard_callee_d0 },
  { 0x801a6350, (void *)guard_callee_c1 },
  { 0x801a6538, (void *)guard_callee_a1 },
  { 0x801a66dc, (void *)guard_callee_b1 },
  { 0x801a6880, (void *)guard_callee_d1 },
  { 0x801a6a68, (void *)op_walk_dispatch_a },
  { 0x801a6ae8, (void *)gp_20_store_default },
  { 0x801a6b0c, (void *)op_job_submit_ab },
  { 0x801a6bb8, (void *)gp_slot48_set },
  { 0x801a6bc4, (void *)gp_slot24_set },
  { 0x801a6bd0, (void *)prim_group_build },
  { 0x801a6f44, (void *)tween_ensure },
  { 0x801a7038, (void *)anim_node_alloc },
  { 0x801a72a0, (void *)tween_chan_alloc },
  { 0x801a73e4, (void *)tween_dur_spread },
  { 0x801a7444, (void *)slot_field_clear },
  { 0x801a7498, (void *)obj_flag34_set },
  { 0x801a74f0, (void *)obj_flag34_clear },
  { 0x801a7570, (void *)prim_batch_emit },
  { 0x801a863c, (void *)op_walk_dispatch_b },
  { 0x801a86bc, (void *)guard_dispatch_a },
  { 0x801a8744, (void *)guard_dispatch_b },
  { 0x801a87cc, (void *)guard_dispatch_c },
  { 0x801a8854, (void *)guard_dispatch_d },
  { 0x801a88dc, (void *)prim_emit_tri_tex_ot },
  { 0x801a8bc8, (void *)prim_emit_quad_tex_ot },
  { 0x801a8ee0, (void *)prim_emit_xform_a },
  { 0x801a91e0, (void *)prim_emit_xform_b },
  { 0x801a953c, (void *)tween_track_alloc },
  { 0x801a9644, (void *)tween_seq_alloc },
  { 0x801a972c, (void *)keyframe_cursor_search },
  { 0x801a984c, (void *)op_anim_delta_walk },
  { 0x801a99e0, (void *)tween_seek },
  { 0x801a9bc0, (void *)op_ctx_validate_call },
  { 0x801a9c24, (void *)tween_apply },
  { 0x801aa0e4, (void *)elem_pair_flag100 },
  { 0x801aa168, (void *)elem_pair_flag8 },
  { 0x801aa1e4, (void *)elem_pair_field_set },
  { 0x801aa244, (void *)elem_pair_field_set_alt },
  { 0x801aa2ac, (void *)elem_flag1 },
  { 0x801aa2c8, (void *)elem_flag100 },
  { 0x801aa320, (void *)elem_flag8 },
  { 0x801aa374, (void *)elem_field_set },
  { 0x801aa3fc, (void *)op_slot_free },
  { 0x801aa47c, (void *)op_walk_dispatch_c },
  { 0x801aa4fc, (void *)tween_seq_step },
  { 0x801aa558, (void *)op_verts_a558 },
  { 0x801aa618, (void *)op_verts_a618 },
  { 0x801aa7e8, (void *)op_verts_a7e8 },
  { 0x801aa96c, (void *)data_relocate },
  { 0x801aad04, (void *)gte_matrix_base_set },
  { 0x801aad24, (void *)op_ctx_node_attach },
  { 0x801aadc4, (void *)op_ctx_guard_call },
  { 0x801aae08, (void *)gte_xform_packet },
  { 0x801ac070, (void *)lazy_node_wrap },
  { 0x801ac0d4, (void *)op_walk_dispatch_d },
  { 0x801ac154, (void *)prim_group_gc },
  { 0x801ac334, (void *)prim_group_alloc },
  { 0x801ac758, (void *)node_tree_free },
  { 0x801ac9b8, (void *)prim_attr_word_set },
  { 0x801acb08, (void *)fighter_chan_delta_accum },
  { 0x801acd3c, (void *)op_walk_dispatch_e },
  { 0x801acdbc, (void *)rect_prim_tick },
  { 0x801ace48, (void *)rect_prim_spawn },
  { 0x801acf34, (void *)op_dbg_dump4 },
  { 0x801acf94, (void *)prim_tag_set },
  { 0x801acfb4, (void *)prim_packet_init },
  { 0x801acfe4, (void *)verts_offset_apply },
  { 0x801ad070, (void *)verts_rgb_apply },
  { 0x801ad11c, (void *)verts_add_apply },
  { 0x801ad180, (void *)verts_sub_apply },
  { 0x801ad1e4, (void *)aux_tbl_store_b },
  { 0x801ad224, (void *)noop_b },
  { 0x801ad240, (void *)noop_a },
  { 0x801ad260, (void *)node_param_quad_set },
  { 0x801ad284, (void *)noop_c },
  { 0x801ad298, (void *)op_list_head_reset },
  { 0x801ad2e8, (void *)op_node_alloc_init },
  { 0x801ad38c, (void *)fx_group_alloc },
  { 0x801ad424, (void *)op_job_alloc_init },
  { 0x801ad4ac, (void *)op_job_submit_init },
  { 0x801ad59c, (void *)aux_tbl_store_a },
  { 0x801ad5d0, (void *)op_walk_dispatch_f },
  { 0x801ad650, (void *)op_gbase_i16_store },
  { 0x801ad668, (void *)op_gp_cond_store },
  { 0x801ad698, (void *)op_dword_add4 },
  { 0x801ad6ac, (void *)op_gp_cond_add },
  { 0x801ad6dc, (void *)op_dword_add4_entry },
  { 0x801ad6f0, (void *)op_ctx_fc_set },
  { 0x801ad788, (void *)op_deref14_gate_hadd_inv },
  { 0x801ad7b8, (void *)op_dword_add4_ret_b },
  { 0x801ad7cc, (void *)op_deref14_gate_hadd },
  { 0x801ad7fc, (void *)op_dword_add4_ret },
  { 0x801ad810, (void *)op_g4c_cnt_gate_store },
  { 0x801ad840, (void *)op_ptr_advance4 },
  { 0x801ad908, (void *)op_hpair_accum },
  { 0x801ad920, (void *)op_dword_add_field2 },
  { 0x801ad944, (void *)op_u16_off2_copy },
  { 0x801ad950, (void *)op_u32_off2_copy },
  { 0x801ad964, (void *)op_hword_clear },
  { 0x801ad96c, (void *)op_dword_clear },
  { 0x801ad984, (void *)op_s16_store14 },
  { 0x801ad994, (void *)op_gp_deref_store14 },
  { 0x801ad9bc, (void *)op_hsub_to_deref14 },
  { 0x801ad9d4, (void *)op_gp_dword_sub },
  { 0x801ada24, (void *)op_dword_mul_store },
  { 0x801ada58, (void *)op_hsub_hstore },
  { 0x801adaa4, (void *)op_hmask_and_store },
  { 0x801adac8, (void *)op_dword_and_store },
  { 0x801adc48, (void *)op_dword_shl_field },
  { 0x801adc60, (void *)op_rand_i8 },
  { 0x801adca4, (void *)rand_lo16_store },
  { 0x801adccc, (void *)rand_word_store },
  { 0x801adcf4, (void *)op_idx_byte_copy },
  { 0x801add14, (void *)op_u16_idx_copy },
  { 0x801add38, (void *)op_tbl_elem_copy },
  { 0x801add84, (void *)op_hword_pair_add },
  { 0x801addb4, (void *)op_dword_add_idx2 },
  { 0x801ade0c, (void *)op_idx2_hsub_hstore },
  { 0x801ae0b4, (void *)op_u32_idx_copy_n },
  { 0x801adbb8, (void *)op_dword_sra },
  { 0x801ae108, (void *)op_u32_idx_add_n },
  { 0x801ade3c, (void *)op_u32_idx_sub },
  { 0x801ada70, (void *)op_dword_off2_sub },
  { 0x801adecc, (void *)op_dword_idx_mul },
  { 0x8017d354, (void *)desc_cond_word_init },
  { 0x801af9c0, (void *)op_sin_store_a },
  { 0x801af9c4, (void *)op_sin_store_b },
  { 0x801ae268, (void *)op_u16_idx_set },
  { 0x801ae2b8, (void *)op_idx_hadd_hstore },
  { 0x801ae478, (void *)op_u32_idx_zero },
  { 0x801ae490, (void *)op_gp_indexed_byte_store },
  { 0x801ae4e0, (void *)op_g4c_bval_store },
  { 0x801ae618, (void *)op_u32_idx_zero_n },
  { 0x801ae65c, (void *)op_gp_deref18_add_s16 },
  { 0x801ae674, (void *)op_gbase_i16b_store },
  { 0x801ae68c, (void *)op_gp_deref8_s16_add },
  { 0x801ae7f8, (void *)op_u32_idx_copy_ctx },
  { 0x801ae85c, (void *)op_cached_node_alloc },
  { 0x801ae8a8, (void *)op_call_ad38c },
  { 0x801ae8dc, (void *)op_ad38c_store },
  { 0x801ae91c, (void *)op_ad38c_ctx_store },
  { 0x801ae96c, (void *)op_tblwalk_store },
  { 0x801ae9c8, (void *)op_tblwalk_store_b },
  { 0x801aea20, (void *)op_pair_store },
  { 0x801aea94, (void *)op_ctx_chain3 },
  { 0x801aeb24, (void *)op_row4_tbl_fetch },
  { 0x801aebd0, (void *)op_field_store_idx },
  { 0x801aec10, (void *)op_guarded_call },
  { 0x801aec40, (void *)op_ctx8_lazy_fill },
  { 0x801aecdc, (void *)op_cond_call_store },
  { 0x801aed3c, (void *)op_cb1_store_ctx8 },
  { 0x801aedbc, (void *)op_cb2_store_ctx8 },
  { 0x801aef18, (void *)op_cb4_store_ctx8 },
  { 0x801aeff8, (void *)op_trace_print_a },
  { 0x801af040, (void *)op_trace_print_b },
  { 0x801af094, (void *)op_cached_lookup },
  { 0x801af114, (void *)op_cached_lookup_b },
  { 0x801af1a4, (void *)op_cached_lookup_c },
  { 0x801af238, (void *)op_ctx8_cell_free },
  { 0x801af284, (void *)op_ctx8_cell_free_b },
  { 0x801af2dc, (void *)op_gpf14_anim_alloc },
  { 0x801af310, (void *)op_gpf14_anim_alloc_b },
  { 0x801af354, (void *)op_gpf14_a72a0 },
  { 0x801af388, (void *)op_gpf14_a72a0_b },
  { 0x801af3cc, (void *)op_set_gp14 },
  { 0x801af3f8, (void *)op_set_gp14_alias },
  { 0x801af424, (void *)op_call_a984c },
  { 0x801af45c, (void *)op_call_a99e0 },
  { 0x801af494, (void *)elem_pair_flag100_wrap },
  { 0x801af4bc, (void *)elem_pair_flag8_wrap },
  { 0x801af4e4, (void *)elem_pair_field_set_wrap },
  { 0x801af518, (void *)elem_flag100_wrap },
  { 0x801af540, (void *)elem_flag8_wrap },
  { 0x801af568, (void *)elem_field_set_wrap },
  { 0x801af59c, (void *)op_wrap_a73e4 },
  { 0x801af5c4, (void *)slot_field_clear_wrap },
  { 0x801af5e4, (void *)op_wrap_a7498 },
  { 0x801af604, (void *)op_wrap_a74f0 },
  { 0x801af624, (void *)op_pick_a74xx },
  { 0x801af678, (void *)op_wrap_ac9b8 },
  { 0x801af6a0, (void *)op_wrap_acb08 },
  { 0x801af6d0, (void *)op_node_attach_store },
  { 0x801af710, (void *)op_mat3_build_opt },
  { 0x801af758, (void *)op_call_38040 },
  { 0x801af7d4, (void *)mat3x3_build_wrap },
  { 0x801af804, (void *)op_wrap_8da2c_a },
  { 0x801af828, (void *)op_wrap_8de6c_a },
  { 0x801af84c, (void *)op_wrap_8e028_a },
  { 0x801af870, (void *)op_wrap_8dac0_a },
  { 0x801af89c, (void *)op_wrap_8da2c_b },
  { 0x801af8c0, (void *)op_wrap_8de6c_b },
  { 0x801af8e4, (void *)op_wrap_8e028_b },
  { 0x801af908, (void *)op_wrap_8dac0_b },
  { 0x801af938, (void *)op_call_rtps3_a },
  { 0x801af93c, (void *)op_call_rtps3_b },
  { 0x801af97c, (void *)op_call_rtps3_t_a },
  { 0x801af980, (void *)op_call_rtps3_t_b },
  { 0x801afa30, (void *)op_s16_d29c_store },
  { 0x801afa80, (void *)op_s16_d298_store },
  { 0x801afad0, (void *)op_pair_f0f8_store },
  { 0x801afb28, (void *)scene_prim_tag_dispatch },
  { 0x801afd38, (void *)op_hpair_store_16_3e },
  { 0x801afd50, (void *)op_hpair_store_0e_36 },
  { 0x801afed0, (void *)op_gbase_pair_init },
  { 0x801aff20, (void *)op_pair_rec_init },
  { 0x801b0228, (void *)scene_emit_setup },
  { 0x801b0240, (void *)scene_emit_xform },
  { 0x801b0584, (void *)scene_op_tick },
  { 0x801b05d8, (void *)scene_op_step },
  { 0x801b0684, (void *)scene_cursor_set },
  { 0x801b0688, (void *)scene_op_next },
  { 0x801b06a4, (void *)scene_op_flush },
  { 0x801b07d0, (void *)scene_leaf_ret },
  { 0x801b0db8, (void *)scene_node_walk },
  { 0x801b1140, (void *)mat3x3_build },
};


void *fn_lookup(uint32_t addr)
{
  uint32_t lo = 0, hi = (uint32_t)(sizeof(fn_table)/sizeof(fn_table[0]));
  while (lo < hi) {
    uint32_t mid = (lo + hi) >> 1;
    if (fn_table[mid].addr < addr) lo = mid + 1; else hi = mid;
  }
  if (lo < (uint32_t)(sizeof(fn_table)/sizeof(fn_table[0])) && fn_table[lo].addr == addr)
    return fn_table[lo].fn;
  return 0;
}

