r"""x_crewai.py: the 6.3b target "CrewAI aiming and the CTDC members" of run_diff.py (STAGE3A_WORKPLAN 6.3b).

sh3.exe code with game-state dependencies: the TUs Mission\MisTDC.cpp (CTDC), Mission\UnitUtils.cpp
(ComputeFiringSolution, GetUnitHeading, g_fTdcSpreadAngle) and Mission\CrewAI.cpp (the torpedo officer's target
choice, the deck gun's aim, the AA guns' aim error) are compiled twice with their sh3.exe settings (VC7.1: the
build.json flags + the stage-2 defines, against MSVCR71; VS2022: the 3a settings of the generated project, UCRT +
ftol_compat), each with the test (crewai_main.cpp, crewai_tdc.cpp, crewai_crew.cpp, crewai_extra.cpp,
crewai_tubes.h) into one test program per build.  The program links the import libraries of the same build's images
(Kernel: Random32 / RandomSeed / Transform3D::GetColumn ...) and runs in that build's image folder; the torpedo system is a real wpn_SubTorpedoSys of that build's SH3Sim.act (a byte
buffer whose vftable is SH3Sim's, so CTubeSystem::Solve is SH3Sim's solution, SolveTDC).  Every other external the TUs
name is bound to an aborting stub (/ALTERNATENAME on the linker's unresolved list, for both linkers); the game
globals the tested functions read are defined by the test.  crewai_extra.cpp holds copies of four small sh3.exe
functions from TUs not built here (RandomFloat of PageBarracks.cpp, AddAngles of MissionGenerator.cpp,
IsSeaUnitClass of RadioReports.cpp and, for VS2022 only, the AngleTo / BearingTo / DistanceTo bodies CrewAI.cpp
compiles in its own TU under VC7.1) and StabOn / StabSwitchRead (fixes on, switches at their defaults).
The stage-2 fixes are on (STAB_ENABLED, StabOn() = 1) in both builds.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_diff as rd  # noqa: E402

SIDE = 'tdc'
MISSION = os.path.join(rd.SRC3, 'Mission')
TUS = [os.path.join(MISSION, t) for t in ('MisTDC.cpp', 'UnitUtils.cpp', 'CrewAI.cpp')]
TESTS = ['crewai_main.cpp', 'crewai_tdc.cpp', 'crewai_crew.cpp', 'crewai_extra.cpp']
# the game globals and engine calls the tested functions reach, defined by the test (crewai_crew.cpp):
# (a substring of the decorated name, the test's symbol)
REAL = [('?s_pSH3Commands@SH3Commands@@', '_cai_pSH3Commands'), ('?g_pSubWeapon@@', '_cai_pSubWeapon'),
        ('?g_pContactList@@', '_cai_pContactList'), ('?g_pRadioReports@@', '_cai_pRadioReports'),
        ('?g_pSourceContact@@', '_cai_pSourceContact'), ('?Selection_Set@@', '_cai_Selection_Set'),
        ('?PlayCrewSound@CRadioReports@@', '@cai_PlayCrewSound@12')]
# the images whose import libraries the test links (the rest of the TUs' imports get aborting stubs)
LIBS = [('kernel', 'Kernel'), ('property', 'property'), ('messagenet', 'MessageNet'), ('filemanager', 'FileManager'),
        ('simdata', 'SimData'), ('utils', 'Utils'), ('drawlib', 'DrawLib')]

# measured maxima (full run: 100,000 samples per table, 40,000 CTDC sequences), rounded up; every discrete output
# (solution bits, CTDC returns and states, the chosen contact, the crew sound) equal
R_X87 = ('VC7.1 keeps float temporaries and named float locals in x87 registers (64-bit mantissa); VS2022 '
         '/fp:precise rounds each to 24 bits')
BUDGET = {
    'tdc.RelativeBearing': ({'scale_ulp': 4}, '(float)atan2(dx, dz) * 57.295776f is used unrounded by VC7.1 in the '
                            '+360 wrap and AddAngles; <= 2 scale ulp (3.05e-5 deg); ' + R_X87),
    'tdc.ComputeFiringSolution': ({'rel': 1e-3}, "SH3Sim's wpn_SubTorpedoSys::SolveTDC underneath (6.3: SimTdcIntercept's "
                                  '1 / a and sqrt(b^2 - ac) with float temporaries): gyro angles <= 2.0e-5 rad '
                                  '(0.0012 deg), run times <= 0.034 s below 3000 s (1.0e-4 relative), 53 s only on run '
                                  'times of days (torpedo barely faster than the target); the result bits equal; '
                                  + R_X87),
    'tdc.CTDC members': ({'scale_ulp': 6}, 'SetBearing / ApplyObservation: m_fAoB = v - m_fBearing + m_fAoB with the '
                         'difference unrounded in VC7.1, the solution in degrees ((2 pi - g) * 57.295784f): <= 3 scale '
                         'ulp (9.2e-5 deg of the angles, 3.7e-4 s of the run times); every return value, '
                         'm_nSolution, the lock and the envelope equal; ' + R_X87),
    'crew.SelectAttackTarget': ({'scale_ulp': 12}, 'the chosen contact and the crew sound equal in every sample; the '
                                'g0..g5 columns are the margin evidence (each candidate\'s |gyro| recomputed by the '
                                'test with the real ComputeFiringSolution: the test\'s own float code differs too): '
                                '<= 7.5 scale ulp (1.8e-6 rad)'),
}
KNOWN_DIFF = {}


def tu_settings():
    img = rd.gen_projects.exe_image()
    return {os.path.normcase(t['cpp']): t['settings'] for t in img['tus']}


def stub_source(names):
    """C stubs for the unresolved externals: an aborting function per name (a pointer to it for __imp_ names)"""
    lines = ['#include <stdio.h>', '#include <stdlib.h>']
    bind = {}
    for i, n in enumerate(names):
        lines.append('void cai_unexp_%d(void) { printf("unexpected call: %s\\n"); fflush(stdout); exit(9); }'
                     % (i, n.replace('\\', '\\\\').replace('"', '\\"')))
        if n.startswith('__imp_'):
            lines.append('void *cai_unexp_p%d = (void *)cai_unexp_%d;' % (i, i))
            bind[n] = '_cai_unexp_p%d' % i
        else:
            bind[n] = '_cai_unexp_%d' % i
    return '\n'.join(lines) + '\n', bind


def link_with_stubs(link_cmd, compile_stub, d, env=None, runner=None):
    """link; on unresolved externals compile stubs for them, bind each with /ALTERNATENAME and link again"""
    run = runner
    r = run(link_cmd, d)
    if r.returncode == 0:
        return []
    names = rd.vs2022.unresolved(r.stdout + r.stderr)
    if not names:
        raise SystemExit('link failed:\n%s' % (r.stdout + r.stderr)[-6000:])
    real = {}
    for n in names:
        for key, sym in REAL:
            if key in n:
                real[n] = sym
    src, bind = stub_source([n for n in names if n not in real])
    bind.update(real)
    sp = os.path.join(d, 'stubs.c')
    with open(sp, 'w', newline='\n') as f:
        f.write(src)
    obj = compile_stub(sp)
    alt = ['/ALTERNATENAME:%s=%s' % (n, b) for n, b in bind.items()]
    r = run(link_cmd + [obj] + alt, d)
    if r.returncode:
        raise SystemExit('link failed after stubbing:\n%s' % (r.stdout + r.stderr)[-6000:])
    return names


def build(out, side, vs_dir=None):
    st = tu_settings()
    crew_st = st[os.path.normcase(TUS[2])]
    d = os.path.join(out, 'crewai', side)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    exe = os.path.join(d, 'crewai_%s.exe' % side)
    srcs = [(t, st[os.path.normcase(t)], t) for t in TUS] + [(os.path.join(HERE, t), crew_st, TUS[2]) for t in TESTS]
    objs = []
    if side == 'v71':
        env = dict(os.environ, INCLUDE=os.pathsep.join(rd.SYSTEM_INCLUDES),
                   LIB=os.pathsep.join([rd.VC7LIB] + rd.SYSTEM_LIBS),
                   PATH=os.path.join(rd.VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
        cl = os.path.join(rd.VC, 'bin', 'cl.exe')

        def runner(cmd, cwd):
            return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors='replace')
        for cpp, s, flag_src in srcs:
            obj = os.path.join(d, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
            r = runner([cl, '/c', '/I' + HERE, '/I' + MISSION] + rd.vc71_tu_flags(flag_src, s) +
                       ['/Fo' + obj, cpp], os.path.dirname(flag_src))
            if r.returncode:
                raise SystemExit('VC7.1 cl %s:\n%s' % (cpp, (r.stdout + r.stderr)[-4000:]))
            objs.append(obj)
        libs = [os.path.join(out, 'v71', k, n + '.lib') for k, n in LIBS]
        cmd = [os.path.join(rd.VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE', '/NODEFAULTLIB',
               '/FORCE:MULTIPLE',     # (was for CrewAI.obj's RelativeBearing copy, gone in cleanup C7; harmless)
               '/MAP:' + exe[:-4] + '.map'] + objs + libs + \
              [os.path.join(rd.VC7LIB, 'msvcrt.lib'),
               os.path.join(rd.VC7LIB, 'oldnames.lib'), os.path.join(rd.VC, 'lib', 'kernel32.lib')]

        def cstub(sp):
            obj = sp[:-2] + '.obj'
            r = runner([cl, '/nologo', '/c', '/O2', '/MD', '/Fo' + obj, sp], d)
            if r.returncode:
                raise SystemExit(r.stdout + r.stderr)
            return obj
    else:
        def runner(cmd, cwd):
            return rd.vs2022.run(cmd, cwd)
        objs.append(rd.vs2022.ftol_obj(d))
        for cpp, s, flag_src in srcs:
            obj = os.path.join(d, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
            r = runner([rd.vs2022.cl(), '/c', '/I' + HERE, '/I' + MISSION] + rd.vs_tu_flags(s) + ['/Fo' + obj, cpp],
                       os.path.dirname(flag_src))
            if r.returncode:
                raise SystemExit('VS2022 cl %s:\n%s' % (cpp, (r.stdout + r.stderr)[-4000:]))
            objs.append(obj)
        libs = [os.path.join(vs_dir or os.path.join(out, 'vs'), 'obj', n, n + '.lib') for _, n in LIBS]
        cmd = [rd.vs2022.link(), '/nologo', '/OUT:' + exe, '/SUBSYSTEM:CONSOLE', '/MAP:' + exe[:-4] + '.map'] + \
            objs + libs + ['kernel32.lib', 'user32.lib']

        def cstub(sp):
            obj = sp[:-2] + '.obj'
            r = runner([rd.vs2022.cl(), '/nologo', '/c', '/O2', '/MD', '/Fo' + obj, sp], d)
            if r.returncode:
                raise SystemExit(r.stdout + r.stderr)
            return obj
    stubbed = link_with_stubs(cmd, cstub, d, runner=runner)
    with open(os.path.join(d, 'stubbed.txt'), 'w') as f:
        f.write('\n'.join(stubbed) + '\n')
    return exe


def table(d, name):
    """{column: float64 / int array} of one diffrec table"""
    import numpy as np
    cols = open(os.path.join(d, name + '.cols')).read().split()
    cols = [(c.split(':', 1)[1], c.split(':', 1)[0]) for c in cols]
    dt, _ = rd.kinds_dtype(cols)
    raw = np.fromfile(os.path.join(d, name + '.bin'), dtype=dt)
    out = {}
    for i, (n, k) in enumerate(cols):
        v = raw['c%d' % i]
        if k in 'fF':
            out[n] = v.view(np.float32).astype(np.float64)
        elif k in 'dD':
            out[n] = v.view(np.float64)
        elif k in 'iI':
            out[n] = v.view(np.int32).astype(np.int64)
        else:
            out[n] = v.astype(np.int64)
    return out


def margins(dirs):
    """how close the discrete decisions came to their thresholds (VC7.1 values): printed, for the report"""
    import numpy as np
    a = table(dirs['v71'], 'tdc.ComputeFiringSolution')
    sp = np.where(a['spread'] == 0, np.float32(2.3561945), a['spread'])
    m = np.minimum(np.abs(np.abs(a['gyro']) - sp), np.abs(np.abs(a['gyro2']) - sp))
    i = int(np.argmin(m))
    print('    margin ComputeFiringSolution bits: min | |gyro| - spread | = %.3g rad (row %d: gyro %r gyro2 %r spread '
          '%r)' % (m[i], i, a['gyro'][i], a['gyro2'][i], sp[i]))
    c = table(dirs['v71'], 'tdc.CTDC members')
    f = c['fire3']
    g = np.where(f > 180, 360 - f, f)
    lim = 15 + 10 * c['wide']
    ok = (c['obsr'] >= 300) & (c['obsr'] <= 1000) & (np.abs(c['obsa']) >= 45) & (np.abs(c['obsa']) <= 100)
    mg = np.where(ok, np.minimum(np.abs(g - lim), np.abs(g + lim)), np.inf)
    i = int(np.argmin(mg))
    print('    margin IsInFiringEnvelope: %d of %d in range / AoB, %d inside; min | gyro -+ limit | = %.3g deg (row %d)'
          % (int(ok.sum()), len(f), int(c['env'].sum()), mg[i], i))
    s = table(dirs['v71'], 'crew.SelectAttackTarget')
    g = np.stack([s['g%d' % k] for k in range(6)], 1)
    g = np.where(g >= 0, g, np.inf)
    srt = np.sort(g, 1)
    gap = np.where(np.isfinite(srt[:, 1]), srt[:, 1] - np.where(np.isfinite(srt[:, 0]), srt[:, 0], 0), np.inf)
    i = int(np.argmin(gap))
    print('    margin SelectAttackTarget: %d of %d samples chose a contact, %d with two or more candidates; min gap of '
          'the two smallest |gyro| = %.3g rad (row %d: %r, %r)' % (int((s['chosen'] >= 0).sum()), len(gap),
                                                                  int(np.isfinite(gap).sum()), gap[i], i, srt[i, 0],
                                                                  srt[i, 1]))


def run(ctx):
    n = 400 if ctx.quick else 20000
    dirs = {}
    for side in ('v71', 'vs'):
        exe = build(ctx.out, side, ctx.vs_dir)
        od = os.path.join(ctx.out, 'res_crewai_' + side)
        shutil.rmtree(od, ignore_errors=True)
        os.makedirs(od)
        rdir = ctx.runs[side][0]
        sp = ctx.write_syms(side, ['SH3Sim!??_7wpn_SubTorpedoSys@@6B@'], os.path.join(od, 'syms.txt'))
        r = subprocess.run([exe, rdir, sp, od, str(n)], cwd=rdir, capture_output=True, text=True, timeout=3600,
                           env=rd.game_env(side))
        if r.returncode:
            raise SystemExit('%s: rc %d\n%s' % (exe, r.returncode, (r.stdout + r.stderr)[-4000:]))
        print('  crewai %s: %s' % (side, r.stdout.strip()[-300:]), flush=True)
        dirs[side] = od
    margins(dirs)
    return [dirs]
