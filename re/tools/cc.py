"""Compile a translation unit with the original toolchain (cl 13.10.3077).

Usage: cc.py [--flags "..."] source.cpp [-o out.obj] [-I dir ...]
The default flags are the ones established for SH3 game code (see
docs/toolchain.md); override them when calibrating.  Prints the object path.

Core helper: VC, PSDK and SYSTEM_INCLUDES (toolchain locations from toolpaths.py, i.e.
SH3_VC71 / SH3_PSDK / SH3_TOOLS) are imported by sh3match.py and most compile tools.
cl runs through cltmp.run (fixed-length TMP/TEMP).
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cltmp  # noqa: E402
import toolpaths  # noqa: E402

VC = toolpaths.VC71          # SH3_VC71, else SH3_TOOLS\vc71 (default E:\tools\vc71)
PSDK = toolpaths.PSDK        # SH3_PSDK, else SH3_TOOLS\psdk2003\common
DEFAULT_FLAGS = '/nologo /c /O2 /MD /GS /EHsc /W3 /DWIN32 /DNDEBUG /D_WINDOWS'
# Same order as the VS.NET 2003 defaults: VC headers first, then the Platform SDK.
SYSTEM_INCLUDES = [os.path.join(VC, 'include'), os.path.join(PSDK, 'include')]
SYSTEM_LIBS = [os.path.join(VC, 'lib'), os.path.join(PSDK, 'Lib')]


def compile_tu(src, out=None, flags=DEFAULT_FLAGS, includes=(), cwd=None):
    """Compile `src` to `out` (default: beside the source) with cl 13.10; return the object path."""
    out = out or os.path.splitext(src)[0] + '.obj'
    env = dict(os.environ)
    env['PATH'] = os.path.join(VC, 'bin') + os.pathsep + env.get('PATH', '')
    env['INCLUDE'] = os.pathsep.join(list(includes) + SYSTEM_INCLUDES)
    cmd = [os.path.join(VC, 'bin', 'cl.exe')] + flags.split() + ['/Fo' + out, src]
    p = cltmp.run(cmd, env=env, capture_output=True, text=True, cwd=cwd)   # fixed-length TMP/TEMP
    if p.returncode:
        sys.stderr.write(p.stdout + p.stderr)
        raise SystemExit('compile failed: %s' % src)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('-o', dest='out')
    ap.add_argument('--flags', default=DEFAULT_FLAGS)
    ap.add_argument('-I', dest='inc', action='append', default=[])
    a = ap.parse_args(argv)
    print(compile_tu(a.src, a.out, a.flags, a.inc))


if __name__ == '__main__':
    main(sys.argv[1:])
