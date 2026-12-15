"""EffectManagers.act / SH3Sound.act helper: the .text range of every object in a relink map
(addresses that only one object's symbols use; ICF-shared addresses are ignored), next to
known original ranges.

Usage: python em_objmap.py <map file> [obj=lo-hi ...]
"""
import re
import sys


def ranges(mapfile):
    """{object: (lowest, highest) .text symbol address} over addresses only that object uses."""
    owners = {}
    for line in open(mapfile, encoding='latin1'):
        m = re.match(r'\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s.*?(\S+)\s*$', line)
        if m:
            owners.setdefault(int(m.group(2), 16), set()).add(m.group(3))
    out = {}
    for a, objs in sorted(owners.items()):
        if len(objs) == 1:
            o = objs.pop()
            lo, hi = out.get(o, (a, a))
            out[o] = (min(lo, a), max(hi, a))
    return out


def main(argv):
    want = dict(a.split('=') for a in argv[1:])
    for o, (lo, hi) in sorted(ranges(argv[0]).items(), key=lambda x: x[1]):
        w = want.get(o, '')
        print('%08x-%08x %-32s %s' % (lo, hi, o, w))


if __name__ == '__main__':
    main(sys.argv[1:])
