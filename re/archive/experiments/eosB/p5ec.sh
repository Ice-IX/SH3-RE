#!/bin/sh
# p5ec.sh NEW FUNC [p5emu args...]: p5/ec.sh for eosB: both x87 precisions, --fpx, --pair-statics.  Default: p5emu.py
# run under fptrace.py (each one-sided x87 multiset entry printed with its eip, FPTRACE_CASES cases).  With
# EOSB_COV_LOG set: a plain p5emu.py run with the generic edge recorder (eosB/site; EOSB_COV_OUT = our build_all
# output) instead, for functions whose first bytes are equal on both sides (kbool's recorder skips those).
NEW=$1; FUNC=$2; shift 2
ME=$(cd "$(dirname "$0")" && pwd)
P5=$ME/../p5
# (coverage mode: P5EXTRA = extra p5emu args appended to every run, e.g. an EngAlloc failure; P5FPXOPT defaults to --fpx)
P5FPXOPT=${P5FPXOPT---fpx}
for fp in ${P5FPCW:-0x037f 0x027f 0x007f}; do
  if [ -n "$EOSB_COV_LOG" ]; then
    PYTHONPATH="$(cd "$ME/site" && pwd -W)" python "$P5/p5emu.py" "$FUNC" --image sh3controllers --new "$NEW" \
      --dlls "$(dirname "$NEW")/deps" --pair-statics $P5FPXOPT --fpcw $fp "$@" $P5EXTRA 2>&1 | grep "cases:"
  else
    python "$ME/fptrace.py" "$P5/p5emu.py" "$FUNC" --image sh3controllers --new "$NEW" --dlls "$(dirname "$NEW")/deps" \
      --pair-statics --fpx --fpcw $fp "$@" $P5EXTRA 2>&1 | grep -v "unnamed statics paired" | grep "fptrace\|cases:"
  fi
done
