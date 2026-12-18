"""Reproducible scenario calculations only. No device speed, safety or power guarantee."""
import argparse
import csv
import itertools
import math
import sys


def compare(out, mhz=100, rate=1, poll=50, grant=4, irq=80, block=300, cm_mhz=4):
    if min(mhz,rate,poll,grant,irq,cm_mhz)<=0 or block<0 or not all(map(math.isfinite,
            [mhz,rate,poll,grant,irq,block,cm_mhz])):
        raise ValueError("use finite positive clocks and costs")
    w=csv.writer(out)
    w.writerow(["fixture","lanes","bits","wire_us","service","service_pct",
                "scheduled_wait_min_us","scheduled_wait_max_us","skew_us","warning"])
    for n,ports in [(64,5),(80,7),(82,7),(85,8)]:
        if n!=82:
            warn="poll gap reaches half-cycle" if poll/mhz>=0.5/rate else "poll only, parsing omitted"
            w.writerow(["full",n,8+3*n,(8+3*n)/rate,"poll",100,0,poll/mhz,"unknown",warn])
        if n!=85:
            warn="no margin" if (ports+1)*grant+block>=16/rate*mhz else "hypothetical grants"
            w.writerow(["stream",n,ports*16,ports*16/rate,"DMA",0,(ports+1)*grant/mhz,
                        ((ports+1)*grant+block)/mhz,(ports-1)*grant/mhz,warn])
    for signal,hz in (("ADC",cm_mhz*1e6/4096),("DAC",cm_mhz*1e6/4096),("PPW",4*1000)):
        w.writerow([signal,"","","","ISR",100*hz*irq/(cm_mhz*1e6),0,block/cm_mhz,"","CPU dispatch only"])
        w.writerow([signal,"","","","DMA",0,grant/cm_mhz,(grant+block)/cm_mhz,"","per-beat model"])


def stress():
    # Examine the full set of incomplete lengths. The count-only chain
    # completes at the Nth word and cannot retract it on a late word.
    cuts=0
    for n in (5,7):
        for size in range(2*n+1):
            pos=commits=0
            for _ in range(size):
                pos+=1
                if pos==n:
                    commits+=1
                    pos=0
            if commits!=size//n or pos!=size%n:
                raise ValueError("chain")
            if 0<size<n:
                # The next nominal block is contaminated if not reset.
                first=["A"]*size+["B"]*(n-size)
                if len(set(first))!=2:
                    raise ValueError("missed desync")
                cuts+=1
    # DFF model driven by a rising ARM and asynchronous trip. Check a
    # second formulation using positions of most recent arm and trip.
    total=0
    for states in itertools.product(range(4),repeat=7):
        q=last=0
        last_arm=last_fault=-1
        for k,s in enumerate(states):
            rising=(s&1) and not last
            if rising:
                last_arm=k
            if s&2:
                last_fault=k
            q=0 if s&2 else int(q or rising)
            if q!=(last_arm>last_fault):
                raise ValueError("rearm priority")
            last=s&1
        total+=1
    # Discrete ramp in normalized units. A trip is held to the next period.
    peaks=[]
    for latency in range(6):
        worst=0
        for initial in range(100):
            value=initial
            for tick in range(256):
                if tick%32==0:
                    off=tick if value>=100 else tick+32
                if value>=100:
                    off=min(off,tick+latency)
                value=max(0,value+(9 if tick<off else -3))
                worst=max(worst,value)
        peaks.append(worst)
    if peaks!=[108+9*i for i in range(6)]:
        raise ValueError(peaks)
    print("MODEL",cuts,"partial word groups require reset,",total,"arm histories, ramp peaks",peaks,
          file=sys.stderr)


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    for key,value in dict(mhz=100,rate=1,poll=50,grant=4,irq=80,block=300,cm_mhz=4).items():
        cli.add_argument("--"+key,type=float,default=value)
    stress()
    compare(sys.stdout,**vars(cli.parse_args()))
