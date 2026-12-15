"""Attribute functions to original source files using references to __FILE__
strings (assert / logging macros) found in the image.

Usage: srcmap.py <image> <ghidra-export-dir>
Prints, per source file, the address range of the functions that reference it.
<ghidra-export-dir> holds functions.jsonl and refs.tsv (from, to, kind) of a Ghidra export.
Analysis tool (TU boundary reconnaissance).
"""
import bisect
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

FILE_RE = re.compile(rb'[ -~]{4,}\.(?:cpp|h|c|hpp|inl)\x00', re.I)


def file_strings(img):
    """{VA: path} of every NUL-terminated source-file-name string in the image (path from its .\\, e:\\ or ../ start)."""
    out = {}
    for m in FILE_RE.finditer(img.raw):
        s = m.group()[:-1].decode('latin1')
        starts = [i for i in (s.find('.\\'), s.lower().find('e:\\'), s.find('../')) if i >= 0]
        k = min(starts) if starts else 0
        off = m.start() + k
        for name, va, vs, raw, rs in img.sections:
            if raw <= off < raw + rs:
                out[va + off - raw] = s[k:]
    return out


def load_functions(export_dir):
    with open(os.path.join(export_dir, 'functions.jsonl')) as f:
        return [json.loads(line) for line in f]


class FuncIndex:
    def __init__(self, funcs):
        self.ranges = sorted((int(a, 16), int(b, 16), int(f['entry'], 16))
                             for f in funcs for a, b in f['body'])
        self.starts = [r[0] for r in self.ranges]

    def func_of(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0 and self.ranges[i][0] <= addr <= self.ranges[i][1]:
            return self.ranges[i][2]
        return None


def iter_refs(export_dir):
    with open(os.path.join(export_dir, 'refs.tsv')) as f:
        for line in f:
            parts = line.rstrip('\n').split('\t')
            try:
                yield int(parts[0], 16), int(parts[1], 16), parts[2]
            except ValueError:
                continue


def main(argv):
    img = Image(argv[0])
    funcs = load_functions(argv[1])
    idx = FuncIndex(funcs)
    strs = file_strings(img)
    hits = {}
    for frm, to, _ in iter_refs(argv[1]):
        if to in strs:
            fn = idx.func_of(frm)
            if fn is not None:
                hits.setdefault(strs[to], set()).add(fn)
    rows = sorted((min(v), max(v), len(v), k) for k, v in hits.items())
    for lo, hi, n, s in rows:
        print('%06x-%06x %4d %s' % (lo, hi, n, s))


if __name__ == '__main__':
    main(sys.argv[1:])
