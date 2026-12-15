"""run_fixa_native.py: native tests of round 2's slice "fix_a" (status/fixes.tsv) that link a real source file of
ours, built with the stability fixes on (STAB_ENABLED) by the original toolchain (cl/link 7.10.3077) or, with
--vs2022, by the pinned VS2022 toolset with the 3a flags (../vs2022.py), as Stability/run_tests.py does.

Usage: python run_fixa_native.py [--vs2022]
TESTS: test file -> the sources it links (relative to src/silenthunter_root/silenthunter3/src); INCLUDES: a test's extra
include folders (the same base; the linked TU's build.json includes).
"""
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', '..', 'silenthunter_root', 'silenthunter3', 'src')
TESTS = {
    'test_fixa_speech.cpp': [r'SH3Sound\CPSound.cpp'],      # KRN-61 (FixSpeechVoicePrefix)
    'test_fixa_wolfpack.cpp': [r'SH3Sim\CPSim.cpp'],         # cp.tsv hsie.wolfpack_sensor (CPSimWolfpack)
}
INCLUDES = {
    'test_fixa_wolfpack.cpp': ['Utils', 'Sim', 'MessageNet'],
}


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
    for test, srcs in TESTS.items():
        stem = os.path.splitext(test)[0]
        exe = os.path.join(out, stem + '.exe')
        incs = [a for i in INCLUDES.get(test, []) for a in ('/I', os.path.normpath(os.path.join(SRC, i)))]
        cmd = [cl] + flags + incs + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, test)] + \
            [os.path.normpath(os.path.join(SRC, s)) for s in srcs] + extra + ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
        if r.returncode:
            print(r.stdout + r.stderr)
            print('%s: BUILD FAILED' % test)
            failed += 1
            continue
        run = os.path.join(out, 'run_' + stem)
        shutil.rmtree(run, ignore_errors=True)
        os.makedirs(run)
        r = subprocess.run([exe], capture_output=True, text=True, cwd=run)
        print(r.stdout.strip())
        if r.returncode:
            failed += 1
    print('run_fixa_native: %d test(s), %d failed' % (len(TESTS), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
