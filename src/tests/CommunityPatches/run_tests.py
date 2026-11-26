"""Build and run the community-patch loader unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py
test_cp_loader.cpp is compiled with the CommunityPatches project's flags (build.json) plus CP_ENABLED and
CP_GWX_COMPAT and linked with CommunityPatches.cpp and GwxCompat.cpp, then run against the shipped
dist/communitypatches.ini.
"""
import json
import os
import subprocess
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
CP = r'E:\SH3\src\silenthunter_root\silenthunter3\src\CommunityPatches'
DIST_INI = r'E:\SH3\dist\communitypatches.ini'
TESTS = {
    'test_cp_loader.cpp': [os.path.join(CP, 'CommunityPatches.cpp'), os.path.join(CP, 'GwxCompat.cpp'),
                           os.path.join(CP, 'CPInterface.cpp')],
    # the plugin interface (CP_GetInterface, the plugin options): docs/community-patches/N1.md
    'test_cp_interface.cpp': [os.path.join(CP, n) for n in ('CPInterface.cpp', 'CommunityPatches.cpp', 'GwxCompat.cpp')],
    'test_cp_core.cpp': [os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_radio.cpp': [os.path.join(CP, 'CPHsieRadioCalc.cpp'), os.path.join(CP, 'CPWolfpackCalc.cpp')],
    'test_cp_crew.cpp': [os.path.join(CP, 'CPHsieCrewCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_stiebler_sim.cpp': [os.path.join(CP, n) for n in ('CPStieblerSimCalc.cpp', 'CPHsieCoreCalc.cpp', 'CommunityPatches.cpp', 'GwxCompat.cpp', 'CPInterface.cpp')],
    'test_cp_tycho.cpp': [os.path.join(CP, 'CPTycho.cpp'), os.path.join(CP, 'CommunityPatches.cpp'),
                          os.path.join(CP, 'GwxCompat.cpp'), os.path.join(CP, 'CPInterface.cpp')],
    'test_cp_hsie_sensors.cpp': [os.path.join(CP, 'CPHsieSensorsCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    'test_cp_patrolgrid.cpp': [os.path.join(CP, 'CPPatrolGridCalc.cpp')],
    'test_cp_stieblercmd.cpp': [os.path.join(CP, 'CPStieblerCmdCalc.cpp'), os.path.join(CP, 'CPHsieCoreCalc.cpp')],
    # TEMPORARY (GWX-DLL compatibility): the stack contract of cp::gwx::SceneActionCall
    'test_cp_gwx_sceneaction.cpp': [os.path.join(CP, 'CPGwxSceneAction.cpp')],
}


def main():
    cfg = json.load(open(os.path.join(CP, 'build.json')))
    # /MT: the VC Toolkit 2003 ships no msvcrt.lib (the tested code does not depend on it)
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + ['CP_ENABLED', 'CP_GWX_COMPAT']]
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    os.makedirs(out, exist_ok=True)
    failed = 0
    for test, srcs in TESTS.items():
        if os.path.join(CP, 'CPInterface.cpp') in srcs:    # it takes the address of an exe global
            srcs = srcs + [os.path.join(HERE, 'stub_exe_globals.cpp')]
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
