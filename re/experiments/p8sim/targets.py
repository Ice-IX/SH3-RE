"""targets.py NEW [--tus A,B,...] [--status MATCH|ALL] [-v]: the call / jump / data targets of SH3Sim functions
resolved INDEPENDENTLY of the reports' names (ltcgmatch binds names it cannot resolve to the original's targets, so
a call to the wrong function can pass as MATCH; coordinator 2026-11-24, p12 / p13 findings).

For every report function (default: the MATCH ones) of the given TUs (default all 36 + SimRefs) the original
(a copy, read as data) and our functional build NEW (its map) are walked instruction by instruction; the two
must have the same shape (mnemonic, operand text with numbers masked).  Every operand pair that differs is a
target pair (vo, vn) and must resolve:
  * import slots: the same DLL!name;
  * code: the target's code equal over 24 bytes with relocated dwords masked (CODE), else the same instruction
    shape over 8 instructions (SHAPE: LTCG copies whose own code differs, a DIFF function), else, weakest, the
    a recorded FUNC-EQ pair of re/tools/data/func_eq/sh3sim.json (the original address with our function's
    symbol: its evidence ran exactly this pair), else, weakest, the original's report name equals ours (NAME,
    WEAK: to be 0 once every SH3Sim DIFF is FUNC-EQ);
  * read-only data: the bytes equal over 16 bytes, relocated dwords masked (BYTES);
  * writable data (.data / .bss: usually zero on both sides): the same name, or the same static pairing as
    pairs.py (PAIR), or the same initial bytes over 16 (BYTES);
  * offsets inside the function (jump tables, branch targets): the same offset from the function start.
Prints one line per function with an unresolved target (FAIL) or with targets resolved only by NAME (WEAK), and
a summary.  (P8 owns the shared SH3Sim tooling; P9 / P10 run it on their TUs: --tus Cannon,Torpedo,...)"""
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import capstone  # noqa: E402
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
_FE = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3sim.json')
FUNC_EQ = __import__('json').load(open(_FE)) if os.path.exists(_FE) else {}   # {original va: {symbol, evidence}}
NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')


def masked(side, va, n):
    b = bytearray(side.pe.read(va, n) or b'')
    for i in range(len(b)):
        if va + i in side.pe.relocs:
            b[i:i + 4] = b'\0\0\0\0'
    return bytes(b[:n])


def shape(side, va, n=8):
    out = []
    for ins in MD.disasm(side.pe.read(va, 96) or b'', va):
        out.append(ins.mnemonic + ' ' + NUM.sub('X', ins.op_str))
        if len(out) == n or ins.mnemonic in ('ret', 'int3'):
            break
    return out


def writable(side, va):
    return any(lo <= va < lo + n and (ch & 0x80000000) for _, lo, n, ch, _, _ in side.pe.sections)


def width(ins):
    """bytes the instruction reads at its memory operand (constants: 4 / 8 / 10), None for an address used as a
    value (push / mov imm, lea: a string or an object)"""
    t = ins.op_str
    for k, v in (('tbyte', 10), ('qword', 8), ('xword', 10), ('dword', 4), ('word', 2), ('byte', 1)):
        if k + ' ptr' in t:
            return v
    return None


def rdata_equal(o, n, vo, vn, w):
    if w is None:          # an address as a value: a string literal (to its NUL) or 16 bytes
        s = o.pe.read(vo, 256) or b''
        if b'\0' in s[:255] and all(32 <= c < 127 or c in (9, 10, 13) for c in s[:s.index(b'\0')]) and \
                s.index(b'\0') >= 1:
            k = s.index(b'\0') + 1
            return s[:k] == (n.pe.read(vn, k) or b'')
        w = 16
    return masked(o, vo, w) == masked(n, vn, w)


_MEMO = {}
_DEPTH = [0]


def resolve(o, n, vo, vn, fo, fn, pairs, w=4):
    """'' (resolved strongly), 'NAME' (by name only) or an error text"""
    if vo - fo == vn - fn and fo <= vo < fo + 0x4000:
        return ''                                   # the same offset inside the function
    io, inn = o.pe.iat.get(vo), n.pe.iat.get(vn)
    if io or inn:
        return '' if io and inn and io.lower() == inn.lower() else 'import %s / %s' % (io, inn)
    if not (o.in_image(vo) and n.in_image(vn)):
        return '' if vo == vn else 'value %#x / %#x' % (vo, vn)
    if o.pe.is_code(vo) and n.pe.is_code(vn):
        on = {x for x in o.pe.names.get(vo, ())}
        nn = {x for x in n.pe.names.get(vn, ())}
        ta, tb = o.pe.thunk_import(vo), n.pe.thunk_import(vn)
        if ta or tb:                    # import thunks (`jmp [IAT]`): the same import
            return '' if ta and tb and ta.lower() == tb.lower() else 'thunk %s / %s' % (ta, tb)
        fe = FUNC_EQ.get('%08x' % vo)
        if fe and fe.get('symbol') in nn:
            return ''           # a recorded FUNC-EQ pair: its evidence ran our function against this address
        key = (vo, vn)
        if key not in _MEMO:            # the whole target compared the same way, its own targets resolved in turn
            _MEMO[key] = 'pending'      # (a cycle counts as resolved by the rest of the walk)
            if _DEPTH[0] >= 4:
                _MEMO[key] = 'NAME' if on & nn else 'depth'
            else:
                _DEPTH[0] += 1
                try:
                    lib = bool(nn) and all(not x.startswith('?') and not x.startswith('_$') for x in nn)
                    errs, weak = check(o, n, vo, vn, pairs, lib=lib)
                finally:
                    _DEPTH[0] -= 1
                _MEMO[key] = '' if not errs and not weak else ('NAME' if not errs and on & nn else
                                                              'code %#x %s / %#x %s' % (vo, sorted(on)[:1], vn,
                                                                                         sorted(nn)[:1]))
        r = _MEMO[key]
        if r in ('pending', ''):
            return ''
        if r == 'depth' or (r.startswith('code') and on & nn):
            return 'NAME'
        return r
    if o.pe.is_code(vo) != n.pe.is_code(vn):
        return 'code / data %#x / %#x' % (vo, vn)
    if writable(o, vo) != writable(n, vn):
        return 'writable / read-only %#x / %#x' % (vo, vn)
    if not writable(o, vo):
        return '' if rdata_equal(o, n, vo, vn, w) else 'rdata bytes %#x / %#x' % (vo, vn)
    if pairs.get(vo) == vn:
        return ''
    (on, od), (nn, nd) = o.pe.containing(vo), n.pe.containing(vn)
    if od == nd and set(on) & set(nn):
        return ''
    if masked(o, vo, 16) == masked(n, vn, 16) and masked(o, vo, 16).strip(b'\0'):
        return ''
    return 'data %#x %s+%#x / %#x %s+%#x' % (vo, sorted(on)[:1], od, vn, sorted(nn)[:1], nd)


def operands(ins, code, base, side):
    """the numbers of an instruction that are addresses: relocated dwords and rel32 branch / call targets"""
    out = []
    for i in range(ins.size - 3):
        if ins.address + i in side.pe.relocs:
            out.append(struct.unpack_from('<I', code, ins.address + i - base)[0])
    if (ins.mnemonic == 'call' or ins.mnemonic.startswith('j')) and re.fullmatch(r'0x[0-9a-f]+', ins.op_str):
        out.append(int(ins.op_str, 16))
    return out


def check(o, n, ova, nva, pairs, lib=False):
    """lib: our target is a C-linkage library function (our map's name; the original's library data are
    unnamed): its writable data operands are accepted when they pair one-to-one over the whole function, the
    function otherwise compared instruction by instruction with every call resolved (the code is the library's)"""
    end = o.extent(ova)
    if lib:
        end = ova + (n.extent(nva) - nva)        # (our extent: the original names nothing after the library copy)
    co, cn = o.pe.read(ova, end - ova) or b'', n.pe.read(nva, end - ova) or b''
    io, inn = list(MD.disasm(co, ova)), list(MD.disasm(cn, nva))
    errs, weak = [], []
    late, good = [], []
    prev = None
    # a jump table in the function: an address inside it that is both relocated and the target of a relocated
    # operand (the `jmp [table + reg*4]`); decoding stops there and the entries are compared as offsets
    rel_in = [r for r in range(ova, end) if r in o.pe.relocs]
    pad = co.find(b'\xcc\xcc')          # (before the int3 padding that ends the function)
    lim = ova + pad if pad >= 0 else end
    tabs = sorted(t for t in set(o.pe.u32(r) for r in rel_in) & set(rel_in) if ova <= o.pe.u32(t) < lim and t < lim)
    tab = tabs[0] if tabs else None
    if tab is not None:
        pa, pb = tab, nva + (tab - ova)
        while pa + 4 <= end and pa in o.pe.relocs:
            ja, jb = o.pe.u32(pa), n.pe.u32(pb)
            if pb not in n.pe.relocs or ja - ova != jb - nva:
                errs.append('jump table entry at +%#x: +%#x / +%#x' % (pa - ova, ja - ova, jb - nva))
                break
            pa, pb = pa + 4, pb + 4
    for a, b in zip(io, inn):
        if a.mnemonic == 'int3' or (tab is not None and a.address + a.size > tab):
            break
        if (a.mnemonic != b.mnemonic or NUM.sub('X', a.op_str) != NUM.sub('X', b.op_str)) and prev in ('ret', 'jmp'):
            break           # data after the last instruction (a jump table): its entries are code offsets
        prev = a.mnemonic
        if a.mnemonic != b.mnemonic or NUM.sub('X', a.op_str) != NUM.sub('X', b.op_str):
            ja, jb = o.pe.u32(a.address), n.pe.u32(b.address)     # a jump table inside the function: its
            if ova <= ja < end and nva <= jb < nva + (end - ova) and ja - ova == jb - nva:   # entries as offsets
                pa, pb = a.address, b.address           # every entry: the same offset into the function
                while pa + 4 <= end:
                    ja, jb = o.pe.u32(pa), n.pe.u32(pb)
                    if not (ova <= ja < end):
                        break
                    if ja - ova != jb - nva:
                        errs.append('jump table entry at +%#x: +%#x / +%#x' % (pa - ova, ja - ova, jb - nva))
                        break
                    pa, pb = pa + 4, pb + 4
                break
            errs.append('shape at +%#x: %s %s / %s %s' % (a.address - ova, a.mnemonic, a.op_str, b.mnemonic,
                                                          b.op_str))
            break
        ta, tb = operands(a, co, ova, o), operands(b, cn, nva, n)
        if len(ta) != len(tb):
            errs.append('operands at +%#x' % (a.address - ova))
            continue
        for x, y in zip(ta, tb):
            r = resolve(o, n, x, y, ova, nva, pairs, width(a))
            if r == 'NAME':
                weak.append('+%#x %s' % (a.address - ova, sorted(n.pe.names.get(y, ['?']))[0]))
            elif r and r.startswith('data'):
                late.append((a.address - ova, x, y, r))
            elif r:
                errs.append('+%#x %s' % (a.address - ova, r))
            elif not o.pe.is_code(x) and o.in_image(x) and writable(o, x):
                good.append((x, y))
        if a.mnemonic == 'ret' and a.address + a.size >= end:
            break
    # a writable-data operand that resolves by none of the rules but lies at the same distance from a datum
    # this function already resolved (a loop's one-past-end bound of an array: SSimCfgLoader's weapon loop)
    fwd, back = {}, {}
    for off, x, y, r in late:
        if lib and fwd.setdefault(x, y) == y and back.setdefault(y, x) == x:
            continue
        if not any(0 < abs(x - p) <= 0x100 and x - p == y - q for p, q in good):
            errs.append('+%#x %s' % (off, r))
    return errs, weak


def main(argv):
    new_path = argv[0]
    tus = set(argv[argv.index('--tus') + 1].split(',')) if '--tus' in argv else None
    status = argv[argv.index('--status') + 1] if '--status' in argv else 'MATCH'
    verbose = '-v' in argv
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p8tg_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3sim')
        n = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        pairs = {}
        pf = os.path.splitext(new_path)[0] + '.pairs.txt'
        if not os.path.exists(pf):      # (the unnamed statics paired as ec.py does: pairs.py, next to NEW)
            import subprocess
            subprocess.run([sys.executable, os.path.join(HERE, 'pairs.py'), new_path, '--out', pf], check=True,
                           stdout=subprocess.DEVNULL)
        if os.path.exists(pf):
            for line in open(pf):
                m = re.search(r'=([0-9a-f]{8}),([0-9a-f]{8})', line)
                if m:
                    pairs[int(m.group(1), 16)] = int(m.group(2), 16)
        tot = [0, 0, 0]
        for p, rep in progress.select_reports('sh3sim'):
            tu = os.path.basename(p).split('.')[0]
            if tus and tu not in tus:
                continue
            for f in rep['functions']:
                if status != 'ALL' and f['status'] != status:
                    continue
                names = [x for x in [f.get('symbol')] + list(f.get('aliases') or []) if x]
                nva = next((n.by_name[x] for x in names if x in n.by_name), None)
                if nva is None:
                    continue
                tot[0] += 1
                errs, weak = check(o, n, int(f['address'], 16), nva, pairs)
                if errs and names[0].startswith('_$'):      # a local name several objects define (`_$E5`):
                    for va2 in [a for a, ns in n.pe.names.items() if names[0] in ns and a != nva]:   # every copy
                        e2, w2 = check(o, n, int(f['address'], 16), va2, pairs)
                        if not e2:
                            errs, weak = e2, w2
                            break
                if errs:
                    tot[1] += 1
                    print('FAIL %-14s %s %s: %s' % (tu, f['address'], f.get('symbol'), '; '.join(errs[:6])))
                elif weak:
                    tot[2] += 1
                    if verbose:
                        print('WEAK %-14s %s %s: by name only: %s' % (tu, f['address'], f.get('symbol'),
                                                                     ', '.join(weak[:6])))
        print('%d functions: %d with unresolved targets, %d with targets resolved by name only' % tuple(tot))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
