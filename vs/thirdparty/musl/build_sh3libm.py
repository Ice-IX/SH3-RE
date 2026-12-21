r"""build_sh3libm.py --out DIR [--root <third-party root>]: sh3libm.lib (our math library, musl's libm) built outside
MSBuild, for the native test suites' --vs2022 runs (src\tests\vs2022.py), with the flags of sh3libm.vcxproj.

The project file is the one list of sources: its ClCompile items are read from it ($(SH3MuslDir) = the verified
musl-1.2.6 tree below the third-party root, third_party.package_dir).  The flags below are the project's
ItemDefinitionGroup, written out; re\tests\test_libm.py checks that the two agree.  The library is rebuilt only when
a source, a header of vs\thirdparty\musl\include or this script is newer than it.

Root: --root, else %SH3_THIRD_PARTY%, else <SH3_TOOLS, sh3paths.ini tools, else <repo>\tools>\third_party (the VS2022 build's default).
"""
import argparse
import msvcrt
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
VS = os.path.dirname(os.path.dirname(HERE))
REPO = os.path.dirname(VS)
PROJECT = os.path.join(HERE, 'sh3libm.vcxproj')
PACKAGE = 'musl-1.2.6'

# sh3libm.vcxproj's ClCompile settings as cl options (CompileAs C, stdc11, MaxSpeed, SSE2, Precise, VectorCall,
# MultiThreadedDLL, no buffer checks, Level3, function-level linking, /Zc:inline-, the forced includes and folders)
FLAGS = ['/nologo', '/c', '/TC', '/std:c11', '/O2', '/arch:SSE2', '/fp:precise', '/Gv', '/MD', '/GS-', '/Zl', '/W3', '/Gy',
         '/Zc:inline-', '/DSH3_LIBM_FLOAT_MODEL', '/DNDEBUG', '/D_LIB', '/D_CRT_SECURE_NO_WARNINGS']


def third_party_root(root=None):
    return os.path.abspath(root or os.environ.get('SH3_THIRD_PARTY') or
                           os.path.join(_tools(), 'third_party'))


def _tools():
    """The tools folder: SH3_TOOLS, else sh3paths.ini tools (re\\tools\\sh3config.py), else <repo>\\tools."""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 're', 'tools'))
    import sh3config
    return sh3config.get('tools') or os.path.join(sh3config.ROOT, 'tools')


def musl_dir(root=None):
    sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
    import third_party
    return third_party.package_dir(PACKAGE, third_party_root(root))


def sources(root=None):
    """The project's ClCompile items as full paths."""
    text = open(PROJECT, encoding='utf-8-sig').read()
    musl = musl_dir(root)
    out = []
    for s in re.findall(r'<ClCompile Include="([^"]+)"', text):
        s = s.replace('$(SH3MuslDir)', musl + os.sep)
        out.append(os.path.normpath(s if os.path.isabs(s) else os.path.join(HERE, s)))
    return out


def compile_flags(root=None, arch='x86'):
    inc = os.path.join(HERE, 'include')
    flags = FLAGS if arch == 'x86' else [f for f in FLAGS if f != '/arch:SSE2']     # (x64: SSE2 without a switch)
    return flags + ['/FI' + os.path.join(VS, 'shared', 'toolchain_check.h'), '/FI' + os.path.join(inc, 'musl_names.h'),
                    '/I', inc, '/I', os.path.join(VS, 'shared'), '/I', os.path.join(musl_dir(root), 'src', 'internal')]


def build(out, root=None, log=print, arch='x86'):
    """sh3libm.lib in `out` (made only when out of date); returns its path.  arch: x86 or x64 (stage 3c X3: the
    native test suites' x64 runs, ../../../src/tests/vs2022.py)."""
    sys.path.insert(0, VS)
    import vs_toolset
    srcs = sources(root)
    missing = [s for s in srcs if not os.path.isfile(s)]
    if missing:
        raise RuntimeError('musl sources missing (%s); run: python re\\tools\\third_party.py extract --root %s'
                           % (missing[0], third_party_root(root)))
    lib = os.path.join(out, 'sh3libm.lib')
    deps = srcs + [os.path.abspath(__file__), PROJECT, os.path.join(VS, 'shared', 'sh3_math.h'),
                   os.path.join(VS, 'shared', 'toolchain_check.h')]
    deps += [os.path.join(HERE, 'include', f) for f in os.listdir(os.path.join(HERE, 'include'))]
    newest = max(os.path.getmtime(d) for d in deps)
    if os.path.isfile(lib) and os.path.getmtime(lib) >= newest:
        return lib
    os.makedirs(out, exist_ok=True)
    # run_all.py starts suites in parallel, each building the library into the same folder: one at a time
    with open(os.path.join(out, 'build.lock'), 'a') as lk:
        while True:
            try:
                msvcrt.locking(lk.fileno(), msvcrt.LK_LOCK, 1)     # itself retries for 10 s
                break
            except OSError:
                pass
        try:
            if os.path.isfile(lib) and os.path.getmtime(lib) >= newest:
                return lib                                          # built by the other process meanwhile
            return _build(srcs, lib, out, root, vs_toolset, log, arch)
        finally:
            lk.seek(0)
            msvcrt.locking(lk.fileno(), msvcrt.LK_UNLCK, 1)


def _build(srcs, lib, out, root, vs_toolset, log, arch='x86'):
    t = vs_toolset.toolset(arch)
    flags = compile_flags(root, arch)
    objs = []
    for s in srcs:
        obj = os.path.join(out, os.path.splitext(os.path.basename(s))[0] + '.obj')
        r = subprocess.run([t['cl']] + flags + ['/Fo' + obj, s], cwd=out, env=t['env'], capture_output=True,
                           text=True, errors='replace')
        if r.returncode:
            raise RuntimeError('sh3libm: compile failed: %s\n%s' % (s, r.stdout + r.stderr))
        objs.append(obj)
    r = subprocess.run([t['lib'], '/nologo', '/OUT:' + lib] + objs, cwd=out, env=t['env'], capture_output=True,
                       text=True, errors='replace')
    if r.returncode:
        raise RuntimeError('sh3libm: lib failed\n%s' % (r.stdout + r.stderr))
    log('sh3libm: %d sources -> %s' % (len(objs), lib))
    return lib


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', required=True)
    ap.add_argument('--root')
    a = ap.parse_args(argv)
    try:
        build(os.path.abspath(a.out), a.root)
    except RuntimeError as e:
        print('ERROR: %s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
