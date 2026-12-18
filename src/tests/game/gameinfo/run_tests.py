r"""Build and run the unit tests of gameinfo.cpp with
the original toolchain.

Usage: python run_tests.py [--vs2022]
The real TUs are compiled exactly like for matching (project build.json, through the
e:\ubi_projects junction); every engine/DLL import they reference is satisfied by a
generated stub (/alternatename), CRT imports come from msvcrt.lib (msvcr71.dll).
Pattern copied from src/tests/sh3commands/run_tests.py.
"""
import os
_SRC = os.path.abspath(__file__).rsplit(os.sep + 'tests' + os.sep, 1)[0]   # this tree's src/
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
import buildlib as S  # noqa: E402
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
from coff import CoffObject  # noqa: E402

PROJ = os.path.join(_SRC, r'silenthunter_root\silenthunter3\src\game')
TUS = ["gameinfo.cpp"]
MSVCRT_DIR = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
OUT = os.path.join(HERE, 'build')

# Imports the tests exercise get real stand-ins; everything else aborts if called.
REAL = {
    '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_stub_pEngAlloc',
    '__imp_?EngFree@@YAXPAX@Z': '_stub_pEngFree',
    '__imp_?WriteMessage@@3P6AXPAD@ZA': '_stub_pWriteMessageVar',
    # the 19 CIniFile globals are constructed/destroyed at startup/exit
    '__imp_??0CIniFile@@QAE@PBD_N@Z': '_stub_pNoop8',
    '__imp_??1CIniFile@@UAE@XZ': '_stub_pNoop0',
}
CRT = ('__imp__sprintf', '__imp__fopen', '__imp__fclose', '__imp__fseek', '__imp__fread',
       '__imp__sscanf', '__imp__atol', '__imp__abs', '__fltused', '__ftol2', '__imp__memmove')

STUB_C = r'''
#include <stdio.h>
#include <stdlib.h>
static void *EngAllocStub(unsigned size, const char *f, int l) { (void)f; (void)l; return malloc(size); }
static void EngFreeStub(void *p) { free(p); }
static void Unexpected(void) { printf("unexpected engine call\n"); exit(2); }
void *stub_pEngAlloc = (void *)EngAllocStub;
void *stub_pEngFree = (void *)EngFreeStub;
void (*stub_WriteMessage)(char *) = 0;
void *stub_pWriteMessageVar = &stub_WriteMessage;
void *stub_pUnexpected = (void *)Unexpected;
static void __stdcall Noop8(int a, int b) { (void)a; (void)b; }
static void Noop0(void) {}
void *stub_pNoop8 = (void *)Noop8;
void *stub_pNoop0 = (void *)Noop0;
void stub_Unexpected(void) { Unexpected(); }
'''


def run(cmd, cwd=None, env=None):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout + r.stderr)
        raise SystemExit('failed: %s' % ' '.join(cmd[:2]))
    return r


def main_vs2022():
    """--vs2022 (stage 3a WP8): the same TU(s), test and stubs built by the pinned VS2022 toolset with the 3a flags
    into build\\vs2022 (../vs2022.py build_stub_test: the imports bound on the linker's unresolved list)."""
    sys.path.insert(0, os.path.join(HERE, '../..'))
    import vs2022
    return vs2022.build_stub_test(PROJ, TUS, os.path.join(HERE, 'test_gameinfo.cpp'), STUB_C, REAL,
                                  os.path.join(OUT, ('vs2022_x64' if '--x64' in sys.argv else 'vs2022')), [PROJ, os.path.join(PROJ, '..', 'MessageNet'), os.path.join(PROJ, '..', 'menubase'), os.path.join(_SRC, r'silenthunter_root\lib\include')])


def main():
    if '--vs2022' in sys.argv:
        return main_vs2022()
    os.makedirs(OUT, exist_ok=True)
    objs, undefined, defined = [], set(), set()
    for tu in TUS:
        proj_dir, cfg = S.find_build_json(os.path.join(PROJ, tu))
        obj = os.path.join(OUT, os.path.splitext(tu)[0] + '.obj')
        S.compile_tu(os.path.join(PROJ, tu), proj_dir, cfg, obj)
        objs.append(obj)
        for s in CoffObject.load(obj).symbols:
            if s.sclass == 2:
                (undefined if s.secnum == 0 else defined).add(s.name)
    lines = [STUB_C]
    for name in sorted(undefined - defined):
        if name in CRT:
            continue
        if name in REAL:
            target = REAL[name]
        elif name.startswith('__imp_'):
            target = '_stub_pUnexpected'
        else:
            target = '_stub_Unexpected'
        lines.append('#pragma comment(linker, "/alternatename:%s=%s")' % (name, target))
    stub_c = os.path.join(OUT, 'stubs.c')
    open(stub_c, 'w').write('\n'.join(lines) + '\n')
    env = dict(os.environ, INCLUDE=os.pathsep.join([PROJ] + SYSTEM_INCLUDES),
               LIB=os.pathsep.join([MSVCRT_DIR] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl = os.path.join(VC, 'bin', 'cl.exe')
    flags = ['/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG',
             '/I' + os.path.join(_SRC, r'silenthunter_root\lib\include'), '/I' + os.path.join(PROJ, '..', 'MessageNet'), '/I' + os.path.join(PROJ, '..', 'menubase')]
    run([cl] + flags + ['/Fo' + os.path.join(OUT, 'test_gameinfo.obj'),
                        os.path.join(HERE, 'test_gameinfo.cpp')], env=env)
    run([cl] + flags + ['/Fo' + os.path.join(OUT, 'stubs.obj'), stub_c], env=env)
    exe = os.path.join(OUT, 'test_gameinfo.exe')
    run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/subsystem:console', '/nodefaultlib:msvcprt.lib', '/out:' + exe,
         os.path.join(OUT, 'test_gameinfo.obj')] + objs + [os.path.join(OUT, 'stubs.obj'),
         'msvcrt.lib', 'kernel32.lib'], env=env)
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    sys.stdout.write(r.stdout + r.stderr)
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
