"""Summarise reconstruction progress from re/progress/<image>/**/*.json.

Also cross-checks that every symbol bound or inferred by different TUs agrees
on its address (a mismatch means one of the TUs mis-named something).

Usage: progress.py [IMAGE]        (IMAGE: a re/progress subdirectory, default sh3exe)

Core pipeline tool.  Prints one line per TU, the TOTAL line, the matches that rely on a
large FITTED device (tools/data/pinned_matches/<image>.json), the "BUILT FROM SOURCE" share
from the last relink's E:\\SH3\\build\\relink\\<image>\\hybrid_coverage.json (if present), and
CONFLICT / ALIAS lines.  Exit status 1 on any CONFLICT.  Paths are fixed (no environment).

Which reports count (select_reports, 2026-11-20; docs/dll-rebuild/QUESTIONS.md Q8):
  * a report whose TU source file no longer exists below src/silenthunter_root is STALE (a TU that
    was split or renamed since, e.g. kernel OTLENG_dx_a, statemachine _v_u2, filemanager IniFile_hi)
    and is skipped with a STALE line;
  * a TU with an ltcgmatch report (<TU>.ltcg.json, the real /GL + /LTCG codegen) counts once, by
    that report: its plain sh3match report <TU>.json (compiled without /GL) is skipped.
FUNC-EQ (2026-11-20): a DIFF function recorded in tools/data/func_eq/<image>.json is functionally
equal to the original (reviewed side by side and/or tested by differential emulation, emucheck.py).
It stays a DIFF in the counts above and is reported on its own FUNC-EQ line; MATCH remains the
stronger proof.  An entry whose function is a MATCH by now, or is not reported at all, is listed
as a warning (remove it).
"""
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import toolpaths  # noqa: E402

# SH3_ROOT-relative (default E:\SH3): a clone elsewhere must not read this machine's reports (s1a)
PROGRESS = toolpaths.PROGRESS
BUILD_RELINK = os.path.join(toolpaths.BUILD, 'relink')
SRC_ROOT = os.path.join(os.path.dirname(os.path.dirname(PROGRESS)), 'src', 'silenthunter_root')
DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data')


def select_reports(image, notes=None):
    """[(path, report)] of the reports of `image` that count (see the module docstring).  `notes`,
    if a list, receives one line per skipped report."""
    paths = sorted(glob.glob(os.path.join(PROGRESS, image, '**', '*.json'), recursive=True))
    have = {p.lower() for p in paths}
    out = []
    for p in paths:
        try:
            rep = json.load(open(p))
        except ValueError:
            continue
        if not isinstance(rep, dict) or 'functions' not in rep or 'tu' not in rep:
            continue        # not a match report (e.g. re/progress/iat search records)
        if not os.path.exists(os.path.join(SRC_ROOT, rep['tu'])):
            if notes is not None:
                notes.append('STALE %s: its TU %s no longer exists (skipped; delete the report)' % (
                    os.path.relpath(p, PROGRESS), rep['tu']))
            continue
        if not p.lower().endswith('.ltcg.json') and (p[:-len('.json')] + '.ltcg.json').lower() in have:
            if notes is not None:
                notes.append('PLAIN %s: skipped, the TU counts by its .ltcg.json report' % (
                    os.path.relpath(p, PROGRESS)))
            continue
        out.append((p, rep))
    return out


def func_eq_entries(image):
    """{address (8 hex digits, lower case): entry} of tools/data/func_eq/<image>.json, or {}."""
    path = os.path.join(DATA, 'func_eq', image + '.json')
    if not os.path.exists(path):
        return {}
    return {k.lower().zfill(8): v for k, v in json.load(open(path)).items() if not k.startswith('_')}


def image_counts(image):
    """Counts of one image's counted reports BY ADDRESS (s1a, 2026-11-21): several annotations of one
    address (ICF folds, e.g. MessageNet's 124 annotations at 111 addresses) count once, as a MATCH if any
    of them matches.  {'annotations', 'functions' (addresses), 'match', 'diff', 'missing', 'stub' (STUB
    annotations), 'func_eq' (DIFF addresses recorded in data/func_eq/<image>.json), 'match_bytes'}."""
    by_addr, sizes = {}, {}
    ann = stub = 0
    for p, rep in select_reports(image):
        for f in rep['functions']:
            ann += 1
            if f.get('kind') == 'STUB':
                stub += 1
            a = (f.get('address') or '').lower().zfill(8)
            st = f.get('status')
            if a not in by_addr or (st == 'MATCH' and by_addr[a] != 'MATCH'):
                by_addr[a] = st
                sizes[a] = f.get('size') or 0
    feq = func_eq_entries(image)
    return {'annotations': ann, 'functions': len(by_addr),
            'match': sum(1 for s in by_addr.values() if s == 'MATCH'),
            'diff': sum(1 for s in by_addr.values() if s not in ('MATCH', 'MISSING')),
            'missing': sum(1 for s in by_addr.values() if s == 'MISSING'), 'stub': stub,
            'func_eq': sum(1 for a, s in by_addr.items() if s != 'MATCH' and a in feq),
            'match_bytes': sum(sizes[a] for a, s in by_addr.items() if s == 'MATCH')}


def all_images():
    """The re/progress image directories that hold match reports."""
    return sorted(d for d in os.listdir(PROGRESS) if os.path.isdir(os.path.join(PROGRESS, d)) and
                  select_reports(d))


def main_all():
    """progress.py --all: one line per image, counted by address (image_counts)."""
    print('%-16s %6s %6s %6s %8s %6s %7s %5s %s' % ('image', 'annot', 'addr', 'MATCH', 'FUNC-EQ', 'DIFF',
                                                    'MISSING', 'STUB', 'MATCH+FUNC-EQ'))
    tot = dict.fromkeys(('annotations', 'functions', 'match', 'func_eq', 'diff', 'missing', 'stub'), 0)
    for im in all_images():
        c = image_counts(im)
        for k in tot:
            tot[k] += c[k]
        print('%-16s %6d %6d %6d %8d %6d %7d %5d %d/%d' % (
            im, c['annotations'], c['functions'], c['match'], c['func_eq'], c['diff'] - c['func_eq'],
            c['missing'], c['stub'], c['match'] + c['func_eq'], c['functions']))
    print('%-16s %6d %6d %6d %8d %6d %7d %5d %d/%d' % (
        'ALL', tot['annotations'], tot['functions'], tot['match'], tot['func_eq'], tot['diff'] - tot['func_eq'],
        tot['missing'], tot['stub'], tot['match'] + tot['func_eq'], tot['functions']))
    print('(DIFF = DIFF addresses not recorded FUNC-EQ; STUB = STUB annotations, counted in their status)')
    return 0


def main(argv):
    if argv and argv[0] == '--all':
        return main_all()
    image = argv[0] if argv else 'sh3exe'
    total = matched = size_ok = 0
    seen = {}
    conflicts = []
    rows = []
    notes = []
    selected = select_reports(image, notes)
    feq = func_eq_entries(image)
    feq_n = feq_b = 0
    feq_status = {}
    for p, rep in selected:
        n = len(rep['functions'])
        m = sum(1 for f in rep['functions'] if f.get('status') == 'MATCH')
        b = sum(f.get('size') or 0 for f in rep['functions'] if f.get('status') == 'MATCH')
        e = 0
        for f in rep['functions']:
            a = (f.get('address') or '').lower().zfill(8)
            if a in feq:
                feq_status[a] = f.get('status')
                if f.get('status') != 'MATCH':
                    e += 1
                    feq_b += f.get('size') or 0
        feq_n += e
        rows.append((rep['tu'], m, n, b, e))
        total += n
        matched += m
        size_ok += b
        for f in rep['functions']:
            if f.get('status') != 'MATCH':
                continue  # addresses inferred from non-matching code are meaningless
            # compiler-generated TU-local names ($E initializers, $S guards) repeat across TUs
            pairs = [(n, a) for n, a in (f.get('inferred') or {}).items() if not n.startswith(('_$', '$'))]
            if f.get('symbol') and not f['symbol'].startswith(('_$', '$')):
                pairs.append((f['symbol'], f['address']))
            for name, addr in pairs:
                prev = seen.setdefault(name, (addr, rep['tu']))
                if prev[0] != addr:
                    conflicts.append((name, prev, (addr, rep['tu'])))
    for line in notes:
        print(line)
    for tu, m, n, b, e in rows:
        print('%-60s %4d/%-4d matched  (%d bytes)%s' % (tu, m, n, b, ('  +%d FUNC-EQ' % e) if e else ''))
    print('TOTAL %d/%d annotated functions match, %d bytes of code verified' % (matched, total, size_ok))
    ic = image_counts(image)
    if ic['functions'] != total:
        # several annotations of one address (ICF folds): counted once (s1a, 2026-11-21)
        print('  by address: %d/%d functions match (%d annotations of %d addresses)' % (
            ic['match'], ic['functions'], total, ic['functions']))
    if feq:
        # FUNC-EQ (2026-11-20): DIFF functions recorded as functionally equal; not MATCH
        print('FUNC-EQ %d of the %d DIFF functions (%d bytes) are recorded as functionally equal '
              '(tools/data/func_eq/%s.json); MATCH + FUNC-EQ %d/%d' % (
                  feq_n, total - matched, feq_b, image, matched + feq_n, total))
        for a in sorted(feq):
            if a not in feq_status:
                print('  FUNC-EQ warning: %s is not in any counted report' % a)
            elif feq_status[a] == 'MATCH':
                print('  FUNC-EQ warning: %s is a MATCH now (remove the entry)' % a)
    # Matches that rely on a large FITTED device are listed in tools/data/pinned_matches/<image>.json
    # (user decision 2026-11-11): still MATCH, but reported separately.
    pin_file = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'pinned_matches', image + '.json')
    if os.path.exists(pin_file):
        pins = {k.lower().zfill(8): v for k, v in json.load(open(pin_file)).items() if not k.startswith('_')}
        pm = pb = 0
        for p, rep in selected:
            for f in rep['functions']:
                if f.get('status') == 'MATCH' and f.get('address', '').lower().zfill(8) in pins:
                    pm += 1
                    pb += f.get('size') or 0
        print('  of which %d functions (%d bytes) match only via a large FITTED device (%d listed)' % (
            pm, pb, len(pins)))
    cov = os.path.join(BUILD_RELINK, image, 'hybrid_coverage.json')
    if os.path.exists(cov):  # written by the relink layout (phase-2 hybrid build)
        c = json.load(open(cov))
        print('BUILT FROM SOURCE %d of %d .text bytes (%.2f%%) in the last relink' % (
            c['compiled_bytes'], c['text_bytes'], 100.0 * c['compiled_bytes'] / c['text_bytes']))
        if 'full_member_bytes' in c:   # 2026-11-11: full members count with their whole .text range
            print('  (spliced MATCH functions %d; full members/TUs %d bytes, their whole .text)' % (
                c['spliced_bytes'], c['full_member_bytes']))
    for name, a, b in conflicts:
        print('CONFLICT %s: %s in %s vs %s in %s' % (name, a[0], a[1], b[0], b[1]))
    # ALIAS: one address known under several names (the reverse of CONFLICT).  Legitimate for
    # /OPT:ICF folds of distinct functions; for data, and for one function seen by several TUs,
    # the TUs should agree on one name.  Informational: does not affect the exit code.
    code_names = set()
    for p, rep in selected:
        for f in rep['functions']:
            if f.get('status') == 'MATCH' and f.get('symbol'):
                code_names.add(f['symbol'])
    by_addr = {}
    for name, (addr, tu) in seen.items():
        if name.startswith(('??_C@', '__imp_', '_$', '$')):
            continue
        by_addr.setdefault(addr, {}).setdefault(name, tu)
    aliases = [(a, n) for a, n in sorted(by_addr.items()) if len(n) > 1]
    for addr, names in aliases:
        kind = 'code' if any(n in code_names for n in names) else 'data'
        print('ALIAS %s (%s): %s' % (addr, kind, '; '.join('%s in %s' % (n, os.path.basename(t))
                                                         for n, t in sorted(names.items()))))
    print('%d CONFLICT(s), %d ALIAS(es)' % (len(conflicts), len(aliases)))
    return 1 if conflicts else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
