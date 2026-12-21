r"""check_crt_init.py [FOLDER ...]: every [Stability] switch initializer of the VS2022 build is where the C runtime calls it.

A switch is read by a pointer in the section .CRT$XCL (Stability/Stability.h STAB_CRT_INIT), which the C runtime calls
between __xc_a and __xc_z (.CRT$XCA / .CRT$XCZ).  A pointer outside that range is never called and its switch stays 0
(the original behaviour) whatever communitypatches.ini says: the x64 SH3Sim.act of 2026-12-20 had seven such
pointers, in sections named after themselves (an /LTCG placement; vs/shared/toolchain_check.h now declares the
section in every file).  This reads each image's linker map (<image>.map next to it) and checks every StabCrt_
symbol: same section as __xc_a, address in [__xc_a, __xc_z).

FOLDER defaults to the build_vs output folders build\vs2022\Release and build\vs2022\x64\Release; a folder without
maps is reported and skipped.  Exit status 1 when a pointer is outside the table.
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
SYM = re.compile(r'^ ([0-9a-fA-F]{4}):([0-9a-fA-F]{8}) +(\S+) +[0-9a-fA-F]{8,16} ', re.M)


def check_map(path):
    """(initializer count, list of problems) of one map."""
    text = open(path, encoding='latin-1').read()
    syms = {}
    for sec, off, name in SYM.findall(text):
        syms.setdefault(name, (int(sec, 16), int(off, 16)))
    x86 = '___xc_a' in syms                     # x86 decorates C names with a leading _
    if x86:
        syms = {n[1:]: v for n, v in syms.items() if n.startswith('_')}
    crt = [n for n in syms if n.startswith('StabCrt_')]
    if not crt:
        return 0, []
    a, z = syms.get('__xc_a'), syms.get('__xc_z')
    if not a or not z:
        return len(crt), ['no __xc_a / __xc_z in the map']
    bad = []
    for n in sorted(crt):
        sec, off = syms[n]
        if sec != a[0] or not (a[1] <= off < z[1]):
            bad.append('%s at %04x:%08x, outside the CRT table %04x:%08x-%08x' % (n, sec, off, a[0], a[1], z[1]))
    return len(crt), bad


def main(argv):
    folders = argv or [os.path.join(ROOT, 'build', 'vs2022', 'Release'), os.path.join(ROOT, 'build', 'vs2022', 'x64', 'Release')]
    failed = False
    checked = 0
    for folder in folders:
        maps = sorted(f for f in os.listdir(folder) if f.lower().endswith('.map')) if os.path.isdir(folder) else []
        if not maps:
            print('%s: no linker maps (not built), skipped' % folder)
            continue
        for m in maps:
            n, bad = check_map(os.path.join(folder, m))
            if not n:
                continue
            checked += 1
            if bad:
                failed = True
                print('FAIL %s: %d of %d switch initializers are never called:' % (os.path.join(folder, m), len(bad), n))
                for b in bad:
                    print('    ' + b)
            else:
                print('ok   %s: %d switch initializers in the CRT table' % (os.path.join(folder, m), n))
    print('%d image(s) checked' % checked)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
