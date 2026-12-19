#!/bin/sh
set -eu
cd "$(dirname "$0")"
src=$PWD
: "${XC8_ROOT:?XC8 root}" "${PIC18F_Q_DFP_ROOT:?Q pack root}" "${1:?fresh absolute directory}"
case "$1" in /*) mkdir "$1";; *) exit 2;; esac
cd "$1"
"$XC8_ROOT/bin/xc8-cc" -mcpu=18F56Q35 -mdfp="$PIC18F_Q_DFP_ROOT/xc8" \
    -O1 -DLOGIC_FIXTURE "$src/swiss_native.c" -Wl,-Map=native.map -o native.elf
test -s native.hex
"$XC8_ROOT/bin/pic-objdump" -d native.elf >native.dis
python3 "$src/swiss_replay.py" "$PWD"
