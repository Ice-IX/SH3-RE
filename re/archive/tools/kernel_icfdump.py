"""Dump link 7.10's ICF qsort arrays of a real link, before and after each sort, with names.

Usage: kernel_icfdump.py <relink dir> <out.json> [rsp]   (default rsp: link.rsp in the dir)

Runs link.exe under dbghook with breakpoints at 0x449019 (the qsort call) and 0x44901f (after
it).  A node holds +0x14 -> COMDAT name, +0x20 -> record; record +0x18 -> module (file name at
+8).  Each sort is recorded as {'before': [[ptr, name, module, size, nrel], ...], 'after': [ptr,
...]}.  Used for Kernel.dll's D3DX ICF survivors (docs/kernel.md); works for any link 7.10 image.
Writes icfdump.rsp / icfdump.dll / icfdump.map into the relink dir (the dir's own outputs stay).
"""
import json, os, struct, sys
sys.path.insert(0, r'E:\SH3\re\tools')
import dbghook

B, OUT = sys.argv[1], sys.argv[2]
RSP = sys.argv[3] if len(sys.argv) > 3 else 'link.rsp'
LINK = r'E:\tools\vc71\bin\link.exe'
sorts = []
names = {}


def cstr(proc, a):
    if not a:
        return ''
    try:
        return proc.read(a, 300).split(b'\0')[0].decode('latin1')
    except OSError:
        return '?'


def before(proc, ctx, addr):
    """Breakpoint at the qsort call: record the array (qsort's stacked arguments) with each
    node's name, module, size and relocation count."""
    base, num, width, cmp = struct.unpack('<4I', proc.read(ctx.Esp, 16))
    raw = proc.read(base, 4 * num)
    ptrs = struct.unpack('<%dI' % num, raw)
    arr = []
    for p in ptrs:
        if p not in names:
            w = struct.unpack('<10I', proc.read(p, 40))
            r = w[8]
            if r:
                rw = struct.unpack('<10I', proc.read(r, 40))
                size, nrel = rw[2] - rw[5], rw[9]
                mod = cstr(proc, proc.u32(rw[6] + 8)) if rw[6] else ''
            else:
                size = nrel = None
                mod = ''
            names[p] = (cstr(proc, w[5]), mod, size, nrel)
        n = names[p]
        # keys can change? size/nrel are static; re-read nrel cheaply not needed
        arr.append([p, n[0], n[1], n[2], n[3]])
    sorts.append({'base': base, 'before': arr})


def after(proc, ctx, addr):
    base, num, width, cmp = struct.unpack('<4I', proc.read(ctx.Esp, 16))
    ptrs = list(struct.unpack('<%dI' % num, proc.read(base, 4 * num)))
    sorts[-1]['after'] = ptrs


lines = [l for l in open(os.path.join(B, RSP)).read().splitlines()
         if not l.startswith(('/OUT', '/MAP', '/VERBOSE'))]
open(os.path.join(B, 'icfdump.rsp'), 'w').write('\n'.join(lines + ['/OUT:icfdump.dll', '/MAP:icfdump.map']) + '\n')
rc = dbghook.run('"%s" @icfdump.rsp' % LINK, B, {0x449019: before, 0x44901f: after})
json.dump(sorts, open(OUT, 'w'))
print('rc', rc, 'sorts', len(sorts), [len(s['before']) for s in sorts])
