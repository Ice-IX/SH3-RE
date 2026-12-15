r"""SimData.dll relink: functions one object has and the other has not (docs/simdata.md).

  simdata_extra.py [TU ...]

For each object: the code our link places in it that is not an original function of that
object's range ("extra", with its size), and the original functions of the range (sh3match
bindings) that our link places elsewhere or not at all ("missing", with the original size).
Names at one address (ICF groups) are taken together: an address counts as accounted for
when any of its names is the binding of an original function of the same object.  The sum of
the sizes explains the size column of simdata_objsize.py.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import simdata_objsize as O  # noqa: E402
import simdata_relink as R  # noqa: E402


def main(argv):
    tus = set(argv)
    ann = R.annotations()
    syms = R.map_symbols()
    names_at = {}
    obj_at = {}
    for va, name, obj in syms:
        names_at.setdefault(va, set()).add(name)
        obj_at.setdefault(va, set()).add(obj[:-4] if obj.endswith('.obj') else obj)
    addrs = sorted(names_at)
    size_of = {a: (addrs[i + 1] - a if i + 1 < len(addrs) else 0) for i, a in enumerate(addrs)}
    where = {}
    for va, name, obj in syms:
        where.setdefault(name, va)
    orig_addrs = sorted(ann)
    osize = {a: (orig_addrs[i + 1] - a if i + 1 < len(orig_addrs) else 0) for i, a in enumerate(orig_addrs)}
    for tu, lo, hi in O.ORIG:
        if tus and tu not in tus:
            continue
        # DIFF bindings are not reliable (sh3match binds them to some name of similar size):
        # those original functions are paired with an unaccounted function of ours by size
        orig = {ann[a][0]: a for a in ann if lo <= a < hi and ann[a][0] and ann[a][1] == 'MATCH'}
        diffs = sorted(a for a in ann if lo <= a < hi and ann[a][1] != 'MATCH')
        ours = [a for a in addrs if tu in obj_at[a]]
        # an ICF address shared by several objects belongs to the object whose code surrounds it
        mine = []
        for a in ours:
            i = addrs.index(a)
            nb = [obj_at[addrs[j]] for j in (i - 1, i + 1) if 0 <= j < len(addrs)]
            if len(obj_at[a]) == 1 or any(n == {tu} for n in nb):
                mine.append(a)
        extra = [(a, size_of[a], sorted(names_at[a])) for a in mine if not names_at[a] & set(orig)]
        print('== %s' % tu)
        for d in diffs:
            best = min(extra, key=lambda e: abs(e[1] - osize[d]), default=None)
            if best and abs(best[1] - osize[d]) <= 0x20:
                extra.remove(best)
                print('  ~ %08x %5x DIFF ~ ours %08x %5x %s' % (d, osize[d], best[0], best[1], best[2][0][:60]))
            else:
                print('  ? %08x %5x DIFF, no counterpart' % (d, osize[d]))
        placed = {n for a in mine for n in names_at[a]}
        missing = [(orig[n], osize[orig[n]], n) for n in orig if n not in placed]
        for a, s, ns in extra:
            print('  + %08x %5x %s' % (a, s, ' = '.join(n[:70] for n in ns[:3])))
        for a, s, n in sorted(missing):
            print('  - %08x %5x %s (ours: %s)' % (a, s, n[:70], '%08x' % where[n] if n in where else '-'))
        print('   extra %d bytes, missing %d bytes' % (sum(e[1] for e in extra), sum(m[1] for m in missing)))


if __name__ == '__main__':
    main(sys.argv[1:])
