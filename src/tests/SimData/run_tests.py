"""Build and run the SimData.dll unit tests with the original toolchain (cl/link 7.10.3077).

Each test_<name>.cpp defines `int test_<name>()` returning the number of failures.  The
reconstructed TU it covers is compiled with the Mission flags and linked in; engine imports
(__imp_ symbols) are redirected with /ALTERNATENAME to fake pointers defined by the test.

Usage: python run_tests.py [--vs2022]
--vs2022 (stage 3a): everything compiled and linked with the pinned VS2022 toolset and the 3a flags (../vs2022.py)
into build\vs2022; the tests and the bindings are the same.
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import vs2022  # noqa: E402

VS2022 = False      # --vs2022: the pinned VS2022 toolset (main)

HERE = os.path.dirname(os.path.abspath(__file__))
MISSION = os.path.normpath(os.path.join(HERE, r'..\..\silenthunter_root\silenthunter3\src\SimData'))
# msvcrt.lib (/MD import library) is not in the Toolkit; it ships with the VS.NET 2003 SDK.
VC7_LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
MSVCR71 = os.path.join(os.path.dirname(VC7_LIB), '..', 'SDK', 'v1.1', 'Bin', 'msvcr71.dll')
# msvcprt.lib (defaultlib once StdAfx.h includes <map>) is the generated import library.
IMPLIB = r'E:\SH3\build\implib'
FLAGS = '/nologo /c /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DSIMDATA_EXPORTS'.split()

# test name -> (Mission sources, {import symbol: fake pointer})
TESTS = {
    # Date/time, PseudoRandom and formatting helpers of SimData.cpp (SIMDATA-B).  Engine imports
    # that are only referenced (not called) are bound to a null pointer automatically.
    'simdata_utils': (['SimData.cpp'], {}),
    # Coordinates, waypoint list and default sides of MissionObjects.cpp / Sides.cpp (SIMDATA-A).
    'simdata_objects': (['MissionObjects.cpp', 'Sides.cpp'], {
        '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fake_EngAlloc',
        '__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree',
    }),
    # Unit names: sNameInfo, CUnitNamesList, CUnitNamesMap/CUsedNamesMap (UnitNames.cpp, SIMDATA-A).
    'simdata_names': (['UnitNames.cpp', 'Sides.cpp', 'Mission.cpp'], {
        '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fake_EngAlloc',
        '__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree',
    }),
    # Unit-type helpers, platform lookups and random-group counts (Platforms.cpp / RandomUnits.cpp, SIMDATA-B).
    'simdata_platforms': (['Platforms.cpp', 'RandomUnits.cpp'], {
        '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fake_EngAlloc',
        '__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree',
    }),
}


def mission_includes(absolute=False):
    import json
    incs = json.load(open(os.path.join(MISSION, 'build.json'))).get('includes', [])
    out = []
    for i in incs:
        out += ['/I', os.path.normpath(os.path.join(MISSION, i)) if absolute else i]
    return out


# Win32 import libraries the SimData sources call into (GetUserNameA: advapi32).
SYSLIBS = ['advapi32.lib', 'user32.lib']


def cl():
    return vs2022.cl() if VS2022 else os.path.join(VC, 'bin', 'cl.exe')


def link():
    return vs2022.link() if VS2022 else os.path.join(VC, 'bin', 'link.exe')


def flags():
    return vs2022.fix_flags(FLAGS) if VS2022 else FLAGS


def run(cmd, cwd):
    if VS2022:
        return vs2022.run(cmd, cwd)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS + [VC7_LIB, IMPLIB]),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)


def build(name, sources, fakes):
    out = os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022')) if VS2022 else os.path.join(HERE, 'build')
    os.makedirs(out, exist_ok=True)
    objs = []
    for src in sources:
        obj = os.path.join(out, os.path.splitext(src)[0] + '.obj')
        r = run([cl()] + flags() + mission_includes() + ['/Fo' + obj, os.path.join(MISSION, src)],
                MISSION)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    main = os.path.join(out, 'main_%s.cpp' % name)
    with open(main, 'w') as f:
        f.write('#include <stdio.h>\nint test_%s();\nint main() { int n = test_%s(); '
                'printf("%s: %%d failure(s)\\n", n); return n != 0; }\n' % (name, name, name))
    for src in ('test_%s.cpp' % name, main):
        obj = os.path.join(out, os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = run([cl()] + flags() + mission_includes(absolute=True) + ['/Fo' + obj, os.path.join(HERE, src)],
                HERE)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    if VS2022:
        objs.append(vs2022.ftol_obj(out))
    exe = os.path.join(out, 'test_%s.exe' % name)
    alt = ['/ALTERNATENAME:%s=%s' % kv for kv in fakes.items()]
    r = run([link(), '/nologo', '/OUT:' + exe] + alt + objs + SYSLIBS, out)
    if r.returncode:
        # Any other unresolved import (only referenced, never called by the test) -> null pointer.
        extra = sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout)))
        alt += ['/ALTERNATENAME:%s=_fake_unused' % s for s in extra if s.startswith('__imp_') or s.startswith('?')]
        r = run([link(), '/nologo', '/OUT:' + exe] + alt + objs + SYSLIBS, out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
    crt = os.path.join(out, 'msvcr71.dll')
    if VS2022:
        return exe
    if not os.path.exists(crt):
        import shutil
        shutil.copy(MSVCR71, crt)   # /MD runtime, not installed system-wide
    cpp = os.path.join(out, 'msvcp71.dll')
    if not os.path.exists(cpp):
        import shutil
        # C++ runtime (std::map's length_error in UnitNames.cpp imports msvcp71)
        shutil.copy(os.path.join(os.path.dirname(MSVCR71), 'msvcp71.dll'), cpp)
    return exe


def main(argv):
    global VS2022
    VS2022 = '--vs2022' in argv
    bad = 0
    for name, (sources, fakes) in TESTS.items():
        exe = build(name, sources, fakes)
        r = subprocess.run([exe], capture_output=True, text=True)
        sys.stdout.write(r.stdout)
        bad += r.returncode != 0
    print('%d test program(s) failed' % bad)
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
