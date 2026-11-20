"""fromsource_pull.py LINKDIR IN.json OUT.json (rdataA, docs/sh3exe-link.md ".rdata from source"): pull references
for fullarray.py --pull-refs (a FITTED link device for the import load order) so that every two imports of one
DLL that are adjacent in sh3.exe's pull order (its hint/name table is in load order, link710-search-order.md)
are pulled in that order by the link.

The rounds and the per-round pull count of every DLL (the label sequence the IAT's qsort sees) are already
sh3.exe's in the from-source link; inside one library sweep the pull order is the insertion order of the
undefined names.  So an import X that the link pulls behind its sh3.exe successor S goes right in front of S
in the symbol table of the object that first references S (the command-line objects in link.rsp order, then
the static members in the order of link.log's "Loaded" lines; the --thunks object reads as 'thunks.obj'); a
run of late imports moves as one (positions are simulated).  IN.json is the previous round's (a missing file
= none); repeat link -> fromsource_pull until nothing is added.  A pull through oldnames.lib's alias is
inserted under its old name.

LINKDIR needs sh3.exe.vanilla, link.rsp and link.log of the link; the original is ORIG (E:\\SH3\\vanilla).
Pipeline role: from-source link (FITTED device generator; recorded by build_sh3exe_record.py).
"""
import json
import os
import re
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import coff  # noqa: E402
from coff import CoffObject  # noqa: E402

ORIG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def pulls(p):
    """[(dll, import name)] in hint/name-table order (= link's load order) of an image."""
    pe = pefile.PE(p)
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            out.append((i.struct_table.AddressOfData, d.dll.decode(), i.name.decode()))
    out.sort()
    return [(x[1], x[2]) for x in out]


def norm(sym):
    """The hint/name spelling of a linker symbol (no __imp_, no C underscore or @N suffix)."""
    s = sym[6:] if sym.startswith('__imp_') else sym
    if not s.startswith('?'):
        s = re.sub(r'@\d+$', '', s[1:] if s.startswith('_') else s)
    return s


def main(argv):
    ld, inp, outp = argv[:3]
    refs = json.load(open(inp)) if os.path.exists(inp) else {}
    A = pulls(ORIG)
    B = pulls(os.path.join(ld, 'sh3.exe.vanilla'))
    pos = {x: float(i) for i, x in enumerate(B)}
    members = json.load(open(os.path.join(ld, 'members.json')))
    base = {os.path.basename(m['obj']).lower(): m['member'] for m in members if m['kind'] == 'obj'}
    log = open(os.path.join(ld, 'link.log'), encoding='latin1').read().splitlines()
    found = {}
    for k, line in enumerate(log):
        m = re.match(r'\s+Found (?:".*" \()?(\S+?)\)?$', line)
        if not m:
            continue
        who = None
        if k + 1 < len(log) and log[k + 1].strip().startswith('Referenced in'):
            who = log[k + 1].strip()[len('Referenced in '):]
        found.setdefault(norm(m.group(1)), (m.group(1), who))
    seq = []
    for line in open(os.path.join(ld, 'link.rsp')):
        p = line.strip().strip('"')
        if p.lower().endswith('.obj'):
            b = os.path.basename(p).lower()
            seq.append(('thunks.obj' if b.startswith('thunks') else base.get(b, b), p))
    for line in log:
        mm = re.match(r'\s+Loaded (\S+?)\.lib\((\S+)\)$', line)
        if mm and mm.group(1)[1:2] == '.':
            seq.append((mm.group(1), os.path.join(ld, 'obj', mm.group(1) + '.obj')))
    first = {}
    for who, p in seq:
        if os.path.exists(p):
            for s in CoffObject.load(p).symbols:
                if s.secnum == 0 and s.sclass == coff.SYM_CLASS_EXTERNAL and s.name not in first:
                    first[s.name] = who
    for n, (sym, who) in list(found.items()):
        if who and who.startswith('oldnames') and sym.startswith('__imp___'):
            sym = '__imp__' + sym[8:]
        found[n] = (sym, first.get(sym))
    home = {x: found[x[1]][1] for x in A if x[1] in found}
    added, skipped = 0, []
    for rnd in range(20):
        changed = False
        for i in range(len(A) - 1):
            x, s = A[i], A[i + 1]
            if x[0] != s[0] or pos[x] < pos[s]:
                continue
            mem = home.get(s)
            if x[1] not in found or not mem:
                skipped.append((x, s, mem))
                continue
            xs, ss = found[x[1]][0], found[s[1]][0]
            lst = refs.setdefault(mem, [])
            lst[:] = [p for p in lst if p[0] != xs]
            lst.append([xs, ss])
            pos[x] = pos[s] - 1e-6 * (1 + rnd)
            home[x] = mem
            added += 1
            changed = True
        if not changed:
            break
    json.dump(refs, open(outp, 'w'), indent=0)
    print('added %d, %d objects, skipped %d' % (added, len(refs), len(skipped)))
    for sk in skipped[:20]:
        print('  skipped', sk)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
