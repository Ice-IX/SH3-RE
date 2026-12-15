"""Expand a TU template: every line `//@L <n>` is replaced by `//` padding lines so that the line
after it is source line <n> (keeps EngAlloc __LINE__ values without hand counting).

Usage: sc_tpl.py <template> <out.cpp>
"""
import re
import sys


def expand(text):
    """Return text with every `//@L <n>` line replaced by '//' padding up to line n."""
    out = []
    for ln in text.split('\n'):
        m = re.match(r'\s*//@L (\d+)\s*$', ln)
        if m:
            n = int(m.group(1))
            cur = len(out) + 1
            if cur > n:
                raise SystemExit('template: line %d is already past %d' % (cur, n))
            out += ['//'] * (n - cur)
        else:
            out.append(ln)
    return '\n'.join(out)


def main(argv):
    src, dst = argv
    with open(src, encoding='latin-1') as f:
        text = expand(f.read())
    with open(dst, 'w', encoding='latin-1', newline='\n') as f:
        f.write(text)


if __name__ == '__main__':
    main(sys.argv[1:])
