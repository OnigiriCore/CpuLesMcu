#!/bin/bash
set -eu
cd "$(dirname "$0")"
[[ $1 == /* && ${LOGIC_FIXTURE:-} == 1 ]] || exit 2
out=$1
mkdir "$out"
case "$2" in
cm)
for spec in routes:{1..9} events:{3,5,6,7,8,9} routes:6avg; do
 a=${spec#*:}; f=${spec%:*}; extra=()
 if [[ $a == 6avg ]]; then extra=(-DAVG4); fi
 "$XC32/xc32-gcc" -mprocessor=PIC32CM1216MC00048 -mdfp="$CM" -O2 -std=c11 -Wall -Wextra -Werror -DLOGIC_FIXTURE -DAPP="${a%avg}" "${extra[@]}" "$f.c" -o "$out/$f-$a.elf"
done;;
q35)
for spec in axis:SCAN28 axis:RAIL axis:LIVE bento_mvio:BURST bento_mvio:SPLIT bento_lease:BENTO_LEASE; do
 f=${spec%:*}; a=${spec#*:}; flags=(-D"$a")
 case $a in RAIL) flags=(-DSCAN28 -DSCAN_RAIL);; LIVE) flags+=(-DWAVE37);; esac
 mkdir "$out/$a"; cp "$f.c" "$out/$a/"
 (cd "$out/$a"; "$XC8_ROOT/bin/xc8-cc" -mcpu=18F56Q35 -mdfp="$PIC18F_Q_DFP_ROOT/xc8" -O1 -DLOGIC_FIXTURE "${flags[@]}" "$f.c" -o native.elf)
done;;
*) exit 2;;
esac
