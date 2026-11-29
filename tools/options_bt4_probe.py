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
    elif gs in (3,4,6): time.sleep(0.5)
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

# probe: tap inc/dec and row-nav buttons; watch 0x1f80009b + gs/ph
seen=set()
for rnd in range(40):
    s=st()
    if s is None: time.sleep(0.5); continue
    gs,ph,m,sub,e=s
    key=(gs,ph,m,sub)
    if key not in seen:
        seen.add(key); log('state gs=%d ph=%d 9b=%d 9c=%d edge=%s'%(gs,ph,m,sub,e))
    if m==4:
        log('*** 0x1f80009b==4 BATTLE-TYPE REACHED gs=%d ph=%d ***'%(gs,ph)); break
    if gs==8 and ph==0xf0:
        log('*** gs=8 ph=0xf0 versus-battle entry ***'); break
    # cycle: down-row, inc, down-row, dec — watch for counter movement
    press(DOWN,8); time.sleep(0.4)
    press(CIRCLE,8); time.sleep(0.4)
    press(DOWN,8); time.sleep(0.4)
    press(SQUARE,8); time.sleep(0.4)
log('final state',st(),'gen_fallback:')
log(cmd({"cmd":"gen_fallback_full","count":64}))
