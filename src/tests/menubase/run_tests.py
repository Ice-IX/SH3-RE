"""Build and run the menubase unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py [--vs2022]
Each test is compiled with the menubase flags (build.json) with __declspec defined
away, so the engine's dllimport declarations become plain declarations that
engine_stubs.cpp defines, and is linked with the reconstructed TUs it tests.
--vs2022 (stage 3a WP8): the same tests built by the pinned VS2022 toolset with the 3a flags (../vs2022.py) and
VC7.1's float-to-integer casts (ftol_compat, /MT as the tests) into build\vs2022.
"""
import json
import os
_SRC = os.path.abspath(__file__).rsplit(os.sep + 'tests' + os.sep, 1)[0]   # this tree's src/
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import thistree  # noqa: E402,F401  this checkout's re\tools first; SH3_UBI -> this checkout's src
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.join(_SRC, r'silenthunter_root\silenthunter3\src\menubase')
TESTS = {
    'test_menuinput.cpp': [os.path.join(HERE, 'engine_stubs.cpp'), os.path.join(PROJ, 'menumanagers.cpp')],
}


# Engine symbols that the tested code really calls but whose stub cannot be written with
# the engine headers' declaration (dllexport + inline in Kernel.h).
ALIASES = {
    '??2@YAPAXIPBDH@Z': '?TestEngNew@@YAPAXIPBDH@Z',
    '??_U@YAPAXIPBDH@Z': '?TestEngNew@@YAPAXIPBDH@Z',
}


def main():
    cfg = json.load(open(os.path.join(PROJ, 'build.json')))
    # /MT: the VC Toolkit 2003 ships no msvcrt.lib (the tested code does not depend on it)
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split()
    flags += ['/D' + d for d in cfg.get('defines', [])]
    # The engine declarations become local (dllexport) definitions supplied by
    # engine_stubs.cpp instead of __imp_ references.
    # Kernel: the client view with KERNEL_API empty (its DLL view now carries the DLL's own
    # header-inline bodies, which would collide with the stubs).  FileManager: the DLL view
    # selects its classes with FM_USE_<X>, so all of them are selected here.
    flags += ['/DKERNEL_API=', '/DKERNEL_NO_CLIENT_INLINE_BODIES', '/DFILEMANAGER_EXPORTS', '/DUTILS_EXPORTS']
    flags += ['/DFM_USE_' + x for x in ('STRUCTS', 'CFGCRYPT', 'INIFILE', 'STDFILE', 'TEXTFILE', 'FOLDERMANAGER',
                                         'BIGFILEMANAGER', 'ARCHIVE', 'LOCALPROTO')]
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build')
    cl, extra, unresolved = os.path.join(VC, 'bin', 'cl.exe'), [], None
    if '--vs2022' in sys.argv:      # stage 3a: the pinned VS2022 toolset and the 3a flags (../vs2022.py)
        sys.path.insert(0, os.path.dirname(HERE))
        import vs2022
        flags = vs2022.fix_flags(flags)
        env, cl, out, unresolved = vs2022.tools()['env'], vs2022.cl(), os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022')), \
            vs2022.unresolved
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
        cmd = [cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, test)] + srcs + extra + \
            ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
        if r.returncode and 'LNK1120' in r.stdout:
            # dllexport makes every engine class emit its vtable / implicit members, which
            # pull in engine functions the tests never call: point those at a trap.
            alt = []
            names = unresolved(r.stdout) if unresolved else \
                sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout)))
            for name in names:
                vs = sys.modules.get('vs2022')     # (--vs2022: x64 names matched by signature)
                target = vs.arch_lookup(ALIASES, name, '_menubase_test_unreachable') if vs else \
                    ALIASES.get(name, '_menubase_test_unreachable')
                alt.append('/ALTERNATENAME:%s=%s' % (name, target))
            r = subprocess.run(cmd + ['/link'] + alt, env=env, capture_output=True, text=True, cwd=out)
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
