r"""x_sensors.py: the sensor-detection target of the differential harness (run_diff.py EXTRA; STAGE3A_WORKPLAN
"6.3b results", item 3).

sh3.exe's detection model (Sensors/Sensors.cpp: CSensorsCtl::Action, UpdateSensorStates, UpdateSensors, Detect;
Sensors/SensorParams.cpp: the Sensors.cfg loader, GetSensorIndex / GetSensorParams) is compiled twice with its own
sh3.exe settings: VC7.1 = build.json flags + the exe defines (CP_ENABLED MOD_ENABLED STAB_EXE) + STAB_ENABLED,
against MSVCR71 and the VC7.1 images' import libraries; VS2022 = the 3a flags (vs_tu_flags) + ftol_compat, against
the UCRT and the VS2022 images' import libraries.  With it: sensors_stubs.cpp (copies of the leaf callees, recording
stand-ins) and sensors_test.cpp (the fakes, the samples, the tables), compiled the same way.  Each exe runs on its
own build's images (Kernel's Normalize / Transform3D, Utils' GetGameplaySettings, FileManager's CIniFile) from a
folder holding the game's Data\Cfg\Sensors.cfg (read only; GWX's if present, else the Steam game's).

SensorsGlobals.c is not compiled: Sensors.cpp itself defines g_fSensorLight / g_fSensorDt (the C file's commons
merge into those under VC7.1; the VS2022 project leaves it out).

Second part, SH3Sim's own detection model (the AI's: cmdr_AIFight::Detect, AIFight.cpp): sensors_aifight.cpp, a typed
image driver (drvcore.h) built once by VS2022, calls Detect by its .map address in both SH3Sim.act builds (VC7.1: LTCG
custom convention, p in eax; VS2022: thiscall) on byte-buffer objects, with g_SimDetection / s_pSimMan / s_p44980
poked; outputs the per-sensor rates, the decision flags and the contact fields.  (obj_Sensor itself, SH3Sim/Sensor.cpp,
has no decision: its Init converts the arcs to cosines, which the driver does the same way for both builds.)

The flips of "sens.Detect decision" are judged here: a flip is explained when the roll lies between the two
builds' chances (or within 2 ulps of both): the margin is roll - chance in each build.
"""
import os
import shutil
import struct
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SIDE = 'sens'
TUS = ['Sensors.cpp', 'SensorParams.cpp']
TEST = ['sensors_stubs.cpp', 'sensors_test.cpp']
LIBS = [('kernel', 'Kernel'), ('utils', 'Utils'), ('filemanager', 'FileManager'), ('simdata', 'SimData'),
        ('messagenet', 'MessageNet')]

R_ROLL = ('a roll near the threshold: the detection compares chance = rate * dt with the roll; VC7.1 keeps the '
          'rate product in an x87 register (64 bits), VS2022 rounds each named float; the flip is the roll falling '
          'between the two builds\' chances')
BUDGET = {          # 'sens.Detect decision' gets ({'flips': n}, R_ROLL) from run() when every flip is explained
    'sens.Detect chance': ({'rel': 1e-5}, 'the rate is a product of (1 - x) factors (fog, waves, range, aspect, own '
                           'speed, enemy speed, noise): where one factor is near 0 its rounding (VC7.1 x87 temporaries '
                           'such as the ST0 return of GetSpeedKnots and the quotients, VS2022 rounded named floats) is '
                           'amplified: worst 56 ulp = 3.4e-6 relative at a chance of 7.5e-6 (hydrophone, own-speed '
                           'factor 1 - 0.99347); 1 ulp elsewhere in 81 % of the differing chances'),
}
FLIPS = []          # the flips (for the report): dicts
STATS = {}          # rolls reached, chance differences, the expected flip rate of a uniform roll


def _build(ctx, side):
    import run_diff as rd
    sys.path.insert(0, os.path.join(ctx.repo, 'vs'))
    import gen_projects
    src = os.path.join(ctx.src3, 'Sensors')
    img = gen_projects.exe_image()
    sets = {os.path.basename(t['cpp']): t['settings'] for t in img['tus']
            if os.path.dirname(t['cpp']).lower() == src.lower()}
    st = sets['Sensors.cpp']
    d = os.path.join(ctx.out, 'sensors', side)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    objs = []
    srcs = [(os.path.join(src, t), sets[t]) for t in TUS] + [(os.path.join(HERE, t), st) for t in TEST]
    if side == 'v71':
        env = dict(os.environ, INCLUDE=os.pathsep.join(rd.SYSTEM_INCLUDES),
                   LIB=os.pathsep.join([rd.VC7LIB] + rd.SYSTEM_LIBS),
                   PATH=os.path.join(rd.VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        for cpp, s in srcs:
            fl = rd.vc71_tu_flags(os.path.join(src, 'Sensors.cpp'), s)
            obj = os.path.join(d, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
            rd.run([os.path.join(rd.VC, 'bin', 'cl.exe'), '/c', '/I' + src, '/I' + HERE] + fl + ['/Fo' + obj, cpp], d,
                   env, 'VC7.1 cl %s' % os.path.basename(cpp))
            objs.append(obj)
        libs = [os.path.join(ctx.out, 'v71', k, n + '.lib') for k, n in LIBS]
        exe = os.path.join(d, 'sensors_test.exe')
        rd.run([os.path.join(rd.VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE',
                '/NODEFAULTLIB'] + objs + libs +
               [os.path.join(rd.VC7LIB, 'msvcrt.lib'), os.path.join(rd.VC7LIB, 'oldnames.lib'),
                os.path.join(rd.VC, 'lib', 'kernel32.lib')], d, env,
               'VC7.1 link sensors_test')
    else:
        objs.append(rd.vs2022.ftol_obj(d))
        for cpp, s in srcs:
            obj = os.path.join(d, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
            r = rd.vs2022.run([rd.vs2022.cl(), '/c', '/I' + src, '/I' + HERE] + rd.vs_tu_flags(s) + ['/Fo' + obj, cpp],
                              d)
            if r.returncode:
                raise SystemExit('VS2022 cl %s failed:\n%s' % (cpp, (r.stdout + r.stderr)[-4000:]))
            objs.append(obj)
        libs = [os.path.join(ctx.out, 'vs', 'obj', n, n + '.lib') for _, n in LIBS]
        exe = os.path.join(d, 'sensors_test.exe')
        r = rd.vs2022.run([rd.vs2022.link(), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE'] + objs + libs +
                          ['user32.lib'], d)
        if r.returncode:
            raise SystemExit('VS2022 link sensors_test failed:\n%s' % (r.stdout + r.stderr)[-4000:])
    return exe


def _cfg_dir(ctx):
    d = os.path.join(ctx.out, 'sensors', 'cwd')
    os.makedirs(os.path.join(d, 'Data', 'Cfg'), exist_ok=True)
    for p in (os.path.join(ctx.repo, 'GWX', 'data', 'Cfg', 'Sensors.cfg'),
              os.path.join(ctx.game, 'data', 'Cfg', 'Sensors.cfg')):
        if os.path.exists(p):
            shutil.copyfile(p, os.path.join(d, 'Data', 'Cfg', 'Sensors.cfg'))
            return d, p
    return d, None


def _load(d, name):
    import run_diff as rd
    cols = open(os.path.join(d, name + '.cols')).read().split()
    cols = [(c.split(':', 1)[1], c.split(':', 1)[0]) for c in cols]
    dt, _ = rd.kinds_dtype(cols)
    a = np.fromfile(os.path.join(d, name + '.bin'), dtype=dt)
    return {n: a['c%d' % i] for i, (n, k) in enumerate(cols)}


def _f(u):
    return struct.unpack('<f', struct.pack('<I', int(u)))[0]


def _judge(dirs):
    """the flips of the decision table, each with the two builds' chances of the rolls"""
    ca, cb = _load(dirs['v71'], 'sens.Detect chance'), _load(dirs['vs'], 'sens.Detect chance')
    da, db = _load(dirs['v71'], 'sens.Detect decision'), _load(dirs['vs'], 'sens.Detect decision')
    bad = np.nonzero((da['flags'] != db['flags']) | (da['reports'] != db['reports']) |
                     (da['rolls'] != db['rolls']))[0]
    explained, out = 0, []
    for i in bad:
        ev = {'sample': int(da['sample'][i]), 'flags': (int(da['flags'][i]), int(db['flags'][i])), 'rolls': []}
        ok = int(ca['rolls'][i]) == int(cb['rolls'][i])
        for k in range(min(6, int(ca['rolls'][i]))):
            roll = _f(da['roll%d' % k][i])
            xa, xb = _f(ca['k%d.chance' % k][i]), _f(cb['k%d.chance' % k][i])
            ta, tb = roll <= xa, roll <= xb
            ev['rolls'].append({'k': k, 'type': (int(ca['k%d.type' % k][i]), int(cb['k%d.type' % k][i])),
                                'roll': roll, 'chance v71': xa, 'chance vs': xb,
                                'margin v71': xa - roll, 'margin vs': xb - roll})
            if ta != tb:
                ulp = abs(int(ca['k%d.chance' % k][i]) - int(cb['k%d.chance' % k][i]))
                ev['rolls'][-1]['chance ulps'] = ulp
                if ulp > 4:
                    ok = False
        ev['explained'] = ok and any(r.get('chance ulps') is not None for r in ev['rolls'])
        explained += ev['explained']
        out.append(ev)
    return explained, out


def run(ctx):
    n = 1000 if ctx.quick else 20000
    cwd, cfg = _cfg_dir(ctx)
    print('  sensors: Sensors.cfg from %s; %d samples' % (cfg, n), flush=True)
    dirs = {}
    for side in ('v71', 'vs'):
        exe = _build(ctx, side)
        od = os.path.join(ctx.out, 'sensors', 'res_' + side)
        shutil.rmtree(od, ignore_errors=True)
        os.makedirs(od)
        env = dict(os.environ, PATH=ctx.runs[side][0] + os.pathsep + os.environ.get('PATH', ''))
        import run_diff as rd
        env = rd.game_env(side, env)
        r = subprocess.run([exe, od, str(n)], cwd=cwd, env=env, capture_output=True, text=True, timeout=3600)
        if r.returncode:
            raise SystemExit('sensors_test (%s): rc %d\n%s' % (side, r.returncode, (r.stdout + r.stderr)[-3000:]))
        print('  sensors_test %s: %s' % (side, r.stdout.strip()), flush=True)
        dirs[side] = od
    explained, ev = _judge(dirs)
    FLIPS[:] = ev
    if ev and explained == len(ev):
        BUDGET['sens.Detect decision'] = ({'flips': explained}, R_ROLL)
        import __main__     # run_diff merged BUDGET before run(): add the entry to its table too
        if hasattr(__main__, 'BUDGET'):
            __main__.BUDGET['sens.Detect decision'] = BUDGET['sens.Detect decision']
    # how often a uniform roll in [0, 1) would fall between the two builds' chances (the flip rate of the game's roll)
    ca, cb = _load(dirs['v71'], 'sens.Detect chance'), _load(dirs['vs'], 'sens.Detect chance')
    tot, diff, rate, worst = 0, 0, 0.0, 0
    for k in range(6):
        a, b = ca['k%d.chance' % k].astype(np.int64), cb['k%d.chance' % k].astype(np.int64)
        m = (ca['k%d.type' % k].astype(np.int32) > 0) & (cb['k%d.type' % k].astype(np.int32) > 0)
        tot += int(m.sum())
        d = m & (a != b)
        diff += int(d.sum())
        worst = max(worst, int(np.abs(a - b)[m].max()) if m.any() else 0)
        fa = a[d].astype(np.uint32).view(np.float32).astype(np.float64)
        fb = b[d].astype(np.uint32).view(np.float32).astype(np.float64)
        lo = np.clip(np.minimum(fa, fb), 0, 1)
        hi = np.clip(np.maximum(fa, fb), 0, 1)
        rate += float((hi - lo).sum())
    STATS.update({'rolls with a rate': tot, 'chances differing': diff, 'max chance ulps': worst,
                  'expected flips per uniform roll': rate / tot if tot else 0.0})
    print('  sens: %d rolls with a rate, %d chances differ (max %d ulp); expected flip rate of a uniform roll '
          '%.3g per roll' % (tot, diff, worst, STATS['expected flips per uniform roll']), flush=True)
    with open(os.path.join(ctx.out, 'sensors', 'flips.txt'), 'w') as f:
        for e in ev:
            f.write('%r\n' % e)
    for e in ev[:10]:
        print('  sens flip: sample %d flags v71 %d / vs %d, explained %s' % (e['sample'], e['flags'][0], e['flags'][1],
                                                                          e['explained']))
        for r in e['rolls']:
            if 'chance ulps' in r:
                print('     roll %d (type %s): roll %.9g, chance v71 %.9g / vs %.9g (%d ulp)' % (
                    r['k'], r['type'], r['roll'], r['chance v71'], r['chance vs'], r['chance ulps']))
    print('  sens: %d decision flips, %d explained (build\\wp8_diff\\sensors\\flips.txt)' % (len(ev), explained),
          flush=True)
    return [dirs, run_ai(ctx)]


# ---------------------------------------------------------------- SH3Sim: the AI's detection (cmdr_AIFight::Detect)
AI_SYMS = ['SH3Sim!?Detect@cmdr_AIFight@@QAEXPAVCAIPoint@@PAVcmdr_AIUnit@@M@Z',
           'SH3Sim!?g_SimDetection@@3PAUSSimDetection@@A',
           'SH3Sim!?s_pSimMan@CSimController@@2PAV_SimMan@@A',
           'SH3Sim!?s_p44980@CSimController@@2PAXA',
           'Kernel!?RandomSeed@@YAXI@Z', 'Kernel!?Random32@@YAIXZ']
AI_TABLE = 'sens.AI Detect (SH3Sim cmdr_AIFight)'
R_AI = ('the decision SimRandExp() < t * rate: an exponential draw (22.18071 - log((float)Random32())) against the '
        'scan period times the rate; the rate differs by float rounding (VC7.1 x87 temporaries, VS2022 rounded named '
        'floats), so a draw within that difference flips the sighting')
AI_FLIPS = []
BUDGET[AI_TABLE] = ({'abs': 2e-4}, 'the rate = (min(pr, 1) - sens) / (1 - sens) x r: pr, the product of the range, '
                    'height, fog, light, waves, surface, speed and noise terms, cancels against the sensitivity near '
                    'the detection limit, which amplifies its float rounding (VC7.1 x87 temporaries, VS2022 rounded '
                    'named floats): up to 1.5e-4 relative at a rate of 1e-4 /s, absolute <= 9.2e-5 /s (a rate of '
                    '270 /s, 2 ulp); the decision compares t * rate with an Exp(1) draw, so the absolute difference '
                    'is what moves it')


def _sim_exp(r):
    f = np.float32(np.uint32(r))
    return float(np.float32(22.18071) - np.float32(np.log(np.float64(f) + 1.1754944e-38)))


def _judge_ai(dirs):
    a, b = _load(dirs['v71'], AI_TABLE), _load(dirs['vs'], AI_TABLE)
    bad = np.nonzero(a['flags'] != b['flags'])[0]
    out, explained = [], 0
    for i in bad:
        t = _f(a['t'][i])
        ev = {'sample': int(a['sample'][i]), 'flags': (int(a['flags'][i]), int(b['flags'][i])), 'types': []}
        diff = int(a['flags'][i]) ^ int(b['flags'][i])
        ok = int(a['fault'][i]) == 0 and int(b['fault'][i]) == 0
        for ty in range(4):
            if not diff & (1 << ty):
                continue
            ra, rb = _f(a['rate%d' % ty][i]), _f(b['rate%d' % ty][i])
            es = [_sim_exp(a['draw%d' % k][i]) for k in range(6)]
            k = int(np.argmin([min(abs(t * ra - e), abs(t * rb - e)) for e in es]))
            between = min(t * ra, t * rb) - 1e-6 * es[k] <= es[k] <= max(t * ra, t * rb) + 1e-6 * es[k]
            ev['types'].append({'type': ty, 'rate v71': ra, 'rate vs': rb, 't*rate v71': t * ra, 't*rate vs': t * rb,
                                'draw': k, 'exp draw': es[k], 'margin v71': t * ra - es[k], 'margin vs': t * rb - es[k],
                                'between': bool(between)})
            ok = ok and between and ra != rb and ra != 0 and rb != 0
        explained += ok
        ev['explained'] = ok
        out.append(ev)
    return explained, out


def run_ai(ctx):
    n = 2000 if ctx.quick else 40000
    exe = ctx.build_driver('sensors_aifight.cpp')
    dirs = {}
    for side in ('v71', 'vs'):
        dirs[side] = ctx.run_driver(exe, side, AI_SYMS, os.path.join(ctx.out, 'sensors', 'ai_' + side),
                                     [n, 'ltcg' if side == 'v71' else 'thiscall'])
    explained, ev = _judge_ai(dirs)
    AI_FLIPS[:] = ev
    # the expected number of flips: SimRandExp() is an Exp(1) draw, so a decision t * rate flips with probability
    # |t * (rate_a - rate_b)| * exp(-t * rate) (rate_a, rate_b > 0 both)
    a, b = _load(dirs['v71'], AI_TABLE), _load(dirs['vs'], AI_TABLE)
    t = a['t'].astype(np.uint32).view(np.float32).astype(np.float64)
    exp_flips, n_rates, n_diff, zero_one = 0.0, 0, 0, 0
    for ty in range(4):
        ra = a['rate%d' % ty].astype(np.uint32).view(np.float32).astype(np.float64)
        rb = b['rate%d' % ty].astype(np.uint32).view(np.float32).astype(np.float64)
        m = (ra > 0) & (rb > 0)
        n_rates += int(m.sum())
        n_diff += int((m & (ra != rb)).sum())
        zero_one += int(((ra > 0) != (rb > 0)).sum())
        exp_flips += float((np.abs(t * (ra - rb)) * np.exp(-t * np.minimum(ra, rb)))[m].sum())
    STATS.update({'AI rates': n_rates, 'AI rates differing': n_diff, 'AI detectable flips (rate 0 / > 0)': zero_one,
                  'AI expected decision flips': exp_flips})
    print('  sens AI: %d rates > 0, %d differ, %d detectable-limit flips (rate 0 in one build); expected decision '
          'flips over the run %.3g' % (n_rates, n_diff, zero_one, exp_flips), flush=True)
    if ev and explained == len(ev):
        BUDGET[AI_TABLE][0]['flips'] = explained       # the dict run_diff merged: the count is seen there too
    with open(os.path.join(ctx.out, 'sensors', 'ai_flips.txt'), 'w') as f:
        for e in ev:
            f.write('%r\n' % e)
    for e in ev[:10]:
        print('  sens AI flip: sample %d flags v71 %d / vs %d, explained %s' % (e['sample'], e['flags'][0],
                                                                             e['flags'][1], e['explained']))
        for x in e['types']:
            print('     type %d: t*rate v71 %.9g / vs %.9g, draw %d exp %.9g, margins %.3g / %.3g' % (
                x['type'], x['t*rate v71'], x['t*rate vs'], x['draw'], x['exp draw'], x['margin v71'],
                x['margin vs']))
    print('  sens AI: %d decision flips, %d explained (build\\wp8_diff\\sensors\\ai_flips.txt)' % (len(ev), explained),
          flush=True)
    return dirs
