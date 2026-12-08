#!/bin/sh
# Riyaz's unit tests: the pure-C modules (app/dsp, app/core) built with the host's compiler and run.
set -e
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
PY="${PYTHON:-python3}"
[ -x base/.venv/bin/python ] && [ -z "$PYTHON" ] && PY=base/.venv/bin/python   # (numpy, for the packer)
out=app/build/unit
mkdir -p "$out"
flags="-std=gnu99 -O2 -Wall -Wextra -Wno-unused-function -Iapp/dsp -Iapp/core -Ibase/include"
for t in tests/unit/test_*.c; do
    name=$(basename "$t" .c)
    case "$name" in
        test_dsp) src="app/dsp/tuning.c app/dsp/tanpura.c app/dsp/shruti.c app/dsp/space.c" ;;
        test_seq) src="app/core/seq.c app/core/library.c app/core/taals_gen.c" ;;
        test_tabla) src="app/dsp/tabla.c app/core/bank.c app/core/library.c app/core/taals_gen.c" ;;
        *) src="$(ls app/core/*.c 2>/dev/null) app/dsp/tuning.c" ;;
    esac
    echo "== $name"
    $CC $flags -o "$out/$name" "$t" $src -lm          # (-lm last: the GNU linker reads in order)
    if [ "$name" = test_tabla ]; then          # on a bank packed now (the recordings, or the stand-ins)
        "$PY" tools/pack_bank.py "$out/test.bank" --force > /dev/null
        "$out/$name" "$out/test.bank"
    else
        "$out/$name"
    fi
done
echo "all unit tests passed"
