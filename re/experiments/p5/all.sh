#!/bin/sh
# all.sh NEW OUTPREFIX ADDR...: for each function address, its cases.sh runs with --fpx (OUTPREFIX.fpx.txt) and,
# when one of them differs, the same runs with --fpx off (OUTPREFIX.nofpx.txt).  Coverage logs in $P5COVDIR.
NEW=$1; P=$2; shift 2
HERE=$(cd "$(dirname "$0")" && pwd)
for a in "$@"; do
  sh "$HERE/cases.sh" "$NEW" "$a" > "$P.$a.tmp" 2>&1
  cat "$P.$a.tmp" >> "$P.fpx.txt"
  if awk '{for(i=1;i<=NF;i++) if($i=="DIFFERENT" && $(i-1)>0) f=1} END{exit !f}' "$P.$a.tmp"; then
    P5FPX=0 sh "$HERE/cases.sh" "$NEW" "$a" >> "$P.nofpx.txt" 2>&1
  fi
  rm -f "$P.$a.tmp"
done
echo "all.sh done"
