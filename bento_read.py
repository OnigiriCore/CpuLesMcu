"""Offline AK APP2..5. Supply completed DMA arrays, not a live memory window."""
from struct import unpack
from fractions import Fraction
def rows(dump,app):
    if app not in (2,3,4,5) or len(dump)!=8192:raise ValueError('expected 8192-byte samples')
    raw=unpack('<2048I',dump)
    if app==3:return [v&255 for v in raw[:1024]]
    a,b=[[v&65535 for v in raw[i:i+1024]] for i in [0,1024]]
    out=[]
    for i in range(1023):
        period=(a[i+1]-a[i])%65536
        delay=(b[i]-a[i])%65536 if app!=4 else None
        if not period or (delay is not None and delay>=period):raise ValueError(('edge pairing',i))
        out.append((period,delay))
    return out

def reference(records,known_hz):
    if known_hz<=0 or len(records)!=1023:raise ValueError('incomplete reference')
    return Fraction(sum(t for t,_ in records),len(records))*known_hz
if __name__=='__main__':
    import argparse
    from pathlib import Path
    p=argparse.ArgumentParser()
    p.add_argument('app',type=int,choices=(2,3,4,5))
    p.add_argument('dump',type=Path)
    p.add_argument('--reference-hz',type=int)
    p.add_argument('--checked',action='store_true',help='Both required transfers complete, no overflow, ordered edges, periods below 65536 ticks')
    a=p.parse_args()
    if not a.checked:p.error('Check transfer and timing preconditions first')
    data=rows(a.dump.read_bytes(),a.app)
    if a.reference_hz is not None:
        if a.app!=4:p.error('reference uses APP4')
        print('estimated T1 tick Hz',float(reference(data,a.reference_hz)))
    else:
        for i,v in enumerate(data):print(i,v)
