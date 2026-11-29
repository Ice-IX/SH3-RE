r"""vs2022.py: the --vs2022 mode of the native test suites (stage 3a, docs/modernization/STAGE3A_WORKPLAN.md
section 6 step 1 / WP8): the same test sources compiled and linked with the pinned VS2022 toolset (vs\vs_toolset.py,
the pin of vs\Directory.Build.props) and the stage-3a flags, instead of VC7.1.

  * tools()           the toolset (cl, link, lib, env with INCLUDE / LIB / PATH)
  * cl(), link()      the tools' paths; run(cmd, cwd) runs one with the toolset's environment
  * compile_flags()   the 3a float model and language mode (vs_toolset.FLAGS_3A) and the forced toolchain_check.h
  * fix_flags(flags)  a VC7.1 build.json flag list for VS2022: drops what VS2022 no longer knows (/G5, /G6, /GB,
                      /Op, /YX..., /Ze) and adds compile_flags()
  * ftol_obj(outdir)  compiles vs\shared\ftol_compat.cpp (VC7.1's float-to-integer casts), linked into every test
                      program as into every image of the VS2022 build
  * build_images(projects, out)  builds images with build_vs.cmd (the solution's projects) into out
  * import_lib(dll)   an image's import library in a build_vs output folder (<out>\obj\<Image>\<Image>.lib)
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'vs'))
import vs_toolset  # noqa: E402

_TOOLS = None
DROP = {'/G5', '/G6', '/G7', '/GB', '/Op', '/Ze', '/YX', '/Gf'}


def tools():
    global _TOOLS
    if _TOOLS is None:
        _TOOLS = vs_toolset.toolset()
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
    return list(vs_toolset.FLAGS_3A) + ['/FI' + vs_toolset.TOOLCHAIN_CHECK, '/wd4996', '/wd4291', '/wd4595',
                                        '/D_CRT_SECURE_NO_WARNINGS', '/D_CRT_NONSTDC_NO_WARNINGS']


def fix_flags(flags):
    out = [f for f in flags if f not in DROP and not f.startswith(('/YX', '/Yu', '/Yc', '/Fp'))]
    return out + [f for f in compile_flags() if f not in out]


def ftol_obj(outdir):
    obj = os.path.join(outdir, 'ftol_compat.obj')
    r = run([cl(), '/nologo', '/c', '/O2', '/MD'] + compile_flags() + ['/Fo' + obj, vs_toolset.FTOL_COMPAT], outdir)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    return obj


def build_images(projects, out, tools_dir=None):
    """build_vs.cmd -Project <projects> -Out <out> (-Tools: tools_dir, else %SH3_TOOLS%, else E:\\tools)."""
    tools_dir = tools_dir or os.environ.get('SH3_TOOLS') or r'E:\tools'
    cmd = ['cmd', '/c', os.path.join(REPO, 'build_vs.cmd'), '-Tools', tools_dir, '-Out', out, '-Project',
           ','.join(projects)]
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
