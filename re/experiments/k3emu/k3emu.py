"""k3emu.py FUNC [emucheck options] [--region ADDR:SIZE:KIND[:LO:HI] ...] [--gen FILE.py] [--follow VA ...]

emucheck.py with hand-made memory and followed callees (package K3, docs/dll-rebuild/K3.md):
  --region  every page inside the region is filled (per seed/case) with values of KIND instead of
            emucheck's generic content.  KIND: f32 (float LO..HI), u16 / u8 / i32 (integers LO..HI), zero,
            p (emucheck's pointer/float values).
  --gen     a Python file defining pages(seed, case) -> {page address: 4096 bytes} (structured inputs:
            objects with consistent counts and pointers).  Pages it returns win over --region.
  --follow  original address of a callee that is EXECUTED (on each side its own copy: the original's
            in the original, ours, found by the same symbol, in ours) instead of being stubbed.
Pass the input addresses to the function with --args k:ADDR / --ecx k:ADDR.
"""
import inspect
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import emucheck  # noqa: E402

REGIONS = []
GEN = {}
FOLLOW_VA = []
emucheck.FOLLOW = {}
_orig_page = emucheck.page_content
_cache = {}


def page_content(seed, case, page, fill):
    if 'pages' in GEN:
        key = (seed, case)
        if key not in _cache:
            _cache.clear()
            _cache[key] = GEN['pages'](seed, case)
        p = _cache[key].get(page)
        if p is not None:
            return p
    for lo, size, kind, a, b in REGIONS:
        if lo <= page < lo + size:
            rng = random.Random((seed * 1000003 + case) * 0x100000 + (page >> 12) + 77)
            out = bytearray(emucheck.PAGE)
            if kind == 'f32':
                for i in range(0, emucheck.PAGE, 4):
                    struct.pack_into('<f', out, i, rng.uniform(a, b))
            elif kind == 'u16':
                for i in range(0, emucheck.PAGE, 2):
                    struct.pack_into('<H', out, i, rng.randint(int(a), int(b)))
            elif kind == 'u8':
                for i in range(0, emucheck.PAGE):
                    out[i] = rng.randint(int(a), int(b))
            elif kind == 'i32':
                for i in range(0, emucheck.PAGE, 4):
                    struct.pack_into('<i', out, i, rng.randint(int(a), int(b)))
            elif kind == 'p':
                for i in range(0, emucheck.PAGE, 4):
                    struct.pack_into('<I', out, i, emucheck.pval(rng))
            return bytes(out)
    return _orig_page(seed, case, page, fill)


emucheck.page_content = page_content

# followed callees: the code hook ignores their ranges (as it ignores the function's own range)
_src = inspect.getsource(emucheck.emulate)
_old = "        if fn_va <= addr < fn_end:\n            return\n"
assert _old in _src
_src = _src.replace(_old, "        if fn_va <= addr < fn_end or any(lo <= addr < hi for lo, hi in FOLLOW.get(side.label, ())):\n"
                          "            return\n")
_hk = "    uc.hook_add(U.UC_HOOK_CODE, on_code, None, fn_end, 0xffffffff)\n"
assert _hk in _src
_src = _src.replace(_hk, _hk + "    if side.label == 'original':\n"
                    "        uc.hook_add(U.UC_HOOK_BLOCK, lambda u, a, s, d: COV.update(range(a, a + s)), None, fn_va, fn_end - 1)\n"
                    "        for lo_, hi_ in FOLLOW.get('original', ()):\n"
                    "            uc.hook_add(U.UC_HOOK_BLOCK, lambda u, a, s, d: COV.update(range(a, a + s)), None, lo_, hi_ - 1)\n")
_rv = "        eax, edx = pval(rng), pval(rng)\n"
assert _rv in _src
_src = _src.replace(_rv, "        eax, edx = (0 if rng.random() < ZERORET else pval(rng)), pval(rng)\n")
_mw = "    uc.mem_write(side.lo, img)\n"
assert _mw in _src
_src = _src.replace(_mw, _mw + "    for _p in (POKES(seed, case) if POKES else ()):\n"
                    "        _base = _p[3] if side.label == 'original' and len(_p) > 3 else side.by_name[_p[0]]\n"
                    "        uc.mem_write(_base + _p[1], _p[2])\n")
emucheck.POKES = None
emucheck.ZERORET =float(os.environ.get('K3ZERORET', '0'))
emucheck.COV = set()
exec(compile(_src, emucheck.__file__, 'exec'), emucheck.__dict__)

_find = emucheck.find_function


def find_function(func, orig, new, image):
    r = _find(func, orig, new, image)
    if r[0]:
        RANGE[:] = [r[0], orig.extent(r[0]), orig]
        SIDES[:] = [orig, new]
    emucheck.FOLLOW.clear()
    for va in FOLLOW_VA:
        if '=' in va:                      # ORIGVA=NEWVA (hex) for an unannotated callee
            ova, nva = (int(x, 16) for x in va.split('='))
            sym = va
        else:
            ova, nva, sym, status = _find(va, orig, new, image)
        emucheck.FOLLOW.setdefault(orig.label, []).append((ova, orig.extent(ova)))
        emucheck.FOLLOW.setdefault(new.label, []).append((nva, new.extent(nva)))
        print('  following %s: original 0x%08x, new 0x%08x' % (sym, ova, nva))
    return r


emucheck.find_function = find_function

_compare = emucheck.compare


def cstr(side, v):
    if not side.in_image(v):
        return None
    img = side.image_bytes
    o = v - side.lo
    e = img.find(b'\x00', o, o + 256)
    return img[o:e] if e > o else None


def compare(t, ra, rb, rkind, ftol):
    # call arguments that point to equal string literals compare equal (literal addresses differ)
    for ca, cb in zip(ra['calls'], rb['calls']):
        for i, (x, y) in enumerate(zip(ca['args'], cb['args'])):
            if x != y and SIDES:
                sx, sy = cstr(SIDES[0], x), cstr(SIDES[1], y)
                if sx is not None and sx == sy:
                    ca['args'][i] = cb['args'][i] = 0x00051000 + 4 * len(STRS)   # same token outside the images
                    STRS.add(sx)
    diffs, nclose = _compare(t, ra, rb, rkind, ftol)
    if diffs and os.environ.get('K3DBG'):
        for lab, r in (('orig', ra), ('new', rb)):
            print('  --', lab, r['outcome'], 'calls:', [(sorted(c['callee'])[:1], [hex(x) for x in c['args']])
                                                        for c in r['calls']][:12])
            ws = sorted(r['writes'])
            runs, s = [], None
            for a in ws:
                if s is None or a != e + 1:
                    if s is not None:
                        runs.append((s, e))
                    s = a
                e = a
            if s is not None:
                runs.append((s, e))
            print('     writes:', ', '.join('%x-%x' % x for x in runs[:20]))
    if ra['outcome'] == 'return':
        v = ra['regs']['eax']
        v = v - (1 << 32) if v >= 0x80000000 else v
        RETS[v if -16 <= v <= 64 else 'other'] = RETS.get(v if -16 <= v <= 64 else 'other', 0) + 1
        NCALLS.append(len(ra['calls']))
    return diffs, nclose


RETS = {}
SIDES = []
STRS = set()
RANGE = []
NCALLS = []


emucheck.compare = compare


def main():
    argv = sys.argv[1:]
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] == '--region':
            parts = argv[i + 1].split(':')
            lo, size, kind = int(parts[0], 16), int(parts[1], 0), parts[2]
            a = float(parts[3]) if len(parts) > 3 else 0
            b = float(parts[4]) if len(parts) > 4 else 0
            REGIONS.append((lo & ~0xfff, (size + 0xfff) & ~0xfff, kind, a, b))
            i += 2
        elif argv[i] == '--gen':
            g = {}
            exec(compile(open(argv[i + 1]).read(), argv[i + 1], 'exec'), g)
            GEN['pages'] = g.get('pages') or (lambda s, c: {})
            if 'pokes' in g:
                emucheck.POKES = g['pokes']     # pokes(seed, case) -> [(global symbol, offset, bytes)]
            i += 2
        elif argv[i] == '--follow':
            FOLLOW_VA.append(argv[i + 1])
            i += 2
        else:
            rest.append(argv[i])
            i += 1
    rc = emucheck.main(rest)
    if STRS:
        print('  string-literal arguments compared by content:', sorted(STRS)[:5])
    print('  returns (original side, eax):', dict(sorted(RETS.items(), key=str)),
          ' calls per case: min %s max %s' % (min(NCALLS, default=None), max(NCALLS, default=None)))
    for lo, hi, orig in ([RANGE] if RANGE else []) + [(a, b, RANGE[2]) for a, b in emucheck.FOLLOW.get('original', ())]:
        img = orig.image_bytes
        while hi > lo and img[hi - 1 - orig.lo] in (0xcc, 0x90):
            hi -= 1
        cov = emucheck.COV
        n = sum(1 for a in range(lo, hi) if a in cov)
        gaps, s = [], None
        for a in range(lo, hi + 1):
            if a < hi and a not in cov:
                s = a if s is None else s
            elif s is not None:
                gaps.append((s, a))
                s = None
        print('  coverage (original): %d/%d bytes; not executed: %s' % (
            n, hi - lo, ', '.join('+%x..+%x' % (a - lo, b - lo) for a, b in gaps if b - a > 2)[:600]))
    return rc


if __name__ == '__main__':
    sys.exit(main())
