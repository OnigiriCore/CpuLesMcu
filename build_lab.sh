#!/bin/sh
# Cross-build only. This script does not program a board.
set -eu
cd "$(dirname "$0")"
if [ "${LOGIC_FIXTURE:-}" != 1 ]; then
    echo 'Active outputs! Read LAB.md before setting LOGIC_FIXTURE=1.' >&2
    exit 2
fi
: "${XC:?XC-DSC bin}" "${XC32:?XC32 bin}" "${XC8_ROOT:?XC8 root}" "${HAL:?public HAL}"
: "${DFP:?AK pack}" "${CK:?CK pack}" "${CM:?CM device}" "${T:?PIC16 pack}" "${Q:?PIC18 pack}"
: "${1:?fresh absolute output directory required}"
case "$1" in /*) out=$1;; *) exit 2;; esac
mkdir "$out"
src=$PWD
for n in 64 80 82 85; do
    python3 cook.py pinzilla "$out/map$n" --width "$n" --dfp "$DFP"
    if [ "$n" != 85 ]; then
        sed -e 's/^inhibit,RF7,/COMMIT,RF7,/' -e 's/^SDO1,RF3,/unused,RF3,/' \
            "$out/map$n/pads.csv" >"$out/raw$n.csv"
        grep -q '^COMMIT,RF7,' "$out/raw$n.csv"
        sed 's/^COMMIT,RF7,/HOLD_LOW,RF7,/' "$out/raw$n.csv" >"$out/stream$n.csv"
    fi
    if [ "$n" = 82 ]; then continue; fi
    for feedback in 35 39; do
        cc -std=c11 -Wall -Wextra -Werror -O2 -DPIN_WIDTH="$n" -DFEEDBACK="$feedback" \
            logic_test.c -o "$out/test$n"
        "$out/test$n" "$out/map$n/pads.csv"
    done
done

python3 bench_io.py test "$out"
python3 -B vectors.py "$out"
python3 timing.py >"$out/timing.csv"

dsc() {
    name=$1
    shift
    "$XC/xc-dsc-gcc" -mcpu="$part" -mdfp="$pack" -std=c11 -Wall -Wextra -Werror \
        -O2 -DLOGIC_FIXTURE "$@" -T "$pack/support/$fam/gld/p$part.gld" -o "$out/$name.elf"
    "$XC/xc-dsc-bin2hex" -mdfp="$pack" "$out/$name.elf"
    "$XC/xc-dsc-objdump" -mdfp="$pack" -d "$out/$name.elf" >"$out/$name.dis"
    grep -q '<_main>:' "$out/$name.dis"
}
part=33AK512MPS512 pack=$DFP/xc16 fam=dsPIC33A
for n in 64 80 85; do dsc "full$n" -DPIN_WIDTH="$n" pin_lab.c; done
for n in 64 80 82; do dsc "stream$n" -DPIN_WIDTH="$n" -DRAW_DMA -DSTREAM pin_lab.c; done
for n in 64 80 82; do dsc "raw$n" -DPIN_WIDTH="$n" -DRAW_DMA pin_lab.c; done
dsc "$part-arm" -DAPP=2 -DEDGE_ARM pwm_lab.c
for i in 2 4; do dsc "$part-$i" -DAPP="$i" pwm_lab.c; done
part=33CK256MP508 pack=$CK/xc16 fam=dsPIC33C
dsc "$part-arm" -DAPP=2 -DEDGE_ARM pwm_lab.c
for i in 2 4; do dsc "$part-$i" -DAPP="$i" pwm_lab.c; done

for variant in 3 5 6 7 8 8live 9; do
    extra=
    if [ "$variant" = 8live ]; then extra=-DLIVE; fi
    "$XC32/xc32-gcc" -mprocessor=PIC32CM1216MC00048 -mdfp="$CM" -std=c11 \
        -Wall -Wextra -Werror -O2 -I"$HAL/include" -I"$HAL/targets/pic32cm1216mc00048" \
        -DLOGIC_FIXTURE -DAPP="${variant%live}" $extra cm_lab.c -o "$out/cm$variant.elf"
    "$XC32/xc32-bin2hex" "$out/cm$variant.elf"
done
python3 -B cm_lab_test.py "$out"

pic() {
    mkdir "$out/$1-$2"
    (cd "$out/$1-$2"
     "$XC8_ROOT/bin/xc8-cc" -mcpu="$1" -mdfp="$3/xc8" -O1 -DLOGIC_FIXTURE \
        "$src/${2}_lab.c" -o "$2.elf"
     grep -iq '^ *sleep' "$2.s")
}
pic 16F13214 tiny "$T"
pic 18F56Q35 tiny "$Q"
pic 18F56Q35 lease "$Q"

python3 halt.py "$out/experimental"
python3 tail_audit.py "$out"
cd "$out"
python3 - <<'PY'
from pathlib import Path
images=sorted(Path('.').rglob('*.hex'))
if len(images)!=28:
    raise ValueError(images)
for image in images:
    records=image.read_text().splitlines()
    if not records or records[-1].upper()!=':00000001FF':
        raise ValueError(image)
    size=0
    for line in records:
        rec=bytes.fromhex(line[1:])
        if not line.startswith(':') or len(rec)!=5+rec[0] or sum(rec)%256:
            raise ValueError((image,line))
        if rec[3]==0:
            size+=rec[0]
    if not size:
        raise ValueError(image)
print('PASS 28 nonempty Intel HEX files with valid record checksums')
PY
sha256sum *.hex */*.hex > images.sha256
sha256sum -c images.sha256
