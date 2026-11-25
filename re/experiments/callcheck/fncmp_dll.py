"""fncmp.py A_DIR B_DIR [--show N]: compare every function of two of OUR Kernel.dll builds (build_kernel.py
outputs with Kernel.map) instruction by instruction, with relocated operands and branch / call targets
replaced by symbol name + offset (the layouts differ), jump tables as offsets into the function, and data
operands by name only at offset 0 (an unnamed static is named after whatever symbol precedes it, which
differs between layouts).  The D3DX / CRT library functions are skipped (library code).  Prints the game
functions whose code differs (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 11: KERNEL_MSAA against
build_base.py's build of the same sources without it).

callcheck copy (2026-11-24): any image.  FNCMP_DLL names the DLL file in both directories (default
Kernel.dll; e.g. FNCMP_DLL=SH3Collisions.act), its .map next to it."""
import bisect
import os
import re
import struct
import sys

import capstone
import pefile

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)


class Img:
    def __init__(self, d):
        dll = os.environ.get('FNCMP_DLL', 'Kernel.dll')
        self.pe = pefile.PE(os.path.join(d, dll))
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.raw = self.pe.get_memory_mapped_image()
        self.syms = {}
        for line in open(os.path.join(d, os.path.splitext(dll)[0] + '.map'), encoding='latin1'):
            m = MAPLINE.match(line)
            if m and int(m.group(1), 16) > 0:
                va = int(m.group(4), 16)
                self.syms[va] = min(self.syms.get(va, m.group(3)), m.group(3))
        self.addrs = sorted(self.syms)
        self.relocs = set()
        for blk in getattr(self.pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)
        text = [s for s in self.pe.sections if s.Name.startswith(b'.text')][0]
        self.t0 = self.base + text.VirtualAddress
        self.t1 = self.t0 + text.Misc_VirtualSize

    def name(self, va):
        i = bisect.bisect_right(self.addrs, va) - 1
        if i < 0:
            return '0x%x' % va
        a = self.addrs[i]
        return '%s+%x' % (self.syms[a], va - a)

    def funcs(self):
        out = {}
        for i, a in enumerate(self.addrs):
            if self.t0 <= a < self.t1:
                nxt = self.addrs[i + 1] if i + 1 < len(self.addrs) else self.t1
                out[self.syms[a]] = (a, min(nxt, self.t1) - a)
        return out

    def is_code(self, v):
        return self.t0 <= v < self.t1

    def tname(self, v):
        """a relocated operand: code by symbol name (+offset), data by name only at offset 0 (the data
        layouts differ: an unnamed static is named after whatever symbol precedes it)"""
        n = self.name(v)
        if self.is_code(v):
            return n
        return n if n.endswith('+0') else '<data>'

    def norm(self, va, size):
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        code = self.raw[va - self.base: va - self.base + size]
        # jump tables: relocated displacements of `[reg*4 + table]` inside the function; the code ends at
        # the first table
        cut = va + size
        for ins in md.disasm(code, va):
            if '*4 + 0x' in ins.op_str:
                for off in range(ins.size - 3):
                    if ins.address + off in self.relocs:
                        t = struct.unpack_from('<I', ins.bytes, off)[0]
                        if va < t < cut:
                            cut = t
        out = []
        for ins in md.disasm(code[:cut - va], va):
            s = ins.mnemonic + ' ' + ins.op_str
            # relocated dwords inside the instruction
            for off in range(ins.size - 3):
                if ins.address + off in self.relocs:
                    v = struct.unpack_from('<I', ins.bytes, off)[0]
                    s = s.replace('0x%x' % v, ('.+%x' % (v - va)) if va <= v < va + size else self.tname(v))
            if ins.mnemonic.startswith(('j', 'call', 'loop')) and ins.op_str.startswith('0x'):
                t = int(ins.op_str, 16)
                s = ins.mnemonic + ' ' + ('.+%x' % (t - va) if va <= t < va + size else '<%s>' % self.name(t))
            out.append(s)
        # trailing padding
        while out and out[-1] in ('int3 ', 'nop '):
            out.pop()
        # the jump tables' entries (offsets into the function)
        a = cut
        while a + 4 <= va + size and a in self.relocs:
            t = struct.unpack_from('<I', self.raw, a - self.base)[0]
            out.append('table .+%x' % (t - va))
            a += 4
        return out


def main(argv):
    a, b = Img(argv[0]), Img(argv[1])
    show = int(argv[argv.index('--show') + 1]) if '--show' in argv else 0
    fa, fb = a.funcs(), b.funcs()
    common = sorted(n for n in set(fa) & set(fb) if not re.search(r'D3DX|^\?(c|sse|sse2|x3d|x86)_|CCodec|^__|^_$', n))
    diff = []
    for n in common:
        x = a.norm(*fa[n])
        y = b.norm(*fb[n])
        if x != y:
            diff.append((n, len(x), len(y)))
    print('functions: A %d, B %d, common %d, only A %d, only B %d' % (len(fa), len(fb), len(common),
                                                                      len(set(fa) - set(fb)), len(set(fb) - set(fa))))
    for n in sorted(set(fa) - set(fb)):
        print('  only A: %s' % n)
    for n in sorted(set(fb) - set(fa)):
        print('  only B: %s' % n)
    print('differing: %d' % len(diff))
    for n, lx, ly in diff:
        print('  %s: %d / %d instructions' % (n, lx, ly))
        if show:
            x = a.norm(*fa[n])
            y = b.norm(*fb[n])
            import difflib
            for line in list(difflib.unified_diff(x, y, lineterm='', n=1))[:show]:
                print('      ' + line)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
