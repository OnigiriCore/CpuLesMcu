module recipe_tb;
    bit big_cs, big_sck, big_mosi;
    wire big_miso, big_oe, big_ack;
    wire [84:0] big_data, big_drive;
    localparam logic [84:0] ALT = {1'b1,{42{2'b01}}};
    localparam logic [262:0] FULL = {8'ha5,85'b1 << 84 | 85'b1,85'h1,ALT};
    pinzilla #(.N(85)) wide(clk,rst,big_cs,big_sck,big_mosi,1'b0,ALT,
        big_miso,big_oe,big_data,big_drive,big_ack);
    bit clk, rst, cs_n, sck, mosi, inhibit;
    bit [63:0] pads;
    wire miso, oe, commit;
    wire [63:0] data, drive;
    pinzilla p(clk,rst,cs_n,sck,mosi,inhibit,pads,miso,oe,data,drive,commit);
    bit fault, arm, permit, valid, start, heartbeat, tick, push, pin_in;
    bit [11:0] sample, low, high;
    bit [3:0] pins, idx;
    wire locked, heat, gate, cut, frozen, can_push, pulse_out, dropped, tiny_lock, en;
    wire [7:0] gates, alive;
    wire [63:0] widths, periods;
    wire [3:0] ready, overflow;
    wire [11:0] value, wave;
    wire [4:0] used;
    tripwire t(clk,rst,fault,arm,8'ha5,locked,gates);
    thermostat h(clk,rst,valid,sample,low,high,heat);
    current_keeper c(clk,rst,start,valid,permit,sample,high,gate,cut);
    pulse_catcher pc(clk,rst,pins,widths,periods,ready,overflow);
    event_recorder e(clk,rst,valid,sample,high,idx,value,frozen,used);
    dead_man d(clk,rst,heartbeat,8'hff,alive);
    wave_machine w(clk,rst,tick,push,sample,can_push,wave);
    pulse_translator pt(clk,rst,pin_in,pulse_out,dropped);
    tiny_asic a(clk,rst,permit,arm,fault,tiny_lock,en);
    task automatic step;
        #1; clk=1; #1; clk=0; #1;
    endtask
    task automatic reset_all;
        rst=1; step(); rst=0;
    endtask
    task automatic send_frame(input logic [199:0] frame, input integer len,
                              input bit expect_ack);
        logic [63:0] snapshot;
        integer ack;
        snapshot=pads; ack=0;
        cs_n=1; repeat(6) step();
        cs_n=0; repeat(6) step();
        pads=~pads;
        for(integer i=0;i<len;i++) begin
            mosi=(i<200) ? frame[199-i] : 1'b0;
            repeat(5) step();
            sck=1; repeat(5) step();
            if (!oe || (i<64 && miso!=snapshot[63-i])) $fatal(1,"MISO bit %d",i);
            sck=0; repeat(5) step();
            if (commit) $fatal(1,"early");
        end
        cs_n=1;
        repeat(6) begin step(); if (commit) ack++; end
        if (oe || ack!=int'(expect_ack)) $fatal(1,"ack %d",len);
    endtask
    logic [63:0] mask, x, y, exp_data, exp_drive;
    logic [31:0] seed;
    function automatic logic [31:0] rng(input logic [31:0] v);
        return v*32'd1664525+32'd1013904223;
    endfunction
    integer plant, flips, on_ticks, expected;
    bit old, want;
    integer logfd;
    initial begin
        logfd=$fopen("loops.csv","w");
        if(logfd==0) $fatal(1,"open trace");
        $fdisplay(logfd,"loop,tick,sample,output");
        reset_all();
        pads=64'h01ef23456789abcd;
        seed=123; exp_data=0; exp_drive=0;
        for (integer i=0;i<64;i++) begin
            seed=rng(seed); mask={seed,rng(seed)};
            seed=rng(rng(seed)); x={seed,rng(seed)};
            seed=rng(rng(seed)); y={seed,rng(seed)};
            send_frame({8'ha5,mask,x,y},200,1);
            exp_data=(exp_data&~mask)|(mask&y);
            exp_drive=(exp_drive&~mask)|(mask&x);
            if (data!=exp_data || drive!=exp_drive) $fatal(1,"mask");
        end
        for(integer i=0;i<204;i++) if(i!=200) send_frame({8'ha5,192'b0},i,0);
        send_frame('1,200,0); send_frame('1,456,0);
        if(data!=exp_data || drive!=exp_drive) $fatal(1,"malformed");
        inhibit=1; step(); if (drive!=0 || data!=0) $fatal(1,"inhibit");
        inhibit=0;
        cs_n=0; reset_all();
        repeat(205) begin sck=1; repeat(5) step(); sck=0; repeat(5) step();
            if(oe || commit) $fatal(1,"low at reset"); end
        cs_n=1; repeat(6) step();
        if(data!=0 || drive!=0) $fatal(1,"partial restart");
        $display("PASS Pinzilla: 64 masked writes, snapshots, 205 rejected frames");

        big_cs=1; repeat(6) step(); big_cs=0; repeat(6) step();
        for(integer i=262;i>=0;i--) begin
            big_mosi=FULL[i]; repeat(5) step(); big_sck=1; repeat(5) step();
            if(i>=178 && big_miso!=ALT[i-178]) $fatal(1,"wide read");
            big_sck=0; repeat(5) step();
        end
        big_cs=1; repeat(3) step();
        if (!big_ack || big_oe || big_drive!=1 || big_data!={1'b1,83'b0,1'b1})
            $fatal(1,"wide frame");
        $display("PASS Pinzilla 85: 263 clocks, outermost pads");
        permit=1; arm=0; reset_all(); arm=1; step();
        if(gates!=8'ha5 || !en) $fatal(1,"arm");
        fault=1; #1; if(gates!=0 || en) $fatal(1,"direct");
        step(); fault=0; step();
        if(!locked || !tiny_lock || en || gates!=0) $fatal(1,"restart");
        arm=0; step(); arm=1; step(); permit=0; step(); permit=1; step();
        if(en || gates!=8'ha5) $fatal(1,"permit");
        $display("PASS Tripwire + Tiny ASIC: trip priority, held re-arm, permit loss");

        valid=1; low=1000; high=1100; reset_all();
        for(integer i=0;i<4096;i++) begin
            sample=i[11:0]; step();
            if(heat!=(i<1100)) $fatal(1,"rising");
        end
        for(integer i=4095;i>=0;i--) begin
            sample=i[11:0]; step();
            if(heat!=(i<=1000)) $fatal(1,"falling");
        end
        valid=0; step(); if(heat) $fatal(1,"sensor");
        valid=1; low=high; step(); if(heat) $fatal(1,"band");
        low=1000; plant=1000; flips=0;
        for(integer i=0;i<5000;i++) begin
            sample=plant[11:0]; old=heat; step();
            $fdisplay(logfd,"thermal,%0d,%0d,%0d",i,sample,heat);
            if (old!=heat) flips++;
            plant+=heat?7:-3;
            if (plant<998 || plant>1106) $fatal(1,"thermal bound");
        end
        $display("PASS Thermostat: 8192 sweep points, model transitions=%0d",flips);
        reset_all(); high=100; plant=0; on_ticks=0; want=0;
        for(integer i=0;i<4096;i++) begin
            start=(i%32)==0; sample=plant[11:0];
            if(plant>=100) want=0; else if(start) want=1;
            step(); if(gate!=want) $fatal(1,"cycle %d",i);
            $fdisplay(logfd,"current,%0d,%0d,%0d",i,sample,gate);
            if(gate) begin on_ticks++; plant+=9; end
            else plant=plant>3?plant-3:0;
            if (plant>108) $fatal(1,"peak");
        end
        sample=100; start=1; step(); sample=0; step();
        if(!cut || gate) $fatal(1,"held start");
        start=0; step(); start=1; step(); valid=0; step(); valid=1; step();
        if(gate || !cut) $fatal(1,"invalid");
        $display("PASS Current Keeper: 128 periods, on ticks=%0d",on_ticks);

        pins=0; reset_all();
        for(integer i=0;i<=80;i++) begin
            for(integer k=0;k<4;k++) pins[k]=(i%(7+k)<(k+1));
            step();
            for(integer k=0;k<4;k++) begin
                if(ready[k]!=(i!=0 && i%(7+k)==0)) $fatal(1,"strobe");
                if(ready[k] && (int'(widths[16*k+:16])!=k+1 ||
                    int'(periods[16*k+:16])!=7+k || overflow[k])) $fatal(1,"capture");
            end
        end
        pins=0; reset_all(); pins=1; step(); pins=0; repeat(65534) step();
        pins=1; step(); if(overflow[0] || periods[15:0]!=65535) $fatal(1,"max");
        pins=0; repeat(65535) step(); pins=1; step();
        if(!overflow[0]) $fatal(1,"sat");
        $display("PASS Pulse Catcher: four simultaneous lanes, 65535/65536");

        high=1000;
        for(integer n=0;n<=40;n++) begin
            reset_all();
            for(integer j=0;j<n;j++) begin sample=j[11:0]; step(); end
            sample=1000; step(); valid=0; repeat(7) step(); valid=1;
            for(integer j=1;j<=4;j++) begin
                if(frozen) $fatal(1,"early freeze");
                sample=1000+j[11:0]; step();
            end
            sample=42; repeat(18) step();
            if(!frozen || int'(used)!=(n>11?16:n+5)) $fatal(1,"freeze");
            for(integer j=0;j<16;j++) begin
                idx=j[3:0]; #1;
                expected=j+(n>11?n-11:0);
                if(expected>=n) expected=1000+expected-n;
                if(j>=int'(used)) expected=0;
                if(int'(value)!=expected) $fatal(1,"ring %d %d",n,j);
            end
        end
        $display("PASS Event Recorder: 41 trigger offsets, invalid gaps, frozen data");

        reset_all(); heartbeat=1; repeat(8) begin step(); if(alive!=255) $fatal(1,"lease"); end
        repeat(12) begin step(); if(alive!=0) $fatal(1,"stuck"); end
        heartbeat=0; step(); heartbeat=1; step(); if(alive!=255) $fatal(1,"renew");
        $display("PASS Dead Man: deadline, stuck high and renewal");

        reset_all(); push=1;
        for(integer j=0;j<8;j++) begin sample=10+j[11:0]; step(); end
        if(can_push) $fatal(1,"backpressure");
        tick=1; sample=888; step(); if(wave!=10) $fatal(1,"first");
        for(integer j=1;j<=24;j++) begin
            sample=19+j[11:0]; push=j<=8; step();
            if(int'(wave)!=(j>=16?20:10)+j%8) $fatal(1,"bank %d",j);
        end
        $display("PASS Wave Machine: bank swap at wrap, rejected push");

        reset_all();
        for(integer i=0;i<14;i++) begin
            pin_in=(i%2==0 && i<=8); step();
            if(pulse_out!=(i>=8 && i<=10) || dropped!=(i==8)) $fatal(1,"translate");
        end
        $display("PASS Pulse Translator: divide, delay, width and overrun");
        $fclose(logfd);
        $finish;
    end
endmodule
