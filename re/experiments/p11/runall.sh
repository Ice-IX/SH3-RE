#!/bin/sh
# runall.sh [OUT]: package P11's evidence: builds Sound.act into OUT (default E:/SH3/build/p11/final) and runs every
# harness of this directory on it (P11_RECORD=1: each passing function's emucheck evidence line goes to
# re/tools/data/func_eq/sound.json).  Two harnesses at a time; each under a timeout; logs in OUT/log.
OUT=${1:-E:/SH3/build/p11/final}
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE" || exit 2
[ -f "$OUT/Sound.act" ] || timeout 3000 python ../../tools/build_dll.py sound "$OUT" --jobs 2 || exit 2
mkdir -p "$OUT/log"
export P11_OUT=$OUT P11_DLL=$OUT/Sound.act
run() {     # run NAME ARGS...: one harness, its output in OUT/log/NAME.txt
  n=$1; shift
  P11_RECORD=${REC:-1} timeout 5400 python -u "$@" > "$OUT/log/$n.txt" 2>&1
  echo "$n: exit $? ($(grep -c '^FAIL' "$OUT/log/$n.txt") failing runs)"
}
( run mpg_header mpg_header.py; run l3_bits l3_bits.py; run l3_layer l3_layer.py; run sound sound_cases.py ) &
( run l3_deq l3_deq.py; run game game_cases.py; run file file_cases.py; REC=0 run ftol ftol.py ) &
wait
