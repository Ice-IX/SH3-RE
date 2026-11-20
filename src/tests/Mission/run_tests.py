"""Build and run the Mission unit tests with the original toolchain (cl/link 7.10.3077).

Each test_<name>.cpp defines `int test_<name>()` returning the number of failures.  The
reconstructed TU it covers is compiled with the Mission flags and linked in; engine imports
(__imp_ symbols) are redirected with /ALTERNATENAME to fake pointers defined by the test.

Usage: python run_tests.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
MISSION = os.path.normpath(os.path.join(HERE, r'..\..\silenthunter_root\silenthunter3\src\Mission'))
# msvcrt.lib (/MD import library) is not in the Toolkit; it ships with the VS.NET 2003 SDK.
VC7_LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
MSVCR71 = os.path.join(os.path.dirname(VC7_LIB), '..', 'SDK', 'v1.1', 'Bin', 'msvcr71.dll')
FLAGS = '/nologo /c /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS'.split()

# test name -> (Mission sources, {import symbol: fake pointer})
TESTS = {
    'platformsinfo': (['PlatformsInfo.cpp'], {
        '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fake_EngAlloc',
        '__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree',
        '__imp_?LoadTgaTexture@@YAPAUsTexture@@PADII0@Z': '_fake_LoadTgaTexture',
    }),
}


def mission_includes(absolute=False):
    import json
    incs = json.load(open(os.path.join(MISSION, 'build.json'))).get('includes', [])
    out = []
    for i in incs:
        out += ['/I', os.path.normpath(os.path.join(MISSION, i)) if absolute else i]
    return out


def run(cmd, cwd):
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS + [VC7_LIB]),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)


def build(name, sources, fakes):
    out = os.path.join(HERE, 'build')
    os.makedirs(out, exist_ok=True)
    objs = []
    for src in sources:
        obj = os.path.join(out, os.path.splitext(src)[0] + '.obj')
        r = run([os.path.join(VC, 'bin', 'cl.exe')] + FLAGS + mission_includes() + ['/Fo' + obj, os.path.join(MISSION, src)],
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
        r = run([os.path.join(VC, 'bin', 'cl.exe')] + FLAGS + mission_includes(absolute=True) + ['/Fo' + obj, os.path.join(HERE, src)],
                HERE)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    exe = os.path.join(out, 'test_%s.exe' % name)
    alt = ['/ALTERNATENAME:%s=%s' % kv for kv in fakes.items()]
    r = run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe] + alt + objs, out)
    if r.returncode:
        # Any other unresolved import (only referenced, never called by the test) -> null pointer.
        extra = sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout)))
        alt += ['/ALTERNATENAME:%s=_fake_unused' % s for s in extra if s.startswith('__imp_') or s.startswith('?')]
        r = run([os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe] + alt + objs, out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
    crt = os.path.join(out, 'msvcr71.dll')
    if not os.path.exists(crt):
        import shutil
        shutil.copy(MSVCR71, crt)   # /MD runtime, not installed system-wide
    return exe


def main():
    bad = 0
    for name, (sources, fakes) in TESTS.items():
        exe = build(name, sources, fakes)
        r = subprocess.run([exe], capture_output=True, text=True)
        sys.stdout.write(r.stdout)
        bad += r.returncode != 0
    print('%d test program(s) failed' % bad)
    return bad


if __name__ == '__main__':
    sys.exit(main())
