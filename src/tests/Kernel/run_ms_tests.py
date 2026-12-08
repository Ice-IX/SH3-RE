r"""Tests of the multisample antialiasing of OUR rebuilt Kernel.dll (Kernel/MultiSample.cpp,
docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11).

Usage: python run_ms_tests.py [--out DIR] [--dll KERNEL_DLL | --query-only] [--vs2022]

First test_ms_query.cpp: where occlusion queries draw (MultiSample.cpp compiled against a fake device).  Then it
builds Kernel.dll from source with re/tools/build_kernel.py into OUT\dll (or takes --dll, a DLL of OURS),
copies the toolchain's msvcr71.dll next to it, compiles test_ms_select.cpp (the pure decisions of
Kernel/MultiSampleCalc.h, and the SetMultiSampling / GetMultiSampling exports resolved with GetProcAddress
without a device) and runs it there.  No window and no Direct3D device are created; the original DLL is not
used.  Exit status 0 = passed.
--vs2022 (stage 3a): Kernel.dll from build_vs.cmd (or --dll, a build_vs.cmd Kernel.dll) and the test program
compiled and linked with the pinned VS2022 toolset (run_tests.py --vs2022, ../vs2022.py).
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests  # noqa: E402  (K7's runner: compiler environment, msvcr71 location, TOOLS)


def query_test(out):
    """test_ms_query.cpp: MultiSample.cpp against a fake device (no Kernel.dll needed)."""
    sys.path.insert(0, run_tests.TOOLS)
    import build_dll
    inc = os.path.join(os.path.dirname(os.path.normpath(build_dll.DXSDK_LIB)), 'Include')     # .../Lib -> .../Include
    objdir = os.path.join(out, 'objq')
    os.makedirs(objdir, exist_ok=True)
    exe = os.path.join(out, 'test_ms_query.exe')
    flags = run_tests.FLAGS
    # VC7.1: d3d9.h from the DirectX 9.0 SDK.  VS2022: the Windows SDK's d3d9.h (MultiSample.cpp needs no D3DX);
    # the old SDK's basetsd.h ahead of the Windows SDK breaks winnt.h (POINTER_64)
    run_tests.FLAGS = list(flags) + ([] if run_tests.VS2022 else ['/I', inc])
    try:
        run_tests.compile_exe(os.path.join(HERE, 'test_ms_query.cpp'), exe, objdir, [])
    finally:
        run_tests.FLAGS = flags
    shutil.copyfile(run_tests.MSVCR71, os.path.join(out, 'msvcr71.dll'))
    r = subprocess.run([exe], capture_output=True, text=True, cwd=out)
    print(r.stdout.strip() or r.stderr.strip() or 'test_ms_query.exe: exit %d' % r.returncode)
    return r.returncode == 0 and 'checks, 0 failed' in r.stdout


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build_ms'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS; default: build one')
    ap.add_argument('--vs2022', action='store_true', help='Kernel.dll and the test program built with VS2022 (3a)')
    ap.add_argument('--query-only', action='store_true', help='only test_ms_query.cpp (needs no Kernel.dll)')
    a = ap.parse_args(argv)
    run_tests.use_vs2022(a.vs2022)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    if not query_test(out):
        return 1
    if a.query_only:
        return 0
    if a.dll:
        dll = os.path.abspath(a.dll)
    elif a.vs2022:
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
    exe = os.path.join(out, 'test_ms_select.exe')
    run_tests.compile_exe(os.path.join(HERE, 'test_ms_select.cpp'), exe, objdir, [])
    r = subprocess.run([exe, dll], capture_output=True, text=True, cwd=ddir)
    print(r.stdout.strip() or r.stderr.strip())
    return 0 if r.returncode == 0 and 'checks, 0 failed' in r.stdout else 1


if __name__ == '__main__':
    sys.exit(main())
