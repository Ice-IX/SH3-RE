"""SdSubCtl::Action (SH3Sound 0x10007460) and ::Init (0x10006fe0): member / global variations (SdSubCtl.cpp's
class comment offsets): init flag, depth (world.t[1] at +0x94 of the target), engine NULL / set and diesel /
electric, hydro target with / without sound, sky NULL / raining / dry (and the FindByName / FindSubObjectByID
lookup returning a hand-made sky or NULL), every environment, the frame counter, surface / engine-change flags,
the interior with the creak timers and bands (g_anSubDistances -> a hand-made {30, 60, 100, 150} table), the
dive siren timer, dt.  Sounds, the interior sounds, the hydro target and the engine are hand-made objects with
the p2lib vftable (real callee pops)."""
import struct, sys
from p2fuzz import fuzz, enc
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
ENG, OBJ, SH, H1, SKY, INT, DIST, SKYO = (0x20010000, 0x20012000, 0x20013000, 0x20014000, 0x20017000, 0x20018000,
                                          0x20019000, 0x2001a000)
SND = [0x20100000 + 0x1000 * i for i in range(16)]
log = sys.argv[1]
which = sys.argv[2] if len(sys.argv) > 2 else 'all'
del sys.argv[2:]
OWN, INS = 0x2001b000, 0x2001c000
members = [(0x2c, 'i', [OBJ] * 9 + [0]), (0x40, 'i', [OWN]), (0x44, 'b', [1] * 8 + [0]),
           (OWN + 0x7f8 - 0x20000000, 'i', [OBJ, OBJ, 0]), (OWN + 0x7fc - 0x20000000, 'i', [INS, INS, 0])]
members += [(0x4c + 4 * i, 'i', [0, SND[i], SND[i]]) for i in range(10)]
members += [(0x78, 'i', [0, INT, INT]), (0x7c, 'i', [0, SND[11]]), (0x80, 'i', [0, SND[12]]),
            (0x84, 'i', [0, SND[13]]), (0x88, 'i', [0, SND[14]]),
            (0x8c, 'i', [0, ENG, ENG]), (0x90, 'i', [0, H1, H1]),
            (0x94, 'i', [0, OBJ, OBJ]), (0x98, 'i', [0, SKY, SKY]), (0x9c, 'f', [240.0]), (0xa0, 'f', [150.0]),
            (0xac, 'b', [0, 1]), (0xb0, 'f', [1000.0, 3.0, 0.05, -1.0]), (0xb4, 'i', [-1, 0, 1, 2, 3]),
            (0xb8, 'f', [0.0, 19.99, 25.0]), (0xbc, 'f', [-1.0, 0.05, 3.0]), (0xc0, 'b', [0, 1]),
            (0xc4, 'i', [0, 1, 2]), (0xc8, 'i', [7, 8]),
            (OBJ + 0x94 - 0x20000000, 'f', [1.0, 0.1, -0.5, -2.0, -6.0, -9.5, -12.0, -20.0]),
            (SH + 0xc - 0x20000000, 'f', [0.0, 0.3, -20.0, 30.0]), (H1 + 0x88 - 0x20000000, 'i', [0, SND[15]]),
            (SKY + 0x404 - 0x20000000, 'i', [0, 1]), (INT + 0x178 - 0x20000000, 'i', [1, 4]),
            (SND[7] + 0x2c - 0x20000000, 'i', [0, None])]      # ElectricEx's target (Init: the SonarTarget)
fixed = ['%08x=%s' % (ENG + 0x320, enc('i', SH)), '%08x=%s' % (DIST, struct.pack('<4i', 30, 60, 100, 150).hex())]
sets = [('?g_nAmbientEnv@@3HA', 4, [0, 1, 1, 2, 3, 3, 4]), ('?g_nSoundFrame@@3HA', 4, [7, 8]),
        ('?g_anSubDistances@@3PAHA', 4, [DIST])]
objs = SND + [ENG, OBJ, H1, SKY, INT, SKYO, OWN, INS, 0x20000000]
FSO = 'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
FBN = 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z'
if which in ('all', 'action'):
    # RandomRange(lo, hi) as code returning lo or hi (the creak band moves down / up), or the stub's value
    RR = '?RandomRange@@YAMMM@Z'
    for seed, sky, rr in ((1, SKY, None), (2, 0, None), (3, SKY, 'D9442404C3'), (4, SKY, 'D9442408C3')):
        ex = ['--ret-of', '%s=%d' % (FSO, sky), '--ret-of', '%s=%d' % (FBN, SKYO if sky else 0)]
        if rr:
            ex += ['--code', '%s=%s' % (RR, rr)]
        fuzz('sh3sound', log, '10007460', members, sets, n=100 if rr is None else 50, cases=1, seed=seed,
             args=lambda r: 'k:0x%08x' % r.choice([fb(0.1), fb(0.1), fb(2.0), 0]), fixed=fixed, objs=objs, extra=ex)
if which in ('all', 'init'):
    # the lookups return hand-made objects (seed 1) or NULL (seed 2)
    rets = ['?FindSound@@YAPAUSoundSource@@PAUsObject@@PAD@Z', '?FindSoundSource@@YAPAUSoundSource@@PAUsObject@@PAD@Z',
            '?CreateSoundSource@@YAPAUSoundSource@@PAPAUsRuntimeInstance@@PAXIPAD2H_N3@Z',
            'imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z',
            'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z']
    from p2lib import slot_target
    for seed, vals, kind in ((1, [SND[0], SND[1], SND[2], ENG, H1], 1), (2, [0] * 5, 1),
                             (3, [SND[0], SND[1], SND[2], ENG, H1], 0)):
        ex = ['--ret-of', 'indirect:0x%08x=%d' % (slot_target(2), kind)]     # m_pOwner->IsKindOf(game)
        for n_, v_ in zip(rets, vals):
            ex += ['--ret-of', '%s=%d' % (n_, v_)]
        fuzz('sh3sound', log, '10006fe0', members, sets, n=30, cases=2, fixed=fixed, objs=objs, seed=seed, extra=ex)
