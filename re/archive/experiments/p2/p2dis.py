"""dis.py orig IMAGE ADDR [ADDR...] | dis.py new DLL ADDR|SYM ...  : disassemble a function until the
next known function start (or ret with no later branch target), with names for relocated operands,
imports and calls.  Analysis aid for package p2."""
import bisect, glob, json, os, re, struct, sys
import capstone, pefile
sys.path.insert(0, 'E:/SH3/re/tools')
import dll_recipes

MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:(f)\s+)?(?:(i)\s+)?(\S+)\s*$', re.I)


def load(kind, arg):
    names = {}
    if kind == 'orig':
        r = dll_recipes.RECIPES[arg]
        path = r['original']
        for p in glob.glob('E:/SH3/re/progress/%s/**/*.json' % arg, recursive=True):
            for f in json.load(open(p))['functions']:
                names[int(f['address'], 16)] = f['symbol']
        pe = pefile.PE(path)
        if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
            for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
                if e.name:
                    names[pe.OPTIONAL_HEADER.ImageBase + e.address] = e.name.decode()
    else:
        path = arg
        mp = os.path.splitext(arg)[0] + '.map'
        for line in open(mp, encoding='latin1'):
            m = MAPLINE.match(line)
            if m and int(m.group(1), 16) > 0:
                names.setdefault(int(m.group(4), 16), m.group(3))
        pe = pefile.PE(path)
    base = pe.OPTIONAL_HEADER.ImageBase
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        for i in d.imports:
            names[i.address] = 'imp:' + (i.name.decode() if i.name else '#%d' % i.ordinal)
    return pe, names


def main():
    kind, arg = sys.argv[1], sys.argv[2]
    pe, names = load(kind, arg)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    starts = sorted(a for a in names if a < base + 0x100000)
    rev = {v: k for k, v in names.items()}
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for a in sys.argv[3:]:
        try:
            va = int(a, 16)
        except ValueError:
            va = rev[a]
        i = bisect.bisect_right(starts, va)
        end = starts[i] if i < len(starts) else va + 0x400
        end = min(end, va + 0x2000)
        print('==== %08x %s (to %08x)' % (va, names.get(va, '?'), end))
        code = img[va - base:end - base]
        for ins in md.disasm(code, va):
            s = ins.op_str
            def rep(m):
                v = int(m.group(0), 16)
                if v in names:
                    return names[v]
                j = bisect.bisect_right(starts, v) - 1
                if v >= base and j >= 0 and v - starts[j] < 0x100 and starts[j] >= base + 0x1000:
                    pass
                return m.group(0)
            s = re.sub(r'0x[0-9a-f]{6,8}', rep, s)
            print('  %08x  %-24s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, s))
            if ins.mnemonic == 'int3':
                break


main()
