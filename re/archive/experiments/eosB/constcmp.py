r"""constcmp.py OUT [--image IMG,...] [--status MATCH|FUNCEQ|ALL] [--json F] [-v]: the float / double constants of
every annotated function, ours against the original's, for any image (end-of-stage-1 audit, EOS1_eosB.md).
Generalises re/experiments/p10sim/constcmp.py (P10, SH3Sim only, sets).

OUT is a build_all_dlls.py output directory (OUT\<image>\<dll> + .map).  The original (recipe `original`) is
read from a temporary COPY, as data.  Pairs: every function of the image's progress reports with a symbol
(or alias) our map names.  Constants of one function, each keyed by its VALUE (resolved from the bytes, never
from a __real@ name):
  * x87 / SSE memory operands at an absolute address in read-only data (dword = float, qword = double,
    tword = extended; fild / fiadd ... = integer), also through an index register (`tbl`: the 16 bytes at the
    displacement, a table);
  * fld1 / fldz / fldpi / fldl2e / fldl2t / fldlg2 / fldln2 (their values); ftst (a compare with 0.0);
  * 32-bit loads `mov r32, [abs]` / `push [abs]` from read-only data (a constant copied through an integer
    register: its bit pattern as a float);
  * float-like immediates (mov [mem] / mov r32 / push imm32, not relocated, |value| in [1e-6, 1e9]; a
    pair of stores to [X] and [X+4] in neighbouring instructions is also read as one double).
MATCH functions (same bytes, relocations masked) are compared position by position (the constant behind
each relocated operand); FUNC-EQ / DIFF functions as multisets of values.  A value present on one side only
is a VALUE flag; the same values with other use counts a COUNT flag.  For each one-sided value the tool says
where it is found on the other side (in a direct / second-level in-image callee: inlining; under the other
width: a float loaded as an equal double needs no flag at all, values compare exactly).  Every flag is
triaged by hand in EOS1_eosB.md; nothing is accepted here.
"""
import argparse
import collections
import json
import math
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402
import capstone  # noqa: E402
from capstone import x86 as X  # noqa: E402

SCN_WRITE = 0x80000000
FLDK = {'fld1': 1.0, 'fldz': 0.0, 'fldpi': math.pi, 'fldl2e': math.log2(math.e), 'fldl2t': math.log2(10.0),
        'fldlg2': math.log10(2.0), 'fldln2': math.log(2.0), 'ftst': 0.0}

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MD.detail = True


def ext80(b):
    m, se = struct.unpack('<QH', b)
    s, e = se >> 15, se & 0x7fff
    if e == 0x7fff:
        return float('nan')
    v = math.ldexp(m, e - 16383 - 63) if m else 0.0
    return -v if s else v


def readonly(side, a, n):
    s = side.pe.section_of(a)
    if not s or s[3] & SCN_WRITE:
        return None
    return side.pe.read(a, n)


def fkey(v, raw):
    """value key: exact value; NaN by its bits"""
    if isinstance(v, float) and v != v:
        return 'nan:' + raw.hex()
    return v


def plausible_f(u):
    f = struct.unpack('<f', struct.pack('<I', u))[0]
    return f == f and f != 0 and 1e-6 <= abs(f) <= 1e9, f


def mem_op(ins):
    for op in ins.operands:
        if op.type == X.X86_OP_MEM:
            return op
    return None


def consts(side, va, end, relocs):
    """[(pos, kind, key, text)] in instruction order (pos = offset in the function)"""
    code = side.pe.read(va, end - va) or b''
    out = []
    prev_imm = None                                       # (index, base, disp, u32) of the last imm store
    insns = list(MD.disasm(code, va))
    for i, ins in enumerate(insns):
        mn = ins.mnemonic
        if mn == 'int3':
            break
        pos = ins.address - va
        if mn in FLDK:
            out.append((pos, 'x87k', FLDK[mn], mn))
            continue
        op = mem_op(ins)
        isfp = mn.startswith('f') or mn.endswith(('ss', 'sd')) or mn.startswith(('cvt', 'comis', 'ucomis'))
        if op is not None and op.mem.base == 0 and op.mem.segment == 0:
            a = op.mem.disp & 0xffffffff
            n = op.size
            if isfp and n in (2, 4, 8, 10):
                if op.mem.index == 0:
                    b = readonly(side, a, n)
                    if b is None:
                        continue
                    if mn.startswith('fi'):
                        v = int.from_bytes(b, 'little', signed=True)
                        out.append((pos, 'i%d' % (8 * n), float(v), '%s %d' % (mn, v)))
                    elif n == 4:
                        v = struct.unpack('<f', b)[0]
                        out.append((pos, 'f', fkey(v, b), '%s %r (%s)' % (mn, v, b[::-1].hex())))
                    elif n == 8:
                        v = struct.unpack('<d', b)[0]
                        out.append((pos, 'd', fkey(v, b), '%s %r (%s)' % (mn, v, b[::-1].hex())))
                    elif n == 10:
                        v = ext80(b)
                        out.append((pos, 't', fkey(v, b), '%s %r (%s)' % (mn, v, b[::-1].hex())))
                else:
                    b = readonly(side, a, 16)
                    if b is not None:
                        out.append((pos, 'tbl%d' % n, 'tbl:' + b.hex(), '%s table %s' % (mn, b.hex())))
                continue
            if not isfp and n == 4 and op.mem.index == 0 and (
                    (mn == 'mov' and ins.operands[0].type == X.X86_OP_REG) or mn == 'push'):
                b = readonly(side, a, 4)
                if b is not None:
                    u = struct.unpack('<I', b)[0]
                    ok, f = plausible_f(u)
                    if ok:
                        out.append((pos, 'm', f, '%s ->%r (%08x)' % (mn, f, u)))
                continue
        # immediates
        if mn in ('mov', 'push') and ins.operands and ins.operands[-1].type == X.X86_OP_IMM:
            imm_off = ins.size - 4
            if ins.size < 5 or any((ins.address + imm_off + d) in relocs for d in range(-3, 4)):
                prev_imm = None
                continue
            u = ins.operands[-1].imm & 0xffffffff
            if ins.operands[-1].size != 4 and mn == 'push':
                continue
            dst = ins.operands[0]
            if mn == 'mov' and dst.type == X.X86_OP_MEM:
                me = (i, dst.mem.base, dst.mem.index, dst.mem.disp, u)
                if prev_imm and i - prev_imm[0] <= 3 and prev_imm[1:3] == me[1:3] and \
                        abs(prev_imm[3] - me[3]) == 4:
                    lo, hi = (prev_imm[4], u) if prev_imm[3] < me[3] else (u, prev_imm[4])
                    d = struct.unpack('<d', struct.pack('<II', lo, hi))[0]
                    if d == d and d != 0 and 1e-6 <= abs(d) <= 1e12:
                        out.append((pos, 'imm64', d, 'mov pair -> double %r (%08x%08x)' % (d, hi, lo)))
                prev_imm = me
            ok, f = plausible_f(u)
            if ok:
                out.append((pos, 'imm', f, '%s %s imm %r (%08x)' % (mn, ins.op_str.split(',')[0], f, u)))
    return out


def callees(side, va, end):
    code = side.pe.read(va, end - va) or b''
    out = []
    for ins in MD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        if ins.mnemonic in ('call', 'jmp') and ins.operands and ins.operands[0].type == X.X86_OP_IMM:
            t = ins.operands[0].imm & 0xffffffff
            if side.pe.is_code(t) and not (va <= t < end):
                out.append(t)
    return out


def values(cs):
    return collections.Counter(k for _, kind, k, _ in cs if not kind.startswith('imm64'))


class Img:
    def __init__(self, image, out, tmp):
        r = dll_recipes.RECIPES[image]
        src = r['original']
        dll = os.path.basename(src)
        copy = os.path.join(tmp, dll)
        shutil.copyfile(src, copy)
        self.image = image
        self.o = E.Side('original', copy, image=image)
        newp = os.path.join(out, image, dll)
        self.n = E.Side('new', newp, map_path=os.path.splitext(newp)[0] + '.map')
        self.orel, self.nrel = self.o.pe.relocs, self.n.pe.relocs
        self._cc = {}
        fe = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', image + '.json')
        self.funceq = {k.lower(): v for k, v in json.load(open(fe)).items()} if os.path.exists(fe) else {}
        self.byobj = collections.defaultdict(dict)       # name -> {object basename (lower): va}
        import re
        for line in open(os.path.splitext(newp)[0] + '.map', encoding='latin1'):
            m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$', line, re.I)
            if m:
                obj = m.group(3).split(':')[-1].lower()
                self.byobj[m.group(1)][os.path.splitext(obj)[0]] = int(m.group(2), 16)

    def our_va(self, names, tu):
        stem = os.path.splitext(os.path.basename(tu or ''))[0].lower()
        for x in names:
            if x and len(self.byobj.get(x, ())) > 1 and stem in self.byobj[x]:
                return self.byobj[x][stem]
        return next((self.n.by_name[x] for x in names if x and x in self.n.by_name), None)

    def cs(self, side, va, end=None):
        k = (side.label, va)
        if k not in self._cc:
            end = end or side.extent(va)
            self._cc[k] = (consts(side, va, end, side.pe.relocs), end)
        return self._cc[k]

    def reach_values(self, side, va, end, depth=2):
        """values in the in-image callees of va (depth levels)"""
        seen, front, vals = {va}, [(va, end)], collections.Counter()
        for _ in range(depth):
            nxt = []
            for f, e in front:
                for t in callees(side, f, e):
                    if t in seen:
                        continue
                    seen.add(t)
                    c, te = self.cs(side, t)
                    vals.update(values(c))
                    nxt.append((t, te))
            front = nxt
        return vals


def compare(img, f, status_filter, verbose):
    names = [f.get('symbol')] + list(f.get('aliases') or [])
    rec = img.funceq.get(f['address'].lower())
    if rec and rec.get('symbol'):
        names = [rec['symbol']] + [x for x in names if x != rec['symbol']]   # the pair the proof compared
    nva = img.our_va(names, f.get('_tu'))
    ova = int(f['address'], 16)
    st = f['status']
    if nva is None:
        oend = ova + f['size'] if f.get('size') else img.o.extent(ova)
        co, _ = img.cs(img.o, ova, oend)
        return {'status': st, 'skip': 'not in our map; original has %d constants %s' % (
            len(co), [t for _, _, _, t in co][:6])}
    oend = ova + f['size'] if (f.get('size') and st == 'MATCH') else img.o.extent(ova)   # a DIFF report's size is ours
    co, _ = img.cs(img.o, ova, oend)
    if st == 'MATCH':
        cn, _ = img.cs(img.n, nva, nva + (oend - ova))
        a = {p: (k, kk, t) for p, k, kk, t in co}
        b = {p: (k, kk, t) for p, k, kk, t in cn}
        bad = []
        for p in sorted(set(a) | set(b)):
            x, y = a.get(p), b.get(p)
            if x is None or y is None or (x[1] != y[1] and not (x[1] != x[1] and y[1] != y[1])):
                bad.append({'pos': p, 'original': x and x[2], 'ours': y and y[2]})
        return {'status': st, 'n': len(co), 'match_pos_diffs': bad} if bad else {'status': st, 'n': len(co)}
    nend = img.n.extent(nva)
    cn, _ = img.cs(img.n, nva, nend)
    vo, vn = values(co), values(cn)
    res = {'status': st, 'n': len(co), 'n_ours': len(cn)}
    if vo == vn:
        return res
    only_o = sorted(set(vo) - set(vn), key=str)
    only_n = sorted(set(vn) - set(vo), key=str)
    cnt = sorted((k for k in set(vo) & set(vn) if vo[k] != vn[k]), key=str)
    txt = {}
    for _, kind, k, t in co + cn:
        txt.setdefault(str(k), set()).add('%s:%s' % (kind, t))
    ro = img.reach_values(img.o, ova, oend) if (only_n or cnt) else collections.Counter()
    rn = img.reach_values(img.n, nva, nend) if (only_o or cnt) else collections.Counter()
    res['value_only_original'] = [{'v': str(k), 'count': vo[k], 'forms': sorted(txt[str(k)]),
                                   'in_our_callees': rn.get(k, 0)} for k in only_o]
    res['value_only_ours'] = [{'v': str(k), 'count': vn[k], 'forms': sorted(txt[str(k)]),
                               'in_orig_callees': ro.get(k, 0)} for k in only_n]
    res['count_diff'] = [{'v': str(k), 'original': vo[k], 'ours': vn[k], 'forms': sorted(txt[str(k)]),
                          'in_orig_callees': ro.get(k, 0), 'in_our_callees': rn.get(k, 0)} for k in cnt]
    return res


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--image', default='')
    ap.add_argument('--status', default='ALL')
    ap.add_argument('--addr', default='')
    ap.add_argument('--json', default=None)
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args(argv)
    images = a.image.split(',') if a.image else list(dll_recipes.RECIPES)
    want = set(x.lower() for x in a.addr.split(',') if x)
    tmp = tempfile.mkdtemp(prefix='eosBcc_')
    allres = {}
    tot = collections.Counter()
    try:
        for image in images:
            img = Img(image, a.out, tmp)
            res = {}
            for p, rep in progress.select_reports(image):
                for f in rep['functions']:
                    if f['status'] not in ('MATCH', 'DIFF') or not f.get('symbol'):
                        continue
                    if a.status == 'MATCH' and f['status'] != 'MATCH':
                        continue
                    if a.status == 'FUNCEQ' and f['status'] == 'MATCH':
                        continue
                    if want and f['address'].lower() not in want:
                        continue
                    f = dict(f, _tu=rep.get('tu'))
                    r = compare(img, f, a.status, a.v)
                    r['symbol'] = f['symbol']
                    res[f['address']] = r
            c = collections.Counter()
            for addr, r in sorted(res.items()):
                c[r['status']] += 1
                c['consts'] += r.get('n', 0)
                if 'skip' in r:
                    c['skip'] += 1
                    print('%s %s %s SKIP %s' % (image, addr, r['symbol'][:60], r['skip']))
                if r.get('match_pos_diffs'):
                    c['MATCH flagged'] += 1
                    print('%s %s %s MATCH-POS %s' % (image, addr, r['symbol'][:60], r['match_pos_diffs']))
                if r.get('value_only_original') or r.get('value_only_ours'):
                    c['VALUE flagged'] += 1
                    print('%s %s %s VALUE\n    original only %s\n    ours only     %s' % (
                        image, addr, r['symbol'][:70],
                        [(x['v'], x['forms'], 'callee:%d' % x['in_our_callees']) for x in r['value_only_original']],
                        [(x['v'], x['forms'], 'callee:%d' % x['in_orig_callees']) for x in r['value_only_ours']]))
                elif r.get('count_diff'):
                    c['COUNT flagged'] += 1
                    if a.v:
                        print('%s %s %s COUNT %s' % (image, addr, r['symbol'][:70],
                                                     [(x['v'], x['original'], x['ours']) for x in r['count_diff']]))
            print('== %s: %s' % (image, dict(c)))
            tot.update(c)
            allres[image] = res
        print('== all: %s' % dict(tot))
        if a.json:
            json.dump(allres, open(a.json, 'w'), indent=1)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
