r"""c_file.py [NAME]: eosB fork C coverage runs added to P11's SoundFile.cpp evidence (EOS1_eosB.md, audit 4), built on
P11's harness pieces as c_sound.py.  COggFile::Open: P11's cache entries never matched because _strcmpi (which
MemoryFileCache::Find calls) was a generated stub; here it is real code, so the cached / own / shared branches
run.  Edges to $P11_OUT/log/cov_eosC_file.log.  Exit 1 if any run fails."""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'p11'))
os.environ.pop('P11_RECORD', None)
import p11game as G  # noqa: E402
import p11lib as L  # noqa: E402

only = sys.argv[1] if len(sys.argv) > 1 else ''
sys.argv[1:] = []
fails = 0
I = lambda off, *v: (off, 'i', list(v))


def our(sym):
    mp = open(L.DLLS['sound'][:-4] + '.map', encoding='latin1').read()
    return int(re.search(r'\s%s\s+([0-9a-f]{8})' % re.escape(sym), mp).group(1), 16)


def run(func, **k):
    global fails
    if only and only not in func:
        return
    fails += G.fuzz('cov_eosC_file.log', func, **k)


STRICMP = '8b4c2404' + '8b542408' + '8a01' + '8a22' + '0c20' + '80cc20' + '38e0' + '750c' + '803900' + '7404' + '41' + \
    '42' + 'ebea' + '33c0' + 'c3' + 'b801000000' + 'c3'
CMP = ['--code', 'imp:msvcr71.dll!_strcmpi=' + STRICMP, '--code', 'imp:msvcr71.dll!_stricmp=' + STRICMP]
VF = {'_ov_clear': 0x1000e910, '_ov_open_callbacks': 0x1000ea10, '_ov_pcm_total': 0x1000f5b0,
      '_ov_raw_seek': 0x1000f620, '_ov_info': 0x1000fc40, '_ov_read': 0x1000fc80}
VFN = []
for n, a in VF.items():
    VFN += ['--name', '%s=%08x,%08x' % (n, a, our(n))]
FC = '?g_FileCache@@3VMemoryFileCache@@A'
FCN = ['--name', 'G_FC=10027058,%08x' % our(FC), '--name', 'F_OggRead=10006320,%08x' % our('?OggRead@@YAIPAXII0@Z')]
FOLLOW_FC = ['--follow', '?Find@MemoryFileCache@@QAEHPAD@Z', '--follow',
             '?Get@MemoryFileCache@@UAEPAUMemoryFile@@PAD@Z', '--follow', '?Load@MemoryFileCache@@UAE_NPAD_N1@Z']


def cache(nfiles, own, size=300):
    # as P11's file_cases.cache: m_nFiles, m_files[0] = {data, size, pos, "a.ogg", own}, m_files[1] "zz.ogg"
    return ['--set', 'G_FC+4=%d:4' % nfiles, '--set', 'G_FC+8=%d:4' % 0x24c00000, '--set', 'G_FC+12=%d:4' % size,
            '--set', 'G_FC+20=%d:4' % struct.unpack('<I', b'a.og')[0], '--set', 'G_FC+24=%d:2' % ord('g'),
            '--set', 'G_FC+0x114=%d:1' % own,
            '--set', 'G_FC+0x118=%d:4' % 0x24d00000, '--set', 'G_FC+0x128=%d:4' % struct.unpack('<I', b'zz.o')[0],
            '--set', 'G_FC+0x12c=%d:2' % struct.unpack('<H', b'gg')[0]]


run('?Open@COggFile@@UAE_NPAD@Z', members=[I(0x2fc, 0, 0x2000)], args=['k:0x24300000', 'k:0x24300100',
                                                                     'k:0x24300200'],
    common=['--mem', '24300000=%s' % b'a.ogg\0'.ljust(0x100, b'\0').hex(), '--mem', '24300100=%s' % b'b.ogg\0'.hex(),
            '--mem', '24300200=%s' % b'ZZ.OGG\0'.hex(),
            '--mem', '24600000=%s' % struct.pack('<iiI', 1, 2, 22050).hex()] + VFN + FCN + FOLLOW_FC + CMP,
    extra_choice=[[cache(n, o) for n in (1, 2, 2) for o in (0, 1)],
                  [['--ret-of', '_ov_open_callbacks=%d' % v] for v in (0, -1)],
                  [['--ret-of', '_ov_info=%d' % v] for v in (0x24600000, 0x24600000, 0)],
                  [['--ret-of', 'imp:msvcr71.dll!fopen=%d' % v] for v in (0, 0x24400000)],
                  [['--ret-of', 'imp:msvcr71.dll!fread=%d' % v] for v in (0, 300)],
                  [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, 0x24e00000)]], n=60)
sys.exit(1 if fails else 0)
