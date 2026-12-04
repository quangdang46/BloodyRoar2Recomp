#!/usr/bin/env python3
# stall_dump.py <port> — dump all diagnostic state at a versus ph=8 stall.
import socket, json, sys, time
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4720

def cmd(c, t=10):
    """Send a JSON command to the runtime debug server; return the parsed reply ({} on failure)."""
    for _ in range(30):
        try:
            s = socket.create_connection(('127.0.0.1', PORT), 5); break
        except OSError:
            time.sleep(0.2)
    else:
        return {}
    try:
        s.sendall((json.dumps(c) + '\n').encode()); s.settimeout(t); b = b''
        while True:
            x = s.recv(1 << 22)
            if not x: break
            b += x
            try:
                d = json.loads(b.split(b'\n')[0])
                if 'hex' in d or d.get('ok') is not None or 'error' in d:
                    break
            except Exception:
                pass
        s.close()
        try: return json.loads(b.split(b'\n')[0])
        except Exception: return {}
    except Exception as e:
        return {'err': str(e)}

def rd(a, n):
    """read_ram helper: fetch n guest bytes at address a (b'' on failure)."""
    r = cmd({"cmd": "read_ram", "addr": hex(a), "len": n})
    return bytes.fromhex(r["hex"]) if r.get("ok") and r.get("hex") else b""

def w32(b, o):
    """Read a 32-bit guest word at address a (None on failure)."""
    return int.from_bytes(b[o:o+4], 'little') if len(b) >= o+4 else None

out = {}
out['frame'] = cmd({"cmd": "frame"})

# EMU HALT — check FIRST. A FAIL-FAST/NULL-jump halt keeps the debug port
# and frame counter alive while the guest CPU is dead: every structure
# freezes and mimics any game stall. :5060 and lanes 4762-4771 were all
# post-mortem reads of halted emus.
_fc = cmd({"cmd": "freeze_check"})
if isinstance(_fc, dict) and _fc.get('emu_halted'):
    print('!!! EMU HALTED — %s — post-mortem state only, do NOT chase '
          'game stalls' % _fc.get('halt_reason', '?'))
    out['emu_halted'] = _fc.get('halt_reason')

# PAUSE GATE — check FIRST. A paused game mimics every stall signature
# (frame loop alive, CD idle, tasks frozen). :5031 was a 25-min "CD
# stall" that was just the pause menu open. srec = *(u32*)(battle+0x84)
# = 0x801BEF90; srec[0]==1 means pause mode active.
_gate = rd(0x1f800080, 0x10)
_srec = rd(0x801bef90, 0x10)
if len(_gate) >= 4:
    gate82 = int.from_bytes(_gate[2:4], 'little')
    srec0 = _srec[0] if _srec else None
    # gate = srec[0]^srec[1] per battle_input_dispatch L_7a4 — a stale
    # srec[1] with mode==0 still freezes the sim block. Dump all bytes.
    srec_hex = _srec[:8].hex() if _srec else None
    out['pause_gate'] = {'gate_1f800082': gate82, 'srec_mode': srec0,
                         'srec_head': srec_hex}
    if gate82 != 0 or srec0 == 1:
        print('!!! GATE NONZERO — +0x82=%04x srec=%s — check pause state '
              '(press START toggles); do NOT chase CD/kernel stalls'
              % (gate82, srec_hex))

st = rd(0x1f800000, 0x9d)
out['gs_ph_sub'] = {'gs': st[0] if st else None, 'ph': st[1] if st else None,
                    'sig9b': st[0x9b] if len(st) > 0x9b else None,
                    'sub9c': st[0x9c] if len(st) > 0x9c else None}
for name, c in [
    ('cdrom_state', {"cmd": "cdrom_state"}),
    ('cdrom_history', {"cmd": "cdrom_command_history"}),
    ('bioscall', {"cmd": "bioscall_dump"}),
    ('bios_svc_trace', {"cmd": "bios_svc_trace"}),
    ('irq_state', {"cmd": "irq_state"}),
    ('sp_ring', {"cmd": "sp_ring"}),
    ('dispatch_tail', {"cmd": "dispatch_tail"}),
    ('fn_entry_tail', {"cmd": "fn_entry_tail"}),
    ('fn_stats', {"cmd": "fn_stats"}),
    ('sio_state', {"cmd": "sio_state"}),
    ('sio_trace', {"cmd": "sio_trace"}),
]:
    out[name] = cmd(c)

# memory cells
cells = {
    'cd_desc_801FEB40': (0x801FEB40, 0x40),
    'cd_busy_801BCBA4': (0x801BCBA4, 0x20),
    'cd_drv_B0-D8': (0x801BDECC, 0x20),
    'file_sm_8018CFDC': (0x8018CFDC, 0x40),
    'padrec_P1_801befa8': (0x801befa8, 0x40),
    'task_pool_801F04A8': (0x801F04A8, 0x80),
    'fight_state': (0x1f800000, 0x20),
    'fighterA_801e1b3c': (0x801e1b3c, 0x40),
    'fighterB_801e2c1c': (0x801e2c1c, 0x40),
    'cd_chan_801ff080': (0x801ff080, 0x40),
    'cd_chan_801ff170': (0x801ff170, 0x40),
    'commit_801BE7C0': (0x801BE7C0, 0x40),
}
for name, (a, n) in cells.items():
    d = rd(a, n)
    out[name] = d.hex() if d else None

json.dump(out, open('/tmp/stall_out.json','w'), indent=1)
