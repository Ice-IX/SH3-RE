r"""c_sound.py [NAME]: eosB fork C coverage runs added to P11's Sound.act evidence (EOS1_eosB.md, audit 4).  Built on
P11's harness pieces (re/experiments/p11: p11game.fuzz / p11lib.run_set through p11's cov.sh = p11emu.py with the
kbool-format edge recorder), both x87 precisions each.  Edges go to $P11_OUT/log/cov_eosC_*.log (P11_OUT /
P11_DLL: our Sound.act, deps next to it).  P11_RECORD must stay unset (nothing is recorded).  NAME: only the
functions whose symbol contains it.  Exit 1 if any run fails."""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P11 = os.path.join(HERE, '..', 'p11')
sys.path.insert(0, P11)
os.environ.pop('P11_RECORD', None)
import p11game as G  # noqa: E402
import p11lib as L  # noqa: E402

for c in G.CLASS_VT:
    G.add_class(c)
only = sys.argv[1] if len(sys.argv) > 1 else ''
sys.argv[1:] = []                       # (run_set appends sys.argv[2:] to every command)
fails = 0
NAMES = L.names()
SND = 0x23700000
SF = 0x23300000
CLS = 0x23800000
G.POPS['SoundSourceClass'] = G.class_pops(0x1001ef64, 9)
G.POPS['none'] = []
I = lambda off, *v: (off, 'i', list(v))
F = lambda off, *v: (off, 'f', list(v))
Bt = lambda off: (off, 'b', [0, 1])


def mapped(name):
    for line in open(os.path.splitext(L.DLLS['sound'])[0] + '.map', encoding='latin1'):
        w = line.split()
        if len(w) >= 3 and w[1] == name:
            return w[2]
    raise KeyError(name)


def nm(name, orig):
    return ['--name', '%s=%s,%s' % (name, orig, mapped(name))]


def run(func, cls, log='cov_eosC_game.log', **k):
    global fails
    if only and only not in func:
        return
    vptr = []
    if cls != 'none':
        va, vargs = G.vt(cls)
        vptr = vargs + ['--mem', '%08x=%s' % (G.THIS, struct.pack('<I', va).hex())]
    k['common'] = vptr + G.obj(SND, 'SoundSourceCtl') + G.obj(SF, 'CSoundFile') + G.obj(CLS, 'SoundSourceClass') + \
        list(k.get('common', ())) + NAMES
    fails += G.fuzz(log, func, **k)


# ---------------------------------------------------------------- SoundSourceCtl::Action (0x100084d0)
# P11's runs had m_pSound (+0x2bc) always NULL and m_n2A4 / target never set: only the creation branch ran.
# Here: a hand-made CSSource (valid flag +0, streamed +0x150), g_bSoundOK both ways, a target with a controller
# list (the counting loop; IsKindOf slot 2 both ways), SMicrophone::list NULL or one holder with a microphone,
# every state / flag member both ways, IsPlaying both ways.
CSS = 0x23a00000
TGT = 0x23b00000
HL = 0x23c00000            # sHolderList node: +8 obj?, +4 next (generated otherwise)
MIC = 0x23d00000
OK = nm('?g_bSoundOK@@3_NA', '10032544')
LST = nm('?list@SMicrophone@@2PAUsAutoList@@A', '1003251c')
PRI = nm('?primary@SMicrophone@@2PAV1@A', '10032518')
SSA = [(0x2ec, 'b', [0, 1, 1]), I(0x2a4, -1, 0, 2), I(0x2bc, 0, CSS, CSS, CSS), I(0x2c, 0, TGT, TGT),
       (0x290, 'b', [0, 1]), (0x298, 'b', [0, 1]), (0x241, 'b', [0, 1]), (0x242, 'b', [0, 1]), (0x243, 'b', [0, 1]),
       I(0x2b4, 0, 1, 2, 3, 4), F(0x2b8, 0.0, 0.5), F(0x250, 0.0, 1.0), F(0x25c, 0.0, 0.2), I(0x29c, 0, 3),
       I(0x2d8, 0, 1, 3), (0x2d0, 'b', [0, 1]), F(0x2d4, 1.0, 0.01), F(0x24c, 100.0, 0.0), F(0x248, 1.0, 10.0),
       I(0x23c, 0, 1, 0x10000001), I(0x244, 0, 1, 2)]
SSA += [(CSS - G.THIS + 0, 'b', [1, 1, 0]), (CSS - G.THIS + 0x150, 'b', [0, 1])]
SSA += [I(TGT - G.THIS + 0x24, 0, SND)]
# controllers: SND -> NULL.  (A list that contains `this` itself: the original's loop STOPS at this
# (`cmp esi, ebp; je` to the store), ours skipped it and went on: a real difference, reported by fork C; the
# runs with `this` in the list are in c_sound_self below, to be re-run after the fix.)
TGTM = ['--mem', '%08x=%s' % (SND + 4, struct.pack('<I', 0).hex())]
if os.environ.get('EOSC_SELF') == '1':
    SSA[-1] = I(TGT - G.THIS + 0x24, SND, G.THIS)
    TGTM = ['--mem', '%08x=%s' % (SND + 4, struct.pack('<I', G.THIS).hex()),
            '--mem', '%08x=%s' % (G.THIS + 4, struct.pack('<I', SND + 0x100).hex()),
            '--mem', '%08x=%s' % (SND + 0x100, struct.pack('<I', G.vt('SoundSourceCtl')[0]).hex()),
            '--mem', '%08x=%s' % (SND + 0x104, struct.pack('<I', 0).hex())]
MICS = [['--set', '?list@SMicrophone@@2PAUsAutoList@@A=0:4'],
        ['--set', '?list@SMicrophone@@2PAUsAutoList@@A=0x%08x:4' % HL, '--mem', '%08x=%s' % (HL + 4, '00000000')]]
run('?Action@SoundSourceCtl@@UAEXM@Z', 'SoundSourceCtl', members=SSA, args=['f:0.01:2', 'k:0', 'k:0xbf800000',
                                                                            'f:0.01:0.1'],
    common=OK + LST + PRI + TGTM, n=120, cases=2,
    extra_choice=[[['--set', '?g_bSoundOK@@3_NA=%d:1' % v] for v in (1, 1, 0)], MICS,
                  [['--ret-of', '?IsPlaying@CSSource@@QAE_NXZ=%d' % v] for v in (0, 1)],
                  [['--ret-of', 'indirect:0x%08x=%d' % (G.slot('SoundSourceCtl', 2), v)] for v in (0, 1)]])

# second set: two microphones in SMicrophone::list (holder +0xc obj, +4 next; mic +0x40 pos, +0x4c enabled,
# +0x4d secondary, +0x2c target), SMicrophone::primary with / without a target, SoundDataLib::pData and FindData
# both ways (the library copy before Create), Create (vftable slot 14) as code that sets m_pSound.
HL2, MIC2, PMIC = 0x23c10000, 0x23d10000, 0x23d20000
SSA2 = list(SSA) + [I(HL - G.THIS + 0xc, MIC), I(HL - G.THIS + 4, 0, HL2), I(HL2 - G.THIS + 0xc, MIC2),
                    I(HL2 - G.THIS + 4, 0), (MIC - G.THIS + 0x4c, 'b', [0, 1, 1]), (MIC - G.THIS + 0x4d, 'b', [0, 1]),
                    I(MIC - G.THIS + 0x2c, 0, TGT), (MIC2 - G.THIS + 0x4c, 'b', [0, 1, 1]),
                    (MIC2 - G.THIS + 0x4d, 'b', [0, 1]), I(MIC2 - G.THIS + 0x2c, 0, TGT), I(PMIC - G.THIS + 0x2c, 0, TGT),
                    F(MIC - G.THIS + 0x40, 0.0, 5.0, 1000.0), F(MIC2 - G.THIS + 0x40, 0.0, 3.0, 2000.0),
                    F(0x258, 10.0, 1000.0, 0.0)]
CREATE = 'c781bc020000' + struct.pack('<I', CSS).hex() + 'c20800'
run('?Action@SoundSourceCtl@@UAEXM@Z', 'SoundSourceCtl', log='cov_eosC_game2.log', members=SSA2,
    args=['f:0.01:2', 'k:0xbf800000', 'f:0.01:0.1'], common=OK + LST + PRI + TGTM + [
        '--set', '?list@SMicrophone@@2PAUsAutoList@@A=0x%08x:4' % HL,
        '--set', '?primary@SMicrophone@@2PAV1@A=0x%08x:4' % PMIC,
        '--code', 'indirect:0x%08x=%s' % (G.slot('SoundSourceCtl', 14), CREATE)] +
    nm('?pData@SoundDataLib@@2PAUSSourceData@@A', '10032eec'), n=120, cases=2,
    extra_choice=[[['--set', '?g_bSoundOK@@3_NA=%d:1' % v] for v in (1, 1, 0)],
                  [['--set', '?pData@SoundDataLib@@2PAUSSourceData@@A=%d:4' % v] for v in (0, 0x24600000)],
                  [['--ret-of', '?FindData@SoundDataLib@@SAPAUSSourceData@@PBD@Z=%d' % v] for v in (0, 0x24600000)],
                  [['--ret-of', '?IsPlaying@CSSource@@QAE_NXZ=%d' % v] for v in (0, 1)],
                  [['--ret-of', 'indirect:0x%08x=%d' % (G.slot('SoundSourceCtl', 2), v)] for v in (0, 1)]])

# ---------------------------------------------------------------- ApplyVolume / Create: the volume product
# P11's members were 100 / 0 / 1 / 0.5 and GetCatVolume a stub without an x87 result: every product was exact or
# NaN alike.  Here GetCatVolume (SoundMgr vftable slot 14, run through the static ?mgr@SoundMgr object) is code
# returning a float, and the three member factors (+0x2dc, +0x248, +0x2e4) take values whose products round.
CATV = 0x24b00000
GCV = ['--code', '?GetCatVolume@SoundMgr@@UAEMH@Z=d905%sc20400' % struct.pack('<I', CATV).hex()]
VOLM = [I(0x2bc, CSS), F(0x2dc, 0.7777777, 1.2345678, 0.1, 100.0), F(0x248, 0.3333333, 0.9, 1.0),
        F(0x2e4, 0.6666667, 0.123456, 1.0), I(0x264, 0, 1, 2)]
run('?ApplyVolume@SoundSourceCtl@@QAEXXZ', 'SoundSourceCtl', log='cov_eosC_vol.log', members=VOLM, n=24,
    common=GCV, extra_choice=[[['--mem', '%08x=%s' % (CATV, struct.pack('<f', v).hex())] for v in
                               (0.7771, 0.3, 1.0, 0.123)]])

# ---------------------------------------------------------------- one-jcc records: the other direction
# ApplyVolume / IsEnded with m_pSound NULL and set; the SoundSourceCtl ctor with EngAlloc failing / succeeding;
# Mp3Stream::Fill with fread returning 0 / a count.
run('?ApplyVolume@SoundSourceCtl@@QAEXXZ', 'SoundSourceCtl', log='cov_eosC_small.log',
    members=[I(0x2bc, 0, CSS), F(0x2dc, 0.7777777, 1.0), F(0x248, 0.5), F(0x2e4, 1.0)], n=8, common=GCV,
    extra_choice=[[['--mem', '%08x=%s' % (CATV, struct.pack('<f', 0.5).hex())]]])
run('?IsEnded@SoundSourceCtl@@UAE_NXZ', 'SoundSourceCtl', log='cov_eosC_small.log',
    members=[I(0x2bc, 0, CSS), (0x290, 'b', [0, 1]), (0x298, 'b', [0, 1])], n=12,
    extra_choice=[[['--ret-of', '?IsPlaying@CSSource@@QAE_NXZ=%d' % v] for v in (0, 1)]])
run('??0SoundSourceCtl@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z', 'SoundSourceCtl', log='cov_eosC_small.log',
    members=[], args=['p,p', 'k:0,k:0'], n=8,
    extra_choice=[[['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, 0x24e00000)]])
run('?Fill@Mp3Stream@@QAEHXZ', 'none', log='cov_eosC_small.log',
    members=[I(0x8008, 0, 0x100, 0x7ff0), I(0x800c, 0, 0x200, 0x8000), I(4, 0, 0x24100000)], n=16,
    extra_choice=[[['--ret-of', 'imp:msvcr71.dll!fread=%d' % v] for v in (0, 0x100)]])

# ---------------------------------------------------------------- SoundDataLib::Serialize with a library list
# P11's run always cleared SoundDataLib::pData: the list walks (free on load, write on save) never ran.  Here
# pData = two SSourceData nodes (hand-made vftable: slot 0 the deleting destructor; +4 next) or NULL, the
# rest as P11 (fopen / fread / EngAlloc results, a counter-based fread).
CNT2 = 0x24f00000
def fread_code(k):
    c = b'\xa1' + struct.pack('<I', CNT2) + b'\x40\xa3' + struct.pack('<I', CNT2) + b'\x83\xf8' + bytes([k]) + \
        b'\x0f\x9e\xc0\x0f\xb6\xc0\xc3'
    return ['--code', 'imp:msvcr71.dll!fread=%s' % c.hex(), '--mem', '%08x=00000000' % CNT2]


N1, N2 = 0x24610000, 0x24620000
LIBN = G.obj(N1, 'SSourceData', [(4, struct.pack('<I', N2).hex())]) + \
    G.obj(N2, 'SSourceData', [(4, '00000000')])
run('?Serialize@SoundDataLib@@SA_NPBD_N@Z', 'none', log='cov_eosC_ser.log', members=[],
    args=['k:0x24300000,k:1', 'k:0x24300000,k:0', 'k:0x24300100,k:1', 'k:0x24300100,k:0'],
    common=['--mem', '24300000=%s' % b'data\\sound\\lib.dat\0'.ljust(0x100, b'\0').hex(),
            '--mem', '24300100=%s' % b'data/sound/lib.dat\0'.hex()] + LIBN +
    nm('?pData@SoundDataLib@@2PAUSSourceData@@A', '10032eec'),
    extra_choice=[[['--set', '?pData@SoundDataLib@@2PAUSSourceData@@A=%d:4' % v] for v in (0, N1, N1)],
                  [['--ret-of', 'imp:msvcr71.dll!fopen=%d' % v] for v in (0x24400000, 0x24400000, 0)],
                  [fread_code(k) for k in (0, 1, 3)],
                  [['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=%d' % v] for v in (0, 0x24500000)]], n=40)

# ---------------------------------------------------------------- CPlaylist with a real track table
# P11's PL members never set m_ppSounds (+0x374) for IsLoaded / Action / PlayNext / Prepare: here a table
# {SND, NULL, -1, SND} with SND's CSSource (+0x2bc) present, its +0x178 / streamed (+0x150) both ways, its stream
# reader (+0x44) a generated CSoundFile whose GetDecoded / GetPlayed run for real (--follow), the preload mode
# (+0x348) 0 / 1 / 2, and the time / delay members around the 0.93 / 1.95 s thresholds.
TRK = 0x24400000
CSS2 = 0x23a10000
SFR = 0x23a20000
PLT = [I(0x340, 0, 1, 2), I(0x344, 0, 1), I(0x348, 0, 1, 2, 2, 2), I(0x34c, 0, 1), I(0x364, 0, 1, 3, 4),
       I(0x36c, 0, 1), I(0x370, 0, 1, 2, 4, 0x81, 0x82, 0x84, 7), I(0x378, 0, 1, 2, 3), I(0x37c, 0, 1, 2),
       I(0x384, 0, 1), I(0x388, 0, 1), I(0x38c, 0, 1), I(0x390, 0, 1), I(0x394, 0, 1), I(0x3a0, 0, 1),
       F(0x358, 0.0, 1.0, 5.0), F(0x35c, 0.0, 0.5, 9.0), F(0x350, 0.0, 2.0), F(0x354, 0.0, 4.0),
       I(0x374, TRK, TRK, TRK, 0), (0x3a4, 'b', [0, 1])]
PLT += [I(SND - G.THIS + 0x2bc, CSS2), I(CSS2 - G.THIS + 0x178, 0, 0, 1), (CSS2 - G.THIS + 0x150, 'b', [0, 0, 1]),
        I(CSS2 - G.THIS + 0x44, SFR)]
# the reader's decoded / played counters (GetDecoded / GetPlayed read them): zero, small, near the end
PLT += [I(SFR - G.THIS + 0xc, 0, 44100, 44100), I(SFR - G.THIS + 0x20, 0, 1000, 88200, 441000),
        I(SFR - G.THIS + 0x24, 0, 900, 80000, 88200, 86000)]     # rate, decoded, played (GetDecoded / GetPlayed)
TRKM = ['--mem', '%08x=%s' % (TRK, struct.pack('<IIII', SND, 0, 0xffffffff, SND).hex()),
        '--follow', '?GetDecoded@CSoundFile@@QAEMXZ', '--follow', '?GetPlayed@CSoundFile@@QAEMXZ']
for fn, a in (('?IsLoaded@CPlaylist@@QAEHH@Z', ['k:0', 'k:1', 'k:2', 'k:3']),
              ('?Action@CPlaylist@@UAEXM@Z', ['f:0:2', 'k:0', 'f:4:9']),
              ('?PlayNext@CPlaylist@@QAEXM@Z', ['f:0:2', 'k:0']),
              ('?Prepare@CPlaylist@@QAEXH@Z', ['k:0', 'k:1', 'k:2', 'k:3', 'k:-1'])):
    run(fn, 'CPlaylist', log='cov_eosC_pl.log', members=PLT, args=a, common=TRKM, n=60, cases=2)

# ---------------------------------------------------------------- CPlaylist::LoadDirectory with a directory listing
# P11's run had _findfirst stubbed (a generated handle, no names): the scan loop never saw a file.  Here
# _findfirst / _findnext are code over a name table (".mp3", ".txt", ".OGG", ".wav", no extension, ".ogg"; 1 / 3 /
# 6 entries; _findfirst -1 or a handle), strrchr / _stricmp real code, EngAlloc a bump allocator; m_pFiles
# (+0x360) NULL or set.
CNT, NMAX, RET1, BUMP = 0x24800000, 0x24800004, 0x24800008, 0x2480000c
NT = 0x24810000
def le(v):
    return struct.pack('<I', v & 0xffffffff).hex()
FINDFIRST = '8b442408' + 'c705' + le(CNT) + '00000000' + '5657' + 'be' + le(NT) + '8d7814' + 'b904000000' + 'f3a5' + \
    '5f5e' + 'a1' + le(RET1) + 'c3'
FINDNEXT = '8b442408' + '8b0d' + le(CNT) + '41' + '890d' + le(CNT) + '3b0d' + le(NMAX) + '7c04' + '83c8ff' + 'c3' + \
    '5657' + 'c1e104' + '8db1' + le(NT) + '8d7814' + 'b904000000' + 'f3a5' + '5f5e' + '33c0' + 'c3'
STRRCHR = '8b542404' + '8a4c2408' + '33c0' + '380a' + '7502' + '8bc2' + '803a00' + '7403' + '42' + 'ebf2' + 'c3'
STRICMP = '8b4c2404' + '8b542408' + '8a01' + '8a22' + '0c20' + '80cc20' + '38e0' + '750c' + '803900' + '7404' + '41' + \
    '42' + 'ebea' + '33c0' + 'c3' + 'b801000000' + 'c3'
ENGALLOC = 'a1' + le(BUMP) + '8b4c2404' + '83c11f' + '83e1f0' + '010d' + le(BUMP) + 'c3'
NAMES_T = b''.join(n.ljust(16, b'\0') for n in (b'a.mp3', b'b.txt', b'c.OGG', b'd.wav', b'e', b'f.ogg'))
LDM = ['--code', 'imp:msvcr71.dll!_findfirst=' + FINDFIRST, '--code', 'imp:msvcr71.dll!_findnext=' + FINDNEXT,
       '--code', 'imp:msvcr71.dll!strrchr=' + STRRCHR, '--code', 'imp:msvcr71.dll!_stricmp=' + STRICMP,
       '--code', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=' + ENGALLOC,
       '--mem', '%08x=%s' % (NT, NAMES_T.hex()), '--mem', '%08x=%s' % (BUMP, le(0x24900000)),
       '--mem', '24300000=%s' % b'music\0'.hex()]
run('?LoadDirectory@CPlaylist@@QAEHPAD@Z', 'CPlaylist', log='cov_eosC_ld.log',
    members=[I(0x360, 0, 0x24a00000), I(0x364, 0, 2)], args='k:0x24300000', common=LDM, n=24, cases=1,
    extra_choice=[[['--mem', '%08x=%s' % (NMAX, le(v))] for v in (1, 3, 6)],
                  [['--mem', '%08x=%s' % (RET1, le(v))] for v in (7, 7, -1)]])

sys.exit(1 if fails else 0)
