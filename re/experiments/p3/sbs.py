r"""sbs.py IMAGE NEWDLL FUNC [--orig COPY] [--width N] [--plain]: side-by-side disassembly of one function,
the original (copy) and ours, relocated operands and call/jump targets named (symbol+off), IAT slots as imports.
P3 helper (scratch)."""
import os as _os
_HERE = _os.path.dirname(_os.path.abspath(__file__))
_WORK = _os.environ.get('P3_WORK', r'E:\SH3\build\p3')

import argparse
import difflib
import os
import re
import sys

sys.path.insert(0, _os.path.join(_HERE, '..', '..', 'tools'))
import capstone  # noqa: E402
import emucheck as E  # noqa: E402

ORIG = {'utils': _os.path.join(_WORK, 'orig', 'Utils.dll'), 'simdata': _os.path.join(_WORK, 'orig', 'SimData.dll'),
        'effectmanagers': _os.path.join(_WORK, 'orig', 'EffectManagers.act')}


def nm(side, v):
    if v in side.pe.iat:
        return '[imp:%s]' % side.pe.iat[v].split('!')[1]
    t = side.pe.thunk_import(v) if side.pe.is_code(v) else None
    if t:
        return t
    names, d = side.pe.containing(v)
    if not names or d > 0x4000 or side.pe.section_of(v) is None:
        return '0x%x' % v
    n = sorted(names, key=len)[0]
    return n + ('+%x' % d if d else '')


def dis(side, va, end, fstart):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = side.pe.read(va, end - va) or b''
    out = []
    for x in md.disasm(code, va):
        s = '%s %s' % (x.mnemonic, x.op_str)
        # relocated dwords inside the instruction
        for off in range(x.size):
            a = x.address + off
            if a in side.pe.relocs:
                v = side.pe.u32(a)
                s = re.sub('0x%x\\b' % v, nm(side, v), s)
        if x.mnemonic.startswith(('j', 'call')) and x.op_str.startswith('0x'):
            t = int(x.op_str, 16)
            if fstart <= t < end:
                s = '%s L%x' % (x.mnemonic, t - fstart)
            else:
                s = '%s %s' % (x.mnemonic, nm(side, t))
        out.append(('%4x' % (x.address - fstart), s))
        if x.mnemonic == 'int3':
            break
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('new')
    ap.add_argument('func')
    ap.add_argument('--orig')
    ap.add_argument('--width', type=int, default=70)
    ap.add_argument('--plain', action='store_true', help='no offsets in the diff')
    a = ap.parse_args(argv)
    orig = E.Side('original', a.orig or ORIG[a.image], image=a.image)
    new = E.Side('new', a.new, map_path=os.path.splitext(a.new)[0] + '.map')
    ova, nva, sym, st = E.find_function(a.func, orig, new, a.image)
    if ova is None or nva is None:
        print('not found', ova, nva, sym)
        return 2
    oe, ne = orig.extent(ova), new.extent(nva)
    o = dis(orig, ova, oe, ova)
    n = dis(new, nva, ne, nva)
    print('%s  %s  orig %08x (%d)  new %08x (%d)' % (sym, st, ova, oe - ova, nva, ne - nva))
    sm = difflib.SequenceMatcher(None, [s for _, s in o], [s for _, s in n], autojunk=False)
    w = a.width
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        L = max(i2 - i1, j2 - j1)
        for k in range(L):
            l = o[i1 + k] if i1 + k < i2 else ('', '')
            r = n[j1 + k] if j1 + k < j2 else ('', '')
            mark = ' ' if tag == 'equal' else '|'
            print('%4s %-*s %s %4s %s' % (l[0], w, l[1][:w], mark, r[0], r[1]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
