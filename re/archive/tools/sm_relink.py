"""StateMachineCtl.act / EffectManagers.act helper: summary of a relink (layout output) against the
original: Rich header entries, section table, import DLL order and per-DLL import differences
(names, hints, IAT position), function start shifts.

Usage: python sm_relink.py [--image NAME] [--out DIR]   (after relink.py layouts/<name>.py)
"""
import os
import sys

import pefile


def main(argv):
    name = 'StateMachineCtl'
    out = None
    if '--image' in argv:
        name = argv[argv.index('--image') + 1]
    if '--out' in argv:
        out = argv[argv.index('--out') + 1]
    orig = r'E:\SH3\vanilla\steam\%s.act' % name
    new = os.path.join(out or os.path.join(r'E:\SH3\build\relink', name.lower()), '%s.act' % name)
    a, b = pefile.PE(orig), pefile.PE(new)
    ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
    fmt = lambda v: ['%d/%d x%d' % (v[i] >> 16, v[i] & 0xffff, v[i + 1]) for i in range(0, len(v), 2)]
    print('rich orig', fmt(ra))
    print('rich new ', fmt(rb))
    for sa, sb in zip(a.sections, b.sections):
        print('%-8s va %05x/%05x vs %05x/%05x raw %05x/%05x' % (sa.Name.rstrip(b'\0').decode(), sa.VirtualAddress,
              sa.Misc_VirtualSize, sb.VirtualAddress, sb.Misc_VirtualSize, sa.SizeOfRawData, sb.SizeOfRawData))
    print('dlls orig', [d.dll.decode() for d in a.DIRECTORY_ENTRY_IMPORT])
    print('dlls new ', [d.dll.decode() for d in b.DIRECTORY_ENTRY_IMPORT])
    ib = {d.dll.decode(): d for d in b.DIRECTORY_ENTRY_IMPORT}
    for da in a.DIRECTORY_ENTRY_IMPORT:
        db = ib.get(da.dll.decode())
        if not db:
            print('missing dll', da.dll)
            continue
        na = [(i.name, i.hint) for i in da.imports]
        nb = [(i.name, i.hint) for i in db.imports]
        if na != nb:
            sa, sb = set(na), set(nb)
            print(da.dll.decode(), 'order/content differs; missing', sorted(x[0].decode() for x in sa - sb)[:10],
                  'extra', sorted(x[0].decode() for x in sb - sa)[:10])
        ia = [i.address for i in da.imports][:1]
        ib_ = [i.address for i in db.imports][:1]
        if ia != ib_:
            print('  IAT start %x vs %x' % (ia[0] if ia else 0, ib_[0] if ib_ else 0))


if __name__ == '__main__':
    main(sys.argv[1:])
