"""Discrete events on the CM RAM image after executing the linked initialization.
The DMA model is limited to byte/halfword, unit stride and one beat or one block.
No physics or timing claims. See VALIDATION.md for the timing envelope.
"""
import struct
from random import Random

TC, ADC, DAC = 0x42003000, 0x42004400, 0x42005400


def require(ok, case):
    if not ok:
        raise ValueError(case)


class DMA:
    def __init__(self, cpu, triggers, root):
        self.cpu = cpu
        self.channels = {src:(i, act) for i, src, act in triggers}
        self.state = {i:[root+16*i, 0] for i, _, _ in triggers}

    def event(self, src):
        i, act = self.channels[src]
        address, pos = self.state[i]
        if not address:
            return False
        ctrl, count, a, b, nxt = struct.unpack("<HHIII", self.cpu.mem_read(address, 16))
        require(ctrl&1 and count and act in (0,2) and not ctrl&~0xd01, "unsupported DMA")
        width = 1 << ((ctrl >> 8)&3)
        for _ in range(count if act==0 else 1):
            x = a-(count-pos)*width if ctrl&0x400 else a
            y = b-(count-pos)*width if ctrl&0x800 else b
            self.cpu.mem_write(y, bytes(self.cpu.mem_read(x,width)))
            pos += 1
        self.state[i] = [nxt,0] if pos==count else [address,pos]
        return True


def run(n, cpu, sym, rd, triggers, root):
    rng = Random(0x9253+n)
    dma = DMA(cpu,triggers,root)
    if n==5:
        for trial in range(256):
            order = list(range(4))
            rng.shuffle(order)
            for i in order:
                period = rng.randint(2,65535)
                high = rng.randrange(1,period)
                pair = struct.pack("<HH", period,high)
                cpu.mem_write(TC+i*1024+28,pair)
                dma.event(22+i*3)
                require(cpu.mem_read(sym["capture"]+4*i,4)==pair, (trial,i))
        for i in range(4):
            require(rd(sym["overflow"]+i,1)==0,"false wrap")
            require(dma.event(21+i*3) and not dma.event(21+i*3),"one shot")
            require(rd(sym["overflow"]+i,1)==1,"missing wrap")
        print("VIRTUAL 1024 PPW transfers, four sticky overflow markers")
    if n==6:
        step = rd(TC+28,2)+1
        delay = rd(TC+0x41c,2)+1
        threshold = rd(ADC+14,2)
        # Start of window conversion to effective STOP must be strictly
        # between the 4th and 5th later timer triggers.
        require(4*step < delay < 5*step, "post-trigger delay")
        limit = 5*step-delay
        require(limit==2048,"timing budget changed")
        for cross in range(80):
            for latency in (0, 1, 640, 1024, limit-1, limit+1):
                stop = cross*step + latency + delay
                cpu.mem_write(TC+5,b"\0")
                cpu.mem_write(sym["ring"],b"\xff"*32)
                dma = DMA(cpu,triggers,root)
                trace=[]
                while len(trace)*step < stop:
                    k=len(trace)
                    value = 2047-cross+1+k
                    if k>cross:
                        value = 2050+k if cross%2 else k
                    trace.append(value)
                    cpu.mem_write(ADC+36,struct.pack("<H",value))
                    dma.event(36)
                require(next(i for i,x in enumerate(trace) if x>threshold)==cross,"threshold")
                require(dma.event(25) and rd(TC+5,1)==64,"timer didn't stop")
                require(not dma.event(25),"unexpected repeat")
                raw=list(struct.unpack("<16H",cpu.mem_read(sym["ring"],32)))
                head=dma.state[0][1]
                ordered=raw[head:]+raw[:head]
                require(ordered==([65535]*16+trace)[-16:],"ring layout")
                post=len(trace)-cross-1
                require(post==(4 if latency<limit else 5),"late stop classification")
        print("VIRTUAL 400 recorder cases and 80 counterexamples past 2048 GCLK cycles")
    if n==8:
        expected=struct.unpack("<16H",cpu.mem_read(sym["pattern"],32))
        for k in range(4096):
            dma.event(22)
            require(rd(DAC+8,2)==expected[k%16],("DAC block",k))
        print("VIRTUAL 4096 DAC beats, 256 wraps")
    if n==3:
        lo,hi=(rd(0x4200500c+i,1)+1 for i in range(2))
        even,odd=(rd(0x42005c08+4*i)>>24 for i in range(2))
        q=ref=0
        for x in [*range(4096),*reversed(range(4096)),*(rng.randrange(4096) for _ in range(8192))]:
            s=(even >> int(x>=lo*64)) & 1
            r=(odd >> int(x>=hi*64)) & 1
            require(not s*r,"forbidden latch state")
            q=s or (q and not r)
            ref=True if x<1344 else False if x>=1600 else ref
            require(q==ref,("hysteresis",x))
        print("VIRTUAL 16384 discrete comparator states")
    if n==7:
        period=rd(TC+28,2)+1
        for gap in range(1,16001):
            if gap==period:
                continue
            require((gap<period)==(gap<8000),"expiry")
        print("VIRTUAL 15999 deadline comparisons, simultaneous expiry excluded")
    if n==9:
        modulus=1+rd(TC+27,1)
        delay=1+rd(TC+0x41e,2)
        length=1+rd(TC+0x41c,2)
        require((modulus,delay,length-delay)==(4,2000,3000),"divider")
        # TC0 keeps counting in hardware. The reference ignores a fifth
        # edge while busy. Show the resulting phase error explicitly.
        edges=[100,200,300,400,401,6000,6100,6200,6300]
        def starts(ignore):
            free=idx=0
            for t in edges:
                if ignore and t<free:
                    continue
                idx=(idx+1)%modulus
                if idx==0 and t>=free:
                    free=t+length
                    yield t
        require(list(starts(False))==[400,6200] and list(starts(True))==[400,6300],
                "busy counterexample")
        for extra in range(128):
            cpu.mem_write(TC+20,bytes([extra%modulus]))
            require(dma.event(25) and rd(TC+20,1)==0,"divider resync")
            phase=rd(TC+20,1)
            for j in range(4):
                phase=(phase+1)%modulus
                require((phase==0)==(j==3),"early restart")
        print("VIRTUAL old busy phase error 6300 -> 6200, 128 corrected sequences outside sync window")
