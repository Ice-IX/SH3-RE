#!/bin/sh
# p9each.sh LANE NLANES: P9's evidence (p9/cases9.py) one function per process (each process writes its branch
# edges at exit), every NLANES-th function in lane LANE.  Edges: E:/SH3/build/eosB/cov/p9.jsonl.<lane>.<func>;
# log: build/eosB/log/p9.<lane>.txt
L=${1:?lane}; N=${2:?lanes}
B=E:/SH3/build/eosB
export H9_NEW=${H9_NEW:-$B/sim/SH3Sim.act} EMUCHECK_FPX=1
unset PYTHONPATH
cd "$(dirname "$0")/../p9" || exit 2
i=0
for f in $(python -c "import sys; sys.path.insert(0, '.'); import cases9_defs; from c9lib import CASES; print(' '.join(CASES))"); do
    if [ $((i % N)) -eq "$L" ]; then
        timeout 5400 python -u cases9.py --cov $B/cov/p9.jsonl.$L.$f $f
        echo "exit $? $f"
    fi
    i=$((i + 1))
done > $B/log/p9.$L.txt 2>&1
echo "p9each $L done" >> $B/log/p9.$L.txt
