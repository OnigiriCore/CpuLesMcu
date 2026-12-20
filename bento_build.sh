#!/bin/bash
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for spec in duplex85:1 duplex85:2 io:1 io:2 io:3 io:4 io:5 bench:1 bench:2 bench:3 bench:4 bench:5 logic:6 logic:7 limit:2 limit:4; do
 i=${spec#*:}; name=${spec%:*}; echo "$name"
 extra=()
 if [[ $name == duplex85 ]]; then extra=(-DBENTO_IDLE); if [[ $i == 2 ]]; then extra+=(-DENABLE_STEP); fi; fi
 xc-dsc-gcc -mcpu=33AK512MPS512 -mdfp="${D:?}" -DLOGIC_FIXTURE -DAPP=$i "${extra[@]}" -O2 -Wall -Werror "$name.c" -T "$D/support/dsPIC33A/gld/p33AK512MPS512.gld" -o "$out/$i.elf"
 xc-dsc-objdump -mdfp="$D" -d "$out/$i.elf" >"$out/$i.dis"
 echo APP=$i
 grep -Ei "pwrsav +#0x1" "$out/$i.dis"
 xc-dsc-nm -mdfp="$D" -S "$out/$i.elf"|grep -E '_(status|samples|lab_status)$'
done
