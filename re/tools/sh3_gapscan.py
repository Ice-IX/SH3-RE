"""Per-function data-reference survey of a code range (TU boundary finding).

Usage: sh3_gapscan.py START END [--all]
For every Ghidra function in [START, END) prints: entry, size, the .rdata/.data/.bss
addresses it references (from refs.tsv), calls leaving the range, and short string
previews of referenced .rdata.  Data addresses already referenced by an earlier function
of the range are shown in parentheses (shared/pooled) unless --all.
Also prints, per rdata item, the first referencing function (vtables: who references the
vtable address, and which functions the vtable slots point at).
"""
import json
import sys
from collections import defaultdict

sys.path.insert(0, r'E:\SH3\re\tools')
from image import Image

AN = r'E:\SH3\re\analysis\sh3exe'
IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'

RDATA = (0x51da78, 0x53a100)   # after the IAT
DATA = (0x53b000, 0x544000)
BSS = (0x544000, 0x632000)


def kind(a):
    if RDATA[0] <= a < RDATA[1]:
        return 'r'
    if DATA[0] <= a < DATA[1]:
        return 'd'
    if BSS[0] <= a < BSS[1]:
        return 'b'
    return None


def strpreview(img, a):
    try:
        b = img.read(a, 48)
    except Exception:
        return ''
    s = b.split(b'\0')[0]
    if len(s) >= 3 and all(32 <= c < 127 for c in s):
        return repr(s.decode('latin1'))
    return ''


def main():
    lo = int(sys.argv[1], 16)
    hi = int(sys.argv[2], 16)
    show_all = '--all' in sys.argv
    img = Image(IMG)
    funcs = []
    for l in open(AN + r'\functions.jsonl'):
        f = json.loads(l)
        e = int(f['entry'], 16)
        if f['external'] or not f['body']:
            continue
        funcs.append((e, [(int(a, 16), int(b, 16)) for a, b in f['body']]))
    funcs.sort()
    owner = {}
    import bisect
    starts = [e for e, _ in funcs]

    def fof(a):
        i = bisect.bisect_right(starts, a) - 1
        if i < 0:
            return None
        e, body = funcs[i]
        for s, t in body:
            if s <= a <= t:
                return e
        # body may be split; search all
        return None

    refs = defaultdict(list)
    for l in open(AN + r'\refs.tsv'):
        p = l.rstrip('\n').split('\t')
        if p[1].startswith('EXTERNAL'):
            continue
        try:
            src = int(p[0], 16)
            dst = int(p[1], 16)
        except ValueError:
            continue
        refs[src].append((dst, p[2]))
    per = defaultdict(list)
    for src, lst in refs.items():
        if lo <= src < hi:
            f = fof(src)
            if f is None:
                continue
            for dst, t in lst:
                per[f].append((src, dst, t))
    seen = set()
    for e, body in funcs:
        if not (lo <= e < hi):
            continue
        end = max(t for s, t in body)
        items = []
        calls = []
        for src, dst, t in sorted(per[e]):
            k = kind(dst)
            if k:
                tag = '%s%x' % (k, dst)
                if dst in seen and not show_all:
                    tag = '(' + tag + ')'
                else:
                    sp = strpreview(img, dst) if k == 'r' else ''
                    if sp:
                        tag += '=' + sp[:40]
                seen.add(dst)
                if tag not in items:
                    items.append(tag)
            elif 'CALL' in t and not (lo <= dst < hi):
                c = '%x' % dst
                if c not in calls:
                    calls.append(c)
        print('%x %5d  %s  | calls %s' % (e, end - e + 1, ' '.join(items), ' '.join(calls)))


if __name__ == '__main__':
    main()
