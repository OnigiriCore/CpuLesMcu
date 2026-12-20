"""Read a frozen Burst64. No GPIO or SPI I/O on import."""
from q35_wire import ScanRail
import csv
from pathlib import Path
WORDS=29*64

def decode(raw):
    if len(raw)!=WORDS*2:
        raise ValueError('need exactly 3712 bytes, reset both ends')
    values=[int.from_bytes(raw[k:k+2],'big') for k in range(0,len(raw),2)]
    if max(values)>1023:
        raise ValueError('out-of-range ADC code, reset both ends')
    return [dict(zip(ScanRail.channels,values[i:i+29],strict=True)) for i in range(0,WORDS,29)]

class Frozen:
    """Create once per reset. Inactive inputs must already be held at idle."""
    def __init__(self):
        self.used=False
    def capture(self,done,trigger,step_read):
        if self.used:raise RuntimeError('reset both ends')
        self.used=True
        if done():raise RuntimeError('stale DONE')
        for n in range(WORDS):
            trigger() # one RD4 pulse, then wait for end of slot
            if bool(done())!=(n==WORDS-1):raise RuntimeError('unexpected DONE, reset')
        buf=bytearray()
        for _ in range(WORDS):
            if not done():raise RuntimeError('lost DONE')
            pair=step_read() # one RD6 pulse, wait, one 16-clock SPI transaction
            if not isinstance(pair,bytes) or len(pair)!=2:raise ValueError('short SPI word')
            buf.extend(pair)
        if not done():raise RuntimeError('lost DONE')
        decode(buf)
        return bytes(buf)

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('input',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--vdd',type=float,required=True,help='measured VDD in volts')
    args=parser.parse_args()
    data=decode(args.input.read_bytes())
    for r in data:r['rail_V_est']=round(ScanRail.volts(r['VDDIO2_DIV10'],args.vdd),5)
    with args.output.open('x',newline='') as f:
        writer=csv.DictWriter(f,list(data[0]))
        writer.writeheader()
        writer.writerows(data)
