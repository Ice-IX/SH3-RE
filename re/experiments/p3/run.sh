#!/bin/sh
# run.sh IMAGE LOG FUNC [emucheck args...]: one P3 evidence run: p3emu.py (re/tools/emucheck.py --fpx plus the
# P3_GEN hand-made inputs and a branch-edge log per side into $P3_WORK/cov/LOG.jsonl).
# P3_WORK (default E:/SH3/build/p3) holds: orig/ (COPIES of the three original images), base/ (build_all_dlls.py
# output: our builds of the dependencies), $NEWDIR/<image>/ (default it/: build_dll.py output of the image).
IMAGE=$1; LOG=$2; FUNC=$3; shift 3
ND=${NEWDIR:-it}
case $IMAGE in
  utils) O=Utils.dll; N=$ND/utils/Utils.dll;;
  simdata) O=SimData.dll; N=$ND/simdata/SimData.dll;;
  effectmanagers) O=EffectManagers.act; N=$ND/effectmanagers/EffectManagers.act;;
esac
HERE=$(cd "$(dirname "$0")" && pwd)
W=${P3_WORK:-E:/SH3/build/p3}
mkdir -p "$W/cov"
export P3_COVLOG="$W/cov/$LOG.jsonl"
exec python "$HERE/p3emu.py" "$FUNC" --image $IMAGE --new "$W/$N" --original "$W/orig/$O" --dlls "$W/base" --fpx "$@"
