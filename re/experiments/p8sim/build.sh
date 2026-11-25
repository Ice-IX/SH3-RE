#!/bin/sh
# build.sh OUT: our SH3Sim.act into OUT (build_dll.py, --keep-objs, 2 cl jobs), then matchcheck.py (every
# ltcgmatch MATCH function compared by code in the functional build) into OUT/matchcheck.txt.  (P8)
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
# (build_dll.py reuses the objects already in OUT without looking at the sources: always build into a fresh OUT)
rm -rf "$1"
python "$ROOT/re/tools/build_dll.py" sh3sim "$1" --keep-objs --jobs 2 | tail -3
python "$ROOT/re/experiments/p8sim/matchcheck.py" "$1/SH3Sim.act" --json "$1/matchcheck.json" > "$1/matchcheck.txt"
tail -1 "$1/matchcheck.txt"
