"""SdAirplane::Action (0x100013e0) and ::Init (0x10001280), SH3Sound: member / global variations
(SdAirplane.h offsets); engine object 0x20010000 (+0x40 running, +0x314 max speed, +0x320 -> +0xC speed),
damage controller 0x20011000 (+0x3c running), target 0x20012000 (world.t[1] at +0x94); the three sounds are
hand-made objects with the p2lib vftable (real callee pops)."""
import struct, sys
from p2fuzz import fuzz, enc
ENG, DMG, OBJ, SH = 0x20010000, 0x20011000, 0x20012000, 0x20013000
SND = [0x20100000 + 0x1000 * i for i in range(3)]
fb = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
log = sys.argv[1]
which = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('-') else 'all'
del sys.argv[2:]
members = [(0x2c, 'i', [OBJ]), (0x40, 'f', [0.5, 1.0]), (0x44, 'f', [0.0, 0.0, 300.0]),
           (0x48, 'i', [0, SND[0], SND[0]]), (0x4c, 'i', [0, SND[1], SND[1]]), (0x50, 'i', [0, SND[2], SND[2]]),
           (0x54, 'i', [0, ENG, ENG]), (0x64, 'f', [0.0, 0.01, 5.0]), (0x68, 'i', [0, DMG, DMG]),
           (0x6c, 'i', [0, 1, 2, 3]), (0x70, 'b', [1, 1, 1, 0])]
fixed = ['%08x=%s' % (ENG + 0x314, enc('f', 40.0)), '%08x=%s' % (ENG + 0x320, enc('i', SH))]
sets = [('?g_nAmbientEnv@@3HA', 4, [0, 1, 2, 3, 4]), ('?g_fWindSpeed@@3MA', 4, [fb(2.0), fb(10.0), fb(20.0)])]
extra_members = [(ENG + 0x40 - 0x20000000, 'b', [0, 1]), (DMG + 0x3c - 0x20000000, 'b', [0, 1]),
                 (OBJ + 0x94 - 0x20000000, 'f', [-1.0, 1.0]), (SH + 0xc - 0x20000000, 'f', [-30.0, 0.1, 50.0])]
objs = SND + [ENG, DMG, OBJ, 0x20000000]
if which in ('all', 'action'):
    # Map and Clamp (same TU, MATCH) run for real: cl keeps the rpm / top in ecx / edx across the call to the
    # same-TU Map, which it knows leaves them alone; a stub that sets edx would break that (harness artefact)
    fuzz('sh3sound', log, '100013e0', members + extra_members, sets, n=120, cases=1,
         extra=['--follow', '?Map@@YAMMMMMMMM@Z', '--follow', '?Clamp@@YAMMMM@Z'],
         args=lambda r: 'k:0x%08x' % r.choice([0, fb(0.1), fb(0.02)]), fixed=fixed, objs=objs)
if which in ('all', 'init'):
    fuzz('sh3sound', log, '10001280', members, sets, n=30, cases=2, objs=objs)
    fuzz('sh3sound', log, '10001280', members, sets, n=30, cases=2, objs=objs, seed=2,
         extra=['--ret-of', '?FindSound@@YAPAUSoundSource@@PAUsObject@@PAD@Z=0'])
