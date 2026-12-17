#!/bin/sh
# Absolute paths. No download, programming, configuration bits or board I/O.
set -eu
cd "$(dirname "$0")"
: "${CK:?CK MP pack root}" "${CM:?CM device directory}" "${XC32:?XC32 bin}"
sh ak_check.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"$XC/xc-dsc-gcc" -mcpu=33CK256MP508 -mdfp="$CK/xc16" -std=c11 -Wall -Wextra -Werror -O2 \
    -I"$HAL/include" -I"$HAL/targets/dspic33ck256mp508" ck_probe.c \
    -T "$CK/xc16/support/dsPIC33C/gld/p33CK256MP508.gld" -o "$tmp/ck.elf"
"$XC/xc-dsc-nm" -mdfp="$CK/xc16" "$tmp/ck.elf" > "$tmp/symbols"
grep -q ' _ck_stage$' "$tmp/symbols"
echo "PASS CK link and staging symbol"
"$XC32/xc32-gcc" -mprocessor=PIC32CM1216MC00048 -mdfp="$CM" -std=c11 -Wall -Wextra -Werror -O2 \
    -I"$HAL/include" -I"$HAL/targets/pic32cm1216mc00048" cm_probe.c \
    -Wl,-u,cm_stage -o "$tmp/cm.elf"
python3 cm_test.py "$tmp/cm.elf"
