#!/bin/sh
# cov.sh LOG IMAGE NEW FUNC [p4emu args...]: one p4emu run with the branch-edge recorder (kbool's, the copy in
# experiments/p4/cov tells the sides apart by 4 KB of code: a function can sit at the same address in both
# builds), then the per-jcc coverage of FUNC on both sides (one-sided jccs listed).  Run from re/.
# ORIG is a COPY of the original in build/p4 (made by the package; never the vanilla file itself).
LOG=$1; IMAGE=$2; NEW=$3; FUNC=$4; shift 4
case $IMAGE in particles) ORIG=Particles.act;; envsim) ORIG=EnvSim.act;; esac
rm -f "$LOG"
PYTHONPATH="$(cd experiments/p4/cov && pwd -W)" BRANCHCOV_LOG="$LOG" \
BRANCHCOV_ORIG="$(cd ${ORIGDIR:-../build/p4} && pwd -W)/${ORIGFILE:-$ORIG}" BRANCHCOV_NEW="$NEW" \
  python experiments/p4/p4emu.py "$FUNC" --image "$IMAGE" --new "$NEW" ${ORIGFILE:+--original $ORIGDIR/$ORIGFILE} "$@" 2>&1 | tail -1 | cut -c1-400
python experiments/p4/branchcov.py "$LOG" "$FUNC" --image "$IMAGE" --new "$NEW" --ctx 3 ${ORIGFILE:+--orig $ORIGDIR/$ORIGFILE}
