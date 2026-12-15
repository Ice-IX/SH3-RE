r"""buildlib.py: the compile and link steps of the VC7.1 from-source builds (build_exe.py, build_dll.py) and of the
native test suites (src/tests).  They come from the reconstruction's matching tools (cleanup C10): sh3match.py's TU
compile, ltcgmatch.py's /GL compile, build_cp.py's parallel compile and relink.py's link.  Those tools are in
re/archive/ and run from tag v1.3.

  find_build_json(cpp)                  the nearest build.json above a TU: (project directory, settings)
  tu_flags(cfg, rel)                    one TU's cl flags (build.json "flags", "defines", "tu_options") and its
                                        precompiled header, or None
  compile_tu(cpp, proj_dir, cfg, obj)   cl 13.10 on one TU, run in the project directory (its /Yc PCH first)
  compile_gl(cpp, obj, defines)         the same with the project's /GL flags (for a link /LTCG)
  compile_many(cpps, outdir, defines, jobs, reuse)
                                        many TUs, one process each, with extra /D names: {cpp: object}
  compile_rc(rc, objdir, includes)      rc.exe + cvtres.exe: a COFF resource object
  run_link(inputs, out, flags, cwd)     link 7.10 through a response file in cwd

build.json (one per project, above its TUs):
    {"flags": "...", "includes": ["../../../lib/include", ...], "defines": ["..."], "source_prefix": ".\\",
     "pch": {"header": "StdAfx.h", "source": "StdAfx.cpp", "users": ["A.cpp", ...]},
     "tu_options": {"B.cpp": {"flags": "...", "defines": [...], "pch": {...} or null}}}
A TU compiles with the project directory as the working directory and is passed as source_prefix + its path
relative to it.  An include path under E:/tools follows SH3_TOOLS (toolpaths.tool_path).

Environment: SH3MATCH_TMP (the root of the scratch directories, default <checkout>\build\tmp); SH3_ROOT, SH3_UBI,
SH3_TOOLS (toolpaths.py); cl's and link /LTCG's TMP come from cltmp.py (fixed length).
"""
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from cc import SYSTEM_INCLUDES, VC  # noqa: E402,F401
import cltmp  # noqa: E402
import toolpaths  # noqa: E402

SRC_ROOT = toolpaths.SRC                    # SH3_ROOT\src
BUILD_ROOT = toolpaths.UBI                  # SH3_UBI: the source tree under the path the build compiles it from
SRC = os.path.join(SRC_ROOT, 'silenthunter_root')
TMP_ROOT = os.environ.get('SH3MATCH_TMP') or os.path.join(toolpaths.BUILD, 'tmp')
DEFAULT_FLAGS = '/nologo /c /O2 /MD /GS /EHsc /W3'


def log(msg):
    print('[buildlib] ' + msg)
    sys.stdout.flush()


# ---------------------------------------------------------------------------------------------- compile
def find_build_json(cpp):
    d = os.path.dirname(os.path.abspath(cpp))
    while True:
        p = os.path.join(d, 'build.json')
        if os.path.exists(p):
            return d, json.load(open(p))
        nd = os.path.dirname(d)
        if nd == d:
            raise SystemExit('no build.json above %s' % cpp)
        d = nd


def to_build_path(path):
    """SH3_ROOT\\src\\x -> SH3_UBI\\x when SH3_UBI is an alias of this tree (a worktree's src is never compiled
    through the main checkout's alias)."""
    ap = os.path.abspath(path)
    if ap.lower().startswith(SRC_ROOT.lower()) and \
            os.path.realpath(BUILD_ROOT).lower() == os.path.realpath(SRC_ROOT).lower():
        return BUILD_ROOT + ap[len(SRC_ROOT):]
    return ap


def make_workdir(tag='cl'):
    """A fresh per-process scratch directory below TMP_ROOT (the caller removes it)."""
    os.makedirs(TMP_ROOT, exist_ok=True)
    return tempfile.mkdtemp(prefix='%s.%05d.' % (tag, os.getpid() % 100000), dir=TMP_ROOT)


def tu_options(cfg, rel):
    """The build.json "tu_options" entry of one TU (key: its path below the project, '/' or '\\', or its
    basename), else {}:
      "flags":   flags appended after the project's (a /ObN replaces the project's /ObN);
      "defines": extra /D names;
      "pch":     {"header": .., "source": ..}: the TU is /Yu with its own precompiled header (the project's
                 "pch" users list does not apply to it); false / null: no PCH at all."""
    opts = cfg.get('tu_options') or {}
    r = rel.replace('\\', '/').lower()
    for k, v in opts.items():
        if k.replace('\\', '/').lower() in (r, os.path.basename(r)):
            return v
    return {}


def tu_flags(cfg, rel):
    """(cl flags without the PCH switches, the PCH config that applies to this TU or None)."""
    opts = tu_options(cfg, rel)
    flags = cfg.get('flags', DEFAULT_FLAGS).split()
    extra = opts.get('flags', '').split()
    if any(f[:3].lower() == '/ob' for f in extra):
        flags = [f for f in flags if f[:3].lower() != '/ob']
    flags += extra
    for d in list(cfg.get('defines', [])) + list(opts.get('defines', [])):
        flags.append('/D' + d)
    if 'pch' in opts:
        pch = dict(opts['pch'], users=[os.path.basename(rel)]) if opts['pch'] else None
    else:
        pch = cfg.get('pch')
        if pch and os.path.basename(rel).lower() not in {u.lower() for u in pch.get('users', ())}:
            pch = None
    return flags, pch


def compile_tu(cpp, proj_dir, cfg, out_obj, workdir=None):
    """Compile one TU; the .pdb (should the flags ask for /Zi) and the PCH go to `workdir`, else to a private
    scratch directory removed afterwards.  Returns cl's stdout; SystemExit (cl's output on stderr) on failure."""
    own = workdir is None
    if own:
        workdir = make_workdir('cl')
    try:
        return _compile_tu(cpp, proj_dir, cfg, out_obj, workdir)
    finally:
        if own:
            shutil.rmtree(workdir, ignore_errors=True)


def _compile_tu(cpp, proj_dir, cfg, out_obj, workdir):
    cwd = to_build_path(proj_dir)
    rel = os.path.relpath(os.path.abspath(cpp), proj_dir)
    src = cfg.get('source_prefix', '.\\') + rel
    flags, pch = tu_flags(cfg, rel)
    for inc in cfg.get('includes', []):
        flags += ['/I', toolpaths.tool_path(inc)]
    if any(f[:3].upper() == '/ZI' for f in flags) and not any(f[:3].lower() == '/fd' for f in flags):
        flags.append('/Fd' + os.path.join(workdir, 'vc70.pdb'))   # else cl writes vc70.pdb into cwd
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    cl = os.path.join(VC, 'bin', 'cl.exe')
    if pch:
        # the PCH source /Yc into `workdir` first, then the TU /Yu with it (the file names as sh3match gave them)
        pfile = os.path.join(workdir, 'sh3match_pch.pch')
        psrc = cfg.get('source_prefix', '.\\') + pch.get('source', 'StdAfx.cpp')
        r = cltmp.run([cl] + flags + ['/Yc' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile,
                                      '/Fo' + os.path.join(workdir, 'sh3match_pch.obj'), psrc],
                      cwd=cwd, env=env, capture_output=True, text=True)
        if r.returncode:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit('PCH compile failed')
        flags += ['/Yu' + pch.get('header', 'StdAfx.h'), '/Fp' + pfile]
    r = cltmp.run([cl] + flags + ['/Fo' + out_obj, src], cwd=cwd, env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit('compile failed')
    return r.stdout


def compile_gl(cpp, out_obj, defines=()):
    """One TU with the project's flags plus its "ltcg_flags" (default /GL), for a link /LTCG; `defines`: extra
    /D names.  Returns (project dir, the settings used)."""
    proj_dir, cfg = find_build_json(cpp)
    cfg = dict(cfg)
    cfg['flags'] = cfg.get('flags', DEFAULT_FLAGS) + ' ' + cfg.get('ltcg_flags', '/GL')
    if defines:
        cfg['defines'] = list(cfg.get('defines') or []) + list(defines)
    compile_tu(cpp, proj_dir, cfg, out_obj)
    return proj_dir, cfg


def compile_one(cpp, obj, defines):
    """One TU with extra /D names; True on success (cl's output on stderr otherwise)."""
    proj_dir, cfg = find_build_json(cpp)
    cfg = dict(cfg, defines=list(cfg.get('defines', [])) + list(defines))
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    if os.path.exists(obj):
        os.remove(obj)
    err = io.StringIO()
    old = sys.stderr
    sys.stderr = err
    try:
        compile_tu(cpp, proj_dir, cfg, obj)
    except SystemExit:
        sys.stderr = old
        sys.stderr.write(err.getvalue())
        return False
    finally:
        sys.stderr = old
    return os.path.exists(obj) and os.path.getsize(obj) > 0


def compile_many(cpps, outdir, defines, jobs, reuse=()):
    """{cpp: object} for the TUs compiled into outdir (the object path mirrors the source below SRC), one
    process per TU, `jobs` at a time; a TU in `reuse` whose object exists is not compiled again."""
    objs = {c: os.path.join(outdir, os.path.splitext(os.path.relpath(c, SRC))[0] + '.obj') for c in cpps}
    todo = [c for c in cpps if not (c in reuse and os.path.exists(objs[c]))]
    from concurrent.futures import ThreadPoolExecutor

    def one(c):
        p = subprocess.run([sys.executable, os.path.abspath(__file__), '--compile-one', c, objs[c], ','.join(defines)],
                           capture_output=True, text=True)
        return c, p.returncode == 0, p.stdout + p.stderr
    failed = []
    with ThreadPoolExecutor(max_workers=max(1, jobs)) as ex:
        for k, (c, ok, out) in enumerate(ex.map(one, todo), 1):
            if not ok:
                failed.append(c)
                sys.stderr.write(out)
            if k % 20 == 0:
                log('  %d/%d' % (k, len(todo)))
    if failed:
        raise SystemExit('compile failed: %s' % ', '.join(failed))
    return objs


def compile_rc(rc, objdir, includes=()):
    """rc.exe + cvtres.exe -> OBJDIR\\<stem>_res.obj (rc runs in the script's directory; `includes`: more /i
    directories, e.g. the one holding sh3.ico)."""
    base = os.path.join(objdir, os.path.splitext(os.path.basename(rc))[0])
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES))
    inc = []
    for d in includes:
        inc += ['/i', os.path.abspath(d)]
    for cmd in ([toolpaths.RC, '/l', '0x409', '/d', 'NDEBUG'] + inc + ['/fo', base + '.res', os.path.basename(rc)],
                [toolpaths.CVTRES, '/nologo', '/machine:ix86', '/out:' + base + '_res.obj', base + '.res']):
        r = subprocess.run(cmd, cwd=os.path.dirname(os.path.abspath(rc)), env=env, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('resource compile failed: %s' % (r.stdout + r.stderr))
    return base + '_res.obj'


# ---------------------------------------------------------------------------------------------- link
def run_link(inputs, out, flags, cwd):
    """link.exe 7.10 through a response file in cwd (writes `out` and its .map).  (exit code, stdout + stderr)."""
    rsp = os.path.join(cwd, 'link.rsp')
    with open(rsp, 'w') as f:
        for x in flags + ['/OUT:' + out, '/MAP:' + os.path.splitext(out)[0] + '.map'] + inputs:
            f.write('"%s"\n' % x if ' ' in x else x + '\n')
    env = dict(os.environ, PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''), LIB='')
    args = [os.path.join(VC, 'bin', 'link.exe'), '@' + rsp]
    if any(f.upper().startswith('/LTCG') for f in flags):
        # /LTCG: c2 runs inside link.exe with its TMP -> the fixed-length one (cltmp.py)
        p = cltmp.run(args, env=env, tag='link', capture_output=True, text=True, cwd=cwd)
    else:
        p = subprocess.run(args, capture_output=True, text=True, env=env, cwd=cwd)
    return p.returncode, p.stdout + p.stderr


if __name__ == '__main__':
    if len(sys.argv) == 5 and sys.argv[1] == '--compile-one':
        sys.exit(0 if compile_one(sys.argv[2], sys.argv[3], [x for x in sys.argv[4].split(',') if x]) else 1)
    print(__doc__)
    sys.exit(1)
