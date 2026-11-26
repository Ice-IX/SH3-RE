"""Compile a scratch .cpp with SH3Sound's build.json flags (cl runs in the SH3Sound project directory,
so its includes resolve) and print the object's code COMDATs in emission order with their sizes.

Usage: ss_exp.py <file.cpp> [--pch StdAfx.h] [extra cl flags...]
With --pch, StdAfx.cpp next to the file is compiled first with /Yc<hdr> and the file with /Yu<hdr>.
"""
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
import cltmp  # noqa: E402
from coff import CoffObject  # noqa: E402

PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Sound'


def compile_obj(cpp, extra=()):
    """Compile a scratch .cpp with SH3Sound's build.json flags (+ extra) next to the source."""
    proj, cfg = sh3match.find_build_json(os.path.join(PROJECT, 'SdAlgo.cpp'))
    flags = cfg['flags'].split() + ['/D' + d for d in cfg.get('defines', [])]
    for inc in cfg.get('includes', []):
        flags += ['/I', sh3match.toolpaths.tool_path(inc)]     # tp: / SH3_TOOLS, as sh3match compiles
    flags += ['/I', PROJECT] + list(extra)
    out = os.path.splitext(os.path.abspath(cpp))[0] + '.obj'
    env = dict(os.environ, INCLUDE=os.pathsep.join(sh3match.SYSTEM_INCLUDES),
               PATH=os.path.join(sh3match.VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = cltmp.run([os.path.join(sh3match.VC, 'bin', 'cl.exe')] + flags + ['/Fo' + out, os.path.abspath(cpp)],
                  cwd=PROJECT, env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit('compile failed')
    return out


def main(argv):
    extra = list(argv[1:])
    if '--pch' in extra:
        i = extra.index('--pch')
        hdr = extra[i + 1]
        del extra[i:i + 2]
        d = os.path.dirname(os.path.abspath(argv[0]))
        pch = os.path.join(d, 'exp.pch')
        compile_obj(os.path.join(d, 'StdAfx.cpp'), ['/Yc' + hdr, '/Fp' + pch])
        extra += ['/Yu' + hdr, '/Fp' + pch]
    out = compile_obj(argv[0], extra)
    obj = CoffObject.load(out)
    for name, sec in sh3match.compiled_functions(obj):
        print('%5d %s' % (len(sec.data), name[:110]))


if __name__ == '__main__':
    main(sys.argv[1:])
