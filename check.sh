#!/bin/sh
set -eu
umask 077
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
for f in bridge.sv tb.sv uart_tx.sv bench.cpp profiles.sv paired.cpp; do cp "$src/$f" .; done
verilator --binary --timing --top-module tb -j 2 --Mdir obj_spi bridge.sv tb.sv >spi-build.log 2>&1 || { cat spi-build.log; exit 1; }
./obj_spi/Vtb
verilator --cc --exe --build --top-module uart_tx -j 2 --Mdir obj_uart uart_tx.sv bench.cpp >uart-build.log 2>&1 || { cat uart-build.log; exit 1; }
./obj_uart/Vuart_tx
verilator --cc --exe --build --top-module paired -j 2 --Mdir obj_pair bridge.sv uart_tx.sv profiles.sv paired.cpp >pair-build.log 2>&1 || { cat pair-build.log; exit 1; }
./obj_pair/Vpaired
for top in bridge gpio_uart pwm_uart; do
 yosys -p "read_verilog -sv bridge.sv uart_tx.sv profiles.sv; synth -flatten -top $top; abc -lut 4; check -assert; write_verilog -noattr $top.v; stat" >"$top.log" 2>&1 || { cat "$top.log"; exit 1; }
 yosys -Q -T -p "read_verilog $top.v; hierarchy -check -top $top; check -assert" >/dev/null
 echo "Generic LUT and FF, Verilog-2005 reparse: $top"
 sed -n '/=== /,$p' "$top.log" | grep -E 'cells:|\$_SDFF|\$_DFF|\$lut' | tail -7
done
