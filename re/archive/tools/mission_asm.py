"""Compile a scratch .cpp with the Mission flags and print the assembly listing (/FAs).

Usage: mission_asm.py <file.cpp> [function-substring ...]
Includes: the Mission project directory.  Prints only the listed functions when given.
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402

MISSION = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Mission'
FLAGS = '/nologo /c /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS'


def main(argv):
    src = os.path.abspath(argv[0])
    out_dir = os.path.dirname(src)
    asm = os.path.splitext(src)[0] + '.asm'
    env = dict(os.environ, INCLUDE=os.pathsep.join([MISSION] + SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + FLAGS.split() +
                  ['/FA', '/Fa' + asm, '/Fo' + os.path.join(out_dir, 'x.obj'), src],
                  env=env, capture_output=True, text=True, cwd=out_dir)
    if r.returncode:
        print(r.stdout + r.stderr)
        return 1
    text = open(asm, encoding='latin1').read()
    if len(argv) == 1:
        print(text)
        return 0
    for m in re.finditer(r'^(\S+)\s+PROC NEAR.*?^\1\s+ENDP', text, re.M | re.S):
        if any(k in m.group(1) for k in argv[1:]):
            print(m.group(0))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
