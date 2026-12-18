r"""layout/run_views.py (stage 3c X3): a module's two views of its classes must have the same layout.

Usage: python run_views.py [--vs2022]

Kernel.h, FileManager.h, IMessageNet.h, property.h and StateMachine.h declare their classes twice: the DLL's own view
(<MODULE>_EXPORTS: the real member types, header inlines) and the client view every other image compiles against
(1.4b's ints where the DLL has pointers, opaque stand-ins).  On x86 both have the same sizes and offsets; on x64 an
int in one view and a pointer in the other split them (X3 found sKeyController::source and sConicLight's padding:
the x64 K1 test crashed on the first).  For every header the VS2022 compiler reports every class layout
(/d1reportAllClassLayout, /Zs) once without and once with the export macro; every class in both reports must have
the same size and member offsets, except a client stand-in of size 1 (declared but opaque: sBiCubicEvaluator,
sVisSector).  Without --vs2022 (the VC7.1 column) the x86 layouts are checked; --vs2022 checks x86 and x64 (the
x64 column of run_all.py --x64 shows that run).  Always the VS2022 compilers: VC7.1 lays out x86 as VS2022 x86 does
(LAYOUT_TABLE.tsv's x86 column is checked on both).  Exit status 0 = equal.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
sys.path.insert(0, TESTS)
import thistree  # noqa: E402,F401
import vs2022  # noqa: E402

GAME = os.path.normpath(os.path.join(TESTS, '..', r'silenthunter_root\silenthunter3\src'))
LIBINC = os.path.normpath(os.path.join(GAME, '..', '..', 'lib', 'include'))
# (header below GAME, its export macro)
HEADERS = [
    (r'Kernel\Kernel.h', 'KERNEL_EXPORTS'),
    (r'FileManager\FileManager.h', 'FILEMANAGER_EXPORTS'),
    (r'MessageNet\IMessageNet.h', 'MESSAGENET_EXPORTS'),
    (r'property\property.h', 'PROPERTY_EXPORTS'),
    (r'StateMachine\StateMachine.h', 'STATEMACHINE_EXPORTS'),
    # X3 round 2b
    (r'SimData\SimData.h', 'SIMDATA_EXPORTS'),
    (r'MissionEngine\MissionEngine.h', 'MISSIONENGINE_EXPORTS'),
]
# what a header needs in front of it when its DLL's StdAfx.h order is not windows.h first
PRELUDE = {
    'SIMDATA_EXPORTS': '#include <stddef.h>\n#include "%s"\n' % os.path.join(GAME, r'Kernel\Kernel.h'),
}
OPAQUE = 1      # the size of a client stand-in (an empty struct)


def layouts(src, out, defs):
    r = vs2022.run([vs2022.cl(), '/nologo', '/c', '/Zs', '/MD', '/O2', '/I', GAME, '/I', os.path.join(GAME, 'Kernel'), '/I', LIBINC]
                   + vs2022.compile_flags() + defs + ['/d1reportAllClassLayout', src], out)
    if r.returncode:
        raise SystemExit('views: %s %s does not compile\n%s' % (src, ' '.join(defs), '\n'.join(l for l in (r.stdout + r.stderr).splitlines() if ' error ' in l)[:3000]))
    res, cur = {}, None
    for line in r.stdout.splitlines():
        m = re.match(r'class (\S+)\tsize\((\d+)\):', line)
        if m:
            cur = m.group(1)
            res[cur] = {'(size)': int(m.group(2))}
            continue
        m = re.match(r'\s*(\d+)\t\|((?: \|)*) (\w+)$', line)
        if cur and m:
            res[cur]['%d:%s' % (len(m.group(2)) // 2, m.group(3))] = int(m.group(1))
    return res


def check(arch, out):
    vs2022.set_arch(arch)
    fails = 0
    for hdr, macro in HEADERS:
        src = os.path.join(out, 'views_%s.cpp' % macro.lower())
        with open(src, 'w') as f:
            f.write(PRELUDE.get(macro, '#include <windows.h>\n#include <stddef.h>\n') +
                    '#include "%s"\n' % os.path.join(GAME, hdr))
        a, b = layouts(src, out, []), layouts(src, out, ['/D' + macro])
        both = sorted(set(a) & set(b))
        bad = []
        for c in both:
            if a[c]['(size)'] == OPAQUE and b[c]['(size)'] != OPAQUE:
                continue
            d = [(k, a[c][k], b[c][k]) for k in a[c] if k in b[c] and a[c][k] != b[c][k]]
            if d:
                bad.append('%s: client / DLL %s' % (c, ', '.join('%s %d / %d' % x for x in d[:4])))
        for line in bad:
            print('FAIL %s %s %s' % (arch, hdr, line))
        print('%s %s: %d classes in both views, %d differ' % (arch, hdr, len(both), len(bad)))
        fails += len(bad)
    return fails


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    out = os.path.join(HERE, 'build', 'views')
    os.makedirs(out, exist_ok=True)
    fails = sum(check(arch, out) for arch in (['x86', 'x64'] if '--vs2022' in argv else ['x86']))
    print('views: %s' % ('passed' if not fails else 'FAILED (%d)' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
