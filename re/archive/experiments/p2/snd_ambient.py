"""SdAmbient::Action (SH3Sound 0x10002330): target / owner NULL, owner not the game (IsKindOf slot 2 -> 0 / 1),
the camera-mode object NULL / set (its Message(0xCE48E028) answering camera modes 0..3), the sky lookup (the
FindByName / FindSubObjectByID imports returning a hand-made sky or NULL; raining or not), m_bFlag / dt 0 (the
sound creation), the cross-fade counter 0..4, the hydrophone flag, the environments new / old (1..4), the wind
(owner +0x3D0) below / above 5, the eight sounds NULL or hand-made (p2lib vftable: real callee pops)."""
import struct, sys
from p2fuzz import fuzz, enc
from p2lib import slot_target
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
OBJ, OWN, CM, SKY, SKYO = 0x20010000, 0x20011000, 0x20012000, 0x20013000, 0x20014000
SND = [0x20100000 + 0x1000 * i for i in range(8)]
log = sys.argv[1]
del sys.argv[2:]
members = [(0x2c, 'i', [OBJ] * 9 + [0]), (0x40, 'i', [OWN] * 9 + [0]), (0x44, 'b', [1, 1, 1, 0]),
           (0x48, 'i', [8])] + [(0x4c + 4 * i, 'i', [0, SND[i], SND[i]]) for i in range(8)] + \
          [(0x6c, 'i', [0, CM, CM, CM]), (0x108, 'i', [0, 0, 1, 2, 4]), (0x10c, 'i', [0, SKY, SKY]),
           (SKY + 0x404 - 0x20000000, 'i', [0, 1]), (OWN + 0x3d0 - 0x20000000, 'f', [0.0, 3.0, 7.0, 20.0]),
           (OWN + 0x7f8 - 0x20000000, 'i', [0, OBJ]), (0x74, 'b', [0, 1]), (0x100, 'i', [0, 3])]   # Gust: m_bActive, m_nKeys
sets = [('?g_nAmbientEnv@@3HA', 4, [1, 2, 3, 4]), ('?g_nAmbientEnvOld@@3HA', 4, [1, 2, 3, 4]),
        ('?g_bUseHydrophone@@3_NA', 1, [0, 0, 1]), ('?g_fWindSpeed@@3MA', 4, [fb(2.0), fb(30.0), fb(80.0)])]
objs = SND + [OBJ, OWN, CM, SKY, SKYO, 0x20000000]
FSO = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
FBN = 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z'
seed = 0
for kind in (1, 0):
    for mode in (0, 1, 2, 3):
        for sky in (SKY, 0):
            seed += 1
            fuzz('sh3sound', log, '10002330', members, sets, n=12 if kind else 3, cases=1, seed=seed, objs=objs,
                 args=lambda r: 'k:0x%08x' % r.choice([0, fb(0.03), fb(0.03), fb(1.0)]),
                 extra=['--ret-of', 'indirect:0x%08x=%d' % (slot_target(2), kind),
                        '--ret-of', 'indirect:0x%08x=%d' % (slot_target(3), mode),
                        '--ret-of', '%s=%d' % (FSO, sky), '--ret-of', '%s=%d' % (FBN, SKYO if sky else 0)])
# the gust envelope: Gust::Get as code returning 0 / 1, Clamp (the wind) run for real
for seed, get in ((101, 'D9EEC3'), (102, 'D9E8C3')):
    for mode in (2, 3):
        fuzz('sh3sound', log, '10002330', members, sets, n=12, cases=1, seed=seed + 10 * mode, objs=objs,
             args=lambda r: 'k:0x%08x' % r.choice([fb(0.03), fb(1.0)]),
             extra=['--ret-of', 'indirect:0x%08x=1' % slot_target(2), '--ret-of', 'indirect:0x%08x=%d' % (slot_target(3), mode),
                    '--ret-of', '%s=%d' % (FSO, SKY), '--ret-of', '%s=%d' % (FBN, SKYO),
                    '--code', '?Get@Gust@@QAEMXZ=' + get, '--follow', '?Clamp@@YAMMMM@Z'])
