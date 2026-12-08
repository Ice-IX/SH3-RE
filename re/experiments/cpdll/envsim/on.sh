#!/bin/sh
# N3 ON evidence (docs/community-patches/N3.md "Verification: on"): OUR hooked functions with the feature gates
# set, against the PATCHED functions of GWX's EnvSim.act (night vision cave; random first weather period +
# Stiebler's weather) and of H.sie's V16B1 supplement EnvSim.act (random first weather period + bad weather,
# which GWX's EnvSim does not reach).  Run from re/:
#   sh experiments/cpdll/envsim/on.sh GWX_COPY HSIE_COPY ENV_DLL [NAME...]
# Every run: control words 0x027f and 0x007f, seeds 1 and 7.  The patched side's caves (outside the function,
# reached by jmp) and our CPEnvSim helpers run for real (cpenv.py --follow-side); RandomRange runs on both sides
# (Random32 is the stub, the same values per call ordinal).  The exe addresses GWX / H.sie read (0x63C000
# block, g_sunDirection, g_pSim) and our gate / options get the same values from the harnesses; their reads are
# not compared (cpenv.py --skip-read; our two sun-light reads by instruction, p4emu --dead-read-new).  The cave
# state blocks (GWX .text 0x10014C00, H.sie .patch 0x10024FA0) carry our state objects' names (--name), so
# their writes compare by name + offset, and each run starts from one --set state.
G=$1; HS=$2; V=$3; shift 3
NAMES="$*"
RC=0
EMU="python experiments/cpdll/envsim/cpenv.py"
M="${V%.act}.map"
sym() { grep " $1 " "$M" | head -1 | awk '{print $3}'; }
want() { [ -z "$NAMES" ] && return 0; for n in $NAMES; do [ "$n" = "$1" ] && return 0; done; return 1; }
run() { name=$1; shift; want "${name%%/*}" || return 0
  for fp in 0x037f 0x027f 0x007f; do for sd in 1 7; do
    all=$($EMU "$@" --fpcw $fp --seed $sd 2>&1)
    out=$(echo "$all" | grep " cases: \|recorded\|Error\|error" | tail -2 | tr '\n' ' ')
    echo "$name/$fp/s$sd: $out" | cut -c1-300
    case "$out" in *PASS*) ;; *) RC=1; echo "$all" | grep -A6 "^  case\|DIFFERENT:" | head -24;; esac
  done; done; }
GATE='?g_cpEnvSim@@3UCPEnvSimGate@@A'
# gate bytes: +0 night vision, +1 bad weather, +2 random first period, +3 Stiebler; +4 the options pointer
# (NEG_GATE=0x...: the negative controls of N3.md: a wrong gate must FAIL, so the runs do reach the caves)
gate() { echo "--set-side new:$GATE=${NEG_GATE:-$1}:4 --set-side new:$GATE+4=0x00a00000:4"; }
OURS="--skip-read new:$GATE:8 --skip-read new:00a00000-00a00050 --skip-read new:?g_cpEnvSimSunHigh@@3MA:4 --skip-read new:?g_cpEnvSimSunLow@@3MA:4"
EXE="--skip-read orig:0063c000-00640000 --skip-read orig:00541cec-00541cf8 --skip-read orig:00554a88-00554a8c"
HELPERS=""
for s in '?CPEnvSim_NightFar@@YAMPAVFogTable@@N@Z' '?CPEnvSim_WeatherTimer@@YA_NPAVSEnvMgr@@MH@Z' \
         '?CPEnvSim_BadWeatherWindHigh@@YAMPAVSEnvMgr@@@Z' '?CPEnvSim_BadWeatherClouds@@YAXPAVClouds@@@Z' \
         '?CPEnvSim_StieblerWind@@YAXPAVSEnvMgr@@@Z' '?RoundNearest@@YAHN@Z' '?GameHourStamp@@YAHPAVSEnvMgr@@@Z'; do
  HELPERS="$HELPERS --follow-side new:$s:code"; done
# our two sun-light reads (m_pSunLight at fog - 0x2B8 + 0x3A4 = +0xEC, its world.m[1][1] at +0x7C): GWX reads
# g_sunDirection[1] instead; the harness gives both the same value
SUNREADS=""
for pc in $(python experiments/cpdll/envsim/pcs.py "$V" '?CPEnvSim_NightFar@@YAMPAVFogTable@@N@Z' '+ 0xec]' '+ 0x7c]'); do
  SUNREADS="$SUNREADS --dead-read-new $pc"; done
H="experiments/p4"

# ---- FogTable::GetRange, night vision on, against GWX (cave 0x10024152, helper 0x1002416d)
EG="--image envsim --new $V --original $G $OURS $EXE $HELPERS"
run GetRange 10003bc0 $EG $(gate 0x00000001) --follow-side orig:10024152-100241c1 $SUNREADS --cases 200 --harness experiments/cpdll/envsim/h_getrange.py --hopt mode=on

# ---- SEnvMgr::Animate
GUSTS=$(python $H/pairaddr.py "$G" "$V" 1000d8c0 '?Animate@SEnvMgr@@QAEXM@Z' 100202bc)
GU="--name gusts=100202bc,$GUSTS --name g48=10020048,10020048"
MSGR="--ret-of imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ=0x05f00000 --mem 0x05f00000=0001f005 --mem 0x05f00100=1000f0052000f005 --pop 5f00020=12"
FLR="--follow 100015a0=$(sym '?floor@@YAMM@Z') --follow ?RandomRange@@YAMMM@Z --follow ?find@EnvShipMap@@QAE?AUiterator@1@ABH@Z"
IATMSG="--skip-read new:__imp_?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ:4 --skip-read orig:10015244-10015248"
EMUCHECK_NULL_FAULT=1; export EMUCHECK_NULL_FAULT
ST='?g_cpStiebler@@3UCPStieblerState@@A'
BW='?g_cpBadWeather@@3UCPBadWeatherState@@A'
# Stiebler states {count, (2), now, rainStart, prevFog}; RS = 10 May 1940 12h in the cave's stamp (the harness's
# days 9..14 fall on both sides of RS + 72 h)
RS=$((0x02050000 + 24 * 10 + 12))
stset() { echo "--name $ST=10014c00,$(sym $ST) --set $ST=$1:4 --set $ST+4=2:4 --set $ST+8=$2:4 --set $ST+12=$3:4 --set $ST+16=$4:1"; }
# GWX: random first period + Stiebler's weather (gate bytes 2 and 3); its caves 0x10014a00-0x10014b1f and the
# timer cave 0x1002401d-0x10024055
EA="--image envsim --new $V --original $G $OURS $EXE $IATMSG $HELPERS $GU $MSGR $FLR $(gate 0x01010000) --follow-side orig:10014a00-10014b20 --follow-side orig:1002401d-10024056 --max-insns 80000"
run AnimGWX/S0 1000d8c0 $EA $(stset 0 0 0 0) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py
run AnimGWX/S1 1000d8c0 $EA $(stset 1 $((RS + 30)) $RS 3) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py
run AnimGWX/S2 1000d8c0 $EA $(stset 2 0 $RS 0) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py
run AnimGWX/S3 1000d8c0 $EA $(stset 0 0 0x99999999 3) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py
run AnimGWX/S4 1000d8c0 $EA $(stset 0x101 0 $RS 0) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt map=1
# H.sie V16B1: random first period + bad weather (gate bytes 1 and 2, selector 0x63CF15 = 0xFF); its caves
# 0x10024000-0x1002414b (the base helper, the timer, the wind and clouds caves)
bwset() { echo "--name $BW=10024fa0,$(sym $BW) --set $BW=$1:4 --set $BW+4=$2:4 --set $BW+8=$3:4 --set $BW+12=$4:4"; }
EH="--image envsim --new $V --original $HS $OURS $EXE $IATMSG $HELPERS $GU $MSGR $FLR --follow-side orig:10024000-1002414c --max-insns 80000"
run AnimHsie/B0 1000d8c0 $EH $(gate 0x00010100) $(bwset 0 1 0 2) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt bad=1
run AnimHsie/B1 1000d8c0 $EH $(gate 0x00010100) $(bwset 3 2 1 1) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt bad=1
run AnimHsie/B2 1000d8c0 $EH $(gate 0x00010100) $(bwset 0xffffffff 5 4 3) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt bad=1
run AnimHsie/B3 1000d8c0 $EH $(gate 0x00010100) $(bwset 2 3 0 5) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt bad=1 --hopt map=1
# H.sie with its bad-weather selector off (0x63CF15 = 0) = our random first period alone (gate byte 2)
run AnimHsie/R 1000d8c0 $EH $(gate 0x00010000) $(bwset 3 2 1 1) --cases 48 --harness experiments/cpdll/envsim/h_animate_cp.py --hopt bad=0
exit $RC
