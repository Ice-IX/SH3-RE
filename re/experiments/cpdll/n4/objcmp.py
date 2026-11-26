r"""objcmp.py BASE OUT: N4's edited TUs compiled WITHOUT the functional-build defines (CAMERABEHAVIOR_CP, ...), as
sh3match.py / the byte-level relinks compile them, compared with BASE's objects (build_dll.py --keep-objs of the
tree before the community-patch hooks), COFF header timestamp zeroed.  Every object must be identical: without the
define the hooks compile to nothing.  OUT: a scratch folder for the objects."""
import hashlib
import os
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
import build_dll  # noqa: E402

SRC3 = build_dll.SRC3
TUS = [('camerabehavior', r'camera\CameraBehavior\CameraEffects.cpp'),
       ('sh3collisions', r'SH3Collisions\AmmoDamageInfo.cpp'),
       ('sh3collisions', r'SH3Collisions\ColisionableObject.cpp'),
       ('sh3collisions', r'SH3Collisions\SH3CollisionEffects.cpp'),
       ('sh3sound', r'SH3Sound\SdSpeechCtl.cpp'),
       ('filemanager', r'FileManager\UserPath.cpp'),
       ('filemanager', r'FileManager\IniFile.cpp')]


def h(path):
    """hash of every section's name, characteristics, raw data and relocations, and of the symbol / string
    tables, leaving out the .debug$S section: it records the object's own path (S_OBJNAME), which differs
    between output folders."""
    import struct
    b = open(path, 'rb').read()
    nsec, _, symptr, nsym = struct.unpack_from('<HIII', b, 2)
    md = hashlib.sha256()
    for i in range(nsec):
        sh = b[20 + 40 * i:60 + 40 * i]
        name = sh[:8]
        size, ptr, rptr, _, nrel = struct.unpack_from('<IIIIH', sh, 16)
        chars = struct.unpack_from('<I', sh, 36)[0]
        if name.startswith(b'.debug'):
            continue
        data = b[ptr:ptr + size] if ptr else struct.pack('<I', size)       # (.bss: no raw data)
        md.update(name + struct.pack('<I', chars) + data + b[rptr:rptr + 10 * nrel])
    # the symbols by name, value, section, type (the section-definition aux records carry checksums: left out)
    strtab = symptr + 18 * nsym
    i = 0
    while i < nsym:
        s = b[symptr + 18 * i:symptr + 18 * i + 18]
        nm = s[:8]
        if nm[:4] == b'\0\0\0\0':
            o = struct.unpack_from('<I', nm, 4)[0]
            nm = b[strtab + o:b.index(b'\0', strtab + o)]
        val, sec, typ, cls, naux = struct.unpack_from('<IhHBB', s, 8)
        if not nm.startswith(b'.debug'):
            md.update(nm + struct.pack('<IhHB', val, sec, typ, cls))
        i += 1 + naux
    return md.hexdigest()


def all_tus():
    """every TU of the four recipes but the new CP*.cpp (headers changed too: AmmoDamageInfo.h)"""
    import dll_recipes
    out = []
    for image in ('camerabehavior', 'sh3collisions', 'sh3sound', 'filemanager'):
        r = dll_recipes.RECIPES[image]
        for e, gl in dll_recipes.tu_entries(r):
            if not os.path.basename(e['cpp']).startswith('CP'):
                out.append((image, os.path.relpath(os.path.join(r['project'], e['cpp']), SRC3)))
    return out


def main(base, out):
    os.makedirs(out, exist_ok=True)
    bad = 0
    for image, rel in all_tus():
        stem = os.path.splitext(os.path.basename(rel))[0]
        obj = os.path.join(out, image + '_' + stem + '.obj')
        build_dll.compile_one(os.path.join(SRC3, rel), obj, False)
        same = h(obj) == h(os.path.join(base, image, 'obj', stem + '.obj'))
        bad += not same
        print('%-50s %s' % (rel, 'identical' if same else 'DIFFERENT'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
