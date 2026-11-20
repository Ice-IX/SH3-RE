"""SH3Sound.act: try source variants of one function, compare each directly with the original.

Usage: ss_try.py <TU.cpp> <symbol-substring> <orig-addr-hex> <variants.py>
variants.py defines OLD (text in the TU) and VARIANTS (list of replacement texts).  For each
variant (index 0 = unchanged source) the TU is compiled and the function is compared with the
original: compiled size, original size (to int3 padding), instruction-level difflib ratio and the
number of differing instructions (relocated fields masked on both sides).  The file is restored.
"""
import difflib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
import mt_cmp  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


_INV = None


def compare(cpp, sym, addr, img):
    """Compile the TU, pick the function whose symbol contains sym, compare it with addr."""
    proj, cfg = sh3match.find_build_json(cpp)
    out = os.path.join(os.environ.get('TEMP', '.'), 'ss_try_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    cands = [(n, s) for n, s in sh3match.compiled_functions(obj) if sym in n]
    if not cands:
        return None
    name, sec = cands[0]
    code = sec.data
    masked = set()
    for r in sec.relocs:
        masked.update(range(r.offset, r.offset + 4))
    orig = sh3match.read_upto(img, addr, len(code) + 256)
    # original size: to the next inventory start (ss_funcs), int3 padding stripped
    global _INV
    if _INV is None:
        import ss_dis
        _INV = ss_dis.inventory('sh3sound')
    _p, starts, hi = _INV
    nxt = min([x for x in starts if x > addr] + [hi])
    osz = min(nxt - addr, len(orig))
    while osz and orig[osz - 1] == 0xCC:
        osz -= 1
    orig = orig[:osz]
    omask = set()
    for i in range(len(orig) - 3):
        v = struct.unpack_from('<I', orig, i)[0]
        if img.base + 0x1000 <= v < img.base + 0x10000:
            omask.update(range(i, i + 4))
    A = [t for _, t in mt_cmp.listing(code, 0x1000000, masked)]
    B = [t for _, t in mt_cmp.listing(orig, 0x2000000, omask)]
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    nd = sum(max(i2 - i1, j2 - j1) for tag, i1, i2, j1, j2 in sm.get_opcodes() if tag != 'equal')
    return len(code), osz, sm.ratio(), nd


def main(argv):
    cpp, sym, addr, vf = argv[0], argv[1], int(argv[2], 16), argv[3]
    ns = {}
    exec(open(vf).read(), ns)
    old, variants = ns['OLD'], ns['VARIANTS']
    proj, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg['image']])
    src = open(cpp, encoding='latin1', newline='').read()   # keep the file's line endings (CRLF files)
    if '\r\n' in src:
        old = old.replace('\r\n', '\n').replace('\n', '\r\n')
        variants = [v.replace('\r\n', '\n').replace('\n', '\r\n') for v in variants]
    if old not in src:
        raise SystemExit('OLD not found in %s' % cpp)
    try:
        for i, v in enumerate([old] + list(variants)):
            open(cpp, 'w', encoding='latin1', newline='').write(src.replace(old, v, 1))
            try:
                r = compare(cpp, sym, addr, img)
            except SystemExit as e:
                r = 'error %s' % e
            if isinstance(r, tuple):
                print('%2d  size %4d orig %4d  ratio %.3f  diff-ins %3d %s' % ((i,) + r + ('MATCH?' if r[3] == 0 else '',)))
            else:
                print('%2d  %s' % (i, r))
            sys.stdout.flush()
    finally:
        open(cpp, 'w', encoding='latin1', newline='').write(src)


if __name__ == '__main__':
    main(sys.argv[1:])
