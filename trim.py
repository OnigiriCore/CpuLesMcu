"""Calibrate once from baseline rising edges. No hardware I/O."""
from fractions import Fraction as F
from pathlib import Path
from bisect import bisect_left
MASK=(255,63,103,223,7,255)
pins=[(b,1<<k) for b,m in enumerate(MASK) for k in range(8) if m>>k&1]
def options(last):
    opts={}
    for n in range(256,last+1):
        for t in range(196,257):
            opts.setdefault(n*t,(n,t))
    return sorted(opts),opts
fixed=options(256)
joint=options(320)
def fit(hz,space=joint):
    hz=F(hz)
    if not 245<=hz<=255: raise ValueError('Baseline outside test range 245..255 Hz')
    keys,opts=space
    target=hz*256
    i=bisect_left(keys,target)
    d=min(keys[max(0,i-1):i+1],key=lambda x:(abs(target/x-1),opts[x]))
    return (*opts[d],float((target/d-1)*1000000))
def encode(n,duty,phase=None):
    """37 widths 0..256 and phases 0..255 in original grid units."""
    if type(n)!=int or not 256<=n<=320:raise ValueError('rows')
    if phase is None:phase=[0]*37
    for v,lim in [(duty,256),(phase,255)]:
        if len(v)!=37 or any(type(x)!=int or not 0<=x<=lim for x in v):raise ValueError('vector')
    buf=bytearray(n*6)
    for (bank,bit),w,p in zip(pins,duty,phase):
        first=(p*n+128)//256
        for t in range((w*n+128)//256):
            buf[6*((first+t)%n)+bank]|=bit
    return bytes(buf)
if __name__=='__main__':
    import argparse
    a=argparse.ArgumentParser()
    a.add_argument('periods',type=int)
    a.add_argument('elapsed_ns',type=int)
    a.add_argument('--fixed',action='store_true')
    args=a.parse_args()
    if args.periods<1 or args.elapsed_ns<1:a.error('positive values required')
    n,t,e=fit(F(args.periods*10**9,args.elapsed_ns),fixed if args.fixed else joint)
    Path('trim.h').write_text(f'#define TRIM_ROWS {n}\n#define TRIM_TICKS {t}\n')
    Path('probe.bin').write_bytes(encode(n,[128]+[0]*36))
    print(f'N={n} ticks={t} bytes={6*n} residual={e:+.3f} ppm')
