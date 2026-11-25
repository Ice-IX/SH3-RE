"""Print C initialisers of tables in the original Sound.act (data, for the mpglib reconstruction).
gen_tab.py VA COUNT KIND [PERLINE]   KIND: d (double, repr), f (float, repr + 'f'), i (int32), h (int16), b (uint8)"""
import struct
import sys

import pefile

pe = pefile.PE(r'E:\SH3\vanilla\steam\Sound.act')
base = pe.OPTIONAL_HEADER.ImageBase
mem = pe.get_memory_mapped_image()
va, n, kind = int(sys.argv[1], 16), int(sys.argv[2]), sys.argv[3]
per = int(sys.argv[4]) if len(sys.argv) > 4 else 8
fmt, size = {'d': ('<d', 8), 'f': ('<f', 4), 'i': ('<i', 4), 'h': ('<h', 2), 'b': ('<B', 1)}[kind]
vals = [struct.unpack_from(fmt, mem, va - base + i * size)[0] for i in range(n)]


def lit(v):
    if kind == 'd':
        r = repr(v)
        return r if ('.' in r or 'e' in r) else r + '.0'
    if kind == 'f':
        # shortest decimal that rounds to the same float32
        for p in range(1, 18):
            s = '%.*g' % (p, v)
            if struct.unpack('<f', struct.pack('<f', float(s)))[0] == v:
                break
        if '.' not in s and 'e' not in s:
            s += '.0'
        return s + 'f'
    return str(v)


for i in range(0, n, per):
    print('    ' + ', '.join(lit(v) for v in vals[i:i + per]) + ',')
