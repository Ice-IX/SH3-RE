#!/bin/sh
# runlist.sh OUT HARNESS... : run the named harnesses (as runall.sh does, without the build) against OUT/all;
# lets runall.sh's list be split over parallel shells.
HERE=$(cd "$(dirname "$0")" && pwd)
export P2_OUT=$1; shift
mkdir -p "$P2_OUT/cov" "$P2_OUT/log"
cd "$HERE"
for s in "$@"; do
  rm -f "$P2_OUT/cov/$s.jsonl"
  python "$HERE/$s.py" "$P2_OUT/cov/$s.jsonl" > "$P2_OUT/log/$s.txt" 2>&1
  echo "== $s: $(grep -E 'runs,' "$P2_OUT/log/$s.txt" | tr '\n' ' ')"
done
