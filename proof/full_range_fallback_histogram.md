# Full-range clean_fallback_stats histogram + batch ports (agent/devin, :19924)

## Tooling
- `gen_fallback_full` debug cmd added (commit 09f66de5): full-guest-range per-addr
  fallback histogram in psx_game_backend.c + debug_server.c. `clean_fallback_stats`
  remains CD-band-scoped; the new cmd covers [0x80000000, 0x80200000).
- Verified live on :19924 (fresh binary): total=1724, distinct=111 at frame ~2.2k
  during versus-fight boot.

## Batch ported this round (commit 086af00c)
- `0x8018B748` — prim_persp_ot_emit_var_112 (multi-entry stub, t6=40/t7=112/t8=8).
- `0x80135768/DC/804/80C` — regwin_init_{68,dc,sh,0c} leaf ports in recon_80137.c.
- `0x801A0B10/B60` — cd_queue_a_mark / cd_queue_b_mark (single-word stores).
- `0x80126178` guest_start already clean (1 clean hit verified).
- :19924 clean_stats: a_mark=4, b_mark=40 dispatches; regwin fns cold-but-registered;
  8018B748 0 hits so far (stride-112 path not yet exercised in fight).

## Classification of residual hot cluster (gen_fallback_full top-20)
- `0x8018CFDC`/`0x8018D0F4` (+D150/D0CC/D198/D180) — KEEP delegated, §4 deferred-IRQ
  starvation class (orchestrator ruling, cps_parents_batch23.md).
- `0x8019AF7C/B024/B7FC/B88C/B7E0` — cold CD singles, inside devin-ap's CD-band audit scope.
- `0x8019EB00` (680B, 47 continuation cases, 14 jal into CD band) and
  `0x8019E798` (768B, 42 cases, 12 jal into CD band) — **CPS coroutine class**:
  every jal boundary carries psx_check_interrupts_at resume points. Same class as
  CFDC/D0F4. Not atomic-portable; path is clean_cps.map CPS port — CD-band scope
  (devin-ap/ag). Recommend routing there, not blind porting.
- `0x8019EC48`/`0x8019EB40`/`0x8019EC50` — pieces of fn 3206 cluster (EC50 is an
  explicit alias row of EB40); continuation-fragment class, stay generated.
- `0x80199BB8/B10/B74/C78/CCC/D4C/CF0` — small fallthrough fragments inside
  generated bodies (jal-return link addrs of the 0x80199 CPS cluster); ~8-10 hits
  each; belong to parent-fn ports, not standalone.
- `0x8019E858` — continuation piece of fn 3203.

## Verdict
- Atomic-portable remainder is now essentially exhausted in the hot set. Residual
  hot hits = delegate contract (CFDC) + CD-band CPS coroutines (ap/ag scope) +
  generated-only continuation PCs (correct by construction).
- Next lever for generated→0 is the clean_cps.map CPS-port lane on the CD band,
  not more flag-0 leaf ports.
