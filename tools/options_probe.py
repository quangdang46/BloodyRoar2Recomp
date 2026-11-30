#!/usr/bin/env python3
# options_probe.py — drive :PORT through mode-menu sel6 OPTIONS (gs=11,
# system_config_menu_b) hunting the 0x80129450 struct-restore trigger.
# Logs every scratchpad-header change; periodically dumps fntrace.
import socket, json, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4635
START=0xfff7; CROSS=0xbfff; DOWN=0xffbf; UP=0xffef; LEFT=0xff7f; RIGHT=0xffdf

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
    return bytes.fromhex(r["hex"]) if r.get("ok") and r.get("hex") else b''

def st():
    b=rd(0x1f800000,0xa0)
    if len(b)<0xa0: return None
    return (b[0],b[1],b[0x9b],b[0x9c])

def hdr():
    return rd(0x1f800000,0xa0)

def press(btn,frames,slot=0):
    return cmd({"cmd":"press","slot":slot,"buttons":btn&0xffff,
                "frames":frames},tries=12,to=90)

def fntrace():
    r=cmd({"cmd":"fntrace_dump"},tries=3,to=15)
    return r

T0=time.time()
def log(*a): print('t=%5.0f'%(time.time()-T0),*a,flush=True)

def dump_diff(tag):
    h=hdr()
    nz=[(i,b) for i,b in enumerate(h) if b]
    log('HDR %s gs=%d ph=%d 9b=%02x 9c=%02x nz=%s'%(tag,h[0],h[1],h[0x9b],h[0x9c],
        ' '.join('%02x:%02x'%(i,b) for i,b in nz[:40])))

# ------------------------------------------------------------- title/menu
log('waiting for title gs=5 ph=1 ...')
while time.time()-T0<1200:
    s=st()
    if s is None: time.sleep(0.6); continue
    gs,ph,m,sub=s
    if gs==5 and ph==2: log('MODE MENU sig=(%d,%d)'%(m,sub)); break
    if gs==5 and ph==1:
        press(START,4); log('title tap'); time.sleep(0.6)
    elif gs in (3,4,6): time.sleep(0.5)
    elif gs==8:
        log('overshot into versus/attract gs=8 ph=%d — restart'%ph); sys.exit(3)
    else: time.sleep(0.4)
else:
    log('TIMEOUT title'); sys.exit(1)

# step DOWN to sel6 OPTIONS. sig sequence: (0,0) sel1, (2,1) sel2,
# (1,4) sel3, (0,3) sel4, (3,2) sel5 AND sel6(OPTIONS) — sel5 and sel6
# share the sig, so: DOWN until first (3,2), then ONE more DOWN, then
# confirm. Verify landing gs==11 below.
seen32=False
for i in range(9):
    s=st(); log('pre-down%d'%i,s)
    if s is None: time.sleep(0.8); continue
    if s[0] not in (5,): log('left menu gs=%d — abort'%s[0]); sys.exit(3)
    sig=(s[2],s[3])
    if sig==(3,2) and not seen32:
        seen32=True; log('sel5 (3,2) seen; one more DOWN -> sel6 OPTIONS')
        press(DOWN,12); time.sleep(0.9); continue
    if seen32:
        break
    press(DOWN,12); time.sleep(0.9)
s=st(); log('after downs',s)

# confirm with START hold; watch for gs=11
for i in range(20):
    press(START,45); time.sleep(1.2)
    s=st()
    if s is None: continue
    gs,ph,m,sub=s
    if gs==11 or (gs==8 and ph==0xf0):
        log('*** OPTIONS/VS-OPTS reached gs=%d ph=%02x sig=(%d,%d) ***'%(gs,ph,m,sub))
        dump_diff('opts-enter')
        break
    if gs==8 and ph!=0xf0:
        log('landed versus flow gs=8 ph=%d — wrong sel, restart'%ph); sys.exit(4)
    log('confirm try%d gs=%d ph=%d sig=(%d,%d)'%(i,gs,ph,m,sub))
else:
    log('never reached gs=11'); sys.exit(5)

# ------------------------------------------------- explore options menu
# Cycle: snapshot header, try a nav press, snapshot again, log deltas.
# Sequence per round: DOWN (next row), RIGHT x3 (bump counter to 3 on
# battle-type row), CROSS (confirm row), START (back out / apply?),
# UP, LEFT x3. Log gs/ph/9b/9c and any byte deltas each step.
prev=hdr()
rounds=0
while time.time()-T0<1500 and rounds<40:
    rounds+=1
    seq=[('DOWN',DOWN,12),('RIGHT',RIGHT,10),('RIGHT',RIGHT,10),
         ('RIGHT',RIGHT,10),('CROSS',CROSS,15),('START',START,20),
         ('UP',UP,12),('LEFT',LEFT,10),('LEFT',LEFT,10),('LEFT',LEFT,10)]
    for name,btn,fr in seq:
        s0=st()
        press(btn,fr); time.sleep(0.9)
        h=hdr(); s1=st()
        if h!=prev:
            diffs=[(i,prev[i],h[i]) for i in range(min(len(prev),len(h))) if prev[i]!=h[i]]
            log('R%d %s gs=%d ph=%d sig=(%d,%d) diffs=%s'%(
                rounds,name,s1[0] if s1 else -1,s1[1] if s1 else -1,
                s1[2] if s1 else -1,s1[3] if s1 else -1,
                ' '.join('%02x:%02x>%02x'%(i,a,b) for i,a,b in diffs[:24])))
        prev=h
        if s1 is None: time.sleep(0.5); continue
        gs,ph,m,sub=s1
        if gs not in (11,8) :
            log('R%d left options space gs=%d ph=%d — dumping fntrace'% (rounds,gs,ph))
            log('fntrace: %s'%fntrace())
            sys.exit(6)
        if gs==8:
            log('R%d entered versus/other gs=8 ph=%02x sig=(%d,%d)'%(rounds,ph,m,sub))
            # keep exploring briefly then bail
            if ph==0xf0:
                log('*** VS-OPTS mode byte path — watching fntrace ***')
                time.sleep(3)
                log('fntrace: %s'%fntrace())
            break
    if rounds%5==0:
        log('fntrace@r%d: %s'%(rounds,fntrace()))

log('final fntrace: %s'%fntrace())
log('done t=%.0f'%(time.time()-T0))
