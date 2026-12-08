#!/bin/sh
# Riyaz's tests: the host simulator built from the app, then every script in app/tests (except the manual's
# screenshots) run against it. A failed expectation makes the simulator exit non-zero.
set -e
cd "$(dirname "$0")/.."
sh build.sh --host
out=app/build/host
for t in app/tests/*.txt; do
    case "$t" in *screens.txt|*demo.txt) continue ;; esac
    echo "== $t"
    "$out/riyaz_host" "$t" "$out" > "$out/$(basename "$t" .txt).log" 2>&1 || { tail -30 "$out/$(basename "$t" .txt).log"; exit 1; }
done
echo "all host tests passed"
