"""Replay this XC8 build's PIC18 instructions through first SLEEP.
The peripheral model has only SFR readback and DMASELECT banking.
It does not generate clocks, transfers, voltage or asynchronous events.
Unsupported instructions fail. Run with Python 3, assertions enabled.
"""
from pathlib import Path
import re, sys

if not __debug__:
    raise SystemExit("Assertions required")
directory=Path(sys.argv[1])
listing=(directory/'native.dis').read_text()
mapping=(directory/'native.map').read_text()
def sym(name):
    return int(re.search(r'^_'+name+r'\s+\S+\s+([\dA-Fa-f]+)',mapping,re.M)[1],16)
ins={}
for line in listing.splitlines():
    m=re.match(r'^\s*([a-f0-9]+):\s+((?:[a-f0-9]{2} )+)\s*\t(\w+)\s*(.*)',line)
    if m:
        ins[int(m[1],16)]=(len(m[2].split()),m[3],m[4].split(', '))

def replay(cs=1,sck=0,rail=1,drop=None):
    mem=bytearray(65536)
    mem[0x150]=cs<<5
    mem[0x151]=sck<<1
    mem[0x10e]=rail<<5
    dma=[bytearray(256) for _ in range(4)]
    unlock=[]
    def bank(a):
        return dma[mem[0xe7]] if 0xe8<=a<=0xfe else mem
    def read(a):
        return bank(a)[a]
    def write(a,v):
        if a==drop: return
        if a==0xb4:
            unlock.append(v)
            if v in (85,170): return  # key bytes are not readable register bits
        bank(a)[a]=v & 255
    pc=bsr=w=fsr=0
    stack=[]
    for step in range(900000):
        length,op,argv=ins[pc]
        pc+=length
        if op=='sleep':
            assert mem[0x4f2]&128 and not stack
            assert ins[pc][1]=='bra' and int(ins[pc][2][0],0)==pc-length
            return mem,dma,unlock,step
        if op=='return':
            pc=stack.pop()
            continue
        x=int(argv[0],0)
        if op=='movlb': bsr=x
        elif op=='movlw': w=x
        elif op=='lfsr':
            assert x==0
            fsr=int(argv[1],0)
        elif op=='movff': write(int(argv[1],0),read(x))
        elif op=='call':
            stack.append(pc)
            pc=x
        elif op in ('bra','goto'): pc=x
        elif op=='bnz':
            if not mem[0x4d8]&4: pc=x
        else:
            if op in ('andlw','xorlw'):
                w=w&x if op=='andlw' else w^x
                mem[0x4d8]=(mem[0x4d8]&~4)|((w==0)<<2)
                continue
            assert argv[-1] in ('b','a')
            addr=x+256*(bsr if argv[-1]=='b' else (5 if x<0x60 else 4))
            v=w if addr==0x4e8 else read(addr)
            if op=='movwf': write(addr,w)
            elif op=='setf': write(addr,255)
            elif op=='clrf':
                if addr==0x4ee:
                    write(fsr,0)
                    fsr+=1
                else: write(addr,0)
                mem[0x4d8]|=4
            elif op=='bsf': write(addr,v|(1<<int(argv[1],0)))
            elif op in ('btfsc','btfss'):
                if bool(v&(1<<int(argv[1],0)))==(op=='btfss'): pc+=ins[pc][0]
            else:
                status=mem[0x4d8]
                if op=='movf': val=v
                elif op=='xorwf': val=w^v
                elif op=='iorwf': val=w|v
                elif op=='decf': val=v-1
                elif op in ('addwf','addwfc'): val=v+w+((status&1) if op=='addwfc' else 0)
                else: raise ValueError((op,argv))
                if op in ('addwf','addwfc','decf'):
                    status=(status&~1)|int(val>=0 if op=='decf' else val>255)
                val&=255
                mem[0x4d8]=(status&~4)|((val==0)<<2)
                if argv[1]=='w' or addr==0x4e8: w=val
                else: write(addr,val)
    raise ValueError("Idle not reached")

mem,dma,keys,steps=replay()
ready=sym('swiss_ready')
base=sym('frame')
assert mem[ready]==1 and keys==[85,170,1]
assert mem[0x14a:0x14c]==bytes(2) and mem[0x149]==0xe7 and mem[0x14d]==0xfc
assert mem[0x84:0x87]==bytes([128,68,1])
assert mem[0x26a:0x26d]==bytes([9,10,5])
assert mem[0x225:0x227]==bytes([15,14]) and mem[0x20c:0x20e]==bytes([17,16])
for p in [0x460,0x46f]:
    assert mem[p+1:p+5]==bytes([2,12,255,255]) and mem[p+9]==128
for n,(src,dst,ss,ds,mode,irq) in enumerate([
        (128,base,1,16,64,52),(base+12,0x142,2,2,66,37),
        (base+2,0x46e,4,4,130,25),(base+6,0x47d,4,4,130,33)]):
    d=dma[n]
    assert d[0xfb:0xff]==bytes([192,mode,0,irq])
    assert int.from_bytes(d[0xf8:0xfb],'little')==src
    assert int.from_bytes(d[0xef:0xf1],'little')==dst
    assert int.from_bytes(d[0xf6:0xf8],'little')==ss
    assert int.from_bytes(d[0xed:0xef],'little')==ds
print("Idle reached after",steps,"instructions. Four DMA descriptors and output setup match.")
for case in [dict(cs=0),dict(sck=1),dict(rail=0),dict(drop=0x26a),dict(drop=0xfe),dict(drop=0xb4)]:
    m,_,_,_=replay(**case)
    assert m[ready]==0 and m[0x148:0x14c]==bytes([255]*4) and m[0x14d]==255
    print("Passive on",case)
