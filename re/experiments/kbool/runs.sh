#!/bin/sh
# runs.sh OUT: kfinal's flag / bool re-verification runs (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 9).
# The K1-K5 evidence (k1emu, k2emu/cases.py, k3emu/evidence.py, k4emu/cases.sh, test_texmgr_emu.py) left
# some bool / flag / small-enum inputs at one value: branchcov.py over the evidence (sitecustomize.py in
# this directory records the executed edges) found every jcc of the 70 FUNC-EQ functions taken one way
# only, and these runs give the flags the other value.  OUT is a build_kernel.py output directory.  Every
# run must PASS; exit 1 otherwise.  Our addresses in the K4 pokes are those of the build of 2026-11-20
# (as k4emu/cases.sh).
OUT=${1:?usage: runs.sh OUT}
HERE=$(cd "$(dirname "$0")" && pwd)
X=$HERE/..
NEW="$OUT/Kernel.dll"
FAILS=0
chk() {   # LABEL OUTPUT: the summary line must say PASS
    r=$(printf '%s\n' "$2" | grep -- '-> \(PASS\|FAIL\)' | tail -n 1)
    echo "$1: $r"
    case "$r" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)); printf '%s\n' "$2" | tail -n 6 ;; esac
}
k1() { chk "k1 $*" "$(python "$X/k1emu/k1emu.py" --new "$NEW" "$@" 2>&1)"; }
k2() { chk "k2 $*" "$(python "$X/k2emu/k2emu.py" "$@" 2>&1)"; }
k3() { chk "k3 $*" "$(python "$X/k3emu/k3emu.py" "$1" --new "$NEW" $(shift; echo "$@") 2>&1)"; }
k4() { chk "k4 $*" "$(python "$X/k4emu/emuk4.py" --new "$NEW" "$@" 2>&1)"; }
ec() { chk "emucheck $*" "$(python "$X/../tools/emucheck.py" "$1" --new "$NEW" $(shift; echo "$@") 2>&1)"; }

# ---- K1: float-array masks with empty bytes (the inner loops' skip path)
for s in 1 7; do
    k1 10005860 --cases 300 --seed $s --zeromask
    k1 10005ab0 --cases 300 --seed $s --zeromask
done
k1 10005860 --cases 300 --seed 3 --zeromask --fpcw 0x007f
k1 10005ab0 --cases 300 --seed 3 --zeromask --fpcw 0x007f

# ---- K2: the sLight ctor (K2's plain emucheck run), ActivateLight with a null light
ec 10006590 --cases 200
DEVICE='?pD3DDevice@@3PAUIDirect3DDevice9@@A'
for on in 0 1; do
    k2 --dev "$DEVICE" --reg eax=$((256 + on)) -- 10006c80 --new "$NEW" --cases 20 --ecx k:0 --args k:0x840000,p,k:5
done

# ---- K3
K3=$X/k3emu
GEN=$HERE/k3set.py
# sMaterial ctor: colour alpha 0xff, so `flags & 1` decides _unk_0xa4
k3 1000f1c0 --ecx k:0x33000000 --args k:0x123456ff,x,f,f,f,i:0:127,p,p --cases 100
k3 1000f1c0 --ecx k:0x33000000 --args k:0xff,x,f,f,f,i:0:127,z,z --cases 40 --seed 2
# sCamera::Pick with no worldObject (+0x108 = 0 in every other case)
chk "k3 Pick worldObject 0" "$(KB_BASE=33000000 KB_SET='0x108=00000000' python "$K3/k3emu.py" 1000fe30 --new "$NEW" \
    --gen "$GEN" --ecx k:0x33000000 --args i:0:1600,i:0:1200,p,p,p,p --cases 60 --seed 3 2>&1)"
# sObject::RayIntersect with the rtp filter callback set (every other case)
chk "k3 RayIntersect filter" "$(KB_BASE=36000000 KB_POKE='?rtp@sObject@@2UsRayTracingParams@@A:0=00109000' K3ZERORET=0.3 \
    python "$K3/k3emu.py" 1000eca0 --new "$NEW" --gen "$GEN" --ecx k:0x36000000 --args i:0:7 --cases 100 --seed 2 2>&1)"
# ComputeMeshNormals with vertices of more than 16 faces (the adjacency cap)
CMN='--region 20000000:0x4000:f32:-4:4 --region 21000000:0x4000:f32:-1:1 --region 22000000:0x2000:u16:0:3 --args k:0x20000000,k:0x21000000,k:0x22000000,i:17:40,f:0.05:0.5 --max-insns 6000000'
k3 1000c050 $CMN --cases 40 --seed 4
k3 1000c050 $CMN --cases 30 --seed 5 --fpcw 0x007f
# sGeometry::RayIntersect with a null distance pointer
RAY="--gen $K3/geo.py --ecx k:0x30000000 --region 32000000:0x1000:f32:-2:2 --region 32001000:0x1000:f32:-1:1 --follow 1000ad30 --follow 1000afe0"
k3 1000d4e0 $RAY --args k:0x32000000,k:0x32001000,f:-5:0,z,i:0:1 --cases 150 --seed 2

# ---- K4
NUMTMU="--poke 100686c0:100686c0=4"
PRIM="--poke 1007759c:10077594=0x00900000"
# SetStageState: MODULATE / ADDSIGNED ops (TexOpMap[5] = 4, [8] = 8) with the 2X / 4X bits 24 / 25
for F in k:0x01000005,k:0x02000008 k:0x02000005,k:0x01000005 k:0x03000008,k:0x03000005 k:0x00000005,k:0x00000008 k:0x03000005,k:0x03000008; do
    k4 10011710 --cases 30 --args i:0:3,p,$F,x,x
done
# EnableTexGen: stage beyond NumTMU - 1; on = off = 0
k4 100125d0 --cases 40 --args i:4:9,i:1:15,z,i:0:4,p,p,p $NUMTMU
k4 100125d0 --cases 40 --args i:0:3,z,z,i:0:4,p,p,p $NUMTMU
# LowRender: invisible object, _unk_0xae 3, _unk_0xb1 bits 1/2/8, _unk_0xa0 set, geometry _unk_0xa5 bits 4/8
VT="--mem 900000=0x901000 --mem 990000=0x901000 --mem 901004=0x902004 --mem 901008=0x902008 --mem 901038=0x902038 --mem 90103c=0x90203c --mem 901044=0x902044 --pop 902008=4 --pop 902038=12 --pop 90203c=12 --pop 902044=4"
CR="--callregs ?DrawFace=eax,ebx --callregs ?SetPointSpriteStates=eax --callregs ?DrawBatch=esi --callregs ?ActivateLight=ecx --deref 0x30 --ret-of indirect:0x00902038=1"
lr() {  # NL OBJF NF MA MB DL ST DLC SORT FLAGS SEED extra...
    nl=$1 objf=$2 nf=$3 ma=$4 mb=$5 dl=$6 st=$7 dlc=$8 so=$9; shift 9; fl=$1 seed=$2; shift 2
    k4 10012c90 --cases 15 --seed $seed --args k:0x900000,k:$fl $NUMTMU --max-insns 400000 $VT \
        --ecx k:0x980000 --mem 98015c=$nl --mem 98010c=0x990000 --mem 980110=0x990000 --mem 9900ac=0x01000000 \
        --mem 900028=0x910000 --mem 9000ac=$objf \
        --mem 91002c=$nf --mem 910034=2 --mem 91005c=0x911000 --mem 911000=0x912000 --mem 911004=0x913000 \
        --mem 9120a4=$ma --mem 9130a4=$mb --mem 9100a0=$dl --mem 91009c=$st --mem 920000=$dlc \
        $CR --poke 1007755c:10077554=$so/1 "$@"
}
PI="--ret-of ?PointInsideEqPolyhedron=1"
REC="--mem 900030=0x940000 --mem 900034=0x950000 --mem 940000=0x901000 --mem 940028=0 --mem 940030=0 --mem 940034=0 --mem 9400ac=0 --mem 950000=0x901000 --mem 950028=0 --mem 950030=0 --mem 950034=0 --mem 9500ac=0 --ret-of indirect:0x00902008=1"
lr 2 0x00000000 3 0 0 0 0 0 0 3 21 $REC --mem 9000b0=0
lr 2 0x00030000 3 0 0 0 0 0 1 3 22 $REC --mem 9000b0=0
lr 2 0x01030000 3 0 0 0 0 0 0 3 23 $REC --mem 9000b0=0x00000b00 --mem 9100a4=0x00000c00 --mem 9000a0=1
lr 2 0x01000000 3 1 0 0 0 0 1 1 24 $REC --mem 9000b0=0x00000100 --mem 9000a0=1 $PI
lr 2 0x01000000 3 0 1 0x920000 0 2 0 0 25 $PI --mem 9000b0=0x00000b00 --mem 9100a4=0x00000800
lr 2 0x01000000 3 1 1 0x920000 0 2 0 0 26 $PI --mem 9000b0=0x00000200 --mem 9100a4=0x00000400
# RenderStripList: textures / tc sets null, TexGenCoords set, bVertexNormals, NumTMU 1
S="--mem 930000=0x00030001 --mem 930004=0x00000201 --mem 930008=0x00000003 --mem 93000c=0x02010001 --mem 930010=0x03020200 --mem 930014=0x00010000 --mem 930018=0x00000002"
B="--mem 900028=0x910000 --mem 91009c=0x930000 --mem 91005c=0x911000 --mem 911000=0x912000 --poke 1007759c:10077594=0x00a00000 --callregs ?DrawFace=eax,ebx"
for V in "--mem 912048=0 --mem 91204c=0 $NUMTMU" "--mem 910048=0 --mem 91004c=0 $NUMTMU" \
         "--poke 100772c8:100772c0=1/1 --poke 100772c9:100772c1=1/1 $NUMTMU" \
         "--poke 1007750a:10077502=1/1 --mem 910064=0 $NUMTMU" "--poke 100686c0:100686c0=1" \
         "--mem 9000b0=0x00000200 --mem 9120a4=0x0101 $NUMTMU"; do
    k4 100139d0 --cases 20 --ecx k:0x980000 --args k:0x900000,p $S $B $V
done
# DrawFace: TexGenCoords[1], NumTMU 1, no textures
k4 10013640 --cases 30 --seed 4 --args i:0:100 $PRIM --poke 100772c9:100772c1=1/1 --poke 1007750a:10077502=1/1
k4 10013640 --cases 30 --seed 5 --args i:0:100 $PRIM --poke 100686c0:100686c0=1
# LineTo2D / LineTo3D: colour 0; the flush threshold with PrimCount 0
for f in 10015070 10015230; do
    k4 $f --cases 30 --args f:-1:1,f:-1:1,z $PRIM
    k4 $f --cases 30 --args f:-1:1,f:-1:1,i:0:255 $PRIM --poke 10077348:10077340=0x3ff8 --poke 1007734c:10077344=0
    k4 $f --cases 30 --args f:-1:1,f:-1:1,i:0:255 $PRIM --poke 10077348:10077340=0x3ff8 --poke 1007734c:10077344=0 --poke 10077292:1007728a=1/1
done
# SetRenderTarget: a target already set; no texture with NumTMU 0
M="--mem 90004c=0x910000 --mem 910000=0x920000 --mem 920000=0x920100 --mem 920148=0x930000"
k4 100156d0 --cases 10 $M --args k:0x00900000 --mem 900040=6 --poke 100775f0:100775e8=0x00900000 $NUMTMU
k4 100156d0 --cases 10 --args z --poke 100686c0:100686c0=0
# ReleaseRenderTarget with no saved camera (the three surfaces get a fake vtable: Release at +8 pops 4;
# with generated vtables a null slot sends both sides into generated code at address 0)
RV="--mem 900000=0x901000 --mem 910000=0x901000 --mem 920000=0x901000 --mem 930000=0x901000 --mem 901008=0x902008 --mem 901044=0x902044 --pop 902008=4 --pop 902044=0"
k4 10015880 --cases 40 --poke 100775f0:100775e8=0x00900000 --poke 10077274:1007726c=0x00910000 --poke 10077270:10077268=0x00920000 --poke 10077264:1007725c=0 $RV
k4 10015880 --cases 40 --seed 2 --poke 100775f0:100775e8=0x00900000 --poke 10077274:1007726c=0x00910000 --poke 10077270:10077268=0x00920000 --poke 10077264:1007725c=0x00930000 $RV
# DeleteDrawList with an empty draw list
k4 10016820 --cases 20 --ecx k:0x900000 --mem 9000a0=0x910000 --mem 910000=0
# InitRenderStates (restore): ColorMask bits and a zero stencil function
for cm in 0 5 0x0a 3; do
    k4 100177f0 --cases 6 --reg eax=k:0 $NUMTMU --poke 100684a9:100684a9=$cm/1 --poke 10077278:10077270=0 --deref 64
done
k4 100177f0 --cases 6 --reg eax=k:0 $NUMTMU --poke 10077278:10077270=3 --deref 64
# LowRender: lights that are not visible (slot -1 / 3); RenderStripList without the second tc set
lr 2 0x01000000 3 0 0 0 0 0 0 0 27 $PI --mem 9900ac=0 --mem 9900dc=0xffffffff
lr 2 0x01000000 3 0 0 0 0 0 0 0 28 $PI --mem 9900ac=0 --mem 9900dc=3
k4 100139d0 --cases 20 --ecx k:0x980000 --args k:0x900000,p $S $B --mem 910050=0 --mem 910054=0 $NUMTMU
# CreateDrawList: VertexProcessing 0x80 with geometry _unk_0xa5 bit 0x10
cdl() {
    args=$1 tc0=$2 tc1=$3 dif=$4 spec=$5 a4=$6 ff0=$7 ff1=$8 seed=$9; shift 9
    k4 10015e50 --crt --cases 8 --seed $seed --ecx k:0x900000 --args $args $NUMTMU --max-insns 3000000 \
        --orig-regarg ?OptimizeIndices=eax \
        --mem 900028=6 --mem 90002c=6 --mem 900038=0x910000 --mem 900040=0x920000 --mem 900048=$tc0 --mem 90004c=$tc1 \
        --mem 900050=0 --mem 900054=0 --mem 900058=0x940000 --mem 900060=0x950000 --mem 900064=$dif --mem 900068=$spec \
        --mem 900098=0 --mem 9000a0=0 --mem 9000a4=$a4 \
        --mem 920000=0 --mem 920004=1 --mem 920008=2 --mem 92000c=2 --mem 920010=1 --mem 920014=3 --mem 920018=0 \
        --mem 92001c=1 --mem 920020=2 --mem 920024=3 --mem 920028=4 --mem 92002c=5 --mem 920030=5 --mem 920034=4 \
        --mem 920038=0 --mem 92003c=0 --mem 920040=1 --mem 920044=2 --mem 940000=$ff0 --mem 940004=$ff1 "$@"
}
cdl i:0:1,i:0:1,i:0:1,i:0:1 0x930000 0 0 0 0x02001000 0x01010000 0 11 --poke 10077310:10077308=0x80
cdl i:0:1,i:0:1,i:0:1,i:0:1 0x930000 0 0 0 0x02000000 0x01010000 0 12 --poke 10077310:10077308=0x80

# ---- K5: the plain emucheck runs (sTexture ctor, GetPixels) and the call tree with the flag cases
ec 10019610 --cases 40
# (GetPixels' plain 40-case emucheck run of K5 is not repeated here: two of its cases run into the
# instruction limit on generated memory and take more than half an hour; the call tree covers it)
r=$(TEXMGR_EMU_FLAGS=1 python "$X/../tests/test_texmgr_emu.py" --dll "$NEW" --tga 1 --surface 1 --load 600 --ctor 300 2>&1)
rc=$?
printf '%s\n' "$r" | cut -c1-160
[ $rc = 0 ] || FAILS=$((FAILS + 1))

echo "runs.sh: $FAILS run(s) without PASS"
[ "$FAILS" = 0 ]
