"""Read-only AK io.c transport. Caller supplies RF7 timing and a dedicated SPI link."""
from struct import unpack
from duplex import MASK,join
def decode(app,raw):
    n={1:38,2:6,3:5,4:5}[app]
    if len(raw)!=4*(n+1): raise ValueError('length')
    marker,*v=unpack('>'+str(n+1)+'I',raw)
    if marker!=0xb37a0000+app: raise ValueError('wrong image or alignment')
    if app==1:return join(v[::5])
    if app==2:return join(v+[0,0])
    if any(x>=(1<<(12 if app==3 else 14)) for x in v):raise ValueError('ADC format')
    return tuple(v)

class Reader:
    def __init__(self,app,trigger_and_wait,exchange):
        self.n={1:156,2:28,3:24,4:24}[app]
        self.app,self.pulse,self.exchange=app,trigger_and_wait,exchange
        self.lock=False
    def read(self):
        if self.lock:raise RuntimeError('reset both ends')
        self.lock=True
        self.pulse()
        value=decode(self.app,self.exchange(bytes(self.n)))
        self.lock=False
        return value
