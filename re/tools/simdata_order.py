"""SimData.dll: original vs relinked function order per object (docs/simdata.md, TU split study).

  simdata_order.py [TU ...]       for each original function (address order) of the TU(s): its
                                  annotation, the object our link took it from, its index in that
                                  object's emission order, and '|' where the original sequence is
                                  not the successor of the previous one in our order (run break)
  simdata_order.py runs [TU ...]  only the runs (consecutive original functions emitted
                                  consecutively by us): start, length, our index range

Reads the sh3match progress files and the relink map (SIMDATA_MAP as simdata_relink.py).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import simdata_relink as R  # noqa: E402


def objects():
    """{object: [(va, name)]} in emission (address) order, and {name: (object, index)}."""
    per = {}
    for va, name, obj in sorted(R.map_symbols()):
        per.setdefault(obj, []).append((va, name))
    where = {}
    for obj, lst in per.items():
        for i, (va, name) in enumerate(lst):
            where.setdefault(name, (obj, i, va))
    return per, where


def rows(tus):
    ann = R.annotations()
    per, where = objects()
    out = []
    for addr in sorted(ann):
        sym, st, size, tu = ann[addr]
        if tus and tu not in tus:
            continue
        w = where.get(sym) if sym else None
        out.append((addr, sym, st, tu, w))
    return out


def main(argv):
    runs = argv and argv[0] == 'runs'
    tus = set(argv[1:] if runs else argv)
    rs = rows(tus)
    prev = None
    run = None
    allruns = []
    for addr, sym, st, tu, w in rs:
        brk = not (prev and w and prev[0] == w[0] and w[1] == prev[1] + 1)
        if runs:
            if brk:
                if run:
                    allruns.append(run)
                run = [addr, 0, w]
            run[1] += 1
            run.append(w)
        else:
            print('%s %08x %-6s %-14s %-16s %5s %s' % ('|' if brk else ' ', addr, st[:5], tu,
                  w[0] if w else '-', w[1] if w else '-', (sym or '?')[:90]))
        prev = w
    if runs:
        if run:
            allruns.append(run)
        for r in allruns:
            w0, wl = r[2], r[-1]
            print('%08x n=%3d  %-18s %s..%s' % (r[0], r[1], w0[0] if w0 else '-', w0[1] if w0 else '-', wl[1] if wl else '-'))


if __name__ == '__main__':
    main(sys.argv[1:])
