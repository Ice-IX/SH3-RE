"""sound_cases.py: Sound.act Sound.cpp DIFF / STUB functions (CSSource, CSListener) with a hand-made CSSource at
p11game.THIS, hand-made COM objects with the dsound.h pops (IDirectSoundBuffer at DSB, IDirectSound3DBuffer at
D3D, IKsPropertySet at KS, IDirectSound8 in g_pDS), a CSoundFile reader at SF with the original's vftable pops,
flags / states / sizes varied per member, COM results forced to success / failure / DSERR_BUFFERLOST
(--ret-of on the stub slots).  Both x87 modes.  `sound_cases.py NAME`: only the functions whose symbol contains
NAME."""
import re
import struct
import sys

import p11game as G
import p11lib as L

DSB, D3D, KS, SF, DS8, SRC = 0x23000000, 0x23100000, 0x23200000, 0x23300000, 0x23400000, 0x23500000
ORIG_GLOBALS = {'?g_pDS@@3PAUIDirectSound8@@A': 0x10032538, '?g_pListener@@3PAUCSListener@@A': 0x10032550,
                '?g_pEaxManager@@3PAUIEaxManager@@A': 0x10032554, '?g_SoundList@@3VSoundList@@A': 0x10032560}


def glob_names():
    mp = open(L.DLLS['sound'][:-4] + '.map', encoding='latin1').read()
    out = []
    for n, ova in ORIG_GLOBALS.items():
        m = re.search(r'\s%s\s+([0-9a-f]{8})' % re.escape(n), mp)
        out += ['--name', 'G_%08x=%08x,%s' % (ova, ova, m.group(1))]
    # the EAX 2.0 listener property-set GUID (Sound.cpp's constant; the original's sits in the merged pool at
    # 0x100248a8, unnamed): ours found by its 16 bytes
    import pefile
    pe = pefile.PE(L.DLLS['sound'])
    mem, base = pe.get_memory_mapped_image(), pe.OPTIONAL_HEADER.ImageBase
    k = mem.find(bytes.fromhex('a8a6060324b2d21199e50000e8d8c722'))
    out += ['--name', 'GUID_EAXListener=100248a8,%08x' % (base + k)]
    return out


def com_all():
    a = []
    a += G.obj(DSB, 'IDirectSoundBuffer')
    a += G.obj(D3D, 'IDirectSound3DBuffer')
    a += G.obj(KS, 'IKsPropertySet')
    a += G.obj(DS8, 'IDirectSound8')
    a += G.obj(SF, 'CSoundFile', [(0x12, G.enc('h', 16)), (0x18, G.enc('i', 0x40000))])
    return a


def hr(kind, k, vals=(0, 0x80004005, 0x88780096)):
    """choices forcing slot k of a COM kind to each HRESULT"""
    return [['--ret-of', 'indirect:0x%08x=0x%08x' % (G.slot(kind, k), v)] for v in vals]


def outcode(kind, k, argno, obj, hres=0):
    """--code for slot k of kind: a stdcall method that stores obj into its out parameter argno (1-based after
    `this`) and returns hres (COM methods returning an interface pointer; the plain stubs write nothing)."""
    pop = G.POPS[kind][k]
    code = bytes.fromhex('8b4424%02x' % (4 + 4 * argno)) + b'\xc7\x00' + struct.pack('<I', obj)
    code += (b'\x33\xc0' if hres == 0 else b'\xb8' + struct.pack('<I', hres)) + b'\xc2' + struct.pack('<H', pop)
    return ['--code', 'indirect:0x%08x=%s' % (G.slot(kind, k), code.hex())]


def glob(name, val, size=4):
    return ['--set', 'G_%08x=%d:%d' % (ORIG_GLOBALS[name], val, size)]


SLDIS = [['--set', 'G_10032560+72=%d:4' % v] for v in (0, 1)]      # g_SoundList.m_bDisabled
EAX = 0x23600000
G.POPS['IEaxManager'] = [12, 4, 4] + [4] * 8 + [12, 12]
import os
only = os.environ.get('P11_ONLY', '')      # P11_ONLY=NAME: only the functions whose symbol contains NAME
fails = 0


def run(func, **k):
    global fails
    if only and only not in func:
        return
    k.setdefault('common', [])
    k['common'] = com_all() + glob_names() + L.names() + k['common']
    fails += G.fuzz('cov_snd.log', func, **k)


B = lambda off: (off, 'b', [0, 1])
P = lambda off, *objs: (off, 'i', [0] + list(objs))

run('?IsPlaying@CSSource@@QAE_NXZ', members=[B(0), P(8, DSB)], n=12)
run('?Rewind@CSSource@@QAEX_NH@Z',
    members=[(0x178, 'i', [0, 1]), (0x150, 'b', [0, 1]), B(0), (0x2c, 'i', [0, 1, 2, 3]), P(8, DSB),
             (0x14, 'i', [0, 0x8000, 0x10000]), (0x18, 'i', [0, 0x8000]), (0x1c, 'i', [0, 0x8000]),
             (0x10, 'i', [0x10000, 0x20000]), (0x30, 'i', [0, 0x123400]), (0x28, 'b', [0, 1]),
             (0x44, 'i', [SF])],
    args=['k:%d,k:%d' % (a, r) for a in (0, 1) for r in (0, 1)],
    extra_choice=[hr('IDirectSoundBuffer', 11), [['--ret-of', 'indirect:0x%08x=%d' % (G.slot('CSoundFile', 5), v)]
                                                  for v in (0, 0x100, 0x7fffffff)]], n=60)
run('?CreateBuffer@CSSource@@QAE_NPAU_DSBUFFERDESC@@PAUIDirectSoundBuffer@@@Z',
    members=[(1, 'b', [0, 1]), (0xc, 'i', [0, KS])],
    args=['k:0x24000000,k:0', 'k:0,k:0x%08x' % SRC],
    common=glob('?g_pDS@@3PAUIDirectSound8@@A', DS8),
    extra_choice=[[outcode('IDirectSound8', 3, 2, DSB, h) for h in (0, 0x80004005)],
                  [outcode('IDirectSound8', 5, 2, DSB, h) for h in (0, 0x80004005)],
                  [outcode('IDirectSoundBuffer', 0, 2, DSB, h) for h in (0, 0x80004002)],
                  hr('IDirectSoundBuffer', 5, (0, 0x80004005, 3, 7))], n=40)
run('?Duplicate@CSSource@@QAE_NPAU1@@Z',
    members=[(1, 'b', [0, 1])],
    args='k:0x%08x' % SRC,
    common=glob('?g_pDS@@3PAUIDirectSound8@@A', DS8) + ['--mem', '%08x=%s' % (SRC + 8, G.enc('i', DSB))],
    extra_choice=[[['--mem', '%08x=%s' % (SRC + 0x150, G.enc('b', v))] for v in (0, 1)],
                  [outcode('IDirectSound8', 5, 2, DSB, h) for h in (0, 0x80004005)],
                  [outcode('IDirectSoundBuffer', 0, 2, DSB, h) for h in (0, 0x80004002)]], n=24)
run('?GetPlayPos@CSSource@@QAEMXZ',
    members=[B(0), P(8, DSB), (0x150, 'b', [0, 1]), (0x154, 'i', [0, 1]), (0x24, 'i', [1, 44100 * 4, 0xfffffff0]),
             (0x34, 'i', [0, 12345, -5]), (0x10, 'i', [0x10000]), (0x44, 'i', [SF])],
    extra_choice=[hr('IDirectSoundBuffer', 4, (0, 0x80004005)), hr('IDirectSoundBuffer', 9, (0, 0x80004005))],
    n=40)
run('?Restart@CSSource@@QAEX_N@Z',
    members=[B(0), P(8, DSB), (0x150, 'b', [0, 1]), (0x29, 'b', [0, 1]), (0x178, 'i', [0, 1]), (0x2c, 'i', [3]),
             (0x40, 'i', [0, 0x24000000])],
    args=['k:0', 'k:1'], extra_choice=[SLDIS], n=40)
run('?SetEnvironment@CSListener@@QAEHI@Z',
    members=[(4, 'i', [0, KS])], args='k:0x24100000',
    common=G.obj(EAX, 'IEaxManager'),
    extra_choice=[[glob('?g_pEaxManager@@3PAUIEaxManager@@A', 0), glob('?g_pEaxManager@@3PAUIEaxManager@@A', EAX)],
                  hr('IEaxManager', 11, (0, 1)), hr('IEaxManager', 12, (0, 1)),
                  hr('IKsPropertySet', 4, (0, 0x80004005))], n=24)
ORIG_GLOBALS.update({'?g_bSoundOK@@3_NA': 0x10032544, '?g_pPrimary@@3PAUIDirectSoundBuffer@@A': 0x1003253c})
BUF = 0x24800000
FILES = ['k:0x%08x' % (0x24900000 + 0x100 * i) for i in range(4)] + ['k:0']
NAMES_MEM = ['--mem', '24900000=%s' % (b''.join(s.ljust(0x100, b'\0') for s in (b'a.ogg', b'b.mp3', b'c.wav',
                                                                                    b'noext'))).hex()]
run('??0CSSource@@QAE@_NPAD0HHH@Z', members=[],
    args=lambda r: 'k:%d,%s,k:%d,k:%d,k:%d,k:%d' % (r.choice((0, 1)), r.choice(FILES), r.choice((0, 1)),
                                                    r.choice((0, 1)), r.choice((0, 1)), r.choice((0, 1))),
    # the readers' constructors run for real (MATCH): they store the vptr the later virtual calls go through
    common=NAMES_MEM + ['--mem', '%08x=%s' % (BUF, G.enc('i', 0)), '--follow', '??0COggFile@@QAE@XZ',
                        '--follow', '??0CWaveFile@@QAE@XZ', '--follow', '??0CMp3File@@QAE@H@Z'],
    extra_choice=[[glob('?g_bSoundOK@@3_NA', v, 1) for v in (0, 1)],
                  [['--ret-of', '?FindLoaded@CSSource@@QAEPAUsHolderList@@XZ=%d' % v] for v in (0, 0x24a00000)],
                  [['--ret-of', '?Duplicate@CSSource@@QAE_NPAU1@@Z=%d' % v] for v in (0, 1)],
                  [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, BUF)],
                  [['--ret-of', '%s=%d' % (o, v)] for o in ('?Open@COggFile@@UAE_NPAD@Z', '?Open@CMp3File@@UAE_NPAD@Z',
                                                             '?Open@CWaveFile@@UAE_NPAD@Z') for v in (0, 1)],
                  [['--ret-of', '?CreateBuffer@CSSource@@QAE_NPAU_DSBUFFERDESC@@PAUIDirectSoundBuffer@@@Z=%d' % v]
                   for v in (0, 1)]], n=60)
run('??0CSListener@@QAE@XZ', members=[], common=glob('?g_pPrimary@@3PAUIDirectSoundBuffer@@A', DSB),
    extra_choice=[[['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, BUF)],
                  [outcode('IDirectSoundBuffer', 0, 2, D3D, h) for h in (0, 0x80004002)]], n=12)
run('?DestroyListener@@YAXXZ', members=[],
    extra_choice=[[glob('?g_pListener@@3PAUCSListener@@A', v) for v in (0, 0x24b00000)]], n=6)
sys.exit(1 if fails else 0)
