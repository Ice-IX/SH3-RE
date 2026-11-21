#!/bin/sh
# cases.sh OUT: differential emulation of every function the KERNEL_MSAA build changes, with no
# SetMultiSampling request (MsRequest = MsActive = 0, as for every client but sh3.exe with AntiAliasing):
# the original (a copy, emulated) against OUR OUT/Kernel.dll, memory reads compared (the zero reads of
# _MsRequest / _MsActive by our hooks excepted).  docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11.
# Every run must print PASS; the script exits 1 if one does not.
OUT=${1:?usage: cases.sh OUT}
HERE=$(cd "$(dirname "$0")" && pwd)
NEW="$OUT/Kernel.dll"

FAILS=0
run() {
    r=$(python -I "$HERE/msemu.py" --new "$NEW" "$@" 2>&1 | tail -n 1)
    echo "$1 $2 $3 $4 $5 $6: $r"
    case "$r" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)) ;; esac
}
# --poke ORIG:NEW: NEW in the K4 layout (emuk4 moves it to this build's layout, emuk4.layout_shift)
INSCENE=10077565        # bInScene
RTS=100775e8            # pRenderTargetSurface
NOTRESET=0x88760869
LOST=0x88760868

# PresentFrame 0x100115c0 (MS_PRESENT before Present)
run 100115c0 --cases 40
run 100115c0 --cases 40 --seed 2 --ret-of dev:TestCooperativeLevel=0
run 100115c0 --cases 40 --seed 3 --ret-of dev:TestCooperativeLevel=$NOTRESET
run 100115c0 --cases 40 --seed 4 --ret-of dev:TestCooperativeLevel=0 --poke 1007756d:$INSCENE=1/1
run 100115c0 --cases 40 --seed 5 --ret-of dev:TestCooperativeLevel=0 --poke-static 100775ac=1 --poke-static 100775b0=1
run 100115c0 --cases 40 --seed 6 --ret-of dev:TestCooperativeLevel=0 --poke-static 100775ac=2
# ResetDevice 0x10011350 (MS_BEFORE_RESET / MS_AFTER_RESET around Reset)
run 10011350 --cases 40
run 10011350 --cases 40 --seed 2 --ret-of dev:Reset=0
run 10011350 --cases 40 --seed 3 --ret-of dev:Reset=$LOST
# Close3DEngine 0x100110d0 (MS_CLOSE before the device's Release)
run 100110d0 --cases 40
# GrabScreen 0x1001bc20 (MS_GRAB_SOURCE): the back buffer, and a texture target
run 1001bc20 --cases 30 --args p,i:-64:1100,i:-64:1100,i:-64:1100,i:-64:1100,i:0:1100,i:0:1100
run 1001bc20 --cases 30 --seed 2 --args p,i:-64:1100,i:-64:1100,i:-64:1100,i:-64:1100,i:0:1100,i:0:1100 --poke 100775f0:$RTS=0x00880000
# sOcclusionQuery::StartCounter 0x100171f0, Poll 0x100171b0, StopCounter 0x10017160 (MS_QUERY_*)
# (a fixed query object: this 0x980000, query +0x28 = 0x990000, its vtable 0x991000 with Issue (+0x18,
# stdcall 8) and GetData (+0x1c, stdcall 16) at fixed stub addresses, so the callee pops are known)
Q="--ecx k:0x980000 --mem 990000=0x991000 --mem 991018=0x992018 --mem 99101c=0x99201c --pop 992018=8 --pop 99201c=16"
for f in 100171f0 100171b0 10017160; do
    run $f --cases 40 $Q --mem 980028=0x990000
    run $f --cases 40 --seed 2 $Q --mem 980028=0x990000 --ret-of indirect:0x0099201c=0
    run $f --cases 40 --seed 3 $Q --mem 980028=0x990000 --ret-of indirect:0x0099201c=1
    run $f --cases 40 --seed 4 $Q --mem 980028=0x990000 --ret-of indirect:0x0099201c=0x8876086c
    run $f --cases 10 --seed 5 $Q --mem 980028=0
done
# SetAntiAliasing 0x10010b30 (compiled in MultiSample.cpp) and Init3DEngine 0x10010c40 (AntiAlias not static)
run 10010b30 --cases 60 --args i:0:20,i:0:1
run 10010b30 --cases 60 --seed 2 --args i:0:20,i:0:1 --iret 0
run 10010b30 --cases 20 --seed 3 --args z,i:0:1
run 10010b30 --cases 40 --seed 4 --args i:0:20,i:0:1 --fake-d3d --ret-of d3d:=0
run 10010c40 --cases 40 --args i:640:4000,i:480:3000,i:16:32,i:0:1,p,i:0:1,k:0x100 --iret 0
# seed 2: generated HRESULTs.  --fake-d3d (msemu.py): with a generated IDirect3D9 the calls' pops were
# unknown, the stack drifted, and case 36 ran on garbage that depends on the code addresses (KERNEL_ASSESSMENT
# section 13: original timeout / ours fault, a harness artefact)
run 10010c40 --cases 40 --seed 2 --args i:640:4000,i:480:3000,i:16:32,i:0:1,p,i:0:1,k:0x100 --fake-d3d
run 10010c40 --cases 20 --seed 3 --args i:640:4000,i:480:3000,i:16:32,i:0:1,p,i:0:1,i:0:0x200
# seed 4: every IDirect3D9 / device method succeeds (CreateDevice, InitRenderStates, Clear / Present, the query)
run 10010c40 --cases 40 --seed 4 --args i:640:4000,i:480:3000,i:16:32,i:0:1,p,i:0:1,k:0x100 --fake-d3d --ret-of d3d:=0 --ret-of dev:=0
echo "cases.sh: $FAILS run(s) not PASS"
[ "$FAILS" -eq 0 ]
