#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 -B - <<'PY' > "$out/data"
import random,sys
from swiss import encode,validate
r=random.Random(35)
for n in range(4096):
    g=r.randrange(65536)
    duty=(n*16,(4095-n)*16)+tuple(r.randrange(4096)*16 for _ in range(4))
    data=encode(g,*duty)
    assert validate(data)==(g,duty)
    assert data[14:]==bytes((n>>4,(4095-n)>>4))
    sys.stdout.buffer.write(data)
for bad in (data[:-1],data+b'X',data[:-1]+b'X'):
    try: validate(bad)
    except ValueError: continue
    raise AssertionError(bad)
PY
for name in Swiss SwissWide SwissCheck; do
 case "$name" in SwissWide) flag=-DWIDE;; SwissCheck) flag=-DCHECKED;; *) flag=-DBASE;; esac
 "${VERILATOR:-verilator}" --cc --exe --build -j 3 --Mdir "$out/$name" --top-module Swiss \
    -CFLAGS "$flag -UNDEBUG" "$name.v" "$PWD/swiss_test.cpp"
 "$out/$name/VSwiss" < "$out/data"
done
