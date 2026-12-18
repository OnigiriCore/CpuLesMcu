"""Synthetic regression vectors. Time is in microseconds until CSV export.
These files are expected responses plus inputs, never hardware measurements.
"""
import csv
import json
import math
import struct
import sys
from pathlib import Path
from saleae_check import CHANNELS, check, load, ring, need
from bench_io import frame


def timed(initial, events, end):
    state=list(initial)
    result=[(0,tuple(state))]
    for t,i,v in sorted(events):
        need(0<t<end and state[i]!=v,"bad stimulus")
        state[i]=v
        if t==result[-1][0]:
            result.pop()
        result.append((t,tuple(state)))
    return result+[(end,tuple(state))]


def scenarios(root):
    yield "tiny", [(0,(0,0,1,0,1)),(100,(0,0,0,0,1)),(200,(0,1,0,0,1)),
                   (300,(1,1,0,1,0)),(400,(1,1,1,0,1)),(500,(1,1,0,0,1)),
                   (600,(0,1,0,0,1)),(700,(1,1,0,1,0)),(800,(1,0,0,0,1)),
                   (900,(1,1,0,0,1)),(1000,(0,1,0,0,1))], {}
    for n in (1,8):
        events=[(50,0,1),(120,1,1),(170,1,0),(200,0,0),(250,0,1),(270,0,0)]
        for j in range(n):
            events += [(100,2+j,1),(121+j/4,2+j,0),(300,2+j,1),(325,2+j,0)]
        yield "arm" if n==1 else "arm8",timed([0]*(2+n),events,350),{}
    yield "current",timed([0,0],[(100,1,1),(120,0,1),(122,1,0),(150,0,0),
                                 (200,1,1),(225,1,0)],300),dict(period=100)
    for n,unit in ((1,128000),(8,8000)):
        events=[(100,0,1),(200,0,0),(unit/2,0,1),(2*unit,0,0),(3*unit,0,1)]
        for j in range(1,n+1):
            events += [(101,j,1),(1.5*unit,j,0),(3*unit+1,j,1),(4*unit,j,0)]
        yield "cm7" if n==1 else "lease",timed([0]*(n+1),events,5*unit),{}
    events=[]
    for t in (1000,2000,3000,4000,5000,90000,91000,92000,93000):
        events.extend([(t,0,1),(t+100,0,0)])
    for t in (4000,93000):
        events.extend([(t,2,1),(t+32000,1,1),(t+80000,1,0),(t+80000,2,0)])
    yield "divide",timed([0]*3,events,180000),{}
    events=[]
    for i in range(4):
        step=1000*(i+1)
        for j in range(4):
            events.extend([(100+j*step,i,1),(100+j*step+step/4,i,0)])
    yield "capture",timed([0]*4,events,15000),{}
    events=[]
    for j,data in enumerate((1,2,3,0)):
        t=100+j*5000
        events.append((t,0,0))
        bits=frame("stream",82,data,pads=root/"stream82.csv")["mosi_msb_first"]
        old=0
        for k,b in enumerate(bits):
            start=t+20*k
            if int(b)!=old:
                events.append((start+2,2,int(b)))
            old=int(b)
            events.extend([(start+10,1,1),(start+18,1,0)])
        events.extend([(start+12,4,data&1),(start+30,0,1)])
    yield "stream",timed([1,0,0,0,0],events,21000),{}
    trace=[]
    x,q=0.4,0
    for i in range(3000):
        if x<=21/64:
            q=1
        elif x>=25/64:
            q=0
        trace.append((10*i,(3.3*x,3.3*q)))
        x=q+(x-q)*math.exp(-.001)
    yield "thermal",trace,{}
    codes=[64*i for i in range(1,9)]+[960-128*i for i in range(8)]
    yield "wave",[(64*i,(codes[(i//16)%16]*3.3/1024,)) for i in range(16*48)],{}


def reject(action, message):
    try:
        action()
    except ValueError:
        return
    raise ValueError("accepted "+message)


def run(root):
    out=root/"vectors"
    out.mkdir()
    summary={}
    for name,rows,args in scenarios(root):
        file=out/(name+".csv")
        with file.open("w",newline="") as f:
            writer=csv.writer(f)
            writer.writerow(["Time [s]"]+[f"Channel {i}" for i in range(CHANNELS[name])])
            for t,v in rows:
                writer.writerow([f"{t/1e6:.9f}",*v])
        data=load(file,name)
        summary[name]=check(name,data,**args)
        if name=="capture":
            (out/"pairs.bin").write_bytes(struct.pack("<8H",*sum(summary[name]["expected_counts"],[])))
        index=3 if name=="tiny" else -1
        if name=="wave":
            bad=[(t,(0,)) for t,v in data]
        elif name=="stream":
            bad=[(t,v[:3]+(1,v[4])) for t,v in data]
        elif name=="current":
            bad=[(t if abs(t-200)>0.01 else 160,v) for t,v in data]
        elif name=="divide":
            bad=[(t if abs(t-125000)>0.01 else 124000,v) for t,v in data]
        else:
            bad=[]
            for t,v in data:
                shifted=list(v)
                shifted[index]=0
                bad.append((t,tuple(shifted)))
        reject(lambda:check(name,bad,**args),name)
    sample=list(range(2037,2053))
    file=out/"ring.bin"
    for offset in range(16):
        file.write_bytes(struct.pack("<16H",*(sample[-offset:]+sample[:-offset])))
        need(list(ring(file,16-offset)["ordered"])==sample,"ring rotation")
        reject(lambda:ring(file,15-offset),"late stop")
    need(set(summary)==set(CHANNELS),"missing profile")
    (out/"expected.json").write_text(json.dumps(summary,indent=2)+"\n")
    print("PASS 11 synthetic CSV profiles, 11 corruptions, 16 ring phases, 16 wrong positions")


if __name__=="__main__":
    run(Path(sys.argv[1]))
