"""smoke.py HARNESS : import a harness with p2fuzz.fuzz / p2lib.run_set limited to 2 variants x 1 precision (a quick
check that its inputs run: prints the emucheck summary lines)."""
import sys, importlib
import p2lib, p2fuzz
_rs = p2lib.run_set


def run_set(image, log, func, variants, common=(), cases=10, fpcws=('0x027f',), dll=None, record=False):
    import subprocess
    for v in variants[:2]:
        cmd = ['sh', p2lib.COV, log, image, dll or p2lib.DLLS[image], func, '--cases', '1', '--fpcw', '0x027f']
        cmd += list(common) + list(v)
        out = subprocess.run(cmd, capture_output=True, text=True).stdout.strip().splitlines()
        print(func, [o[:400] for o in out if 'cases:' in o or 'DIFFERENT' in o or 'fault' in o or 'emucheck:' in o])
    return 0


p2lib.run_set = run_set
p2fuzz.run_set = run_set
name = sys.argv[1]
sys.argv = [name, 'E:/SH3/build/p2/cov/smoke.jsonl'] + sys.argv[2:]
importlib.import_module(name)
