r"""x_weather.py: the EnvSim weather cycle of the differential-function harness (STAGE3A_WORKPLAN 6.3b, item 4).

drv_weather.cpp (built once by VS2022) runs against both builds' images: SEnvMgr::RandomWeather on 20,000 random
positions / dates / seeds, and the frame loop of EnvSim::Action (SEnvMgr::UpdateTime + SEnvMgr::Animate: the
master's weather timer, the weather change and its draws, the wind turning to its target, UpdateWaves, the fog
blend, GlobalWind::SetWind) at dt 1/30 s (12 h), 1 s (3 days) and 10 s (20 days) under the vanilla rules and the
three community-patch weather variants (H.sie bad weather + random first period, Stiebler's foggy storms,
OneAlex's 18-hour cycle), plus one vanilla run from 1 October, with Kernel's RandomSeed set to the same seed in
both builds.  Tables:
  weather.RandomWeather     one call per row (inputs x, z, seed, month, day)
  weather.cycle <run>       iterated, every 1/1500 of the run: clock, weather, wind (degrees, m/s), timer
  weather.unit <run>        the same frames: season, storm, fog blend, unit vectors, the sea's parameters
  weather.changes <run>     one row per weather change: its frame, the new weather, the timer overshoot
  weather.sea <run>         one row per IEnvWaveSurface::Rebuild (UpdateWaves' 0.1 harmonics hysteresis)
"""
import os

SIDE = 'env'
R_TEMP = ('VC7.1 keeps float temporaries in x87 registers, VS2022 /fp:precise rounds each named float '
          '(STAGE3A_WORKPLAN 6.3)')
RUNS = ['vanilla 30Hz 12h', 'vanilla 1s 3d', 'vanilla 10s 20d', 'hsie 30Hz 12h', 'hsie 1s 3d', 'hsie 10s 20d',
        'stiebler 30Hz 12h', 'stiebler 1s 3d', 'stiebler 10s 20d', 'onealex 30Hz 12h', 'onealex 1s 3d',
        'onealex 10s 20d', 'vanilla 10s 1 Oct']
R_HOURS = ('RandomWeather: the weather period (int)(max(0.1, 1 - w) * 96) hours on 1 April / 1 October (latitude '
           '>= 20) and 1 July (south): the year position (month - 1) * 30.5 + day - 1 = 91.5 / 274.5 / 183 times '
           '0.0054644807f is exactly 0.5 / 1.5 / 1.0 when rounded to float (VS2022), 1 ulp off in the 64-bit x87 '
           'product VC7.1 keeps; so w = 0.50000006 / 5.5e-8 and h = 47.9999943 / 95.9999947 (VC7.1: 47 / 95) '
           'against exactly 48 / 96 (VS2022: 48 / 96).  Margin 5.7e-6 h (0.02 s) below the integer; ' + R_TEMP)
R_OCT = ('the consequence of the RandomWeather hours flip (weather.RandomWeather): the run starts on 1 October with '
         'the timer at 46.5 h; the period is 47 h in VC7.1, 48 h in VS2022, so VC7.1 changes the weather at frame '
         '180 (00:30), VS2022 at frame 540 (01:30); the weather change draws from the generator RandomWeather '
         're-seeds every frame, so every later weather (timing, clouds, rain, fog, wind) differs between the builds')
R_SEA = ('UpdateWaves rebuilds the large waves when |harmonics - stored| > 0.1f; with this run\'s fixed dt the wind '
         'speed steps by 0.05 m/s per frame and the interpolated harmonics by exactly 0.025, so the difference hits '
         'exactly 0.1 in real arithmetic: VS2022 rounds harm to float (|diff| = 0.1 - 9.5e-8 <= 0.1f, no rebuild), '
         'VC7.1 compares the 64-bit harm (> 0.1f): one frame earlier, and the rebuild frames stay offset by a frame '
         'or a few after it (the stored value differs by 0.025 until the next rebuild).  Margin 9.5e-8 (1 ulp of the '
         'stored value); visual only (the wave surface), no other state reads it; ' + R_TEMP)
BUDGET = {
    'weather.RandomWeather': ({'flips': 120, 'scale_ulp': 4}, R_HOURS),
}
for r in RUNS:
    BUDGET['weather.cycle ' + r] = ({'scale_ulp': 4}, 'the clock, the weather and the wind targets: <= 2 ulps of the '
                                    "column's range (headings 3e-5 deg, the timer 0.03 s at 3e5 s; m_fTime after "
                                    'midnight: UpdateTime\'s m_fTime = t - 86400 from the 64-bit t in VC7.1, '
                                    '<= 0.0044 s); ' + R_TEMP)
    BUDGET['weather.unit ' + r] = ({'abs': 5e-7}, 'values <= ~6 (season s = 1 - 2|yr - 0.5|, storm, fog blend, unit '
                                   'vectors near 0: raw ulps meaningless): <= 4 ulps of 1.0; ' + R_TEMP)
    BUDGET['weather.changes ' + r] = ({'abs': 0.004}, 'the change frames and the new weather equal; target heading '
                                      '/ speed <= 1 ulp; timer_after (the overshoot t - period, the margin of the '
                                      'timer test) <= 0.002 s: VC7.1 subtracts the period from the 64-bit t; ' + R_TEMP)
for r in ('vanilla 1s 3d', 'hsie 1s 3d', 'stiebler 1s 3d'):
    BUDGET['weather.sea ' + r] = ({'flips': 512, 'abs': 16.0}, R_SEA)
for t in ('cycle', 'unit', 'changes', 'sea'):
    BUDGET['weather.%s vanilla 10s 1 Oct' % t] = ({'flips': 10 ** 6, 'abs': float('inf')}, R_OCT)


def run(ctx):
    exe = ctx.build_driver('drv_weather.cpp')
    syms = ['Kernel!?RandomSeed@@YAXI@Z', 'Kernel!?Random32@@YAIXZ',
            'EnvSim!?UpdateTime@SEnvMgr@@QAE_NM@Z', 'EnvSim!?Animate@SEnvMgr@@QAEXM@Z',
            'EnvSim!?RandomWeather@SEnvMgr@@QAEXNNI@Z', 'EnvSim!?s_vWind@GlobalWind@@2PAMA',
            'EnvSim!?g_cpEnvSim@@3UCPEnvSimGate@@A', 'MessageNet!?g_defMessenger@MsgNet@@3UCDefaultMessenger@1@A']
    dirs = {}
    for side in ('v71', 'vs'):
        dirs[side] = ctx.run_driver(exe, side, syms, os.path.join(ctx.out, 'res_weather_' + side),
                                    ['quick'] if ctx.quick else [])
    return [dirs]
