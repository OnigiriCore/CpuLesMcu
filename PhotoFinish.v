// Six lanes, four samples, one frozen trace. All inputs already synchronized.
// Synchronous active-high clear. STEP is edge-sensitive only during replay.
module PhotoFinish(CLK,clear,step,d0,d1,d2,d3,d4,d5,q0,q1,q2,q3,q4,q5,ready,first);
 input CLK,clear,step,d0,d1,d2,d3,d4,d5;
 output q0,q1,q2,q3,q4,q5,ready,first;
 wire [5:0] pins;
 assign pins={d5,d4,d3,d2,d1,d0};
 reg [23:0] history;
 reg [1:0] index;
 reg ready,previous;
 wire advance;
 assign advance=step && !previous;
 always @(posedge CLK) begin
   previous<=step;
   if(clear) begin
     index<=0;
     ready<=0;
   end else if(!ready) begin
     if((|pins) || (|index)) begin
       history<={history[17:0],pins};
       index<=index+1'b1;
       if(index==3) ready<=1;
     end
   end else if(advance) begin
     history<={history[17:0],history[23:18]};
     index<=index+1'b1;
   end
 end
 // A new trace overwrites every bit before it can become visible.
 assign first=ready && (index==0);
 assign {q5,q4,q3,q2,q1,q0}=ready ? history[23:18] : 6'b0;
endmodule
