"""Swiss independent bench profiles. No physical I/O on import."""
ADC=[f'R{bank}{i}' for bank,n in zip("ABCEF",[8,6,3,3,8]) for i in range(n)]
MASK=(255,63,103,223,7,255)
PINS=[f'R{chr(65+b)}{i}' for b,m in enumerate(MASK) for i in range(8) if m>>i&1]

def pattern(states):
    """256 samples of a 37-bit digital pattern, D0 = RA0."""
    if len(states)!=256: raise ValueError('256 rows required')
    data=bytearray(1536)
    for t,x in enumerate(states):
        if type(x)!=int or not 0<=x<1<<37: raise ValueError('37-bit unsigned')
        for i,p in enumerate(PINS):
            data[t*6+ord(p[1])-65]|=((x>>i)&1)<<int(p[2])
    return bytes(data)

def pwm(duty,phase=None):
    """Duty in 1/256 units, including full-on 256. Phase in ticks."""
    if phase is None: phase=[0]*37
    for v,lim in [(duty,256),(phase,255)]:
        if len(v)!=37 or any(type(x)!=int or not 0<=x<=lim for x in v):
            raise ValueError('37 integer values per vector within range')
    return pattern([sum(int(((t-p)&255)<d)<<i for i,(d,p) in enumerate(zip(duty,phase))) for t in range(256)])

class Scan:
    """Create once after reset. exchange() performs ONE 16-clock CS pulse
    and observes the required CS-high delay before returning."""
    channels=tuple(ADC)
    def __init__(self,exchange):
        self.exchange=exchange
        self.primed=False
        self.failed=False
    def read(self):
        if self.failed: raise RuntimeError("reset both ends")
        self.failed=True
        def word():
            b=self.exchange(bytes(2))
            if len(b)!=2: raise ValueError("short transfer")
            return int.from_bytes(b,'big')
        if not self.primed:
            if word()!=65535: raise ValueError('missing reset marker')
            self.primed=True
        readings={p:word() for p in self.channels}
        if max(readings.values())>1023: raise ValueError('invalid ADC word')
        self.failed=False
        return readings

if __name__=='__main__':
    import argparse
    from pathlib import Path
    ap=argparse.ArgumentParser()
    ap.add_argument('name',choices=['ramp','walk','off'])
    ap.add_argument('output',type=Path)
    args=ap.parse_args()
    data={'ramp':pwm([i*256//36 for i in range(37)],[i*7%256 for i in range(37)]),
          'walk':pattern([1<<(i%37) for i in range(256)]),'off':bytes(1536)}
    with args.output.open('xb') as f: f.write(data[args.name])

class ScanRail(Scan):
    channels=tuple(ADC)+('VDDIO2_DIV10',)
    @staticmethod
    def volts(code, vref):
        if type(code)!=int or not 0<=code<=1023 or not 1.8<=vref<=5.5:
            raise ValueError('expected 10-bit code and measured VDD in volts')
        return code*10*vref/1024
