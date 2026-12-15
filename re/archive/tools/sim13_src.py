r"""SH3Sim.act from-source link (layouts/sh3sim_src.py): diagnostics of one relink output directory.

Prints each TU's start offset against the original (after the measurement fillers: 0 = in place,
negative = the TU is longer than its range), the filler sizes, the section table, the Rich
records, the import directory and the byte residue per region.

Usage: python re/tools/sim13_src.py <relink out dir>      (from layouts/sh3sim_src.py)
       python re/tools/sim13_src.py --run [OUT]            relink first (default build\sim13_src)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
LAYOUT = os.path.join(RE, 'layouts', 'sh3sim_src.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'


def regions(pe):
    """[(name, file offset lo, hi)] per section."""
    return [(s.Name.rstrip(b'\0').decode(), s.PointerToRawData, s.PointerToRawData + s.SizeOfRawData)
            for s in pe.sections]


def report(out, lay=None):
    """Print the diagnostics of the module docstring for the relink output directory `out`."""
    import pefile
    import relink
    lay = lay or relink.load_layout(LAYOUT)
    rebuilt = os.path.join(out, 'SH3Sim.act')
    pads = {}
    pj = os.path.join(out, 'sim13_pads.json')
    if os.path.exists(pj):
        pads = json.load(open(pj))
    d = lay.tu_deltas(os.path.join(out, 'SH3Sim.map'), pads)
    print('TU start offsets (original - linked) / filler:')
    print(' '.join('%s %+d/%d' % (t, d.get(t, 0), pads.get(t, 0)) for v, t in lay._bounds()))
    a, b = pefile.PE(ORIGINAL), pefile.PE(rebuilt)
    print('sections (name va vsize raw):')
    for sa, sb in zip(a.sections, b.sections):
        print('  %-8s %08x %6x %6x | %08x %6x %6x' % (sa.Name.rstrip(b'\0').decode(), sa.VirtualAddress,
              sa.Misc_VirtualSize, sa.SizeOfRawData, sb.VirtualAddress, sb.Misc_VirtualSize, sb.SizeOfRawData))
    ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
    ra, rb = sorted(zip(ra[0::2], ra[1::2])), sorted(zip(rb[0::2], rb[1::2]))
    print('Rich identical:', ra == rb, '' if ra == rb else '\n  orig %s\n  new  %s' % (ra, rb))
    ia = [(d.dll, sorted((i.name, i.hint) for i in d.imports)) for d in a.DIRECTORY_ENTRY_IMPORT]
    ib = [(d.dll, sorted((i.name, i.hint) for i in d.imports)) for d in b.DIRECTORY_ENTRY_IMPORT]
    print('imports identical (DLL order, names, hints):', ia == ib)
    da, db = open(ORIGINAL, 'rb').read(), open(rebuilt, 'rb').read()
    n = min(len(da), len(db))
    print('size %d / %d' % (len(da), len(db)))
    for name, lo, hi in regions(a):
        diff = sum(1 for i in range(lo, min(hi, n)) if da[i] != db[i]) + max(0, hi - n)
        print('  %-8s %7d differing bytes of %d' % (name, diff, hi - lo))
    a.close()
    b.close()


def main(argv):
    if argv and argv[0] == '--run':
        import io
        import relink
        out = argv[1] if len(argv) > 1 else r'E:\SH3\build\sim13_src'
        buf, old = io.StringIO(), sys.stdout
        sys.stdout = buf
        try:
            rc = relink.main([LAYOUT, '--out', out])
        finally:
            sys.stdout = old
        log = buf.getvalue()
        print([l for l in log.splitlines() if 'differing bytes' in l or 'error' in l][:5])
        if rc not in (0, 2):
            print(log[-2000:])
            return rc
        report(out)
        return 0
    report(argv[0])
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
