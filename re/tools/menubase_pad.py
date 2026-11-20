r"""Keep functions on their original __LINE__.

A source line ending in the marker  // @line N  must end up as line N.  The script
first collapses every run of blank lines to a single blank line, then, for each marker
(top to bottom), inserts blank lines just before the annotation block ("// FUNCTION:" /
"// STUB:" comment lines) that precedes the marker.  Fails if a marker is already
past its target.

Usage: menubase_pad.py <file> [<file> ...]
"""
import re
import sys

MARK = re.compile(r'//\s*@line\s+(\d+)')
ANNOT = re.compile(r'^\s*//\s*(FUNCTION|STUB)\s*:')


def pad(path):
    """Pad one file in place (written back with LF line endings); False if a marker is too late."""
    lines = open(path, encoding='latin1').read().split('\n')
    out = []
    for l in lines:
        if l.strip() == '' and out and out[-1].strip() == '':
            continue
        out.append(l)
    lines = out
    i = 0
    ok = True
    while i < len(lines):
        m = MARK.search(lines[i])
        if m:
            target = int(m.group(1))
            cur = i + 1
            if cur > target:
                print('%s: line %d wants %d (too late by %d)' % (path, cur, target, cur - target))
                ok = False
            elif cur < target:
                j = i
                while j > 0 and not ANNOT.match(lines[j]):
                    j -= 1
                while j > 0 and ANNOT.match(lines[j - 1]):
                    j -= 1
                if any(MARK.search(lines[k]) for k in range(j, i)):
                    j = i       # not the function's first marker: pad inside the body
                n = target - cur
                lines[j:j] = [''] * n
                i += n
        i += 1
    open(path, 'w', encoding='latin1', newline='\n').write('\n'.join(lines))
    return ok


if __name__ == '__main__':
    sys.exit(0 if all([pad(p) for p in sys.argv[1:]]) else 1)
