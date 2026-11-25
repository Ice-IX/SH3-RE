r"""p4emu.py [--dead-read ORIGPC ...] [--dead-read-new NEWPC ...] EMUCHECK-ARGS: re/tools/emucheck.py for the
P4 review package (Particles, EnvSim; docs/dll-rebuild/P4.md), with one addition.

--dead-read ORIGPC  the input reads made by the ORIGINAL's instruction at ORIGPC are left out of the read
                    comparison.  Only for an instruction whose result is provably unused (read side by side
                    and written in P4.md), e.g. FastParticleGenerator::Update's debug `strcmp(b->m_Name, "btf")`,
                    whose `repe cmpsb` cl 13.10 kept in the original while the flags it sets are never tested
                    (the if-body was empty); our build drops the whole statement.  Everything else (writes,
                    calls, returns, every other read) is compared unchanged.
--dead-read-new NEWPC  the same for an instruction of OUR build.

The evidence line --record writes says which reads were left out.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402

DEAD = {'orig': set(), 'new': set()}
_read_entries = E.read_entries


def _filtered(t, side, rec):
    dead = DEAD['orig'] if side is t.orig else DEAD['new']
    pcs = rec.get('read_pcs') or {}
    if dead and pcs:
        rec = dict(rec)
        rec['reads'] = {k: v for k, v in rec.get('reads', {}).items() if pcs.get(k) not in dead}
    return _read_entries(t, side, rec)


E.read_entries = _filtered
_record = E.record


def _record_note(image, res, note):
    extra = []
    if DEAD['orig']:
        extra.append('reads of the original\'s dead instruction(s) %s not compared' %
                     ','.join('0x%08x' % x for x in sorted(DEAD['orig'])))
    if DEAD['new']:
        extra.append('reads of our dead instruction(s) %s not compared' %
                     ','.join('0x%08x' % x for x in sorted(DEAD['new'])))
    if FPX_SUBSET:
        extra.append('x87 value multiset compared (--fpx), %d case(s) differing only by extra stores on one side '
                     'tolerated' % FPX_SUBSET[0])
    if OUTS:
        extra.append('callee outputs filled: ' + ' '.join('%s:%s:%d%s' % (s, w, n, ':' + c if c else '')
                                                         for s, w, n, c in OUTS))
    if SNAPS:
        extra.append('snapshots compared at each call: ' + ' '.join('%s:%s:%d:%d' % x for x in SNAPS))
    if DEREF_AT:
        extra.append('stack objects compared: ' + ' '.join('%s arg%d %d bytes' % x for x in DEREF_AT))
    if HARNESS.get('mod') is not None:
        extra.append('harness experiments/p4/%s %s' % (HARNESS['name'], ' '.join(
            '%s=%s' % kv for kv in sorted(HARNESS['opts'].items()))))
    return _record(image, res, ', '.join([x.strip() for x in [note] + extra if x]))


E.record = _record_note

# ---- structured per-case inputs (--harness FILE.py [--hopt K=V ...]) ------------------------------------
# FILE defines case(seed, case, regs, args, opts, mem) and may change regs / args (lists / dicts, in place)
# and lay out objects with mem (a Mem); the bytes are overlaid on the generated memory of that case only,
# identically for both sides.
HARNESS = {'mod': None, 'opts': {}, 'ovl': {}}
_make_inputs = E.make_inputs
_page_content = E.page_content


def method(cls, slot):
    """Address of fake method `slot` of fake class `cls` (Mem.vt); a harness module's POPS {address: bytes}
    gives their callee pops (passed as --pop), its calls appear as indirect:0x... in the trace."""
    return 0x06800000 + cls * 0x1000 + slot * 16


class Mem:
    """Byte overlays of one case: mem.f(addr, *floats), mem.i(addr, *dwords), mem.b(addr, *bytes),
    mem.d(addr, *doubles), mem.raw(addr, bytes); mem.alloc(n) -> a fresh address (0x05000000 up, 16-aligned)."""
    def __init__(self):
        self.ovl = {}
        self.top = 0x05000000

    def raw(self, a, data):
        self.ovl[a] = bytes(data)
        return a

    def i(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<I', x & 0xffffffff) for x in v))

    def h(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<H', x & 0xffff) for x in v))

    def f(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<f', x) for x in v))

    def d(self, a, *v):
        import struct
        return self.raw(a, b''.join(struct.pack('<d', x) for x in v))

    def b(self, a, *v):
        return self.raw(a, bytes(x & 0xff for x in v))

    def vt(self, obj, cls, nslots=64):
        """obj's vftable pointer -> a fake vftable of class number cls whose slot k is method(cls, k)."""
        vt = 0x06000000 + cls * 0x400
        self.i(vt, *[method(cls, k) for k in range(nslots)])
        self.i(obj, vt)
        return vt

    def alloc(self, n, fill=None):
        a = self.top
        self.top = (self.top + n + 0x3f) & ~0x0f
        if fill is not None:
            self.raw(a, bytes([fill]) * n)
        return a


def _mk(seed, case, args_spec, ecx_spec):
    regs, args = _make_inputs(seed, case, args_spec, ecx_spec)
    if HARNESS['mod'] is not None:
        mem = Mem()
        HARNESS['mod'].case(seed, case, regs, args, HARNESS['opts'], mem)
        HARNESS['ovl'][(seed, case)] = mem.ovl
    return regs, args


def _pc(seed, case, page, fill):
    out = _page_content(seed, case, page, fill)
    ovl = HARNESS['ovl'].get((seed, case))
    if not ovl:
        return out
    out = bytearray(out)
    for a, b in ovl.items():
        if a < page + E.PAGE and a + len(b) > page:
            for k, byte in enumerate(b):
                if page <= a + k < page + E.PAGE:
                    out[a + k - page] = byte
    return bytes(out)


E.make_inputs = _mk
E.page_content = _pc

# ---- per-callee stack-object comparison (--deref-at CALLEE_SUBSTRING:ARGINDEX:NBYTES ...) ------------------
# emucheck's --deref N compares N bytes behind EVERY stack pointer passed to ANY callee (neighbouring locals
# included).  --deref-at keeps only the named (callee, argument) objects, each over its own size; emucheck's
# --deref is set to the largest size automatically.
DEREF_AT = []
FPX_SUBSET = []        # --fpx-subset: [count of tolerated cases]
THUNK_ARGS = []        # --thunk-args: atexit thunk arguments compared by what they destroy (see _thunk_key)
_compare = E.compare


def _thunk_key(t, side, v):
    """('thunk', this-object, import) for a code address of `side` holding `mov ecx, imm32; jmp [IAT]` (a
    compiler-generated atexit destructor thunk of a static object), else None."""
    import struct
    if not isinstance(v, int) or not side.in_image(v) or not side.pe.is_code(v):
        return None
    b = side.pe.read(v, 11) or b''
    if len(b) < 11 or b[0] != 0xb9 or b[5:7] != b'\xff\x25':
        return None
    obj, slot = struct.unpack('<I', b[1:5])[0], struct.unpack('<I', b[7:11])[0]
    if side is t.orig:
        o2 = t.orig_to_new(obj)
        obj = o2 if isinstance(o2, int) else obj     # an unnamed static: its address (checked equal by the caller's
    import zlib                                       # ctor call, whose ecx is compared)
    key = repr(('thunk', obj, side.pe.iat.get(slot, slot)))
    return 0x7e000000 | (zlib.crc32(key.encode()) & 0xfffff0)     # the same token on both sides


def _cmp(t, ra, rb, ret_kind, ftol):
    if THUNK_ARGS:
        for r, side in ((ra, t.orig), (rb, t.new)):
            for c in r.get('calls', []):
                c['args'] = [_thunk_key(t, side, a) or a for a in c.get('args', [])]
    if DEREF_AT:
        for r in (ra, rb):
            for c in r.get('calls', []):
                d = c.get('deref')
                if not d:
                    continue
                keep = {}
                for sub, j, n in DEREF_AT:
                    if sub in str(c.get('callee')) and j in d:
                        keep[j] = d[j][:n]
                c['deref'] = keep
    diffs, nclose = _compare(t, ra, rb, ret_kind, ftol)
    if FPX_SUBSET and diffs and ra.get('fpx') is not None and rb.get('fpx') is not None:
        # --fpx-subset: an x87 multiset difference made ONLY of extra values on one side (every value of the
        # other side present: stores of spills / float temporaries one build keeps in a register) is a
        # frame-layout difference, not a value difference; counted, not failed.  Any value present on one
        # side only in BOTH directions still fails.
        from collections import Counter
        ca, cb = Counter(map(repr, ra['fpx'])), Counter(map(repr, rb['fpx']))
        if not (ca - cb) or not (cb - ca):
            kept = [d for d in diffs if not d.startswith('fp multiset')]
            if len(kept) < len(diffs):
                FPX_SUBSET[0] += 1
                diffs = kept
    sa, sb = ra.get('p4snap') or [], rb.get('p4snap') or []
    if sa != sb and ftol and len(sa) == len(sb) and all(x[0] == y[0] and len(x[1]) == len(y[1]) and
                                                     all(isinstance(p, bytes) and isinstance(q, bytes) and
                                                         len(p) == len(q) for p, q in zip(x[1], y[1]))
                                                     for x, y in zip(sa, sb)):
        import struct
        ok = True
        for x, y in zip(sa, sb):
            for p, q in zip(x[1], y[1]):
                n = len(p) // 4
                for u, w in zip(struct.unpack('<%df' % n, p[:4 * n]), struct.unpack('<%df' % n, q[:4 * n])):
                    if u != w and not (abs(u - w) <= ftol * max(abs(u), abs(w))):
                        ok = False
        if ok:
            return diffs, nclose + (0 if diffs else 1)      # within --ftol: counted as "close"
    if sa != sb:
        k = next((i for i, (x, y) in enumerate(zip(sa, sb)) if x != y), min(len(sa), len(sb)))
        where = ''
        if k < len(sa) and k < len(sb):
            import struct
            for bi, (xa, xb) in enumerate(zip(sa[k][1], sb[k][1])):
                if xa != xb and not isinstance(xa, str) and not isinstance(xb, str):
                    o = next(j for j in range(0, min(len(xa), len(xb)), 4) if xa[j:j + 4] != xb[j:j + 4])
                    where = ', object %d +0x%x: original %s, new %s' % (bi, o, xa[o:o + 4][::-1].hex(),
                                                                        xb[o:o + 4][::-1].hex())
                    break
        diffs = list(diffs) + ['snapshots (--snap): %d vs %d, first difference at #%d (%s%s)' % (
            len(sa), len(sb), k, (sa[k] if k < len(sa) else sb[k])[0], where)]
    return diffs, nclose


E.compare = _cmp

# (P4's local cdecl argument counter from decorated names was removed in P4b: re/tools/emucheck.py sizes
# deferred-cleanup and register-indirect calls itself since 2026-11-21.)
IMP_NAMES = {}           # fake import target -> 'dll!name' (both sides)
_side_init2 = E.Side.__init__


def _side_init_names(self, *a, **kw):
    _side_init2(self, *a, **kw)
    for slot, name in self.pe.iat.items():
        IMP_NAMES[E.imp_target(name)] = name


E.Side.__init__ = _side_init_names

# ---- callee outputs (--out CALLEE_SUBSTRING:WHERE:NDWORDS[:SRC] ...) --------------------------------------
# A stubbed callee writes nothing, so an output object of the caller (a local array or matrix that a Kernel
# function such as GetColumn / QuatToMatrix / Normalize fills) keeps whatever the stack held: other bytes
# on each side (frame layout), and the comparison fails on harness garbage.  --out makes the stub fill it,
# identically on both sides: WHERE = stack argument index (0 = first) or 'ecx' (the object a thiscall
# callee initialises); NDWORDS dwords are copied from SRC (an argument index / 'ecx' holding an input
# pointer) or, without SRC, are floats in [-2, 2) generated from (callee, n-th call of it, dword index).
# The fill happens when the callee is entered, before the stub records and returns.
OUTS = []
_outstate = {}


def _arg(uc, where):
    from unicorn import x86_const as X
    import struct
    if where == 'ecx':
        return uc.reg_read(X.UC_X86_REG_ECX)
    esp = uc.reg_read(X.UC_X86_REG_ESP)
    return struct.unpack('<I', uc.mem_read(esp + 4 + 4 * int(where), 4))[0]


SNAPS = []              # --snap CALLEE_SUBSTRING:WHERE:NBYTES[:PTRS]
SNAP_CUR = {'list': None}


def _on_callee(uc, addr, size, data):
    import random as _r
    import struct
    name = IMP_NAMES.get(addr) or 'indirect:0x%08x' % addr
    for sub, where, n, ptrs in SNAPS:
        if sub not in name:
            continue
        try:
            a = _arg(uc, where)
            if ptrs:
                blobs = [bytes(uc.mem_read(struct.unpack('<I', uc.mem_read(a + 4 * k, 4))[0], n))
                         for k in range(ptrs)]
            else:
                blobs = [bytes(uc.mem_read(a, n))]
        except Exception as e:
            blobs = ['unreadable']
        if SNAP_CUR['list'] is not None:
            SNAP_CUR['list'].append((sub, tuple(blobs)))
    st = _outstate.setdefault(id(uc), {})
    for sub, where, n, src in OUTS:
        if sub not in name:
            continue
        k = st[sub] = st.get(sub, 0) + 1
        try:
            dst = _arg(uc, where)
            if src is not None and src.startswith('='):
                data_ = struct.pack('<I', _arg(uc, src[1:])) * n      # the value itself (Link: *head = this)
            elif src is not None:
                data_ = bytes(uc.mem_read(_arg(uc, src), 4 * n))
            else:
                rng = _r.Random('%s/%d' % (sub, k))
                data_ = b''.join(struct.pack('<f', rng.uniform(-2, 2)) for _ in range(n))
            uc.mem_write(dst, data_)
        except Exception:
            pass        # an unmapped pointer: emucheck's own handling applies (the stub still runs)


# --imp-data DLL!NAME=HEX (P4b): the bytes of an IMPORTED data object (its fake import target, which emucheck
# leaves zero), the same on both sides, e.g. kernel.dll's `Tex` texture manager whose first dword is the void
# texture: `--imp-data 'kernel.dll!?Tex@@3UsTextureManager@@A=0000f105'`.
IMP_DATA = []


def _install_out_hooks():
    import unicorn as U
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        if IMP_DATA and not getattr(self, '_p4imp', False):
            self._p4imp = True
            for name, data in IMP_DATA:
                self.mem_write(E.imp_target(name), data)
        if (OUTS or SNAPS) and not getattr(self, '_p4out', False):
            self._p4out = True
            SNAP_CUR['list'] = []
            _outstate.pop(id(self), None)
            self.hook_add(U.UC_HOOK_CODE, _on_callee, None, E.IMP_BASE, E.IMP_BASE + E.IMP_SIZE - 1)
            self.hook_add(U.UC_HOOK_CODE, _on_callee, None, 0x06800000, 0x068fffff)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start


_install_out_hooks()
_emulate = E.emulate


def _emulate_snap(*a, **kw):
    SNAP_CUR['list'] = None
    out = _emulate(*a, **kw)
    out['p4snap'] = SNAP_CUR['list'] or []
    SNAP_CUR['list'] = None
    return out


E.emulate = _emulate_snap


def main(argv):
    rest = []
    i = 0
    while i < len(argv):
        if argv[i] in ('--dead-read', '--dead-read-new'):
            DEAD['orig' if argv[i] == '--dead-read' else 'new'].add(int(argv[i + 1], 16))
            i += 2
            continue
        if argv[i] == '--harness':
            import importlib.util
            spec = importlib.util.spec_from_file_location('p4harness', argv[i + 1])
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            HARNESS['mod'] = mod
            HARNESS['name'] = os.path.basename(argv[i + 1])
            for a_, n_ in getattr(mod, 'POPS', {}).items():
                rest += ['--pop', '%x=%d' % (a_, n_)]
            i += 2
            continue
        if argv[i] == '--out':
            parts = argv[i + 1].split(':')
            # the callee substring may itself hold ':' (indirect:0x...): parse from the right
            if len(parts) >= 4 and (parts[-1].lstrip('=') == 'ecx' or parts[-1].lstrip('=').isdigit()) and \
                    parts[-2].isdigit() and \
                    (parts[-3] == 'ecx' or parts[-3].isdigit()):
                sub, where, n, src = ':'.join(parts[:-3]), parts[-3], int(parts[-2]), parts[-1]
            else:
                sub, where, n, src = ':'.join(parts[:-2]), parts[-2], int(parts[-1]), None
            OUTS.append((sub, where, n, src))
            i += 2
            continue
        if argv[i] == '--fpx-subset':
            FPX_SUBSET.append(0)
            if '--fpx' not in argv:
                rest.append('--fpx')
            i += 1
            continue
        if argv[i] == '--thunk-args':
            THUNK_ARGS.append(True)
            i += 1
            continue
        if argv[i] == '--snap':
            # CALLEE_SUBSTRING:WHERE:NBYTES[:PTRS]: at each call of the callee, the NBYTES at the pointer argument
            # WHERE (an index or 'ecx'), or behind each of the PTRS pointers it points to, are recorded and
            # compared in order (global buffers a callee consumes, e.g. DrawPrimitive's point list)
            parts = argv[i + 1].split(':')
            if len(parts) >= 4 and parts[-1].isdigit() and parts[-2].isdigit() and \
                    (parts[-3] == 'ecx' or parts[-3].isdigit()):
                SNAPS.append((':'.join(parts[:-3]), parts[-3], int(parts[-2], 0), int(parts[-1])))
            else:
                SNAPS.append((':'.join(parts[:-2]), parts[-2], int(parts[-1], 0), 0))
            i += 2
            continue
        if argv[i] == '--deref-at':
            sub, j, n = argv[i + 1].rsplit(':', 2)
            DEREF_AT.append((sub, int(j), int(n, 0)))
            i += 2
            continue
        if argv[i] == '--imp-data':
            n_, _, h_ = argv[i + 1].rpartition('=')
            IMP_DATA.append((n_, bytes.fromhex(h_)))
            i += 2
            continue
        if argv[i] == '--hopt':
            k, _, v = argv[i + 1].partition('=')
            HARNESS['opts'][k] = v
            i += 2
            continue
        rest.append(argv[i])
        i += 1
    if DEREF_AT and '--deref' not in rest:
        rest += ['--deref', str(max(n for _, _, n in DEREF_AT))]
    rc = E.main(rest)
    if FPX_SUBSET:
        print('  fpx-subset: %d case(s) differing only by one-sided extra x87 stores (tolerated)' % FPX_SUBSET[0])
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
