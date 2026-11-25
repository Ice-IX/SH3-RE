"""xref.py PE VA... : dword occurrences of VA in the image (vtable slots), and rel32 call/jmp sites."""
import struct, sys
import pefile
pe = pefile.PE(sys.argv[1])
base = pe.OPTIONAL_HEADER.ImageBase
img = pe.get_memory_mapped_image()
for a in sys.argv[2:]:
    va = int(a, 16)
    pat = struct.pack('<I', va)
    i = img.find(pat)
    hits = []
    while i >= 0:
        hits.append('%08x' % (base + i))
        i = img.find(pat, i + 1)
    calls = []
    for j in range(len(img) - 5):
        if img[j] in (0xe8, 0xe9):
            t = base + j + 5 + struct.unpack_from('<i', img, j + 1)[0]
            if t == va:
                calls.append('%08x' % (base + j))
    print(a, 'data:', hits, 'rel:', calls)
