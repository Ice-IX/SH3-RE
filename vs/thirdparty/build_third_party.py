r"""build_third_party.py --out <dir> [--root <third-party root>] [--search <dir>]... [--verify-only]

Sound.act's third-party static libraries for the VS2022 x86 build (stage 3a, WP1): libvorbis 1.0 + vorbisfile
(`sound_vorbis.lib`) and libogg 1.0 (`sound_ogg.lib`), compiled with the VS2022 toolset (found through vswhere) from
the same verified release sources as the VC7.1 build.

Sources: re\tools\third_party.py and its manifest re\tools\data\third_party.json are the one description of the
packages (archive names, URLs, SHA-256 of each archive and of every source file) and of the libraries (sources,
includes, defines, flags).  This script does not repeat them:
  1. `third_party.extract(search=...)` makes the root hold the verified trees: a tree that verifies is left alone; a
     missing one is extracted from its archive in <root>\_downloads or found below a --search folder (by size and
     SHA-256).  It never downloads (no network); a missing archive is reported with its URL, size and SHA-256.
  2. Each manifest library is compiled with VS2022's cl: the manifest's flags and defines (`/nologo /c /O2 /MD /W2`,
     `WIN32 NDEBUG _MBCS _LIB _WIN32`) plus the 3a float model `/arch:IA32 /fp:precise /Qfast_transcendentals`
     (STAGE3A_WORKPLAN decision 5), and archived with VS2022's lib.exe.
LAME 3.96.1 (mpglib tables and DCTs) is not a library: Sound's own mpglib\*.cpp include the derived excerpts below
<root>\lame-3.96.1\derived, which step 1 writes and verifies too (Sound's include path `tp:lame-3.96.1/derived`).

Root: --root, else %SH3_THIRD_PARTY%, else <repo>\third_party (third_party.py's rule).
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
import third_party  # noqa: E402

FLOAT_FLAGS = ['/arch:IA32', '/fp:precise', '/Qfast_transcendentals']


def vs_env():
    """(cl, lib, env) of the VS2022 x86 toolset: vswhere, the default VCToolsVersion, the newest Windows SDK."""
    import winreg
    vswhere = os.path.join(os.environ['ProgramFiles(x86)'], r'Microsoft Visual Studio\Installer\vswhere.exe')
    vs = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                         'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                        capture_output=True, text=True).stdout.strip()
    if not vs:
        raise RuntimeError('VS2022 with the C++ x86/x64 tools not found (vswhere)')
    ver = open(os.path.join(vs, r'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt')).read().strip()
    msvc = os.path.join(vs, r'VC\Tools\MSVC', ver)
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'SOFTWARE\WOW6432Node\Microsoft\Microsoft SDKs\Windows\v10.0') as k:
        wk = winreg.QueryValueEx(k, 'InstallationFolder')[0].rstrip('\\')
    sdk = sorted(v for v in os.listdir(os.path.join(wk, 'Include'))
                 if os.path.exists(os.path.join(wk, 'Include', v, 'um', 'windows.h')))[-1]
    inc = [os.path.join(msvc, 'include')] + [os.path.join(wk, 'Include', sdk, x) for x in ('ucrt', 'um', 'shared')]
    b = os.path.join(msvc, r'bin\Hostx64\x86')
    env = dict(os.environ, INCLUDE=';'.join(inc), PATH=b + ';' + os.path.join(msvc, r'bin\Hostx64\x64') + ';' +
               os.environ.get('PATH', ''))
    return os.path.join(b, 'cl.exe'), os.path.join(b, 'lib.exe'), env, ver, sdk


def build(out, root=None, log=print):
    cl, lib_exe, env, ver, sdk = vs_env()
    log('toolset %s, Windows SDK %s' % (ver, sdk))
    m = third_party.manifest()
    outs = []
    for name, lib in m['libs'].items():
        src = third_party.package_dir(lib['package'], root)
        incs = []
        for i in lib.get('includes', []):
            if i.startswith('@'):
                pkg, _, rel = i[1:].partition('/')
                incs.append(os.path.join(third_party.package_dir(pkg, root), rel))
            else:
                incs.append(os.path.join(src, i))
        objdir = os.path.join(out, 'obj_' + name)
        if os.path.isdir(objdir):
            shutil.rmtree(objdir)
        os.makedirs(objdir)
        objs = []
        for s in lib['sources']:
            obj = os.path.join(objdir, os.path.splitext(os.path.basename(s))[0] + '.obj')
            cmd = [cl] + lib['flags'].split() + FLOAT_FLAGS + ['/D' + d for d in lib.get('defines', [])] + \
                  ['/I' + i for i in incs] + ['/Fo' + obj, os.path.join(src, s.replace('/', os.sep))]
            r = subprocess.run(cmd, cwd=objdir, env=env, capture_output=True, text=True, errors='replace')
            if r.returncode:
                raise RuntimeError('compile failed: %s\n%s' % (s, r.stdout + r.stderr))
            objs.append(obj)
        out_lib = os.path.join(out, name + '.lib')
        r = subprocess.run([lib_exe, '/nologo', '/OUT:' + out_lib] + objs, cwd=objdir, env=env,
                           capture_output=True, text=True, errors='replace')
        if r.returncode:
            raise RuntimeError('lib failed: %s\n%s' % (name, r.stdout + r.stderr))
        log('  %s: %d sources -> %s' % (name, len(objs), out_lib))
        outs.append(out_lib)
    return outs


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', help='output folder of the .lib files')
    ap.add_argument('--root', help='the third-party root (default: third_party.py\'s)')
    ap.add_argument('--search', action='append', default=[],
                    help='a folder to look for missing release archives below (by size and SHA-256)')
    ap.add_argument('--verify-only', action='store_true', help='only make sure the verified trees are there')
    a = ap.parse_args(argv)
    try:
        bad = third_party.extract(a.root, None, [os.path.abspath(s) for s in a.search], allow_download=False)
        if bad:
            for pkg, why in bad:
                print('%s: %s' % (pkg, why))
            print('ERROR: third-party sources do not verify (%s)' % third_party.root_dir(a.root))
            return 1
        print('third-party sources verified: %s' % third_party.root_dir(a.root))
        if a.verify_only:
            return 0
        if not a.out:
            ap.error('--out is required')
        build(os.path.abspath(a.out), a.root)
    except RuntimeError as e:
        print('ERROR: %s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
