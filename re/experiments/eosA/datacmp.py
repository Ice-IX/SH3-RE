r"""datacmp.py [--out OUT] [--cc CCDIR] [--only K1,K2] [--json F] [-v] [--gaps N]: every initialized data object
of every image compared with the original (end of stage 1, eosA; generalises p8sim/datacmp.py, SH3Sim's).

Pairs (original va -> our va), by evidence that does not depend on the reports' inferred names:
 1. the data operands of every function pair callcheck decided (callcheck --json in CCDIR): a MATCH function's
    relocated dwords at the same offsets; a FUNC-EQ function's instruction streams aligned (difflib on mnemonic +
    operand shape, relocated values masked) and the data operands of aligned instructions voted; a pair is kept
    when it has the majority of the votes of its original address and of its our address;
 2. the closure through data: the relocated dwords at the same offsets of two paired objects (vftables -> RTTI,
    string / function tables, pointers to other statics);
 3. the original's annotation names (re/progress symbols, callcheck's Checker) that our map has.
Each pair is compared from its start to the nearer of the next boundary on either side (a pair start, a name, an
address a relocation points to; at most 4 KB, not past the section's raw data): bytes equal, relocated dwords on
both sides at the same offsets with targets that pair (the pair table, or callcheck's resolution: the same
import, code by pin / whole-function walk, data by content).  .bss compares nothing (zero to zero).

--coverage (default on): the bytes of the original's initialized .rdata / .data (raw data; the IAT, the import
directory / INT / hint-name strings, the load config + SafeSEH table, the debug directory and the export directory
left to check_dll) that the compared pairs cover, and every uncovered range with its referrers, a content match in
ours and a pointer-table twin; --gaps N prints at most N per image (default all).
"""
import argparse
import bisect
import collections
import difflib
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402
from eoscommon import C  # noqa: E402

MD = C.MD


def is_data(side, va):
    return side.in_image(va) and not side.pe.is_code(va) and not side.imp(va)


def indexed(ops):
    m = re.search(r'\[([^\]]*)\]', ops)
    return bool(m and re.search(r'\be[a-ds][xip]\b|\be[sd]i\b|\b[a-d]x\b', m.group(1)))


def reloc_votes(side_o, side_n, vo, vn, n, votes, w=1):
    """votes of two byte-identical code ranges: relocated data dwords at the same offsets, indexed operands
    excluded"""
    ins = {}
    for o, sz, mn, rf, tgt, ops in C.decode(side_n, vn, n):
        for k in range(o, o + sz):
            ins[k] = ops
    for off in side_n.relocs_in(vn, n):
        if indexed(ins.get(off, '')):
            continue
        a, b = side_o.pe.u32(vo + off), side_n.pe.u32(vn + off)
        if a is not None and b is not None and is_data(side_o, a) and is_data(side_n, b):
            votes[a][b] += w


def stream(side, va, n):
    out = []
    for o, sz, mn, rf, tgt, ops in C.decode(side, va, n):
        datas = []
        txt = ops
        for k in range(sz):
            a = va + o + k
            if a in side.pe.relocs:
                v = side.pe.u32(a)
                txt = re.sub(r'0x0*%x\b' % v, 'R', txt)
                if is_data(side, v):
                    # (an indexed operand's displacement may be a biased table base inside another object:
                    # no pair from it)
                    datas.append(None if indexed(ops) else v)
        if rf is not None or mn.startswith('j') or mn == 'call':
            txt = 'T'
        out.append(((mn, txt), datas))
    return out


class Image:
    def __init__(self, key, out, ccdir, tmp):
        self.key = key
        self.ck = ck = EC.open_checker(key, out, tmp)
        self.O, self.N = ck.O, ck.N
        votes = collections.defaultdict(collections.Counter)
        self.npairs_fn = 0
        # callcheck's own run (in process): its memo then holds every code pair it walked (CRT, EH funclets,
        # thunks, compiler-generated code) and every data pair it compared
        addrs = sorted(va for va, s in ck.status.items() if s in ('MATCH', 'FUNC-EQ'))
        addrs.sort(key=lambda va: (ck.status[va] != 'MATCH', va))
        for va in addrs:
            try:
                ck.check_function(va)
            except Exception:       # noqa: BLE001
                pass
        ck.check_exports()
        try:
            C.coverage(ck)          # (walks the original's unbound function starts against twins of ours)
        except Exception:           # noqa: BLE001
            pass
        # the entry points (the statically linked CRT startup: _DllMainCRTStartup, its SEH scope table, the
        # initializer tables)
        eo = self.O.pe.pe.OPTIONAL_HEADER.AddressOfEntryPoint + self.O.pe.pe.OPTIONAL_HEADER.ImageBase
        en = self.N.pe.pe.OPTIONAL_HEADER.AddressOfEntryPoint + self.N.pe.pe.OPTIONAL_HEADER.ImageBase
        self.entry = ck.walk(eo, en, C.code_extent(self.N, en))
        walked = []
        for k, r in list(ck.memo.items()):
            if r[0] != 'OK':
                continue
            if k[0] == 'c':
                walked.append((k[1], k[2]))
            elif k[0] == 'd' and is_data(self.O, k[1]) and is_data(self.N, k[2]) and \
                    r[1] not in ('rdata-biased', 'rebased', 'table-rebased', 'rdata4'):
                votes[k[1]][k[2]] += 3
        for vo, vn in walked:
            reloc_votes(self.O, self.N, vo, vn, ck.size.get(vo) or C.code_extent(self.N, vn), votes)
        for ova, nva, sym, st, mode in EC.cc_pairs(key, ccdir):
            self.npairs_fn += 1
            so = EC.orig_extent(ck, ova, st)
            if st == 'MATCH' and mode == 'aligned':
                reloc_votes(self.O, self.N, ova, nva, so, votes)
                continue
            sn = C.code_extent(self.N, nva)
            A, B = stream(self.O, ova, so), stream(self.N, nva, sn)
            sm = difflib.SequenceMatcher(None, [x[0] for x in A], [x[0] for x in B], autojunk=False)
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                if tag == 'equal' or (tag == 'replace' and i2 - i1 == j2 - j1):
                    for k in range(i2 - i1):
                        da, db = A[i1 + k][1], B[j1 + k][1]
                        if len(da) == len(db):
                            for x, y in zip(da, db):
                                if x is not None and y is not None:
                                    votes[x][y] += 1
        back = collections.defaultdict(collections.Counter)
        for a, c in votes.items():
            for b, n in c.items():
                back[b][a] += n
        self.pairs = {}
        self.why = {}
        for a, c in votes.items():
            b, n = c.most_common(1)[0]
            if n * 2 <= sum(c.values()) or back[b].most_common(1)[0][0] != a:
                continue
            if C.is_writable(self.O.pe, a) != C.is_writable(self.N.pe, b):
                continue
            self.pairs[a] = b
            self.why[a] = 'code'
        # annotation names (callcheck's Checker names the original by the annotations only)
        for va, names in self.O.pe.names.items():
            if va in self.pairs or not is_data(self.O, va):
                continue
            for nm in names:
                b = self.N.by_name.get(nm)
                if b is not None and is_data(self.N, b):
                    self.pairs[va] = b
                    self.why[va] = 'name'
                    break
        self.bo = sorted(set(self.pairs) | set(self.O.refs) | {v for v in self.O.pe.names if is_data(self.O, v)})
        self.bn = sorted(set(self.pairs.values()) | set(self.N.refs) |
                         {v for v in self.N.pe.names if is_data(self.N, v)})

    def ext(self, side, lst, va):
        i = bisect.bisect_right(lst, va)
        nxt = lst[i] if i < len(lst) else va + 0x1000
        s = side.pe.section_of(va)
        end = s[1] + min(s[2], s[5]) if s else va
        return max(0, min(nxt, va + 0x1000, end) - va)

    _relax = False
    relaxed = 0

    def same_ptr(self, xo, xn):
        if self.pairs.get(xo) == xn:
            return True
        if self._relax and self.O.pe.is_code(xo) and self.N.pe.is_code(xn):
            return self.ck.walk(xo, xn)[0] == 'OK'
        if not (self.O.in_image(xo) and self.N.in_image(xn)):
            return xo == xn
        try:
            r = self.ck.resolve(xo, xn, 0, 0, 0, 0, None)
        except Exception:       # noqa: BLE001
            return False
        return r[0] == 'OK'

    def compare(self, a, b, size):
        bo, bn = self.O.pe.read(a, size) or b'', self.N.pe.read(b, size) or b''
        size = min(size, len(bo), len(bn))
        i = 0
        while i < size:
            ro, rn = a + i in self.O.pe.relocs, b + i in self.N.pe.relocs
            if ro or rn:
                if i + 4 > size:
                    return size, None
                xo, xn = struct.unpack_from('<I', bo, i)[0], struct.unpack_from('<I', bn, i)[0]
                if ro != rn or not self.same_ptr(xo, xn):
                    return size, ('pointer', i, xo, xn)
                if is_data(self.O, xo) and is_data(self.N, xn) and xo not in self.pairs:
                    self.newpairs.append((xo, xn))
                i += 4
                continue
            if bo[i] != bn[i]:
                j = i & ~3
                return size, ('bytes', i, bo[j:j + 8].hex(), bn[j:j + 8].hex())
            i += 1
        return size, None

    def run(self):
        self.results = {}
        self.cut = 0
        todo = sorted(self.pairs)
        seen = set()
        while todo:
            self.newpairs = []
            for a in todo:
                if a in seen:
                    continue
                seen.add(a)
                b = self.pairs[a]
                size = min(self.ext(self.O, self.bo, a), self.ext(self.N, self.bn, b))
                if size <= 0:
                    continue
                if not C.is_writable(self.O.pe, a) or a < self.raw_end(self.O, a):
                    n, d = self.compare(a, b, size)
                    if d is not None and d[1] >= 4 and self.boundary(a + (d[1] & ~3), b + (d[1] & ~3)):
                        # equal up to a boundary of either side (an unnamed neighbour that follows on one side
                        # only): the object ends there; the rest stays uncovered for the gap review
                        n, d = d[1] & ~3, None
                        self.cut += 1
                    self.results[a] = (b, n, d)
            todo = []
            for xo, xn in self.newpairs:        # 2. the closure through data pointers
                if xo not in self.pairs:
                    self.pairs[xo] = xn
                    self.why[xo] = 'data'
                    todo.append(xo)
            if todo:
                self.bo = sorted(set(self.bo) | set(todo))
                self.bn = sorted(set(self.bn) | {self.pairs[x] for x in todo})
        return self.results

    def boundary(self, xo, xn):
        """an object boundary at xo (original: a relocation target / pair / annotation name) or at xn (ours: the
        same, or a map name)"""
        if not hasattr(self, '_bos'):
            self._bos, self._bns = set(self.O.refs) | set(self.pairs), set(self.N.refs) | set(self.N.pe.names)
        return xo in self._bos or xn in self._bns

    def raw_end(self, side, va):
        s = side.pe.section_of(va)
        return s[1] + min(s[2], s[5]) if s else va

    # ------------------------------------------------------------------ coverage
    def pe_ranges(self):
        pe = self.O.pe.pe
        base = pe.OPTIONAL_HEADER.ImageBase
        out = []
        secs = {s[0]: s for s in self.O.pe.sections}
        for d in pe.OPTIONAL_HEADER.DATA_DIRECTORY:
            if not d.VirtualAddress or d.name.endswith(('BASERELOC', 'RESOURCE')):
                continue
            lo = base + d.VirtualAddress
            hi = lo + d.Size
            if d.name.endswith('_IMPORT'):
                # the import descriptors, INT and hint / name strings follow the directory to the end of the
                # section's raw data in VC7.1 images
                s = self.O.pe.section_of(lo)
                hi = s[1] + min(s[2], s[5]) if s else hi
            out.append((d.name[len('IMAGE_DIRECTORY_ENTRY_'):], lo, hi))
            if d.name.endswith('LOAD_CONFIG') and d.Size >= 0x48:
                lc = self.O.pe.read(lo, 0x48)
                seh, cnt = struct.unpack_from('<II', lc, 0x40)
                if seh and cnt:
                    out.append(('SafeSEH table', seh, seh + 4 * cnt))
            if d.name.endswith('_DEBUG'):
                for k in range(d.Size // 28):
                    ent = self.O.pe.read(lo + 28 * k, 28)
                    sz, rva = struct.unpack_from('<II', ent, 16)
                    if rva:
                        out.append(('debug data', base + rva, base + rva + sz))
        return out

    def coverage(self, maxgaps, verbose):
        secs = [(s[0], s[1], s[1] + min(s[2], s[5])) for s in self.O.pe.sections
                if s[0] in ('.rdata', '.data') and min(s[2], s[5])]
        total = sum(hi - lo for nm, lo, hi in secs)
        cov = bytearray()
        mask = {nm: bytearray(hi - lo) for nm, lo, hi in secs}

        def mark(a, b, v):
            for nm, lo, hi in secs:
                for x in range(max(a, lo), min(b, hi)):
                    if not mask[nm][x - lo]:
                        mask[nm][x - lo] = v
        pe_bytes = 0
        for what, lo, hi in self.pe_ranges():
            for nm, slo, shi in secs:
                pe_bytes += max(0, min(hi, shi) - max(lo, slo))
            mark(lo, hi, 2)
        pe_bytes = sum(m.count(2) for m in mask.values())
        for a, (b, n, d) in self.results.items():
            mark(a, a + n, 1)
        got = sum(m.count(1) for m in mask.values())
        nz_tot = nz_got = 0             # the same over the non-zero bytes only (zero padding inflates both)
        for nm, lo, hi in secs:
            raw = self.O.pe.read(lo, hi - lo) or b''
            m = mask[nm]
            for i, ch in enumerate(raw):
                if ch and m[i] != 2:
                    nz_tot += 1
                    nz_got += m[i] == 1
        gaps = []
        for nm, lo, hi in secs:
            m = mask[nm]
            x = lo
            while x < hi:
                if m[x - lo]:
                    x += 1
                    continue
                y = x
                while y < hi and not m[y - lo]:
                    y += 1
                # split at the addresses relocations point to (adjacent tables: a vftable per base class)
                cuts = [c for c in self.O.refs if x < c < y]
                for p, q in zip([x] + cuts, cuts + [y]):
                    gaps.append((nm, p, q))
                x = y
        refs = collections.defaultdict(list)
        for r in self.O.pe.relocs:
            v = self.O.pe.u32(r)
            if v is not None:
                refs[v].append(r)
        rk = sorted(refs)
        ndata = [(s[1], self.N.pe.read(s[1], min(s[2], s[5])) or b'') for s in self.N.pe.sections
                 if s[0] in ('.rdata', '.data')]
        zero = sum(1 for nm, a, b in gaps if not (self.O.pe.read(a, b - a) or b'').strip(b'\0'))
        zbytes = sum(b - a for nm, a, b in gaps if not (self.O.pe.read(a, b - a) or b'').strip(b'\0'))
        out = {'total': total, 'pe': pe_bytes, 'covered': got, 'nz_total': nz_tot, 'nz_covered': nz_got,
               'gaps': len(gaps), 'zero_gaps': zero,
               'zero_bytes': zbytes, 'nonzero': []}
        for nm, a, b in gaps:
            bo = self.O.pe.read(a, b - a) or b''
            if not bo.strip(b'\0'):
                continue
            i0 = bisect.bisect_left(rk, a)
            who = []
            for x in rk[i0:bisect.bisect_left(rk, b)]:
                for r in refs[x]:
                    who.append('%s+%#x' % (self.ck.oname(r)[:60], x - a))
            hasrel = any(a + k in self.O.pe.relocs for k in range(b - a))
            hit = None
            if not hasrel:
                body = bo.strip(b'\0')
                pat = bo if (b - a) % 4 == 0 and a % 4 == 0 else body
                for lo, data in ndata:
                    k = data.find(pat)
                    while k >= 0 and (lo + k) % 4 != a % 4 and pat is bo:
                        k = data.find(pat, k + 1)
                    if k >= 0:
                        hit = lo + k + (bo.index(body[:1]) if pat is body else 0)
                        break
            else:
                hit = self.by_pointers(a, b)
            out['nonzero'].append({'sec': nm, 'lo': '%08x' % a, 'hi': '%08x' % b, 'size': b - a,
                                   'bytes': bo[:48].hex(), 'text': re.sub(rb'[^ -~]', b'.', bo[:60]).decode(),
                                   'relocs': hasrel, 'refs': who[:6], 'ours': '%08x' % hit if hit else None})
        return out

    def by_pointers(self, a, b):
        """our table equal to the original's [a, b) slot by slot (pointers by target): found through every place
        ours holds a pointer that pairs with the original's first relocated dword"""
        k0 = next((k for k in range(a, b - 3) if k in self.O.pe.relocs), None)
        if k0 is None:
            return None
        raw = self.O.pe.read(a, b - a) or b''
        while b - a > 4 and raw[b - a - 4:b - a] == b'\0\0\0\0' and b - 4 not in self.O.pe.relocs:
            b -= 4              # (trailing alignment padding: our neighbour may follow directly)
        x = self.O.pe.u32(k0)
        rev = getattr(self, '_rev', None)
        if rev is None:
            rev = self._rev = collections.defaultdict(list)
            for r in self.N.pe.relocs:
                rev[self.N.pe.u32(r)].append(r)
        cands = set()
        for nm in self.O.pe.names.get(x, ()):
            if nm in self.N.by_name:
                cands.add(self.N.by_name[nm])
        if x in self.pairs:
            cands.add(self.pairs[x])
        for vn, n in [(self.ck.N.by_name.get(n), n) for n in self.ck.syms.get(x, ())]:
            if vn:
                cands.add(vn)
        for xn in cands:
            for r in rev.get(xn, ()):
                an = r - (k0 - a)
                self.newpairs = []
                n, d = self.compare(a, an, b - a)
                if d is None and n == b - a:
                    return an
        # relaxed: code slots compared by a whole-function walk alone, ignoring the annotation pins (the
        # message classes' ??_G / ??_E / dtor annotations that sit on the other of two byte-identical twins,
        # CALLCHECK.md "Twins"); our candidate tables are every place ours points to code the first slot walks to
        # by content with the relocated dwords masked (a table only an indexed / biased operand refers to), then
        # every pointer verified
        pat = self.O.masked(a, min(b - a, 64))
        if pat.strip(b'\0'):
            for s in self.N.pe.sections:
                if s[0] not in ('.rdata', '.data'):
                    continue
                lo, n = s[1], min(s[2], s[5])
                hc = self.__dict__.setdefault('_hay', {})
                if lo not in hc:
                    hc[lo] = self.N.masked(lo, n)
                hay = hc[lo]
                k = hay.find(pat)
                while k >= 0:
                    if (lo + k) % 4 == a % 4:
                        self.newpairs = []
                        n2, d = self.compare(a, lo + k, b - a)
                        if d is None and n2 == b - a:
                            return lo + k
                    k = hay.find(pat, k + 1)
        if not self.O.pe.is_code(x):
            return None
        self._relax = True
        try:
            for xn in sorted(v for v in rev if v is not None and self.N.pe.is_code(v)):
                if self.ck.walk(x, xn)[0] != 'OK':
                    continue
                for r in rev[xn]:
                    if self.N.pe.is_code(r):
                        continue
                    an = r - (k0 - a)
                    self.newpairs = []
                    n, d = self.compare(a, an, b - a)
                    if d is None and n == b - a:
                        self.relaxed += 1
                        return an
        finally:
            self._relax = False
        return None


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=EC.OUT_DEFAULT)
    ap.add_argument('--cc', default=EC.CC_DEFAULT)
    ap.add_argument('--only', default='')
    ap.add_argument('--json')
    ap.add_argument('--gaps', type=int, default=-1)
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args(argv)
    keys = [k for k in a.only.split(',') if k] or EC.KEYS
    allres = {}
    for key in keys:
        tmp = EC.Tmp()
        try:
            im = Image(key, a.out, a.cc, tmp)
            res = im.run()
            ndiff = 0
            for va in sorted(res):
                b, n, d = res[va]
                if d:
                    ndiff += 1
                    print('DIFF %s %08x / %08x %s [%s] (%d bytes compared): %s at +%#x: original %s, ours %s' % (
                        key, va, b, im.ck.nname(b)[:70], im.why.get(va), n, d[0], d[1],
                        d[2] if isinstance(d[2], str) else '%08x' % d[2],
                        d[3] if isinstance(d[3], str) else '%08x' % d[3]))
                elif a.v:
                    print('same %s %08x / %08x %s (%d)' % (key, va, b, im.ck.nname(b)[:70], n))
            cov = im.coverage(a.gaps, a.v)
            byw = collections.Counter(im.why.values())
            print('SUMMARY %s: %d function pairs; %d data pairs (%s); %d compared, %d differ; coverage of the '
                  'original\'s .rdata/.data raw bytes: %d of %d compared (%.1f%%; non-zero bytes %d of %d, %.1f%%), '
                  '%d PE structures (check_dll), %d uncovered in %d ranges (%d zero ranges, %d bytes; %d non-zero '
                  'ranges, %d bytes); entry point walk %s; %d compares cut at a one-sided boundary' % (
                      key, im.npairs_fn, len(im.pairs), ', '.join('%s %d' % kv for kv in sorted(byw.items())),
                      len(res), ndiff, cov['covered'], cov['total'] - cov['pe'],
                      100.0 * cov['covered'] / max(1, cov['total'] - cov['pe']), cov['nz_covered'], cov['nz_total'],
                      100.0 * cov['nz_covered'] / max(1, cov['nz_total']), cov['pe'],
                      cov['total'] - cov['pe'] - cov['covered'], cov['gaps'], cov['zero_gaps'], cov['zero_bytes'],
                      len(cov['nonzero']), sum(g['size'] for g in cov['nonzero']), im.entry[0], im.cut))
            for g in cov['nonzero'][:a.gaps if a.gaps >= 0 else None]:
                print('  GAP %s %s %s-%s %5d bytes%s ours %s refs %s  |%s|' % (
                    key, g['sec'], g['lo'], g['hi'], g['size'], ' (pointers)' if g['relocs'] else '',
                    g['ours'] or '-', ', '.join(g['refs']) or 'none', g['text'][:48]))
            sys.stdout.flush()
            allres[key] = {'diffs': [(('%08x' % va), '%08x' % r[0], r[1], r[2]) for va, r in res.items() if r[2]],
                           'pairs': len(im.pairs), 'compared': len(res), 'coverage': cov}
        finally:
            tmp.close()
    if a.json:
        json.dump(allres, open(a.json, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
