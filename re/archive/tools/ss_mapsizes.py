"""Sizes of our functions in a relinked SH3Sound.act / LipsSync.act (from the link map: distance to the
next symbol, int3 padding included) next to the original size of the annotated address.

Usage: ss_mapsizes.py <sh3sound|lipssync> [substring]
Reads the annotations of the project's TUs (// FUNCTION: <IMAGE> 0x...) only to list the original
function sizes; our sizes come from E:\\SH3\\build\\relink\\<target>\\<image>.map.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_dis  # noqa: E402

MAPS = {'sh3sound': r'E:\SH3\build\relink\sh3sound\SH3Sound.map',
        'lipssync': r'E:\SH3\build\relink\lipssync\LipsSync.map'}


def main(argv):
    target = argv[0]
    sub = argv[1] if len(argv) > 1 else ''
    rows = []
    for line in open(MAPS[target]):
        m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', line)
        if m:
            rows.append((int(m.group(3), 16), m.group(2)))
    rows.sort()
    for i, (a, n) in enumerate(rows[:-1]):
        if sub in n:
            print('%08x %5d %s' % (a, rows[i + 1][0] - a, n[:90]))


if __name__ == '__main__':
    main(sys.argv[1:])
