r"""gwxdiff.py [IMAGE...] [--json OUT] [--gap N]: GWX's patched plugins against the originals, byte by byte.

For each of the six plugins GWX ships patched (CameraBehavior, EnvSim, SH3Collisions, SH3Sim, SH3Sound,
FileManager) the original (dll_recipes' `original`, vanilla Steam 1.4b) and GWX's file (GWX\<dll>) are mapped as
images and compared section by section over the original's sections; differing bytes closer than --gap (default
8) are merged into one range.  Each range is named by the original function / data object containing it (the
progress reports' annotations: the same names our sources carry) and classified: code (in a function), data
(.rdata / .data), header, reloc.  Sections that exist only in GWX's file (`.patch`) are listed whole, with every
call / jmp / absolute reference from the patched ranges into them.  Prints a report; --json writes the ranges.
"""
import json
import os
import sys

import pefile

sys.path.insert(0, r'E:\SH3\re\tools')
import dll_recipes  # noqa: E402
import progress  # noqa: E402

IMAGES = ['camerabehavior', 'envsim', 'sh3collisions', 'sh3sim', 'sh3sound', 'filemanager']
GWX = r'E:\SH3\GWX'


def names_of(image):
    """sorted [(va, size or 0, name)] of the original's annotated functions (and their report sizes)"""
    out = {}
    for p, rep in progress.select_reports(image):
        for f in rep['functions']:
            try:
                va = int(f.get('address') or '', 16)
            except ValueError:
                continue
            if f.get('symbol') and va not in out:
                out[va] = (f.get('size') or 0, f['symbol'])
    for k, e in progress.func_eq_entries(image).items():
        if e.get('symbol'):
            va = int(k, 16)
            out.setdefault(va, (0, e['symbol']))
    return sorted((va, s, n) for va, (s, n) in out.items())


def container(names, va):
    """the annotated function at or before va (with its report size, if it covers va)"""
    lo, hi = 0, len(names)
    while lo < hi:
        mid = (lo + hi) // 2
        if names[mid][0] <= va:
            lo = mid + 1
        else:
            hi = mid
    if lo == 0:
        return None
    f = names[lo - 1]
    nxt = names[lo][0] if lo < len(names) else None
    return f, nxt


def ranges(a, b, gap):
    out, start, last = [], None, None
    n = min(len(a), len(b))
    for i in range(n):
        if a[i] != b[i]:
            if start is not None and i - last <= gap:
                last = i
            else:
                if start is not None:
                    out.append((start, last + 1))
                start = last = i
    if start is not None:
        out.append((start, last + 1))
    if len(a) != len(b):
        out.append((n, max(len(a), len(b))))
    return out


def main(argv):
    gap = int(argv[argv.index('--gap') + 1]) if '--gap' in argv else 8
    jout = argv[argv.index('--json') + 1] if '--json' in argv else None
    want = [x for x in argv if not x.startswith('--') and x not in (str(gap), jout)] or IMAGES
    result = {}
    for key in want:
        rec = dll_recipes.RECIPES[key]
        orig = rec['original']
        gwx = os.path.join(GWX, os.path.basename(orig))
        po, pg = pefile.PE(orig), pefile.PE(gwx)
        base = po.OPTIONAL_HEADER.ImageBase
        io, ig = po.get_memory_mapped_image(), pg.get_memory_mapped_image()
        names = names_of(rec['image'])
        print('=' * 100)
        print('%s: %s vs %s' % (key, orig, gwx))
        res = result[key] = {'ranges': [], 'new_sections': []}
        osecs = {s.Name.rstrip(b'\0').decode(): s for s in po.sections}
        for s in pg.sections:
            nm = s.Name.rstrip(b'\0').decode()
            if nm not in osecs:
                res['new_sections'].append({'name': nm, 'va': '%08x' % (base + s.VirtualAddress),
                                            'vsize': s.Misc_VirtualSize, 'raw': s.SizeOfRawData})
                print('  NEW SECTION %s at %08x, vsize %#x' % (nm, base + s.VirtualAddress, s.Misc_VirtualSize))
        # headers
        hdr = ranges(po.header[:0x400], pg.header[:0x400], gap)
        for s0, s1 in hdr:
            print('  header +%#x..+%#x' % (s0, s1))
        for s in po.sections:
            nm = s.Name.rstrip(b'\0').decode()
            va0, sz = s.VirtualAddress, max(s.Misc_VirtualSize, s.SizeOfRawData)
            a, b = io[va0:va0 + sz], ig[va0:va0 + sz]
            for r0, r1 in ranges(a, b, gap):
                va = base + va0 + r0
                c = container(names, va)
                where = '?'
                if c:
                    (fva, fsz, fname), nxt = c
                    inside = (fsz and va < fva + fsz) or (not fsz and (nxt is None or va < nxt))
                    where = '%s+%#x%s' % (fname, va - fva, '' if inside else ' (after its end)')
                ob, gb = bytes(a[r0:r1]), bytes(b[r0:r1])
                res['ranges'].append({'section': nm, 'va': '%08x' % va, 'len': r1 - r0, 'where': where,
                                      'orig': ob.hex(), 'gwx': gb.hex()})
                print('  %-7s %08x len %4d  %s' % (nm, va, r1 - r0, where))
                if r1 - r0 <= 24:
                    print('          orig %s\n          gwx  %s' % (ob.hex(), gb.hex()))
        print('  %d differing ranges' % len(res['ranges']))
    if jout:
        json.dump(result, open(jout, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
