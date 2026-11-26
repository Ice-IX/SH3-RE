#!/bin/sh
# runs_B.sh: eosB fork B's added SH3Controllers coverage runs (EOS1_eosB.md, audit 4): P5's own run lines (p5cases.sh,
# the eosB copy of p5/cases.sh) for one function at a time, each with one extra input appended (P5EXTRA), at both
# x87 precisions with --fpx, the generic edge recorder on (edges to build/eosB/cov/extra_sh3controllers.jsonl).
# Usage: sh runs_B.sh [LABEL...]   (default: all).  One summary line per run and precision.
ME=$(cd "$(dirname "$0")" && pwd)
B=E:/SH3/build/eosB
export EOSB_COV_LOG=$B/cov/extra_sh3controllers.jsonl EOSB_COV_OUT=$B/b2
NEW=$B/p5/SH3Controllers.act
ALLOC0='--ret-of imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'
# EngAlloc failing at its N-th call only (N = 1..9): a counter at 0x07f00000 (zeroed by --mem); the other calls
# return distinct fresh blocks 0x07000000 + count * 0x10000 (generated memory, the same on both sides)
allocn() { echo "--mem 07f00000=00000000 --code imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=ff050000f007a10000f00783f80$1""7409c1e01005000000""07c331c0c3"; }
LABELS="$*"
r() {   # r LABEL FUNC EXTRA
  case " $LABELS " in "  "|*" $1 "*) ;; *) return ;; esac
  echo "== $1 ($2): $3"
  P5EXTRA="$3 --cases ${RB_CASES:-30}" timeout 2400 sh "$ME/p5cases.sh" "$NEW" "$2" 2>&1 | cut -c1-200
}
r flag-frame  10007a60 '--name ?g_nFlagFrame@@3IA=1001f120,1001f120 --set ?g_nFlagFrame@@3IA=0'
r flag-alloc0 10007a60 "$ALLOC0"
r flag-err    10007a60 '--hopt err=1'
r bird-alloc0 10002960 "$ALLOC0"
r bird-far    10002960 "--harness $ME/h_birdctrl_far.py --hopt pfar=1000"
r focus-alloc0 10008290 "$ALLOC0"
r label-cnt0  1000a470 '--ret-of indirect:0x068120a0=0'
r label-empty 1000a470 '--code indirect:0x06812070=8b442410c70000000000c21400'
r label-alloc2 1000a470 "$(allocn 2)"
r radar-alloc2 1000d010 "$(allocn 2)"
r sl-alloc2   1000dd40 "$(allocn 2)"
r sl-alloc3   1000dd40 "$(allocn 3)"
r sl-alloc4   1000dd40 "$(allocn 4)"
r radar-alloc0 1000d010 "$ALLOC0"
r radar-n0    1000d010 '--hopt ints=0x50:0:0,0x48:0:64,0x4c:0:20'
r radarup-neg 1000cd70 '--args f:0:2,f:-8:0 --hopt ints=0x50:1:6,0x5c:0:0,0x1cc:-3:8,0x170:0:4'
r cannon-nosub 1000bb20 '--ret-of imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0'
r sl-alloc0   1000dd40 "$ALLOC0"
