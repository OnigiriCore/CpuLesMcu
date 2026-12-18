"""Experimental data-only startup images. PIC-AS 4.00. No programmer access.
See VALIDATION.md for the layout assumptions. CLC and TMR2 operate without CLB.
"""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

Q, T = "18F56Q35", "16F13214"
# Number of DW entries before any register writes, inferred from family examples.
PREFIX = {Q: 418, T: 108}


def cell(index, inputs, gates, pol, mode):
    return ([("CLCSELECT", index), ("CLCnCON", 0)] +
            [(f"CLCnSEL{i}", v) for i, v in enumerate(inputs)] +
            [(f"CLCnGLS{i}", v) for i, v in enumerate(gates)] +
            [("CLCnPOL", pol), ("CLCnCON", 128 | mode)])


def sequence(part, app):
    common = [("TRISA", 255), ("LATA", 0), ("ANSELA", 0), ("CLCIN0PPS", 0)]
    if app == "tiny":
        fault = [("ANSELB", 254), ("CLCIN2PPS", 8)] if part == Q else [("CLCIN2PPS", 2)]
        return (common + fault + [("CLCIN1PPS", 1)] +
                cell(0, [0, 1, 2, 0], [2, 0, 36, 0], 130, 4) +
                cell(1, [0, 1, 2, 39 if part == Q else 35], [2, 8, 16, 64], 0, 2) +
                [("RA4PPS", 2), ("RA5PPS", 1), ("TRISA", 207)])
    if part != Q or app != "lease":
        raise ValueError("unsupported startup")
    return (common + [("TRISF", 255), ("LATF", 0), ("ANSELF", 0), ("T2INPPS", 0),
                      ("T2CON", 0), ("T2HLT", 4), ("T2CLKCON", 4), ("T2RST", 0),
                      ("T2PR", 247), ("T2TMR", 0)] +
            cell(0, [0, 20, 0, 0], [2, 0, 0, 0], 6, 4) +
            [("CLCnPOL", 2), ("CLCnGLS2", 8)] +
            [(p+"PPS", 1) for p in "RA1 RA2 RA3 RA4 RF0 RF1 RF2 RF3".split()] +
            [("T2CON", 128), ("TRISA", 225), ("TRISF", 240)])


def read_hex(path):
    memory = {}
    high = 0
    done = False
    for line in path.read_text().splitlines():
        data = bytes.fromhex(line[1:])
        if done or not line.startswith(":") or len(data) != data[0]+5 or sum(data)%256:
            raise ValueError("bad record")
        n, addr, kind = struct.unpack(">BHB", data[:4])
        if kind == 4 and n == 2 and not addr:
            high = int.from_bytes(data[4:6], "big") << 16
        elif kind == 0:
            for i, byte in enumerate(data[4:-1], high+addr):
                if i in memory:
                    raise ValueError("overlap")
                memory[i] = byte
        elif kind == 1 and n == addr == 0:
            done = True
        else:
            raise ValueError("unexpected Intel HEX record")
    if not done:
        raise ValueError("missing EOF")
    return memory


def check(part, mem, pairs):
    if part == Q:
        start, config = 256, 0x300000
        if mem[config]&128 or mem[config+1]&16 or mem[config+7] != 1:
            raise ValueError("Q35 halt, automatic load or CLBSA")
        allowed = {config+i for i in [*range(11), 12, 16, 20]}
    else:
        start, config = 512, 0x1000e
        if mem[0x1001b]&48 or mem[0x1001a] != 1:
            raise ValueError("PIC16 halt, automatic load or CLBSA")
        allowed = set(range(config, config+14))
    words = [0]*PREFIX[part] + [w for pair in pairs for w in pair] + [0, 0]
    blob = struct.pack(f"<{len(words)}H", *words)
    if set(mem)-allowed != set(range(start, start+len(blob))):
        raise ValueError("unexpected address, reset code or missing table")
    if bytes(mem[i] for i in range(start, start+len(blob))) != blob:
        raise ValueError("address, register, value or terminator mismatch")


def build(dest, part, app):
    pack = Path(os.environ["Q" if part == Q else "T"])/"xc8"
    header = (pack/"pic/include/proc"/f"pic{part.lower()}.h").read_text(errors="replace")
    addresses = dict(re.findall(r"extern volatile unsigned char\s+(\w+)\s+__at\((0x\w+)\)", header))
    ops = sequence(part, app)
    pairs = [(int(addresses[r], 16), v) for r, v in ops]
    if any(not 0 < a < 0x4000 or not 0 <= v <= 255 for a, v in pairs):
        raise ValueError("invalid register write")
    base = part+"-"+app
    lines = ["#include <xc.inc>", "CONFIG CPUHALT = ON", "CONFIG CLBSU = ON",
             "CONFIG CLBSA = 0x01", "CONFIG FEXTOSC = OFF", "CONFIG WDTE = OFF",
             "CONFIG RSTOSC = "+("HFINTOSC_1MHZ" if part == Q else "HFINTOSC_1MHz"),
             f"PSECT bootdata,abs,class=CODE,delta={1 if part == Q else 2},noexec,keep",
             "ORG 0x100"] + ["DW 0"]*PREFIX[part]
    lines += [f"DW {r}, {v}" for r, v in ops]+["DW 0, 0"]
    (dest/(base+".S")).write_text("\n".join(lines)+"\n")
    tool = Path(os.environ["XC8_ROOT"])/"pic-as/bin/pic-as"
    subprocess.run([tool, "-mcpu="+part, "-mdfp="+str(pack), "-xassembler-with-cpp",
                    base+".S", "-o", base+".elf"], cwd=dest, check=True)
    mem = read_hex(dest/(base+".hex"))
    check(part, mem, pairs)
    start = 256 if part == Q else 512
    for address in (0, start+2*PREFIX[part], 0x300000 if part == Q else 0x1001b,
                    0x300007 if part == Q else 0x1001a, start+2*PREFIX[part]+4*len(ops)):
        bad = dict(mem)
        bad[address] = bad.get(address, 0) ^ 255
        try:
            check(part, bad, pairs)
        except ValueError:
            continue
        raise ValueError("mutated image accepted")
    print("PASS data-only layout", base, len(ops), "writes, 5 mutations rejected. Boot unverified.")


if __name__ == "__main__":
    out = Path(sys.argv[1]).resolve()
    out.mkdir()
    for target, name in ((Q, "tiny"), (Q, "lease"), (T, "tiny")):
        build(out, target, name)
