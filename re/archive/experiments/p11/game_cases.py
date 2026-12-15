"""game_cases.py: the remaining Sound.act game DIFF functions (Mp3Stream, Playlist, SdPlaylist, SMicrophone,
SoundFile, SSource), each with `this` (p11game.THIS) given its class's hand-made vftable (the original's slot
pops), its flag / mode / state / count members varied (both values of every flag; the enum values), the other
bytes generated; objects the function calls through (tracks, readers, sounds) hand-made with their vftables.
Both x87 modes.  P11_ONLY=NAME runs the functions whose symbol contains NAME."""
import os
import struct
import sys

import p11game as G
import p11lib as L

for c in G.CLASS_VT:
    G.add_class(c)
only = os.environ.get('P11_ONLY', '')
fails = 0
NAMES = L.names()
SND = 0x23700000          # a SoundSourceCtl (track / sound)
SF = 0x23300000           # a CSoundFile reader
CLS = 0x23800000          # an sRuntimeClass (SoundSourceClass's vftable: 9 slots)
G.POPS['SoundSourceClass'] = G.class_pops(0x1001ef64, 9)
B = lambda off: (off, 'b', [0, 1])
I = lambda off, *v: (off, 'i', list(v))
F = lambda off, *v: (off, 'f', list(v))


def run(func, cls, **k):
    global fails
    if only and only not in func:
        return
    vptr = []
    if cls != 'none':
        va, vargs = G.vt(cls)
        vptr = vargs + ['--mem', '%08x=%s' % (G.THIS, struct.pack('<I', va).hex())]
    k['common'] = vptr + \
        G.obj(SND, 'SoundSourceCtl') + G.obj(SF, 'CSoundFile') + G.obj(CLS, 'SoundSourceClass') + \
        list(k.get('common', ())) + NAMES
    fails += G.fuzz('cov_game.log', func, **k)


# ---- Mp3Stream (no vftable)
G.POPS['none'] = []
run('?Fill@Mp3Stream@@QAEHXZ', 'none', members=[I(0x8008, 0, 0x100, 0x7ff0), I(0x800c, 0, 0x200, 0x8000),
                                                 I(4, 0, 0x24100000)], n=24)
run('?Sync@Mp3Stream@@QAEHPAI@Z', 'none', members=[I(0x8008, 0, 0x10, 0x7ffc), I(0x800c, 0, 0x20, 0x8000),
                                                   I(4, 0x24100000)],
    common=['--mem', '%08x=%s' % (G.THIS + 8, (b'\x00\x11\xff\xfb\x90\x64' * 40).hex())], args='k:0x24200000',
    n=24)

# ---- CPlaylist
PL = [I(0x340, 0, 1, 2), I(0x344, 0, 1), I(0x348, 0, 1, 2), I(0x34c, 0, 1), I(0x364, 0, 1, 3), I(0x36c, 0, 1),
      I(0x370, 0, 1, 2, 4, 0x82), I(0x378, 0, 1, 2), I(0x37c, 0, 1, 2), I(0x384, 0, 1), I(0x388, 0, 1),
      I(0x38c, 0, 1), I(0x390, 0, 1), I(0x394, 0, 1), I(0x3a0, 0, 1), F(0x358, 0.0, 1.0, 5.0),
      F(0x35c, 0.0, 0.5, 9.0), F(0x350, 0.0, 2.0), F(0x354, 0.0, 4.0)]
run('?IsLoaded@CPlaylist@@QAEHH@Z', 'CPlaylist', members=PL, args=['k:0', 'k:1', 'k:2'], n=30)
run('?Prepare@CPlaylist@@QAEXH@Z', 'CPlaylist', members=PL, args=['k:0', 'k:1', 'k:-1'], n=30)
run('?NextIndex@CPlaylist@@QAEHXZ', 'CPlaylist', members=PL, n=30)
run('?PlayNext@CPlaylist@@QAEXM@Z', 'CPlaylist', members=PL, args=['f:0:2', 'k:0'], n=30)
run('?Action@CPlaylist@@UAEXM@Z', 'CPlaylist', members=PL, args=['f:0:2', 'k:0'], n=40)
TRK = 0x24400000          # m_ppSounds: {SND, 0, -1}
run('?PrepareSound@CPlaylist@@QAEXHH@Z', 'CPlaylist',
    members=PL + [I(0x3b0, 4), I(0x374, 0, TRK), I(0x368, 0, CLS), I(0x360, 0x24500000)],
    common=['--mem', '%08x=%s' % (TRK, struct.pack('<III', SND, 0, 0xffffffff).hex()),
            '--mem', '%08x=%s' % (G.THIS + 0x40, b'track\0'.hex()),
            '--mem', '24500000=%s' % (b'a.ogg\0'.ljust(0x100, b'\0') * 3).hex()],
    args=['k:0,k:0', 'k:1,k:1', 'k:2,k:0'],
    extra_choice=[[['--ret-of', 'indirect:0x%08x=0x%08x' % (G.slot('SoundSourceClass', 5), v)] for v in (SND, 0)],
                  [['--set', '?pData@SoundDataLib@@2PAUSSourceData@@A=%d:4' % v] for v in (0, 0x24600000)],
                  [['--ret-of', '?FindData@SoundDataLib@@SAPAUSSourceData@@PBD@Z=%d' % v] for v in (0, 0x24600000)]],
    n=40)
run('?LoadDirectory@CPlaylist@@QAEHPAD@Z', 'CPlaylist', members=PL, args='k:0x24300000',
    common=['--mem', '24300000=%s' % b'music\0'.hex()], n=20)

# ---- SdPlaylist
SD = [I(0x16c, 0, 1, 2), F(0x170, 0.0, 1.0), I(0x178, 0, 1, 3), I(0x17c, 0, 1, 2), I(0x180, 0, 1, 2),
      (0x18c, 'b', [0, 1]), (0x18d, 'b', [0, 1]), (0x18e, 'b', [0, 1]), F(0x190, 0.0, 0.5, 3.0), (0x194, 'b', [0, 1]),
      F(0x40, 0.0, 100.0)]
run('?Action@SdPlaylist@@UAEXM@Z', 'SdPlaylist', members=SD, args=['f:0:2', 'k:0', 'k:0xbf800000'], n=40)

# ---- SMicrophone
MI = [(0x4c, 'b', [0, 1]), (0x4d, 'b', [0, 1]), (0x88, 'b', [0, 1])]
run('?Action@SMicrophone@@UAEXM@Z', 'SMicrophone', members=MI, args=['f:0:2', 'k:0', 'k:0xbf800000'], n=40)
run('?Message@SMicrophone@@UAEHHII@Z', 'SMicrophone', members=MI,
    args=['k:%d,p,p' % m for m in (0, 1, 2, 500, 1000, 1001, 7)], n=30)

# ---- SoundSourceCtl
SS = [(0x200, 'b', [0, 1]), (0x201, 'b', [0, 1]), (0x202, 'b', [0, 1]), (0x203, 'b', [0, 1]),
      F(0x204, 0.0, 1.0), F(0x208, 0.0, 50.0, 100.0), F(0x20c, 1.0, 0.5), F(0x210, 0.0, 1.0),
      F(0x214, 10.0), F(0x218, 100.0, 0.0), F(0x21c, 0.0, 0.2), I(0x26c, 0, 0x40000000, -1),
      (0x290, 'b', [0, 1]), (0x291, 'b', [0, 1]), (0x298, 'b', [0, 1]), (0x299, 'b', [0, 1]), (0x29a, 'b', [0, 1]),
      (0x2a0, 'b', [0, 1]), (0x2a1, 'b', [0, 1]), (0x2a2, 'b', [0, 1]), I(0x2b0, 0, 1), I(0x2b4, 0, 1, 2, 3, 4),
      F(0x2b8, 0.0, 0.5), (0x2d0, 'b', [0, 1]), F(0x2d4, 1.0, 0.01), F(0x2dc, 100.0, 0.0), F(0x2e0, 100.0, 50.0),
      F(0x2e4, 1.0, 0.5), (0x2ec, 'b', [0, 1]), I(0x2bc, 0)]
run('?Create@SoundSourceCtl@@UAEXPBD_N@Z', 'SoundSourceCtl', members=SS, args=['k:0x24300000,k:0',
                                                                                'k:0x24300000,k:1', 'k:0,k:1'],
    common=['--mem', '24300000=%s' % b'x.wav\0'.hex()], n=30)
run('?ApplyVolume@SoundSourceCtl@@QAEXXZ', 'SoundSourceCtl', members=SS, n=30)
run('?IsEnded@SoundSourceCtl@@UAE_NXZ', 'SoundSourceCtl', members=SS, n=30)
run('?Message@SoundSourceCtl@@UAEHHII@Z', 'SoundSourceCtl', members=SS,
    args=['k:%d,p,p' % m for m in (0, 1, 2, 3, 4, 5, 6, 7, 8, 100, 0x66fc3921)], n=40)
run('?Action@SoundSourceCtl@@UAEXM@Z', 'SoundSourceCtl', members=SS, args=['f:0:2', 'k:0', 'k:0xbf800000'], n=60)
run('??0SoundSourceCtl@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z', 'SoundSourceCtl', members=[],
    args=['p,p', 'k:0,k:0'], n=6)
HOLD = 0x23900000         # an sHolderList (5 slots: SSourceData's shape, slot 0 the deleting destructor)
EL = []
for i in range(3):        # the array elements (vector delete: count at this[-4], 0x2F0 bytes each)
    EL += [I(i * 0x2f0 + 0x2e8, 0, HOLD), I(i * 0x2f0 + 0x2bc, 0, 0x23a00000)]
run('10008e20=??_ESoundSourceCtl@@UAEPAXI@Z', 'SoundSourceCtl', members=[I(-4, 0, 1, 3)] + EL,
    common=G.obj(HOLD, 'SSourceData'), args=['k:%d' % f for f in (0, 1, 2, 3)], n=24)
# SoundDataLib::Serialize(file, load): fread succeeds 1 / 3 times then fails (a counter in generated memory)
CNT = 0x24f00000
def fread_code(k):
    c = b'\xa1' + struct.pack('<I', CNT) + b'\x40\xa3' + struct.pack('<I', CNT) + b'\x83\xf8' + bytes([k]) + \
        b'\x0f\x9e\xc0\x0f\xb6\xc0\xc3'
    return ['--code', 'imp:msvcr71.dll!fread=%s' % c.hex(), '--mem', '%08x=00000000' % CNT]


run('?Serialize@SoundDataLib@@SA_NPBD_N@Z', 'none', members=[],
    args=['k:0x24300000,k:1', 'k:0x24300000,k:0', 'k:0x24300100,k:1', 'k:0,k:0'],
    common=['--mem', '24300000=%s' % b'data\\sound\\lib.dat\0'.ljust(0x100, b'\0').hex(),
            '--mem', '24300100=%s' % b'lib.dat\0'.hex()],
    extra_choice=[[['--set', '?pData@SoundDataLib@@2PAUSSourceData@@A=0:4']],
                  [['--ret-of', 'imp:msvcr71.dll!fopen=%d' % v] for v in (0, 0x24400000)],
                  [fread_code(k) for k in (0, 1, 3)],
                  [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, 0x24500000)]], n=30)
sys.exit(1 if fails else 0)
