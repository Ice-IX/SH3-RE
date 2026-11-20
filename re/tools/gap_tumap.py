"""Where a from-source link loses or gains .text against the original (EnvSim / SH3Collisions gap
work): links the layout into a scratch directory, reads link's .map, and prints for every
annotated function (sh3match progress reports) its original address, its from-source address
and the running offset (src - orig).  A step in the offset between two consecutive rows is the
size difference of the code in between.

    python re/tools/gap_tumap.py IMAGE_KEY LAYOUT.py [--all] [--objs]

IMAGE_KEY: envsim / sh3collisions (sh3match.IMAGES); LAYOUT: e.g. envsim_src.py.  Without --all
only the rows where the offset changes are printed; --objs prints one row per object (its first
.text address in the link, the lowest original address of its annotated functions, the offset).
"""
import glob
import io
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))


def main(argv):
    show_all = '--all' in argv
    objs = '--objs' in argv
    argv = [a for a in argv if a not in ('--all', '--objs')]
    key, layout = argv[0], argv[1]
    import relink
    import relinktmp
    out = relinktmp.mkdtemp('gap_tumap_')
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        relink.main([os.path.join(RE, 'layouts', layout), '--out', out])
    finally:
        sys.stdout = old
    maps = glob.glob(os.path.join(out, '*.map'))
    if not maps:
        print(buf.getvalue()[-2000:])
        shutil.rmtree(out, ignore_errors=True)
        return 1
    addr = {}
    objof = {}
    objstart = {}
    owners = {}
    for line in open(maps[0], errors='replace'):
        m = re.match(r'\s*([0-9a-f]{4}):[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)', line)
        if m:
            addr.setdefault(m.group(2), int(m.group(3), 16))
            objof.setdefault(m.group(2), m.group(4))
            if m.group(1) == '0001':
                owners.setdefault(int(m.group(3), 16), set()).add(m.group(4))
    for a, objset in owners.items():
        if len(objset) == 1:      # (an address shared by several objects is an ICF-folded copy)
            o = next(iter(objset))
            objstart[o] = min(objstart.get(o, a), a)
    shutil.rmtree(out, ignore_errors=True)
    rows = []
    for p in glob.glob(os.path.join(RE, 'progress', key, '**', '*.json'), recursive=True):
        try:
            r = json.load(open(p))
        except Exception:
            continue
        for f in r.get('functions', []):
            s = f.get('symbol')
            if s in addr:
                rows.append((int(f['address'], 16), addr[s], s, objof.get(s, '?'), f.get('status')))
    rows.sort()
    if objs:
        # per object: its first .text address in the from-source link, and the lowest original
        # address among its annotated functions
        first = {}
        for o, a, sym, obj, st in rows:
            first[obj] = min(first.get(obj, o), o)
        for obj, a in sorted(objstart.items(), key=lambda x: x[1]):
            o = first.get(obj)
            print('%08x %s %s' % (a, ('%08x %+6d' % (o, a - o)) if o else '-' * 15, obj))
        return 0
    prev = None
    for o, a, s, obj, st in rows:
        d = a - o
        if show_all or d != prev:
            print('%08x %08x %+6d %s %-5s %s' % (o, a, d, obj[:24].ljust(24), (st or '')[:5], s[:70]))
        prev = d
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
