"""Compile a TU and compare one function with the original (cps pass helper).

Usage: cps_fn.py <ss_funcs target> <TU.cpp> <symbol-substring> <orig-addr-hex> [--list] [--frame]
Prints compiled size, original size, instruction difflib ratio and differing-instruction count
(ss_try.compare).  --list also prints our listing (relocated fields masked as in ss_try).
--frame is not implemented (ignored).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402
import ss_try  # noqa: E402
import sh3match  # noqa: E402
import mt_cmp  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def ours(cpp, sym):
    """(symbol, masked listing) of the first compiled function whose name contains sym."""
    proj, cfg = sh3match.find_build_json(cpp)
    out = os.path.join(os.environ.get('TEMP', '.'), 'cps_fn_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    for n, s in sh3match.compiled_functions(obj):
        if sym in n:
            masked = set()
            for r in s.relocs:
                masked.update(range(r.offset, r.offset + 4))
            return n, mt_cmp.listing(s.data, 0, masked)
    return None, []


def main(argv):
    target, cpp, sym, addr = argv[0], argv[1], argv[2], int(argv[3], 16)
    ss_try._INV = ss_dis.inventory(target)
    proj, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg['image']])
    r = ss_try.compare(cpp, sym, addr, img)
    if r is None:
        print('symbol not found')
        return
    print('size %d orig %d ratio %.3f diff-ins %d' % r)
    if '--list' in argv:
        n, lst = ours(cpp, sym)
        print(n)
        for off, t in lst:
            print('%04x %s' % (off, t))


if __name__ == '__main__':
    main(sys.argv[1:])
