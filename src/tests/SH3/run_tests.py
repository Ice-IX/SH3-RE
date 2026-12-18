"""Build and run the SH3 project unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py [--vs2022] [--no-diff]
Each test_*.cpp is compiled with the SH3 project's flags (build.json) and linked with
the reconstructed sources it tests (TESTS below), then executed.  Then the stage-3a WP6 differentials (VC7.1 and
VS2022 builds of the same test sources): run_com_rules.py (SH3/Pages/ComAccountRules.h against ATL 7.1's atlrx.h) and
run_crt_parse.py --print (the data files' fields through MSVCR71's and the UCRT's atof / sscanf, SH3/Crt71Fmt.h
against msvcr71's %f; skipped without the game's and GWX's data folders).  They run in the VC7.1 mode only (they build
both sides themselves); --no-diff skips them (src/tests/run_all.py runs them as rows of their own).
"""
import json
import os
_SRC = os.path.abspath(__file__).rsplit(os.sep + 'tests' + os.sep, 1)[0]   # this tree's src/
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SH3 = os.path.join(_SRC, r'silenthunter_root\silenthunter3\src\SH3')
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
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    if '--vs2022' in sys.argv:      # stage 3a: the pinned VS2022 toolset and the 3a flags (../vs2022.py)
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
    for test, srcs in TESTS.items():
        exe = os.path.join(out, os.path.splitext(test)[0] + '.exe')
        cmd = [cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe,
                                                             os.path.join(HERE, test)] + srcs + extra + ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
        if r.returncode:
            print(r.stdout + r.stderr)
            print('%s: BUILD FAILED' % test)
            failed += 1
            continue
        r = subprocess.run([exe], capture_output=True, text=True)
        print('%s: %s' % (test, r.stdout.strip()))
        failed += r.returncode != 0
    if '--vs2022' in sys.argv or '--no-diff' in sys.argv:   # the differentials below build both sides: run them once
        return 1 if failed else 0
    import run_com_rules   # ComAccountRules.h against ATL 7.1's atlrx.h (stage 3a WP6)
    failed += run_com_rules.main() != 0
    import run_crt_parse   # MSVCR71 / UCRT parsing of the data files and SH3/Crt71Fmt.h (stage 3a WP6; needs the data)
    if all(os.path.isdir(d) for d in run_crt_parse.DEFAULT_DATA):
        failed += run_crt_parse.main(['--print']) != 0
    else:
        print('run_crt_parse: skipped (no %s)' % ' / '.join(run_crt_parse.DEFAULT_DATA))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
