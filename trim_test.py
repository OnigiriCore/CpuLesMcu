from trim import *
from random import Random
assert __debug__ and len(pins)==37
for space in [fixed,joint]:
    # On each interval the nearest relative-error quantizer peaks at the harmonic mean.
    keys=space[0]
    points=[F(245),F(255)]+[F(2*a*b,256*(a+b)) for a,b in zip(keys,keys[1:]) if 245<=F(2*a*b,256*(a+b))<=255]
    worst=max((abs(fit(x,space)[2]),float(x)) for x in points)
    print("worst ppm, baseline Hz",worst)
    for h in [245,247,250,253,255]:print(h,fit(h,space))
r=Random(37)
for n in range(256,321):
    w=[0,256,128]+[r.randrange(257) for _ in range(34)]
    p=[r.randrange(256) for _ in range(37)]
    data=encode(n,w,p)
    assert len(data)==6*n and all(not x&~MASK[i%6] for i,x in enumerate(data))
    for (b,m),v,q in zip(pins,w,p):
        actual=[bool(x&m) for x in data[b::6]]
        assert abs(sum(actual)*256-n*v)<=128
        if 0<v<256:
            edges=[i for i in range(n) if actual[i] and not actual[i-1]]
            assert len(edges)==1 and abs(edges[0]*256-n*q)<=128
for x in [244,256,0]:
    try: fit(x)
    except ValueError:continue
    raise AssertionError
print('65 grids x 37 pins OK')
