"""Try source variants that edit several files at once (TU + headers) (worker AV).

Usage: sh3_filesvariants.py <TU.cpp> <symbol-substring> <addr> <variants.py> [--show NAME]
variants.py defines VARIANTS = {name: [(path, old, new), ...]}; each old must occur exactly
once in its file at the time it is applied.  Prints, per variant, the sh3_symdiff summary line;
with --show NAME, prints the full sh3_symdiff output of that one variant.
All edited files are restored afterwards (byte-exact).
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    show = None
    if '--show' in argv:
        i = argv.index('--show')
        show = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    cpp, sym, addr, vfile = argv
    ns = {}
    exec(open(vfile, encoding='latin1').read(), ns)
    variants = ns['VARIANTS']
    if show:
        variants = {show: variants[show]}
    paths = sorted({p for reps in variants.values() for p, _, _ in reps})
    saved = {p: open(p, 'rb').read() for p in paths}
    try:
        for name, reps in variants.items():
            for p in paths:
                open(p, 'wb').write(saved[p])
            ok = True
            for p, old, new in reps:
                s = open(p, 'rb').read().decode('latin1')
                crlf = '\r\n' in s
                if crlf:
                    old = old.replace('\r\n', '\n').replace('\n', '\r\n')
                    new = new.replace('\r\n', '\n').replace('\n', '\r\n')
                if s.count(old) != 1:
                    print('%-20s  old text found %d times in %s' % (name, s.count(old), p))
                    ok = False
                    break
                open(p, 'wb').write(s.replace(old, new).encode('latin1'))
            if not ok:
                continue
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_symdiff.py'), cpp, sym, addr],
                               capture_output=True, text=True)
            out = r.stdout
            if show:
                print(out)
                print(r.stderr[-2000:])
                continue
            first = out.splitlines()[0] if out else (r.stderr.strip().splitlines() or ['?'])[-1]
            print('%-20s %4d  %s' % (name, out.count('!='), first[:100]))
    finally:
        for p in paths:
            open(p, 'wb').write(saved[p])


if __name__ == '__main__':
    main(sys.argv[1:])
