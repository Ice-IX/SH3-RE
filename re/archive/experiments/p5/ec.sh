#!/bin/sh
# ec.sh NEW FUNC [p5emu/emucheck args...]: one P5 evidence run (SH3Controllers), both x87 precisions
# (0x027f and the game's 0x007f), with emucheck's x87 value multiset check (--fpx; P5FPX=0 turns it off) and
# --pair-statics (P5NOPAIR=1 leaves it out: it mis-pairs 0x1001f290, see P5.md), branch edges logged to $P5COV
# (re/experiments/kbool/sitecustomize.py) when set.
NEW=$1; FUNC=$2; shift 2
HERE=$(cd "$(dirname "$0")" && pwd)
FPX=--fpx
[ "$P5FPX" = 0 ] && FPX=
PAIR=--pair-statics
[ "$P5NOPAIR" = 1 ] && PAIR=
for fp in 0x037f 0x027f 0x007f; do
  if [ -n "$P5COV" ]; then
    PYTHONPATH="$HERE/../kbool" BRANCHCOV_LOG="$P5COV" BRANCHCOV_ORIG="$P5ORIG" BRANCHCOV_NEW="$NEW" \
      python "$HERE/p5emu.py" "$FUNC" --image sh3controllers --new "$NEW" --dlls "$(dirname "$NEW")/deps" \
        $PAIR $FPX --fpcw $fp "$@" 2>&1 | grep -v "unnamed statics paired" | tail -4
  else
    python "$HERE/p5emu.py" "$FUNC" --image sh3controllers --new "$NEW" --dlls "$(dirname "$NEW")/deps" \
      $PAIR $FPX --fpcw $fp "$@" 2>&1 | grep -v "unnamed statics paired" | tail -4
  fi
done
