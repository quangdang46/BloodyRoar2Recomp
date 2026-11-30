#!/usr/bin/env python3
# load_probe.py — drive :PORT to gs=11 menu_a -> memcard_file_flow(0) -> LOAD,
# on a card carrying fabricated 'BESLES-01722BR2' dirent+payload.
# Watches card_txn_dump for reads of file frames (64+) and dlg_state.
import socket, json, sys, time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 4641
START=0xfff7; CROSS=0xbfff; TRI=0xefff; DOWN=0xffbf; UP=0xffdf
CONFIRM=0xff1f  # ~0xe0 dpad cluster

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
    b=rd(0x1f800000,8)
    return (b[0],b[1]) if len(b)>=2 else (None,None)

def press(btn,frames,slot=0):
    return cmd({"cmd":"press","slot":slot,"buttons":btn&0xffff,"frames":frames},tries=12,to=90)

T0=time.time()
def log(*a): print('t=%5.0f'%(time.time()-T0),*a,flush=True)

def find_desc():
    for base in range(0x801FF000,0x80201000,0x400):
        d=rd(base,0x400)
        i=d.find(bytes.fromhex('98051680'))
        if i>=0:
            desc=base+i-0xc
            dd=rd(desc,0x24)
            if len(dd)>=0x0a:
                return desc, dd[3], int.from_bytes(dd[8:10],'little')
    return None,None,None

def txns():
    r=cmd({"cmd":"card_txn_dump"},tries=3,to=15)
    return r.get('entries',[])

# ---- 1. reach mode menu (gs=5 ph=2) from attract/title
log('waiting title/menu ...')
menu=False
for _ in range(600):
    gs,ph=st()
    if gs==5 and ph==2: log('MODE MENU'); menu=True; break
    if gs==5 and ph==1: press(START,4); time.sleep(0.5)
    elif gs==6: press(0xbfff,30); time.sleep(0.8)   # CROSS skips attract -> title
    else: time.sleep(0.5)
if not menu: log('TIMEOUT menu'); sys.exit(1)

# ---- 2. sel7 = SAVE MANAGER: DOWN x6 then hold START
for i in range(6):
    press(DOWN,12); time.sleep(0.5); log('down',i+1,'gs/ph',st())
press(START,50); time.sleep(1.5)
gs,ph=st(); log('after sel7 gs/ph',gs,ph)

# ---- 3. gs=11 sub3 menu_a: find the memcard/SAVE row. cursor via TRI(up)/CROSS(down),
#         confirm via dpad cluster. Try: press CONFIRM on current row first (sel1?).
# We don't know cursor start; sweep: press CONFIRM, check for flow; else move.
for attempt in range(8):
    gs,ph=st(); log('menu_a attempt',attempt,'gs/ph',gs,ph)
    if gs!=11: break
    press(CONFIRM,20); time.sleep(1.0)
    # check if memcard_file_flow started: gs drops to 5 or desc appears
    gs2,ph2=st()
    d,ds,cur=find_desc()
    log('  -> gs/ph',gs2,ph2,'desc_state',ds,'cursor',cur)
    if d is not None or gs2!=11:
        log('FLOW ENTERED'); break
    press(CROSS,12); time.sleep(0.6)  # cursor down to next row

# ---- 4. inside memcard_file_flow(0) card manager: 4 items.
# dlg_state 0x10=select, 0x11=confirm. Items order unknown; LOAD likely first.
# Navigate: watch desc cursor, press CONFIRM on each until 'LOADING' msg or reads hit.
for attempt in range(10):
    gs,ph=st()
    d,ds,cur=find_desc()
    e=txns()
    file_reads=[x for x in e if x['cmd']=='0x52' and int(x['sector'],16)>=0x40]
    log('flow attempt',attempt,'gs/ph',gs,ph,'dlg',ds,'cur',cur,'file_reads',len(file_reads))
    if file_reads:
        log('!!! FILE READS DETECTED — load path opened fabricated file')
        for x in file_reads[-8:]: log('  txn',x['txn_seq'],x['sector'],x['end_reason'])
        break
    press(CONFIRM,20); time.sleep(1.2)

# ---- 5. keep watching 60s for copy/decompress + record apply
for i in range(40):
    time.sleep(1.5)
    e=txns()
    fr=[x for x in e if x['cmd']=='0x52' and int(x['sector'],16)>=0x40]
    gs,ph=st()
    if i%8==0: log('watch',i,'gs/ph',gs,ph,'file_reads',len(fr),'last_txn',e[-1]['txn_seq'] if e else '-')
log('done')
