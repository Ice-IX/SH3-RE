"""l3_bits.py: Sound.act mpglib layer 3 readers with the real bit reader (get1bit / getbits followed) on a
generated bitstream (the decoder object's frame pointer points into generated memory, so every case reads
other bits):
  III_get_scale_factors_1 (0x1000ba80): block_type 0 / 2, mixed 0 / 1, scfsi -1 / 0 / 5 / 10 / 15,
      scalefac_compress 0 / 5 / 15, part2_3_length 0 / 30 / 4000 (the bit-budget returns)
  III_get_scale_factors_2 (0x1000bd40): i_stereo 0 / 1, block_type 0 / 2, mixed 0 / 1, scalefac_compress
      0 / 100 / 300 / 511, part2_3_length 0 / 20 / 4000; the tables from init_layer3 (P11_INIT)
  III_get_side_info_1 / _2 (byte-identical; run for the record): stereo 1 / 2, ms 0 / 1, sfreq 0..8
Integer code: one x87 mode."""
import os
import struct
import sys

import p11lib as L

OBJ, IN, GR, SCF, SI = 0x30000000, 0x31000000, 0x32000000, 0x33000000, 0x34000000
FOLLOW = ['--follow', '?getbits@mpstr@@QAEII@Z', '--follow', '?get1bit@mpstr@@QAEIXZ']


def obj():
    return ['--reg', 'ecx=0x%08x' % OBJ,
            '--mem', '%08x=%s' % (OBJ, struct.pack('<IIIII', 0, 0, IN, 0, 0x700).hex()),
            '--mem', '%08x=%s' % (OBJ + 0xb580, struct.pack('<iiI', 0, 0, 0).hex())]


def gr(scfsi, p23, sc, bt, mixed):
    return ['--mem', '%08x=%s' % (GR, struct.pack('<iIIIIII', scfsi, p23, 100, sc, 0, bt, mixed).hex())]


fails = 0
V = []
for p23 in (0, 30, 4000):
    for sc in (0, 5, 15):
        for mixed in (0, 1):
            V.append(gr(-1, p23, sc, 2, mixed))
        for scfsi in (-1, 0, 5, 10, 15):
            V.append(gr(scfsi, p23, sc, 0, 0))
fails += L.run_set('sound', L.P2_OUT + '/log/cov_sf1.log', '?III_get_scale_factors_1@mpstr@@QAEHPAHPAUgr_info_s@@@Z',
                   V, common=obj() + FOLLOW + ['--args', 'k:0x%08x,k:0x%08x' % (SCF, GR)], cases=3,
                   fpcws=('0x027f',))

os.environ['P11_INIT'] = '?init_layer3@@YAXXZ'
V = []
for ist in (0, 1):
    for p23 in (0, 20, 4000):
        for sc in (0, 100, 300, 511):
            for bt, mixed in ((0, 0), (2, 0), (2, 1)):
                V.append(gr(0, p23, sc, bt, mixed) + ['--args', 'k:0x%08x,k:0x%08x,k:%d,k:0' % (SCF, GR, ist)])
fails += L.run_set('sound', L.P2_OUT + '/log/cov_sf2.log', '?III_get_scale_factors_2@mpstr@@QAEHPAHPAUgr_info_s@@HH@Z',
                   V, common=obj() + FOLLOW, cases=2, fpcws=('0x027f',))
del os.environ['P11_INIT']

V = []
for st in (1, 2):
    for ms in (0, 1):
        for sf in (0, 3, 8):
            V.append(['--args', 'k:0x%08x,k:%d,k:%d,k:%d' % (SI, st, ms, sf)])
for name in ('?III_get_side_info_1@mpstr@@QAEXPAUIII_sideinfo@@HHJ@Z',
             '?III_get_side_info_2@mpstr@@QAEXPAUIII_sideinfo@@HHJ@Z'):
    fails += L.run_set('sound', L.P2_OUT + '/log/cov_si.log', name, V, common=obj() + FOLLOW, cases=3,
                       fpcws=('0x027f',))
sys.exit(1 if fails else 0)
