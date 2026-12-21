r"""Where the toolchain, the repository and the game folders live (one place; docs/BUILDING.md "Your machine").

Every value comes from the environment variable, else this machine's sh3paths.ini (re\tools\sh3config.py; written
by `python -I re\tools\setup_paths.py`), else a default derived from the checkout -- never a fixed drive:
  TOOLS     SH3_TOOLS    tools        the tooling folder: vc71\, psdk2003\, netsdk11\, vs2003\ (build.ps1's setup
                                      stage lays it out)                              default <checkout>\tools
  ROOT      SH3_ROOT                  the repository root (src\, re\, build\)        default: this checkout
  UBI       SH3_UBI      build_path   the path the original build compiled from, the source tree's alias: __FILE__
                                      strings of headers found next to their includer are absolute and start with
                                      it (byte matching only)                         default: <checkout>\src
  VANILLA   SH3_VANILLA  vanilla      the original 1.4b images                        default <main checkout>\vanilla
  GAME      SH3_GAME     game         a stock 1.4b installation (read only)           default: none (tests SKIP)
  GWX_GAME  SH3_GWX      gwx          a GWX installation (read only)                  default <main checkout>\GWX if any
  ONEALEX   SH3_ONEALEX  onealex      a OneAlex Extended installation (read only)     default: none (tests SKIP)
  SH3_THIRD_PARTY        third_party  the extracted third-party sources (re/tools/third_party.py)
                                                                                      default <SH3_ROOT>\third_party
  SH3_VC71, SH3_PSDK     older single-tool overrides, still honoured (cc.py, relink.py, mkimplib.py)
GAME, GWX_GAME, ONEALEX, FFMPEG are None when not configured; folder(name) gives a printable stand-in then.  A test
that needs a folder that is not configured or does not exist prints SKIP with the reason (missing(), folder()).
"""
import os

import sh3config

ROOT = sh3config.ROOT                                                            # this checkout
MAIN = sh3config.main_root()                                                     # the main checkout (worktrees)
TOOLS = os.path.abspath(sh3config.get('tools') or os.path.join(ROOT, 'tools'))
UBI = sh3config.get('build_path') or os.path.join(ROOT, 'src')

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
IMPLIB = os.path.join(BUILD, 'implib')                                          # mkimplib.py's import libraries
PROGRESS = os.path.join(ROOT, 're', 'progress')
VANILLA = sh3config.get('vanilla') or next((d for d in (os.path.join(ROOT, 'vanilla'), os.path.join(MAIN, 'vanilla'))
                                           if os.path.isdir(d)), os.path.join(MAIN, 'vanilla'))   # worktrees have none


def _folder(key, default=None):
    return sh3config.get(key) or default        # (configured: as given, existing or not; the tests check)


GWX_GAME = _folder('gwx', next((d for d in (os.path.join(ROOT, 'GWX'), os.path.join(MAIN, 'GWX')) if os.path.isdir(d)),
                               None))
GWX = GWX_GAME or os.path.join(MAIN, 'GWX')     # (older name: the GWX copies of the images; may not exist)
GAME = _folder('game')
ONEALEX = _folder('onealex')
FFMPEG = _folder('ffmpeg')

# build.json files name the project machine's tooling folder with this prefix (E:/tools/vs2003/...); tool_path() moves
# it below TOOLS.  A token, not a place: no file is looked for there.
_DEFAULT_TOOLS = 'E:' + r'\tools'


def folder(name):
    """The folder toolpaths.<name> (GAME, GWX_GAME, ONEALEX, FFMPEG), or, when it is not configured, a placeholder
    that names the setting and never exists on disk, so a runner's "not found: SKIP" line says what to set."""
    return globals().get(name) or '<%s not configured: sh3paths.ini %s>' % (name, _HINTS.get(name, name.lower()))


_HINTS = {'GAME': 'game / SH3_GAME', 'GWX_GAME': 'gwx / SH3_GWX', 'ONEALEX': 'onealex / SH3_ONEALEX',
          'FFMPEG': 'ffmpeg / SH3_FFMPEG_DIR', 'VANILLA': 'vanilla / SH3_VANILLA', 'VC71': 'tools / SH3_TOOLS',
          'VC7LIB': 'tools / SH3_TOOLS', 'PSDK': 'tools / SH3_TOOLS', 'TOOLS': 'tools / SH3_TOOLS'}


def skip_unless(what, *paths, hint=None):
    """A test that needs these files (the original 1.4b images, as a rule): when one is missing, print the SKIP line
    and exit 0 (run_all.py counts it as passed), else return.  hint: where the files come from (default: the
    original images' settings)."""
    gone = [p for p in paths if not p or not os.path.exists(p)]
    if gone:
        import sys
        print('SKIP %s: needs %s (%s)' % (what, '; '.join(gone), hint or 'the original 1.4b images: sh3paths.ini '
                                          'vanilla / SH3_VANILLA; GWX copies: gwx / SH3_GWX'))
        sys.stdout.flush()
        sys.exit(0)


def missing(*names):
    """'' when every named folder is set and exists, else what is missing, for a SKIP line: names are toolpaths
    attributes ('GAME', 'GWX_GAME', 'ONEALEX', 'VANILLA', 'VC71', ...)."""
    out = []
    for n in names:
        v = globals().get(n)
        if not v or not os.path.exists(v):
            out.append('%s (%s, sh3paths.ini: %s)' % (n, v or 'not configured', _HINTS.get(n, n.lower())))
    return '; '.join(out)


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
