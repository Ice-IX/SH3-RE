"""mk8.py: P8 helpers for hand-made emucheck inputs (cases.py), on top of p7col's mk.py (copied here):
* objects that live in GENERATED memory (`gobj`): `this` at a fixed address in emucheck's pointer range, so every
  case fills the object afresh (floats / pointers vary per case) while --mem overlays fix the few fields the
  code must see (vptr, list links, flags, counts);
* fake vftables whose slots pop what the REAL methods pop (`vt_of`: the pops read from a real vftable of our
  SH3Sim build or of our Kernel.dll build, by slot), the wave-1 lesson: generated vftables shift the stack;
* --regmap / --follow-tree spellings of ec.py.
(P8, docs/dll-rebuild/P8.md)"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
from mk import Heap, pack, hexd, mem, args, k, f32, code_write, code_multi, code_store_args  # noqa: E402,F401

ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
NEW = os.environ.get('P8_NEW', os.path.join(ROOT, 'build', 'p8', 'base', 'SH3Sim.act'))
_SIDES = {}


def _side(path):
    if path not in _SIDES:
        import emucheck as E
        _SIDES[path] = E.Side('new', path, map_path=os.path.splitext(path)[0] + '.map')
    return _SIDES[path]


def kernel_path():
    return os.path.join(os.path.dirname(NEW), 'deps', 'kernel', 'Kernel.dll')


def real_pops(vtable_sym, path=None, nslots=80):
    """{slot: pop bytes} of the real vftable `vtable_sym` (our map name) of our build at `path` (default our
    SH3Sim); stops at the first slot that is not code"""
    s = _side(path or NEW)
    va = s.by_name[vtable_sym]
    out = {}
    for i in range(nslots):
        t = s.pe.u32(va + 4 * i)
        if not t or not s.pe.is_code(t):
            break
        p = s.callee_pop(t)
        if p is None:           # a tail jump (thunk): follow one level
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            ins = next(md.disasm(s.pe.read(t, 16), t), None)
            if ins is not None and ins.mnemonic == 'jmp' and ins.op_str.startswith('0x'):
                p = s.callee_pop(int(ins.op_str, 16))
            elif ins is not None and ins.mnemonic == 'jmp':      # jmp [IAT]: an import, read its pop
                import emucheck as E
                imp = None
                for slot, name in s.pe.iat.items():
                    if '%#x' % slot in ins.op_str:
                        imp = name
                p = E.import_pop(imp) if imp else None
        out[i] = p or 0
    return out


def vt_of(h, vtable_sym, path=None, nslots=80, overrides=None):
    """a fake vftable (in Heap h) with the pops of a real one; returns (table address, slot base): a call through
    slot i shows as indirect:0x<base + 4 i> in the trace"""
    pops = real_pops(vtable_sym, path, nslots)
    if overrides:
        pops.update(overrides)
    n = max(pops) + 1 if pops else nslots
    return h.vtable(max(n, 4), pops=pops)


def kernel_code(sym):
    """the bytes of Kernel's export `sym` (our Kernel.dll build) as --code hex: the real math (VectorialProduct,
    VectorInverseRotate, ...) runs in place of the stub, with its own aliasing behaviour; only for functions
    without relocated operands (position-independent) and without calls"""
    code, mems = kernel_code_reloc(sym)
    if mems:
        raise ValueError('kernel_code(%s): has data references (use kmath)' % sym)
    return code


_KDATA = [0x2e000000]


def kernel_code_reloc(sym):
    """(code hex, --mem options): Kernel's `sym` with every relocated operand that points at Kernel's read-only
    data (constants) moved to a copy of those 8 bytes at 0x2e00xxxx (fixed memory); no calls allowed"""
    s = _side(kernel_path())
    va = s.by_name[sym]
    end = s.extent(va)
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = bytearray(s.pe.read(va, end - va))
    n = 0
    mems = []
    for ins in md.disasm(bytes(code), va):
        if ins.mnemonic == 'call':
            raise ValueError('kernel_code(%s): calls at %#x' % (sym, ins.address))
        for i in range(ins.size):
            a = ins.address + i
            if a in s.pe.relocs:
                t = s.pe.u32(a)
                if s.pe.is_code(t) or any(lo <= t < lo + sz and (ch & 0x80000000) for _, lo, sz, ch, _, _ in
                                          s.pe.sections):
                    raise ValueError('kernel_code(%s): code / writable reference at %#x' % (sym, a))
                d = _KDATA[0]
                _KDATA[0] += 16
                mems += ['--mem', '%08x=%s' % (d, s.pe.read(t, 8).hex())]
                struct.pack_into('<I', code, a - va, d)
        if ins.mnemonic not in ('int3', 'nop'):
            n = ins.address + ins.size - va         # (the whole function up to its padding: several rets)
    return bytes(code[:n]).hex(), mems


def kmath(*names):
    """--code options running our Kernel's real code for these imports (decorated names)"""
    out = []
    for n in names:
        c, m = kernel_code_reloc(n)
        out += ['--code', 'imp:kernel.dll!%s=%s' % (n, c)] + m
    return out


VPROD = '?VectorialProduct@@YAXAAY02M00@Z'
VIROT = '?VectorInverseRotate@@YAXAAY02MAAY122M0@Z'


def gobj(addr, fields):
    """--mem overlays of the given fields {offset: int / float / bytes} of an object at addr in generated
    memory (the rest of it is generated per case)"""
    out = []
    for off, v in sorted(fields.items()):
        b = v if isinstance(v, (bytes, bytearray)) else pack(v)
        out += ['--mem', '%08x=%s' % (addr + off, bytes(b).hex())]
    return out


def ecx(v):
    return ['--reg', 'ecx=0x%08x' % (v & 0xffffffff)]


def reg(r, v):
    return ['--reg', '%s=0x%08x' % (r, v & 0xffffffff)]


def regmap(*pairs):
    """('ecx', 'edx'), ...: our NEW register gets the original's ORIG register (or argN)"""
    out = []
    for n, o in pairs:
        out += ['--regmap', '%s=%s' % (n, o)]
    return out


def tree(depth=6, *skip):
    out = ['--follow-tree', str(depth)]
    for s in skip:
        out += ['--no-follow', s]
    return out
