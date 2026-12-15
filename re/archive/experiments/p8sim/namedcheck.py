"""namedcheck.py MAP: for every annotation of the P10 TUs, the functions of the same object (our link map) that
ltcgmatch's defined_after() takes for "defined below the annotation" (its name-based binding phase).  More
than one such name at an annotation lets the byte similarity pick among them, and a base-class call in the
first lines of a member makes the base a candidate (P10's SerializeState rotation)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import ltcgmatch as L  # noqa: E402
import sh3match  # noqa: E402

SRC = os.path.join(HERE, '..', '..', '..', 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Sim')
TUS = ['Sim', 'Airplane', 'CostalDefense', 'Hydro', 'Ship', 'Submarine', 'SimUnit', 'Extensible', 'Funnel',
       'Sensor', 'SimLabel']        # (P8's copy of p10sim/namedcheck.py: the P8 TUs)


def main(argv):
    objs = {}
    for line in open(argv[0], encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and p[-1].endswith('.obj') and ':' in p[0]:
            objs.setdefault(p[-1][:-4], set()).add(p[1])
    for tu in TUS:
        cpp = os.path.normpath(os.path.join(SRC, tu + '.cpp'))
        src = open(cpp, encoding='latin1').read().splitlines()
        names = sorted(objs.get(tu, ()))
        for kind, addr, line in sh3match.annotations(cpp):
            hit = [n for n in names if L.defined_after(src, line, [n])]
            if len(hit) > 1:
                print('%s %08x line %d: %s' % (tu, addr, line, ' '.join(h[:50] for h in hit)))


if __name__ == '__main__':
    main(sys.argv[1:])
