"""Keep __LINE__-sensitive code on its original line (SH3Sound.act / LipsSync.act sources).

A line `//@@PAD <N>` is followed by padding lines `//`; the first line after the padding that
contains `__LINE__` (EngAlloc / new(__FILE__, __LINE__)) must be line N.  The tool recomputes the
padding of every marker in order (idempotent) and fails if a target cannot be reached.

Usage: ss_pad.py <file.cpp|file.h> [...]
"""
import re
import sys


def pad(path):
    """Expand each `//@@PAD <n>` line of the file into padding up to line n."""
    lines = open(path, encoding='latin1').read().split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'\s*//@@PAD (\d+)\s*$', lines[i])
        if not m:
            i += 1
            continue
        target = int(m.group(1))
        j = i + 1
        while j < len(lines) and lines[j] == '//':
            j += 1
        del lines[i + 1:j]
        k = i + 1
        while k < len(lines) and '__LINE__' not in lines[k]:
            k += 1
        need = target - (k + 1)
        if need < 0:
            raise SystemExit('%s: marker at line %d: line %d already past %d' % (path, i + 1, k + 1, target))
        lines[i + 1:i + 1] = ['//'] * need
        i += 1 + need
    open(path, 'w', encoding='latin1', newline='\n').write('\n'.join(lines))


if __name__ == '__main__':
    for p in sys.argv[1:]:
        pad(p)
