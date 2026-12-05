#!/bin/sh
# Build Riyaz: base/tools/build.py on the app (any of its flags: --host, --web, --release X.Y, --no-ble ...).
set -e
cd "$(dirname "$0")"
PY="${PYTHON:-python3}"
[ -x base/.venv/bin/python ] && [ -z "$PYTHON" ] && PY=base/.venv/bin/python
exec "$PY" base/tools/build.py app "$@"
