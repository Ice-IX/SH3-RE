"""firstfail.py HARNESS [N] : run a harness's variants (one precision, one case each) until N failures and print
each failing run's full command (cov.sh ...) for a by-hand re-run with --show / p2dbg.py."""
import sys, importlib, subprocess
import p2lib, p2fuzz
want = int(sys.argv[2]) if len(sys.argv) > 2 else 1
found = [0]


def run_set(image, log, func, variants, common=(), cases=10, fpcws=('0x027f',), dll=None, record=False):
    for v in variants:
        if found[0] >= want:
            return 0
        import os
        cmd = ['sh', p2lib.COV, log, image, dll or p2lib.DLLS[image], func, '--cases', '1', '--fpcw',
               os.environ.get('P2_FPCW', '0x027f')]       # P2_FPCW=0x007f: the 24-bit runs
        cmd += list(common) + list(v)
        out = subprocess.run(cmd, capture_output=True, text=True).stdout.strip().splitlines()
        if not any('PASS' in o for o in out if ' cases: ' in o):
            found[0] += 1
            print(' '.join("'%s'" % c for c in cmd))
            print('\n'.join(o[:500] for o in out if 'DIFFERENT' in o))
    return 0


p2lib.run_set = run_set
p2fuzz.run_set = run_set
name = sys.argv[1]
sys.argv = [name, 'E:/SH3/build/p2/cov/firstfail.jsonl']
importlib.import_module(name)
