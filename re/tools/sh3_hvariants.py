"""Like sh3_variants.py, but the replaced text may live in any file (e.g. a header).

Usage: sh3_hvariants.py <TU.cpp> <symbol-substring> <addr> <variants.py>
variants.py defines FILE (path of the file to edit; default: the TU), OLD and VARIANTS.
The file is restored afterwards.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    cpp, sym, addr, vfile = argv
    ns = {}
    exec(open(vfile).read(), ns)
    path = ns.get('FILE', cpp)
    orig = open(path, encoding='latin1').read()
    assert orig.count(ns['OLD']) == 1, 'OLD must occur exactly once'
    try:
        for name, text in ns['VARIANTS'].items():
            with open(path, 'w', encoding='latin1', newline='') as f:
                f.write(orig.replace(ns['OLD'], text))
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_symdiff.py'), cpp, sym, addr],
                               capture_output=True, text=True)
            out = r.stdout
            first = out.splitlines()[0] if out else (r.stderr.strip().splitlines() or ['?'])[-1]
            print('%-20s %4d  %s' % (name, out.count('!='), first[:100]))
    finally:
        with open(path, 'w', encoding='latin1', newline='') as f:
            f.write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
