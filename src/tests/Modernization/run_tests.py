"""Build and run the modernization unit tests (native resolution and UI scaling) with the original toolchain
(cl/link 7.10.3077).

Usage: python run_tests.py
Each test is compiled with the Modernization project's flags (build.json) plus MOD_ENABLED and linked with the
TUs it tests (the pure ModCalc.cpp: no engine, no Windows calls), then run with the shipped
dist/communitypatches.ini (its [Display] section).
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 're', 'tools'))
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

MOD = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'Modernization')
DIST_INI = os.path.join(ROOT, 'dist', 'communitypatches.ini')
TESTS = {
    'test_mod_calc.cpp': [os.path.join(MOD, 'ModCalc.cpp')],
}


def main():
    cfg = json.load(open(os.path.join(MOD, 'build.json')))
    # /MT: the VC Toolkit 2003 ships no msvcrt.lib (the tested code does not depend on it)
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + ['MOD_ENABLED']]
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
        r = subprocess.run([exe, DIST_INI], capture_output=True, text=True)
        print('%s: %s' % (test, r.stdout.strip()))
        failed += r.returncode != 0
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
