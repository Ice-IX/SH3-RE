"""fromsource_compare.py ORIG BUILT MAP OUTJSON: compare a from-source sh3.exe with the original (opus-build1).

File size, PE header fields and data directories, section table, byte differences per section, import table
(DLL order, names and IAT slots per DLL), exports, base relocations, resources; every report row's function
at its sh3.exe address in BUILT's map (a name a duplicate rename or a static externalization respelled is
found by its TU), the bytes of every function at its own place with address operands masked (what is left is
the equal-length DIFF rows), the names the reports infer per section, and the `.text` bytes outside report
functions.  Writes OUTJSON (the full lists) and prints the summary.

Report rows come from E:\\SH3\\re\\progress\\sh3exe (fixed path).  A script (runs at import; no main()).
Pipeline role: from-source build analysis.
"""
import glob
import json
import os
import re
import sys
import pefile

orig_p, built_p, map_p, out_p = sys.argv[1:5]
A = pefile.PE(orig_p)
B = pefile.PE(built_p)
res = {}
res['file_size'] = [os.path.getsize(orig_p), os.path.getsize(built_p)]


def hdr(pe):
    """The PE header fields worth comparing, as a flat dict of strings / numbers."""
    o, f = pe.OPTIONAL_HEADER, pe.FILE_HEADER
    return {'entry': hex(o.AddressOfEntryPoint), 'imagebase': hex(o.ImageBase), 'subsystem': o.Subsystem,
            'sizeofimage': hex(o.SizeOfImage), 'sizeofcode': hex(o.SizeOfCode),
            'sizeofinitdata': hex(o.SizeOfInitializedData), 'sizeofheaders': hex(o.SizeOfHeaders),
            'linker': '%d.%d' % (o.MajorLinkerVersion, o.MinorLinkerVersion),
            'osver': '%d.%d' % (o.MajorOperatingSystemVersion, o.MinorOperatingSystemVersion),
            'subsysver': '%d.%d' % (o.MajorSubsystemVersion, o.MinorSubsystemVersion),
            'stack': [hex(o.SizeOfStackReserve), hex(o.SizeOfStackCommit)],
            'heap': [hex(o.SizeOfHeapReserve), hex(o.SizeOfHeapCommit)],
            'dllchar': hex(o.DllCharacteristics), 'chars': hex(f.Characteristics),
            'nsec': f.NumberOfSections, 'timestamp': hex(f.TimeDateStamp), 'checksum': hex(o.CheckSum),
            'datadirs': [(d.name.replace('IMAGE_DIRECTORY_ENTRY_', ''), hex(d.VirtualAddress), hex(d.Size))
                         for d in o.DATA_DIRECTORY if d.VirtualAddress or d.Size]}


res['hdr'] = [hdr(A), hdr(B)]
res['hdr_diff'] = {k: [res['hdr'][0][k], res['hdr'][1][k]] for k in res['hdr'][0]
                   if res['hdr'][0][k] != res['hdr'][1][k]}


def secs(pe):
    return [(s.Name.rstrip(b'\0').decode(), hex(s.VirtualAddress), hex(s.Misc_VirtualSize), hex(s.PointerToRawData),
             hex(s.SizeOfRawData), hex(s.Characteristics)) for s in pe.sections]


res['sections'] = [secs(A), secs(B)]

# per-section byte diff (over the original's raw extent)
sd = {}
for sa, sb in zip(A.sections, B.sections):
    da, db = sa.get_data(), sb.get_data()
    n = min(len(da), len(db))
    diff = sum(1 for i in range(n) if da[i] != db[i]) + abs(len(da) - len(db))
    sd[sa.Name.rstrip(b'\0').decode()] = diff
res['section_bytes_diff'] = sd
fa, fb = open(orig_p, 'rb').read(), open(built_p, 'rb').read()
res['file_bytes_diff'] = sum(1 for i in range(min(len(fa), len(fb))) if fa[i] != fb[i]) + abs(len(fa) - len(fb))


def imports(pe):
    out = []
    for e in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        out.append((e.dll.decode(), [(i.name.decode() if i.name else 'ord%d' % i.ordinal, hex(i.address))
                                     for i in e.imports]))
    return out


ia, ib = imports(A), imports(B)
res['import_dlls'] = [[d for d, _ in ia], [d for d, _ in ib]]
imp = {}
for (da, la), (db, lb) in zip(ia, ib):
    imp[da] = {'dll_same': da == db, 'n': [len(la), len(lb)], 'names_same_order': [n for n, _ in la] == [n for n, _ in lb],
               'slots_same': la == lb, 'first_mismatch': next(([x, y] for x, y in zip(la, lb) if x != y), None)}
res['imports'] = imp
res['exports'] = [hasattr(A, 'DIRECTORY_ENTRY_EXPORT'), hasattr(B, 'DIRECTORY_ENTRY_EXPORT')]
res['relocs'] = [hasattr(A, 'DIRECTORY_ENTRY_BASERELOC'), hasattr(B, 'DIRECTORY_ENTRY_BASERELOC')]


def rsrc(pe):
    out = []
    if not hasattr(pe, 'DIRECTORY_ENTRY_RESOURCE'):
        return out
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        for n in t.directory.entries:
            for l in n.directory.entries:
                d = l.data.struct
                out.append((t.id, n.id or str(n.name), l.id, d.Size))
    return out


res['resources'] = [rsrc(A), rsrc(B)]

# function addresses: report rows vs the build's map
mapall = {}
for line in open(map_p, encoding='latin1'):
    p = line.split()
    if len(p) >= 4 and re.match(r'^[0-9a-f]{4}:[0-9a-f]{8}$', p[0]) and re.match(r'^[0-9a-f]{8}$', p[2]):
        mapall.setdefault(p[1], []).append((int(p[2], 16), p[-1]))


def where(s, tu):
    """BUILT's address of report symbol s of TU tu: its renamed / externalized-static spelling
    first, else the plain name (the copy from tu's object when several), else None."""
    b = os.path.splitext(os.path.basename(tu))[0]
    own = mapall.get(s + '$' + b) or next((v for k, v in mapall.items() if k.startswith(s + '$s_') and
                                           (k.endswith('_' + b) or k.endswith('.' + b))), None)
    if own:
        return own[0][0]
    e = mapall.get(s)
    if not e:
        return None
    if len(e) > 1:
        for va, o in e:
            m = o.split(':')[0]
            if m.endswith('_' + b) or m == b + '.obj' or o.endswith(chr(92) + b + '.obj') or \
                    ('.' + b + '.') in ('.' + m):
                return va
    return e[0][0]
base = A.OPTIONAL_HEADER.ImageBase


def rd(pe, data, va, n):
    off = pe.get_offset_from_rva(va - base)
    return data[off:off + n]


rows = []
root = os.path.join(r'E:\SH3\re\progress\sh3exe')
for p in glob.glob(os.path.join(root, '**', '*.json'), recursive=True):
    try:
        d = json.load(open(p))
    except ValueError:
        continue
    for r in d.get('functions', []):
        if r.get('address') and r.get('symbol'):
            rows.append((int(r['address'], 16), r['symbol'], r.get('size') or 0, r.get('status'), os.path.relpath(p, root)))
seen = {}
for a, s, n, st, tu in rows:
    seen.setdefault((a, s), (n, st, tu))
moved, missing, ok = [], [], 0
mapsym = {}
fdiff = {'MATCH': [0, 0], 'DIFF': [0, 0]}
fd_list = []
for (a, s), (n, st, tu) in sorted(seen.items()):
    va = where(s, tu)
    if va is not None:
        mapsym[(a, s)] = va
    if va is None:
        missing.append([hex(a), s, tu])
    elif va != a:
        moved.append([hex(a), hex(va), s, tu])
    else:
        ok += 1
for a in sorted({a for a, s in seen}):
    n, st, tu = next(v for k, v in seen.items() if k[0] == a)
    x, y = rd(A, fa, a, n), rd(B, fb, a, n)
    nd = sum(1 for i in range(min(len(x), len(y))) if x[i] != y[i])
    fdiff.setdefault(st, [0, 0])
    if nd:
        fdiff[st][0] += 1
        fdiff[st][1] += nd
        fd_list.append([hex(a), n, nd, st, tu])
lo_img, hi_img = base, base + A.OPTIONAL_HEADER.SizeOfImage


def masked_diff(x, y):
    """bytes that differ once 4-byte windows holding an in-image address in both are taken as relocations"""
    skip = set()
    for i in range(len(x) - 3):
        u, v = int.from_bytes(x[i:i + 4], 'little'), int.from_bytes(y[i:i + 4], 'little')
        if u != v and lo_img <= u < hi_img and lo_img <= v < hi_img:
            skip.update(range(i, i + 4))
    # rel32 call/jmp targets (e8/e9 + 4) that differ only because the callee moved
    for i in range(len(x) - 4):
        if x[i] == y[i] and x[i] in (0xe8, 0xe9) and x[i + 1:i + 5] != y[i + 1:i + 5]:
            skip.update(range(i + 1, i + 5))
    return sum(1 for i in range(min(len(x), len(y))) if x[i] != y[i] and i not in skip)


real = {}
for (a, s), (n, st, tu) in sorted(seen.items()):
    if (a, s) in mapsym and n:
        x, y = rd(A, fa, a, n), rd(B, fb, mapsym[(a, s)], n)
        m = masked_diff(x, y)
        if m:
            real.setdefault(st, []).append([hex(a), hex(mapsym[(a, s)]), n, m, s, tu])
res['func_real_diff'] = real
import collections
res['delta_hist'] = collections.Counter(int(b, 16) - int(a, 16) for a, b, s, t in moved).most_common(15)
# data / other names the reports infer from sh3.exe's relocations: {name: original VA}
inf = {}
for p in glob.glob(os.path.join(root, '**', '*.json'), recursive=True):
    try:
        d = json.load(open(p))
    except ValueError:
        continue
    for r in d.get('functions', []):
        for k, v in (r.get('inferred') or {}).items():
            inf.setdefault(k, int(v, 16))
secof = lambda va: next((s.Name.rstrip(b'\0').decode() for s in A.sections
                         if base + s.VirtualAddress <= va < base + s.VirtualAddress + s.Misc_VirtualSize), '?')
dstat = {}
dmoved = []
for k, va in inf.items():
    e = mapall.get(k)
    if not e:
        continue
    sec = secof(va)
    st = dstat.setdefault(sec, [0, 0])
    if e[0][0] == va:
        st[0] += 1
    else:
        st[1] += 1
        dmoved.append([hex(va), hex(e[0][0]), k])
res['named_refs_same_moved_by_section'] = dstat
res['named_refs_moved'] = dmoved
# .text bytes that differ outside the report functions
cov = sorted((a, a + n) for (a, s), (n, st, tu) in seen.items())
tA = A.sections[0]
lo = base + tA.VirtualAddress
covered = bytearray(tA.Misc_VirtualSize)
for a, b in cov:
    for i in range(max(a, lo) - lo, min(b - lo, len(covered))):
        covered[i] = 1
da, db = tA.get_data(), B.sections[0].get_data()
res['text_diff_outside_functions'] = sum(1 for i in range(min(len(covered), len(da), len(db))) if not covered[i] and da[i] != db[i])
print('named references (reports inferred) same/moved per section', dstat)
print('.text bytes differing outside report functions', res['text_diff_outside_functions'])
res['func_addr'] = {'rows': len(seen), 'same_address': ok, 'moved': moved, 'not_in_map': missing}
res['func_bytes'] = {'per_status_funcs_bytes': fdiff, 'list': fd_list}
json.dump(res, open(out_p, 'w'), indent=1)
print('file', res['file_size'], 'bytes diff', res['file_bytes_diff'])
print('hdr diff', res['hdr_diff'])
print('sections diff bytes', sd)
print('dlls same', ia and [d for d, _ in ia] == [d for d, _ in ib])
for k, v in imp.items():
    print(' ', k, v['n'], 'order same' if v['names_same_order'] else 'ORDER DIFF', 'slots same' if v['slots_same'] else 'slots differ', v['first_mismatch'] if not v['slots_same'] else '')
print('exports', res['exports'], 'relocs', res['relocs'])
print('rsrc', res['resources'][0] == res['resources'][1], len(res['resources'][0]))
print('func rows %d same addr %d moved %d not in map %d' % (len(seen), ok, len(moved), len(missing)))
print('func byte diffs', fdiff)
print('functions with non-address byte diffs (at their own place):', {k: len(v) for k, v in real.items()},
      {k: sum(r[3] for r in v) for k, v in real.items()})
print('top address deltas', res['delta_hist'])
