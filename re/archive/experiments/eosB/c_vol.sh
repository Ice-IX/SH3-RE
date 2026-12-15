#!/bin/sh
# c_vol.sh: fork C's repro of the SoundSourceCtl::ApplyVolume volume-product difference (EOS1_eosB.md): the
# static ?mgr@SoundMgr object gets P11's hand-made SoundMgr vftable, its GetCatVolume slot (14) is code returning
# 0.7771f, and the three member factors are 0.7777777 (+0x2dc), 0.3333333 (+0x248), 0.6666667 (+0x2e4).  The
# original computes ((v2dc * v248) * cat) * v2e4 * 0.01, ours ((v2e4 * v2dc) * v248) * cat * 0.01: at the game's
# 24-bit x87 precision the volume (+0x294, SetVolume's argument) differs in the last bit (0x3ab00c26 vs
# 0x3ab00c27); at 53-bit the values round to the same float here.  Env: P11_OUT, P11_DLL (our Sound.act + deps).
ME=$(cd "$(dirname "$0")" && pwd)
f() { python -c "import struct;print(struct.pack('<f',$1).hex())"; }
set -- $(cd "$ME" && python -I -c "
import sys; sys.path.insert(0,'../p11'); import p11game as G
for c in G.CLASS_VT: G.add_class(c)
va,a=G.vt('SoundSourceCtl'); vm,b=G.vt('SoundMgr')
print('|'.join(a+b)+'|--mem|20000000=%s' % va.to_bytes(4,'little').hex(), '0x%08x' % vm, '0x%08x' % G.slot('SoundMgr',14))")
VT=$(echo "$1" | tr '|' ' '); MV=$2; S14=$3
for cw in 0x037f 0x027f 0x007f; do
  timeout 600 python -I "$ME/c_one.py" '?ApplyVolume@SoundSourceCtl@@QAEXXZ' --cases 2 --fpcw $cw --reg ecx=0x20000000 $VT \
    --mem 200002bc=0000a023 --mem 200002dc=$(f 0.7777777) --mem 20000248=$(f 0.3333333) --mem 200002e4=$(f 0.6666667) \
    --set "?mgr@SoundMgr@@1V1@A=$MV:4" --code "indirect:$S14=d9050000b024c20400" --mem 24b00000=$(f 0.7771) 2>&1 |
    grep "cases:\|DIFFERENT"
done
