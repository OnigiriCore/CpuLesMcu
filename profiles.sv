module gpio_uart #(parameter integer DIV=1667)(input wire clk,rst,cs_n,sck,mosi, output wire [7:0] gpio, output wire tx);
wire [7:0] value; wire commit;
bridge b(.clk(clk),.rst(rst),.cs_n(cs_n),.sck(sck),.mosi(mosi),.gpio(gpio),.pwm(),.duty(),.tx_data(value),.tx_commit(commit));
uart_tx #(.DIV(DIV)) u(.clk(clk),.rst(rst),.commit(commit),.opcode(8'h30),.value(value),.tx(tx),.busy());
endmodule
module pwm_uart #(parameter integer DIV=1667)(input wire clk,rst,cs_n,sck,mosi, output wire pwm, tx);
wire [7:0] value; wire commit;
bridge b(.clk(clk),.rst(rst),.cs_n(cs_n),.sck(sck),.mosi(mosi),.gpio(),.pwm(pwm),.duty(),.tx_data(value),.tx_commit(commit));
uart_tx #(.DIV(DIV)) u(.clk(clk),.rst(rst),.commit(commit),.opcode(8'h30),.value(value),.tx(tx),.busy());
endmodule
module paired(input wire clk,rst,cs_n,sck,mosi, output wire [7:0] gpio, output wire pwm,tx0,tx1);
gpio_uart a( .clk(clk),.rst(rst),.cs_n(cs_n),.sck(sck),.mosi(mosi),.gpio(gpio),.tx(tx0));
pwm_uart b( .clk(clk),.rst(rst),.cs_n(cs_n),.sck(sck),.mosi(mosi),.pwm(pwm),.tx(tx1));
endmodule
