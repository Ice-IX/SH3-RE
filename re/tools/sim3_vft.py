r"""SH3Sim.act: dump vftables (slot, target, import name or Ghidra size) and, with --refs, the
code addresses that store or reference each table.  docs/sh3sim.md.

Usage: python re/tools/sim3_vft.py <vft> [<vft> ...] [--refs]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
from symbols import imports_of  # noqa: E402
import sim2_funcs  # noqa: E402

TEXT = (0x10001000, 0x10033000)


def slots(img, va, iat):
    out = []
    while True:
        (t,) = struct.unpack('<I', img.read(va + 4 * len(out), 4))
        if not (TEXT[0] <= t < TEXT[1]):
            break
        out.append(t)
    return out


def main(argv):
    refs = '--refs' in argv
    argv = [a for a in argv if not a.startswith('--')]
    img = Image(sim2_funcs.IMAGE)
    iat = {v: k for k, v in imports_of(sim2_funcs.IMAGE).items()}
    funcs = {a: (n, s) for a, n, s, _, _ in sim2_funcs.load_functions()}
    code = img.read(TEXT[0], 0x31690)
    for a in argv:
        va = int(a, 16)
        print('== vftable %08x' % va)
        for i, t in enumerate(slots(img, va, iat)):
            note = ''
            if t in funcs:
                note = 'size %x' % funcs[t][0]
            # a jmp [IAT] thunk
            b = img.read(t, 6)
            if b[:2] == b'\xff\x25':
                note = 'thunk ' + iat.get(struct.unpack('<I', b[2:])[0], '?')
            print('  %2d +%02x %08x %s' % (i, 4 * i, t, note))
        if refs:
            pat = struct.pack('<I', va)
            j = code.find(pat)
            hits = []
            while j >= 0:
                hits.append('%08x' % (TEXT[0] + j))
                j = code.find(pat, j + 1)
            print('  refs:', ' '.join(hits))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
