r"""run_env_inv.py [--images DIR] [--vs2022] [--cases N] [--seed S] [--out DIR]: invariants of EnvSim.act's free
maths functions (TEST_PLAN.md T3, the functions list), on the emulated ORIGINAL 1.4b EnvSim.act and on OUR build's.

The original (a copy of the 1.4b EnvSim.act, read as data) and our EnvSim.act (by its .map) are emulated with
re/tools/emucheck.py on the same inputs, one function at a time (x87 at 53-bit precision, as the K7 harness); our
image is the VC7.1 build (build_all_dlls.py --only envsim) or with --vs2022 the VS2022 build (build_vs.cmd), or the
EnvSim.act of --images DIR.  Each invariant must hold on every case for the original (calibration) and for ours,
and a known-bad variant (Python, from the same inputs) must violate it in at least half the cases (teeth).

  GreenwichSiderealTime(T)            the result is an angle in [0, 2 pi)         bad: the floor wrap left out
  SphericalToCartesian(a, b, r, out)  |out| = |r|, out[1] = r sin b               bad: cos and sin of b swapped
  ColorToRGB(out, c)                  out[i] = k / 255 for an integer k in 0..255  bad: the / 255 left out
                                      (k = the colour's byte 3, 2, 1)

A function whose image calls a library function the emulator stubs (VS2022: UCRT floor, the SSE2 _lm_cosf /
_lm_sinf) is SKIPPED on our side, with a line saying so; the original and the teeth are still checked.
Exit status 0 = everything holds.  Writes only to OUT.
"""
import argparse
import math
import os
import random
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
import thistree  # noqa: E402,F401
sys.path.insert(0, TOOLS)
import emucheck  # noqa: E402
import toolpaths  # noqa: E402

ULP = 2.0 ** -23
BUFA = 0x20020100            # an output buffer in the emulator's generated memory


def f2u(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def d2u(x):
    return struct.unpack('<Q', struct.pack('<d', x))[0]


def gen_gst(rng):
    t = rng.uniform(-0.7, 0.5)           # Julian centuries from J2000: 1930 .. 2050
    u = d2u(t)
    return [u & 0xffffffff, u >> 32], {'t': t}


def gen_sph(rng):
    a, b = rng.uniform(-6.3, 6.3), rng.uniform(-1.58, 1.58)
    r = math.exp(rng.uniform(math.log(0.1), math.log(1e4)))
    a, b, r = (struct.unpack('<f', struct.pack('<f', v))[0] for v in (a, b, r))
    return [f2u(a), f2u(b), f2u(r), BUFA], {'a': a, 'b': b, 'r': r}


def gen_rgb(rng):
    c = rng.getrandbits(32)
    return [BUFA, c], {'c': c}


def out3(res):
    b = bytearray(12)
    for k in range(12):
        b[k] = res['writes'].get(BUFA + k, 0)
    return list(struct.unpack('<3f', bytes(b)))


def inv_gst(inp, res):
    v = res['st0']
    return 0.0 if 0.0 <= v < 2 * math.pi else 2.0


def inv_sph(inp, res):
    o = out3(res)
    n = math.sqrt(sum(x * x for x in o))
    r = abs(inp['r'])
    return max(abs(n - r) / (16 * ULP * r), abs(o[1] - inp['r'] * math.sin(inp['b'])) / (16 * ULP * r))


def inv_rgb(inp, res):
    o = out3(res)
    worst = 0.0
    for v, k in zip(o, (inp['c'] >> 24, inp['c'] >> 16 & 255, inp['c'] >> 8 & 255)):
        worst = max(worst, abs(v * 255 - k) / (4 * ULP * 255))
        if not (0.0 <= v <= 1.0):
            worst = max(worst, 2.0)
    return worst


def bad_gst(inp):
    t = inp['t']
    a = (((0.000387933 - t / 38710000.0) * t + 36525.0 * 360.98564736629) * t + 280.46061837) * math.pi / 180
    return {'st0': a, 'writes': {}}


def bad_sph(inp):
    a, b, r = inp['a'], inp['b'], inp['r']
    o = [math.cos(a) * math.sin(b) * r, math.cos(b) * r, math.sin(a) * math.sin(b) * r]
    return {'st0': 0.0, 'writes': {BUFA + i: x for i, x in enumerate(struct.pack('<3f', *o))}}


def bad_rgb(inp):
    c = inp['c']
    o = [float(c >> 24), float(c >> 16 & 255), float(c >> 8 & 255)]
    return {'st0': 0.0, 'writes': {BUFA + i: x for i, x in enumerate(struct.pack('<3f', *o))}}


FUNCS = {
    'GreenwichSiderealTime': (('?GreenwichSiderealTime@@', 0x100062b0), gen_gst, inv_gst, bad_gst,
                              'an angle in [0, 2 pi)', 'the floor wrap left out'),
    'SphericalToCartesian': (('?SphericalToCartesian@@', 0x10006300), gen_sph, inv_sph, bad_sph,
                             '|out| = |r| and out[1] = r sin b within 16 ulps of |r|', 'cos b and sin b swapped'),
    'ColorToRGB': (('?ColorToRGB@@', 0x10008200), gen_rgb, inv_rgb, bad_rgb,
                   'out[i] = byte / 255 (bytes 3, 2, 1 of the colour) within 4 ulps, in [0, 1]', 'the / 255 left out'),
}


def side(label, path, **kw):
    s = emucheck.Side(label, path, **kw)
    buf = bytearray(s.hi - s.lo)
    hdr = s.pe.raw[:emucheck.PAGE]
    buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
    for name, va, vsize, ch, rawp, rawn in s.pe.sections:
        data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
        buf[va - s.lo:va - s.lo + len(data)] = data
    for slot, name in s.pe.iat.items():
        struct.pack_into('<I', buf, slot - s.lo, emucheck.imp_target(name))
    s.image_bytes = bytes(buf)
    return s


def build(out, vs):
    if vs:
        sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
        import vs2022
        d = os.path.join(out, 'vs2022')
        vs2022.build_images(['EnvSim'], d)
        return os.path.join(d, 'EnvSim.act')
    d = os.path.join(out, 'vc71')
    env = dict(os.environ)
    env.setdefault('SH3MATCH_TMP', os.path.join(out, 'tmp'))
    env.setdefault('SH3_CLTMP_ANYLEN', '1')
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'build_all_dlls.py'), d, '--only', 'envsim', '--no-check',
                        '--jobs', '2'], capture_output=True, text=True, env=env)
    if r.returncode:
        raise SystemExit('build_all_dlls.py --only envsim failed\n%s' % (r.stdout + r.stderr)[-3000:])
    return os.path.join(d, 'envsim', 'EnvSim.act')


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--images', help='a folder with OUR EnvSim.act and EnvSim.map (default: build one)')
    ap.add_argument('--vs2022', action='store_true')
    ap.add_argument('--cases', type=int, default=200)
    ap.add_argument('--seed', type=int, default=11)
    ap.add_argument('--out', default=os.path.join(HERE, 'build', 'envinv'))
    a = ap.parse_args(argv)
    import build_kernel
    toolpaths.skip_unless('EnvSim invariants (the original EnvSim.act calibrates them)',
                          build_kernel.RECIPES['envsim']['original'])
    out = os.path.abspath(os.path.join(a.out, 'vs2022' if a.vs2022 else 'vc71'))
    os.makedirs(out, exist_ok=True)
    ours = os.path.join(os.path.abspath(a.images), 'EnvSim.act') if a.images else build(out, a.vs2022)
    orig = os.path.join(out, 'orig', 'EnvSim.act')
    os.makedirs(os.path.dirname(orig), exist_ok=True)
    shutil.copyfile(build_kernel.RECIPES['envsim']['original'], orig)
    so = side('original', orig, image='envsim')
    sn = side('new', ours, map_path=os.path.splitext(ours)[0] + '.map')
    so.sig_names = emucheck.signature_names(sn)
    opts = {'fill': 'floats', 'max_insns': 200000, 'pops': {}, 'fpcw': 0x027f}
    fails = []
    print('EnvSim invariants: the original emulated / ours (%s) emulated, %d cases each' %
          ('VS2022' if a.vs2022 else 'VC7.1', a.cases))
    for fname, (prefix, gen, inv, bad, desc, bdesc) in FUNCS.items():
        worst = {'orig': 0.0, 'ours': 0.0}
        caught = 0
        calls = {'orig': set(), 'ours': set()}
        for k, s in (('orig', so), ('ours', sn)):
            if k == 'orig':
                va = prefix[1]                      # the 1.4b address (the source's FUNCTION annotation)
            else:
                names = [n for n in s.by_name if n.startswith(prefix[0])]
                if len(names) != 1:
                    fails.append('%s: symbol %s in %s: %r' % (fname, prefix[0], k, names))
                    continue
                va = s.by_name[names[0]]
            end = s.extent(va)
            rng = random.Random(a.seed * 1000 + len(fname))
            for case in range(a.cases):
                args, inp = gen(rng)
                regs, _ = emucheck.make_inputs(a.seed, case, '', '')
                args = args + [0] * (emucheck.NARGS - len(args))
                res = emucheck.emulate(s, va, end, dict(regs), args, a.seed, case, opts)
                if res['outcome'] != 'return':
                    worst[k] = float('inf')
                    continue
                for c in res['calls']:
                    if not set(c['callee']) & set(emucheck.INTRINSICS):
                        calls[k].add(sorted(c['callee'])[0])
                try:
                    m = inv(inp, res)
                except (ValueError, ZeroDivisionError, OverflowError):
                    m = float('inf')
                worst[k] = max(worst[k], m if m == m else float('inf'))
                if k == 'orig':
                    try:
                        mb = inv(inp, bad(inp))
                    except (ValueError, ZeroDivisionError, OverflowError):
                        mb = float('inf')
                    caught += not (mb <= 1.0)
        frac = caught / max(1, a.cases)
        if calls['ours']:
            # VS2022's image calls the UCRT / SSE2 maths library (floor, _lm_cosf ...), which the emulator stubs:
            # our side cannot be evaluated here (the VC7.1 build inlines the x87 instructions)
            print('  %-24s SKIP ours: calls %s, which the emulator stubs' % (fname, ', '.join(sorted(calls['ours']))))
            worst['ours'] = 0.0
        print('  %-24s orig %8.3g  ours %8.3g  %s; teeth (%s) %.0f %%' % (fname, worst['orig'], worst['ours'], desc,
                                                                         bdesc, 100 * frac))
        if calls['orig']:
            fails.append('%s: the original calls %s (stubbed): not calibrated' % (fname, ', '.join(sorted(calls['orig']))))
        if worst['orig'] > 1:
            fails.append('%s: the ORIGINAL violates "%s" (worst %.3g x bound)' % (fname, desc, worst['orig']))
        if worst['ours'] > 1:
            fails.append('%s: OUR build violates "%s" (worst %.3g x bound)' % (fname, desc, worst['ours']))
        if frac < 0.5:
            fails.append('%s: teeth: the bad variant is caught in only %.0f %% of the cases' % (fname, 100 * frac))
    for f in fails:
        print('FAIL ' + f)
    print('RESULT: %s' % ('PASS' if not fails else 'FAIL (%d)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
