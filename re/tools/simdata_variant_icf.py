r"""SimData.dll: relink source variants and report residue, object sizes and ICF survivors.

  simdata_variant_icf.py VARIANTS.py [name ...]

VARIANTS.py defines TOGGLES = {name: [(file, old, new) or (file, function), ...]} (file
relative to the SimData source directory; `old` must occur exactly once; function(text) returns
the new text).  Every subset of the toggles (or of the
named ones) is applied to a copy-in-place of the sources, the DLL is relinked
(relink.py re/layouts/simdata.py), and the differing bytes, the per-object size differences
(simdata_objsize) and the fold groups with the wrong survivor object (simdata_icf) are printed.
The sources are restored after every run (also on errors).  docs/simdata.md.
"""
import itertools
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SimData'
LAYOUT = os.path.join(os.path.dirname(HERE), 'layouts', 'simdata.py')


def run(edits):
    """Apply the edits to the live SimData sources (in place), relink with the default layout
    output and report, then restore every edited file."""
    saved = {}
    try:
        for e in edits:
            f = e[0]
            p = os.path.join(SRC, f)
            if p not in saved:
                saved[p] = open(p, 'rb').read()
            s = open(p, 'rb').read().decode('latin1')
            if callable(e[1]):
                s = e[1](s)
            else:
                old, new = e[1], e[2]
                if s.count(old) != 1:
                    raise SystemExit('%s: %r occurs %d times' % (f, old[:40], s.count(old)))
                s = s.replace(old, new)
            for attempt in range(50):
                try:
                    open(p, 'wb').write(s.encode('latin1'))
                    break
                except PermissionError:
                    time.sleep(0.2)
        r = subprocess.run([sys.executable, os.path.join(HERE, 'relink.py'), LAYOUT], capture_output=True, text=True)
        first = (r.stdout.splitlines() or ['?'])[0]
        if 'differing' not in first:
            return 'link failed: ' + (r.stdout + r.stderr)[-300:], '', ''
        sz = subprocess.run([sys.executable, os.path.join(HERE, 'simdata_objsize.py')], capture_output=True, text=True).stdout
        sizes = ' '.join(l.split()[0][:6] + l.split()[-1] for l in sz.splitlines() if l.split()[-1] != '+0')
        icf = subprocess.run([sys.executable, os.path.join(HERE, 'simdata_icf.py'), '--refresh'], capture_output=True, text=True).stdout
        bad = [l.split()[2] + ':' + l.split()[5][:30] for l in icf.splitlines() if l.startswith('BAD')]
        return first, sizes, ' '.join(bad)
    finally:
        for p, data in saved.items():
            for attempt in range(50):        # a scanner may hold the file for a moment
                try:
                    open(p, 'wb').write(data)
                    break
                except PermissionError:
                    time.sleep(0.2)
            else:
                raise SystemExit('could not restore ' + p)


def main(argv):
    ns = {}
    exec(open(argv[0]).read(), ns)
    toggles = ns['TOGGLES']
    names = argv[1:] or list(toggles)
    for k in range(len(names) + 1):
        for combo in itertools.combinations(names, k):
            edits = [e for n in combo for e in toggles[n]]
            first, sizes, bad = run(edits)
            print('%-40s %s\n    sizes: %s\n    ICF: %s' % ('+'.join(combo) or '(base)', first, sizes, bad or 'ok'))
            sys.stdout.flush()


if __name__ == '__main__':
    main(sys.argv[1:])
