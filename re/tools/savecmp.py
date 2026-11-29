r"""savecmp.py A B [--rel R] [--context N] [--max N]

Compares two saves of Silent Hunter III file by file (STAGE3A_WORKPLAN.md section 6 item 5: a save made by
the stage 3a build from a loaded v2.0 save against the save v2.0 makes from the same load; user guide
docs/modernization/WP8_STATEDUMP.md).  A and B are two folders (a save folder of each build, e.g. a copy of
Documents\SH3\data\SaveGames\...\<save>) or two single files.

* Files only in one folder are listed.
* Text files (.cfg, .ini, .txt, .log, .mis, .msf and any file without NUL bytes): compared line by line; a line
  that differs only in numbers within --rel (default 1e-6 relative, or 1e-6 absolute) is "near", e.g. a
  float printed with %f by the two C runtimes (FileManager's CIniFile::SetPrivateProfileFloat), else "DIFF".
* Binary files (.sav, .isf, .rsf, .psc: MessageNet message streams; see below): the differing byte ranges
  (gaps of up to 3 equal bytes merged).  A range of at most 8 bytes is tried as a float32 / float64 at every
  alignment that covers it; when one interpretation gives two finite values within --rel it is shown as
  "float-near" (the expected case: a float that differs in its last bits), else "DIFF" with both byte strings.

How far the formats are known (2026-11-29): the in-mission save set is <name>.sav (the recorded message log:
the replay that rebuilds the world as a network client, docs/stability/AI_AFTER_LOAD.md), <name>.isf (the
instant-save messages of every ISaveLoad object, written with destination 2), .rsf / .psc, the mission copy
.msf, and the text side files (crew file, message lists, career cfg).  The binary ones are MessageNet streams;
this tool does not split them into messages: re\tools\msglog_compare.py (WP8 item 6) has the per-type field
layouts, and a decoder that walks a .sav / .isf message by message is the next step.

Exit code 0: equal (or near only), 1: a difference or a missing file, 2: a path could not be read.
"""
import argparse
import math
import os
import re
import struct
import sys

TEXT_EXT = {'.cfg', '.ini', '.txt', '.log', '.mis', '.msf', '.upc', '.tsr'}
NUM = re.compile(r'[-+]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?|1\.#(?:INF|QNAN|IND)0*|-?(?:inf|nan)', re.I)


def is_text(path, data):
    ext = os.path.splitext(path)[1].lower()
    return ext in TEXT_EXT or (b'\0' not in data[:65536] and ext not in {'.sav', '.isf', '.rsf', '.psc'})


def num(tok):
    t = tok.lower()
    if 'inf' in t:
        return -math.inf if t.startswith('-') else math.inf
    if 'nan' in t or 'ind' in t:
        return math.nan
    return float(t)


def near(a, b, rel):
    if math.isnan(a) or math.isnan(b):
        return math.isnan(a) and math.isnan(b)
    if math.isinf(a) or math.isinf(b):
        return a == b
    d = abs(a - b)
    return d <= rel or d <= rel * max(abs(a), abs(b))


def line_near(la, lb, rel):
    """True when the lines differ only in numbers that are within rel."""
    if NUM.sub('#', la) != NUM.sub('#', lb):
        return False
    na, nb = NUM.findall(la), NUM.findall(lb)
    return len(na) == len(nb) and all(near(num(x), num(y), rel) for x, y in zip(na, nb))


def compare_text(name, a, b, rel, out, limit):
    la = a.decode('latin-1').splitlines()
    lb = b.decode('latin-1').splitlines()
    diffs = nears = 0
    shown = 0
    for i in range(max(len(la), len(lb))):
        x = la[i] if i < len(la) else None
        y = lb[i] if i < len(lb) else None
        if x == y:
            continue
        if x is not None and y is not None and line_near(x, y, rel):
            nears += 1
            kind = 'near'
        else:
            diffs += 1
            kind = 'DIFF'
        shown += 1
        if not limit or shown <= limit:
            out.write('  %s line %d:\n    A: %s\n    B: %s\n' % (kind, i + 1, x, y))
    if len(la) != len(lb):
        out.write('  (A has %d lines, B %d: a line inserted or removed shifts every later line)\n' % (len(la), len(lb)))
    return diffs, nears


def ranges(a, b, gap=3):
    """[(start, end)] of the differing bytes over the common length."""
    out = []
    n = min(len(a), len(b))
    i = 0
    while i < n:
        if a[i] == b[i]:
            i += 1
            continue
        s = i
        e = i + 1
        j = e
        while j < n and j - e <= gap:
            if a[j] != b[j]:
                e = j + 1
            j += 1
        out.append((s, e))
        i = e
    return out


def float_view(a, b, s, e, rel):
    """A float32 / float64 interpretation of the window covering [s, e) whose two values are near, or None."""
    for size, fmt in ((4, '<f'), (8, '<d')):
        if e - s > size:
            continue
        for start in range(s, e - size - 1, -1):     # the differing low bytes first (little endian)
            if start < 0 or start + size > min(len(a), len(b)):
                continue
            x = struct.unpack(fmt, a[start:start + size])[0]
            y = struct.unpack(fmt, b[start:start + size])[0]
            m = max(abs(x), abs(y))
            if math.isfinite(x) and math.isfinite(y) and m > 1e-30 and abs(x - y) <= rel * m:
                return start, size, x, y
    return None


def compare_binary(name, a, b, rel, out, limit):
    diffs = nears = 0
    if len(a) != len(b):
        diffs += 1
        out.write('  DIFF size: A %d bytes, B %d (the ranges below cover the common %d bytes)\n'
                  % (len(a), len(b), min(len(a), len(b))))
    shown = 0
    for s, e in ranges(a, b):
        fv = float_view(a, b, s, e, rel) if e - s <= 8 else None
        if fv:
            nears += 1
            text = '  float-near 0x%08x..0x%08x: float%d at 0x%08x: %r / %r' % (s, e, fv[1] * 8, fv[0], fv[2], fv[3])
        else:
            diffs += 1
            text = '  DIFF 0x%08x..0x%08x (%d bytes): A %s / B %s' % (s, e, e - s, a[s:min(e, s + 24)].hex(),
                                                                       b[s:min(e, s + 24)].hex())
        shown += 1
        if not limit or shown <= limit:
            out.write(text + '\n')
    if limit and shown > limit:
        out.write('  ... %d more ranges\n' % (shown - limit))
    return diffs, nears


def files_of(root):
    if os.path.isfile(root):
        return {os.path.basename(root): root}
    found = {}
    for d, _, names in os.walk(root):
        for n in names:
            p = os.path.join(d, n)
            found[os.path.relpath(p, root).replace('\\', '/').lower()] = p
    return found


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[1], formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--rel', type=float, default=1e-6, help='relative (and absolute) tolerance of a "near" number')
    ap.add_argument('--max', type=int, default=40, help='lines / ranges shown per file (0 = all)')
    args = ap.parse_args(argv)
    if not os.path.exists(args.a) or not os.path.exists(args.b):
        print('not found: %s' % (args.a if not os.path.exists(args.a) else args.b))
        return 2
    fa, fb = files_of(args.a), files_of(args.b)
    if os.path.isfile(args.a) and os.path.isfile(args.b):
        fb = {list(fa)[0]: args.b}
    total_d = total_n = 0
    for k in sorted(set(fa) | set(fb)):
        if k not in fa or k not in fb:
            total_d += 1
            print('MISSING %s: only in %s' % (k, 'A' if k in fa else 'B'))
            continue
        a = open(fa[k], 'rb').read()
        b = open(fb[k], 'rb').read()
        if a == b:
            print('equal   %s (%d bytes)' % (k, len(a)))
            continue
        text = is_text(k, a) and is_text(k, b)
        print('%s %s (%s, A %d bytes, B %d)' % ('differs', k, 'text' if text else 'binary', len(a), len(b)))
        d, n = (compare_text if text else compare_binary)(k, a, b, args.rel, sys.stdout, args.max)
        print('  -> %d differences, %d near' % (d, n))
        total_d += d
        total_n += n
    print('summary: %d files in A, %d in B; %d differences, %d near (within %g)' % (len(fa), len(fb), total_d, total_n,
                                                                                     args.rel))
    return 1 if total_d else 0


if __name__ == '__main__':
    sys.exit(main())
