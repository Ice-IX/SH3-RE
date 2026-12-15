r"""fncmp2.py A.dll B.dll: compare every named function of two of OUR builds (maps next to them) instruction by
instruction (relocated operands / call targets by name, see sbs.dis; branch targets as offsets).  Prints the
functions whose code differs and those present on one side only.  (kmsaa/fncmp.py for any image; P3 scratch.)"""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import os
import sys

sys.path.insert(0, _HERE)
sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import sbs  # noqa: E402


def funcs(path):
    s = E.Side(os.path.basename(path), path, map_path=os.path.splitext(path)[0] + '.map')
    out = {}
    for va in s.code_starts:
        if not s.pe.is_code(va):
            continue
        names = sorted(s.pe.names[va])
        key = names[0]
        if key.startswith(('_$E', '$L', '__ehhandler')):
            continue
        out[key] = [x for _, x in sbs.dis(s, va, s.extent(va), va)]
    return out


a, b = funcs(sys.argv[1]), funcs(sys.argv[2])
common = sorted(set(a) & set(b))
diff = [n for n in common if a[n] != b[n]]
print('%d common functions, %d differ; only in A: %d, only in B: %d' % (
    len(common), len(diff), len(set(a) - set(b)), len(set(b) - set(a))))
for n in diff:
    print('  differs:', n)
for n in sorted(set(a) ^ set(b)):
    print('  one side:', 'A' if n in a else 'B', n)
