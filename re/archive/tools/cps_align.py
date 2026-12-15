"""Align our compiled function with the original by instruction (difflib) and print only the differing
blocks, with offsets on both sides (cps pass helper).

Usage: cps_align.py <ss_funcs target> <TU.cpp> <symbol-substring> <orig-addr-hex> [--loose] [--ctx N]
--loose compares mnemonics only (ignores operands), which shows structural insertions/deletions.
"""
import difflib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
import ss_try  # noqa: E402
import sh3match  # noqa: E402
import mt_cmp  # noqa: E402
import cps_fn  # noqa: E402
from image import Image  # noqa: E402


def orig_listing(img, addr, inv, n):
    """Masked listing of the original function at addr (up to the next inventory start, at
    most n bytes, trailing int3 padding dropped)."""
    _p, starts, hi = inv
    nxt = min([x for x in starts if x > addr] + [hi])
    data = sh3match.read_upto(img, addr, min(nxt - addr, n))
    sz = len(data)
    while sz and data[sz - 1] == 0xCC:
        sz -= 1
    data = data[:sz]
    om = set()
    for i in range(len(data) - 3):
        v = struct.unpack_from('<I', data, i)[0]
        if img.base + 0x1000 <= v < img.base + 0x100000:
            om.update(range(i, i + 4))
    return mt_cmp.listing(data, 0, om)


def main(argv):
    target, cpp, sym, addr = argv[0], argv[1], argv[2], int(argv[3], 16)
    loose = '--loose' in argv
    ctx = int(argv[argv.index('--ctx') + 1]) if '--ctx' in argv else 0
    inv = ss_dis.inventory(target)
    proj, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg['image']])
    name, ours = cps_fn.ours(cpp, sym)
    orig = orig_listing(img, addr, inv, 0x10000)
    key = (lambda t: t.split()[0]) if loose else (lambda t: re.sub(r'0x[0-9a-f]+', 'N', t))
    A = [key(t) for _, t in ours]
    B = [key(t) for _, t in orig]
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    print(name, 'ours', len(ours), 'orig', len(orig), 'ratio %.3f' % sm.ratio())
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        print('--- %s ours %d-%d orig %d-%d' % (tag, i1, i2, j1, j2))
        for k in range(max(i1 - ctx, 0), i2):
            print('  < %04x %s' % ours[k])
        for k in range(max(j1 - ctx, 0), j2):
            print('  > %04x %s' % orig[k])


if __name__ == '__main__':
    main(sys.argv[1:])
