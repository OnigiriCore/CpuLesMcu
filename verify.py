"""Regression on each standalone generator output. No network or board access."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import sys
sys.dont_write_bytecode = True
import cook
import feedback_plot as loop_trace


def run(*cmd):
    print("+", *cmd, flush=True)
    result = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode != 0:
        print(result.stdout)
        result.check_returncode()
    return result.stdout


def reject(*args):
    try:
        cook.generate(*args)
    except ValueError:
        if args[-1].exists():
            raise RuntimeError("invalid request left output")
    else:
        raise RuntimeError("accepted unsupported configuration")


def check(tmp):
    n = 0
    for recipe, (_, *parts) in cook.MENU.items():
        for part in parts:
            target = tmp / (recipe + "_" + part)
            cook.generate(recipe, part, None, None, [], target)
            info = json.loads((target / "recipe.json").read_text())
            if info["candidate"] != part or info["hardware_verified"] or info["device_fit"]:
                raise RuntimeError("mislabelled target")
            n += 1
        reject(recipe, "unknown", None, None, [], tmp / "bad")
    for width in (0, 1, 7, 86, 96):
        reject("pinzilla", "auto", width, None, [], tmp / "bad")
    reject("pinzilla", cook.CK, 64, None, [], tmp / "bad")
    reject("thermostat", "auto", 64, None, [], tmp / "bad")
    print("Generator:", n, "candidate pairs, 17 negatives")
    for top in [*cook.MENU, "pinzilla85"]:
        name = "pinzilla" if top == "pinzilla85" else top
        cook.generate(name, "auto", 85 if top == "pinzilla85" else None, None, [], tmp/top)
        src = top + "/" + name + ".sv"
        run("verilator", "--lint-only", "--top-module", name, src)
        run("yosys", "-p", f"read_verilog -sv {src}; synth -flatten -top {name}; "
            f"abc -lut 4; check -assert; write_json {top}.json; "
            f"write_verilog -noattr {top}.v; design -reset; read_verilog {top}.v; "
            f"hierarchy -check -top {name}; check -assert")
        cells = json.loads(Path(top+".json").read_text())["modules"][name]["cells"]
        types = [c["type"] for c in cells.values()]
        lut = types.count("$lut")
        ff = sum("DFF" in t for t in types)
        if not lut or not ff:
            raise RuntimeError("empty synthesis")
        print(f"GENERIC {top}: LUT4={lut} FF={ff}")
    proof = run("yosys", "-s", "prove.ys")
    if proof.count("SAT proof finished - no model found: SUCCESS!") != 10:
        raise RuntimeError("expected ten bounded proofs")
    print("PASS ten bounded safety properties")
    run("verilator", "--binary", "--timing", "--top-module", "recipe_tb",
        "-j", "2", "recipes.sv", "recipe_tb.sv")
    print(run("./obj_dir/Vrecipe_tb"))
    if loop_trace.render("loops.csv") != (cook.ROOT/"feedback.svg").read_text():
        raise RuntimeError("trace differs from reviewed waveform")
    print("PASS 9096 feedback samples + plot")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as td:
        tmpdir = Path(td).resolve()
        for f in ("recipes.sv", "recipe_tb.sv", "prove.ys"):
            (tmpdir/f).write_bytes((cook.ROOT/f).read_bytes())
        os.chdir(tmpdir)
        check(tmpdir)
