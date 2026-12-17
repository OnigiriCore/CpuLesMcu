"""Check the full Verilator trace and draw a two-window SVG in model ticks."""
import csv
import sys
from pathlib import Path


def render(path):
    with Path(path).open() as f:
        rows = list(csv.DictReader(f))
    if len(rows) != 9096:
        raise ValueError("incomplete run")
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 860 374" '
           'font-family="monospace" font-size="13" fill="#eef4ff">',
           '<title>Closed-loop RTL simulation: thermal and peak current</title>',
           '<rect width="860" height="374" rx="14" fill="#091528"/>',
           '<text x="22" y="28" font-size="16">CpuLesMcu / SIMULATED FEEDBACK</text>',
           '<text x="610" y="28" fill="#8ea5c8">raw codes · local ticks</text>']
    for name, start, size, count, base, lo, hi in [
            ("thermal", 0, 5000, 176, 66, 990, 1110),
            ("current", 5000, 4096, 128, 224, 0, 115)]:
        expect = 1000 if name=="thermal" else 0
        state = 0
        samples, gates = [], []
        for t, row in enumerate(rows[start:start+size]):
            v = int(row["sample"])
            if (row["loop"], int(row["tick"]), v) != (name, t, expect):
                raise ValueError((name, t, "plant"))
            if name == "thermal":
                state = 1 if v<=1000 else 0 if v>=1100 else state
                expect = v+(7 if state else -3)
            else:
                state = 0 if v>=100 else 1 if t%32==0 else state
                expect = max(0,v+(9 if state else -3))
            if state != int(row["output"]):
                raise ValueError((name, t, "output"))
            if t<count:
                x = 130+t*704/count
                y = base+76-76*(v-lo)/(hi-lo)
                samples.append(f"{x:.1f},{y:.1f}")
                gates.append(f"H{x:.1f} V{base+113-18*state}")
        svg.append(f'<text x="22" y="{base+14}">{name.upper()}</text>')
        svg.append(f'<text x="22" y="{base+112}" fill="#64efaf">{"HEAT" if start==0 else "GATE"}</text>')
        for level in ([1000,1100] if start==0 else [100]):
            y=base+76-76*(level-lo)/(hi-lo)
            svg.append(f'<path d="M130 {y:.1f}H834" stroke="#ff8177" stroke-dasharray="4 5"/>')
            svg.append(f'<text x="124" y="{y+4:.1f}" fill="#ff8177" text-anchor="end">{level}</text>')
        for j in range(5):
            x=130+j*176
            svg.append(f'<path d="M{x} {base}v116" stroke="#283b56"/>')
            svg.append(f'<text text-anchor="middle" x="{x}" y="{base+134}">{j*count//4}</text>')
        svg.append(f'<polyline fill="none" stroke="#62d6ff" stroke-width="2" points="{" ".join(samples)}"/>')
        svg.append(f'<path fill="none" stroke="#64efaf" stroke-width="2" d="M130 {base+113}{" ".join(gates)} H834"/>')
    return "\n".join(svg+["</svg>", ""])


if __name__ == "__main__":
    Path(sys.argv[2]).write_text(render(sys.argv[1]))
