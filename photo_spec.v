// Independent indexed memory and read cursor. Inputs are sampled levels.
module photo_spec(input CLK, input clear, input step, input [5:0] pins, output mismatch);
 wire [5:0] q;
 wire ready,first;
 PhotoFinish dut(CLK,clear,step,pins[0],pins[1],pins[2],pins[3],pins[4],pins[5],
                 q[0],q[1],q[2],q[3],q[4],q[5],ready,first);
 reg [5:0] a,b,c,d;
 reg [2:0] count;
 reg [1:0] cursor;
 reg old;
 always @(posedge CLK) begin
   old<=step;
   if(clear) begin
     count<=0;
     cursor<=0;
   end else case(count)
     0: if(pins!=0) begin a<=pins; count<=1; end
     1: begin b<=pins; count<=2; end
     2: begin c<=pins; count<=3; end
     3: begin d<=pins; count<=4; end
     4: if(step && !old) cursor<=cursor+1'b1;
   endcase
 end
 wire [5:0] sample=cursor==0?a:cursor==1?b:cursor==2?c:d;
 assign mismatch={first,ready,q}!={count==4 && cursor==0,count==4,count==4?sample:6'b0};
endmodule
