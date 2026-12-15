"""Diagnostics for the movietex.act relink (re/layouts/movietex.py): import directory and IAT
order per DLL, section headers, exports, and differing bytes per section / per original
function range.

Usage: mt_diff.py [rebuilt] [--image original]
"""
import argparse
import collections
import json
import os
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

ORIG = r'E:\SH3\vanilla\steam\movietex.act'
NEW = r'E:\SH3\build\relink\movietex\movietex.act'
FUNCS = r'E:\SH3\re\analysis\movietex\functions.jsonl'


def imports(pe):
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        out.append((d.dll.decode(), [(i.address, i.hint, (i.name or b'').decode()) for i in d.imports]))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('rebuilt', nargs='?', default=NEW)
    ap.add_argument('--image', default=ORIG)
    a = ap.parse_args(argv)
    po, pn = pefile.PE(a.image), pefile.PE(a.rebuilt)
    print('sections:')
    for so, sn in zip(po.sections, pn.sections):
        print('  %-8s orig va %#x vs %#x raw %#x  | new va %#x vs %#x raw %#x%s' % (
            so.Name.rstrip(b'\0').decode(), so.VirtualAddress, so.Misc_VirtualSize, so.SizeOfRawData,
            sn.VirtualAddress, sn.Misc_VirtualSize, sn.SizeOfRawData,
            '' if (so.VirtualAddress, so.Misc_VirtualSize, so.SizeOfRawData) ==
            (sn.VirtualAddress, sn.Misc_VirtualSize, sn.SizeOfRawData) else '   <-- differs'))
    io_, in_ = imports(po), imports(pn)
    print('import directory: orig %s' % [d for d, _ in io_])
    print('                  new  %s' % [d for d, _ in in_])
    nd = dict(in_)
    for dll, ent in io_:
        ne = nd.get(dll, [])
        same = [(x[1], x[2]) for x in ent] == [(x[1], x[2]) for x in ne]
        print('  %-14s %2d/%2d entries, IAT %s' % (dll, len(ne), len(ent), 'same' if same else 'DIFFERS'))
        if not same:
            for i in range(max(len(ent), len(ne))):
                o = ent[i] if i < len(ent) else (0, 0, '')
                n = ne[i] if i < len(ne) else (0, 0, '')
                print('     %s %08x %3d %-60s | %08x %3d %s' % (' ' if o[1:] == n[1:] else '!', o[0], o[1], o[2][:60],
                                                             n[0], n[1], n[2][:60]))
    eo = sorted((s.name, s.ordinal, s.address) for s in po.DIRECTORY_ENTRY_EXPORT.symbols)
    en = sorted((s.name, s.ordinal, s.address) for s in pn.DIRECTORY_ENTRY_EXPORT.symbols)
    print('exports: %s' % ('same' if eo == en else 'DIFFER'))
    if eo != en:
        for x, y in zip(eo, en):
            if x != y:
                print('   ', x, y)
    # differing bytes per section and per original function
    A = open(a.image, 'rb').read()
    B = open(a.rebuilt, 'rb').read()
    img = Image(a.image)
    per = collections.Counter()
    diffs = [i for i in range(min(len(A), len(B))) if A[i] != B[i]]
    for i in diffs:
        sec = 'headers'
        for name, va, vs, raw, rs in img.sections:
            if raw <= i < raw + rs:
                sec = name
        per[sec] += 1
    print('differing bytes: %d (%s)%s' % (len(diffs), ', '.join('%s %d' % kv for kv in per.items()),
                                          '' if len(A) == len(B) else ', size %d vs %d' % (len(A), len(B))))
    funcs = []
    for line in open(FUNCS):
        f = json.loads(line)
        if f['body']:
            funcs.append((int(f['entry'], 16), int(f['body'][-1][1], 16), f['name']))
    funcs.sort()
    text = img.section('.text')
    per_f = collections.Counter()
    for i in diffs:
        if text[3] <= i < text[3] + text[4]:
            va = text[1] + i - text[3]
            name = '?'
            for s, e, n in funcs:
                if s <= va <= e:
                    name = '%08x %s' % (s, n)
            if name == '?':
                prev = [f for f in funcs if f[0] <= va]
                name = 'after %08x %s' % (prev[-1][0], prev[-1][2]) if prev else '?'
            per_f[name] += 1
    for k, v in sorted(per_f.items()):
        print('   %5d  %s' % (v, k))


if __name__ == '__main__':
    main(sys.argv[1:])
