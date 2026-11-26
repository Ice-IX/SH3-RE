r"""initcmp.py KEY ORIGTABLE OURTABLE [--out OUT]: the CRT initializer tables (__xc_a .. __xc_z: the dynamic
initializers `_$E<n>` of the static objects) of both sides: the entry counts, and for every original entry the
entries of ours its code walks to (callcheck's whole-function walk, targets resolved recursively), in any order (the
link order of the initializers may differ).  Read only."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402
from eoscommon import C  # noqa: E402


def entries(side, va):
    out = []
    va += 4                         # (the leading 0 of __xc_a)
    while va in side.pe.relocs:
        out.append(side.pe.u32(va))
        va += 4
    return out


def main(argv):
    out = EC.OUT_DEFAULT
    if '--out' in argv:
        out = argv[argv.index('--out') + 1]
        del argv[argv.index('--out'):argv.index('--out') + 2]
    key, to, tn = argv[0], int(argv[1], 16), int(argv[2], 16)
    tmp = EC.Tmp()
    try:
        ck = EC.open_checker(key, out, tmp)
        eo, en = entries(ck.O, to), entries(ck.N, tn)
        print('%s: original %d initializers, ours %d' % (key, len(eo), len(en)))
        used = set()
        bad = 0
        for x in eo:
            hit = None
            for y in en:
                if y in used:
                    continue
                if ck.walk(x, y, C.code_extent(ck.N, y))[0] == 'OK':
                    hit = y
                    break
            if hit is None:
                bad += 1
                print('  original %08x: no initializer of ours walks equal' % x)
            else:
                used.add(hit)
                print('  original %08x = ours %08x %s' % (x, hit, ck.nname(hit)))
        for y in en:
            if y not in used:
                print('  ours %08x %s: no original counterpart' % (y, ck.nname(y)))
        print('%s: %d unmatched original, %d unmatched ours' % (key, bad, len(set(en) - used)))
    finally:
        tmp.close()


if __name__ == '__main__':
    main(sys.argv[1:])
