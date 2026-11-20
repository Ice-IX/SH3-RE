"""Move marked lines of a source file to their original line numbers (Sound.act TUs).

A line ending in `//@L<n>` must have __LINE__ n (EngAlloc).  For each marker in file order, blank
lines are inserted before the statement that holds it (or blank lines directly above that
statement are removed) until it lands on line n.  When blank lines cannot bring it up far enough,
a `#line` directive marked `// LAYOUT (snd3_pad)` is put before the statement (a layout directive,
not original source: the original had less code above this point).  Directives the tool wrote
earlier are removed first, so the tool can be rerun after edits.  A marker on a continuation line
moves the whole statement (from the line after the previous `;`, `{` or `}` line).

Usage: python re/tools/snd3_pad.py FILE...
"""
import re
import sys

MARK = re.compile(r'//@L(\d+)\s*$')
LAYOUT = '// LAYOUT (snd3_pad)'


def pad(path):
    """Move the marked lines of one file to their line numbers (see the module docstring)."""
    lines = [l for l in open(path).read().split('\n') if not l.endswith(LAYOUT)]
    i = 0
    last_fixed = -1
    offset = 0            # effective line = physical index + 1 + offset
    while i < len(lines):
        m = MARK.search(lines[i])
        if not m:
            i += 1
            continue
        want = int(m.group(1))
        cur = i + 1 + offset
        if cur == want:
            last_fixed = i
            i += 1
            continue
        j = i
        while j - 1 > last_fixed and not re.search(r'[;{}]\s*(//.*)?$', lines[j - 1]) and lines[j - 1].strip() != '' \
                and not MARK.search(lines[j - 1]):
            j -= 1
        if cur < want:
            lines[j:j] = [''] * (want - cur)
            i += want - cur
        else:
            need = cur - want
            k = j
            while need and k - 1 > last_fixed and lines[k - 1].strip() == '':
                del lines[k - 1]
                k -= 1
                i -= 1
                need -= 1
            if need:
                # #line n gives the NEXT line number n: the statement start becomes want - (i - k)
                lines.insert(k, '#line %d %s' % (want - (i - k), LAYOUT))
                i += 1
                offset = (want - (i - k - 1)) - (k + 2)
                print('%s: #line before line %d (marker %d)' % (path, k + 1, want))
        last_fixed = i
        i += 1
    open(path, 'w').write('\n'.join(lines))
    return True


if __name__ == '__main__':
    sys.exit(0 if all([pad(p) for p in sys.argv[1:]]) else 1)
