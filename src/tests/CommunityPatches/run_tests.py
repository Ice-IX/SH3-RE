"""Build and run the community-patch loader unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py [--vs2022]
test_cp_loader.cpp is compiled with the CommunityPatches project's flags (build.json) plus CP_ENABLED and
linked with CommunityPatches.cpp and CPInterface.cpp, then run against the shipped
dist/communitypatches.ini.  Paths are relative to this checkout (the repository root is three levels up).
--vs2022 (stage 3a): the same tests built by the pinned VS2022 toolset with the 3a flags (../vs2022.py) into
build\vs2022.
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(ROOT, 're', 'tools'))
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

CP = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'CommunityPatches')
DIST_INI = os.path.join(ROOT, 'dist', 'communitypatches.ini')
TESTS = {
    'test_cp_loader.cpp': [os.path.join(CP, 'CommunityPatches.cpp'), os.path.join(CP, 'CPInterface.cpp')],
    # the plugin interface (CP_GetInterface, the plugin options): docs/community-patches/N1.md
    'test_cp_interface.cpp': [os.path.join(CP, n) for n in ('CPInterface.cpp', 'CommunityPatches.cpp')],
    'test_cp_core.cpp': [os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_radio.cpp': [os.path.join(CP, 'CPHsieRadioCalc.cpp'), os.path.join(CP, 'CPWolfpackCalc.cpp')],
    'test_cp_crew.cpp': [os.path.join(CP, 'CPHsieCrewCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_stiebler_sim.cpp': [os.path.join(CP, n) for n in ('CPStieblerSimCalc.cpp', 'CPHsieCoreCalc.cpp', 'CommunityPatches.cpp', 'CPInterface.cpp')],
    'test_cp_tycho.cpp': [os.path.join(CP, 'CPTycho.cpp'), os.path.join(CP, 'CommunityPatches.cpp'),
                          os.path.join(CP, 'CPInterface.cpp')],
    'test_cp_hsie_sensors.cpp': [os.path.join(CP, 'CPHsieSensorsCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_patrolgrid.cpp': [os.path.join(CP, 'CPPatrolGridCalc.cpp')],
    'test_cp_stieblercmd.cpp': [os.path.join(CP, 'CPStieblerCmdCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
}


def main(argv=()):
    use_vs = '--vs2022' in argv
    cfg = json.load(open(os.path.join(CP, 'build.json')))
    # /MT: the VC Toolkit 2003 ships no msvcrt.lib (the tested code does not depend on it)
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + ['CP_ENABLED']]
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    if use_vs:
        # --vs2022 (stage 3a): the same tests built by the pinned VS2022 toolset with the 3a flags (../vs2022.py)
        # and VC7.1's float-to-integer casts (ftol_compat, /MT as the tests), into build\vs2022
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
        if os.path.join(CP, 'CPInterface.cpp') in srcs:    # it takes the address of an exe global
            srcs = srcs + [os.path.join(HERE, 'stub_exe_globals.cpp')]
        exe = os.path.join(out, os.path.splitext(test)[0] + '.exe')
        cmd = [cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, test)] + srcs + extra + \
            ['kernel32.lib']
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
    sys.exit(main(sys.argv[1:]))
