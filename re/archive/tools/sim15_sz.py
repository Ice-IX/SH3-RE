r"""Sizes of DIFF functions in an ltcgmatch --show report (build/sim8_show.txt by default): for each
DIFF/STUB block, the last offset on our side and on the original's side, and the calls ours makes.

Usage: python re/tools/sim15_sz.py <addr> [<addr> ...] [--file F]
"""
import re
import sys


def main(argv):
    f = r'E:\SH3\build\sim8_show.txt'
    if '--file' in argv:
        i = argv.index('--file')
        f = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    want = set(a.lower().replace('0x', '') for a in argv)
    cur, ours, orig, calls = None, 0, 0, []
    out = []

    def flush():
        if cur:
            out.append('%s ours~0x%x orig~0x%x  calls: %s' % (cur, ours, orig, ' '.join(calls[:30])))
    for line in open(f):
        m = re.match(r'^(DIFF|STUB|MATCH)\s+([0-9a-f]{8})', line)
        if m:
            flush()
            cur = m.group(2) if m.group(2) in want else None
            ours, orig, calls = 0, 0, []
            continue
        if cur and line.startswith('    '):
            l, _, r = line.partition('!=')
            ml = re.match(r'\s+([0-9a-f]{4,}) ', l)
            if ml and ml.group(1):
                ours = max(ours, int(ml.group(1), 16))
                if ' call ' in l:
                    calls.append(l.split('call')[1].strip()[:14])
            mr = re.match(r'\s+([0-9a-f]{4,}) ', r) if r else re.match(r'\s+\S+.{60}\s+([0-9a-f]{4,}) ', l)
            if mr:
                orig = max(orig, int(mr.group(1), 16))
    flush()
    print('\n'.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
