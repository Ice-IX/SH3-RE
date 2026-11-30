#!/bin/sh
# P3 final evidence runs, Utils.dll (run.sh = p3emu.py = emucheck --fpx + P3_GEN; branch edges into $P3_WORK/cov/ev_utils.jsonl).
# NEWDIR selects our build (default it).  One summary line per run.
cd "$(dirname "$0")"
R() { L=$1; shift; printf '%s ' "$*" | cut -c1-90; sh run.sh utils ev_utils "$@" 2>&1 | grep -E " cases:" | sed -E 's/\(original side.*//' ; }
GC='imp:kernel.dll!?GetColumn@Transform3D@@QAEXAAY02MH@Z=8b4424088d04818b5424048b08890a8b480c894a048b4818894a08c20800'
NZ='imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=8b4424088b4c2404d900d8c8d94004d8c8dec1d94008d8c8dec1d9fad9e8d8f1d900d8c9d919d94004d8c9d95904d94008d8c9d95908ddd8c3'
CF='imp:kernel.dll!?ComputeFaceNormal@@YAXAAUQuat@@AAY02M11_N@Z=8b442404c7000000803fc7400400000000c7400800000000c7400c0000803fc3'
for fp in 0x037f 0x027f 0x007f; do
  P3_GEN=gen_misc.py:gen_readstring R x 0x10001090 --cases 400 --fpcw $fp
  R x 0x10001090 --cases 200 --args p,i:0:40 --fpcw $fp
  P3_GEN=gen_geom.py:gen_seg R x 0x10004150 --cases 400 --fpcw $fp
  for a in p,p,p,p,z p,p,p,p,p; do for fl in mixed floats; do R x 0x10004150 --cases 300 --args $a --fill $fl --fpcw $fp; done; done
  P3_GEN=gen_geom.py:gen_tri R x 0x10004290 --cases 400 --code "$NZ" --code "$CF" --fpcw $fp
  for fl in mixed floats; do R x 0x10004290 --cases 500 --fill $fl --fpcw $fp; done
  P3_GEN=gen_geom.py:gen_bb R x 0x10004850 --cases 500 --code "$GC" --fpcw $fp
  R x 0x10004850 --cases 200 --code "$GC" --fill floats --fpcw $fp
  P3_GEN=gen_geom.py:gen_sph R x 0x100050d0 --cases 400 --fpcw $fp
  P3_GEN=gen_geom.py:gen_mesh R x 0x100051a0 --cases 300 --seed 3 --fpcw $fp --name SX=1000fd58,1000fd50 --name SY=1000ed58,1000ed50 --name SZ=1000dd58,1000dd50 --follow "?FaceOutside@@YA_NPAUsGeometry@@PAMHM@Z"
done
FO='imp:msvcr71.dll!fopen'
R x 0x10001990 --cases 50
R x 0x10001990 --cases 50 --ret-of $FO=0
R x GCLV --name GCLV=10002f30,10002f30 --follow 10002ec0=10002f50 --cases 100 --args i:0:1
for e in k:0 k:1; do R x GCLV --name GCLV=10002f30,10002f30 --follow 10002ec0=10002f50 --cases 100 --args $e; done
N="--name LANG0=1000d238,1000d230 --name LANG1=1000d23c,1000d340 --name LANG2=1000d240,1000d344 --name ENGLOADER=1000d244,1000d33c --name VOICEPATH=1000d248,1000d348 --name LIPSPATH=1000d350,1000d238 --name RELOAD=1000d1b4,1000d1b4"
FB='imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
R x 0x10002ea0 --cases 20 $N
for v in 0 1 2; do R x 0x10002d20 --cases 50 $N --args i:0:4 --set LANG$v=7; done
for rl in 0 1; do for eng in 0 0x51000000; do for fb in 0 1; do
  X=""; [ $fb = 0 ] && X="--ret-of $FB=0"
  R x 0x10002d50 --cases 60 $N --args i:0:3,i:0:2 --set RELOAD=$rl:1 --set ENGLOADER=$eng --set LANG1=1 --set LANG2=1 $X
done; done; done
M="--name APPNAME=1000d458,1000d450 --name EMAIL=1000dc98,1000d490 --name LABEL=1000dd18,1000d510 --name COMMENTS=1000d498,1000d550 --name HINST=1000d228,1000d220 --name LABELVER=100091bc,1000d1bc"
for s in 0 0x41; do P3_GEN=gen_misc.py:gen_shortstr R x 0x10003830 --cases 100 $M --set APPNAME=$s:1; done
for m in 0x110 0x111 0x10; do for w in 1 2 3 0x10001; do R x 0x10003000 --cases 30 $M --args p,k:$m,k:$w; done; done
LL='imp:kernel32.dll!LoadLibraryA'; GP='imp:kernel32.dll!GetProcAddress'; MB='imp:user32.dll!MessageBoxA'; DB='imp:user32.dll!DialogBoxParamA'
for ll in 0 1; do for gp in 0 1; do for mb in 6 7; do for db in 0 1; do
  X=""; [ $ll = 0 ] && X="$X --ret-of $LL=0"; [ $gp = 0 ] && X="$X --ret-of $GP=0"
  R x 0x100032d0 --cases 15 $M --ret-of $MB=$mb --ret-of $DB=$db $X
done; done; done; done
