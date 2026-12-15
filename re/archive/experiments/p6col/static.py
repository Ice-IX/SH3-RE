r"""static.py NEW [--list] [FUNC|TU...]: static side-by-side facts of the P6 DIFF functions (original COPY vs our
build): the `ret n` pops, the multiset of call targets (direct by name, imports by name, indirect as [reg+slot]),
the read-only constants by VALUE (a float literal is `K:<bytes>` on both sides, whatever the pool name) and the
writable data operands by name.  Prints what differs per function; --list prints the normalised listings side by
side.  First structural pass of the P6 review (docs/dll-rebuild/P6.md); the evidence is emucheck (runcases.py).
"""
import collections
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import capstone  # noqa: E402
import runcases  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def sect(side, va):
    for name, lo, vs, ch, rp, rn in side.pe.sections:
        if lo <= va < lo + vs:
            return name, ch
    return None, 0


def name_of(side, va):
    ids = side.pe.names.get(va)
    if ids:
        return sorted(ids)[0]
    names, d = side.pe.containing(va)
    if names and d < 0x1000:
        return '%s+0x%x' % (sorted(names)[0], d)
    return 'D:0x%08x' % va


def opname(side, v, width):
    if v in side.pe.iat:
        return 'imp:' + side.pe.iat[v].split('!')[-1]
    s, ch = sect(side, v)
    if s is not None and not (ch & 0x80000000) and not (ch & 0x20000000):     # read-only data: by value
        s = side.pe.read(v, 96) or b''
        z = s.find(b'\0')
        if z >= 3 and all(32 <= c < 127 or c in (9, 10, 13) for c in s[:z]):
            return 'S:%r' % s[:z].decode('latin1')        # a string literal: by content
        b = side.pe.read(v, width) or b''
        return 'K:' + b.hex()
    return name_of(side, v)


def listing(side, va, end):
    code = side.pe.read(va, end - va) or b''
    out = []
    for ins in MD.disasm(code, va):
        txt = ins.op_str
        width = 8 if 'qword' in txt else (10 if 'xword' in txt else 4)
        for off in range(ins.size - 3):
            a = ins.address + off
            if a in side.pe.relocs:
                v = struct.unpack_from('<I', code, a - va)[0]
                txt = re.sub(r'0x0*%x\b' % v, opname(side, v, width), txt)
        if ins.mnemonic == 'call' or ins.mnemonic.startswith('j'):
            m = re.fullmatch(r'0x([0-9a-f]+)', ins.op_str)
            if m:
                t = int(m.group(1), 16)
                if va <= t < end:
                    txt = '+0x%x' % (t - va)
                elif t in side.imp_at:
                    txt = side.imp_at[t]
                else:
                    th = side.pe.thunk_import(t) if hasattr(side.pe, 'thunk_import') else None
                    txt = th or name_of(side, t)
        out.append(('+0x%03x' % (ins.address - va), ins.mnemonic, txt))
        if ins.mnemonic == 'int3':
            break
    while out and out[-1][1] in ('int3', 'nop'):
        out.pop()
    return out


def facts(lst):
    rets, calls, consts, data = set(), collections.Counter(), collections.Counter(), collections.Counter()
    for off, m, t in lst:
        if m == 'ret':
            rets.add(t or '0')
        elif m == 'call':
            t = re.sub(r'\[e[a-z]{2} \+ ', '[reg + ', t)
            t = re.sub(r'\[e[a-z]{2}\]', '[reg]', t)
            calls[t] += 1
            continue
        for k in re.findall(r'K:[0-9a-f]+|S:\'[^\']*\'|S:"[^"]*"', t):
            consts[k] += 1
        for n in re.findall(r'(?<![\w@?$:])([?_][\w@?$]+(?:\+0x[0-9a-f]+)?)', t):
            data[n] += 1
        if not m.startswith('j'):
            for c in re.findall(r'(?<![\w+\-\[:])(0x[0-9a-f]{3,})(?![\w\]])', t):
                consts[c] += 1
    return rets, calls, consts, data


def main(argv):
    show = '--list' in argv
    argv = [a for a in argv if a != '--list']
    new_path = argv[0]
    want = argv[1:]
    import dll_recipes
    src = dll_recipes.RECIPES['sh3collisions']['original']
    tmp = tempfile.mkdtemp(prefix='p6static_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3collisions')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        funcs = runcases.diff_funcs()
        if want and not any(w in [f[0] for f in funcs] or w in [f[1] for f in funcs] for w in want):
            funcs = [('?', w, w) for w in want]
        for tu, addr, sym in funcs:
            if want and addr not in want and tu not in want:
                continue
            ova, nva, sym, st = E.find_function(addr, orig, new, 'sh3collisions')
            if nva is None:
                print('%s %s %s: not in our build (inlined or folded)' % (tu, addr, sym))
                continue
            lo = listing(orig, ova, orig.extent(ova))
            ln = listing(new, nva, new.extent(nva))
            fo, fn = facts(lo), facts(ln)
            out = []
            if fo[0] != fn[0]:
                out.append('ret %s vs %s' % (sorted(fo[0]), sorted(fn[0])))
            for k, lab in ((1, 'calls'), (2, 'consts'), (3, 'data')):
                a, b = fo[k], fn[k]
                if a != b:
                    out.append('%s: orig-only %s | new-only %s' % (lab, dict(a - b), dict(b - a)))
            print('%s %s %s (%d / %d bytes; %08x / %08x)%s' % (tu, addr, sym, orig.extent(ova) - ova,
                                                               new.extent(nva) - nva, ova, nva,
                                                               '' if out else '  same calls / consts / data'))
            for o in out:
                print('    ' + o)
            if show:
                w = 64
                for i in range(max(len(lo), len(ln))):
                    x = '%s %-6s %s' % lo[i] if i < len(lo) else ''
                    y = '%s %-6s %s' % ln[i] if i < len(ln) else ''
                    print('%-*s | %s' % (w, x[:w], y[:w]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
