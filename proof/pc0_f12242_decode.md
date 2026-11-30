# PC=0 corpse decode — :4582 @ frame 12242 (commit c1989f07)

Instance :4582 (binary c1989f07 = 4c34d24f cb fix + 572038ef snap fix +
6ebb3759 irq-poll fix + c1989f07 sprite_record_tick arg fix) died
"top-level dispatch returned PC=0" at arcade-fight entry, frame 12242.

## wild_tcb_ring (2 entries, same frame)

- seq0 addr=0x8015B820 site=2 — interior of `menu_stepper_row_dispatch`
  (0x8015B190..0x8015B9A0) — a CPS piece / non-entry dispatch target
- seq1 addr=0x80126178 site=2 — `guest_start` / exe _start entry
- both: pcb=0x8FD0 tcb=0x8FE0 slot_resume=epc=0x8019A648
  slot_ra=0xBFC06694 (kernel CallCtx return) live_gpr31(ra)=0
  live_gpr4=0x8D98 live_gpr10=0xBFC0574C sp implied kernel-side

## epc/slot_resume = 0x8019A648

Inside `vsync_wait_n` (0x8019A5D8..0x8019A670), adjacent
`bios_kobj_tramp`/`cd_dispatch_tblc` — the CD/vsync wait path.

## gp_call_ring tail (frame 12242)

Death-frame activity is ALL CD/dev-command code, repeating:
dev_cmd_round_dispatch(0x801A1E84), dev_cmd_byte_send(0x801A2184),
ctx_fn_send(0x801A30C0), cd_cmd_flush_a/b(0x801A3108/0x801A31E0),
cd_cmd_issue_poll(0x801A328C), qbyte_take(0x801A39AC),
cd_cmd_rec_scan(0x801A3A78), cd_cmd_state_commit(0x801A3D84).
Mostly ra=0x801A1EC0 (normal); interleaved anomalies with
**ra=0x00002954** (wild low-mem ra) on dev_cmd_round_dispatch.

## swctx_ring

op=6 ctx ops at pc 0x801A1EC0/0x801A1E84/0x801A31E0/0x801A2184,
sp=0x8548 (tiny — kernel/exception stack), tcb=0x801A3108/0x801A31E0,
in_exc=1, same wild ra=0x2954 on some entries.

## ctxepc_ring

Every frame: write pc=0x000028D4 phys=0x0905C val=0x801FFDE0
sp=0x801FFDE0 ra=0x0000282C — steady-state kernel bookkeeping, not new.

## Interpretation

Fight-entry triggers heavy CD streaming. During it the scheduler
dispatched a ctx whose saved pc was _start (0x80126178) and another at
a menu_stepper_row_dispatch interior piece — i.e. TCB saved-state
corruption or a thread created with an uninitialized/default entry pc.
HLE thread scheduler is active ("thread scheduler = HLE (deterministic
TCB)"). epc parked in vsync_wait_n = the CD wait thread.

Distinct from the 4c34d24f mechanism (bad task cb -> CPS piece fresh
entry -> ra=0). This one smells like thread-create/TCB-init or a
ctx-restore that loads pc without the matching gpr[] — same symptom
family (pc valid-ish + ra=0) different writer.

## Next steps

1. Find who writes 0x80126178 into a TCB ctx pc slot — watchpoint on
   the ctx save area (tcb=0x8FE0 region, ctx_base near kernel stack).
2. Check whether a thread is CreateThread'd during fight load whose
   entry arg is host-side garbage (same class as c1989f07: host ptr
   truncation into a guest field).
3. Compare against :4577 (survived f359k in attract, never entered
   fight) — this path only runs under CD streaming pressure.
