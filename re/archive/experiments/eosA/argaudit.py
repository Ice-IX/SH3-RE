r"""argaudit.py BUILD [image...] [-v]: the call-argument audit of every FUNC-EQ function (2026-11-26, after the
in-game crash of cmdr_AIShip::vf38, which pushed an argument the original does not push at a vtable call; the
earlier audit, callargs.py, missed it).

For each FUNC-EQ record (re/tools/data/func_eq/<image>.json: original address + our symbol, our address from
the map), both sides are walked over their control flow (every path, each instruction with each distinct
pending-argument count it can be reached with).  At every call the bytes pushed since the previous call or stack
adjustment are recorded:
  * `push x` adds 4 - except a push of ebx / esi / edi / ebp before the function writes that register (a
    callee-saved register save, not an argument); `pop r` removes the last push;
  * `sub esp, n` adds n when a store to [esp] follows before the next call (doubles / structs passed by value),
    otherwise it is the frame (locals) and resets the count; `add esp, n` resets it (cdecl cleanup).
Calls are keyed by target: an import by name, a vtable call by its slot displacement, a direct call by the
callee's name (ours: map; original: annotations), other indirect calls by their operand shape.  For each key the
SET of argument byte counts on each side is compared; a difference is a FLAG (to triage: read both sites).
Direct calls (fn) are not compared: LTCG gives each internal callee its own convention (register or stack
arguments) and both sides of such a call are compiled together, so only interface calls (imports, vtable slots,
other indirect calls) can disagree with their callee.  Keys present on one side only (inlining, LTCG) are listed
with -v.  MATCH functions are not walked: they are
byte-identical, so their pushes are too (callcheck verified their targets)."""
import glob
import json
import os
import re
import sys

import capstone
import pefile

sys.path.insert(0, r'E:\SH3\re\tools')
import dll_recipes  # noqa: E402
import progress  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MD.detail = True
MAPLINE = re.compile(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f', re.I)
SAVED = ('ebx', 'esi', 'edi', 'ebp')
SUBREG = {'ebx': ('ebx', 'bx', 'bl', 'bh'), 'esi': ('esi', 'si'), 'edi': ('edi', 'di'), 'ebp': ('ebp', 'bp')}


EXPORTS = {}            # dll path -> {export name: callee pop}
POPS = {}               # (dll lower, name) -> pop, per side: reset between sides (see main)


def _exports(path):
    """{export name: bytes the function pops} of a DLL (first ret on a walk; jmp-to-import thunks: None)"""
    out = {}
    try:
        pe = pefile.PE(path)
    except Exception:
        return out
    base = pe.OPTIONAL_HEADER.ImageBase
    img = Img(path, {}, ())
    for e in getattr(getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None), 'symbols', []) or []:
        if e.name and img.code(base + e.address):
            p = img.first_pop(base + e.address)
            if isinstance(p, int):
                out[e.name.decode()] = p
    return out


class Img:
    def first_pop(self, va):
        """the ret imm of the first ret reached (breadth-first over branches, jmps followed)"""
        seen, todo, n = set(), [va], 0
        while todo and n < 4000:
            a = todo.pop(0)
            while a not in seen and self.code(a) and n < 4000:
                seen.add(a)
                i = self.ins(a)
                if i is None:
                    break
                n += 1
                if i.mnemonic == 'ret':
                    return int(i.op_str, 0) if i.op_str else 0
                if i.mnemonic == 'jmp':
                    if i.op_str.startswith('0x'):
                        a = int(i.op_str, 16)
                        continue
                    return None
                if i.mnemonic.startswith('j') and i.op_str.startswith('0x'):
                    todo.append(int(i.op_str, 16))
                a += i.size
        return None

    def __init__(self, path, names, popdirs=()):
        self.popdirs = popdirs
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.img = self.pe.get_memory_mapped_image()
        self.imp = {}
        for d in getattr(self.pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for i in d.imports:
                self.imp[i.address] = '%s!%s' % (d.dll.decode().lower(), (i.name or b'#%d' % i.ordinal).decode())
        self.names = names          # va -> name
        self.text = [(self.base + s.VirtualAddress, self.base + s.VirtualAddress + s.Misc_VirtualSize)
                     for s in self.pe.sections if s.Characteristics & 0x20000000]
        self.cache = {}

    def code(self, va):
        return any(a <= va < b for a, b in self.text)

    def ins(self, va):
        if va not in self.cache:
            off = va - self.base
            self.cache[va] = next(MD.disasm(self.img[off:off + 16], va), None)
        return self.cache[va]

    def target_key(self, ins, fstart=None):
        op = ins.operands[0]
        if op.type == capstone.x86.X86_OP_IMM:
            t = op.imm
            j = self.ins(t) if self.code(t) else None
            if j is not None and j.mnemonic == 'jmp' and j.operands and j.operands[0].type == capstone.x86.X86_OP_MEM \
                    and j.operands[0].mem.base == 0 and j.operands[0].mem.index == 0:
                return 'imp ' + self.imp.get(j.operands[0].mem.disp & 0xffffffff, '?')
            return 'fn ' + self.names.get(t, '?%x' % t)
        if op.type == capstone.x86.X86_OP_MEM:
            m = op.mem
            if m.base == 0 and m.index == 0:
                return 'imp ' + self.imp.get(m.disp & 0xffffffff, 'mem %x' % (m.disp & 0xffffffff))
            if m.index == 0:
                return 'vslot %d' % (m.disp // 4)
            return 'ind [idx]'
        if fstart is not None:
            # `call reg`: the import last loaded into that register (`mov reg, [iat]`) in address order
            reg, va, got = ins.op_str, fstart, None
            while va < ins.address:
                j = self.ins(va)
                if j is None:
                    break
                if j.mnemonic == 'mov' and j.op_str.startswith(reg + ', dword ptr [0x'):
                    a = int(j.op_str.split('[')[1].rstrip(']'), 16)
                    got = self.imp.get(a)
                va += j.size
            if got:
                return 'imp ' + got
        return 'reg call'

    def walk(self, start, end):
        """{(key): set of argument byte counts}, plus the number of instructions visited"""
        sites = {}
        seen = set()
        cleanups = set()            # `add esp, n` addresses that are a cdecl call's own cleanup
        todo = [(start, (), frozenset(), False)]     # (va, pending pushes tuple, written saved regs, after-sub)
        steps = 0
        while todo and steps < 200000:
            va, pend, wr, sub_open = todo.pop()
            while True:
                if not (start <= va < end) or not self.code(va):
                    break
                key = (va, pend, wr, sub_open)
                if key in seen:
                    break
                seen.add(key)
                steps += 1
                i = self.ins(va)
                if i is None:
                    break
                m, ops = i.mnemonic, i.op_str
                nxt = va + i.size
                # registers this instruction writes (for the save rule)
                try:
                    _, regs_w = i.regs_access()
                    wnames = {i.reg_name(r) for r in regs_w}
                except capstone.CsError:
                    wnames = set()
                if m == 'push':
                    if ops in SAVED and ops not in wr:
                        pass                        # a callee-saved register save
                    else:
                        pend = pend + (4,)
                elif m == 'pop':
                    pend = pend[:-1]
                elif m == 'sub' and ops.startswith('esp, '):
                    n = int(ops.split(', ')[1], 0)
                    # a by-value argument block if a store to [esp...] follows before the next call
                    if self._stores_esp_before_call(nxt, end, n):
                        pend = pend + (n,)
                    else:
                        pend = ()
                elif m == 'add' and ops.startswith('esp, '):
                    if va not in cleanups:
                        pend = ()
                elif m == 'call':
                    k = self.target_key(i, start)
                    # the call's own argument bytes: an import's callee pop (its DLL's export), else the caller's
                    # cdecl cleanup right after; the rest of the pending pushes belong to an enclosing call
                    n = self.import_pop(k[4:]) if k.startswith('imp ') else None
                    if not n:
                        c = self._cleanup_after(nxt)
                        if c is not None:
                            n = c[1]
                            cleanups.add(c[0])
                    if n and n <= sum(pend):
                        sites.setdefault(k, set()).add(n)
                        rest, got = list(pend), 0
                        while rest and got < n:
                            got += rest.pop()
                        pend = tuple(rest)
                    else:
                        sites.setdefault(k, set()).add(sum(pend))
                        pend = ()
                elif m == 'ret':
                    break
                elif m == 'jmp':
                    o = i.operands[0]
                    if o.type == capstone.x86.X86_OP_IMM:
                        if start <= o.imm < end:
                            va = o.imm
                            continue
                        k = self.target_key(i)                  # a tail call
                        sites.setdefault('tail ' + k, set()).add(sum(pend))
                    break                                       # a jump table / indirect: stop this path
                elif m.startswith('j') or m.startswith('loop'):
                    o = i.operands[0]
                    if o.type == capstone.x86.X86_OP_IMM:
                        todo.append((o.imm, pend, wr | frozenset(r for r in SAVED if wnames & set(SUBREG[r])),
                                     sub_open))
                elif m == 'int3':
                    break
                wr = wr | frozenset(r for r in SAVED if wnames & set(SUBREG[r]))
                va = nxt
        return sites, steps

    def _cleanup_after(self, va):
        """(address, n) of an `add esp, n` within 4 instructions after a call (no push / call / branch between)"""
        for _ in range(4):
            i = self.ins(va)
            if i is None or i.mnemonic in ('push', 'call', 'ret') or i.mnemonic.startswith('j'):
                return None
            if i.mnemonic == 'add' and i.op_str.startswith('esp, '):
                return va, int(i.op_str.split(', ')[1], 0)
            va += i.size
        return None

    def import_pop(self, name):
        """the callee pop of an import (dll!symbol) from that DLL's export in self.popdirs, else None"""
        dll, _, sym = name.partition('!')
        key = (tuple(self.popdirs), dll, sym)
        if key in POPS:
            return POPS[key]
        r = None
        for d in self.popdirs:
            for f in [os.path.join(d, dll)] + glob.glob(os.path.join(d, '*', dll)):
                if os.path.exists(f):
                    e = EXPORTS.get(f)
                    if e is None:
                        e = EXPORTS[f] = _exports(f)
                    if sym in e:
                        r = e[sym]
                    break
            if r is not None:
                break
        POPS[key] = r
        return r

    def _stores_esp_before_call(self, va, end, n=None):
        """an argument block: within 16 instructions a store into [esp + k] (k < n) AND a call, with no ret /
        jmp / branch between (a frame's `sub esp` is followed by ordinary code first)"""
        stored = False
        for _ in range(16):
            i = self.ins(va)
            if i is None or i.mnemonic in ('ret', 'jmp') or (i.mnemonic.startswith('j') and i.mnemonic != 'jmp'):
                return False
            if i.mnemonic == 'call':
                return stored
            dst = i.op_str.split(',')[0]
            if i.mnemonic.startswith(('fst', 'mov', 'fist')) and dst.startswith(('dword ptr [esp', 'qword ptr [esp')):
                m = re.search(r'\[esp(?: \+ (0x[0-9a-f]+|\d+))?\]', dst)
                k = int(m.group(1), 0) if m and m.group(1) else 0
                if n is None or k < n:
                    stored = True
            va += i.size
        return False


def extents(names_sorted, va, cap=0x4000):
    """end of the function at va: the next named function start (sorted list), capped"""
    import bisect
    k = bisect.bisect_right(names_sorted, va)
    return min(names_sorted[k] if k < len(names_sorted) else va + cap, va + cap)


def main(argv):
    verbose = '-v' in argv
    argv = [a for a in argv if a != '-v']
    build, want = argv[0], argv[1:]
    total = 0
    for key, rec in sorted(dll_recipes.RECIPES.items()):
        if want and key not in want:
            continue
        new = os.path.join(build, key, os.path.basename(rec['original']))
        mp = os.path.splitext(new)[0] + '.map'
        if not os.path.exists(mp):
            print(key, 'not built')
            continue
        ours = {}
        for line in open(mp, encoding='latin1'):
            m = MAPLINE.match(line)
            if m:
                ours.setdefault(m.group(1), int(m.group(2), 16))
        onames = {}
        for p, rep in progress.select_reports(rec['image']):
            for f in rep['functions']:
                try:
                    a = int(f.get('address') or '', 16)
                except ValueError:
                    continue
                if f.get('symbol'):
                    onames.setdefault(a, f['symbol'])
        feq = progress.func_eq_entries(rec['image'])
        for k, e in feq.items():
            if e.get('symbol'):
                onames[int(k, 16)] = e['symbol']
        N = Img(new, {v: n for n, v in ours.items()}, (build,))
        O = Img(rec['original'], onames, (os.path.dirname(rec['original']),))
        nst, ost = sorted(set(ours.values())), sorted(onames)
        flags, n = [], 0
        for k, e in sorted(feq.items()):
            sym = e.get('symbol')
            va = int(k, 16)
            if not sym or sym not in ours:
                continue
            vn = ours[sym]
            so, _ = O.walk(va, extents(ost, va))
            sn, _ = N.walk(vn, extents(nst, vn))
            n += 1
            for t in sorted(set(so) | set(sn)):
                a, b = so.get(t), sn.get(t)
                if a is None or b is None:
                    if verbose:
                        print('  NOTE %s %08x/%08x %s: one side only (orig %s, ours %s)' % (key, va, vn, t, a, b))
                    continue
                if a != b and not t.startswith(('fn ', 'tail fn ')):
                    flags.append((va, vn, sym, t, sorted(a), sorted(b)))
        print('%-16s %4d FUNC-EQ functions walked, %d FLAG' % (key, n, len(flags)))
        for va, vn, sym, t, a, b in flags:
            print('  FLAG orig %08x / ours %08x %s: %s: original %s, ours %s' % (va, vn, sym[:70], t, a, b))
        total += len(flags)
    print('total FLAG', total)


if __name__ == '__main__':
    main(sys.argv[1:])
