r"""runcases.py NEW [--cases-file F] [--jobs J] [--out DIR] [--cov] [--triage N] [FILTER...]: the P6 evidence runs
(docs/dll-rebuild/P6.md) of the SH3Collisions part-A DIFF functions (ColisionableObject, DamageEffects, Explossive,
ObjectRemains, RestrictMovement, SinkingEffects, StaticObject, TerrainCollider) against NEW.

cases.txt (next to this file): one run per line, `FUNC [emucheck options]`; `#` comments.  Each run is made at the
x87 precision of MSVCRT (--fpcw 0x027f) and at D3D's 24-bit mode (0x007f) unless its options give --fpcw.  With
--cov every run records its executed block edges (re/experiments/kbool/sitecustomize.py) into OUT\cov.jsonl, for
p6cov.py.  --triage N: instead of cases.txt, one generic run of N cases per DIFF function.  FILTER: only runs whose
function (symbol or original address) or line contains one of the words.  Prints one line per run; exit 1 when a
run fails.
"""
import concurrent.futures as cf
import json
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
TUS = ['ColisionableObject', 'DamageEffects', 'Explossive', 'ObjectRemains', 'RestrictMovement', 'SinkingEffects',
       'StaticObject', 'TerrainCollider']
ORIG = None


def diff_funcs():
    out = []
    d = os.path.join(ROOT, 'progress', 'sh3collisions', 'silenthunter3', 'src', 'SH3Collisions')
    for t in TUS:
        for f in json.load(open(os.path.join(d, t + '.json')))['functions']:
            if f['status'] != 'MATCH':
                out.append((t, f['address'], f['symbol']))
    return out


def read_cases(path):
    runs = []
    for line in open(path):
        line = line.split('#', 1)[0].strip()
        if line:
            runs.append(shlex.split(line, posix=True))
    return runs


def one(new, argv, cov, outdir, idx):
    cmd = [sys.executable, os.path.join(ROOT, 'tools', 'emucheck.py'), argv[0], '--image', 'sh3collisions',
           '--new', new] + argv[1:]
    env = dict(os.environ)
    if cov:
        env['PYTHONPATH'] = os.path.join(ROOT, 'experiments', 'kbool') + os.pathsep + env.get('PYTHONPATH', '')
        env['BRANCHCOV_LOG'] = os.path.join(outdir, 'cov_%04d.jsonl' % idx)
        env['BRANCHCOV_ORIG'] = ORIG
        env['BRANCHCOV_NEW'] = new
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=7200, env=env)
    lines = p.stdout.splitlines()
    summ = [l.strip() for l in lines if ' cases: ' in l]
    diffs = [l.strip() for l in lines if 'DIFFERENT:' in l]
    tail = summ[-1] if summ else (p.stdout + p.stderr).strip()[-400:]
    return p.returncode, tail, diffs[:1]


def main(argv):
    global ORIG
    new = argv[0]
    cases_file, jobs, outdir, cov, triage, want = os.path.join(HERE, 'cases.txt'), 3, None, False, 0, []
    i = 1
    while i < len(argv):
        a = argv[i]
        if a == '--cases-file':
            cases_file = argv[i + 1]; i += 2
        elif a == '--jobs':
            jobs = int(argv[i + 1]); i += 2
        elif a == '--out':
            outdir = argv[i + 1]; i += 2
        elif a == '--cov':
            cov = True; i += 1
        elif a == '--triage':
            triage = int(argv[i + 1]); i += 2
        else:
            want.append(a); i += 1
    outdir = outdir or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(new))), 'p6runs')
    os.makedirs(outdir, exist_ok=True)
    if cov:
        import shutil
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import dll_recipes
        ORIG = os.path.join(outdir, 'SH3Collisions.orig.act')      # a copy: the original is read as data only
        shutil.copyfile(dll_recipes.RECIPES['sh3collisions']['original'], ORIG)
    if triage:
        runs = [[a, '--cases', str(triage), '--max-insns', '30000'] for _, a, _ in diff_funcs()]
    else:
        runs = read_cases(cases_file)
    names = {a: s for _, a, s in diff_funcs()}
    runs = [r for r in runs if not want or any(w in ' '.join(r) or w in names.get(r[0], '') for w in want)]
    jobs_list = []
    for r in runs:
        if '--fpcw' in r:
            jobs_list.append(r)
        else:
            jobs_list.append(r + ['--fpcw', '0x027f'])
            jobs_list.append(r + ['--fpcw', '0x007f'])
    bad = 0
    with cf.ThreadPoolExecutor(jobs) as ex:
        futs = {ex.submit(one, new, r, cov, outdir, k): r for k, r in enumerate(jobs_list)}
        for fu in cf.as_completed(futs):
            r = futs[fu]
            try:
                rc, line, d = fu.result()
            except Exception as e:  # noqa: BLE001
                rc, line, d = -1, repr(e), []
            bad += rc != 0
            print('%s %-40s rc=%d %s' % (r[0], names.get(r[0], '')[:40], rc, ' '.join(r[1:])), flush=True)
            print('    ' + line[:600], flush=True)
            for x in d:
                print('    ' + x[:900], flush=True)
    print('%d runs, %d failed' % (len(jobs_list), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
