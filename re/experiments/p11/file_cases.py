"""file_cases.py: Sound.act SoundFile.cpp DIFF functions: InitWaveFormat, CWaveFile::Read, CMp3File::Read / Open,
COggFile::Open, MemoryFileCache::Load, the vorbisfile callbacks OggRead (0x10006320: the report binds the
annotation to ??1CMp3File; paired here with our OggRead) and OggSeek.  Hand-made readers and memory files,
flags / sizes / positions varied, the CRT / wave / vorbisfile results forced both ways (--ret-of).  Both x87
modes.  P11_ONLY=NAME as in game_cases.py."""
import os
import re
import struct
import sys

import p11game as G
import p11lib as L

only = os.environ.get('P11_ONLY', '')
fails = 0
MD = 0x24000000           # a MemoryData / MemoryFile
BUF = 0x24100000


def our(sym):
    mp = open(L.DLLS['sound'][:-4] + '.map', encoding='latin1').read()
    return int(re.search(r'\s%s\s+([0-9a-f]{8})' % re.escape(sym), mp).group(1), 16)


def run(func, **k):
    global fails
    if only and only not in func:
        return
    fails += G.fuzz('cov_file.log', func, **k)


I = lambda off, *v: (off, 'i', list(v))
run('?InitWaveFormat@@YAXPAUtWAVEFORMATEX@@GKG@Z', members=[],
    args=['k:0x%08x,k:%d,k:%d,k:%d' % (MD, c, r, b) for c in (1, 2, 0x10002) for r in (22050, 44100)
          for b in (8, 16, 0x10010)], n=12)
# OggRead / OggSeek on a MemoryData {data, size, pos}
ogr = '10006320=%08x#?OggRead@@YAIPAXII0@Z' % our('?OggRead@@YAIPAXII0@Z')
V = []
for data in (0, BUF):
    for size, pos in ((100, 0), (100, 60), (100, 100), (100, 130), (0, 0)):
        V.append('%08x=%s' % (MD, struct.pack('<Iii', data, size, pos).hex()))
run(ogr, members=[], args=['k:%s,k:%d,k:%d,k:0x%08x' % (p, s, n, MD) for p in ('0x24200000', '0')
                           for s in (1, 4, 7) for n in (0, 10, 1000)],
    extra_choice=[[['--mem', m] for m in V]], n=40)
run('?OggSeek@@YAHPAX_JH@Z', members=[],
    args=['k:%s,k:%d,k:%d,k:%d' % (d, o & 0xffffffff, (o >> 32) & 0xffffffff, w) for d in ('0x%08x' % MD, '0')
          for o in (0, 50, -20, 200) for w in (0, 1, 2, 5)],
    extra_choice=[[['--mem', m] for m in V]], n=40)
# CWaveFile::Read: this = a CWaveFile (m_bOpen at +0x1c)
run('?Read@CWaveFile@@UAEHPAXI@Z', members=[(0x1c, 'b', [0, 1])],
    args=['k:0,k:100', 'k:0x%08x,k:100' % BUF, 'k:0x%08x,k:0' % BUF],
    extra_choice=[[['--ret-of', '_WaveReadFile=%d' % v] for v in (0, 1)]], n=24)
# the vorbisfile entry points the game code calls (unnamed in the original: no report covers the library)
VF = {'_ov_clear': 0x1000e910, '_ov_open_callbacks': 0x1000ea10, '_ov_pcm_total': 0x1000f5b0,
      '_ov_raw_seek': 0x1000f620, '_ov_info': 0x1000fc40, '_ov_read': 0x1000fc80}
VFN = []
for n, a in VF.items():
    VFN += ['--name', '%s=%08x,%08x' % (n, a, our(n))]
FC = '?g_FileCache@@3VMemoryFileCache@@A'
FCN = ['--name', 'G_FC=10027058,%08x' % our(FC), '--name', 'F_OggRead=10006320,%08x' % our('?OggRead@@YAIPAXII0@Z')]
# CMp3File::Read: this = a CMp3File with 1..4 ring buffers
MP = [(0x1c, 'b', [0, 1]), I(0x13780, 0, BUF), I(0x13784, BUF + 0x1000), I(0x13788, BUF + 0x2000),
      I(0x137a0, 0, 5, 100), I(0x137a4, 0, 7), I(0x137a8, 0, 300), (0x137b0, 'h', [0, 1]), (0x137b2, 'h', [0, 1, 2]),
      I(0x137b4, 1, 2, 3), I(0x13808, 0, 1000), I(0x1380c, 0, 1), I(0x24, 0, 5, 1000), I(0x0c, 176400, 8000)]
run('?Read@CMp3File@@UAEHPAXI@Z', members=MP, args=['k:0,k:10', 'k:0x24200000,k:20', 'k:0x24200000,k:400',
                                                    'k:0x24200000,k:0'], n=40)
# MemoryFileCache::Load(file, load, own): this = a cache with 0 / 3 / 64 files
run('?Load@MemoryFileCache@@UAE_NPAD_N1@Z', members=[I(4, 0, 3, 64)],
    args=['k:0x24300000,k:%d,k:%d' % (l, o) for l in (0, 1) for o in (0, 1)],
    common=['--mem', '24300000=%s' % b'a.ogg\0'.hex()],
    extra_choice=[[['--ret-of', '?Find@MemoryFileCache@@QAEHPAD@Z=%d' % v] for v in (-1, 0, 2)],
                  [['--ret-of', 'imp:msvcr71.dll!fopen=%d' % v] for v in (0, 0x24400000)],
                  [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, 0x24500000)],
                  [['--ret-of', 'imp:msvcr71.dll!fread=%d' % v] for v in (0, 0x1234)],
                  [['--ret-of', 'imp:msvcr71.dll!ftell=%d' % v] for v in (0, 0x1234)]], n=48)
# COggFile::Open(file): the cache entry (none / own / shared), ov_open_callbacks / ov_info results
FOLLOW_FC = ['--follow', '?Find@MemoryFileCache@@QAEHPAD@Z', '--follow',
             '?Get@MemoryFileCache@@UAEPAUMemoryFile@@PAD@Z', '--follow', '?Load@MemoryFileCache@@UAE_NPAD_N1@Z']


def cache(nfiles, own, size=300):
    # g_FileCache: m_nFiles, m_files[0] = {data, size, pos, "a.ogg", own}, m_files[1] = {.., "zz.ogg", ..}
    s = ['--set', 'G_FC+4=%d:4' % nfiles, '--set', 'G_FC+8=%d:4' % 0x24c00000, '--set', 'G_FC+12=%d:4' % size,
         '--set', 'G_FC+20=%d:4' % struct.unpack('<I', b'a.og')[0], '--set', 'G_FC+24=%d:2' % ord('g'),
         '--set', 'G_FC+0x114=%d:1' % own,
         '--set', 'G_FC+0x118=%d:4' % 0x24d00000, '--set', 'G_FC+0x128=%d:4' % struct.unpack('<I', b'zz.o')[0],
         '--set', 'G_FC+0x12c=%d:2' % struct.unpack('<H', b'gg')[0]]
    return s


run('?Open@COggFile@@UAE_NPAD@Z', members=[I(0x2fc, 0, 0x2000)], args=['k:0x24300000', 'k:0x24300100'],
    common=['--mem', '24300000=%s' % b'a.ogg\0'.ljust(0x100, b'\0').hex(), '--mem', '24300100=%s' % b'b.ogg\0'.hex(),
            '--mem', '24600000=%s' % struct.pack('<iiI', 1, 2, 22050).hex()] + VFN + FCN + FOLLOW_FC,
    extra_choice=[[cache(n, o) for n in (0, 1, 2) for o in (0, 1)],
                  [['--ret-of', '_ov_open_callbacks=%d' % v] for v in (0, -1)],
                  [['--ret-of', '_ov_info=0x24600000']],
                  [['--ret-of', 'imp:msvcr71.dll!fopen=%d' % v] for v in (0, 0x24400000)]], n=40)
# (NextFrame is forced, so the frame header m_hdr (+0x137b8) is set here: channels, the rate index +0x137d4)
run('?Open@CMp3File@@UAE_NPAD@Z', members=[I(0x137b4, 1, 4), (0x1c, 'b', [0, 1]), I(0x137b8, 1, 2),
                                           I(0x137d4, *range(9))], args='k:0x24300000',
    common=['--mem', '24300000=%s' % b'a.mp3\0'.hex()] + G.obj(G.THIS, 'CSoundFile'),
    extra_choice=[[['--ret-of', '?Open@Mp3Stream@@QAEHPAD@Z=%d' % v] for v in (0, 1)],
                  [['--ret-of', '?NextFrame@Mp3Stream@@QAEHPAPAEPAH11H@Z=%d' % v] for v in (0, 1)]], n=24)
sys.exit(1 if fails else 0)
