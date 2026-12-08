r"""check_math.py [OUT]: after a VS2022 build, check that every image computes its transcendental functions with our
math library (sh3libm, vs\shared\sh3_math.h) and nothing else.  OUT: the build_vs.cmd output folder (default
<repo>\build\vs2022\Release).

Per image (*.exe, *.dll, *.act in OUT):
  * CRT imports of a transcendental function: sin ... pow and their float forms, the x87 helpers _CIsin ...
    and the SSE2 helpers __libm_sse2_* (a call the redirect missed);
  * x87 transcendental instructions in the image's code (fsin, fcos, fsincos, fptan, fpatan, fyl2x, fyl2xp1,
    f2xm1, fscale: what /Qfast_transcendentals or inline asm would emit), with the function from the map file;
  * static UCRT math objects linked into a /MT image (from the map file: a missed call there is neither);
  * the lm_* functions linked (from the map file).
Known exceptions are listed in ALLOWED, ALLOWED_IMPORTS and ALLOWED_STATIC with the reason.  Exit 1 when anything
else is found.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import vs_toolset  # noqa: E402

FUNCS = ['sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'atan2', 'exp', 'log', 'log10', 'pow']
CRT_NAMES = set(FUNCS) | {f + s for f in FUNCS for s in ('f', 'l')} | {'_CI' + f for f in FUNCS}
X87 = ('fsin', 'fcos', 'fsincos', 'fptan', 'fpatan', 'fyl2x', 'fyl2xp1', 'f2xm1', 'fscale')

# x87 transcendentals that may stay, by the function they are in (any image), and why
_STATIC_CRT = ("the static UCRT's own log10 (libucrt log10_impl / 87tran / common.obj), which its printf float "
               "formatting uses (cvt.obj, cfout.obj); in the /MT images only (Intro.dll, StateMachine.dll), /MD images "
               "have it inside ucrtbase.dll")
_VORBIS = ("libvorbis 1.0 (sound_vorbis.lib, vs\\thirdparty\\build_third_party.py, the 3a flags): audio decoding "
           "only, outside the math library's scope (STAGE3_PLAN 3b, step 1)")
ALLOWED = {f: _STATIC_CRT for f in ('$$000000', '__check_range_exit', '__fFEXP', '__fFLN', '__ffexpm1',
                                     '__log10_default', '__twoToTOS')}
ALLOWED.update({f: _VORBIS for f in ('__vorbis_window', '__vp_psy_init', '_dradfg', '_drfti1', '_floor0_inverse2',
                                     '_floor0_look', '_mdct_init', '_setup_tone_curves')})
# CRT imports that may stay: (image, name): why
ALLOWED_IMPORTS = {('sound.act', '_CIpow'): _VORBIS}
# static UCRT math objects that may be linked into a /MT image: the printf log10 above and powhlp.obj (a helper of the
# CRT's x87 exception handling, 87except.obj; not pow itself)
ALLOWED_STATIC = {'log10_impl.obj', 'log10_pentium4.obj', 'log10_sse2_precise.obj', 'log10_tables.obj', 'powhlp.obj'}


def imports(dumpbin, img, env):
    out = subprocess.run([dumpbin, '/nologo', '/imports', img], capture_output=True, text=True, env=env).stdout
    found = []
    for line in out.splitlines():
        m = re.match(r'\s+[0-9A-F]+\s+(\S+)$', line)
        if m and (m.group(1) in CRT_NAMES or m.group(1).startswith('__libm_sse2_')):
            found.append(m.group(1))
    return found


def map_symbols(mapfile):
    """[(rva, name)] of the code symbols of a link map, sorted."""
    syms = []
    if not os.path.isfile(mapfile):
        return syms
    for line in open(mapfile, errors='replace'):
        m = re.match(r'\s*0001:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s', line)
        if m:
            syms.append((int(m.group(2), 16), m.group(1)))
    return sorted(syms)


def static_crt_math(mapfile):
    """The static UCRT's math objects in a /MT image's map (libucrt:sin_impl.obj ...): a missed call there links the
    CRT's own function, which is neither an import nor (SSE2 code) an x87 instruction."""
    objs = set()
    if os.path.isfile(mapfile):
        for m in re.finditer(r'libucrt:(\w+)\.obj', open(mapfile, errors='replace').read()):
            stem = m.group(1).lower()
            if any(stem == f or stem.startswith(f + '_') or stem.startswith(f + 'f') for f in FUNCS):
                objs.add(m.group(1) + '.obj')
    return sorted(objs)


def x87_hits(dumpbin, img, env, syms):
    out = subprocess.run([dumpbin, '/nologo', '/disasm:nobytes', '/section:.text', img], capture_output=True,
                         text=True, env=env, errors='replace').stdout
    hits = []
    pat = re.compile(r'^\s*([0-9A-F]{8}):\s+(%s)\b' % '|'.join(X87))
    import bisect
    addrs = [a for a, _ in syms]
    for line in out.splitlines():
        m = pat.match(line)
        if m:
            va = int(m.group(1), 16)
            i = bisect.bisect_right(addrs, va) - 1
            hits.append((syms[i][1] if i >= 0 else '?', m.group(2)))
    return hits


def main(argv):
    out = os.path.abspath(argv[0]) if argv else os.path.join(REPO, 'build', 'vs2022', 'Release')
    t = vs_toolset.toolset()
    dumpbin, env = t['dumpbin'], t['env']
    imgs = sorted(f for f in os.listdir(out) if f.lower().endswith(('.exe', '.dll', '.act')))
    if not imgs:
        print('no images in %s' % out)
        return 1
    bad = 0
    for f in imgs:
        img = os.path.join(out, f)
        syms = map_symbols(os.path.join(out, os.path.splitext(f)[0] + '.map'))
        lm = sorted({n.lstrip('_') for _, n in syms if re.match(r'_lm_\w+$', n)})
        imp_all = imports(dumpbin, img, env)
        imp = [n for n in imp_all if (f.lower(), n) not in ALLOWED_IMPORTS]
        hits = x87_hits(dumpbin, img, env, syms)
        unexplained = [h for h in hits if h[0] not in ALLOWED]
        static = [o for o in static_crt_math(os.path.join(out, os.path.splitext(f)[0] + '.map'))
                  if o.lower() not in ALLOWED_STATIC]
        status = 'ok' if not imp and not unexplained and not static else 'FOUND'
        bad += status != 'ok'
        print('%-22s %-5s lm_*: %-3d CRT math imports: %-3d x87 transcendentals: %-3d%s' % (
            f, status, len(lm), len(imp_all), len(hits),
            ' (allowed: %s)' % ', '.join(sorted({'libvorbis' if ALLOWED[h[0]] is _VORBIS else 'static CRT'
                                                 for h in hits if h[0] in ALLOWED})) if len(unexplained) < len(hits)
            else ''))
        for n in imp:
            print('    import %s' % n)
        for o in static:
            print('    static CRT %s' % o)
        for fn, ins in sorted(set(unexplained)):
            print('    %s in %s (x%d)' % (ins, fn, unexplained.count((fn, ins))))
    print('%d images, %d with findings' % (len(imgs), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
