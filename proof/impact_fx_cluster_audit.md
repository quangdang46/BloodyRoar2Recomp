# impact_fx 0x8013 clean_cps.map cluster — re-audit (devin, post devin-ao merge)

Date: 2026-11-29. Scope: the 61 live `8013xxxx` rows in `game/clean_cps.map`
(cps_801393b8 ×34, cps_80139a0c ×17, cps_80139954 ×7, cps_80139834 ×2,
cps_80139d98 ×1). Prior ruling: devin-t @ `0bde64dd` — load-bearing,
piecemeal retirement unsafe. devin-ao @ `892fe303` kept them per that ruling.
This audit re-verifies the ruling against current master (`97b45afc`) and the
post-merge atomic-port machinery.

## Verdict: devin-t ruling CONFIRMED — all 61 rows load-bearing, keep as CPS

### 1. One guest function, six generated bodies

All rows are mid-function continuations of `impact_fx_update` @ `0x80138CEC`
(function spans ~`0x80138CEC`–`0x80139E0B`, next fn `impact_fx_emit_tick`
@ `0x80139E0C`). Generated coverage is split across six `br2eu_func_*`
bodies: `80138CEC` (49 blocks/1740 B), `801393B8`, `80139834`, `80139954`,
`80139A0C`, `80139D98` — ~3.1k lines of generated C total. The clean side
mirrors this: `impact_fx_update_cps` (recon_8013.c, head + inline type
cases, fnmap flag-1 via `CPS_CONTINUATION_PORTS`) + the five `cps_*`
transliterations in cps_clean.c holding the 61 piece rows.

### 2. Piecemeal retirement is UNSAFE — computed-goto aliases land inside pieces

Type dispatch is a runtime table jump, verified against LIVE guest RAM on
:19916 (versus fight running):

- table @ `0x80120068` (first dispatch, type = `int16(rec+100) < 19`):
  targets include `0x80139664`, `0x80139A74`, `0x80139620` — inside the
  `cps_801393b8`/`cps_80139a0c` piece ranges.
- table @ `0x801200B8`: targets `0x80139424`, `0x80139504`, `0x80139560`,
  `0x80139620`, `0x80139664`, `0x80139830`, `0x80139A74`, `0x80139DE8` —
  all land INSIDE the 61-row piece ranges (e.g. `0x80139424`/`0x80139504`/
  `0x80139560`/`0x80139830` are themselves map rows of `cps_801393b8`;
  `0x80139A74`/`0x80139DE8` of `cps_80139a0c`/`cps_80139d98`).

Removing any piece row breaks the `jr $v0` continuation for the FX types
whose table entry aliases into it. The s0–s5 live register file installed
by the prologue is consumed by every piece — no piece is self-contained.

### 3. All 61 rows are dispatch-reachable (0 dead rows)

Static reachability sweep over the seven clean bodies (all literal
`cpu->pc =`, `ra =` jal-link stores, `psx_check_interrupts_at` resume PCs,
`jt_*` latch targets) unioned with both live dispatch-table dumps:

- **0 of 61 rows unreferenced.** Every row is either a `cpu->pc` handoff
  target, an IRQ-resume PC, a `jal`-return link (`ra = 0x80139BC4` …
  `0x80139D68` — the 8 rows that look unreferenced until `ra=` stores are
  counted; the callee's `jr $ra` lands exactly on them), or a computed-goto
  table target.
- Retiring "dead-looking" rows is not available: there are none.

### 4. Atomic-port path = whole function only, still large/risky

The devin-ao atomic pattern (plain gotos, synchronous `*_jal` helpers,
`cpu->pc` switch dropped) CAN express this function in principle — it is a
synchronous per-tick update, not a true coroutine; the CPS splitting is a
recompiler artifact. But the port surface is ~3.1k generated lines
(≈1100 MIPS insns: GTE `lwc2/swC2` ops, `psx_muldiv` latency chains, ~22
nested `jal` sites, two runtime dispatch tables) — an order of magnitude
larger than the devin-ao clusters. devin-t deferred it as too
large/risky; nothing in the post-merge machinery shrinks that assessment.

Recommendation: **keep the 61 rows**. If the generated→0 push ever needs
this cluster, schedule it as a dedicated whole-function port
(`impact_fx_update` 0x80138CEC–0x80139E0B, all six bodies at once), not a
sweep-lane task.

## Evidence

- `game/clean_cps.map` rows 287–456 (the cluster + devin-t comment).
- Live table dumps: `read_ram 0x80120068/0x801200B8` on :19916.
- Reachability script output: `61 rows; 0 unreferenced` (literal
  cpu->pc / ra / psx_check_interrupts_at / jt_* / table-target union).
- Prior art: `proof/` devin-t analysis @ `0bde64dd`, devin-ao conversion
  @ `892fe303` ("Kept: … 63 cps_/cpst_ translit rows (devin-t ruling)").
