#!/usr/bin/env python3
# card_load_probe.py — drive :4641 to gs=11 card manager -> LOAD row ->
# confirm (dpad 0xe0) -> verify mc_data_read COMPLETED on fabricated card.
import socket, json, time, re, sys

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4641
T0 = time.time()

def cmd(c, tries=12, to=60):
    for _ in range(tries):
        try:
            s = socket.create_connection(('127.0.0.1', PORT), 3)
            s.sendall((json.dumps(c) + '\n').encode()); s.settimeout(to)
            b = b''
            while True:
                x = s.recv(65536)
                if not x: break
                b += x
                try:
                    d = json.loads(b.split(b'\n')[0])
                    s.close(); return d
                except Exception: pass
            s.close()
        except Exception:
            time.sleep(0.3)
    return {}

def rd(a, n):
    d = cmd({"cmd": "read_ram", "addr": hex(a), "len": n}, to=20)
    return bytes.fromhex(d['hex']) if 'hex' in d else b''

def wr(a, v):
    return cmd({"cmd": "write_ram", "addr": hex(a), "val": hex(v)})

def press(btn, frames, slot=0):
    return cmd({"cmd": "press", "slot": slot, "buttons": btn & 0xffff, "frames": frames}, to=120)

def st():
    b = rd(0x1f800000, 4)
    return (b[0], b[1]) if len(b) >= 2 else (0, 0)

def log(*a): print('t=%5.0f' % (time.time() - T0), *a, flush=True)

def find_desc():
    for base in range(0x801FF000, 0x80201000, 0x400):
        d = rd(base, 0x400)
        i = d.find(bytes.fromhex('98051680'))
        if i >= 0:
            dd = rd(base + i - 0xc, 0x24)
            if len(dd) >= 0x0a:
                return base + i - 0xc, dd[3], int.from_bytes(dd[8:10], 'little')
    return None, None, None

def mcc():
    d = cmd({"cmd": "sio_state"}, to=10)
    m = re.search(r'"mc_cmds":(\d+)', json.dumps(d))
    return int(m.group(1)) if m else -1

START=0xf7ff; CROSS=0xbfff; TRI=0xefff; DOWN=0xffbf; UP=0xffdf
SQ=0x7fff; CIRCLE=0xdfff; DPAD=0xff1f  # field masks, 0=pressed

# ---- 1. attract(gs6) -> title(gs5 ph1) -> mode menu(gs5 ph2)
log('waiting for title ...')
menu = False
for _ in range(120):
    gs, ph = st()
    if gs == 5 and ph == 2:
        log('MODE MENU'); menu = True; break
    if gs == 5 and ph == 1:
        press(START, 40); time.sleep(0.6)
    elif gs == 6:
        press(START, 40); time.sleep(0.8)
    elif gs == 5:
        press(START, 40); time.sleep(0.6)
    time.sleep(0.4)
if not menu:
    log('TIMEOUT menu, gs/ph', st()); sys.exit(1)

# ---- 2. mode menu -> sel7 SAVE MANAGER (DOWN x6 + START) per load_probe
for i in range(6):
    press(DOWN, 12); time.sleep(0.5)
press(START, 50); time.sleep(1.5)
gs, ph = st(); log('after sel7 gs/ph', gs, ph)

# ---- 3. gs=11 menu_a: rows unknown; find card-manager row.
# sel1 -> memcard_file_flow(0). cursor moves via TRI(up)/CROSS(down)@0x7e,
# confirm = dpad 0xe0 @0x7c, cancel = 0x10.
# Strategy: for each cursor pos, press DPAD confirm; watch for flow desc
# (dlg_state) or mc_cmds jump (TOC scan).
base_cmds = mcc()
log('base mc_cmds', base_cmds)
for attempt in range(10):
    gs, ph = st()
    if gs != 11:
        log('left gs11 ->', gs, ph); break
    a, ds, cur = find_desc()
    log('attempt', attempt, 'gs/ph', gs, ph, 'dlg', ds, 'cur', cur)
    press(DPAD, 20); time.sleep(1.0)
    a2, ds2, cur2 = find_desc()
    c = mcc()
    log('  -> dlg', ds2, 'cur', cur2, 'mc_cmds', c)
    if ds2 is not None or c != base_cmds:
        log('FLOW ENTERED'); break
    press(CROSS, 12); time.sleep(0.6)  # cursor down

# ---- 4. in flow: dlg_state 0=select(4 items), confirm row -> 0x11 YES/NO.
# YES = ow_flag==0 default; confirm = dpad 0xe0. Toggle YES/NO = CIRCLE/SQ.
# Watch for dlg_state 0x12+ (op running) and mc_cmds growth = reads.
for i in range(40):
    a, ds, cur = find_desc()
    c = mcc()
    gs, ph = st()
    log('flow', i, 'gs/ph', gs, ph, 'dlg', ds, 'cur', cur, 'mc', c)
    if ds is None:
        log('flow exited'); break
    if ds == 0:
        # at item select: move cursor to LOAD row then confirm.
        # try confirm on current row first
        press(DPAD, 20); time.sleep(0.8)
    elif ds == 0x11:
        # YES/NO confirm: ensure YES (ow_flag==0) then dpad
        press(DPAD, 20); time.sleep(0.8)
    elif ds in (0x12, 0x13):
        time.sleep(0.8)  # NOW LOADING banner, auto-advances
    elif ds == 0x14:
        log('OP RUNNING (mc_data_read)'); time.sleep(1.5)
    elif ds == 0x15:
        # result: confirm to continue
        press(DPAD, 20); time.sleep(0.8)
    elif ds == 0x16:
        press(DPAD, 20); time.sleep(0.8)
    time.sleep(0.5)

# ---- 5. verify: dst magic + card txns
print('final dst32:', rd(0x801c11e0, 0x20).hex())
print('final mc_cmds:', mcc())
