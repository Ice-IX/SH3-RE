"""dd.py LO HI [f]: dump dwords (or floats with f) of the original Sound.act at VA LO..HI."""
import struct
import sys

import pefile

pe = pefile.PE(r'E:\SH3\vanilla\steam\Sound.act')
base = pe.OPTIONAL_HEADER.ImageBase
mem = pe.get_memory_mapped_image()
lo = int(sys.argv[1], 16)
hi = int(sys.argv[2], 16)
fl = len(sys.argv) > 3 and sys.argv[3] == 'f'
for a in range(lo, hi, 16):
    w = [struct.unpack_from('<I', mem, a - base + i)[0] for i in range(0, 16, 4) if a + i < hi]
    if fl:
        s = ' '.join('%.9g' % struct.unpack('<f', struct.pack('<I', x))[0] for x in w)
    else:
        s = ' '.join('%08x' % x for x in w)
    print('%08x: %s' % (a, s))
