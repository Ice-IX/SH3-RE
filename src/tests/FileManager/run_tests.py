"""Build and run the FileManager.dll unit tests with the original toolchain (cl/link 7.10.3077).

Each test_<name>.cpp defines `int test_<name>()` returning the number of failures.  The
reconstructed TU(s) it covers are compiled with the FileManager build.json flags from the
project directory (so __FILE__ is ".\\X.cpp") and linked in.  Engine imports are bound with
/ALTERNATENAME: __imp_ symbols listed in FAKES to the fake pointers the test defines, every
other unresolved __imp_ symbol to `fake_unused` (a null pointer: must not be called) and
unresolved plain symbols (vtable slots of Kernel classes) to `fake_unused_fn`.

Usage: python run_tests.py [--stability] [--vs2022] [name ...]
--vs2022 (stage 3a): everything compiled and linked with the pinned VS2022 toolset and the 3a flags (../vs2022.py;
the build.json flags less what VS2022 no longer knows) into build\vs2022; the tests and the bindings are the same.
"""
import json
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import vs2022  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.normpath(os.path.join(HERE, r'..\..\silenthunter_root\silenthunter3\src\FileManager'))
OUT = os.path.join(HERE, 'build')
VC7_LIB = r'E:\tools\netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib'
MSVCR71 = os.path.join(os.path.dirname(VC7_LIB), '..', 'SDK', 'v1.1', 'Bin', 'msvcr71.dll')
IMPLIB = r'E:\SH3\build\implib'
ENG = {
    '__imp_?EngAlloc@@YAPAXIPBDH@Z': '_fake_EngAlloc',
    '__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree',
}

# test name -> (FileManager sources, import fakes)
TESTS = {
    # FM-A
    'fm_cfgcrypt': (['CfgCrypt.cpp'], {'__imp_?EngFree@@YAXPAX@Z': '_fake_EngFree'}),
    'fm_fmutil': (['fmutil.cpp'], ENG),
    'fm_inifile': (['IniFile.cpp', 'CfgCrypt.cpp'], ENG),
    # T3 list 3 / T5: the ini round trip on the shipped files (SH3_GAME_DIR or the Steam install) and synthetic ones
    'fm_ini_roundtrip': (['IniFile.cpp', 'CfgCrypt.cpp'], ENG),
    # FM-B (each fakes the fmutil helpers it needs)
    'fm_stdfile': (['StdFile.cpp'], {}),
    'fm_archive': (['Archive.cpp'], {}),
    'fm_userpath': (['UserPath.cpp'], {}),
    # [Stability] IniParserFix (INI-PARSER): the whitespace and NewSection cases; with --stability the test is the exe
    # (Stability.cpp with STAB_EXE: the switch from communitypatches.ini next to it, read before main), plain: 1.4b
    'fm_inifile_parser': (['IniFile.cpp', 'CfgCrypt.cpp', ('..\\Stability\\Stability.cpp', ['/DSTAB_EXE'])], ENG),
}
# --stability (stage 2, Stability/Stability.h): every test again with STAB_ENABLED (the fixes must keep the
# normal behaviour), plus the tests of the fixed cases
STAB_TESTS = {
    'fm_inifile_stab': (['IniFile.cpp', 'CfgCrypt.cpp'], ENG),
}


VS2022 = False      # --vs2022: the pinned VS2022 toolset (main)


def cl():
    return vs2022.cl() if VS2022 else os.path.join(VC, 'bin', 'cl.exe')


def run(cmd, cwd):
    if VS2022:
        return vs2022.run(cmd, cwd)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               LIB=os.pathsep.join(SYSTEM_LIBS + [VC7_LIB, IMPLIB]),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)


def build_and_run(name, srcs, fakes, flags):
    objs = []
    for src in srcs:
        src, extra = src if isinstance(src, tuple) else (src, [])     # (path from PROJ, extra defines)
        obj = os.path.join(OUT, os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = run([cl()] + flags + extra + ['/Fo' + obj, '.\\' + src], PROJ)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    if VS2022:
        objs.append(vs2022.ftol_obj(OUT))
    main_cpp = os.path.join(OUT, 'main_%s.cpp' % name)
    with open(main_cpp, 'w') as f:
        f.write('#include <stdio.h>\nint test_%s();\nint main() { int n = test_%s(); '
                'printf("%s: %%d failure(s)\\n", n); return n != 0; }\n' % (name, name, name))
    for src in (os.path.join(HERE, 'test_%s.cpp' % name), main_cpp):
        obj = os.path.join(OUT, os.path.splitext(os.path.basename(src))[0] + '.obj')
        r = run([cl(), '/nologo', '/c', '/O2', '/MD', '/W3'] + (vs2022.compile_flags() if VS2022 else []) +
                ['/Fo' + obj, src], HERE)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        objs.append(obj)
    exe = os.path.join(OUT, 'test_%s.exe' % name)
    link = [vs2022.link() if VS2022 else os.path.join(VC, 'bin', 'link.exe'), '/nologo', '/OUT:' + exe] + objs + \
        ['user32.lib']
    link += ['/ALTERNATENAME:%s=%s' % kv for kv in fakes.items()]
    r = run(link, OUT)
    if r.returncode:
        extra = sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout)) |
                       set(re.findall(r'unresolved external symbol (\S+) ', r.stdout)))
        alt = []
        for s in extra:
            if s in fakes:
                continue
            alt.append('/ALTERNATENAME:%s=%s' % (s, '_fake_unused' if s.startswith('__imp_') else '_fake_unused_fn'))
        r = run(link + alt, OUT)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
    for dll in () if VS2022 else ('msvcr71.dll', 'msvcp71.dll'):
        if not os.path.exists(os.path.join(OUT, dll)):
            shutil.copy(os.path.join(os.path.dirname(MSVCR71), dll), os.path.join(OUT, dll))
    r = subprocess.run([exe], capture_output=True, text=True, cwd=OUT)
    sys.stdout.write(r.stdout)
    return r.returncode != 0


def main(argv):
    cfg = json.load(open(os.path.join(PROJ, 'build.json')))
    flags = cfg['flags'].split() + ['/D' + d for d in cfg['defines']]
    global VS2022, OUT
    stab = '--stability' in argv
    VS2022 = '--vs2022' in argv
    argv = [a for a in argv if a not in ('--stability', '--vs2022', '--x64')]
    tests = dict(TESTS, **STAB_TESTS) if stab else TESTS
    if stab:
        flags = flags + ['/DSTAB_ENABLED']
    if VS2022:
        flags = vs2022.fix_flags(flags)
        OUT = os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022'))
    os.makedirs(OUT, exist_ok=True)
    names = argv or list(tests)
    bad = 0
    for name in names:
        srcs, fakes = tests[name]
        bad += build_and_run(name, srcs, fakes, flags)
    print('%d of %d test program(s) failed' % (bad, len(names)))
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
