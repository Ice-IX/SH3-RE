r"""vft.py ORIG NEW MAP [ORIGVA ...] [--ours NAME ...]: dump vftables (dwords with names) of the original at
the given addresses and of ours by map name.  Read only; callcheck triage helper."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import check_dll  # noqa: E402

o, n = check_dll.PE(sys.argv[1]), check_dll.PE(sys.argv[2])
names = {}
for va, nm in check_dll.read_map(sys.argv[3]):
    names.setdefault(va, []).append(nm)
args = sys.argv[4:]
ours = args[args.index('--ours') + 1:] if '--ours' in args else []
origs = args[:args.index('--ours')] if '--ours' in args else args


def show(pe, va, nm):
    out = []
    for i in range(-1, 8):
        v = pe.u32(va + 4 * i)
        lab = pe.iat.get(v) or (nm(v) if nm else '')
        out.append('%+d:%08x%s' % (i, v or 0, (' ' + lab[:50]) if lab else ''))
    return '\n    '.join(out)


for a in origs:
    print('orig %s\n    %s' % (a, show(o, int(a, 16), None)))
for nmx in ours:
    vas = [v for v, l in names.items() if nmx in l]
    for va in vas:
        print('ours %s %08x\n    %s' % (nmx, va, show(n, va, lambda v: (names.get(v) or [''])[0])))
