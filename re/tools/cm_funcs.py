"""List the functions of a compiled TU in emission order with the best-matching original
address (CameraManager.act / EventCamera.act, or any image of sh3match.IMAGES).

Usage: cm_funcs.py <TU.cpp> [--lo 0x10001000 --hi 0x10002740] [--min 0.5]

Candidate starts in the original: every 16-byte aligned address in [lo, hi) that follows int3
padding (or a ret), plus Ghidra's function entries and annotated addresses
(sh3match.known_function_starts).  The score is sh3match.similarity (relocated fields masked).
Prints `#n  addr  score  size(ours/orig gap)  name`; `=` marks an exact match, `*` an address
that is out of ascending order.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def candidate_starts(img, image_key, lo, hi):
    s = set()
    for va in range(lo, hi, 16):
        if va == lo:
            s.add(va)
            continue
        prev = img.read(va - 1, 1)
        if prev in (b'\xcc', b'\xc3', b'\x90') or img.read(va - 3, 1) == b'\xc2':
            s.add(va)
    s |= {a for a in sh3match.known_function_starts(image_key, img) if lo <= a < hi}
    return sorted(s)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('--lo', default='0x10001000')
    ap.add_argument('--hi', default=None)
    ap.add_argument('--min', type=float, default=0.0)
    a = ap.parse_args(argv)
    proj, cfg = sh3match.find_build_json(a.cpp)
    key = cfg['image']
    img = Image(sh3match.IMAGES[key])
    lo = int(a.lo, 16)
    if a.hi:
        hi = int(a.hi, 16)
    else:
        sec = img.section_of(lo)
        hi = sec[1] + sec[2]
    out = os.path.join(os.environ.get('TEMP', '.'), 'cm_funcs_%d.obj' % os.getpid())
    sh3match.compile_tu(a.cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    starts = candidate_starts(img, key, lo, hi)
    last = 0
    for n, (name, sec) in enumerate(sh3match.compiled_functions(obj)):
        best = (0.0, None)
        for va in starts:
            sc = sh3match.similarity(sec, sh3match.read_upto(img, va, len(sec.data)))
            if sc > best[0]:
                best = (sc, va)
        sc, va = best
        if sc < a.min or va is None:
            print('#%-3d %-10s %5s  %5d  %s' % (n, '-', '', len(sec.data), name))
            continue
        flag = '=' if sc == 1.0 else ' '
        order = '*' if va < last else ' '
        last = max(last, va)
        print('#%-3d %08x%s%s %5.1f%% %5d  %s' % (n, va, flag, order, sc * 100, len(sec.data), name))


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
