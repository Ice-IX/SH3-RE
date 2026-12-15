"""refs.py VA [VA...] [--new OUR.act]: every dword in the original SH3Sim.act (a copy read as data) equal to VA
(vftable slots, pointers) and every rel32 call / jmp to it, with the containing named function / datum; with
--new, VA is looked up in our build instead.  (P8 review aid.)"""
import os
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402


def main(argv):
    new = argv[argv.index('--new') + 1] if '--new' in argv else None
    vas = [int(a, 16) for a in argv if not a.startswith('--') and a != new]
    tmp = tempfile.mkdtemp(prefix='p8refs_')
    try:
        if new:
            side = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        else:
            src = dll_recipes.RECIPES['sh3sim']['original']
            copy = os.path.join(tmp, os.path.basename(src))
            shutil.copyfile(src, copy)
            side = E.Side('original', copy, image='sh3sim')
        pe = side.pe
        for va in vas:
            print('== %08x %s' % (va, sorted(pe.names.get(va, [])) or ''))
            for name, sva, vs, ch, rp, rn in pe.sections:
                d = pe.raw[rp:rp + rn]
                for i in range(len(d) - 3):
                    if struct.unpack_from('<I', d, i)[0] == va:
                        print('  dword at %08x %s in %s' % (sva + i, name, pe.containing(sva + i)))
                    if d[i] in (0xe8, 0xe9) and i + 5 <= len(d) and \
                            (sva + i + 5 + struct.unpack_from('<i', d, i + 1)[0]) & 0xffffffff == va:
                        print('  rel32 %s at %08x in %s' % ('call' if d[i] == 0xe8 else 'jmp', sva + i,
                                                          pe.containing(sva + i)))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
