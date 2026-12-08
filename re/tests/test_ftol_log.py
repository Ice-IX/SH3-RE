"""vs/shared/ftol_compat.cpp's [Debug] FtolLog (STAGE3_PLAN 3b, before /arch:SSE2): built as the VS2022 images build it
(ftol_compat.cpp in each image), an exe and a DLL each with their own copy, compiled as x87 code calls the helper:

  * the casts give VC7.1's results with the log off and on (the log only watches);
  * _ftol2_sse keeps ecx and the caller's x87 registers;
  * one FtolLog.log for both images: a header per image, one S line per call site with the value and the result, a
    C line per site with its count when the image unloads; (unsigned) casts and in-range values are not logged;
  * FtolLog=0 (or no ini): no file;
  * vs\\ftollog_report.py names the functions from the maps.
Skips without the pinned VS2022 toolset."""
import os
import re
import shutil
import subprocess
import sys

import pytest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
VS = os.path.join(REPO, 'vs')
sys.path.insert(0, VS)
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))

DLL = r'''
volatile int dll_zero = 0;     /* "+ zero": not the last operation, so no tail jump to the helper */
extern "C" __declspec(dllexport) __declspec(noinline) int __cdecl dll_cast(double d) { return (int)d + dll_zero; }
'''

MAIN = r'''
#include <stdio.h>
#include <math.h>
extern "C" void __cdecl _ftol2_sse(void);
extern "C" __declspec(dllimport) int __cdecl dll_cast(double d);
volatile int zero = 0;
__declspec(noinline) int cast_int(double d) { return (int)d + zero; }
__declspec(noinline) int cast_short(double d) { return (short)d + zero; }
__declspec(noinline) unsigned cast_uint(double d) { return (unsigned)d; }
__declspec(noinline) void regs(double d)
{
    unsigned r_ecx; int res; double below;
    __asm {
        mov     ecx, 0x12345678
        fld1
        fld     d
        call    _ftol2_sse
        mov     res, eax
        mov     r_ecx, ecx
        fstp    below
    }
    printf("regs %d %08x %g\n", res, r_ecx, below);
}
int main()
{
    volatile double big = 3e9, nan = NAN, huge = 1e20, five = 5.5, neg = -3e9;
    int (*volatile ci)(double) = cast_int;            /* one call site each: no inlining into main */
    int (*volatile cs)(double) = cast_short;
    unsigned (*volatile cu)(double) = cast_uint;
    printf("int %d %d %d %d %d\n", ci(big), ci(big), ci(nan), ci(five), ci(neg));
    printf("short %d uint %u dll %d %d\n", cs(huge), cu(big), dll_cast(big), dll_cast(five));
    regs(big);
    return 0;
}
'''

EXPECTED_OUT = ('int -1294967296 -1294967296 0 5 1294967296\n'
                'short 0 uint 3000000000 dll -1294967296 5\n'
                'regs -1294967296 12345678 1\n')


@pytest.fixture(scope='module')
def built(tmp_path_factory):
    import vs_toolset
    try:
        t = vs_toolset.toolset()
    except RuntimeError as e:
        pytest.skip(str(e))
    out = str(tmp_path_factory.mktemp('ftollog'))
    for name, text in (('main.cpp', MAIN), ('dll.cpp', DLL)):
        with open(os.path.join(out, name), 'w', newline='\n') as f:
            f.write(text)
    # x87 code (the helper's callers: /arch:IA32 code such as libvorbis, and (int) of a value returned on the x87
    # stack, e.g. (int)floor(x), in the SSE2 images); toolchain_check.h is left out (it allows /arch:SSE2 only)
    common = [t['cl'], '/nologo', '/O2', '/fp:precise', '/MD', '/EHsc', '/std:c++17', '/arch:IA32']
    ftol = os.path.join(VS, 'shared', 'ftol_compat.cpp')
    for cmd in (common + ['/LD', 'dll.cpp', ftol, '/Fodll\\', '/Fetestdll.dll', '/link', '/MAP:testdll.map'],
                common + ['main.cpp', ftol, '/Fomain\\', '/Fetestftol.exe', 'testdll.lib', '/link',
                          '/MAP:testftol.map']):
        for d in ('dll', 'main'):
            os.makedirs(os.path.join(out, d), exist_ok=True)
        r = subprocess.run(cmd, cwd=out, env=t['env'], capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
    return out


def run(out, ini):
    ini_path = os.path.join(out, 'communitypatches.ini')
    log = os.path.join(out, 'FtolLog.log')
    for p in (ini_path, log):
        if os.path.exists(p):
            os.remove(p)
    if ini is not None:
        with open(ini_path, 'w') as f:
            f.write(ini)
    p = subprocess.run([os.path.join(out, 'testftol.exe')], cwd=out, capture_output=True, text=True)
    assert p.returncode == 0, p.stdout + p.stderr
    return p.stdout, (open(log).read() if os.path.exists(log) else None)


@pytest.mark.parametrize('ini', [None, '[Debug]\nFtolLog=0\n', '[Debug]\nFtolLog=off ; no\n', '[Debug]\n'])
def test_off_no_file_same_results(built, ini):
    stdout, log = run(built, ini)
    assert stdout == EXPECTED_OUT
    assert log is None


def test_on(built):
    stdout, log = run(built, '[Debug]\nFtolLog=1\n')
    assert stdout == EXPECTED_OUT
    lines = log.splitlines()
    assert sorted(l for l in lines if l.startswith('#')) == ['# testdll.dll FtolLog, format 1',
                                                           '# testftol.exe FtolLog, format 1']
    s = [l.split() for l in lines if l.startswith('S ')]
    c = {l.split()[1]: int(l.split()[2]) for l in lines if l.startswith('C ')}
    results = sorted((x[1].split('+')[0], x[2], x[3]) for x in s)
    # 3e9 (0x41e65a0bc0000000) -> 0xb2d05e00; NaN -> the indefinite value; 1e20 (short) likewise; -3e9 -> 0xffff...;
    # each site once, with its first value: cast_int (3e9 first), cast_short (1e20), regs (3e9), dll_cast (3e9)
    assert results == sorted([
        ('testftol.exe', 'v=c1e65a0bc0000000', 'r=ffffffff4d2fa200'),     # cast_int (-3e9: printf's arguments right to left)
        ('testftol.exe', 'v=4415af1d78b58c40', 'r=8000000000000000'),     # cast_short(1e20)
        ('testftol.exe', 'v=41e65a0bc0000000', 'r=00000000b2d05e00'),     # regs
        ('testdll.dll', 'v=41e65a0bc0000000', 'r=00000000b2d05e00'),      # dll_cast
    ]), log
    assert sorted(c.values()) == [1, 1, 1, 4]       # cast_int: 3e9 twice, NaN, -3e9 (5.5 is in range)
    assert set(c) == {x[1] for x in s}
    # the report names the functions from the maps
    r = subprocess.run([sys.executable, '-I', os.path.join(VS, 'ftollog_report.py'), os.path.join(built, 'FtolLog.log'),
                        '--maps', built], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
    for name, count in (('cast_int', 4), ('cast_short', 1), ('regs', 1), ('dll_cast', 1)):
        assert re.search(r'^\s*%d\s.*%s' % (count, name), r.stdout, re.M), (name, r.stdout)
    assert '-3000000000.0' in r.stdout and '1e+20' in r.stdout and 'ffffffff4d2fa200 1294967296' in r.stdout
