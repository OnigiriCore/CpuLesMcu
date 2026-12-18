#!/bin/sh
# Build only. Never programs hardware.
set -eu
cd "$(dirname "$0")"
: "${XC:?XC-DSC bin}" "${DFP:?dsPIC33AK-MP_DFP 1.6.273 root}"
[ "${LOGIC_FIXTURE:-}" = 1 ] || { echo 'Read DUPLEX.md first' >&2; exit 2; }
case "${1:-}" in /*) out=$1;; *) echo 'Supply a fresh absolute output path' >&2; exit 2;; esac
mkdir "$out"
p=$DFP/xc16
python3 -B duplex_test.py "$DFP" "$out"
for name in sense85 duplex85; do
    flag=
    if [ "$name" = duplex85 ]; then flag=-DENABLE_STEP; fi
    "$XC/xc-dsc-gcc" -mcpu=33AK512MPS512 -mdfp="$p" -std=c11 -O2 \
        -Wall -Wextra -Werror -DLOGIC_FIXTURE $flag duplex85.c \
        -T "$p/support/dsPIC33A/gld/p33AK512MPS512.gld" -o "$out/$name.elf"
    "$XC/xc-dsc-bin2hex" -mdfp="$p" "$out/$name.elf"
    "$XC/xc-dsc-objdump" -mdfp="$p" -d "$out/$name.elf" >"$out/$name.dis"
    grep -q '<_main>:' "$out/$name.dis"
done
python3 -B - "$out" <<'PY'
import sys
from pathlib import Path
from tail_audit import audit
for image in sorted(Path(sys.argv[1]).glob("*.elf")):
    print(image.name, *audit(image))
PY
(cd "$out" && sha256sum *.elf *.hex *.dis *.csv > images.sha256)
