"""Model of sh3.exe's IAT with discarded-COMDAT ("phantom") imports.

The load order of the 651 surviving imports is known exactly: it is the
original's hint/name (.idata$6) order (iatfit.hint_name_order).  link.exe sorts
the .idata$5 contributions -- survivors, null thunks, and the 61 imports the
original loaded but dropped with /OPT:REF -- with the CRT qsort keyed on the
DLL name, then removes the discarded ones (tests/test_comdat_imports.py).
Inserting the phantoms at the right places in the load sequence must
therefore reproduce the original IAT order of every DLL.

Fixed by evidence:
  * null thunks follow their DLL's name string in .idata$6 (pure import libraries);
  * MSVCR71's null thunk sits before sequence index MS_NULL (between ??1type_info
    and ?terminate, as every /VERBOSE log of the msvcrt sweep shows); `validate`
    reproduces the relink's IAT exactly.
  * phantom count = 712 - 651 = 61 (Rich Import0).

Usage:
  phantomfit.py validate <relinked exe>     model == relink IAT (no phantoms)
  phantomfit.py cost [phantoms.json]        IAT slot mismatches vs the original
  phantomfit.py greedy [steps]              best-improvement insertion (diagnostic)
phantoms.json: [[gap index, dll], ...] (gap g = before survivor-sequence index g).

Relinking analysis (docs/sh3exe-link.md "IAT"); also a library for fullarray_iat.py, the iat_*
search tools and tests/test_relink_sh3exe.py.  Reads E:\\SH3\\vanilla\\sh3.exe.vanilla (IMAGE).
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from iatfit import hint_name_order  # noqa: E402
from linkorder import crt_qsort, _mbscmp  # noqa: E402

IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'
# Load order of ordinal imports (they have no hint/name entry): the genuine Main.obj
# references WSACleanup (#116) before WSAStartup (#115); linking it reproduces the
# original WSOCK32 IAT
ORDINAL_ORDER = {'WSOCK32.dll': ['#116', '#115']}
MS_NULL = 369   # link.log: MSVCR71's null thunk follows ??1type_info, precedes ?terminate
# Phantoms confirmed from genuine library objects: (DLL, survivor it precedes, what)
KNOWN_PHANTOMS = [
    # atls.lib atlbase.obj references realloc from a COMDAT /OPT:REF discards; pulled in
    # the round-2 msvcrt sweep (link.log), absent from the original IAT too
    ('MSVCR71.dll', ('MSVCR71.dll', '__security_error_handler'), 'realloc (atls.lib atlbase.obj)'),
]
SWEEP = ['Kernel.dll', 'StateMachine.dll', 'VERSION.dll', 'WSOCK32.dll', 'Intro.dll', 'KERNEL32.dll', 'USER32.dll',
         'ADVAPI32.dll', 'SHELL32.dll', 'MessageNet.dll', 'MissionEngine.dll', 'SimData.dll', 'FileManager.dll',
         'movietex.act', 'Utils.dll', 'DrawLib.dll', 'MSVCR71.dll', 'MSVCP71.dll']   # one search round


def image_iat(path):
    """{dll: [import names (or #ordinal)] in IAT order} of an image."""
    import pefile
    pe = pefile.PE(path)
    out = {d.dll.decode(): ['#%d' % i.ordinal if i.import_by_ordinal else i.name.decode() for i in d.imports]
           for d in pe.DIRECTORY_ENTRY_IMPORT}
    pe.close()
    return out


def load_sequence(image=IMAGE):
    """[(dll, name or None)] survivors in load order with the null thunks of all DLLs
    but MSVCR71 (whose null is inserted at MS_NULL)."""
    import pefile
    order = hint_name_order(image)
    pe = pefile.PE(image)
    names = sorted((d.struct.Name, d.dll.decode()) for d in pe.DIRECTORY_ENTRY_IMPORT)
    pe.close()
    # place each DLL's null thunk after the last import loaded before its name string:
    # hint_name_order lists imports in .idata$6 order; recompute name positions
    pe = pefile.PE(image)
    rva = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for k, imp in enumerate(d.imports):
            v = pe.get_dword_at_rva(d.struct.OriginalFirstThunk + 4 * k)
            rva[(d.dll.decode(), '#%d' % imp.ordinal if imp.import_by_ordinal else imp.name.decode())] = v
    pe.close()
    name_rva = {d: r for r, d in names}
    seq = []
    pending = list(names)
    for dll, name in order:
        v = rva[(dll, name)]
        if v & 0x80000000:          # ordinal import: no hint/name entry; just before its DLL name
            v = name_rva[dll] - 0.5
        while pending and pending[0][0] < v:
            nd = pending.pop(0)[1]
            if nd != 'MSVCR71.dll':
                seq.append((nd, None))
        seq.append((dll, name))
    for _, nd in pending:
        if nd != 'MSVCR71.dll':
            seq.append((nd, None))
    for dll, names in ORDINAL_ORDER.items():     # ordinal imports in their evidenced order
        idx = [i for i, (d, n) in enumerate(seq) if d == dll and n in names]
        for i, n in zip(idx, names):
            seq[i] = (dll, n)
    return seq


SEQ = None


def sequence():
    """load_sequence() of sh3.exe, computed once per process."""
    global SEQ
    if SEQ is None:
        SEQ = load_sequence()
    return SEQ


def known_phantoms():
    """KNOWN_PHANTOMS as [(gap index, dll)]."""
    seq = sequence()
    return [(seq.index(before), dll) for dll, before, what in KNOWN_PHANTOMS]


def predict(phantoms, ms_null=MS_NULL, known=True):
    """IAT {dll: [names]} for the survivor sequence plus phantoms [(gap, dll)]
    (plus KNOWN_PHANTOMS unless known=False)."""
    seq = sequence()
    if known:
        phantoms = list(phantoms) + known_phantoms()
    ins = {}
    for g, d in phantoms:
        ins.setdefault(g, []).append((d, '<phantom>'))
    ins.setdefault(ms_null, []).append(('MSVCR71.dll', None))
    arr = []
    for i, x in enumerate(seq):
        arr += ins.get(i, [])
        arr.append(x)
    arr += ins.get(len(seq), [])
    idx = list(range(len(arr)))
    crt_qsort(idx, lambda p, q: _mbscmp(arr[p][0], arr[q][0]))
    out = {}
    for i in idx:
        d, n = arr[i]
        if n is not None and n != '<phantom>':
            out.setdefault(d, []).append(n)
    return out


def mismatches(iat, ref):
    """{dll: number of IAT slots whose name differs from the reference}."""
    return {d: sum(a != b for a, b in zip(ref[d], iat.get(d, []))) for d in ref}


def allowed_labels(g):
    """Phantom DLLs possible at gap g: inside a run only the run's DLL; at a
    boundary, the libraries swept between the two runs (cyclic search order)."""
    seq = sequence()
    left = seq[g - 1][0] if g > 0 else None
    right = seq[g][0] if g < len(seq) else None
    if left == right:
        return [left]
    i = SWEEP.index(left) if left else -1
    j = SWEEP.index(right) if right else None
    out = [left] if left else []
    k = i
    while True:
        k = (k + 1) % len(SWEEP)
        out.append(SWEEP[k])
        if SWEEP[k] == right or (right is None and k == len(SWEEP) - 1):
            break
    return out


def main(argv):
    cmd = argv[0] if argv else 'cost'
    if cmd == 'validate':
        mm = mismatches(predict([]), image_iat(argv[1]))
        print('model vs relink: %d mismatched slots %s' % (sum(mm.values()), {d: v for d, v in mm.items() if v}))
        return 1 if sum(mm.values()) else 0
    ref = image_iat(IMAGE)
    if cmd == 'cost':
        ph = [tuple(x) for x in json.load(open(argv[1]))] if len(argv) > 1 else []
        mm = mismatches(predict(ph), ref)
        print('%d phantoms: %d mismatched IAT slots %s' % (len(ph), sum(mm.values()), {d: v for d, v in mm.items() if v}))
        return 0
    if cmd == 'greedy':
        steps = int(argv[1]) if len(argv) > 1 else 5
        ph = []
        cur = sum(mismatches(predict(ph), ref).values())
        print('start', cur)
        for _ in range(steps):
            best = None
            for g in range(len(sequence()) + 1):
                for d in allowed_labels(g):
                    c = sum(mismatches(predict(ph + [(g, d)]), ref).values())
                    if best is None or c < best[0]:
                        best = (c, g, d)
            if best[0] >= cur:
                break
            ph.append(best[1:])
            cur = best[0]
            print('add', best[1:], '->', cur, flush=True)
        return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
