"""Aligned instruction diff of one compiled function against the original (copy of mt_cmp.py
that tolerates masked bytes which no longer decode, e.g. next to jump tables).

Usage: cm_cmp.py <TU.cpp> <symbol-substring> <orig-addr> [--context N] [--image IMAGE]
Relocated fields are masked in both listings; branch targets are printed as offsets from the
function start.  Unlike sh3match --show this realigns after an inserted/removed instruction,
which is what a 3 KB function needs.
"""
import argparse
import difflib
import os
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def listing(code, base, masked):
    """[(offset, text)] of the code with the masked (relocated) byte offsets zeroed and
    branch targets as function offsets."""
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for ins in md.disasm(bytes(code), base):
        off = ins.address - base
        b = bytearray(ins.bytes)
        for i in range(len(b)):
            if off + i in masked:
                b[i] = 0
        text = '%s %s' % (ins.mnemonic, ins.op_str)
        if ins.mnemonic.startswith('j') or ins.mnemonic == 'call':
            if ins.op_str.startswith('0x'):
                t = int(ins.op_str, 16) - base
                text = '%s +%#x' % (ins.mnemonic, t) if 0 <= t < len(code) else '%s <ext>' % ins.mnemonic
        if any(off + i in masked for i in range(len(ins.bytes))):
            # mask displacements/immediates that are relocated
            md2 = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            ins2 = list(md2.disasm(bytes(b), 0))
            text = ("%s %s" % (ins2[0].mnemonic, ins2[0].op_str)) if ins2 else "(masked)"
            if ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
                text = ins.mnemonic + ' <reloc>'
        out.append((off, text))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('sym')
    ap.add_argument('addr')
    ap.add_argument('--context', type=int, default=3)
    ap.add_argument('--image', default=None)
    a = ap.parse_args(argv)
    proj, cfg = sh3match.find_build_json(a.cpp)
    img = Image(a.image or sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    out = os.path.join(os.environ.get('TEMP', '.'), 'mt_cmp_%d.obj' % os.getpid())
    sh3match.compile_tu(a.cpp, proj, cfg, out)
    obj = CoffObject.load(out)
    os.remove(out)
    cands = [(n, s) for n, s in sh3match.compiled_functions(obj) if a.sym in n]
    if not cands:
        raise SystemExit('no function matching %r' % a.sym)
    name, sec = cands[0]
    addr = int(a.addr, 16)
    code = sec.data
    masked = set()
    for r in sec.relocs:
        masked.update(range(r.offset, r.offset + 4))
    orig = sh3match.read_upto(img, addr, len(code) + 64)
    # original masks: same relocations are unknown; mask 4-byte fields that look like VAs/IAT
    omask = set()
    base = img.base
    for i in range(len(orig) - 3):
        v = struct.unpack_from('<I', orig, i)[0]
        if base + 0x1000 <= v < base + 0x10000:
            omask.update(range(i, i + 4))
    mine = listing(code, 0x1000000, masked)
    theirs = listing(orig[:len(code) + 64], 0x2000000, omask)
    A = [t for _, t in mine]
    B = [t for _, t in theirs]
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    print('%s: %d vs %d instructions, ratio %.3f' % (name, len(A), len(B), sm.ratio()))
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            if i2 - i1 > 2 * a.context:
                for k in range(i1, i1 + a.context):
                    print('  %04x %-40s %04x %s' % (mine[k][0], A[k], theirs[j1 + k - i1][0], B[j1 + k - i1]))
                print('  ...')
                for k in range(i2 - a.context, i2):
                    print('  %04x %-40s %04x %s' % (mine[k][0], A[k], theirs[j1 + k - i1][0], B[j1 + k - i1]))
            else:
                for k in range(i1, i2):
                    print('  %04x %-40s %04x %s' % (mine[k][0], A[k], theirs[j1 + k - i1][0], B[j1 + k - i1]))
            continue
        n = max(i2 - i1, j2 - j1)
        for k in range(n):
            l = '%04x %-40s' % (mine[i1 + k][0], A[i1 + k]) if i1 + k < i2 else ' ' * 45
            r = '%04x %s' % (theirs[j1 + k][0], B[j1 + k]) if j1 + k < j2 else ''
            print('! %s %s' % (l, r))


if __name__ == '__main__':
    main(sys.argv[1:])
