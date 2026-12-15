#!/bin/sh
# final.sh NEW OUTDIR: every P8 evidence run of cases.py on our build NEW, in batches of functions (each batch
# under `timeout 3500`, its log OUTDIR/batchN.txt, branch edges OUTDIR/cov/batchN.*), then summ.py over all
# logs into OUTDIR/summary.txt.  (P8, docs/dll-rebuild/P8.md)
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
NEW=$1
OUT=$2
mkdir -p "$OUT/cov"
python "$ROOT/re/experiments/p8sim/runcases.py" "$NEW" --list 2>/dev/null | awk '{print $1}' | sort -u > "$OUT/fns.txt"
split -n l/6 -d "$OUT/fns.txt" "$OUT/part"
for p in "$OUT"/part*; do
  b=$(basename "$p")
  args=""
  for f in $(cat "$p"); do args="$args --only $f"; done
  P8_RUN_TIMEOUT=600 timeout 3500 python "$ROOT/re/experiments/p8sim/runcases.py" "$NEW" --jobs 3 \
    --cov "$OUT/cov/$b" $args > "$OUT/$b.txt" 2>&1
  python "$ROOT/re/experiments/p8sim/summ.py" "$OUT/$b.txt" > "$OUT/$b.summ"
done
python "$ROOT/re/experiments/p8sim/summ.py" "$OUT"/part*.txt > "$OUT/summary.txt"
