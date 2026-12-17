"""Our math library, sh3libm (vs/thirdparty/musl: musl 1.2.6's libm; vs/shared/sh3_math.h sends the game's sin ... pow
to it; STAGE3_PLAN 3b, the float model).

  * the pieces agree: build_sh3libm.py's flags are sh3libm.vcxproj's, its musl sources are the manifest's files;
  * the game's sources leave the redirect nothing to miss: no std::sin etc., no hand declaration of a math function
    the function-like macros would turn into a second lm_* declaration;
  * the library, called as the game calls it: known correctly rounded values, the float functions are the double ones
    rounded, and the results do not depend on the caller's float model (an x87 caller, the 3a images, and an SSE2
    caller get the same bits: the library computes in SSE2 and only hands its result back).
The last group builds sh3libm.lib (tests skip when the musl sources are not extracted).
"""
import os
import re
import struct
import subprocess
import sys

import pytest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
VS = os.path.join(REPO, 'vs')
MUSL = os.path.join(VS, 'thirdparty', 'musl')
GAME = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
sys.path.insert(0, MUSL)
sys.path.insert(0, VS)
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
import build_sh3libm  # noqa: E402

FUNCS = ['sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'atan2', 'exp', 'log', 'log10', 'pow']


def _project():
    return open(os.path.join(MUSL, 'sh3libm.vcxproj'), encoding='utf-8-sig').read()


def test_script_flags_are_the_projects():
    p = _project()
    want = {'/TC': '<CompileAs>CompileAsC<', '/std:c11': '<LanguageStandard_C>stdc11<', '/O2': '<Optimization>MaxSpeed<',
            '/arch:SSE2': '<EnableEnhancedInstructionSet>StreamingSIMDExtensions2<',
            '/fp:precise': '<FloatingPointModel>Precise<', '/Gv': '<CallingConvention>VectorCall<',
            '/MD': '<RuntimeLibrary>MultiThreadedDLL<', '/GS-': '<BufferSecurityCheck>false<',
            '/W3': '<WarningLevel>Level3<', '/Gy': '<FunctionLevelLinking>true<', '/Zl': '<OmitDefaultLibName>true<',
            '/Zc:inline-': '<RemoveUnreferencedCodeData>false<'}
    flags = build_sh3libm.FLAGS
    for f, element in want.items():
        assert f in flags, f
        assert element in p, element
    defines = re.search(r'<PreprocessorDefinitions>([^<]*)</PreprocessorDefinitions>', p).group(1).split(';')
    assert sorted('/D' + d for d in defines if d and not d.startswith('%')) == \
        sorted(f for f in flags if f.startswith('/D'))
    assert 'toolchain_check.h;' in p and 'musl_names.h;' in p
    assert set(flags) - set(want) - {f for f in flags if f.startswith('/D')} == {'/nologo', '/c'}


def test_project_sources_are_the_manifests():
    import third_party
    files = third_party.manifest()['packages']['musl-1.2.6']['files']
    srcs = re.findall(r'<ClCompile Include="\$\(SH3MuslDir\)([^"]+)"', _project())
    assert srcs and len(srcs) == len(set(srcs))
    assert sorted(s.replace('\\', '/') for s in srcs) == sorted(f for f in files if f.endswith('.c'))
    assert 'COPYRIGHT' in files and 'src/internal/libm.h' in files


def _game_sources():
    for root, _dirs, fs in os.walk(GAME):
        for f in fs:
            if f.lower().endswith(('.cpp', '.h', '.c', '.inl', '.hpp')):
                yield os.path.join(root, f)


def test_game_calls_no_std_math():
    """<cmath>'s `using ::sin;` is not a call: std::sin would still be the UCRT's."""
    pat = re.compile(r'\bstd\s*::\s*(%s)f?\s*\(' % '|'.join(FUNCS))
    bad = ['%s:%d' % (os.path.relpath(p, REPO), n) for p in _game_sources()
           for n, line in enumerate(open(p, errors='replace'), 1) if pat.search(line)]
    assert not bad, bad


def test_no_bare_math_declarations():
    """A declaration `double atan2(double, double);` would become `lm_atan2(...)` under the redirect; write the name
    in parentheses with the calling convention: `double (__cdecl atan2)(double, double);` (SimData.h)."""
    names = '|'.join(f + s for f in FUNCS for s in ('', 'f', 'l'))
    pat = re.compile(r'\b(double|float)\s+(__cdecl\s+)?(%s)\s*\(\s*(double|float|long|void|\))' % names)
    bad = ['%s:%d' % (os.path.relpath(p, REPO), n) for p in _game_sources()
           for n, line in enumerate(open(p, errors='replace'), 1) if pat.search(line)]
    assert not bad, bad


# ----------------------------------------------------------------------------- the library itself
PROGRAM = r'''
#include <stdio.h>
#include <string.h>
static unsigned long long bits(double d) { unsigned long long u; memcpy(&u, &d, 8); return u; }
static unsigned fbits(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
static unsigned long long s = 0x9E3779B97F4A7C15ull;
static double next(double lo, double hi)
{
    s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
    return lo + (hi - lo) * ((double)((s * 2685821657736338717ull) >> 11) / 9007199254740992.0);
}
int main(void)
{
    unsigned long long h = 1469598103934665603ull;
    int i;
    volatile double one = 1.0, two = 2.0, half = 0.5, ten3 = 1000.0, m1 = -1.0;
    volatile float onef = 1.0f;
    printf("sin1 %016llx\n", bits(sin(one)));
    printf("cos1 %016llx\n", bits(cos(one)));
    printf("exp1 %016llx\n", bits(exp(one)));
    printf("log2 %016llx\n", bits(log(two)));
    printf("atan2 %016llx\n", bits(atan2(one, one)));
    printf("atan1 %016llx\n", bits(atan(one)));
    printf("asin1 %016llx\n", bits(asin(one)));
    printf("acosm1 %016llx\n", bits(acos(m1)));
    printf("pow %016llx\n", bits(pow(two, half)));
    printf("log10 %016llx\n", bits(log10(ten3)));
    printf("sinf %08x %08x\n", fbits(sinf(onef)), fbits((float)sin(one)));
    printf("powf %08x %08x\n", fbits(powf(2.0f, 0.5f)), fbits((float)pow(two, half)));
    for (i = 0; i < 200000; i++) {
        double x = next(-1e4, 1e4), y = next(-10.0, 10.0), u = next(-1.0, 1.0), p = next(0.0, 50.0);
        double r[11];
        int k;
        r[0] = sin(x); r[1] = cos(x); r[2] = tan(x); r[3] = asin(u); r[4] = acos(u); r[5] = atan(y);
        r[6] = atan2(y, x); r[7] = exp(y); r[8] = log(p); r[9] = log10(p); r[10] = pow(p, y);
        for (k = 0; k < 11; k++) { h ^= bits(r[k]); h *= 1099511628211ull; }
        h ^= fbits(sinf((float)x)) ^ (unsigned long long)fbits(atan2f((float)y, (float)x)) << 32;
        h *= 1099511628211ull;
    }
    printf("hash %016llx\n", h);
    return 0;
}
'''

# correctly rounded results (the nearest double to the exact value)
KNOWN = {'sin1': 0x3FEAED548F090CEE, 'cos1': 0x3FE14A280FB5068C, 'exp1': 0x4005BF0A8B145769,
         'log2': 0x3FE62E42FEFA39EF, 'atan2': 0x3FE921FB54442D18, 'atan1': 0x3FE921FB54442D18,
         'asin1': 0x3FF921FB54442D18, 'acosm1': 0x400921FB54442D18, 'pow': 0x3FF6A09E667F3BCD,
         'log10': 0x4008000000000000}


@pytest.fixture(scope='module')
def programs(tmp_path_factory):
    try:
        build_sh3libm.musl_dir()
        srcs = build_sh3libm.sources()
    except Exception as e:      # noqa: BLE001
        pytest.skip('musl sources: %s' % e)
    if not all(os.path.isfile(s) for s in srcs):
        pytest.skip('musl sources not extracted (re\\tools\\third_party.py extract)')
    import vs_toolset
    out = str(tmp_path_factory.mktemp('libm'))
    lib = build_sh3libm.build(os.path.join(out, 'lib'), log=lambda m: None)
    t = vs_toolset.toolset()
    env = dict(t['env'], LIB=os.path.dirname(lib) + ';' + t['env']['LIB'])
    src = os.path.join(out, 'prog.c')
    with open(src, 'w', newline='\n') as f:
        f.write(PROGRAM)
    res = {}
    for name, arch in (('x87', '/arch:IA32'), ('sse2', '/arch:SSE2')):
        exe = os.path.join(out, 'prog_%s.exe' % name)
        # the images' forced includes; the x87 caller (inline asm, any x87 code) skips toolchain_check.h (SSE2 only)
        fi = ['/FI' + vs_toolset.TOOLCHAIN_CHECK] if name == 'sse2' else []
        r = subprocess.run([t['cl'], '/nologo', '/O2', '/fp:precise', '/MD', arch] + fi +
                           ['/FI' + vs_toolset.SH3_MATH, '/Fe' + exe, '/Fo' + os.path.join(out, name + '.obj'), src],
                           cwd=out, env=env, capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
        p = subprocess.run([exe], capture_output=True, text=True)
        assert p.returncode == 0, p.stdout + p.stderr
        res[name] = dict(line.split(' ', 1) for line in p.stdout.strip().splitlines())
    return res


def test_known_values(programs):
    got = programs['x87']
    bad = {k: (got[k], '%016x' % v) for k, v in KNOWN.items() if int(got[k], 16) != v}
    assert not bad, bad


def test_float_functions_are_the_double_ones_rounded(programs):
    for k in ('sinf', 'powf'):
        a, b = programs['x87'][k].split()
        assert a == b, (k, a, b)


def test_results_do_not_depend_on_the_callers_float_model(programs):
    assert programs['x87'] == programs['sse2']


def test_vc71_setup_does_not_need_musl():
    """build.ps1 (the VC7.1 build) verifies / extracts Sound.act's packages only: musl is the VS2022 build's."""
    import third_party
    text = open(os.path.join(REPO, 'build.ps1'), encoding='utf-8-sig').read()
    pk = re.search(r"\$pk = @\(([^)]*)\)", text)
    assert pk, 'build.ps1: the $pk package list'
    names = re.findall(r"'([^']+)'", pk.group(1))
    named = set(names[1::2])
    assert set(names[0::2]) == {'--package'}
    assert named == {'libogg-1.3.6', 'libvorbis-1.3.7', 'dr_mp3-0.7.4'}
    assert named <= set(third_party.manifest()['packages'])
    assert '@pk' in text and '+ $pk' in text
