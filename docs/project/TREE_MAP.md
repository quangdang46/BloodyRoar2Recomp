# Full source / function tree map — br2-recomp

Generated: 2026-11-28T18:27:58+00:00 by `tools/tree_map.py`.

This is the coverage map for the clean-room reconstruction. `game/*.c` is the deliverable clean source; `generated/` is the read-only recompiler oracle/fallback; `src/clean_table.c` is the regenerated guest-address dispatch table.

## Coverage snapshot

| Metric | Value |
|---|---|
| Clean-port units done | 2040 |
| Clean-port units todo | 661 |
| Coverage | 75.53% |
| Load-bearing clean_cps.map rows | 579 |
| game/*.c files | 62 |
| game/*.c functions | 2220 |
| renames.map entries | 1848 |
| fnmap.c entries | 1869 |
| clean_table wrappers | 2370 |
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
| 0x8012xxxx | 1 | w3_e00.c (1) | ptr_table_80122170 1 |
| 0x8013xxxx | 61 | cps_clean.c (61) | cps_801393b8 34; cps_80139a0c 17; cps_80139954 7; cps_80139834 2; cps_80139d98 1 |
| 0x8015xxxx | 12 | game.c (12) | cd_file_read_seq_cps 6; cd_chan_attr_issue_cps 6 |
| 0x8019xxxx | 447 | recon_8019.c (371), cd.c (44), cd_irq_probe.c (32) | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39; cd_result_wait_b_cps 37 |
| 0x801Axxxx | 58 | cd_irq_probe.c (34), recon_8019.c (24) | cpst_801a2560 34; cd_chan_cmd_pump_cps 22; scene_prim_tag_dispatch 1; op_row4_tbl_fetch 1 |

## game/*.c file map

| File | LOC | Fns | Done | Todo | CPS rows | Top remaining clusters |
|---|---|---|---|---|---|---|
| recon_8019.c | 13119 | 30 | 17 | 366 | 395 | cd_response_process_cps 70; cd_mc_state_machine_cps 65; cd_cmd_issue_cps 53; cd_read_step_cb_cps 39 |
| cd_irq_probe.c | 3974 | 9 | 0 | 71 | 66 | cpst_801a2560 34; cpst_80198190 30; cpst_8019d508 1; cpst_8019b308 1 |
| cps_clean.c | 2104 | 10 | 0 | 66 | 61 | cps_801393b8 34; cps_80139a0c 17; cps_80139954 7; cps_80139834 2 |
| cd.c | 9080 | 316 | 314 | 2 | 44 | cd_intc_dispatch 20; cd_chan_slot_set 20; cd_response_pump 1; cd_timer_read_cps 1 |
| game.c | 3061 | 86 | 84 | 12 | 12 | cd_file_read_seq_cps 6; cd_chan_attr_issue_cps 6 |
| w3_e07.c | 742 | 12 | 0 | 12 | 0 |  |
| w2_e05.c | 781 | 11 | 0 | 11 | 0 |  |
| w3_e00.c | 124 | 10 | 0 | 10 | 1 | ptr_table_80122170 1 |
| gfx_emit_p05.c | 1497 | 10 | 0 | 10 | 0 |  |
| w2_e07.c | 2190 | 10 | 0 | 10 | 0 |  |
| gfx_emit_p07.c | 105 | 9 | 0 | 9 | 0 |  |
| w2_e00.c | 1047 | 8 | 0 | 8 | 0 |  |
| w2_e02.c | 2698 | 8 | 0 | 8 | 0 |  |
| w2_e09.c | 593 | 8 | 0 | 8 | 0 |  |
| w4_e00.c | 595 | 7 | 0 | 7 | 0 |  |
| gfx_emit_p01.c | 214 | 9 | 4 | 5 | 0 |  |
| w3_e08.c | 342 | 5 | 0 | 5 | 0 |  |
| w5_e00.c | 341 | 5 | 0 | 5 | 0 |  |
| gfx_gpu_d01.c | 35 | 4 | 0 | 4 | 0 |  |
| w2_e06.c | 64 | 4 | 0 | 4 | 0 |  |
| w3_e01.c | 2479 | 4 | 0 | 4 | 0 |  |
| w5_e01.c | 491 | 4 | 0 | 4 | 0 |  |
| w3_e02.c | 376 | 3 | 0 | 3 | 0 |  |
| w4_e02.c | 127 | 3 | 0 | 3 | 0 |  |
| w2_e04.c | 1079 | 2 | 0 | 2 | 0 |  |
| w3_e03.c | 384 | 2 | 0 | 2 | 0 |  |
| w3_e04.c | 128 | 2 | 0 | 2 | 0 |  |
| w4_e01.c | 291 | 2 | 0 | 2 | 0 |  |
| gfx_emit_p06.c | 242 | 10 | 9 | 1 | 0 |  |
| recon_8013.c | 4532 | 10 | 9 | 1 | 0 |  |
| recon_80137.c | 56 | 1 | 0 | 1 | 0 |  |
| recon_80138.c | 1243 | 7 | 6 | 1 | 0 |  |
| w2_e03.c | 430 | 1 | 0 | 1 | 0 |  |
| w2_e08.c | 210 | 1 | 0 | 1 | 0 |  |
| action.c | 1041 | 25 | 25 | 0 | 0 |  |
| action_table.c | 61 | 4 | 4 | 0 | 0 |  |
| ani.c | 272 | 10 | 10 | 0 | 0 |  |
| battle.c | 19447 | 280 | 280 | 0 | 0 |  |
| bind.c | 2720 | 72 | 72 | 0 | 0 |  |
| desc_leaf.c | 358 | 16 | 16 | 0 | 0 |  |
| ev.c | 2952 | 35 | 35 | 0 | 0 |  |
| fight.c | 365 | 13 | 13 | 0 | 0 |  |
| fx_record_update.c | 434 | 2 | 2 | 0 | 0 |  |
| gfx.c | 12233 | 256 | 256 | 0 | 0 |  |
| gfx_emit_p00.c | 866 | 11 | 11 | 0 | 0 |  |
| gfx_emit_p02.c | 116 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p03.c | 333 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p04.c | 163 | 12 | 12 | 0 | 0 |  |
| gfx_emit_p08.c | 106 | 9 | 9 | 0 | 0 |  |
| gfx_emit_p09.c | 346 | 6 | 6 | 0 | 0 |  |
| gfx_gpu_d02.c | 376 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d03.c | 395 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d06.c | 463 | 4 | 4 | 0 | 0 |  |
| gfx_gpu_d07.c | 49 | 2 | 2 | 0 | 0 |  |
| menu.c | 18429 | 311 | 311 | 0 | 0 |  |
| recon_8015.c | 7542 | 35 | 35 | 0 | 0 |  |
| recon_8016.c | 763 | 2 | 2 | 0 | 0 |  |
| recon_8017b.c | 458 | 3 | 3 | 0 | 0 |  |
| resolve.c | 3459 | 41 | 41 | 0 | 0 |  |
| save.c | 11624 | 355 | 355 | 0 | 0 |  |
| task_packet_transform.c | 675 | 7 | 7 | 0 | 0 |  |
| vm.c | 1888 | 60 | 60 | 0 | 0 |  |

## Top remaining CPS clusters

| Rows | Symbol | File | Addr span |
|---|---|---|---|
| 70 | cd_response_process_cps | recon_8019.c | 0x80196370-0x801968B8 |
| 65 | cd_mc_state_machine_cps | recon_8019.c | 0x80199440-0x80199AA4 |
| 53 | cd_cmd_issue_cps | recon_8019.c | 0x80196E14-0x801971F8 |
| 39 | cd_read_step_cb_cps | recon_8019.c | 0x801985C4-0x80198824 |
| 37 | cd_result_wait_b_cps | recon_8019.c | 0x80196B4C-0x80196DE4 |
| 34 | cps_801393b8 | cps_clean.c | 0x801393B8-0x80139830 |
| 34 | cpst_801a2560 | cd_irq_probe.c | 0x801A2560-0x801A27C0 |
| 33 | cd_result_wait_a_cps | recon_8019.c | 0x801968CC-0x80196B1C |
| 30 | cpst_80198190 | cd_irq_probe.c | 0x80198190-0x80198404 |
| 29 | cd_init_session | recon_8019.c | 0x80198AF0-0x80198C7C |
| 25 | cd_read_setup_cps | recon_8019.c | 0x80198C90-0x80198E08 |
| 22 | cd_chan_cmd_pump_cps | recon_8019.c | 0x801A0660-0x801A0780 |
| 20 | cd_chan_slot_set | cd.c | 0x8019AABC-0x8019ABE4 |
| 20 | cd_intc_dispatch | cd.c | 0x8019A8EC-0x8019AA9C |
| 18 | cd_read_poll_cps | recon_8019.c | 0x80198E2C-0x80198F10 |
| 17 | cps_80139a0c | cps_clean.c | 0x80139A0C-0x80139D68 |
| 7 | cps_80139954 | cps_clean.c | 0x80139954-0x80139A08 |
| 6 | cd_chan_attr_issue_cps | game.c | 0x8015607C-0x801560E8 |
| 6 | cd_file_read_seq_cps | game.c | 0x801565EC-0x80156638 |
| 2 | cps_80139834 | cps_clean.c | 0x80139834-0x80139874 |
| 1 | cd_irq_init_seq | cd.c | 0x8019A87C-0x8019A87C |
| 1 | cd_mode_apply_seq_cps | recon_8019.c | 0x8019E330-0x8019E330 |
| 1 | cd_response_pump | cd.c | 0x801979F8-0x801979F8 |
| 1 | cd_seek_complete_poll_cps | recon_8019.c | 0x8019D500-0x8019D500 |
| 1 | cd_timer_read_cps | cd.c | 0x8019A460-0x8019A460 |
| 1 | cps_80139d98 | cps_clean.c | 0x80139D98-0x80139D98 |
| 1 | cpst_8019b308 | cd_irq_probe.c | 0x8019B310-0x8019B310 |
| 1 | cpst_8019d508 | cd_irq_probe.c | 0x8019D508-0x8019D508 |
| 1 | op_row4_tbl_fetch | recon_8019.c | 0x801AEB40-0x801AEB40 |
| 1 | ptr_table_80122170 | w3_e00.c | 0x80122170-0x80122170 |
| 1 | scene_prim_tag_dispatch | recon_8019.c | 0x801AFB24-0x801AFB24 |
| 1 | vsync_wait_n_cps | cd.c | 0x8019A5D8-0x8019A5D8 |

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
