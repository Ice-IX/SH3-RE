"""fncode.py A.act B.act: p8sim/fncmp.py's list of functions whose instruction stream differs, split into CODE
(a difference before the function's last `ret`) and LAYOUT (differences only after the last ret: the int3
padding and switch tables, whose bytes are addresses of the other layout).  (N2)"""
import difflib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'p8sim'))
import fncmp  # noqa: E402


def last_ret(s):
    idx = [i for i, x in enumerate(s) if x.startswith('ret')]
    return idx[-1] if idx else len(s)


def main(a, b):
    ta, tb = fncmp.table(a), fncmp.table(b)
    code, layout = [], []
    for n in sorted(set(ta) & set(tb)):
        x, y = ta[n], tb[n]
        if x == y:
            continue
        lx, ly = last_ret(x), last_ret(y)
        (code if x[:lx + 1] != y[:ly + 1] else layout).append(n)
    print('%d common functions: %d differ in code, %d in layout only' % (len(set(ta) & set(tb)), len(code),
                                                                         len(layout)))
    for n in code:
        print('  CODE   ' + n)
    for n in layout:
        print('  layout ' + n)
    for n in sorted(set(ta) ^ set(tb)):
        print('  only in %s: %s' % ('A' if n in ta else 'B', n))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
