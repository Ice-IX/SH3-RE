"""kernel_addrmode.py OUR\\Kernel.dll [--only NAME_OR_VA ...] [--all] [--verbose] [--json OUT]:
static check of how every Kernel function addresses each global data item, original against our build
(docs/dll-rebuild/KERNEL_ASSESSMENT.md section 10; written after the InitRenderStates crash, where an
array at Tex+4 was read as a pointer and indexed through it, which neither the audit nor the emulation saw).

For each reported function (kernel_audit.reports(), MATCH and DIFF) both copies are disassembled linearly
and every relocated operand that addresses image data is classified by HOW the function uses it:
  direct:Wn       [G] read/written in place, width n
  index*S:Wn      [G + reg*S] an element of an array at G (scale S)
  base:Wn         [reg + G] (G as displacement off a computed byte offset)
  addr            G's address as a value (mov/push/lea of the address; or lea [G + reg*S]: addr*S)
  addr->Wn        the address in a register, then [reg + d] read/written (in place through a register)
  ptr->Wn         a dword loaded from [G] into a register, then [reg + d] / [x + reg*S] accessed: G holds
                  a pointer that is dereferenced (one indirection more than in-place access)
The keys of G are kernel_audit's side-independent data keys (.data/.bss by name, the original's address
translated through the relocated operands of byte-identical functions and the reports' data bindings;
.rdata by content).  Per function the SET of (key, mode) of both sides is compared; a mode on one side
only is a flag.  Register tracking is a linear sweep (a register is forgotten when written, at calls for
eax/ecx/edx, and at every jump target); flags are a triage list to read by hand, like kernel_audit.
Exit 0 always (a report); --json writes every flagged function with both sides' modes.
"""
import argparse
import bisect
import collections
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kernel_audit as ka  # noqa: E402
import kernel_symdiff as k  # noqa: E402
from capstone import x86  # noqa: E402

AC_READ, AC_WRITE = 1, 2


def jump_targets(side, va, size):
    out = set()
    for ins in side.md.disasm(side.img.read(va, size), va):
        if (ins.mnemonic.startswith('j') or ins.mnemonic.startswith('loop')) and ins.operands \
                and ins.operands[0].type == x86.X86_OP_IMM:
            out.add(ins.operands[0].imm)
    return out


def modes(side, va, size):
    """Counter of (data key, mode) for the function at va (see the module docstring)."""
    for p in range(va, va + size - 3):          # switch tables after the body (as kernel_audit)
        if p in side.img.relocs:
            t = struct.unpack('<I', side.img.read(p, 4))[0]
            if va <= t < va + size and p + 4 in side.img.relocs:
                size = p - va
                break
    targets = jump_targets(side, va, size)
    reg = {}            # register -> ('addr' | 'ptr', key)
    out = collections.Counter()

    def is_data(v):
        return side.section(v) in ('.data', '.rdata', '.bss') and not (va <= v < va + size) \
            and v not in side.imports

    def key(v, n=0):
        return side.data_key(v, n)

    def akey(v):        # an address used as a base: the symbol (where a loop starts inside it is codegen)
        kk = side.data_key(v, 0)
        return kk.split('+0x')[0] if '+0x' in kk and not kk.startswith(('rdata:', 'str:')) else kk

    for ins in side.md.disasm(side.img.read(va, size), va):
        if ins.address in targets:
            reg.clear()
        relf = any(ins.address + i in side.img.relocs for i in range(ins.size))
        mn = ins.mnemonic
        ops = list(ins.operands)
        written = set()
        try:
            _, wr = ins.regs_access()
            written = set(wr)
        except Exception:
            pass
        uses = []                               # (mode, key) of this instruction
        new_reg = None
        for op in ops:
            if op.type == x86.X86_OP_MEM:
                d = op.mem.disp & 0xffffffff
                w = 'W%d' % op.size
                acc = getattr(op, 'access', 0)
                # read / write is not part of the mode: capstone marks x87 stores (fstp m32) as reads, and
                # a float stored by fstp in one build and by an integer mov in the other is the same use
                rw = ''
                del acc
                if mn == 'lea':
                    if relf and is_data(d):
                        uses.append(('addr*%d' % op.mem.scale if op.mem.index else 'addr', akey(d)))
                        if not op.mem.index and not op.mem.base:
                            new_reg = ('addr', akey(d))
                    continue
                if relf and is_data(d):
                    if op.mem.base == 0 and op.mem.index == 0:
                        uses.append(('direct:%s%s' % (w, rw), key(d, op.size)))
                        if op.size == 4 and mn == 'mov' and ops[0].type == x86.X86_OP_REG:
                            new_reg = ('ptr', key(d, 4))
                    elif op.mem.base == 0:
                        uses.append(('index*%d:%s%s' % (op.mem.scale, w, rw), key(d, op.size)))
                        if op.size == 4 and mn == 'mov' and ops[0].type == x86.X86_OP_REG:
                            new_reg = ('ptr', key(d, 4))    # an element (a pointer) of an array at G
                    else:
                        uses.append(('base:%s%s' % (w, rw), key(d, op.size)))
                    continue
                for r_ in (op.mem.base, op.mem.index):
                    if r_ and r_ in reg:
                        kind, kk = reg[r_]
                        uses.append(('%s->%s%s' % (kind, w, rw), kk))
                        if kind == 'addr' and op.size == 4 and mn == 'mov' and ops[0].type == x86.X86_OP_REG \
                                and op is ops[1]:
                            new_reg = ('ptr', kk)       # a dword of G loaded through its address
            elif op.type == x86.X86_OP_IMM and relf and is_data(op.imm & 0xffffffff) \
                    and ins.address + ins.size - 4 >= ins.address:
                v = op.imm & 0xffffffff
                uses.append(('addr', akey(v)))
                if mn == 'mov' and ops[0].type == x86.X86_OP_REG:
                    new_reg = ('addr', akey(v))
        for u in uses:
            out[u] += 1
        for r_ in written:
            reg.pop(r_, None)
        if mn == 'call':
            for r_ in (x86.X86_REG_EAX, x86.X86_REG_ECX, x86.X86_REG_EDX):
                reg.pop(r_, None)
        if new_reg and ops and ops[0].type == x86.X86_OP_REG:
            reg[ops[0].reg] = new_reg
        if mn in ('ret', 'jmp'):
            reg.clear()
    return out


def functions():
    """kernel_audit.reports() plus cServer (compiled without /GL; its report is a plain sh3match one)."""
    out = list(ka.reports())
    p = os.path.join(k.REPORTS, 'cServer', 'cServer.json')
    if os.path.exists(p):
        for f in json.load(open(p)).get('functions', []):
            if f.get('address') and f.get('symbol') and f.get('size'):
                out.append(('cServer', int(f['address'], 16), int(f['size']), f['symbol'],
                            list(f.get('aliases') or [])))
    return out


def compare_modes(ma, mb):
    """([(key, original-only modes, our-only modes)], paired count).  A data item the original's names
    cannot translate ('orig.<sec>@va') is paired with one of our items that the original does not use,
    when both have the same SET of modes (in address order); everything else is compared by key."""
    def by_key(m):
        d = collections.defaultdict(set)
        for mode, kk in m:
            d[kk].add(mode)
        return d
    da, db = by_key(ma), by_key(mb)
    # (and a vftable keyed by an unnamed original slot function: check_dll compares vftables slot by slot)
    loose_a = sorted(kk for kk in da if kk.startswith('orig.') or (kk.startswith('ptrs:') and kk not in db))
    loose_b = [kk for kk in sorted(db) if kk not in da]
    npaired = 0
    for kk in loose_a:
        mate = next((x for x in loose_b if db[x] == da[kk]), None)
        if mate is not None:
            loose_b.remove(mate)
            da.pop(kk)
            db.pop(mate)
            npaired += 1
    diff = []
    for kk in sorted(set(da) | set(db)):
        xa, xb = da.get(kk, set()), db.get(kk, set())
        if xa != xb:
            diff.append((kk, sorted(xa - xb), sorted(xb - xa)))
    return diff, npaired


def setup(new):
    """(original Side, our Side, our names, original Img, our Img) as kernel_audit.main builds them."""
    A, B = k.Img(k.ORIG), k.Img(new)
    ours = k.map_names(os.path.splitext(new)[0] + '.map')
    known = k.known_names()
    sa = ka.Side(A, [(n, va) for n, (va, size, kind) in known.items()], k.GAME_TEXT[1])
    sb = ka.Side(B, [(n, va) for n, va in ours.items()], None)
    xl = {}
    for n, (va, size, kind) in known.items():
        if kind == 'data' and n in ours:
            xl.setdefault(va, ours[n])
    for tu, va, size, sym, aliases in functions():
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
    for tu, va, size, sym, aliases in functions():
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is not None:
            sa.code_xlate.setdefault(va, mine)
    return sa, sb, ours, A, B


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('new')
    ap.add_argument('--only', nargs='*')
    ap.add_argument('--all', action='store_true', help='also list clean functions')
    ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    sa, sb, ours, A, B = setup(a.new)
    our_addrs = sorted(set(ours.values()))
    fns = functions()
    starts = sorted({va_ for _, va_, _, _, _ in fns} | {k.GAME_TEXT[1]})
    status = {}
    for path in sorted(__import__('glob').glob(os.path.join(k.REPORTS, '*.ltcg.json'))) + \
            [os.path.join(k.REPORTS, 'cServer', 'cServer.json')]:
        for f in json.load(open(path)).get('functions', []) if os.path.exists(path) else []:
            if f.get('address'):
                status.setdefault(int(f['address'], 16), f.get('status'))
    seen, flagged, n_all, n_match_flag, n_paired_all = set(), [], 0, 0, 0
    for tu, va, size, sym, aliases in fns:
        if va in seen:
            continue
        seen.add(va)
        if a.only and not any(o in (sym, '%08x' % va) or o in sym for o in a.only):
            continue
        mine = next((ours[n] for n in [sym] + aliases if n in ours), None)
        if mine is None:
            continue
        n_all += 1
        j = bisect.bisect_right(our_addrs, mine)
        osize = min(our_addrs[j] - mine, size + 0x400) if j < len(our_addrs) else size
        i_ = bisect.bisect_right(starts, va)
        osz = k.orig_extent(A, va, starts[i_] if i_ < len(starts) else va + size + 0x100)
        if tu == 'cServer':     # outside GAME_TEXT; a MATCH report's size is the original's
            osz = min(osz, size if status.get(va) == 'MATCH' else size + 0x40)
        ma, mb = modes(sa, va, osz), modes(sb, mine, osize)
        diff, npaired = compare_modes(ma, mb)
        n_paired_all += npaired
        st = status.get(va)
        if diff:
            if st == 'MATCH':
                n_match_flag += 1
            flagged.append({'va': '%08x' % va, 'ours': '%08x' % mine, 'tu': tu, 'sym': sym, 'status': st,
                            'diff': diff})
            print('%08x %-10s %-5s %s' % (va, tu, st, sym[:70]))
            for kk, oa, ob in diff:
                print('      %-46s orig-only %s  ours-only %s' % (str(kk)[:46], ','.join(oa) or '-',
                                                                  ','.join(ob) or '-'))
        elif a.all:
            print('%08x %-10s %-5s %s  clean' % (va, tu, st, sym[:70]))
    print('kernel_addrmode: %d functions, %d flagged (%d of them MATCH); %d unnamed original data items paired '
          'with ours by equal mode sets' % (n_all, len(flagged), n_match_flag, n_paired_all))
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(flagged, f, indent=1, default=str)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
