// Clocked reference circuits. All inputs are synchronous to clk unless noted.
// One active-high synchronous reset. Drive it for at least one rising edge.
// Pinzilla samples a mode-0 bus in the local domain. Hold each external
// phase for >= 5 clocks. CS must start high. MISO requires an external OE.
module pinzilla #(parameter integer N = 64) (
    input wire clk, rst, cs_n, sck, mosi, inhibit,
    input wire [N-1:0] pads,
    output wire miso, miso_oe,
    output reg [N-1:0] data, drive,
    output reg accepted
);
    localparam integer BITS = 8+3*N;
    localparam integer W = $clog2(BITS+2);
    reg [2:0] cs, sk;
    reg [1:0] si;
    reg [W-1:0] count;
    reg [BITS-1:0] rx;
    reg [N-1:0] tx;
    reg active, armed;
    wire [N-1:0] mask = rx[3*N-1:2*N];
    assign miso = tx[N-1];
    assign miso_oe = active && !cs_n && !rst && !inhibit;
    always @(posedge clk) begin
        accepted <= 0;
        if (rst || inhibit) begin
            cs <= 0; sk <= 0; si <= 0; armed <= 0;
            active <= 0; count <= 0; rx <= 0; tx <= 0;
            drive <= 0; data <= 0;
        end else begin
            cs <= {cs[1:0],cs_n}; sk <= {sk[1:0],sck}; si <= {si[0],mosi};
            if (cs[1]) begin
                armed <= 1;
                active <= 0;
                if (active && count == W'(BITS) && rx[BITS-1 -: 8] == 8'ha5 && !sk[1]) begin
                    drive <= (drive & ~mask) | (rx[2*N-1:N] & mask);
                    data <= (data & ~mask) | (rx[N-1:0] & mask);
                    accepted <= 1;
                end
            end else if (cs[2] && armed && !sk[1]) begin
                active <= 1; count <= 0; tx <= pads;
            end else if (active) begin
                if (sk[2:1] == 2'b01) begin
                    rx <= {rx[BITS-2:0],si[1]};
                    if (count <= W'(BITS)) count <= count + 1'b1;
                end
                if (sk[2:1] == 2'b10) tx <= {tx[N-2:0],1'b0};
            end
        end
    end
endmodule

// Reset locks outputs. A fresh arm edge is required after a fault.
module tripwire(input wire clk, rst, fault, arm, input wire [7:0] demand,
                output reg locked, output wire [7:0] gates);
    reg prev;
    assign gates = (rst || fault || locked) ? 8'b0 : demand;
    always @(posedge clk) begin
        prev <= arm;
        if (rst || fault) locked <= 1;
        else if (arm && !prev) locked <= 0;
    end
endmodule

module thermostat(input wire clk, rst, valid, input wire [11:0] sample, low, high,
                  output reg heat);
    always @(posedge clk)
        if (rst || !valid || low >= high || sample >= high) heat <= 0;
        else if (sample <= low) heat <= 1;
endmodule

// An over-limit sample wins over start and remains effective until a fresh period.
module current_keeper(input wire clk, rst, start, valid, demand,
                      input wire [11:0] sense, limit, output wire gate, output reg cut);
    wire stop = !valid || sense >= limit;
    reg prev;
    always @(posedge clk) begin
        prev <= start;
        if (rst || stop) cut <= 1;
        else if (start && !prev) cut <= 0;
    end
    assign gate = demand && !rst && !cut && !stop;
endmodule

// Four independent channels. Report completed high time and rise-to-rise
// interval together. 65535 ticks is exact; longer intervals flag overflow.
module pulse_catcher(input wire clk, rst, input wire [3:0] pins,
                     output reg [63:0] widths, periods, output reg [3:0] ready, overflow);
    genvar k;
    generate for (k=0;k<4;k=k+1) begin : lane
        reg prev, seen, lost;
        reg [15:0] age, hi;
        always @(posedge clk) begin
            prev <= pins[k];
            ready[k] <= 0;
            if (rst) begin
                seen <= 0; lost <= 0; age <= 0; hi <= 0; overflow[k] <= 0;
                widths[k*16 +: 16] <= 0; periods[k*16 +: 16] <= 0;
            end else if (pins[k] && !prev) begin
                ready[k] <= seen;
                overflow[k] <= lost;
                widths[k*16 +: 16] <= hi;
                periods[k*16 +: 16] <= age;
                seen <= 1; age <= 1; hi <= 1; lost <= 0;
            end else if (seen) begin
                if (&age) lost <= 1;
                else age <= age+1'b1;
                if (pins[k] && !(&hi)) hi <= hi+1'b1;
            end
        end
    end endgenerate
endmodule

// 16-word ring: up to 11 pre, one trigger and four post. Read only when frozen.
module event_recorder(input wire clk, rst, valid, input wire [11:0] sample, threshold,
                      input wire [3:0] index, output wire [11:0] value,
                      output reg frozen, output reg [4:0] used);
    reg [11:0] mem [0:15];
    reg [3:0] wr;
    reg [2:0] remaining;
    wire [3:0] addr = wr-used[3:0]+index;
    assign value = (frozen && {1'b0,index}<used) ? mem[addr] : 12'b0;
    always @(posedge clk) begin
        if (rst) begin
            wr <= 0; remaining <= 0; frozen <= 0; used <= 0;
        end else if (valid && !frozen) begin
            mem[wr] <= sample;
            wr <= wr+1'b1;
            if (used < 16) used <= used+1'b1;
            if (remaining != 0) begin
                remaining <= remaining-1'b1;
                if (remaining == 1) frozen <= 1;
            end else if (sample >= threshold) remaining <= 4;
        end
    end
endmodule

// A stuck-high heartbeat cannot keep the outputs enabled.
module dead_man(input wire clk, rst, heartbeat, input wire [7:0] demand,
                output wire [7:0] gates);
    reg prev;
    reg [3:0] left;
    always @(posedge clk) begin
        prev <= heartbeat;
        if (rst) left <= 0;
        else if (heartbeat && !prev) left <= 8;
        else if (left != 0) left <= left-1'b1;
    end
    assign gates = (rst || left == 0) ? 8'b0 : demand;
endmodule

// Load inactive bank in order. Complete tables swap only on wrap.
module wave_machine(input wire clk, rst, tick, push, input wire [11:0] word_in,
                    output wire can_push, output reg [11:0] wave);
    reg [11:0] table_mem [0:15];
    reg [2:0] rd, wr;
    reg bank, pending, running;
    assign can_push = !pending && !rst;
    always @(posedge clk) begin
        if (rst) begin
            rd <= 0; wr <= 0; bank <= 0; pending <= 0; running <= 0; wave <= 0;
        end else begin
            if (push && can_push) begin
                table_mem[{~bank,wr}] <= word_in;
                wr <= wr+1'b1;
                if (wr == 7) pending <= 1;
            end
            if (tick) begin
                if (pending && rd == 0) begin
                    bank <= ~bank; running <= 1; pending <= 0;
                    wave <= table_mem[{~bank,3'b0}]; rd <= 1;
                end else if (running) begin
                    wave <= table_mem[{bank,rd}]; rd <= rd+1'b1;
                end
            end
        end
    end
endmodule

// Every fourth rising edge, delay two ticks then pulse for three.
// Busy edges are dropped and indicated for one tick.
module pulse_translator(input wire clk, rst, pin_in, output wire pulse_out, output reg dropped);
    reg prev;
    reg [1:0] divider;
    reg [2:0] left;
    assign pulse_out = !rst && left > 0 && left <= 3;
    always @(posedge clk) begin
        prev <= pin_in; dropped <= 0;
        if (rst) begin divider <= 0; left <= 0; end
        else if (left != 0) begin
            left <= left-1'b1; dropped <= pin_in && !prev;
        end else if (pin_in && !prev) begin
            divider <= divider+1'b1;
            if (divider == 3) left <= 5;
        end
    end
endmodule

// Three inputs + two outputs. A held request cannot re-arm an interlock.
module tiny_asic(input wire clk, rst, permit, request, fault,
                 output reg locked, output wire enable);
    reg prev;
    always @(posedge clk) begin
        prev <= request;
        if (rst || !permit || fault) locked <= 1;
        else if (request && !prev) locked <= 0;
    end
    assign enable = !rst && !locked && permit && !fault && request;
endmodule
