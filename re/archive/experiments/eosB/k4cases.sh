#!/bin/sh
# cases.sh OUT: the differential-emulation runs behind the K4 FUNC-EQ verdicts (docs/dll-rebuild/K4.md).
# OUT is a build_kernel.py output directory (OUT/Kernel.dll + Kernel.map).  Every run must print PASS;
# the script exits 1 on the first run that does not.  Our addresses in --poke / --mem NEW parts and in
# pairs.txt are those of the 2026-11-20 build; a change that moves OTLENG_dx data needs them re-derived.
OUT=${1:?usage: cases.sh OUT}
HERE=$(cd "$(dirname "$0")/../k4emu" && pwd)    # eosB copy: k4emu's harness, run without -I so that the
NEW="$OUT/Kernel.dll"                           # generic edge recorder (PYTHONPATH=eosB/site) is loaded
FAILS=0
run() {
    r=$(python "$HERE/emuk4.py" --new "$NEW" "$@" 2>&1 | tail -n 1)
    echo "$1: $r"
    case "$r" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)) ;; esac
}
NUMTMU="--poke 100686c0:100686c0=4"
PRIM="--poke 1007759c:10077594=0x00900000"

# SetStageState 0x10011710 (64-bit field walk: the CRT shifts run for real)
run 10011710 --cases 40 --args i:0:3,p,x,x,x,x
run 10011710 --cases 40 --args i:0:3,p,i:0:6,x,x,x
run 10011710 --cases 40 --seed 2 --args i:0:3,p,x,i:0:0xff,x,i:0:0xffff
# SetPointSpriteStates 0x100123e0 (g in eax; GetClassID scripted)
run 100123e0 --cases 40 --iret 0x1f
run 100123e0 --cases 40 --seed 2 --iret 0x1f --fill floats
run 100123e0 --cases 40 --iret 0x2
run 100123e0 --cases 30 --iret 0x2 --poke 10077b94:10077b84=1/1 --poke 10077ca0:10077c90=1
# sCamera::EnableTexGen 0x100125d0
for A in i:0:3,i:1:15,z,i:0:4,p,p,p i:0:3,i:1:15,z,i:0:4,p,p,z i:0:3,i:1:15,z,i:0:4,z,z,z i:0:3,z,i:1:15,i:0:4,p,p,p i:0:3,i:1:15,z,i:0:4,p,z,z; do
    run 100125d0 --cases 40 --args $A $NUMTMU
done
run 100125d0 --cases 40 --seed 3 --args i:0:3,i:0:15,i:0:15,i:0:4,p,p,z $NUMTMU --poke 1007754c:10077544=1/1
run 100125d0 --cases 40 --seed 4 --args i:0:3,i:1:15,z,i:0:4,p,p,p $NUMTMU --poke 1007754c:10077544=1/1 --poke 1007753c:10077534=0x3f000000
# sCamera::LoadModelViewMatrix 0x10012a90 (matrices passed to SetTransform / D3DXMatrixMultiply compared)
for m in 0xf 0x5 0x0; do run 10012a90 --cases 200 --deref 64 --poke 100775d4:100775cc=$m; done
run 10012a90 --cases 20 --args z --poke 100775d4:100775cc=0xf
# ... in D3D's 24-bit x87 mode: last-bit differences of _42/_43 (precision exception, K4.md)
run 10012a90 --cases 200 --deref 64 --fpcw 0x007f --poke 100775d4:100775cc=0xf --ftol 1e-5
# sCamera::LowRender 0x10012c90: hand-made scene (camera 0x980000, object 0x900000, geometry 0x910000)
VT="--mem 900000=0x901000 --mem 990000=0x901000 --mem 901004=0x902004 --mem 901008=0x902008 --mem 901038=0x902038 --mem 90103c=0x90203c --mem 901044=0x902044 --pop 902008=4 --pop 902038=12 --pop 90203c=12 --pop 902044=4"
CR="--callregs ?DrawFace=eax,ebx --callregs ?SetPointSpriteStates=eax --callregs ?DrawBatch=esi --callregs ?ActivateLight=ecx --deref 0x30 --ret-of indirect:0x00902038=1"
lr() {  # NL OBJF NF MA MB DL ST DLC SORT FLAGS SEED extra...
    nl=$1 objf=$2 nf=$3 ma=$4 mb=$5 dl=$6 st=$7 dlc=$8 so=$9; shift 9; fl=$1 seed=$2; shift 2
    run 10012c90 --cases 15 --seed $seed --args k:0x900000,k:$fl $NUMTMU --max-insns 400000 $VT \
        --ecx k:0x980000 --mem 98015c=$nl --mem 98010c=0x990000 --mem 980110=0x990000 --mem 9900ac=0x01000000 \
        --mem 900028=0x910000 --mem 9000ac=$objf \
        --mem 91002c=$nf --mem 910034=2 --mem 91005c=0x911000 --mem 911000=0x912000 --mem 911004=0x913000 \
        --mem 9120a4=$ma --mem 9130a4=$mb --mem 9100a0=$dl --mem 91009c=$st --mem 920000=$dlc \
        $CR --poke 1007755c:10077554=$so/1 "$@"
}
PI="--ret-of ?PointInsideEqPolyhedron=1"
lr 2 0x01000000 3 0 0 0 0 0 0 0 1
lr 2 0x01000000 3 0 0 0 0 0 1 0 2
lr 1 0x01010000 4 1 0 0 0 0 0 0 3
lr 2 0x01000000 4 0 1 0 0 0 1 0 4
lr 0 0x01000000 5 1 1 0 0 0 1 0 5
lr 2 0x01000000 3 0 0 0 0 0 0 0 6 $PI
lr 2 0x01000000 3 0 1 0x920000 0 2 0 0 7 $PI
lr 1 0x01000000 3 0 0 0x920000 0 3 1 0 8 $PI
lr 2 0x01000000 3 0 0 0 0x930000 0 0 0 9 $PI
lr 2 0x01020000 3 1 0 0 0 0 0 0 10 $PI
REC="--mem 900030=0x940000 --mem 900034=0x950000 --mem 940000=0x901000 --mem 940028=0 --mem 940030=0 --mem 940034=0 --mem 9400ac=0 --mem 950000=0x901000 --mem 950028=0 --mem 950030=0 --mem 950034=0 --mem 9500ac=0 --mem 9000b0=0 --ret-of indirect:0x00902008=1"
lr 2 0x01000000 3 0 0 0 0 0 0 3 11 $REC
lr 2 0x01010000 3 0 0 0 0 0 0 3 12 $REC
lr 1 0x01030000 2 0 0 0 0 0 0 3 13 $REC
lr 2 0x01000000 4 0 0 0 0 0 0 0 14 --fpcw 0x007f
lr 2 0x01000000 4 1 1 0 0 0 1 0 15 --fpcw 0x007f
# DrawFace 0x10013640 (m in eax, g in ebx)
run 10013640 --cases 20 --args i:0:100
run 10013640 --cases 30 --args i:0:100 $PRIM --poke 1007750a:10077502=1/1 --poke 1007756c:10077564=1/1 --poke 10077348:10077340=0x3ff0 --poke 1007734c:10077344=5
run 10013640 --cases 30 --seed 3 --args i:0:100 $PRIM --reg eax=k:0x00950000 --poke 10077568:10077560=0x00950000 --poke 100772c8:100772c0=1/1
# sCamera::RenderStripList 0x100139d0: one material, strips of 1, 3 and 2 entries
S="--mem 930000=0x00030001 --mem 930004=0x00000201 --mem 930008=0x00000003 --mem 93000c=0x02010001 --mem 930010=0x03020200 --mem 930014=0x00010000 --mem 930018=0x00000002"
B="--mem 900028=0x910000 --mem 91009c=0x930000 --mem 91005c=0x911000 --mem 911000=0x912000 $NUMTMU --poke 1007759c:10077594=0x00a00000 --callregs ?DrawFace=eax,ebx"
for ma in 0 0x0100 0x01; do run 100139d0 --cases 20 --ecx k:0x980000 --args k:0x900000,p $S $B --mem 9120a4=$ma; done
run 100139d0 --cases 20 --fpcw 0x007f --fill floats --ecx k:0x980000 --args k:0x900000,p $S $B --mem 9120a4=0
# sCamera::ProjectToViewport 0x100142f0
run 100142f0 --cases 300 --seed 5 --fpcw 0x007f --fill floats
run 100142f0 --cases 300 --seed 6 --fill floats
run 100142f0 --cases 60
# sCamera::LineTo2D 0x10015070 / LineTo3D 0x10015230 (flush threshold, bNoFlush)
for f in 10015070 10015230; do
    for P in "--poke 10077348:10077340=0x3ff0 --poke 1007734c:10077344=5" "--poke 10077348:10077340=0x3ff0 --poke 1007734c:10077344=5 --poke 10077292:1007728a=1/1" "--poke 10077292:1007728a=1/1 --poke 10077348:10077340=7"; do
        run $f --cases 30 --args f:-1:1,f:-1:1,i:0:255 $PRIM $P
        run $f --cases 20 --fpcw 0x007f --args f:-1:1,f:-1:1,x $PRIM $P
    done
    run $f --cases 30
done
# sCamera::SetStencilFunc 0x10015550 / SetStencilOp 0x100155c0
run 10015550 --cases 60 --args i:0:7
run 100155c0 --cases 40 --args i:0:5,i:0:5,i:0:5
# sCamera::SetRenderTarget 0x100156d0 (texture 0x900000, its sTexData 0x910000, D3D texture 0x920000)
M="--mem 90004c=0x910000 --mem 910000=0x920000 --mem 920000=0x920100 --mem 920148=0x930000"
run 100156d0 --cases 30 $M --pop 930000=12 --args k:0x00900000,i:0:3,i:0:5,f:0:1,f:0:1,f:0:1,f:0:1,f:0:2 --mem 900040=6 --mem 900048=1 $NUMTMU --max-insns 20000
run 100156d0 --cases 30 $M --pop 930000=16 --args k:0x00900000,i:0:3,i:0:5,f:0:1,f:0:1,f:0:1,f:0:1,f:0:2 --mem 900040=6 --mem 900048=2 $NUMTMU --max-insns 20000
run 100156d0 --cases 30 $M --pop 930000=12 --args k:0x00900000,i:0:3,i:0:5 --mem 900040=6 --mem 900048=1 $NUMTMU --poke 100692e0:100692e0=0x920000 --poke 10069308:10069308=0x920000 --poke 10077b78:10077b68=1 --poke 10077b7c:10077b6c=1 --poke 10077b80:10077b70=0 --max-insns 20000
run 100156d0 --cases 10 $M --args k:0x00900000 --mem 900040=5 $NUMTMU
# sCamera::ReleaseRenderTarget 0x10015880
run 10015880 --cases 40
# (kfinal: the surfaces and the saved camera get a fake vtable; with generated ones a null slot sends both
# sides into generated code at address 0, which emucheck does not intercept, and they part ways there)
RV="--mem 900000=0x901000 --mem 910000=0x901000 --mem 920000=0x901000 --mem 930000=0x901000 --mem 901008=0x902008 --mem 901044=0x902044 --pop 902008=4 --pop 902044=0"
run 10015880 --cases 40 --poke 100775f0:100775e8=0x00900000 --poke 10077274:1007726c=0x00910000 --poke 10077270:10077268=0x00920000 --poke 10077264:1007725c=0x00930000 $RV
# OptimizeIndices 0x10015ac0 (AddFace, a MATCH, runs for real; nVerts in eax in the original, on the stack in ours)
OI="--inline ?AddFace@@YAXPAGIPAHH@Z --new-arg-reg eax"
run 10015ac0 --cases 5 $OI --reg eax=k:6 --args k:0x900000,k:12,k:0 --mem 900000=0x00010000 --mem 900004=0x00020002 --mem 900008=0x00030001 --mem 90000c=0x00030002 --mem 900010=0x00040004 --mem 900014=0x00050003
run 10015ac0 --cases 20 $OI --reg eax=k:40 --args k:0x900000,k:120,k:0 --u16buf 900000:120:40 --max-insns 2000000
# sGeometry::CreateDrawList 0x10015e50: geometry 0x900000 (6 vertices, 6 faces), heap and buffers emulated
cdl() {  # ARGS TC0 TC1 DIF SPEC A4 FF0 FF1 SEED extra...
    args=$1 tc0=$2 tc1=$3 dif=$4 spec=$5 a4=$6 ff0=$7 ff1=$8 seed=$9; shift 9
    run 10015e50 --crt --cases 8 --seed $seed --ecx k:0x900000 --args $args $NUMTMU --max-insns 3000000 \
        --orig-regarg ?OptimizeIndices=eax \
        --mem 900028=6 --mem 90002c=6 --mem 900038=0x910000 --mem 900040=0x920000 --mem 900048=$tc0 --mem 90004c=$tc1 \
        --mem 900050=0 --mem 900054=0 --mem 900058=0x940000 --mem 900060=0x950000 --mem 900064=$dif --mem 900068=$spec \
        --mem 900098=0 --mem 9000a0=0 --mem 9000a4=$a4 \
        --mem 920000=0 --mem 920004=1 --mem 920008=2 --mem 92000c=2 --mem 920010=1 --mem 920014=3 --mem 920018=0 \
        --mem 92001c=1 --mem 920020=2 --mem 920024=3 --mem 920028=4 --mem 92002c=5 --mem 920030=5 --mem 920034=4 \
        --mem 920038=0 --mem 92003c=0 --mem 920040=1 --mem 920044=2 --mem 940000=$ff0 --mem 940004=$ff1 "$@"
}
for s in 1 2 3; do cdl i:0:1,i:0:1,i:0:1,i:0:1 0x930000 0 0 0 0x02000000 0x01010000 0 $s; done
cdl k:1,k:1,k:0,k:1 0x930000 0 0x960000 0x970000 0x02000000 0x01010000 0 4
cdl k:1,k:0,k:0,k:0 0x930000 0x931000 0 0 0x03100000 0x01010000 0 5 --poke 10077310:10077308=4
cdl k:0,k:1,k:0,k:0 0 0x931000 0x960000 0 0x04100000 0x01010000 0 6 --poke 10077310:10077308=4
cdl k:0,k:0,k:0,k:1 0x930000 0 0 0 0x02000000 0x02020202 0x02020202 7
cdl i:0:1,i:0:1,i:0:1,i:0:1 0x930000 0 0 0 0x02000000 0x01010000 0 8 --mem 900098=0x980000 --mem 9800a0=0x123
cdl i:0:1,i:0:1,i:0:1,i:0:1 0x930000 0 0 0 0x02000000 0x01010000 0 9 --mem 900098=0x980000 --mem 9800a0=0
# sGeometry::DeleteDrawList 0x10016820 (3 entries)
DD="--ecx k:0x900000 --mem 9000a0=0x910000 --mem 910000=3 --mem 910002=0x920000 --mem 910007=0x921000 --mem 91000c=0x922000"
run 10016820 --cases 40 $DD
run 10016820 --cases 20 $DD --mem 920000=0x930000 --mem 930028=0x40000000 --mem 93002c=0x40000004 --poke 10077584:1007757c=0x40000000 --poke 10077588:10077580=0x40000004
run 10016820 --cases 10 --ecx k:0x900000 --mem 9000a0=0
# InitRenderStates 0x100177f0 (reset in al)
for r in 0 1; do run 100177f0 --cases 10 --reg eax=k:$r $NUMTMU --deref 64; done
P="--poke 100772a4:1007729c=1 --poke 100772ac:100772a4=2 --poke 100772b4:100772ac=5 --poke 10077554:1007754c=1/1 --poke 10077558:10077550=0x00960000"
for n in 2 4 8; do run 100177f0 --cases 8 --reg eax=k:0 --poke 100686c0:100686c0=$n $P --deref 64; done
run 100177f0 --cases 8 --reg eax=k:1 --poke 100686c0:100686c0=8 $P --deref 64

echo "cases.sh: $FAILS run(s) without PASS"
[ "$FAILS" = 0 ]
