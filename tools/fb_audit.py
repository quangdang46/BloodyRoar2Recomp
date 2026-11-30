#!/usr/bin/env python3
# fb_audit.py — per-mode generated-fallback audit for BloodyRoar2_Recompiled.
# Drives the debug server through title -> mode menu -> ARCADE fight ->
# VERSUS fight -> OPTIONS, snapshotting gen_fallback_full at each phase and
# logging NEWLY-seen generated dispatch addrs per phase.
# Usage: fb_audit.py <port> [logfile]
import socket, json, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4410
LOG  = sys.argv[2] if len(sys.argv) > 2 else "/tmp/fb_audit.log"
START=0xfff7; CROSS=0xbfff; DOWN=0xffbf; UP=0xffdf

out = open(LOG, "a", buffering=1)
def log(*a):
    line = " ".join(str(x) for x in a)
    print(line, flush=True); out.write(line + "\n")

def cmd(c, tries=8, to=20):
    for _ in range(tries):
        try:
            s = socket.create_connection(('127.0.0.1', PORT), 3)
            s.sendall((json.dumps(c) + '\n').encode()); s.settimeout(to)
            b = b''
            while True:
                x = s.recv(1 << 20)
                if not x: break
                b += x
                try:
                    d = json.loads(b.split(b'\n')[0])
                    if 'hex' in d or d.get('ok') is not None or 'error' in d: break
                except Exception: pass
            s.close()
            return json.loads(b.split(b'\n')[0])
        except Exception:
            time.sleep(0.4)
    return {}

def rd(a, n):
    r = cmd({"cmd": "read_ram", "addr": hex(a), "len": hex(n)})
    return bytes.fromhex(r["hex"]) if r.get("ok") and r.get("hex") else b''

def st():
    b = rd(0x1f800000, 0xa0)
    if len(b) < 0xa0: return None
    return (b[0], b[1], b[0x9b], b[0x9c])

def frame_no():
    return cmd({"cmd": "frame"}, tries=3, to=15).get('frame')

def press(btn, frames, slot=0):
    return cmd({"cmd": "press", "slot": slot, "buttons": btn & 0xffff,
                "frames": frames}, tries=6, to=30)

_seen = {}   # addr -> cumulative count at last snapshot
_phase = "boot/attract-so-far"

def snap(tag):
    """Dump gen_fallback_full; log addrs new since last snap."""
    global _seen
    r = cmd({"cmd": "gen_fallback_full", "cap": 400}, tries=4, to=30)
    ents = r.get('entries') or []
    new = {}
    for e in ents:
        a = int(e['a'], 16); n = e['n']
        prev = _seen.get(a, 0)
        if n > prev:
            new[a] = n - prev
        _seen[a] = max(_seen.get(a, 0), n)
    fr = frame_no()
    log(f"[{tag}] frame={fr} total={r.get('total')} distinct={r.get('distinct')} new={ {hex(k):v for k,v in sorted(new.items())} }")
    return new

def wait_state(pred, timeout, poll=0.5, tag=""):
    t0 = time.time()
    last = None
    while time.time() - t0 < timeout:
        s = st()
        if s != last:
            log(f"  state {tag}: {s}")
            last = s
        if s and pred(s):
            return s
        time.sleep(poll)
    log(f"  TIMEOUT {tag} last={last}")
    return None

def exit_attract():
    """Press START until gs leaves 6 (attract) -> title gs=5."""
    for i in range(15):
        s = st()
        if s and s[0] != 6:
            log("attract exited ->", s); return s
        press(START, 8); time.sleep(0.9)
    return st()

log("=== fb_audit start port", PORT, "===")
snap("baseline")

# ---- 1+2. boot/attract/demo -> title -> mode menu ----
# Attract is not always gs==6: with unlock-all the demo plays VERSUS
# fights (gs=8 ph=8 sig(2,1)) and boot phases also sit in gs=8. Robust
# nav: spam START until we land on title (5,1) then mode menu (5,2).
def nav_to_menu(budget=300):
    # gs=8 covers attract demos AND real fights — START alone can't leave a
    # fight, so mash rotating buttons on both pads (ends rounds, skips demos,
    # confirms char-select) until we land on title then mode menu.
    mash = [START, CROSS, DOWN, UP, 0xdfff, 0x7fff, 0xefff, 0xbfff]
    mi = 0
    t_end = time.time() + budget
    while time.time() < t_end:
        s = st()
        if s is None:
            time.sleep(0.5); continue
        gs, ph = s[0], s[1]
        if gs == 5 and ph == 2:
            log("mode menu reached:", s); return s
        if gs == 5 and ph == 1:
            press(START, 10); time.sleep(0.8); continue
        press(mash[mi % len(mash)], 8, 0)
        press(mash[(mi + 1) % len(mash)], 8, 1)
        mi += 1
        time.sleep(0.35)
        if mi % 200 == 0:
            log(f"  nav_to_menu mash gs={gs} ph={ph} mi={mi}")
    log("nav_to_menu TIMEOUT last=", st())
    return st()



s = nav_to_menu()
snap("mode-menu")



# ---- 3. ARCADE: sel1 default (0,0), confirm -> char select -> fight ----
# ensure cursor at sel1: press UP a few times? sel starts at 1 per notes.
press(START, 50); time.sleep(1.5)
s = wait_state(lambda s: s[0] in (7, 8) or (s[0] == 5 and s[1] != 2), 40, tag="arcade-entry")
log("arcade entry state:", s)
# char select: tap CROSS to lock P1, maybe DOWN to pick char; then START/confirm
for i in range(30):
    s = st()
    if not s: break
    if s[0] == 8:
        break
    press(CROSS, 10); time.sleep(0.5)
    press(START, 10); time.sleep(0.5)
s = wait_state(lambda s: s[0] == 8, 60, tag="arcade-fight")
snap("arcade-fight-entry")
# sustain fight ~2500 frames with occasional mashing
fr0 = frame_no()
for i in range(40):
    press(CROSS if i % 3 == 0 else START, 20)
    time.sleep(1.0)
    if i % 8 == 0:
        fr = frame_no()
        log(f"  arcade fight frame={fr} (+{(fr or 0)-(fr0 or 0)})")
snap("arcade-fight-sustain")

# ---- 4. drive fight to completion -> results -> title -> mode menu ----
# START+SELECT quit does not work headless; rounds end on KO/timer when
# both pads mash (same recipe versus_fight_mash uses). After the match:
# results -> game-over/title (gs=5 ph=1) or straight to mode menu
# (gs=5 ph=2). Keep mashing until we land on the mode menu.
def drive_to_menu(tag, budget=420):
    mash = [START, CROSS, DOWN, UP, 0xdfff, 0x7fff, 0xefff, 0xbfff]
    mi = 0; s = None
    t_end = time.time() + budget
    while time.time() < t_end:
        s = st()
        if s is None:
            time.sleep(0.5); continue
        gs, ph = s[0], s[1]
        if gs == 5 and ph == 2:
            log(f"{tag}: back at mode menu:", s); return s
        if gs == 5 and ph == 1:
            press(START, 10); time.sleep(0.8); continue
        if gs == 6:
            press(START, 8); time.sleep(0.9); continue
        press(mash[mi % len(mash)], 8, 0)
        press(mash[(mi + 1) % len(mash)], 8, 1)
        mi += 1
        time.sleep(0.35)
        if mi % 200 == 0:
            log(f"  {tag} mash gs={gs} ph={ph} mi={mi}")
    log(f"{tag} TIMEOUT last=", s)
    return s

s = drive_to_menu("post-arcade")
snap("post-arcade")



# ---- 5. VERSUS: menu -> sel2 (sig 2,1) -> confirm -> char select -> fight ----
s = wait_state(lambda s: s[0] == 5 and s[1] == 2, 60, tag="back-to-menu")
if s:
    # step DOWN until sig (2,1)
    for i in range(12):
        s = st()
        if not s: break
        if (s[2], s[3]) == (2, 1): break
        press(DOWN, 12); time.sleep(0.8)
    press(START, 50); time.sleep(1.5)
    s = wait_state(lambda s: s[0] == 8, 60, tag="versus-entry")
    log("versus entry:", s)
    # ph6 CROSS both, ph7 START both per versus_nav_final
    for i in range(40):
        s = st()
        if not s: break
        ph = s[1]
        if s[0] == 8:
            # fight sustain
            press(CROSS, 15, 0); press(CROSS, 15, 1); time.sleep(0.8)
            continue
        if ph == 6:
            press(CROSS, 30, 0); press(CROSS, 30, 1); log("ph6 CROSS both"); time.sleep(1)
        elif ph == 7:
            press(START, 30, 0); press(START, 30, 1); log("ph7 START both"); time.sleep(1)
        else:
            press(CROSS, 10); time.sleep(0.6)
        if i > 35: break
    fr0 = frame_no()
    for i in range(30):
        press(CROSS if i % 2 else START, 15, 0)
        press(CROSS if i % 2 else START, 15, 1)
        time.sleep(1.0)
        if i % 10 == 0: log(f"  versus frame={frame_no()}")
    snap("versus-fight-sustain")
else:
    log("could not return to mode menu for versus")

# ---- 6. OPTIONS: menu -> sel6 -> confirm -> system config ----
s = drive_to_menu("post-versus", budget=420)
if s and s[0] == 5 and s[1] == 2:
    for i in range(14):
        s = st()
        if not s: break
        if s[0] == 11 or (s[0] == 5 and s[1] == 4): break
        # options is sel6 -> DOWN x5 from sel1; just mash DOWN then confirm
        press(DOWN, 12); time.sleep(0.7)
    press(START, 50); time.sleep(1.5)
    s = wait_state(lambda s: s[0] in (11, 5), 40, tag="options")
    log("options state:", s)
    for i in range(15):
        press(DOWN, 10); time.sleep(0.5)
        press(CROSS, 10); time.sleep(0.5)
    snap("options-browse")

snap("final")
log("=== fb_audit done ===")
