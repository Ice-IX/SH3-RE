"""Executable model of link.exe 7.10.3077 library search order and IAT ordering.

Two independent mechanisms decide where import-related bytes land:

1. Library search (pull order).  link keeps the external symbols in insertion
   order (the order each symbol is first seen while loading objects, command
   line first, then library members in the order they are loaded).  The
   library search runs in rounds; each round visits the libraries in
   command-line order and, for each library, sweeps the still-undefined
   symbols in insertion order.  A symbol the library defines loads that
   member immediately; the member's own new references are appended to the
   list and are reached later in the same sweep.  Rounds repeat while
   undefined symbols remain and the previous round loaded something.
   Members contribute to .text in load order (import thunks included).

2. IAT/INT ordering.  After the search, link takes every .idata$5 (and,
   separately, .idata$4) contribution in load order -- one per import
   member, plus the \\x7f<DLL>_NULL_THUNK_DATA terminator of each DLL -- and
   sorts the array with the CRT qsort (msvcr71: median-of-three quicksort,
   selection "shortsort" for partitions of <= 8 elements) using _mbscmp on
   the *archive member name* of the contribution's module (for import
   libraries the member name is the DLL name, e.g. "KERNEL32.dll").  This is
   link.exe 0x41f450 (array build) / 0x41f420 (comparator: con->mod->name).
   All entries of one DLL compare equal, so the unstable qsort permutes
   them.  The null thunk ends up last in its DLL's run regardless of where
   the sort put it.

API
---
predict(objects, libraries, opt_ref=False) -> dict
    objects:   list (command-line order) of symbol tables; each a list of
               (name, defined) pairs in symbol-table order.
    libraries: list (search order) of dicts {member_id: (defined, undefined)}
               in archive order.  member_id conventions:
                 ('import', module, func_symbol, has_thunk)  short import
                 ('descriptor', module)                       __IMPORT_DESCRIPTOR_x
                 ('nulldesc', module)                         __NULL_IMPORT_DESCRIPTOR
                 ('nullthunk', module)                        \\x7fx_NULL_THUNK_DATA
                 anything else                                ordinary object
               import_library() builds the four kinds for one DLL.
    Returns {'pulls': [(round, lib_index, member_id)],
             'text':  .text order: ('obj', i) for command-line objects, then
                      member ids of static members and ('thunk', module, func)
                      in load order,
             'iat':   {module: [func_symbol, ...]} in IAT order,
             'iat_modules': modules in IAT address order,
             'descriptors': modules in import-directory order,
             'unresolved': [...]}

Library (no command line); used by iatfit.py, phantomfit.py, the IAT tools and
tests/test_linkorder.py.  Relinking analysis.
"""

CUTOFF = 8


# --------------------------------------------------------------- msvcr71 qsort
def _shortsort(a, lo, hi, cmp):
    while hi > lo:
        mx = lo
        for p in range(lo + 1, hi + 1):
            if cmp(a[p], a[mx]) > 0:
                mx = p
        a[mx], a[hi] = a[hi], a[mx]
        hi -= 1


def crt_qsort(a, cmp):
    """In-place replica of msvcr71.dll qsort (VC7.1 CRT qsort.c), 3-way cmp."""
    if len(a) < 2:
        return a
    stack = []
    lo, hi = 0, len(a) - 1
    while True:
        size = hi - lo + 1
        if size <= CUTOFF:
            _shortsort(a, lo, hi, cmp)
        else:
            mid = lo + size // 2
            if cmp(a[lo], a[mid]) > 0: a[lo], a[mid] = a[mid], a[lo]
            if cmp(a[lo], a[hi]) > 0: a[lo], a[hi] = a[hi], a[lo]
            if cmp(a[mid], a[hi]) > 0: a[mid], a[hi] = a[hi], a[mid]
            loguy, higuy = lo, hi
            while True:
                if mid > loguy:
                    loguy += 1
                    while loguy < mid and cmp(a[loguy], a[mid]) <= 0:
                        loguy += 1
                if mid <= loguy:
                    loguy += 1
                    while loguy <= hi and cmp(a[loguy], a[mid]) <= 0:
                        loguy += 1
                higuy -= 1
                while higuy > mid and cmp(a[higuy], a[mid]) > 0:
                    higuy -= 1
                if higuy < loguy:
                    break
                a[loguy], a[higuy] = a[higuy], a[loguy]
                if mid == higuy:
                    mid = loguy
            higuy += 1
            if mid < higuy:
                higuy -= 1
                while higuy > mid and cmp(a[higuy], a[mid]) == 0:
                    higuy -= 1
            if mid >= higuy:
                higuy -= 1
                while higuy > lo and cmp(a[higuy], a[mid]) == 0:
                    higuy -= 1
            if higuy - lo >= hi - loguy:
                if lo < higuy:
                    stack.append((lo, higuy))
                if loguy < hi:
                    lo = loguy
                    continue
            else:
                if loguy < hi:
                    stack.append((loguy, hi))
                if lo < higuy:
                    hi = higuy
                    continue
        if not stack:
            return a
        lo, hi = stack.pop()


def _mbscmp(x, y):
    bx, by = x.encode('latin1'), y.encode('latin1')
    return (bx > by) - (bx < by)


def sort_idata(contribs):
    """contribs: list of (module, item) in load order (item None = null thunk).
    Returns {module: [items]} and module order, as laid out in .idata$5."""
    arr = list(contribs)
    crt_qsort(arr, lambda p, q: _mbscmp(p[0], q[0]))
    iat, order = {}, []
    for mod, item in arr:
        if mod not in iat:
            iat[mod] = []
            order.append(mod)
        if item is not None:
            iat[mod].append(item)
    return iat, order


# --------------------------------------------------------------- libraries
def dll_base(module):
    return module.rsplit('.', 1)[0]


def import_library(module, funcs, data=(), with_nulldesc=True):
    """Member dict for a VC7.1-style import library of one DLL.
    funcs: decorated C symbols (e.g. '_Sleep@4') imported as code (thunk);
    data: decorated symbols imported as data (no thunk)."""
    base = dll_base(module)
    lib = {}
    desc = '__IMPORT_DESCRIPTOR_' + base
    lib[('descriptor', module)] = ([desc], ['__NULL_IMPORT_DESCRIPTOR', '\x7f' + base + '_NULL_THUNK_DATA'])
    if with_nulldesc:
        lib[('nulldesc', module)] = (['__NULL_IMPORT_DESCRIPTOR'], [])
    lib[('nullthunk', module)] = (['\x7f' + base + '_NULL_THUNK_DATA'], [])
    for f in funcs:
        lib[('import', module, f, True)] = (['__imp_' + f, f], [desc])
    for f in data:
        lib[('import', module, f, False)] = (['__imp_' + f], [desc])
    return lib


def static_library(members):
    """members: list of (member_id, symbol table [(name, defined)]) -> lib dict."""
    lib = {}
    for mid, syms in members:
        lib[mid] = ([n for n, d in syms if d], [n for n, d in syms if not d])
    return lib


# --------------------------------------------------------------- search
def predict(objects, libraries, opt_ref=False):
    order = []            # undefined-symbol list in insertion order
    state = {}            # name -> 'U' or 'D'
    referenced = set()    # names referenced by anything loaded

    def add_syms(defs, undefs):
        for n in defs:
            state[n] = 'D'
        for n in undefs:
            referenced.add(n)
            if n not in state:
                state[n] = 'U'
                order.append(n)

    for syms in objects:
        # one object: definitions and references in symbol-table order
        for n, d in syms:
            if d:
                state[n] = 'D'
            else:
                referenced.add(n)
                if n not in state:
                    state[n] = 'U'
                    order.append(n)

    dicts = []
    for lib in libraries:
        dct = {}
        for mid, (defs, undefs) in lib.items():
            for n in defs:
                dct.setdefault(n, mid)
        dicts.append(dct)

    pulls, loaded = [], set()
    rnd = 0
    while True:
        rnd += 1
        any_loaded = False
        for li, lib in enumerate(libraries):
            i = 0
            while i < len(order):
                n = order[i]
                i += 1
                if state.get(n) != 'U':
                    continue
                mid = dicts[li].get(n)
                if mid is None or (li, mid) in loaded:
                    continue
                loaded.add((li, mid))
                defs, undefs = lib[mid]
                add_syms(defs, undefs)
                pulls.append((rnd, li, mid))
                any_loaded = True
            if not any(state[n] == 'U' for n in order):
                break
        if not any_loaded or not any(state[n] == 'U' for n in order):
            break

    text = [('obj', i) for i in range(len(objects))]
    contribs, descriptors = [], []
    for rnd_, li, mid in pulls:
        kind = mid[0] if isinstance(mid, tuple) else None
        if kind == 'import':
            _, mod, f, thunk = mid
            contribs.append((mod, f))
            if thunk and (not opt_ref or f in referenced):
                text.append(('thunk', mod, f))
        elif kind == 'nullthunk':
            contribs.append((mid[1], None))
        elif kind == 'descriptor':
            descriptors.append(mid[1])
        elif kind == 'nulldesc':
            pass
        else:
            text.append(mid)
    iat, mods = sort_idata(contribs)
    return {'pulls': pulls, 'text': text, 'iat': iat, 'iat_modules': mods, 'descriptors': descriptors,
            'unresolved': [n for n in order if state[n] == 'U']}


def iat_from_pull_order(pulled_modules):
    """Convenience: pulled_modules is a load-ordered list of (module, func) with
    (module, None) for each null thunk.  Returns {module: [func...]}."""
    return sort_idata(pulled_modules)[0]


def invert_iat(keyseq, iat):
    """Inverse of sort_idata.  keyseq: DLL module of each .idata$5 contribution
    in load order, with (module, None) marking each null thunk.  iat: the real
    {module: [entries in IAT order]}.  Returns the load (pull) order
    [(module, entry or None)] that would make link.exe produce exactly `iat`.
    The qsort permutation depends only on the module sequence, so the inversion
    is exact once the sequence (per-round pull counts per DLL) is known."""
    labels = [k[0] if isinstance(k, tuple) else k for k in keyseq]
    arr = [(m, i) for i, m in enumerate(labels)]
    crt_qsort(arr, lambda p, q: _mbscmp(p[0], q[0]))
    out, cur = [None] * len(arr), {}
    for m, i in arr:
        if isinstance(keyseq[i], tuple):
            out[i] = (m, None)
        else:
            j = cur.get(m, 0)
            cur[m] = j + 1
            out[i] = (m, iat[m][j])
    return out
