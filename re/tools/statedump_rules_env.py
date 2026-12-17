r"""statedump_rules_env.py: the rules of StateDump's environment keys (CGameSim's clock and fog, the mission's
weather, CMisUnitsConfig, EnvSim's SEnvMgr); part of statedump_rules.py (which imports env_rules and cross).

Evidence from the 1.4b originals (sh3.exe.vanilla, the 1.4b EnvSim.act / Utils.dll / MissionEngine.dll / SimData.dll)
and the shipped data, 2026-12-15.  The dump is written after StateDumpSeconds of game time in a single-player game
(StateDumpLoadBegin: modes 0 / 3 only), so a rule must also hold before EnvSim's first weather change (up to 96
game hours after the load): those keys get the union of the mission data's range and the post-change range.
"""
import math
import struct


def _f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def env_rules():
    from statedump_rules import R, FIN, REASON
    G = 'sh3 CGameSim: '
    N = 'EnvSim SEnvMgr: '
    MIS = ('CMission::Load (SimData 0x1000aa20) does not clamp; the shipped .mis values and RandomWeather\'s '
           '(EnvSim 0x10009b44..0x10009bef) outputs: ')
    PI2 = math.pi / 2 * (1 + 1e-6)
    return {
        'env.time.year': REASON('i', '1.4b does not bound the year (CMission::Load has no compare; data 1939..1945)'),
        'env.time.month': R('i', lo=1, hi=12, ev=G + 'every writer converts through SystemTimeToFileTime / '
                            'FileTimeToSystemTime (Action 0x4d752b..0x4d7566, LoadScene 0x4d8188)'),
        'env.time.day': R('i', lo=1, hi=31, ev=G + 'as month (cross rule: a day of the month)'),
        'env.time.hour': R('i', lo=0, hi=23, ev=G + 'as month'),
        'env.time.minute': R('i', lo=0, hi=59, ev=G + 'as month'),
        'env.time.second': R('i', lo=0, hi=59, ev=G + 'as month'),
        'env.time.ms': R('i', lo=0, hi=999, ev=G + 'as month'),
        'env.sim.seconds': R('f', lo=0.0, ev=G + 'seconds into the game hour: one `-= 3600` when above (0x4d74f6), so '
                             'one frame longer than 3600 game seconds leaves it above 3600'),
        'env.sim.hours': R('f', lo=0.0, integer=True, ev=G + 'hours since the scene load: += 1.0 on each wrap '
                           '(0x4d7515), never wrapped', note='not the time of day; no upper bound'),
        'env.sim.precipitation': R('f', lo=0.0, hi=1.0, ev='the rain intensity: targets precipitation * 0.5 with precipitation '
                          'clamped 0..2 (EnvSim 0x1000df3f); Init (0x1000d54f) takes the mission Precip (data 0..1)',
                          note='Init takes the mission value unclamped'),
        'env.sim.fadeTime': R('f', lo=0.0, hi=3.0, ev=G + 'a fade timer set to 3.0 / 0.8 (0x4d88f8, 0x4d8ff5) and counted '
                          'down to 0 (0x4d71ed..0x4d720a)'),
        'env.tc': R('f', lo=0.0, ev='Utils m_fCompr: doubled up to the configured maximum, halved, or limited '
                    '(DoCommand 0x10006500); SetCompr clamps the config to >= 0 (0x100064b0)',
                    note='the upper bound is main.cfg\'s Maximum (1024 in vanilla)'),
        'env.fog.above.start': R('f', lo=-1.0, hi=1.0, ev=G + '0.3 before EnvSim, then FogTable::GetRange '
                                 '(EnvSim 0x10003bc0) between scene.dat\'s FogDistances (-0.03 .. 0) (cross: <= end)',
                                 note='data: scene.dat'),
        'env.fog.above.end': R('f', lo=0.0, hi=1.0, lo_open=True, ev=G + '1.0 before EnvSim, then 0.04 .. 0.9 '
                               '(scene.dat FogDistances ZMax)', note='data: scene.dat'),
        'env.fog.above.color': REASON('u', 'a colour: any 32-bit value'),
        'env.fog.under.start': R('f', lo=-1.0, hi=1.0, ev=G + 'scene.dat underwater fog / 1000 (-0.004; 0x4d7072) '
                                 '(cross: <= end)', note='data: scene.dat'),
        'env.fog.under.end': R('f', lo=0.0, hi=1.0, lo_open=True, ev=G + 'scene.dat underwater fog / 1000 (0.018)',
                               note='data: scene.dat'),
        'env.fog.under.color': REASON('u', 'a colour: any 32-bit value'),
        'env.fog.distance': R('f', lo=0.0, lo_open=True, ev=G + 'scene.dat EnvData Camera ZMax (1000), the only '
                              'writers 0x4d7034 / 0x4d7113', note='data: scene.dat'),
        'env.sea.windSpeed': FIN(note='finite only: EnvSim\'s wind speed, the mission\'s raw value until the first '
                                 'weather change'),
        'env.sea.windDir[*]': R('f', lo=-1.0 - 1e-6, hi=1.0 + 1e-6, ev='EnvSim UpdateWaves (0x10009520..0x10009564): '
                                '(sin, 0, cos) of the heading + 180; EnvData (0.7, -, 0.7) before'),
        'env.mission.fog': R('i', lo=0, hi=3, ev=MIS + 'data 0..2, RandomWeather 0..3 (0x1000e059)'),
        'env.mission.fogRand': R('i', lo=0, hi=2, ev=MIS + 'data 0..1, RandomWeather 2'),
        'env.mission.clouds': R('i', lo=0, hi=2, ev=MIS + 'data 0..2, RandomWeather 0..2 (0x10009b94)'),
        'env.mission.cloudsRand': R('i', lo=0, hi=2, ev=MIS + 'data 0..2, RandomWeather 2'),
        'env.mission.precip': R('i', lo=0, hi=2, ev=MIS + 'data 0..1, RandomWeather 0..2 (0x10009ba8)'),
        'env.mission.precipRand': R('i', lo=0, hi=2, ev=MIS + 'data 0..1, RandomWeather 2'),
        'env.mission.windHeading': REASON('i', 'never modified in single player: the mission\'s value, unbounded '
                                          '(data 0..135)'),
        'env.mission.windSpeed': FIN(note='finite only: the mission\'s value, unbounded (data 2..12)'),
        'env.mission.windRand': R('i', lo=0, hi=2, ev=MIS + 'data 0..2, RandomWeather 2'),
        'env.mission.weatherInterval': R('i', lo=2, hi=96, ev=MIS + 'data 2..8, RandomWeather trunc(max(0.1, 1 - w) '
                                         '* 96) in 9..96'),
        'env.mission.seaType': REASON('i', 'never modified: the mission\'s value (data 0 / 80)'),
        'mission.date': R('i', lo=0, ev='yyyymmdd of the MissionEngine clock (FileTime conversions, MissionEngine '
                          '0x10001240..0x10001312; copied at sh3 0x4bbac0) (cross rule: a valid date)'),
        'mission.time': R('i', lo=0, hi=2359, ev='hhmm of the MissionEngine clock (cross rule: mm < 60)'),
        'mission.logicTimer': R('f', lo=0.0, hi=91.0, hi_open=True, ev='while (t >= 91) t -= 91 (sh3 0x4bbc70..0x4bbcb1)'),
        'mission.radioSteps': R('i', lo=0, hi=20, ev='decremented, reset to 20 (sh3 0x4c95ae / 0x4c95c8)'),
        'mission.airSteps': R('i', lo=0, ev='decremented, reset to AirStrike.cfg\'s Logic Steps Between Air Sessions '
                              '(sh3 0x4bf4ff..0x4bf524)', note='upper bound from data'),
        'mission.crewFit': R('i', lo=0, hi=242, ev='CountCrewGrades (sh3 0x440180, called at 0x4bad8e / 0x4d8227) '
                             'stores the crew counts by health 0 / 1 / 2 at +0x6c / +0x70 / +0x74: the fit men',
                             note='labelled mission.campaignDay until 2026-12-16 (TEST_DECISIONS item 8)'),
        'mission.crewWounded': R('i', lo=0, hi=242, ev='a crew count (as mission.crewFit): the wounded',
                                 note='was mission.campaignMonth'),
        'mission.crewLost': R('i', lo=0, hi=242, ev='a crew count (as mission.crewFit): the lost',
                              note='was mission.campaignYear'),
        'env.envsim.time': R('f', lo=0.0, hi=86400.0, ev=N + 'GMT seconds of the day, wrapped when above 86400 '
                             '(UpdateTime 0x10008935)'),
        'env.envsim.date.year': REASON('i', 'not bounded (the mission\'s year)'),
        'env.envsim.date.month': R('i', lo=1, hi=12, ev=N + 'NextDay / PrevDay with a month table (0x10006160)'),
        'env.envsim.date.day': R('i', lo=1, hi=31, ev=N + 'as month'),
        'env.envsim.date.hour': R('i', lo=0, hi=24, ev=N + 'SetTime(time) by truncation (0x10006230): 24 only at 86400'),
        'env.envsim.date.minute': R('i', lo=0, hi=60, ev=N + 'SetTime by truncation (a float edge may give 60)'),
        'env.envsim.date.second': R('i', lo=0, hi=60, ev=N + 'SetTime by truncation'),
        'env.envsim.date.zone': R('i', enum={0}, ev=N + 'Init calls SetZone(0) (0x1000d08e)'),
        'env.envsim.sunAltitude': R('f', lo=-PI2, hi=PI2, ev=N + 'asin (_CIasin 0x100079e2) * SunAltitudeAngleScale '
                                    '(1.0 in scene.dat), radians', note='data: scene.dat'),
        'env.envsim.sunAzimuth': R('f', lo=0.0, hi=2 * math.pi * (1 + 1e-6), ev=N + 'a - floor(a / 2 pi) 2 pi '
                                   '(0x10007c93), radians'),
        'env.envsim.moonAltitude': R('f', lo=-PI2, hi=PI2, ev=N + 'asin, radians (HorizontalCoords)'),
        'env.envsim.dayFraction': R('f', lo=0.0, hi=1.0, hi_open=True, ev=N + 'x - trunc(x) (0x10007790), the lunar '
                                    'phase (dates after 1922)', note='the moon phase, not the time of day'),
        'env.envsim.sunLight': R('f', lo=0.0, hi=1.0, ev=N + '0x10008ba2..0x10008c2b, LightOverHorizon clamped 0..1 '
                                 'in Init'),
        'env.envsim.weatherTimer': R('f', lo=0.0, hi=96 * 3600.0 * 1.01, ev=N + 'counts to the period interval * 3600 '
                                     '<= 345600 (0x1000dc9e..0x1000dcc4), reset in Init'),
        'env.envsim.fog': R('i', lo=0, hi=3, ev=N + 'written only in Init (0x1000d3e1..0x1000d425): 0..1 or 1..3'),
        'env.envsim.clouds': R('i', lo=0, hi=2, ev=N + 'Init copies the mission\'s Clouds (data 0..2), a weather change '
                               'gives 0..2 (0x1000dea0)'),
        'env.envsim.precipitation': R('i', lo=0, hi=2, ev=N + 'the mission\'s Precip (data 0..1) or 0..2 after a change '
                                      '(0x1000df3f)'),
        'env.envsim.windHeading': R('f', lo=0.0, hi=360.0, ev=N + 'Init: the mission\'s integer WindHeading (data '
                                    '0..135); updates wrap to [0, 360) (0x1000e5bb..0x1000e61a)',
                                    note='the Init value is data'),
        'env.envsim.windSpeed': R('f', lo=0.0, hi=15.0, ev=N + 'Init: the mission\'s WindSpeed (data 2..12); updates '
                                  'clamp to [minWind, maxWind = 15] (0x1000e65d..0x1000e6c5)',
                                  note='the Init value is data'),
        'env.envsim.windHeadingTarget': R('f', lo=0.0, hi=360.0, ev=N + '[0, 360] after a change (0x1000ddf3..)',
                                          note='likely before the first change'),
        'env.envsim.windSpeedTarget': R('f', lo=0.0, hi=15.0, ev=N + '[0.45, 15] after a change (0x1000dd99..ddd7, '
                                        '0x1000df6e)', note='likely before the first change'),
        'env.envsim.minWind': R('f', enum={_f32(0.45), _f32(7.5)}, ev=N + 'constants 0.45 / 7.5 (0x10009bf7, Init '
                                '0x1000d6c4)'),
        'env.envsim.maxWind': R('f', enum={_f32(15.0)}, ev=N + 'constant 15 (0x10009c28)'),
        'env.envsim.season': R('f', lo=0.0, hi=1.0, ev=N + '0x10009a0a..0x10009a92: 0 at the solstices, 1 at the '
                               'equinoxes'),
        'env.envsim.lon': FIN(note='finite only: the player\'s x scene coordinate (RandomWeather 0x100099ec), not an '
                              'angle; StateDump mislabels it'),
        'env.envsim.lat': FIN(note='finite only: the player\'s z scene coordinate, not an angle'),
        'env.envsim.genTimer': R('f', lo=0.0, hi=10.0, ev=N + '0x1000e3d9..0x1000e401'),
    }


def cross(entries, get):
    out = []
    g = lambda k: get(entries, k)  # noqa: E731
    for w in ('above', 'under'):
        s, e = g('env.fog.%s.start' % w), g('env.fog.%s.end' % w)
        if s is not None and e is not None and not s <= e:
            out.append('env.fog.%s: start %r above end %r' % (w, s, e))
    d = g('mission.date')
    if d is not None:
        y, m, day = d // 10000, d // 100 % 100, d % 100
        if not (1 <= m <= 12 and 1 <= day <= 31):
            out.append('mission.date: %d is not yyyymmdd' % d)
    t = g('mission.time')
    if t is not None and not (t % 100 < 60):
        out.append('mission.time: %d is not hhmm' % t)
    return out
