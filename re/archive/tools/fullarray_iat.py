"""fullarray_iat.py OUT: the import table of a fullarray.py link against sh3.exe's.

The IAT order is a qsort of the import members in load order, keyed by the DLL name only
(docs/link710-search-order.md), so it is decided by the load sequence: every import the objects make link
load (the 651 surviving ones and the ones only discarded code references, the "phantoms"), in the order of
the objects and of each object's symbol table.  This tool
  * compares the two import tables (per DLL: set and slot order);
  * reads the link's load sequence from link.log and checks that the sort model gives the linked IAT;
  * aligns it with the original's sequence (tools/phantomfit.py: the hint/name order of sh3.exe plus the 61
    phantom positions of layouts/sh3exe_phantoms.json + sh3exe_phantoms_fit.json, which give sh3.exe's IAT
    exactly) and lists, per object, the imports it references earlier or later than the original's object
    did, the phantoms it has too many and the ones it lacks;
  * lists the objects that name a CRT function by its new name where the original used the old one
    (the import is then loaded a round earlier: oldnames.lib).
Writes OUT/iat.json.  docs/sh3exe-link.md (fableL1).
"""
import difflib
import json
import os
import re
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from coff import CoffObject  # noqa: E402
import coff  # noqa: E402
import linkorder  # noqa: E402

RE_DIR = os.path.dirname(HERE)
# CRT functions sh3.exe's objects call by the old POSIX name (layouts/sh3exe.py OLDNAME_IMPORTS): the object
# references `__imp__stricmp`, oldnames.lib aliases it to `__imp___stricmp` and the import is loaded in the
# next round.  An object referencing the new name loads it in round 1.
OLD_NAMES = ['__imp___getcwd', '__imp___cprintf', '__imp___strcmpi', '__imp___stricmp']


def iat(path):
    pe = pefile.PE(path)
    return [(d.dll.decode('latin1'), ['#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
                                      for i in sorted(d.imports, key=lambda i: i.address)])
            for d in pe.DIRECTORY_ENTRY_IMPORT]


def load_sequence(out):
    """[(module, import name or None for a null thunk, first referencing object)] in load order."""
    from layoututil import lib_import_symbols
    libs = []
    for line in open(os.path.join(out, 'link.rsp')):
        x = line.strip().strip('"')
        if x.lower().endswith('.lib') and not re.match(r'^[A-Z]\.', os.path.basename(x)):
            libs.append(x)
    sym_of = {}
    for (dll, name), (sym, is_code) in lib_import_symbols(libs).items():
        sym_of[sym] = (dll, name)
    log = open(os.path.join(out, 'link.log'), encoding='latin1').read().splitlines()
    seq, seen = [], set()
    for i, line in enumerate(log):
        f = re.search(r'Found .*\((\S+)\)\s*$', line) or re.search(r'Found (\S+)\s*$', line)
        if not f:
            continue
        sym = f.group(1)
        nxt = []
        for x in log[i + 1:i + 400]:
            nxt.append(x)
            if 'Loaded ' in x or 'Found ' in x:
                break
        L = re.search(r'Loaded \S+\((\S+\.(?:dll|act|drv))\)', nxt[-1], re.I) if nxt else None
        if not L:
            continue
        ref = next((re.search(r'Referenced in (\S+)', x).group(1) for x in nxt if 'Referenced in' in x), '?')
        m = re.match(r'^(\S+?)\.lib\(', ref)
        ref = m.group(1) if m else ('E.' + os.path.splitext(ref)[0] if ref.endswith('.obj') else ref)
        if sym.endswith('_NULL_THUNK_DATA'):
            seq.append((L.group(1), None, ref))
            continue
        s2 = sym[6:] if sym.startswith('__imp_') else sym
        if s2 in sym_of and s2 not in seen:
            seen.add(s2)
            seq.append((L.group(1), sym_of[s2][1], ref))
    return seq


def original_sequence():
    """[(dll, name | None | '<ph>')]: the load sequence that gives sh3.exe's IAT (phantomfit's model)."""
    import phantomfit
    seq = phantomfit.sequence()
    spec = json.load(open(os.path.join(RE_DIR, 'layouts', 'sh3exe_phantoms.json')))
    fit = json.load(open(os.path.join(RE_DIR, 'layouts', 'sh3exe_phantoms_fit.json')))
    spec = [x for x in spec if x['symbol'] not in fit['replace']] + fit['add']
    ins = {}
    for x in spec:
        i = seq.index(tuple(x['anchor']))
        ins.setdefault(i + 1 if x['side'] > 0 else i, []).append((x.get('dll', x['anchor'][0]), '<ph>'))
    for g, d in phantomfit.known_phantoms():
        ins.setdefault(g, []).append((d, '<ph>'))
    ins.setdefault(phantomfit.MS_NULL, []).append(('MSVCR71.dll', None))
    out = []
    for i, x in enumerate(seq):
        out += ins.get(i, [])
        out.append(x)
    return out + ins.get(len(seq), [])


def slots_off(pred, want):
    off = 0
    for d, w in want.items():
        ws = set(w)
        p = [n for n in pred.get(d, []) if n in ws]
        off += sum(1 for x, y in zip(p, w) if x != y) + abs(len(p) - len(w))
    return off


def main(argv):
    out = os.path.abspath(argv[0])
    orig = json.load(open(os.path.join(out, 'orig.json')))
    a, b = iat(orig['image']), iat(os.path.join(out, 'sh3.exe.vanilla'))
    A = {d.upper(): v for d, v in a}
    B = {d.upper(): v for d, v in b}
    res = {'dlls': {}, 'descriptor_order_equal': [d for d, x in a] == [d for d, x in b]}
    print('import directory order equal: %s (%d / %d DLLs)' % (res['descriptor_order_equal'], len(a), len(b)))
    tot = 0
    for dll, v in a:
        w = B.get(dll.upper(), [])
        off = sum(1 for x, y in zip(v, w) if x != y) + abs(len(v) - len(w))
        tot += off
        res['dlls'][dll] = {'orig': len(v), 'linked': len(w), 'missing': sorted(set(v) - set(w)),
                            'extra': sorted(set(w) - set(v)), 'slots_off': off}
        if off or set(v) != set(w):
            print('  %-18s %3d / %3d imports, %3d slots differ%s%s' % (
                dll, len(v), len(w), off, '  missing: %s' % ', '.join(sorted(set(v) - set(w))) if set(v) - set(w) else '',
                '  extra: %s' % ', '.join(sorted(set(w) - set(v))) if set(w) - set(v) else ''))
    res['slots_off'] = tot
    print('IAT: %d of %d slots differ' % (tot, sum(len(v) for d, v in a)))

    S = load_sequence(out)
    pred, order = linkorder.sort_idata([(m, n) for m, n, ref in S])
    pred = {m.upper(): v for m, v in pred.items()}
    res['model_vs_linked'] = slots_off(pred, B)
    print('load sequence: %d elements; the sort model against the linked IAT: %d slots off (must be 0)'
          % (len(S), res['model_vs_linked']))
    realset = {(d, n) for d, v in A.items() for n in v}
    ph = [x for x in S if x[1] is not None and (x[0].upper(), x[1]) not in realset]
    byobj = {}
    for m, n, ref in ph:
        byobj.setdefault((ref, m), []).append(n)
    print('phantoms (loaded, not imported by sh3.exe): %d; the original: 61' % len(ph))
    for (ref, m), v in sorted(byobj.items()):
        print('  %-36s %-14s %2d  %s' % (ref, m, len(v), ', '.join(v[:5]) + (' ..' if len(v) > 5 else '')))
    res['phantoms'] = [[ref, m, v] for (ref, m), v in sorted(byobj.items())]

    # ---- against the original's sequence
    O = original_sequence()
    oa = [(d.upper(), n) for d, n in O]
    sb = [(m.upper(), n if (n is None or (m.upper(), n) in realset) else '<ph>') for m, n, ref in S]
    sm = difflib.SequenceMatcher(None, oa, sb, autojunk=False)
    only_o, only_s, n_eq = [], [], 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            n_eq += i2 - i1
            continue
        only_o += [(i, oa[i]) for i in range(i1, i2)]
        only_s += [(j, sb[j], S[j][2], S[j][1]) for j in range(j1, j2)]
    opos = {}
    for i, x in only_o:
        opos.setdefault(x, []).append(i)
    moved, ph_extra = {}, {}
    for j, x, ref, name in only_s:
        if x[1] == '<ph>':
            ph_extra.setdefault(ref, []).append('%s!%s' % (x[0], name))
        else:
            moved.setdefault(ref, []).append(['%s!%s' % (x[0], x[1]), opos.get(x, [None])[0], j])
    ph_missing = [[i, x[0]] for i, x in only_o if x[1] == '<ph>']
    print('against the original load sequence (%d elements): %d in common order; %d real imports / null thunks '
          'in %d objects are referenced at another point' % (len(oa), n_eq, sum(len(v) for v in moved.values()), len(moved)))
    for ref, v in sorted(moved.items(), key=lambda kv: -len(kv[1])):
        print('  %-36s %2d  %s' % (ref, len(v), '; '.join('%s (orig #%s, linked #%d)' % (x[0][:48], x[1], x[2]) for x in v[:3])))
    print('phantom positions only the original has: %s' % ', '.join('#%d %s' % (i, d) for i, d in ph_missing))
    print('phantom positions only the link has: %s' % ', '.join('%s %d' % (r, len(v)) for r, v in sorted(ph_extra.items())))
    res['moved'] = moved
    res['phantoms_only_original'] = ph_missing
    res['phantoms_only_linked'] = ph_extra
    res['common'] = n_eq

    # ---- what the two known phantom corrections give in the model (no link)
    s1 = [x for x in S if not (x[1] is not None and (x[0].upper(), x[1]) not in realset
                               and x[0].upper() in ('KERNEL32.DLL', 'USER32.DLL'))]
    p1 = {m.upper(): v for m, v in linkorder.sort_idata([(m, n) for m, n, ref in s1])[0].items()}
    res['without_extra_phantoms'] = slots_off(p1, A)
    print('model: without the KERNEL32 / USER32 phantoms: %d slots off' % res['without_extra_phantoms'])

    # ---- old CRT names
    members = json.load(open(os.path.join(out, 'members.json')))
    new_name = {}
    for m in members:
        if not m['obj'] or not os.path.exists(m['obj']) or not os.path.getsize(m['obj']):
            continue
        o = CoffObject.load(m['obj'])
        hit = [s.name for s in o.symbols if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL and s.name in OLD_NAMES]
        if hit:
            new_name[m['member']] = hit
    res['new_crt_names'] = new_name
    print('objects that reference a CRT function by its new name (the original: the old name, through oldnames.lib): %d'
          % len(new_name))
    for m, v in new_name.items():
        print('  %-40s %s' % (m, ' '.join(x[6:] for x in v)))
    json.dump(res, open(os.path.join(out, 'iat.json'), 'w'), indent=0)


if __name__ == '__main__':
    main(sys.argv[1:])
