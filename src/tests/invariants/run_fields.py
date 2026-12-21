r"""run_fields.py [--write-fixtures] [--status]: the sanity rules of the StateDump fields (TEST_PLAN.md T3, the
`fields` list; re/tools/statedump_rules.py) and their teeth.

Checks, on the fixture dumps in fixtures\ (written in StateDump.cpp's format: `<key> <type> <value> [<hex bits>]`):
 1. statedump_sane.txt (a world dump with every key StateDump writes: a loose unit with its 3D object and hull, a
    group member, an empty unit slot, two crewmen) and statedump_ini_sane.txt (the ini dump) break no rule;
 2. coverage: every field id of statedump_rules.KEYS matches a key of the fixtures, every full key StateDump.cpp
    writes (its Put*("...") literals) has a rule, every name of its K / KI / name tables occurs in the fixtures;
 3. teeth, per rule: for every field with a limit, the sane dump with that field forced out of range (below its
    lower bound, above its upper bound, outside its set, NaN for a finite float) must be reported, naming the key;
    every cross-field rule likewise (fuel above the capacity, a dead crewman's hit points, a non-orthonormal unit
    matrix, an invalid date, ...);
 4. the committed bad fixtures (fixtures\statedump_bad_*.txt) must fail statedump_compare.py --check-style runs
    (exit 1) and the sane one must pass (exit 0), as a user's run would see them;
 5. the renamed keys (statedump_rules.RENAMES): the sane world dump written with the old keys (as a build before
    the rename wrote it) compares with the sane one with no difference through statedump_compare.py, and does
    differ when it is read without the map (teeth); every new key has a rule, no old key has one.
--write-fixtures regenerates the two sane fixtures from the rules (sane values, the overrides below).
--status rewrites src\tests\invariants\status\fields.tsv from the rules.
Exit status 0 = all checks passed.  Pure Python, no build (run_all row mode 'both').
"""
import io
import math
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TOOLS = os.path.join(REPO, 're', 'tools')
sys.path.insert(0, TOOLS)
import statedump_compare as sc  # noqa: E402
import statedump_rules as sr  # noqa: E402

FIX = os.path.join(HERE, 'fixtures')
SANE = os.path.join(FIX, 'statedump_sane.txt')
SANE_INI = os.path.join(FIX, 'statedump_ini_sane.txt')
STATEDUMP_CPP = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'Stability', 'StateDump.cpp')
STATUS = os.path.join(HERE, 'status', 'fields.tsv')

# the key types StateDump.cpp writes where the rule allows several (FIN = 'fd')
DOUBLES = re.compile(r'^(run\.time|unit\..*\.(rec\.x|rec\.z|heading|speed|speed\.vertical)|boat\.sub\.(fuel|fuelCapacity|'
                     r'battery|batteryCapacity)|env\.envsim\.(lon|lat))$')
# sane values that the generic choice would not give (cross rules, exact constants)
OVERRIDES = {
    'meta.seconds': 60, 'run.time': 60.0, 'mission.date': 19410615, 'mission.time': 1230,
    'env.time.year': 1941, 'env.time.month': 6, 'env.time.day': 15, 'env.envsim.date.year': 1941,
    'unit.L0.m00': 1.0, 'unit.L0.m11': 1.0, 'unit.L0.m22': 1.0, 'unit.G0.0.m00': 1.0, 'unit.G0.0.m11': 1.0,
    'unit.G0.0.m22': 1.0, 'unit.L0.hull.max': 120.0, 'unit.L0.hull.value': 80.0,
    'boat.sub.fuelCapacity': 1000.0, 'boat.sub.fuel': 400.0, 'boat.sub.batteryCapacity': 500.0,
    'boat.sub.battery': 250.0, 'crew0.health': 0, 'crew1.health': 2, 'crew1.hitPoints': -1.0,
    'env.envsim.minWind': struct.unpack('<f', struct.pack('<f', 0.45))[0],
}
STRINGS = {'meta.format': 'statedump 1', 'meta.compiler': 'VC7.1 (MSVCR71)', 'meta.modes': 'cp mod stab',
           'meta.written': '2026-12-15 03:00:00', 'meta.start': 'load', 'meta.ini': 'C:\\Game\\communitypatches.ini'}     # fixed-path-ok (test data)
# a concrete key for each id with a pattern
CONCRETE = {
    'unit.*.': ['unit.L0.', 'unit.G0.0.'], 'crew*.': ['crew0.', 'crew1.'],
}


def concrete_keys(kid):
    if kid.startswith('unit.*.'):
        rest = kid[len('unit.*.'):]
        if rest == 'present':
            return ['unit.L1.present']
        if rest.startswith(('obj.', 'pos.', 'local.', 'm', 'heading', 'speed', 'hull.')) and rest != 'obj':
            if rest.startswith('hull.'):
                return ['unit.L0.' + rest]
            return ['unit.L0.' + rest, 'unit.G0.0.' + rest]
        return ['unit.L0.' + rest, 'unit.G0.0.' + rest]
    if kid.startswith('crew*.'):
        return ['crew0.' + kid[6:], 'crew1.' + kid[6:]]
    if kid.endswith('[*]'):
        return [kid[:-3] + '[0]']
    if kid == 'cp.*':
        return ['cp.General.Enabled']
    if kid == 'Stability.*.switch':
        return ['Stability.FixCalendarLeapDay.switch']
    if kid == 'Stability.*':
        return ['Stability.FixCalendarLeapDay']
    if kid == 'Display.*':
        return ['Display.Width']
    if kid == 'raw.*':
        return ['raw.Debug.StateDump']
    return [kid]


def key_type(key, rule):
    if len(rule['types']) == 1:
        return rule['types']
    if rule['types'] == 'fd':
        return 'd' if DOUBLES.match(key) else 'f'
    return rule['types'][0]


def sane_value(key, rule):
    if key in OVERRIDES:
        return OVERRIDES[key]
    typ = key_type(key, rule)
    if typ == 's':
        if rule['enum']:
            return sorted(rule['enum'])[0]
        return STRINGS.get(key, 'x')
    if rule['bits_int']:
        return sorted(rule['enum'])[0]
    if rule['enum'] is not None:
        return sorted(rule['enum'])[0]
    lo, hi = rule['lo'], rule['hi']
    if lo is not None and hi is not None:
        v = (lo + hi) / 2.0
    elif lo is not None:
        v = lo + 1
    elif hi is not None:
        v = hi - 1
    else:
        v = 1
    if typ in 'iub' or rule['integer']:
        v = int(math.floor(v))
    return v


def fmt(key, typ, v, bits_int=False):
    if typ == 's':
        esc = ''.join('\\%s' % c if c in '"\\' else (c if 0x20 <= ord(c) < 0x7f else '\\x%02x' % ord(c)) for c in v)
        return '%s s "%s"' % (key, esc)
    if typ == 'i':
        return '%s i %d' % (key, v)
    if typ == 'u':
        return '%s u 0x%08x' % (key, v & 0xffffffff)
    if typ == 'b':
        return '%s b %d' % (key, v)
    if typ == 'f':
        if bits_int:
            bits = v & 0xffffffff
            f = struct.unpack('<f', struct.pack('<I', bits))[0]
        else:
            bits = struct.unpack('<I', struct.pack('<f', v))[0]
            f = struct.unpack('<f', struct.pack('<I', bits))[0]
        return '%s f %.9g 0x%08x' % (key, f, bits)
    if typ == 'd':
        bits = struct.unpack('<Q', struct.pack('<d', v))[0]
        return '%s d %.17g 0x%016x' % (key, v, bits)
    raise ValueError(typ)


def ini_ids():
    return [k for k, _ in sr.INI]


def world_ids():
    return [k for k, _ in sr.WORLD]


def sane_lines(ids):
    lines = ['# SH3 state dump (communitypatches.ini [Debug] StateDump; docs/modernization/WP8_STATEDUMP.md)',
             '# fixture of src/tests/invariants/run_fields.py: every key with a sane value (not a game run)']
    for kid in ids:
        rule = sr.RULES[kid]
        for key in concrete_keys(kid):
            if key == 'unit.L1.present':
                lines.append(fmt(key, 'b', 0))
                continue
            typ = key_type(key, rule)
            lines.append(fmt(key, typ, sane_value(key, rule), rule['bits_int']))
    lines.append('end')
    return lines


def write_fixtures():
    os.makedirs(FIX, exist_ok=True)
    for path, ids in ((SANE, world_ids()), (SANE_INI, ini_ids())):
        with open(path, 'w', encoding='latin-1', newline='\n') as f:
            f.write('\n'.join(sane_lines(ids)) + '\n')
        print('wrote %s' % os.path.relpath(path, REPO))


def parse_lines(lines):
    path = os.path.join(HERE, 'build', 'tmp_dump.txt')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='latin-1', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    return sc.parse(path)


def bad_values(key, rule):
    """[(description, value)] out of the rule's range, of the key's type."""
    typ = key_type(key, rule)
    out = []
    if rule['enum'] is not None:
        if typ == 's':
            out.append(('outside the set', 'bogus'))
        else:
            out.append(('outside the set', max(rule['enum']) + 7))
    if rule['lo'] is not None:
        lo = rule['lo']
        out.append(('below the lower bound', lo if rule['lo_open'] else lo - max(1.0, abs(lo) * 0.5)))
    if rule['hi'] is not None:
        hi = rule['hi']
        out.append(('above the upper bound', hi if rule['hi_open'] else hi + max(1.0, abs(hi) * 0.5)))
    if rule['integer']:
        base = sane_value(key, rule)
        out.append(('not a whole number', base + 0.5))
    if typ in 'fd' and rule['finite'] and not rule['bits_int']:
        out.append(('NaN', float('nan')))
        out.append(('infinity', float('inf')))
    if typ in 'iu' and not rule['bits_int']:
        out = [(d, int(math.floor(v)) if v == v and abs(v) != float('inf') else v) for d, v in out]
        out = [(d, v) for d, v in out if isinstance(v, int)]
        if rule['lo'] is not None and rule['lo_open']:
            out = [(d, v) for d, v in out]
    if rule['bits_int']:
        out = [(d, int(v)) for d, v in out]
    return out


CROSS = [
    ('fuel above its capacity', {'boat.sub.fuel': 1000.5}),
    ('battery above its capacity', {'boat.sub.battery': 600.0}),
    ('hull value above the maximum', {'unit.L0.hull.value': 130.0}),
    ('a dead crewman with hit points', {'crew1.hitPoints': 5.0}),
    ('a non-orthonormal matrix', {'unit.L0.m00': 0.9}),
    ('a matrix with a sheared row', {'unit.G0.0.m01': 0.5}),
    ('31 June', {'env.time.day': 31}),
    ('29 February 1941', {'env.time.month': 2, 'env.time.day': 29}),
    ('a waypoint past the count', {'unit.L0.waypoint': 5, 'unit.L0.waypoints': 3}),
    ('the dump before the time', {'run.time': 50.0}),
    ('fog start after its end', {'env.fog.above.start': 0.8, 'env.fog.above.end': 0.5}),
    ('an invalid mission date', {'mission.date': 19411315}),
    ('an invalid mission time', {'mission.time': 1275}),
]


def mutate(lines, changes):
    """The lines with the given keys' values replaced (same type)."""
    out = []
    for line in lines:
        key = line.split(' ', 1)[0]
        if key in changes:
            typ = line.split(' ')[1]
            rule = sr.RULES[sr.key_id(key)]
            line = fmt(key, typ, changes[key], rule['bits_int'])
        out.append(line)
    return out


def old_key(key):
    """The key a build before statedump_rules.RENAMES wrote for this one (the map backwards; '#n' kept)."""
    base, sep, n = key.partition('#')
    for old, new in sr.RENAMES.items():
        if new.startswith('unit.*.'):
            m = re.match(r'^(unit\.(?:L\d+|G\d+\.\d+)\.)(.*)$', base)
            if m and m.group(2) == new[len('unit.*.'):]:
                return m.group(1) + old[len('unit.*.'):] + sep + n
        elif base == new:
            return old + sep + n
    return key


def renamed_keys(world, fails):
    """Check 5: the sane dump with the old keys against the sane dump."""
    old = []
    for line in world:
        key, sp, rest = line.partition(' ')
        old.append(old_key(key) + sp + rest)
    n = sum(1 for a, b in zip(old, world) if a != b)
    if not n:
        fails.append('renames: the sane fixture has no key of statedump_rules.RENAMES')
    for o, nk in sr.RENAMES.items():
        if sr.key_id(nk.replace('unit.*.', 'unit.L0.')) is None:
            fails.append('renames: the new key %s has no rule' % nk)
        if sr.key_id(o.replace('unit.*.', 'unit.L0.')) is not None:
            fails.append('renames: the old key %s still has a rule (a current name)' % o)
    path = os.path.join(HERE, 'build', 'tmp_dump_oldkeys.txt')
    with open(path, 'w', encoding='latin-1', newline='\n') as f:
        f.write('\n'.join(old) + '\n')
    r = subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'statedump_compare.py'), path, SANE],
                       capture_output=True, text=True)
    if r.returncode != 0 or ' 0 differences' not in r.stdout or 'renamed' not in r.stdout:
        fails.append('renames: old-key sane dump against the sane one: exit %d\n%s' % (r.returncode, r.stdout[-800:]))
    a, _ = sc.parse(path, rename=False)
    b, _ = sc.parse(SANE)
    diffs, _ = sc.compare(a, b, sc.DEFAULT_RULES, ['meta.*'], out=io.StringIO())
    if diffs != 2 * n:
        fails.append('renames (teeth): without the map %d differences, expected %d' % (diffs, 2 * n))
    print('renames: %d old keys in the old-key dump, %d map entries' % (n, len(sr.RENAMES)))


def literal_names():
    """The key names StateDump.cpp writes: the literals of Put*("...") and the suffixes of K(p, "...") / KI."""
    text = open(STATEDUMP_CPP, encoding='latin-1').read()
    full = set(re.findall(r'Put[SIUBFD]\("([^"%]+)"', text))
    suffix = set(re.findall(r'\bKI?\(\s*\w+\s*,\s*"([^"]+)"', text))
    suffix |= set(re.findall(r'\bKI?\(\s*"([^"]+)"\s*,\s*"([^"]+)"', text) and
                  ['%s.%s' % m for m in re.findall(r'\bKI?\(\s*"([^"]+)"\s*,\s*"([^"]+)"', text)])
    arrays = set()
    for block in re.findall(r'static const char \*const k\w+\[\w*\] = \{([^}]*)\}', text):
        arrays |= set(re.findall(r'"([^"]+)"', block))
    return full, suffix, arrays


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if '--write-fixtures' in argv:
        write_fixtures()
    if '--status' in argv:
        rows = sr.status_rows('re/tools/statedump_rules.py; src/tests/invariants/run_fields.py (teeth)')
        os.makedirs(os.path.dirname(STATUS), exist_ok=True)
        with open(STATUS, 'w', encoding='utf-8', newline='\n') as f:
            f.write('id\tstatus\twhere\tnote\n')
            for r in rows:
                f.write('\t'.join(r) + '\n')
        print('wrote %s (%d rows)' % (os.path.relpath(STATUS, REPO), len(rows)))
    fails = []
    world = open(SANE, encoding='latin-1').read().splitlines()
    ini = open(SANE_INI, encoding='latin-1').read().splitlines()
    # 1. the sane fixtures
    for name, lines in (('statedump_sane.txt', world), ('statedump_ini_sane.txt', ini)):
        ent, err = parse_lines(lines)
        v = sr.check_entries(ent) + err
        for t in v:
            fails.append('%s: %s' % (name, t))
        print('sane %-24s %4d keys, %d violation(s)' % (name, len(ent), len(v)))
    # 2. coverage
    went, _ = parse_lines(world)
    ient, _ = parse_lines(ini)
    keys = list(went) + list(ient)
    matched = {sr.key_id(k) for k in keys}
    for kid in sr.KEYS:
        if kid not in matched:
            fails.append('coverage: field id %s has no key in the fixtures' % kid)
    full, suffix, arrays = literal_names()
    allkeys = set(keys)
    for lit in sorted(full):
        if sr.key_id(lit) is None and not any(k.startswith(lit + '[') for k in allkeys):
            fails.append('coverage: StateDump.cpp writes %r, which no rule covers' % lit)
    for lit in sorted(suffix | arrays):
        if not any(k.endswith('.' + lit) or ('.' + lit + '.') in k or k.endswith('.' + lit + ']') or
                   re.search(r'\.%s\[\d+\]$' % re.escape(lit), k) or lit in k for k in allkeys):
            fails.append('coverage: StateDump.cpp key name %r not in the fixtures' % lit)
    print('coverage: %d field ids, %d fixture keys, %d literal names checked' % (len(sr.KEYS), len(keys),
                                                                               len(full | suffix | arrays)))
    # 3. teeth: every bounded field forced out of range, every cross rule broken
    nt = nbit = 0
    for lines, name in ((world, 'world'), (ini, 'ini')):
        for line in lines:
            if line.startswith('#') or line == 'end':
                continue
            key = line.split(' ', 1)[0]
            rule = sr.RULES[sr.key_id(key)]
            if rule['status'] != 'invariant':
                continue
            for desc, val in bad_values(key, rule):
                nt += 1
                ent, _ = parse_lines(mutate(lines, {key: val}))
                v = sr.check_entries(ent)
                if not any(t.startswith(key + ':') or (key + ' ') in t or key in t for t in v):
                    fails.append('teeth: %s %s (%r) not reported' % (key, desc, val))
                else:
                    nbit += 1
    for desc, changes in CROSS:
        nt += 1
        ent, _ = parse_lines(mutate(world, changes))
        v = sr.check_entries(ent)
        if not v:
            fails.append('teeth: cross rule "%s" not reported' % desc)
        else:
            nbit += 1
    print('teeth: %d of %d bad variants reported' % (nbit, nt))
    # 4. the command line on the committed fixtures
    tool = os.path.join(TOOLS, 'statedump_compare.py')
    runs = [(SANE, 0), (SANE_INI, 0)] + [(os.path.join(FIX, f), 1) for f in sorted(os.listdir(FIX))
                                          if f.startswith('statedump_bad_')]
    for path, want in runs:
        r = subprocess.run([sys.executable, '-I', tool, path], capture_output=True, text=True)
        if r.returncode != want:
            fails.append('statedump_compare.py %s: exit %d, expected %d\n%s' % (os.path.basename(path), r.returncode,
                                                                                want, r.stdout[-800:]))
    r = subprocess.run([sys.executable, '-I', tool, SANE, SANE], capture_output=True, text=True)
    if r.returncode != 0:
        fails.append('statedump_compare.py sane sane: exit %d\n%s' % (r.returncode, r.stdout[-800:]))
    print('command line: %d fixture runs' % (len(runs) + 1))
    # 5. the renamed keys
    renamed_keys(world, fails)
    for f in fails:
        print('FAIL ' + f)
    print('RESULT: %s' % ('PASS' if not fails else 'FAIL (%d)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
