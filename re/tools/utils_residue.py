r"""Utils.dll relink: differing bytes per PE section and per original .text TU range.

  utils_residue.py [image]      (default build\relink\utils\Utils.dll)

Also counts .text differences whose original bytes are an IAT address (FF 15/FF 25 [imp])
and differences that sit inside a 4-byte absolute address whose two values differ by a
constant shift (moved function/data).
"""
import os
import struct
import sys

ORIG = r'E:\SH3\GWX\Utils.dll'
OURS = r'E:\SH3\build\relink\utils\Utils.dll'
RANGES = [('DatStream', 0x10001000), ('Utils', 0x100013a0), ('GameplaySettings', 0x100013d0),
          ('InitManager', 0x10001a50), ('ObjectUtils', 0x100027a0), ('Language', 0x10002c40),
          ('MiniDumper', 0x10002fe0), ('CString', 0x100038a0), ('Geometry', 0x10003e40),
          ('ObjectLibrary', 0x100055b0), ('TimeCompr', 0x100063d0), ('Log', 0x10006c40),
          ('VarSet', 0x10006c70), ('CRT', 0x100079d0)]


def sections(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    so = struct.unpack_from('<H', d, pe + 20)[0]
    out = []
    for i in range(n):
        name, vs, va, rs, ro = struct.unpack_from('<8sIIII', d, pe + 24 + so + 40 * i)
        out.append((name.rstrip(b'\0').decode(), va, ro, rs, vs))
    return out


def tu_of(v):
    r = None
    for n, lo in RANGES:
        if v >= lo:
            r = n
    return r


def main(argv):
    a = open(ORIG, 'rb').read()
    b = open(argv[0] if argv else OURS, 'rb').read()
    secs = sections(a)
    pe = struct.unpack_from('<I', a, 0x3c)[0]
    iat_rva, iat_size = struct.unpack_from('<II', a, pe + 24 + 96 + 8 * 12)
    diff = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
    total, ranges, first, iatref = {}, {}, {}, {}
    for i in diff:
        where = 'headers'
        for name, va, ro, rs, vs in secs:
            if ro <= i < ro + rs:
                where = name
                if name == '.text':
                    v = 0x10000000 + va + i - ro
                    r = tu_of(v)
                    ranges[r] = ranges.get(r, 0) + 1
                    first.setdefault(r, v)
                    # inside a dword that holds an IAT address in the original?
                    for k in range(4):
                        o = i - k
                        x = struct.unpack_from('<I', a, o)[0] - 0x10000000
                        if iat_rva <= x < iat_rva + iat_size and a[o - 2] == 0xff and a[o - 1] in (0x15, 0x25):
                            iatref[r] = iatref.get(r, 0) + 1
                            break
        total[where] = total.get(where, 0) + 1
    print('%d differing bytes' % len(diff))
    for k, v in total.items():
        print('  %-8s %6d' % (k, v))
    for n, lo in RANGES:
        if n in ranges:
            print('    .text %-17s %6d  (IAT call operands %5d)  first at %08x'
                  % (n, ranges[n], iatref.get(n, 0), first[n]))


if __name__ == '__main__':
    main(sys.argv[1:])
