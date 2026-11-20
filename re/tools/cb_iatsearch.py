"""Find where the phantom imports (and null thunks) sit in the load sequence: take the module
sequence of a trial link (/VERBOSE log, second search when a .def makes link search twice),
assign the original's hint/name (= load) order to the real imports, and try moving the phantom
block (module PHANTOM_DLL) to every position; print the positions whose qsort (linkorder model)
gives the original IAT.

Usage: cb_iatsearch.py <verbose.log> <original image> <phantom dll>
"""
import os
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iatfit  # noqa: E402
from linkorder import sort_idata  # noqa: E402


def main(argv):
    log, image, pdll = argv[:3]
    text = open(log, encoding='latin1').read()
    k = text.rfind('Starting pass 1\n', 0, text.find('Finished pass 1'))
    seq = iatfit.load_sequence(text[k:] if k > 0 else text)
    pe = pefile.PE(image)
    iat = {d.dll.decode(): [i.name.decode() for i in d.imports] for d in pe.DIRECTORY_ENTRY_IMPORT}
    hn = iatfit.hint_name_order(image)
    loadorder = {}
    for d, n in hn:
        loadorder.setdefault(d, []).append(n)
    base = [(m, null) for m, null in seq if m != pdll or null]
    nph = sum(1 for m, null in seq if m == pdll and not null)
    hits = []
    for pos in range(len(base) + 1):
        cand = base[:pos] + [(pdll, False)] * nph + base[pos:]
        cur, contribs = {}, []
        for m, null in cand:
            if null:
                contribs.append((m, None))
            elif m == pdll:
                contribs.append((m, 'P'))
            else:
                j = cur.get(m, 0)
                cur[m] = j + 1
                contribs.append((m, loadorder[m][j]))
        got = sort_idata(contribs)[0]
        bad = sum(1 for m in iat for a, b in zip(iat[m], got.get(m, [])) if a != b)
        if bad == 0:
            hits.append(pos)
        if pos % 20 == 0 or bad == 0:
            print(pos, bad, cand[pos - 1] if pos else None)
    print('hits', hits)


if __name__ == '__main__':
    main(sys.argv[1:])
