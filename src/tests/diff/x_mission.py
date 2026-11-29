r"""x_mission.py: 6.3b target 5, the mission engine's fast-forward (STAGE3A_WORKPLAN "6.3b results").

drv_mission.cpp calls MissionEngine.dll's CMissionEngine::EvolveUnit / EvolveRandomGroupInstance (and SimData's
CWaypointList::UpdateRandomWaypoints / CMapPos::RandomizeWithDistance before them, as DoInitialEvolve does) by
.map address in both builds: one long call per unit (1 hour .. 21 days of route), and the same functions stepped
at 0.01 s, 1/30 s and 1 s as in play.  Once at DoFrame's x87 state (_PC_64) and once at _PC_53.
The mechanism table (instances without waypoints: only the straight-on branch) carries the driver's own x87
emulation of each build's instruction sequence (from the two images' disassembly); mechanism() checks that each
build equals its emulation bit for bit and splits the displacement into along- and across-track parts.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SIDE = 'me'

SYMS = ['MissionEngine!?EvolveUnit@CMissionEngine@@*', 'MissionEngine!?EvolveRandomGroupInstance@CMissionEngine@@*',
        'SimData!?UpdateRandomWaypoints@CWaypointList@@QAEXXZ', 'SimData!?RandomizeWithDistance@CMapPos@@QAEXM@Z',
        'Kernel!?RandomSeed@@YAXI@Z', 'Kernel!?Random32@@YAIXZ']

R_RAD = ('the straight-on branch (no waypoint left, MissionEngine.cpp 221-228 / 313-315): `float rad = heading * '
         '0.017453292f` stays unrounded in ST0 under VC7.1 and is rounded to 24 bits by VS2022 (a named float); the '
         'direction differs by <= 2.4e-7 rad, so the unit is displaced ACROSS its track by <= 2.4e-7 of the distance '
         'run straight on (along the track <= 7 um); the same in both x87 precisions (_PC_64 / _PC_53).  Plus '
         "AngleTo's (float)atan2(..) * 57.295776f (line 107): VC7.1 drops the cast, so m_fHeading differs by 1 ulp "
         'after ~17 % of the turns.  Waypoint index, Loop draws equal (discrete 0)')
R_DY = ('on route only aircraft differ (ships bit-identical): `float dy = wp->m_fY - unit->m_fY` (line 234: VC7.1 '
        '`fst` keeps the unrounded copy for dy * dy) and the float m_fY (dy *= moved; dy *= scale); <= 1 ulp of the '
        'altitude, x / z <= 0.5 mm, sporadic (no growth over 200,000 steps)')
BUDGET = {}
for _sfx in ('', ' [PC_53]'):
    BUDGET.update({
        'me.EvolveUnit fast-forward (ships)' + _sfx: ({'abs': 10.0}, R_RAD + '; on route <= 5 cm (RandomizeWithDistance '
                                                     "(SimData MissionObjects.cpp 542: (float)(..) * 1000.0f) <= 1 mm)"),
        'me.EvolveUnit fast-forward (aircraft)' + _sfx: ({'abs': 120.0}, R_RAD + '; on route <= 0.7 m: ' + R_DY),
        'me.EvolveRandomGroupInstance fast-forward' + _sfx: ({'abs': 80.0}, R_RAD + '; on route <= 1 um'),
        'me.straight-on mechanism' + _sfx: ({'abs': 60.0}, R_RAD + '; each build equals the driver emulation of its own '
                                           'instruction sequence bit for bit'),
        'me.EvolveUnit stepped straight on (dt 0.01)' + _sfx: ({'abs': 0.01}, R_RAD + '; linear in the distance (x2.00)'),
        'me.EvolveUnit stepped straight on (dt 0.0333)' + _sfx: ({'abs': 0.15}, R_RAD + '; linear in the distance'),
        'me.EvolveUnit stepped straight on (dt 1)' + _sfx: ({'abs': 1.5}, R_RAD + '; linear in the distance'),
        'me.EvolveUnit stepped on route (dt 0.01)' + _sfx: ({'abs': 1e-3, 'drift_ok': 1}, R_DY),
        'me.EvolveUnit stepped on route (dt 0.0333)' + _sfx: ({'abs': 1e-3, 'drift_ok': 1}, R_DY),
        'me.EvolveUnit stepped on route (dt 1)' + _sfx: ({'abs': 1e-3, 'drift_ok': 1}, R_DY),
    })


def run(ctx):
    exe = ctx.build_driver('drv_mission.cpp')
    units = 300 if ctx.quick else 3000
    steps = 20000 if ctx.quick else 200000
    pairs = []
    for cw, suffix in (('037f', ''), ('027f', ' [PC_53]')):
        pair = {}
        for side in ('v71', 'vs'):
            od = os.path.join(ctx.out, 'mission_%s%s' % (side, '_pc53' if suffix else ''))
            pair[side] = ctx.run_driver(exe, side, SYMS, od, [units, steps, cw, suffix])
        pairs.append(pair)
        mechanism(pair, suffix)
    return pairs


def mechanism(pair, suffix):
    """the straight-on table: does each build's result equal the driver's emulation of its own instruction sequence
    (VC7.1: rad in ST0 unrounded; VS2022: rad rounded to a float), bit for bit?  Printed; also the displacement
    split into along-track and across-track components (the rad error turns the track)."""
    import numpy as np
    sys.path.insert(0, HERE)
    import run_diff as rd
    name = 'me.straight-on mechanism' + suffix
    cols = open(os.path.join(pair['v71'], name + '.cols')).read().split()
    cols = [(c.split(':', 1)[1], c.split(':', 1)[0]) for c in cols]
    dt, _ = rd.kinds_dtype(cols)
    T = {s: np.fromfile(os.path.join(pair[s], name + '.bin'), dtype=dt) for s in pair}
    ix = {n: 'c%d' % i for i, (n, k) in enumerate(cols)}
    g = lambda s, n: T[s][ix[n]]          # noqa: E731
    n = len(T['v71'])
    m71 = int(np.sum((g('v71', 'x') == g('v71', 'EMU71X')) & (g('v71', 'z') == g('v71', 'EMU71Z'))))
    mvs = int(np.sum((g('vs', 'x') == g('vs', 'EMUVSX')) & (g('vs', 'z') == g('vs', 'EMUVSZ'))))
    f = lambda s, c: rd.as_float(g(s, c).astype(np.uint64), 'd')   # noqa: E731
    h = rd.as_float(g('v71', 'heading').astype(np.uint64), 'f') * np.pi / 180
    dx, dz = f('v71', 'x') - f('vs', 'x'), f('v71', 'z') - f('vs', 'z')
    along = np.abs(dx * np.sin(h) + dz * np.cos(h))
    across = np.abs(dx * np.cos(h) - dz * np.sin(h))
    ok = np.abs(dx) < 1e6
    dist = rd.as_float(g('v71', 'speed').astype(np.uint64), 'f') * 0.51499933 * f('v71', 'dt')
    ratio = float((across[ok] / dist[ok]).max())
    MECH[name] = (m71, mvs, n, float(along[ok].max()), float(across[ok].max()), ratio)
    print('  %s: VC7.1 = its emulation in %d of %d, VS2022 = its emulation in %d of %d; displacement along the '
          'track <= %.3g m, across <= %.3g m (<= %.3g of the distance)' % (
              name, m71, n, mvs, n, along[ok].max(), across[ok].max(), ratio), flush=True)


MECH = {}
