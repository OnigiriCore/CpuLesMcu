module uart_tx #(parameter integer DIV=1667)(
 input wire clk, rst, commit, input wire [7:0] opcode, value,
 output wire tx, output wire busy
);
 localparam integer CW=(DIV<=1)?1:$clog2(DIV);
 reg [CW-1:0] n;
 reg [3:0] rem;
 reg [9:0] bits;
 assign busy=rem!=0;
 assign tx=busy ? bits[0] : 1'b1;
 always @(posedge clk) begin
   if(rst) begin n<=0; rem<=0; bits<=10'h3ff; end
   else if (!busy) begin
     if(commit && opcode==8'h30) begin
       bits<={1'b1,value,1'b0}; rem<=10; n<=0;
     end
   end else if(n==CW'(DIV-1)) begin
     n<=0; rem<=rem-1'b1; bits<={1'b1,bits[9:1]};
   end else n<=n+1'b1;
 end
endmodule
