#!/bin/sh
# P3 final evidence runs, EffectManagers.act (run.sh = p3emu.py = shared emucheck --fpx + P3_GEN + coverage).
cd "$(dirname "$0")"
R() { shift; printf '%s ' "$*" | cut -c1-100; sh run.sh effectmanagers ev_em "$@" --max-insns ${MAXI:-100000} 2>&1 | grep -E " cases:" | sed -E 's/\(original side.*//' ; }
EA='imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'
FB='imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
TP='?TransformPoint@@YAXAAY02MAAUTransform3D@@0@Z'
S="--name SUBSTATE=10009160,10009164 --name DMGSTATE=10009164,10009160 --name PLAYING=100090fc,100090fc"
for fp in 0x037f 0x027f 0x007f; do
  for fl in mixed floats; do R x 0x10001070 --cases 400 --fill $fl --fpcw $fp; done
  P3_GEN=gen_misc.py:gen_el_action R x 0x100012f0 --cases 300 --fpcw $fp --follow $TP
done
P3_GEN=gen_misc.py:gen_el_action R x 0x100012f0 --cases 200 --ret-of indirect:0x3f100140=0 --follow $TP
R x 0x10001420 --cases 100
R x 0x10001420 --cases 30 --ret-of $EA=0
R x 0x10004e20 --cases 100
R x 0x10004e20 --cases 30 --ret-of $EA=0
for r in 0x50000800 0; do P3_GEN=gen_misc.py:gen_owner R x 0x10003730 --cases 100 --ret-of $FB=$r --pop 3f4003c0=8; done
P3_GEN=gen_misc.py:gen_owner R x 0x10003730 --cases 30 --ret-of indirect:0x3f300380=0 --pop 3f300380=0
for s in 0 0x50003000; do for sd in 1 2 3; do MAXI=20000 P3_GEN=gen_misc.py:gen_ctl_list R x 0x10001b70 --cases 25 --seed $sd $S --set PLAYING=$s; done; done
T="--name CITVT=10006648,100065b0"       # ??_7CInteriorTimers: unnamed in the original, same 3 slots
P3_GEN=gen_misc.py:gen_mgr_dtor R x 0x100029a0 --cases 200 $T --follow ??1CTimers@@QAE@XZ
R x 0x10003410 --cases 100 $T
R x 0x10003540 --cases 100 $T
# the proxy: the sAutoPointer statics paired, the stub objects' slots with their pops (IsKindOf 4, Reset 0,
# Assign 12), FindCtl / Create returning an object or null
X="--name APSUB=10009168,10009168 --name APDMG=10009194,10009194 --pop 3f400080=4 --pop 3f400340=12 --pop 3f4002c0=0"
FC='imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
CR='imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'
for ss in 0 0x50003000; do for ds in 0 0x50006000; do
  MAXI=20000 P3_GEN=gen_misc.py:gen_proxy R x 0x10003a90 --cases 60 $S $X --set SUBSTATE=$ss --set DMGSTATE=$ds --ret-of $FC=0x50003000
done; done
for cr in 0x50003000 0; do MAXI=20000 P3_GEN=gen_misc.py:gen_proxy R x 0x10003a90 --cases 60 $S $X --set SUBSTATE=0 --set DMGSTATE=0 --ret-of $FC=0 --ret-of $CR=$cr; done
# the condition actions: the damage state's HasFlood / HasDamage slots (+0x40 / +0x44) and the light effect's
# +0x38 take one argument
Y="--pop 3f400400=4 --pop 3f400440=4 --pop 3f400380=4"
for f in 0x10003c50 0x10003cd0 0x10003d30 0x10003db0 0x10003e70; do for ds in 0 0x50006000; do for fp in 0x037f 0x027f 0x007f; do
  P3_GEN=gen_misc.py:gen_owner R x $f --cases 100 $S $Y --set DMGSTATE=$ds --fpcw $fp --ret-of $FB=0x50000800
done; done; done
P3_GEN=gen_misc.py:gen_owner R x 0x10003e70 --cases 60 $S --ret-of $FB=0
P3_GEN=gen_misc.py:gen_lecopy R x 0x10004480 --cases 200
P3_GEN=gen_misc.py:gen_lecopy R x 0x10004480 --cases 40 --ret-of $EA=0
