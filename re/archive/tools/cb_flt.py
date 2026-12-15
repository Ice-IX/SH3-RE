"""Print the float/double constants at .rdata addresses of an image, with the shortest decimal
literal that round-trips (for writing C++ constants).

Usage: cb_flt.py <image path | ss_funcs target> <addr> [<addr> ...]   (suffix d: double)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402


def shortest(f, fmt):
    for p in range(1, 18):
        s = '%.*g' % (p, f)
        if struct.unpack(fmt, struct.pack(fmt, float(s)))[0] == f:
            return s
    return repr(f)


def main(argv):
    path = argv[0]
    if not os.path.exists(path):
        import ss_funcs
        path = ss_funcs.TARGETS[path][0]
    img = Image(path)
    for a in argv[1:]:
        dbl = a.endswith('d')
        va = int(a.rstrip('d'), 16)
        if dbl:
            v = struct.unpack('<d', img.read(va, 8))[0]
            print('%08x  %-22s %s' % (va, shortest(v, '<d'), img.read(va, 8).hex()))
        else:
            raw = img.read(va, 4)
            v = struct.unpack('<f', raw)[0]
            print('%08x  %-22s %08x  int %d' % (va, shortest(v, '<f') + 'f', struct.unpack('<I', raw)[0],
                                                 struct.unpack('<i', raw)[0]))


if __name__ == '__main__':
    main(sys.argv[1:])
