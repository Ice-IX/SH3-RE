#!/bin/sh
# final.sh NEW OUTDIR: every N2 evidence run on our build NEW (docs/community-patches/N2.md "Verification"),
# logs in OUTDIR.  OFF: p9 cases9.py (Reload + the five *Class ctors the link moved), p10 runcases (Detect), p8
# runcases (vf42), n2on.py (vf41, the obj_Sensor copy ctor; Reload again), each in mode absent and present
# against the Steam original.  ON: n2on.py / n2sub.py against GWX's SH3Sim, plus the negative controls.
# Environment: P10_KERNEL (our Kernel.dll).  NEW's directory needs deps\ (build_dll's OUT\deps).
ROOT=/e/SH3
NEW=$1
OUT=$2
X=$ROOT/re/experiments
SITE=E:/SH3/re/experiments/cpdll/n2/site
mkdir -p "$OUT"
rm -rf "$(dirname "$NEW")/n2cov"
cd $X/p9
for m in absent present; do
  H9_NEW=$NEW EMUCHECK_FPX=1 PYTHONPATH=$SITE N2CP="{\"mode\":\"$m\"}" timeout 3000 python cases9.py \
    10013360 1000c440 10010310 10011580 1001f340 10021180 > "$OUT/p9_$m.txt" 2>&1
done
H9_NEW=$NEW EMUCHECK_FPX=0 PYTHONPATH=$SITE N2CP='{"mode":"present"}' timeout 3000 python cases9.py 10013360 \
  > "$OUT/p9_present_nofpx.txt" 2>&1
cd $X/p10sim
for m in absent present; do
  PYTHONPATH=$SITE N2CP="{\"mode\":\"$m\"}" timeout 3000 python runcases.py "$NEW" --jobs 2 --only 10016d40 \
    > "$OUT/p10_det_$m.txt" 2>&1
done
cd $X/p8sim
for m in absent present; do
  PYTHONPATH=$SITE N2CP="{\"mode\":\"$m\"}" timeout 3000 python runcases.py "$NEW" --jobs 2 --only 10009f20 \
    > "$OUT/p8_vf42_$m.txt" 2>&1
done
cd $X/cpdll/n2
H9_NEW=$NEW timeout 3000 python n2on.py --save "$OUT/n2on.jsonl" > "$OUT/n2on.txt" 2>&1
H9_NEW=$NEW timeout 3000 python n2on.py --neg > "$OUT/n2on_neg.txt" 2>&1
# (one function per process: p8sim and p10sim both have a module named `cases`)
for f in 10016d40 10009f20; do
  timeout 3000 python n2sub.py "$NEW" --jobs 2 --only $f > "$OUT/n2sub_$f.txt" 2>&1
  timeout 3000 python n2sub.py "$NEW" --jobs 2 --only $f --neg > "$OUT/n2sub_neg_$f.txt" 2>&1
done
echo done > "$OUT/DONE"
