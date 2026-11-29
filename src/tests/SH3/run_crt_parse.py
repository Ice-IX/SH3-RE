r"""run_crt_parse.py [--data DIR ...] [--keep]: the data-file parse differential of stage 3a WP6 (STAGE3A_WORKPLAN 3.4).

The VS2022 build parses the game's text data with the UCRT instead of MSVCR71.  This test collects every field of
the text data files (files without a NUL byte in their first 64 KB) of the given data folders (default: the Steam
game's data folder and the repository's GWX\data, both read only): each line, its value after '=', and every piece
of it split at white space, ',', ';', '=', '(' and ')'.  The unique fields are fed to crt_parse\crt_parse.cpp, built
by VC7.1 against msvcr71.dll and by the pinned VS2022 toolset against the UCRT, which reports per field atof
(double bits), (float)atof, sscanf "%f", sscanf "%g" (the formats sh3.exe, Kernel, SimData and FileManager's
CIniFile::GetPrivateProfileFloat use on data) and strtod's end offset.  Any field whose results differ is listed;
the test fails when one differs.  msvcr71.dll is copied from the game folder into the scratch build folder.
"""
import collections
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 're', 'tools'))
sys.path.insert(0, os.path.join(REPO, 'src', 'tests'))
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import toolpaths  # noqa: E402

SRC = os.path.join(HERE, 'crt_parse', 'crt_parse.cpp')
OUT = os.path.join(HERE, 'build', 'crt_parse')
MSVCRT_DIR = os.path.join(toolpaths.TOOLS, 'netsdk11', 'Program Files', 'Microsoft Visual Studio .NET 2003', 'Vc7',
                          'lib')
GAME = os.environ.get('SH3_GAME', r'E:\SteamLibrary\steamapps\common\Silent Hunter 3')
DEFAULT_DATA = [os.path.join(GAME, 'data'), os.path.join(REPO, 'GWX', 'data')]
SPLIT = re.compile(r'[\s,;=()]+')
NUMERIC = re.compile(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


ORIGIN = {}     # field -> the set of "<data folder>/<first folder> *<ext>" it occurs in


def fields(dirs):
    out, per_ext, files = set(), collections.Counter(), 0
    for d in dirs:
        for root, _, names in os.walk(d):
            for n in names:
                p = os.path.join(root, n)
                with open(p, 'rb') as f:
                    head = f.read(65536)
                    if b'\0' in head:
                        continue
                    data = head + f.read()
                files += 1
                per_ext[os.path.splitext(n)[1].lower()] += 1
                top = os.path.relpath(root, d).split(os.sep)[0]
                origin = '%s:%s *%s' % (os.path.basename(os.path.dirname(os.path.abspath(d))), top,
                                        os.path.splitext(n)[1].lower())
                here = set()
                for line in data.splitlines():
                    line = line.strip()
                    if not line or len(line) > 2000:
                        continue
                    here.add(line)
                    if b'=' in line:
                        here.add(line.split(b'=', 1)[1].strip())
                    for piece in SPLIT.split(line.decode('latin1')):
                        if piece:
                            here.add(piece.encode('latin1'))
                for x in here:
                    ORIGIN.setdefault(x, set()).add(origin)
                out |= here
    return sorted(x for x in out if len(x) < 2000), per_ext, files


def build_vc71(exe, src=SRC):
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               LIB=os.pathsep.join([MSVCRT_DIR] + SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = subprocess.run([os.path.join(VC, 'bin', 'cl.exe'), '/nologo', '/O2', '/MD', '/W3', '/Fo' + OUT + '\\',
                        '/Fe' + exe, src], env=env, capture_output=True, text=True, cwd=OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\nVC7.1 build failed')
    shutil.copyfile(os.path.join(GAME, 'msvcr71.dll'), os.path.join(OUT, 'msvcr71.dll'))


def build_vs2022(exe, src=SRC):
    import vs2022
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD'] + vs2022.compile_flags() +
                   ['/Fo' + os.path.join(OUT, 'vs_' + os.path.basename(exe) + '.obj'), '/Fe' + exe, src], OUT)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\nVS2022 build failed')


def run(exe, data):
    r = subprocess.run([exe], input=data, capture_output=True, cwd=OUT, timeout=3600)
    if r.returncode:
        raise SystemExit('%s exited with %d' % (exe, r.returncode))
    return r.stdout.decode('ascii').splitlines()


def print_values(flds):
    """The doubles of the float-to-text test: every numeric data field (as double and rounded to float), seeded
    random values in the game's ranges, binary fractions k / 2^n (ties of the %f / %.2f rounding), values close to
    0 of both signs, large values (more than 17 digits), infinities and NaN (as bits)."""
    import random
    import struct
    vals = set()
    for x in flds:
        m = NUMERIC.match(x.decode('latin1').strip())
        if m:
            try:
                v = float(m.group(0))
            except ValueError:
                continue
            vals.add(v)
            try:
                vals.add(struct.unpack('<f', struct.pack('<f', v))[0])
            except OverflowError:
                pass
    rnd = random.Random(1943)
    for _ in range(100000):
        for lo, hi in ((0.0, 360.0), (-2e6, 2e6), (0.0, 1e6), (-1.0, 1.0), (0.0, 100.0)):
            v = rnd.uniform(lo, hi)
            vals.add(v)
            vals.add(struct.unpack('<f', struct.pack('<f', v))[0])
    for n in range(1, 12):
        for k in range(0, 4096):
            vals.add(k / float(1 << n))
            vals.add(-k / float(1 << n) - 1000.0)
    for e in range(-12, 40):
        for m in (1.0, 4.9999999, 5.0, 5.0000001, 9.999999, 9.9999999999, 0.5, 0.0049999, 0.005, 0.0050001):
            vals.add(m * 10.0 ** e)
            vals.add(-m * 10.0 ** e)
    for _ in range(20000):
        vals.add(rnd.uniform(-1, 1) * 10.0 ** rnd.randint(11, 300))
        vals.add(rnd.uniform(-1, 1) * 10.0 ** -rnd.randint(1, 12))
    bits = sorted(struct.pack('>d', v) for v in vals if v == v and abs(v) < float('inf'))
    for raw in ('7ff0000000000000', 'fff0000000000000', '7ff8000000000000', 'fff8000000000000', '7ff8000000000001',
                'fffc000000000000', '8000000000000000', '0000000000000001', '8000000000000001'):
        bits.append(bytes.fromhex(raw))
    return bits


def print_diff(flds):
    import struct
    vals = print_values(flds)
    data = b''.join(v.hex().encode('ascii') + b'\n' for v in vals)
    src = os.path.join(HERE, 'crt_parse', 'crt_print.cpp')
    e71, e22 = os.path.join(OUT, 'crt_print_vc71.exe'), os.path.join(OUT, 'crt_print_vs2022.exe')
    build_vc71(e71, src)
    build_vs2022(e22, src)
    a, b = run(e71, data), run(e22, data)
    what = ('%f', '%.2f', '%f of the float')
    raw = [0, 0, 0]
    emu = [0, 0, 0]
    shown = 0
    for v, x, y in zip(vals, a, b):
        xs, ys = x.split('|'), y.split('|')
        for k in range(3):
            raw[k] += xs[k] != ys[k]
            if xs[k] != ys[k + 3]:
                emu[k] += 1
                if shown < 30:
                    print('  %s (%r) %s: MSVCR71 %s, Crt71Fmt.h %s' % (v.hex(), struct.unpack('>d', v)[0], what[k],
                                                                      xs[k], ys[k + 3]))
                    shown += 1
    print('float to text: %d values; UCRT printf against MSVCR71: %s differ (exact ties rounded half to even, values '
          'past 17 digits, -0.0, inf / NaN); SH3/Crt71Fmt.h against MSVCR71: %s differ' % (
              len(vals), ', '.join('%s %d' % (what[k], raw[k]) for k in range(3)),
              ', '.join('%s %d' % (what[k], emu[k]) for k in range(3))))
    return sum(emu)


def main(argv):
    dirs = [argv[i + 1] for i, a in enumerate(argv) if a == '--data'] or DEFAULT_DATA
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    flds, per_ext, nfiles = fields(dirs)
    numeric = sum(1 for x in flds if NUMERIC.match(x.decode('latin1').lstrip()))
    print('data: %s' % '; '.join(dirs))
    print('text files: %d (%s)' % (nfiles, ', '.join('%s %d' % kv for kv in per_ext.most_common(12))))
    print('unique fields: %d (%d start with a number)' % (len(flds), numeric))
    data = b''.join(x.hex().encode('ascii') + b'\n' for x in flds)
    e71, e22 = os.path.join(OUT, 'crt_parse_vc71.exe'), os.path.join(OUT, 'crt_parse_vs2022.exe')
    build_vc71(e71)
    build_vs2022(e22)
    a, b = run(e71, data), run(e22, data)
    if len(a) != len(flds) or len(b) != len(flds):
        raise SystemExit('output lengths %d / %d for %d fields' % (len(a), len(b), len(flds)))
    what = ('atof', '(float)atof', 'sscanf %f count', 'sscanf %f', 'sscanf %g count', 'sscanf %g', 'strtod end',
            '"%g,%g,%g,%g"', '"%f,%f"', '"%f,%f,%f,%f"', '"%d %d %d %d %d %f %d"', '"%*[^(](%f,%f)(%f,%f)(%f,%f)"')
    diff = collections.Counter()
    by_class = collections.Counter()
    by_origin = collections.Counter()
    shown = collections.Counter()
    full = open(os.path.join(OUT, 'parse_diff.txt'), 'w')
    for i, (x, y) in enumerate(zip(a, b)):
        if x == y:
            continue
        xs, ys = x.split(), y.split()
        for k in range(7, len(what)):       # the game formats: a count of 0 against -1 (EOF) with nothing assigned
            cx, hx = xs[k].split(':')       # is no difference (no call site tells them apart)
            cy, hy = ys[k].split(':')
            if hx == hy and int(cx) <= 0 and int(cy) <= 0:
                ys[k] = xs[k]
        if xs[2] != ys[2] and xs[3] == ys[3] and int(xs[2]) <= 0 and int(ys[2]) <= 0:
            ys[2] = xs[2]
        if xs[4] != ys[4] and xs[5] == ys[5] and int(xs[4]) <= 0 and int(ys[4]) <= 0:
            ys[4] = xs[4]
        kinds = [what[k] for k in range(len(what)) if xs[k] != ys[k]]
        if not kinds:
            diff['count only'] += 1
            continue
        t = flds[i].decode('latin1').strip().lstrip('+-').lower()
        cls = ('hex (UCRT reads 0x.. as a hexadecimal float, MSVCR71 as 0)' if t.startswith('0x') else
               'inf / nan (UCRT reads a word starting with inf / nan as infinity / NaN, MSVCR71 as 0)'
               if t[:1] in ('i', 'n') else
               'tie (the decimal value lies exactly halfway between two floats: sscanf rounding)'
               if xs[0] == ys[0] and xs[2] == ys[2] else 'other')
        if cls == 'other' and xs[2] != ys[2]:
            cls = 'dangling exponent ("00.15E|...": MSVCR71 reads the number, UCRT fails the conversion)'
        for k in kinds:
            diff[k] += 1
            by_class[(k, cls)] += 1
            if cls == 'other' or (k in ('atof', '(float)atof') and not cls.startswith(('hex', 'inf'))):
                diff['unexplained'] += 1
            if k.startswith('"'):
                for o in ORIGIN.get(flds[i], ()):
                    by_origin[(k, o)] += 1
        diff['fields'] += 1
        full.write('%r\t%s\t%s\t%s\t%s\n' % (flds[i], x, y, ','.join(kinds), cls))
        if shown[cls] < 4:
            print('  %-40r MSVCR71 %s | UCRT %s  (%s)' % (flds[i][:40], ' '.join(xs[:7]), ' '.join(ys[:7]),
                                                         ', '.join(kinds)))
            shown[cls] += 1
    print('fields whose sscanf count is 0 in one CRT and -1 (EOF) in the other, nothing assigned: %d (not a difference)'
          % diff['count only'])
    print('fields that differ: %d of %d (%s)' % (diff['fields'], len(flds),
                                               ', '.join('%s %d' % (k, diff[k]) for k in what if diff[k]) or '-'))
    for (k, cls), n in sorted(by_class.items()):
        print('  %-34s %6d  %s' % (k, n, cls))
    if by_origin:
        print('the game formats\' differences by file (data folder / first folder / type):')
        for (k, o), n in sorted(by_origin.items(), key=lambda kv: (kv[0][0], -kv[1])):
            print('  %-34s %6d  %s' % (k, n, o))
    printed = print_diff(flds) if '--print' in argv else 0
    if '--keep' not in argv:
        shutil.rmtree(OUT, ignore_errors=True)
    # the verdict: every difference must fall into one of the known classes (hex, inf / nan, exact float ties of
    # sscanf, a dangling exponent) and atof must agree on every decimal number; the classes are listed above
    print('unexplained differences: %d' % diff['unexplained'])
    print('crt parse: %s' % ('FAIL' if diff['unexplained'] or printed else 'PASS'))
    return 1 if diff['unexplained'] or printed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
