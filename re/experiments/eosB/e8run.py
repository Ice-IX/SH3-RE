r"""e8run.py MODULE NEW [runcases options]: p8sim/runcases.py (P8's runner: ec.py, both precisions, --fpx with
PASS-SPILL, --cov LOG per run) with MODULE (an eosB cases module in this directory, e.g. e8cases) as its `cases`.
Fork E's added SH3Sim runs (EOS1_eosB.md audit 4)."""
import importlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
P8 = os.path.join(HERE, '..', 'p8sim')


def main(argv):
    mod, rest = argv[0], argv[1:]
    os.environ['P8_NEW'] = os.path.abspath(rest[0])
    sys.path.insert(0, HERE)
    m = importlib.import_module(mod)          # (imports p8sim's cases as its helper module first)
    sys.modules['cases'] = m
    sys.path.insert(0, P8)
    sys.modules.pop('runcases', None)
    import runcases
    runcases.cases = m
    return runcases.main(rest)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
