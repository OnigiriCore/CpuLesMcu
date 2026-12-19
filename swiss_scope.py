"""Offline Logic 2 check for a specific three-frame bench exercise."""
from pathlib import Path
import sys
from saleae_check import CHANNELS, load, need
from swiss import encode

# Channel order: CSn, SCK, MOSI, GPIO0, GPIO8, PWM1, PWM2, ...
CHANNELS.update(ck_spi=7, q35_spi=9, ak_spi=11)
patterns = [
    (0x0100, (1, 3, 5, 7, 2, 6)),
    (0x0001, (7, 5, 3, 1, 6, 2)),
    (0x0101, (4, 2, 6, 3, 5, 1)),
]
frames = [encode(g, *(x*8192 for x in duty)) for g,duty in patterns]

def check(rows,n):
    need(rows[0][1][:2]==(1,0), "capture must start deselected with SCK low")
    captures=[]
    bits=[]
    for (_,p),(t,v) in zip(rows,rows[1:]):
        if p[0]!=v[0]:
            need(not p[1] and not v[1],"CS edge at active clock")
            if not v[0]:
                bits=[]
            else:
                k=len(captures)
                need(k<3 and len(bits)==128, "wrong frame count or length")
                need(int(''.join(bits),2).to_bytes(16,'big')==frames[k],"MOSI mismatch")
                captures.append(t)
        elif p[1]!=v[1]:
            need(not v[0],"clock outside frame")
            if v[1]:
                need(v[2]==p[2],"MOSI changed on rising clock")
                bits.append(str(int(v[2])))
    need(len(captures)==3 and rows[-1][1][:2]==(1,0),"expect exactly three complete frames")
    for i,start in enumerate(captures):
        end=next((t for t,v in rows if t>start and not v[0]),rows[-1][0])
        need(end-start>=20000,"hold CS high for at least 20 ms after each frame")
        sample=[v for t,v in rows if start+500<=t<end]
        g,duties=patterns[i]
        need(sample and all(v[3:5]==(g&1,g>>8) for v in sample),"GPIO mismatch")
        for j in range(n):
            pin=5+j
            edges=[(t,v[pin]) for (a,p),(t,v) in zip(rows,rows[1:])
                   if start+5000<t<end and p[pin]!=v[pin]]
            if edges and edges[0][1]==0: edges=edges[1:]
            need(len(edges)>=7,"need three complete PWM cycles per channel")
            for k in range(0,len(edges)-2,2):
                t0,t1,t2=(x[0] for x in edges[k:k+3])
                if n==4:
                    need(abs((t2-t0)/1024-1)<0.05,"Q35 period outside bench tolerance")
                need(abs((t1-t0)/(t2-t0)-duties[j]/8)<0.01,
                     f"frame {i+1} PWM{j+1} duty outside one percentage point")
    print("PASS: 3 MOSI frames, GPIO0 and GPIO8, steady PWM duties",n)

if __name__=='__main__':
    if sys.argv[1:]==['vectors']:
        for f in frames: print(f.hex(' ',2))
    elif len(sys.argv)==3 and sys.argv[1] in ('q35','ck','ak'):
        name=sys.argv[1]+'_spi'
        check(load(Path(sys.argv[2]),name),CHANNELS[name]-5)
    else:
        raise SystemExit("swiss_scope.py vectors | q35|ck|ak capture.csv")
