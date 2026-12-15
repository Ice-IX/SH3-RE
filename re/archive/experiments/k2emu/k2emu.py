"""k2emu.py: re/tools/emucheck.py with preset memory, a fake D3D device and scripted callees
(package K2 of docs/dll-rebuild/KERNEL_ASSESSMENT.md; the evidence of docs/dll-rebuild/K2.md).

usage: python k2emu.py [OPTION SPEC] ... -- <emucheck arguments>
  --set NAME[+OFF]=VALUE[:SIZE]  write VALUE (little endian, SIZE bytes, default 4) into both images at
                                 the named global (original by its known name, ours by the link map)
  --dev NAME                     set the named global to a fake IDirect3DDevice9 at 0x00800000; its
                                 vtable (0x00801000) slot i points to 0x00900000 + 16*i, and every slot's
                                 callee-pop count comes from the SDK's d3d9.h, so the call trace names
                                 the slot (indirect:0x00900000 + 4 * vtable offset)
  --mem ADDR=HEX                 overlay fixed bytes at ADDR (generated memory) in every case
  --code ADDR=HEX                real code (e.g. B8 imm32 C3 = return imm) for a call to an indirect
  --code imp:DLL!NAME=HEX        address or to an import; such calls are recorded without arguments
  --reg NAME=VALUE               fixed input register (eax ... ebp)
  --name NAME=ORIGVA,NEWVA       name an unnamed static on both sides (compared by name)
Also adds the stdcall pop counts of the wsock32 imports cServer uses.  Otherwise emucheck runs
unchanged (it executes single original functions from a copy of the original DLL, QUESTIONS.md Q5).
"""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import emucheck  # noqa: E402
import toolpaths  # noqa: E402

DEV, VTBL, SLOTS = 0x00800000, 0x00801000, 0x00900000
D3D9_H = os.path.join(toolpaths.TOOLS, 'dxsdk_2003', 'Include', 'd3d9.h')


def device_pops(iface='IDirect3DDevice9'):
    """Callee-pop bytes of every vtable slot of `iface` (STDMETHOD order of d3d9.h)."""
    text = open(D3D9_H).read()
    body = text[text.index('DECLARE_INTERFACE_(%s' % iface):]
    body = body[:body.index('};')]
    pops = []
    for m in re.finditer(r'STDMETHOD_?\(([^)]*)\)\s*\((THIS_?)([^)]*)\)', body):
        args = m.group(3).strip()
        n = 0 if m.group(2) == 'THIS' or not args else args.count(',') + 1
        pops.append(4 * (1 + n))
    return pops


emucheck.IMPORT_POP.update({'wsock32.dll!socket': 12, 'wsock32.dll!htons': 4, 'wsock32.dll!bind': 12,
                            'wsock32.dll!listen': 8, 'wsock32.dll!select': 20, 'wsock32.dll!accept': 12,
                            'wsock32.dll!closesocket': 4, 'wsock32.dll!recv': 16, 'wsock32.dll!send': 16,
                            'wsock32.dll!connect': 12, 'wsock32.dll!inet_addr': 4,
                            'wsock32.dll!gethostbyname': 4})
sets, overlays, pops_extra, regs, names = [], {}, [], {}, []
argv = sys.argv[1:]
while argv and argv[0] in ('--set', '--dev', '--mem', '--code', '--reg', '--name'):
    opt, spec = argv[0], argv[1]
    argv = argv[2:]
    if opt == '--name':
        n, v = spec.split('=', 1)
        o, w = v.split(',')
        names.append((n, int(o, 16), int(w, 16)))
    elif opt == '--code':
        a, h = spec.split('=', 1)
        key = a if a.startswith('imp:') else 'indirect:0x%08x' % int(a, 0)
        emucheck.INTRINSICS[key] = bytes.fromhex(h)
    elif opt == '--reg':
        n, v = spec.split('=', 1)
        regs[n] = int(v, 0)
    elif opt == '--dev':
        sets.append((spec, 0, DEV, 4))
        pops = device_pops()
        overlays[DEV] = struct.pack('<I', VTBL)
        overlays[VTBL] = b''.join(struct.pack('<I', SLOTS + 16 * i) for i in range(len(pops)))
        for i, p in enumerate(pops):
            pops_extra += ['--pop', '%x=%d' % (SLOTS + 16 * i, p)]
    elif opt == '--mem':
        a, h = spec.split('=', 1)
        overlays[int(a, 0)] = bytes.fromhex(h)
    else:
        lhs, rhs = spec.split('=', 1)
        off = 0
        if '+' in lhs:
            lhs, o = lhs.rsplit('+', 1)
            off = int(o, 0)
        size = 4
        if ':' in rhs:
            rhs, s = rhs.split(':')
            size = int(s)
        sets.append((lhs, off, int(rhs, 0), size))
if argv and argv[0] == '--':
    argv = argv[1:]
argv = argv + pops_extra

_page_content = emucheck.page_content


def page_content(seed, case, page, fill):
    out = bytearray(_page_content(seed, case, page, fill))
    for a, b in overlays.items():
        for i, byte in enumerate(b):
            if page <= a + i < page + emucheck.PAGE:
                out[a + i - page] = byte
    return bytes(out)


_make_inputs = emucheck.make_inputs


def make_inputs(*a, **k):
    r = _make_inputs(*a, **k)
    r[0].update(regs)
    return r


_emulate = emucheck.emulate


def emulate(side, *a, **k):
    if not getattr(side, '_k2_patched', False):
        buf = bytearray(side.image_bytes)
        for name, off, val, size in sets:
            va = side.by_name.get(name)
            if va is None:
                raise SystemExit('k2emu: %s not known on side %s' % (name, side.label))
            o = va + off - side.lo
            buf[o:o + size] = (val & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
        side.image_bytes = bytes(buf)
        side._k2_patched = True
    return _emulate(side, *a, **k)


_side_init = emucheck.Side.__init__


def side_init(self, label, *a, **k):
    _side_init(self, label, *a, **k)
    for n, o, w in names:
        va = o if label == 'original' else w
        self.pe.add_name(va, n)
        self.by_name.setdefault(n, va)


emucheck.page_content = page_content
emucheck.make_inputs = make_inputs
emucheck.emulate = emulate
emucheck.Side.__init__ = side_init

if __name__ == '__main__':
    sys.exit(emucheck.main(argv))
