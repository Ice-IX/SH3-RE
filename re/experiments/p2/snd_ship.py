"""SdShipCtl::Action (SH3Sound 0x10005c90): member / global variations (SdShipCtl.h offsets): init flag, sinking,
depth, engine running / not, max rpm 0 / set, both SonarTargets with and without their sound, LOD distance near /
far / NaN, low detail on / off, g_pListener NULL / set, every ambient environment, dt 0 / > 0.  Sounds, sonar
targets, their sounds, the engine and the target are hand-made objects with the p2lib vftable (real pops);
CreateController returns a hand-made SonarTarget or NULL."""
import struct, sys
from p2fuzz import fuzz, enc
ENG, OBJ, SH, H1, H2, LIS, H3 = 0x20010000, 0x20012000, 0x20013000, 0x20014000, 0x20015000, 0x20016000, 0x20017000
SND = [0x20100000 + 0x1000 * i for i in range(8)]
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
log = sys.argv[1]
del sys.argv[2:]
members = [(0x2c, 'i', [OBJ, OBJ, OBJ, 0]), (0x44, 'b', [1, 1, 1, 0]), (0x48, 'f', [0.5]),
           (0x4c, 'f', [0.0, 50.0, 300.0]), (0x50, 'f', [0.5, 30.0, 1e6, float('nan')]), (0x54, 'b', [0, 1]),
           (0x58, 'i', [0, SND[0]]), (0x5c, 'i', [0, SND[1]]), (0x60, 'i', [0, SND[2]]), (0x64, 'i', [0, SND[3]]),
           (0x68, 'i', [0, SND[4]]), (0x6c, 'i', [0, ENG, ENG]), (0x70, 'i', [0, H1, H1]), (0x74, 'i', [0, H2, H2]),
           (0x88, 'b', [0, 0, 1]),
           (ENG + 0x40 - 0x20000000, 'b', [0, 1, 1]), (OBJ + 0x94 - 0x20000000, 'f', [-30.0, -5.0, -0.6, 1.0]),
           (SH + 0xc - 0x20000000, 'f', [-30.0, 0.1, 5.0, 50.0]), (H1 + 0x88 - 0x20000000, 'i', [0, SND[5]]),
           (H2 + 0x88 - 0x20000000, 'i', [0, SND[6]])]
fixed = ['%08x=%s' % (ENG + 0x314, enc('f', 40.0)), '%08x=%s' % (ENG + 0x320, enc('i', SH))]
sets = [('?g_nAmbientEnv@@3HA', 4, [0, 1, 2, 3, 4]), ('?g_pListener@@3PADA', 4, [0, LIS, LIS])]
cc = '?CreateController@@YAPAUsRuntimeInstance@@PADPAPAU1@PAUsObject@@_NII@Z'
import re
from p2lib import DLLS
mp = open(DLLS['sh3sound'].replace('.act', '.map'), encoding='latin1').read()
m = re.search(r'\s(\?CreateController@\S+)\s', mp)
cc = m.group(1) if m else cc
objs = SND + [ENG, OBJ, H1, H2, H3, 0x20000000]
for seed, ret in ((1, H3), (2, 0)):
    fuzz('sh3sound', log, '10005c90', members, sets, n=80, cases=1, seed=seed,
         args=lambda r: 'k:0x%08x' % r.choice([0, fb(0.1), fb(0.1), fb(0.02)]), fixed=fixed, objs=objs,
         extra=['--ret-of', '%s=%d' % (cc, ret)])
