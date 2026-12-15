r"""dshow.py KEY ORIGVA OURVA [N] [--out OUT]: N bytes (default 0x40) of data at the two addresses as dwords, with
relocated dwords named (the original by its annotations, ours by the map) and the code that refers to them.
Triage helper of datacmp.py."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402


def main(argv):
    out = EC.OUT_DEFAULT
    if '--out' in argv:
        out = argv[argv.index('--out') + 1]
        del argv[argv.index('--out'):argv.index('--out') + 2]
    key, ova, nva = argv[0], int(argv[1], 16), int(argv[2], 16)
    n = int(argv[3], 16) if len(argv) > 3 else 0x40
    tmp = EC.Tmp()
    try:
        ck = EC.open_checker(key, out, tmp)
        refs = {}
        for side in (ck.O, ck.N):
            d = {}
            for r in side.pe.relocs:
                d.setdefault(side.pe.u32(r), []).append(r)
            refs[id(side)] = d
        for label, side, va, nm in (('original', ck.O, ova, ck.oname), ('ours', ck.N, nva, ck.nname)):
            print('== %s %08x %s' % (label, va, nm(va)))
            b = side.pe.read(va, n) or b''
            for k in range(0, len(b) - 3, 4):
                a = va + k
                x = int.from_bytes(b[k:k + 4], 'little')
                t = ''
                if a in side.pe.relocs:
                    t = '-> ' + nm(x)
                who = refs[id(side)].get(a, [])
                w = (' <- ' + ', '.join(nm(r)[:50] for r in who[:3])) if who else ''
                print('  %08x +%03x %08x %r %s%s' % (a, k, x, b[k:k + 4], t[:90], w))
    finally:
        tmp.close()


if __name__ == '__main__':
    main(sys.argv[1:])
