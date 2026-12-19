// Mode 0, MSB first. All three inputs use the CLB input synchronizers.
module Swiss(CLK,csn,sck,mosi,q0,q1,q2,q3,q4,q5,p1,p2);
 input CLK,csn,sck,mosi;
 output q0,q1,q2,q3,q4,q5,p1,p2;
 reg prev;
 reg [7:0] count;
 reg [3:0] phase;
 reg [5:0] gpio,nextg;
 reg [3:0] a,b,nexta,nextb;
 wire rise;
 assign rise=sck && !prev;
 always @(posedge CLK) begin
   prev<=sck;
   phase<=phase+1;
   if(csn) begin
     count<=0;
     if(count==128) begin
       gpio<=nextg;
       a<=nexta;
       b<=nextb;
     end
   end else if(rise) begin
     if(!count[7] || !count[0]) count<=count+1;
     if(count[7:4]==6) nextg<={nextg[4:0],mosi};
     if(count[7:4]==1 && count[3:0]<4) nexta<={nexta[2:0],mosi};
     if(count[7:4]==2 && count[3:0]<4) nextb<={nextb[2:0],mosi};
   end
 end
 assign {q5,q4,q3,q2,q1,q0}=gpio;
 assign p1=phase<a;
 assign p2=phase<b;
endmodule
