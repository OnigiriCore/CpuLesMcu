"""Q35 bounded byte-level DMA model built from the C route table.
Assume FIFO events and end-of-count triggers are delivered in order.
One model step is one successful byte copy, independent of wall time.
"""
from pathlib import Path
import os, re, subprocess, tempfile

source = Path("swiss_native.c").read_text()
routes = {}
for row in re.findall(r"^    ROUTE\((.*?)\);", source, re.M):
    ch, irq, src, dst, ss, ds, mode = row.split(",")
    routes[int(irq, 0)] = (int(ch), src, dst, int(ss), int(ds), int(mode, 0))
if len(routes) != 4 or routes.pop(0x34) != (1, "&SPI1RXB", "frame", 1, 16, 0x40):
    raise ValueError("Unexpected RX layout")
addr = {"&PWM1S1P2H": 0x46e, "&PWM2S1P2H": 0x47d, "&LATC": 0x142}
# Little-endian output addresses in wire order, including both GPIO bytes.
pins = [0x46e,0x46d,0x46c,0x46b,0x47d,0x47c,0x47b,0x47a,0x142,0x143]
code = []
ch = 1
while routes:
    ch, src, dst, ss, ds, mode = routes.pop(0x19 + (ch-1)*4)
    base = int(re.fullmatch(r"&frame\[(\d+)\]", src)[1])
    if ss != ds or mode & 0x39:
        raise ValueError("Expected full, repeating GPR copies")
    for i in range(ss):
        j = base + i * [0,1,-1][(mode >> 1) & 3]
        k = pins.index(addr[dst] + i * [0,1,-1][mode >> 6])
        code.append(f"if(t=={16+len(code)}) out[{8*(9-k)}+:8]<=bufreg[{8*j}+:8];")
if ch != 2 or len(code) != 10 or "PWM1LDS=PWM2LDS=12;" not in source:
    raise ValueError("No final PWM load")
v = """
module native(input clk,input [7:0] din,output bad);
 reg [4:0] t;
 reg [127:0] hist,bufreg;
 reg [79:0] out;
 initial t=0;
 always @(posedge clk) begin
   t<=(t==26)?0:t+1;
   if(t<16) begin
      hist<={hist[119:0],din};
      bufreg[t[3:0]*8+:8]<=din;
   end
   BODY
 end
 assign bad=t==26 && out!={hist[111:48],hist[31:16]};
endmodule
""".replace("BODY", "\n   ".join(code))
with tempfile.TemporaryDirectory(dir=".") as tmp:
    path=Path(tmp)/"native.v"
    path.write_text(v)
    cmd=f"read_verilog {path}; prep -top native; sat -seq 81 -prove bad 0 -verify"
    subprocess.run([os.getenv("YOSYS","yosys"),"-p",cmd],check=True)
print("PROVED Q35 three complete frames, ordered DMA events")
