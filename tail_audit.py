"""Find the actual loop in linked images. Local evidence, not reachability proof."""
import csv
import os
from pathlib import Path
import re
import subprocess
import sys


def audit(path):
    name = path.stem
    if name.startswith("cm"):
        tool = [Path(os.environ["XC32"])/"xc32-objdump"]
        family = "arm"
    elif name in ("lease", "tiny"):
        tool = [Path(os.environ["XC8_ROOT"])/"bin/pic-objdump"]
        family = "pic"
    else:
        pack = os.environ["CK" if "33CK" in name else "DFP"]
        tool = [Path(os.environ["XC"])/"xc-dsc-objdump", "-mdfp="+pack+"/xc16"]
        family = "dsc"
    listing = subprocess.check_output([*tool, "-d", path], text=True)
    if family in ("arm","pic"):
        path.with_suffix(".dis").write_text(listing)
    else:
        listing = listing.split("<_main>:",1)[1].split("Disassembly of section",1)[0]
    block = []
    matches = []
    for line in listing.splitlines():
        if line.startswith("Disassembly of section"):
            block.clear()
        m = re.match(r"\s*([0-9a-f]+):\s+(?:[0-9a-f]{2,8}\s+)+([a-z][.a-z0-9]*)\s*(.*)",line)
        if not m:
            continue
        pc, op, args = int(m[1],16), m[2], m[3]
        if op in ("bra","goto","b.n","b"):
            branch = re.match(r"(?:0x)?([0-9a-f]+)(?:\s|$)",args)
            if branch:
                target = int(branch[1],16)
                start = next((i for i,x in enumerate(block) if x[0]==target),None)
                if start is not None:
                    body = block[start:]
                    ops = [x[1] for x in body]
                    if name.startswith("full"):
                        if re.search(r"mov\.l\s+0x0*264,",body[0][2]):
                            matches.append((target,pc,"PORTF polling",len(ops)+1))
                    elif ((family=="arm" and ops==["dsb","wfi"]) or
                          (family=="pic" and ops==["sleep","nop"]) or
                          (family=="dsc" and ops and set(ops)<= {"nop","neop"})):
                        role = {"arm":"WFI","pic":"SLEEP","dsc":"NOP"}[family]
                        matches.append((target,pc,role,len(ops)+1))
        block.append((pc,op,line))
    if not matches:
        raise ValueError(f"inspect changed loop in {path.name}")
    lo,hi,role,n = min(matches,key=lambda m:m[3])
    if name=="cm8live":
        if "<EIC_Handler>:" not in listing:
            raise ValueError("no update IRQ")
        role += " plus EIC update IRQ"
    return role,hex(lo),hex(hi),n


if __name__ == "__main__":
    root = Path(sys.argv[1])
    elfs = sorted(p for p in root.rglob("*.elf") if p.parent.name!="experimental")
    if len(elfs)!=25:
        raise ValueError("need 25 normal linked images")
    with (root/"tails.csv").open("w",newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["image","loop","target","branch","listing_rows"])
        for path in elfs:
            result = audit(path)
            print("ELF",path.relative_to(root),*result)
            writer.writerow([path.relative_to(root),*result])
