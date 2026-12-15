"""Try source variants of one function (SIMDATA-B helper).

  simdata_try.py <tu.cpp> <symbol-substring> <addr> <variants.py>

variants.py defines VARIANTS = [(label, [(old, new), ...]), ...].  Each variant is applied to
a copy of the TU (written next to the original as _try_<name>.cpp so includes resolve),
compiled with the project flags, and the named function compared with the image at addr.
Prints the non-reloc byte-diff count per variant.  The real TU is never modified.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def diffcount(obj, sym, addr):
    out = subprocess.run([sys.executable, os.path.join(HERE, 'simdata_a_raw.py'), 'cmp', obj, sym, addr, '-d'],
                         capture_output=True, text=True).stdout
    m = re.search(r'(\d+) non-reloc byte diffs', out)
    first = out.splitlines()[0] if out else '?'
    return (int(m.group(1)) if m else None), first, out


def main(argv):
    tu, sym, addr, vf = argv[:4]
    show = '-v' in argv
    ns = {}
    exec(open(vf).read(), ns)
    src = open(tu).read()
    d = os.path.dirname(os.path.abspath(tu))
    tmp = os.path.join(d, '_try_' + os.path.basename(tu))
    obj = os.path.join(os.environ.get('TEMP', d), '_try_simdata.obj')
    try:
        for label, reps in ns['VARIANTS']:
            s = src
            ok = True
            for old, new in reps:
                if old not in s:
                    print('%-30s  (pattern not found: %r)' % (label, old[:40]))
                    ok = False
                    break
                s = s.replace(old, new)
            if not ok:
                continue
            open(tmp, 'w').write(s)
            r = subprocess.run([sys.executable, os.path.join(HERE, 'simdata_a_raw.py'), 'build', tmp, obj],
                               capture_output=True, text=True)
            if not os.path.exists(obj) or r.returncode:
                print('%-30s  build failed: %s' % (label, (r.stdout + r.stderr)[-400:]))
                continue
            n, first, out = diffcount(obj, sym, addr)
            print('%-30s  %s' % (label, first))
            if show:
                print(out)
            os.remove(obj)
    finally:
        if os.path.exists(tmp):
            os.remove(tmp)


if __name__ == '__main__':
    main(sys.argv[1:])
