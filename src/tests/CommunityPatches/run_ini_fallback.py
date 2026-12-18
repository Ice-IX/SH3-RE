r"""run_ini_fallback.py [--vs2022]: every communitypatches.ini option falls back to its documented default when it is
missing, empty or invalid (TEST_PLAN.md T7, the community patches and the modernization).

The specification is generated from the shipped dist/communitypatches.ini (inispec.py: each key's comment ends with
its type, range and "GWX: x, vanilla: y" / "default x"), so a new key without a reader below fails the run.  The
readers (ini_fallback.cpp, the harness) are the game's own code: CommunityPatches::Load ([General] [HSie] [Stiebler]
[Tycho] [Misc]), Stability.cpp ([Stability]), Modernization.cpp + ModCalc.cpp ([Display]), StateDump.cpp, MsgLog.h,
SimIdLog.h, RandLog.cpp, Kernel/LoadTimes.cpp ([Debug]); FtolLog (vs\shared\ftol_compat.cpp) black-box, VS2022 only.

Cases, one file each with every key (General.Enabled in files of its own, since 0 turns the other sections off):
  nofile    no communitypatches.ini: the "vanilla" value
  missing   the file without the key: the default
  empty     "Key=": the default (a text key: empty text; UserFolderName: SH3, as documented)
  garbage   "Key=zzz": the default (a text key takes the text)
  wrongtype a value of another type ("1.5" for an int, "2" for a 1/0 switch, "red" for a colour, one element for a
            list, "640" for a W,H size): the default
  trailing  a [Debug] number followed by text ("60abc"): the default
  low, high one step outside the documented range: clamped to the range (communitypatches.ini.md section 1, ModCalc.h);
            the default where the doc says so (KEEP_DEFAULT: AntiAliasing, a negative SunHaloBrightness)
  valid     a value in range that is not the default: that value (the key is really read)
  comment   that value followed by " ; comment": that value (not for text keys)
  valid-on, valid-yes, double-zero   a 1/0 switch as "on" / "off", "YES" / "False" (that value) and "00" (the default)
Results that differ are failures, except the recorded findings (FINDINGS below: behaviour the user decides on; they
print as FINDING and do not fail the run, TEST_PLAN T7 / the overnight rules).  The teeth check runs the comparison
on the same output with a mutated specification (one key's default changed per reader) and with a key that has no
reader: both must be reported.
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import thistree  # noqa: E402,F401
from cc import SYSTEM_INCLUDES, SYSTEM_LIBS, VC  # noqa: E402
import inispec  # noqa: E402

ROOT = inispec.ROOT
SRC = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
CP = os.path.join(SRC, 'CommunityPatches')
STAB_SWITCH = re.compile(r'^\s*STAB_SWITCH\(\s*(\w+)\s*,\s*([01])\s*\)', re.M)

# the reader(s) of each key; a key of dist/communitypatches.ini that no rule covers fails the run
CP_SECTIONS = ('General', 'HSie', 'Stiebler', 'Tycho', 'Misc')
DEBUG_READERS = {
    'StateDump': ['statedump'], 'StateDumpSeconds': ['statedump'], 'StateDumpPause': ['statedump'],
    'CommandLog': ['statedump'], 'MessageLog': ['messagenet', 'simdata'], 'RandomLog': ['kernel'],
    'FtolLog': ['ftol'], 'LoadTimeLog': ['loadtimes'], 'LateBindingCheck': ['loadtimes'],
}
# readers whose documentation states what an out-of-range value does (clamped); the others may clamp or keep the
# default (both are accepted, the result is printed)
CLAMP_DOCUMENTED = {'cp', 'display'}

# Recorded findings: (key id regex, reader, cases) -> text.  They are reported, not failed (the user decides).
# F1-F5 were decided on 2026-12-16 (docs/modernization/TEST_DECISIONS.md items 1-5) and are now checked as failures:
#   F1  an invalid value of a 1/0 switch ("zzz", "2", "00") keeps the default (StabSwitchValue, Stability/IniValue.h)
#   F2  SimData reads Debug.MessageLog with StabSwitchValue too ("on" turns SimDataIDs.log on)
#   F3  a [Debug] number that is not an unsigned integer ("1.5", "10abc") keeps the default (StabUIntValue)
#   F4  RandomLog is read as unsigned: 0..4294967295 on both toolchains
#   F5  Display.AntiAliasing out of range and a negative Display.SunHaloBrightness keep the default, as the docs now
#       say (KEEP_DEFAULT below)
FINDINGS = []

# out-of-range values whose documented result is the default, not the clamped value: (key id, case)
# (RESOLUTION.md section 3 and communitypatches.ini.md [Display]; TEST_DECISIONS.md item 5)
KEEP_DEFAULT = {('Display.AntiAliasing', 'low'), ('Display.AntiAliasing', 'high'),
                ('Display.SunHaloBrightness', 'low')}


def finding(kid, rd, case):
    for pat, rds, cs, text in FINDINGS:
        if re.match('^(%s)$' % pat, kid) and rd in rds and case in cs:
            return text
    return None


def readers(k):
    if k.section in CP_SECTIONS:
        return ['cp']
    if k.section == 'Stability':
        return ['stab']
    if k.section == 'Display':
        return ['display']
    if k.section == 'Debug' and k.name in DEBUG_READERS:
        return DEBUG_READERS[k.name]
    raise KeyError('%s: no reader known to run_ini_fallback.py (add it to the harness and to readers())' % k.id)


# ---------------------------------------------------------------- extraction of the engine-bound readers
def extract(path, signature, rename=None):
    """The text of the function whose definition starts with `signature` (a regex), braces matched."""
    text = open(path, encoding='latin-1').read()
    m = re.search(signature, text, re.M)
    if not m:
        raise SystemExit('run_ini_fallback: %s not found in %s' % (signature, path))
    i = text.index('{', m.end())
    depth, j, n = 0, i, len(text)
    while j < n:
        c = text[j]
        if c in '"\'':
            q = c
            j += 1
            while text[j] != q:
                j += 2 if text[j] == '\\' else 1
        elif text.startswith('//', j):
            j = text.index('\n', j)
        elif c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                break
        j += 1
    body = text[m.start():j + 1]
    if rename:
        body = body.replace(rename[0], rename[1], 1)
    line = text.count('\n', 0, m.start()) + 1
    return '#line %d "%s"\n%s\n' % (line, path.replace('\\', '/'), body)


def generate(out):
    tpl = open(os.path.join(HERE, 'ini_fallback.cpp'), encoding='utf-8').read()
    j = lambda *p: os.path.join(SRC, *p).replace('\\', '/')     # noqa: E731
    sub = {
        '@STABILITY_CPP@': j('Stability', 'Stability.cpp'),
        '@MODCALC_H@': j('Modernization', 'ModCalc.h'),
        '@CP_H@': j('CommunityPatches', 'CommunityPatches.h'),
        '@EXTRACTED_DISPLAY@': extract(os.path.join(SRC, 'Modernization', 'Modernization.cpp'),
                                       r'^static bool ReadDisplaySection\(\)'),
        '@EXTRACTED_STATEDUMP@': extract(os.path.join(SRC, 'Stability', 'StateDump.cpp'),
                                         r'^bool ParseOnOff\(const char \*s, bool def\)') +
        extract(os.path.join(SRC, 'Stability', 'StateDump.cpp'), r'^void ReadSettings\(\)'),
        '@EXTRACTED_MSGLOG@': extract(os.path.join(SRC, 'MessageNet', 'MsgLog.h'), r'^static int MsgLogOpen\(\)'),
        '@EXTRACTED_SIMIDLOG@': extract(os.path.join(SRC, 'SimData', 'SimIdLog.h'), r'^static void SimIdLogOpen\(\)'),
        '@EXTRACTED_RANDLOG@': extract(os.path.join(SRC, 'Kernel', 'RandLog.cpp'), r'^static void Open\(\)',
                                       ('Open()', 'RandLogOpen()')),
        '@EXTRACTED_LOADTIMES@': extract(os.path.join(SRC, 'Kernel', 'LoadTimes.cpp'),
                                         r'^static void LtReadSettings\(\)'),
    }
    for a, b in sub.items():
        if a not in tpl:
            raise SystemExit('run_ini_fallback: %s missing from ini_fallback.cpp' % a)
        tpl = tpl.replace(a, b)
    path = os.path.join(out, 'ini_fallback_gen.cpp')
    with open(path, 'w', encoding='latin-1', newline='\n') as f:
        f.write(tpl)
    return path


def build(use_vs):
    cfg = json.load(open(os.path.join(CP, 'build.json')))
    flags = cfg['flags'].replace('/c', '').replace('/MD', '/MT').split() + \
        ['/D' + d for d in cfg.get('defines', []) + ['CP_ENABLED', 'MOD_ENABLED', 'STAB_ENABLED']] + ['/EHsc']
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES), LIB=os.pathsep.join(SYSTEM_LIBS),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    out = os.path.join(HERE, 'build', 'ini_fallback')
    cl, extra = os.path.join(VC, 'bin', 'cl.exe'), []
    if use_vs:
        import vs2022
        flags = vs2022.fix_flags(flags)
        env, cl, out = vs2022.tools()['env'], vs2022.cl(), os.path.join(HERE, 'build', ('vs2022_x64' if '--x64' in sys.argv else 'vs2022'), 'ini_fallback')
        os.makedirs(out, exist_ok=True)
        ftol = os.path.join(out, 'ftol_compat.obj')
        r = vs2022.run([cl, '/nologo', '/c', '/O2', '/MT'] + vs2022.compile_flags() +
                       ['/Fo' + ftol, vs2022.vs_toolset.FTOL_COMPAT], out)
        if r.returncode:
            raise SystemExit(r.stdout + r.stderr)
        extra = [ftol]
    shutil.rmtree(out, ignore_errors=True) if not use_vs else None
    os.makedirs(out, exist_ok=True)
    gen = generate(out)
    exe = os.path.join(out, 'ini_fallback.exe')
    srcs = [os.path.join(CP, 'CommunityPatches.cpp'), os.path.join(SRC, 'Modernization', 'ModCalc.cpp')]
    cmd = [cl] + flags + ['/Fo' + out + '\\', '/Fe' + exe, gen] + srcs + extra + ['kernel32.lib', 'user32.lib']
    r = subprocess.run(cmd, env=env, capture_output=True, text=True, cwd=out)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr + '\nini_fallback: BUILD FAILED')
    return exe, out


# ---------------------------------------------------------------- cases
def fmt(v):
    if isinstance(v, float):
        return ('%.6f' % v).rstrip('0').rstrip('.') if v != int(v) else '%d.0' % v
    return str(v)


def step(k):
    """One step outside a range: 1 for ints, a quarter of the span (at least 0.01) for floats."""
    if k.kind in ('int', 'ints'):
        return 1
    return max((k.hi - k.lo) / 4.0, 0.01)


def elems(k, v):
    return ','.join([fmt(v)] * k.count) if k.kind in ('ints', 'floats') else fmt(v)


def valid_value(k):
    d = k.default
    if k.kind == 'bool':
        return '0' if d == '1' else '1'
    if k.kind == 'text':
        return 'Tst' if d != 'Tst' else 'Tst2'
    if k.kind == 'keyword':
        return [c for c in k.choices if c.lower() != d.lower()][0]
    if k.kind == 'size':
        return '800,600' if d != '800,600' else '1280,720'
    if k.kind == 'color':
        return '0x12345678'
    if k.kind == 'colors':
        return ','.join(['0x12345678'] * k.count)
    if k.kind in ('int', 'ints', 'float', 'floats'):
        dv = [inispec.num(x) for x in d.split(',')]
        if k.lo is not None:
            cand = [k.lo, k.hi, (k.lo + k.hi) / 2.0 if k.kind.startswith('float') else (k.lo + k.hi) // 2]
        else:
            cand = [dv[0] + 1]
        for c in cand:
            if any(c != x for x in dv):
                if k.zero_ok and c != 0 and k.lo is not None and c < k.lo:
                    continue
                return elems(k, c)
    raise SystemExit('no valid value for %s' % k.id)


def wrong_type(k):
    return {'bool': '2', 'int': '1.5', 'ints': '1', 'floats': '1', 'float': '1,2', 'color': 'red',
            'colors': '0x11111111', 'keyword': '1', 'size': '640'}.get(k.kind)


def out_of_range(k, side):
    if k.lo is None or k.kind not in ('int', 'ints', 'float', 'floats', 'size'):
        return None, None
    if k.kind == 'size':
        if side == 'low':
            return '%d,%d' % (k.lo - 1, k.lo2 - 1), '%d,%d' % (k.lo, k.lo2)
        return '%d,%d' % (k.hi + 1, k.hi2 + 1), '%d,%d' % (k.hi, k.hi2)
    if side == 'low':
        if k.zero_ok:
            v = 1 if k.lo > 1 else None         # the gap between 0 and the range
            return (elems(k, v), elems(k, k.lo)) if v is not None else (None, None)
        if k.lo == 0 and k.section == 'Debug':
            v = -1
        else:
            v = k.lo - step(k)
        return elems(k, v), elems(k, k.lo)
    v = k.hi + step(k)
    return elems(k, v), elems(k, k.hi)


def vanilla_of(k):
    m = re.search(r'^.*GWX: .*?, vanilla: (.*)$', k.comment)
    if not m:
        return k.default        # [Stability]: on without the file too (the default)
    v = m.group(1).strip()
    if v.startswith('the same'):
        return k.default
    return inispec.expand(v)


def cases(spec):
    """[(case name, {key id: text or None (absent)}, {key id: expected or a list of acceptable values}, reason)]"""
    out = []
    def add(name, per_key):
        vals, exp = {}, {}
        for k in spec:
            r = per_key(k)
            if r is None:
                continue
            vals[k.id], exp[k.id] = r
        out.append((name, vals, exp))
    add('nofile', lambda k: (None, vanilla_of(k)))
    add('missing', lambda k: (None, k.default))
    add('empty', lambda k: ('', 'SH3' if k.id == 'Misc.UserFolderName' else
                                '' if k.kind == 'text' else k.default))
    add('garbage', lambda k: ('zzz', 'zzz' if k.kind == 'text' else k.default))
    add('wrongtype', lambda k: (wrong_type(k), k.default) if wrong_type(k) else None)
    for side in ('low', 'high'):
        def f(k, side=side):
            v, clamped = out_of_range(k, side)
            if v is None:
                return None
            if (k.id, side) in KEEP_DEFAULT:
                return v, k.default
            accept = [clamped] if set(readers(k)) & CLAMP_DOCUMENTED else [clamped, k.default]
            return v, accept
        add(side, f)
    add('valid', lambda k: (valid_value(k), valid_value(k)))
    # a [Debug] number with trailing text: the default (TEST_DECISIONS.md item 3; atoi took the leading digits)
    add('trailing', lambda k: (valid_value(k) + 'abc', k.default) if k.section == 'Debug' and k.kind == 'int'
        else None)
    add('comment', lambda k: (valid_value(k) + ' ; comment', valid_value(k)) if k.kind != 'text' else None)
    add('badfolder', lambda k: ('a\\b', 'SH3') if k.id == 'Misc.UserFolderName' else None)
    # a switch's documented spellings (1/0, true/false, on/off, yes/no: communitypatches.ini.md section 1)
    add('valid-on', lambda k: ('on' if k.default == '0' else 'off', '1' if k.default == '0' else '0')
        if k.kind == 'bool' else None)
    add('valid-yes', lambda k: ('YES' if k.default == '0' else 'False', '1' if k.default == '0' else '0')
        if k.kind == 'bool' else None)
    # not a 1/0 spelling: the default (TEST_DECISIONS.md item 1; until 2026-12-16 any of these turned a switch on)
    add('double-zero', lambda k: ('00', k.default) if k.kind == 'bool' else None)
    return out


def write_ini(path, spec, vals, only=None):
    secs = {}
    for k in spec:
        secs.setdefault(k.section, [])
        if k.id in vals and vals[k.id] is not None and (only is None or k.id in only):
            secs[k.section].append('%s=%s' % (k.name, vals[k.id]))
    with open(path, 'w', encoding='latin-1', newline='\r\n') as f:
        for s, lines in secs.items():
            f.write('[%s]\n' % s)
            for line in lines:
                f.write(line + '\n')


def run_harness(exe, stablist, ini_text_writer):
    d = os.path.dirname(exe)
    ini = os.path.join(d, 'communitypatches.ini')
    if os.path.exists(ini):
        os.remove(ini)
    if ini_text_writer:
        ini_text_writer(ini)
    r = subprocess.run([exe, stablist], capture_output=True, text=True, cwd=d)
    if r.returncode:
        raise SystemExit('harness failed: %s' % (r.stdout + r.stderr))
    res, meta = {}, []
    for line in r.stdout.splitlines():
        if line.startswith('@'):
            meta.append(line)
            continue
        m = re.match(r'^(\w+\.\w+)@(\w+)=(.*)$', line)
        if m:
            res[(m.group(1), m.group(2))] = m.group(3)
    return res, meta


def same(k, got, want):
    if got is None:
        return False
    if k.kind == 'text':
        return got == want
    if k.kind == 'keyword':
        return got.lower() == want.lower()
    if k.kind == 'size':
        return got.replace(' ', '') == want.replace(' ', '')
    g, w = got.split(','), want.split(',')
    if len(g) != len(w):
        return False
    for a, b in zip(g, w):
        a, b = inispec.num(a), inispec.num(b)
        if k.kind in ('color', 'colors'):
            if (a & 0xffffffff) != (b & 0xffffffff):
                return False
        elif abs(float(a) - float(b)) > 1e-6 * max(1.0, abs(float(b))):
            return False
    return True


def compare(spec, results, report):
    """results: {case: {(key id, reader): value}}.  Calls report(kind, text) for each failure / finding / note."""
    bad = 0
    for name, vals, exp in results['cases']:
        res = results[name]
        for k in spec:
            if k.id not in exp:
                continue
            for rd in readers(k):
                if rd == 'ftol':
                    continue        # black-box, below
                got = res.get((k.id, rd))
                want = exp[k.id]
                ok = any(same(k, got, w) for w in want) if isinstance(want, list) else same(k, got, want)
                if ok:
                    if isinstance(want, list) and len(want) > 1 and not same(k, got, want[0]):
                        report('note', '%s@%s %s: %r -> %s (the default; the doc states no out-of-range rule)' %
                               (k.id, rd, name, vals.get(k.id), got))
                    continue
                text = '%s@%s %s: %r -> %r, documented %r' % (k.id, rd, name, vals.get(k.id), got, want)
                f = finding(k.id, rd, name)
                if f:
                    report('finding', text + ' -- ' + f)
                else:
                    report('fail', text)
                    bad += 1
    return bad


def code_switch_defaults():
    found = {}
    for d, _, files in os.walk(SRC):
        for f in files:
            if f.lower().endswith(('.cpp', '.c', '.h', '.hpp', '.inl')):
                text = open(os.path.join(d, f), encoding='latin-1').read()
                if 'STAB_SWITCH' in text:
                    for m in STAB_SWITCH.finditer(text):
                        found.setdefault(m.group(1), int(m.group(2)))
    found.pop('Name', None)
    return found


def main(argv=()):
    use_vs = '--vs2022' in argv
    spec = inispec.keys()
    fails = []
    for k in spec:
        if k.problems or k.kind is None:
            fails.append('%s: the comment in dist/communitypatches.ini states no type / default: %s' % (k.id, k.problems))
        try:
            readers(k)
        except KeyError as e:
            fails.append(str(e))
    if fails:
        print('\n'.join('FAIL ' + f for f in fails))
        return 1
    exe, out = build(use_vs)
    sw = code_switch_defaults()
    stablist = os.path.join(out, 'stab_switches.txt')
    with open(stablist, 'w', newline='\n') as f:
        for k in spec:
            if k.section == 'Stability' and k.name != 'Enabled':
                if k.name not in sw:
                    fails.append('Stability.%s: no STAB_SWITCH in the sources' % k.name)
                    continue
                f.write('%s %d\n' % (k.name, sw[k.name]))
                if str(sw[k.name]) != k.default:
                    fails.append('Stability.%s: STAB_SWITCH default %d, documented %s' % (k.name, sw[k.name], k.default))

    enabled = [k for k in spec if k.id == 'General.Enabled']
    others = [k for k in spec if k.id != 'General.Enabled']
    results = {'cases': cases(spec)}
    metas = {}
    for name, vals, exp in results['cases']:
        res = {}
        for group in (others, enabled):
            ids = set(k.id for k in group)
            writer = None if name == 'nofile' else (lambda p, ids=ids: write_ini(p, spec, vals, ids))
            r, meta = run_harness(exe, stablist, writer)
            metas[(name, len(group))] = meta
            res.update({key: v for key, v in r.items() if key[0] in ids})
        results[name] = res

    # every option of the loader's table is a key of the shipped file, and the table states its documented values
    cpdesc = {}
    for line in metas[('missing', len(others))]:
        m = re.match(r'^@cpdesc\.(\w+\.\w+)=(\d+)\|(\d+)\|([^|]+)\|([^|]+)\|(.*)$', line)
        if m:
            cpdesc[m.group(1)] = m.groups()[1:]
    byid = {k.id: k for k in spec}
    for kid, (typ, cnt, lo, hi, gwx) in sorted(cpdesc.items()):
        k = byid.get(kid)
        if not k:
            fails.append('%s: in the loader table, not in dist/communitypatches.ini' % kid)
            continue
        lo, hi = float(lo), float(hi)
        if lo <= hi and k.lo is not None and (abs(lo - k.lo) > 1e-6 or abs(hi - k.hi) > 1e-6):
            fails.append('%s: loader range %g..%g, documented %s..%s' % (kid, lo, hi, k.lo, k.hi))
        if lo <= hi and k.lo is None:
            fails.append('%s: loader clamps to %g..%g, the doc states no range' % (kid, lo, hi))
        if lo > hi and k.lo is not None:
            fails.append('%s: documented range %s..%s, the loader has none' % (kid, k.lo, k.hi))
    for k in spec:
        if 'cp' in readers(k) and k.id not in cpdesc:
            fails.append('%s: documented, not in the loader table' % k.id)

    counts = {'fail': 0, 'finding': 0, 'note': 0}

    def report(kind, text):
        counts[kind] += 1
        print('%s %s' % ({'fail': 'FAIL', 'finding': 'FINDING', 'note': 'note'}[kind], text))
    compare(spec, results, report)
    for f in fails:
        report('fail', f)

    # FtolLog: black-box, VS2022 x86 only (the VC7.1 build has no such code: communitypatches.ini.md [Debug]; on x64
    # ftol_compat.cpp is empty: the casts are the compiler's, there is nothing to log)
    if use_vs and '--x64' in sys.argv:
        print('note Debug.FtolLog: VS2022 x86 images only (vs\\shared\\ftol_compat.cpp is x86 code); not on x64')
    elif use_vs:
        d = os.path.dirname(exe)
        log = os.path.join(d, 'FtolLog.log')
        for text, want in ((None, 0), ('', 0), ('zzz', 0), ('2', 0), ('00', 0), ('0', 0), ('1', 1), ('on', 1),
                           ('off', 0), ('1 ; comment', 1), ('true', 1), ('YES', 1), ('no', 0)):
            if os.path.exists(log):
                os.remove(log)
            ini = os.path.join(d, 'communitypatches.ini')
            if os.path.exists(ini):
                os.remove(ini)
            if text is not None:
                with open(ini, 'w', newline='\r\n') as f:
                    f.write('[Debug]\nFtolLog=%s\n' % text)
            subprocess.run([exe, 'ftol'], capture_output=True, text=True, cwd=d)
            got = 1 if os.path.exists(log) else 0
            if got != want:
                report('fail', 'Debug.FtolLog@ftol %r -> %d, documented %d' % (text, got, want))
        if os.path.exists(log):
            os.remove(log)
    else:
        print('note Debug.FtolLog: VS2022 images only (vs\\shared\\ftol_compat.cpp); tested by --vs2022')

    # teeth: a mutated specification (one key's documented default changed, per reader) must be reported, and a key
    # without a reader must be refused
    teeth_bad = 0
    seen = set()
    for k in spec:
        for rd in readers(k):
            if rd in seen or rd == 'ftol':
                continue
            seen.add(rd)
            import copy
            mspec = [copy.copy(x) for x in spec]
            mk = [x for x in mspec if x.id == k.id][0]
            mk.default = valid_value(k)     # pretend the documented default were another valid value
            mres = dict(results)
            mres['cases'] = [c for c in cases(mspec) if c[0] == 'missing']
            hits = []
            compare(mspec, mres, lambda kind, text, hits=hits: hits.append(kind))
            if 'fail' not in hits:
                teeth_bad += 1
                print('FAIL teeth: a changed default of %s (%s) was not detected' % (k.id, rd))
    try:
        readers(inispec.Key('Debug', 'NoSuchKey', '0', ''))
        teeth_bad += 1
        print('FAIL teeth: a key without a reader was accepted')
    except KeyError:
        pass
    print('teeth: %d readers, a changed default detected for each; a key without a reader refused' % len(seen))

    nkeys = len(spec)
    nchecks = sum(len(e) for _, _, e in results['cases'])
    print('ini_fallback: %d keys, %d cases, %d key checks: %d failed, %d findings, %d notes%s' % (
        nkeys, len(results['cases']), nchecks, counts['fail'], counts['finding'], counts['note'],
        '' if not teeth_bad else ', teeth FAILED'))
    for k in ('nofile', 'missing'):
        print('  %s: loader result %s' % (k, [m for m in metas[(k, len(others))] if m.startswith('@cp.result')]))
    return 1 if counts['fail'] or teeth_bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
