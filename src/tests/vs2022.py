r"""vs2022.py: the --vs2022 mode of the native test suites (stage 3a, docs/modernization/STAGE3A_WORKPLAN.md
section 6 step 1 / WP8): the same test sources compiled and linked with the pinned VS2022 toolset (vs\vs_toolset.py,
the pin of vs\Directory.Build.props) and the stage-3a flags, instead of VC7.1.

  * tools()           the toolset (cl, link, lib, env with INCLUDE / LIB / PATH)
  * cl(), link()      the tools' paths; run(cmd, cwd) runs one with the toolset's environment
  * compile_flags()   the 3a float model and language mode (vs_toolset.FLAGS_3A), the forced toolchain_check.h and
                      sh3_math.h (our math library; tools() builds sh3libm.lib and puts it on LIB)
  * fix_flags(flags)  a VC7.1 build.json flag list for VS2022: drops what VS2022 no longer knows (/G5, /G6, /GB,
                      /Op, /YX..., /Ze) and adds compile_flags()
  * ftol_obj(outdir)  compiles vs\shared\ftol_compat.cpp (VC7.1's float-to-integer casts), linked into every test
                      program as into every image of the VS2022 build
  * build_images(projects, out)  builds images with build_vs.cmd (the solution's projects) into out
  * import_lib(dll)   an image's import library in a build_vs output folder (<out>\obj\<Image>\<Image>.lib)
  * compile_tu(cpp, proj_dir, cfg, obj, extra)  one project TU as re/tools/buildlib.compile_tu compiles it for VC7.1
                      (the build.json flags, defines and includes, cl in the project folder), by VS2022 (WP8)
  * unresolved(text)  the symbol names of a link's LNK2001 / LNK2019 errors
  * link_stubbed(cmd, cwd, bind)  links; every unresolved symbol gets /ALTERNATENAME:<name>=<bind(name)> and the
                      link is repeated (the stub runners' binding of engine imports, done on the linker's list
                      instead of the object's undefined symbols: the UCRT headers inline CRT calls VC7.1 imported)
  * set_arch('x64')   (stage 3c X3) the x64 runs of a suite: the same toolset's x64 compiler and libraries, an x64
                      sh3libm.lib, build_images with -Arch x64, no ftol_compat (x86-only x87 helpers)
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'vs'))
import vs_toolset  # noqa: E402

_TOOLS = None
ARCH = 'x86'
DROP = {'/G5', '/G6', '/G7', '/GB', '/Op', '/Ze', '/YX', '/Gf'}


def set_arch(arch):
    """x86 (the default) or x64 for every later call; call it before the first tools()."""
    global ARCH, _TOOLS
    if arch not in ('x86', 'x64'):
        raise SystemExit('vs2022.set_arch: x86 or x64, not %r' % arch)
    if arch != ARCH:
        ARCH, _TOOLS = arch, None


def tools():
    """The toolset; its LIB also holds sh3libm.lib (built here when out of date), which every program compiled with
    compile_flags() links by name (vs\\shared\\sh3_math.h's #pragma comment(lib)), as every image does."""
    global _TOOLS
    if _TOOLS is None:
        t = vs_toolset.toolset(ARCH)
        sys.path.insert(0, os.path.join(REPO, 'vs', 'thirdparty', 'musl'))
        import build_sh3libm
        try:
            lib = build_sh3libm.build(os.path.join(REPO, 'build', 'sh3libm_tests' + ('' if ARCH == 'x86' else '_x64')),
                                      arch=ARCH)
        except RuntimeError as e:
            raise SystemExit(str(e))
        t['env'] = dict(t['env'], LIB=os.path.dirname(lib) + ';' + t['env']['LIB'])
        _TOOLS = t
    return _TOOLS


def cl():
    return tools()['cl']


def link():
    return tools()['link']


def run(cmd, cwd, env_extra=None):
    env = dict(tools()['env'])
    env.update(env_extra or {})
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors='replace')


def compile_flags():
    flags = [f for f in vs_toolset.FLAGS_3A if ARCH == 'x86' or f != '/arch:SSE2']     # (x64: SSE2 without a switch)
    if ARCH == 'x64':   # D12: the images' x64 errors (Directory.Build.props SH3X64WarningsAsErrors) in the tests too
        flags += ['/we4311', '/we4312', '/we4302', '/we4826', '/we4263', '/we4264']
    return flags + ['/FI' + vs_toolset.TOOLCHAIN_CHECK, '/FI' + vs_toolset.SH3_MATH, '/wd4996',
                                        '/wd4291', '/wd4595', '/D_CRT_SECURE_NO_WARNINGS', '/D_CRT_NONSTDC_NO_WARNINGS']


def fix_flags(flags):
    out = [f for f in flags if f not in DROP and not f.startswith(('/YX', '/Yu', '/Yc', '/Fp'))]
    return out + [f for f in compile_flags() if f not in out]


def ftol_obj(outdir):
    """The object's path; x64: None (its x87 helpers are x86 only; x64 casts are the compiler's)."""
    if ARCH != 'x86':
        return None
    obj = os.path.join(outdir, 'ftol_compat.obj')
    r = run([cl(), '/nologo', '/c', '/O2', '/MD'] + compile_flags() + ['/Fo' + obj, vs_toolset.FTOL_COMPAT], outdir)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    return obj


def build_images(projects, out, tools_dir=None, arglog=False, arch=None):
    """build_vs.cmd -Project <projects> -Out <out> (-Tools: tools_dir, else %SH3_TOOLS%, else E:\\tools); arglog: the
    instrumented build of TEST_PLAN T2 (-ArgLog); arch: x86 / x64 (default: set_arch's)."""
    arch = arch or ARCH
    tools_dir = tools_dir or os.environ.get('SH3_TOOLS') or r'E:\tools'
    cmd = ['cmd', '/c', os.path.join(REPO, 'build_vs.cmd'), '-Tools', tools_dir, '-Out', out, '-Project',
           ','.join(projects)] + (['-ArgLog'] if arglog else []) + (['-Arch', 'x64'] if arch == 'x64' else [])
    r = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    if r.returncode:
        raise SystemExit('build_vs.cmd failed (rc %d)\n%s' % (r.returncode, (r.stdout + r.stderr)[-3000:]))
    return out


def import_lib(dll):
    """The import library of a build_vs image: next to it, else <dir>\\obj\\<Image>\\<Image>.lib."""
    d, name = os.path.split(os.path.abspath(dll))
    stem = os.path.splitext(name)[0]
    for p in (os.path.join(d, stem + '.lib'), os.path.join(d, 'obj', stem, stem + '.lib')):
        if os.path.exists(p):
            return p
    raise SystemExit('no import library for %s (looked next to it and in obj\\%s\\)' % (dll, stem))


# build.json include folders of the VC7.1 toolchain that VS2022 replaces (vs/gen_projects.py DROPPED_INCLUDES)
DROPPED_INCLUDES = ('vs2003/atlmfc', 'psdk2003/iesdk', 'dxsdk_2003')


def vs_include(inc):
    """False for a build.json include folder VS2022 replaces (the Windows SDK has dsound.h, d3d9.h, ...)."""
    norm = inc.replace('\\', '/').lower()
    return not any(frag in norm for frag in DROPPED_INCLUDES)


def compile_tu(cpp, proj_dir, cfg, out_obj, extra=()):
    """A project TU compiled by VS2022 the way buildlib.compile_tu compiles it for VC7.1: the build.json flags (less
    what VS2022 no longer knows, plus the 3a flags), the TU's tu_options, defines and includes, cl run in the project
    folder with the build.json source prefix.  A matching-only PCH of the TU is not used (the VS2022 projects use
    none).  Raises SystemExit with cl's output on an error."""
    sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
    import buildlib
    import toolpaths
    rel = os.path.relpath(os.path.abspath(cpp), proj_dir)
    flags, _pch = buildlib.tu_flags(cfg, rel)
    flags = fix_flags(flags)
    for inc in cfg.get('includes', []):
        if not vs_include(inc):
            continue
        flags += ['/I', toolpaths.tool_path(inc)]     # tp:<package>/... and SH3_TOOLS, as buildlib
    src = cfg.get('source_prefix', '.\\') + rel
    r = run([cl()] + flags + list(extra) + ['/Fo' + out_obj, src], proj_dir)
    if r.returncode:
        raise SystemExit('VS2022 compile of %s failed\n%s' % (cpp, r.stdout + r.stderr))
    return r.stdout


def unresolved(text):
    names = set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', text))
    names |= set(re.findall(r'unresolved external symbol ([^\s"(]+)', text))
    return sorted(names)


def link_stubbed(cmd, cwd, bind, rounds=3):
    """Run the link command `cmd`; while it fails on unresolved externals, bind each with /ALTERNATENAME to
    bind(name) (a symbol the stubs define) and link again.  Returns (result, [the /ALTERNATENAME options])."""
    alt = []
    for _ in range(rounds):
        r = run(cmd + alt, cwd)
        if r.returncode == 0:
            return r, alt
        names = [n for n in unresolved(r.stdout) if not any(a.startswith('/ALTERNATENAME:%s=' % n) for a in alt)]
        if not names:
            break
        alt += ['/ALTERNATENAME:%s=%s' % (n, bind(n)) for n in names]
    raise SystemExit('VS2022 link failed\n%s' % (r.stdout + r.stderr)[-6000:])


def stub_bind(real):
    """The binding of the stub runners (game/*, sh3commands): the imports a test exercises get the stand-ins of
    `real`, every other import a pointer to a function that aborts, `...Link@@3HA` link dummies an int, any other
    plain symbol the aborting function."""
    def bind(name):
        if name in real:
            return real[name]
        if name.startswith('__imp_'):
            return '_stub_pUnexpected'
        if 'Link@@3HA' in name:
            return '_g_link_dummy'
        return '_stub_Unexpected'
    return bind


# Engine members VC7.1 expanded in place and VS2022 calls as the DLL's export (STAGE3A_WORKPLAN 5.4 / 5.5 "notes"):
# the stub runners' VC7.1 mode never sees these imports, so they get stand-ins doing what the inline code did.
# IObjectCreator's implicit default constructor only stores its vftable, which the derived constructor overwrites.
VS_IMPLICIT = {
    '__imp_??0IObjectCreator@MsgNet@@QAE@XZ': '_vs_pCtorReturnThis',
}
VS_IMPLICIT_STUBS = r'''
/* vs2022.py VS_IMPLICIT: a __thiscall constructor without arguments (this in ecx) */
static void *__fastcall vs_CtorReturnThis(void *self, void *edx) { (void)edx; return self; }
void *vs_pCtorReturnThis = (void *)vs_CtorReturnThis;
'''


def build_stub_test(proj, tus, test_cpp, stub_c, real, out, includes=(), exe_name=None):
    """--vs2022 of the stub runners: the project TUs (compile_tu), the test program and the stubs (stub_c, the
    runner's STUB_C text) compiled by VS2022 /MD, linked with ftol_compat and bound by stub_bind(real) on the
    linker's unresolved list; the program is run in `out`.  Returns its exit status (output printed)."""
    sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
    import buildlib
    os.makedirs(out, exist_ok=True)
    objs = []
    for tu in tus:
        cpp = os.path.join(proj, tu)
        proj_dir, cfg = buildlib.find_build_json(cpp)
        obj = os.path.join(out, os.path.splitext(os.path.basename(tu))[0] + '.obj')
        compile_tu(cpp, proj_dir, cfg, obj)
        objs.append(obj)
    stub = os.path.join(out, 'stubs.c')
    with open(stub, 'w', newline='\n') as f:
        f.write(stub_c + VS_IMPLICIT_STUBS)
    real = dict(VS_IMPLICIT, **real)
    inc = []
    for i in includes:
        inc += ['/I', i]
    base = [cl(), '/nologo', '/c', '/O2', '/MD', '/W3', '/DWIN32', '/DNDEBUG'] + compile_flags() + inc
    exe = os.path.join(out, exe_name or os.path.splitext(os.path.basename(test_cpp))[0] + '.exe')
    for src in (test_cpp, stub):
        obj = os.path.join(out, os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = run(base + ['/Fo' + obj, src], out)
        if r.returncode:
            raise SystemExit('VS2022 compile of %s failed\n%s' % (src, r.stdout + r.stderr))
        objs.append(obj)
    objs.append(ftol_obj(out))
    cmd = [link(), '/nologo', '/subsystem:console', '/out:' + exe] + objs + ['kernel32.lib']
    # every import not in `real` gets its own aborting stand-in that names it (the VC7.1 mode's shared
    # Unexpected() only says "unexpected engine call")
    r = run(cmd, out)
    names = [n for n in unresolved(r.stdout) if n not in real and 'Link@@3HA' not in n] if r.returncode else []
    named = {}
    if names:
        src = os.path.join(out, 'unexpected.c')
        with open(src, 'w', newline='\n') as f:
            f.write('#include <stdio.h>\n#include <stdlib.h>\n')
            for i, n in enumerate(names):
                f.write('void unexp_%d(void) { printf("unexpected engine call: %s\\n"); fflush(stdout); exit(2); }\n'
                        % (i, n))
                if n.startswith('__imp_'):
                    f.write('void *unexp_p%d = (void *)unexp_%d;\n' % (i, i))
                    named[n] = '_unexp_p%d' % i
                else:
                    named[n] = '_unexp_%d' % i
        obj = os.path.join(out, 'unexpected.obj')
        r = run([cl(), '/nologo', '/c', '/O2', '/MD', '/Fo' + obj, src], out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        cmd.insert(-1, obj)
    link_stubbed(cmd, out, stub_bind(dict(named, **real)))
    r = subprocess.run([exe], cwd=out, capture_output=True, text=True, errors='replace')
    sys.stdout.write(r.stdout + r.stderr)
    return r.returncode
