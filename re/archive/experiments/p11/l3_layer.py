"""l3_layer.py: Sound.act mpglib do_layer3 (0x1000e020) and the small mpglib DIFFs.
do_layer3: the decoder object hand-made (frame header fields, a side info with chosen granule infos, a bit
reservoir with main_data_begin <= / > bsfill) and the real bit reader, scale factor readers, gains,
dequantizer and intensity stereo followed (tables initialised: P11_INIT init_layer3); antialias / hybrid /
synthesis stubbed (byte-identical / MATCH), their array arguments compared (--deref 0x900: the 576 dequantized
and stereo-processed values of each channel).  Variations: stereo 1 / 2, lsf 0 / 1, mode 0..3 x mode_ext 0..3
(M/S and intensity stereo), sfreq 0 / 3 / 8, block types 0 / 2 / mixed, bsfill below main_data_begin.
init_layer2 (0x1000a390): the tables it writes.  synth_1to1_mono (0x1000a040): synth_1to1 / dct64 followed,
decwin from make_decode_tables (P11_INIT)."""
import os
import struct
import sys

import p11lib as L

OBJ, IN = 0x30000000, 0x31000000
FOLLOW = []
for s in ('?getbits@mpstr@@QAEII@Z', '?get1bit@mpstr@@QAEIXZ', '?get_gain@@YAMPAUgr_info_s@@H@Z',
          '?III_dequantize_sample@mpstr@@QAEHQAY0BC@MPAHPAUgr_info_s@@HH@Z',
          '?III_get_scale_factors_1@mpstr@@QAEHPAHPAUgr_info_s@@@Z',
          '?III_get_scale_factors_2@mpstr@@QAEHPAHPAUgr_info_s@@HH@Z',
          '?III_i_stereo@@YAXQAY1CA@BC@MPAHPAUgr_info_s@@HHH@Z'):
    FOLLOW += ['--follow', s]


def gri(p23=900, bv=120, sc=5, bt=0, mixed=0, ts=(7, 13, 24), r1=30, r2=90, preflag=0, sfs=0, c1=1,
        sbg=(0, 1, 2), gg=160, scfsi=-1, maxb=20):
    return struct.pack('<iIIIIII3I3IIIIIIIIII3Ii', scfsi, p23, bv, sc, 0, bt, mixed, *ts, 0, 0, 0, 0, maxb, r1, r2,
                       0, 0, preflag, sfs, c1, *sbg, gg)


def obj(stereo=2, lsf=0, mode=1, ext=2, sf=0, mdb=20, fill=500, grs=None):
    fr = struct.pack('<20i', stereo, 32, lsf, 0, 3, 0, 9, sf, 0, 0, mode, ext, 0, 0, 0, 417, 0, 0, 32, 0)
    grs = grs or [gri(), gri(bt=2, r1=18, r2=288, ts=(5, 15, 0)), gri(scfsi=3), gri(bt=2, mixed=1, r1=18, r2=288)]
    si = struct.pack('<II', mdb, 0) + b''.join(grs) + b'\0' * 8
    return ['--reg', 'ecx=0x%08x' % OBJ,
            '--mem', '%08x=%s' % (OBJ, struct.pack('<IIIII', 0, 0, IN, 60, 0x700).hex()),
            '--mem', '%08x=%s' % (OBJ + 0x20, fr.hex()),
            '--mem', '%08x=%s' % (OBJ + 0x2470, struct.pack('<ii', 0, 1).hex()),
            '--mem', '%08x=%s' % (OBJ + 0xb580, struct.pack('<iiIi', 0, 0x7f00, fill, 3).hex()),
            '--mem', '%08x=%s' % (OBJ + 0xb598, si.hex()),
            '--args', 'k:0x32000000,k:0x33000000', '--mem', '33000000=00000000']


os.environ['P11_INIT'] = '?init_layer3@@YAXXZ'
V = [obj()]
for stereo in (1, 2):
    for lsf in (0, 1):
        V.append(obj(stereo=stereo, lsf=lsf, mode=0 if stereo == 2 else 3))
for mode in (0, 1, 2):
    for ext in (0, 1, 2, 3):
        V.append(obj(mode=mode, ext=ext))
        V.append(obj(mode=mode, ext=ext, lsf=1))
for sf in (3, 8):
    V.append(obj(sf=sf, lsf=1))
V.append(obj(mdb=600, fill=500))
V.append(obj(mdb=0, fill=0))
V.append(obj(grs=[gri(bt=2, r1=18, r2=288), gri(bt=2, r1=18, r2=288), gri(bt=2, mixed=1, r1=18, r2=288),
                  gri(bt=2, mixed=1, r1=18, r2=288)], ext=3))
V.append(obj(grs=[gri(p23=0), gri(p23=0), gri(p23=4000, bv=288), gri(p23=4000, bv=288)], ext=3))
fails = 0
if sys.argv[1:2] != ['small']:
    fails += L.run_set('sound', L.P2_OUT + '/log/cov_l3.log', '?do_layer3@mpstr@@QAEHPAMPAH@Z', V,
                       common=FOLLOW + ['--deref', '2304', '--max-insns', '20000000'] + L.names(), cases=2)
del os.environ['P11_INIT']

# init_layer2: no inputs; what it writes (muls, the group tables, itable)
fails += L.run_set('sound', L.P2_OUT + '/log/cov_il2.log', '?init_layer2@@YAXXZ', [[]],
                   common=['--max-insns', '20000000'] + L.names(), cases=1)

# synth_1to1_mono: band values generated floats, the decoder's synthesis buffers and synth_bo 0..15
os.environ['P11_INIT'] = '?make_decode_tables@@YAXJ@Z|32767'
V = []
for bo in (0, 1, 7, 15):
    V.append(['--mem', '%08x=%s' % (OBJ + 0x357c, struct.pack('<i', bo).hex()),
              '--args', 'k:0x%08x,p,k:0x32000000,k:0x33000000' % OBJ,
              '--mem', '33000000=%s' % struct.pack('<i', 64 * bo).hex()])
fails += L.run_set('sound', L.P2_OUT + '/log/cov_mono.log', '?synth_1to1_mono@@YAXPAUmpstr@@PAM1PAH@Z', V,
                   common=['--follow', '?synth_1to1@@YAHPAUmpstr@@PAMH1PAH@Z', '--follow', '?dct64@@YAXPAM00@Z',
                           '--follow', '?dct64_1@@YAXPAM0000@Z', '--follow', '?synth_window@@YAXPAM00H@Z',
                           '--fill', 'floats'] + L.names(), cases=3)
sys.exit(1 if fails else 0)
