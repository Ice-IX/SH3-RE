"""Choose global-variable names whose cl 13.10 symbol-hash order reproduces an original
data layout.

cl lays out the variables of one TU section in symbol-table (hash) order, which
depends only on the names (see sh3_bssorder.py).  Given the variables in their
original address order, this picks for each one the readable base name if it fits,
otherwise base + "_" + a short suffix, so that the ranks strictly increase.

Usage: sh3_hashchain.py <kind> base1 base2 ... (or @file, one base per line)
  kind: pod   -> `int NAME;`                  (.bss, no constructor)
        obj   -> `struct T{T();char c[8];}; T NAME;`  (objects with a dynamic initializer)
        data  -> `int NAME = 1;`              (.data)
Prints one chosen name per line, in the given order.
"""
import itertools
import os
import string
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from cc import compile_tu  # noqa: E402
from coff import CoffObject  # noqa: E402

DECL = {
    'pod': ('', 'int %s;\n', '.bss'),
    'obj': ('struct T { T(); char c[8]; };\n', 'T %s;\n', '.bss'),
    'data': ('', 'int %s = 1;\n', '.data'),
}
N_OBJ_SUFFIXES = 161
SUFFIXES = [''] + ['_' + a + b for a in string.ascii_lowercase for b in string.digits]


def rank(names, kind):
    """Compile all names as one TU of declarations of `kind`; {name: rank in the section}."""
    pre, decl, secname = DECL[kind]
    d = tempfile.mkdtemp(prefix='sh3_hc')
    src = os.path.join(d, 'r.cpp')
    with open(src, 'w') as f:
        f.write(pre)
        for n in names:
            # names starting with "s_" are file statics (their symbol is the bare C name)
            f.write(('static ' if n.startswith('s_') else '') + decl % n)
    o = CoffObject.load(compile_tu(src, os.path.join(d, 'r.obj'), flags='/nologo /c /O2 /MD'))
    secs = {s.index for s in o.sections if s.name == secname and not s.is_comdat}
    pos = {}
    for s in o.symbols:
        if s.secnum in secs and s.name.startswith('?'):
            pos[s.name[1:s.name.index('@@')]] = s.value
        elif s.secnum in secs and s.name.startswith('_s_'):
            pos[s.name[1:]] = s.value
    order = sorted(pos, key=lambda n: pos[n])
    return {n: i for i, n in enumerate(order)}


def choose(bases, kind):
    """One name per base (plain base preferred, else base + suffix) with strictly increasing rank."""
    # a base written as "=name" is fixed (no suffix allowed)
    cands = [[b[1:]] if b.startswith('=') else [b + s for s in SUFFIXES] for b in bases]
    flat = [c for cs in cands for c in cs]
    if kind != 'obj':
        r = rank(flat, kind)
        try:
            return _chain(cands, r, True)
        except SystemExit:
            return _chain(cands, r, False)
    # Objects with dynamic initializers have their own order (roughly the reverse of the
    # POD order).  Ranking many thousands of them is very slow, so use fewer suffixes,
    # then verify the chosen chain with a compile of just those names.
    cands = [cs[:N_OBJ_SUFFIXES] for cs in cands]
    r = rank([c for cs in cands for c in cs], 'obj')
    banned = set()
    for _ in range(200):
        cs2 = [[c for c in cs if c not in banned] for cs in cands]
        try:
            out = _chain(cs2, r, True)
        except SystemExit:
            out = _chain(cs2, r, False)
        # names in one hash bucket keep definition order, so verify in the final order
        real = rank(out, 'obj')
        bad = [out[i] for i in range(1, len(out)) if real[out[i]] < real[out[i - 1]]]
        if not bad:
            return out
        banned.update(bad)
    raise SystemExit('object chain not stable when compiled alone')


def _chain(cands, r, prefer_plain):
    out, last = [], -10 ** 9
    for cs in cands:
        ok = [c for c in cs if r[c] > last]
        if not ok:
            raise SystemExit('no candidate for %s after rank %d' % (cs[0], last))
        # prefer the plain name, else the lowest-ranked suffix (keeps room for the rest)
        pick = cs[0] if prefer_plain and cs[0] in ok else min(ok, key=lambda c: r[c])
        out.append(pick)
        last = r[pick]
    return out


def main(argv):
    kind, rest = argv[0], argv[1:]
    bases = []
    for a in rest:
        bases += [l.strip() for l in open(a[1:])] if a.startswith('@') else [a]
    for n in choose([b for b in bases if b], kind):
        print(n)


if __name__ == '__main__':
    main(sys.argv[1:])
