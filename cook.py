"""Emit a standalone SystemVerilog reference and (optionally) a DFP-checked pin proposal."""
import argparse
import csv
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent
AK = "dsPIC33AK512MPS512"
CK = "dsPIC33CK256MP508"
CM = "PIC32CM1216MC00048"
Q = "PIC18F56Q35"
T = "PIC16F13214"
# Candidates, not assertions of peripheral connectivity or Z-grade.
MENU = {
    "pinzilla": ("Z2", AK),
    "tripwire": ("Z2", AK, CK),
    "thermostat": ("Z1", CM),
    "current_keeper": ("Z2", AK, CK),
    "pulse_catcher": ("Z2", AK, CM),
    "event_recorder": ("Z2", AK, CM),
    "dead_man": ("Z0", Q, CK),
    "wave_machine": ("Z2", AK, CM),
    "pulse_translator": ("Z0", T, Q),
    "tiny_asic": ("Z0", T),
}


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def attr(node, key):
    return next(v for k, v in node.attrib.items() if k.split("}")[-1] == key)


def pin_plan(dfp, width, omit):
    release = ET.parse(dfp / "Microchip.dsPIC33AK-MP_DFP.pdsc").find(".//release")
    require(release is not None and release.get("version") == "1.6.273", "expected AK MP DFP 1.6.273")
    at = ET.parse(dfp / "atdf" / (AK + ".atdf"))
    ed = ET.parse(dfp / "edc" / (AK.upper() + ".PIC"))
    require(at.find(".//device").get("name") == AK, "wrong part")
    package = at.find(".//pinout[@name='TQFP128']")
    ed_pins = ed.find(".//{*}PinList")
    pins = {}
    for pin in package:
        pad = pin.get("pad")
        if not re.fullmatch("R[A-H][0-9]+", pad):
            continue
        pos = int(pin.get("position"))
        signals = {attr(x, "name") for x in ed_pins[pos-1]}
        require(pad in signals and pad not in pins, "package disagreement: " + pad)
        port = pad[1:]
        for reg, field in [("TRIS", "TRIS"), ("LAT", "LAT"), ("PORT", "R")]:
            tag = f".//register[@name='{reg}{port[0]}']/bitfield[@name='{field}{port}']"
            node = at.find(tag)
            require(node is not None and int(node.get("mask"), 0) == 1 << int(port[1:]),
                    "missing GPIO bit " + pad)
        pins[pad] = (pos, signals)
    require(len(pins) == 98, "review DFP package changes")
    roles = {"RF0": "SDI1", "RF1": "SCK1", "RF2": "SS1", "RF3": "SDO1",
             "RF7": "inhibit"}
    for i in range(4):
        require(f"RP{81+i}" in pins[f"RF{i}"][1], "PPS pad mismatch")
    require(any(attr(x, "name") == "SDO1" and attr(x, "ppsval") == "25"
                for x in ed_pins.iterfind(".//{*}VirtualPin") if any(
                    key.endswith("ppsval") for key in x.attrib)), "SDO1 mismatch")
    require(at.find(".//param[@name='FaultInputSrc_CMP1_Output']").get("value")
            == "0x10000000", "CMP1 source changed")
    for signal in "PGD1 PGC1 TCK TMS TDI TDO OSCI OSCO".split():
        pad, = [p for p, (_, sig) in pins.items() if signal in sig]
        require(pad not in roles, "reserved collision")
        roles[pad] = signal
    for pad in omit:
        require(pad in pins and pad not in roles, "unknown or already reserved: " + pad)
        roles[pad] = "board-reserved"
    free = sorted(pins.keys()-roles.keys(), key=lambda p: (p[1], int(p[2:])))
    require(width <= len(free), f"only {len(free)} candidate lanes remain")
    rows = []
    for i, pad in enumerate(free[:width]):
        roles[pad] = f"D{i}"
    for pad, (pos, sig) in pins.items():
        role = roles.get(pad, "unused")
        rp = next((s for s in sig if re.fullmatch("RP[0-9]+", s)), "")
        rows.append((role, pad, pos, rp))
    return rows, free[:width]


def generate(name, part, width, dfp, omit, out):
    grade, *allowed = MENU[name]
    part = allowed[0] if part == "auto" else part
    require(part in allowed, "unsupported candidate; choose " + ", ".join(allowed))
    if part == CK and name == "dead_man":
        grade = "Z2"
    src = (ROOT / "recipes.sv").read_text()
    rtl = re.search(r"^module " + name + r"\b.*?^endmodule", src, re.M | re.S)[0]
    info = dict(recipe=name, candidate=part, goal=grade, status="reference-only",
                device_fit=False, hardware_verified=False)
    rows = None
    if name == "pinzilla":
        # The installed pack and physical routing are checked separately.
        width = 64 if width is None else width
        require(8 <= width <= 85, "select 8..85 lanes (13 reserved pads)")
        rtl = rtl.replace("integer N = 64", f"integer N = {width}")
        info.update(lanes=width, frame_bits=8+3*width)
        if dfp:
            rows, selected = pin_plan(dfp, width, omit)
            info["package"] = "TQFP128"
        else:
            require(not omit, "--omit requires --dfp")
    else:
        require(width is None and not dfp and not omit, "pin options require pinzilla")
    out.mkdir(parents=True, exist_ok=False)
    (out / (name + ".sv")).write_text(rtl+"\n")
    (out / "recipe.json").write_text(json.dumps(info, indent=2)+"\n")
    if rows:
        with (out / "pads.csv").open("w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["proposal", "pad", "TQFP128", "PPS"])
            w.writerows(rows)
        with (out / "ak_map.h").open("w") as f:
            print(f"#define LANES {width}", file=f)
            print("static const struct pin lane[LANES] = {", file=f)
            for p in selected:
                reg = p[1]
                bit = int(p[2:])
                analog = f"&ANSEL{reg}" if reg in "AB" or (reg == "E" and bit < 2) else "0"
                print(f"    {{&TRIS{reg}, &PORT{reg}, {analog}, 1u << {bit}}},", file=f)
            print("};", file=f)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recipe", choices=MENU)
    parser.add_argument("out", type=Path)
    parser.add_argument("--part", default="auto")
    parser.add_argument("--width", type=int)
    parser.add_argument("--dfp", type=Path, help="root of dsPIC33AK-MP_DFP 1.6.273")
    parser.add_argument("--omit", action="append", default=[])
    a = parser.parse_args()
    try:
        generate(a.recipe, a.part, a.width, a.dfp, a.omit, a.out)
    except (ValueError, OSError, ET.ParseError) as err:
        parser.error(str(err))
