"""Shared helpers of the eosA audits (end of stage 1): open an image pair through callcheck's Checker (the
original named by the annotations only, ours by its map), the function pairs callcheck decided (its --json),
per-function extents, a detailed disassembler and the `ret n` / register-input / call-site scan.

Every original binary is copied to a temp dir and read as data only."""
import bisect
import json
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', 'tools')
sys.path.insert(0, TOOLS)
sys.path.insert(0, os.path.join(HERE, '..', 'callcheck'))
import capstone  # noqa: E402
import callcheck as C  # noqa: E402
import check_dll  # noqa: E402
import dll_recipes  # noqa: E402

OUT_DEFAULT = r'E:\SH3\build\eosA\out'
CC_DEFAULT = r'E:\SH3\build\eosA\cc'
KEYS = dll_recipes.build_order(None)

MDD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
MDD.detail = True

REGS = {'eax': 'eax', 'ax': 'eax', 'al': 'eax', 'ah': 'eax', 'ecx': 'ecx', 'cx': 'ecx', 'cl': 'ecx', 'ch': 'ecx',
        'edx': 'edx', 'dx': 'edx', 'dl': 'edx', 'dh': 'edx', 'ebx': 'ebx', 'bx': 'ebx', 'bl': 'ebx', 'bh': 'ebx',
        'esi': 'esi', 'si': 'esi', 'edi': 'edi', 'di': 'edi', 'ebp': 'ebp', 'bp': 'ebp'}


class Tmp:
    def __init__(self):
        self.dir = tempfile.mkdtemp(prefix='eosA_')

    def copy(self, path):
        d = os.path.join(self.dir, str(len(os.listdir(self.dir))))
        os.makedirs(d)
        c = os.path.join(d, os.path.basename(path))
        shutil.copyfile(path, c)
        return c

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)


def new_path(key, out):
    return os.path.join(out, key, dll_recipes.RECIPES[key]['dll'])


def open_checker(key, out, tmp):
    rec = dll_recipes.RECIPES[key]
    return C.Checker(key, new_path(key, out), tmp.copy(rec['original']))


def cc_pairs(key, ccdir):
    """[(ova, nva, symbol, status, mode)] of callcheck's --json for the image (MATCH / FUNC-EQ / EXPORT)"""
    d = json.load(open(os.path.join(ccdir, key + '.json')))
    out = []
    for f in d['functions']:
        if not f.get('ours'):
            continue
        out.append((int(f['address'], 16), int(f['ours'], 16), f.get('symbol') or '', f['status'], f.get('mode')))
    return out


def orig_extent(ck, ova, st):
    """the original's extent of an annotated function: MATCH its report size; FUNC-EQ / others: up to the
    next original code start, padding trimmed (callcheck's paired mode)"""
    if st == 'MATCH' and ck.size.get(ova):
        return ck.size[ova]
    cs = ck.code_starts_o()
    i = bisect.bisect_right(cs, ova)
    if i < len(cs):
        b = ck.O.pe.read(ova, cs[i] - ova) or b''
        k = len(b)
        while k > 1 and b[k - 1] in C.PAD:
            k -= 1
        if 0 < k <= C.CAP_CODE:
            return k
    return ck.size.get(ova) or C.code_extent(ck.O, ova)


def disasm(side, va, n):
    code = side.pe.read(va, n) or b''
    out = []
    for ins in MDD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        out.append(ins)
    return out


def rets(insns):
    return sorted({int(i.op_str, 0) if i.op_str else 0 for i in insns if i.mnemonic == 'ret'})


def reg_inputs(insns, limit=80):
    """registers read before written in the first `limit` instructions (linear; callee-saved / slot pushes
    ignored; a call clobbers eax / ecx / edx)"""
    written, read = set(), []
    for k, ins in enumerate(insns):
        if k >= limit or ins.mnemonic in ('ret', 'jmp'):
            break
        if ins.mnemonic == 'push' and ins.op_str in REGS:
            continue
        if re.fullmatch(r'(mov (e\w\w), \2|lea (e\w\w), \[\3(?: \+ 0)?\]|nop.*)', ins.mnemonic + ' ' + ins.op_str):
            continue        # alignment padding (mov edi, edi / lea esi, [esi])
        try:
            r, w = ins.regs_access()
        except capstone.CsError:
            continue
        ops = ins.op_str.split(', ')
        if ins.mnemonic in ('xor', 'sub', 'sbb') and len(ops) == 2 and ops[0] == ops[1] or \
                ins.mnemonic == 'or' and len(ops) == 2 and ops[1] in ('0xffffffff', '-1') or \
                ins.mnemonic == 'and' and len(ops) == 2 and ops[1] == '0':
            r = [x for x in r if REGS.get(ins.reg_name(x)) != REGS.get(ops[0])]
        for x in r:
            nm = REGS.get(ins.reg_name(x))
            if nm and nm not in written and nm not in read and nm != 'ebp':
                read.append(nm)
        for x in w:
            nm = REGS.get(ins.reg_name(x))
            if nm:
                written.add(nm)
        if ins.mnemonic == 'call':
            written.update(('eax', 'ecx', 'edx'))
    return sorted(read)


def callee_rets(side, va, extent=None):
    """[n] of the `ret n` of the function at va (C.Side or check_dll.PE).  With extent(va) (the function's
    size): the rets inside it, or, when there is none and it ends in a jmp rel32 (a tail call), that callee's.
    Without: the first `ret n` in linear order, as emucheck's callee_pop.  A leading jmp rel32 (a thunk) is
    followed.  [] when no ret is found."""
    pe = side if isinstance(side, check_dll.PE) else side.pe
    cache = pe.__dict__.setdefault('_eos_rets', {})     # (per PE object: ids of freed objects are reused)
    if va in cache:
        return cache[va]
    cache[va] = []
    n = extent(va) if extent else None
    if n is None:
        extent, n = None, 0x4000
    code = pe.read(va, n) or b''
    r = []
    last = None
    for k, ins in enumerate(MDD.disasm(code, va)):
        if ins.mnemonic == 'int3':
            break
        if k == 0 and ins.mnemonic == 'jmp' and ins.op_str.startswith('0x') and pe.is_code(int(ins.op_str, 16)):
            r = callee_rets(side, int(ins.op_str, 16), extent)
            break
        if ins.mnemonic == 'ret':
            x = int(ins.op_str, 0) if ins.op_str else 0
            if x not in r:
                r.append(x)
            if not extent:
                break
        last = ins
    if extent and not r and last is not None and last.mnemonic == 'jmp' and last.op_str.startswith('0x'):
        t = int(last.op_str, 16)
        if pe.is_code(t) and not va <= t < va + n:
            r = callee_rets(side, t, extent)
    r = sorted(r)
    cache[va] = r
    return r


def iat_name(side, ins):
    """'dll!Name' (original case) of `call [IAT slot]` or of a call to an import thunk; else None"""
    if ins.mnemonic != 'call':
        return None
    m = re.fullmatch(r'dword ptr \[(0x[0-9a-f]+)\]', ins.op_str)
    if m:
        return side.pe.iat.get(int(m.group(1), 16))
    if ins.op_str.startswith('0x'):
        t = int(ins.op_str, 16)
        b = side.pe.read(t, 6) or b''
        if b[:2] == b'\xff\x25':
            return side.pe.iat.get(struct.unpack_from('<I', b, 2)[0])
    return None


def extent_fn(ck, side):
    """the function extent on a side of a callcheck Checker: ours by the map, the original to its next known
    code start (annotations, data-referenced code, rel32 call targets of annotated functions)"""
    if side is ck.N:
        return lambda va: C.code_extent(ck.N, va)

    def ext(va):
        # only a MATCH annotation's size is the original's own extent; elsewhere (CRT helpers, FUNC-EQ
        # functions whose report size is ours) the first `ret n` in linear order decides (None)
        if ck.status.get(va) == 'MATCH' and ck.size.get(va):
            return ck.size[va]
        return None
    return ext


def this_of(insns, k, vreg):
    """how a vtable call at insns[k] (`call [vreg + disp]`) passes its object: 'ecx' (thiscall: the vptr was
    loaded from [ecx]), 'pushed' (COM / stdcall: the register the vptr came from was the last push), or '?'"""
    src = None
    for j in range(k - 1, max(-1, k - 12), -1):
        ins = insns[j]
        if ins.mnemonic == 'call':
            break
        ops = ins.op_str.split(', ')
        if ins.mnemonic == 'mov' and ops[0] == vreg and len(ops) == 2:
            m = re.fullmatch(r'dword ptr \[(e\w\w)\]', ops[1])
            src = m.group(1) if m else None
            break
    if src is None:
        return '?'
    # the object register's value at the call: ecx (and not overwritten since), or pushed last
    pushed_seen = False
    for j in range(k - 1, max(-1, k - 12), -1):
        ins = insns[j]
        if ins.mnemonic == 'call':
            break
        if ins.mnemonic == 'push' and not pushed_seen:
            pushed_seen = True
            if ins.op_str == src:
                return 'pushed'
        if ins.mnemonic == 'mov' and ins.op_str == 'ecx, ' + src:
            return 'ecx'
        if ins.mnemonic == 'mov' and ins.op_str.startswith(src + ','):
            break
    return 'ecx' if src == 'ecx' else '?'


RESOLVE_UNKNOWN = os.environ.get('EOSA_RESOLVE_UNKNOWN') == '1'     # (experimental: more noise than it removes)


def call_sites(side, insns, va, n, pop_of_import, extent=None):
    """the call sites of a function with the argument bytes pushed for each:
    {'off', 'kind' (direct | imp | vt | mem | reg), 'tgt' (va / 'dll!name' / slot displacement / operand),
     'pend' (bytes pushed since the previous call, minus the bytes a known callee-pop callee consumed of the
     pushes before it: an outer call's arguments pushed before a nested call stay pending), 'pop' (the
     callee's `ret n` when known), 'clean' (the caller's add esp / pop ecx right after), 'ecx', 'edx' (written
     since the previous call)}"""
    out = []
    pend = 0
    wr = set()
    written = set()             # registers the function has written so far
    prologue = True
    at_branch = {}              # forward branch target -> pending bytes at the branch
    regimp = {}                 # register -> 'dll!name' it holds (loaded from an IAT slot)
    dead = False                # the previous instruction was a jmp / ret (no fall-through)
    unknown = None              # (site, pending bytes) of an indirect call whose pop is not known yet
    saved = set()               # callee-saved registers popped before a ret: their first push is a save
    for k, ins in enumerate(insns):
        if ins.mnemonic == 'ret':
            for j in insns[max(0, k - 6):k]:
                if j.mnemonic == 'pop' and j.op_str in ('ebx', 'esi', 'edi', 'ebp'):
                    saved.add(j.op_str)
    pushed_once = set()
    for k, ins in enumerate(insns):
        m, ops = ins.mnemonic, ins.op_str
        if (ins.address in at_branch or dead or m in ('ret', 'jmp')) and unknown is not None:
            unknown[0]['args'] = unknown[1]     # (no later call decided it: everything pending)
            unknown = None
        if ins.address in at_branch:
            pend = at_branch[ins.address] if dead else min(pend, at_branch[ins.address])
        elif dead:
            pend = 0
        dead = m in ('jmp', 'ret')
        if (m == 'jmp' or m.startswith('j')) and ops.startswith('0x'):
            t = int(ops, 16)
            if ins.address < t < va + n:
                at_branch[t] = min(at_branch.get(t, pend), pend)
        if m not in ('push', 'sub') and not (m == 'mov' and ops == 'ebp, esp'):
            prologue = False
        if m == 'push' and (ops in ('ebx', 'esi', 'edi', 'ebp') and (ops not in written or
                                                                    ops in saved and ops not in pushed_once) or
                            prologue and ops in ('eax', 'ecx', 'edx')):
            pushed_once.add(ops)
            pass                # a callee-saved register's save (scheduled anywhere), a `push ecx` slot
        elif m == 'push':
            pend += 2 if ops.startswith('word') else 4
        elif m == 'pop' and ops in ('ebx', 'esi', 'edi', 'ebp'):
            pass                # a restore
        elif m == 'pop':
            pend = max(0, pend - 4)
        elif m == 'sub' and ops.startswith('esp, '):
            x = int(ops.split(', ')[1], 0)
            # an argument slot (a float / double / struct passed by value) is stored to [esp] next
            nxt = ' '.join(i.op_str for i in insns[k + 1:k + 5])
            if not prologue and x <= 0x20 and 'ptr [esp]' in nxt:
                pend += x
        elif m == 'add' and ops.startswith('esp, '):
            pend = max(0, pend - int(ops.split(', ')[1], 0))
        elif m in ('ret', 'jmp') or (m in ('mov', 'lea') and ops.startswith('esp, ')):
            pend = 0
        if m == 'call':
            site = {'off': ins.address - va, 'pend': pend, 'pop': None, 'clean': 0,
                    'ecx': 'ecx' in wr, 'edx': 'edx' in wr}
            imp = iat_name(side, ins)
            if imp:
                site['kind'], site['tgt'] = 'imp', imp
                site['pop'] = pop_of_import(imp)
            elif ops.startswith('0x'):
                t = int(ops, 16)
                site['kind'], site['tgt'] = 'direct', t
                r = callee_rets(side, t, extent) if side.pe.is_code(t) else None
                site['pop'] = max(r) if r else None
            else:
                mm = re.fullmatch(r'dword ptr \[(e\w\w)(?: ([+-]) (0x[0-9a-f]+|\d+))?\]', ops)
                if mm:
                    disp = int(mm.group(3) or '0', 0) * (-1 if mm.group(2) == '-' else 1)
                    site['kind'], site['tgt'] = 'vt', disp
                    site['this'] = this_of(insns, k, mm.group(1))
                elif ops.startswith('dword ptr'):
                    site['kind'], site['tgt'] = 'mem', re.sub(r'0x[0-9a-f]{6,}', 'A', ops)
                elif ops in regimp:         # an import called through a register loaded from its IAT slot
                    site['kind'], site['tgt'] = 'imp', regimp[ops]
                    site['pop'] = pop_of_import(regimp[ops])
                else:
                    site['kind'], site['tgt'] = 'reg', ops
            # caller cleanup right after the call (an fstp / mov of the result may come first)
            for i2 in range(k + 1, min(k + 3, len(insns))):
                j = insns[i2]
                nx = insns[i2 + 1] if i2 + 1 < len(insns) else None
                if j.mnemonic == 'add' and j.op_str.startswith('esp, '):
                    if nx is None or nx.mnemonic != 'ret':     # (an epilogue's frame release is no cleanup)
                        site['clean'] = int(j.op_str.split(', ')[1], 0)
                    break
                if j.mnemonic == 'pop' and j.op_str == 'ecx':
                    site['clean'] = 4
                    if nx is not None and nx.mnemonic == 'pop' and nx.op_str == 'ecx':
                        site['clean'] = 8
                    break
                if j.mnemonic in ('call', 'jmp', 'ret', 'push', 'pop') or j.mnemonic.startswith('j'):
                    break
            out.append(site)
            pop = site['pop']
            consumed = site['clean'] or pop or 0
            if unknown is not None:
                # the previous call's pop was unknown (an indirect call): its pending bytes were kept; the
                # bytes this call consumes beyond what was pushed since then were pushed before it, so they
                # were the outer call's, not the unknown callee's (`SimMin(o->GetLight(d), 1.0f)`: 1.0f is
                # pushed first)
                usite, carry = unknown
                since = max(0, pend - carry)
                if consumed:
                    e = max(0, min(carry, consumed - since))
                    usite['args'] = carry - e
                    pend = e + since
                elif pop is None:
                    usite['args'] = carry
                    pend = since
                if consumed or pop is None:
                    unknown = None
            if site['clean']:
                pass                # (the add esp / pop ecx that follows subtracts the arguments)
            elif pop:
                pend = max(0, pend - pop)
            elif pop is None and RESOLVE_UNKNOWN:
                unknown = (site, pend)      # (decided at the next call that consumes a known amount)
            elif pop is None:
                pend = 0            # (an unknown callee: assumed to take everything pending)
            # (pop 0 and no cleanup: a callee without stack arguments (__ftol2, an LTCG register callee);
            # what is pending belongs to a later call)
            wr = set()
            written.update(('eax', 'ecx', 'edx'))
            for r_ in ('eax', 'ecx', 'edx'):
                regimp.pop(r_, None)
            continue
        try:
            r, w = ins.regs_access()
        except capstone.CsError:
            w = ()
        for x in w:
            nm = REGS.get(ins.reg_name(x))
            if nm:
                wr.add(nm)
                written.add(nm)
                regimp.pop(nm, None)
        mi = re.fullmatch(r'(e\w\w), dword ptr \[(0x[0-9a-f]+)\]', ops) if m == 'mov' else None
        if mi and int(mi.group(2), 16) in side.pe.iat:
            regimp[mi.group(1)] = side.pe.iat[int(mi.group(2), 16)]
    if unknown is not None:
        unknown[0]['args'] = unknown[1]
    return out


def args_of(site):
    """the argument bytes of a call site: the callee pop when known and > 0, else the caller cleanup, else
    the pending pushes"""
    if site['pop']:
        return site['pop']
    if site['clean']:
        return site['clean']
    if site['kind'] in ('direct', 'imp'):
        # a caller-cleaned (or argument-less) direct callee whose cleanup is deferred / merged: the pushes
        # since the previous call do not tell its arguments (the emucheck records size such calls by the
        # image's other call sites' cleanups); not compared
        return None
    if 'args' in site:
        return site['args']
    return site['pend']
