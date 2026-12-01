#!/usr/bin/env python3
# save_write_probe.py — drive :PORT to gs=11 memcard flow, run CHECK ->
# SAVE (mc_data_write) to produce a REAL BESLES-01722BR2 save on card1.
# Logs every dlg_state transition + mc_cmds/card_txn growth.
# Usage: save_write_probe.py <port> [--yes]   (--yes auto-confirms SAVE prompt)
import socket, json, sys, time, re

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4730
AUTO_YES = '--yes' in sys.argv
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
            desc = base + i - 0xc
            dd = rd(desc, 0x24)
            if len(dd) >= 0x0a:
                return desc, dd[3], int.from_bytes(dd[8:10], 'little'), dd
    return None, None, None, None

def mcc():
    d = cmd({"cmd": "sio_state"}, to=10)
    m = re.search(r'"mc_cmds":(\d+)', json.dumps(d))
    return int(m.group(1)) if m else -1

def txns():
    r = cmd({"cmd": "card_txn_dump"}, tries=3, to=15)
    return r.get('entries', [])

START=0xfff7; CROSS=0xbfff; TRI=0xefff; DOWN=0xffbf; UP=0xffdf
SQ=0x7fff; CIRCLE=0xdfff; DPAD=0xff1f  # CONFIRM ~0xe0 dpad cluster

# ---- 1. attract(gs6) -> title(gs5 ph1) -> mode menu(gs5 ph2)
log('waiting for title ...')
menu = False
for _ in range(180):
    gs, ph = st()
    if gs == 5 and ph == 2:
        log('MODE MENU'); menu = True; break
    if gs == 5 and ph == 1:
        press(START, 40); time.sleep(0.6)
    elif gs == 6:
        press(CROSS, 30); time.sleep(0.8)
    elif gs == 5:
        press(START, 40); time.sleep(0.6)
    time.sleep(0.4)
if not menu:
    log('TIMEOUT menu, gs/ph', st()); sys.exit(1)

# ---- 2. mode menu -> sel7 SAVE MANAGER (DOWN x6 + START)
for i in range(6):
    press(DOWN, 12); time.sleep(0.5)
press(START, 50); time.sleep(1.5)
gs, ph = st(); log('after sel7 gs/ph', gs, ph)

# ---- 3. gs=11 menu_a: find card-manager row -> memcard_file_flow(0)
base_cmds = mcc()
log('base mc_cmds', base_cmds)
entered = False
for attempt in range(10):
    gs, ph = st()
    if gs != 11:
        log('left gs11 ->', gs, ph); break
    a, ds, cur, raw = find_desc()
    log('attempt', attempt, 'gs/ph', gs, ph, 'dlg', ds, 'cur', cur)
    press(DPAD, 20); time.sleep(1.0)
    a2, ds2, cur2, _ = find_desc()
    c = mcc()
    log('  -> dlg', ds2, 'cur', cur2, 'mc_cmds', c)
    if ds2 is not None or c != base_cmds:
        log('FLOW ENTERED'); entered = True; break
    press(CROSS, 12); time.sleep(0.6)
if not entered:
    log('FLOW NOT ENTERED'); sys.exit(1)

# ---- 4. flow dlg_state 0: item menu. item_count=4.
#   cursor moves via stepper; confirm = &0xe0 (DPAD), cancel = &0x10.
#   Items: idx1=CHECK->SAVE?, idx2=LOAD, idx3=CHECK slot2?
#   Strategy: walk cursor to idx1 (CHECK card1), CONFIRM, ride states.
#   Watch dlg_state + mc_cmds; at 0x11 prompt decide YES/NO.
last_ds = None
save_prompt_seen = False
for i in range(240):
    gs, ph = st()
    a, ds, cur, raw = find_desc()
    c = mcc()
    e = txns()
    wr = [x for x in e if x.get('cmd') not in ('0x52',) ]
    if ds != last_ds:
        log('STATE', i, 'gs/ph', gs, ph, 'dlg', ds, 'cur', cur, 'mc', c,
            'desc', raw.hex() if raw else '-')
        last_ds = ds
    if ds is None:
        log('flow exited gs/ph', gs, ph); break
    # state-driven inputs
    if ds == 0:
        # item menu: walk cursor to idx==1 (CHECK card slot1 -> SAVE offer)
        ci = int.from_bytes(raw[8:10], 'little') if raw else -1
        if ci != 1:
            press(CROSS, 12); time.sleep(0.5)   # cursor down/wrap
        else:
            press(DPAD, 20); time.sleep(0.8)    # confirm item
    elif ds == 0x11:
        # YES/NO prompt. ow_flag=1 on entry; confirm(ow_flag!=0) -> 0x20
        # cancel, toggle(&0xa000)->ow_flag^=1 then confirm -> 0x12 proceed.
        # TRI/SQ both hit &0xa000. Default = cancel, so toggle first.
        save_prompt_seen = True
        if AUTO_YES:
            press(TRI, 15); time.sleep(0.4)     # toggle YES/NO
            press(DPAD, 20); time.sleep(0.8)    # confirm
        else:
            log('YES/NO prompt — AUTO_YES off, pressing cancel')
            press(DPAD, 20); time.sleep(0.8)
    elif ds in (0x12, 0x13):
        time.sleep(1.0)  # banner auto-advances
    elif ds == 0x14:
        log('OP RUNNING mc=', mcc(), 'recent txns', e[-4:] if e else [])
        time.sleep(1.5)
    elif ds == 0x15:
        log('RESULT mc=', mcc())
        press(DPAD, 20); time.sleep(0.8)
    elif ds == 0x16:
        press(DPAD, 20); time.sleep(0.8)
    elif ds in (0x20, 0x21):
        log('prompt cancelled -> back to menu')
        time.sleep(0.8)
    else:
        time.sleep(0.5)
    time.sleep(0.4)

# ---- 5. verify: card dirent + txn writes
print('final mc_cmds:', mcc())
print('recent txns:', txns()[-10:])
