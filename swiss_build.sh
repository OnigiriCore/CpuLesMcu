#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${XC:?XC-DSC bin}" "${DFP:?AK pack}" "${CK:?CK pack}" "${1:?fresh absolute output directory}"
case "$1" in /*) out=$1;; *) exit 2;; esac
mkdir "$out"
build(){
 part=$1 pack=$2/xc16 family=$3
 "$XC/xc-dsc-gcc" -mcpu="$part" -mdfp="$pack" -std=c11 -Wall -Wextra -Werror \
   -O2 -DLOGIC_FIXTURE ${4:-} swiss_dsc.c -T "$pack/support/$family/gld/p$part.gld" -o "$out/$part${5:-}.elf"
 "$XC/xc-dsc-bin2hex" -mdfp="$pack" "$out/$part${5:-}.elf"
 "$XC/xc-dsc-objdump" -mdfp="$pack" -d "$out/$part${5:-}.elf" > "$out/$part${5:-}.dis"
 grep -i pwrsav "$out/$part${5:-}.dis"
}
build 33AK512MPS512 "$DFP" dsPIC33A
build 33CK256MP508 "$CK" dsPIC33C
build 33AK512MPS512 "$DFP" dsPIC33A -DSWISS_LIMIT -limit
build 33CK256MP508 "$CK" dsPIC33C -DSWISS_LIMIT -limit
src=$PWD
sh swiss_native.sh "$out/native"
for mode in BASE WIDE; do
 mkdir "$out/$mode"
 (cd "$out/$mode"
  "$XC8_ROOT/bin/xc8-cc" -mcpu=18F56Q35 -mdfp="$PIC18F_Q_DFP_ROOT/xc8" \
    -O1 -DLOGIC_FIXTURE "-DSWISS_$mode" "$src/swiss_q35.c" -o fixture.elf
  grep -i '^ *sleep' fixture.s
  "$XC8_ROOT/bin/xc8-cc" -mcpu=18F56Q35 -mdfp="$PIC18F_Q_DFP_ROOT/xc8" \
    -O1 -DLOGIC_FIXTURE "-DSWISS_$mode" -DSWISS_IMAGE -c "$src/swiss_q35.c" -o active.p1)
done
