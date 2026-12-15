#!/bin/sh
# runall.sh [OUT]: package P12's evidence runs (docs/dll-rebuild/P12.md) against our Multiplayer.act in OUT
# (default E:/SH3/build/p12/out; built with `python re/tools/build_dll.py multiplayer OUT`).  Every harness at
# both x87 precisions; P12_RECORD=1 writes the passing functions' emucheck lines into
# re/tools/data/func_eq/multiplayer.json.  Branch edges: OUT/cov/p12*.jsonl (p12cov.py LOG multiplayer DLL FUNC).
HERE=$(cd "$(dirname "$0")" && pwd)
export P12_OUT=${1:-E:/SH3/build/p12/out}
export PYTHONUNBUFFERED=1
mkdir -p "$P12_OUT/cov"
rm -f "$P12_OUT"/cov/p12*.jsonl
FAILS=0
for h in p12a p12b p12c p12d; do
    (cd "$HERE" && python $h.py) || FAILS=$((FAILS + 1))
done
echo "harnesses failed: $FAILS"
[ $FAILS -eq 0 ]
