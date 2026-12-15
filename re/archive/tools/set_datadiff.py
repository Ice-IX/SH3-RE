"""set_datadiff.py RUN_DIR BASE_RUN_DIR [SECTIONS]: where a relink's data bytes differ, and why.

For each differing run in the data sections (default .rdata,.data; '.text' etc. allowed) of RUN_DIR's
sh3.exe.vanilla against BASE_RUN_DIR's (DD_PART=dump_part json for member owners): the original-address owner (nearest preceding public of the
BASE link's map, which reproduces the original data layout, so its map is the original's) and the
shift d (new[va+d] == orig[va] over the next 64 bytes) when one exists.  Shift changes between runs mark
where a member's contribution has a different size; the member whose range starts the shift is printed
with the size difference.  Also: per member that RUN_DIR links full, its map symbols that moved.
DD_LIMIT caps the differing runs printed per section (default 40).  Relinking analysis (sh3.exe)."""
import os, re, sys, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image

ORIG = r'E:\SH3\vanilla\sh3.exe.vanilla'
MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')


def load_map(run):
    p = os.path.join(run, 'sh3.exe.map')
    out = []
    for line in open(p, encoding='latin1'):
        m = MAPLINE.match(line)
        if m:
            out.append((int(m.group(4), 16), m.group(3), m.group(5)))
    out.sort()
    return out


def owner(mp, va):
    i = bisect.bisect_right([x[0] for x in mp], va) - 1
    return mp[i] if i >= 0 else None


def shift_at(a, b, off, win=64, lim=0x4000):
    """smallest |d| with new[off+d .. +win] == orig[off .. +win] (a, b: one section's bytes)"""
    want = a[off:off + win]
    lo = max(0, off - lim)
    hits = [lo + m.start() - off for m in re.finditer(re.escape(want), b[lo:off + lim + win])]
    return min(hits, key=abs) if hits else None


def main():
    run, base = sys.argv[1], sys.argv[2]
    secs = sys.argv[3].split(',') if len(sys.argv) > 3 else ['.rdata', '.data']
    # reference: the base link (= the original outside its own residue, the IAT order)
    img, nimg = Image(os.path.join(base, 'sh3.exe.vanilla')), Image(os.path.join(run, 'sh3.exe.vanilla'))
    bmap = load_map(base)
    part = []   # DD_PART: dump_part.py json -> (start, end, member, subsection) owners
    if os.environ.get('DD_PART'):
        import json
        for sec, d in json.load(open(os.environ['DD_PART'])).items():
            if sec.startswith('_') or sec == '.text':
                continue
            part += [(r[0], r[1], m, sec) for m, r in d.items()]
    for name, va, vs, raw, rs in img.sections:
        if name not in secs:
            continue
        a = img.read(va, min(vs, rs))
        b = nimg.read(va, min(vs, rs))
        diffs = [i for i in range(len(a)) if a[i] != b[i]]
        runs = []
        for i in diffs:
            if runs and i <= runs[-1][1] + 32:
                runs[-1][1] = i
            else:
                runs.append([i, i])
        print('%s: %d differing bytes in %d runs' % (name, len(diffs), len(runs)))
        last = 0
        for s, e in runs[:int(os.environ.get('DD_LIMIT', '40'))]:
            v = va + s
            d = shift_at(a, b, s)
            o = owner(bmap, v)
            pm = sorted((x for x in part if x[0] <= v < x[1]), key=lambda x: x[1] - x[0])
            if pm:
                o = (pm[0][0], pm[0][3], pm[0][2])
            tag = ''
            if d != last:
                tag = '  <-- shift %s -> %s (delta %s)' % (last, d, None if d is None else d - last)
                if d is not None:
                    last = d
            print('  %#x..%#x len %-5d owner %s %s +%#x  shift %s%s' % (
                v, va + e + 1, e - s + 1, o[2] if o else '?', o[1][:50] if o else '', v - o[0] if o else 0, d, tag))


if __name__ == '__main__':
    main()
