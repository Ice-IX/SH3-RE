r"""FileManager.dll relink: per-object code order, ours vs the original (docs/filemanager.md).

  fm_order.py [TU ...]

For each object of the relinked map (fm_relink.MAP: build\relink\filemanager\FileManager.map
or $FM_MAP; only the TUs named, case-insensitive, when given) prints its
code symbols in our link order with: our address, the original address bound by the
sh3match annotation (re/progress/filemanager), the size delta to the next symbol in both
images, and a mark: '=' same address, '~' same distance from the previous symbol,
'!' displaced.  Symbols the original has but our object lacks are listed after it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm_relink  # noqa: E402


def main(argv):
    ann = fm_relink.annotations()
    by_sym = {}
    for addr, (sym, st, size, tu) in ann.items():
        if sym:
            by_sym.setdefault(sym, (addr, st, tu))
    syms = fm_relink.map_symbols()
    objs = {}
    for va, name, obj in syms:
        objs.setdefault(obj.split(':')[-1], []).append((va, name))
    objs = sorted(objs.items(), key=lambda kv: min(kv[1]))
    want = {a.lower() for a in argv}
    for o, lst in objs:
        base = o[:-4] if o.endswith('.obj') else o
        if want and base.lower() not in want:
            continue
        if not o.endswith('.obj') or base not in fm_relink.TUS:
            continue
        print('== %s' % o)
        prev = None
        seen = set()
        for va, name in lst:
            orig = by_sym.get(name)
            oa = orig[0] if orig else None
            mark = ' '
            if oa is not None:
                seen.add(name)
                if oa == va:
                    mark = '='
                elif prev and prev[1] is not None and va - prev[0] == oa - prev[1]:
                    mark = '~'
                else:
                    mark = '!'
            print('  %08x %s %-10s %-6s %s' % (va, mark, '%08x' % oa if oa else '-',
                                             orig[1] if orig else '', name[:70]))
            prev = (va, oa)
        missing = [(a, s) for s, (a, st, tu) in by_sym.items() if tu == base and s not in seen]
        for a, s in sorted(missing):
            print('  missing   %08x %s' % (a, s[:70]))


if __name__ == '__main__':
    main(sys.argv[1:])
