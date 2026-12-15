module bridge(input logic clk,rst,cs_n,sck,mosi,
 output logic [7:0] gpio,duty,tx_data,
 output logic pwm,tx_commit);
 logic cs_a,cs_b,cs_last,sck_a,sck_b,sck_last,m_a,m_b;
 logic armed,active,too_long;
 logic [4:0] bits;
 logic [15:0] data;
 logic [7:0] phase, duty_req;
 assign pwm=(duty==255)||((duty!=0)&&(phase<duty));
 always_ff @(posedge clk) begin
   if(rst) begin
     cs_a<=0;cs_b<=0;cs_last<=0;sck_a<=0;sck_b<=0;sck_last<=0;m_a<=0;m_b<=0;
     armed<=0;active<=0;too_long<=0;bits<=0;data<=0;gpio<=0;
     duty<=0;duty_req<=0;phase<=0;tx_commit<=0;tx_data<=0;
   end else begin
     cs_a<=cs_n;cs_b<=cs_a;cs_last<=cs_b;
     sck_a<=sck;sck_b<=sck_a;sck_last<=sck_b;m_a<=mosi;m_b<=m_a;
     if(cs_b) armed<=1;
     phase<=phase+1'b1;
     if(phase==255) duty<=duty_req;
     tx_commit<=0;
     if(cs_last && !cs_b && armed) begin
       active<=!sck_b;bits<=0;too_long<=0;data<=0;
     end else if(!cs_last && cs_b) begin
       active<=0;
       if(active && bits==16 && !too_long && !sck_b) begin
         case(data[15:8])
          8'h10:gpio<=data[7:0];
          8'h20:duty_req<=data[7:0];
          8'h30:begin tx_data<=data[7:0];tx_commit<=1;end
          default:;
         endcase
       end
     end else if(!cs_b && active && sck_b && !sck_last) begin
       if(bits==16) too_long<=1;
       else begin bits<=bits+1'b1; data<={data[14:0],m_b};end
     end
   end
 end
endmodule
