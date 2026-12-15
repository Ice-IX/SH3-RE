"""triage.py NEW [--cases N] [--jobs J] [--only ADDR,...]: a first emucheck pass (generic inputs, fpx, reads)
over every P8 DIFF function (difflist.py) against our build NEW; one line per function with the summary and the
first difference.  Not evidence: it sorts the functions into "equal on generic inputs" and "needs reading /
hand-made inputs".  (P8, docs/dll-rebuild/P8.md)"""
import concurrent.futures as cf
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import difflist  # noqa: E402


def one(new, va, cases, extra):
    cmd = [sys.executable, os.path.join(HERE, 'ec.py'), va, '--new', new, '--cases', str(cases), '--fpx',
           '--show', '1'] + extra
    env = dict(os.environ, EMUCHECK_NULL_FAULT='1')
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=900, env=env)
        out = p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        return 'TIMEOUT (900 s)', ''
    line = next((l.strip() for l in reversed(out.splitlines()) if ' cases: ' in l), out.strip()[-300:])
    first = next((l.strip() for l in out.splitlines() if 'DIFFERENT:' in l), '')
    return line, first


def main(argv):
    new = argv[0]
    cases = int(argv[argv.index('--cases') + 1]) if '--cases' in argv else 20
    jobs = int(argv[argv.index('--jobs') + 1]) if '--jobs' in argv else 3
    only = set(argv[argv.index('--only') + 1].split(',')) if '--only' in argv else None
    todo = [(tu, f) for tu, f in difflist.p8_functions() if not only or f['address'] in only]
    with cf.ThreadPoolExecutor(jobs) as ex:
        futs = [(tu, f, ex.submit(one, new, f['address'], cases, [])) for tu, f in todo]
        for tu, f, fu in futs:
            line, first = fu.result()
            ok = '-> PASS' in line
            print('%s %-10s %s %s' % ('PASS' if ok else 'FAIL', tu, f['address'], f['symbol'][:70]))
            print('      ' + line[:260])
            if first:
                print('      ' + first[:500])
            sys.stdout.flush()


if __name__ == '__main__':
    main(sys.argv[1:])
