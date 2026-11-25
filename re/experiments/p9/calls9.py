r"""calls9.py FUNC LABEL-SUBSTRING CASE [--fpcw 0x27f]: like one9.py, but prints both sides' call lists, outcome
and final eip of one case (emucheck.emulate wrapped).  (P9b debugging aid.)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9  # noqa: E402
from c9lib import CASES  # noqa: E402
import cases9_defs  # noqa: E402,F401

E = h9.E
_ORIG_EMULATE = E.emulate
WANT = {}


def _emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
    out = _ORIG_EMULATE(side, fn_va, fn_end, regs, args, seed, case, opts)
    if case == WANT.get('case'):
        print('--- %s case %d: %s, eip-ish regs %s' % (side.label, case, out['outcome'],
                                                       {k: hex(v) for k, v in out['regs'].items()}))
        for c in out['calls']:
            print('   ', sorted(c['callee'])[:1], [hex(a) for a in c.get('args', [])][:6])
    return out


E.emulate = _emulate


def main(argv):
    f, sub, case = argv[0], argv[1], int(argv[2])
    WANT['case'] = case
    fpcw = int(argv[argv.index('--fpcw') + 1], 0) if '--fpcw' in argv else 0x027f
    for label, kw in CASES[f]():
        if sub not in label:
            continue
        kk = dict(kw)
        kk['names'] = h9.all_names(f, kk.get('names', ()))
        print('==', label)
        h9.run(f, cases=case + 1, fpcw=fpcw, quiet=True, **kk)
        break


if __name__ == '__main__':
    main(sys.argv[1:])
