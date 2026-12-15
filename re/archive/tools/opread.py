r"""What each function reads: argument slots, members and globals of ours against the original (parC2 pass).

A correctness sweep for DIFFs (codegen-recipes item 135).  parC's CSubTargeting::Init was a DIFF
whose frame was 8 bytes short because ours tested and searched the 1st argument where sh3.exe used the
2nd: the codegen difference was a logic bug.  This tool compares *what is read*, normalised for
register allocation and frame layout, so such bugs stand out among scheduling noise.

Method.  Both bodies (our COMDAT, the original at its annotated address up to the next known start)
are decoded with capstone and walked linearly with a small symbolic state:
* the esp depth below the entry esp (push/pop/sub/add esp, `and esp` counts 4, callee-pops from the
  callee's calling convention: thiscall/stdcall decorated names, vtable/IAT calls, else the
  `add esp,N` after the call), so `[esp+K]` becomes an entry-relative slot: >= 4 is argument
  (K-4)/4, below 0 a local; `mov ebp,esp` frames resolve through the same slot numbers;
* a descriptor per register and per stack slot: `this` (ecx at entry), `argN`, `D->+off` (a load
  from a register holding D), `G:addr` (a global; ours resolved through relocations: the report
  bindings of every TU, the import table, and the reloc targets of this object's MATCH functions),
  `ret(f)` after a call, `#imm`, `0`; a spill keeps its descriptor (a reload is the same value).
  Jump targets merge the states recorded at their jumps (a register differing between paths
  becomes `?`).
Per function it reports
* **args**: the argument slots read (directly, not via spills) in ours vs the original;
* **reads**: the multiset of memory reads `argN`, `this->+off`, `argN->+off`, `G:..` (+ size)
  that differ (locals and `?`-rooted reads are left out: frame layout and loop pointers);
* **events**: the calls (target, argument descriptors, `this`) and compares/tests (both
  operands) in order, aligned with difflib on (kind, target), with each aligned pair whose
  descriptors differ.  Mismatches whose descriptors are both `?`-free are flagged `!`.
A score orders functions: args differences x10, `!` events x3, a read on one side only x3 (`!`),
a read count difference x1.  Calibration (parC2): 0 over the 258 MATCH functions of Mission/ and
sh3commands/.

Usage:
  opread.py TU.cpp ADDR [-v]                 one function (ADDR hex; the symbol from the TU's report)
  opread.py --all [--dirs D1,D2] [--min S] [--status DIFF] [-v]
                                             every DIFF of the sh3exe reports whose TU path contains
                                             one of D1,D2 (e.g. Mission,sh3commands), score >= S
  --obj-dir DIR   take objects from DIR/<tu rel>.obj (sh3recheck's SH3MATCH_OBJ_DIR layout under
                  DIR\sh3exe) instead of compiling (compiles go below SH3MATCH_TMP)
  --trace         debugging output of the walk
Reports are read from SH3MATCH_PROGRESS (via sh3match).  Matching-side analysis tool (DIFF triage).
Limits: the walk is linear (back edges are not iterated), so loop registers read as `?`; x87 values
are not tracked (fld/fst reads and stores are); a deferred cdecl `add esp` merges argument lists.
"""
import collections
import difflib
import glob
import json
import os
import re
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import capstone  # noqa: E402
from capstone import x86  # noqa: E402

import sh3match  # noqa: E402

REG32 = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')
SUB = {'al': 'eax', 'ah': 'eax', 'ax': 'eax', 'cl': 'ecx', 'ch': 'ecx', 'cx': 'ecx', 'dl': 'edx', 'dh': 'edx',
       'dx': 'edx', 'bl': 'ebx', 'bh': 'ebx', 'bx': 'ebx', 'si': 'esi', 'di': 'edi', 'bp': 'ebp', 'sp': 'esp'}
for _r in REG32:
    SUB[_r] = _r
SAVED = ('ebx', 'esi', 'edi', 'ebp')
TRACE = False
MAXD = 3          # descriptor nesting kept
_MD = None


def md():
    global _MD
    if _MD is None:
        _MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        _MD.detail = True
    return _MD


def callee_pops(name):
    """True (callee pops its arguments), False (cdecl) or None (unknown) for a decorated name."""
    if name is None:
        return None
    if name.startswith('__imp_'):
        return True if '@' in name[7:] and not name[6:].startswith('?') else (None if not name[6:].startswith('?') else callee_pops(name[6:]))
    if name.startswith('?'):
        m = re.search(r'@@([A-Z])([A-Z])([A-Z]?)', name)
        if not m:
            return None
        a = m.group(1)
        if a in 'YZ' or a in 'CDKLST':      # global / static member: [conv]
            conv = m.group(2)
        else:                                # member: [cv][conv]
            conv = m.group(3)
        return conv in ('E', 'G') if conv else None
    if name.startswith('_') and re.search(r'@\d+$', name):
        return True
    if name.startswith('_'):
        return False
    return None


def depth_of(d):
    return d.count('->') + d.count('(')


def wrap(d, fmt):
    if d is None:
        d = '?'
    if depth_of(d) >= MAXD:
        d = '~'
    return fmt % d


class Walker:
    """One linear walk.  sym(addr_of_field, value) -> name for relocated fields (ours) or None (orig)."""

    def __init__(self, data, base, field_sym, name_of, mapped=lambda a: False, self_ref=None):
        self.mapped = mapped
        self.peek = None            # orig: read image bytes (x87 constants by value)
        self.self_ref = self_ref
        self.base, self.size = base, len(data)
        self.written = set()        # stack slots stored to anywhere earlier (spills into argument slots)
        self.insns = list(md().disasm(data, base))
        # switch tables (jump / index byte tables) inside the function: stop decoding at the first
        cut = None
        for ins in self.insns:
            for op in ins.operands:
                if op.type == x86.X86_OP_MEM and op.mem.index and ins.disp_size == 4:
                    t = self_ref(ins, ins.disp_offset) if self_ref else None
                    if t is None and base and base < (op.mem.disp & 0xFFFFFFFF) < base + len(data):
                        t = (op.mem.disp & 0xFFFFFFFF) - base
                    if t is not None and t > ins.address - base and (cut is None or t < cut):
                        cut = t
        if cut is not None:
            self.insns = [i for i in self.insns if i.address - base < cut]
        self.field_sym = field_sym      # (insn, field offset) -> 'G:..' or None
        self.name_of = name_of          # absolute address -> 'G:..'
        self.events = []
        self.reads = collections.Counter()
        self.args = collections.Counter()

    # -- operand evaluation ------------------------------------------------------------------
    def glob_of(self, ins, field_off, value):
        """'G:..' name of a 4-byte address field (relocation symbol, else a mapped image address) or None."""
        g = self.field_sym(ins, field_off) if field_off else None
        if g is not None:
            return g + ('+%#x' % value if value else '')
        v = value & 0xFFFFFFFF
        if v >= 0x400000 and self.mapped(v):
            return self.name_of(v)
        return None

    def addr(self, ins, op, st):
        """('stk', entry offset) | ('mem', descriptor of the address) for a memory operand."""
        m = op.mem
        base = ins.reg_name(m.base) if m.base else None
        index = ins.reg_name(m.index) if m.index else None
        if m.segment and ins.reg_name(m.segment) == 'fs':
            return ('mem', 'fs:%#x' % m.disp)
        disp = m.disp
        if base == 'esp' and index is None:
            # under `and esp,-8` esp-relative operands are locals only (their entry offset is unknown)
            return ('stk', disp - st['depth'] - (0x100000 if st.get('aligned') else 0))
        bd = st['regs'].get(base) if base else None
        if isinstance(bd, tuple) and index is None:      # a stack address in a register (ebp frame, lea)
            return ('stk', bd[1] + disp)
        g = None
        if ins.disp_size == 4:
            if self.is_table(ins, ins.disp_offset, disp):
                g = 'TABLE'
            else:
                g = self.glob_of(ins, ins.disp_offset, disp)
        if base is None and index is None:
            return ('mem', g or '#%#x' % (disp & 0xFFFFFFFF))
        parts = []
        if base:
            parts.append(self.dstr(bd))
        if index:
            parts.append('%s*%d' % (self.dstr(st['regs'].get(index)), m.scale) if m.scale > 1 else self.dstr(st['regs'].get(index)))
        inner = '+'.join(parts) if len(parts) > 1 else parts[0]
        if depth_of(inner) >= MAXD:
            inner = '~'
        if g:
            return ('mem', '%s[%s]' % (g, inner))
        if len(parts) > 1:
            inner = '(%s)' % inner
        return ('mem', '%s->%s%#x' % (inner, '-' if disp < 0 else '+', abs(disp)))

    def is_table(self, ins, off, disp):
        if self.self_ref is not None:
            return self.self_ref(ins, off) is not None
        v = disp & 0xFFFFFFFF
        return self.base <= v < self.base + self.size

    @staticmethod
    def dstr(d):
        if d is None:
            return '?'
        if isinstance(d, tuple):
            # a stack address (c2 reuses dead argument slots for locals, so `&argN` is not told apart)
            return '&loc'
        return d

    def load(self, ins, op, st, count=True):
        """Descriptor of the value a memory operand reads (stack slot contents, `argN`, or the address
        descriptor); with count, record argument and memory reads for the report."""
        a = self.addr(ins, op, st)
        if a[0] == 'stk':
            off = a[1]
            if off in st['slots']:
                return st['slots'][off]
            if off >= 4 and off not in self.written:
                n = '%s' % ('arg%d' % ((off - 4) // 4) if off % 4 == 0 else 'arg%d+%d' % ((off - 4) // 4, off % 4))
                if count:
                    self.args[n] += 1
                    self.reads[n] += 1
                return n
            return None
        k = a[1]
        if self.peek and ins.mnemonic.startswith('f') and op.size in (4, 8):
            mm = re.fullmatch(r'G:([0-9a-f]+)(=\S*)?', k)
            if mm:
                try:
                    raw = self.peek(int(mm.group(1), 16), op.size)
                    k = 'C:' + raw[::-1].hex()      # an x87 constant by value (ours: __real@hex)
                except Exception:
                    pass
        if count:
            kk = gkey(k)
            if re.match(r'(this|arg\d|G:|C:|fs:|ret\()', kk) and '?' not in kk and '~' not in kk:
                self.reads['%s:%d' % (k, op.size)] += 1
        return k

    def value(self, ins, op, st, count=True):
        """Descriptor of any source operand (register, immediate/global address, memory)."""
        if op.type == x86.X86_OP_REG:
            r = ins.reg_name(op.reg)
            v = st['regs'].get(SUB.get(r, r))
            return v
        if op.type == x86.X86_OP_IMM:
            g = self.glob_of(ins, ins.imm_offset if ins.imm_size == 4 else 0, op.imm)
            if g:
                return '&' + g
            return '0' if op.imm == 0 else '#%#x' % (op.imm & 0xFFFFFFFF)
        if op.type == x86.X86_OP_MEM:
            return self.load(ins, op, st, count)
        return None

    def store(self, ins, op, st, val):
        """Record a write of descriptor `val`: register or stack slot state, or a memory-store event."""
        if op.type == x86.X86_OP_REG:
            r = ins.reg_name(op.reg)
            full = SUB.get(r, r)
            if full == 'esp':
                return
            st['regs'][full] = val if r == full else None
            st['dirty'].add(full)
            return
        if op.type == x86.X86_OP_MEM:
            a = self.addr(ins, op, st)
            if a[0] == 'stk':
                st['slots'][a[1]] = val if op.size == 4 else None
                self.written.update(x - x % 4 for x in range(a[1], a[1] + op.size))
            else:
                self.events.append(('st', a[1], (self.dstr(val),), ins.address))

    # -- the walk ------------------------------------------------------------------------------
    def walk(self):
        """Walk the instructions once, filling self.args, self.reads and self.events."""
        insns = self.insns
        st = {'depth': 0, 'regs': {'ecx': 'this', 'eax': None, 'edx': None, 'ebx': 'saved', 'esi': 'saved',
                                   'edi': 'saved', 'ebp': 'saved'},
              'slots': {}, 'pend': [], 'dirty': set()}
        targets = {}            # address -> [state copies]
        prologue = True
        body_depth = None
        last_branch = None
        dead = False

        def snap(s):
            return {'aligned': s.get('aligned'), 'depth': s['depth'], 'regs': dict(s['regs']), 'slots': dict(s['slots']),
                    'pend': list(s['pend']), 'dirty': set(s['dirty'])}

        def merge(states):
            out = snap(states[0])
            for s in states[1:]:
                for r in list(out['regs']):
                    if s['regs'].get(r) != out['regs'][r]:
                        out['regs'][r] = None
                for k in list(out['slots']):
                    if s['slots'].get(k) != out['slots'][k]:
                        del out['slots'][k]
                out['dirty'] |= s['dirty']
            return out

        for k, ins in enumerate(insns):
            m = ins.mnemonic
            ops = ins.operands
            inc = targets.get(ins.address)
            if TRACE:
                sys.stdout.write('    %6x d=%-4x p=%d %s %s\n' % (ins.address, st['depth'], len(st['pend']), m, ins.op_str))
            if dead:
                if inc:
                    st = merge(inc)
                else:
                    st = snap(st)
                    st['depth'] = last_branch if last_branch is not None else (body_depth if body_depth is not None else st['depth'])
                    st['regs'] = {r: (v if isinstance(v, tuple) and r == 'ebp' else None) for r, v in st['regs'].items()}
                    st['pend'] = []
                dead = False
            elif inc:
                st = merge([st] + inc)
            if inc:
                last_branch = st['depth']
            if prologue and not (m == 'push' or (m == 'sub' and ins.op_str.startswith('esp,'))
                                 or (m == 'mov' and ins.op_str == 'ebp, esp') or (m == 'and' and ins.op_str.startswith('esp,'))):
                prologue = False
                body_depth = st['depth']
            if m == 'push':
                v = self.value(ins, ops[0], st)
                st['depth'] += 4
                st['slots'][-st['depth']] = v
                is_save = ops[0].type == x86.X86_OP_REG and ins.reg_name(ops[0].reg) in SAVED and v == 'saved'
                if not prologue and not is_save:
                    st['pend'].append(v)
                continue
            if m == 'pop':
                v = st['slots'].get(-st['depth'])
                st['depth'] -= 4
                if st['pend']:
                    st['pend'].pop()
                self.store(ins, ops[0], st, v)
                continue
            if m in ('sub', 'add') and ops and ops[0].type == x86.X86_OP_REG and ins.reg_name(ops[0].reg) == 'esp':
                if ops[1].type == x86.X86_OP_IMM:
                    n = ops[1].imm if m == 'sub' else -ops[1].imm
                    st['depth'] += n
                    if n < 0:
                        drop = (-n) // 4
                        st['pend'] = st['pend'][:max(0, len(st['pend']) - drop)]
                continue
            if m == 'and' and ops[0].type == x86.X86_OP_REG and ins.reg_name(ops[0].reg) == 'esp':
                st['depth'] += 4
                st['aligned'] = True
                continue
            if m == 'mov' and ins.op_str == 'ebp, esp':
                st['regs']['ebp'] = ('stk', -st['depth'])
                st['dirty'].add('ebp')
                continue
            if m in ('mov', 'movzx', 'movsx'):
                v = self.value(ins, ops[1], st)
                if m != 'mov' and v is not None:
                    v = v if ops[1].type != x86.X86_OP_MEM else v
                self.store(ins, ops[0], st, v)
                continue
            if m == 'lea':
                a = self.addr(ins, ops[1], st)
                v = ('stk', a[1]) if a[0] == 'stk' else wrap(a[1], '&(%s)')
                self.store(ins, ops[0], st, v)
                continue
            if m in ('xor', 'sub') and ops[0].type == x86.X86_OP_REG and ops[1].type == x86.X86_OP_REG and ops[0].reg == ops[1].reg:
                self.store(ins, ops[0], st, '0')
                continue
            if m in ('cmp', 'test'):
                a = self.dstr(self.value(ins, ops[0], st))
                b = self.dstr(self.value(ins, ops[1], st))
                if m == 'test' and a == b:
                    b = '0'             # test r,r == cmp r,0 (sh3.exe often compares with a 0 register)
                self.events.append(('cmp', '', (a, b), ins.address))
                continue
            if m == 'call':
                op = ops[0]
                tgt = None
                pops = None
                # a large frame: `mov eax,N / call __chkstk` (or __alloca_probe) allocates N bytes
                prv = insns[k - 1] if k else None
                if prv is not None and prv.mnemonic == 'mov' and prv.op_str.startswith('eax, 0x') and \
                        not st['pend'] and op.type == x86.X86_OP_IMM and prv.operands[1].type == x86.X86_OP_IMM \
                        and prv.operands[1].imm >= 0x1000:
                    st['depth'] += prv.operands[1].imm
                    st['regs']['eax'] = None
                    continue
                if op.type == x86.X86_OP_IMM:
                    tgt = self.glob_of(ins, ins.imm_offset, op.imm) if self.field_sym(ins, ins.imm_offset) else self.name_of(op.imm & 0xFFFFFFFF)
                elif op.type == x86.X86_OP_MEM:
                    a = self.addr(ins, op, st)
                    tgt = '*' + self.dstr(a[1]) if a[0] == 'mem' else '*loc'
                    if a[0] == 'mem' and a[1].startswith('G:'):
                        tgt = a[1]
                    if a[0] == 'mem' and not a[1].startswith('G:'):
                        pops = True     # vtable call: thiscall / COM stdcall
                else:
                    rv = self.dstr(st['regs'].get(ins.reg_name(op.reg)))
                    # a register loaded from an IAT slot / function pointer global is that call
                    tgt = rv if rv.startswith('G:') else '*' + rv
                if pops is None and tgt and tgt.startswith('G:'):
                    pops = callee_pops(tgt[2:].split('+')[0].split('=')[-1])
                if pops is None:
                    # caller cleanup: an `add esp,N` before the next call/branch/push (the scheduler
                    # may put a load between the call and the add)
                    pops = True
                    # (cl defers the cleanup of consecutive cdecl calls: `call A / push .. / call B /
                    # add esp,N`, so the scan runs to the next branch or ret)
                    for nxt in insns[k + 1:k + 60]:
                        if nxt.mnemonic == 'add' and nxt.op_str.startswith('esp,'):
                            pops = False
                            break
                        if nxt.mnemonic in ('ret', 'pop') or nxt.mnemonic.startswith('j') or \
                                nxt.op_str.split(',')[0] == 'esp':
                            break
                args = tuple(self.dstr(v) for v in reversed(st['pend']))
                self.events.append(('call', tgt or '?', (self.dstr(st['regs'].get('ecx')),) + args, ins.address))
                if pops:
                    st['depth'] -= 4 * len(st['pend'])
                    st['pend'] = []
                st['regs']['eax'] = wrap(tgt or '?', 'ret(%s)')
                st['regs']['ecx'] = st['regs']['edx'] = None
                continue
            if m == 'ret':
                self.events.append(('ret', '', (self.dstr(st['regs'].get('eax')),), ins.address))
                dead = True
                continue
            if m.startswith('j'):
                op = ops[0]
                last_branch = st['depth']
                if op.type == x86.X86_OP_IMM:
                    targets.setdefault(op.imm, []).append(snap(st))
                if m == 'jmp':
                    if op.type != x86.X86_OP_IMM:
                        # tail jump through a table/IAT
                        pass
                    dead = True
                continue
            if m.startswith('f'):
                # x87: count memory reads, stores into stack slots kill them
                for op in ops:
                    if op.type == x86.X86_OP_MEM:
                        if m.startswith('fst') or m.startswith('fist') or m in ('fnstsw', 'fnstcw', 'fstcw'):
                            a = self.addr(ins, op, st)
                            if a[0] == 'stk':
                                st['slots'][a[1]] = None
                            else:
                                self.events.append(('st', a[1], ('fp',), ins.address))
                        else:
                            self.value(ins, op, st)
                if m in ('fnstsw',) and ops and ops[0].type == x86.X86_OP_REG:
                    st['regs']['eax'] = None
                continue
            # generic: evaluate sources (reads), destination becomes unknown
            for i, op in enumerate(ops):
                if op.type == x86.X86_OP_MEM:
                    self.value(ins, op, st)
            if ops and ops[0].type == x86.X86_OP_REG and m not in ('cdq',):
                if m in ('inc', 'dec', 'add', 'sub', 'shl', 'sar', 'shr', 'and', 'or', 'xor', 'imul', 'neg', 'not', 'sbb', 'adc'):
                    self.store(ins, ops[0], st, None)
                else:
                    self.store(ins, ops[0], st, None)
            elif ops and ops[0].type == x86.X86_OP_MEM:
                a = self.addr(ins, ops[0], st)
                if a[0] == 'stk':
                    st['slots'].pop(a[1], None)
                else:
                    self.events.append(('st', a[1], (m,), ins.address))
            if m == 'cdq':
                st['regs']['edx'] = None
            if m in ('rep movsd', 'rep stosd', 'movsd', 'stosd'):
                for r in ('ecx', 'esi', 'edi'):
                    st['regs'][r] = None
            if m in ('mul', 'div', 'idiv'):
                st['regs']['eax'] = st['regs']['edx'] = None
            if m == 'sahf' or m.startswith('set') or m.startswith('cmov'):
                pass
        return self


# -- symbol resolution ------------------------------------------------------------------------
class Names:
    """Address <-> name tables of the original image: report bindings of every TU, the symbols sh3match
    inferred for MATCH functions, and the IAT."""

    def __init__(self, image_key='sh3exe'):
        import bindcheck
        self.img = bindcheck.image(image_key)
        self.db = bindcheck.import_db(image_key)
        self.bind = bindcheck.report_bindings(None, image_key)
        self.by_addr = {}
        self.by_name = {}
        self.by_addr_fn = set()
        self.extra_by_addr = {}
        self.imp_by_addr = {}
        for tu, m in self.bind.items():
            for s, a in m.items():
                self.by_addr_fn.add(a)
                self.by_addr.setdefault(a, s)
                self.by_name.setdefault(s, a)
        # data symbols: the relocation targets sh3match inferred for MATCH functions (exact there)
        for p in glob.glob(os.path.join(sh3match.PROGRESS, image_key, '**', '*.json'), recursive=True):
            try:
                rep = json.load(open(p))
            except (ValueError, OSError):
                continue
            for r in rep.get('functions', []) if isinstance(rep, dict) else []:
                if r.get('status') == 'MATCH':
                    for n, a in (r.get('inferred') or {}).items():
                        self.by_name.setdefault(n, int(a, 16))
                        self.by_addr.setdefault(int(a, 16), n)
        iat = getattr(self.db, 'iat', {}) or {}
        for n, a in iat.items():
            self.by_addr.setdefault(a, '__imp_' + n)
        self.starts = None
        self.gstarts = None
        self.image_key = image_key

    def name_of(self, a):
        n = self.imp_by_addr.get(a) or self.by_addr.get(a) or self.extra_by_addr.get(a)
        return 'G:%x' % a + ('=%s' % n if n else '')

    def address_of(self, name, extra):
        if name in extra:
            return extra[name]
        if name in self.by_name:
            return self.by_name[name]
        return self.db.address_of(name)

    def orig_bytes(self, addr, size_hint):
        """The original function's bytes at addr: up to the next annotated start (capped, or cut at a Ghidra
        start when an unannotated gap follows), int3 padding stripped."""
        if self.starts is None:
            # annotated starts only (the reports): Ghidra's set has starts inside functions (PeekOrder's
            # 0x516ef2 after the early return)
            self.starts = sorted(set(self.by_addr_fn))
        import bisect
        i = bisect.bisect_right(self.starts, addr)
        end = self.starts[i] if i < len(self.starts) else addr + size_hint + 0x400
        end = min(end, addr + 2 * size_hint + 0x1000)
        # past an unannotated gap: the first Ghidra start beyond 3/4 of our size
        if self.gstarts is None:
            self.gstarts = sorted(sh3match.known_function_starts(self.image_key, self.img))
        j = bisect.bisect_right(self.gstarts, addr + (3 * size_hint) // 4)
        if j < len(self.gstarts) and end - addr > (3 * size_hint) // 2 + 0x40:
            end = min(end, self.gstarts[j])
        return sh3match.read_upto(self.img, addr, end - addr).rstrip(b'\xcc')


def obj_extra_names(obj, report, names):
    """{symbol: address} learned from this object's MATCH functions (relocation targets)."""
    out = {}
    funcs = dict(sh3match.compiled_functions(obj))
    for r in report.get('functions', []):
        if r.get('status') != 'MATCH' or r.get('symbol') not in funcs:
            continue
        try:
            for n, a in sh3match.reloc_targets(obj, funcs[r['symbol']], int(r['address'], 16), names.img):
                out.setdefault(n, a)
        except Exception:
            pass
    return out


def walk_ours(obj, sec, names, extra):
    """Walk our compiled function (COMDAT `sec` of `obj`), naming relocated fields through `names`/`extra`."""
    relocs = {r.offset: r for r in sec.relocs}

    def field_sym(ins, off):
        # 'G:addr=symbol' (or 'G:symbol' when unresolved) for a relocated field at insn offset `off`
        if not off:
            return None
        r = relocs.get(ins.address + off)
        if r is None:
            return None
        sym = obj.symbol_by_index[r.symidx]
        n = sym.name
        a = names.address_of(n, extra)
        if a is not None and n.startswith('__imp_'):
            names.imp_by_addr[a] = n     # the original's call through this IAT slot gets the decorated name
        field = struct.unpack_from('<i', sec.data, r.offset)[0]
        if r.type == 0x14:          # rel32: value capstone shows = insn end + field
            return ('G:%x' % ((a) & 0xFFFFFFFF) + '=' + n) if a is not None else 'G:' + n
        if a is not None:
            return 'G:%x=%s' % ((a + field) & 0xFFFFFFFF, n) if field else 'G:%x=%s' % (a, n)
        return 'G:%s' % n + ('+%#x' % field if field else '')

    class W(Walker):
        def glob_of(self, ins, field_off, value):
            g = field_sym(ins, field_off) if field_off else None
            if g is not None:
                return g
            return None

    def self_ref(ins, off):
        r = relocs.get(ins.address + off)
        if r is None:
            return None
        sym = obj.symbol_by_index[r.symidx]
        if sym.secnum == sec.index:
            return sym.value + struct.unpack_from('<i', sec.data, r.offset)[0]
        return None

    w = W(bytes(sec.data), 0, field_sym, names.name_of, self_ref=self_ref)
    # x87 constants by value: our resolved address is the original's (a named static const, not __real)
    w.peek = lambda a, n: names.img.read(a, n) if names.img.section_of(a)[0] == '.rdata' else 1 / 0
    return w.walk()


def walk_orig(data, addr, names):
    w = Walker(data, addr, lambda ins, off: None, names.name_of,
               lambda a: names.img.section_of(a) is not None)
    w.peek = lambda a, n: names.img.read(a, n) if names.img.section_of(a)[0] == '.rdata' else 1 / 0
    return w.walk()


def gkey(s):
    """'G:4b5320=?name' -> 'G:4b5320'; an unresolved 'G:name' stays; a float constant by value."""
    s = re.sub(r'G:(?:[0-9a-f]+=)?__real@([0-9a-f]+)', r'C:\1', s)
    return re.sub(r'G:([0-9a-f]+)=[^\s,)\]>:\[-]*', r'G:\1', s)


def norm_desc(d):
    return gkey(d)


def compare(ours, orig):
    """Compare two walked functions: {'args', 'reads', 'events', 'score', 'unaligned'} (see the module docstring)."""
    out = {'args': None, 'reads': [], 'events': [], 'score': 0}
    oa, ra = set(ours.args), set(orig.args)
    if oa != ra:
        out['args'] = (sorted(oa - ra), sorted(ra - oa))
        out['score'] += 10 * len(oa ^ ra)
    def rkey(k):
        # index expressions (registers, scaled or pre-scaled) are not compared: G:x[...] -> G:x[]
        k = gkey(k)
        while True:
            k2 = re.sub(r'\[[^\[\]]+\]', '[]', k)
            if k2 == k:
                return k
            k = k2
    orr = collections.Counter()
    rr = collections.Counter()
    for k, v in ours.reads.items():
        orr[rkey(k)] += v
    for k, v in orig.reads.items():
        rr[rkey(k)] += v
    keys = set(orr) | set(rr)
    # an unresolved our-side global ('G:name') cannot be compared
    for k in sorted(keys):
        if re.search(r'G:[^0-9a-f]', k) or re.search(r'G:[0-9a-f]*[g-z?_@]', k):
            continue
        if orr[k] != rr[k]:
            out['reads'].append((k, orr[k], rr[k]))
    # a member/global read on one side only weighs 3, a count difference (CSE, reloads) 1
    out['score'] += sum(3 if (a == 0) != (b == 0) else 1 for k, a, b in out['reads'])

    def coarse(e):
        return (e[0], gkey(e[1]))
    A = [coarse(e) for e in ours.events]
    B = [coarse(e) for e in orig.events]
    sm = difflib.SequenceMatcher(None, A, B, autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'equal':
            continue
        for d in range(i2 - i1):
            e, f = ours.events[i1 + d], orig.events[j1 + d]
            da = tuple(norm_desc(x) for x in e[2])
            db = tuple(norm_desc(x) for x in f[2])
            if e[0] == 'call' and len(da) != len(db):
                n = min(len(da), len(db))
                da, db = da[:n], db[:n]
            if da != db:
                strong = all('?' not in x and '~' not in x and 'saved' not in x for x in da + db) and \
                    not any(re.search(r'G:[^0-9a-f]', x) for x in da + db)
                # `this` of a call: ecx for a non-thiscall callee is noise
                if e[0] == 'call' and da[1:] == db[1:] and callee_pops(e[1].split('=')[-1]) is not True:
                    continue
                out['events'].append((strong, e, f))
                if strong:
                    out['score'] += 3
    out['unaligned'] = sum(max(i2 - i1, j2 - j1) for tag, i1, i2, j1, j2 in sm.get_opcodes() if tag != 'equal')
    return out


def show(name, addr, res, verbose, w=sys.stdout.write):
    """Print one comparison (strong `!` events only unless verbose)."""
    w('== %s %#x  score %d  (unaligned events %d)\n' % (name, addr, res['score'], res['unaligned']))
    if res['args']:
        w('  ARGS ours-only %s  orig-only %s\n' % res['args'])
    for k, a, b in res['reads'] if verbose else res['reads'][:20]:
        w('  read %-48s ours %d orig %d\n' % (k, a, b))
    if not verbose and len(res['reads']) > 20:
        w('  ... %d more read differences\n' % (len(res['reads']) - 20))
    for strong, e, f in res['events']:
        if strong or verbose:
            w('  %s %-4s ours @%#x %s %s\n' % ('!' if strong else ' ', e[0], e[3], gkey(e[1]), ', '.join(e[2])))
            w('         orig @%#x %s %s\n' % (f[3], gkey(f[1]), ', '.join(f[2])))


def load_obj(cpp, obj_dir=None):
    """The TU's object: from obj_dir (SH3MATCH_OBJ_DIR layout) if present, else compiled as sh3match does."""
    from coff import CoffObject
    if obj_dir:
        rel = os.path.relpath(cpp, os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
        p = os.path.join(obj_dir, 'sh3exe', os.path.splitext(rel)[0] + '.obj')
        if os.path.exists(p):
            return CoffObject.load(p)
    proj_dir, cfg = sh3match.find_build_json(cpp)
    os.makedirs(sh3match.TMP_ROOT, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='opread.', dir=sh3match.TMP_ROOT)
    out = os.path.join(tmp, 'out.obj')
    sh3match.compile_tu(cpp, proj_dir, cfg, out)
    o = CoffObject.load(out)
    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    return o


def report_of(cpp):
    rel = os.path.relpath(cpp, os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    p = os.path.join(sh3match.PROGRESS, 'sh3exe', os.path.splitext(rel)[0] + '.json')
    return json.load(open(p))


def run_tu(cpp, addrs, names, verbose=False, obj_dir=None, min_score=0, w=sys.stdout.write):
    """Compare the functions at `addrs` of one TU; print those scoring >= min_score; return [(symbol, addr, result)]."""
    rep = report_of(cpp)
    obj = load_obj(cpp, obj_dir)
    funcs = dict(sh3match.compiled_functions(obj))
    extra = obj_extra_names(obj, rep, names)
    names.extra_by_addr = {}
    for n, a in extra.items():
        names.extra_by_addr.setdefault(a, n)
    rows = {int(r['address'], 16): r for r in rep['functions']}
    results = []
    for a in addrs:
        r = rows.get(a)
        if not r or r.get('symbol') not in funcs:
            w('-- %#x: no compiled function in %s\n' % (a, os.path.basename(cpp)))
            continue
        sec = funcs[r['symbol']]
        orig = names.orig_bytes(a, len(sec.data))
        res = compare(walk_ours(obj, sec, names, extra), walk_orig(orig, a, names))
        results.append((r['symbol'], a, res))
        if res['score'] >= min_score:
            show(r['symbol'], a, res, verbose, w)
    return results


def main(argv):
    verbose = '-v' in argv
    global TRACE
    TRACE = '--trace' in argv
    argv = [a for a in argv if a != '--trace']
    argv = [a for a in argv if a != '-v']
    obj_dir = None
    if '--obj-dir' in argv:
        k = argv.index('--obj-dir')
        obj_dir = argv[k + 1]
        del argv[k:k + 2]
    names = Names()
    if argv and argv[0] == '--all':
        dirs = None
        min_score = 0
        status = 'DIFF'
        if '--dirs' in argv:
            dirs = [d.lower() for d in argv[argv.index('--dirs') + 1].split(',')]
        if '--min' in argv:
            min_score = int(argv[argv.index('--min') + 1])
        if '--status' in argv:
            status = argv[argv.index('--status') + 1]
        total = []
        for p in sorted(glob.glob(os.path.join(sh3match.PROGRESS, 'sh3exe', '**', '*.json'), recursive=True)):
            rep = json.load(open(p))
            if 'tu' not in rep:
                continue
            tu = rep['tu']
            cpp = tu if os.path.isabs(tu) else os.path.join(sh3match.SRC_ROOT, 'silenthunter_root', tu)
            if dirs and not any(('\\%s\\' % d) in ('\\' + tu.lower().replace('/', '\\')) for d in dirs):
                continue
            addrs = [int(r['address'], 16) for r in rep['functions'] if r.get('status') == status]
            if not addrs:
                continue
            sys.stdout.write('#### %s\n' % cpp)
            sys.stdout.flush()
            try:
                total += [(os.path.basename(cpp),) + x for x in run_tu(cpp, addrs, names, verbose, obj_dir, min_score)]
            except Exception as e:  # a TU that fails to compile
                sys.stdout.write('-- %s: %s\n' % (cpp, e))
        sys.stdout.write('\n#### ranking (score)\n')
        for tu, sym, a, res in sorted(total, key=lambda t: -t[3]['score']):
            sys.stdout.write('%4d  %#x  %-24s %s%s\n' % (res['score'], a, tu, sym[:70], '  ARGS' if res['args'] else ''))
        return 0
    if len(argv) < 2:
        print(__doc__)
        return 2
    cpp, addr = argv[0], int(argv[1], 16)
    run_tu(cpp, [addr], names, verbose, obj_dir)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
