r"""MessageNet.dll relink: .rdata differing bytes per region (IAT, own data, CRT data, .xdata$x,
import directory/INT/hint-names, .edata), from the original's data directories.

  mn_rdata.py [image] [--classify]

--classify: every differing .rdata byte by cause, dword by dword (original word at w):
  moved (layout) our image has the same word at w + a small shift (SHIFTS, or the region's
                 start difference): the data is right but displaced
  text ptr       both words point into .text (VA or RVA), at w or a shift: knock-on of .text
                 shifts (vftables, EH FuncInfo/handlers, SafeSEH table, export address table)
  data ptr       both point into the data sections: knock-on of the data layout (string/name
                 pointers, FuncInfo -> unwind map, import descriptors, export name RVAs)
  content        anything else (literal values, order, padding); listed with its address
"""
import struct
import sys

import pefile

ORIG = r'E:\SH3\GWX\MessageNet.dll'
OURS = r'E:\SH3\build\relink\messagenet\MessageNet.dll'


def regions(pe):
    d = pe.OPTIONAL_HEADER.DATA_DIRECTORY
    iat, imp, exp, lc = d[12], d[1], d[0], d[10]
    return [('IAT', iat.VirtualAddress, iat.VirtualAddress + iat.Size),
            ('own rdata', iat.VirtualAddress + iat.Size, lc.VirtualAddress),
            ('crt rdata+xdata', lc.VirtualAddress, imp.VirtualAddress),
            ('import dir/INT/names', imp.VirtualAddress, exp.VirtualAddress),
            ('edata', exp.VirtualAddress, exp.VirtualAddress + exp.Size)]


SHIFTS = (0, 4, -4, 8, -8, 0x10, -0x10)


def classify(o, n, detail=None):
    """{region: {class: differing bytes}} (module docstring).  detail: list that receives
    (va, class, orig dword, our dword) of the content words."""
    a, b = o.get_memory_mapped_image(), n.get_memory_mapped_image()
    base = o.OPTIONAL_HEADER.ImageBase
    secs = [(s.Name.rstrip(b'\0').decode(), s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize)
            for s in o.sections]

    def kind(v):
        for x in (v - base, v):
            for name, lo, hi in secs:
                if lo <= x < hi:
                    return 'text' if name == '.text' else 'data'
        return None

    def word(m, at):
        return struct.unpack_from('<I', m, at)[0]
    out = {}
    for (name, lo, hi), (_, lo2, hi2) in zip(regions(o), regions(n)):
        c = out.setdefault(name, {})
        rs = lo2 - lo
        for w in range(lo - lo % 4, hi, 4):
            nd = sum(1 for k in range(4) if lo <= w + k < hi and a[w + k] != b[w + k])
            if not nd:
                continue
            x = word(a, w)
            cls = None
            for sh in sorted(set((rs,) + SHIFTS), key=abs):
                if sh and word(b, w + sh) == x:
                    cls = 'moved (layout)'
                    break
            if cls is None:
                for sh in sorted(set((0, rs) + SHIFTS), key=abs):
                    kx, ky = kind(x), kind(word(b, w + sh))
                    if kx and kx == ky and not (x < 0x1000 and word(b, w + sh) < 0x1000):
                        cls = '%s ptr' % kx
                        break
            if cls is None:
                cls = 'content'
                if detail is not None:
                    detail.append((base + w, name, x, word(b, w)))
            c[cls] = c.get(cls, 0) + nd
    return out


def main(argv):
    if '--classify' in argv:
        argv = [x for x in argv if x != '--classify']
        n = pefile.PE(argv[0] if argv else OURS)
        det = []
        tot = {}
        for reg, c in classify(pefile.PE(ORIG), n, det).items():
            print('%-22s %s' % (reg, '  '.join('%s %d' % kv for kv in sorted(c.items()))))
            for k, v in c.items():
                tot[k] = tot.get(k, 0) + v
        print('%-22s %s' % ('total', '  '.join('%s %d' % kv for kv in sorted(tot.items()))))
        for va, reg, x, y in det[:60]:
            print('  content %08x %-20s orig %08x ours %08x' % (va, reg, x, y))
        return
    o = pefile.PE(ORIG)
    n = pefile.PE(argv[0] if argv else r'E:\SH3\build\relink\messagenet\MessageNet.dll')
    a, b = o.get_memory_mapped_image(), n.get_memory_mapped_image()
    for (name, lo, hi), (_, lo2, hi2) in zip(regions(o), regions(n)):
        d = sum(1 for i in range(lo, hi) if a[i] != b[i])
        print('%-22s orig %05x-%05x ours %05x-%05x  %5d differing' % (name, lo, hi, lo2, hi2, d))


if __name__ == '__main__':
    main(sys.argv[1:])
