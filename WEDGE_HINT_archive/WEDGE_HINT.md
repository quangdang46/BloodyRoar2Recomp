# Hint for devin-at (orchestrator note — safe to delete)

Peer preserved a LIVE wedged versus instance: pid 32660 on debug port 19924
(full guest state intact, attachable). Artifacts in /tmp:
- /tmp/wedge_19924_wedge2.json — full wedge dump
- /tmp/wedge3_diag_19924.json — cdrom_state + cdrom_command_history + sp_ring + irq_state + sector_history

Key detail: last CD activity = cmd 0x09 exec/queued poll pairs ~frame 1785,
then ReadN(0x06) deliveries stop after sector seq 1568 — sectors arriving at
NEGATIVE lba (-142..-149, mode 0xCA) — then stat pins 0x22 reading=1, pending=0.
Terminal sp target 0x80193424 (gpu_mode_regs_apply).
