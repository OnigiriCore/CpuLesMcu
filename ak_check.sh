#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${XC:?XC-DSC 4 bin}" "${DFP:?dsPIC33AK-MP_DFP 1.6.273 root}" "${HAL:?Onigiri_PeripheralCore root}"
pack="$DFP/xc16"
grep -q '<release version="1.6.273"' "$DFP/Microchip.dsPIC33AK-MP_DFP.pdsc"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for pad in RB3 RF0 RC0 RZ9; do
    if python3 cook.py pinzilla "$tmp/bad" --dfp "$DFP" --omit "$pad" 2>"$tmp/error"; then exit 1; fi
    grep -q "unknown or already reserved" "$tmp/error"
done
python3 cook.py pinzilla "$tmp/reduced" --width 84 --dfp "$DFP" --omit RA0
if python3 cook.py pinzilla "$tmp/over" --width 85 --dfp "$DFP" --omit RA0 2>"$tmp/error"; then exit 1; fi
grep -q "only 84" "$tmp/error"
for n in 64 85; do
    dir="$tmp/$n"
    python3 cook.py pinzilla "$dir" --width "$n" --dfp "$DFP"
    cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all \
        -I"$HAL/include" -I"$dir" ak_test.c -o "$dir/test"
    "$dir/test"
    "$XC/xc-dsc-gcc" -mcpu=33AK512MPS512 -mdfp="$pack" -std=c11 -Wall -Wextra -Werror -O2 \
        -I"$HAL/include" -I"$dir" ak_probe.c -T "$pack/support/dsPIC33A/gld/p33AK512MPS512.gld" \
        -Wl,-Map="$dir/probe.map" -o "$dir/probe.elf"
    "$XC/xc-dsc-nm" -mdfp="$pack" -u "$dir/probe.elf" > "$dir/undefined"
    awk 'NF && !(NF == 2 && $1 == "w" && $2 ~ /^__(RAMFUNC_END|RAMFUNC_START|has_user_init|user_init)$/) {print; exit 1}' "$dir/undefined"
    "$XC/xc-dsc-nm" -mdfp="$pack" "$dir/probe.elf" > "$dir/symbols"
    for sym in scan_inputs stage_limit mcu_hal_gpio_configure mcu_hal_gpio_read mcu_hal_gpio_write; do
        grep -q " _$sym$" "$dir/symbols"
    done
    echo "PASS $n lanes: DFP plan, host mock, MCU HAL, XC-DSC link, symbol checks"
done
