r"""c_ss.py: eosB fork C coverage runs added to P11's Sound.cpp evidence (EOS1_eosB.md, audit 4): the CSSource
constructor with strrchr / _stricmp as real code, so the file-type branches (".ogg" / ".mp3" / ".wav" / no
extension, upper case) are taken by name instead of by generated stub results.  Otherwise P11's run of
sound_cases.py (its globals, COM objects and forced results, copied here).  Edges to
$P11_OUT/log/cov_eosC_snd.log.  Exit 1 if any run fails."""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'p11'))
os.environ.pop('P11_RECORD', None)
sys.argv[1:] = []
import p11game as G  # noqa: E402
import p11lib as L  # noqa: E402

DSB, D3D, KS, SF, DS8, SRC = 0x23000000, 0x23100000, 0x23200000, 0x23300000, 0x23400000, 0x23500000
ORIG_GLOBALS = {'?g_pDS@@3PAUIDirectSound8@@A': 0x10032538, '?g_pListener@@3PAUCSListener@@A': 0x10032550,
                '?g_pEaxManager@@3PAUIEaxManager@@A': 0x10032554, '?g_SoundList@@3VSoundList@@A': 0x10032560,
                '?g_bSoundOK@@3_NA': 0x10032544, '?g_pPrimary@@3PAUIDirectSoundBuffer@@A': 0x1003253c}


def glob_names():
    mp = open(L.DLLS['sound'][:-4] + '.map', encoding='latin1').read()
    out = []
    for n, ova in ORIG_GLOBALS.items():
        m = re.search(r'\s%s\s+([0-9a-f]{8})' % re.escape(n), mp)
        out += ['--name', 'G_%08x=%08x,%s' % (ova, ova, m.group(1))]
    return out


def com_all():
    a = []
    a += G.obj(DSB, 'IDirectSoundBuffer')
    a += G.obj(D3D, 'IDirectSound3DBuffer')
    a += G.obj(KS, 'IKsPropertySet')
    a += G.obj(DS8, 'IDirectSound8')
    a += G.obj(SF, 'CSoundFile', [(0x12, G.enc('h', 16)), (0x18, G.enc('i', 0x40000))])
    return a


def glob(name, val, size=4):
    return ['--set', 'G_%08x=%d:%d' % (ORIG_GLOBALS[name], val, size)]


STRRCHR = '8b542404' + '8a4c2408' + '33c0' + '380a' + '7502' + '8bc2' + '803a00' + '7403' + '42' + 'ebf2' + 'c3'
STRICMP = '8b4c2404' + '8b542408' + '8a01' + '8a22' + '0c20' + '80cc20' + '38e0' + '750c' + '803900' + '7404' + '41' + \
    '42' + 'ebea' + '33c0' + 'c3' + 'b801000000' + 'c3'
CRT = ['--code', 'imp:msvcr71.dll!strrchr=' + STRRCHR, '--code', 'imp:msvcr71.dll!_stricmp=' + STRICMP,
       '--code', 'imp:msvcr71.dll!_strcmpi=' + STRICMP]
BUF = 0x24800000
FILES = ['k:0x%08x' % (0x24900000 + 0x100 * i) for i in range(6)]
NAMES_MEM = ['--mem', '24900000=%s' % (b''.join(s.ljust(0x100, b'\0') for s in (
    b'a.ogg', b'b.mp3', b'c.wav', b'noext', b'D.OGG', b'e.txt'))).hex()]
fails = G.fuzz('cov_eosC_snd.log', '??0CSSource@@QAE@_NPAD0HHH@Z', members=[],
               args=lambda r: 'k:%d,%s,k:%d,k:%d,k:%d,k:%d' % (r.choice((0, 1)), r.choice(FILES), r.choice((0, 1)),
                                                               r.choice((0, 1)), r.choice((0, 1)), r.choice((0, 1))),
               common=com_all() + glob_names() + L.names() + CRT + NAMES_MEM + [
                   '--mem', '%08x=%s' % (BUF, G.enc('i', 0)), '--follow', '??0COggFile@@QAE@XZ',
                   '--follow', '??0CWaveFile@@QAE@XZ', '--follow', '??0CMp3File@@QAE@H@Z'],
               extra_choice=[[glob('?g_bSoundOK@@3_NA', v, 1) for v in (0, 1, 1)],
                             [['--ret-of', '?FindLoaded@CSSource@@QAEPAUsHolderList@@XZ=%d' % v] for v in (0, 0x24a00000)],
                             [['--ret-of', '?Duplicate@CSSource@@QAE_NPAU1@@Z=%d' % v] for v in (0, 1)],
                             [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, BUF, BUF)],
                             [['--ret-of', '%s=%d' % (o, v)] for o in ('?Open@COggFile@@UAE_NPAD@Z',
                                                                       '?Open@CMp3File@@UAE_NPAD@Z',
                                                                       '?Open@CWaveFile@@UAE_NPAD@Z') for v in (0, 1)],
                             [['--ret-of', '?CreateBuffer@CSSource@@QAE_NPAU_DSBUFFERDESC@@PAUIDirectSoundBuffer@@@Z=%d'
                               % v] for v in (0, 1)]], n=80)
sys.exit(1 if fails else 0)
