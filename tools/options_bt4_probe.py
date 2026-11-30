#!/usr/bin/env python3
# options_bt4_probe.py — drive to OPTIONS (gs=11 sub=4), locate the
# battle-type row via s4, set counter to 3 -> writes 0x1f80009b=4 and
# jumps gs=8 ph=0xf0 (true versus battle-type path, game/save.c:5516).
# Pad recipe (peer): options steppers compare the EDGE word at
# 0x1f80007e for exact equality; single-button taps only.
#   inc = Circle bit13 -> press mask 0xDFFF
#   dec = Square bit15 -> press mask 0x7FFF
#   confirm-ish = Cross bit14 -> 0xBFFF ; Triangle bit12 -> 0xEFFF
# Usage: options_bt4_probe.py <port>
import socket, json, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4600
START=0xfff7; CROSS=0xbfff; DOWN=0xffbf; UP=0xffdf
CIRCLE=0xdfff; SQUARE=0x7fff; TRI=0xefff
T0=time.time()

def cmd(c, tries=10, to=30):
    for _ in range(tries):
        try:
            s=socket.create_connection(('127.0.0.1',PORT),3)
            s.sendall((json.dumps(c)+'\n').encode()); s.settimeout(to)
            b=b''
            while True:
                x=s.recv(1<<20)
                if not x: break
                b+=x
                try:
                    d=json.loads(b.split(b'\n')[0])
                    if 'hex' in d or d.get('ok') is not None or 'error' in d: break
                except Exception: pass
            s.close()
            try: return json.loads(b.split(b'\n')[0])
            except Exception: return {}
        except Exception: time.sleep(0.5)
    return {}

def rd(a,n):
    r=cmd({"cmd":"read_ram","addr":hex(a),"len":hex(n)})
    return bytes.fromhex(r['hex']) if r.get('ok') and r.get('hex') else b''

def st():
    b=rd(0x1f800000,0xa4)
    if len(b)<0xa4: return None
    return (b[0],b[1],b[0x9b],b[0x9c],b[0x7e:0x82].hex())

def press(btn,frames,slot=0):
    return cmd({"cmd":"press","slot":slot,"buttons":btn&0xffff,
                "frames":frames},tries=12,to=90)

def gpr20():
    r=cmd({"cmd":"get_registers"},tries=4,to=20)
    g=r.get('gpr')
    if isinstance(g,list) and len(g)>20: return g[20]
    return None

def log(*a): print('t=%5.0f'%(time.time()-T0),*a,flush=True)

# ------------------------------------------------------------- to options
log('waiting for mode menu gs=5 ph=2 ...')
while time.time()-T0<420:
    s=st()
    if s is None: time.sleep(0.6); continue
    gs,ph,m,sub,e=s
    if gs==5 and ph==2: log('MODE MENU sig=(%d,%d)'%(m,sub)); break
    if gs==5 and ph==1:
        press(START,4); log('title tap'); time.sleep(0.6)
    elif gs in (3,4,6):
        press(START,30); time.sleep(1.2)   # exit_attract: START skips demo -> title
    elif gs==8:
        log('overshot into gs=8 — cannot quit; restart instance'); time.sleep(2)
    elif gs==11:
        log('already in OPTIONS gs=11'); break
    else: time.sleep(0.4)
else:
    log('TIMEOUT mode menu'); sys.exit(1)

s=st()
if not (s and s[0]==11):
    # sel6 = OPTIONS. sel starts at 1; sig (3,2) covers sel5 AND sel6,
    # so step DOWN exactly 5 times then HOLD START to confirm.
    for i in range(5):
        press(DOWN,12); time.sleep(0.7)
        log('down',i+1,'sig',st())
    press(START,50); time.sleep(1.5)
    log('post-confirm',st())

# ------------------------------------------------------- inside options
deadline=time.time()+60
while time.time()<deadline:
    s=st()
    if s and s[0]==11: break
    time.sleep(0.5)
s=st(); log('options state',s)
if not (s and s[0]==11):
    log('FAILED to reach gs=11'); sys.exit(2)

# locate s4 -> options state struct; dump row counter region
s4=gpr20()
log('s4(gpr20)=',s4)
if s4:
    a=int(s4,16) if isinstance(s4,str) else s4
    for off in (0x10,0x14,0x18,0x1c,0x20):
        v=rd(a+off,4)
        log('s4+0x%02x ='%off, v.hex() if v else '?')

# locate the live stepper desc: scan guest RAM for the stored guest
# callback u32 0x8015bdc0 (desc_b_f0c). desc base = hit-0x0c.
import re
def scan_for(pat_hex):
    pat=bytes.fromhex(pat_hex); hits=[]
    for base in range(0x0,0x200000,0x10000):
        r=cmd({"cmd":"read_ram","addr":hex(base),"len":"0x10000"},to=25)
        if not r.get('ok') or not r.get('hex'): continue
        b=bytes.fromhex(r['hex'])
        i=0
        while True:
            j=b.find(pat,i)
            if j<0: break
            hits.append(base+j); i=j+1
    return hits
hits=scan_for('c0bd1580')
log('desc cb hits:',[hex(h) for h in hits])
for h in hits:
    desc=h-0x0c
    d=rd(desc,0x28)
    if len(d)>=0x28:
        log('desc@%08x:'%desc, d.hex())
        # f06=max u16 @+6, f08=cursor u16 @+8, rows f14.. @+0x14
        import struct
        vals=struct.unpack('<13H',d[:26])
        log('  u16s:',[hex(v) for v in vals])
# now spam edges while watching 9b
hit=False
for rnd in range(120):
    b=rd(0x1f800000,4)
    if len(b)<4 or b[0]!=11:
        log('left options rnd',rnd,'gs=',b[0] if b else '?'); break
    for m in (CIRCLE,SQUARE,CROSS,TRI):
        press(m,5); time.sleep(0.28)
        b=rd(0x1f800000,4)
        if len(b)>=3 and b[2]==4:
            log('*** 9b==4 rnd',rnd,'mask',hex(m),'***'); hit=True; break
    if hit: break
    if rnd%20==0: log('rnd',rnd,'9b=',b[2] if len(b)>2 else '?')
log('final 9b/state',rd(0x1f800000,4).hex())
log(cmd({"cmd":"gen_fallback_full","count":64}))

# --- deterministic edge injection (verified on :4600, e4127011) ---
# press() edges are racy (~1-frame window at 0x1f80007e). write_ram the edge
# word directly instead: guest clears it each frame but menu_stepper polls once
# per frame, so a tight write_ram spam lands reliably.
#   wr_edge(0x2000) == press-mask 0xDFFF  (sel1 counter step -> 9b=4 path)
#   wr_edge(0x4000) == CROSS edge      (0xBFFF)
#   wr_edge(0x0800) == START edge      (0xFFF7)
#   wr_edge(0x0020) == UP edge         (0xFFDF); 0x0040 == DOWN (0xFFBF)
# Live stepper desc: scan RAM for cb u32 0x8015bdc0 -> desc=hit-0x0c (seen @
# 0x1fff40). sel parked @desc+8 (==1), sel1 counter @desc+0x14 (0..3),
# 9b write at g[0x9b]=desc-independent 0x1f80009b. With counter==3 the
# dlg_code==3 branch re-fires every frame -> 9b stays 4.
# RESIDUAL: options->versus exit (gs=8 ph=0xf0) did NOT trigger via START/
# CROSS/UP/DOWN edge spam after poking g+0x68=0xe0 (memcard flag). Likely
# needs row-select + confirm sequence or versus char-select records; peer
# tracing the step_arg/wait-loop consumer in menu.c/save.c.
#
# EXIT RECIPE (verified :4596 no-gen, 8ede649c): after 9b=4 latches, plain
# press() sweep exits options — TRIANGLE mask 0xefff does it where START/
# CROSS/CIRCLE/SQUARE do not (0b010400 -> 05000400, gs=5 title, 9b=4
# preserved). versus_fight_mash.py then drives title->mode-menu->versus->
# FIGHT; bt=4 survives into the fight.
