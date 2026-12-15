"""smoke.py HARNESS N: run only the first N variants of a harness's run_set calls (timing / setup check).
The harness module is executed with p11lib.run_set wrapped to cut each variant list."""
import runpy
import sys

import p11lib as L

n = int(sys.argv[2])
_rs = L.run_set


def run_set(image, log, func, variants, *a, **k):
    return _rs(image, log, func, variants[:n], *a, **k)


L.run_set = run_set
mod = sys.argv[1]
sys.argv = [mod, 'smoke'] + sys.argv[3:]        # run_set passes sys.argv[2:] on to emucheck
runpy.run_path(mod, run_name='__main__')
