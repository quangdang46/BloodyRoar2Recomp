You are working in the br2-recomp clean-room reverse-engineering project (Bloody Roar 2, PSX). Your worktree is /Users/tranquangdang21/.herdr/worktrees/br2-recomp/agent-devin-df on branch agent/devin-df (based on master). Do ALL work inside that worktree.

FIRST: read AGENTS.md (project mission + rules) and psxrecomp/CLAUDE.md (faithful-core constitution). The deliverable is clean readable C in game/*.c. generated/ is a read-only oracle — never hand-edit it. src/clean_table.c and game/fnmap.c are auto-generated — regenerate only via `python3 game/gen_fnmap.py` then `python3 game/gen_clean_table.py` from the repo root; never hand-edit.

TASK: three files still contain `return br2_call_generated(...)` delegate thunks — the last "todo" units. Convert each to a faithful clean CPS-piece port so all three files have zero br2_call_generated call sites:

1. game/gfx_emit_p01.c — 5 delegates at guest addrs 0x8018BC2C, 0x8018BC78, 0x8018BCB4, 0x8018BCD0, 0x8018BCE4. Identify each piece's parent body in generated/SLES_017.22_dispatch.c (br2eu_func_* / br2eu_psx_alias_body_* entries; note multiple block addrs can map to one body) and transcribe from generated/SLES_017.22_full_*.c. The file already contains clean CPS-style bodies (e.g. dbg_marker_mode_set_clear) — match that style.

2. game/gfx_gpu_d01.c — 4 delegates: 0x80190CA4, 0x80190CC4, 0x80190CE4, 0x80191A78.

3. game/w2_e06.c — 4 delegates: 0x8018371C, 0x801837B0, 0x801838B0, 0x801838E8.

THE ESTABLISHED PATTERN — follow game/gfx_emit_p06.c exactly (already merged, runtime-verified): transcribe each piece entry's own basic block(s) op-by-op into clean C over cpu->gpr[]; where a block terminates by jumping into SHARED parent blocks lacking a standalone clean body, use the CPS tail-dispatch `psx_check_interrupts_at(cpu, resume_addr); cpu->pc = resume_addr; return cpu->gpr[2];` so the dispatcher resumes the generated body at that exact block with live guest state. p06's header comment documents the register map and rationale — read it first. For pieces whose parent already has a clean CPS body covering the shared blocks (check game/clean_cps.map and game/*.c), prefer tail-dispatching into that clean coverage path if one exists; otherwise dispatch to the generated block address exactly as p06 does.

RULES:
- Faithful transcription only. No stubs, no `return 0` guesses, no TODO/FIXME. If a specific piece genuinely cannot be expressed, leave it delegated and document why in the file header.
- Keep each file's existing extern/style conventions.
- Update file header comments to describe the ports accurately.
- Regenerate: python3 game/gen_fnmap.py && python3 game/gen_clean_table.py (from worktree root).
- Build: mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build . -j8 (first build in this worktree). Fix compile errors.
- Runtime-verify: `./build/BloodyRoar2_Recompiled --disc /Users/tranquangdang21/Projects/bloody-roar-2/Game.cue --debug-port <free port 19960-19969> --headless`; confirm frames advance via debug `{"cmd":"frame"}`. Kill only your own instance afterward; no zombies.
- Commit on branch agent/devin-df, concise why-focused message. Do NOT push, merge, or touch files outside scope.
- Report: functions converted per file, leftovers + why, build result, runtime evidence, commit hash.
