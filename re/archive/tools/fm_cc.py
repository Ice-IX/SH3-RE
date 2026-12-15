"""Scratch compile with the FileManager build.json flags; print the function emission order.

Usage: python fm_cc.py file.cpp [--extra "/Dx"] [--asm]
The source is compiled in its own directory (cwd) with the FileManager project's flags
and defines, plus /I for the FileManager project directory.
"""
import argparse
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402

PROJ = r'E:\SH3\src\silenthunter_root\silenthunter3\src\FileManager'


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('--extra', default='')
    ap.add_argument('--asm', action='store_true')
    a = ap.parse_args(argv)
    cfg = json.load(open(os.path.join(PROJ, 'build.json')))
    src = os.path.abspath(a.src)
    d = os.path.dirname(src)
    obj = os.path.splitext(src)[0] + '.obj'
    flags = cfg['flags'].split() + ['/D' + x for x in cfg['defines']] + a.extra.split()
    flags += ['/I' + PROJ]
    if a.asm:
        flags += ['/FAsc', '/Fa' + os.path.splitext(src)[0] + '.cod']
    env = dict(os.environ)
    env['PATH'] = os.path.join(VC, 'bin') + os.pathsep + env.get('PATH', '')
    env['INCLUDE'] = os.pathsep.join(SYSTEM_INCLUDES)
    r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + flags + ['/Fo' + obj, src], cwd=d, env=env,
                  capture_output=True, text=True)
    if r.returncode:
        print(r.stdout, r.stderr)
        return 1
    for n in obj_order(obj):
        print(n)
    return 0


def obj_order(path):
    """Function names of an object in emission order (code sections in table order)."""
    from coff import CoffObject, SYM_CLASS_EXTERNAL, SYM_CLASS_STATIC
    o = CoffObject.load(path)
    out = []
    for sec in o.sections:
        if not (sec.chars & 0x20) or not sec.size:
            continue
        syms = sorted((s for s in o.symbols if s.secnum == sec.index and s.name != sec.name
                       and s.sclass in (SYM_CLASS_EXTERNAL, SYM_CLASS_STATIC)
                       and (s.is_function or s.sclass == SYM_CLASS_EXTERNAL)), key=lambda s: s.value)
        last = None
        for s in syms:
            if s.value != last and not s.name.startswith('$L') and not s.name.startswith('__ehhandler$'):
                out.append(s.name)
            last = s.value
    return out


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
