"""Diagnostics for the anim.act / Particles.act relinks (generalised mt_diff.py): import directory and IAT
order per DLL, section headers, exports, and differing bytes per section / per original
function range.

Usage: an_diff.py [anim|particles]
"""
import argparse
import collections
import json
import os
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

TARGETS = {
    'anim': (r'E:\SH3\vanilla\steam\anim.act', r'E:\SH3\build\relink\anim\anim.act', 'anim'),
    'particles': (r'E:\SH3\vanilla\steam\Particles.act', r'E:\SH3\build\relink\particles\Particles.act',
                  'particles'),
    'sh3sound': (r'E:\SH3\vanilla\steam\SH3Sound.act', r'E:\SH3\build\relink\sh3sound\SH3Sound.act', 'sh3sound'),
    'lipssync': (r'E:\SH3\vanilla\steam\LipsSync.act', r'E:\SH3\build\relink\lipssync\LipsSync.act', 'lipssync'),
}
PROGRESS = r'E:\SH3\re\progress'


def imports(pe):
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        out.append((d.dll.decode(), [(i.address, i.hint, (i.name or b'').decode()) for i in d.imports]))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('target', nargs='?', default='anim')
    a = ap.parse_args(argv)
    a.image, a.rebuilt, prog = TARGETS[a.target]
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
    eo = sorted((s.name, s.ordinal, s.address) for s in getattr(po, 'DIRECTORY_ENTRY_EXPORT', None).symbols)         if hasattr(po, 'DIRECTORY_ENTRY_EXPORT') else []
    en = sorted((s.name, s.ordinal, s.address) for s in pn.DIRECTORY_ENTRY_EXPORT.symbols)         if hasattr(pn, 'DIRECTORY_ENTRY_EXPORT') else []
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
    # function ranges: annotated starts (sh3match progress reports) up to the next start
    import glob
    starts = {}
    for rep in glob.glob(os.path.join(PROGRESS, prog, '**', '*.json'), recursive=True):
        try:
            for f in json.load(open(rep))['functions']:
                starts[int(f['address'], 16)] = f.get('symbol') or '?'
        except (ValueError, KeyError):
            pass
    ss = sorted(starts)
    funcs = [(x, (ss[k + 1] - 1) if k + 1 < len(ss) else x + 0x1000, starts[x]) for k, x in enumerate(ss)]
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
