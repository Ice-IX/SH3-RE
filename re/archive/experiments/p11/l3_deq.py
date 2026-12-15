"""l3_deq.py: Sound.act mpglib III_dequantize_sample (0x1000bee0) with the real bit reader (followed) on a
generated bitstream and initialised tables (P11_INIT: init_layer3 run on each side first).  Inputs, one
factor at a time around a long-block and a short-block base: block_type 0 / 1 / 2 (mixed 0 / 1),
big_values 0 / 40 / 288 with region bounds below / between / above, table_select 0 / 1 / 7 / 13 / 15 / 16 /
23 / 24 / 31 (linbits), count1table_select 0 / 1, preflag 0 / 1, scalefac_scale 0 / 1, global_gain 0 / 150 /
255 (the pow() path outside gainpow2), subblock gains, part2_3_length - part2bits <0 / 0 / small / large,
sfreq 0 / 3 / 8; scale factors 0..15 (and a negative / large one for the gain bounds).  Both x87 modes."""
import os
import struct
import sys

import p11lib as L

OBJ, IN, GR, SCF, XR = 0x30000000, 0x31000000, 0x32000000, 0x33000000, 0x34000000
FOLLOW = ['--follow', '?getbits@mpstr@@QAEII@Z', '--follow', '?get1bit@mpstr@@QAEIXZ',
          '--follow', '?get_gain@@YAMPAUgr_info_s@@H@Z']
os.environ['P11_INIT'] = '?init_layer3@@YAXXZ'


def obj():
    return ['--reg', 'ecx=0x%08x' % OBJ,
            '--mem', '%08x=%s' % (OBJ, struct.pack('<IIIII', 0, 0, IN, 0, 0x700).hex()),
            '--mem', '%08x=%s' % (OBJ + 0xb580, struct.pack('<iiI', 0, 0, 0).hex())]


def gr(p23=2000, bv=100, bt=0, mixed=0, ts=(5, 7, 13), r1=30, r2=70, preflag=0, sfs=0, c1=0, sbg=(0, 1, 2),
       gg=150):
    # gr_info_s: scfsi part2_3 big_values scalefac_compress unused block_type mixed ts[3] maxband[3] maxbandl maxb
    #            region1start region2start r0c r1c preflag scalefac_scale count1 sbg[3] global_gain
    b = struct.pack('<iIIIIII3I3IIIIIIIIII3Ii', 0, p23, bv, 0, 0, bt, mixed, *ts, 0, 0, 0, 0, 0, r1, r2, 0, 0,
                    preflag, sfs, c1, *sbg, gg)
    return ['--mem', '%08x=%s' % (GR, b.hex())]


def scf(vals):
    return ['--mem', '%08x=%s' % (SCF, struct.pack('<39i', *vals).hex())]


def args(sfreq=0, part2bits=40):
    return ['--args', 'k:0x%08x,k:0x%08x,k:0x%08x,k:%d,k:%d' % (XR, SCF, GR, sfreq, part2bits)]


S0 = [(i * 7) % 16 for i in range(39)]
V = []
LONG = dict(bt=0)
SHORT = dict(bt=2, r1=18, r2=288)
for base in (LONG, SHORT, dict(bt=2, mixed=1, r1=18, r2=288), dict(bt=1), dict(bt=3)):
    V.append(gr(**base) + scf(S0) + args())
    for bv in (0, 40, 288):
        V.append(gr(bv=bv, **base) + scf(S0) + args())
    for ts in ((0, 0, 0), (1, 2, 3), (15, 16, 24), (23, 31, 4), (16, 17, 30)):
        V.append(gr(ts=ts, bv=200, **base) + scf(S0) + args())
    for c1 in (0, 1):
        V.append(gr(c1=c1, bv=20, **base) + scf(S0) + args())
    for gg in (0, 255):
        V.append(gr(gg=gg, **base) + scf(S0) + args())
    for p23, pb in ((10, 40), (40, 40), (60, 40), (4095, 0)):
        V.append(gr(p23=p23, **base) + scf(S0) + args(part2bits=pb))
    for sf in (3, 8):
        V.append(gr(**base) + scf(S0) + args(sfreq=sf))
    V.append(gr(preflag=1, sfs=1, **base) + scf(S0) + args())
    V.append(gr(sbg=(7, 0, 5), **base) + scf([15] * 39) + args())
    V.append(gr(**base) + scf([-3, 200] + S0[2:]) + args())
fails = L.run_set('sound', L.P2_OUT + '/log/cov_deq.log',
                  '?III_dequantize_sample@mpstr@@QAEHQAY0BC@MPAHPAUgr_info_s@@HH@Z', V,
                  common=obj() + FOLLOW + ['--max-insns', '3000000'] + L.names(), cases=2)
sys.exit(1 if fails else 0)
