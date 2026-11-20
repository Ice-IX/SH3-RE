r"""Offline IAT model with phantom imports taken from compiled objects "as if promoted"
(docs/sh3exe-link.md "IAT slots").

For each given member's compiled object, in load order, its import references are walked in
symbol-table order (the order link inserts them).  A reference to an import absent from the
image is a phantom.  Its position is next to the last survivor import this member inserts
(insertion_order.json's member column) that precedes it in the object's symbol table (side +1),
or before the next such survivor (side -1); the survivor must be of the phantom's DLL (link
searches the import libraries one by one, so a member's references to one DLL form one block).  A phantom already inserted by an earlier object is
not inserted again (first-referencer rule).  The phantoms replace the layout's entries for those
members; every other entry of sh3exe_phantoms.json stays.  The cost comes from phantomfit's model.

    python iat_offline.py BUILD MEMBER.. [--drop-dll KERNEL32.dll ..]

--drop-dll (last on the line) leaves the derived phantoms of those DLLs out.  Sets SH3_FULL_MEMBERS=''
if unset (the layout import).  Relinking analysis (sh3.exe IAT).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'layouts'))
import phantomfit as PF  # noqa: E402
import phantoms as PH  # noqa: E402
import iat_phantom_search as S  # noqa: E402
from coff import CoffObject  # noqa: E402


def symbol_map():
    """{import symbol (plain or __imp_): (DLL, IAT name)}."""
    from layoututil import lib_import_symbols
    rev = {}
    for (dll, name), (sym, is_code) in lib_import_symbols(PH.IMPORT_LIBS).items():
        rev.setdefault('__imp_' + sym, (dll, name))
        if is_code:
            rev.setdefault(sym, (dll, name))
    return rev


def derive(build, members, objs, drop_dlls=()):
    """[(gap, dll, description)] phantoms of the members' objects (rule in the module doc);
    BUILD/insertion_order.json gives which member inserts each survivor import."""
    seq = PF.sequence()
    pos = {(d.upper(), n): i for i, (d, n) in enumerate(seq)}
    ins = {(d.upper(), n): m for d, n, m in json.load(open(os.path.join(build, 'insertion_order.json')))['imports']}
    syms = symbol_map()
    image = {k for k in pos}
    seen, out = set(), []
    for m, obj in zip(members, objs):
        o = CoffObject.load(obj)
        refs = []
        for s in o.symbols:
            if s.secnum == 0 and s.sclass == 2 and s.name in syms:
                d, n = syms[s.name]
                key = (d.upper(), n)
                if key not in [r for r in refs]:
                    refs.append(key)
        own = [i for i, k in enumerate(refs) if k in image and ins.get(k) == m]
        for i, k in enumerate(refs):
            if k in image or k in seen:
                continue
            seen.add(k)
            dll = next((x for x in PF.SWEEP if x.upper() == k[0]), k[0])
            if dll in drop_dlls:
                continue
            # the library is searched DLL by DLL: the anchor is a survivor of the same DLL
            prev = [j for j in own if j < i and refs[j][0] == k[0]]
            nxt = [j for j in own if j > i and refs[j][0] == k[0]]
            if prev:
                g = pos[refs[prev[-1]]] + 1
            elif nxt:
                g = pos[refs[nxt[0]]]
            else:
                continue          # the member inserts no survivor: position unknown
            out.append((g, dll, '%s %s' % (m, k[1])))
    return out


def main(argv):
    build = argv[0]
    drop = []
    if '--drop-dll' in argv:
        i = argv.index('--drop-dll')
        drop = argv[i + 1:]
        argv = argv[:i]
    members = argv[1:]
    import buildtus
    import sh3exe as L
    objs = [buildtus.compiled_now(L.member_cpp(m)) or buildtus.compile_one(L.member_cpp(m)) for m in members]
    new = derive(build, members, objs, drop)
    base = [x for x in S.current(build) if x[2].split()[0] not in members]
    ref = PF.image_iat(PF.IMAGE)
    c0, by0 = S.cost(S.current(build), ref)
    c1, by1 = S.cost(base + new, ref)
    print('layout phantoms: %d slots %s' % (c0, by0))
    print('with %d phantoms from %d compiled objects (+%d other layout entries): %d slots %s'
          % (len(new), len(members), len(base), c1, by1))
    return 0


if __name__ == '__main__':
    os.environ.setdefault('SH3_FULL_MEMBERS', '')
    sys.exit(main(sys.argv[1:]))
