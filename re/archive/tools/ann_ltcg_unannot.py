"""Unannotated generated functions of /GL TUs that occur in the original image: the LTCG variant
of gap2_unannot.py (SH3Sim; any image ltcgmatch handles).

    python re/tools/ann_ltcg_unannot.py TU.cpp [TU2.cpp ...] [--min 8] [--range LO HI] [--only A.cpp ...]

Compiles every TU with /GL and links them /LTCG as ltcgmatch.py does (list the TUs in link order:
for SH3Sim the LTCG_TUS of layouts/sh3sim.py).  For each generated function of a TU (map symbol of its
object), masks the relocated fields (ltcgmatch.reloc_fields: base-relocated DIR32 fields and rel32
operands leaving the function) and searches the original .text for the bytes, 16-aligned.  Prints
the functions found at an address no annotation of the image claims yet, as candidate
`// FUNCTION:` lines; the caller checks them with ltcgmatch.  Hits at more than three addresses
(tiny, ambiguous functions) are not printed.  Read-only (scratch build below ltcgmatch's BUILD).
"""
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import ltcgmatch  # noqa: E402
import sh3match  # noqa: E402
from gap2_unannot import text_of  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    mn = 8
    lo = hi = None
    only = []
    if '--min' in argv:
        i = argv.index('--min')
        mn = int(argv[i + 1])
        del argv[i:i + 2]
    if '--range' in argv:
        i = argv.index('--range')
        lo, hi = int(argv[i + 1], 16), int(argv[i + 2], 16)
        del argv[i:i + 3]
    if '--only' in argv:
        i = argv.index('--only')
        only = [os.path.basename(x).lower() for x in argv[i + 1:]]
        del argv[i:]
    cpps = [os.path.abspath(c) for c in argv]
    work = os.path.join(ltcgmatch.BUILD, 'ann%d' % os.getpid())
    os.makedirs(work, exist_ok=True)
    try:
        objs, key = [], None
        for c in cpps:
            o = os.path.join(work, os.path.splitext(os.path.basename(c))[0] + '.obj')
            _, cfg = ltcgmatch.compile_gl(c, o)
            objs.append(o)
            key = key or cfg.get('image')
        dll = os.path.join(work, 'ltcg.dll')
        ltcgmatch.link(objs, dll)
        scr = ltcgmatch.Scratch(dll)
        img = Image(sh3match.IMAGES[key])
        claimed = set()
        for v in sh3match.image_annotations(key).values():
            claimed |= set(v)
        base, data = text_of(img)
        for c, o in zip(cpps, objs):
            if only and os.path.basename(c).lower() not in only:
                continue
            print('##', os.path.basename(c))
            for va, size, names in scr.functions(os.path.basename(o)):
                if size < mn:
                    continue
                code = scr.img.read(va, size)
                fields = ltcgmatch.reloc_fields(scr, va, size)
                mask = [True] * size
                for off in fields:
                    for k in range(off, min(off + 4, size)):
                        mask[k] = False
                rx = b''.join(re.escape(bytes([code[k]])) if mask[k] else b'.' for k in range(size))
                hits = [base + m.start() for m in re.finditer(rx, data, re.S)]
                hits = [h for h in hits if h % 16 == 0]
                if lo is not None:
                    hits = [h for h in hits if lo <= h < hi]
                new = [h for h in hits if h not in claimed]
                if new and len(hits) <= 3:
                    print('%-60s %s' % (names[0][:60], ' '.join('0x%08x' % h for h in new)))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
