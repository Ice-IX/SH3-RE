r"""Kernel's scene loader over the real game files, on x64 (stage 3c, docs/modernization/STAGE3C_WORKPLAN.md section 12).

Usage: python run_scene_load.py [--out DIR] [--dll KERNEL_DLL] [--vs2022 [--x64]] [--limit N] [--roots DIR;DIR...]

Compiles test_scene_load.cpp against our Kernel.dll (build_vs.cmd, or --dll) and runs it next to it over every scene
file (.dat .sim .dsd .zon .anm with the scene-file magic) below the game data folders: the Steam install
(SH3_GAME, default E:\SteamLibrary\steamapps\common\Silent Hunter 3) and GWX (SH3_GWX, default E:\SH3\GWX), each
one's data folder.  The files are only read (opened by the loader in place; nothing is copied or written there).  A
folder that is missing is skipped; with none, the run SKIPs (exit 0).

The program fakes the D3D9 device with stubs that ignore their arguments, which is only right with x64's single
calling convention: the x86 runs (VC7.1, VS2022) SKIP.  Meant for run_all.py --x64 --guard-heap (the guarded heap:
an overrun or a garbage pointer in the loader faults where it happens); without the guard it is a plain load test.
Exit status 0 = every file processed.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests  # noqa: E402  (K7's runner: compiler environment, TOOLS)

MAGIC = b'\xa4\x0d\x6d\x71'     # cEngAnswer::CheckVersion: 0x716d0da4
EXTS = ('.dat', '.sim', '.dsd', '.zon', '.anm')


def default_roots():
    game = os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3')
    gwx = os.environ.get('SH3_GWX', r'E:\SH3\GWX')
    return [os.path.join(game, 'data'), os.path.join(gwx, 'data')]


def scene_files(roots):
    out = []
    for root in roots:
        if not os.path.isdir(root):
            print('(no folder %s: skipped)' % root)
            continue
        for d, _dirs, files in os.walk(root):
            for f in sorted(files):
                if not f.lower().endswith(EXTS):
                    continue
                p = os.path.join(d, f)
                try:
                    with open(p, 'rb') as fh:
                        if fh.read(4) == MAGIC:
                            out.append(p)
                except OSError:
                    pass
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build_scene'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS (build_vs.cmd output); default: build one')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--x64', action='store_true', help='Kernel.dll and the program built for x64 (the real run)')
    ap.add_argument('--limit', type=int, default=0, help='only the first N scene files')
    ap.add_argument('--roots', help='semicolon-separated data folders (default: the Steam install and GWX)')
    ap.add_argument('--plugins', help='a folder of x64 *.act plugins (a build_vs output) to load first')
    ap.add_argument('--build-plugins', action='store_true',
                    help='build every x64 image into OUT (with the guarded heap when SH3_GUARD_HEAP=1) and load its '
                         'plugins and its Kernel.dll (instead of --dll / --plugins)')
    a = ap.parse_args(argv)
    if not a.x64:
        print('scene load: SKIP (x64 only: the fake device relies on the x64 calling convention)')
        return 0
    roots = a.roots.split(';') if a.roots else default_roots()
    files = scene_files(roots)
    if a.limit:
        files = files[:a.limit]
    if not files:
        print('scene load: SKIP (no game data folder: %s)' % '; '.join(roots))
        return 0
    run_tests.use_vs2022(True, 'x64')
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    if a.build_plugins:     # every x64 image (guarded heap: OUT\images_guard); its Kernel.dll and its plugins
        img = run_tests.vs2022.build_images(None, os.path.join(out, 'images'))
        dll, a.plugins = os.path.join(img, 'Kernel.dll'), img
    else:
        dll = os.path.abspath(a.dll) if a.dll else run_tests.build_dll_vs2022(out)
    ddir = os.path.dirname(dll)
    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    exe = os.path.join(ddir, 'test_scene_load.exe')
    run_tests.compile_exe(os.path.join(HERE, 'test_scene_load.cpp'), exe, objdir, [run_tests.kernel_lib(dll)])
    # the program's working folder: its own, empty (no tex\ folder: no texture files are found)
    work = os.path.join(out, 'work')
    if os.path.isdir(work):
        shutil.rmtree(work)
    os.makedirs(work)
    lst = os.path.join(out, 'scene_files.txt')
    with open(lst, 'w', newline='\n') as f:
        f.write('\n'.join(files) + '\n')
    print('scene load: %d scene files below %s' % (len(files), '; '.join(roots)))
    sys.stdout.flush()
    r = subprocess.run([exe, lst] + ([os.path.abspath(a.plugins)] if a.plugins else []), capture_output=True, text=True, errors='replace', cwd=work,
                       env=dict(os.environ, PATH=ddir + os.pathsep + os.environ.get('PATH', '')), timeout=3 * 3600)
    logf = os.path.join(out, 'scene_load.log')
    with open(logf, 'w', newline='\n') as f:
        f.write(r.stdout + r.stderr)
    lines = r.stdout.splitlines()
    tail = [l for l in lines if l.startswith(('scene load:', 'cleared:', 'FAIL', 'plugins:', 'plugin ', 'finders:'))]
    if a.plugins and not r.returncode and not any(l.startswith('plugins:') and l.endswith(', 0 not') for l in lines):
        print('scene load: FAIL (a plugin did not load)')
        print('\n'.join(tail))
        print('log: %s' % logf)
        return 1
    if r.returncode:
        last = [l for l in lines if l.startswith('load ')][-1:]
        print('scene load: FAIL (exit status 0x%08x)%s' % (r.returncode & 0xffffffff,
                                                          (' while ' + last[0]) if last else ''))
        print('\n'.join(tail + (r.stderr.strip().splitlines()[-6:] if r.stderr.strip() else [])))
        print('log: %s' % logf)
        return 1
    print('\n'.join(tail))
    print('log: %s' % logf)
    return 0


if __name__ == '__main__':
    sys.exit(main())
