r"""one9.py FUNC LABEL-SUBSTRING [--fpcw 0x27f] [--cases N] [--show N]: run the cases9 runs of FUNC whose label
contains the substring and print emucheck's full output (the differing cases' details).  (P9b debugging aid.)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9  # noqa: E402
from c9lib import CASES  # noqa: E402
import cases9_defs  # noqa: E402,F401


def main(argv):
    f, sub = argv[0], argv[1]
    fpcw = int(argv[argv.index('--fpcw') + 1], 0) if '--fpcw' in argv else 0x027f
    n = int(argv[argv.index('--cases') + 1]) if '--cases' in argv else 16
    show = int(argv[argv.index('--show') + 1]) if '--show' in argv else 2
    for label, kw in CASES[f]():
        if sub not in label:
            continue
        kk = dict(kw)
        kk['names'] = h9.all_names(f, kk.get('names', ()))
        print('==', label)
        r = h9.run(f, cases=kk.pop('cases', n), fpcw=fpcw, quiet=False, show=show, **kk)
        for ex in r['examples']:
            print(ex)


if __name__ == '__main__':
    main(sys.argv[1:])
