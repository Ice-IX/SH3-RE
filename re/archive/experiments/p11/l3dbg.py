"""l3dbg.py IDX...: run l3_layer.py's do_layer3 variants IDX (indices into its list) one by one, 1 case each
(debugging aid)."""
import runpy
import sys

import p11lib as L

idx = [int(x) for x in sys.argv[1:]]
_rs = L.run_set
calls = [0]


def run_set(image, log, func, variants, *a, **k):
    calls[0] += 1
    if calls[0] > 1:
        return 0
    k['cases'] = 1
    import os
    k['fpcws'] = (os.environ.get('FPCW', '0x027f'),)
    return _rs(image, log, func, [variants[i] for i in idx], *a, **k)


L.run_set = run_set
sys.argv = ['l3_layer.py', 'dbg']
runpy.run_path('l3_layer.py', run_name='__main__')
