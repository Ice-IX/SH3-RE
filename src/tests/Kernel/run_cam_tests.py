r"""sCamera projection math of OUR rebuilt Kernel.dll: differential cases against the original 1.4b and invariants.

Usage: python run_cam_tests.py [--out DIR] [--dll KERNEL_DLL] [--cases N] [--seed S] [--diff-only | --inv-only]
                               [--vs2022]

Two parts (run_all.py runs them as "Kernel CAM" and "Kernel CAM inv"):

 * differential (--diff-only): run_tests.py's (K7) method on the camera members SetParameters, SetZRange,
   ProjectToViewport, ViewportTo3D and Projection.  None of them calls anything in 1.4b (checked by the harness: a
   function whose original calls out is reported and not compared).  For each, N input sets with REALISTIC
   magnitudes (the r: / l: float specs and the camera / point / pixel buffers of run_tests.BUFFERS: near plane
   0.01-2, far plane 1-20000, viewport fractions in [0, 1], common screen sizes) plus fixed cases (the game's
   znear 0.03 / zfar 2200, which the periscope's optics restore, and 0.0225 / 15, F2's); the ORIGINAL function is
   emulated on a copy of the original Kernel.dll (re/tools/emucheck.py, x87 at 53-bit precision as the CRT's
   default), ours runs natively in test_kernel_calls.exe on the same bytes, and the whole camera object and every
   argument buffer are compared (run_tests.FTOL; --vs2022 also VS_RTOL / VS_ATOL).  The screen size SetParameters
   reads (PresentParams, not exported) is its static initial value 4 x 4 in all three runs (the emulated images
   and our DLL natively); the other members read a camera state generated in a realistic projection state.
 * invariants (--inv-only): test_cam_invariants.cpp on our DLL only (no emulator): after SetParameters for a grid
   of (znear, zfar) over the game's range, DrawBitmap's 2D quad depth (z = zNear * 1.0015) must clip inside
   (0 < clip z, clip z / z < 1), the far plane must map to depth <= 1, projZ / projZOffset must equal the double
   reference within a few float ulps, SetZRange must keep the same properties for its depth range, and
   ViewportTo3D / ProjectToViewport must round-trip; the program also checks that the pre-fix float formula of
   SetParameters (commit 66a611bd) violates the invariants, so they would have caught that bug.

 * replay (in the differential, TEST_PLAN.md T2): the camera inputs the instrumented build recorded in play
   (re/tools/arglog.py: SetParameters' arguments, the projection fields of the camera, the points) are added as cases
   (NAME#rK), compared the same way; --arglog FILE_OR_DIR replays another recording.  The screen size SetParameters
   reads stays the harness's 4 x 4 (the recorded fractions and planes are the game's).  No recording: SKIP.

Exit status 0 = everything passed.  No D3D device, window or file outside OUT is created.
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_tests  # noqa: E402  (K7's runner: builds, the emulated original, the comparison)
from run_tests import log  # noqa: E402

# name -> (decorated-name prefix, this, arguments, fixed cases): run_tests.SPECS' form.
# SetParameters(l, t, r, b, zfar, znear, sx, sy, ox, oy)
VIEW = ['r:0:0.45', 'r:0:0.45', 'r:0.55:1', 'r:0.55:1']
FULL = {0: 0.0, 1: 0.0, 2: 1.0, 3: 1.0, 8: 0.0, 9: 0.0}       # the whole screen, no centre offset


def full(zfar, znear):
    d = dict(FULL)
    d.update({4: zfar, 5: znear})
    return d


CAM_SPECS = {
    'sCamera::SetParameters': ('?SetParameters@sCamera@@', 'c',
                               VIEW + ['l:4:20000', 'l:0.01:2', 'l:0.1:3', 'l:0.1:3', 'r:-0.5:0.5', 'r:-0.5:0.5'],
                               [full(2200.0, 0.03), full(15.0, 0.0225),
                                {4: 2200.0, 5: 0.03}, {4: 15.0, 5: 0.0225}, full(20000.0, 0.01),
                                full(1.0, 0.01), full(2.0, 0.5),
                                full(3.0, 2.0), full(20000.0, 2.0)]),
    'sCamera::SetZRange': ('?SetZRange@sCamera@@', 'cam', ['r:-1:0.5', 'r:0.5:1'],
                           [{'zn': 0.03, 'zf': 2200.0, 0: -1.0, 1: 1.0}, {'zn': 0.0225, 'zf': 15.0, 0: -1.0, 1: 1.0},
                            {'zn': 0.03, 'zf': 2200.0, 0: 0.0, 1: 1.0}, {'zn': 0.01, 'zf': 20000.0, 0: -1.0, 1: 1.0},
                            {0: -1.0, 1: 1.0}, {0: -1.0, 1: 1.0}, {0: -1.0, 1: 1.0}, {0: -1.0, 1: 1.0}]),
    'sCamera::ProjectToViewport': ('?ProjectToViewport@sCamera@@', 'cam', ['b', 'pt'],
                                   [{'zn': 0.03, 'zf': 2200.0}, {'zn': 0.03, 'zf': 2200.0, 'pz': 'zn'},
                                    {'zn': 0.03, 'zf': 2200.0, 'pz': 'zf'}, {'zn': 0.0225, 'zf': 15.0},
                                    {'zn': 0.0225, 'zf': 15.0, 'pz': 'zn'}]),
    'sCamera::ViewportTo3D': ('?ViewportTo3D@sCamera@@', 'cam', ['b', 'px'],
                              [{'zn': 0.03, 'zf': 2200.0}, {'zn': 0.0225, 'zf': 15.0}]),
    'sCamera::Projection': ('?Projection@sCamera@@', 'c', ['pt', 'b', 'b']),
}
# sCamera fields (Kernel.h) for the difference report
FIELDS = {0xb4: 'viewLeft', 0xb8: 'viewTop', 0xbc: 'viewRight', 0xc0: 'viewBottom', 0xc4: 'viewportLeft',
          0xc8: 'viewportTop', 0xcc: 'viewportRight', 0xd0: 'viewportBottom', 0xd4: 'zFar', 0xd8: 'centerX',
          0xdc: 'centerY', 0xe0: 'zNear', 0xe4: 'scaleX', 0xe8: 'aspect', 0xec: 'scaleY', 0xf0: 'projX', 0xf4: 'projY',
          0xf8: 'projZ', 0xfc: 'projZOffset', 0x100: 'pixelX', 0x104: 'pixelY'}
for _i in range(6):
    for _j, _c in enumerate('xyzw'):
        FIELDS[0x170 + 16 * _i + 4 * _j] = 'planes[%d].%s' % (_i, _c)
for _j, _c in enumerate('xyzw'):
    FIELDS[0x160 + 4 * _j] = 'unlitColor.%s' % _c


def fval(b):
    return struct.unpack('<f', b)[0]


def describe_diffs(cases_path, res_path, expect, limit=12):
    """Every differing dword of the cases compare_cases calls 'diff', with the case's scalar inputs and the field
    name: the findings report (no tolerance is widened here)."""
    lines = {l.split()[0]: l.split() for l in open(cases_path)}
    got = {l.split()[0]: l.split() for l in open(res_path)}
    out = []
    for cid, (fname, eo, en, order) in expect.items():
        p = got.get(cid)
        if p is None:
            continue
        bufs = [bytes.fromhex(x) for x in p[2:] if x != '-']
        oret, obufs, oprobs = eo
        want = [obufs[a] for a in order]
        bad = []
        for k, (nb, ob) in enumerate(zip(bufs, want)):
            for o in range(0, len(nb), 4):
                x, y = nb[o:o + 4], ob[o:o + 4]
                if x == y:
                    continue
                fx, fy = fval(x), fval(y)
                r = abs(fx - fy) / max(abs(fx), abs(fy), 1e-30) if fx == fx and fy == fy else float('inf')
                within = r <= run_tests.FTOL or (run_tests.VS2022 and (r <= run_tests.VS_RTOL or
                                                                     abs(fx - fy) <= run_tests.VS_ATOL))
                if not within:
                    off = o - run_tests.OFS
                    what = FIELDS.get(off, '+0x%x' % off) if (k == 0 and CAM_SPECS[fname][1]) else \
                        'arg%d+%d' % (k - (1 if CAM_SPECS[fname][1] else 0), off)
                    bad.append('%s ours %.9g original %.9g (rel %.3g)' % (what, fx, fy, r))
        if bad:
            args = [fval(struct.pack('<I', int(t[1:], 16))) for t in lines[cid][4:] if t.startswith('v')]
            this = lines[cid][2]
            cam = ''
            if this.startswith('b') and CAM_SPECS[fname][1] == 'cam':      # (a 'c' camera's input is random)
                tb = bytes.fromhex(this[1:])
                o = run_tests.OFS
                cam = ' camera zNear %.9g zFar %.9g' % (fval(tb[o + 0xe0:o + 0xe4]), fval(tb[o + 0xd4:o + 0xd8]))
            out.append('%s args (%s)%s: %s' % (cid, ', '.join('%.9g' % v for v in args), cam, '; '.join(bad[:4])))
            if len(out) >= limit:
                break
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--out', default=os.path.join(HERE, 'build_cam'))
    ap.add_argument('--dll', help='a Kernel.dll of OURS (Kernel.map, Kernel.lib next to it); default: build one')
    ap.add_argument('--cases', type=int, default=150)
    ap.add_argument('--seed', type=int, default=1)
    g = ap.add_mutually_exclusive_group()
    g.add_argument('--diff-only', action='store_true')
    g.add_argument('--inv-only', action='store_true')
    ap.add_argument('--vs2022', action='store_true', help='Kernel.dll and the test programs built with VS2022 (3a)')
    ap.add_argument('--arglog', help='replay this ArgLog.bin or folder (default: src/tests/replay/recordings; none: no '
                                     'replay)')
    a = ap.parse_args(argv)
    run_tests.use_vs2022(a.vs2022)
    if a.arglog:
        os.environ['SH3_ARGLOG_REPLAY'] = os.path.abspath(a.arglog) if a.arglog.lower() != 'none' else 'none'
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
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
    run_tests.copy_msvcr71(ddir)
    objdir = os.path.join(out, 'obj')
    os.makedirs(objdir, exist_ok=True)
    ok = True

    if not a.diff_only:
        exe = os.path.join(ddir, 'test_cam_invariants.exe')
        run_tests.compile_exe(os.path.join(HERE, 'test_cam_invariants.cpp'), exe, objdir, [run_tests.kernel_lib(dll)])
        r = subprocess.run([exe], capture_output=True, text=True, cwd=ddir)
        log(r.stdout.strip() or r.stderr.strip())
        inv_ok = r.returncode == 0 and 'invariants: ' in r.stdout and ', 0 failed' in r.stdout
        log('invariants: %s' % ('PASS' if inv_ok else 'FAIL (rc %d)' % r.returncode))
        ok &= inv_ok

    if not a.inv_only:
        import build_kernel
        if not os.path.exists(build_kernel.RECIPES['kernel']['original']):
            log('SKIP the differential: needs the original Kernel.dll (%s; sh3paths.ini vanilla / SH3_VANILLA)'
                % build_kernel.RECIPES['kernel']['original'])
            log('RESULT: %s' % ('PASS' if ok else 'FAIL'))
            return 0 if ok else 1
        odir = os.path.join(out, 'orig')
        os.makedirs(odir, exist_ok=True)
        orig_copy = os.path.join(odir, 'Kernel.dll')
        shutil.copyfile(build_kernel.RECIPES['kernel']['original'], orig_copy)
        calls = os.path.join(ddir, 'test_kernel_calls_cam.exe')
        run_tests.compile_exe(os.path.join(HERE, 'test_kernel_calls.cpp'), calls, objdir,
                              [run_tests.kernel_lib(dll), 'user32.lib'])
        log('emulating %d camera functions x %d cases (original copy and ours)...' % (len(CAM_SPECS), a.cases))
        lines, expect, info = run_tests.build_cases(dll, orig_copy, a.cases, a.seed, CAM_SPECS)
        cases_path = os.path.join(out, 'cam_cases.txt')
        res_path = os.path.join(out, 'cam_results.txt')
        with open(cases_path, 'w', newline='\n') as f:
            f.write('\n'.join(lines) + '\n')
        r = subprocess.run([calls, cases_path, res_path], capture_output=True, text=True, cwd=ddir)
        tail = [l for l in r.stdout.splitlines() if l.startswith(('differential cases:', 'hand tests:', 'FAIL '))]
        for l in tail:
            log(l)
        per = run_tests.compare_cases(res_path, expect, info)
        dfail = run_tests.print_differential(per, info, CAM_SPECS)
        skipped = [f for f in CAM_SPECS if info[f]['skipped']]
        if dfail:
            log('differing cases (inputs, field, ours vs the original; beyond every tolerance):')
            for l in describe_diffs(cases_path, res_path, expect):
                log('  ' + l)
        diff_ok = r.returncode == 0 and dfail == 0 and not skipped and any(l.startswith('differential cases:')
                                                                          for l in tail)
        log('differential: %s' % ('PASS' if diff_ok else 'FAIL'))
        ok &= diff_ok
    log('RESULT: %s' % ('PASS' if ok else 'FAIL'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
