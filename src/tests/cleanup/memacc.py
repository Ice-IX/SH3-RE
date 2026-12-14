"""memacc.py BEFORE_DIR AFTER_DIR IMAGE V1LOG (v1_compare.py --show 1000 output): per V1-changed function, the global stores (multiset, in order) and
the set of global reads, before against after; gameinfo.cpp's group (g_zoneGaugeIdx .. g_nbCareer) as GI+offset.
--by-symbol: every global by symbol + offset (when the group's layout changed); --alias OLD+OFF=NEW (repeatable): in
the BEFORE image, OLD+x for x >= OFF is NEW+(x-OFF) (an object split into two).  Symbols by their map names."""
import sys, os, re, bisect, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone, v1_compare as v
from capstone import x86
bdir, adir, name, log = sys.argv[1:5]
BYSYM = '--by-symbol' in sys.argv
ALIAS = []
for i, a in enumerate(sys.argv):
    if a == '--alias':
        old, new = sys.argv[i + 1].split('=')
        o, off = old.rsplit('+', 1)
        ALIAS.append((o, int(off, 16), new))
changed = [l.split()[1] for l in open(log, encoding='latin-1') if l.startswith('    changed ')]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
def setup(d, before=False):
    img = v.Image(os.path.join(d, name))
    syms = sorted(img.syms)
    rv = [r for r, _ in syms]
    g0 = next(r for r, n in syms if n == '?g_zoneGaugeIdx@@3PADA'); g1 = next(r for r, n in syms if n == '?g_nbCareer@@3HA') + 4
    def label(va):
        r = va - img.base
        if g0 <= r < g1 and not BYSYM: return 'GI+%x' % (r - g0)
        i = bisect.bisect_right(rv, r) - 1
        if i < 0: return hex(va)
        n, x = syms[i][1], r - syms[i][0]
        if before:
            for o, off, new in sorted(ALIAS, key=lambda a: -a[1]):
                if n == o and x >= off: n, x = new, x - off; break
        return '%s+%x' % (n, x)
    bounds = {}
    for fn, o, s, e in v.function_bounds(img): bounds.setdefault(fn, (s, e))
    return img, label, bounds
def acc(img, label, s, e):
    stores, reads, calls = [], set(), []
    code = img.read(s, e - s)
    for ins in md.disasm(code, img.base + s):
        for op in ins.operands:
            if op.type == x86.X86_OP_MEM and op.mem.base == 0 and op.mem.disp:
                va = op.mem.disp & 0xFFFFFFFF
                if not (img.base <= va < img.base + img.size): continue
                lab = label(va) + ('[idx]' if op.mem.index else '')
                if lab.startswith('__imp_') or '__imp_' in lab: continue
                if op.access & capstone.CS_AC_WRITE: stores.append((ins.mnemonic, lab))
                if op.access & capstone.CS_AC_READ: reads.add(lab)
    return stores, reads
A, B = setup(bdir, True), setup(adir)
same = diff = 0
for f in changed:
    if f not in A[2] or f not in B[2]: continue
    sa, ra = acc(A[0], A[1], *A[2][f]); sb, rb = acc(B[0], B[1], *B[2][f])
    ok_s = collections.Counter(x[1] for x in sa) == collections.Counter(x[1] for x in sb)
    ok_r = ra == rb
    if ok_s and ok_r: same += 1; continue
    diff += 1
    print('DIFF', f[:90], 'stores' if not ok_s else '', 'reads' if not ok_r else '')
    if not ok_s:
        ca, cb = collections.Counter(x[1] for x in sa), collections.Counter(x[1] for x in sb)
        print('   stores -', dict(ca - cb), ' +', dict(cb - ca))
    if not ok_r: print('   reads -', sorted(ra - rb)[:8], ' +', sorted(rb - ra)[:8])
print('same', same, 'diff', diff)
