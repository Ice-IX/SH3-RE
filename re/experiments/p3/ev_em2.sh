#!/bin/sh
# EffectManagers supplementary runs (coverage): PlayEffect with child / sibling and IsKindOf (vtable slot 2 of the
# stub objects, 0x3f400080) answering 0 / 1 / generated; the proxy with IsKindOf 0 / 1; PlayLightEffect with
# the proxy's light effect present.
cd "$(dirname "$0")"
R() { shift; printf '%s ' "$*" | cut -c1-100; sh run.sh effectmanagers ev_em "$@" --max-insns ${MAXI:-20000} 2>&1 | grep -E " cases:" | sed -E 's/\(original side.*//' ; }
S="--name SUBSTATE=10009160,10009164 --name DMGSTATE=10009164,10009160 --name PLAYING=100090fc,100090fc"
X="--name APSUB=10009168,10009168 --name APDMG=10009194,10009194 --pop 3f400080=4 --pop 3f400340=12 --pop 3f4002c0=0"
FC='imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
FB='imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
Y="--pop 3f400400=4 --pop 3f400440=4 --pop 3f400380=4"
for k in 0 1 x; do
  K=""; [ $k != x ] && K="--ret-of indirect:0x3f400080=$k"
  for s in 0 0x50003000; do P3_GEN=gen_misc.py:gen_ctl_list R x 0x10001b70 --cases 40 $S --set PLAYING=$s --pop 3f400080=4 $K; done
done
for k in 0 1; do for ss in 0 0x50003000; do
  P3_GEN=gen_misc.py:gen_proxy R x 0x10003a90 --cases 60 $S $X --set SUBSTATE=$ss --set DMGSTATE=0 --ret-of $FC=0x50003000 --ret-of indirect:0x3f400080=$k
done; done
for fp in 0x037f 0x027f 0x007f; do P3_GEN=gen_misc.py:gen_owner R x 0x10003e70 --cases 100 $S $Y --fpcw $fp --ret-of $FB=0x50000800; done
# the submarine walk: the owner is a submarine (IsKindOf 1), the walk objects (own vtable) answer IsKindOf(9)
# 0 / 1 / generated
for k in 0 1 x; do
  K=""; [ $k != x ] && K="--ret-of indirect:0x3f700080=$k"
  P3_GEN=gen_misc.py:gen_proxy R x 0x10003a90 --cases 60 $S $X --pop 3f700080=4 --set SUBSTATE=0 --set DMGSTATE=0 --ret-of $FC=0x50003000 --ret-of indirect:0x3f400080=1 $K
done
P3_GEN=gen_misc.py:gen_owner R x 0x10003e70 --cases 30 $S --ret-of indirect:0x3f300380=0 --pop 3f300380=0
