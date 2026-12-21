"""Logic audit fingerprints for Kernel.dll's non-matching functions (docs/kernel.md "Logic audit").

Usage: kernel_audit.py [<relinked Kernel.dll>] [--only NAME_OR_VA ...] [--verbose] [--json out.json]

For every game function with a known original address (the ltcgmatch reports, OTLENG_dx_a.ltcg.json
excluded: a stale split) whose relinked copy differs from the original (kernel_symdiff's masked
byte compare), both copies are disassembled and five fingerprints compared:
  calls    the call targets in order (direct, through the IAT, and jmp tail calls out of the
           function), resolved to names: imports by name, ours through the relink map, the
           original through the reports' symbols/aliases; an unnamed original target is matched
           by its first 16 bytes (relocation fields masked) against our target's
  jcc      the conditional branch kinds in order (je/jne/jl/...), plus the x87 compare
           mnemonics (fcom/fcomp/fcompp/fucom*/fnstsw) as a multiset
  imm      the immediates (not relocated, not branch displacements) as a multiset
  disp     the memory-operand displacements off a base register (field offsets, stack slots
           excluded: esp/ebp-based operands are frame layout, not logic) as a multiset
  globals  every relocated operand's target: .rdata targets by content (a literal or __real@
           is compared by its bytes, never by an inferred name), .data/.bss targets by name
Counts that differ only because cl repeated or CSE'd a load (one side has the same value more
often) are reported as 'count' differences; a value present on one side only is a 'value'
difference.  The output is a triage list for reading the disassembly by hand, not a verdict.
"""
import argparse
import bisect
import collections
import difflib
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kernel_symdiff as k  # noqa: E402
import capstone  # noqa: E402
from capstone import x86  # noqa: E402

CSERVER_ORIG = None   # cServer is a separate image (sh3match); not covered here
# original entry points the reports do not name (the D3DX block, kernel.py D3DX_ENTRIES) and
# CRT aliases: both sides resolve to the same key
ORIG_CODE = {0x1001d320: '_D3DXMatrixMultiply@12', 0x10020400: '_D3DXAssembleShader@28',
             0x1002053b: '_D3DXLoadSurfaceFromMemory@40', 0x1002098a: '_D3DXFilterTexture@16'}
ALIAS = {'__alloca_probe': '__chkstk'}
FCMP = ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp', 'fcomi', 'fcomip', 'fucomi',
        'fucomip', 'ftst', 'fnstsw')


def reports():
    """[(tu, address, size, symbol, aliases)] of every reported Kernel function (ltcgmatch reports)."""
    out = []
    for path in sorted(glob.glob(os.path.join(k.REPORTS, '*.ltcg.json'))):
        if os.path.basename(path).startswith('OTLENG_dx_a'):
            continue
        rep = json.load(open(path))
        tu = os.path.basename(path).split('.')[0]
        for f in rep.get('functions', []):
            if f.get('address') and f.get('symbol') and f.get('size'):
                out.append((tu, int(f['address'], 16), f['size'], f['symbol'],
                            list(f.get('aliases') or [])))
    return out


class Side:
    """One image (original or relink) with its names, imports and sections, giving
    side-independent keys for code and data addresses so the two sides can be compared."""

    def __init__(self, img, names, text_hi):
        self.img = img
        self.by_va = {}
        for n, va in names:
            self.by_va.setdefault(va, n)
        self.sorted = sorted(self.by_va)
        self.imports = {}
        for d in getattr(img.pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for i in d.imports:
                if i.name:
                    self.imports[i.address] = i.name.decode()
        self.secs = [(s.Name.rstrip(b'\0').decode(), img.base + s.VirtualAddress,
                      img.base + s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
                     for s in img.pe.sections]
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True
        self.xlate, self.peer = None, None   # original side: original va -> our va, our Side

    def section(self, va):
        for n, lo, hi in self.secs:
            if lo <= va < hi:
                return n
        return '?'

    def masked(self, va, n):
        b = self.img.read(va, n)
        m = self.img.mask(va, n, True)
        return bytes(0 if m[i] else b[i] for i in range(n))

    def code_key(self, va):
        if va in self.imports:
            return 'imp:' + self.imports[va]
        if self.xlate is not None and va in self.code_xlate:
            return self.peer.code_key(self.code_xlate[va])
        if self.xlate is not None and va in ORIG_CODE:
            return ORIG_CODE[va]
        n = self.by_va.get(va)
        if n:
            return ALIAS.get(n, n)
        return 'code#' + self.masked(va, 16).hex()

    def data_key(self, va, size=0):
        """Comparable key of a data address: import name, vftable by its slots, .rdata by content,
        .data/.bss by name (or section@va)."""
        if va in self.imports:
            return 'imp:' + self.imports[va]
        sec = self.section(va)
        if sec == '.rdata' and va in self.img.relocs:
            # a pointer table (vftable): by the functions its first entries point to
            ents = []
            for k_ in range(4):
                if va + 4 * k_ not in self.img.relocs:
                    break
                t = struct.unpack('<I', self.img.read(va + 4 * k_, 4))[0]
                ents.append(self.code_key(t) if self.section(t) == '.text' else '?')
            return 'ptrs:' + ','.join(e[:30] for e in ents)
        if self.xlate is not None and sec != '.rdata':
            if va in self.xlate:
                return self.peer.data_key(self.xlate[va], size)
            keys = self.xlate_sorted
            j = bisect.bisect_right(keys, va) - 1
            if j >= 0 and va - keys[j] < 0x40 and self.section(keys[j]) == sec:
                return self.peer.data_key(self.xlate[keys[j]] + va - keys[j], size)
            return 'orig.%s@%08x' % (sec, va)
        if sec == '.rdata':
            raw = self.img.read(va, 64)
            z = raw.find(b'\0')
            if 3 <= z and all(32 <= c < 127 or c in (9, 10, 13) for c in raw[:z]):
                return 'str:' + raw[:z].decode('latin-1')
            if va not in self.img.relocs:
                return 'rdata:' + raw[:size if 0 < size <= 10 else 8].hex()
        n = self.by_va.get(va)
        if n:
            return n
        j = bisect.bisect_right(self.sorted, va) - 1
        if j >= 0 and va - self.sorted[j] < 0x400:
            return '%s+%#x' % (self.by_va[self.sorted[j]], va - self.sorted[j])
        return '%s@%08x' % (sec, va)

    def fingerprint(self, va, size):
        """The five fingerprints of the module docstring (calls, jcc/fcmp, imm, disp, globals)."""
        # cl places switch tables after the body: stop at the first in-function table dword
        for p in range(va, va + size - 3):
            if p in self.img.relocs:
                t = struct.unpack('<I', self.img.read(p, 4))[0]
                if va <= t < va + size and p + 4 in self.img.relocs:
                    size = p - va
                    break
        code = self.img.read(va, size)
        regimp = {}   # register -> import loaded into it (cl caches an import in esi/edi/ebx)
        fp = {'calls': [], 'jcc': [], 'fcmp': collections.Counter(), 'imm': collections.Counter(),
              'disp': collections.Counter(), 'globals': collections.Counter(), 'gseq': []}
        for ins in self.md.disasm(code, va):
            relf = set()
            for k_ in range(ins.size):
                if ins.address + k_ in self.img.relocs:
                    relf.add(ins.address + k_)
            mn = ins.mnemonic
            if mn in FCMP:
                fp['fcmp'][mn] += 1
            if mn.startswith('j') and mn != 'jmp':
                fp['jcc'].append(mn)
                continue
            if mn.startswith('loop') or mn == 'jecxz':
                continue
            if mn in ('call', 'jmp'):
                op = ins.operands[0]
                if op.type == x86.X86_OP_IMM:
                    t = op.imm
                    if mn == 'call' or not (va <= t < va + size):
                        fp['calls'].append(('' if mn == 'call' else 'jmp ') + self.code_key(t))
                    continue
                if op.type == x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                    t = struct.unpack('<I', self.img.read(op.mem.disp & 0xffffffff, 4))[0]
                    fp['calls'].append(('' if mn == 'call' else 'jmp ')
                                       + self.code_key(op.mem.disp & 0xffffffff))
                    continue
                if op.type == x86.X86_OP_REG and op.reg in regimp:
                    fp['calls'].append(('' if mn == 'call' else 'jmp ') + regimp[op.reg])
                    continue
                if mn == 'call':
                    if op.type == x86.X86_OP_MEM and op.mem.base in (x86.X86_REG_ESP, x86.X86_REG_EBP):
                        fp['calls'].append('call-local')   # a function pointer in a stack slot
                    elif op.type == x86.X86_OP_MEM:
                        fp['calls'].append('vcall+%#x' % (op.mem.disp & 0xffffffff))
                    else:
                        fp['calls'].append('indirect')
                    continue
            if ins.operands and ins.operands[0].type == x86.X86_OP_REG and mn not in ('cmp', 'test', 'push'):
                o1 = ins.operands[1] if len(ins.operands) > 1 else None
                if mn == 'mov' and o1 is not None and o1.type == x86.X86_OP_MEM and o1.mem.base == 0                         and o1.mem.index == 0 and (o1.mem.disp & 0xffffffff) in self.imports:
                    regimp[ins.operands[0].reg] = 'imp:' + self.imports[o1.mem.disp & 0xffffffff]
                    continue   # the import load itself is counted as the call
                regimp.pop(ins.operands[0].reg, None)
            if mn in ('add', 'sub') and ins.operands[0].type == x86.X86_OP_REG                     and ins.operands[0].reg == x86.X86_REG_ESP:
                continue   # stack cleanup / frame size: scheduling, not logic
            for op in ins.operands:
                if op.type == x86.X86_OP_IMM:
                    v = op.imm & 0xffffffff
                    if relf and ins.address + ins.size - 4 in relf and v >= 0x10000000:
                        if va <= v < va + size:
                            fp['globals']['label'] += 1
                        elif self.section(v) == '.text':
                            fp['globals']['&' + self.code_key(v)] += 1
                        else:
                            fp['globals'][self.data_key(v)] += 1
                            fp['gseq'].append(self.data_key(v))
                    else:
                        fp['imm'][v if v < 0x80000000 else v - 0x100000000] += 1
                elif op.type == x86.X86_OP_MEM:
                    d = op.mem.disp & 0xffffffff
                    if relf and va <= d < va + size + 0x400:
                        fp['globals']['table'] += 1
                    elif op.mem.base == 0 and op.mem.index == 0 or (relf and d >= 0x10000000):
                        fp['globals'][self.data_key(d, op.size)] += 1
                        fp['gseq'].append(self.data_key(d, op.size))
                    elif op.mem.base not in (x86.X86_REG_ESP, x86.X86_REG_EBP):
                        fp['disp'][d if d < 0x80000000 else d - 0x100000000] += 1
        return fp


def _norm(side, ins, base, size):
    """Instruction text with addresses replaced by function offsets or side-independent keys."""
    txt = ins.mnemonic + ' ' + ins.op_str
    out = []
    for tok in txt.replace(',', ' , ').replace('[', ' [ ').replace(']', ' ] ').split():
        if tok.startswith('0x') and len(tok) >= 10:
            v = int(tok, 16)
            if base <= v < base + size:
                tok = '+%#x' % (v - base)
            elif side.section(v) == '.text':
                tok = side.code_key(v)[:40]
            else:
                tok = side.data_key(v, 4)[:40]
        out.append(tok)
    return ' '.join(out).replace(' , ', ', ').replace(' [ ', '[').replace(' ] ', ']').replace(' ]', ']')


def sidebyside(sa, va, size, sb, mine, osize):
    da = [(i.address - va, _norm(sa, i, va, size)) for i in sa.md.disasm(sa.img.read(va, size), va)]
    db = [(i.address - mine, _norm(sb, i, mine, osize)) for i in sb.md.disasm(sb.img.read(mine, osize), mine)]
    sm = difflib.SequenceMatcher(a=[t for _, t in da], b=[t for _, t in db], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        for k_ in range(max(i2 - i1, j2 - j1)):
            l = da[i1 + k_] if i1 + k_ < i2 else None
            r = db[j1 + k_] if j1 + k_ < j2 else None
            print('%s %-62s| %s' % (' ' if tag == 'equal' else '*',
                                    ('%4x %s' % l)[:62] if l else '', ('%4x %s' % r)[:62] if r else ''))


def ctr_diff(a, b):
    out = []
    for key in sorted(set(a) | set(b), key=str):
        if a[key] != b[key]:
            kind = 'count' if a[key] and b[key] else 'value'
            out.append((kind, key, a[key], b[key]))
    return out


def seq_diff(a, b):
    sm = difflib.SequenceMatcher(a=a, b=b, autojunk=False)
    return [(tag, a[i1:i2], b[j1:j2]) for tag, i1, i2, j1, j2 in sm.get_opcodes() if tag != 'equal']


def fmt(v):
    return ('%#x' % v) if isinstance(v, int) and abs(v) > 9 else str(v)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('new', nargs='?', default=os.path.join(k.toolpaths.BUILD, 'relink', 'kernel', 'Kernel.dll'))
    ap.add_argument('--only', nargs='*')
    ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--json')
    ap.add_argument('--sbs', action='store_true', help='print an aligned side-by-side disassembly of --only')
    a = ap.parse_args(argv)
    A, B = k.Img(k.ORIG), k.Img(a.new)
    ours = k.map_names(os.path.splitext(a.new)[0] + '.map')
    known = k.known_names()
    orig_names = [(n, va) for n, (va, size, kind) in known.items()]
    sa = Side(A, orig_names, k.GAME_TEXT[1])
    sb = Side(B, [(n, va) for n, va in ours.items()], None)
    our_addrs = sorted(set(ours.values()))
    # data correspondence: the relocated operands of every function whose masked bytes are
    # identical pair an original address with ours (plus the named data items of the reports)
    xl = {}
    for n, (va, size, kind) in known.items():
        if kind == 'data' and n in ours:
            xl.setdefault(va, ours[n])
    for tu, va, size, sym, aliases in reports():
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is None:
            continue
        x, y = A.read(va, size), B.read(mine, size)
        ma, mb = A.mask(va, size, True), B.mask(mine, size, True)
        if any(not ma[i] and not mb[i] and x[i] != y[i] for i in range(size)):
            continue
        for off in range(size - 3):
            if va + off in A.relocs and mine + off in B.relocs:
                xl.setdefault(struct.unpack('<I', A.read(va + off, 4))[0],
                              struct.unpack('<I', B.read(mine + off, 4))[0])
    sa.xlate, sa.peer, sa.xlate_sorted = xl, sb, sorted(xl)
    sa.code_xlate = {}
    for tu, va, size, sym, aliases in reports():
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is not None:
            sa.code_xlate.setdefault(va, mine)
    # the reports' size is our compiled copy's; the original's extent is kernel_symdiff.orig_extent
    starts = sorted({va_ for _, va_, _, _, _ in reports()} | {k.GAME_TEXT[1]})

    def orig_size(va_, size_):
        return k.orig_extent(A, va_, starts[bisect.bisect_right(starts, va_)])
    seen, results = set(), []
    for tu, va, size, sym, aliases in reports():
        if va in seen:
            continue
        seen.add(va)
        if a.only and not any(o in (sym, '%08x' % va) or o in sym for o in a.only):
            continue
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is None:
            results.append({'tu': tu, 'va': va, 'sym': sym, 'missing': True})
            continue
        x, y = A.read(va, size), B.read(mine, size)
        ma, mb = A.mask(va, size, True), B.mask(mine, size, True)
        d = sum(1 for i in range(size) if not ma[i] and not mb[i] and x[i] != y[i])
        if not d and not a.only:
            continue
        j = bisect.bisect_right(our_addrs, mine)
        osize = min(our_addrs[j] - mine, size + 0x400) if j < len(our_addrs) else size
        size = orig_size(va, size)
        fa, fb = sa.fingerprint(va, size), sb.fingerprint(mine, osize)
        # an original global no matched function references: pair it with ours by position in
        # the reference sequence (same slot of an equal-length replaced run), reported as 'paired'
        sm = difflib.SequenceMatcher(a=fa['gseq'], b=fb['gseq'], autojunk=False)
        paired = {}
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == 'replace' and i2 - i1 == j2 - j1:
                for p_, q_ in zip(fa['gseq'][i1:i2], fb['gseq'][j1:j2]):
                    if p_.startswith('orig.') and paired.get(p_, q_) == q_:
                        paired[p_] = q_
        for p_, q_ in paired.items():
            if fa['globals'][p_] == fb['globals'][q_] - fa['globals'][q_]:
                fa['globals'][q_] += fa['globals'].pop(p_)
            else:
                paired[p_] = None
        if a.sbs:
            sidebyside(sa, va, size, sb, mine, osize)
        r = {'tu': tu, 'va': va, 'paired': {p_: q_ for p_, q_ in paired.items() if q_}, 'sym': sym, 'size': size, 'our_size': osize, 'bytes': d,
             'calls': seq_diff(fa['calls'], fb['calls']), 'jcc': seq_diff(fa['jcc'], fb['jcc']),
             'fcmp': ctr_diff(fa['fcmp'], fb['fcmp']), 'imm': ctr_diff(fa['imm'], fb['imm']),
             'disp': ctr_diff(fa['disp'], fb['disp']), 'globals': ctr_diff(fa['globals'], fb['globals'])}
        r['clean'] = [c for c in ('calls', 'jcc', 'fcmp', 'imm', 'disp', 'globals') if not r[c]]
        r['value'] = [c for c in ('imm', 'disp', 'globals', 'fcmp')
                      if any(t[0] == 'value' for t in r[c])] + [c for c in ('calls', 'jcc') if r[c]]
        results.append(r)
    for r in results:
        if r.get('missing'):
            print('%08x %-10s %s MISSING' % (r['va'], r['tu'], r['sym']))
            continue
        tag = 'IDENTICAL' if len(r['clean']) == 6 else ('counts-only' if not r['value'] else
                                                       'CHECK ' + ','.join(r['value']))
        print('%08x %-10s %5d/%-5d %-40s %s' % (r['va'], r['tu'], r['bytes'], r['size'], r['sym'][:40], tag))
        if a.verbose and r['paired']:
            print('      paired  ' + ', '.join('%s=%s' % kv for kv in sorted(r['paired'].items()))[:300])
        if a.verbose and len(r['clean']) < 6:
            for c in ('calls', 'jcc'):
                for tag_, p, q in r[c]:
                    print('      %-7s %s  orig %s  ours %s' % (c, tag_, p, q))
            for c in ('fcmp', 'imm', 'disp', 'globals'):
                for kind, key, n1, n2 in r[c]:
                    if kind == 'value' or a.verbose:
                        print('      %-7s %-5s %-40s orig %d ours %d' % (c, kind, str(fmt(key))[:40], n1, n2))
    if a.json:
        json.dump(results, open(a.json, 'w'), indent=1, default=str)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
