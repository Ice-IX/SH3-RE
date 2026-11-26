#!/bin/sh
# f_p6gen.sh FUNC...: P6's evidence runs (p6col/cases6.py) of FUNC with the generic edge recorder (eosB/site)
# instead of kbool's, for functions whose first 24 bytes are equal on both sides (kbool's recorder then logs
# nothing).  Edges: E:/SH3/build/eosB/cov/extra_sh3collisions_p6.jsonl; log: build/eosB/log/f_p6gen.<FUNC>.txt.
B=E:/SH3/build/eosB
ME=$(cd "$(dirname "$0")" && pwd)
export H6_NEW=${H6_NEW:-$B/b2/sh3collisions/SH3Collisions.act} EMUCHECK_FPX=1
export PYTHONPATH="$(cd "$ME/site" && pwd -W)" EOSB_COV_LOG=$B/cov/extra_sh3collisions_p6.jsonl EOSB_COV_OUT=$B/b2
cd "$ME/../p6col" || exit 2
for f in "$@"; do
    timeout 5400 python -u cases6.py $f > $B/log/f_p6gen.$f.txt 2>&1
    echo "exit $? $f: $(grep -- '->' $B/log/f_p6gen.$f.txt | tail -n 1 | cut -c1-200)"
done
