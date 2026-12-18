"""Build and run the Sea (FFT ocean) unit tests with the original toolchain.

Usage: python run_tests.py [--vs2022]
Sea.cpp and SeaFFT.cpp (the FFT, a TU of its own since the Sea split) are compiled exactly like for matching
(project build.json, through
the e:\\ubi_projects junction); every engine/DLL symbol it imports is satisfied by a
generated stub (/alternatename), CRT imports come from msvcrt.lib (msvcr71.dll).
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
MSVCRT_DIR = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
TUS = ['Sea.cpp', 'SeaFFT.cpp']
OUT = os.path.join(HERE, 'build')

# Imports the tests exercise get real stand-ins; everything else aborts if called.
REAL = {
    '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_stub_pEngAlloc',
    '__imp_?EngFree@@YAXPAX@Z': '_stub_pEngFree',
    '__imp_?WriteMessage@@3P6AXPAD@ZA': '_stub_pWriteMessageVar',
    '__imp_?Random32@@YAIXZ': '_stub_pRandom32',
    '__imp_?fastcos@@YAMM@Z': '_stub_pFastCos',
    '__imp_?fastsin@@YAMM@Z': '_stub_pFastSin',
    '__imp_?Normalize@@YAMAAY02M0@Z': '_stub_pNormalize',
}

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
void *stub_RuntimeClassList = 0;
void *stub_pRuntimeClassList = &stub_RuntimeClassList;
static void __stdcall Nop12(int a, int b, int c) { (void)a; (void)b; (void)c; }
static void __stdcall Nop0(void) {}
static int NopC(void) { return 1; }
void *stub_pNop12 = (void *)Nop12;
void *stub_pNop0 = (void *)Nop0;
void *stub_pNopC = (void *)NopC;
void *stub_pUnexpected = (void *)Unexpected;
void stub_Unexpected(void) { Unexpected(); }
int g_link_dummy;
#include <math.h>
static unsigned s_seed = 1;
static unsigned Random32Stub(void) { s_seed = s_seed * 1664525u + 1013904223u; return s_seed; }
static float FastCosStub(float a) { return (float)cos(a); }
static float FastSinStub(float a) { return (float)sin(a); }
static float NormalizeStub(float *out, float *in) { float l = (float)sqrt(in[0]*in[0]+in[1]*in[1]+in[2]*in[2]); if (l > 0) { out[0] = in[0]/l; out[1] = in[1]/l; out[2] = in[2]/l; } return l; }
void *stub_pRandom32 = (void *)Random32Stub;
void *stub_pFastCos = (void *)FastCosStub;
void *stub_pFastSin = (void *)FastSinStub;
void *stub_pNormalize = (void *)NormalizeStub;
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
    return vs2022.build_stub_test(PROJ, TUS, os.path.join(HERE, 'test_sea.cpp'), STUB_C, REAL,
                                  os.path.join(OUT, ('vs2022_x64' if '--x64' in sys.argv else 'vs2022')), [PROJ, os.path.join(PROJ, '..', 'MessageNet')])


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
    undefined = sorted(undefined - defined)
    crt = ('__imp__strcmpi', '__imp___strcmpi', '__imp__sprintf', '__imp__atoi', '__imp__isspace',
           '__imp__isalnum', '__fltused', '__imp__floor', '__imp__strcpy', '__imp__strcat')
    lines = [STUB_C]
    for name in undefined:
        if name in crt:
            continue
        if name in REAL:
            target = REAL[name]
        elif name.startswith('__imp_'):
            target = '_stub_pUnexpected'
        elif 'Link@@3HA' in name:
            target = '_g_link_dummy'
        else:
            target = '_stub_Unexpected'
        lines.append('#pragma comment(linker, "/alternatename:%s=%s")' % (name, target))
    stub_c = os.path.join(OUT, 'stubs.c')
    open(stub_c, 'w').write('\n'.join(lines) + '\n')

    env = dict(os.environ, INCLUDE=os.pathsep.join([PROJ, os.path.join(PROJ, '..', 'MessageNet')] + SYSTEM_INCLUDES),
               LIB=os.pathsep.join([MSVCRT_DIR] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl = os.path.join(VC, 'bin', 'cl.exe')
    flags = ['/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG']
    run([cl] + flags + ['/Fo' + os.path.join(OUT, 'test_sea.obj'),
                        os.path.join(HERE, 'test_sea.cpp')], env=env)
    run([cl] + flags + ['/Fo' + os.path.join(OUT, 'stubs.obj'), stub_c], env=env)
    exe = os.path.join(OUT, 'test_sea.exe')
    run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/subsystem:console', '/out:' + exe,
         os.path.join(OUT, 'test_sea.obj')] + objs + [os.path.join(OUT, 'stubs.obj'),
         'msvcrt.lib', 'kernel32.lib'], env=env)
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    sys.stdout.write(r.stdout + r.stderr)
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
