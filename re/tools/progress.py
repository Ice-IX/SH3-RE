"""Summarise reconstruction progress from re/progress/<image>/**/*.json.

Also cross-checks that every symbol bound or inferred by different TUs agrees
on its address (a mismatch means one of the TUs mis-named something).

Usage: progress.py [IMAGE]        (IMAGE: a re/progress subdirectory, default sh3exe)

Core pipeline tool.  Prints one line per TU, the TOTAL line, the matches that rely on a
large FITTED device (tools/data/pinned_matches/<image>.json), the "BUILT FROM SOURCE" share
from the last relink's E:\\SH3\\build\\relink\\<image>\\hybrid_coverage.json (if present), and
CONFLICT / ALIAS lines.  Exit status 1 on any CONFLICT.  Paths are fixed (no environment).
"""
import glob
import json
import os
import sys

PROGRESS = r'E:\SH3\re\progress'
BUILD_RELINK = r'E:\SH3\build\relink'


def main(argv):
    image = argv[0] if argv else 'sh3exe'
    total = matched = size_ok = 0
    seen = {}
    conflicts = []
    rows = []
    for p in sorted(glob.glob(os.path.join(PROGRESS, image, '**', '*.json'), recursive=True)):
        rep = json.load(open(p))
        n = len(rep['functions'])
        m = sum(1 for f in rep['functions'] if f.get('status') == 'MATCH')
        b = sum(f.get('size') or 0 for f in rep['functions'] if f.get('status') == 'MATCH')
        rows.append((rep['tu'], m, n, b))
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
    for tu, m, n, b in rows:
        print('%-60s %4d/%-4d matched  (%d bytes)' % (tu, m, n, b))
    print('TOTAL %d/%d annotated functions match, %d bytes of code verified' % (matched, total, size_ok))
    # Matches that rely on a large FITTED device are listed in tools/data/pinned_matches/<image>.json
    # (user decision 2026-11-11): still MATCH, but reported separately.
    pin_file = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'pinned_matches', image + '.json')
    if os.path.exists(pin_file):
        pins = {k.lower().zfill(8): v for k, v in json.load(open(pin_file)).items() if not k.startswith('_')}
        pm = pb = 0
        for p in glob.glob(os.path.join(PROGRESS, image, '**', '*.json'), recursive=True):
            for f in json.load(open(p))['functions']:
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
    for p in sorted(glob.glob(os.path.join(PROGRESS, image, '**', '*.json'), recursive=True)):
        for f in json.load(open(p))['functions']:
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
