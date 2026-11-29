You are working in the br2-recomp clean-room reverse-engineering project (Bloody Roar 2, PSX). Your worktree is /Users/tranquangdang21/.herdr/worktrees/br2-recomp/agent-devin-de on branch agent/devin-de (based on master). Do ALL work inside that worktree.

FIRST: read AGENTS.md (project mission + rules) and psxrecomp/CLAUDE.md (faithful-core constitution). The deliverable is clean readable C in game/*.c. generated/ is a read-only oracle — never hand-edit it. src/clean_table.c and game/fnmap.c are auto-generated — regenerate only via `python3 game/gen_fnmap.py` then `python3 game/gen_clean_table.py` from the repo root; never hand-edit.

TASK: game/gfx_emit_p07.c contains 9 functions that are still `return br2_call_generated(...)` delegate thunks — the last "todo" units in that file. Convert each to a faithful clean CPS-piece port so the file has zero br2_call_generated call sites.

The addresses and their generated bodies:
- 0x8018E86C, 0x8018E8CC, 0x8018E8D0, 0x8018E904, 0x8018E910, 0x8018EBC0, 0x8018EBD4 -> br2eu_psx_alias_body_8018E590 (printf_core coroutine, guest 0x8018E590)
- 0x8018EF6C -> br2eu_func_8018EF6C (sprintf engine core, 121 blocks)
- 0x8018F220 -> br2eu_psx_alias_body_8018EF6C (mid-piece alias entry)

THE ESTABLISHED PATTERN — follow game/gfx_emit_p06.c exactly (same printf_core family, already merged and runtime-verified): each piece entry's own basic block(s) are transcribed op-by-op from the generated body into clean C operating on cpu->gpr[]; where the block terminates by jumping into SHARED parent blocks that have no standalone clean body, express the terminator as `psx_check_interrupts_at(cpu, resume_addr); cpu->pc = resume_addr; return cpu->gpr[2];` (see printf_tail_dispatch in p06). The dispatcher then resumes the generated alias body at exactly that block, preserving guest register state — observably identical to the generated goto. Read p06's header comment and bodies carefully before writing.

For the sprintf entries (0x8018EF6C / 0x8018F220): note game/battle.c has a synchronous clean `sprintf_core` used by game code, but that is NOT the CPS body these piece entries need — check whether shared sprintf blocks have clean-CPS coverage (search game/*.c and game/clean_cps.map for 8018EF/8018F0/8018F1/8018F2 addresses). If shared blocks lack clean coverage, use the same psx_check_interrupts_at + cpu->pc tail-dispatch into the generated body. If a piece entry turns out to be a lone prologue/epilogue block that can be expressed without dispatch, port it directly.

RULES:
- Faithful transcription only. No stubs, no `return 0` guesses, no TODO/FIXME. If a piece genuinely cannot be expressed (e.g. needs unreproducible live frame state with no dispatch path), leave that ONE function delegated and document why in the file header — everything else must be converted.
- Keep the same extern declarations/style as p06/p07 (guest_at, br2_ld32/st32, clean_cpu_state, psx_check_interrupts_at).
- Update the file header comment to describe the new ports accurately.
- Regenerate: python3 game/gen_fnmap.py && python3 game/gen_clean_table.py (from worktree root). Confirm src/clean_table.c picks up the new wrappers and no longer routes these addrs to generated-only.
- Build: mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build . -j8 (first build in this worktree; subsequent are incremental). Fix any compile errors.
- Runtime-verify: run `./build/BloodyRoar2_Recompiled --disc /Users/tranquangdang21/Projects/bloody-roar-2/Game.cue --debug-port <pick a free port 19950-19959> --headless` briefly and confirm it boots/advances frames (debug server JSON `{"cmd":"frame"}` over nc, or the tools/ scripts). Check `ps aux | grep BloodyRoar` first and kill only YOUR instance when done. Do not leave zombies.
- Commit your work on branch agent/devin-de with a concise message focused on why. Do NOT push, do NOT merge to master, do NOT touch other files outside your scope.
- When done, report: functions converted, any left delegated + why, build result, runtime evidence (frames advanced / port used), commit hash.
