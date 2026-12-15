"""EventCamera.act: size of each original function (to the next one, int3 padding stripped) next
to the sizes of our COMDATs that can stand for it (experiment aid; ec_order.TARGET).

Usage: ec_sizes.py <dir with EventCamera.obj and EvLaunch.obj> [--all]
`<<<` marks a function whose size none of our candidates has.
"""
import os
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ec_order  # noqa: E402
from coff import CoffObject  # noqa: E402

ORIGINAL = r'E:\SH3\vanilla\steam\EventCamera.act'


def main(argv):
    pe = pefile.PE(ORIGINAL)
    targets = ec_order.TARGET
    ends = [a for a, _ in targets[1:]] + [0x10003a5c]
    ours = {}
    for o in ('EventCamera.obj', 'EvLaunch.obj'):
        obj = CoffObject.load(os.path.join(argv[0], o))
        for sec in obj.sections:
            if sec.name.startswith('.text'):
                for s in obj.symbols_in(sec.index):
                    if s.sclass == 2:
                        ours[s.name] = sec.size
    total = 0
    for (a, p), e in zip(targets, ends):
        d = pe.get_data(a - pe.OPTIONAL_HEADER.ImageBase, e - a)
        n = len(d)
        while n and d[n - 1] == 0xcc:
            n -= 1
        alts = p.split('|')
        szs = sorted({sz for nm, sz in ours.items() if any(x in nm for x in alts)})
        bad = n not in szs
        total += bad
        if bad or '--all' in argv:
            print('%08x orig %4d ours %-14s %s%s' % (a, n, szs, p[:60], '  <<<' if bad else ''))
    print('%d functions with a different size' % total)


if __name__ == '__main__':
    main(sys.argv[1:])
