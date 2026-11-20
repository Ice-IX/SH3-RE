"""Locate the sections of static-library members inside a linked image.

Each non-empty, non-debug section of every member object is turned into a
byte pattern (relocation fields are wildcards) and searched for in the image
section with the matching name prefix (.text*, .rdata, .data).

Usage: libscan.py <image> <lib> [<lib> ...]

Prints one line per section found: address, size, member, section, first symbols, (xN) when it
matches N places.  Also a library for layoututil.py and layouts/sh3exe.py (relinking stage).
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from arlib import members  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

TARGET = {'.text': '.text', '.rdata': '.rdata', '.data': '.data', '.CRT': '.data', '.sxdata': '.rdata'}
MIN_LEN = 8


def pattern(sec):
    """Regex of the section's bytes with every relocated byte a wildcard."""
    covered = set()
    for r in sec.relocs:
        covered.update(range(r.offset, r.offset + 4))
    parts = []
    for i, b in enumerate(sec.data):
        parts.append(b'.' if i in covered else re.escape(bytes([b])))
    return re.compile(b''.join(parts), re.S)


def scan(img, lib_path):
    """[(found vas, size, member, section name, first symbols)] for the library's sections
    (MIN_LEN bytes or more, not constant) found in the image section TARGET maps them to."""
    hits = []
    texts = {name: (va, img.raw[raw:raw + rs]) for name, va, vs, raw, rs in img.sections}
    for m in members(lib_path):
        if m.name in ('/', '//') or m.is_short_import:
            continue
        try:
            obj = CoffObject.parse(m.data)
        except Exception:
            continue
        for sec in obj.sections:
            base = sec.name.split('$')[0]
            tgt = TARGET.get(base)
            if not tgt or len(sec.data) < MIN_LEN or tgt not in texts:
                continue
            if len(set(sec.data)) <= 1:
                continue  # all-zero data is not identifying
            va, blob = texts[tgt]
            found = [va + x.start() for x in pattern(sec).finditer(blob)]
            syms = [s.name for s in obj.symbols if s.secnum == sec.index and s.sclass == 2][:3]
            if found:
                hits.append((found, len(sec.data), os.path.basename(m.name), sec.name, syms))
    return hits


def main(argv):
    img = Image(argv[0])
    for lib in argv[1:]:
        for found, size, member, secname, syms in sorted(scan(img, lib), key=lambda h: h[0][0]):
            flag = '' if len(found) == 1 else ' (x%d)' % len(found)
            print('%08x %6d %-28s %-10s %s%s' % (found[0], size, member, secname, ','.join(syms)[:60], flag))


if __name__ == '__main__':
    main(sys.argv[1:])
