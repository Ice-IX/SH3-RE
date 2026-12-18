r"""run_ftol.py [--n N]: D13 (STAGE3C_WORKPLAN.md, Modernization/Ftol.h): x64's SH3_FTOL & co. against x86's casts.

test_ftol.cpp is built twice with the pinned VS2022 toolset and the images' flags: x86 (with vs\shared\ftol_compat.cpp,
as every x86 image) and x64. On x86 each of its ten conversions ((int), (short), (unsigned), (__int64),
(unsigned __int64) of a double and of a float that arrive on the x87 stack) must call one of ftol_compat's helpers
(checked on the program's map with vs\ftol_sites.py), so the x86 results are the images' results; on x64 the same
lines are SH3_FTOL & co. Both programs convert the same inputs (edge cases, every power of two from 2^-2 to 2^66 and
its neighbours, NaNs, infinities, and N random values: default 2,000,000) and the two outputs must be equal byte for
byte. A few anchors of VC7.1's semantics are checked on the x86 output ((int)3e9 == -1294967296, (int)1e20 == 0,
(int)NaN == 0). Run once by run_all (a differential of both architectures). Exit status 0 = equal.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
REPO = os.path.abspath(os.path.join(TESTS, '..', '..'))
sys.path.insert(0, TESTS)
sys.path.insert(0, os.path.join(REPO, 'vs'))
import vs2022  # noqa: E402
import ftol_sites  # noqa: E402

ROW = struct.Struct('<QihhI4xqQihhI4xqQii')   # test_ftol.cpp's Row (80 bytes; 4-byte gaps before the __int64s)
CONVERSIONS = ['CvI', 'CvS', 'CvU', 'CvLL', 'CvULL', 'CvFI', 'CvFS', 'CvFU', 'CvFLL', 'CvFULL', 'CvFloor']


def build(arch, out):
    vs2022.set_arch(arch)
    os.makedirs(out, exist_ok=True)
    extra = []
    if arch == 'x86':
        extra = [vs2022.ftol_obj(out)]
    exe = os.path.join(out, 'test_ftol.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/Oy', '/GF', '/Gy', '/GS-', '/MD'] + vs2022.compile_flags() +
                   ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, 'test_ftol.cpp'),
                    os.path.join(HERE, 'test_ftol_ret.cpp')] + extra +
                   ['/link', '/MAP:' + os.path.join(out, 'test_ftol.map')], out)
    if r.returncode:
        raise SystemExit('%s build failed\n%s' % (arch, r.stdout + r.stderr))
    return exe


def run(exe, out, n):
    import subprocess
    res = os.path.join(out, 'ftol.bin')
    r = subprocess.run([exe, res, str(n)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('%s failed: %s' % (exe, r.stdout + r.stderr))
    return open(res, 'rb').read()


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    n = 2000000
    if '--n' in argv:
        n = int(argv[argv.index('--n') + 1])
    base = os.path.join(HERE, 'build', 'ftol')
    x86 = build('x86', os.path.join(base, 'x86'))
    # every conversion of the x86 program goes through an x87 helper of ftol_compat.cpp (as in the images)
    calls = {}
    for fn, _, _, _, h in ftol_sites.sites(x86):
        calls.setdefault(fn.lstrip('?').split('@')[0], set()).add(h)
    missing = [c for c in CONVERSIONS if c not in calls]
    for c in CONVERSIONS:
        print('x86 %-7s -> %s' % (c, ', '.join(sorted(calls.get(c, ()))) or 'NO x87 HELPER'))
    if missing:
        print('ftol: FAILED (x86 conversions without an x87 helper: %s)' % ', '.join(missing))
        return 1
    a = run(x86, os.path.join(base, 'x86'), n)
    x64 = build('x64', os.path.join(base, 'x64'))
    b = run(x64, os.path.join(base, 'x64'), n)
    rows = len(a) // ROW.size
    print('rows: x86 %d, x64 %d' % (rows, len(b) // ROW.size))
    fails = 0
    # anchors: VC7.1's results on x86 (the first rows are EDGES[k], -EDGES[k] in order)
    byval = {}
    for k in range(rows):
        r = ROW.unpack_from(a, k * ROW.size)
        byval.setdefault(r[0], r)
    def bits(d):
        return struct.unpack('<Q', struct.pack('<d', d))[0]
    for val, field, want in ((3e9, 1, -1294967296), (-3e9, 1, 1294967296), (1e20, 1, 0), (4294967301.0, 1, 5),
                             (3e9, 4, 3000000000), (1e20, 5, -2 ** 63), (2147483648.0, 1, -2147483648),
                             (float('nan'), 1, 0), (float('inf'), 1, 0), (65535.7, 2, -1)):
        k = 0x7FF8000000000000 if val != val else bits(val)
        got = byval[k][field] if k in byval else None
        ok = got == want
        fails += not ok
        print('anchor x86 %-14r field %d: %r (want %r) %s' % (val, field, got, want, 'ok' if ok else 'FAIL'))
    if a != b:
        diff = [k for k in range(min(len(a), len(b)) // ROW.size)
                if a[k * ROW.size:(k + 1) * ROW.size] != b[k * ROW.size:(k + 1) * ROW.size]]
        for k in diff[:20]:
            print('DIFF row %d: x86 %r\n             x64 %r' % (k, ROW.unpack_from(a, k * ROW.size),
                                                               ROW.unpack_from(b, k * ROW.size)))
        print('%d row(s) differ%s' % (len(diff), '' if len(a) == len(b) else ', and the lengths'))
        fails += 1
    print('ftol: %s (%d inputs, 10 conversions each)' % ('passed' if not fails else 'FAILED', rows))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
