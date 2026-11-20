r"""SH3Sim.act from-source link: base relocations per TU range (the original's TU starts, layouts/sh3sim_src.py
`_bounds()`) and per section, ours against the original's, largest excess first.  The .reloc section of the
from-source link must not grow past the original's (test_structure); this shows where ours has more.

Usage: python re/tools/sim19_relocs.py <relink out dir> [--fn TU]   (--fn: per function of one TU, from the map)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
LAYOUT = os.path.join(RE, 'layouts', 'sh3sim_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'


def relocs(path):
    """(VAs of the HIGHLOW base relocations, [(section start, end, name)]) of an image."""
    import pefile
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_BASERELOC']])
    base = pe.OPTIONAL_HEADER.ImageBase
    out = []
    for blk in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []):
        for e in blk.entries:
            if e.type == 3:
                out.append(base + e.rva)
    secs = [(base + s.VirtualAddress, base + s.VirtualAddress + s.Misc_VirtualSize, s.Name.rstrip(b'\0').decode())
            for s in pe.sections]
    pe.close()
    return out, secs


def main(argv):
    import relink
    out = argv[0]
    lay = relink.load_layout(LAYOUT)
    a, secs = relocs(ORIGINAL)
    b, _ = relocs(os.path.join(out, 'SH3Sim.act'))
    print('total: ours %d, original %d (%+d)' % (len(b), len(a), len(b) - len(a)))
    for lo, hi, name in secs:
        na = sum(lo <= x < hi for x in a)
        nb = sum(lo <= x < hi for x in b)
        if na or nb:
            print('  %-8s ours %5d original %5d (%+d)' % (name, nb, na, nb - na))
    bounds = sorted(lay._bounds())
    text_hi = [hi for lo, hi, n in secs if n == '.text'][0]
    rows = []
    for k, (v, t) in enumerate(bounds):
        end = bounds[k + 1][0] if k + 1 < len(bounds) else text_hi
        na = sum(v <= x < end for x in a)
        nb = sum(v <= x < end for x in b)
        rows.append((nb - na, t, nb, na))
    for d, t, nb, na in sorted(rows, reverse=True):
        if d:
            print('  %-16s ours %5d original %5d (%+d)' % (t, nb, na, d))


if __name__ == '__main__':
    main(sys.argv[1:])
