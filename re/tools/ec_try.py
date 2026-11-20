"""Try source variants of one annotated function of an EventCamera TU (experiment aid).

Usage: ec_try.py <TU.cpp> <0xaddr> <variant-file> [--keep N]
The variant file holds alternatives separated by lines `=====`; each replaces the definition that
follows `// FUNCTION: EVENTCAMERA <addr>` (up to the first line that is exactly `}`, or the
single line when the definition is one line).  The line count of the replacement is padded with
`//` lines (or rejected when longer) so later __LINE__ values stay put.  For each alternative the
sh3match verdict for that address and the cm_cmp ratio are printed; the file is restored
afterwards unless --keep N names the alternative to keep (0-based).
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def span(lines, addr):
    i = lines.index('// FUNCTION: EVENTCAMERA %s' % addr)
    j = i + 1
    if lines[j].rstrip().endswith('}') and lines[j].count('{') == lines[j].count('}'):
        return i + 1, i + 1
    while lines[j] != '}':
        j += 1
    return i + 1, j


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('tu')
    ap.add_argument('addr')
    ap.add_argument('variants')
    ap.add_argument('--keep', type=int, default=None)
    a = ap.parse_args(argv)
    orig = open(a.tu).read()
    lines = orig.split('\n')
    s, e = span(lines, a.addr)
    n = e - s + 1
    alts = [v.strip('\n').split('\n') for v in open(a.variants).read().split('=====\n')]
    sym = None
    try:
        for k, alt in enumerate(alts):
            if len(alt) > n:
                print('#%d: %d lines > %d' % (k, len(alt), n))
                continue
            new = lines[:s] + alt + ['//'] * (n - len(alt)) + lines[e + 1:]
            open(a.tu, 'w').write('\n'.join(new))
            out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), a.tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r'^(\w+)\s+%s\s.*$' % a.addr[2:].lower(), out, re.M)
            verdict = m.group(0) if m else '(no binding) ' + out[-300:]
            tot = re.search(r': (\d+/\d+) annotated', out)
            ratio = ''
            if m and m.group(1) == 'DIFF':
                symm = re.search(r'line \d+\s+(\S+)', verdict)
                if symm:
                    c = subprocess.run([sys.executable, os.path.join(HERE, 'cm_cmp.py'), a.tu, symm.group(1), a.addr],
                                       capture_output=True, text=True).stdout
                    ratio = c.splitlines()[0].split(':')[-1].strip() if c else ''
            print('#%d: %s  [%s] %s' % (k, verdict[:110], tot.group(1) if tot else '?', ratio))
    finally:
        if a.keep is not None:
            alt = alts[a.keep]
            new = lines[:s] + alt + ['//'] * (n - len(alt)) + lines[e + 1:]
            open(a.tu, 'w').write('\n'.join(new))
        else:
            open(a.tu, 'w').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
