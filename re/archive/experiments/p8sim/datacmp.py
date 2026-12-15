"""datacmp.py NEW [--all] [--tus A,B]: every initialized data object of SH3Sim known on both sides compared byte by
byte - an initializer can be wrong while every function is MATCH (p10's g_SimDetection find, 2026-11-25).

Pairs: a data address of the original that carries a name (the reports' bindings / inferred names, dll_check data)
which our map has too, and the unnamed statics paired by pairs.py (SH3Sim.pairs.txt next to NEW).  Each pair is
compared over the smaller of the two extents (to the next named / paired item on each side, at most 4 KB);
relocated dwords (pointers) by their targets: the same name, the same pair, a string literal of the same bytes,
or code of the same function name.  Read-only and writable data alike; .bss (zero-initialized) compares zero to
zero.  Prints every differing item with the first differing offset and both values.  (P8, docs/dll-rebuild/P8.md)"""
import bisect
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402

_FE = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3sim.json')
FUNC_EQ = __import__('json').load(open(_FE)) if os.path.exists(_FE) else {}
PAIRS = {}


def coverage(o, n, cov, t, same_ptr):
    """--coverage: the bytes of the original's initialized .rdata / .data (the raw part; the IAT counted as
    covered, it is check_dll's) that the compared items cover, and every uncovered range: its bytes, the code that
    refers into it, and where its content occurs in ours (a string / table found by content, or the operand of
    the same instruction of the referring function's twin)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    secs = [(s[0], s[1], s[1] + min(s[2], s[5])) for s in o.pe.sections if s[0] in ('.rdata', '.data')]
    for r in n.pe.relocs:
        REV_N.setdefault(n.pe.u32(r), []).append(r)
    # the PE structures (check_dll compares the imports by name; the load config holds the SafeSEH table):
    # the IAT, the load config + its handler table, and the import descriptors / INT / hint-name strings
    # (from the import directory to the end of .rdata's raw data)
    dd = o.pe.pe.OPTIONAL_HEADER.DATA_DIRECTORY
    base = o.pe.pe.OPTIONAL_HEADER.ImageBase
    pe_ranges = []
    rd_end = next(hi for nm, lo, hi in secs if nm == '.rdata')
    for d in dd:
        if not d.VirtualAddress or d.name.endswith('BASERELOC'):
            continue
        lo = base + d.VirtualAddress
        hi = rd_end if d.name.endswith('_IMPORT') else lo + d.Size
        pe_ranges.append((d.name[len('IMAGE_DIRECTORY_ENTRY_'):], lo, hi))
        if d.name.endswith('LOAD_CONFIG'):
            lc = o.pe.read(lo, d.Size)
            seh, cnt = struct.unpack_from('<II', lc, 0x40)
            pe_ranges.append(('SEH table', seh, seh + 4 * cnt))
    pe_bytes = 0
    for what, lo, hi in pe_ranges:
        print('PE structure %s %08x-%08x (%d bytes): left to check_dll' % (what, lo, hi, hi - lo))
        cov.append((lo, hi))
        pe_bytes += hi - lo
    covered = bytearray()
    total = got = 0
    refs = {}
    for r in o.pe.relocs:                       # references by relocated operand / pointer
        refs.setdefault(o.pe.u32(r), []).append(r)
    rk = sorted(refs)
    gaps = []
    for nm, lo, hi in secs:
        m = bytearray(hi - lo)
        for a, b in cov:
            for x in range(max(a, lo), min(b, hi)):
                m[x - lo] = 1
        total += hi - lo
        got += sum(m)
        x = lo
        while x < hi:
            if m[x - lo]:
                x += 1
                continue
            y = x
            while y < hi and not m[y - lo]:
                y += 1
            gaps.append((nm, x, y))
            x = y
    print('coverage: %d of %d bytes of the original\'s .rdata / .data (raw) covered (%.1f%%), %d ranges uncovered'
          % (got, total, 100.0 * got / total, len(gaps)))
    ndata = [(s[1], n.pe.read(s[1], min(s[2], s[5])) or b'') for s in n.pe.sections if s[0] in ('.rdata', '.data')]
    for nm, a, b in gaps:
        bo = o.pe.read(a, b - a) or b''
        if not bo.strip(b'\0'):
            print('  %s %08x-%08x %5d zero bytes (padding / alignment)' % (nm, a, b, b - a))
            continue
        i0 = bisect.bisect_left(rk, a)
        who = []
        for x in rk[i0:bisect.bisect_left(rk, b)]:
            for r in refs[x]:
                fn = o.pe.containing(r)[0]
                who.append('%s+%#x' % (sorted(fn)[0] if fn else '?%08x' % r, x - a))
        body = bo.strip(b'\0')
        hit = None
        if not any(a + k in o.pe.relocs for k in range(0, b - a)):
            pat = bo if (b - a) % 4 == 0 and a % 4 == 0 else body
            for lo, data in ndata:      # the same bytes (aligned like the original's) in ours
                k = data.find(pat)
                while k >= 0 and (lo + k) % 4 != a % 4:
                    k = data.find(pat, k + 1)
                if k >= 0:
                    hit = lo + k
                    break
        else:                           # a table of pointers (a vftable the reports did not name): our table
            hit = by_pointers(o, n, a, b, same_ptr)     # whose slots point to the same functions
        print('  %s %08x-%08x %5d bytes %s%s; refs: %s' % (
            nm, a, b, b - a, body[:40], ('; same content in ours at %08x' % hit) if hit else
            ('' if not any(a + k in o.pe.relocs for k in range(b - a)) else ' (pointers, no twin found)'),
            ', '.join(who[:4]) or 'none'))
        # pair by the referring code / data: the same offset in the referrer's twin (by name or pair)
        verdicts = set()
        for x in rk[i0:bisect.bisect_left(rk, b)]:
            for r in refs[x]:
                fn, off = o.pe.containing(r)
                start = r - off
                vn = PAIRS.get(start)
                if vn is None:
                    vn = next((n.by_name[f] for f in sorted(fn) if f in n.by_name), None)
                if vn is None or vn + off not in n.pe.relocs:
                    continue
                tn = n.pe.u32(vn + off) - (x - a)       # our counterpart of the range's start
                cmpd = compare_range(o, n, a, tn, b - a, same_ptr)
                verdicts.add('%08x via %s: %s' % (tn, sorted(fn)[0] if fn else '%08x' % start, cmpd))
        for v in sorted(verdicts)[:3]:
            print('      ours %s' % v)


def by_pointers(o, n, a, b, same_ptr):
    """Our address of a table equal to the original's [a, b) slot by slot (pointers by target), found through
    the first slot whose target is a named function: every place ours points to its twin, minus the slot."""
    for k in range(a, b - 3):
        if k not in o.pe.relocs:
            continue
        x = o.pe.u32(k)
        twins = [v for f in o.pe.names.get(x, ()) for v in [n.by_name.get(f)] if v]
        fe = FUNC_EQ.get('%08x' % x, {}).get('symbol')
        if fe in n.by_name:
            twins.append(n.by_name[fe])
        for xn in set(twins):
            for r in REV_N.get(xn, ()):
                an = r - (k - a)
                if compare_range(o, n, a, an, b - a, same_ptr) == 'same':
                    return an
    return None


REV_N = {}


def compare_range(o, n, a, an, size, same_ptr):
    """The original's [a, a+size) against ours at an: 'same' or the first difference."""
    bo, bn = o.pe.read(a, size) or b'', n.pe.read(an, size) or b''
    if len(bn) < size:
        return 'ours too short'
    i = 0
    while i < size:
        if a + i in o.pe.relocs or an + i in n.pe.relocs:
            xo, xn = struct.unpack_from('<I', bo, i)[0], struct.unpack_from('<I', bn, i)[0]
            if (a + i in o.pe.relocs) != (an + i in n.pe.relocs) or not same_ptr(xo, xn):
                return 'pointer at +%#x: %08x / %08x' % (i, xo, xn)
            i += 4
            continue
        if bo[i] != bn[i]:
            return 'bytes at +%#x: %r / %r' % (i, bo[i:i + 8], bn[i:i + 8])
        i += 1
    return 'same'


def main(argv):
    new_path = argv[0]
    verbose = '--all' in argv
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p8dc_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        n = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        pairs = {}
        pf = os.path.splitext(new_path)[0] + '.pairs.txt'
        if not os.path.exists(pf):
            import subprocess
            subprocess.run([sys.executable, os.path.join(HERE, 'pairs.py'), new_path, '--out', pf], check=True,
                           stdout=subprocess.DEVNULL)
        for line in open(pf):
            m = re.search(r'=([0-9a-f]{8}),([0-9a-f]{8})', line)
            if m:
                pairs[int(m.group(1), 16)] = int(m.group(2), 16)
        PAIRS.update(pairs)
        for va, names in list(o.pe.names.items()):
            if o.pe.is_code(va) or not o.in_image(va):
                continue
            for nm in names:
                if nm in n.by_name and not n.pe.is_code(n.by_name[nm]):
                    pairs.setdefault(va, n.by_name[nm])
        so = sorted(set(va for va in o.pe.names if o.in_image(va)) | set(pairs))
        sn = sorted(set(va for va in n.pe.names if n.in_image(va)) | set(pairs.values()))

        def ext(lst, va, side):
            i = bisect.bisect_right(lst, va)
            nxt = lst[i] if i < len(lst) else va + 0x1000
            sec = next(((lo, lo + sz) for _, lo, sz, _, _, _ in side.pe.sections if lo <= va < lo + sz), None)
            return min(nxt, va + 0x1000, sec[1] if sec else va)
        t = E.Translator(o, n)

        def same_ptr(xo, xn):
            if xo == xn and not o.in_image(xo):
                return True
            if pairs.get(xo) == xn:
                return True
            on, od = o.pe.containing(xo)
            nn, nd = n.pe.containing(xn)
            if od == nd and set(on) & set(nn):
                return True
            if t.orig_to_new(xo) == xn:
                return True
            ta, tb = o.pe.thunk_import(xo), n.pe.thunk_import(xn)
            if ta or tb:                    # vftable slots of imported methods: the same import thunk
                return bool(ta and tb and ta.lower() == tb.lower())
            if o.pe.is_code(xo) and n.pe.is_code(xn):
                if FUNC_EQ.get('%08x' % xo, {}).get('symbol') in n.pe.names.get(xn, ()):
                    return True
                import check_dll
                if check_dll.same_code(o.pe, xo, n.pe, xn):
                    return True
                return bool(set(o.pe.names.get(xo, ())) & set(n.pe.names.get(xn, ())))   # (by name: WEAK)
            lit = t.literal_to_new(xo)
            return lit is not None and lit == xn
        bad = 0
        cov = [(va, va + 4) for va, nms in o.pe.names.items() if any(x.startswith('__imp_') for x in nms)]
        for va in sorted(pairs):
            vn = pairs[va]
            size = min(ext(so, va, o) - va, ext(sn, vn, n) - vn)
            nm0 = sorted(n.pe.names.get(vn, ['']))[0]
            if nm0.startswith('__imp_'):    # the IAT: hint / name RVAs of the layout (imports: check_dll)
                continue
            m = re.match(r'__real@([0-9a-f]+)$', nm0)
            if m:                           # a float / double constant: its own size, not the neighbour's
                size = min(size, len(m.group(1)) // 2)
            if size <= 0:
                continue
            bo, bn = o.pe.read(va, size) or b'', n.pe.read(vn, size) or b''
            size = min(len(bo), len(bn))
            cov.append((va, va + size))
            diff = None
            i = 0
            while i < size:
                if va + i in o.pe.relocs or vn + i in n.pe.relocs:
                    if i + 4 <= size:
                        xo, xn = struct.unpack_from('<I', bo, i)[0], struct.unpack_from('<I', bn, i)[0]
                        if (va + i in o.pe.relocs) != (vn + i in n.pe.relocs) or not same_ptr(xo, xn):
                            diff = (i, xo, xn, 'pointer')
                            break
                    i += 4
                    continue
                if bo[i] != bn[i]:
                    j = i & ~3
                    diff = (i, struct.unpack_from('<I', bo, j)[0] if j + 4 <= size else bo[i],
                            struct.unpack_from('<I', bn, j)[0] if j + 4 <= size else bn[i], 'bytes')
                    break
                i += 1
            name = sorted(n.pe.names.get(vn, ['st_%08x' % va]))[0]
            if diff:
                bad += 1
                off, xo, xn, kind = diff
                print('DIFF %08x / %08x %s (%d bytes compared): %s at +%#x: original %08x, ours %08x' % (
                    va, vn, name, size, kind, off, xo, xn))
            elif verbose:
                print('same %08x / %08x %s (%d bytes)' % (va, vn, name, size))
        print('%d data items compared, %d differ' % (len(pairs), bad))
        if '--coverage' in argv:
            PAIRS.update(pairs)
            coverage(o, n, cov, t, same_ptr)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
