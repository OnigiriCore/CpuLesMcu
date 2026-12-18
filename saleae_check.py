"""Check numeric Logic 2 raw CSV or an existing .sal. Never starts acquisition.
Channels are positional, beginning with channel 0. All internal times are us.
"""
import argparse
import csv
import json
import math
import struct
import tempfile
from pathlib import Path
from statistics import median
from bench_io import scope

CHANNELS = {"tiny":5, "arm":3, "arm8":10, "current":2, "lease":9,
            "cm7":2, "divide":3, "capture":4, "stream":5, "thermal":2, "wave":1}


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def load(path, mode):
    analog = mode in ("thermal","wave")
    n = CHANNELS[mode]
    if path.suffix.lower()==".sal":
        from saleae import automation
        key = "analog" if analog else "digital"
        with tempfile.TemporaryDirectory() as d, automation.Manager.connect() as manager:
            with manager.load_capture(str(path.resolve())) as cap:
                cap.export_raw_data_csv(d, iso8601_timestamp=False,
                                        **{key+"_channels":list(range(n))})
            return load(Path(d)/(key+".csv"), mode)
    with path.open(encoding="utf-8-sig", newline="") as f:
        reader = csv.reader(f)
        title = next(reader, [])
        need(len(title)==n+1 and title[0].strip() in ("Time [s]","Time (s)","seconds"),
             "expected relative seconds and exactly the listed channels")
        need(len(set(title))==len(title),"duplicate headers")
        for i, name in enumerate(title[1:]):
            if name.startswith("Channel "):
                need(name==f"Channel {i}", "use ascending channel order")
        rows=[]
        for row in reader:
            need(len(row)==len(title),"incomplete CSV row")
            t=float(row[0])*1e6
            v=tuple(map(float,row[1:]))
            need(math.isfinite(t) and (not rows or t>rows[-1][0]),"timestamp order")
            need(all(math.isfinite(x) and (analog or x in (0,1)) for x in v),"invalid sample")
            rows.append((t,v))
    need(len(rows)>2,"empty or truncated capture")
    return rows


def changes(rows, i, high=None):
    return [(t,int(v[i])) for (_,a),(t,v) in zip(rows,rows[1:])
            if a[i]!=v[i] and (high is None or v[i]==high)]


def check(mode, rows, tol=10.0, vdd=3.3, width=82, period=0.0):
    need(math.isfinite(tol) and tol>0 and math.isfinite(period) and period>=0,"invalid settings")
    initial, end=rows[0][1], rows[-1][0]
    def edges(i, values, margin=tol):
        observed=changes(rows,i)
        need(len(observed)==len(values) and values, f"CH{i} missing or extra edges")
        for (t,b),(ref,level) in zip(observed,values):
            need(level==b and abs(t-ref)<=margin+1e-6, f"CH{i} at {t} us, expected {level} at {ref}")
    if mode=="thermal":
        return scope((dict(seconds=t/1e6,ain=v[0],out=v[1]) for t,v in rows),vdd,0.015)
    if mode=="wave":
        need(math.isfinite(vdd) and vdd>0,"bad DAC reference")
        step=period or 1024
        first=rows[0][0]
        need(max(b[0]-a[0] for a,b in zip(rows,rows[1:]))<step/8,"undersampled")
        # Channel starts with a stable first code. Check centers, away from edges.
        codes=[64,128,192,256,320,384,448,512,960,832,704,576,448,320,192,64]
        counts={}
        for t,(v,) in rows:
            pos=(t-first)/step
            if .35<=pos%1<=.65:
                k=int(pos)
                need(abs(1024*v/vdd-codes[k%16])<=24,f"wrong DAC code in slot {k}")
                counts[k]=1
        need(len(counts)>=32 and max(counts)+1==len(counts),"need two complete periods")
        return dict(slots=len(counts))
    if mode=="tiny":
        need(initial==(0,0,1,0,1),"start inhibited, locked")
        q=0
        levels=[0,1]
        expected=[[],[]]
        held=False
        for (_,prev),(t,v) in zip(rows,rows[1:]):
            req,permit,fault=v[:3]
            if not permit or fault:
                q=0
            elif req and not prev[0]:
                q=1
            if req and permit and not fault and not q:
                held=True
            for i,x in enumerate((int(q and req),1-q)):
                if x!=levels[i]:
                    expected[i].append((t,x))
                    levels[i]=x
        need(held and len(expected[0])>=3,"exercise held request, fault and rearm")
        for i in range(2):
            edges(i+3,expected[i])
        return dict(enable_edges=len(expected[0]))
    if mode in ("cm7","lease"):
        need(not any(initial),"start low")
        timeout=period or (128000 if mode=="cm7" else 8000)
        rises=changes(rows,0,1)
        expected=[]
        expiry=None
        for t,_ in rises:
            if expiry is not None:
                need(abs(t-expiry)>tol,"renewal within expiry uncertainty")
            if expiry is None or t>expiry:
                if expiry is not None:
                    expected.append((expiry,0))
                expected.append((t,1))
            expiry=t+timeout
        need(expiry is not None and end>=expiry+tol and len(expected)>=3 and len(rises)>(len(expected)+1)//2,
             "need renewal, expiry, restart and final timeout")
        expected.append((expiry,0))
        for i in range(1,len(initial)):
            edges(i,expected)
        return dict(renewals=len(rises)-len(expected)//2,expiries=len(expected)//2)
    if mode=="divide":
        need(not any(initial),"start idle")
        tick=period or 16
        free=None
        starts=[]
        count=dropped=0
        for t,_ in changes(rows,0,1):
            if free is not None:
                need(abs(t-free)>tol,"edge in COUNT synchronization guard")
                if t<free:
                    dropped+=1
                    continue
            count+=1
            if count==4:
                starts.append(t)
                count=0
                free=t+5000*tick
        need(len(starts)>=2 and dropped and end>=free+tol,"need two groups and a busy input")
        for i,delay in ((1,2000*tick),(2,0)):
            edges(i,[edge for t in starts for edge in ((t+delay,1),(t+5000*tick,0))])
        return dict(groups=len(starts),busy_inputs=dropped)
    if mode=="capture":
        pairs=[]
        for i in range(4):
            rises=[t for t,_ in changes(rows,i,1)]
            need(len(rises)>=3,"need three rising edges per channel")
            need(all(y-x<65536*(period or 4) for x,y in zip(rises,rises[1:])),
                 f"CH{i} earlier overflow")
            a,b=rises[-2:]
            fall,=[t for t,_ in changes(rows,i,0) if a<t<b]
            tick=period or 4
            need((b-a)/tick<65536, f"CH{i} timer wrap")
            pairs.append([round((b-a)/tick),round((fall-a)/tick)])
        return dict(expected_counts=pairs)
    if mode=="stream":
        need(width in (64,80,82) and initial==(1,0,0,0,0),"bad width or idle levels")
        expected=[]
        words=[]
        n=80 if width==64 else 112
        frames=0
        bit=0
        for (_,a),(t,v) in zip(rows,rows[1:]):
            cs,clk,si,rf7,d0=v
            need(not rf7,"RF7 must be low")
            if cs!=a[0]:
                need(not clk and not a[1],"CS changed at non-idle SCK")
                if cs:
                    need(len(words)==n,"short frame, reset receiver")
                    frames+=1
                    words=[]
            if clk and not a[1]:
                need(not cs and a[2]==si and len(words)<n,"extra or unstable sample")
                words.append(int(si))
                if len(words)==n:
                    masks=[65535,0xffe5,0xfffc,0xfff1,255 if width==64 else 2047,
                           0xf60,247 if width==80 else 0x3f7]
                    for j in range(n//16):
                        w=sum(x<<(15-k) for k,x in enumerate(words[16*j:16*j+16]))
                        need(not w&~masks[j],"reserved LAT bit")
                    if bit!=words[15]:
                        bit=words[15]
                        expected.append((t,bit))
        need(rows[-1][1][0] and frames>=2 and len(expected)>=2,"need two complete D0 toggles")
        edges(4,expected)
        need(all(t>=ref for (t,_),(ref,_) in zip(changes(rows,4),expected)),"early commit")
        return dict(frames=frames,observed_lanes=1)
    if mode in ("arm","arm8","current"):
        armed=mode!="current"
        fault=int(armed)
        need(not any(initial),"start low")
        if armed:
            need(len(changes(rows,0,1))>=2,"need two ARM rises")
        faults=changes(rows,fault)
        need(len(faults)==2 and faults[-1][1]==0,"apply one complete fault")
        on,off=faults[0][0],faults[1][0]
        need(off-on>tol,"short fault")
        if armed:
            arms=[t for t,_ in changes(rows,0,1)]
            need(arms[0]<on and arms[-1]>off+tol,"rearm after fault")
            need(not any(on<=t<=off for t,_ in changes(rows,0)) and
                 [v[0] for t,v in rows if t<on][-1]==1,"hold ARM through fault")
            restart=min(t for t in arms if t>off)
        else:
            need(period>tol,"supply carrier period in us")
        delays=[]
        for i in range(fault+1,len(initial)):
            events=changes(rows,i)
            prior=[(t,x) for t,x in events if t<on]
            need(prior and prior[-1][1]==1,"inject trip during high pulse")
            if armed:
                need(prior[0][0]>=arms[0],"pre-arm pulse")
            else:
                restart=max(off,prior[-1][0]+period-tol)
            after=[(t,x) for t,x in events if t>=on]
            need(len(after)>=2 and after[0][1]==0 and after[0][0]-on<=tol,"late or missing trip")
            need(after[1][0]>=restart and after[1][1]==1,"premature restart")
            delays.append(after[0][0]-on)
        return dict(worst_trip_us=max(delays),skew_us=max(delays)-min(delays))
    raise ValueError(mode)


def ring(path, remaining):
    need(remaining in range(17),"invalid remaining transfer count")
    buf=struct.unpack("<16H",path.read_bytes())
    head=(-remaining)%16
    values=buf[head:]+buf[:head]
    need(max(values)<4096 and max(values[:11])<2048<=values[11],
         "expected eleven pre-trigger codes, crossing, then four")
    return dict(ordered=values)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("mode",choices=[*CHANNELS,"ring"])
    cli.add_argument("file",type=Path)
    cli.add_argument("--tol-us",type=float,default=10)
    cli.add_argument("--period-us",type=float,default=0)
    cli.add_argument("--vdd",type=float,default=3.3)
    cli.add_argument("--width",type=int,default=82)
    cli.add_argument("--remaining",type=int)
    cli.add_argument("--ram",type=Path,help="four little-endian pairs for capture")
    a=cli.parse_args()
    if a.mode=="ring":
        result=ring(a.file,a.remaining)
    else:
        result=check(a.mode,load(a.file,a.mode),a.tol_us,a.vdd,a.width,a.period_us)
    if a.ram:
        need(a.mode=="capture","--ram requires capture")
        observed=struct.unpack("<8H",a.ram.read_bytes())
        need(all(abs(x-y)<=1 for x,y in zip(observed,sum(result["expected_counts"],[]))),
             "RAM and edge times differ by more than one tick")
        result["ram_matched"]=True
    print(json.dumps(result,indent=2))
