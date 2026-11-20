"""Try source variants made of several replacements each (worker J).

Usage: sh3_multivariants.py <TU.cpp> <symbol-substring> <addr> <variants.py>
variants.py defines VARIANTS = {name: [(old, new), ...]} (each old must occur exactly
once in the TU at the time it is applied; replacements are applied in order).
Prints, per variant, the sh3_symdiff summary line (byte diffs / reloc errors).
The TU is restored afterwards.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    cpp, sym, addr, vfile = argv
    ns = {}
    exec(open(vfile, encoding='latin1').read(), ns)
    orig = open(cpp, encoding='latin1', newline='').read()
    try:
        for name, reps in ns['VARIANTS'].items():
            text = orig
            ok = True
            for old, new in reps:
                if '\r\n' in orig:      # match the file's line endings
                    old = old.replace('\r\n', '\n').replace('\n', '\r\n')
                    new = new.replace('\r\n', '\n').replace('\n', '\r\n')
                if text.count(old) != 1:
                    print('%-24s OLD occurs %d times: %r' % (name, text.count(old), old[:60]))
                    ok = False
                    break
                text = text.replace(old, new)
            if not ok:
                continue
            with open(cpp, 'w', encoding='latin1', newline='') as f:
                f.write(text)
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_symdiff.py'), cpp, sym, addr],
                               capture_output=True, text=True)
            first = (r.stdout.splitlines() or [r.stderr.strip()[-200:]])[0]
            r2 = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_regdiff.py'), cpp, sym, addr, '--regs'],
                                capture_output=True, text=True)
            second = (r2.stdout.splitlines() or [''])[0].split(': ', 1)[-1]
            print('%-24s %s | regs: %s' % (name, first.split(' ', 3)[-1], second))
    finally:
        with open(cpp, 'w', encoding='latin1', newline='') as f:
            f.write(orig)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
