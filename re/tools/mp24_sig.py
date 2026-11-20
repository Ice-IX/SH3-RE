r"""mp24_sig.py TU_BASENAME SUBSTR [ORIGADDR|-] [N]: newest E:\SH3\build\show_obj\TU.*.obj (sh3match --show); for each function whose name
contains SUBSTR: size, and the first N instructions next to the original's (if ORIGADDR).

Multiplayer.act experiment helper (twenty-fourth pass); the original is read from
E:\SH3\vanilla\steam\Multiplayer.act.  A negative N instead prints a difflib instruction-match
count (addresses masked) of each such function against the original."""
import glob, os, sys
sys.path.insert(0, r'E:\SH3\re\tools')
import capstone, pefile
import clemit

tu, sub = sys.argv[1], sys.argv[2]
orig = int(sys.argv[3], 16) if len(sys.argv) > 3 and sys.argv[3] != '-' else None
n = int(sys.argv[4]) if len(sys.argv) > 4 else 0
objs = sorted(glob.glob(r'E:\SH3\build\show_obj\%s.*.obj' % tu), key=os.path.getmtime)
fs = clemit.obj_functions(objs[-1])
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for f in fs:
    if sub in f.name:
        ins = list(md.disasm(f.data, 0))
        print('   %s size 0x%x' % (f.name[:60], f.size))
        if n:
            o = []
            if orig:
                pe = pefile.PE(r'E:\SH3\vanilla\steam\Multiplayer.act', fast_load=True)
                o = list(md.disasm(pe.get_data(orig - pe.OPTIONAL_HEADER.ImageBase, 0x800), 0))
            for k in range(n):
                a = '%s %s' % (ins[k].mnemonic, ins[k].op_str) if k < len(ins) else ''
                b = '%s %s' % (o[k].mnemonic, o[k].op_str) if k < len(o) else ''
                print('      %-40s %s %s' % (a[:40], '  ' if a == b else '!=', b[:40]))

if n < 0 and orig:
    import difflib, re
    pe = pefile.PE(r'E:\SH3\vanilla\steam\Multiplayer.act', fast_load=True)
    for f in fs:
        if sub in f.name:
            ours = [re.sub(r'0x[0-9a-f]{5,}', 'X', '%s %s' % (i.mnemonic, i.op_str)) for i in md.disasm(f.data, 0)]
            o = []
            for i in md.disasm(pe.get_data(orig - pe.OPTIONAL_HEADER.ImageBase, f.size + 0x100), 0):
                o.append(re.sub(r'0x[0-9a-f]{5,}', 'X', '%s %s' % (i.mnemonic, i.op_str)))
                if i.mnemonic == 'int3': break
            o = [x for x in o if x != 'int3 ']
            sm = difflib.SequenceMatcher(None, ours, o, autojunk=False)
            print('      insn match %d/%d (orig %d)' % (sum(b.size for b in sm.get_matching_blocks()), len(ours), len(o)))
