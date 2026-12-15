"""fullarray_imports.py OUT [--all] [--object SUBSTR] [--over member=obj,..]: the import load order of an exact-array
link (fullarray.py OUT) from the objects themselves, against sh3.exe's (docs/sh3exe-link.md, fableL8).

link inserts an object's undefined externals in symbol-table order (docs/link710-search-order.md), and cl writes
the symbol table in compile order: a function's symbol, then the externals that function names for the first time
in the object (inside one function: last use first).  So the load order of a DLL's imports is
    objects in link order  x  each object's code COMDATs in emission order (live AND dropped ones)  x  externals,
and an import "belongs" to the first object that names it.  fullarray_iat.py takes the referencing object from
link.log's `Referenced in` lines, which are not in insertion order (the first line is often the LAST referencer);
this tool walks the objects instead and prints, per DLL, the names whose place differs from the original's
sequence (tools/phantomfit.py), each with the object, the code COMDAT whose compile introduced it, and the
original's neighbours.  A name out of order therefore means one of
  * the object compiles that function (or a dropped COMDAT in front of it) at another point than sh3.exe's did:
    an emission-order finding, also for COMDATs the linker discarded;
  * the object spells a CRT function by the name of another library (`_itoa` / `itoa`: oldnames.lib loads the
    alias a round late), or an earlier object should have named it.
--object prints every import of the matching members in symbol order with the original sequence index.
--over replaces a member's object (a probe compile).  Writes OUT/imports.json.  Imports first named by the CRT /
ATL library members are not modelled (they are not in the game objects' symbol tables).
"""
import difflib
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import coff  # noqa: E402
from coff import CoffObject  # noqa: E402
import fullarray_iat  # noqa: E402


def import_symbols(out):
    """{object symbol (without __imp_): (DLL upper case, import name)} of the link's import libraries."""
    from layoututil import lib_import_symbols
    libs = []
    for line in open(os.path.join(out, 'link.rsp')):
        x = line.strip().strip('"')
        if x.lower().endswith('.lib') and not re.match(r'^[A-Z]\.', os.path.basename(x)):
            libs.append(x)
    return {sym: (dll.upper(), name) for (dll, name), (sym, is_code) in lib_import_symbols(libs).items()}


def object_imports(path, sym_of):
    """[(DLL, name, code COMDAT the symbol follows or None)] in symbol-table order, each import once."""
    o = CoffObject.load(path)
    secs = {s.index: s for s in o.sections}
    cur, seen, out = None, set(), []
    for s in o.symbols:
        if s.secnum > 0 and s.sclass == coff.SYM_CLASS_EXTERNAL and (secs[s.secnum].chars & 0x20):
            cur = s.name
        elif s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL:
            n = s.name[6:] if s.name.startswith('__imp_') else s.name
            if n in sym_of and sym_of[n] not in seen:
                seen.add(sym_of[n])
                out.append(sym_of[n] + (cur,))
    return out


def model(out, over=None):
    """([(DLL, name)] in modelled load order, {(DLL, name): (member, code COMDAT)}).  Piece C's objects are
    loaded behind everything else (round 2)."""
    sym_of = import_symbols(out)
    members = json.load(open(os.path.join(out, 'members.json')))
    members = [m for m in members if not m['member'].startswith('C.')] + \
              [m for m in members if m['member'].startswith('C.')]
    owner, seq = {}, []
    for m in members:
        p = (over or {}).get(m['member'], m['obj'])
        if not p or not os.path.exists(p):
            continue
        for dll, name, cur in object_imports(p, sym_of):
            if (dll, name) not in owner:
                owner[(dll, name)] = (m['member'], cur)
                seq.append((dll, name))
    return seq, owner


def main(argv):
    out = os.path.abspath(argv[0])
    over = {}
    if '--over' in argv:
        for kv in argv[argv.index('--over') + 1].split(','):
            k, v = kv.split('=')
            over[k] = v
    orig = [(d.upper(), n) for d, n in fullarray_iat.original_sequence()]
    oidx = {x: i for i, x in enumerate(orig) if x[1] not in (None, '<ph>')}
    if '--object' in argv:
        sub = argv[argv.index('--object') + 1]
        sym_of = import_symbols(out)
        for m in json.load(open(os.path.join(out, 'members.json'))):
            p = over.get(m['member'], m['obj'])
            if sub in m['member'] and p and os.path.exists(p):
                print('== %s' % m['member'])
                last = ''
                for dll, name, cur in object_imports(p, sym_of):
                    if cur != last:
                        print('   %s' % (cur or '<head>')[:100])
                        last = cur
                    print('      %-18s orig #%-4s %s' % (dll, oidx.get((dll, name), 'phantom'), name[:70]))
        return 0
    seq, owner = model(out, over)
    dlls = []
    for d, n in orig:
        if d not in dlls:
            dlls.append(d)
    res, per_obj, total = {}, {}, 0
    for d in dlls:
        o_ = [n for dd, n in orig if dd == d and (dd, n) in owner]
        oset = set(o_)
        m_ = [n for dd, n in seq if dd == d and n in oset]
        moved = []
        for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, o_, m_, autojunk=False).get_opcodes():
            if tag != 'equal':
                moved += m_[j1:j2]
        moved = sorted(set(moved), key=m_.index)
        total += len(moved)
        res[d] = {'names': len(m_), 'moved': [[n, owner[(d, n)][0], owner[(d, n)][1]] for n in moved]}
        if not moved and '--all' not in argv:
            continue
        print('== %s: %d names the game objects load, %d out of the original order' % (d, len(m_), len(moved)))
        opos = {n: i for i, n in enumerate(o_)}
        for i, n in enumerate(m_):
            if n not in moved and '--all' not in argv:
                continue
            who, cur = owner[(d, n)]
            print('   model #%3d orig #%3d %-34s %-40s %s' % (i, opos[n], who[:34], (cur or '<head>')[:40], n[:60]))
            if n in moved:
                per_obj.setdefault(who, []).append(n)
                prev = o_[opos[n] - 1] if opos[n] else None
                nxt = o_[opos[n] + 1] if opos[n] + 1 < len(o_) else None
                print('        original neighbours: %s [%s] | %s [%s]' % (
                    (prev or '-')[:44], owner.get((d, prev), ('?',))[0], (nxt or '-')[:44], owner.get((d, nxt), ('?',))[0]))
    print('model: %d names out of the original order in %d objects' % (total, len(per_obj)))
    for k, v in sorted(per_obj.items(), key=lambda kv: -len(kv[1])):
        print('  %-40s %d' % (k, len(v)))
    json.dump({'dlls': res, 'objects': per_obj, 'moved': total}, open(os.path.join(out, 'imports.json'), 'w'), indent=0)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
