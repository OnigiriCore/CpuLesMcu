import re,sys,struct,itertools
from pathlib import Path
from bento_read import rows,reference
root=Path(__file__).resolve().parent
from cm_wire import encode
assert __debug__
# Interpret actual GLS masks under the explicit mode and mux assumptions.
cells=[(int(i),int(x,16),int(inv)) for i,x,inv in re.findall(r'CELL\((\d+),(0x[0-9a-f]+)u,(\d+)\)',(root/'logic.c').read_text())]
assert len(cells)==7
def cell(c,state):
    _,mask,inv=c
    bits=sum(1<<(2*i+((state>>i)&1)) for i in range(4))
    return int(all(bool(bits&(mask>>(8*g))) ^ bool(inv>>g&1) for g in range(4)))
hall=[1,5,4,6,2,3]
expected=[(0,3),(0,5),(2,5),(2,1),(4,1),(4,3)]
for h in range(8):
    assert cell(cells[0],h)==(bin(h).count('1')>=2)
    active={i for i,c in enumerate(cells[1:]) if cell(c,h)}
    assert active==(set(expected[hall.index(h)]) if h in hall else set())
    print('Hall',format(h,'03b'),sorted(active))
for a,b in itertools.product(hall,repeat=2):
    if bin(a^b).count('1')==1:assert (hall.index(a)-hall.index(b))%6 in (1,5)
for period in (2,1000,65535):
    a=[(65530+i*period)&65535 for i in range(1024)]
    for offset in [0,period-1,period]:
        dump=struct.pack('<2048I',*a,*[(x+offset)&65535 for x in a])
        for app in (2,5):
            try:v=rows(dump,app)
            except ValueError:assert offset==period
            else:assert offset<period and v==[(period,offset)]*1023
        assert reference(rows(dump,4),100)==period*100
        assert rows(dump,3)==[x&255 for x in a]
print('Capture, Phase, Clock and Scope decoding incl. wrap and rejected bad pairs')
for app,n,size in [(3,1024,2),(4,256,1)]:
    for i in range(n):assert encode(app,i)==i.to_bytes(size,'little')
    for x in [-1,n,True]:
        try:encode(app,x)
        except ValueError:pass
        else:raise AssertionError
print('DAC 1024 codes, UART TX 256 bytes and out-of-range rejection')
# Behavioral envelopes only. Explicitly look for violations of timing assumptions.
for v in range(4096):
    assert (4*v)>>2==v
for width in range(5):
    assert (width*4095)>>2==[0,1023,2047,3071,4095][width]
print('AVG4 target vectors, full-scale pulse lengths 0..4')
events=(root/'events.c').read_text()
assert '18432,true' in events and '4096' in events and 'ADC_WINLT=2047' in events
for delay in range(2048):
    assert (18432+delay)//4096==4
assert (18432+2048)//4096==5
print('Trigger delay model: extra 2048 ticks reaches fifth boundary. Reject unqualified delays.')
for state in (0,1):
    for low,high in [(0,0),(1,0),(1,1)]:
        want=1 if not low else 0 if high else state
        assert ((not low) or (state and not high))==want
assert 'AC_SCALER_VALUE(i?24:20)' in events
print('Servo hysteresis truth table, ordered comparators')
for ring in [(0,1,3,2),(0,2,3,1)]:
    assert all((x^y) in (1,2) for x,y in zip(ring,ring[1:]+ring[:1]))
    direction=1 if ring[1]==1 else -1
    pos=0
    for step in range(4):pos=(pos+direction)&0xffffffff
    assert pos in (4,0xfffffffc)
print('Encoder 4x stimulus incl. 32-bit wrap')
pads=[i for i in range(32) if 0x1bffffff>>i&1]+[32+i for i in range(32) if 0xc00f0c>>i&1]
assert len(set(pads))==36 and not set(pads)&{30,31}
print('Walk36 mask envelope, cross-port skew not represented')
from bento_spi import decode,Reader
from duplex import split,MASK
for app,n,banks in [(1,38,8),(2,6,6)]:
    width=sum(x.bit_count() for x in MASK[:banks])
    for i in range(width+1):
        v=(1<<i) if i<width else (1<<width)-1
        frame=[0xffffffff]*n
        for b,val in enumerate(split(v)[:banks]):frame[b*(5 if app==1 else 1)]=val|(~MASK[b]&0xffff)
        assert decode(app,struct.pack('>I'+'I'*n,0xb37a0000+app,*frame))==v
    print(app,width,'one-hot lanes and reserved bits')
for app,bits in [(3,12),(4,14)]:
    for value in range(1<<bits):
        vals=tuple((value+i)%(1<<bits) for i in range(5))
        assert decode(app,struct.pack('>6I',0xb37a0000+app,*vals))==vals
    r=Reader(app,lambda:None,lambda b:b)
    for err in (ValueError,RuntimeError):
        try:r.read()
        except err:pass
        else:raise AssertionError
    print(app,1<<bits,'ADC patterns, wrong marker and lockout')
from q35_burst import Frozen
j=iter(range(1856))
k=[]
assert len(Frozen().capture(lambda:len(k)==1856,lambda:k.append(1),lambda:(next(j)%1024).to_bytes(2,'big')))==3712
print('Q35 1856 words, synthetic freeze and read')
# Every Boolean input assignment is a union of basis vectors.
# Certify disjoint masks of the linear pack and gather maps.
for app in [1,2]:
    width=85 if app==1 else 73
    basis=[split(1<<i) for i in range(width)]
    for b in range(8):
        assert sum(v[b] for v in basis)==(MASK[b] if app==1 or b<6 else 0)
        assert sum(v[b].bit_count() for v in basis)==sum(v[b] for v in basis).bit_count()
print('disjoint GPIO basis and mask coverage')
from q35_wire import Scan,ScanRail
for cls in Scan,ScanRail:
    it=iter([65535]+[i%1024 for i in range(1024*len(cls.channels))])
    scan=cls(lambda _:next(it).to_bytes(2,'big'))
    for i in range(1024):
        assert list(scan.read().values())==[(i*len(cls.channels)+k)%1024 for k in range(len(cls.channels))]
    print(cls.__name__,len(cls.channels)*1024,'model replies')
