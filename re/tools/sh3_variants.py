"""Try source variants of one function and report how close each compiles.

Usage: sh3_variants.py <TU.cpp> <symbol-substring> <addr> <variants.py>
variants.py defines OLD (a string found exactly once in the TU) and VARIANTS
(dict name -> replacement text).  The TU is restored afterwards.
Prints, per variant, MATCH or the number of differing instruction lines.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    cpp, sym, addr, vfile = argv
    ns = {}
    exec(open(vfile).read(), ns)
    # newline='' on both read and write: keep the TU's own line endings (LF or CRLF) byte for byte.
    orig = open(cpp, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in orig else '\n'
    assert orig.count(ns['OLD'].replace('\r\n', '\n').replace('\n', nl)) == 1, 'OLD must occur exactly once'
    try:
        for name, text in ns['VARIANTS'].items():
            text = text.replace('\r\n', '\n').replace('\n', nl)
            with open(cpp, 'w', encoding='latin1', newline='') as f:
                f.write(orig.replace(ns['OLD'].replace('\r\n', '\n').replace('\n', nl), text))
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_symdiff.py'), cpp, sym, addr],
                               capture_output=True, text=True)
            out = r.stdout
            first = out.splitlines()[0] if out else (r.stderr.strip().splitlines() or ['?'])[-1]
            print('%-20s %4d  %s' % (name, out.count('!='), first[:100]))
    finally:
        with open(cpp, 'w', encoding='latin1', newline='') as f:
            f.write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
