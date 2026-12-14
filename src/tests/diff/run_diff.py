r"""run_diff.py [--quick] [--out DIR] [--no-images] [--rebuild-images] [--samples N] [--seed S] [--json F]:
the differential-function harness of stage 3a (docs/modernization/STAGE3A_WORKPLAN.md 6.3, WP8 item 3).

The same game code is built by both compilers and run on the same inputs; the outputs are compared under the
pass rule of 6.3: integer, bool and enum outputs (and the branch taken) equal; floats within a per-function ulp
budget (4 ulp, exceptions in BUDGET with their reason); iterated functions report the drift growth.

Two sides:
 1. exe side (diffexe.exe, t_cp.cpp / t_crt.cpp): the community-patch calculators (CommunityPatches/*Calc.cpp,
    compiled with their own sh3.exe TU settings: VC7.1 = build.json flags + CP_ENABLED MOD_ENABLED STAB_EXE
    STAB_ENABLED against MSVCR71; VS2022 = the 3a flags of vs\props\sh3.common.props + the generated project's
    settings (vs\gen_projects.py) against the UCRT, with vs\shared\ftol_compat.cpp) and the CRT behaviours:
    ftol_compat's six helpers against VC7.1's _ftol2, the casts as compiled, the math functions as compiled
    (SSE2 on = the shipped state, at _PC_64 and _PC_53, and SSE2 off = the asin / acos wrapper fix of 3.2), atof
    on every numeric token of the game data files (the Steam game's data and GWX\data, read only), qsort with
    equal keys, rand.
 2. image side (imgdrv.exe, img_cases.py): the real images of both builds (VC7.1: re\tools\build_all_dlls.py;
    VS2022: build_vs.cmd), loaded by one driver built once, functions called by their .map addresses: Kernel.dll's
    exported math (Math.cpp, the transforms, fastsin, Random32), EnvSim.act's time / sun / moon / stars
    (SEnvMgr.cpp), GlobalWind::SetWind, SEnvMgr::UpdateTime iterated at fixed dt, SH3Sim.act's TDC
    (wpn_SubTorpedoSys::SolveTDC).

 3. the 6.3b targets (EXTRA: x_mission, x_motion, x_sensors, x_weather, x_crewai; STAGE3A_WORKPLAN "6.3b
    results"): typed drivers (drv_*.cpp on drvcore.h, built once by VS2022 and run on both builds' images) or test
    programs compiled by both compilers; their diffrec.h tables are compared as the exe side's.
    --targets LIST picks them ("none": none), --no-base skips sides 1 and 2.

Stored columns (the cleanup, docs/cleanup/CLEANUP_WORKPLAN.md section 1 and 5):
 --save-ref SIDE DIR  after the run, stores the SIDE column ('v71' or 'vs') of every comparison in DIR (exe-side
                      tables, the image cases' outputs, each target's tables) with ref.json (seed, sizes, commit).
 --ref DIR            puts the stored column in place of the VC7.1 column of every comparison (VC7.1 is still built
                      and run, its results are not used). A frozen VC7.1 column = the 1.4b reference after the
                      cleanup starts; a stored VS2022 column = the cleanup's baseline.
 --exact              zero tolerance (V2): every float bit and every discrete value equal; no budget, no known
                      differences. Used with --ref of a stored VS2022 column.
 The targets' own evidence printouts (margins, mechanism, sensor judgements) still use the live VC7.1 run; only
 the compared tables come from the stored column.

Output: a table per function (samples, max ulp, max abs difference, discrete mismatches, verdict) and
OUT\results.json.  Everything is built into OUT (default build\wp8_diff); the game folders are only read.
Exit status 0 when no function FAILs.
"""
import argparse
import filecmp
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
sys.path.insert(0, os.path.join(REPO, 'vs'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import vs2022  # noqa: E402
import vs_toolset  # noqa: E402
import gen_projects  # noqa: E402
import img_cases  # noqa: E402

SRC3 = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
CP = os.path.join(SRC3, 'CommunityPatches')
CP_TUS = ['CPHsieCoreCalc.cpp', 'CPHsieCrewCalc.cpp', 'CPHsieSensorsCalc.cpp', 'CPStieblerCmdCalc.cpp',
          'CPStieblerSimCalc.cpp', 'CPWolfpackCalc.cpp', 'CPPatrolGridCalc.cpp', 'CPHsieRadioCalc.cpp']
TEST_TUS = ['exe_main.cpp', 't_cp.cpp', 't_crt.cpp']
GAME = os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3')
DATA_DIRS = [os.path.join(GAME, 'data'), os.path.join(REPO, 'GWX', 'data')]
NUMERIC = re.compile(rb'^[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?$')
VC7LIB = toolpaths.VC7LIB
# the images of the image side, in load order (recipe key, VS2022 project / file)
IMAGES = [('kernel', 'Kernel.dll'), ('property', 'property.dll'), ('messagenet', 'MessageNet.dll'),
          ('filemanager', 'FileManager.dll'), ('simdata', 'SimData.dll'), ('utils', 'Utils.dll'),
          ('drawlib', 'DrawLib.dll'), ('envsim', 'EnvSim.act'), ('sh3sim', 'SH3Sim.act'),
          ('missionengine', 'MissionEngine.dll')]
# the 6.3b targets (STAGE3A_WORKPLAN "6.3b results"): one module per target, x_<name>.py in this folder.  Each has
# run(ctx) -> [{'v71': folder, 'vs': folder}, ...] (folders of diffrec.h tables, compared as the exe side's) and
# may have BUDGET (merged into BUDGET below; a budget may hold 'flips': n, the discrete flips that the module
# explains with their margins in the reason) and KNOWN_DIFF.
EXTRA = ['x_mission', 'x_motion', 'x_sensors', 'x_weather', 'x_crewai']

DEFAULT_ULP = 4
# Per-function exceptions to the 4-ulp budget, from the measured runs (STAGE3A_WORKPLAN 6.3 results):
# name -> (budget, reason).  A budget is {'ulp': n} (raw ulps of the result), {'scale_ulp': n} (|a - b| in ulps
# of the largest magnitude the output column takes: for results that are differences of nearly equal terms, where
# the result's own ulp says nothing), {'abs': x} or {'rel': x}.  The budgets are the measured maxima rounded up.
R_TEMP = ('VC7.1 keeps float temporaries and named float locals in x87 registers (64-bit mantissa); VS2022 '
          '/fp:precise rounds each named float to 24 bits; the result is a difference of nearly equal terms')
BUDGET = {
    'cp.OxygenTickOf (iterated)': ({'scale_ulp': 20}, 'the per-tick O2 use x = rate * crew / crewMax * activity is a '
                                   'float local (rounded by VS2022, 64-bit in VC7.1) summed into the deficit; '
                                   'drift constant (x1.00), message ticks equal'),
    'cp.Sensors misc': ({'scale_ulp': 4}, 'DiveWaitMinutesOf(-60) = -60/60 + 1: VC7.1 -5.2e-8 (the quotient '
                        'unrounded), VS2022 0.0; ' + R_TEMP),
    'cp.Stiebler Sim': ({'scale_ulp': 1}, 'FidoHullAfterHitOf: float hit = 0.75f * full; ' + R_TEMP),
    'cp.Wolfpack geometry': ({'abs': 0.02}, 'PlaceOneOf: float rad = bearing * 0.0174533f is rounded to 24 bits by '
                             'VS2022 (64-bit in VC7.1); sin(rad) * dist moves the placed boat by <= 1.4 cm at 30 km'),
    'VectorInverseTransform': ({'scale_ulp': 4}, R_TEMP + ' (K7 3a column)'),
    'Reflect': ({'scale_ulp': 4}, R_TEMP),
    'ComputeFaceNormal': ({'scale_ulp': 4}, R_TEMP),
    'QuatToMatrix': ({'scale_ulp': 4}, R_TEMP),
    'GetBezierCoefs': ({'scale_ulp': 4}, R_TEMP),
    'Transform3D::SetRotation': ({'scale_ulp': 4}, R_TEMP),
    'sBiCubicEvaluator::SetTriangle': ({'scale_ulp': 4}, R_TEMP),
    'sBiCubicEvaluator::EvalY': ({'scale_ulp': 4}, R_TEMP),
    'GetMatrix': ({'scale_ulp': 32}, 'cross products of nearly parallel random input vectors, then normalised '
                  '(ill-conditioned: a 1-ulp change of a short cross product is amplified by the normalisation); '
                  + R_TEMP),
    'fastsin': ({'scale_ulp': 16}, 'SinLookup is inlined: VC7.1 passes fabs(a) * 512 / 2pi + 512 unrounded, VS2022 '
                'rounds the float argument to 24 bits, so the interpolation fraction moves by up to 2^-17; '
                '<= 7.4e-7 absolute, below the table interpolation error itself'),
    'fastcos': ({'scale_ulp': 16}, 'as fastsin'),
    'VersorAngleToQuat': ({'scale_ulp': 16}, 'fastsin / fastcos (above)'),
    'DayFraction': ({'abs': 1e-11}, "VC7.1 uses JulianDay()'s ST0 result (64-bit) unrounded, VS2022 rounds the "
                    'double return value; (JD - 2423407) / 29.5306 cancels 7 digits: <= 7.9e-12 of a lunation (20 us)'),
    'MoonEquatorial': ({'scale_ulp': 32}, 'double locals: 64-bit x87 intermediates in VC7.1, rounded to 53 bits by '
                       'VS2022; <= 1.8e-15 rad'),
    'HorizontalCoords': ({'scale_ulp': 4}, R_TEMP + ' (az near 0 / 2pi)'),
    'SunHorizontal': ({'scale_ulp': 4}, R_TEMP + ' (alt / az through HorizontalCoords)'),
    'MoonHorizontal': ({'scale_ulp': 4}, R_TEMP + ' (alt / az through HorizontalCoords)'),
    'GlobalWind::SetWind': ({'scale_ulp': 8}, 'a = (heading + 180) * 0.017453292f is a float local (rounded by '
                            'VS2022); cos / sin of it near zero crossings; <= 4.9e-7 of a unit vector'),
    'StarPositions': ({'scale_ulp': 8}, R_TEMP + ' (float lst / cH / az; positions on the dome, <= 2.3 mm at 5 km)'),
    'SEnvMgr::UpdateTime (dt 0.01)': ({'abs': 0.003}, 'time and date equal on every call; the sun / moon dome '
                                      'positions follow SunHorizontal / MoonHorizontal (<= 2 scale ulps of the '
                                      'angles) times the radius; drift flat'),
    'SEnvMgr::UpdateTime (dt 1)': ({'abs': 0.003}, 'as dt 0.01'),
    'SEnvMgr::UpdateTime (dt 8)': ({'abs': 0.003}, 'as dt 0.01'),
    'SEnvMgr::UpdateTime (dt 0.0333333)': ({'abs': 0.003}, 'as dt 0.01'),
    'wpn_SubTorpedoSys::SolveTDC (TDC)': ({'rel': 1e-3}, 'gyro angles <= 3.3e-5 rad (0.002 deg); run times <= 0.031 s '
                                      'for run times below 3000 s, up to 3e-4 relative only in the degenerate '
                                      'random cases (torpedo barely faster than the closing target: 1 / a huge, '
                                      'run times of days); ' + R_TEMP),
}
# Real differences of behaviour found by the harness: reported (STAGE3A_WORKPLAN 6.3 results), not fixed here.
KNOWN_DIFF = {
    'cc.literal -0.0 (no game site)': 'VC7.1 folds a -0.0 / -0.0f literal to +0.0 (data and code); VS2022 keeps '
                                      'the sign.  No game source has such a literal',
    'crt.ftol helpers on 64-bit ST0 values': 'VC7.1 _ftol2 (round, then correct) returns the indefinite '
        '0x8000000000000000 for an ST0 value of exactly 2^63 - 0.5 or -2^63 + 0.5 (representable only at 64-bit '
        'precision); ftol_compat truncates them to 0x7fffffffffffffff / 0x8000000000000001 (the low dword: 0 against '
        '-1 / 1 for an (int) cast).  Every other value equal',
    'crt.casts as compiled': 'the same ftol case: (int)(xf + 0.5f) with xf = -2^63 (VC7.1 0, VS2022 1)',
}
# STAGE3_PLAN 3b (/arch:SSE2): a double -> int conversion out of the int range.  VC7.1 (_ftol2, fistp m64) keeps the
# low dword, SSE2's cvttsd2si / cvtsd2si gives the indefinite 0x80000000.  Checked over the whole 2026-12-08 run:
# every differing row has an input beyond +-2^31 (RoundNearestEven 8593, RangeRoundOf 1120, WatchOfficerRangeOf
# 2797, InRangeOf 1601 rainX2 + 519 windInt); in range every row is equal.  No game value gets near 2^31 (ranges in
# metres, rain and wind of a few units); H.sie's own fistp gives the indefinite as SSE2 does.
_R_OOR = ('out of the int range only (STAGE3_PLAN 3b): VC7.1 keeps the low dword, SSE2 the indefinite 0x80000000; '
          'every differing row has |input| >= 2^31, every in-range row is equal; no game value gets there')
KNOWN_DIFF.update({
    'cp.RoundNearestEven': _R_OOR,
    'cp.RangeRoundOf': _R_OOR + ' (RoundNearestEven of x and x / step)',
    'cp.WatchOfficerRangeOf': _R_OOR + ' (hundreds x 100 through RangeRoundOf)',
    'cp.InRangeOf': _R_OOR + ' (rainX2 = (int)(rain * 2), windInt = (int)wind)',
})

# STAGE3_PLAN 3b: the budgets of the SSE2 build (the user's decision 2026-12-08: the SSE2 float semantics accepted,
# its drift left as it is).  Measured over the full run of 2026-12-08 (b52efa6f) and rounded up; merged INTO a
# table's budget above / from its module (keys replaced, the rest kept: a module's flips stay), the reason appended.
# Where the drift is amplified (cancellation, threshold flips, iteration), STAGE3_PLAN lists where double
# intermediates would go if play diverges too much.
_R_SSE2 = ('3b /arch:SSE2: every float operation rounded to 24 bits where VC7.1 kept 64-bit x87 temporaries')
_R_K = _R_SSE2 + ' (Kernel math: 1 ulp of the column, a few where a difference of nearly equal terms)'
_R_CRT = ('3b: the VS2022 side is our musl libm (sh3libm), the VC7.1 side MSVCR71\'s x87 code: both within an ulp of '
          'the true value but not the same ulp; tan grows near its poles')
_R_ASTRO = _R_SSE2 + ' and musl\'s sin / cos (double terms: x87 64-bit against 53-bit; absolute values tiny)'
_R_ME = (_R_SSE2 + ': on route the update rounds each float (STAGE3A 6.3 5.: aircraft <= 0.7 m); bounded, '
         'no discrete change')
_R_SIM = _R_SSE2 + ' (motion: grows polynomially through the sea-grid cell flips of STAGE3A 6.3, no divergence)'
_R_WX = ('3b: the wind steps by 0.5 (the fog / sea values that follow it with it) one sample earlier or later at a '
         'timer threshold (STAGE3A 6.3 flips 3-4); always single rows, equal again the next row; the weather '
         'changes identical')
BUDGET_3B = {
    'cp.AtLeastOnceOf': ({'scale_ulp': 1}, _R_SSE2 + ': 1 - pow(1 - p, n), <= 1.1e-16 absolute'),
    'cp.Diesel': ({'scale_ulp': 32}, _R_SSE2 + ': <= 1.1e-16 absolute'),
    'cp.NightFactorOf': ({'scale_ulp': 1}, _R_SSE2),
    'crt.cos': ({'scale_ulp': 2}, _R_CRT),
    'crt.cos (SSE2 off)': ({'scale_ulp': 2}, _R_CRT),
    'crt.cos@pc53': ({'scale_ulp': 2}, _R_CRT),
    'crt.sin': ({'scale_ulp': 2}, _R_CRT),
    'crt.sin (SSE2 off)': ({'scale_ulp': 2}, _R_CRT),
    'crt.sin@pc53': ({'scale_ulp': 2}, _R_CRT),
    'crt.tan': ({'rel': 1e-11}, _R_CRT),
    'crt.tan (SSE2 off)': ({'rel': 1e-13}, _R_CRT),
    'crt.tan@pc53': ({'rel': 1e-13}, _R_CRT),
    'crt.exp@pc53': ({'rel': 1e-14}, _R_CRT),
    'MatrixProduct': ({'scale_ulp': 2}, _R_K),
    'MatrixProductWithTranspose': ({'scale_ulp': 2}, _R_K),
    'VectorInverseRotate': ({'scale_ulp': 2}, _R_K),
    'VectorialProduct': ({'scale_ulp': 2}, _R_K),
    'PointProjectionOnLine': ({'scale_ulp': 2}, _R_K),
    'GetLineFrom2Points': ({'scale_ulp': 2}, _R_K),
    'QuatProduct': ({'scale_ulp': 2}, _R_K),
    'GetDefBezierTangents': ({'scale_ulp': 2}, _R_K),
    'Transform3D::Rotate': ({'scale_ulp': 2}, _R_K),
    'Transform3D::Inverse': ({'scale_ulp': 2}, _R_K),
    'ComputeFaceNormal': ({'scale_ulp': 8}, _R_K),
    'QuatToVersorAngle': ({'scale_ulp': 8}, _R_K),
    'sBiCubicEvaluator::SetTriangle': ({'scale_ulp': 1024}, _R_K + '; the largest: cancellation in the inverse '
                                       'determinant (<= 0.07 absolute; a double-intermediate candidate)'),
    'GreenwichSiderealTime': ({'abs': 1e-10}, _R_ASTRO),
    'Nutation': ({'abs': 1e-17}, _R_ASTRO),
    'MoonEquatorial': ({'abs': 1e-11}, _R_ASTRO),
    'GlobalWind::SetWind': ({'scale_ulp': 16}, _R_SSE2 + ' (cos / sin of the heading near zero crossings)'),
    'sim.hydro body drop and roll flat (dt 0.01)': ({'abs': 0.001}, _R_SIM),
    'sim.hydro body drop and roll flat (dt 0.0333)': ({'abs': 0.001}, _R_SIM),
    'sim.ship 0 kn full ahead (dt 0.01)': ({'abs': 0.002}, _R_SIM),
    'sim.ship 0 kn full ahead (dt 0.0333)': ({'abs': 0.002}, _R_SIM),
    'sim.ship 15 kn waves (dt 0.0333)': ({'abs': 0.01, 'growth': 2000}, _R_SIM),
    'sim.ship 15 kn waves decisions (dt 0.0333)': ({'abs': 0.01, 'growth': 50}, _R_SIM),
    'sim.ship 8 kn rudder 20 (dt 0.0333)': ({'abs': 0.01}, _R_SIM),
    'sim.ship 8 kn rudder 20 decisions (dt 0.0333)': ({'abs': 0.01}, _R_SIM),
    'sim.sub crash dive to 40 m (dt 0.0333)': ({'abs': 0.002}, _R_SIM),
    'sim.sub crash dive to 40 m decisions (dt 0.01)': ({'flips': 1}, _R_SIM + '; 1 sea-grid cell flip (margin '
                                                       '1.5e-5 m)'),
    'sim.sub crash dive to 40 m decisions (dt 0.0333)': ({'growth': 20}, _R_SIM),
    'sim.torpedo 40 kn gyro -30 waves (dt 0.01)': ({'scale_ulp': 4}, _R_SIM),
    'sim.torpedo 44 kn gyro 90 deep (dt 0.01)': ({'scale_ulp': 8}, _R_SIM),
    'sim.torpedo 44 kn gyro 90 deep (dt 0.0333)': ({'scale_ulp': 4}, _R_SIM),     # --quick samples other steps: 3
    'sens.Detect chance': ({'rel': 5e-5}, _R_SSE2 + ' (a product of (1 - x) factors, one near 0)'),
    'sens.AI Detect (SH3Sim cmdr_AIFight)': ({'abs': 0.005}, _R_SSE2 + ' (the rate cancels against the '
                                             'sensitivity near the detection limit); 0 decision flips'),
    'weather.cycle hsie 10s 20d': ({'abs': 0.51}, _R_WX),
    'weather.cycle onealex 10s 20d': ({'abs': 0.51, 'drift_ok': 1}, _R_WX),
    'weather.sea onealex 1s 3d': ({'abs': 0.051, 'flips': 10}, _R_WX + ' (the rebuild one frame later)'),
    'weather.unit hsie 10s 20d': ({'abs': 0.2}, _R_WX),
    'weather.unit onealex 10s 20d': ({'abs': 1.01, 'drift_ok': 1}, _R_WX + ' (sea_bump_u steps by 1 with it)'),
}
for _sfx in ('', ' [PC_53]'):
    for _dt, _abs in (('0.01', 0.005), ('0.0333', 0.01), ('1', 0.3)):
        BUDGET_3B['me.EvolveUnit stepped on route (dt %s)%s' % (_dt, _sfx)] = ({'abs': _abs}, _R_ME)


def apply_3b():
    """merge BUDGET_3B into BUDGET (after the modules have added theirs)"""
    for name, (b, why) in BUDGET_3B.items():
        old, old_why = BUDGET.get(name, ({}, ''))
        BUDGET[name] = (dict(old, **b), (old_why + ' | ' if old_why else '') + why)


# ------------------------------------------------------------------ builds
def game_env(side, env=None):
    """the environment of a run on one side: the VS2022 side ('vs', 'vs_nosse2') gets SH3DIFF_GAME_FPU=vs2022, so
    the programs set that build's float state (diffrec.h: 53-bit x87, MXCSR 0x1F80; the VC7.1 side keeps 64-bit)"""
    env = dict(os.environ if env is None else env)
    env.pop('SH3DIFF_GAME_FPU', None)
    if side.startswith('vs'):
        env['SH3DIFF_GAME_FPU'] = 'vs2022'
    return env


def run(cmd, cwd, env=None, what=''):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors='replace')
    if r.returncode:
        raise SystemExit('%s failed (rc %d):\n%s\n%s' % (what or cmd[0], r.returncode, ' '.join(cmd),
                                                        (r.stdout + r.stderr)[-4000:]))
    return r


def exe_tu_settings():
    """{basename: settings} of the CommunityPatches TUs in the sh3.exe image (vs\\gen_projects.py)."""
    img = gen_projects.exe_image()
    return {os.path.basename(t['cpp']): t['settings'] for t in img['tus']
            if os.path.dirname(t['cpp']).lower() == CP.lower()}


def vc71_tu_flags(cpp, st):
    bdir, cfg = gen_projects.find_build_json(cpp)
    opts = gen_projects.tu_options(cfg, os.path.relpath(cpp, bdir))
    flags = [f for f in (cfg.get('flags') or '').split() if f != '/c']
    of = (opts.get('flags') or '').split()
    if any(f[:3].lower() == '/ob' for f in of):
        flags = [f for f in flags if f[:3].lower() != '/ob']
    flags += of
    incs = [os.path.normpath(os.path.join(bdir, i)) if not os.path.isabs(i) else i for i in cfg.get('includes') or []]
    defs = st['defines'] + ['STAB_ENABLED']
    return flags + ['/D' + d for d in defs] + ['/I' + i for i in incs]


def vs_include(inc):
    return inc.replace('$(SH3GameSrcDir)', SRC3 + os.sep).replace('$(SH3SrcDir)', os.path.join(REPO, 'src') + os.sep)


def vs_tu_flags(st, exe=True):
    flags = ['/nologo', '/O2', '/Oy', '/Gy', '/GF', '/MD', '/W3']
    flags += {'OnlyExplicitInline': ['/Ob1'], 'AnySuitable': ['/Ob2']}.get(st['inline'], [])
    flags += ['/GS' if st['gs'] else '/GS-']
    flags += vs2022.compile_flags()
    if exe:
        flags.append('/Zc:inline-')
    # $(SH3CommonDefines) (vs\Directory.Build.props)
    defs = st['defines'] + ['STAB_ENABLED', 'SH3_PIN_MSC_FULL_VER=%s' % vs_toolset.pins()['SH3PinMscFullVer']]
    return flags + ['/D' + d for d in defs] + ['/I' + vs_include(i) for i in st['includes']]


def build_exe_side(out):
    sets = exe_tu_settings()
    test_st = sets['CPHsieCoreCalc.cpp']      # the test TUs: compiled like the calculators
    built = {}
    # VC7.1 (cl 13.10.3077) against msvcr71.dll
    d = os.path.join(out, 'exe_v71')
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join([VC7LIB] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    objs = []
    for name in CP_TUS + TEST_TUS:
        cpp = os.path.join(CP, name) if name in CP_TUS else os.path.join(HERE, name)
        st = sets[name] if name in CP_TUS else test_st
        fl = vc71_tu_flags(os.path.join(CP, name) if name in CP_TUS else os.path.join(CP, 'CPHsieCoreCalc.cpp'), st)
        obj = os.path.join(d, os.path.splitext(name)[0] + '.obj')
        run([os.path.join(VC, 'bin', 'cl.exe'), '/c', '/I' + CP, '/I' + HERE] + fl + ['/Fo' + obj, cpp], d, env,
            'VC7.1 cl %s' % name)
        objs.append(obj)
    exe = os.path.join(d, 'diffexe.exe')
    run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE', '/NODEFAULTLIB'] + objs +
        [os.path.join(VC7LIB, 'msvcrt.lib'), os.path.join(VC7LIB, 'oldnames.lib'),
         os.path.join(VC, 'lib', 'kernel32.lib')], d, env, 'VC7.1 link')
    shutil.copyfile(os.path.join(GAME, 'msvcr71.dll'), os.path.join(d, 'msvcr71.dll'))
    built['v71'] = exe
    # VS2022 (the pin) against the UCRT, with ftol_compat as every 3a image
    d = os.path.join(out, 'exe_vs')
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    objs = [vs2022.ftol_obj(d)]
    for name in CP_TUS + TEST_TUS:
        cpp = os.path.join(CP, name) if name in CP_TUS else os.path.join(HERE, name)
        st = sets[name] if name in CP_TUS else test_st
        obj = os.path.join(d, os.path.splitext(name)[0] + '.obj')
        r = vs2022.run([vs2022.cl(), '/c', '/I' + CP, '/I' + HERE] + vs_tu_flags(st) + ['/Fo' + obj, cpp], d)
        if r.returncode:
            raise SystemExit('VS2022 cl %s failed:\n%s' % (name, (r.stdout + r.stderr)[-4000:]))
        objs.append(obj)
    exe = os.path.join(d, 'diffexe.exe')
    r = vs2022.run([vs2022.link(), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE'] + objs, d)
    if r.returncode:
        raise SystemExit('VS2022 link failed:\n%s' % (r.stdout + r.stderr)[-4000:])
    built['vs'] = exe
    return built


def data_tokens(out, quick):
    """every unique numeric field of the data files (run_crt_parse.py's field split), one per line"""
    sys.path.insert(0, os.path.join(REPO, 'src', 'tests', 'SH3'))
    import run_crt_parse
    dirs = [d for d in DATA_DIRS if os.path.isdir(d)]
    flds, per_ext, nfiles = run_crt_parse.fields(dirs)
    toks = sorted(set(x.strip() for x in flds if NUMERIC.match(x.strip()) and len(x.strip()) < 200))
    if quick:
        toks = toks[::25]
    p = os.path.join(out, 'atof_tokens.txt')
    with open(p, 'wb') as f:
        f.write(b''.join(t + b'\n' for t in toks))
    return p, toks, dirs, nfiles


def build_images(out, rebuild, vs_images=None):
    """both builds of the image side's images: {side: run folder}; vs_images: the VS2022 images (and .maps) of a
    finished build (--vs-images) instead of OUT\\vs"""
    v71, vs = os.path.join(out, 'v71'), os.path.abspath(vs_images) if vs_images else os.path.join(out, 'vs')
    if vs_images and not all(os.path.exists(os.path.join(vs, f)) for _, f in IMAGES):
        raise SystemExit('--vs-images %s: missing %s' % (vs, [f for _, f in IMAGES if not os.path.exists(os.path.join(vs, f))]))
    if rebuild or not all(os.path.exists(os.path.join(v71, k, f)) for k, f in IMAGES):
        print('building the VC7.1 images (build_all_dlls.py) ...', flush=True)
        run([sys.executable, os.path.join(REPO, 're', 'tools', 'build_all_dlls.py'), v71, '--jobs', '4', '--only',
             ','.join(k for k, _ in IMAGES), '--no-check'], REPO, what='build_all_dlls.py')
    if not vs_images and (rebuild or not all(os.path.exists(os.path.join(vs, f)) for _, f in IMAGES)):
        print('building the VS2022 images (build_vs.cmd) ...', flush=True)
        projects = [os.path.splitext(f)[0] for _, f in IMAGES]
        vs2022.build_images(projects, vs)
    runs = {}
    for side in ('v71', 'vs'):
        rd = os.path.join(out, 'img_' + side)
        os.makedirs(rd, exist_ok=True)
        maps = {}
        # (copied only when changed: a driver of another run may have the images loaded)
        copy = lambda s, d: None if os.path.exists(d) and filecmp.cmp(s, d, shallow=False) else shutil.copyfile(s, d)  # noqa: E731,E501
        for key, f in IMAGES:
            src = os.path.join(v71, key, f) if side == 'v71' else os.path.join(vs, f)
            copy(src, os.path.join(rd, f))
            maps[os.path.splitext(f)[0]] = os.path.splitext(src)[0] + '.map'
        if side == 'v71':
            for crt in ('msvcr71.dll', 'msvcp71.dll'):
                copy(os.path.join(GAME, crt), os.path.join(rd, crt))
        runs[side] = (rd, maps)
    return runs


def build_imgdrv(out, cpp='imgdrv.cpp', extra=()):
    """a driver (imgdrv.cpp, or a typed drv_*.cpp) built once by VS2022 into OUT\\<name>"""
    name = os.path.splitext(os.path.basename(cpp))[0]
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    exe = os.path.join(d, name + '.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O1', '/MD', '/EHsc', '/W3', '/D_CRT_SECURE_NO_WARNINGS', '/I' + HERE,
                    '/Fo' + d + '\\', '/Fe' + exe, os.path.join(HERE, cpp)] + list(extra), d)
    if r.returncode:
        raise SystemExit('%s build failed:\n%s' % (cpp, (r.stdout + r.stderr)[-4000:]))
    return exe


class RefStore:
    """--save-ref / --ref / --exact (see the module doc): one column of every comparison stored, or used in place of
    the VC7.1 column."""
    def __init__(self):
        self.saves, self.ref = [], None
        self.exact = False
        self.keys, self.cases_hash, self.manifest = [], None, {}

    @staticmethod
    def _sizes(a):
        return {'seed': a.seed, 'quick': bool(a.quick), 'samples': a.samples or (5000 if a.quick else 200000),
                'cases': a.cases or (200 if a.quick else 2000), 'targets': a.targets,
                'no_exe': bool(a.no_exe), 'no_images': bool(a.no_images), 'no_base': bool(a.no_base)}

    def setup(self, a):
        self.exact = a.exact
        for side, d in a.save_ref or []:
            if side not in ('v71', 'vs'):
                raise SystemExit('--save-ref: side is v71 or vs, not %r' % side)
            if a.ref and side == 'v71':
                raise SystemExit('--save-ref v71 with --ref would store the stored column again')
            d = os.path.abspath(d)
            if os.path.exists(d):
                if not os.path.exists(os.path.join(d, 'ref.json')) and os.listdir(d):
                    raise SystemExit('--save-ref: %s exists and is not a stored column' % d)
                shutil.rmtree(d)
            os.makedirs(d)
            self.saves.append((side, d))
        if a.ref:
            d = os.path.abspath(a.ref)
            mp = os.path.join(d, 'ref.json')
            if not os.path.exists(mp):
                raise SystemExit('--ref: no ref.json in %s' % d)
            self.manifest = json.load(open(mp))
            want, have = self.manifest['sizes'], self._sizes(a)
            diff = {k: (want.get(k), have[k]) for k in have if want.get(k) != have[k] and k != 'targets'}
            if diff:
                raise SystemExit('--ref %s was stored with other settings (stored, now): %r' % (d, diff))
            print('reference column: %s (%s column of commit %s, stored %s)' % (
                d, self.manifest['side'], self.manifest['commit'][:10], self.manifest['stored']), flush=True)
            self.ref = d
        if a.exact and not a.ref:
            raise SystemExit('--exact needs --ref (a stored VS2022 column)')
        self.sizes = self._sizes(a)

    @property
    def save(self):
        return bool(self.saves)

    def column(self, pair, key):
        for side, d in self.saves:
            src, dst = pair[side], os.path.join(d, key)
            if os.path.isdir(src):
                shutil.copytree(src, dst)
            else:
                shutil.copy2(src, dst)
        if self.saves:
            self.keys.append(key)
        if self.ref:
            path = os.path.join(self.ref, key)
            if not os.path.exists(path):
                raise SystemExit('--ref: %s has no stored %s (stored: %s)' % (
                    self.ref, key, ', '.join(self.manifest.get('keys', []))))
            pair['v71'] = path

    def check_cases(self, blob):
        import hashlib
        h = hashlib.sha256(blob).hexdigest()
        if self.ref and self.manifest.get('cases_sha256') != h:
            raise SystemExit('--ref: the image cases differ from the stored ones (maps or case code changed)')
        self.cases_hash = h

    def finish(self):
        if not self.saves:
            return
        try:
            commit = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=REPO, capture_output=True,
                                    text=True).stdout.strip()
            # the game sources and the build files (not the harness itself)
            dirty = bool(subprocess.run(['git', 'status', '--porcelain', '--untracked-files=no', '--',
                                         'src/silenthunter_root', 'vs', 're/tools', 'build.json'], cwd=REPO,
                                        capture_output=True, text=True).stdout.strip())
        except OSError:
            commit, dirty = '?', True
        for side, d in self.saves:
            json.dump({'side': side, 'commit': commit, 'dirty': dirty, 'stored': time.strftime('%Y-%m-%d %H:%M'),
                       'sizes': self.sizes, 'keys': self.keys, 'cases_sha256': self.cases_hash},
                      open(os.path.join(d, 'ref.json'), 'w'), indent=1)
            print('stored the %s column in %s (%d tables)' % (side, d, len(self.keys)), flush=True)


REF = RefStore()


class Ctx:
    """what a 6.3b module (EXTRA) gets: the options, the image runs of both builds (run folder, .map paths), their
    .map symbols, and helpers to build a typed driver, write its syms.txt and run it on one build."""
    def __init__(self, a, out, runs):
        self.out, self.quick, self.seed, self.args = out, a.quick, a.seed, a
        self.runs = runs                                       # side -> (image folder, {image: map path})
        self.vs_dir = os.path.abspath(a.vs_images) if a.vs_images else os.path.join(out, 'vs')  # VS2022 images, obj/<n>/<n>.lib
        self.names = {side: {img: img_cases.read_map(p) for img, p in maps.items()}
                      for side, (rd, maps) in runs.items()}    # side -> image -> {decorated name: rva}
        self.repo, self.here, self.src3, self.game = REPO, HERE, SRC3, GAME

    def build_driver(self, cpp, extra=()):
        return build_imgdrv(self.out, cpp, extra)

    def find(self, side, img, prefix):
        hits = sorted(n for n in self.names[side][img] if n.startswith(prefix))
        if len(hits) != 1:
            raise SystemExit('%s build, %s: symbol for %s: %r' % (side, img, prefix, hits[:8]))
        return hits[0]

    def write_syms(self, side, syms, path):
        """syms: ['Image!decorated', ...] (exact names, or 'Image!prefix*' for a unique prefix)"""
        with open(path, 'w') as f:
            for _, fn in IMAGES:
                f.write('image %s\n' % fn)
            for s in syms:
                img, sym = s.split('!', 1)
                if sym.endswith('*'):
                    sym = self.find(side, img, sym[:-1])
                if sym not in self.names[side][img]:
                    raise SystemExit('%s build: %s has no %s' % (side, img, sym))
                f.write('%s!%s %x\n' % (img, sym, self.names[side][img][sym]))
                if s.endswith('*'):      # also under the prefix name, so a driver can ask for it either way
                    f.write('%s %x\n' % (s, self.names[side][img][sym]))
        return path

    def run_driver(self, exe, side, syms, outdir, args=(), timeout=7200):
        """runs exe <image folder> <syms.txt> <outdir> args... on one build; returns outdir"""
        rd = self.runs[side][0]
        shutil.rmtree(outdir, ignore_errors=True)
        os.makedirs(outdir)
        sp = self.write_syms(side, syms, os.path.join(outdir, 'syms.txt'))
        r = subprocess.run([exe, rd, sp, outdir] + [str(x) for x in args], cwd=rd, capture_output=True, text=True,
                           timeout=timeout, env=game_env(side))
        if r.returncode:
            raise SystemExit('%s (%s): rc %d\n%s' % (os.path.basename(exe), side, r.returncode,
                                                     (r.stdout + r.stderr)[-4000:]))
        print('  %s %s: %s' % (os.path.basename(exe), side, r.stdout.strip()[-300:]), flush=True)
        return outdir


# ------------------------------------------------------------------ comparison
def ulp_f32(a, b):
    """ulp distances of two uint32 arrays of float bits (both NaN: 0; one NaN: 2^32)"""
    a = a.astype(np.int64)
    b = b.astype(np.int64)
    oa = np.where(a & 0x80000000, -(a & 0x7fffffff), a)
    ob = np.where(b & 0x80000000, -(b & 0x7fffffff), b)
    nan_a = ((a & 0x7f800000) == 0x7f800000) & ((a & 0x7fffff) != 0)
    nan_b = ((b & 0x7f800000) == 0x7f800000) & ((b & 0x7fffff) != 0)
    d = np.abs(oa - ob)
    d = np.where(nan_a & nan_b, 0, d)
    return np.where(nan_a ^ nan_b, 1 << 32, d)


def ulp_f64(a, b):
    a = a.astype(np.uint64)
    b = b.astype(np.uint64)
    out = np.zeros(len(a), dtype=np.float64)
    for i in np.nonzero(a != b)[0]:
        x, y = int(a[i]), int(b[i])
        nx = (x >> 52) & 0x7ff == 0x7ff and x & ((1 << 52) - 1)
        ny = (y >> 52) & 0x7ff == 0x7ff and y & ((1 << 52) - 1)
        if nx and ny:
            continue
        if nx or ny:
            out[i] = float(1 << 64)
            continue
        ox = -(x & ((1 << 63) - 1)) if x >> 63 else x
        oy = -(y & ((1 << 63) - 1)) if y >> 63 else y
        out[i] = float(abs(ox - oy))
    return out


def as_float(bits, kind):
    if kind == 'f':
        return bits.astype(np.uint32).view(np.float32).astype(np.float64)
    return bits.astype(np.uint64).view(np.float64)


class Result:
    def __init__(self, name, side):
        self.name, self.side = name, side
        self.samples = 0
        self.float_vals = 0
        self.max_ulp = 0.0          # raw ulp distance of the result
        self.p999_ulp = 0.0         # its 99.9th percentile
        self.scale_ulp = 0.0        # |a - b| in ulps of the column's largest magnitude (cancellation-aware)
        self.max_abs = 0.0
        self.max_rel = 0.0
        self.discrete = 0
        self.discrete_vals = 0
        self.input_mismatch = 0
        self.worst = None           # evidence: (column, row inputs, a, b, ulp)
        self.worst_scale = None     # the same for the scale ulp
        self.discrete_ex = []
        self.drift = None
        self.verdict = '?'
        self.note = ''
        self.columns = {}           # per output column: [max ulp, max abs, max scale ulp]
        self._ulps = []
        self._steps = {}

    def as_dict(self):
        return {k: v for k, v in self.__dict__.items() if not k.startswith('_')}


def spacing(scale, kind):
    if kind == 'f':
        return float(np.spacing(np.float32(min(scale, 3.4e38))))
    return float(np.spacing(np.float64(scale)))


def compare_columns(res, cols, A, B, inputs_of_row, iter_step=None):
    """cols: [(name, kind)], A / B: {name: array of raw bits (uint64)}; iter_step: the call number of each row
    (iterated functions).  Accumulates into res; finish() completes it."""
    for name, kind in cols:
        a, b = A[name], B[name]
        if kind in 'FDIUBQ':
            bad = np.nonzero(a != b)[0]
            res.input_mismatch += len(bad)
            for i in bad[:2]:
                if len(res.discrete_ex) < 6:
                    res.discrete_ex.append(('INPUT ' + name, 'row %d' % i, '%x' % int(a[i]), '%x' % int(b[i])))
            continue
        if kind in 'fd':
            res.float_vals += len(a)
            if not len(a):
                continue
            u = ulp_f32(a, b) if kind == 'f' else ulp_f64(a, b)
            res._ulps.append(u.astype(np.float64))
            fa, fb = as_float(a, kind), as_float(b, kind)
            with np.errstate(invalid='ignore', over='ignore'):
                both = np.isfinite(fa) & np.isfinite(fb)
                ad = np.where(both, np.abs(fa - fb), np.where(a == b, 0.0, np.inf))
                mag = np.maximum(np.abs(fa), np.abs(fb))
                rel = np.where(mag > 0, ad / np.where(mag > 0, mag, 1), 0.0)
                fin = np.abs(fa[np.isfinite(fa)])
                colscale = float(fin.max()) if len(fin) else 0.0
                sp = spacing(colscale, kind) if colscale > 0 else 1.0
                su = ad / sp
            i = int(np.argmax(u))
            if u[i] > res.max_ulp:
                res.max_ulp = float(u[i])
                res.worst = (name, inputs_of_row(i), repr(float(fa[i])), repr(float(fb[i])), float(u[i]))
            j = int(np.nanargmax(su)) if np.any(np.isfinite(su)) or np.any(np.isinf(su)) else 0
            if su[j] > res.scale_ulp:
                res.scale_ulp = float(su[j])
                res.worst_scale = (name, inputs_of_row(j), repr(float(fa[j])), repr(float(fb[j])),
                                   'column scale %.6g' % colscale)
            res.max_abs = max(res.max_abs, float(np.nanmax(ad)))
            res.max_rel = max(res.max_rel, float(np.nanmax(rel)))
            cs = res.columns.setdefault(name, [0.0, 0.0, 0.0])
            cs[0] = max(cs[0], float(u[i]))
            cs[1] = max(cs[1], float(np.nanmax(ad)))
            cs[2] = max(cs[2], float(su[j]))
            if iter_step is not None:
                for s, e in zip(iter_step, su):
                    s = int(s)
                    res._steps[s] = max(res._steps.get(s, 0.0), float(e))
        else:
            res.discrete_vals += len(a)
            bad = np.nonzero(a != b)[0]
            res.discrete += len(bad)
            for i in bad[:3]:
                if len(res.discrete_ex) < 6:
                    res.discrete_ex.append((name, inputs_of_row(int(i)), int(a[i]), int(b[i])))


def finish(res):
    if res._ulps:
        u = np.concatenate(res._ulps)
        res.p999_ulp = float(np.percentile(u, 99.9))
    if res._steps:
        # drift: the running maximum of the error (in ulps of each column's scale, the worst column per
        # recorded call) at 10 %, 50 % and 100 % of the calls; bounded = no faster than linear growth
        # (100 % <= 2.5 x 50 %) or below 8 scale ulps
        steps = sorted(res._steps)
        run_max, m = [], 0.0
        for s in steps:
            m = max(m, res._steps[s])
            run_max.append(m)
        n = len(steps)
        q = lambda f: run_max[max(0, min(n - 1, int(round(f * n)) - 1))]   # noqa: E731
        e10, e50, e100 = q(0.1), q(0.5), q(1.0)
        bounded = bool(np.isfinite(e100) and (e100 <= 8 or e100 <= 2.5 * e50))
        res.drift = {'calls': steps[-1] + 1, 'scale ulp @10%': e10, '@50%': e50, '@100%': e100,
                     'growth 50->100%': (e100 / e50) if e50 else (1.0 if e100 == 0 else float('inf')),
                     'bounded': bounded}
    res._ulps, res._steps = [], {}


def kinds_dtype(cols):
    size = {'f': 4, 'F': 4, 'i': 4, 'I': 4, 'u': 4, 'U': 4, 'd': 8, 'D': 8, 'q': 8, 'Q': 8, 'b': 1, 'B': 1}
    fmt = {'f': '<u4', 'F': '<u4', 'i': '<u4', 'I': '<u4', 'u': '<u4', 'U': '<u4', 'd': '<u8', 'D': '<u8',
           'q': '<u8', 'Q': '<u8', 'b': 'u1', 'B': 'u1'}
    names = []
    for i, (n, k) in enumerate(cols):
        names.append(('c%d' % i, fmt[k]))
    return np.dtype(names), sum(size[k] for _, k in cols)


def compare_exe(dirs, tokens, side='exe'):
    out = []
    names = sorted(f[:-5] for f in os.listdir(dirs['v71']) if f.endswith('.cols'))
    for name in names:
        res = Result(name, side)
        if not os.path.exists(os.path.join(dirs['vs'], name + '.cols')):
            res.verdict = 'FAIL'
            res.note = 'no VS2022 table'
            out.append(res)
            continue
        cols_a = open(os.path.join(dirs['v71'], name + '.cols')).read().split()
        cols_b = open(os.path.join(dirs['vs'], name + '.cols')).read().split()
        if cols_a != cols_b:
            raise SystemExit('%s: column lists differ' % name)
        cols = [(c.split(':', 1)[1], c.split(':', 1)[0]) for c in cols_a]
        dt, _ = kinds_dtype(cols)
        ra = np.fromfile(os.path.join(dirs['v71'], name + '.bin'), dtype=dt)
        rb = np.fromfile(os.path.join(dirs['vs'], name + '.bin'), dtype=dt)
        if len(ra) != len(rb):
            res.verdict = 'FAIL'
            res.note = 'row counts differ: %d / %d' % (len(ra), len(rb))
            out.append(res)
            continue
        res.samples = len(ra)
        A = {n: ra['c%d' % i].astype(np.uint64) for i, (n, k) in enumerate(cols)}
        B = {n: rb['c%d' % i].astype(np.uint64) for i, (n, k) in enumerate(cols)}
        in_cols = [(n, k) for n, k in cols if k.isupper()]

        def inputs_of_row(i, A=A, in_cols=in_cols, name=name):
            if name.startswith('crt.atof'):
                return {'token': tokens[i].decode('latin1')}
            d = {}
            for n, k in in_cols:
                v = int(A[n][i])
                if k == 'F':
                    d[n] = repr(struct.unpack('<f', struct.pack('<I', v))[0])
                elif k == 'D':
                    d[n] = repr(struct.unpack('<d', struct.pack('<Q', v))[0])
                else:
                    d[n] = v
            return d
        step = A['step'] if 'step' in A else None
        compare_columns(res, [(n, k) for n, k in cols if n != 'step'], A, B, inputs_of_row, step)
        finish(res)
        out.append(res)
    return out


def compare_img(cases, recs_a, recs_b):
    groups = {}
    for (c, ra), (_, rb) in zip(recs_a, recs_b):
        g = groups.setdefault(c.func, {'cases': [], 'a': [], 'b': [], 'iter': getattr(c, 'iterated', False)})
        for k, (x, y) in enumerate(zip(ra, rb)):
            g['cases'].append((c, k))
            g['a'].append(x)
            g['b'].append(y)
    out = []
    for func, g in groups.items():
        res = Result(func, 'image')
        res.samples = len(g['a'])
        # flatten in one pass: one column per output name; repeated names (buffers, stars) stack
        cols, A, B, owner = [], {}, {}, {}
        for ri, (x, y) in enumerate(zip(g['a'], g['b'])):
            for (name, kind, va), (_, _, vb) in zip(x, y):
                if name not in A:
                    cols.append((name, kind))
                    A[name], B[name], owner[name] = [], [], []
                A[name].append(va)
                B[name].append(vb)
                owner[name].append(ri)
        for name in A:
            A[name] = np.array(A[name], dtype=np.uint64)
            B[name] = np.array(B[name], dtype=np.uint64)
        for (name, kind) in cols:
            def inputs_of_row(i, name=name):
                c, k = g['cases'][owner[name][i]]
                d = {'case': c.index, 'call': min((k + 1) * c.every, c.repeat or 1) - 1}
                args = [a[1] for a in c.args if a[0] == 0]
                if args:
                    d['dword args'] = ' '.join('%08x' % v for v in args)
                return d
            step = None
            if g['iter']:      # the call number of each record (imgdrv records call k when k % every == every - 1)
                step = np.array([min((g['cases'][ri][1] + 1) * g['cases'][ri][0].every,
                                     g['cases'][ri][0].repeat) - 1 for ri in owner[name]])
            compare_columns(res, [(name, kind)], A, B, inputs_of_row, step)
        finish(res)
        out.append(res)
    return out


def verdict(res):
    budget = BUDGET.get(res.name, ({'ulp': DEFAULT_ULP}, ''))[0]
    if res.input_mismatch:
        return 'HARNESS (inputs differ)'
    if REF.exact:
        same = not (res.max_ulp or res.scale_ulp or res.max_abs or res.discrete or (res.note and res.verdict == 'FAIL'))
        return 'PASS (exact)' if same else 'FAIL (not exact)'
    if res.note and res.verdict == 'FAIL':
        return 'FAIL'
    if res.name in KNOWN_DIFF:
        return 'KNOWN DIFF' if (res.discrete or res.max_ulp > DEFAULT_ULP) else 'PASS'
    flips = res.discrete and res.discrete <= budget.get('flips', 0)
    if res.discrete and not flips:
        return 'FAIL (discrete)'
    if (res.drift and not res.drift['bounded'] and not budget.get('drift_ok')
            and not res.drift['growth 50->100%'] <= budget.get('growth', 0)):
        return 'FAIL (drift)'
    ok_ulp = res.max_ulp <= budget.get('ulp', DEFAULT_ULP)
    if 'scale_ulp' in budget:
        ok_ulp = res.scale_ulp <= budget['scale_ulp']
    if 'abs' in budget:
        ok_ulp = res.max_abs <= budget['abs']
    if 'rel' in budget:
        ok_ulp = res.max_rel <= budget['rel']
    if ok_ulp and flips:
        return 'PASS (explained flips)'
    if ok_ulp:
        return 'PASS' if res.name not in BUDGET else 'PASS (exception)'
    return 'FAIL (ulp)'


def fmt_ulp(u):
    if u >= 2 ** 32:
        return 'NaN/huge'
    return '%d' % u


def print_table(results):
    w = max([len(r.name) for r in results] + [8]) + 2
    print('%-*s %-5s %8s %9s %9s %9s %9s %13s %9s  %s' % (w, 'function', 'side', 'samples', 'max ulp', 'p99.9',
                                                         'scale ulp', 'max abs', 'discrete', 'drift', 'verdict'))
    for r in results:
        drift = ''
        if r.drift:
            g = r.drift['growth 50->100%']
            drift = ('x%.2f' % g) if np.isfinite(g) else 'inf'
        print('%-*s %-5s %8d %9s %9s %9.3g %9.3g %6d/%-6d %9s  %s' % (
            w, r.name, r.side, r.samples, fmt_ulp(r.max_ulp), fmt_ulp(r.p999_ulp), r.scale_ulp, r.max_abs,
            r.discrete, r.discrete_vals, drift, r.verdict))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--quick', action='store_true', help='fewer samples, every 25th data token')
    ap.add_argument('--out', default=os.path.join(REPO, 'build', 'wp8_diff'))
    ap.add_argument('--no-images', action='store_true', help='the exe side only')
    ap.add_argument('--no-exe', action='store_true', help='the image side only')
    ap.add_argument('--rebuild-images', action='store_true', help='rebuild both builds of the images')
    ap.add_argument('--samples', type=int, help='samples per exe-side function (default 200000, quick 5000)')
    ap.add_argument('--cases', type=int, help='cases per image-side function (default 2000, quick 200)')
    ap.add_argument('--seed', type=int, default=1943)
    ap.add_argument('--json', help='results file (default OUT\\results.json)')
    ap.add_argument('--targets', default=','.join(EXTRA),
                    help='the 6.3b modules to run (comma list of %s; "none" for none)' % ', '.join(EXTRA))
    ap.add_argument('--save-ref', nargs=2, action='append', metavar=('SIDE', 'DIR'),
                    help='store a column (v71 / vs) in DIR (repeatable: both columns of one run)')
    ap.add_argument('--vs-images', metavar='DIR', help='the VS2022 images of a finished build (build\\vs2022\\Release)')
    ap.add_argument('--ref', metavar='DIR', help='a stored column in place of the VC7.1 column')
    ap.add_argument('--exact', action='store_true', help='zero tolerance (V2 of the cleanup)')
    ap.add_argument('--no-base', action='store_true', help='skip the 6.3 tables (exe side and image cases): '
                    'the 6.3b targets only')
    a = ap.parse_args(argv)
    if a.no_base:
        a.no_exe = True
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    t0 = time.time()
    REF.setup(a)
    results = []
    info = {'toolchains': {'vc71': 'cl 13.10.3077 (%s)' % VC, 'vs2022': vs2022.cl(),
                           'vs2022 flags': vs_toolset.FLAGS_3A}}
    if not a.no_exe:
        n = a.samples or (5000 if a.quick else 200000)
        print('exe side: building diffexe.exe with VC7.1 and VS2022 ...', flush=True)
        exes = build_exe_side(out)
        tok_path, toks, dirs, nfiles = data_tokens(out, a.quick)
        info['atof'] = {'data': dirs, 'text files': nfiles, 'numeric tokens': len(toks)}
        print('atof: %d numeric tokens from %d text files of %s' % (len(toks), nfiles, '; '.join(dirs)), flush=True)
        rdirs = {}
        for side, exe in exes.items():
            rd = os.path.join(out, 'res_exe_' + side)
            shutil.rmtree(rd, ignore_errors=True)
            os.makedirs(rd)
            r = subprocess.run([exe, rd, str(n), tok_path], cwd=os.path.dirname(exe), capture_output=True, text=True,
                               timeout=7200, env=game_env(side))
            if r.returncode:
                raise SystemExit('%s: rc %d\n%s' % (exe, r.returncode, r.stdout + r.stderr))
            print('  %s: %s' % (side, r.stdout.strip()), flush=True)
            rdirs[side] = rd
        REF.column(rdirs, 'exe')
        results += compare_exe(rdirs, toks)
    runs = None
    if not a.no_images:
        runs = build_images(out, a.rebuild_images, a.vs_images)
    if not a.no_images and not a.no_base:
        ncase = a.cases or (200 if a.quick else 2000)
        drv = build_imgdrv(out)
        names = {}
        for side, (rd, maps) in runs.items():
            names[side] = {img: img_cases.read_map(p) for img, p in maps.items()}
        ref = names['v71']
        cases = img_cases.kernel_cases(ref['Kernel'], ncase, a.seed)
        cases += img_cases.envsim_cases(ref['EnvSim'], ncase, a.seed, 20000 if a.quick else 200000)
        cases += img_cases.sh3sim_cases(ref['SH3Sim'], ncase * 5, a.seed)
        for i, c in enumerate(cases):
            c.index = i
        blob = img_cases.encode_all(cases)
        cpath = os.path.join(out, 'img_cases.bin')
        open(cpath, 'wb').write(blob)
        syms = sorted(set(s for c in cases for s in c.symbols()))
        recs = {}
        for side, (rd, maps) in list(runs.items()) + [('vs_nosse2', runs['vs'])]:
            sp = os.path.join(rd, 'syms.txt')
            nm = names['vs' if side == 'vs_nosse2' else side]
            with open(sp, 'w') as f:
                for _, fn in IMAGES:
                    f.write('image %s\n' % fn)
                for s in syms:
                    img, sym = s.split('!', 1)
                    if sym not in nm[img]:
                        raise SystemExit('%s build: %s has no %s' % (side, img, sym))
                    f.write('%s %x\n' % (s, nm[img][sym]))
            op = os.path.join(rd, 'img_out_%s.bin' % side)
            r = subprocess.run([drv, rd, sp, cpath, op] + (['nosse2'] if side == 'vs_nosse2' else []), cwd=rd,
                               capture_output=True, text=True, timeout=7200, env=game_env(side))
            if r.returncode:
                raise SystemExit('imgdrv (%s): rc %d\n%s' % (side, r.returncode, r.stdout + r.stderr))
            print('  %s images: %s' % (side, r.stdout.strip()), flush=True)
            recs[side] = img_cases.decode(cases, open(op, 'rb').read())
        if REF.save or REF.ref:
            files = {'v71': os.path.join(runs['v71'][0], 'img_out_v71.bin'),
                     'vs': os.path.join(runs['vs'][0], 'img_out_vs.bin')}
            REF.check_cases(blob)
            REF.column(files, 'img')
            recs['v71'] = img_cases.decode(cases, open(files['v71'], 'rb').read())
        img_res = compare_img(cases, recs['v71'], recs['vs'])
        results += img_res
        # the same against the VS2022 images with the UCRT's SSE2 paths off (asin / acos as MSVCR71's x87 code,
        # what the wrappers of STAGE3A_WORKPLAN 3.2 would give): listed only where it changes the result
        alt = {} if a.exact else {r.name: r for r in compare_img(cases, recs['v71'], recs['vs_nosse2'])}
        for r in (img_res if alt else []):
            o = alt[r.name]
            if (o.max_ulp, o.scale_ulp, o.max_abs, o.discrete) != (r.max_ulp, r.scale_ulp, r.max_abs, r.discrete):
                o.name += ' [UCRT SSE2 off]'
                results.append(o)
    targets = [t for t in a.targets.split(',') if t and t != 'none']
    if targets and runs:
        import importlib
        ctx = Ctx(a, out, runs)
        for t in targets:
            if not os.path.exists(os.path.join(HERE, t + '.py')):
                print('%s: not written yet, skipped' % t, flush=True)
                continue
            mod = importlib.import_module(t)
            BUDGET.update(getattr(mod, 'BUDGET', {}))
            KNOWN_DIFF.update(getattr(mod, 'KNOWN_DIFF', {}))
            print('%s ...' % t, flush=True)
            for i, pair in enumerate(mod.run(ctx)):
                REF.column(pair, '%s.%d' % (t, i))
                results += compare_exe(pair, None, getattr(mod, 'SIDE', t[2:]))
    REF.finish()
    if a.exact:
        BUDGET.clear()
        KNOWN_DIFF.clear()
    else:
        apply_3b()
    for r in results:
        r.verdict = verdict(r)
        if r.name in BUDGET:
            r.note = (r.note + ' ' if r.note else '') + BUDGET[r.name][1]
        if r.name in KNOWN_DIFF:
            r.note = (r.note + ' ' if r.note else '') + KNOWN_DIFF[r.name]
    print()
    print_table(results)
    print()
    for r in results:
        if r.verdict != 'PASS' or r.max_ulp > 0 or r.discrete:
            print('%s [%s]: max ulp %s in %s, max abs %.3g, max rel %.3g' % (
                r.name, r.verdict, fmt_ulp(r.max_ulp), r.worst[0] if r.worst else '-', r.max_abs, r.max_rel))
            if r.worst and r.max_ulp > 0:
                print('    worst ulp: %s inputs %s  VC7.1 %s  VS2022 %s' % (r.worst[0], r.worst[1], r.worst[2], r.worst[3]))
            if r.worst_scale and r.scale_ulp > 0:
                print('    worst scale ulp: %s inputs %s  VC7.1 %s  VS2022 %s (%s)' % r.worst_scale)
            for ex in r.discrete_ex[:3]:
                print('    discrete %s: inputs %s  VC7.1 %s  VS2022 %s' % ex)
            if r.drift:
                print('    drift: %s' % r.drift)
            if r.note:
                print('    note: %s' % r.note)
    fails = [r for r in results if r.verdict.startswith(('FAIL', 'HARNESS'))]
    known = [r for r in results if r.verdict == 'KNOWN DIFF']
    exc = [r for r in results if r.verdict == 'PASS (exception)']
    print('\n%d functions: %d PASS (%d of them listed exceptions), %d KNOWN DIFF (reported), %d FAIL (%.0f s)' % (
        len(results), len(results) - len(fails) - len(known), len(exc), len(known), len(fails), time.time() - t0))
    jp = a.json or os.path.join(out, 'results.json')
    with open(jp, 'w') as f:
        json.dump({'info': info, 'results': [r.as_dict() for r in results]}, f, indent=1, default=str)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
