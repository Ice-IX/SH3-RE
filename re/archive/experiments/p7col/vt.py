"""vt.py ORIGVA NEWVA [N] --new OUR.act: the first N dwords of a table (vftable) on both sides, each with the
names of its target (original: reports; ours: map)."""
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402


def main(argv):
    i = argv.index('--new')
    new = argv[i + 1]
    argv = argv[:i] + argv[i + 2:]
    ova, nva = int(argv[0], 16), int(argv[1], 16)
    n = int(argv[2]) if len(argv) > 2 else 6
    src = dll_recipes.RECIPES['sh3collisions']['original']
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3collisions')
        w = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        for k in range(n):
            a, b = o.pe.u32(ova + 4 * k), w.pe.u32(nva + 4 * k)
            print('%2d  %08x %-50s | %08x %s' % (k, a, sorted(o.identity(a))[:2], b, sorted(w.identity(b))[:2]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
