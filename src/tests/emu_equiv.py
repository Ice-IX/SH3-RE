r"""emu_equiv.py: the equivalence check of changes to the emulator (re/tools/emucheck.py) and its runners: a reference
of every emulator suite's results, and an exact comparison of a later run against it.

Usage: python -I emu_equiv.py run OUT [--toolchain vc71|vs2022|both] [--jobs N] [--only NAME[,NAME...]]
       python -I emu_equiv.py diff REF OUT [--only NAME[,NAME...]]

run: each emulator suite of run_all.py (EMU_SUITES) is started as run_all.py starts it (`<runner> [--vs2022]`, the
Kernel runners with a Kernel.dll built once per toolchain), with EMUCHECK_TRACE=OUT\trace\<toolchain>\<suite>: every
emucheck.emulate() result (side, function, case, inputs, outcome and a digest of the whole result: registers, x87,
writes, calls with their arguments, reads) and every emucheck.compare() verdict (the difference texts) of the suite,
in every process it starts.  OUT\<toolchain>\<suite>.log is its output, OUT\times.json the wall time and exit status.

diff: per suite and toolchain, the trace records (a multiset: worker processes may run in any order) and the output
with the timing numbers and temporary paths masked (normalize()) must be the same in REF and OUT; every difference
is printed.  Exit status 0 = no result difference.
"""
import argparse
import collections
import glob
import json
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_all  # noqa: E402  (thistree: this checkout)

EMU_SUITES = ['invariants/EnvSim', 'invariants/fn_sh3a', 'invariants/fn_sh3b', 'invariants/fn_sim',
              'invariants/fn_dll', 'Kernel K7', 'Kernel CAM', 'Kernel CAM inv', 'Kernel MATH inv', 'Stability T7',
              'Stability T7 fix_a', 'Stability T7 fixb']


def slug(name):
    return name.replace('/', '_').replace(' ', '_')


def run_one(name, runner, extra, tc, out, kernel):
    args = []
    if extra[:1] == ['@kernel']:
        if kernel.get(tc) is None:
            return name, tc, -1, 0.0
        args = ['--dll', kernel[tc], '--out', os.path.join(out, 'kout', tc, 'kernel_' + extra[1])] + list(extra[2:])
    else:
        args = list(extra)
    if tc == 'vs2022':
        args.append('--vs2022')
    script = os.path.join(HERE, runner)
    # (PYTHONHASHSEED: a callee's name set (its aliases) is built in set order, which the hash seed changes from run
    # to run; compare() takes any common name, the trace records the whole set)
    env = dict(os.environ, EMUCHECK_TRACE=os.path.join(out, 'trace', tc, slug(name)), PYTHONHASHSEED='0')
    t0 = time.time()
    r = subprocess.run([sys.executable, script] + args, cwd=os.path.dirname(script), capture_output=True, text=True,
                       errors='replace', env=env)
    dt = time.time() - t0
    os.makedirs(os.path.join(out, tc), exist_ok=True)
    with open(os.path.join(out, tc, slug(name) + '.log'), 'w', newline='\n') as f:
        f.write(r.stdout + r.stderr)
    return name, tc, r.returncode, dt


def cmd_run(a):
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    tcs = ['vc71', 'vs2022'] if a.toolchain == 'both' else [a.toolchain]
    names = [n.strip() for n in a.only.split(',')] if a.only else EMU_SUITES
    suites = [s for s in run_all.SUITES if s[0] in names]
    kernel = {}
    if any(s[2][:1] == ['@kernel'] for s in suites):
        for tc in tcs:
            kernel[tc] = run_all.build_kernel(tc, os.path.join(out, 'kout'))[0]
            print('Kernel.dll (%s): %s' % (tc, kernel[tc]))
            sys.stdout.flush()
    jobs = []
    for name, runner, extra, mode in suites:
        jobs += [(name, runner, extra, 'both' if mode == 'both' else tc) for tc in (['vc71'] if mode == 'both' else tcs)]
    # (a suite folder's runs share its build folders: one after the other, as run_all.py does)
    groups = collections.OrderedDict()
    for j in jobs:
        groups.setdefault(os.path.dirname(j[1]).lower(), []).append(j)
    times = {}
    tpath = os.path.join(out, 'times.json')
    if os.path.exists(tpath):
        times = json.load(open(tpath))

    def group(g):
        res = []
        for name, runner, extra, tc in g:
            r = run_one(name, runner, extra, tc, out, kernel)
            print('%-24s %-7s exit %d  %.0f s' % r)
            sys.stdout.flush()
            res.append(r)
        return res
    # (the long suites first, each folder's in its order)
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for res in ex.map(group, list(groups.values())):
            for name, tc, rc, dt in res:
                times['%s|%s' % (name, tc)] = {'exit': rc, 'secs': round(dt, 1)}
    with open(tpath, 'w', newline='\n') as f:
        json.dump(times, f, indent=1, sort_keys=True)
    bad = [k for k, v in times.items() if v['exit'] != 0]
    print('%d runs, %d exit status != 0%s' % (len(times), len(bad), (': ' + ', '.join(bad)) if bad else ''))
    return 0


TIMING = [(re.compile(r'\d+(\.\d+)?\s*(s|ms|sec|secs|seconds)\b'), 'N s'),
          (re.compile(r'(emucheck|t7emu|tmp)_[A-Za-z0-9_]{6,}'), r'\1_TMP')]


def normalize(text):
    out = []
    for line in text.splitlines():
        if re.match(r'\S+: \d+ sources -> ', line):
            continue        # (a library build's message: only when it was out of date)
        for rx, rep in TIMING:
            line = rx.sub(rep, line)
        out.append(line)
    return out


def load_trace(d):
    recs = collections.Counter()
    for p in sorted(glob.glob(os.path.join(d, '*.jsonl'))):
        for line in open(p):
            recs[line.rstrip('\n')] += 1
    return recs


def cmd_diff(a):
    ref, out = os.path.abspath(a.ref), os.path.abspath(a.out)
    names = [n.strip() for n in a.only.split(',')] if a.only else EMU_SUITES
    tref = json.load(open(os.path.join(ref, 'times.json')))
    tout = json.load(open(os.path.join(out, 'times.json')))
    bad = 0
    print('%-24s %-7s %9s %9s  %s' % ('suite', 'tc', 'ref s', 'new s', 'result'))
    for key in sorted(tref):
        name, tc = key.split('|')
        if name not in names:
            continue
        if key not in tout:
            print('%-24s %-7s missing in %s' % (name, tc, out))
            bad += 1
            continue
        problems = []
        if tref[key]['exit'] != tout[key]['exit']:
            problems.append('exit status %d vs %d' % (tref[key]['exit'], tout[key]['exit']))
        tdir = tc
        ra = load_trace(os.path.join(ref, 'trace', tdir, slug(name)))
        rb = load_trace(os.path.join(out, 'trace', tdir, slug(name)))
        if ra != rb:
            only_a, only_b = ra - rb, rb - ra
            problems.append('trace: %d records, %d only in the reference, %d only in the new run' % (
                sum(ra.values()), sum(only_a.values()), sum(only_b.values())))
            for x in list(only_a)[:3]:
                problems.append('  ref only: ' + x[:400])
            for x in list(only_b)[:3]:
                problems.append('  new only: ' + x[:400])
        la = normalize(open(os.path.join(ref, tdir, slug(name) + '.log'), errors='replace').read())
        lb = normalize(open(os.path.join(out, tdir, slug(name) + '.log'), errors='replace').read())
        if la != lb:
            import difflib
            d = [x for x in difflib.unified_diff(la, lb, lineterm='', n=0) if not x.startswith(('---', '+++', '@@'))]
            problems.append('output: %d differing lines' % len(d))
            problems += ['  ' + x[:300] for x in d[:8]]
        print('%-24s %-7s %9.1f %9.1f  %s (%d trace records)' % (
            name, tc, tref[key]['secs'], tout[key]['secs'], 'SAME' if not problems else 'DIFFERENT', sum(ra.values())))
        for p in problems:
            print('    ' + p)
        bad += bool(problems)
    print('%d suite runs differ' % bad)
    return 1 if bad else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    r = sub.add_parser('run')
    r.add_argument('out')
    r.add_argument('--toolchain', choices=('vc71', 'vs2022', 'both'), default='both')
    r.add_argument('--jobs', type=int, default=4)
    r.add_argument('--only')
    d = sub.add_parser('diff')
    d.add_argument('ref')
    d.add_argument('out')
    d.add_argument('--only')
    a = ap.parse_args(argv)
    return cmd_run(a) if a.cmd == 'run' else cmd_diff(a)


if __name__ == '__main__':
    sys.exit(main())
