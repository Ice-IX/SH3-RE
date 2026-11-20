r"""Logic-audit fingerprints for the non-matching functions of sh3.exe TUs, or of any image's TUs
(the build.json "image" of each TU; kernel_audit's method).

Usage: sh3_audit.py <TU.cpp> [...] [--only ADDR ...] [--all] [-v]

Uses the TU's progress report (run sh3match on the TU first) and compiles the TU.  For every annotated
function whose status is not MATCH, our compiled copy and the original (extent as literal_scan:
next known function start / Ghidra body end / our size + 25%) are disassembled and compared:
  calls    call / jmp-out targets as names (imports by IAT name, ours by symbol, the original's
           through a symbol->address map built from every progress report's MATCH bindings and
           their inferred relocations); unresolved ones on both sides are counted, not named
  jcc      conditional branch kinds (multiset); x87 compare mnemonics; `test ah,N` masks
  imm      immediates of non-branch instructions (no relocation, esp arithmetic excluded)
  disp     displacements of memory operands off a non-esp/ebp base (field offsets)
  consts   float/double constants loaded from read-only data, by value
  globals  relocated data operands into .data/.bss by name (original side mapped back)
Differences are printed as `ours-only` / `orig-only` multisets: a triage list for reading the
disassembly by hand, not a verdict.  --all also prints functions with no differences.
"""
import argparse
import collections
import glob
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import capstone  # noqa: E402
from capstone import x86  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from literal_scan import Original  # noqa: E402
from symbols import imports_of, undecorate_import  # noqa: E402

FCMP = ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp', 'fcomi', 'fcomip', 'fucomi',
        'fucomip', 'ftst', 'ficom', 'ficomp')


def short(name):
    """'?Fn@Class@@...' -> 'Fn@Class' (signatures differ between TUs' views); others unchanged."""
    if name.startswith('?') and '@@' in name:
        return name[1:name.index('@@')]
    return name


def symbol_map(image_key):
    """{symbol: address} from every MATCH binding and its inferred relocation targets."""
    out = {}
    for rep in glob.glob(os.path.join(sh3match.PROGRESS, image_key, '**', '*.json'), recursive=True):
        try:
            r = sh3match.load_json(rep)
            fns = r['functions']
        except (ValueError, KeyError, TypeError, OSError):
            continue
        for fn in fns:
            if fn.get('status') != 'MATCH':
                continue
            try:
                out.setdefault(fn['symbol'], int(fn['address'], 16))
            except (KeyError, ValueError, TypeError):
                pass
            for k, v in (fn.get('inferred') or {}).items():
                try:
                    out.setdefault(k, int(v, 16))
                except (ValueError, TypeError):
                    pass
    return out


class Ctx:
    def __init__(self, image_key):
        self.orig = Original(image_key)
        self.img = self.orig.img
        self.iat = imports_of(sh3match.IMAGES[image_key])
        self.iat_rev = {v: k for k, v in self.iat.items()}
        self.sym = symbol_map(image_key)
        self.rev = {}
        for k, v in self.sym.items():
            self.rev.setdefault(v, k)
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True

    def name_of_addr(self, a):
        if a in self.iat_rev:
            return 'imp:' + self.iat_rev[a]
        if a in self.rev:
            return short(self.rev[a])
        for k, v in getattr(self, 'tu_sym', {}).items():
            if v == a:
                return short(k)
        return '@%08x' % a

    def name_of_sym(self, s):
        if s.startswith('__imp_'):
            return 'imp:' + undecorate_import(s[6:])
        return s


def fingerprint(ctx, ins_list, datakey, is_ours, base, size):
    """datakey(ins, op_or_None) -> key of a relocated / absolute data or code operand, or None."""
    fp = collections.OrderedDict((k, collections.Counter()) for k in
                                 ('calls', 'jcc', 'fcmp', 'imm', 'disp', 'consts', 'globals'))
    for ins in ins_list:
        m = ins.mnemonic
        ops = ins.operands
        if m == 'call' or (m == 'jmp' and ops and ops[0].type in (x86.X86_OP_IMM, x86.X86_OP_MEM)):
            op = ops[0] if ops else None
            if op is not None and op.type == x86.X86_OP_IMM:
                tgt = op.imm & 0xFFFFFFFF
                if m == 'jmp' and base <= tgt < base + size:
                    continue
                k = datakey(ins, op, 0) if is_ours else ctx.name_of_addr(tgt)
                fp['calls'][k or '?local'] += 1
            elif op is not None and op.type == x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                fp['calls'][datakey(ins, op, 0) or '?'] += 1
            else:
                fp['calls']['indirect'] += 1
            continue
        if m.startswith('j') and m != 'jmp':
            fp['jcc'][m] += 1
            continue
        if m in FCMP or m == 'fnstsw':
            fp['fcmp'][m] += 1
        if m == 'test' and len(ops) == 2 and ops[0].type == x86.X86_OP_REG and \
                ins.reg_name(ops[0].reg) == 'ah' and ops[1].type == x86.X86_OP_IMM:
            fp['fcmp']['test ah,%#x' % ops[1].imm] += 1
            continue
        for op in ops:
            if op.type == x86.X86_OP_IMM:
                k = datakey(ins, op, 0)
                if k:
                    fp['globals'][k] += 1
                    continue
                if ops[0].type == x86.X86_OP_REG and ins.reg_name(ops[0].reg) == 'esp':
                    continue
                if m in ('ret', 'retn'):
                    continue
                fp['imm'][op.imm & 0xFFFFFFFF] += 1
            elif op.type == x86.X86_OP_MEM:
                b = ins.reg_name(op.mem.base) if op.mem.base else None
                k = datakey(ins, op, op.size)
                if k:
                    fp['consts' if k.startswith(('f:', 'd:')) else 'globals'][k] += 1
                    continue
                if b in ('esp', 'ebp'):
                    continue
                fp['disp'][op.mem.disp] += 1
    return fp


def value_key(raw, width):
    if width in (4, 8) and raw is not None and len(raw) >= width:
        return '%s:%r' % ('d' if width == 8 else 'f', struct.unpack('<f' if width == 4 else '<d', raw[:width])[0])
    return None


def orig_key(ctx, a, width):
    """Key of an absolute address in the original."""
    if a in ctx.iat_rev:
        return 'imp:' + ctx.iat_rev[a]
    if a in ctx.rev:
        nm = ctx.rev[a]
        if not nm.startswith(('__real@', '??_C@')):
            return short(nm)
    sec = ctx.img.section_of(a)
    if sec is not None and sec[0].lower().startswith('.rdata'):
        if width in (4, 8):
            try:
                return value_key(ctx.img.read(a, width), width)
            except ValueError:
                pass
        s = ctx.orig.cstring(a, cap=256)
        if s and len(s) > 4 and all(32 <= c < 127 or c in (9, 10, 13) for c in s[:-1]):
            return 'str:%r' % s[:-1][:48].decode('latin1')
    return ctx.name_of_addr(a)


def audit_function(ctx, obj, sec, addr):
    """Fingerprint our COMDAT `sec` and the original at addr.
    Returns (ours, original, our instruction count, original instruction count)."""
    data = bytes(sec.data)
    size = len(data)
    relmap = {}
    for r in sec.relocs:
        relmap[r.offset] = (obj.symbol_by_index[r.symidx], r)

    def ours_key(ins, op, width):
        # the relocation field of this operand: disp for mem, the imm for imm
        hit = None
        for o in range(ins.address, ins.address + ins.size):
            if o in relmap:
                hit = o
        if hit is None:
            return None
        if op is not None:
            if op.type == x86.X86_OP_MEM and op.mem.disp == 0 and op.mem.base == 0 and op.mem.index == 0:
                pass
            # imm and mem in one instruction (mov [reloc], imm): assign the reloc to the field
            # whose encoded value matches the field contents
            rel_off = hit - ins.address
            if ins.mnemonic not in ('call', 'jmp'):
                if op.type == x86.X86_OP_IMM and getattr(ins, 'imm_offset', rel_off) != rel_off:
                    return None
                if op.type == x86.X86_OP_MEM and getattr(ins, 'disp_offset', rel_off) != rel_off:
                    return None
        s, r = relmap[hit]
        name = s.name or '?'
        field = struct.unpack_from('<i', data, hit)[0]
        if name.startswith('__imp_'):
            return 'imp:' + undecorate_import(name[6:])
        if name.startswith('$') or (s.secnum > 0 and obj.section(s.secnum).chars & 0x20):
            if name in ctx.tu_sym:
                return orig_key(ctx, ctx.tu_sym[name], width)
            return 'local' if name.startswith('$') else 'u:' + short(name)
        if s.secnum > 0 and name.startswith(('__real@', '__xmm@', '??_C@')):
            t = obj.section(s.secnum)
            off = s.value + field
            if name.startswith(('__real@', '__xmm@')) or width in (4, 8) and not name.startswith('??_C@'):
                k = value_key(bytes(t.data[off:off + 8]), width or 4)
                if k:
                    return k
            raw = bytes(t.data[off:off + 256])
            e = raw.find(b'\0')
            return 'str:%r' % raw[:e][:48].decode('latin1')
        if name in ctx.tu_sym and name not in ctx.sym:
            return orig_key(ctx, ctx.tu_sym[name], width)
        if name in ctx.sym:
            a = (ctx.sym[name] + field) & 0xFFFFFFFF if r.type == 0x06 else ctx.sym[name]
            return orig_key(ctx, a, width)
        return 'u:' + (short(name) if field == 0 or r.type != 0x06 else '%s+%d' % (short(name), field))

    def orig_datakey(ins, op, width):
        if op is None:
            return None
        if op.type == x86.X86_OP_IMM:
            v = op.imm & 0xFFFFFFFF
            if ins.mnemonic in ('call', 'jmp'):
                return ctx.name_of_addr(v)
            if ctx.orig.is_data(v) or 0x401000 <= v < 0x51b000:
                return orig_key(ctx, v, 0)
            return None
        if op.type == x86.X86_OP_MEM and (op.mem.base == 0 or (op.mem.disp & 0xFFFFFFFF) >= 0x500000):
            v = op.mem.disp & 0xFFFFFFFF
            if v >= 0x400000:
                return orig_key(ctx, v, width if op.mem.index == 0 else 0)
        return None

    L = list(ctx.md.disasm(data, 0))
    fo = fingerprint(ctx, L, ours_key, True, 0, size)
    import bisect
    st = ctx.orig.starts
    i = bisect.bisect_right(st, addr)
    n = (st[i] - addr) if i < len(st) else ctx.orig.extent(addr, size)
    if n < size * 0.6:          # a known start inside the function (split chunk, bad entry)
        n = ctx.orig.extent(addr, size)
    pe = ctx.orig.padded_end(addr, n)
    if pe:
        n = pe
    code = sh3match.read_upto(ctx.img, addr, n)
    R = list(ctx.md.disasm(code, addr))
    fr = fingerprint(ctx, R, orig_datakey, False, addr, n)
    pair_targets(ctx, L, R, ours_key, orig_datakey, addr)
    return fo, fr, len(L), len(R)


def _shape(ins):
    return ins.mnemonic + ' ' + ','.join(str(o.type) for o in ins.operands)


def pair_targets(ctx, L, R, ours_key, orig_datakey, addr):
    """Pair call targets / absolute data operands of aligned instructions (difflib on the
    instruction shapes): ctx.pairs[our key][orig key] counts, for the cross-check in main()."""
    import difflib
    sm = difflib.SequenceMatcher(None, [_shape(i) for i in L], [_shape(i) for i in R], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag not in ('equal', 'replace') or i2 - i1 != j2 - j1:
            continue
        for a, b in zip(L[i1:i2], R[j1:j2]):
            if a.mnemonic != b.mnemonic:
                continue
            for oa, ob in zip(a.operands, b.operands):
                if oa.type != ob.type or oa.type not in (x86.X86_OP_IMM, x86.X86_OP_MEM):
                    continue
                ka = ours_key(a, oa, oa.size if oa.type == x86.X86_OP_MEM else 0)
                if not ka or ka.startswith(('f:', 'd:', 'str:')) or ka == 'local':
                    continue
                kb = orig_datakey(b, ob, ob.size if ob.type == x86.X86_OP_MEM else 0)
                if a.mnemonic == 'call' and ob.type == x86.X86_OP_IMM:
                    kb = ctx.name_of_addr(ob.imm & 0xFFFFFFFF)
                if kb is None:
                    continue
                ctx.pairs.setdefault(ka, collections.Counter())[kb] += 1
                ctx.pair_sites.setdefault((ka, kb), set()).add(addr)



def diff(fo, fr):
    """Per fingerprint key, the ours-only / orig-only multisets (unresolved call/global names
    compared by count only)."""
    out = []
    for k in fo:
        a, b = fo[k], fr[k]
        oa, ob = a - b, b - a
        if k in ('calls', 'globals'):
            # unresolved names on both sides: compare counts only
            ua = sum(v for x, v in oa.items() if x.startswith(('u:', '?local')))
            ub = sum(v for x, v in ob.items() if x.startswith('@'))
            oa = collections.Counter({x: v for x, v in oa.items() if not x.startswith(('u:', '?local'))})
            ob = collections.Counter({x: v for x, v in ob.items() if not x.startswith('@')})
            if ua != ub or ((oa or ob) and (ua or ub)):
                oa.update({x: v for x, v in (a - b).items() if x.startswith(('u:', '?local'))})
                ob.update({x: v for x, v in (b - a).items() if x.startswith('@')})
        if oa or ob:
            fmt = (lambda c: ', '.join('%s%s' % (hex(x) if isinstance(x, int) else x,
                                                 '' if v == 1 else ' x%d' % v) for x, v in sorted(c.items(), key=str)))
            out.append('  %-7s ours-only: %s\n          orig-only: %s' % (k, fmt(oa), fmt(ob)))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('tus', nargs='+')
    ap.add_argument('--only', nargs='*', default=[])
    ap.add_argument('--all', action='store_true')
    a = ap.parse_args(argv)
    only = {int(x, 16) for x in a.only}
    ctxs = {}
    for cpp in a.tus:
        cpp = os.path.abspath(cpp)
        # the image of the TU's project (build.json "image"): sh3exe, or any DLL/.act (2026-11-04)
        key = sh3match.find_build_json(cpp)[1].get('image', 'sh3exe')
        if key not in ctxs:
            ctxs[key] = Ctx(key)
            ctxs[key].pairs, ctxs[key].pair_sites = {}, {}
        ctx = ctxs[key]
        root = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root')
        tu = os.path.relpath(cpp, root)
        base = os.path.join(sh3match.PROGRESS, key, os.path.splitext(tu)[0])
        rep = sh3match.load_json(base + '.json')
        ctx.tu_sym = {}
        for fn in rep['functions']:
            try:
                ctx.tu_sym.setdefault(fn['symbol'], int(fn['address'], 16))
            except (KeyError, ValueError, TypeError):
                pass
        proj_dir, cfg = sh3match.find_build_json(cpp)
        work = sh3match.make_workdir('audit')
        try:
            objp = os.path.join(work, 'tu.obj')
            sh3match.compile_tu(cpp, proj_dir, cfg, objp, workdir=work)
            obj = CoffObject.load(objp)
        finally:
            import shutil
            shutil.rmtree(work, ignore_errors=True)
        funcs = dict(sh3match.compiled_functions(obj))
        print('== %s' % tu)
        for fn in sorted(rep['functions'], key=lambda f: f['address']):
            if fn.get('status') == 'MATCH':
                continue
            ad = int(fn['address'], 16)
            if only and ad not in only:
                continue
            sec = funcs.get(fn.get('symbol'))
            if sec is None:
                print('%08x %s: not compiled' % (ad, fn.get('symbol')))
                continue
            fo, fr, nl, nr = audit_function(ctx, obj, sec, ad)
            d = diff(fo, fr)
            if d or a.all:
                print('%08x %s %s sim=%s ins %d/%d' % (ad, fn.get('kind'), fn.get('symbol'),
                                                       fn.get('similarity'), nl, nr))
                for line in d:
                    print(line)
    print('== cross-check of aligned call / data targets (our key -> original keys)')
    for ctx in ctxs.values():
     for ka in sorted(ctx.pairs):
        c = ctx.pairs[ka]
        resolved = not ka.startswith('u:')
        bad = [kb for kb in c if (resolved and kb != ka) or kb.startswith('@') is False and
               ka.startswith('u:') and kb.split('+')[0] != ka[2:].split('+')[0]]
        if len(c) > 1 or bad:
            print('  %s -> %s' % (ka, ', '.join('%s x%d [%s]' % (kb, v, ' '.join(
                '%x' % x for x in sorted(ctx.pair_sites[(ka, kb)]))) for kb, v in c.most_common())))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
