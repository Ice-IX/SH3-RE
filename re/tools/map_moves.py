"""map_moves.py BASE_RUN RUN [N]: public symbols whose address differs between two relinks' maps (sh3.exe.map),
in address order of the base, with the delta; prints where each new delta starts (first N changes)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from set_datadiff import load_map


def main():
    a, b = load_map(sys.argv[1]), load_map(sys.argv[2])
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    bb = {}
    for va, name, obj in b:
        bb.setdefault(name, va)
    last, shown = 0, 0
    for va, name, obj in a:
        if name not in bb:
            continue
        d = bb[name] - va
        if d != last:
            print('%#x %-60s %-50s delta %+d (was %+d)' % (va, name[:60], obj[:50], d, last))
            last = d
            shown += 1
            if shown >= n:
                break
    gone = [x for x in a if x[1] not in bb]
    new = [x for x in b if x[1] not in {y[1] for y in a}]
    print('only in base: %d, only in run: %d' % (len(gone), len(new)))
    for x in gone[:15]:
        print('  base only %#x %s %s' % x)
    for x in new[:15]:
        print('  run only  %#x %s %s' % x)


if __name__ == '__main__':
    main()
