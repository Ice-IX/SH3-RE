r"""SH3Sim.act from-source link: the positional .text residue per TU range (the original's TU starts,
layouts/sh3sim_src.py `_bounds()`), largest first, from one relink output directory.

Usage: python re/tools/sim18_tures.py <relink out dir> [--all]
       (make the directory with `python re/tools/sim13_src.py --run <dir>`)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
LAYOUT = os.path.join(RE, 'layouts', 'sh3sim_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'


def per_tu(out):
    """Positional .text residue of the relink in `out` per original TU range."""
    import pefile
    import relink
    lay = relink.load_layout(LAYOUT)
    a = pefile.PE(ORIGINAL, fast_load=True)
    text = [s for s in a.sections if s.Name.startswith(b'.text')][0]
    base = a.OPTIONAL_HEADER.ImageBase
    lo_va, hi_va = base + text.VirtualAddress, base + text.VirtualAddress + text.Misc_VirtualSize
    a.close()

    def off(va):
        return va - lo_va + text.PointerToRawData
    da = open(ORIGINAL, 'rb').read()
    db = open(os.path.join(out, 'SH3Sim.act'), 'rb').read()
    bounds = sorted(lay._bounds())
    rows = []
    for k, (v, t) in enumerate(bounds):
        end = bounds[k + 1][0] if k + 1 < len(bounds) else hi_va
        lo, hi = off(v), off(end)
        rows.append((sum(1 for i in range(lo, hi) if da[i] != db[i]), t, v, end - v))
    return rows


def main(argv):
    rows = per_tu(argv[0])
    print('total %d' % sum(r[0] for r in rows))
    for n, t, v, size in sorted(rows, reverse=True):
        if n or '--all' in argv:
            print('%-16s %08x %6x  %6d' % (t, v, size, n))


if __name__ == '__main__':
    main(sys.argv[1:])
