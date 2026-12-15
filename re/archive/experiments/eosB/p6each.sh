#!/bin/sh
# p6each.sh LANE NLANES: P6's evidence (p6col/cases6.py) one function per process, so that each process writes its
# branch edges at exit (cases6.py `all` in one process loses every edge when its timeout kills it).  Lane LANE of
# NLANES takes every NLANES-th function.  Edges: E:/SH3/build/eosB/cov/p6.jsonl.<lane>; log: build/eosB/log/p6.<lane>.txt
L=${1:?lane}; N=${2:?lanes}
B=E:/SH3/build/eosB
export H6_NEW=${H6_NEW:-$B/b2/sh3collisions/SH3Collisions.act} EMUCHECK_FPX=1
unset PYTHONPATH
cd "$(dirname "$0")/../p6col" || exit 2
i=0
for f in $(grep "^@case" cases6.py | awk -F"'" '{print $2}'); do
    if [ $((i % N)) -eq "$L" ]; then
        timeout 5400 python -u cases6.py --cov $B/cov/p6.jsonl.$L $f
        echo "exit $? $f"
    fi
    i=$((i + 1))
done > $B/log/p6.$L.txt 2>&1
echo "p6each $L done" >> $B/log/p6.$L.txt
