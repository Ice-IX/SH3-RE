#!/bin/sh
# N3 OFF evidence (docs/community-patches/N3.md "Verification: off"): the hooked functions of OUR EnvSim.act with
# every community-patch gate 0 against the STEAM original, the existing func_eq / P4 / eosB evidence runs re-run
# in two states: "absent" (no interface: g_cpEnvSim all zero, as at load without CP_GetInterface) and "present"
# (an options pointer at 0x00a00000, every switch 0, a zero CPPluginOptions block).  Run from re/:
#   sh experiments/cpdll/envsim/off.sh ORIG_COPY ENV_DLL [CASES_SCALE] [-- extra args]
# Both precisions (0x037f, 0x027f, 0x007f), seeds 1 and 7.  The reads of our gate are not compared (cpenv.py
# --skip-read new:...): the original has no such data.
O=$1; V=$2; shift 2
EXTRA="$*"
RC=0
EMU="python experiments/cpdll/envsim/cpenv.py"
M="${V%.act}.map"
sym() { grep " $1 " "$M" | head -1 | awk '{print $3}'; }
GATE="--skip-read new:?g_cpEnvSim@@3UCPEnvSimGate@@A:8"
# Animate: our build loads MsgNet::GetDefaultMessenger's import address into ebx before the m_bMaster test (the
# extra branches changed cl's register caching); on the non-master path it is read and never called.  The
# IAT slot is constant; the calls themselves are compared in the trace (N3.md "Off: Animate").
# (Both sides' slot: the original's is 0x10015244.)
IATMSG="--skip-read new:__imp_?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ:4 --skip-read orig:10015244-10015248"
PRESENT="--set-side new:?g_cpEnvSim@@3UCPEnvSimGate@@A+4=0x00a00000:4 --mem 0x00a00000=$(python -c "print('00'*0x50)") --skip-read new:00a00000-00a00050"
run() { name=$1; shift
  for st in absent present; do
    if [ $st = present ]; then S="$PRESENT"; else S=""; fi
    for fp in 0x037f 0x027f 0x007f; do for sd in 1 7; do
      all=$($EMU "$@" $GATE $S --fpcw $fp --seed $sd $EXTRA 2>&1)
      out=$(echo "$all" | grep " cases: \|recorded\|Error\|error" | tail -2 | tr '\n' ' ')
      echo "$name/$st/$fp/s$sd: $out" | cut -c1-300
      case "$out" in *PASS*) ;; *) RC=1; echo "$all" | grep -A6 "^  case\|DIFFERENT:" | head -24;; esac
    done; done
  done; }
E="--image envsim --new $V --original $O"
H="experiments/p4"
GUSTS=$(python $H/pairaddr.py "$O" "$V" 1000d8c0 '?Animate@SEnvMgr@@QAEXM@Z' 100202bc)
GU="--name gusts=100202bc,$GUSTS --name g48=10020048,10020048"
MSGR="--ret-of imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ=0x05f00000 --mem 0x05f00000=0001f005 --mem 0x05f00100=1000f0052000f005 --pop 5f00020=12"
FLR="--follow 100015a0=$(sym '?floor@@YAMM@Z')"
EMUCHECK_NULL_FAULT=1; export EMUCHECK_NULL_FAULT
# SEnvMgr::Animate: P4b's run (h_animate.py) and eosB's (h_animate_map.py: a real ship list and multimap)
run Animate 1000d8c0 $E $IATMSG --cases ${N1:-40} --max-insns 50000 $GU $MSGR $FLR --follow '?RandomRange@@YAMMM@Z' --harness $H/h_animate.py
run AnimateMap 1000d8c0 $E $IATMSG --cases ${N2:-80} --max-insns 80000 $GU $MSGR $FLR --follow '?RandomRange@@YAMMM@Z' --follow '?find@EnvShipMap@@QAE?AUiterator@1@ABH@Z' --harness experiments/eosB/h_animate_map.py
unset EMUCHECK_NULL_FAULT
# FogTable::GetRange (MATCH before; now hooked): generated table, indices 0..3, both outputs compared
run GetRange 10003bc0 $E --cases ${N3:-200} --harness experiments/cpdll/envsim/h_getrange.py --hopt mode=off
exit $RC
