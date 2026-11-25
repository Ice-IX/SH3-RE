"""names.py ADDR... [--new OUR.act]: the names emucheck's Side knows at an address of the original (copy) and,
with --new, the address of each such name in our build."""
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402


def main(argv):
    new = None
    if '--new' in argv:
        i = argv.index('--new')
        new = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    src = dll_recipes.RECIPES['sh3collisions']['original']
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3collisions')
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map') if new else None
        for a in argv:
            va = int(a, 16)
            ns = sorted(o.pe.names.get(va, []))
            print('%08x: %s' % (va, ns))
            if n:
                for x in ns:
                    print('    ours %s' % ('%08x' % n.by_name[x] if x in n.by_name else '-'))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
