#!/bin/sh
# build.sh TAG: our SH3Sim.act (the recipe as it stands: SH3SIM_CP + CPSim.cpp) into E:\SH3\build\n2\TAG
# (fresh OUT, deps from b1), then fncode.py against the no-define build bnd.  (N2)
ROOT=/e/SH3
rm -rf "$ROOT/build/n2/$1"
timeout 1200 python "$ROOT/re/tools/build_dll.py" sh3sim "E:/SH3/build/n2/$1" --keep-objs --jobs 2 \
  --implib-dir E:/SH3/build/n2/b1/deps > "$ROOT/build/n2/$1.log" 2>&1
tail -1 "$ROOT/build/n2/$1.log"
grep -i "error\|warning C" "$ROOT/build/n2/$1.log" | head
python "$ROOT/re/experiments/cpdll/n2/fncode.py" "$ROOT/build/n2/bnd/SH3Sim.act" "$ROOT/build/n2/$1/SH3Sim.act" | grep -v "layout\|only in"
