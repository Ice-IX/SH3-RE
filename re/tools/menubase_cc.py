r"""Compile a scratch C++ file with the menubase flags and list the code COMDATs
in object order (name, size), optionally disassembling one of them.

Usage: menubase_cc.py <file.cpp> [--flags "..."] [--dis SYMBOL_SUBSTRING]
"""
import argparse
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402
from coff import CoffObject  # noqa: E402

FLAGS = '/nologo /c /O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS'


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('--flags', default=FLAGS)
    ap.add_argument('--dis')
    a = ap.parse_args(argv)
    src = os.path.abspath(a.src)
    obj = os.path.splitext(src)[0] + '.obj'
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + a.flags.split() + ['/Fo' + obj, src],
                  cwd=os.path.dirname(src), env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout + r.stderr)
        return 1
    o = CoffObject.load(obj)
    for sec in o.sections:
        if sec.chars & 0x20 and sec.data:
            names = [s.name for s in o.symbols if s.secnum == sec.index and s.value == 0 and s.is_function]
            print('%3d %5d %s' % (sec.index, len(sec.data), names[0] if names else '?'))
            if a.dis and names and a.dis in names[0]:
                import capstone
                md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
                for ins in md.disasm(bytes(sec.data), 0):
                    print('    %04x %-20s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
