"""sh3_icon.py EXE OUT.ico: write the exe's icon group 101 as a .ico file, the one asset of
src/.../SH3/sh3.rc (fullarray.py --rc DIR compiles sh3.rc with DIR on rc's include path).

From-source build helper: the icon is the game's art and is not in the repository; build_sh3exe.py --icon
takes the file this writes from the user's own sh3.exe.  The RT_GROUP_ICON entries are rewritten into
.ico directory entries (image offsets instead of resource ids)."""
import struct
import sys
import pefile

pe = pefile.PE(sys.argv[1])
res = {}
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    for n in t.directory.entries:
        for l in n.directory.entries:
            d = l.data.struct
            res[(t.id, n.id)] = pe.get_data(d.OffsetToData, d.Size)
grp = res[(14, 101)]
_, typ, count = struct.unpack_from('<HHH', grp, 0)
ents, imgs = [], []
off = 6 + 16 * count
for i in range(count):
    w, h, cc, r, planes, bits, size, nid = struct.unpack_from('<BBBBHHIH', grp, 6 + 14 * i)
    data = res[(3, nid)]
    ents.append(struct.pack('<BBBBHHII', w, h, cc, r, planes, bits, len(data), off))
    imgs.append(data)
    off += len(data)
open(sys.argv[2], 'wb').write(struct.pack('<HHH', 0, 1, count) + b''.join(ents) + b''.join(imgs))
print('icon images', count)
