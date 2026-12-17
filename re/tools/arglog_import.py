r"""arglog_import.py ARGLOG_BIN [--out FILE] [--per-fn N] [--max-bytes N] [--dry-run]: import a session's ArgLog.bin
(communitypatches.ini [Debug] ArgLog=N with the instrumented build; docs/modernization/TEST_PLAN.md T2) into the
repository's recordings, which the differential harnesses replay against the emulated original 1.4b.

The new records are merged into OUT (default src/tests/replay/recordings/ArgLog.bin, created when missing): a record
already there (the same function and input bytes) is not added twice; records of functions arglog.FUNCTIONS does not
know are dropped (an instrumented build newer than this tool); then per function at most --per-fn (default
arglog.PER_FN = 64): the records already in OUT stay, the new ones fill the rest evenly spread over the session (the
recorder writes each function's first few hundred distinct inputs and then a logarithmic sample of the rest); if the
file would exceed --max-bytes (default arglog.MAX_BYTES = 512 KiB) every function's share is reduced evenly.
Prints per function: recorded, kept before, added, kept now.  --dry-run writes nothing.  Exit status 0 = written (or
nothing new), 1 = the input is not an ArgLog.bin or holds no record of a known function.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import arglog  # noqa: E402


def spread(lst, n):
    """n elements of lst evenly spread (the first and the last included), in order."""
    if n >= len(lst):
        return list(lst)
    if n <= 0:
        return []
    if n == 1:
        return [lst[0]]
    idx = sorted({round(i * (len(lst) - 1) / (n - 1)) for i in range(n)})
    return [lst[i] for i in idx]


def merge(old, new, per_fn):
    """{fn: [Record]}: old kept first (up to per_fn), new distinct ones spread over the rest."""
    out = {}
    for fn in sorted(set(old) | set(new)):
        keep = list(old.get(fn, []))[:per_fn]
        seen = {r.raw for r in keep}
        fresh, s2 = [], set()
        for r in new.get(fn, []):
            if r.raw not in seen and r.raw not in s2:
                fresh.append(r)
                s2.add(r.raw)
        out[fn] = keep + spread(fresh, per_fn - len(keep))
    return out


def size_of(groups):
    return len(arglog.MAGIC) + sum(2 + len(r.fn) + 6 + len(r.raw) for lst in groups.values() for r in lst)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('arglog_bin')
    ap.add_argument('--out', default=os.path.join(arglog.RECORDINGS, 'ArgLog.bin'))
    ap.add_argument('--per-fn', type=int, default=arglog.PER_FN)
    ap.add_argument('--max-bytes', type=int, default=arglog.MAX_BYTES)
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args(argv)
    try:
        recs, probs = arglog.read(a.arglog_bin)
    except (OSError, ValueError) as e:
        print('arglog_import: %s' % e)
        return 1
    for p in probs:
        print('note: ' + p)
    new, unknown = {}, {}
    for r in recs:
        if r.fn in arglog.FUNCTIONS:
            new.setdefault(r.fn, []).append(r)
        else:
            unknown[r.fn] = unknown.get(r.fn, 0) + 1
    for fn, n in sorted(unknown.items()):
        print('note: %d record(s) of %s dropped (not in arglog.FUNCTIONS)' % (n, fn))
    if not new:
        print('arglog_import: %s holds no record of an instrumented function (%d records)' % (a.arglog_bin, len(recs)))
        return 1
    old = {}
    if os.path.exists(a.out):
        for r in arglog.read(a.out, strict=True)[0]:
            old.setdefault(r.fn, []).append(r)
    per_fn = a.per_fn
    groups = merge(old, new, per_fn)
    while size_of(groups) > a.max_bytes and per_fn > 1:
        per_fn -= 1
        groups = {fn: spread(lst, per_fn) for fn, lst in groups.items()}
    print('%-42s %8s %6s %6s %6s' % ('function', 'recorded', 'before', 'added', 'now'))
    for fn in sorted(groups):
        before = len(old.get(fn, []))
        oldraw = {r.raw for r in old.get(fn, [])}
        added = sum(1 for r in groups[fn] if r.raw not in oldraw)
        print('%-42s %8d %6d %6d %6d' % (fn, len(new.get(fn, [])), before, added, len(groups[fn])))
    missing = sorted(set(arglog.FUNCTIONS) - set(groups))
    if missing:
        print('not recorded in any session yet: %s' % ', '.join(missing))
    total = sum(len(v) for v in groups.values())
    print('%s: %d records, %d bytes (per function at most %d)%s' % (a.out, total, size_of(groups), per_fn,
                                                                    ' [dry run: not written]' if a.dry_run else ''))
    if not a.dry_run:
        os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
        arglog.write(a.out, [r for fn in sorted(groups) for r in groups[fn]])
    return 0


if __name__ == '__main__':
    sys.exit(main())
