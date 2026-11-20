"""Unannotated compiled functions of a TU that occur in the original image (gap2 work).

    python re/tools/gap2_unannot.py IMAGE_KEY TU.cpp [--min 8] [--range LO HI]

Compiles the TU (sh3match.compile_tu), masks the relocation fields of every function COMDAT and
searches the original .text for it (exact bytes elsewhere, int3/known-start aligned).  Prints the
functions found at an address that no annotation of the image claims yet, as candidate
`// FUNCTION:` lines (the caller checks them with sh3match).  Read-only.
"""
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    mn = 8
    lo = hi = None
    if '--min' in argv:
        i = argv.index('--min')
        mn = int(argv[i + 1])
        del argv[i:i + 2]
    if '--range' in argv:
        i = argv.index('--range')
        lo, hi = int(argv[i + 1], 16), int(argv[i + 2], 16)
        del argv[i:i + 3]
    key, cpp = argv[0], os.path.abspath(argv[1])
    proj, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[key])
    claimed = set()
    for v in sh3match.image_annotations(key).values():
        claimed |= set(v)
    work = sh3match.make_workdir('gap2u')
    try:
        obj = os.path.join(work, 't.obj')
        sh3match.compile_tu(cpp, proj, cfg, obj, workdir=work)
        co = CoffObject.load(obj)
        base, data = text_of(img)
        for idx, s in enumerate(co.sections, 1):
            if not s.name.startswith('.text') or len(s.data) < mn:
                continue
            names = [y.name for y in co.symbols_in(idx) if y.value == 0 and y.sclass in (2, 3) and not y.name.startswith('.')]
            if not names:
                continue
            pat = bytearray(s.data)
            mask = [True] * len(pat)
            for r in s.relocs:
                for k in range(r.offset, min(r.offset + 4, len(pat))):
                    mask[k] = False
            rx = b''.join(re.escape(bytes([pat[k]])) if mask[k] else b'.' for k in range(len(pat)))
            hits = [m.start() for m in re.finditer(rx, data, re.S)]
            hits = [base + h for h in hits if (base + h) % 16 == 0]
            if lo is not None:
                hits = [h for h in hits if lo <= h < hi]
            new = [h for h in hits if h not in claimed]
            if new and len(hits) <= 3:
                print('%-60s %s' % (names[0][:60], ' '.join('0x%08x' % h for h in new)))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


def text_of(img):
    pe = img.pe if hasattr(img, 'pe') else None
    if pe is None:
        import pefile
        pe = pefile.PE(img.path)
    for s in pe.sections:
        if s.Name.rstrip(b'\0') == b'.text':
            return pe.OPTIONAL_HEADER.ImageBase + s.VirtualAddress, s.get_data()
    raise SystemExit('no .text')


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
