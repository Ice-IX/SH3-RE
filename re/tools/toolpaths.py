r"""Where the toolchain and the repository live (one place; docs/BUILDING.md).

Environment variables (each optional; the defaults are this project's own machine layout):
  SH3_TOOLS   the tooling folder: vc71\, psdk2003\, netsdk11\, vs2003\ (build.ps1's setup stage lays it out)
              default E:\tools
  SH3_ROOT    the repository root (src\, re\, build\)                       default: this checkout
  SH3_UBI     the path the original build compiled from, the source tree's alias: __FILE__ strings of
              headers found next to their includer are absolute and start with it   default E:\ubi_projects
  SH3_THIRD_PARTY      the extracted third-party sources (re/tools/third_party.py)   default <SH3_ROOT>\third_party
  SH3_VC71, SH3_PSDK   older single-tool overrides, still honoured (cc.py, relink.py, mkimplib.py)
"""
import os

TOOLS = os.environ.get('SH3_TOOLS') or r'E:\tools'
ROOT = os.environ.get('SH3_ROOT') or os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))   # this checkout
UBI = os.environ.get('SH3_UBI') or r'E:\ubi_projects'

VC71 = os.environ.get('SH3_VC71') or os.path.join(TOOLS, 'vc71')                 # cl 13.10.3077, link 7.10.3077
PSDK_ROOT = os.path.join(TOOLS, 'psdk2003')                                     # Platform SDK Feb 2003
PSDK = os.environ.get('SH3_PSDK') or os.path.join(PSDK_ROOT, 'common')          # include\, Lib\
VC7LIB = os.path.join(TOOLS, 'netsdk11', 'Program Files', 'Microsoft Visual Studio .NET 2003', 'Vc7', 'lib')
VS2003 = os.path.join(TOOLS, 'vs2003')                                          # atlmfc\ from the VS.NET 2003 disc
ATLS_LIB = os.path.join(VS2003, 'atlmfc', 'lib', 'atls.lib')
RC = os.path.join(PSDK_ROOT, 'x86', 'Bin', 'RC.Exe')
CVTRES = os.path.join(PSDK_ROOT, 'bin', 'win64', 'cvtres.exe')   # 7.10.2240 (an i386 binary)

SRC = os.path.join(ROOT, 'src')
BUILD = os.path.join(ROOT, 'build')
PROGRESS = os.path.join(ROOT, 're', 'progress')
VANILLA = os.path.join(ROOT, 'vanilla') if os.path.isdir(os.path.join(ROOT, 'vanilla')) else r'E:\SH3\vanilla'   # worktrees have none
GWX = os.path.join(ROOT, 'GWX')

_DEFAULT_TOOLS = r'E:\tools'


def third_party_root():
    """The extracted third-party packages (third_party.py): SH3_THIRD_PARTY, else <SH3_ROOT>\\third_party."""
    return os.path.abspath(os.environ.get('SH3_THIRD_PARTY') or os.path.join(ROOT, 'third_party'))


def tool_path(p):
    """A path a build.json names below the default tooling folder (E:/tools/...), moved below SH3_TOOLS.
    Unchanged when SH3_TOOLS is the default or the path lies elsewhere (so the command line, and with it
    every object, stays what it was on the project machine).  `tp:<package>/<folder>` is a folder below
    the third-party root (a package third_party.py extracted)."""
    if p.startswith('tp:'):
        return os.path.join(third_party_root(), p[3:].replace('/', os.sep))
    norm = p.replace('/', '\\')
    if TOOLS.rstrip('\\/').lower() == _DEFAULT_TOOLS.lower():
        return p
    if norm.lower().startswith(_DEFAULT_TOOLS.lower() + '\\'):
        return os.path.join(TOOLS, norm[len(_DEFAULT_TOOLS) + 1:])
    return p
