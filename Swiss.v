// Mode 0, MSB first. All three inputs use the CLB input synchronizers.
module Swiss(CLK,csn,sck,mosi,q0,q1,q2,q3,q4,q5,p1,p2);
 input CLK,csn,sck,mosi;
 output q0,q1,q2,q3,q4,q5,p1,p2;
 reg prev;
 reg [21:0] tail;
 reg [5:0] gpio;
 reg [7:0] a,b,phase;
 always @(posedge CLK) begin
   prev<=sck;
   phase<=phase+1;
   if(csn) begin
     gpio<=tail[21:16];
     a<=tail[15:8];
     b<=tail[7:0];
   end else if(sck && !prev) tail<={tail[20:0],mosi};
 end
 assign {q5,q4,q3,q2,q1,q0}=gpio;
 assign p1=phase<a;
 assign p2=phase<b;
endmodule
