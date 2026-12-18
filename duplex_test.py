"""Exercise actual C channel setup with host-side SFR doubles, no target I/O."""
import csv
import random
import subprocess
import sys
import tempfile
from pathlib import Path
from struct import Struct

from duplex import Fixture, END, ALL, BOOT, State, WIRE, check, command, MASK, LANES, join, split
from cook import pin_plan

REQUEST, RESPONSE = Struct("=73I"), Struct("=448I")


def require(ok):
    if not ok:
        raise AssertionError("duplex85 mismatch")


def reject(*args):
    try:
        check(*args)
    except ValueError:
        return
    raise AssertionError("invalid transaction accepted")


def fixture(dfp, out):
    rows, free = pin_plan(dfp, 85, [])
    require(free == [f"R{chr(65+i)}{bit.bit_length()-1}" for i, bit in LANES])
    require(("inhibit", "RF7", 53, "RP88") in rows)
    with (out / "duplex85.csv").open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["role", "pad", "pin", "rp"])
        for role, pad, pin, rp in rows:
            w.writerow(["STEP" if pad == "RF7" else role, pad, pin, rp])
    gld = (dfp / "xc16/support/dsPIC33A/gld/p33AK512MPS512.gld").read_text()
    import re
    for i, b in enumerate("ABCDEFGH"):
        for j, reg in enumerate(("PORT", "LAT", "TRIS", "CNSTAT", "CNF")):
            addr = re.search(rf"^ {reg}{b}\s+= (0x\w+);", gld, re.M)
            require(addr and int(addr[1], 16) == 0x200 + i*20 + j*4)
    print("DFP pad order, RF7 and 40 SFR addresses match")


def exercise(exe, enabled):
    rng = random.Random(85)
    old = State()
    expected = []
    requests = bytearray()
    for k in range(2048):
        if k < 170:
            bit = 1 << (k//2)
            new = State(bit, bit) if k % 2 == 0 else State()
            pads = bit
        else:
            new = old.update(*(rng.getrandbits(85) for _ in range(3)))
            pads = rng.getrandbits(85)
        apply = k < 170 or k % 5 != 0
        wire = command(old, new, k+1)
        expected.append((old, new, apply, wire, pads))
        requests += REQUEST.pack(*split(pads), *WIRE.unpack(wire), apply)
        if apply and enabled:
            old = new
    result = subprocess.run([exe], input=requests, stdout=subprocess.PIPE, check=True)
    require(len(result.stdout) == RESPONSE.size * len(expected))
    for k, row in enumerate(RESPONSE.iter_unpack(result.stdout)):
        old, new, apply, wire, pads = expected[k]
        reply = WIRE.pack(*row[:64])
        tag = k or BOOT
        prior = expected[k-1][0] if k else None
        require(check(wire, reply, tag, prior) == (expected[k-1][-1] if k else None))
        for j in range(24):
            at = 64+16*j
            latch, tris = row[at:at+8], row[at+8:at+16]
            for i, mask in enumerate(MASK):
                require(latch[i] & ~mask == 0)
                require(tris[i] & ~mask == (0xffff & ~mask & ~(8 if i == 5 else 0)))
            if enabled and apply:
                if j == 7:
                    require(join(tris) == ALL ^ (old.drive & new.drive))
                if j == 15:
                    require(join(latch) == new.latch)
                for i in range(8):
                    direction = (old.drive if j < i else
                                 old.drive & new.drive if j < 16+i else new.drive)
                    require(tris[i] & MASK[i] == dir_cache[direction][i])
                    require(latch[i] == lat_cache[new.latch if j >= 8+i else old.latch][i])
            else:
                require(State(ALL ^ join(tris), join(latch)) == old)
        if k == 1:
            reject(wire, reply[:-1], tag, prior)
            reject(wire, reply+b"x", tag, prior)
            reject(wire, reply, tag+1, prior)
            reject(wire, reply, tag, State(1, 0))
            for index in (0, 39, *range(40, 64)):
                for bit in range(32):
                    bad = list(row[:64])
                    bad[index] ^= 1 << bit
                    reject(wire, WIRE.pack(*bad), tag, prior)
    print(exe.name, "2048 frames, 85 one-hot lanes, all 24 steps, hold and error checks OK")


def driver_test():
    # Exercise the host interlock with both valid and damaged loopback.
    pulses = []
    device = State()
    prior = None
    tag = BOOT
    corrupt = False

    def tx(wire):
        nonlocal device, prior, tag
        request = WIRE.unpack(wire)
        values = [0] * 38
        if prior is not None:
            values[::5] = split(prior.latch & prior.drive)
            values[1::5] = split(prior.latch)
            values[2::5] = split(ALL ^ prior.drive)
        prior = device
        reply = WIRE.pack(tag, *values, END, *request[:24])
        tag = request[24]
        if corrupt:
            return reply[:-1] + bytes([reply[-1] ^ 1])
        return reply

    def step():
        nonlocal device
        pulses.append(1)
        if len(pulses) == 24:
            device = State(ALL, 5)

    h = Fixture(tx, step)
    require(h.write(ALL, ALL, 5) == 5)
    corrupt = True
    try:
        h.write(ALL, 0, 0)
    except ValueError:
        require(h.locked and len(pulses) == 24)
    else:
        raise AssertionError("bad echo allowed STEP")
    try:
        h.read()
    except RuntimeError:
        print("host write, delayed verification, bad echo and lockout OK")
    else:
        raise AssertionError("host resumed without reset")


if __name__ == "__main__":
    driver_test()

    class Cache(dict):
        def __missing__(self, key):
            self[key] = split(key ^ self.invert)
            return self[key]

    lat_cache, dir_cache = Cache(), Cache()
    lat_cache.invert, dir_cache.invert = 0, ALL
    if len(sys.argv) == 3:
        fixture(Path(sys.argv[1]), Path(sys.argv[2]))
    with tempfile.TemporaryDirectory() as tmp:
        for enabled in (False, True):
            exe = Path(tmp) / ("duplex85" if enabled else "sense85")
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2",
                            "-no-pie", "-fsanitize=undefined", "-fno-sanitize-recover=all",
                            *(["-DENABLE_STEP"] if enabled else []),
                            "duplex_model.c", "-o", exe], check=True)
            exercise(exe, enabled)
