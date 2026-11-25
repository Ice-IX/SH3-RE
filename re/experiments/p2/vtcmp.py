"""vtcmp.py ORIG NEW ORIGVA NEWVA N : compare N vftable slots; import jump thunks resolved to import names,
our functions by map name (original's own functions printed by address)."""
import struct, sys, os, re
import pefile
MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})', re.I)


def side(path):
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            iat[i.address] = (i.name or b'#').decode()
    names = {}
    mp = os.path.splitext(path)[0] + '.map'
    if os.path.exists(mp):
        for line in open(mp, encoding='latin1'):
            m = MAPLINE.match(line)
            if m:
                names.setdefault(int(m.group(4), 16), m.group(3))
    return pe, base, img, iat, names


def name(s, va):
    pe, base, img, iat, names = s
    o = va - base
    if img[o:o + 2] == b'\xff\x25':
        return 'imp:' + iat.get(struct.unpack_from('<I', img, o + 2)[0], '?')
    return names.get(va, 'own:%08x' % va)


a, b = side(sys.argv[1]), side(sys.argv[2])
oa, ob, n = int(sys.argv[3], 16), int(sys.argv[4], 16), int(sys.argv[5])
for i in range(n):
    x = struct.unpack_from('<I', a[2], oa - a[1] + 4 * i)[0]
    y = struct.unpack_from('<I', b[2], ob - b[1] + 4 * i)[0]
    nx, ny = name(a, x), name(b, y)
    print('%2d %s %-60s %s' % (i, '==' if nx == ny else '  ', nx[:60], ny[:80]))
