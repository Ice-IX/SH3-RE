"""Dump vtables (pointer runs in .rdata) resolving jmp [IAT] thunks to import names.

Usage: mission_vtbl.py <addr> [count]      (count defaults to "until non-code pointer")
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
IMPORTS = r'E:\SH3\re\analysis\sh3exe_imports.tsv'


def load_imports():
    out = {}
    for line in open(IMPORTS):
        p = line.rstrip('\n').split('\t')
        out[int(p[1], 16)] = (p[0], p[2], p[3] if len(p) > 3 else '')
    return out


def describe(img, imps, t):
    """Classify a slot target: import thunk (with its import), this-adjustor thunk, or ''."""
    try:
        b = img.read(t, 6)
    except ValueError:
        return '?'
    if b[:2] == b'\xff\x25':
        a = struct.unpack_from('<I', b, 2)[0]
        if a in imps:
            return 'thunk -> %s %s' % (imps[a][0], imps[a][1])
    if b[:2] == b'\x83\xe9' or b[:3] == b'\x83\x6c\x24':
        return 'adjustor'
    return ''


def main(argv):
    a = int(argv[0], 16)
    n = int(argv[1]) if len(argv) > 1 else 200
    img = Image(IMG)
    imps = load_imports()
    for i in range(n):
        v = struct.unpack('<I', img.read(a + 4 * i, 4))[0]
        if not (0x401000 <= v < 0x51d000):
            break
        print('  [%2d] +%02x %08x %s' % (i, 4 * i, v, describe(img, imps, v)))


if __name__ == '__main__':
    main(sys.argv[1:])
