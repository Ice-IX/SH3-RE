"""float_ops.py BEFORE AFTER IMAGE FUNC [FUNC...]: the float operations of functions, before against after.

For a function whose code changed only in integer work (register allocation, spills, a counter or pointer kept in a
register instead of a frame slot), the float results are unchanged when its float operations are the same, in the
same order, on the same constants and globals: under /arch:SSE2 every scalar SSE operation rounds to its own type, so
neither register allocation nor spilling can change a result.  This lists, per function, the SSE / x87 float
instructions with their non-frame operands (constants, globals, by symbol or content as v1_compare does) and
compares the two sequences.  Frame and register operands are left out (they are what the change moves).
Exit status 0 when every function's sequence is equal.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402
import v1_compare as v  # noqa: E402

FLOAT = re.compile(r'^(?:(?:add|sub|mul|div|min|max|sqrt|cmp|rcp|rsqrt)[sp][sd]|u?comis[sd]|cvt\w+|f\w+|'
                   r'(?:and|andn|or|xor)p[sd]|unpck\w+p[sd]|shufp[sd]|movmskp[sd])$')


def ops(img, md, name, table):
    s, e = table[name]
    seq = []
    for m, h, toks in v.normalise(img, md, s, e, True):
        if FLOAT.match(m):
            seq.append((m, tuple(t for t in toks if not t.startswith('L+'))))
    return seq


def table_of(img):
    t = {}
    for n, o, s, e in v.function_bounds(img):
        t.setdefault(n, (s, e))
    return t


def main():
    before, after, image = sys.argv[1:4]
    a, b = v.Image(os.path.join(before, image)), v.Image(os.path.join(after, image))
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    ta, tb = table_of(a), table_of(b)
    bad = 0
    for f in sys.argv[4:]:
        sa, sb = ops(a, md, f, ta), ops(b, md, f, tb)
        same = len(sa) == len(sb) and all(x[0] == y[0] and len(x[1]) == len(y[1]) and
                                          all(v.same_tok(p, q) for p, q in zip(x[1], y[1])) for x, y in zip(sa, sb))
        print('%-5s %4d -> %4d float ops  %s' % ('SAME' if same else 'DIFF', len(sa), len(sb), f))
        if not same:
            bad += 1
            k = next((i for i, (x, y) in enumerate(zip(sa, sb)) if x != y), min(len(sa), len(sb)))
            print('      first at %d: %s | %s' % (k, sa[k:k + 3], sb[k:k + 3]))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
