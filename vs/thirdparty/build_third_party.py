r"""build_third_party.py --out <dir> [--root <third-party root>] [--search <dir>]... [--download] [--verify-only]
                             [--if-stale]

Sound.act's third-party static libraries for the VS2022 x86 build (stage 3a, WP1; updated 2026-12-17): libvorbis
1.3.7 + vorbisfile (`sound_vorbis.lib`) and libogg 1.3.6 (`sound_ogg.lib`), compiled with the pinned VS2022 toolset
(vs\vs_toolset.py: vswhere + the pin of vs\Directory.Build.props) from the same verified release sources as the VC7.1
build.  The manifest's test-only libraries (libvorbis / libogg 1.0, the reference of src\tests\Sound\run_ogg_compare.py)
are not built here.

Sources: re\tools\third_party.py and its manifest re\tools\data\third_party.json are the one description of the
packages (archive names, URLs, SHA-256 of each archive and of every source file) and of the libraries (sources,
includes, defines, flags).  This script does not repeat them:
  1. `third_party.extract(search=...)` makes the root hold the verified trees: a tree that verifies is left alone; a
     missing one is extracted from its archive in <root>\_downloads or found below a --search folder (by size and
     SHA-256).  With --download (build_vs.ps1 passes it unless -NoDownload) an archive still missing is fetched from
     the manifest's URL into <root>\_downloads and used only when its size and SHA-256 match; without it, or when
     the download fails, the archive is reported with its URL, size and SHA-256.
  2. Each manifest library is compiled with VS2022's cl: the manifest's flags and defines (`/nologo /c /O2 /MD /W2`,
     `WIN32 NDEBUG _MBCS _LIB _WIN32`) plus the images' float model `/arch:SSE2 /fp:precise` (STAGE3_PLAN 3b, the
     SSE2 float policy; no /Qfast_transcendentals), and archived with VS2022's lib.exe.  libvorbis's sources get
     vorbis\vorbis_ftoi_sse2.h forced in (FORCED_INCLUDES): its lib/os.h would convert samples with x87 inline asm
     on 32-bit MSVC; the header makes it take its own SSE2 conversion (the x64 one) without changing the sources.
     They also get vs\shared\sh3_math.h, as every TU of the images: sin / cos / exp / log / pow / atan go to our
     math library (sh3libm), so vs\\check_math.py needs no libvorbis exception.
  3. A stamp `<out>\third_party.stamp` records what the libraries were built from (the manifest's library and
     package entries, the flags, the forced headers' bytes); --if-stale (build_vs.ps1's setup) does nothing when
     the stamp matches, the libraries exist and the packages verify, so an update of the manifest rebuilds them.
dr_mp3 (Sound.act's MP3 decoder, one header) is not a library: Sound's DrMp3.cpp includes it from
<root>\dr_mp3-0.7.4\dr_mp3, which step 1 copies and verifies too.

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
sys.path.insert(0, os.path.dirname(HERE))
import vs_toolset  # noqa: E402

FLOAT_FLAGS = ['/arch:SSE2', '/fp:precise']
# --arch x64 (stage 3c, the X1 audit / X2): the pinned toolset's x64 compiler; SSE2 is x64's own float model, so only
# /fp:precise (vorbis_ftoi_sse2.h is a no-op there).  The x86 libraries, flags and stamp are unchanged.
ARCHS = ('x86', 'x64')


def float_flags(arch='x86'):
    return FLOAT_FLAGS if arch == 'x86' else ['/fp:precise']
# forced includes per library (ours): libvorbis's transcendental calls (window, floor and lookup tables) go to our
# math library as the images' do (sh3_math.h; Sound.act links sh3libm.lib); vorbis_ftoi_sse2.h: x86 only, nothing on x64
FORCED_INCLUDES = {'sound_vorbis': [os.path.join(REPO, 'vs', 'shared', 'sh3_math.h'),
                                    os.path.join(HERE, 'vorbis', 'vorbis_ftoi_sse2.h')]}
STAMP = 'third_party.stamp'


def build_libs(m=None):
    """{name: lib} of the manifest libraries this script builds (not the test-only ones)."""
    m = m or third_party.manifest()
    return {n: lib for n, lib in m['libs'].items() if not lib.get('test_only')}


def stamp_text(arch='x86'):
    """What the libraries depend on, as one SHA-256: the library and package entries, the flags, the forced headers."""
    import hashlib
    import json
    m = third_party.manifest()
    libs = build_libs(m)
    pkgs = sorted({lib['package'] for lib in libs.values()} |
                  {i[1:].split('/', 1)[0] for lib in libs.values() for i in lib.get('includes', []) if i.startswith('@')})
    key = [libs, {p: m['packages'][p] for p in pkgs}, float_flags(arch)] + ([] if arch == 'x86' else [arch])
    h = hashlib.sha256(json.dumps(key, sort_keys=True).encode())
    for name in sorted(FORCED_INCLUDES):
        for f in FORCED_INCLUDES[name]:
            h.update(open(f, 'rb').read())
    return h.hexdigest()


def needed_packages():
    """The packages Sound.act's VS2022 build reads: the libraries' and dr_mp3."""
    libs = build_libs()
    return sorted({lib['package'] for lib in libs.values()} | {'dr_mp3-0.7.4'} |
                  {i[1:].split('/', 1)[0] for lib in libs.values() for i in lib.get('includes', []) if i.startswith('@')})


def up_to_date(out, root=None, arch='x86'):
    """True when <out> holds every library, built from what the manifest names now, and the packages verify."""
    try:
        if open(os.path.join(out, STAMP)).read().strip() != stamp_text(arch):
            return False
    except OSError:
        return False
    if not all(os.path.isfile(os.path.join(out, n + '.lib')) for n in build_libs()):
        return False
    return not third_party.verify(needed_packages(), root)


def vs_env(arch='x86'):
    """(cl, lib, env, toolset version, SDK version) of the pinned VS2022 x86 toolset and Windows SDK
    (vs\\vs_toolset.py: the pin of vs\\Directory.Build.props, found as build_vs.ps1 finds it; never the Visual
    Studio default toolset, so a machine with a newer default builds these libraries with the same compiler)."""
    t = vs_toolset.toolset(arch)
    return t['cl'], t['lib'], t['env'], t['version'], t['sdk']


def build(out, root=None, log=print, arch='x86'):
    cl, lib_exe, env, ver, sdk = vs_env(arch)
    log('toolset %s%s, Windows SDK %s' % (ver, '' if arch == 'x86' else ' (%s)' % arch, sdk))
    outs = []
    for name, lib in build_libs().items():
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
            cmd = [cl] + lib['flags'].split() + float_flags(arch) + ['/D' + d for d in lib.get('defines', [])] + \
                  ['/I' + i for i in incs] + ['/FI' + f for f in FORCED_INCLUDES.get(name, [])] + \
                  ['/Fo' + obj, os.path.join(src, s.replace('/', os.sep))]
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
    with open(os.path.join(out, STAMP), 'w', newline='\n') as f:
        f.write(stamp_text(arch) + '\n')
    return outs


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', help='output folder of the .lib files')
    ap.add_argument('--root', help='the third-party root (default: third_party.py\'s)')
    ap.add_argument('--search', action='append', default=[],
                    help='a folder to look for missing release archives below (by size and SHA-256)')
    ap.add_argument('--download', action='store_true',
                    help='fetch a missing archive from the manifest URL (checked by size and SHA-256 before use)')
    ap.add_argument('--verify-only', action='store_true', help='only make sure the verified trees are there')
    ap.add_argument('--arch', default='x86', choices=ARCHS,
                    help='x86 (default; the build) or x64 (stage 3c: the same pinned toolset\'s x64 compiler)')
    ap.add_argument('--if-stale', action='store_true',
                    help='do nothing when --out holds the libraries built from the current manifest')
    a = ap.parse_args(argv)
    if a.if_stale and a.out and up_to_date(os.path.abspath(a.out), a.root, a.arch):
        print('third-party libraries up to date: %s' % os.path.abspath(a.out))
        return 0
    try:
        bad = third_party.extract(a.root, None, [os.path.abspath(s) for s in a.search], allow_download=a.download,
                                  packages=needed_packages())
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
        build(os.path.abspath(a.out), a.root, arch=a.arch)
    except RuntimeError as e:
        print('ERROR: %s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
