"""SdSubCtl::Action (SH3Sound 0x10007460): the hull-creak block, which snd_sub.py's random combinations rarely
reach: player boat with interior, interior sound set, deep (every depth band), the creak timer expired, the
interior environment (3) and others, RandomRange as code returning lo / hi / the middle, the band count 1 / 4."""
import sys
log = sys.argv[1]
sys.argv[2:] = ['none']    # snd_sub's own runs are skipped (which = 'none'); only its objects are used
import snd_sub as S
from p2fuzz import fuzz
from p2lib import slot_target
over = [(0x2c, 'i', [S.OBJ]), (0x40, 'i', [S.OWN]), (0x44, 'b', [1]), (0x78, 'i', [S.INT]), (0x94, 'i', [S.OBJ]),
           (0x8c, 'i', [0, S.ENG]), (0xb0, 'f', [-1.0, 0.0, 0.05]), (0xb4, 'i', [-1, 0, 1, 2, 3]),
           (0xb8, 'f', [0.0, 19.99, 25.0]), (0xbc, 'f', [-1.0, 0.05]), (0xc8, 'i', [7, 8]),
           (S.OBJ + 0x94 - 0x20000000, 'f', [-3.5, -6.5, -10.5, -16.0, -2.0, -2.9]),
           (S.INT + 0x178 - 0x20000000, 'i', [1, 4])]
# snd_sub.py's member list (sounds hand-made or NULL, ...) with the creak-relevant members fixed as above
keys = {o for o, k, v in over}
members = [m for m in S.members if m[0] not in keys] + over
sets = [('?g_nAmbientEnv@@3HA', 4, [3, 3, 3, 1, 2]), ('?g_nSoundFrame@@3HA', 4, [7, 8]),
        ('?g_anSubDistances@@3PAHA', 4, [S.DIST])]
RR = '?RandomRange@@YAMMM@Z'
# RandomRange(lo, hi) -> lo; -> hi; -> hi / 2 (fld [esp+8]; fld1; fadd st, st; fdivp)
for seed, rr in ((11, 'D9442404C3'), (12, 'D9442408C3'), (13, 'D9442408D9E8DCC0DEF9C3')):
    fuzz('sh3sound', log, '10007460', members, sets, n=40, cases=1, seed=seed, fixed=S.fixed, objs=S.objs,
         args=lambda r: 'k:0x%08x' % S.fb(r.choice([0.1, 2.0])), extra=['--code', '%s=%s' % (RR, rr)])
