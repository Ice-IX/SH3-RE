#!/bin/sh
# P3 final evidence runs, SimData.dll (run.sh = p3emu.py = shared emucheck --fpx + P3_GEN + coverage).
cd "$(dirname "$0")"
R() { shift; printf '%s ' "$*" | cut -c1-100; sh run.sh simdata ev_sd "$@" --max-insns 100000 2>&1 | grep -E " cases:" | sed -E 's/\(original side.*//' ; }
EA='imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'
IO=$(cat ini_opts.txt)
D=$(cat codes_filter.txt)
CMPF="--follow ?GetTypeCategory@@YAHH@Z --follow ?IsAirType@@YA_NH@Z --follow 100065f0=100062c0 --code ?GetDisplayName@CDisplayNames@@QAEPADPADW4EUnitType@@@Z=8b442404c20800"
P="--pop 3f500240=16 --pop 3f5002c0=16 --pop 3f500340=16 --pop 3f6000c0=8 --pop 3f600080=8"
V=279c,27ac,27bc,27cc,27dc,27ec,27fc,280c,281c,282c,283c
for f in 0x1000e350 0x10013610; do P3_GEN=gen_misc.py:gen_cmp R x $f --cases 400 $CMPF; done
for fp in 0x037f 0x027f 0x007f; do P3_GEN=gen_misc.py:gen_center R x 0x100188e0 --cases 300 --fpcw $fp; done
P3_GEN=gen_misc.py:gen_savelayer R x 0x1000b000 --cases 200 $P
P3_GEN=gen_misc.py:gen_savelayer R x 0x10008280 --cases 200 $D
for fp in 0x037f 0x027f 0x007f; do P3_ELFILL=small P3_GEN=gen_misc.py:gen_savelayer R x 0x100083c0 --cases 150 --fpcw $fp --follow "?SubstractMinutesFromDateAndTime@@YAXJJJPAJ0@Z"; done
for f in 0x10003770 0x10003950 0x10003b00; do R x $f --cases 100; done
P3_GEN=gen_misc.py:gen_vecobj R x CC4 --name CC4=10015bf0,10015a30 --cases 100
P3_GEN=gen_misc.py:gen_vecobj R x CC0 --name CC0=10016b50,100169a0 --cases 100
P3_VECS=0 P3_GEN=gen_misc.py:gen_vecobj R x 0x100158a0 --cases 100
P3_FILL=small P3_OBJSIZE=2900 P3_VECS=$V P3_GEN=gen_misc.py:gen_vecobj R x CM4 --name CM4=100162a0,10015b80 --cases 40
for a in k:0 k:1 k:2 k:3; do R x 0x10004b50 --cases 30 --args $a; done
P3_GEN=gen_misc.py:gen_owner R x 0x10014350 --cases 100 --ret-of 'imp:messagenet.dll!?I_CreateIDManager@IIDManager@MsgNet@@KAPAV12@IEI@Z=0x50000800' --pop 3f400300=4 --pop 3f400380=0
IO2=$(cat ini_opts2.txt)
BA='imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=a100f00750810500f0075000040000c70000500050c3'
P3_GEN=gen_misc.py:gen_ini_this R x 0x10004360 --cases 100 $IO
P3_GEN=gen_misc.py:gen_ini_this R x 0x10004360 --cases 100 $IO2
P3_GEN=gen_misc.py:gen_ini_this R x 0x10010d40 --cases 100 $IO2 --code $BA --follow ??0CRandomUnit@@QAE@XZ --follow ??0CRandomUnitGroupInst@@QAE@XZ
P3_OBJSIZE=2900 P3_GEN=gen_misc.py:gen_destroyed R x 0x1000ac90 --cases 100 $IO --follow 10008650=10008650
P3_FILL=small P3_VECS=3f0 P3_GEN=gen_misc.py:gen_vecobj R x 0x10010980 --cases 100
P3_FILL=small P3_VECS=3f0 P3_GEN=gen_misc.py:gen_vecobj R x 0x10010980 --cases 30 --ret-of $EA=0
P3_GEN=gen_misc.py:gen_addunits R x 0x1000a1b0 --cases 100 --code $BA
