"""SHSound::Action (SH3Sound 0x10008170): owner (this+0x40) NULL / not the game / the game (IsKindOf through the
p2lib vftable, slot 2 answering 1 or 0), player (+0x7F8) and interior (+0x7FC) NULL / set, the first-update
init (m_bFlag), dt 0 (the restart: SonarCtl, Music, blur source) / > 0, every environment, the periscope /
below-water camera flags, the frame counter, fade-in and blur timers on every arm, the sound manager and the
receivers / music / menu / blur NULL or hand-made; g_pSoundIni NULL / set; sRuntimeClass::Create and
GetRuntimeClass / CreateSoundSource returning hand-made objects or NULL."""
import struct, sys
from p2fuzz import fuzz, enc
from p2lib import slot_target
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
OWN, PL, INT, MGR, INI = 0x20010000, 0x20011000, 0x20012000, 0x20013000, 0x20014000
SND = [0x20100000 + 0x1000 * i for i in range(8)]
log = sys.argv[1]
del sys.argv[2:]
members = [(0x40, 'i', [OWN] * 9 + [0]), (0x44, 'b', [1, 1, 1, 0]), (0x48, 'i', [0, SND[0]]), (0x4c, 'i', [0, MGR, MGR]),
           (0x50, 'i', [0, SND[1], SND[1]]), (0x54, 'i', [0, SND[2], SND[2]]), (0x58, 'i', [0, SND[3]]),
           (0x1c4, 'f', [0.0, 0.05, 0.5, 3.0]), (0x1c8, 'f', [0.0, 0.0, 0.05, 1.0, 3.0, 5.0, 5.2]),
           (0x1cc, 'i', [0, SND[4]]), (0x1d0, 'i', [7, 8]),
           (OWN + 0x7f8 - 0x20000000, 'i', [0, PL, PL]), (OWN + 0x7fc - 0x20000000, 'i', [0, INT, INT])]
sets = [('?g_nAmbientEnv@@3HA', 4, [1, 2, 3, 3, 3, 4]), ('?g_bCameraAboveWater@@3_NA', 1, [0, 1]),
        ('?g_bCameraBelow@@3_NA', 1, [0, 1]), ('?g_pSoundIni@@3PAVCIniFile@@A', 4, [0, INI]),
        ('?g_nSoundFrame@@3HA', 4, [7, 8])]
objs = SND + [OWN, PL, INT, MGR, INI, 0x20000000]
CREATE = 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'
GRC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
CSS = '?CreateSoundSource@@YAPAUSoundSource@@PAPAUsRuntimeInstance@@PAXIPAD2H_N3@Z'
for seed, kind, obj in ((1, 1, SND[5]), (2, 1, 0), (3, 0, SND[5])):
    # the ini object (CIniFile) has a vftable of its own: slot 16 GetPrivateProfileYesNo(section, key, def), pops 12,
    # answering 1 / 0 by seed
    INI_VT = ['%08x=%s' % (INI, enc('i', 0x21100000)), '21100040=%s' % enc('i', 0x22100100)]
    fuzz('sh3sound', log, '10008170', members, sets, n=70, cases=1, seed=seed, objs=objs, fixed=INI_VT,
         args=lambda r: 'k:0x%08x' % r.choice([0, fb(0.1), fb(0.1), fb(2.0)]),
         extra=['--pop', '22100100=12', '--ret-of', 'indirect:0x22100100=%d' % (seed % 2),
                '--ret-of', 'indirect:0x%08x=%d' % (slot_target(2), kind), '--ret-of', '%s=%d' % (CREATE, obj),
                '--ret-of', '%s=%d' % (GRC, MGR if obj else 0), '--ret-of', '%s=%d' % (CSS, SND[6] if obj else 0)])
