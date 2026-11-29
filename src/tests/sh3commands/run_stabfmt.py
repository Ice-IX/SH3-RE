r"""run_stabfmt.py: test_stabfmt.cpp (StabFmt.h's printf model against the real CRT) built twice: by VC7.1 against
msvcr71.dll (msvcrt.lib of VS.NET 2003; the DLL copied from the game folder) and by the pinned VS2022 toolset against
the UCRT (stage 3a WP6).  Both must pass."""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import toolpaths  # noqa: E402

SRC = os.path.join(HERE, 'test_stabfmt.cpp')
OUT = os.path.join(HERE, 'build', 'stabfmt')
MSVCRT_DIR = os.path.join(toolpaths.TOOLS, 'netsdk11', 'Program Files', 'Microsoft Visual Studio .NET 2003', 'Vc7',
                          'lib')
GAME = os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3')


def main():
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    e71, e22 = os.path.join(OUT, 'stabfmt_vc71.exe'), os.path.join(OUT, 'stabfmt_vs2022.exe')
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join([MSVCRT_DIR] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = subprocess.run([os.path.join(VC, 'bin', 'cl.exe'), '/nologo', '/O2', '/MD', '/W3', '/EHsc', '/DSTAB_ENABLED',
                        '/Fo' + OUT + '\\', '/Fe' + e71, SRC], env=env, capture_output=True, text=True, cwd=OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    shutil.copyfile(os.path.join(GAME, 'msvcr71.dll'), os.path.join(OUT, 'msvcr71.dll'))
    import vs2022
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD', '/EHsc', '/DSTAB_ENABLED'] + vs2022.compile_flags() +
                   ['/Fo' + os.path.join(OUT, 'vs.obj'), '/Fe' + e22, SRC], OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    failed = 0
    for exe in (e71, e22):
        r = subprocess.run([exe], capture_output=True, text=True, cwd=OUT)
        print(r.stdout.strip())
        failed += r.returncode != 0
    shutil.rmtree(OUT, ignore_errors=True)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
