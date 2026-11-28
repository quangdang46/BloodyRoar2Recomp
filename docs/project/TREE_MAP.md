# Full source / function tree map — br2-recomp

Generated: 2026-11-28T16:26:03+00:00 by `tools/tree_map.py`.

This is the coverage map for the clean-room reconstruction. `game/*.c` is the deliverable clean source; `generated/` is the read-only recompiler oracle/fallback; `src/clean_table.c` is the regenerated guest-address dispatch table.

## Coverage snapshot

| Metric | Value |
|---|---|
| Clean-port units done | 2028 |
| Clean-port units todo | 2006 |
| Coverage | 50.27% |
| Load-bearing clean_cps.map rows | 879 |
| game/*.c files | 66 |
| game/*.c functions | 3508 |
| renames.map entries | 1822 |
| fnmap.c entries | 1843 |
| clean_table wrappers | 2609 |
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
| 0x8013xxxx | 146 | cps_clean.c (61), fx_record_update.c (26), task_packet_transform.c (25), w3_e01.c (25), recon_80138.c (6) | cps_801393b8 34; fx_record_update 26; task_packet_transform 25; battle_intro_fsm_alias 23; cps_80139a0c 17 |
| 0x8014xxxx | 1 | w3_e01.c (1) | ev24_fx_spawn_alias 1 |
| 0x8015xxxx | 16 | game.c (12), w3_e02.c (2), w3_e04.c (1), w3_e03.c (1) | cd_file_read_seq_cps 6; cd_chan_attr_issue_cps 6; ko_count_announce_alt_1014 1; ko_count_announce_cps 1; post_battle_dispatch_sel 1 |
| 0x8016xxxx | 14 | w3_e07.c (11), w3_e08.c (2), recon_8016.c (1) | battle_slot_draw 1; memcard_op_fmt_save 1; memcard_op_fmt_format 1; memcard_op_fmt_check 1; memcard_stat_pct_call 1 |
| 0x8017xxxx | 2 | desc_leaf.c (2) | desc_ret_a2p6_c 2 |
| 0x8018xxxx | 35 | gfx_emit_p00.c (14), gfx.c (12), gfx_emit_p09.c (9) | prim_xform3_task_run_b 14; prim_xform3_task_run 12; mdec_parambuf_commit 7; vram_span_set 2 |
| 0x8019xxxx | 506 | recon_8019.c (424), cd.c (80), cd_irq_probe.c (2) | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39; cd_result_wait_b_cps 37 |
| 0x801Axxxx | 149 | recon_8019.c (149) | op_verts_a618 24; scene_prim_tag_dispatch 24; cd_chan_cmd_pump_cps 22; op_verts_a7e8 21; prim_emit_xform_a 21 |

## game/*.c file map

| File | LOC | Fns | Done | Todo | CPS rows | Top remaining clusters |
|---|---|---|---|---|---|---|
| recon_8019.c | 13081 | 27 | 14 | 417 | 573 | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39 |
| cps_clean.c | 65418 | 747 | 0 | 803 | 61 | cps_801393b8 34; cps_80139a0c 17; cps_80139954 7; cps_80139834 2 |
| cd_irq_probe.c | 154835 | 563 | 0 | 563 | 2 | cpst_8019d508 1; cpst_8019b308 1 |
| cd.c | 9101 | 317 | 315 | 28 | 80 | cd_intc_dispatch 20; cd_chan_slot_set 20; cd_timer_read_cps 19; cd_response_pump 12 |
| w3_e01.c | 2522 | 3 | 0 | 26 | 26 | battle_intro_fsm_alias 23; impact_fx_type_alias 2; ev24_fx_spawn_alias 1 |
| fx_record_update.c | 380 | 1 | 1 | 0 | 26 | fx_record_update 26 |
| task_packet_transform.c | 635 | 6 | 6 | 0 | 25 | task_packet_transform 25 |
| game.c | 3061 | 86 | 84 | 12 | 12 | cd_file_read_seq_cps 6; cd_chan_attr_issue_cps 6 |
| w3_e07.c | 708 | 11 | 0 | 11 | 11 | memcard_op_fmt_save 1; memcard_op_fmt_format 1; memcard_op_fmt_check 1; memcard_stat_pct_call 1 |
| w3_e00.c | 124 | 10 | 0 | 10 | 10 | ptr_table_80122170 1; main_state_byte_gate 1; display_mode_w320_hf0 1; display_mode_w320_h1e0 1 |
| gfx_emit_p00.c | 835 | 10 | 10 | 0 | 14 | prim_xform3_task_run_b 14 |
| gfx.c | 12136 | 244 | 244 | 0 | 12 | prim_xform3_task_run 12 |
| recon_80138.c | 1243 | 7 | 6 | 6 | 6 | popup_field_update_cps 6 |
| w2_e05.c | 781 | 11 | 0 | 11 | 0 |  |
| gfx_emit_p05.c | 1497 | 10 | 0 | 10 | 0 |  |
| w2_e07.c | 2190 | 10 | 0 | 10 | 0 |  |
| gfx_emit_p07.c | 105 | 9 | 0 | 9 | 0 |  |
| gfx_emit_p09.c | 312 | 5 | 5 | 0 | 9 | mdec_parambuf_commit 7; vram_span_set 2 |
| w2_e00.c | 1047 | 8 | 0 | 8 | 0 |  |
| w2_e02.c | 2698 | 8 | 0 | 8 | 0 |  |
| w2_e09.c | 593 | 8 | 0 | 8 | 0 |  |
| w4_e00.c | 595 | 7 | 0 | 7 | 0 |  |
| recon_80137.c | 59 | 1 | 0 | 3 | 3 | battle_intro_fsm_tail_cps 3 |
| w2_e06.c | 76 | 6 | 0 | 6 | 0 |  |
| w3_e04.c | 212 | 5 | 0 | 5 | 1 | post_battle_dispatch_sel 1 |
| w3_e08.c | 326 | 4 | 0 | 4 | 2 | mc_op_result_poll_alt 1; mc_file_cmd_stable_poll_alt 1 |
| gfx_emit_p01.c | 214 | 9 | 4 | 5 | 0 |  |
| w3_e02.c | 376 | 3 | 0 | 3 | 2 | ko_count_announce_alt_1014 1; ko_count_announce_cps 1 |
| w5_e00.c | 341 | 5 | 0 | 5 | 0 |  |
| w5_e01.c | 921 | 5 | 0 | 5 | 0 |  |
| gfx_gpu_d01.c | 35 | 4 | 0 | 4 | 0 |  |
| w3_e03.c | 711 | 2 | 0 | 2 | 1 | confirm_bookkeeping_cps 1 |
| w4_e02.c | 127 | 3 | 0 | 3 | 0 |  |
| desc_leaf.c | 405 | 17 | 17 | 0 | 2 | desc_ret_a2p6_c 2 |
| w2_e04.c | 1079 | 2 | 0 | 2 | 0 |  |
| w3_e05.c | 193 | 2 | 0 | 2 | 0 |  |
| w3_e06.c | 1786 | 2 | 0 | 2 | 0 |  |
| w4_e01.c | 291 | 2 | 0 | 2 | 0 |  |
| gfx_emit_p06.c | 242 | 10 | 9 | 1 | 0 |  |
| recon_8013.c | 4532 | 10 | 9 | 1 | 0 |  |
| recon_8016.c | 751 | 1 | 1 | 0 | 1 | battle_slot_draw 1 |
| w2_e01.c | 2873 | 1 | 0 | 1 | 0 |  |
| w2_e03.c | 430 | 1 | 0 | 1 | 0 |  |
| w2_e08.c | 210 | 1 | 0 | 1 | 0 |  |
| w3_e09.c | 241 | 1 | 0 | 1 | 0 |  |
| action.c | 1041 | 25 | 25 | 0 | 0 |  |
| action_table.c | 99 | 11 | 11 | 0 | 0 |  |
| ani.c | 348 | 19 | 19 | 0 | 0 |  |
| battle.c | 19448 | 280 | 280 | 0 | 0 |  |
| bind.c | 2737 | 74 | 74 | 0 | 0 |  |
| ev.c | 2992 | 36 | 36 | 0 | 0 |  |
| fight.c | 365 | 13 | 13 | 0 | 0 |  |
| gfx_emit_p02.c | 116 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p03.c | 333 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p04.c | 163 | 12 | 12 | 0 | 0 |  |
| gfx_emit_p08.c | 106 | 9 | 9 | 0 | 0 |  |
| gfx_gpu_d02.c | 376 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d03.c | 395 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d06.c | 463 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d07.c | 71 | 4 | 4 | 0 | 0 |  |
| menu.c | 18429 | 311 | 311 | 0 | 0 |  |
| recon_8015.c | 7542 | 35 | 35 | 0 | 0 |  |
| recon_8017b.c | 458 | 3 | 3 | 0 | 0 |  |
| resolve.c | 3459 | 41 | 41 | 0 | 0 |  |
| save.c | 11401 | 338 | 338 | 0 | 0 |  |
| vm.c | 2152 | 62 | 62 | 0 | 0 |  |

## Top remaining CPS clusters

| Rows | Symbol | File | Addr span |
|---|---|---|---|
| 70 | cd_response_process_cps | recon_8019.c | 0x80196370-0x801968B8 |
| 65 | cd_mc_state_machine_cps | recon_8019.c | 0x80199440-0x80199AA4 |
| 53 | cd_cmd_issue_cps | recon_8019.c | 0x80196E14-0x801971F8 |
| 39 | cd_read_step_cb_cps | recon_8019.c | 0x801985C4-0x80198824 |
| 37 | cd_result_wait_b_cps | recon_8019.c | 0x80196B4C-0x80196DE4 |
| 34 | cps_801393b8 | cps_clean.c | 0x801393B8-0x80139830 |
| 33 | cd_result_wait_a_cps | recon_8019.c | 0x801968CC-0x80196B1C |
| 29 | cd_init_session | recon_8019.c | 0x80198AF0-0x80198C7C |
| 26 | fx_record_update | fx_record_update.c | 0x8013AE1C-0x8013B074 |
| 25 | cd_read_setup_cps | recon_8019.c | 0x80198C90-0x80198E08 |
| 25 | task_packet_transform | task_packet_transform.c | 0x8013DBD8-0x8013E0C0 |
| 24 | op_verts_a618 | recon_8019.c | 0x801AA618-0x801AA7D0 |
| 24 | scene_prim_tag_dispatch | recon_8019.c | 0x801AFB28-0x801AFD1C |
| 23 | battle_intro_fsm_alias | w3_e01.c | 0x8013738C-0x80137514 |
| 22 | cd_chan_cmd_pump_cps | recon_8019.c | 0x801A0660-0x801A0780 |
| 21 | op_verts_a7e8 | recon_8019.c | 0x801AA7E8-0x801AA94C |
| 21 | prim_emit_xform_a | recon_8019.c | 0x801A8EE0-0x801A91CC |
| 21 | prim_emit_xform_b | recon_8019.c | 0x801A91E0-0x801A9528 |
| 20 | cd_chan_slot_set | cd.c | 0x8019AABC-0x8019ABE4 |
| 20 | cd_intc_dispatch | cd.c | 0x8019A8EC-0x8019AA9C |
| 19 | cd_timer_read_cps | cd.c | 0x8019A460-0x8019A5C4 |
| 18 | cd_read_poll_cps | recon_8019.c | 0x80198E2C-0x80198F10 |
| 17 | cps_80139a0c | cps_clean.c | 0x80139A0C-0x80139D68 |
| 17 | gpu_prim_pkt_emit_cps | recon_8019.c | 0x80192714-0x80192928 |
| 16 | op_verts_a558 | recon_8019.c | 0x801AA558-0x801AA95C |
| 15 | gpu_texprim_pkt_emit_cps | recon_8019.c | 0x80191FC8-0x801921A4 |
| 14 | prim_xform3_task_run_b | gfx_emit_p00.c | 0x801870A4-0x801871B4 |
| 12 | cd_response_pump | cd.c | 0x801979F8-0x80197AA4 |
| 12 | cd_seek_complete_poll_cps | recon_8019.c | 0x8019D500-0x8019D590 |
| 12 | prim_xform3_task_run | gfx.c | 0x8018B100-0x8018B200 |
| 11 | cd_mode_apply_seq_cps | recon_8019.c | 0x8019E330-0x8019E38C |
| 9 | vsync_wait_n_cps | cd.c | 0x8019A5D8-0x8019A660 |
| 7 | cps_80139954 | cps_clean.c | 0x80139954-0x80139A08 |
| 7 | mdec_parambuf_commit | gfx_emit_p09.c | 0x8018F910-0x8018F994 |
| 6 | cd_chan_attr_issue_cps | game.c | 0x8015607C-0x801560E8 |
| 6 | cd_file_read_seq_cps | game.c | 0x801565EC-0x80156638 |
| 6 | popup_field_update_cps | recon_80138.c | 0x8013AB40-0x8013AB7C |
| 3 | battle_intro_fsm_tail_cps | recon_80137.c | 0x80137528-0x80137548 |
| 2 | cps_80139834 | cps_clean.c | 0x80139834-0x80139874 |
| 2 | desc_ret_a2p6_c | desc_leaf.c | 0x8017CAD0-0x8017CAD8 |
| 2 | impact_fx_type_alias | w3_e01.c | 0x80139664-0x80139DE8 |
| 2 | vram_span_set | gfx_emit_p09.c | 0x8018FEE0-0x8018FEF4 |
| 1 | battle_slot_draw | recon_8016.c | 0x80166A60-0x80166A60 |
| 1 | confirm_bookkeeping_cps | w3_e03.c | 0x80151300-0x80151300 |
| 1 | cps_80139d98 | cps_clean.c | 0x80139D98-0x80139D98 |
| 1 | cpst_8019b308 | cd_irq_probe.c | 0x8019B310-0x8019B310 |
| 1 | cpst_8019d508 | cd_irq_probe.c | 0x8019D508-0x8019D508 |
| 1 | display_mode_w320_h1e0 | w3_e00.c | 0x80127108-0x80127108 |
| 1 | display_mode_w320_hf0 | w3_e00.c | 0x80127100-0x80127100 |
| 1 | display_mode_w384_h1e0 | w3_e00.c | 0x80127118-0x80127118 |
| 1 | display_mode_w384_hf0 | w3_e00.c | 0x80127110-0x80127110 |
| 1 | display_mode_w512_h1e0 | w3_e00.c | 0x80127128-0x80127128 |
| 1 | display_mode_w512_hf0 | w3_e00.c | 0x80127120-0x80127120 |
| 1 | display_mode_w640_h1e0 | w3_e00.c | 0x80127148-0x80127148 |
| 1 | display_mode_w640_hf0 | w3_e00.c | 0x80127130-0x80127130 |
| 1 | ev24_fx_spawn_alias | w3_e01.c | 0x80142954-0x80142954 |
| 1 | ko_count_announce_alt_1014 | w3_e02.c | 0x80151014-0x80151014 |
| 1 | ko_count_announce_cps | w3_e02.c | 0x80151074-0x80151074 |
| 1 | main_state_byte_gate | w3_e00.c | 0x80126344-0x80126344 |
| 1 | mc_file_cmd_stable_poll_alt | w3_e08.c | 0x80168624-0x80168624 |
| 1 | mc_op_result_poll_alt | w3_e08.c | 0x80168494-0x80168494 |
| 1 | memcard_flow_arm_flag | w3_e07.c | 0x80160298-0x80160298 |
| 1 | memcard_flow_poll_node | w3_e07.c | 0x80160514-0x80160514 |
| 1 | memcard_flow_state_dispatch | w3_e07.c | 0x80160410-0x80160410 |
| 1 | memcard_flow_triage | w3_e07.c | 0x80160220-0x80160220 |
| 1 | memcard_op_fmt_check | w3_e07.c | 0x80160040-0x80160040 |
| 1 | memcard_op_fmt_format | w3_e07.c | 0x80160024-0x80160024 |
| 1 | memcard_op_fmt_save | w3_e07.c | 0x80160008-0x80160008 |
| 1 | memcard_stat_pct_call | w3_e07.c | 0x80160184-0x80160184 |
| 1 | mode_name_case_practice | w3_e07.c | 0x80163780-0x80163780 |
| 1 | mode_name_case_vs | w3_e07.c | 0x80163744-0x80163744 |
| 1 | mode_name_case_watch | w3_e07.c | 0x80163758-0x80163758 |
| 1 | post_battle_dispatch_sel | w3_e04.c | 0x80155708-0x80155708 |
| 1 | ptr_table_80122170 | w3_e00.c | 0x80122170-0x80122170 |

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
