module tb;
 logic clk=0,rst=1,cs_n=0,sck=0,mosi=0;
 logic [7:0] gpio,duty,tx_data;
 logic pwm,tx_commit;
 bridge dut(.*);
 always #5 clk=~clk;
 int uart_events=0;
 always @(negedge clk) if(tx_commit) uart_events++;
 task automatic step(input int n=5);
   repeat(n) @(negedge clk);
 endtask
 task automatic frame(input logic [15:0] word,input int n=16,input logic [7:0] expected_prior=0);
   cs_n=0;step();
   for(int i=0;i<n;i++)begin
     mosi=word[15-(i%16)];step();
     sck=1;step();sck=0;step();
   end
   if(gpio!==expected_prior) $fatal(1,"GPIO changed before CS rise");
   cs_n=1;step();
 endtask
 task automatic pwm_check(input int v);
   int highs=0;
   step(280);
   if(int'(duty)!=v) $fatal(1,"duty latch");
   for(int i=0;i<256;i++) begin if(pwm) highs++; step(1); end
   if(highs!=(v==255?256:v)) $fatal(1,"bad PWM duty");
 endtask
 initial begin
   step();rst=0;step();
   // Boot while CS remains asserted, so a complete-looking suffix must not commit.
   for(int i=15;i>=0;i--) begin
     mosi=1'(16'h10a5>>i);step();sck=1;step();sck=0;step();
   end
   cs_n=1;step();if(gpio!=0) $fatal(1,"unarmed");
   for(int j=0;j<256;j++) begin
     frame({8'h10,8'(j)},16,8'(j==0?0:j-1));
     if(gpio!=8'(j)) $fatal(1,"GPIO value");
   end
   for(int n=0;n<=48;n++)if(n!=16)begin
     frame(16'h1055,n,8'hff);
     if(gpio!=255) $fatal(1,"length");
   end
   frame(16'h9955,16,8'hff);if(gpio!=255) $fatal(1,"unknown");
   frame(16'h30a5,16,8'hff);
   if(uart_events!=1||tx_data!=8'ha5) $fatal(1,"UART strobe");
   frame(16'h2000,16,8'hff);pwm_check(0);
   frame(16'h2001,16,8'hff);pwm_check(1);
   frame(16'h2080,16,8'hff);pwm_check(128);
   frame(16'h20fe,16,8'hff);pwm_check(254);
   frame(16'h20ff,16,8'hff);pwm_check(255);
   cs_n=0;step();sck=1;step();rst=1;step();rst=0;step();sck=0;step();
   cs_n=1;step();if(gpio!=0||duty!=0||pwm) $fatal(1,"reset");
   frame(16'h10a6,16,0);if(gpio!=8'ha6) $fatal(1,"rearm");
   $display("PASS GPIO256 wrong lengths48 PWM5 UART strobe boot/reset/rearm");
   $finish;
 end
endmodule
