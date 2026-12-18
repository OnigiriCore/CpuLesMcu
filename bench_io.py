"""Offline stimulus and scope checks. No device access. Python 3.10+."""
import argparse
import csv
import io
import json
import math
from pathlib import Path
from statistics import median


def frame(kind, n, data, mask=None, drive=None, pads=None):
    def bits(v):
        if v is None or not 0 <= v < 1 << n:
            raise ValueError(f"expected unsigned {n}-bit field")
        return f"{v:0{n}b}"

    if kind == "full" and n in (64, 80, 85):
        wire = "10100101" + bits(mask) + bits(drive) + bits(data)
        action = "CS high after final falling edge. RF7 must stay low."
    elif kind in ("raw","stream") and n in (64, 80, 82) and mask is drive is None:
        bits(data)
        assigned = {}
        role = []
        with Path(pads).open(newline="") as f:
            for row in csv.DictReader(f):
                name = row["proposal"]
                if row["pad"] == "RF7":
                    role.append(name)
                if name.startswith("D") and name[1:].isdigit():
                    p = row["pad"]
                    k = int(name[1:])
                    target = (ord(p[1])-65, int(p[2:]))
                    if p[0] != "R" or k in assigned or target in assigned.values():
                        raise ValueError("duplicate or invalid pin")
                    assigned[k] = target
        if role != ["COMMIT" if kind=="raw" else "HOLD_LOW"]:
            raise ValueError("wrong RF7 role for "+kind)
        if sorted(assigned) != list(range(n)):
            raise ValueError("pad map width mismatch")
        words = [0]*(5 if n == 64 else 7)
        allowed = [0xffff, 0xffe5, 0xfffc, 0xfff1, 0xff if n == 64 else 0x7ff,
                   0xf60, 0xf7 if n == 80 else 0x3f7]
        expected = [(i, b) for i in range(len(words)) for b in range(16) if allowed[i] >> b & 1]
        if expected != [assigned[k] for k in range(n)]:
            raise ValueError("pad order differs from pin_lab.c")
        for k, (i, b) in assigned.items():
            words[i] |= ((data >> k) & 1) << b
        wire = "".join(f"{w:016b}" for w in words)
        action = "CS high, verify RX drain, pulse RF7 high once. Reset after partial traffic."
        if kind=="stream":
            action="Hold RF7 low. Commit requested on last RX word. Reset on framing error."
    else:
        raise ValueError("wrong protocol, width or fields")
    result = dict(bits=len(wire), mosi_msb_first=wire, finish=action)
    if len(wire) % 8 == 0:
        result["hex"] = f"{int(wire, 2):0{len(wire)//4}x}"
    return result


def scope(rows, vdd, tol):
    """Thermostat with PA07 -> R -> PA04 -> C -> GND, same supply."""
    if not math.isfinite(vdd) or vdd <= 0 or not 0 < tol < 2/64:
        raise ValueError("need positive supply and disjoint threshold bands")
    last = level = None
    edges = [[], []]
    max_step = 0
    for row in rows:
        t, x, q = (float(row[k]) for k in ("seconds", "ain", "out"))
        if not all(map(math.isfinite, (t, x, q))) or (last is not None and t <= last):
            raise ValueError("invalid sample or timestamp")
        if last is not None:
            max_step = max(max_step, t-last)
        last = t
        if not 0 <= x <= vdd or not 0 <= q <= vdd:
            raise ValueError("outside supplied rails")
        state = 1 if q >= 0.7*vdd else 0 if q <= 0.3*vdd else None
        if state is None:
            continue
        if level is not None and state != level:
            target = (21 if state else 25)/64
            if abs(x/vdd-target) > tol:
                raise ValueError(f"unexpected edge at {t}s, AIN={x} V")
            edges[state].append((t, x))
        level = state
    if min(map(len, edges)) < 4:
        raise ValueError("need at least four edges of each polarity")
    periods = [b[0]-a[0] for a,b in zip(edges[1], edges[1][1:])]
    if 100*max_step > min(periods):
        raise ValueError("use at least 100 samples per period")
    return dict(rising_V=median(x for t,x in edges[1]), falling_V=median(x for t,x in edges[0]),
                period_ms=1000*median(periods), cycles=len(periods))


def test(root):
    if not __debug__:
        raise RuntimeError("run tests without Python optimization")
    for n in (64, 80, 85):
        v = frame("full", n, 1, (1 << n)-1, 0)
        assert v["bits"] == 8+3*n and ("hex" in v) == (n != 85)
        assert v["mosi_msb_first"] == "10100101"+"1"*n+"0"*(2*n-1)+"1"
    for n, end in ((64,"00ff"), (80,"00f7"), (82,"03f7")):
        m = Path(root)/f"raw{n}.csv"
        v = frame("raw", n, (1 << n)-1, pads=m)
        assert v["hex"] == "ffffffe5fffcfff1"+("" if n == 64 else "07ff0f60")+end
        assert frame("raw", n, 1, pads=m)["hex"] == "0001"+"0"*(v["bits"]//4-4)
        stream = Path(root)/f"stream{n}.csv"
        assert frame("stream", n, (1 << n)-1, pads=stream)["hex"] == v["hex"]
        for kind, wrong in (("raw",stream), ("stream",m)):
            try:
                frame(kind,n,0,pads=wrong)
            except ValueError:
                continue
            raise AssertionError("incompatible map")
    # Generate an ideal RC trajectory, then deliberately corrupt its levels and timestamps.
    x, q = 0.4, 0
    buf = io.StringIO()
    buf.write("seconds,ain,out\n")
    for i in range(3000):
        if x <= 21/64:
            q = 1
        if x >= 25/64:
            q = 0
        buf.write(f"{i*1e-5},{x},{q}\n")
        x = q+(x-q)*math.exp(-0.001)
    rows = list(csv.DictReader(io.StringIO(buf.getvalue())))
    period = scope(rows, 1, 0.01)["period_ms"]
    assert abs(period-10*math.log(43*25/(39*21))) < 0.03
    for bad in (rows[:12], rows[::-1], [dict(r, ain=0.5) for r in rows],
                [dict(r, out=0) for r in rows], rows[::10]):
        try:
            scope(bad, 1, 0.01)
        except ValueError:
            continue
        raise AssertionError("bad trace accepted")
    print("PASS stimulus, synthetic RC trace and five negative traces")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    sub = cli.add_subparsers(dest="mode", required=True)
    for mode in ("full", "raw", "stream"):
        p = sub.add_parser(mode)
        p.add_argument("width", type=int)
        for field in (("mask", "drive", "data") if mode == "full" else ("data",)):
            p.add_argument(field, type=lambda x: int(x, 0))
        if mode != "full":
            p.add_argument("pads")
    p = sub.add_parser("scope")
    p.add_argument("csv")
    p.add_argument("vdd", type=float)
    p.add_argument("--tolerance", type=float, default=0.015)
    sub.add_parser("test").add_argument("root")
    a = cli.parse_args()
    if a.mode == "test":
        test(a.root)
    elif a.mode == "scope":
        with open(a.csv, newline="") as source:
            print(json.dumps(scope(csv.DictReader(source), a.vdd, a.tolerance), indent=2))
    else:
        print(json.dumps(frame(a.mode, a.width, a.data, getattr(a, "mask", None),
                               getattr(a, "drive", None), getattr(a, "pads", None)), indent=2))
