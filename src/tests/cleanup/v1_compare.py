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
  --no-line-mask.

A function is matched by its (decorated) name; names that occur more than once in an image (statics of the same
name in different objects) are matched by name and object.  Output: per image the counts of identical, changed,
added and removed functions, and the changed ones listed (--show N per image, default 20).  Exit status 0 when
nothing changed, 1 otherwise.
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

LINE_SINK = re.compile(r'(\?EngAlloc@@YAPAXIPBDH@Z|\?\?[2_U]@YAPAXIPBDH@Z)$')
IMAGE_EXT = ('.exe', '.dll', '.act')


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
            syms.append((rva, m.group(3)))
            if 'f' in flags:
                funcs.append((rva, m.group(3), obj))
    funcs = sorted(set(funcs))
    syms = sorted(set(syms))
    return funcs, syms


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

    def sym(va):
        tgt = va - img.base
        return 'L+%x' % (tgt - start) if start <= tgt < start + full else img.name_of(tgt)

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
    off = 0
    while off < len(code):
        insn = next(md.disasm(code[off:off + 15], start + off), None)
        if insn is None:
            out.append(('db', code[off:off + 1].hex(), ()))
            off += 1
            continue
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
                                   else img.name_of(tgt),)))
            off += cut + width
            window = []
            continue
        # absolute addresses under base relocations
        for j in range(len(raw)):
            if (start + off + j) in img.relocs:
                width = 8 if img.x64 else 4
                va = struct.unpack_from('<Q' if img.x64 else '<I', raw, j)[0]
                tgt = va - img.base
                toks.append('L+%x' % (tgt - start) if start <= tgt < start + len(code) + 64 else img.name_of(tgt))
                raw[j:j + width] = b'\0' * width
        # relative branches and calls
        branch = insn.group(capstone.CS_GRP_JUMP) or insn.group(capstone.CS_GRP_CALL)
        rel_branch = False
        if not toks and branch:
            ops = insn.operands
            if ops and ops[0].type == capstone.x86.X86_OP_IMM and insn.imm_size:
                rel_branch = True
                tgt = ops[0].imm
                rel = tgt - (start + off)
                toks.append('L+%x' % rel if 0 <= rel < len(code) else img.name_of(tgt))
                raw[insn.imm_offset:insn.imm_offset + insn.imm_size] = b'\0' * insn.imm_size
        # absolute addresses by value (an image without relocations): a 32-bit displacement or immediate inside it
        if fixed and not img.x64 and not rel_branch:
            if insn.disp_size == 4 and in_image(insn.disp & 0xFFFFFFFF):
                toks.append(sym(insn.disp & 0xFFFFFFFF))
                raw[insn.disp_offset:insn.disp_offset + 4] = b'\0' * 4
            if insn.imm_size == 4:
                imm = next((op.imm & 0xFFFFFFFF for op in insn.operands if op.type == capstone.x86.X86_OP_IMM), None)
                if imm is not None and in_image(imm):
                    toks.append(sym(imm))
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
                elif toks and toks[0].startswith('??_C@'):
                    window.append(('str', len(out), 0, 0))
                else:
                    window.append(('other', len(out), 0, 0))
            if insn.group(capstone.CS_GRP_CALL):
                reg_call = ops and ops[0].type == capstone.x86.X86_OP_REG and ops[0].reg in sink_regs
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
                window = []
            elif insn.group(capstone.CS_GRP_JUMP) or insn.group(capstone.CS_GRP_RET):
                window = []
            if len(window) > 8:
                window = window[-8:]
            # a register loaded with the sink's address (mov esi, [__imp_EngAlloc]; call esi)
            if insn.mnemonic == 'mov' and is_sink and ops and ops[0].type == capstone.x86.X86_OP_REG:
                sink_regs.add(ops[0].reg)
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


def compare_image(a_path, b_path, mask_lines):
    a, b = Image(a_path), Image(b_path)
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
           'renumbered': []}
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

    FUNCLET = re.compile(r'^__unwindfunclet\$(.+)\$\d+$')
    for name in sorted(set(ta) & set(tb)):
        na = normalise(a, md, *ta[name], mask_lines)
        nb = normalise(b, md, *tb[name], mask_lines)
        if na == nb:
            res['identical'] += 1
            continue
        # an unwind funclet: the compiler's numbering of a function's funclets may change with no change of what
        # each unwind state does; then the function's unwind maps (state -> funclet body) are equal
        m = FUNCLET.match(name)
        if m and unwind(a, ta, m.group(1)) is not None and unwind(a, ta, m.group(1)) == unwind(b, tb, m.group(1)):
            res['identical'] += 1
            res['renumbered'].append(name)
            continue
        else:
            first = next((i for i, (x, y) in enumerate(zip(na, nb)) if x != y), min(len(na), len(nb)))
            res['changed'].append({'name': name, 'insns': [len(na), len(nb)], 'first_diff': first,
                                   'before': fmt(na[first:first + 3]), 'after': fmt(nb[first:first + 3])})
    return res


def fmt(seq):
    return ['%s %s %s' % (m, h, ' '.join(t)) for m, h, t in seq]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('before')
    ap.add_argument('after')
    ap.add_argument('--image', action='append', help='image file name (repeatable; default: all in both folders)')
    ap.add_argument('--no-line-mask', action='store_true')
    ap.add_argument('--show', type=int, default=20)
    ap.add_argument('--json')
    args = ap.parse_args()

    names = args.image or sorted(f for f in os.listdir(args.before)
                                 if f.lower().endswith(IMAGE_EXT) and os.path.exists(os.path.join(args.after, f)))
    report, bad = {}, 0
    for n in names:
        r = compare_image(os.path.join(args.before, n), os.path.join(args.after, n), not args.no_line_mask)
        report[n] = r
        nc, na, nr = len(r['changed']), len(r['added']), len(r['removed'])
        bad += nc + na + nr
        print('%-22s identical %6d  changed %4d  added %3d  removed %3d' % (n, r['identical'], nc, na, nr))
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
