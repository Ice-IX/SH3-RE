#!/bin/sh
# runall.sh [OUT] : package P2's evidence (docs/dll-rebuild/P2.md).  Builds CameraManager, CameraBehavior,
# StateMachineCtl and SH3Sound (+ dependencies) with build_all_dlls.py into OUT/all (default E:/SH3/build/p2),
# then runs every harness of this directory against them; with P2_RECORD=1 each passing harness writes its
# emucheck evidence line into re/tools/data/func_eq/<image>.json.  Branch-edge logs: OUT/cov/*.jsonl
# (p2cov.py LOG IMAGE DLL FUNC prints the per-jcc coverage).  Logs: OUT/log/*.txt.
HERE=$(cd "$(dirname "$0")" && pwd)
export P2_OUT=${1:-${P2_OUT:-E:/SH3/build/p2}}
mkdir -p "$P2_OUT/cov" "$P2_OUT/log"
python "$HERE/../../tools/build_all_dlls.py" "$P2_OUT/all" --only cameramanager,camerabehavior,statemachinectl,sh3sound \
  || exit 2
cd "$HERE"
for s in cm_cases smc_small exec_cases say_cases wait_cases cb_axismsg cb_followpath cb_freemove cb_small cb_onexpl \
         snd_getstate snd_issub snd_airplane snd_ship snd_sub snd_sub_creak snd_sonar snd_shsound snd_ambient; do
  echo "== $s"
  rm -f "$P2_OUT/cov/$s.jsonl"
  python "$HERE/$s.py" "$P2_OUT/cov/$s.jsonl" > "$P2_OUT/log/$s.txt" 2>&1
  grep -E "runs,|^FAIL|Traceback|Error" "$P2_OUT/log/$s.txt" | cut -c1-200
done
