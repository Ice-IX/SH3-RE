"""Build and run the stage-2 stability unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py [--vs2022]
Each test is compiled with STAB_ENABLED (the fixes' code paths, Stability/Stability.h) and run in a fresh scratch
folder (build\\run_<test>).
--vs2022 (stage 3a): the same tests built by the pinned VS2022 toolset with the 3a flags (../vs2022.py) and VC7.1's
float-to-integer casts (ftol_compat) into build\\vs2022.
"""
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = ['test_stab_file.cpp', 'test_stab_switch.cpp', 'test_stab_switch_off.cpp',
         'test_msgnet_save.cpp', 'test_msgnet_save_off.cpp',   # MP-20 / MP-13 in MessageNet
         'test_last_attacker.cpp', 'test_last_attacker_off.cpp',   # AI-03: the last attacker's save entry
         'test_stab_exe_switch.cpp']   # the exe's SH3_StabilitySwitch (Stability.cpp): old key names


def main(argv=()):
    use_vs = '--vs2022' in argv
    flags = ['/nologo', '/O2', '/MT', '/W3', '/EHsc', '/DWIN32', '/DNDEBUG', '/DSTAB_ENABLED']
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    if use_vs:
        sys.path.insert(0, os.path.dirname(HERE))
        import vs2022
        flags = vs2022.fix_flags(flags)
        env, cl, out = vs2022.tools()['env'], vs2022.cl(), os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022'))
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
    for test in TESTS:
        stem = os.path.splitext(test)[0]
        exe = os.path.join(out, stem + '.exe')
        cmd = [cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, test)] + extra + ['kernel32.lib']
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
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
