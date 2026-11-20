"""Per-function size gaps of SH3Controllers / Sound from the sh3match reports (re/progress/<plugin>):
our compiled size against the original's (next known function start minus trailing int3 padding).

    python re/tools/scs2_sizes.py sh3controllers|sound [--all] [--tu NAME] [--rep DIR]

Prints the non-MATCH functions sorted by |gap| and per-TU totals.  --rep reads the reports of a
scratch run (SH3MATCH_REPORT_DIR) instead of re/progress.
"""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ss_funcs  # noqa: E402
import pt_funcs  # noqa: E402
import pefile  # noqa: E402


def orig_starts(target):
    """(image, lo, hi, set of original function starts): pt_funcs + ss_funcs padding starts +
    Ghidra entries of the plugin's own code range."""
    img, lo, hi, gh = ss_funcs.TARGETS[target]
    pt_funcs.LO, pt_funcs.HI = lo, hi
    f = set(pt_funcs.starts(img)) | set(ss_funcs.pad_starts(img, lo, hi))
    fj = os.path.join(r'E:\SH3\re\analysis', gh, 'functions.jsonl')
    if os.path.exists(fj):
        for line in open(fj):
            e = json.loads(line)
            v = int(e['entry'], 16)
            if lo <= v < hi and not e['thunk']:
                f.add(v)
    return img, lo, hi, f


def main(argv):
    target = argv[0]
    rep = argv[argv.index('--rep') + 1] if '--rep' in argv else os.path.join(HERE, '..', 'progress', target)
    only = argv[argv.index('--tu') + 1] if '--tu' in argv else None
    img, lo, hi, starts = orig_starts(target)
    pe = pefile.PE(img)
    base = pe.OPTIONAL_HEADER.ImageBase
    data = pe.get_memory_mapped_image()
    rows = []
    for p in glob.glob(os.path.join(rep, '**', '*.json'), recursive=True):
        d = json.load(open(p))
        tu = os.path.splitext(os.path.basename(p))[0]
        for fn in d.get('functions', []):
            a = int(fn['address'], 16)
            if lo <= a < hi:
                starts.add(a)
            rows.append((tu, a, fn))
    ks = sorted(starts) + [hi]

    def osize(a):
        import bisect
        i = bisect.bisect_right(ks, a)
        e = ks[i] if i < len(ks) else hi
        while e > a and data[e - 1 - base] == 0xCC:
            e -= 1
        return e - a
    tot = {}
    out = []
    for tu, a, fn in rows:
        if only and tu != only:
            continue
        if not (lo <= a < hi):
            continue
        o = osize(a)
        s = fn.get('size') or 0
        t = tot.setdefault(tu, [0, 0, 0, 0])
        t[0] += s
        t[1] += o
        if fn['status'] != 'MATCH':
            t[2] += 1
            out.append((abs(o - s), tu, a, fn['kind'], fn['status'], s, o, fn.get('similarity'), fn['symbol']))
        t[3] += 1
    out.sort(reverse=True)
    for g, tu, a, k, st, s, o, sim, sym in (out if '--all' in argv else out[:60]):
        print('%5d %-18s %08x %-8s %-6s ours %5d orig %5d sim %s %s' % (o - s, tu, a, k, st, s, o,
              ('%.2f' % sim) if sim is not None else '-', sym[:70]))
    print()
    S = O = 0
    for tu in sorted(tot):
        s, o, nm, n = tot[tu]
        S += s
        O += o
        print('%-20s ours %6d orig %6d gap %6d  nonmatch %d/%d' % (tu, s, o, o - s, nm, n))
    print('total ours %d orig %d gap %d' % (S, O, O - S))


if __name__ == '__main__':
    main(sys.argv[1:])
