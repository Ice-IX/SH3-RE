"""Shift profile of any relinked image against its original (generalised kernel_shiftprof.py).

Usage: shiftprof.py <original image> <relinked image> [--progress DIR ...] [--all]

The relinked image's map (same basename, .map) gives our address of every symbol.  Original
addresses come from:
  * the sh3match / ltcgmatch progress reports under re/progress/<image>/ (default: the
    directory named after the relinked file's stem, e.g. anim for anim.act): the `address` and
    `symbol`/`aliases` of each MATCH/DIFF function and the `inferred` data names;
  * the original's exports.
Symbols are sorted by our address; each point where (ours - original) changes is printed, with
the symbol before it.  A step that persists over a long range is a shift source (a function or
data item of the wrong size, a missing or extra COMDAT, an import thunk, an ICF survivor).
Names bound to several original addresses (ICF folds, stale reports) are dropped.  --all prints
every symbol instead of only the steps; --content also binds ??_C@ strings and __real@ constants by
content.  Relinking analysis; original_names() is shared by fnsizes.py, objshift.py and symdiff.py.
"""
import argparse
import collections
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pefile  # noqa: E402

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(.*)$')


def original_names(orig_path, progress_dirs):
    """{symbol: original va} from the progress reports and the original's exports (names with
    more than one candidate address dropped)."""
    cand = collections.defaultdict(set)
    for d in progress_dirs:
        for path in glob.glob(os.path.join(d, '**', '*.json'), recursive=True):
            try:
                rep = json.load(open(path))
            except ValueError:
                continue
            if not isinstance(rep, dict):
                continue
            for f in rep.get('functions', []) or []:
                if f.get('status') in ('MATCH', 'DIFF') and f.get('address') and f.get('symbol'):
                    va = int(f['address'], 16)
                    for n in [f['symbol']] + list(f.get('aliases') or []):
                        cand[n].add(va)
                for n, v in (f.get('inferred') or {}).items():
                    if not n.startswith('<'):
                        cand[n].add(int(v, 16))
    pe = pefile.PE(orig_path, fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
    for e in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None) and pe.DIRECTORY_ENTRY_EXPORT.symbols or []:
        if e.name:
            cand[e.name.decode()].add(pe.OPTIONAL_HEADER.ImageBase + e.address)
    return {n: next(iter(v)) for n, v in cand.items() if len(v) == 1}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('original')
    ap.add_argument('relinked')
    ap.add_argument('--progress', nargs='*')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--content', action='store_true', help='also bind ??_C@ strings and __real@ constants by content')
    a = ap.parse_args(argv)
    stem = os.path.splitext(os.path.basename(a.relinked))[0].lower()
    dirs = a.progress or [os.path.join(os.path.dirname(HERE), 'progress', stem)]
    orig = original_names(a.original, dirs)
    rows = []
    for line in open(os.path.splitext(a.relinked)[0] + '.map'):
        m = MAPLINE.match(line)
        if m and m.group(3) in orig:
            rows.append((int(m.group(4), 16), m.group(3), m.group(5).split()[-1]))
    rows.sort()
    if a.content:
        # bind our string literals and float constants by content: the bytes up to our next
        # symbol, found exactly once in the original image
        A = open(a.original, 'rb').read()
        B = open(a.relinked, 'rb').read()
        pa, pb = pefile.PE(data=A, fast_load=True), pefile.PE(data=B, fast_load=True)
        allrows = []
        for line in open(os.path.splitext(a.relinked)[0] + '.map'):
            m = MAPLINE.match(line)
            if m:
                allrows.append((int(m.group(4), 16), m.group(3), m.group(5).split()[-1]))
        allrows.sort()
        known = {n for _, n, _ in rows}
        for k_, (va, n, o) in enumerate(allrows):
            if n in known or not (n.startswith('??_C@') or n.startswith('__real@')):
                continue
            nxt = allrows[k_ + 1][0] if k_ + 1 < len(allrows) else va + 8
            size = min(nxt - va, 64)
            if size < 4:
                continue
            try:
                blob = pb.get_data(va - pb.OPTIONAL_HEADER.ImageBase, size)
            except Exception:
                continue
            if n.startswith('??_C@') and b'\x00' in blob:
                blob = blob[:blob.index(b'\x00') + 1]
            if len(blob) < 4:
                continue
            i = A.find(blob)
            if i < 0 or A.find(blob, i + 1) >= 0:
                continue
            ova = pa.get_rva_from_offset(i)
            if ova is None:
                continue
            orig[n] = ova + pa.OPTIONAL_HEADER.ImageBase
            rows.append((va, n, o))
        rows.sort()
    print('%d symbols with a known original address (%s)' % (len(rows), ', '.join(dirs)))
    prev = lastn = None
    for va, n, o in rows:
        dl = va - orig[n]
        if abs(dl) > 0x100000:
            continue
        if a.all or dl != prev:
            print('%08x %+7x  %-50s %-22s (after %s)' % (va, dl, n[:50], o[:22], (lastn or '')[:40]))
            prev = dl
        lastn = n
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
