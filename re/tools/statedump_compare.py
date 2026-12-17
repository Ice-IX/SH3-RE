r"""statedump_compare.py A [B] [--tol GLOB=REL,ABS ...] [--ignore GLOB ...] [--all] [--max N] [--no-rules]

Compares two dumps of communitypatches.ini [Debug] StateDump=1 (sh3.exe, Stability/StateDump.cpp; the user
guide is docs/modernization/WP8_STATEDUMP.md): statedump_<n>.txt (the world after StateDumpSeconds of game
time) or statedump_ini.txt (the effective ini values at start), typically one from the v2.0 build (VC7.1,
SH3-Premodernization) and one from the stage 3a build (VS2022) after loading the same save.

Line format: <key> <type> <value> [<hex bits>]; types i, u, b, s (discrete: must be equal) and f, d (float,
double: the hex bits are the value; equal within a tolerance).  '#' lines, "end" and keys matching --ignore
(default: meta.*) are skipped; an "error ..." line (the dump stopped on an exception) is reported.  A key an older
build wrote under another name is read under its current one (statedump_rules.RENAMES, e.g. boat.sub.m480 ->
boat.sub.airPressure; WP8_STATEDUMP.md "Renamed keys"), so dumps from before and after a rename compare key by key.

Float rule: |a - b| <= ABS, or |a - b| <= REL * max(|a|, |b|).  Both NaN: equal; infinities: equal only to the
same infinity.  The first matching rule wins: the --tol rules given (in order), then the built-in ones:

    *.pos.*  *.local.*  boat.pos.*  env.worldOffset*   REL 0, ABS 0.001   (scene units of 10 m: 0.01 m)
    *.rec.x  *.rec.z  *.rec.y                          REL 0, ABS 0.01    (metres: 0.01 m)
    *.speed  *.speed.vertical                          REL 1e-4, ABS 0.001
    *                                                  REL 1e-4, ABS 1e-6

Prints every difference (key, both values, the absolute and relative difference), then a summary.  --all
also lists the floats that differ in their bits but are within tolerance.

Sanity rules (TEST_PLAN.md T3, the `fields` list; statedump_rules.py): every key of every dump given (A, and B when
comparing) is checked against its rule, whose limits come from evidence in the 1.4b original: no NaN or infinity,
the ranges and enum sets the original's clamps and data give, cross-field rules (fuel <= capacity, a dead
crewman's hit points, an orthonormal unit matrix, ...), and every key must have a rule.  With A alone the dump is
only checked.  A violation prints a `RULE` line.  --no-rules skips them (a plain compare).

Exit code 0: equal within tolerance and no rule broken; 1: a difference, a missing key, an error line or a rule
violation; 2: a file could not be read.
"""
import argparse
import fnmatch
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import statedump_rules  # noqa: E402

DEFAULT_RULES = [
    (('*.pos.*', '*.local.*', 'boat.pos.*', 'env.worldOffset*'), 0.0, 0.001),
    (('*.rec.x', '*.rec.z', '*.rec.y'), 0.0, 0.01),
    (('*.speed', '*.speed.vertical'), 1e-4, 0.001),
    (('*',), 1e-4, 1e-6),
]
DISCRETE = set('iubs')


def unescape(text):
    r"""The value of a "..." string field (\\, \" and \xNN)."""
    if len(text) < 2 or text[0] != '"' or text[-1] != '"':
        return text
    s, out, i = text[1:-1], [], 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            if s[i + 1] == 'x' and i + 4 <= len(s):
                out.append(chr(int(s[i + 2:i + 4], 16)))
                i += 4
                continue
            out.append(s[i + 1])
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def parse(path, rename=True, renamed=None):
    """{key: (type, value, text, line)} in file order, plus the list of error lines.  rename: the keys an older build
    wrote under another name get their current one (statedump_rules.RENAMES); renamed, a list: gets (old, new)."""
    entries, errors, seen = {}, [], {}
    with open(path, encoding='latin-1') as f:
        for no, line in enumerate(f, 1):
            line = line.rstrip('\r\n')
            if not line or line.startswith('#') or line == 'end':
                continue
            if line.startswith('error'):
                errors.append('%s:%d: %s' % (path, no, line))
                continue
            parts = line.split(' ', 2)
            if len(parts) < 3:
                errors.append('%s:%d: malformed line %r' % (path, no, line))
                continue
            key, typ, rest = parts
            if rename:
                new = statedump_rules.rename_key(key)
                if new != key and renamed is not None:
                    renamed.append((key, new))
                key = new
            n = seen.get(key, 0)
            seen[key] = n + 1
            if n:
                key = '%s#%d' % (key, n)        # a key that occurs twice (raw ini entries)
            if typ == 's':
                value = unescape(rest)
            elif typ in 'fd':
                bits = rest.rsplit(' ', 1)[-1]
                raw = int(bits, 16)
                value = struct.unpack('<f', struct.pack('<I', raw))[0] if typ == 'f' else \
                    struct.unpack('<d', struct.pack('<Q', raw))[0]
            elif typ == 'u':
                value = int(rest, 16)
            else:
                value = int(rest)
            entries[key] = (typ, value, rest, no)
    return entries, errors


def rule_for(key, rules):
    for globs, rel, ab in rules:
        if any(fnmatch.fnmatchcase(key, g) for g in globs):
            return rel, ab
    return 1e-4, 1e-6


def float_equal(a, b, rel, ab):
    if math.isnan(a) or math.isnan(b):
        return math.isnan(a) and math.isnan(b)
    if math.isinf(a) or math.isinf(b):
        return a == b
    d = abs(a - b)
    return d <= ab or d <= rel * max(abs(a), abs(b))


def compare(a, b, rules, ignore, show_all=False, out=None, limit=0):
    """Returns (number of differences, number of floats within tolerance but not bit-equal)."""
    out = out or sys.stdout
    keys = list(a) + [k for k in b if k not in a]
    diffs = near = 0
    printed = 0

    def emit(text):
        nonlocal printed
        printed += 1
        if not limit or printed <= limit:
            out.write(text + '\n')

    for k in keys:
        if any(fnmatch.fnmatchcase(k, g) for g in ignore):
            continue
        if k not in a or k not in b:
            diffs += 1
            emit('MISSING %s: only in %s (%s)' % (k, 'B' if k not in a else 'A', (a.get(k) or b.get(k))[2]))
            continue
        ta, va, xa, _ = a[k]
        tb, vb, xb, _ = b[k]
        if ta != tb:
            diffs += 1
            emit('TYPE    %s: %s %s / %s %s' % (k, ta, xa, tb, xb))
            continue
        if ta in DISCRETE:
            if va != vb:
                diffs += 1
                emit('DIFF    %s: %s / %s' % (k, xa, xb))
            continue
        if xa.rsplit(' ', 1)[-1] == xb.rsplit(' ', 1)[-1]:
            continue                            # the same bits
        rel, ab = rule_for(k, rules)
        d = abs(va - vb) if not (math.isnan(va) or math.isnan(vb)) else float('nan')
        r = d / max(abs(va), abs(vb)) if max(abs(va), abs(vb)) else 0.0
        if float_equal(va, vb, rel, ab):
            near += 1
            if show_all:
                emit('near    %s: %r / %r (abs %.3g, rel %.3g)' % (k, va, vb, d, r))
            continue
        diffs += 1
        emit('DIFF    %s: %r / %r (abs %.3g, rel %.3g; allowed rel %g or abs %g)' % (k, va, vb, d, r, rel, ab))
    if limit and printed > limit:
        out.write('... %d more lines (--max)\n' % (printed - limit))
    return diffs, near


def parse_tol(spec):
    glob, _, val = spec.partition('=')
    rel, _, ab = val.partition(',')
    return ((glob,), float(rel), float(ab or 0.0))


def check_rules(name, entries, out=None, limit=0):
    """Prints the rule violations of one dump; returns their number."""
    out = out or sys.stdout
    v = statedump_rules.check_entries(entries)
    for i, t in enumerate(v):
        if not limit or i < limit:
            out.write('RULE    %s: %s\n' % (name, t))
    if limit and len(v) > limit:
        out.write('... %d more rule violations in %s (--max)\n' % (len(v) - limit, name))
    return len(v)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[1], formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('a')
    ap.add_argument('b', nargs='?')
    ap.add_argument('--tol', action='append', default=[], metavar='GLOB=REL,ABS',
                    help='a tolerance rule for the keys matching GLOB (tried before the built-in rules)')
    ap.add_argument('--ignore', action='append', default=None, metavar='GLOB',
                    help='keys not compared (default: meta.*; give it to replace the default)')
    ap.add_argument('--all', action='store_true', help='also list the floats within tolerance that are not bit-equal')
    ap.add_argument('--max', type=int, default=0, help='print at most N difference lines')
    ap.add_argument('--no-rules', action='store_true', help='do not check the sanity rules (statedump_rules.py)')
    args = ap.parse_args(argv)
    ra, rb = [], []
    try:
        a, ea = parse(args.a, renamed=ra)
        b, eb = parse(args.b, renamed=rb) if args.b else ({}, [])
    except (OSError, ValueError) as e:
        print('cannot read: %s' % e)
        return 2
    for name, r in (('A', ra), ('B', rb)):
        if r:
            print('%s: %d key(s) of an older build renamed (statedump_rules.RENAMES), e.g. %s -> %s'
                  % (name, len(r), r[0][0], r[0][1]))
    nrules = 0
    if not args.no_rules:
        nrules = check_rules('A', a, limit=args.max) + (check_rules('B', b, limit=args.max) if args.b else 0)
    for e in ea + eb:
        print('ERROR   ' + e)
    if not args.b:
        print('summary: %d keys; %d rule violation(s)' % (len(a), nrules))
        return 1 if nrules or ea else 0
    rules = [parse_tol(t) for t in args.tol] + DEFAULT_RULES
    ignore = args.ignore if args.ignore is not None else ['meta.*']
    for name, d in (('A', a), ('B', b)):
        for k in ('meta.compiler', 'meta.run', 'meta.start', 'meta.seconds', 'meta.written'):
            if k in d:
                print('%s %s = %s' % (name, k, d[k][2]))
    diffs, near = compare(a, b, rules, ignore, args.all, limit=args.max)
    floats = sum(1 for k, v in a.items() if v[0] in 'fd' and k in b)
    print('summary: %d keys in A, %d in B; %d differences; %d of %d floats within tolerance but not bit-equal; '
          '%d rule violation(s)' % (len(a), len(b), diffs, near, floats, nrules))
    return 1 if diffs or ea or eb or nrules else 0


if __name__ == '__main__':
    sys.exit(main())
