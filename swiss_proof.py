"""Generate bounded SAT queries from the exact projects. Run from repo root."""
from pathlib import Path
import json, os, subprocess, tempfile

def prove(name, bits, width):
    doc=json.loads(Path(name+'.clb').read_text())
    rtl=Path(name+'.v').read_text()
    assert doc['documentModels'][0]['text']==rtl
    # Add observation ports only. Keep every RTL statement intact.
    rtl=rtl.replace('p1,p2);','p1,p2,va,vb,vph);',1).replace('endmodule',
        f'output [{width-1}:0] va,vb,vph; assign va=a; assign vb=b; assign vph=phase; endmodule')
    wide=name=="SwissWide"
    end=2*bits+2
    match=('g==refg && a==ra && b==rb' if bits==128 else 'g==oldg && a==olda && b==oldb')
    src=rtl+f"""
module spec(input clk,input din,output bad);
 reg [9:0] cycle;
 initial cycle=0;
 wire cs=(cycle==0 || cycle>={end});
 wire sck=!cs && !cycle[0];
 wire [{8 if wide else 5}:0] g;
 wire [{width-1}:0] a,b,ph;
 wire p,q;
 Swiss dut(clk,cs,sck,din,g[0],g[1],g[2],g[3],g[4],g[5],{"g[6],g[7],g[8]," if wide else ""}p,q,a,b,ph);
 reg [{8 if wide else 5}:0] oldg,refg;
 reg [{width-1}:0] olda,oldb,ra,rb,prevph;
 always @(posedge clk) begin
   cycle<=cycle+1;
   prevph<=ph;
   if(cycle==1) begin oldg<=g; olda<=a; oldb<=b; end
   if(sck && cycle>={208 if wide else 214} && cycle<=224) refg<={{refg[{7 if wide else 4}:0],din}};
   if(sck && cycle>={226 if width==8 else 34} && cycle<={240 if width==8 else 40}) ra<={{ra[{width-2}:0],din}};
   if(sck && cycle>={242 if width==8 else 66} && cycle<={256 if width==8 else 72}) rb<={{rb[{width-2}:0],din}};
 end
 assign bad=(p!=(ph<a)) || (q!=(ph<b)) ||
   (cycle>0 && ph!=prevph+1'b1) ||
   (cycle>=2 && cycle<={end} && (g!=oldg || a!=olda || b!=oldb)) ||
   (cycle=={end+1} && !({match}));
endmodule
"""
    with tempfile.TemporaryDirectory(dir='.') as tmp:
        file=Path(tmp)/'proof.v'
        file.write_text(src)
        cmd=f'read_verilog {file}; prep -top spec -flatten; sat -verify -seq {end+2} -prove bad 0'
        subprocess.run([os.getenv('YOSYS','yosys'),'-p',cmd],check=True)
    print('PROVED',name,bits,flush=True)

prove('SwissWide',128,8)
prove('Swiss',128,8)
for n in (128,127,129):
    prove('SwissCheck',n,4)
