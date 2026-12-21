r"""setup_paths.py: writes and checks this machine's sh3paths.ini (the folders the build and test scripts use; the
rules are in re\tools\sh3config.py, the guide in docs/BUILDING.md "Your machine").

  python -I re\tools\setup_paths.py --check
      prints every setting, where it comes from (environment, sh3paths.ini, default), whether it exists, and what
      runs without it; changes nothing.
  python -I re\tools\setup_paths.py [--tools DIR] [--game DIR] [--gwx DIR] [--onealex DIR] [--vanilla DIR]
                                    [--ffmpeg DIR] [--build-path DIR] [--third-party DIR] [--pinned | --unpinned]
      writes sh3paths.ini at the repository root (git ignores it): the values given, the file's current values for
      the others, and for a stock game folder not given and not set, the Steam installation if Steam has one.
      An empty value (--game "") removes a setting.  Then --check.

Nothing is needed for the VS2022 build and most VS2022 tests but Visual Studio 2022 itself; every other folder only
enables more tests (they print SKIP without it).
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3config  # noqa: E402

# key -> (what it enables when missing, a file that shows the folder is the right one)
WHAT = {
    'tools': ('the VC7.1 build (build.cmd) and the VC7.1 test column; VS2022 needs only dxsdk_jun10\\ and '
              'third_party\\ below it (build_vs.cmd sets them up)', None),
    'build_path': ('only the byte-matching relink tools (re\\tests): the path the original build compiled from', None),
    'third_party': ('nothing: the default is <tools>\\third_party (builds) / <repo>\\third_party (re\\tools)', None),
    'vanilla': ('the tests that read the original 1.4b images (vanilla\\steam\\*.dll, sh3.exe.vanilla)', 'steam'),
    'game': ('the tests that read a stock installation\'s data (crt_parse, the scene load, the layout, the sounds, '
             'Bink)', os.path.join('data', 'Menu')),
    'gwx': ('the tests that read GWX\'s data and images', os.path.join('data', 'Menu')),
    'onealex': ('the tests that read OneAlex Extended\'s data', os.path.join('data', 'Menu')),
    'ffmpeg': ('the FFmpeg part of the x64 Bink test (movietex FFmpeg)', None),
}


def steam_game():
    """The Steam installation of Silent Hunter 3, or None."""
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Valve\Steam') as k:
            steam = winreg.QueryValueEx(k, 'SteamPath')[0]
    except OSError:
        return None
    libs = [steam]
    vdf = os.path.join(steam, 'steamapps', 'libraryfolders.vdf')
    if os.path.exists(vdf):
        libs += [m.replace('\\\\', '\\') for m in re.findall(r'"path"\s+"([^"]+)"', open(vdf, encoding='utf-8',
                                                                                          errors='replace').read())]
    for lib in libs:
        d = os.path.normpath(os.path.join(lib, 'steamapps', 'common', 'Silent Hunter 3'))
        if os.path.exists(os.path.join(d, 'sh3.exe')):
            return d
    return None


def source(key):
    section, env = sh3config.KEYS[key]
    if os.environ.get(env):
        return 'environment %s' % env
    if sh3config.get(key):
        return 'sh3paths.ini'
    return 'default'


def check():
    sys.path.insert(0, os.path.join(HERE, '..', '..', 'vs'))
    import toolpaths
    f = sh3config.paths_file()
    print('settings file: %s%s' % (f, '' if os.path.exists(f) else ' (absent: defaults only)'))
    values = {'tools': toolpaths.TOOLS, 'build_path': toolpaths.UBI, 'third_party': sh3config.get('third_party'),
              'vanilla': toolpaths.VANILLA, 'game': toolpaths.GAME, 'gwx': toolpaths.GWX_GAME,
              'onealex': toolpaths.ONEALEX, 'ffmpeg': toolpaths.FFMPEG}
    for key, v in values.items():
        what, probe = WHAT[key]
        if not v and key == 'third_party':
            print('  %-12s default (<tools>\\third_party for the builds, <repo>\\third_party for re\\tools)' % key)
            continue
        if not v:
            print('  %-12s not set                 -> SKIP: %s' % (key, what))
            continue
        ok = os.path.isdir(v) and (probe is None or os.path.exists(os.path.join(v, probe)))
        print('  %-12s %s  (%s)%s' % (key, v, source(key), '' if ok else '\n  %12s MISSING or not the right folder -> '
                                                                       'SKIP: %s' % ('', what)))
    vc71 = os.path.join(toolpaths.VC71, 'bin', 'cl.exe')
    print('  VC7.1        %s' % ('present' if os.path.exists(vc71) else 'absent (%s): the VC7.1 column of run_all '
                                                                          'SKIPs' % vc71))
    import vs_toolset
    try:
        t = vs_toolset.toolset('x86')
        print('  VS2022       MSVC %s, Windows SDK %s, %s' % (t['version'], t['sdk'],
                                                             'pinned' if t['pinned'] else 'NOT pinned (pinned = 0)'))
    except RuntimeError as e:
        print('  VS2022       NOT USABLE: %s' % e)
        if sh3config.pinned():
            print('               (without the pinned components: --unpinned uses the newest installed toolset)')
        return 1
    return 0


def write(a):
    import configparser
    path = os.environ.get('SH3_PATHS_FILE') or os.path.join(sh3config.ROOT, 'sh3paths.ini')
    ini = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=(';', '#'))
    if os.path.exists(path):
        ini.read(path, encoding='utf-8-sig')
    for sec in ('paths', 'toolset'):
        if not ini.has_section(sec):
            ini.add_section(sec)
    given = {'tools': a.tools, 'build_path': a.build_path, 'third_party': a.third_party, 'vanilla': a.vanilla,
             'game': a.game, 'gwx': a.gwx, 'onealex': a.onealex, 'ffmpeg': a.ffmpeg}
    if given['game'] is None and not ini.get('paths', 'game', fallback='') and not os.environ.get('SH3_GAME'):
        given['game'] = steam_game()
        if given['game']:
            print('found the Steam installation: %s' % given['game'])
    for key, v in given.items():
        if v is None:
            continue
        if v == '':
            ini.remove_option('paths', key)
        else:
            ini.set('paths', key, os.path.abspath(v))
    if a.pinned or a.unpinned:
        ini.set('toolset', 'pinned', '1' if a.pinned else '0')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('; sh3paths.ini -- this machine\'s folders for the build and test scripts (re\\tools\\sh3config.py).\n'
                '; Not in git.  Environment variables (SH3_TOOLS, SH3_GAME, ...) override each value.\n'
                '; Check it with: python -I re\\tools\\setup_paths.py --check\n')
        ini.write(f)
    print('wrote %s' % path)
    # the module caches the file: run the check in a fresh process
    return subprocess.run([sys.executable, '-I', os.path.abspath(__file__), '--check']).returncode


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--check', action='store_true')
    for k in ('tools', 'game', 'gwx', 'onealex', 'vanilla', 'ffmpeg', 'build-path', 'third-party'):
        ap.add_argument('--' + k)
    g = ap.add_mutually_exclusive_group()
    g.add_argument('--pinned', action='store_true')
    g.add_argument('--unpinned', action='store_true')
    a = ap.parse_args()
    return check() if a.check else write(a)


if __name__ == '__main__':
    sys.exit(main())
