"""runcases.py NEW [--cov LOG] [--jobs J] [--only SUBSTR...] [--list]: every P7 evidence run of cases.py against
OUR build NEW (ec.py: emucheck with the static pairs, reads compared, NULL page faulting), each at the x87
precision of MSVCRT (fpcw 0x027f) and of the game under D3D (0x007f).  --cov LOG records the executed branch
edges of both images (kbool/sitecustomize.py) for cov.py.  Prints one line per run, PASS/FAIL, and exits 1
when any run fails (a run that has no case returning on both sides counts as a failure: it tests nothing)."""
import concurrent.futures as cf
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cases  # noqa: E402


def runs(new):
    for func, rl in cases.CASES.items():
        for k, r in enumerate(rl):
            r = list(r)
            fps = ['0x037f', '0x027f', '0x007f']
            if 'fault' in r:        # every case is expected to fault (or time out) alike on both sides
                r.remove('fault')
                r.append('#fault')
            if 'nofp' in r:
                r.remove('nofp')
                fps = ['0x027f']
            for fp in fps:
                yield func, k, fp, r


def one(new, func, k, fp, r, env, idx=0):
    if '#fault' in r:
        r = [x for x in r if x != '#fault']
        rc, line, first = one(new, func, k, fp, r, env, idx)
        if ' 0 DIFFERENT' in line and ' 0 equal,' in line:
            return 0, 'expected fault alike: ' + line, first
        return 1, 'expected fault alike, but: ' + line, first
    if 'BRANCHCOV_LOG' in env:          # one log file per run (parallel runs append at exit)
        env = dict(env)
        env['BRANCHCOV_LOG'] = '%s.%04d' % (env['BRANCHCOV_LOG'], idx)
    import json
    import tempfile
    fd, af = tempfile.mkstemp(prefix='p7args_', suffix='.json')
    with os.fdopen(fd, 'w') as fh:
        json.dump([func, '--new', new, '--fpcw', fp] + r, fh)
    cmd = [sys.executable, os.path.join(HERE, 'ec.py'), '--argsfile', af]
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, env=env, timeout=3600)
    finally:
        os.remove(af)
    line = next((l.strip() for l in reversed(p.stdout.splitlines()) if ' cases: ' in l), '')
    first = next((l.strip() for l in p.stdout.splitlines() if 'DIFFERENT:' in l), '')
    if not line:
        line = (p.stdout + p.stderr).strip()[-400:]
    diffs = [l for l in p.stdout.splitlines() if 'DIFFERENT:' in l]
    if p.returncode and env.get('EMUCHECK_FPX') == '1' and diffs and all(spill_only(l) for l in diffs):
        # every shown difference is only that one side stores MORE x87 values (a spill or a kept copy of an
        # equal value) while the other side's stored values all occur on this side too: the run is repeated
        # without the multiset check; it must then pass on everything else (outcome, returns, memory, calls,
        # reads).  Reported as PASS-SPILL (reviewed in P7.md).
        env2 = dict(env)
        env2['EMUCHECK_FPX'] = '0'
        rc2, line2, first2 = one(new, func, k, fp, r, env2, idx + 50000)
        if rc2 == 0:
            return 0, 'PASS-SPILL (fpx: extra x87 stores only; without fpx: %s)' % line2, first
    if p.returncode and env.get('EMUCHECK_FPX') == '1' and diffs and all(fpx_only(l) for l in diffs):
        # (P10) the shown differences are the x87 value multiset only (both sides store values the other does
        # not: intermediates in another order, a NaN kept in another register); everything else is compared
        # again without the multiset.  Reported as FPX-ONLY: not a pass by itself (P10.md reviews each).
        env2 = dict(env)
        env2['EMUCHECK_FPX'] = '0'
        rc2, line2, first2 = one(new, func, k, fp, r, env2, idx + 60000)
        if rc2 == 0:
            return 2, 'FPX-ONLY (outputs equal; without fpx: %s)' % line2, first
    return p.returncode, line, first


def fpx_only(l):
    """a DIFFERENT line whose only difference is the x87 multiset"""
    return 'fp multiset' in l and '|' not in l.split('DIFFERENT:', 1)[1]


def spill_only(l):
    """a DIFFERENT line whose only difference is the x87 multiset, with one side's 'only' list empty"""
    if 'fp multiset' not in l or '|' in l.split('DIFFERENT:', 1)[1]:
        return False
    return 'original only []' in l or 'new only []' in l


def main(argv):
    new = argv[0]
    env = dict(os.environ)
    env['EMUCHECK_NULL_FAULT'] = '1'
    env.setdefault('EMUCHECK_FPX', '1')     # every stored float / fcom operand pair compared as a multiset
    jobs = 3
    only = []
    i = 1
    while i < len(argv):
        if argv[i] == '--cov':
            log = os.path.abspath(argv[i + 1])
            copy_dir = os.path.join(os.path.dirname(log), 'orig_copy')
            os.makedirs(copy_dir, exist_ok=True)
            sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
            import dll_recipes
            src = dll_recipes.RECIPES['sh3sim']['original']
            copy = os.path.join(copy_dir, os.path.basename(src))
            shutil.copyfile(src, copy)
            import glob
            for old in glob.glob(log + '.*'):
                os.remove(old)
            env['BRANCHCOV_LOG'] = log          # each run writes LOG.NNNN; cov.py reads "LOG.*"
            env['BRANCHCOV_ORIG'] = copy
            env['BRANCHCOV_NEW'] = os.path.abspath(new)
            env['PYTHONPATH'] = os.path.join(HERE, '..', 'kbool') + os.pathsep + env.get('PYTHONPATH', '')
            i += 2
        elif argv[i] == '--jobs':
            jobs = int(argv[i + 1])
            i += 2
        elif argv[i] == '--only':
            only.append(argv[i + 1])
            i += 2
        elif argv[i] == '--list':
            for func, k, fp, r in runs(new):
                print(func, k, fp, ' '.join(r))
            return 0
        else:
            raise SystemExit('runcases: unknown option %s' % argv[i])
    todo = [x for x in runs(new) if not only or any(o in x[0] for o in only)]
    bad = 0
    with cf.ThreadPoolExecutor(jobs) as ex:
        futs = [(x, ex.submit(one, new, *x, env, i)) for i, x in enumerate(todo)]
        for (func, k, fp, r), fu in futs:
            rc, line, first = fu.result()
            ok = rc == 0
            bad += not ok
            print('%s %-55s run %d fpcw %s: %s' % ('PASS' if ok else ('FPXO' if rc == 2 else 'FAIL'), func[:55], k,
                                                    fp, line[:330]))
            if not ok and first:
                print('      ' + first[:400])
            sys.stdout.flush()
    print('%d runs, %d failed' % (len(todo), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
