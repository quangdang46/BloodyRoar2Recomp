# Bail-discipline audit — clean-C loops (agent/devin-fb-clean)

Date: 2026-11-29. Branch: `agent/devin-fb-clean`.

## Contract

`g_psx_call_bail` (runtime/src/traps.c) marks a wild-flow bail unwind in
flight. While set, every `call_guest`/`call_guest4`/`br2_call_clean`/
`br2_call_generated` drops the dispatch and returns the stale `$v0`
(clean_bridge.c). Clean-C code that keeps looping on guest-call results
or guest-memory counters can therefore spin forever — the unwind never
reaches the outermost dispatch boundary. The faithful equivalent is the
`if (g_psx_call_bail) return;` the generated bodies emit at every call
boundary; clean ports must check `br2_bail_pending()`
(src/clean_bridge.c:407) at the same granularity.

## Method

Scanned `game/*.c` for `for(;;)` / `while(1)` / `while(true)` loops
containing `call_guest*`, `br2_call_clean`, `br2_call_generated`, or
`SCN_CALL` within the loop body, then classified each:

- **Unbounded on guest state** → needs `br2_bail_pending()` early-out.
- **Counter/NUL bounded** → terminates regardless of dropped calls;
  safe without a check (the generated body would also run its straight-
  line loop to completion between dispatch boundaries).

## Fixes (commit 0538de6e)

| Site | Loop | Hazard |
|---|---|---|
| `game/cd.c` `cd_cmd_queue_service` (~11648) | `do..while` drain, exit on guest counters `0x801be7d4 >= 0x801be7c0` | counters freeze while `call_guest(0x801a1e84)` drops → infinite |
| `game/resolve.c` `ev_stream_dispatch` (~3273) | `for(;;)` op-handler walk, exit on `npc_g == 0` | `call_guest4` returns stale v0 → `npc_g` never 0 → infinite |
| `game/fight.c` `node_list_walk_core` (~213) | `for(;;)` linked-list walk | same stale-v0 class; also delays unwind by list length |

Each fix adds `if (br2_bail_pending()) return;` at the loop head —
the same early-out the generated per-jalr bail check performs.

Plus the earlier `game/gfx.c` `scene_node_walk` opcode>=17 self-loop
check (fdcf414b).

## Verified bounded — no change needed

- `game/cd.c:1847` retry `do..while` — `retries` 3→-1 unconditional.
- `game/cd.c:11673` `cd_cmd_queue_drain` — head cell `0x801be7c0`
  increments unconditionally each pass.
- `game/cd.c:1925` busy-wait — `cnt` bounded by `0x3c0000` timeout.
- `game/cd.c:5311` `cd_strcmp` — NUL-terminated, no guest calls.
- `game/save.c:10678/10816/10859/10935` dev_byte_xfer family — every
  loop decrements a guest cell unconditionally per pass.
- `game/menu.c:4826` stepper delay — timer wraps 1..c deterministically,
  no guest calls inside.
- `game/battle.c:14953` do-while — `t7` increments, `return` at >1.
- `game/battle.c:18708/18712` path tokenizer — NUL/backslash bounded,
  ≤8 tokens.
- `game/cd.c:1406/1879` — comments only; bodies delegate to generated
  MIPS (`cd_result_wait_a` → `call_guest4(0x801968cc)`), which has its
  own per-block bail checks.

## Runtime evidence

Post-fix build (RelWithDebInfo, EU disc, headless :4420) reproduces the
f3117/attract bail signature byte-identically
(`call_bail`: `bail_first=1 @frame 3117, last_fn=0x80192634,
wild_pc=0xBFC06694, flattened=1`) — confirming these loops were not the
root cause (the unified flatten-stale-gpr[] model is; see peer thread
th_01a2278a489e716ea99bf4cb1508f2d8) but are required hygiene: any of
the three fixed loops can wedge a bail unwind independently.
