#!/bin/sh
# P4 evidence runs (docs/dll-rebuild/P4.md).  Run from re/:  sh experiments/p4/runs.sh PART_DLL ENV_DLL [NAME...]
# PART_DLL / ENV_DLL: our Particles.act / EnvSim.act (build_all_dlls.py OUT\particles\..., OUT\envsim\...).
# Each run is p4emu.py (emucheck + the P4 harness options); extra arguments of this script (after the
# names, e.g. --record, --fpcw 0x007f, --seed 7) are passed to every run.  Exit 1 if a run fails.
P=$1; V=$2; shift 2
NAMES=""
while [ $# -gt 0 ] && [ "${1#--}" = "$1" ]; do NAMES="$NAMES $1"; shift; done
EXTRA="$*"
RC=0
EMU="python experiments/p4/p4emu.py"
# fake Kernel callees that do real work (so the constants depend on the inputs):
#   Transform3D::Inverse(out): copies *this (13 dwords) to out;  ColorToVector(c, v, b): v = 3 floats from c
INV='imp:kernel.dll!?Inverse@Transform3D@@QAEXAAU1@@Z=8B44240456578BF18BF8B90D000000F3A55F5EC20400'
C2V='imp:kernel.dll!?ColorToVector@@YAXIAAY02M_N@Z=8B4424048B54240825FFFF7F000D0000803F89028942043555550500894208C3'
# float-returning Kernel imports as real x87 code (emucheck's stub pushed no st0 for imports until its fix):
#   fastcos(x) = x, fastsin(x) = -x  (the argument is a float on the stack; cdecl)
FCS="--code imp:kernel.dll!?fastcos@@YAMM@Z=D9442404C3 --code imp:kernel.dll!?fastsin@@YAMM@Z=D9442404D9E0C3"

want() { [ -z "$NAMES" ] && return 0; for n in $NAMES; do [ "$n" = "$1" ] && return 0; done; return 1; }
run() { name=$1; shift; want "$name" || return 0
  all=$($EMU "$@" $EXTRA 2>&1); out=$(echo "$all" | grep " cases: \|recorded\|Error\|error" | tail -2 | tr '\n' ' ')
  sub=$(echo "$all" | grep -o "fpx-subset: [0-9]*" ); echo "$name: $out $sub" | cut -c1-300
  case "$out" in *PASS*) ;; *) RC=1;; esac; }

run fpg_update  10003930 --image particles --new "$P" --cases 200 --args p,i:0:20,f:0:1 --dead-read 10003af9
run fpg_message 100033d0 --image particles --new "$P" --cases 300 --harness experiments/p4/h_fpg_msg.py
# ParticlesProgram (an sVertexProgram, `this` of Enable): the original's reports put another name there, so it is
# named on both sides (original 0x1000e07c, ours from our map); its errorText is at +0x34
PPN=$(grep -i "?ParticlesProgram@@3UsVertexProgram@@A" "${P%.act}.map" | awk '{print $3}')
PPA="--name ParticlesProgramP4=1000e07c,$PPN"
run fpg_br      10002120 --image particles --new "$P" --cases 300 --harness experiments/p4/h_fpg_br.py \
    --code "$INV" --code "$C2V" --deref-at LoadVParameters:4:704 $PPA
run fpg_br_args 10002120 --image particles --new "$P" --cases 300 --harness experiments/p4/h_fpg_br.py \
    --deref-at LoadVParameters:4:704 $PPA
run fpg_br_24   10002120 --image particles --new "$P" --cases 300 --harness experiments/p4/h_fpg_br.py \
    --code "$INV" --code "$C2V" --deref-at LoadVParameters:4:704 $PPA --fpcw 0x007f --seed 7
# ParticleGenerator's updaters: the MATCH helpers run for real, Kernel callees fill their outputs
PGF="--follow ?MatVec@@YAXAAY02MAAY122M0@Z --follow ?Random@@YAMMM@Z --follow ?OverLife@@YAMMAAUParticleParam@@@Z"
PGF="$PGF --follow ?ColorOverLife@@YAXMPAUColorKey@@HAAY02M@Z"
PGO="--out ??0Transform3D:ecx:13 --out ?Init@Transform3D:ecx:13 --out ?Rotate@Transform3D:ecx:13"
PGO="$PGO --out ?GetColumn@Transform3D:0:3:ecx --out ?SetRotation@Transform3D:ecx:9 --out ?Normalize@@:0:3:1"
PGO="$PGO --out ?GetNormalVector@@:0:3:1 --out ?GetMatrix@@:0:9 --out ?VersorAngleToQuat@@:0:4:1"
PGO="$PGO --out ?QuatToMatrix@@:1:9 --out ?MatrixProduct@@:0:9:1 --out ?FastNormalize@@:0:3:1"
PGO="$PGO --out ?VectorInverseTransform@@:0:3:2 --out ?ColorToVector@@:1:3"
run pg_ubp      10006cb0 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_upd.py $PGF $PGO
run pg_ubp_24   10006cb0 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_upd.py $PGF $PGO \
    --fpcw 0x007f --seed 7
run pg_uop      100079a0 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_upd.py --hopt kind=object \
    $PGF $PGO --out "?Link@sAutoList:0:1:=ecx"
run pg_uop_24   100079a0 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_upd.py --hopt kind=object \
    $PGF $PGO --out "?Link@sAutoList:0:1:=ecx" --fpcw 0x007f --seed 7
PGB="--out ?VectorInverseTransform@@:0:3:2 --out ?Init@Transform3D:ecx:13 --out ??0Transform3D:ecx:13"
PGB="$PGB --out ?MatrixProduct@@:0:9:1 --out ?MatrixProductWithTranspose@@:0:9:1"
PGB="$PGB --snap ?DrawPrimitive@sCamera:0:36:4 --pair-statics --name PGDefMatDtor=10009f20,$(grep '_\$E8 .*ParticleGenerator.obj' "${P%.act}.map" | grep -v Fast | awk '{print $3}')"
# 53-bit: exact except the rotated LOOKATCAMERA quads (precision exception, P4.md), so run without spin there
run pg_br_53    10008f40 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_br.py $PGB --hopt spin=tiny
run pg_br_24    10008f40 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_br.py $PGB \
    --fpcw 0x007f --seed 7
run pg_br_24b   10008f40 --image particles --new "$P" --cases 300 --harness experiments/p4/h_pg_br.py $PGB \
    --fpcw 0x007f
# the static DefaultMaterial already constructed (guard bit set; the same address 0x1000e540 in both builds)
run pg_br_guard 10008f40 --image particles --new "$P" --cases 200 --harness experiments/p4/h_pg_br.py $PGB \
    --fpcw 0x007f --name PGGuard=1000e540,1000e540 --set PGGuard=1:1
# ParticleGenerator::Action: statics paired, atexit thunks by what they destroy, the geometry vftable named
PGV=$(grep "??_7ParticleGeometry@@6B@" "${P%.act}.map" | awk '{print $3}')
PGA="--harness experiments/p4/h_pg_act.py --pair-statics --thunk-args --name ??_7ParticleGeometry@@6B@=1000c420,$PGV"
PGA="$PGA --follow ?MatVec@@YAXAAY02MAAY122M0@Z --out ?VectorInverseRotate@@:0:3:2"
run pg_act      10008960 --image particles --new "$P" --cases 300 $PGA
run pg_act_24   10008960 --image particles --new "$P" --cases 300 $PGA --fpcw 0x007f --seed 7
# the static materials constructed already and with references (guard bits / refcounts; the same .data
# addresses in both builds, checked), and EngAlloc failing (the geometry's operator new returns null)
run pg_act_st   10008960 --image particles --new "$P" --cases 200 $PGA --name PGAGuard=1000e3a0,1000e3a0 \
    --set PGAGuard=3:1 --name PGARef1=1000e310,1000e310 --set PGARef1=2 --name PGARef2=1000e268,1000e268 --set PGARef2=5
run pg_act_null 10008960 --image particles --new "$P" --cases 200 $PGA --ret-of "imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0"
# FastParticleGenerator::Action: the statics named (same .data addresses in both builds; the original's report
# names around them are offsets of mis-inferred neighbours), the geometry vftable named
FPV=$(grep "??_7FastParticleGeometry@@6B@" "${P%.act}.map" | awk '{print $3}')
FPA="--harness experiments/p4/h_pg_act.py --hopt kind=fast --thunk-args --name FPGGuard=1000e228,1000e228"
FPA="$FPA --name FPGMat=1000e180,1000e180 --name FPGMatOpaque=1000e0d8,1000e0d8 --name FPGInvDt=1000e078,1000e078"
FPA="$FPA --name ??_7FastParticleGeometry@@6B@=1000b9e0,$FPV --follow ?MatVec@@YAXAAY02MAAY122M0@Z"
FPA="$FPA --follow ?Random@@YAMMM@Z --out ?VectorInverseRotate@@:0:3:2"
run fpg_act     10003eb0 --image particles --new "$P" --cases 300 $FPA
run fpg_act_24  10003eb0 --image particles --new "$P" --cases 300 $FPA --fpcw 0x007f --seed 7
run fpg_act_st  10003eb0 --image particles --new "$P" --cases 200 $FPA --set FPGGuard=3:1 \
    --name FPGRef1=1000e198,1000e198 --set FPGRef1=2 --name FPGRef2=1000e0f0,1000e0f0 --set FPGRef2=5
run fpg_act_null 10003eb0 --image particles --new "$P" --cases 200 $FPA --ret-of "imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0"
# ParticlesProgram.errorText (sVertexProgram +0x34) set: the shader failed, WriteText and return
run fpg_br_err  10002120 --image particles --new "$P" --cases 60 --harness experiments/p4/h_fpg_br.py \
    $PPA --set ParticlesProgramP4+0x34=0x05f00000
exit $RC
