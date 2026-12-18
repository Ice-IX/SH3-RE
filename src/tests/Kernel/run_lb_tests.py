r"""Tests of [Stability] FixLateBindingIndex (KRN-71, Kernel/LateBindIndex.cpp) and of the late-binding part of
[Debug] LoadTimeLog / LateBindingCheck (Kernel/LoadTimes.cpp), against OUR rebuilt Kernel.dll.

Usage: python run_lb_tests.py [--out DIR] [--dll KERNEL_DLL] [--vs2022 [--x64]] [--seeds 1,2,3]

Builds Kernel.dll from source (re/tools/build_kernel.py into OUT\dll, or build_vs.cmd with --vs2022; or takes
--dll, a DLL of OURS), compiles test_late_binding.cpp against it and runs it next to it, per seed.  --x64 (stage 3c
X3): Kernel.dll and the program built for x64 (the same checks; run_all.py --x64):

  off        FixLateBindingIndex=0: the original search (the reference trace)
  on         FixLateBindingIndex=1                                   the trace must equal `off`
  on+log     ... and [Debug] LoadTimeLog=1                            equal; LoadTimes.log shows index builds
  on+check   ... and LateBindingCheck=1                               equal; no MISMATCHES in LoadTimes.log
  off+log    FixLateBindingIndex=0, LoadTimeLog=1                     equal (the counted pass is the same pass)
  teeth      FixLateBindingIndex=1 with the deliberately wrong index (the LAST object of an ID wins,
             SetBindTestOrder): the trace must DIFFER from `off`
  teeth+check  the wrong index with LateBindingCheck=1: equal (the check uses the search's result) and the log
             lists MISMATCHES

The trace holds every callback in order with the object it got, every target slot, the pending list, the
parent / child links AssignBinding made, the visible sectors and the clones (test_late_binding.cpp).  Exit status
0 = passed.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests  # noqa: E402  (K7's runner: compiler environment, msvcr71 location, TOOLS)

RUNS = [
    # name, LB_INDEX, LB_TEETH, LoadTimeLog, LateBindingCheck
    ('off', 0, 0, 0, 0),
    ('on', 1, 0, 0, 0),
    ('on+log', 1, 0, 1, 0),
    ('on+check', 1, 0, 1, 1),
    ('off+log', 0, 0, 1, 0),
    ('teeth', 1, 1, 0, 0),
    ('teeth+check', 1, 1, 1, 1),
]


def run_once(exe, ddir, seed, scale, index, teeth, log, check):
    ini = os.path.join(ddir, 'communitypatches.ini')
    logf = os.path.join(ddir, 'LoadTimes.log')
    for p in (ini, logf):
        if os.path.exists(p):
            os.remove(p)
    if log or check:
        with open(ini, 'w', newline='\r\n') as f:
            f.write('[Debug]\nLoadTimeLog=%d\nLateBindingCheck=%d\n' % (log, check))
    env = dict(os.environ, LB_SEED=str(seed), LB_SCALE=str(scale), LB_INDEX=str(index), LB_TEETH=str(teeth))
    r = subprocess.run([exe], capture_output=True, text=True, cwd=ddir, env=env, timeout=600)
    text = open(logf, encoding='latin-1').read() if os.path.exists(logf) else ''
    if os.path.exists(ini):
        os.remove(ini)
    return r, text


def body(trace):
    """the trace without its first line (which says whether the log and the check were on)"""
    return trace.split('\n', 1)[1] if '\n' in trace else trace


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build_lb'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS; default: build one')
    ap.add_argument('--vs2022', action='store_true', help='Kernel.dll and the test program built with VS2022 (3a)')
    ap.add_argument('--x64', action='store_true', help='Kernel.dll and the test program built for x64 (VS2022)')
    ap.add_argument('--seeds', default='1,2,3')
    ap.add_argument('--scale', type=int, default=4)
    a = ap.parse_args(argv)
    run_tests.use_vs2022(a.vs2022, 'x64' if a.x64 else 'x86')
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    if a.dll:
        dll = os.path.abspath(a.dll)
    elif a.vs2022 or a.x64:
        dll = run_tests.build_dll_vs2022(out)
    else:
        bdir = os.path.join(out, 'dll')
        env = dict(os.environ)
        env.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
        r = subprocess.run([sys.executable, os.path.join(run_tests.TOOLS, 'build_kernel.py'), bdir, '--jobs', '2'],
                           capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit('build_kernel.py failed (rc %d)\n%s' % (r.returncode, (r.stdout + r.stderr)[-2000:]))
        dll = os.path.join(bdir, 'Kernel.dll')
    # a folder of its own: the runs write communitypatches.ini and LoadTimes.log next to the program, which must not
    # touch a Kernel.dll folder that other suites share (run_all --jobs)
    ddir = os.path.join(out, 'run')
    os.makedirs(ddir, exist_ok=True)
    shutil.copyfile(dll, os.path.join(ddir, 'Kernel.dll'))
    shutil.copyfile(run_tests.MSVCR71, os.path.join(ddir, 'msvcr71.dll'))
    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    exe = os.path.join(ddir, 'test_late_binding.exe')
    run_tests.compile_exe(os.path.join(HERE, 'test_late_binding.cpp'), exe, objdir, [run_tests.kernel_lib(dll)])

    fails = []
    checks = 0

    def check(ok, what):
        nonlocal checks
        checks += 1
        if not ok:
            fails.append(what)
            print('FAIL ' + what)

    for seed in [int(s) for s in a.seeds.split(',') if s]:
        res = {}
        for name, index, teeth, log, check_on in RUNS:
            r, logtext = run_once(exe, ddir, seed, a.scale, index, teeth, log, check_on)
            ok = r.returncode == 0 and r.stdout.rstrip().splitlines()[-1].startswith('objects ')
            check(ok, 'seed %d %s: the program ran (rc %d) %s' % (seed, name, r.returncode, r.stderr[-300:]))
            res[name] = (r.stdout, logtext)
        ref = body(res['off'][0])
        last = ref.rstrip().splitlines()[-1]
        callbacks = ref.count('\ncb ')
        pending = len(re.findall(r'^pending ', ref.split('-- final pass')[-1], re.M))
        print('seed %d: %s, %d callbacks, %d pending at the end, trace %d lines'
              % (seed, last, callbacks, pending, ref.count('\n')))
        check(callbacks > 500, 'seed %d: the reference trace has callbacks' % seed)
        for name in ('on', 'on+log', 'on+check', 'off+log', 'teeth+check'):
            check(body(res[name][0]) == ref, 'seed %d %s: the trace equals the original search\'s' % (seed, name))
        check(body(res['teeth'][0]) != ref, 'seed %d teeth: the wrong index (last wins) changes the trace' % seed)
        for name in ('on+log', 'on+check', 'off+log', 'teeth+check'):
            check('== load' in res[name][1] and 'pass 1 ' in res[name][1],
                  'seed %d %s: LoadTimes.log has the load and its passes' % (seed, name))
        for name in ('on+log', 'on+check'):
            lt = res[name][1]
            builds = [int(x) for x in re.findall(r'index builds (\d+) objects', lt)]
            check(sum(builds) > 0, 'seed %d %s: the index was used (builds %d)' % (seed, name, sum(builds)))
            check('MISMATCHES' not in lt, 'seed %d %s: no mismatches' % (seed, name))
        check('index builds' not in res['off+log'][1], 'seed %d off+log: no index' % seed)
        lt = res['teeth+check'][1]
        mm = sum(int(x) for x in re.findall(r'pass \d+ .*MISMATCHES (\d+)', lt))
        check(mm > 0 and 'LateBindingCheck: ' in lt,
              'seed %d teeth+check: the check found the wrong index (%d mismatches)' % (seed, mm))
        if seed == 1:
            m = re.search(r'^  full .*$', res['on+check'][1], re.M)
            if m:
                print('  on+check: ' + m.group(0).strip())
    print('late binding: %d checks, %d failed' % (checks, len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
