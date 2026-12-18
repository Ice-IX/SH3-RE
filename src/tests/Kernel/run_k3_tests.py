r"""Hand tests of the K3 fixes in OUR rebuilt Kernel.dll (docs/dll-rebuild/K3.md).

Usage: python run_k3_tests.py [--out DIR] [--dll KERNEL_DLL] [--vs2022]

Builds Kernel.dll from source with re/tools/build_kernel.py into OUT\dll (or takes --dll, a DLL of OURS
with its Kernel.lib next to it), copies the toolchain's msvcr71.dll next to it, compiles
test_k3_geometry.cpp against Kernel.h's client view and our Kernel.lib, and runs it there
(sGeometry::ComputeNormals argument roles, sBiCubicEvaluator::ComputeMeshNormals on planes,
sBiCubicEvaluator::EvalY's float32 rounding).  The original DLL is not used.  Exit status 0 = passed.
--vs2022 (stage 3a): Kernel.dll from build_vs.cmd (or --dll, a build_vs.cmd Kernel.dll) and the test program
compiled and linked with the pinned VS2022 toolset (run_tests.py --vs2022, ../vs2022.py).  --x64 (stage 3c X3): the
same with Kernel.dll and the program built for x64 (run_all.py --x64).
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests  # noqa: E402  (K7's runner: compiler environment, msvcr71 location, TOOLS)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build_k3'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS (Kernel.lib next to it); default: build one')
    ap.add_argument('--vs2022', action='store_true', help='Kernel.dll and the test program built with VS2022 (3a)')
    ap.add_argument('--x64', action='store_true', help='Kernel.dll and the test program built for x64 (VS2022)')
    a = ap.parse_args(argv)
    run_tests.use_vs2022(a.vs2022, 'x64' if a.x64 else 'x86')
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    if a.dll:
        dll = os.path.abspath(a.dll)
    elif a.vs2022 or a.x64:
        dll = run_tests.build_dll_vs2022(out)
    else:
        bdir = os.path.join(out, 'dll')
        env = dict(os.environ)
        env.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
        r = subprocess.run([sys.executable, os.path.join(run_tests.TOOLS, 'build_kernel.py'), bdir, '--jobs', '2'],
                           capture_output=True, text=True, env=env)
        if r.returncode:
            raise SystemExit('build_kernel.py failed (rc %d)\n%s' % (r.returncode, (r.stdout + r.stderr)[-2000:]))
        dll = os.path.join(bdir, 'Kernel.dll')
    ddir = os.path.dirname(dll)
    shutil.copyfile(run_tests.MSVCR71, os.path.join(ddir, 'msvcr71.dll'))
    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    exe = os.path.join(ddir, 'test_k3_geometry.exe')
    run_tests.compile_exe(os.path.join(HERE, 'test_k3_geometry.cpp'), exe, objdir, [run_tests.kernel_lib(dll)])
    r = subprocess.run([exe], capture_output=True, text=True, cwd=ddir)
    print(r.stdout.strip() or r.stderr.strip())
    return 0 if r.returncode == 0 and 'checks, 0 failed' in r.stdout else 1


if __name__ == '__main__':
    sys.exit(main())
