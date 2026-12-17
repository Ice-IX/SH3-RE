r"""statedump_rules.py: the sanity rules of every key [Debug] StateDump writes (TEST_PLAN.md T3, the `fields` list).

Imported by statedump_compare.py (rules on each dump of a compare, and `--check` on single dumps) and by
re/tools/test_coverage.py (KEYS is the fields list).  A rule must hold for 1.4b: its limits come from evidence in
the ORIGINAL (the clamps of the 1.4b code, read in the disassembly of sh3.exe.vanilla and the 1.4b DLLs, or the
shipped game data a unit reads), recorded per rule in `ev`.  Never from our source or a guess; where 1.4b does not
bound a value the rule says so and checks only what holds by construction (a float is finite, a bool is 0 / 1).
The evidence was collected on 2026-12-15 (T3 night run) by disassembly of the 1.4b images (E:\SH3\vanilla).

KEYS: the field ids, one per key StateDump.cpp writes, in its order; a key of a dump belongs to the first id whose
pattern matches it (`unit.*.` = unit.L<i>. or unit.G<g>.<k>.; `crew*.` = crew<i>.; `[*]` = any index; a trailing
`*` = the rest of the key).  check_entries(entries) returns the violations of one dump (parse() of
statedump_compare.py): a key no id matches, a wrong type, a NaN / infinity, a value out of its rule's range, a
cross-field rule broken.
"""
import fnmatch
import math
import re
import struct

ULP = 2.0 ** -23
INF = float('inf')

# ------------------------------------------------------------------ evidence (short names used below)
E_CREW_LOAD = 'the crew-file loaders (sh3 0x4e0770, 0x4ef450) store raw values unclamped: holds for state 1.4b produced'
E = {
    'finite': 'no NaN / infinity: every arithmetic producer of the field is finite on finite inputs (TEST_PLAN T3); '
              '1.4b does not clamp the value itself',
    'ours': 'StateDump.cpp (our addition, T7): the dump\'s own bookkeeping, checked against its own spec',
    'calendar': 'SYSTEMTIME calendar ranges',
}


def R(types, lo=None, hi=None, enum=None, ev='', finite=True, lo_open=False, hi_open=False, integer=False,
      bits_int=False, status='invariant', note=''):
    """A rule: allowed types; numeric range [lo, hi] (open ends with lo_open / hi_open); an enum set; finite floats;
    integer-valued floats; bits_int: a float key that carries int bits (dialExtra)."""
    return {'types': types, 'lo': lo, 'hi': hi, 'enum': enum, 'ev': ev, 'finite': finite, 'lo_open': lo_open,
            'hi_open': hi_open, 'integer': integer, 'bits_int': bits_int, 'status': status, 'note': note}


def FIN(ev=None, note=''):
    """A float that 1.4b does not bound: finite only."""
    return R('fd', ev=ev or E['finite'], note=note or 'finite only: 1.4b does not bound the value')


def REASON(types, why):
    return R(types, ev='', finite=False, status='reason', note=why)


BOOL = R('b', enum={0, 1}, ev='a bool (0 / 1 by the writer)')
STR = REASON('s', 'a name / string: no numeric property (the compare checks it is equal)')
PTRB = R('b', enum={0, 1}, ev='"is set" of a pointer (StateDump prints no pointer)')

# ------------------------------------------------------------------ the world dump (statedump_<n>.txt)
WORLD = [
    ('meta.format', REASON('s', 'run metadata: not compared, not a simulation field')),
    ('meta.compiler', REASON('s', 'run metadata')),
    ('meta.msc_ver', REASON('i', 'run metadata')),
    ('meta.modes', REASON('s', 'run metadata')),
    ('meta.written', REASON('s', 'run metadata (local time)')),
    ('meta.run', R('i', lo=1, ev=E['ours'] + ': the run number s_run, incremented before each run')),
    ('meta.start', R('s', enum={'load', 'new'}, ev=E['ours'] + ': "load" or "new"', finite=False)),
    ('meta.seconds', R('i', lo=1, hi=3600, ev=E['ours'] + ': StateDumpSeconds clamped to 1..3600 (ReadSettings)')),
    ('meta.seed', R('u', enum={0x53483344}, ev=E['ours'] + ': the fixed seed kSeed')),
    ('run.time', R('d', lo=0.0, ev=E['ours'] + ': game seconds since the load; the dump is written when it reaches '
                   'meta.seconds - 0.005 (cross rule run.time)')),
    ('run.steps', R('i', lo=1, ev=E['ours'] + ': CGameSim::Action calls with game time (>= 1 when a dump is written)')),
    ('run.frames', R('i', lo=0, ev=E['ours'] + ': DoFrame calls since the load')),
    # env: CGameSim's clock (+0x82c SYSTEMTIME), filled below from the env evidence
    ('env.time.year', None), ('env.time.month', None), ('env.time.day', None), ('env.time.hour', None),
    ('env.time.minute', None), ('env.time.second', None), ('env.time.ms', None),
    ('env.sim.seconds', None), ('env.sim.hours', None), ('env.sim.precipitation', None), ('env.sim.fadeTime', None),
    ('env.tc', None),
    ('env.fog.above.start', None), ('env.fog.above.end', None), ('env.fog.above.color', None),
    ('env.fog.under.start', None), ('env.fog.under.end', None), ('env.fog.under.color', None),
    ('env.fog.distance', None), ('env.sea.windSpeed', None), ('env.sea.windDir[*]', None),
    ('env.mission.fog', None), ('env.mission.fogRand', None), ('env.mission.clouds', None),
    ('env.mission.cloudsRand', None), ('env.mission.precip', None), ('env.mission.precipRand', None),
    ('env.mission.windHeading', None), ('env.mission.windSpeed', None), ('env.mission.windRand', None),
    ('env.mission.weatherInterval', None), ('env.mission.seaType', None),
    ('mission.date', None), ('mission.time', None), ('mission.logicTimer', None), ('mission.radioSteps', None),
    ('mission.airSteps', None), ('mission.crewFit', None), ('mission.crewWounded', None),
    ('mission.crewLost', None), ('mission.server', BOOL),
    ('env.envsim', PTRB),
    ('env.envsim.time', None),
    ('env.envsim.date.year', None), ('env.envsim.date.month', None), ('env.envsim.date.day', None),
    ('env.envsim.date.hour', None), ('env.envsim.date.minute', None), ('env.envsim.date.second', None),
    ('env.envsim.date.zone', None),
    ('env.envsim.sunAltitude', None), ('env.envsim.sunAzimuth', None), ('env.envsim.moonAltitude', None),
    ('env.envsim.dayFraction', None), ('env.envsim.sunLight', None), ('env.envsim.weatherTimer', None),
    ('env.envsim.fog', None), ('env.envsim.clouds', None), ('env.envsim.precipitation', None),
    ('env.envsim.windHeading', None), ('env.envsim.windSpeed', None), ('env.envsim.windHeadingTarget', None),
    ('env.envsim.windSpeedTarget', None), ('env.envsim.minWind', None), ('env.envsim.maxWind', None),
    ('env.envsim.season', None), ('env.envsim.lon', None), ('env.envsim.lat', None), ('env.envsim.genTimer', None),
    ('env.envsim.genActive', BOOL), ('env.envsim.master', BOOL),
    ('env.random.next', REASON('u', 'the next Random32 value: any 32-bit value (the compare checks equality)')),
    # the player's boat
    ('boat.object', PTRB),
    ('boat.pos.x', FIN(note='finite only: scene position, re-snapped by whole sea tiles when the world origin moves '
                       '(sh3 0x4d7190); no bound')),
    ('boat.pos.y', FIN()), ('boat.pos.z', FIN(note='finite only: as boat.pos.x')),
    ('boat.dials', PTRB),
]
# CGuiDials::Action (sh3 0x4a1c40) writes m_values[0..63] every call; the constructor (0x4a28b0) zeroes the table
D = 'CGuiDials::Action sh3 0x4a1c40: '
DIALS = {
    1: R('f', lo=0.0, ev=D + 'fabs of the body velocity (0x4a1db0)'),
    8: R('f', lo=0.0, hi=24.0, hi_open=True, ev=D + 'wHour + (wMinute + wSecond / 60) / 60 of sim+0x834.. (0x4a1e49)'),
    9: R('f', lo=0.0, hi=60.0, hi_open=True, ev=D + 'wMinute + wSecond / 60'),
    11: R('f', lo=-90.0, hi=90.0, ev=D + 'asin (0x517948) of the pitch element * 57.2958'),
    12: R('f', lo=-180.0 * (1 + 4 * ULP), hi=180.0 * (1 + 4 * ULP), ev=D + 'fpatan * -57.2958 (0x4a1edf)'),
    13: R('f', lo=-1e-4, hi=60.0, hi_open=True, ev=D + 'x - trunc(x * 0.0166667) * 60 (_ftol 0x517824; the constant is '
          'slightly above 1/60, so a value just below a minute can give a tiny negative)'),
    14: R('f', lo=0.0, ev=D + 'stopwatch / 12'),
    15: R('f', enum={0.0, 1.0}, ev=D + 'manual-speed flag 1.0 / 0.0'),
    18: R('f', lo=0.0, integer=True, ev=D + '(float) torpedo speed index, 0 without a torpedo'),
    19: R('f', enum={0.0, 1.0}, ev=D + 'magnetic-pistol flag 1.0 / 0.0'),
    21: FIN(note='finite only: -90 without a wire-guided torpedo, else a raw value'),
    25: R('f', lo=0.0, hi=10.0, hi_open=True, ev=D + '|b| - trunc(|b * 0.1|) * 10'),
    30: R('f', lo=-10.0, hi=10.0, lo_open=True, hi_open=True, ev=D + 'a - trunc(a * 0.1) * 10 (sign of the fire angle)'),
    34: R('f', lo=0.0, hi=1.0, ev=D + 'fuel / capacity (0x4a20d0); SH3Sim clamps fuel to [0, capacity] (0x1000a5ad)'),
    35: R('f', lo=0.0, lo_open=True, ev=D + 'air pressure * 1.033227; SH3Sim keeps it in (0, max] (compressor cap '
          '0x1000b0d8, Blow 0x1000a690)', note='likely: positive by the blow limit'),
    36: R('f', lo=0.0, hi=1.0, ev=D + 'mean of slots 37 and 38'),
    37: R('f', lo=0.0, hi=1.0, ev=D + '(1 - damage) * battery / capacity; battery clamped (SH3Sim 0x1000a5e7), damage in '
          '[0, 1] (SH3Collisions SetDamage 0x1000718f)', note='likely: the damage clamp is SetDamage\'s'),
    38: R('f', lo=0.0, hi=1.0, ev=D + 'as slot 37, the second battery', note='likely'),
    39: R('f', lo=0.0, hi=1.0, ev='oxygen used: set to 1.0 when >= 1 (sh3 0x43726a), 0 when surfaced (0x43732f)'),
    41: R('f', lo=0.0, ev=D + 'stopwatch / 12 (or the torpedo time)'),
    45: R('f', lo=0.0, ev=D + '+dt * 300, capped at the sounding (0x4a2251), reset to 0'),
    46: R('f', lo=-1e-3, hi=100.0, hi_open=True, ev=D + 'x - trunc(x * 0.01) * 100 (rounding caveat as slot 13)'),
    47: R('f', lo=0.0, hi=360.0, hi_open=True, ev=D + 'hydrophone bearing wrapped to [0, 360) (0x4a2339 / 0x4a234e)'),
    55: R('f', enum={0.0, 1.0}, ev=D + 'radar off flag'), 56: R('f', enum={0.0, 1.0}, ev=D + 'auto-sweep flag'),
    58: R('f', lo=0.0, hi=9.0, integer=True, ev=D + 'a decimal digit of the radar range (int / 10; 0x4c05c0)'),
    59: R('f', lo=0.0, hi=9.0, integer=True, ev=D + 'a decimal digit of the radar range'),
    60: R('f', lo=0.0, hi=9.0, integer=True, ev=D + 'a decimal digit of the radar range'),
    61: R('f', lo=0.0, hi=9.0, integer=True, ev=D + 'min(9, range / 1000) (0x4a24da)'),
    62: R('f', enum={0.0}, ev=D + 'always 0 (0x4a1d8a)'),
}
for _i in range(48, 54):
    DIALS[_i] = R('f', enum={0.0, 1.0}, ev=D + 'tube door open 1.0 / 0.0 (slots past the tube count stay 0)')
DIALS[40] = R('f', lo=-1e-4, hi=60.0, hi_open=True, ev=D + 'as slot 13 (the stopwatch, or the torpedo time 0x4a21f9)',
              note='likely')
DIAL_FREE = 'finite only: 1.4b does not bound this dial (a raw depth / rate / angle / TDC / radar / sonar value)'
for _i in range(64):
    WORLD.append(('boat.dial[%d]' % _i, DIALS.get(_i) or FIN(note=DIAL_FREE)))
DX = 'CGuiDials::Action\'s m_extra (int bits printed as a float): '
for _i in range(12):
    if _i < 6:
        r = R('f', enum={0, 1, 2}, bits_int=True, finite=False, ev=DX + 'tube state 0 / 1 / 2 (past the tube count 0)')
    elif _i < 11:
        r = R('f', enum={0, 1}, bits_int=True, finite=False, ev=DX + 'a flag (sete at 0x4a25f7 / 0x4a260c; slot 37 / 38 < 0.2)')
    else:
        r = R('f', enum={1, 2}, bits_int=True, finite=False, ev=DX + 'TDC lock 1 / 2 (0x4a2659)')
    WORLD.append(('boat.dialExtra[%d]' % _i, r))
S = 'unit_Submarine (SH3Sim UpdateEngines 0x10009f20): '
WORLD += [
    ('boat.sub', PTRB),
    ('boat.sub.pitch', R('f', lo=-1.0 - 1e-5, hi=1.0 + 1e-5, ev='an element of the boat\'s rotation matrix (sin pitch)',
                         note='likely: a rotation element, never clamped')),
    ('boat.sub.speed', FIN(note='finite only: signed, no clamp (SH3Sim)')),
    ('boat.sub.fuelCapacity', R('d', lo=0.0, lo_open=True, ev=S + 'Init sets fuel = capacity (0x10009287)')),
    ('boat.sub.fuel', R('d', lo=0.0, ev=S + 'clamped to [0, capacity] at 0x1000a5ad..0x1000a5e1 (cross rule)')),
    ('boat.sub.engineMode[0]', R('i', enum={0, 1, 2}, ev=S + 'propeller mode 0 diesel / 1 electric / 2 charging '
                                                        '(SetChargeMode 0x10009e3e)')),
    ('boat.sub.engineMode[1]', R('i', enum={0, 1, 2}, ev=S + 'as engineMode[0], the second propeller')),
    ('boat.sub.batteryCapacity', R('d', lo=0.0, lo_open=True, ev=S + 'Init sets the charge to the capacity')),
    ('boat.sub.battery', R('d', lo=0.0, ev=S + 'clamped to [0, capacity * (2 - d1 - d2) / 2] at 0x1000a5e7..0x1000a642 '
                                              '(cross rule: <= batteryCapacity)')),
    ('boat.sub.battery1Damage', R('f', lo=0.0, hi=1.0, ev='a CZoneState level; SH3Collisions SetDamage clamps to [0, 1] '
                                                         '(0x1000718f / 0x1000718c)', note='likely')),
    ('boat.sub.battery2Damage', R('f', lo=0.0, hi=1.0, ev='as battery1Damage', note='likely')),
    ('boat.sub.airPressure', R('f', lo=0.0, lo_open=True, ev=S + 'air pressure: compressor cap 0x1000b0d8, Blow '
                                                                'removes at most lim - p (0x1000a690)', note='likely')),
]
U = 'unit.*.'
UT = ('SimData CUnit::Load 0x10017c90 does not validate it; the values the code knows (sh3 0x4676c0, 0x4ba530, '
      '0x4e25f0) and the shipped Roster / .mis data: 0..13, 100..105, 200..203, 300..306, 400..408')
UNIT_TYPES = set(range(0, 14)) | set(range(100, 106)) | set(range(200, 204)) | set(range(300, 307)) | \
    set(range(400, 409))
WORLD += [
    (U + 'present', R('b', enum={0}, ev='written only for a NULL slot of the mission\'s unit vectors')),
    (U + 'name', STR), (U + 'class', STR), (U + 'country', STR),
    (U + 'type', R('i', enum=UNIT_TYPES, ev=UT, note='data range: not enforced by the loader')),
    (U + 'side', R('i', enum={0, 1, 2}, ev='MissionEngine Evolve (0x100021b0) rewrites every side from DefSide.cfg '
                                             '(SimData UpdateSides 0x10008140; GetCountryDefSide 0x10004eb0 default 0); '
                                             'DefSide.cfg holds 0 / 1 / 2')),
    (U + 'commander', R('i', enum={0, 1, 2}, ev='1 = player, sh3 0x4ba0ca writes 2 (multiplayer); .mis data 0 / 1',
                        note='likely: the loader does not clamp')),
    (U + 'player', BOOL),
    (U + 'flags', R('u', enum={0, 1}, ev='the only CUnit writer found: sh3 RegisterKill 0x4baf60 sets bit 0 (killed); '
                                         'Init sets 0', note='likely: no whole-binary sweep of other writers')),
    (U + 'spawned', BOOL), (U + 'in3d', BOOL), (U + 'grouped', BOOL),
    (U + 'waypoints', R('i', lo=0, ev='a TVector size')),
    (U + 'waypoint', R('i', lo=0, ev='MissionEngine 0x100015d7..0x100015fb advances to cur + 1 (= size after the '
                                     'last) or to Loop; sh3 0x4c4436 sets 1000000 on a player unit without waypoints '
                                     '(cross rule: <= waypoints or 1000000)', note='a loaded NextWP is unchecked '
                                                                                  '(shipped data: always 0)')),
    (U + 'rec.x', R('d', lo=-2.16e7, hi=2.16e7, ev='wrapped into [-2.16e7, 2.16e7] m after every move (MissionEngine '
                    'NormalizeCoords 0x10001110, SimData 0x100018a0, SH3Sim SimWrapPos 0x10002060)')),
    (U + 'rec.z', R('d', lo=-1.08e7, hi=1.08e7, ev='wrapped into [-1.08e7, 1.08e7] m (the same functions)')),
    (U + 'rec.y', FIN(note='finite only: no clamp (data -150 .. 900)')),
    (U + 'rec.heading', R('f', lo=-1e-5, hi=360.0, ev='3D units: (3.1415925f - atan2(m02, -m22)) * 57.2958 every step '
                          '(SH3Sim 0x10005ab4) in [-5e-6, 360); evolved units AngleTo (MissionEngine 0x100011c0) and '
                          'group pivots (SimData AddHeading 0x10018280) in [0, 360]; loaded data 0 .. 359.86')),
    (U + 'rec.speed', R('f', lo=0.0, hi=360.0, ev='knots, only data values are written (MissionEngine 0x10001588, '
                        'SH3Sim 0x1001e4a0): the shipped data 0 .. 290 kn, roster MaxSpeed <= 360 kn',
                        note='data range: no code clamp')),
    (U + 'obj', PTRB),
    (U + 'obj.name', STR),
    (U + 'obj.visible', BOOL),
    (U + 'pos.x', FIN(note='finite only: scene units, shifted with the world origin (sh3 0x4d7190)')),
    (U + 'pos.y', FIN()), (U + 'pos.z', FIN(note='finite only: as pos.x')),
    (U + 'local.x', FIN(note='finite only: as pos.x')), (U + 'local.y', FIN()),
    (U + 'local.z', FIN(note='finite only: as pos.x')),
]
M_EV = ('a rotation: CSimUnitBase::Update (SH3Sim 0x10030b50) re-orthonormalises every sub-step (Normalize / '
        'VectorialProduct at 0x10030e50..0x10030ee5); placed objects get Kernel Rotate(Y, -heading), a pure rotation '
        '(cross rule: rows orthonormal within 1e-3)')
for _m in ('m00', 'm01', 'm02', 'm10', 'm11', 'm12', 'm20', 'm21', 'm22'):
    WORLD.append((U + _m, R('f', lo=-1.0 - 1e-3, hi=1.0 + 1e-3, ev=M_EV,
                            note='Hydro units proven; static objects likely (model roots not checked for scale)')))
WORLD += [
    (U + 'heading', R('d', lo=-180.0 * (1 + 1e-12), hi=180.0 * (1 + 1e-12),
                      ev=E['ours'] + ': atan2(m02, m22) * -57.29.. in degrees, so in [-180, 180]')),
    (U + 'speed.measured', BOOL),
    (U + 'speed', R('d', lo=0.0, ev=E['ours'] + ': sqrt of a sum of squares (no upper bound: the world origin moves)')),
    (U + 'speed.vertical', FIN(note='finite only: a displacement (origin moves)')),
    (U + 'hull.present', BOOL),
    (U + 'hull.max', R('f', lo=0.0, lo_open=True, ev='SH3Collisions ColisionableObject: the data\'s Hit_Points (ctor '
                       '120.0), only ever halved (0x100027d6)', note='+0xb4 is the full value, +0xb8 the remaining one')),
    (U + 'hull.value', R('f', hi=None, ev='remaining hit points: set to the maximum at setup (0x10002919), hits subtract '
                         'without a floor (0x100036c9), sinking sets 0 (0x1000216b) (cross rule: <= hull.max; it can '
                         'go negative)')),
    (U + 'hull.damageType', R('i', enum={0, 1, 3, 4}, ev='damage type: ctor 0 (0x10004bcd), HitDamage writes 1 / 3 '
                              '(0x10003627..0x100036cf), pressure 4 (0x100030cd); SH3Collisions only')),
]
C = 'sh3.exe crew (g_crew 0x5f6238): '
WORLD += [
    ('career.campaignMode', R('i', enum={0, 1, 2, 3}, ev='[PLAYER] SubmarineType; Basic.cfg has [SUBMARINE0..3]; the '
                              'oxygen switch handles 0..3', note='data range: the writers do not clamp')),
    ('crew*.name', STR),
    ('crew*.index', REASON('i', 'a face / texture index: 1.4b does not bound it')),
    ('crew*.compartment', REASON('i', 'a post number or -1: the set of values was not established in the original')),
    ('crew*.renown', FIN(note='finite only: 1.4b does not bound renown')),
    ('crew*.patrols', R('i', lo=0, ev=C + 'only incremented', note=E_CREW_LOAD)),
    ('crew*.type', R('i', enum={0, 1, 2}, ev=C + 'seaman / petty officer / officer: hired 0..2, incremented at the grade '
                     '2->3 and 5->6 promotions', note='likely; ' + E_CREW_LOAD)),
    ('crew*.grade', R('i', lo=0, hi=8, ev=C + 'promotion only below 8 (cmp [ebx+0x48],8 at 0x430c64)', note=E_CREW_LOAD)),
    ('crew*.morale', R('f', lo=0.0, hi=1.0, ev=C + 'fractions: Train clamps to [MoraleMin, MoraleMax] of the grade '
                       '(0x418748 / 0x418782), medals 2 / 3 set 1.0 (0x418775), death 0 (0x41d97d); Basic.cfg (vanilla, '
                       'GWX, OneAlex) MoraleMax <= 0.8', note=E_CREW_LOAD)),
    ('crew*.fatigue', R('f', lo=0.0, hi=1.0, ev=C + 'fractions: adds clamp to FatigueMax of the grade (0x418800, '
                        '0x4188a0), rest to FatigueMin (0x418980), death 0 (0x41d976); Basic.cfg FatigueMax <= 0.8 '
                        '(vanilla 0.6, GWX / OneAlex 0.8), FatigueMin 0', note=E_CREW_LOAD)),
    ('crew*.health', R('i', enum={0, 1, 2}, ev=C + '0 fit / 1 wounded / 2 dead, only these constants are written '
                       '(0x427b38, 0x41d973)', note=E_CREW_LOAD)),
    ('crew*.wasWounded', BOOL),
    ('crew*.experience', FIN(note='finite only: >= 0 in practice, no bound enforced')),
    ('crew*.rank', REASON('i', '1.4b does not bound it (set to the hire grade, else loaded)')),
    ('crew*.qualifications', R('i', lo=0, hi=3, ev=C + 'set to 1 at 0x430485, an increment refused at 3 (0x43051f / '
                               '0x430580)', note=E_CREW_LOAD)),
    ('crew*.hitPoints', R('f', lo=-1.0, hi=30.0, ev=C + 'a hit is -1 (0x427afc), hp <= -1 kills and writes -1.0 '
                          '(0x41d969); heal capped at Hp[grade] (0x42cf3b); in port + HpStep / HpStep1stClass; Basic.cfg '
                          'Hp <= 15, HpStep 5, HpStep1stClass 10 (vanilla, GWX, OneAlex) (cross rule: dead -> -1)',
                          note=E_CREW_LOAD)),
]

# ------------------------------------------------------------------ the ini dump (statedump_ini.txt)
CFG = 'configuration echo, not simulation state: its options are the cp / switches / mod lists (T7)'
INI = [
    ('meta.ini', REASON('s', 'run metadata')),
    ('file.present', BOOL),
    ('cp.compiled', BOOL), ('cp.fileFound', BOOL),
    ('cp.warnings', R('i', lo=0, ev=E['ours'] + ': a count')),
    ('cp.warning[*]', REASON('s', 'a warning text')),
    ('cp.*', REASON('bifus', CFG)),
    ('Stability.Enabled', BOOL),
    ('Stability.*.switch', BOOL),
    ('Stability.*', BOOL),
    ('Display.warnings', REASON('u', CFG)),
    ('Display.*', REASON('i', CFG)),
    ('Debug.StateDump', BOOL),
    ('Debug.StateDumpSeconds', R('i', lo=1, hi=3600, ev=E['ours'] + ': clamped to 1..3600, else 60 (ReadSettings)')),
    ('Debug.StateDumpPause', BOOL),
    ('raw.*', REASON('s', 'the ini file as written by the user (the compare checks equality)')),
]


# ------------------------------------------------------------------ the env evidence (EnvSim, CGameSim, the mission)
def _env():
    """From statedump_rules_env.py (the CGameSim / EnvSim / mission rules)."""
    from statedump_rules_env import env_rules
    return env_rules()


ENV = _env()
for _k, (_id, _r) in enumerate(WORLD):
    if _r is None:
        WORLD[_k] = (_id, ENV.get(_id) or REASON('bifud', 'not yet reviewed against the original (open)') | {'status': 'open'})

KEYS = [k for k, _ in WORLD] + [k for k, _ in INI if k not in dict(WORLD)]
RULES = dict(INI)
RULES.update(dict(WORLD))
ORDER = [k for k, _ in WORLD] + [k for k, _ in INI]


def _pattern(key_id):
    p = re.escape(key_id)
    p = p.replace(re.escape('unit.*.'), r'unit\.(?:L\d+|G\d+\.\d+)\.')
    p = p.replace(re.escape('crew*.'), r'crew\d+\.')
    p = p.replace(re.escape('[*]'), r'\[\d+\]')
    p = p.replace(re.escape('*'), r'.+')
    return re.compile('^' + p + '$')


PATTERNS = [(k, _pattern(k)) for k in ORDER]


def key_id(key):
    """The field id of a dump key (a key that occurs twice has '#n' appended by parse(): dropped here)."""
    key = key.split('#', 1)[0]
    for k, p in PATTERNS:
        if p.match(key):
            return k
    return None


# ------------------------------------------------------------------ renamed keys
# The keys StateDump.cpp wrote before its offset views became the classes' members (2026-12-17, C12 phase 2), with
# the key each one has since: the same field, read the same way (docs/modernization/WP8_STATEDUMP.md "Renamed keys").
# statedump_compare.py's parse() applies the map to every dump it reads, so a dump of an older build compares with
# a newer one key by key (src/tests/cleanup/v3_compare.py compares through statedump_compare.py).  Old ids follow
# the KEYS conventions (`unit.*.` = unit.L<i>. or unit.G<g>.<k>.).  An old key never names a field of the new
# dump: a new key is never an old one.
RENAMES = {
    'env.sim.m820': 'env.sim.precipitation',            # CGameSim::m_precipitation (+0x820)
    'env.sim.m848': 'env.sim.fadeTime',                 # CGameSim::m_fadeTime (+0x848)
    'boat.sub.state390': 'boat.sub.engineMode[0]',      # unit_Submarine::m_Motors.m_nMode[0] (+0x390)
    'boat.sub.state394': 'boat.sub.engineMode[1]',      # unit_Submarine::m_Motors.m_nMode[1] (+0x394)
    'boat.sub.m480': 'boat.sub.airPressure',            # unit_Submarine::m_Air.m_fPressure (+0x480)
    'unit.*.hull.state': 'unit.*.hull.damageType',      # ColisionableObject::m_nDamageType (+0x170)
}
_UNIT = re.compile(r'^(unit\.(?:L\d+|G\d+\.\d+)\.)(.*)$')


def rename_key(key):
    """The current name of a dump key: the key itself, or its new name when an older build wrote it ('#n' kept)."""
    base, sep, n = key.partition('#')
    new = RENAMES.get(base)
    if new is None:
        m = _UNIT.match(base)
        new = m and RENAMES.get('unit.*.' + m.group(2))
        new = new and m.group(1) + new[len('unit.*.'):]
    return new + sep + n if new else key


# ------------------------------------------------------------------ checking a dump
def _num(entry):
    typ, value = entry[0], entry[1]
    return value


def _bits_int(text):
    bits = int(text.rsplit(' ', 1)[-1], 16)
    return struct.unpack('<i', struct.pack('<I', bits))[0]


def check_value(key, entry, rule):
    """[violation text] of one key against its rule."""
    typ, value, text = entry[0], entry[1], entry[2]
    out = []
    if typ not in rule['types']:
        return ['%s: type %s, the rule expects %s' % (key, typ, '/'.join(rule['types']))]
    if rule['status'] in ('reason', 'open'):
        return out
    if rule['bits_int']:
        value = _bits_int(text)
    elif typ in 'fd':
        if rule['finite'] and (math.isnan(value) or math.isinf(value)):
            return ['%s: %s is not finite' % (key, text)]
    if typ in 'fdiub' or rule['bits_int']:
        if rule['enum'] is not None and value not in rule['enum']:
            out.append('%s: %r not in %s' % (key, value, sorted(rule['enum'])))
        lo, hi = rule['lo'], rule['hi']
        if lo is not None and (value < lo or (rule['lo_open'] and value == lo)):
            out.append('%s: %r below %s%r' % (key, value, '(' if rule['lo_open'] else '[', lo))
        if hi is not None and (value > hi or (rule['hi_open'] and value == hi)):
            out.append('%s: %r above %r%s' % (key, value, hi, ')' if rule['hi_open'] else ']'))
        if rule['integer'] and typ in 'fd' and value == value and value != math.floor(value):
            out.append('%s: %r is not a whole number' % (key, value))
    elif typ == 's' and rule['enum'] is not None and value not in rule['enum']:
        out.append('%s: %r not in %s' % (key, value, sorted(rule['enum'])))
    return out


DAYS = [31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]


def _get(entries, key):
    e = entries.get(key)
    return None if e is None else e[1]


def cross_rules(entries):
    """[violation text] of the rules over several keys of one dump."""
    out = []
    g = lambda k: _get(entries, k)  # noqa: E731
    secs = g('meta.seconds')
    t = g('run.time')
    if secs is not None and t is not None and t < secs - 0.005 - 1e-9:
        out.append('run.time: %r before meta.seconds - 0.005 (%r)' % (t, secs))
    for cap, val in (('boat.sub.fuelCapacity', 'boat.sub.fuel'), ('boat.sub.batteryCapacity', 'boat.sub.battery')):
        c, v = g(cap), g(val)
        if c is not None and v is not None and v > c * (1 + 1e-12):
            out.append('%s: %r above %s %r' % (val, v, cap, c))
    y, mo, d = g('env.time.year'), g('env.time.month'), g('env.time.day')
    if y is not None and mo is not None and d is not None and 1 <= mo <= 12:
        leap = y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)
        if d > DAYS[mo - 1] - (1 if mo == 2 and not leap else 0):
            out.append('env.time.day: %d is not a day of %04d-%02d' % (d, y, mo))
    units = set()
    crews = set()
    for k in entries:
        m = re.match(r'^(unit\.(?:L\d+|G\d+\.\d+))\.', k)
        if m:
            units.add(m.group(1))
        m = re.match(r'^(crew\d+)\.', k)
        if m:
            crews.add(m.group(1))
    for u in sorted(units):
        n, w = g(u + '.waypoints'), g(u + '.waypoint')
        if n is not None and w is not None and not (0 <= w <= n or w == 1000000):
            out.append('%s.waypoint: %d outside [0, waypoints = %d] and not 1000000' % (u, w, n))
        hm, hv = g(u + '.hull.max'), g(u + '.hull.value')
        if hm is not None and hv is not None and hv == hv and hv > hm * (1 + 1e-6):
            out.append('%s.hull.value: %r above hull.max %r' % (u, hv, hm))
        m = [g(u + '.' + c) for c in ('m00', 'm01', 'm02', 'm10', 'm11', 'm12', 'm20', 'm21', 'm22')]
        if all(x is not None for x in m) and all(x == x and abs(x) != INF for x in m):
            rows = [m[0:3], m[3:6], m[6:9]]
            err = max(abs(sum(rows[i][k] * rows[j][k] for k in range(3)) - (1.0 if i == j else 0.0))
                      for i in range(3) for j in range(3))
            if err > 1e-3:
                out.append('%s.m00..m22: not orthonormal (max |M M^T - I| = %.3g > 1e-3)' % (u, err))
    for c in sorted(crews):
        h, hp = g(c + '.health'), g(c + '.hitPoints')
        if h == 2 and hp is not None and hp != -1.0:
            out.append('%s.hitPoints: %r for a dead crewman (1.4b writes -1.0, sh3 0x41d969)' % (c, hp))
    for k in _env_cross(entries):
        out.append(k)
    return out


def _env_cross(entries):
    from statedump_rules_env import cross
    return cross(entries, _get)


def check_entries(entries):
    """[violation text] of one parsed dump (statedump_compare.parse's dict)."""
    out = []
    for key, entry in entries.items():
        kid = key_id(key)
        if kid is None:
            out.append('%s: no rule (a key StateDump.cpp writes that statedump_rules.py does not know)' % key)
            continue
        out += check_value(key, entry, RULES[kid])
    return out + cross_rules(entries)


def status_rows(where):
    """The status rows of the fields list: (id, status, where, note)."""
    rows = []
    for k in KEYS:
        r = RULES[k]
        if r['status'] == 'invariant':
            what = []
            if r['enum'] is not None:
                what.append('in %s' % sorted(r['enum']))
            if r['lo'] is not None or r['hi'] is not None:
                what.append('%s%s, %s%s' % ('(' if r['lo_open'] else '[', r['lo'] if r['lo'] is not None else '-inf',
                                           r['hi'] if r['hi'] is not None else 'inf', ')' if r['hi_open'] else ']'))
            if r['finite'] and 'f' in r['types'] or 'd' in r['types'] and r['finite']:
                what.append('finite')
            note = '; '.join(what) + ('. ' if what else '') + ('evidence: ' + r['ev'] if r['ev'] else '')
            if r['note']:
                note += ' (' + r['note'] + ')'
            rows.append((k, 'invariant', where, note.replace('\t', ' ')))
        else:
            rows.append((k, r['status'], '', (r['note'] or '').replace('\t', ' ')))
    return rows
