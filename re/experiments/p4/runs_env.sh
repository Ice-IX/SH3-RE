#!/bin/sh
# P4 evidence runs for EnvSim.act (docs/dll-rebuild/P4.md).  Run from re/:
#   sh experiments/p4/runs_env.sh ENV_DLL [NAME...] [-- extra p4emu args, e.g. --record / --fpcw 0x007f]
V=$1; shift
NAMES=""
while [ $# -gt 0 ] && [ "${1#--}" = "$1" ]; do NAMES="$NAMES $1"; shift; done
EXTRA="$*"
RC=0
EMU="python experiments/p4/p4emu.py"
want() { [ -z "$NAMES" ] && return 0; for n in $NAMES; do [ "$n" = "$1" ] && return 0; done; return 1; }
run() { name=$1; shift; want "$name" || return 0
  for fp in 0x037f 0x027f 0x007f; do
    all=$($EMU "$@" --fpcw $fp $EXTRA 2>&1); out=$(echo "$all" | grep " cases: \|recorded\|Error\|error" | tail -2 | tr '\n' ' ')
    sub=$(echo "$all" | grep -o "fpx-subset: [0-9]*"); echo "$name/$fp: $out $sub" | cut -c1-300
    case "$out" in *PASS*) ;; *) RC=1;; esac
  done; }
E="--image envsim --new $V"

# pure math / small helpers (no harness: generic inputs; value classes for counts and indices)
HD="--harness experiments/p4/h_envdate.py"
run DaysInMonth      10006160 $E --cases 300 $HD
run GetTime          10006290 $E --cases 300 $HD
HX="--harness experiments/p4/h_double.py"
run DeltaT           10006340 $E --cases 400 $HX --hopt lo=-12 --hopt hi=2 --hopt pts=-10.52/-3.8/0/-0.01/0.5
run MoonLongTerms    10006420 $E --cases 300 $HX --hopt n=6 --hopt lo=-10 --hopt hi=10
run MoonLatTerms     10006890 $E --cases 300 $HX --hopt n=6 --hopt lo=-10 --hopt hi=10
run SetZone          10007380 $E --cases 300 $HD --hopt arg=zone
run MoveToLongitude  10007440 $E --cases 300 $HD --hopt arg=lon
run JulianDay        10007530 $E --cases 300 $HD
run HorizontalCoords 100078b0 $E --cases 300
run SunHorizontal    10007c10 $E --cases 300
run UpdateMoonPhase  10008eb0 $E --cases 300
run ReadInt          10008140 $E --cases 300
run SerializeShort   1000b4a0 $E --cases 300
run WriteInt         1000b560 $E --cases 300
# GlobalWind::SetWind: s_vWind (the original's reports name it elsewhere) named on both sides
GWV=$(grep -i "?s_vWind@GlobalWind" "${V%.act}.map" | awk '{print $3}')
run SetWind          10004c00 $E --cases 300 --name GWvWind=10020154,$GWV
# FastGenSpeedControl's constructor: vftable / class statics paired by the MATCH functions' operands
run FastGenSpeedCtlCtor 10004550 $E --cases 200 --pair-statics
exit $RC
