r"""sh3config.py -- the machine's own settings: where the tools, the game folders and the build path are.

One place for every script of the repository (re\tools\toolpaths.py, src\tests\thistree.py, vs\vs_toolset.py and
the build scripts read the same file).  No side effects on import, nothing but the standard library: any script
may import it first.

Where a value comes from, first match wins:
  1. the environment variable (SH3_TOOLS, ...; see KEYS);
  2. the file sh3paths.ini: SH3_PATHS_FILE, else <this checkout>\sh3paths.ini, else (a git worktree) the main
     checkout's sh3paths.ini.  Git ignores it; `python -I re\tools\setup_paths.py` writes and checks it;
  3. None: the caller's default (toolpaths.py: derived from the checkout, never a fixed drive).

  [paths]
  tools       = <the tooling folder: vc71\, psdk2003\, netsdk11\, vs2003\, dxsdk_*, third_party\ (build.ps1 lays it
                 out); default <checkout>\tools, as build.cmd / build_vs.cmd>
  build_path  = <the path the original VC7.1 build compiled from (E:\ubi_projects on the project machine): only
                 the byte-matching tools need it; default: the checkout's own src folder>
  third_party = <the extracted third-party sources; default <tools>\third_party for the builds>
  vanilla     = <the original 1.4b images (vanilla\steam\...); default <main checkout>\vanilla>
  game        = <a stock SH3 1.4b installation (read only)>
  gwx         = <a GWX installation (read only); default <main checkout>\GWX when it exists>
  onealex     = <a OneAlex Extended installation (read only)>
  ffmpeg      = <FFmpeg 9.x DLLs for the x64 Bink test>
  [toolset]
  pinned      = 1    <0: the VS2022 harness and build_vs.cmd use the newest installed VS2022 toolset and Windows
                      SDK instead of the pinned ones (vs\Directory.Build.props), with a warning: for contributors
                      without the pinned components; results may differ from the reference builds>
"""
import configparser
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.environ.get('SH3_ROOT') or os.path.join(HERE, '..', '..'))      # this checkout

# key -> (section, environment variable)
KEYS = {
    'tools': ('paths', 'SH3_TOOLS'),
    'build_path': ('paths', 'SH3_UBI'),
    'third_party': ('paths', 'SH3_THIRD_PARTY'),
    'vanilla': ('paths', 'SH3_VANILLA'),
    'game': ('paths', 'SH3_GAME'),
    'gwx': ('paths', 'SH3_GWX'),
    'onealex': ('paths', 'SH3_ONEALEX'),
    'ffmpeg': ('paths', 'SH3_FFMPEG_DIR'),
    'pinned': ('toolset', 'SH3_PINNED_TOOLSET'),
}

_main = None
_file = None
_parser = None


def main_root():
    """The main checkout (a worktree's shared repository's working tree); this checkout when it is the main one or
    git is not available."""
    global _main
    if _main is None:
        _main = ROOT
        try:
            r = subprocess.run(['git', '-C', ROOT, 'rev-parse', '--path-format=absolute', '--git-common-dir'],
                               capture_output=True, text=True, timeout=30)
            common = r.stdout.strip()
            if r.returncode == 0 and common and os.path.basename(common.rstrip('\\/')).lower() == '.git':
                _main = os.path.abspath(os.path.dirname(common.rstrip('\\/')))
        except (OSError, subprocess.SubprocessError):
            pass
    return _main


def paths_file():
    """The settings file in use (it may not exist): SH3_PATHS_FILE, this checkout's, else the main checkout's."""
    global _file
    if _file is None:
        _file = os.environ.get('SH3_PATHS_FILE')
        if not _file:
            _file = os.path.join(ROOT, 'sh3paths.ini')
            if not os.path.exists(_file):
                other = os.path.join(main_root(), 'sh3paths.ini')
                if os.path.exists(other):
                    _file = other
    return _file


def _ini():
    global _parser
    if _parser is None:
        _parser = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=(';', '#'))
        if os.path.exists(paths_file()):
            _parser.read(paths_file(), encoding='utf-8-sig')
    return _parser


def get(key):
    """The value of key (KEYS): the environment, else sh3paths.ini, else None.  Empty counts as not set."""
    section, env = KEYS[key]
    v = os.environ.get(env)
    if not v:
        v = _ini().get(section, key, fallback=None)
    v = (v or '').strip().strip('"')
    return v or None


def pinned():
    """False when the pin is switched off (pinned = 0, SH3_PINNED_TOOLSET=0)."""
    return (get('pinned') or '1') not in ('0', 'false', 'no', 'off')


if __name__ == '__main__':
    print('settings file: %s%s' % (paths_file(), '' if os.path.exists(paths_file()) else ' (absent)'))
    for k in KEYS:
        print('  %-12s %s' % (k, get(k)))
