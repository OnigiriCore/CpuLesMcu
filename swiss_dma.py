"""Bounded abstract DMA proof. Extract channel wiring from the C invocations.
Assumptions: one beat per RX, successful reload, all commit requests delivered
and drained before next frame. No modeling of registers, arbitration or pads.
"""
from pathlib import Path
import os,re,subprocess,tempfile

source=Path('swiss_dsc.c').read_text()
for chip, count, rx, trigger, port, body in zip(
        ['AK','CK'],[6,2],[6,2],[1,8],['LATA','LATC'],source.split('static void setup(void)')[1:]):
    rows=re.findall(r'^    DMA\((.*?)\);',body,re.M)
    if rows[0]!=f'0,{rx},&SPI1BUF'+('L' if chip=='CK' else '')+',frame,8,1':
        raise ValueError('RX setup changed')
    dest={}
    for n,row in enumerate(rows[1:],1):
        ch,tr,src,dst,length,inc=row.split(',')
        assert (int(ch),int(tr),length,inc)==(n,trigger,'1','0')
        dest[dst[1:]]=int(re.fullmatch(r'&frame\[(\d)\]',src)[1])
    assert len(dest)==count+1
    # RX uses a circular buffer. At the eighth beat the seven data words
    # are already stable even if the echo is still in flight.
    signals=[port]+[f'PG{i}DC' for i in range(1,count+1)]
    actual=','.join('w'+str(dest[x]) for x in signals)
    expected=','.join(f'hist[{16*(6-i)} +: 16]' for i in [6,1,2,3,4,5,0][:count+1])
    shifts='\n'.join(f'if(idx=={i}) w{i}<=din;' for i in range(8))
    model=f"""
module fan(input clk, input [15:0] din, output bad);
 reg [2:0] idx;
 reg [15:0] w0,w1,w2,w3,w4,w5,w6,w7;
 reg [111:0] hist;
 initial idx=0;
 always @(posedge clk) begin
   idx<=idx+1'b1;
   hist<={{hist[95:0],din}};
   {shifts}
 end
 assign bad=idx==7 && ({{{actual}}}!={{{expected}}});
endmodule
"""
    with tempfile.TemporaryDirectory(dir='.') as tmp:
        path=Path(tmp)/'fan.v'
        path.write_text(model)
        subprocess.run([os.getenv('YOSYS','yosys'),'-p',
            f'read_verilog {path}; prep -top fan; sat -seq 24 -prove bad 0 -verify'],check=True)
    print('PROVED',chip,'three abstract frames',flush=True)
