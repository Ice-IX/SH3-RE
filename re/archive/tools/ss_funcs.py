"""Function inventory of an .act's own code (generalised pt_funcs.py, used for SH3Sound.act and
LipsSync.act): starts from int3 padding boundaries (byte scan: a 16-aligned address preceded by
0xCC after a ret/jmp), direct call/push targets, code pointers in .rdata/.data and the Ghidra
export's function entries (re/analysis/<name>/functions.jsonl); prints start, end (next start),
size and how each start was found.

Usage: ss_funcs.py [sh3sound|lipssync] [--image path --lo 0x.. --hi 0x..]
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pt_funcs  # noqa: E402
import pefile  # noqa: E402

TARGETS = {
    'sh3sound': (r'E:\SH3\vanilla\steam\SH3Sound.act', 0x10001000, 0x10009ab0, 'SH3Sound'),
    'lipssync': (r'E:\SH3\vanilla\steam\LipsSync.act', 0x10001000, 0x10004314, 'LipsSync'),
    'camerabehavior': (r'E:\SH3\vanilla\steam\CameraBehavior.act', 0x10001000, 0x1000b1fa, 'CameraBehavior'),
    'sh3controllers': (r'E:\SH3\vanilla\steam\SH3Controllers.act', 0x10001000, 0x100137c0, 'SH3Controllers'),
    'sound': (r'E:\SH3\vanilla\steam\Sound.act', 0x10001000, 0x1000e804, 'Sound'),    # game code only
    'particles': (r'E:\SH3\vanilla\steam\Particles.act', 0x10001000, 0x10009a16, 'Particles'),   # game code only (cbr pass)
    'sh3controllers_yc':(r'E:\SH3\vanilla\steam\SH3Controllers.act', 0x10013dd0, 0x10014b0b, 'SH3Controllers'),  # .text$yc/$yd (sc4_brief)
}


def pad_starts(path, lo, hi):
    """16-aligned addresses in [lo, hi) where code starts after int3 padding."""
    pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    d = pe.get_memory_mapped_image()
    out = set()
    for a in range(lo, hi, 16):
        o = a - base
        if d[o - 1] == 0xCC and d[o] != 0xCC:
            k = o - 1
            while d[k] == 0xCC:
                k -= 1
            if d[k] in (0xC3,) or d[k - 2] == 0xC2 or d[k - 4] == 0xE9 or d[k - 5] == 0xFF:
                out.add(a)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('target', nargs='?', default='sh3sound')
    ap.add_argument('--image')
    ap.add_argument('--lo')
    ap.add_argument('--hi')
    a = ap.parse_args(argv)
    img, lo, hi, gh = TARGETS.get(a.target, (None, 0x10001000, None, None))
    img = a.image or img
    pt_funcs.LO = int(a.lo, 16) if a.lo else lo
    pt_funcs.HI = int(a.hi, 16) if a.hi else hi
    f = pt_funcs.starts(img)
    for k in list(f):
        f[k].discard('pad')
        if not f[k]:
            del f[k]
    for k in pad_starts(img, pt_funcs.LO, pt_funcs.HI):
        f.setdefault(k, set()).add('pad')
    fj = os.path.join(r'E:\SH3\re\analysis', gh or '', 'functions.jsonl')
    if gh and os.path.exists(fj):
        for line in open(fj):
            e = json.loads(line)
            v = int(e['entry'], 16)
            if pt_funcs.LO <= v < pt_funcs.HI and not e['thunk']:
                f.setdefault(v, set()).add('gh')
    ks = sorted(f) + [pt_funcs.HI]
    for i, k in enumerate(ks[:-1]):
        print('%08x %08x %5d  %s' % (k, ks[i + 1], ks[i + 1] - k, ','.join(sorted(f[k]))))


if __name__ == '__main__':
    main(sys.argv[1:])
