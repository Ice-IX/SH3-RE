r"""x87cmp.py: the x87 instruction stream of a function, ours against the original 1.4b image (static: disassembly
only; docs/stability/FLOAT_RESTORE.md).  From the float-faithfulness audit's fpcmp.py / show.py (2026-11-29).

  x87cmp.py IMAGE ORIGADDR LEN NEW [--map MAP] [--symbol SYM] [--txt]
      unified diff of one function: the original's [ORIGADDR, ORIGADDR+LEN) against ours (NEW, its .map next to
      it or --map; ours found by --symbol, else by the original address's name in re/progress), x87 only
      (default) or the whole instruction text (--txt)
  x87cmp.py --all OUTJSON BUILD [IMAGE ...]
      every function of the re/progress reports (needs re/progress) against a build.cmd output folder BUILD
      (sh3.exe / sh3.map, Kernel.dll / Kernel.map, dlls\<image>\X.dll): counts per image, the details -> OUTJSON

The x87 stream: only the x87 instructions, memory operands normalised (S4 / S8 = a 4 / 8-byte stack slot, M4[off]
= a member at that displacement, G4 = a global, K4(v) / K8(v) = a read-only constant by its value), registers
st(i) kept (an ebp operand is a stack slot only after a mov ebp, esp prologue); equal streams mean the same float operations on the same kinds of operands in the same order.
Library: stream(pe, va, end) -> (text lines, x87 lines); ours_range(new_path, map, symbol); diff(a, b)."""
import bisect
import difflib
import glob
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

MAPRE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$', re.I)


def _cs():
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    return md


class PE:
    def __init__(self, path):
        import pefile
        self.pe = pefile.PE(path, fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.size = self.pe.OPTIONAL_HEADER.SizeOfImage
        self.img = self.pe.get_memory_mapped_image()
        self.ro = []
        for s in self.pe.sections:
            a = self.base + s.VirtualAddress
            if not (s.Characteristics & 0x80000000):
                self.ro.append((a, a + max(s.Misc_VirtualSize, s.SizeOfRawData)))

    def read(self, va, n):
        o = va - self.base
        return self.img[o:o + n]

    def inimg(self, a):
        return self.base <= a < self.base + self.size

    def readonly(self, a):
        return any(lo <= a < hi for lo, hi in self.ro)


def mapsyms(mp):
    """({name: va}, {name: {obj stem: va}}, sorted code starts) of a link map."""
    byname, byobj, starts = {}, {}, set()
    for line in open(mp, encoding='latin1'):
        m = MAPRE.match(line)
        if not m or m.group(1) != '0001':
            continue
        va = int(m.group(4), 16)
        name, obj = m.group(3), m.group(5).split(':')[-1].lower()
        starts.add(va)
        byname.setdefault(name, va)
        byobj.setdefault(name, {})[os.path.splitext(obj)[0]] = va
    return byname, byobj, sorted(starts)


def _fmtmem(pe, ins, op, frame_ebp=True):
    from capstone import x86 as X
    m = op.mem
    sz = op.size
    if m.base == 0 and m.index == 0 and pe.inimg(m.disp & 0xffffffff):
        a = m.disp & 0xffffffff
        if pe.readonly(a):
            b = pe.read(a, sz)
            try:
                if sz == 4 and ins.mnemonic.startswith('fi'):
                    v = struct.unpack('<i', b)[0]
                elif sz == 4:
                    v = repr(struct.unpack('<f', b)[0])
                elif sz == 8 and ins.mnemonic.startswith('fi'):
                    v = struct.unpack('<q', b)[0]
                elif sz == 8:
                    v = repr(struct.unpack('<d', b)[0])
                elif sz == 2:
                    v = struct.unpack('<h', b)[0]
                else:
                    v = b.hex()
            except struct.error:
                v = '?'
            return 'K%d(%s)' % (sz, v)
        return 'G%d' % sz
    if pe.inimg(m.disp & 0xffffffff):
        return 'G%d%s' % (sz, '[i*%d]' % m.scale if m.index else '[r]')
    if (m.base == X.X86_REG_ESP or (m.base == X.X86_REG_EBP and frame_ebp)) and m.index == 0:
        return 'S%d' % sz
    return 'M%d[%s%x]' % (sz, '+i*%d' % m.scale if m.index else '', m.disp & 0xffffffff)


def stream(pe, va, end):
    """(instruction text with image addresses masked, x87 stream) of [va, end) (up to the first int3)."""
    from capstone import x86 as X
    md = _cs()
    txt, x87 = [], []
    insns = list(md.disasm(pe.read(va, end - va), va))
    # ebp is the frame pointer only from a `mov ebp, esp` on, until another write to it (in layout order): VC7.1
    # often keeps `this` there, and then [ebp + x] is a member, not a stack slot.  (Without a frame prologue the
    # function's ebp is treated as a frame register, as fpcmp.py did.)
    frame_ebp = not any(i.mnemonic == 'mov' and i.op_str == 'ebp, esp' for i in insns[:6])
    for ins in insns:
        if ins.mnemonic == 'int3':
            break
        if ins.mnemonic == 'mov' and ins.op_str == 'ebp, esp':
            frame_ebp = True
        elif ins.mnemonic in ('mov', 'lea', 'xor', 'sub', 'add') and ins.op_str.startswith('ebp,'):
            frame_ebp = False

        def sub(mm):
            a = int(mm.group(0), 16)
            if va <= a < end:
                return 'L+%x' % (a - va)
            return 'ADDR' if pe.inimg(a) else mm.group(0)
        txt.append(re.sub(r'0x[0-9a-f]{6,8}', sub, '%s %s' % (ins.mnemonic, ins.op_str)))
        mn = ins.mnemonic
        if mn.startswith('f') and mn != 'fwait':
            ops = []
            for op in ins.operands:
                if op.type == X.X86_OP_MEM:
                    ops.append(_fmtmem(pe, ins, op, frame_ebp))
                elif op.type == X.X86_OP_REG:
                    ops.append(ins.reg_name(op.reg))
                else:
                    ops.append('imm')
            x87.append(mn + ' ' + ','.join(ops))
    return txt, x87


def ours_range(new_path, map_path, symbol, obj=None):
    """(PE, va, end) of our function `symbol` (end: the next code symbol of the map, at most 0x8000 on)."""
    byname, byobj, starts = mapsyms(map_path)
    va = byobj.get(symbol, {}).get(obj) if obj else None
    if va is None:
        va = byname.get(symbol)
    if va is None:
        raise KeyError('%s not in %s' % (symbol, map_path))
    j = bisect.bisect_right(starts, va)
    end = min(starts[j] if j < len(starts) else va + 0x8000, va + 0x8000)
    return PE(new_path), va, end


def diff(a, b):
    """(number of differing lines, difflib opcodes) of two streams."""
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    ops = sm.get_opcodes()
    return sum(max(i2 - i1, j2 - j1) for op, i1, i2, j1, j2 in ops if op != 'equal'), ops


def only_inserted(a, b):
    """The lines b adds to a when a is a subsequence of b (the original's stream kept in order, ours with extra
    lines: a fix's own code), else None."""
    _, ops = diff(a, b)
    if any(op in ('delete', 'replace') for op, i1, i2, j1, j2 in ops):
        return None
    return [ln for op, i1, i2, j1, j2 in ops if op == 'insert' for ln in b[j1:j2]]


def original_path(image):
    if image == 'sh3exe':
        import toolpaths
        return os.path.join(toolpaths.ROOT, 'vanilla', 'sh3.exe.vanilla')
    import dll_recipes
    return dll_recipes.RECIPES[image]['original']


# ------------------------------------------------------------------------------------------------ whole image
def _reports(image):
    import toolpaths
    prog = os.path.join(toolpaths.ROOT, 're', 'progress')
    out = {}
    for p in sorted(glob.glob(os.path.join(prog, image, '**', '*.json'), recursive=True)):
        try:
            rep = json.load(open(p))
        except ValueError:
            continue
        if not isinstance(rep, dict) or 'functions' not in rep:
            continue
        if not p.lower().endswith('.ltcg.json') and os.path.exists(p[:-5] + '.ltcg.json'):
            continue
        for g in rep['functions']:
            out.setdefault(g['address'].lower(), (g, rep['tu']))
    return out


def build_paths(build, image):
    if image == 'sh3exe':
        return os.path.join(build, 'sh3.exe'), os.path.join(build, 'sh3.map')
    if image == 'kernel':
        return os.path.join(build, 'Kernel.dll'), os.path.join(build, 'Kernel.map')
    p = os.path.join(build, 'dlls', image, os.path.basename(original_path(image)))
    return p, os.path.splitext(p)[0] + '.map'


def run_image(build, image):
    np_, mp = build_paths(build, image)
    O, N = PE(original_path(image)), PE(np_)
    byname, byobj, nstarts = mapsyms(mp)
    reps = _reports(image)
    ostarts = sorted(int(a, 16) for a in reps)
    res = []
    for a, (g, tu) in sorted(reps.items()):
        ova = int(a, 16)
        i = bisect.bisect_right(ostarts, ova)
        oend = min(ostarts[i] if i < len(ostarts) else ova + 0x8000, ova + 0x8000)
        names = [g.get('symbol')] + list(g.get('aliases') or [])
        stem = os.path.splitext(os.path.basename(tu or ''))[0].lower()
        nva = next((byobj[x][stem] for x in names if x and x in byobj and stem in byobj[x]), None)
        if nva is None:
            nva = next((byname[x] for x in names if x and x in byname), None)
        rec = {'addr': a, 'sym': g.get('symbol'), 'status': g.get('status'), 'tu': tu}
        if nva is not None:
            j = bisect.bisect_right(nstarts, nva)
            nend = min(nstarts[j] if j < len(nstarts) else nva + 0x8000, nva + 0x8000)
            to, xo = stream(O, ova, oend)
            tn, xn = stream(N, nva, nend)
            rec.update(ours='%08x' % nva, masked_diff=diff(to, tn)[0], x87_o=len(xo), x87_n=len(xn),
                       x87_diff=diff(xo, xn)[0])
        res.append(rec)
    return res


def main(argv):
    if argv and argv[0] == '--all':
        out, build = argv[1], argv[2]
        import dll_recipes
        imgs = argv[3:] or (list(dll_recipes.RECIPES) + ['sh3exe'])
        allres = {}
        total = 0
        for im in imgs:
            r = run_image(build, im)
            allres[im] = r
            n = sum(1 for x in r if x.get('x87_diff'))
            total += n
            print('%-16s functions %5d  x87-stream differs %4d' % (im, len(r), n))
        print('total x87-stream differences: %d' % total)
        with open(out, 'w') as f:
            json.dump(allres, f, indent=0)
        return 0
    args = [a for a in argv if not a.startswith('--')]
    image, oaddr, olen, new = args[0], int(args[1], 16), int(args[2], 0), args[3]
    mp = argv[argv.index('--map') + 1] if '--map' in argv else os.path.splitext(new)[0] + '.map'
    sym = argv[argv.index('--symbol') + 1] if '--symbol' in argv else None
    if sym is None:
        sym = _reports(image)['%08x' % oaddr][0]['symbol']
    O = PE(original_path(image))
    N, nva, nend = ours_range(new, mp, sym)
    to, xo = stream(O, oaddr, oaddr + olen)
    tn, xn = stream(N, nva, nend)
    a, b = (to, tn) if '--txt' in argv else (xo, xn)
    print('%s  original 0x%x / ours 0x%x  (%d / %d lines)' % (sym, oaddr, nva, len(a), len(b)))
    for ln in difflib.unified_diff(a, b, 'original', 'ours', lineterm='', n=2):
        print(ln)
    return 0 if a == b else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
