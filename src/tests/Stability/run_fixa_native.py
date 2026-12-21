"""run_fixa_native.py: native tests of round 2's slice "fix_a" (status/fixes.tsv) that link a real source file of
ours, built with the stability fixes on (STAB_ENABLED) by the original toolchain (cl/link 7.10.3077) or, with
--vs2022, by the pinned VS2022 toolset with the 3a flags (../vs2022.py), as Stability/run_tests.py does.

Usage: python run_fixa_native.py [--vs2022] [test_fixa_name ...]
Every test_fixa_*.cpp here; its header lines // LINK: and // INCLUDE: name the sources it links and its extra
include folders (relative to src/silenthunter_root/silenthunter3/src).
"""
import glob
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
import toolpaths  # noqa: E402
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', '..', 'silenthunter_root', 'silenthunter3', 'src')
IMAGES = {}     # test -> our VC7.1 DLL images it loads (`// IMAGES: kernel sound ...`: build_all_dlls.py names)


def build_images(names):
    """Our VC7.1 DLLs (re/tools/build_all_dlls.py --only names) into build/fixa_img, rebuilt on every run as
    run_t7.py does; returns the folder (FIXA_IMG of the tests that load them)."""
    d = os.path.join(HERE, 'build', 'fixa_img')
    env = dict(os.environ)
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    tools = os.path.normpath(os.path.join(HERE, '..', '..', '..', 're', 'tools'))
    r = subprocess.run([sys.executable, os.path.join(tools, 'build_all_dlls.py'), d, '--only', ','.join(sorted(names)),
                        '--jobs', '2', '--no-check'], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        raise SystemExit('build_all_dlls.py failed:\n' + (r.stdout + r.stderr)[-3000:])
    return d


def tests():
    """{test file: (linked sources, include folders)} of every test_fixa_*.cpp here, from its header lines
    `// LINK: a.cpp b.cpp` and `// INCLUDE: dir dir` (relative to src/silenthunter_root/silenthunter3/src)."""
    out = {}
    for p in sorted(glob.glob(os.path.join(HERE, 'test_fixa_*.cpp'))):
        link, inc = [], []
        for line in open(p, encoding='utf-8', errors='replace'):
            if line.startswith('// LINK:'):
                link += line[8:].split()
            elif line.startswith('// INCLUDE:'):
                inc += line[11:].split()
            elif line.startswith('// IMAGES:'):
                IMAGES[os.path.basename(p)] = line[10:].split()
        out[os.path.basename(p)] = (link, inc)
    return out


def main(argv=()):
    use_vs = '--vs2022' in argv
    flags = ['/nologo', '/O2', '/MT', '/W3', '/EHsc', '/DWIN32', '/DNDEBUG', '/DSTAB_ENABLED']
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build', 'fixa_native')
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    if use_vs:
        import vs2022
        flags = vs2022.fix_flags(flags)
        env, cl, out = vs2022.tools()['env'], vs2022.cl(), os.path.join(HERE, 'build', 'fixa_native_vs2022')
        os.makedirs(out, exist_ok=True)
        ftol = os.path.join(out, 'ftol_compat.obj')
        r = vs2022.run([cl, '/nologo', '/c', '/O2', '/MT'] + vs2022.compile_flags() +
                       ['/Fo' + ftol, vs2022.vs_toolset.FTOL_COMPAT], out)
        if r.returncode:
            print(r.stdout + r.stderr)
            return 1
        extra = [ftol]
    os.makedirs(out, exist_ok=True)
    failed = 0
    TESTS = tests()
    only = [a for a in argv if not a.startswith('--')]     # (test name prefixes: run only those)
    if only:
        TESTS = {t: v for t, v in TESTS.items() if any(t.startswith(o) for o in only)}
    need = {n for t in TESTS for n in IMAGES.get(t, ())}
    if need:
        toolpaths.skip_unless('Stability fix_a native (its tests load our VC7.1 DLLs, also with --vs2022)',
                              os.path.join(toolpaths.VC71, 'bin', 'cl.exe'),
                              hint='the VC7.1 tools: sh3paths.ini tools / SH3_TOOLS')
    img = build_images(need) if need else ''     # (VC7.1 images, also for the VS2022 test exes)
    for test, (srcs, inc) in TESTS.items():
        stem = os.path.splitext(test)[0]
        tdir = os.path.join(out, stem)      # (each test's objects apart: tests may link the same source)
        os.makedirs(tdir, exist_ok=True)
        exe = os.path.join(tdir, stem + '.exe')
        incs = [a for i in inc for a in ('/I', os.path.normpath(os.path.join(SRC, i)))]
        cmd = [cl] + flags + incs + ['/Fo' + tdir + '\\', '/Fe' + exe, os.path.join(HERE, test)] + \
            [os.path.normpath(os.path.join(SRC, s)) for s in srcs] + extra + ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=tdir)
        if r.returncode:
            print(r.stdout + r.stderr)
            print('%s: BUILD FAILED' % test)
            failed += 1
            continue
        run = os.path.join(out, 'run_' + stem)
        shutil.rmtree(run, ignore_errors=True)
        os.makedirs(run)
        r = subprocess.run([exe], capture_output=True, text=True, cwd=run, env=dict(os.environ, FIXA_IMG=img))
        print(r.stdout.strip())
        if r.returncode:
            failed += 1
    print('run_fixa_native: %d test(s), %d failed' % (len(TESTS), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
