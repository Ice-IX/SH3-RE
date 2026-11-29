"""Build and run the stage-2 stability unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py
Each test is compiled with STAB_ENABLED (the fixes' code paths, Stability/Stability.h) and run in a fresh scratch
folder (build\\run_<test>).
"""
import os
import shutil
import subprocess
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = ['test_stab_file.cpp', 'test_stab_switch.cpp', 'test_stab_switch_off.cpp',
         'test_msgnet_save.cpp', 'test_msgnet_save_off.cpp',   # MP-20 / MP-13 in MessageNet
         'test_last_attacker.cpp', 'test_last_attacker_off.cpp',   # AI-03: the last attacker's save entry
         'test_stab_exe_switch.cpp']   # the exe's SH3_StabilitySwitch (Stability.cpp): old key names


def main():
    flags = ['/nologo', '/O2', '/MT', '/W3', '/EHsc', '/DWIN32', '/DNDEBUG', '/DSTAB_ENABLED']
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    os.makedirs(out, exist_ok=True)
    failed = 0
    for test in TESTS:
        stem = os.path.splitext(test)[0]
        exe = os.path.join(out, stem + '.exe')
        cmd = [os.path.join(VC, 'bin', 'cl.exe')] + flags + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, test),
                                                             'kernel32.lib']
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
    sys.exit(main())
