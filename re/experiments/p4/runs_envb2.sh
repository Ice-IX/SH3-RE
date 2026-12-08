#!/bin/sh
# P4b (second part: Rain, GeneratorControl, ShipWake, ShipWakeRender, VisualDamage, VisualDamageManager)
# evidence runs for EnvSim.act (docs/dll-rebuild/P4.md, section P4b).  Run from re/:
#   DLLS=OUT sh experiments/p4/runs_envb2.sh ORIG_COPY ENV_DLL [NAME...] [-- extra p4emu args]
# ORIG_COPY is a COPY of the original EnvSim.act (never the vanilla file).  Every run: control words 0x027f
# and 0x007f, seeds 1 and 7, with --fpx-subset (NOFPX=" " for the runs documented without it).
O=$1; V=$2; shift 2
NAMES=""
while [ $# -gt 0 ] && [ "${1#--}" = "$1" ]; do NAMES="$NAMES $1"; shift; done
[ "$1" = "--" ] && shift
EXTRA="$*"
RC=0
EMU="python experiments/p4/p4emu.py"
want() { [ -z "$NAMES" ] && return 0; for n in $NAMES; do [ "$n" = "$1" ] && return 0; done; return 1; }
run() { name=$1; shift; want "$name" || return 0
  for fp in 0x037f 0x027f 0x007f; do for sd in 1 7; do
    all=$($EMU "$@" --fpcw $fp --seed $sd ${NOFPX:---fpx-subset} $EXTRA 2>&1)
    out=$(echo "$all" | grep " cases: \|recorded\|Error\|error" | tail -2 | tr '\n' ' ')
    sub=$(echo "$all" | grep -o "fpx-subset: [0-9]*"); echo "$name/$fp/s$sd: $out $sub" | cut -c1-260
    case "$out" in *PASS*) ;; *) RC=1; echo "$all" | grep -A6 "^  case\|DIFFERENT:" | head -24;; esac
  done; done; }
E="--image envsim --new $V --original $O ${DLLS:+--dlls $DLLS}"
H="experiments/p4"
vt() { grep " $1 " "${V%.act}.map" | awk '{print $3}' | head -1; }

# constructors: the stored vftable pointers named on both sides (slot by slot equal: experiments/p4/vtcheck.py)
run RainCtor        10005310 $E --cases 200 --name "??_7Rain@@6B@=10016e08,$(vt '??_7Rain@@6B@')" --harness $H/h_ctor.py
run ShipWakeCtor    1000f310 $E --cases 200 --name "??_7ShipWake@@6B@=10019228,$(vt '??_7ShipWake@@6B@')" --harness $H/h_ctor.py
run VisualDamageCtor 10012690 $E --cases 200 --name "??_7VisualDamage@@6B@=10019938,$(vt '??_7VisualDamage@@6B@')" --harness $H/h_ctor.py --hopt size=0x100 --hopt arg=1
run ShipWakeMessage 10010eb0 $E --cases 400 --harness $H/h_swmsg.py
# VisualDamage::AfterRender: the texgen matrix and planes (stack objects) compared at EnableTexGen; decal NULL
run VDAfterRender   100127f0 $E --cases 300 --harness $H/h_flags.py --deref-at EnableTexGen:4:32 --deref-at EnableTexGen:5:64
run VDAfterRenderN  100127f0 $E --cases 40 --harness $H/h_flags.py --hopt i=0xa0:0:0
# VisualDamageManager::OnEvent: stubs (HFindByID's arguments compared; one return value for all three calls
# per case), then HFindByID as real code returning a per-case sequence (every path; its arguments not compared)
HFB='imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z'
SEQ="a100 00f0 05ff 0500 00f0 058b 0485 0400 f005 c210 00"
run VDMOnEvent      10013c70 $E --cases 300 --harness $H/h_vdm.py
run VDMOnEventSeq   10013c70 $E --cases 400 --harness $H/h_vdm.py --code "$HFB=$(echo $SEQ | tr -d ' ')"
# Rain.  Action: the vftables a new sGeometry / sMaterial gets named; the original's loop preloads the
# Random32 IAT pointer into ebp before the drop loop (a read used only by `call ebp`, dead when no drop is
# re-sized): --dead-read.  BeforeRender: its function statics s_pos / s_dir / s_view and the guard, unnamed
# on both sides, at the same addresses in both builds (checked with dis2; re-check after a .bss move)
RV="--name ??_SsGeometry@@6B@=10016edc,$(vt '??_SsGeometry@@6B@') --name ??_SsMaterial@@6B@=10016eb0,$(vt '??_SsMaterial@@6B@')"
# (ours reads the same IAT slot in its `call [Random32]` inside the loop: that read left out too; the calls
# themselves, with their order, are compared)
R32=$(python $H/dis2.py "$O" "$V" 10005a20 | sed 's/.*| //' | grep 'call dword ptr \[0x100150b4\]' | awk '{print "0x"$1}' | head -1)
run RainAction      10005a20 $E --cases 300 $RV --dead-read 0x10005ea3 --dead-read-new $R32 --harness $H/h_rain.py
run RainActionInit  10005a20 $E --cases 200 $RV --harness $H/h_rain.py --hopt init=0
RS="--name sPos=10020188,${RSPOS:-10020188} --name sDir=10020194,${RSDIR:-10020194} --name sView=100201a0,${RSVIEW:-100201a0} --name sGuard=100201d4,${RSGRD:-100201d4}"
run RainBeforeRender 10005510 $E --cases 300 $RS --harness $H/h_rain.py --out GetColumn:0:3 --snap MoveTo3D:0:12 --snap LineTo3D:0:12
# Rain::InitDrops: Min / Max size both orders, radius around 0.001, half height both signs (2000 drops)
run RainInitDrops   100057d0 $E --cases 60 --max-insns 3000000 --harness $H/h_flags.py --hopt f=0x5c:0:0.02/0x60:0:0.02/0xfaa0:0:0.003/0xfaa8:-0.3:0.3
# VisualDamage::Action: the first frame's new decal object / geometry / material vftables named
VV="$RV --name ??_SsObject@@6B@=10019280,$(vt '??_SsObject@@6B@')"
run VDAction        10013820 $E --cases 300 $VV --harness $H/h_vda.py
# ShipWakeRender::BeforeRender: the vertex-shader constants compared at both LoadVParameters calls; the
# program object (dynamically constructed, .bss) named on both sides and its errorText (+0x34) 0 or not
SWP="--name g_ShipWakeProgram=100202f8,$(vt '?g_ShipWakeProgram@@3UsVertexProgram@@A')"
run SWRBeforeRender 10011370 $E --cases 300 $SWP --harness $H/h_swr.py --deref-at LoadVParameters:4:160
run SWRBeforeRenderErr 10011370 $E --cases 60 $SWP --set g_ShipWakeProgram+0x34=0x05e00000 --harness $H/h_swr.py
# VisualDamage::OnHit: real source / decal geometries; the stubbed Kernel helpers fill their outputs
run VDOnHit         10012a20 $E --cases 300 --harness $H/h_vdhit.py --out VectorInverseTransform:0:3 --out VectorInverseRotate:0:3 --out GetMatrix:0:9
# FastGenSpeedControl::Action (GeneratorControl.cpp)
run GenSpeedAction  10004670 $E --cases 400 --harness $H/h_gsc.py --out VectorInverseRotate:0:3
# ShipWake::Action, the per-frame path (P4b: the geometry's fake vftable fixed the harness; the follow transform
# and the dt test fixed in the source).  NULL accesses fault; the x87 multisets differ both ways by spills
# (the volatile 1/dt and transform reads, the original's fstp of constants): compared without --fpx.  The
# first-frame path is reviewed side by side (P4.md).
EMUCHECK_NULL_FAULT=1; export EMUCHECK_NULL_FAULT
NOFPX=" "; run ShipWakeAction  1000f860 $E --cases 200 --pair-statics --harness $H/h_sw.py --hopt init=1 --out GetMatrix:0:9 --out VectorInverseRotate:0:3 --out VectorInverseTransform:0:3 --out GetColumn:0:3; NOFPX=""
unset EMUCHECK_NULL_FAULT
exit $RC
