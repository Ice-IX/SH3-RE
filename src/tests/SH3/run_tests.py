"""Build and run the SH3 project unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py
Each test_*.cpp is compiled with the SH3 project's flags (build.json) and linked with
the reconstructed sources it tests (TESTS below), then executed.
"""
import json
import os
import subprocess
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SH3 = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3'
TESTS = {
    'test_timer.cpp': [os.path.join(SH3, 'Timer.cpp')],
}


def main():
    cfg = json.load(open(os.path.join(SH3, 'build.json')))
    # /MT: the VC Toolkit 2003 ships no msvcrt.lib (the tested code does not depend on it)
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + ['/D' + d for d in cfg.get('defines', [])]
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    os.makedirs(out, exist_ok=True)
    failed = 0
    for test, srcs in TESTS.items():
        exe = os.path.join(out, os.path.splitext(test)[0] + '.exe')
        cmd = [os.path.join(VC, 'bin', 'cl.exe')] + flags + ['/Fo' + out + '\\', '/Fe' + exe,
                                                             os.path.join(HERE, test)] + srcs + ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
        if r.returncode:
            print(r.stdout + r.stderr)
            print('%s: BUILD FAILED' % test)
            failed += 1
            continue
        r = subprocess.run([exe], capture_output=True, text=True)
        print('%s: %s' % (test, r.stdout.strip()))
        failed += r.returncode != 0
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
