r"""v1_compare.py BEFORE AFTER [--image NAME ...] [--no-line-mask] [--show N] [--json F]:
the cleanup's V1 check (docs/cleanup/CLEANUP_WORKPLAN.md, section 1): is every function's code the same?

BEFORE and AFTER are folders of linked images with their .map files (build\vs2022\Release, or a copy such as
build\cleanup_base\).  Images are compared rather than objects because Kernel and SH3Sim are /GL: their objects
hold no code.  For every image present in both folders:

* the functions are the code symbols of the map (publics and statics, flag `f`), each running to the next code
  symbol; trailing int3 / nop padding is dropped;
* each function is disassembled (capstone) and normalised: an absolute address covered by a base relocation
  becomes `symbol+offset` of its target, a relative branch or call outside the function becomes
  `symbol+offset`, one inside it (and a relocated jump-table entry pointing into it) becomes `L+offset` from the
  function's start; the remaining bytes must be equal;
* `new(__FILE__, __LINE__)` line numbers (EngAlloc ignores them, Kernel/Object.cpp) are masked: the immediates
  pushed in the four instructions before a call to EngAlloc / operator new(size, file, line), unless
  --no-line-mask.  A call through a register (or frame slot) loaded with their address counts too; the register
  is followed along forward jumps (a block laid out after the epilogue).
* --file-neutral (for a change of the source paths only, e.g. the /d1trimfile flag): the file argument of those
  calls is masked as well, and anonymous-namespace names (?A0x<hash>, the hash is of the file path) compare
  without their hash.

A function is matched by its (decorated) name; names that occur more than once in an image (statics of the same
name in different objects) are matched by name and object.  Output: per image the counts of identical, changed,
added and removed functions, and the changed ones listed (--show N per image, default 20).  A function whose
signature alone changed (a parameter retyped, cleanup C5) is paired with its old name, listed as renamed and
compared as usual (--no-pair-renames to turn off); --pair OLD NEW pairs a function whose class changed (a member
moved to the class it belongs to), the same way.  Exit status 0 when nothing changed, 1 otherwise.
"""
import argparse
import bisect
import json
import os
import re
import struct
import sys

import capstone
import pefile

LINE_SINK = re.compile(r'(\?EngAlloc@@YAPAXIPBDH@Z|\?\?(?:2|_U)@YAPAXIPBDH@Z)$')
IMAGE_EXT = ('.exe', '.dll', '.act')
FILE_NEUTRAL = False            # --file-neutral (main sets it)
PAIR_RENAMES = True             # not --no-pair-renames (main sets it)
EXPLICIT_PAIRS = []             # --pair OLD NEW (main sets it)
ANON_NS = re.compile(r'\?A0x[0-9a-f]{8}@')


class Image:
    def __init__(self, path):
        self.path = path
        self.pe = pefile.PE(path, fast_load=True)
        self.pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_BASERELOC']])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.x64 = self.pe.FILE_HEADER.Machine == 0x8664
        self.relocs = set()
        for blk in getattr(self.pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type in (3, 10):       # HIGHLOW, DIR64
                    self.relocs.add(e.rva)
        self.size = self.pe.OPTIONAL_HEADER.SizeOfImage
        self.sections = [(s.VirtualAddress, s.Misc_VirtualSize, s) for s in self.pe.sections]
        self.funcs, self.syms = read_map(os.path.splitext(path)[0] + '.map', self.base)
        self.sym_rvas = [r for r, _ in self.syms]

    def read(self, rva, n):
        return self.pe.get_data(rva, n)

    def name_of(self, rva):
        i = bisect.bisect_right(self.sym_rvas, rva) - 1
        if i < 0:
            return '?%x' % rva
        r, name = self.syms[i]
        return name if r == rva else '%s+%x' % (name, rva - r)

    def data_token(self, rva, indexed=False, size=16):
        """a data reference: its symbol; inside read-only data without a symbol of its own (constants, tables), the
        16 bytes it points at, their addresses by symbol (their place relative to the named neighbours moves when
        other data comes or goes); an indexed one (a table, maybe with a biased base) only as 'rdata'.
        An EH handler stub is 'EHH': the linker folds identical stubs under any one name; the unwind maps
        themselves are compared separately (compare_image)."""
        name = self.name_of(rva)
        if name.startswith('__ehhandler$'):
            return 'EHH'
        if '+' not in name:
            return name
        sec = next((s for va, sz, s in self.sections if va <= rva < va + max(sz, s.SizeOfRawData)), None)
        if sec is not None and not sec.Characteristics & 0x80000000 and not sec.Characteristics & 0x20000000:
            if indexed:
                return 'rdata'
            try:
                raw = self.read(rva, size)
            except Exception:
                return name
            parts = []
            for i in range(0, size - size % 4, 4):
                v = struct.unpack_from('<I', raw, i)[0]
                if self.base <= v < self.base + self.size:
                    n = self.name_of(v - self.base)
                    parts.append('&' + (n if '+' not in n else 'ptr'))
                else:
                    parts.append(raw[i:i + 4].hex())
            if size % 4:
                parts.append(raw[size - size % 4:].hex())
            return 'const:' + ','.join(parts)
        return name


def read_map(path, base):
    """Code symbols [(rva, name, obj)] and all symbols [(rva, name)], both sorted."""
    funcs, syms = [], []
    pat = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8,16})\s+(.*)$')
    with open(path, encoding='latin-1') as f:
        for line in f:
            m = pat.match(line)
            if not m:
                continue
            va = int(m.group(4), 16)
            if va < base:
                continue
            rva = va - base
            rest = m.group(5).split()
            flags = [t for t in rest[:-1] if t in ('f', 'i')]
            obj = rest[-1] if rest else ''
            name = ANON_NS.sub('?A0x@', m.group(3)) if FILE_NEUTRAL else m.group(3)
            syms.append((rva, name))
            if 'f' in flags:
                funcs.append((rva, name, obj))
    funcs = sorted(set(funcs))
    syms = sorted(set(syms))
    return funcs, syms


def rename_key(name):
    """a decorated name without its signature: `?f@C@@QAEXPAUX@@@Z` -> `?f@C`; None for names that are not C++"""
    if not name.startswith('?') or '@@' not in name:
        return None
    return name[:name.index('@@')]


def pair_renames(a, b):
    """cleanup C5 retypes parameters (a view's type -> the real class): the function keeps its code but its
    decorated name changes, and every caller's call target with it.  A function only in BEFORE and one only in
    AFTER with the same name without the signature (rename_key), each the only one of that key on its side, are
    the same function: BEFORE's symbol is renamed to AFTER's, so the function and its callers compare as usual.
    Returns [(old, new)]."""
    na = {n for _, n, _ in a.funcs}
    nb = {n for _, n, _ in b.funcs}
    ka, kb = {}, {}
    for n in na - nb:
        ka.setdefault(rename_key(n), []).append(n)
    for n in nb - na:
        kb.setdefault(rename_key(n), []).append(n)
    m = {}
    for k, olds in ka.items():
        if k is not None and len(olds) == 1 and len(kb.get(k, ())) == 1:
            m[olds[0]] = kb[k][0]
    sa = {n for _, n in a.syms}
    sb = {n for _, n in b.syms}
    for o, n in EXPLICIT_PAIRS:   # a function moved to another class, or a global whose type changed (data symbol)
        if (o in na - nb and n in nb - na) or (o in sa - sb and n in sb - sa):
            m[o] = n
    if m:
        def ren(n):
            if n in m:
                return m[n]
            # the symbols named after a function: __unwindfunclet$F$N, __ehfuncinfo$F, __ehhandler$F, __catch$F$N
            p = n.split('$')
            if len(p) >= 2 and p[0] in ('__unwindfunclet', '__ehfuncinfo', '__ehhandler', '__catch') and p[1] in m:
                return '$'.join([p[0], m[p[1]]] + p[2:])
            return n
        a.funcs = sorted({(r, ren(n), o) for r, n, o in a.funcs})
        a.syms = sorted({(r, ren(n)) for r, n in a.syms})
        a.sym_rvas = [r for r, _ in a.syms]
    return sorted(m.items())


def function_bounds(img):
    """[(name, obj, start, end)] for the code symbols, each up to the next one in its section."""
    out = []
    starts = sorted({r for r, _, _ in img.funcs})
    by_rva = {}
    for r, n, o in img.funcs:
        by_rva.setdefault(r, []).append((n, o))
    for i, r in enumerate(starts):
        sec = next((s for va, sz, s in img.sections if va <= r < va + sz), None)
        if sec is None:
            continue
        end = sec.VirtualAddress + sec.Misc_VirtualSize
        if i + 1 < len(starts) and starts[i + 1] < end:
            end = starts[i + 1]
        for n, o in by_rva[r]:
            out.append((n, o, r, end))
    return out


def normalise(img, md, start, end, mask_lines):
    code = img.read(start, end - start)
    k = len(code)
    while k and code[k - 1] in (0xCC, 0x90):
        k -= 1
    code = code[:k]
    fixed = not img.relocs      # no base relocations (sh3.exe is /FIXED): absolute addresses found by value
    lo, hi = img.base, img.base + img.size
    full = len(code)

    def in_image(v):
        return lo <= v < hi

    def sym(va, indexed=False, size=16):
        tgt = va - img.base
        return 'L+%x' % (tgt - start) if start <= tgt < start + full else img.data_token(tgt, indexed, size)

    # switch tables after the code (MSVC x86): the lowest address inside the function that an instruction indexes
    data_at = len(code)
    for insn in md.disasm(code, start):
        if insn.disp_size == 4:
            for op in insn.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base != capstone.x86.X86_REG_RIP:
                    r = (op.mem.disp & 0xFFFFFFFF) - img.base - start
                    if 0 < r < data_at and r > insn.address - start:
                        data_at = r
    data = code[data_at:]
    code = code[:data_at]

    out = []
    window = []                 # recent pushes (kind, index in out, imm offset, imm size) for line masking
    sink_regs = set()           # registers holding EngAlloc's / operator new's address
    sink_spilled = False        # one of them stored to a frame slot (then called through it)
    jump_regs = {}              # forward jump target offset -> sink_regs at the jump (blocks laid out after a ret)
    falls_through = True        # the previous instruction continues into this one
    off = 0
    while off < len(code):
        insn = next(md.disasm(code[off:off + 15], start + off), None)
        if insn is None:
            out.append(('db', code[off:off + 1].hex(), ()))
            off += 1
            continue
        if off in jump_regs:
            sink_regs = (sink_regs | jump_regs[off]) if falls_through else set(jump_regs[off])
        falls_through = insn.mnemonic not in ('ret', 'retn', 'jmp')
        raw = bytearray(insn.bytes)
        toks = []
        width = 8 if img.x64 else 4
        cut = next((j for j in range(len(raw)) if (start + off + j) in img.relocs and j + width > len(raw)), None)
        if cut is not None and off + cut + width <= len(code):
            # data (a jump table) read as code: the bytes before the relocated pointer, then the pointer
            if cut:
                out.append(('db', code[off:off + cut].hex(), ()))
            va = struct.unpack_from('<Q' if img.x64 else '<I', code, off + cut)[0]
            tgt = va - img.base
            out.append(('dd', '', ('L+%x' % (tgt - start) if start <= tgt < start + len(code) + 64
                                   else img.data_token(tgt),)))
            off += cut + width
            window = []
            continue
        # absolute addresses under base relocations
        for j in range(len(raw)):
            if (start + off + j) in img.relocs:
                width = 8 if img.x64 else 4
                va = struct.unpack_from('<Q' if img.x64 else '<I', raw, j)[0]
                tgt = va - img.base
                # a plain memory operand's displacement: compare as many bytes as the instruction reads (an
                # indexed one, a table, keeps the 16 bytes)
                msize = 16
                if insn.disp_size and j == insn.disp_offset and not any(
                        op.type == capstone.x86.X86_OP_MEM and (op.mem.base or op.mem.index) for op in insn.operands):
                    msize = max([op.size for op in insn.operands if op.type == capstone.x86.X86_OP_MEM] or [16])
                toks.append('L+%x' % (tgt - start) if start <= tgt < start + len(code) + 64
                            else img.data_token(tgt, False, msize))
                raw[j:j + width] = b'\0' * width
        # relative branches and calls
        branch = insn.group(capstone.CS_GRP_JUMP) or insn.group(capstone.CS_GRP_CALL)
        rel_branch = False
        if not toks and branch:
            ops = insn.operands
            if ops and ops[0].type == capstone.x86.X86_OP_IMM and insn.imm_size:
                rel_branch = True
                tgt = ops[0].imm
                rel = tgt - start       # offset in the function (not the distance from this instruction)
                toks.append('L+%x' % rel if 0 <= rel < len(code) else img.name_of(tgt))
                raw[insn.imm_offset:insn.imm_offset + insn.imm_size] = b'\0' * insn.imm_size
        # absolute addresses by value (an image without relocations): a 32-bit displacement or immediate inside it
        if fixed and not img.x64 and not rel_branch:
            if insn.disp_size == 4 and in_image(insn.disp & 0xFFFFFFFF):
                indexed = any(op.type == capstone.x86.X86_OP_MEM and (op.mem.base or op.mem.index)
                              for op in insn.operands)
                toks.append(sym(insn.disp & 0xFFFFFFFF, indexed, max([op.size for op in insn.operands if op.type == capstone.x86.X86_OP_MEM] or [4])))
                raw[insn.disp_offset:insn.disp_offset + 4] = b'\0' * 4
            if insn.imm_size == 4:
                imm = next((op.imm & 0xFFFFFFFF for op in insn.operands if op.type == capstone.x86.X86_OP_IMM), None)
                if imm is not None and in_image(imm):
                    toks.append("IMM:%s|%08x" % (sym(imm), imm))
                    raw[insn.imm_offset:insn.imm_offset + 4] = b'\0' * 4
        # rip-relative operands (x64)
        if img.x64 and insn.disp_size:
            for op in insn.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP:
                    tgt = insn.address + insn.size + op.mem.disp
                    toks.append(img.name_of(tgt))
                    raw[insn.disp_offset:insn.disp_offset + insn.disp_size] = b'\0' * insn.disp_size
        if mask_lines:
            ops = insn.operands
            is_sink = bool(toks) and LINE_SINK.search(toks[0].replace('__imp_', '')) is not None
            if insn.mnemonic == 'push' and ops:
                if ops[0].type == capstone.x86.X86_OP_IMM and not toks:
                    window.append(('imm', len(out), insn.imm_offset, insn.imm_size))
                elif toks and '??_C@' in toks[0]:
                    window.append(('str', len(out), 0, 0))
                else:
                    window.append(('other', len(out), 0, 0))
            if insn.group(capstone.CS_GRP_CALL):
                reg_call = ops and ops[0].type == capstone.x86.X86_OP_REG and ops[0].reg in sink_regs
                reg_call = reg_call or (sink_spilled and ops and ops[0].type == capstone.x86.X86_OP_MEM and
                                        ops[0].mem.base in (capstone.x86.X86_REG_ESP, capstone.x86.X86_REG_EBP))
                if is_sink or reg_call:
                    # EngAlloc(size, file, line): pushed line, file, size; the line is the push before the file
                    for k in range(len(window) - 1, 0, -1):
                        if window[k][0] == 'str' and window[k - 1][0] == 'imm':
                            _, idx, io, isz = window[k - 1]
                            m, b, t = out[idx]
                            bb = bytearray.fromhex(b)
                            bb[io:io + isz] = b'\0' * isz
                            out[idx] = (m, bb.hex(), t + ('line',))
                            break
                    if FILE_NEUTRAL:
                        # the file: the last string pushed before the call (the size comes after it)
                        fk = next((k for k in range(len(window) - 1, -1, -1) if window[k][0] == 'str'), None)
                        if fk is not None:
                            fm, fb, ft = out[window[fk][1]]
                            out[window[fk][1]] = (fm, fb, ('FILE',) + tuple(ft[1:]))
                window = []
            elif insn.group(capstone.CS_GRP_JUMP) or insn.group(capstone.CS_GRP_RET):
                window = []
                if rel_branch and sink_regs and start + off < tgt < start + len(code):
                    t = tgt - start
                    jump_regs[t] = jump_regs.get(t, set()) | sink_regs
            if len(window) > 8:
                window = window[-8:]
            # a register loaded with the sink's address (mov esi, [__imp_EngAlloc]; call esi)
            if insn.mnemonic == 'mov' and is_sink and ops and ops[0].type == capstone.x86.X86_OP_REG:
                sink_regs.add(ops[0].reg)
            elif (insn.mnemonic == 'mov' and len(ops) == 2 and ops[0].type == capstone.x86.X86_OP_MEM and
                  ops[1].type == capstone.x86.X86_OP_REG and ops[1].reg in sink_regs):
                sink_spilled = True
            else:
                try:
                    written = insn.regs_access()[1]
                except capstone.CsError:
                    written = ()
                for r in written:
                    sink_regs.discard(r)
        out.append((insn.mnemonic, bytes(raw).hex(), tuple(toks)))
        off += insn.size
    # the switch tables: 32-bit entries that are addresses compared by symbol, the rest (index bytes) as bytes
    j = 0
    while j < len(data):
        if j + 4 <= len(data):
            v = struct.unpack_from('<I', data, j)[0]
            if in_image(v):
                out.append(('dd', '', (sym(v),)))
                j += 4
                continue
        out.append(('db', data[j:j + 1].hex(), ()))
        j += 1
    return out


def same_tok(x, y):
    """an immediate that may be a constant or an address (IMM:symbol|raw): equal when either matches"""
    if x == y:
        return True
    if x.startswith('IMM:') and y.startswith('IMM:'):
        sx, rx = x[4:].rsplit('|', 1)
        sy, ry = y[4:].rsplit('|', 1)
        return sx == sy or rx == ry
    return False


def same(na, nb):
    if len(na) != len(nb):
        return False
    for (ma, ha, ta), (mb, hb, tb) in zip(na, nb):
        if ma != mb or ha != hb or len(ta) != len(tb) or not all(same_tok(x, y) for x, y in zip(ta, tb)):
            return False
    return True


def compare_image(a_path, b_path, mask_lines):
    a, b = Image(a_path), Image(b_path)
    renamed = pair_renames(a, b) if PAIR_RENAMES or EXPLICIT_PAIRS else []
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64 if a.x64 else capstone.CS_MODE_32)
    md.detail = True

    def table(img):
        fb = function_bounds(img)
        count = {}
        for n, o, s, e in fb:
            count[n] = count.get(n, 0) + 1
        t = {}
        for n, o, s, e in fb:
            t[n if count[n] == 1 else '%s [%s]' % (n, o)] = (s, e)
        return t

    ta, tb = table(a), table(b)
    res = {'identical': 0, 'changed': [], 'added': sorted(set(tb) - set(ta)), 'removed': sorted(set(ta) - set(tb)),
           'renumbered': [], 'renamed': renamed}
    cache = {}

    def unwind(img, t, parent):
        """x86 C++ EH unwind map of parent: [(toState, normalised funclet body)], or None"""
        key = (id(img), parent)
        if key not in cache:
            rva = next((r for r, n in img.syms if n == '__ehfuncinfo$' + parent), None)
            m = None
            if rva is not None and not img.x64:
                magic, nstate, punwind = struct.unpack('<III', img.read(rva, 12))
                m = []
                for s in range(min(nstate, 4096)):
                    to, act = struct.unpack('<iI', img.read(punwind - img.base + 8 * s, 8))
                    fn = img.name_of(act - img.base) if act else '-'
                    body = normalise(img, md, *t[fn], mask_lines) if fn in t else fn
                    m.append((to, body))
            cache[key] = m
        return cache[key]

    def same_unwind(ua, ub):
        if ua is None or ub is None or len(ua) != len(ub):
            return False
        return all(x[0] == y[0] and (same(x[1], y[1]) if isinstance(x[1], list) and isinstance(y[1], list)
                                     else x[1] == y[1]) for x, y in zip(ua, ub))

    FUNCLET = re.compile(r'^__unwindfunclet\$(.+)\$\d+$')
    for name in sorted(set(ta) & set(tb)):
        na = normalise(a, md, *ta[name], mask_lines)
        nb = normalise(b, md, *tb[name], mask_lines)
        if same(na, nb):
            res['identical'] += 1
            continue
        # an unwind funclet: the compiler's numbering of a function's funclets may change with no change of what
        # each unwind state does; then the function's unwind maps (state -> funclet body) are equal
        m = FUNCLET.match(name)
        if m and same_unwind(unwind(a, ta, m.group(1)), unwind(b, tb, m.group(1))):
            res['identical'] += 1
            res['renumbered'].append(name)
            continue
        first = next((i for i, (x, y) in enumerate(zip(na, nb)) if not same([x], [y])), min(len(na), len(nb)))
        res['changed'].append({'name': name, 'insns': [len(na), len(nb)], 'first_diff': first,
                               'before': fmt(na[first:first + 3]), 'after': fmt(nb[first:first + 3])})
    # funclets added / removed under a new numbering: equal when their function's unwind maps are equal
    for side in ('added', 'removed'):
        keep = []
        for name in res[side]:
            m = FUNCLET.match(name)
            if m and same_unwind(unwind(a, ta, m.group(1)), unwind(b, tb, m.group(1))):
                res['renumbered'].append(name)
            elif name.startswith('__ehhandler$'):
                pass        # a stub; its function's unwind map is compared below
            else:
                keep.append(name)
        res[side] = keep
    # every function's unwind map (the EH handler stubs are compared as 'EHH', the linker folds equal ones)
    have = {n[len('__ehfuncinfo$'):] for img in (a, b) for r, n in img.syms if n.startswith('__ehfuncinfo$')}
    for parent in sorted(have & set(ta) & set(tb)):
        ua, ub = unwind(a, ta, parent), unwind(b, tb, parent)
        if (ua is None) != (ub is None) or (ua is not None and not same_unwind(ua, ub)):
            res['changed'].append({'name': 'unwind map of ' + parent, 'insns': [len(ua or ()), len(ub or ())],
                                   'first_diff': 0, 'before': [], 'after': []})
    return res


def fmt(seq):
    return ['%s %s %s' % (m, h, ' '.join(t)) for m, h, t in seq]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('before')
    ap.add_argument('after')
    ap.add_argument('--image', action='append', help='image file name (repeatable; default: all in both folders)')
    ap.add_argument('--no-line-mask', action='store_true')
    ap.add_argument('--file-neutral', action='store_true',
                    help='mask the file argument of EngAlloc / new(file, line) and anonymous-namespace hashes')
    ap.add_argument('--show', type=int, default=20)
    ap.add_argument('--no-pair-renames', action='store_true',
                    help='do not pair a removed and an added function that differ only in their signature')
    ap.add_argument('--pair', nargs=2, action='append', default=[], metavar=('OLD', 'NEW'),
                    help='pair a removed function with an added one of another name (a member moved to another class), '
                         'or a global whose decorated name changed with its type')
    ap.add_argument('--json')
    args = ap.parse_args()
    global FILE_NEUTRAL, PAIR_RENAMES, EXPLICIT_PAIRS
    EXPLICIT_PAIRS = [tuple(x) for x in args.pair]
    FILE_NEUTRAL = args.file_neutral
    PAIR_RENAMES = not args.no_pair_renames

    names = args.image or sorted(f for f in os.listdir(args.before)
                                 if f.lower().endswith(IMAGE_EXT) and os.path.exists(os.path.join(args.after, f)))
    report, bad = {}, 0
    for n in names:
        r = compare_image(os.path.join(args.before, n), os.path.join(args.after, n), not args.no_line_mask)
        report[n] = r
        nc, na, nr = len(r['changed']), len(r['added']), len(r['removed'])
        bad += nc + na + nr
        print('%-22s identical %6d  changed %4d  added %3d  removed %3d' % (n, r['identical'], nc, na, nr))
        for o, nn in r['renamed'][:args.show]:
            print('    renamed %s -> %s' % (o, nn))
        if r['renumbered']:
            print('    %d unwind funclets renumbered, their functions\' unwind maps equal: %s' % (
                len(r['renumbered']), ', '.join(r['renumbered'][:args.show])))
        for c in r['changed'][:args.show]:
            print('    changed %s (insns %d -> %d, first at %d)' % (c['name'], c['insns'][0], c['insns'][1],
                                                                 c['first_diff']))
            for x, y in zip(c['before'], c['after']):
                print('        - %s\n        + %s' % (x, y))
        for x in r['added'][:args.show]:
            print('    added   %s' % x)
        for x in r['removed'][:args.show]:
            print('    removed %s' % x)
    if args.json:
        with open(args.json, 'w') as f:
            json.dump(report, f, indent=1)
    print('V1: %s' % ('PASS (no function changed)' if not bad else 'CHANGES (%d)' % bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
