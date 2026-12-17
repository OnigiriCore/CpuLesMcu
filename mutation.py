"""Guard against vacuous passes: the same properties must kill five bad designs."""
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent
src = (root/"recipes.sv").read_text()
changes = [
    ("arm && !prev", "arm"),
    ("!locked && permit && !fault", "!locked && !fault"),
    ("!valid || sense >= limit", "!valid || sense > limit"),
    ("left <= 8;", "left <= 9;"),
    ("sample >= high", "sample > high"),
]
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path/"prove.ys").write_bytes((root/"prove.ys").read_bytes())
    for old, new in changes:
        if src.count(old) != 1:
            raise RuntimeError("ambiguous mutation: "+old)
        (path/"recipes.sv").write_text(src.replace(old,new))
        result = subprocess.run(["yosys", "-s", "prove.ys"], cwd=tmp, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if not result.returncode or "SAT proof finished - model found: FAIL!" not in result.stdout:
            raise RuntimeError("missing counterexample for "+old+"\n"+result.stdout[-450:])
        print("REJECTED",old,"->",new)
