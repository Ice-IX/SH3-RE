r"""SH3Sim.act: a compact classification of every function in an address range (sim7_fns.py's
starts), to write a TU's boilerplate quickly: GetClassID constants, IsKindOf chains, allocation
sizes with the constructor called, adjustor thunks, deleting destructors, ExportClass names,
the vftables that hold each function, internal calls, imports and strings.

Usage: python re/tools/sim8_scan.py <lo> <hi> [--imports]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
from symbols import imports_of  # noqa: E402
import sim2_funcs  # noqa: E402
import sim7_fns  # noqa: E402


def short(name):
    if name.startswith('?'):
        return name[1:].split('@@')[0]
    return name


def classify(md, img, s, n, iat, strs):
    """Compact description of the function [s, s+n): shape tags, calls, imports and strings."""
    code = img.read(s, n)
    ins = list(md.disasm(code, s))
    tags, calls, imps, ss = [], [], [], []
    cmps = []
    for k, i in enumerate(ins):
        if i.mnemonic == 'cmp' and i.op_str.startswith('eax, 0x'):
            cmps.append(int(i.op_str.split(', ')[1], 16))
        if i.mnemonic == 'call':
            if i.op_str.startswith('0x'):
                calls.append(int(i.op_str, 16))
            elif 'ptr [0x' in i.op_str:
                a = int(i.op_str.split('[')[1].rstrip(']'), 16)
                imps.append(short(iat.get(a, hex(a))))
        if i.mnemonic == 'jmp' and 'ptr [0x' in i.op_str:
            a = int(i.op_str.split('[')[1].rstrip(']'), 16)
            imps.append('jmp ' + short(iat.get(a, hex(a))))
        for tok in i.op_str.replace(',', ' ').replace('[', ' ').replace(']', ' ').split():
            if tok.startswith('0x'):
                v = int(tok, 16)
                if v in strs:
                    ss.append(strs[v][:40])
        if i.mnemonic == 'push' and i.op_str.startswith('0x') and k + 2 < len(ins):
            pass
    if len(ins) >= 2 and ins[0].mnemonic == 'mov' and ins[0].op_str.startswith('eax, 0x') and ins[1].mnemonic == 'ret':
        tags.append('ID %s' % ins[0].op_str.split(', ')[1])
    if len(ins) >= 2 and ins[0].mnemonic in ('sub', 'add') and ins[0].op_str.startswith('ecx') and ins[1].mnemonic == 'jmp':
        tags.append('THUNK %s %s -> %s' % (ins[0].mnemonic, ins[0].op_str.split(', ')[1], ins[1].op_str))
    if cmps and any(c > 0x1000 for c in cmps) and 'IsKindOf' in ' '.join(imps):
        tags.append('KINDOF ' + ' '.join('%x' % c for c in cmps))
    for k, i in enumerate(ins):
        if i.mnemonic == 'call' and 'EngAlloc' in iat.get(int(i.op_str.split('[')[1].rstrip(']'), 16) if 'ptr [0x' in i.op_str else 0, ''):
            sz = None
            for j in range(max(0, k - 4), k):
                if ins[j].mnemonic == 'push' and ins[j].op_str.startswith('0x'):
                    sz = int(ins[j].op_str, 16)
            nxt = [x for x in ins[k + 1:k + 14] if x.mnemonic == 'call' and x.op_str.startswith('0x')]
            tags.append('NEW %s -> %s' % (hex(sz) if sz else '?', nxt[0].op_str if nxt else '-'))
    if any('EngFree' in x for x in imps) and any(i.mnemonic == 'test' and ', 1' in i.op_str for i in ins):
        tags.append('DELDTOR')
    return tags, calls, imps, ss


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    img = Image(sim2_funcs.IMAGE)
    iat = {v: k for k, v in imports_of(sim2_funcs.IMAGE).items()}
    strs = sim2_funcs.load_strings()
    starts, callers, vft = sim7_fns.scan(img)
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for i, s in enumerate(starts):
        if not lo <= s < hi:
            continue
        end = starts[i + 1] if i + 1 < len(starts) else sim7_fns.TEXT[1]
        n = len(img.read(s, end - s).rstrip(b'\xcc'))
        tags, calls, imps, ss = classify(md, img, s, n, iat, strs)
        cl = callers.get(('ok', s), [])
        line = '%08x %4x c%-2d %s' % (s, n, len(cl), ' '.join('v%x' % v for v in vft.get(s, [])[:3]))
        if tags:
            line += ' | ' + '; '.join(tags)
        if calls:
            line += ' | calls ' + ' '.join('%x' % c for c in sorted(set(calls))[:8])
        if '--imports' in argv and imps:
            line += ' | ' + ' '.join(sorted(set(imps))[:8])
        if ss:
            line += ' | "' + '", "'.join(ss[:3]) + '"'
        print(line)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
