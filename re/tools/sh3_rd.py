"""Read typed values from the original sh3.exe at a virtual address (analysis aid).

Usage: python re/tools/sh3_rd.py VA_HEX [N] [FMT]
    FMT: f float (default), d double, I dword, s NUL-terminated string (N ignored).

Reads E:/SH3/vanilla/sh3.exe.vanilla (read-only), maps VA to a file offset through the
section table and prints N consecutive values, one per line with their address.
"""
import sys, struct
d = open('E:/SH3/vanilla/sh3.exe.vanilla', 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
ns = struct.unpack_from('<H', d, pe + 6)[0]
osz = struct.unpack_from('<H', d, pe + 20)[0]
base = struct.unpack_from('<I', d, pe + 52)[0]
secs = []
for i in range(ns):
    o = pe + 24 + osz + 40 * i
    vs, va, rs, ro = struct.unpack_from('<IIII', d, o + 8)
    secs.append((base + va, vs, ro, rs))
def off(v):
    for a, vs, ro, rs in secs:
        if a <= v < a + max(vs, rs):
            return ro + v - a
    raise SystemExit('unmapped')
va = int(sys.argv[1], 16); n = int(sys.argv[2]) if len(sys.argv) > 2 else 1
fmt = sys.argv[3] if len(sys.argv) > 3 else 'f'
o = off(va)
if fmt == 's':
    print(repr(d[o:d.index(b'\0', o)])); raise SystemExit
sz = {'f': 4, 'd': 8, 'I': 4}[fmt]
for i in range(n):
    print(hex(va + i * sz), struct.unpack_from('<' + fmt, d, o + i * sz)[0])
