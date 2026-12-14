"""x87chk.py BEFORE AFTER V1LOG: x87 arithmetic (fadd / fsub / fmul / fdiv / fsqrt ...) of the functions V1 lists as
changed or added, before against after, per image; prints every function whose count went up and the image totals.

Under /arch:SSE2 /fp:precise the SSE path rounds every float operation, but a st(0) return (the CRT's math, a float
function) that the compiler keeps on the x87 stack and does arithmetic on is not rounded between the operations.  A
change that removes a rounding device (volatile, noinline, forceinline) can create such a chain; this finds where.
Counts are by disassembly of the function's bytes, so a jump table after a ret can show up as x87 code: check each
function listed.  V1LOG: v1_compare.py's output with --show large enough to list every function.
"""
import collections
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402
import v1_compare as v  # noqa: E402

X87 = re.compile(r'^f(add|sub|subr|mul|div|divr|sqrt|prem|prem1|scale|rndint)p?$')
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def table(im):
    t = {}
    for n, o, s, e in v.function_bounds(im):
        t.setdefault(n, (s, e))
    return t


def count(im, t, n):
    if n not in t:
        return 0
    s, e = t[n]
    return sum(1 for i in md.disasm(im.read(s, e - s), 0) if X87.match(i.mnemonic))


def main():
    before, after, log = sys.argv[1:4]
    img, work = None, collections.defaultdict(list)
    for line in open(log):
        m = re.match(r'^(\S+\.(?:exe|dll|act))\s+identical', line)
        if m:
            img = m.group(1)
            continue
        m = re.match(r'^\s+(changed|added) (\S+)', line)
        if m and img:
            work[img].append(m.group(2))
    up = 0
    for name, funcs in work.items():
        a, b = v.Image(os.path.join(before, name)), v.Image(os.path.join(after, name))
        ta, tb = table(a), table(b)
        print('%-20s image x87 arithmetic %d -> %d' % (name, sum(count(a, ta, n) for n in ta),
                                                      sum(count(b, tb, n) for n in tb)))
        for n in funcs:
            ca, cb = count(a, ta, n), count(b, tb, n)
            if cb > ca:
                up += 1
                print('   UP %d -> %d  %s' % (ca, cb, n))
    print('functions with more x87 arithmetic:', up)
    return 1 if up else 0


if __name__ == '__main__':
    sys.exit(main())
