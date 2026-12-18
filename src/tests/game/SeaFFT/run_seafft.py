r"""run_seafft.py [--trials N]: x64's SeaFFT SSE kernels (intrinsics, game/SeaFFT.cpp) against x86's asm.

test_seafft.cpp (which includes game/SeaFFT.cpp) is built three times with the pinned VS2022 toolset and the images'
flags: x86 with the asm kernels (the images' code), x86 with /DSH3_SEAFFT_INTRINSICS and x64 (the intrinsics). Each
runs the SSE forward and inverse kernels (1D at n = 64 .. 4, and the 2D transform) over the same random 64 x 64 grids
(default 2000) and writes a hash per transform and trial plus the complete first outputs; the three files must be
equal byte for byte. Each build reports the kernels it was compiled with (the x86 asm build must have the asm).
Run once by run_all (a differential of both architectures). Exit status 0 = equal.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, TESTS)
import vs2022  # noqa: E402


def build(arch, out, defines=()):
    vs2022.set_arch(arch)
    os.makedirs(out, exist_ok=True)
    extra = [vs2022.ftol_obj(out)] if arch == 'x86' else []
    exe = os.path.join(out, 'test_seafft.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/Oy', '/GF', '/Gy', '/GS-', '/MD'] + vs2022.compile_flags() +
                   ['/D' + d for d in defines] +
                   ['/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, 'test_seafft.cpp')] + extra +
                   ['/link', '/MAP:' + os.path.join(out, 'test_seafft.map')], out)
    if r.returncode:
        raise SystemExit('%s build failed\n%s' % (arch, r.stdout + r.stderr))
    return exe


def run(exe, out, trials):
    res = os.path.join(out, 'seafft.bin')
    r = subprocess.run([exe, res, str(trials)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('%s failed (%d): %s' % (exe, r.returncode, r.stdout + r.stderr))
    return open(res, 'rb').read(), r.stdout


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    trials = 2000
    if '--trials' in argv:
        trials = int(argv[argv.index('--trials') + 1])
    base = os.path.join(HERE, 'build')
    outs = {}
    for name, arch, defs in (('x86 asm', 'x86', ()), ('x86 intrinsics', 'x86', ('SH3_SEAFFT_INTRINSICS',)),
                             ('x64 intrinsics', 'x64', ())):
        d = os.path.join(base, name.replace(' ', '_'))
        exe = build(arch, d, defs)
        outs[name], said = run(exe, d, trials)
        if ('kernels: asm' in said) != (name == 'x86 asm'):
            print('seafft: FAILED (%s built the wrong kernels: %s)' % (name, said.strip()))
            return 1
        print('%-15s %d bytes' % (name, len(outs[name])))
    ref = outs['x86 asm']
    fails = 0
    for name, data in outs.items():
        if data != ref:
            k = next((i for i in range(min(len(data), len(ref))) if data[i] != ref[i]), min(len(data), len(ref)))
            print('DIFF %s vs x86 asm at byte %d (of %d / %d)' % (name, k, len(data), len(ref)))
            fails += 1
    print('seafft: %s (%d trials, 12 transforms each)' % ('passed' if not fails else 'FAILED', trials))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
