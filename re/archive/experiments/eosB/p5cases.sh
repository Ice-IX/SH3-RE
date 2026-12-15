#!/bin/sh
# eosB copy of p5/cases.sh for the --fpx traces (fptrace.py), EOS1_eosB.md.
# cases.sh NEW [FILTER]: every P5 evidence run (docs/dll-rebuild/P5.md) for the SH3Controllers.act DIFF functions,
# both x87 precisions each with emucheck's x87 value multiset (ec.sh), memory reads compared (emucheck default); the
# branch edges of all runs go to $P5COVDIR/<orig address>.jsonl for re/experiments/p1/branchcov.py.
# FILTER: only the runs whose function address contains it.  One summary line per run and precision.
NEW=${1:-E:/SH3/build/p5/out/SH3Controllers.act}
FILTER=$2
ME=$(cd "$(dirname "$0")" && pwd)
HERE=$ME/../p5   # eosB copy: harnesses from p5, fptrace runner (p5ec.sh)
: "${P5COVDIR:=E:/SH3/build/p5/cov}"
: "${P5ORIG:=E:/SH3/build/p5/orig/SH3Controllers.act}"
export P5ORIG
MAP="${NEW%.act}.map"
a() { grep " $1 " "$MAP" | awk '{print $3}' | head -1; }
N() { echo "--name $1=$2,$(a "$1")"; }
out() { sed -e "s/^/$1 $2 /" -e 's/ (original side:/ |/' | cut -c1-260; }
run() {     # run ADDR LABEL [args...]
  f=$1; label=$2; shift 2
  case "$f" in *"$FILTER"*) ;; *) return ;; esac
  P5COV="$P5COVDIR/$f.jsonl" sh "$ME/p5ec.sh" "$NEW" "$f" "$@" 2>&1 | grep "cases:\|fptrace" | out "$f" "$label"
}
bird() {
  f=$1; label=$2; shift 2
  case "$f" in *"$FILTER"*) ;; *) return ;; esac
  P5COV="$P5COVDIR/$f.jsonl" sh "$ME/p5bird.sh" "$NEW" "$f" "$@" 2>&1 | grep "cases:\|fptrace" | out "$f" "$label"
}
le() { printf '%02x%02x%02x%02x' $(( $1 & 255 )) $(( ($1 >> 8) & 255 )) $(( ($1 >> 16) & 255 )) $(( ($1 >> 24) & 255 )); }
FL="--harness $HERE/h_flags.py"

# ---------------------------------------------------------------- BirdCtrl (h_birdctrl.py, bird.sh)
bird 10001680 flock --cases 60 --max-insns 400000 --out Normalize:0:3:1 --out VectorialProduct:0:3
bird 10001680 flock-3units --cases 40 --seed 3 --hopt units=3 --hopt allT=1 --max-insns 400000 --out Normalize:0:3:1 \
  --out VectorialProduct:0:3
bird 10002020 group --cases 100 --args p,p --out Normalize:0:3:1
BF="--follow ?FindBirdGroup@BirdCtrl@@QAEXPA_NPAM@Z --follow ?BirdAhead@BirdCtrl@@QAEXPAM00@Z --follow ?Scatter@BirdCtrl@@QAEXPAM@Z
 --follow ?GetCenter@BirdCtrl@@QAEXPAM@Z --follow ?SyncPositions@BirdCtrl@@QAEXXZ --follow ?FindBirdUnit@BirdCtrl@@QAE_NPAPAUsObject@@@Z
 --follow ?UpdateFlock@BirdCtrl@@QAEXM@Z --pop 680f030=12 --pop 680a050=0
 --ret-of indirect:0x0680a050=0x05840000 --out Normalize:0:3:1 --out VectorialProduct:0:3 --max-insns 900000"
bird 10002960 action-bird --cases 50 $BF --ret-of 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=0x05830000' \
  --ret-of 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0x05850000'
bird 10002960 action-nobird --cases 30 --seed 2 $BF --ret-of 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=0' \
  --ret-of 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0'
# ---------------------------------------------------------------- BumpMap
run 10003810 ctor --cases 100
run 10003930 action --harness "$HERE/h_bumpmap_action.py" --cases 200 --out Normalize:0:3:1 --out VectorialProduct:0:3 \
  --out VectorInverseRotate:0:3:2
run 10003e00 br --harness "$HERE/h_bumpmap_br.py" --cases 200 \
  $(N '?g_BumpMapPixelShader@@3UsPixelShader@@A' 1001f1e0) $(N '?g_BumpMapVertexProgram@@3UsVertexProgram@@A' 1001f21c) \
  --pop 6802010=0 --pop 6803010=0 --pop 6804010=0 \
  --ret-of indirect:0x06802010=14 --ret-of indirect:0x06803010=13 --ret-of indirect:0x06804010=5 \
  --out ColorToVector:1:3 --out GetColumn:0:3:ecx --out VectorInverseRotate:0:3:2 --out VectorInverseTransform:0:3:2 \
  --out Normalize:0:3:1 --deref-at sPixelShader:4:48 --deref-at sVertexProgram:4:128
# ---------------------------------------------------------------- Caustics / ClipPlane / Dial / EffectChoices / EnvData
# (the class statics are named only for --set: frames pointer +0x1c, time +0x20, dirty flag +0x28)
CA="$(N '?g_CausticsClass@@3VCausticsClass@@A' 1001f274) $(N '?g_nCausticsFrame@@3IA' 1001f108)"
run 100045c0 action $FL --hopt nulls=0x40 --hopt floats=0x78:0:60 --cases 80 $CA \
  --set '?g_CausticsClass@@3VCausticsClass@@A+0x1c=0x05f00000' \
  --set '?g_CausticsClass@@3VCausticsClass@@A+0x28=1:1' --set '?g_CausticsClass@@3VCausticsClass@@A+0x20=0x41f00000'
run 100045c0 action-clean $FL --hopt nulls=0x40 --cases 40 --seed 2 $CA --set '?g_CausticsClass@@3VCausticsClass@@A+0x28=0:1' \
  --set '?g_CausticsClass@@3VCausticsClass@@A+0x1c=0x05f00000'
run 100045c0 action-noframes $FL --hopt nulls=0x40 --cases 30 --seed 3 $CA --set '?g_CausticsClass@@3VCausticsClass@@A+0x28=1:1'
run 10005090 br --cases 100 --args p,p,i:0:1
run 10005ba0 setangle --cases 150 --args p,p,i:0:1 $FL --hopt bytes=0x44 --hopt ints=0x1c:0:31 \
  --hopt floats=0x0c:-4:4,0x10:-4:4,0x40:-4:4
EC="--harness $HERE/h_effectchoices.py --ret-of indirect:0x0680a050=0x05920000"
run 10006360 action-self --cases 40 $EC --ret-of indirect:0x0680c000=0x05900000
run 10006360 action-choice --cases 60 --seed 2 $EC --ret-of indirect:0x0680c000=0x05910000
run 10006360 action-null --cases 40 --seed 3 $EC --ret-of indirect:0x0680c000=0
run 10006360 action-noclone --cases 30 --seed 4 --harness "$HERE/h_effectchoices.py" --ret-of indirect:0x0680a050=0 \
  --ret-of indirect:0x0680c000=0x05910000
run 10006ee0 ctor --cases 100
run 10007160 br --cases 100 --args p,p,i:0:1 $FL --hopt floats=g0x94:0:8 --hopt nulls=t0x28
# ---------------------------------------------------------------- Flag
FG="--harness $HERE/h_flag.py $(N '?g_pFlagGeom@@3PAUsGeometry@@A' 1001f3bc) $(N '??_7LocalGeometry@@6B@' 100156e0)
 --code imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z=8b4424048908c20400 --follow ?VecLerp@@YAXPAM00M@Z
 --follow ?VecMulAdd@@YAXPAM00M@Z --out VectorInverseRotate:0:3:2 --out GetColumn:0:3:ecx"
run 10007a60 action --cases 100 $FG
run 10007a60 action-geom --cases 60 --seed 2 $FG --set '?g_pFlagGeom@@3PAUsGeometry@@A=0x05f00000'
# ---------------------------------------------------------------- Focusable3DObj / Label / Lod
# Label: the ini object (fixed, fake vftable: [7] GetPrivateProfileString writes "Ab", [10] GetPrivateProfileInt -> 3)
LA="$(N '?g_pLabels@@3PAULabelEntry@@A' 1001f530) $(N '?g_pLabelIni@@3PAVCIniFile@@A' 1001f528)
 $(N '??_7LabelItem@@6B@' 10018b44) $(N '??_7LabelEntry@@6B@' 10018b70) --set ?g_pLabelIni@@3PAVCIniFile@@A=0x05860000
 --mem 05860000=$(le 0x05870000) --mem 0587001c=$(le 0x06812070) --mem 05870028=$(le 0x068120a0) --pop 68120a0=12
 --pop 6812070=20 --ret-of indirect:0x068120a0=3 --code indirect:0x06812070=8b442410c70041620000c21400"
run 10008290 copy --cases 100 $FL --hopt ints=a0x70:0:6 --hopt bytes=a0x68,a0x69
run 1000a470 find-new --cases 40 $LA --set '?g_pLabels@@3PAULabelEntry@@A=0'
run 1000a470 find-miss --cases 30 --seed 2 $LA --set '?g_pLabels@@3PAULabelEntry@@A=0x05880000' \
  --ret-of 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z=0'
run 1000a470 find-hit --cases 30 --seed 3 $LA --set '?g_pLabels@@3PAULabelEntry@@A=0x05880000'
run 1000a470 find-noclass --cases 30 --seed 4 $LA --set '?g_pLabels@@3PAULabelEntry@@A=0' \
  --ret-of 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z=0'
run 1000a470 find-nomem --cases 20 --seed 5 $LA --set '?g_pLabels@@3PAULabelEntry@@A=0' \
  --ret-of 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'
run 1000ab80 action --cases 100 $FL --hopt bytes=0x148
run 1000ac90 br --cases 200 --reg ecx=0x21000000 --mem 21000000=$(le 0x21100000) --mem 2110002c=$(le 0x21300000)$(le 0x21300010) \
  $(N '?g_LodClass@@3VLodClass@@A' 1001f554) --set '?g_LodClass@@3VLodClass@@A+0x1c=0x22000000' \
  --mem 22000000=$(le 0x22100000) --mem 22100048=$(le 0x22300000)$(le 0x22300010) --pop 22300000=4 --pop 22300010=12 \
  --code 'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z=8b4424048b4c240c8b1189108b51048950048b5108895008c3' \
  --args p,p,i:0:1 --deref 12
run 1000ac90 br-same --cases 100 --seed 2 --reg ecx=0x21000000 --mem 21000000=$(le 0x21100000) --mem 2110002c=$(le 0x21300000)$(le 0x21300010) \
  $(N '?g_LodClass@@3VLodClass@@A' 1001f554) --set '?g_LodClass@@3VLodClass@@A+0x1c=0x22000000' \
  --mem 22000000=$(le 0x22100000) --mem 22100048=$(le 0x22300000)$(le 0x22300010) --pop 22300000=4 --pop 22300010=12 \
  --code 'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z=8b4424048b4c240c8b1189108b51048950048b5108895008c3' \
  --args k:0x23000000,p,i:0:1 --mem 23000090=0000803f0000004000004040 --mem 2100014c=0000803f0000004000004040 --deref 12
# ---------------------------------------------------------------- MeshAnimation
run 1000b2e0 normals --harness "$HERE/h_meshanim.py" --hopt fn=cn --cases 150 --out VectorialProduct:0:3
MA="--harness $HERE/h_meshanim.py --follow ?ComputeNormals@MeshAnimation@@QAEXPAUsGeometry@@@Z --out VectorialProduct:0:3"
run 1000b480 action-nobump --cases 80 $MA --ret-of 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0'
run 1000b480 action-bump --cases 80 --seed 2 $MA --ret-of 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z=0x05000010'
# ---------------------------------------------------------------- MoveCannon
MC="--harness $HERE/h_movecannon.py --code indirect:0x0680d210=d9442404c20800 --code indirect:0x0680d220=d9442404c20400"
run 1000bb20 action-gun --cases 100 $MC --ret-of 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=0x05a00000' \
  --out VectorInverseRotate:0:3:2 --out GetColumn:0:3:ecx
run 1000bb20 action-nogun --cases 40 --seed 2 $MC --ret-of 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=0'
run 1000be10 msg-gun --cases 200 $MC --hopt fn=msg --ret-of 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=0x05a00000' \
  --out GetColumn:0:3:ecx
run 1000be10 msg-nogun --cases 100 --seed 2 $MC --hopt fn=msg --ret-of 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ=0'
# ---------------------------------------------------------------- RadarView
run 1000c320 drawbg --cases 100 $FL --hopt nulls=0x68,0x64
run 1000c590 drawscale --cases 100 --args p,f:0:200,f:0:200,f:0:300,f:0:300,i:0:1,i:0:1,i:0:3 $FL --hopt ints=0x50:0:6 \
  --hopt vtptrs=0x1d4:21 --pop 6815040=4 --pop 6815020=56 --max-insns 200000
run 1000c590 drawscale-nofont --cases 30 --seed 2 --args p,f:0:200,f:0:200,f:0:300,f:0:300,i:0:1,i:0:1,i:0:3 $FL \
  --hopt ints=0x50:0:6,0x1d4:0:0 --max-insns 200000
run 1000cc40 copy --cases 60 $FL --hopt ints=a0x54:0:4
run 1000cd70 update --cases 60 --args f:0:2,f:0:8 $FL --hopt ints=0x50:1:6,0x5c:0:0,0x1cc:0:8,0x170:0:4 --hopt floats=0x60:0.5:4 \
  --max-insns 200000
run 1000d010 init --cases 60 $FL --hopt ints=0x50:0:6,0x48:0:64,0x4c:0:20 --max-insns 200000
# ---------------------------------------------------------------- RayTracedHalo / SearchLightEffect / SelfColor / SensorData
run 1000d4e0 br --cases 100 --args p,p,i:0:1 $FL --hopt bytes=0x44,0x45,0x4c --hopt nulls=0x40,0x54
SL="$(N '??_7SearchLightHalo@@6B@' 10019778) $(N '??_SsConicLight@@6B@' 10019858) $(N '?g_pSpotTexture@@3PAUsRefTarget@@A' 1001f62c) $(N '?g_pHaloTexture@@3PAUsRefTarget@@A' 1001f630)"
SLO="--harness $HERE/h_searchlight.py --out Normalize:0:3:1 --out ColorToQuat:1:4 --deref-at AddTexture:1:128"
run 1000dd40 action --cases 100 $SL $SLO
run 1000dd40 action-notex --cases 60 --seed 2 $SL $SLO --ret-of 'imp:kernel.dll!?GetTexture@sTextureManager@@QAEPAUsTexture@@PAD@Z=0'
run 1000dd40 action-tex --cases 60 --seed 3 $SL $SLO \
  --set '?g_pSpotTexture@@3PAUsRefTarget@@A=0x05f00000' --set '?g_pHaloTexture@@3PAUsRefTarget@@A=0x05f00100'
SLR="--harness $HERE/h_searchlight.py --out GetColumn:0:3:ecx --out Normalize:0:3:1 --out VectorInverseTransform:0:3:2
 --out Inverse:0:13:ecx --deref-at EnableTexGen:5:52 --deref-at EnableTexGen:6:16 --deref-at LoadModelViewMatrix:0:52"
run 1000e510 after --cases 150 $SLR --out ProjectToViewport:0:3:1 --out ColorToVector:1:3
run 1000e510 after-noproj --cases 80 --seed 3 $SLR --ret-of 'imp:kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z=0'
SC="$(N '?s_pVariables@SelfColor@@2PAHA' 1001f650)"
run 1000ecc0 action --cases 100 $FL --hopt bytes=0x40 --hopt nulls=t0x28 --hopt ints=0x4c:0:4 $SC --set '?s_pVariables@SelfColor@@2PAHA=0x05f00000'
run 1000ecc0 action-novars --cases 30 --seed 2 $FL --hopt bytes=0x40 $SC
run 1000eec0 sdel --cases 100 --args i:0:1 $SC
run 1000f660 rotate --cases 100 --args i:0:1,f:0:2 $FL --hopt bytes=0x7d --hopt floats=0x84:0:360,0x70:0.5:10 --hopt vt=20 --pop 6814150=8
run 1000ff50 copy --cases 60 $FL --hopt ints=a0xa0:0:4,a0xa8:0:4,a0x48:0:5 $(N '?g_nSensors@@3PAHA' 1001f670)
# ---------------------------------------------------------------- WatchMan / WaterReflection
WM="--harness $HERE/h_watchman.py --ret-of indirect:0x06810020=1 --ret-of indirect:0x06811020=0 --out ToRadAngles:0:3:ecx
 --follow ?Turn@WatchMan@@QAEXM@Z"
run 10012880 turn --cases 150 $WM
run 10012a20 action --cases 150 $WM
WR="$(N '?g_nWaterState@@3IA' 1001f9a0)"
run 100132d0 action --cases 100 --harness "$HERE/h_waterrefl.py" --ret-of indirect:0x06810020=1 \
  --ret-of indirect:0x06811020=0 $(N '?g_ClipPlaneTexels@@3PAIA' 1001f14c)
run 10013540 br --cases 150 --args p,p,i:0:1 $FL --hopt bytes=0x68,0x6c --hopt floats=0x4c:-40:10,0x54:0:3,0x58:3:9 \
  --hopt nulls=0x60 $WR --max-insns 200000
