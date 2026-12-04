#!/usr/bin/env python3
# versus_fight_mash.py — nav to versus fight (port arg), then MASH buttons on
# both pads to drive rounds to completion (trigger mid-fight CD file loads),
# and watch for the N+174 wedge signature: frames advance but the game is
# stuck in the B0 event-wait inside cd_file_read_seq.
# On wedge detection, dump full diagnostic state to /tmp/wedge_<port>.json.
import socket, json, struct, sys, time, os
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 5370
# Faithful-latent-bug accommodation (proof/no_gen_equivalence.md): versus
# rematch chains accumulate g[0xa4] with NO reset leg, so after ~16 matches
# hud_state_machine writes picker_table[a4>=16] OOB into 0x98 and
# per_side_setup wild-dispatches -> pc=0 park. Real HW has the same bug;
# this is a soak-driver reset, NOT a game fix. VERSUS_A4_RESET=1 caps a4.
A4_RESET = os.environ.get("VERSUS_A4_RESET") == "1"
A4_CAP = int(os.environ.get("VERSUS_A4_CAP", "10"))

def cmd(c, timeout=8):
    """Send a JSON command to the runtime debug server; return the parsed reply ({} on failure)."""
    for _ in range(40):
        try:
            s = socket.create_connection(('127.0.0.1', PORT), 3); break
        except OSError:
            time.sleep(0.2)
    else:
        return {}
    try:
        s.sendall((json.dumps(c) + '\n').encode()); s.settimeout(timeout); b = b''
        while True:
            x = s.recv(1 << 20)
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
    except Exception:
        return {}

def rd(a, n):
    """read_ram helper: fetch n guest bytes at address a (b'' on failure)."""
    r = cmd({"cmd": "read_ram", "addr": hex(a), "len": n})
    return bytes.fromhex(r["hex"]) if r.get("ok") and r.get("hex") else b''

PB_UNTIL = [0.0]  # post-battle patience deadline; press() is a no-op before it

def press(btn, frames, slot):
    """Inject a pad button press (buttons&0xFFFF) for `frames` frames on `slot`."""
    if time.time() < PB_UNTIL[0]:
        return {}
    return cmd({"cmd": "press", "slot": slot, "buttons": btn & 0xFFFF, "frames": frames})

def wr(a, val):
    """write_ram helper: poke one guest byte (hex strings)."""
    return cmd({"cmd": "write_ram", "addr": hex(a), "val": hex(val & 0xff)})

def a4_val():
    """Read the versus tally counter g[0xa4] (s16 @0x1f8000a4); -999 on failure."""
    b = rd(0x1f8000a4, 2)
    if len(b) != 2:
        return -999
    v = int.from_bytes(b, "little")
    return v - 0x10000 if v & 0x8000 else v

def a4_reset():
    """Cap g[0xa4] at 0 — the faithful mode-select reset, applied driver-side."""
    wr(0x1f8000a4, 0); wr(0x1f8000a5, 0)
    print("A4-CAP reset g[0xa4] t=%.0f" % (time.time() - t0), flush=True)

def bioscount(idx):
    """Dump the BIOS-call counters table and print per-table counts."""
    r = cmd({"cmd": "bioscall_dump", "count": 400}, 15)
    for e in (r.get('counts') or []):
        if e.get('table') == '0x000000B0' and e.get('index') == idx:
            return e.get('count', 0)
    return 0

def last_sector_frame():
    """Return the frame number of the last CD sector via cdrom_state."""
    r = cmd({"cmd": "cdrom_state"}, 10)
    return (r.get('last_sector') or {}).get('frame')

def dump_wedge(tag):
    """Dump the wedge-state command set (irq_state, etc.) under a tag."""
    out = {"tag": tag, "t": time.time()}
    for name, c in [
        ("irq_state", {"cmd":"irq_state"}),
        ("cdrom_state", {"cmd":"cdrom_state"}),
        ("bioscall", {"cmd":"bioscall_dump","count":400}),
        ("evcb_walk", {"cmd":"evcb_walk_dump","count":400}),
        ("evcb_snapshot", {"cmd":"evcb_snapshot"}),
        ("sp_ring", {"cmd":"sp_ring","count":64}),
        ("fn_entry_tail", {"cmd":"fn_entry_tail","count":64}),
        ("fn_stats", {"cmd":"fn_stats","count":200}),
        ("event_ring_tail", {"cmd":"event_ring_tail","count":64}),
        ("dispatch_tail", {"cmd":"dispatch_tail","count":64}),
        ("current_tcb", {"cmd":"current_tcb"}),
        ("bios_svc_tail", {"cmd":"bios_svc_trace","count":256}),
        ("wedge_ctx_ring", {"cmd":"wedge_ctx_ring","count":64}),
        ("thread_ctx_ring", {"cmd":"thread_ctx_ring","count":64}),
        ("kctx_escape_ring", {"cmd":"kctx_escape_ring","count":32}),
        ("swctx_ring", {"cmd":"swctx_ring","count":64}),
        ("pcctx_ring", {"cmd":"pcctx_ring","count":64}),
        ("pcctx_wild", {"cmd":"pcctx_wild","count":64}),
        ("wild_tcb_ring", {"cmd":"wild_tcb_ring","count":32}),
        ("irqctx_ring", {"cmd":"irqctx_ring","count":64}),
        ("t2trip_ring", {"cmd":"t2trip_ring","count":64}),
        ("emit_t2_ring", {"cmd":"emit_t2_ring","count":64}),
        ("gpr10pos_ring", {"cmd":"gpr10pos_ring","count":64}),
        ("plainlatch_ring", {"cmd":"plainlatch_ring","count":32}),
        ("gwatch_dump", {"cmd":"gwatch_dump","count":32,"newest":1}),
        ("syscall_default", {"cmd":"syscall_default"}),
    ]:
        out[name] = cmd(c, 20)
    cells = [0x801bcb24,0x801bcb0c,0x801bc848,0x801bc84c,0x801bc854,0x801bc858,
             0x801bcd18,0x801bcd1a,0x801bcd48,0x801bdda4,0x801bdda8,0x801bddac,
             0x801bddb0,0x801bcb18,0x801bcb1c,0x1f801070,0x1f801074,0x1f8010f0,
             0x801fc6c8,0x801fc6cc,0x801fc6d0]
    out["cells"] = {hex(a): cmd({"cmd":"read_ram","addr":hex(a),"len":8},10).get("hex") for a in cells}
    out["cd_blk"] = cmd({"cmd":"read_ram","addr":"0x801bcd00","len":256},10).get("hex")
    out["tcbh_ptr"] = cmd({"cmd":"read_ram","addr":"0x80000100","len":8},10).get("hex")
    out["tcb_pool"] = cmd({"cmd":"read_ram","addr":"0x80008e00","len":1024},10).get("hex")
    # versus sub-phase at wedge time (audit b701bac7): gs/ph/sub/sig bytes
    _st = rd(0x1f800000, 0x9d)
    if _st:
        out["versus_state"] = {"gs": _st[0], "ph": _st[1], "sub": _st[0x9C],
                               "sig": [_st[0x9B], _st[0x9C]]}
    path = "/tmp/wedge_%d.json" % PORT
    with open(path, "w") as f:
        json.dump(out, f, indent=1)
    print("WEDGE DUMP -> %s" % path, flush=True)

START=0xFFF7; CROSS=0xBFFF; DOWN=0xFFBF
ATK = [0xEFFF, 0x7FFF, 0xDFFF, 0xBFFF]

t0 = time.time(); stage = "title"; sent = {}
fight_frame = None; last_fr = None; last_chg = time.time()
moved6 = False; pick_n = 0
prev_b11 = prev_fr = prev_ls = prev_t = None
ls_last_change = time.time(); last_ls_val = None
mash_i = 0; last_sample = 0.0
print("fight mash watch start port=%d" % PORT, flush=True)
while time.time() - t0 < 1800:
    st = rd(0x1f800000, 0x9d)
    if len(st) < 0x9d:
        ok = False
        for _ in range(10):
            fr = cmd({"cmd": "frame"}, 15).get("frame")
            if fr is not None: ok = True; break
            time.sleep(1.0)
        if not ok:
            print("EMULATOR UNREACHABLE t=%.0f" % (time.time()-t0), flush=True); break
        time.sleep(0.4); continue
    gs, ph, sub = st[0], st[1], st[0x9C]; sig = (st[0x9B], st[0x9C])
    if gs != 8 or ph != 6: moved6 = False
    fr = cmd({"cmd": "frame"}, 5).get("frame")
    now = time.time()
    # pause gate (+0x82): a START held through the ph7->8 gate opens the
    # pause menu (level-triggered, battle_input_dispatch) and the game then
    # sits paused forever — indistinguishable from a stall wedge (:5031).
    if int.from_bytes(st[0x82:0x84], 'little') != 0:
        if now - sent.get('u', 0) >= 1.0:
            press(START, 10, 0); sent['u'] = now
            print("UNPAUSE gate+0x82!=0 gs=%d ph=%d t=%.0f" % (gs, ph, now-t0), flush=True)
        time.sleep(0.3); continue
    if stage == "title" and gs == 5 and ph == 1:
        if now - sent.get('t', 0) >= 0.5: press(START, 30, 0); sent['t'] = now
    if stage == "title" and gs == 6:
        # attract: START skips the demo -> title (gs=5 ph=1)
        if now - sent.get('a', 0) >= 0.9: press(START, 20, 0); sent['a'] = now
    if stage == "menu" or (gs == 5 and ph == 2):
        stage = "menu"
        if gs == 5 and ph == 2:
            if sig != (2, 1):
                if now - sent.get('d', 0) >= 0.5: press(DOWN, 3, 0); sent['d'] = now
            else:
                if now - sent.get('s', 0) >= 1.0: press(START, 40, 0); sent['s'] = now
        elif gs == 8: stage = "vs_init"
        elif gs != 5: stage = "title"
    elif stage in ("title", "vs_init"):
        if gs == 8:
            stage = "vs_init"
            if ph == 6:
                # JIG=1 opts into P1 cursor movement for char-pick coverage.
                # Default off: pick_n jiggle correlates with versus stalls
                # (phases parked at 0x300) — see proof/versus_passive_fight_stall.md.
                if os.environ.get("JIG", "0") == "1" and not moved6:
                    moved6 = True
                    for _ in range(pick_n % 5): press(0xFFDF, 3, 0)
                    for _ in range((pick_n // 5) % 4): press(0xFFBF, 3, 0)
                    pick_n += 1
                for s in (0, 1):
                    if now - sent.get(('c', s), 0) >= 1.0: press(CROSS, 30, s); sent[('c', s)] = now
            elif ph == 7:
                for s in (0, 1):
                    if now - sent.get(('g', s), 0) >= 1.0: press(START, 30, s); sent[('g', s)] = now
            elif ph == 8:
                stage = "fight"
                if fight_frame is None:
                    fight_frame = fr; last_chg = now
                    print("*** FIGHT REACHED frame=%s t=%.0f ***" % (fr, now-t0), flush=True)
        elif gs == 6:
            stage = "title"
    elif stage == "fight":
        if int(now * 2) != mash_i:
            mash_i = int(now * 2)
            press(ATK[mash_i % len(ATK)], 4, 0)
            press(ATK[(mash_i + 1) % len(ATK)], 4, 1)
            # dpad mashing — walk/movement anims (EV op27 byte2_probe lives
            # in a per-character .ANI stream that combat-only mashing never
            # reaches). Cycle all four directions on both pads.
            # DPAD=0 disables (A/B: dpad-correlated versus stall under test).
            if os.environ.get("DPAD", "1") != "0":
                dp = [0xFFEF, 0xFFDF, 0xFFBF, 0xFF7F][mash_i % 4]
                press(dp, 5, 0)
                press([0xFFEF, 0xFFDF, 0xFFBF, 0xFF7F][(mash_i + 2) % 4], 5, 1)
        if fr != last_fr:
            last_fr = fr; last_chg = now
        if now - last_chg > 25:
            print("FRAME STALL fr=%s t=%.0f" % (last_fr, now-t0), flush=True)
            dump_wedge("frame_stall")
            last_chg = now
        # wedge detector: ~1Hz samples
        if now - last_sample >= 1.0:
            last_sample = now
            if A4_RESET:
                a4 = a4_val()
                if 0 <= A4_CAP < a4:
                    a4_reset()
            b11 = bioscount(11)
            ls = last_sector_frame()
            if ls != last_ls_val:
                last_ls_val = ls; ls_last_change = now
            if prev_b11 is not None and prev_fr is not None and fr and fr != prev_fr:
                dt = max(1e-9, now - prev_t)
                rate = (b11 - prev_b11) / dt
                cd_idle = (now - ls_last_change)
                if rate > 1500 and cd_idle > 8:
                    print("WEDGE SUSPECT b11rate=%.0f/s ls=%s ls_idle=%.0fs fr=%s gs=%d ph=%d t=%.0f" %
                          (rate, ls, cd_idle, fr, gs, ph, now-t0), flush=True)
                    dump_wedge("testevent_spin")
                    ls_last_change = now  # don't re-dump every second
            prev_b11, prev_fr, prev_t = b11, fr, now
        if gs != 8 or ph != 8:
            stage = "postfight"
            print("LEFT FIGHT gs=%d ph=%d fr=%s t=%.0f" % (gs, ph, fr, now-t0), flush=True)
            pb_until = now + float(os.environ.get("PB_PATIENCE", "20"))
            PB_UNTIL[0] = pb_until
            print("PB-PATIENCE inputs suppressed until t=%.0f" % pb_until, flush=True)
            stage = "title"
    time.sleep(0.3)
print("watch done", flush=True)
