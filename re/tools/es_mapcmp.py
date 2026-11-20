"""Compare a blob relink's map with the original image (es_actblob layouts).

Prints, in address order, the relinked map's sections and the CRT/thunk symbols together with
the original address of the same symbol (thunks from the original's `jmp [IAT]`, CRT publics
located by pattern), and the blob labels ($es_<va>) that moved.

Usage: python re/tools/es_mapcmp.py <layout.py> <relink outdir> [--all]
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from relink import load_layout  # noqa: E402

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f?\s*i?)\s*(\S+)', re.I)


def main(argv):
    lay = load_layout(argv[0])
    out = argv[1]
    show_all = '--all' in argv
    m = os.path.join(out, os.path.splitext(os.path.basename(lay.IMAGE))[0] + '.map')
    sh = lay.PIECES[0].shared
    model = getattr(sh, 'model', None)
    if model is None:
        from relink import Lib
        lib_paths = [p.build(None, out) for p in sh.libs]
        import es_actblob
        model = es_actblob.Model(sh.cfg, lib_paths)
    want = {}
    for va, s in model.crt.items():
        want.setdefault(s, va)
    for va, s in model.outside_thunk.items():
        want.setdefault(s, va)
    for va, s in model.imp_sym.items():
        want.setdefault(s, va)
    bad = 0
    for line in open(m, encoding='latin1'):
        x = MAPLINE.match(line)
        if not x:
            continue
        sym, va = x.group(3), int(x.group(4), 16)
        if sym.startswith('$es_'):
            o = int(sym[4:], 16)
            if o != va:
                bad += 1
                print('label %-40s orig %#x  new %#x  (%+d)' % (sym, o, va, va - o))
            continue
        o = want.get(sym)
        if o is None:
            if show_all:
                print('      %-40s new %#x  [%s]' % (sym[:60], va, x.group(6)))
            continue
        if o != va or show_all:
            bad += o != va
            print('%s %-50s orig %#x  new %#x  (%+d) [%s]' % ('*' if o != va else ' ', sym[:60], o, va, va - o,
                                                         x.group(6)))
    print('%d moved' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
