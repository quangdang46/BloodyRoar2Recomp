#!/usr/bin/env python3
# options_explore.py — systematic OPTIONS (gs=11) row explorer.
# For each row: bump counter RIGHT x4, commit CROSS, then DOWN to next.
# Watches gs/ph transitions (gs=8 ph=0xf0 = versus-opts path), cfg block
# diffs at 0x801c1238+, fntrace (0x80129444/50 restore), gwatch 0x98.
import socket, json, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4636
START=0xfff7; CROSS=0xbfff; DOWN=0xffbf; UP=0xffef; LEFT=0xff7f; RIGHT=0xffdf
CFG=0x801c1200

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
    return (b[0],b[1],b[0x9b],b[0x9c]) if len(b)>=0xa0 else None

def press(btn,frames,slot=0):
    return cmd({"cmd":"press","slot":slot,"buttons":btn&0xffff,
                "frames":frames},tries=12,to=90)

def fntrace():
    return cmd({"cmd":"fntrace_dump"},tries=3,to=15).get('total',-1)

def gw98():
    d=cmd({"cmd":"gwatch_dump","count":400,"newest":1},tries=3,to=20)
    es=d.get('entries',[]) if isinstance(d,dict) else []
    return [e for e in es if e.get('addr')=='0x1F800098']

T0=time.time()
def log(*a): print('t=%5.0f'%(time.time()-T0),*a,flush=True)

# ------------------------------------------------------------- reach gs=11
log('waiting for title/menu ...')
while time.time()-T0<1200:
    s=st()
    if s is None: time.sleep(0.6); continue
    gs,ph,m,sub=s
    if gs==11: log('already in OPTIONS'); break
    if gs==5 and ph in (1,2):
        if ph==1: press(START,4); time.sleep(0.6); continue
        # mode menu: step DOWN to sel6 (sig (3,2) twice) then confirm
        seen32=False; ok=True
        for i in range(9):
            s=st()
            if not s or s[0]!=5: ok=False; break
            if (s[2],s[3])==(3,2) and not seen32:
                seen32=True; press(DOWN,12); time.sleep(0.9); continue
            if seen32: break
            press(DOWN,12); time.sleep(0.9)
        if not ok: time.sleep(0.5); continue
        for i in range(15):
            press(START,45); time.sleep(1.0)
            s=st()
            if s and (s[0]==11 or (s[0]==8 and s[1]==0xf0)):
                log('*** OPTIONS reached gs=%d ph=%02x ***'%(s[0],s[1])); break
            if s and s[0]==8: log('versus overshoot'); sys.exit(4)
        break
    if gs==8: log('versus/attract gs=8 — restart'); sys.exit(3)
    time.sleep(0.5)
else:
    log('TIMEOUT'); sys.exit(1)

time.sleep(1.0)
s=st(); log('enter state',s)
prev_cfg=rd(CFG,0x60); prev_st=s
seen_writes=set()

# ------------------------------------------------- row exploration
for row in range(14):
    s=st()
    if not s or s[0]!=11:
        log('row%d: left options space gs=%s — stopping'%(row,s)); break
    cfg=rd(CFG,0x60)
    cdif=[(i,prev_cfg[i],cfg[i]) for i in range(0x60) if prev_cfg[i]!=cfg[i]]
    if cdif: log('row%d cfg diffs: %s'%(row,' '.join('%02x:%02x>%02x'%(i,a,b) for i,a,b in cdif)))
    prev_cfg=cfg
    # bump counter: RIGHT x4 with holds
    for k in range(4):
        press(RIGHT,35); time.sleep(0.7)
    # commit row
    press(CROSS,35); time.sleep(1.2)
    s=st()
    if s and s[0]==8 and s[1]==0xf0:
        log('*** row%d -> gs=8 ph=0xf0 VERSUS-OPTS PATH ***'%(row))
        for w in range(6):
            time.sleep(2)
            ft=fntrace()
            w98=gw98()
            if ft or w98: log('  ft=%s gw98=%d'%(ft,len(w98)))
        # try to get back: START hold
        press(START,60); time.sleep(1.5)
        s=st(); log('post-vsopts state',s)
        if s and s[0]!=8: break
        continue
    if s and s[0]!=11:
        log('row%d: transitioned gs=%d ph=%02x sig=(%d,%d)'%(row,s[0],s[1],s[2],s[3]))
        ft=fntrace(); w98=gw98()
        log('  fntrace_total=%s gw98=%d'%(ft,len(w98)))
        if s[0]==5:
            log('back at title-ish; re-entering options next loop' if False else 'exited options; done')
            break
        # if gs==8 other ph, keep poking START to return
        press(START,50); time.sleep(1.0); continue
    # DOWN to next row (long hold)
    press(DOWN,45); time.sleep(1.0)
    s2=st()
    if s2 and s2[0]==11 and s2[1]!=s[1]:
        log('row%d: ph changed %d->%d'%(row,s[1],s2[1]))
    ft=fntrace()
    new98=[e for e in gw98() if e.get('seq') not in seen_writes]
    for e in new98: seen_writes.add(e.get('seq'))
    if ft or new98:
        log('row%d post: fntrace=%s new98=%d'%(row,ft,len(new98)))

log('final fntrace=%s'%fntrace())
log('done t=%.0f'%(time.time()-T0))
