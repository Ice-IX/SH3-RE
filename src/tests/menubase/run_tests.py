"""Build and run the menubase unit tests with the original toolchain (cl/link 7.10.3077).

Usage: python run_tests.py
Each test is compiled with the menubase flags (build.json) with __declspec defined
away, so the engine's dllimport declarations become plain declarations that
engine_stubs.cpp defines, and is linked with the reconstructed TUs it tests.
"""
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = r'E:\SH3\src\silenthunter_root\silenthunter3\src\menubase'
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
    os.makedirs(out, exist_ok=True)
    failed = 0
    for test, srcs in TESTS.items():
        exe = os.path.join(out, os.path.splitext(test)[0] + '.exe')
        cmd = [os.path.join(VC, 'bin', 'cl.exe')] + flags + ['/Fo' + out + '\\', '/Fe' + exe,
                                                             os.path.join(HERE, test)] + srcs + ['kernel32.lib']
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
        if r.returncode and 'LNK1120' in r.stdout:
            # dllexport makes every engine class emit its vtable / implicit members, which
            # pull in engine functions the tests never call: point those at a trap.
            alt = []
            for name in sorted(set(re.findall(r'unresolved external symbol "[^"]*" \((\S+)\)', r.stdout))):
                target = ALIASES.get(name, '_menubase_test_unreachable')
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
