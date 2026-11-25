"""deqdbg.py CASES [KEY=VAL ...]: dequantize debugging: one l3_deq.py configuration (gr() keywords, default
the short-block granule of l3_layer.py) with many cases (generated bitstreams)."""
import sys

import p11lib as L

exec(open('l3_deq.py').read().split('V = []')[0])      # obj / gr / scf / args / FOLLOW / P11_INIT
kw = dict(bt=2, r1=18, r2=288, ts=(5, 15, 0), p23=900, bv=120, c1=1)
for a in sys.argv[2:]:
    k, v = a.split('=')
    kw[k] = eval(v)
V = [gr(**kw) + scf(S0) + args()]
L.run_set('sound', L.P2_OUT + '/log/x.log', '?III_dequantize_sample@mpstr@@QAEHQAY0BC@MPAHPAUgr_info_s@@HH@Z', V,
          common=obj() + FOLLOW + ['--max-insns', '3000000'] + L.names(), cases=int(sys.argv[1]), fpcws=('0x027f',))
