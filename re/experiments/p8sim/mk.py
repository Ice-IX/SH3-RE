"""mk.py: helpers for hand-made emucheck inputs of the P7 runs (cases.py): --mem hex of dwords / floats, and a
small heap of hand-made objects at 0x2000xxxx (outside emucheck's generated pointer ranges 0x3e..-0x40..,
0xbe..-0xc0..), with fake vftables whose slots are distinct addresses 0x7xxxxxxx (calls through them are
stubbed and named indirect:0x7...)."""
import struct


def f32(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def pack(*vals):
    out = b''
    for v in vals:
        if isinstance(v, float):
            out += struct.pack('<f', v)
        elif isinstance(v, (bytes, bytearray)):
            out += bytes(v)
        else:
            out += struct.pack('<I', v & 0xffffffff)
    return out


def hexd(*vals):
    return pack(*vals).hex()


def mem(addr, *vals):
    return ['--mem', '%08x=%s' % (addr, hexd(*vals))]


def args(*specs):
    return ['--args', ','.join(specs)]


def k(v):
    """an exact argument value (int, address or float)"""
    if isinstance(v, float):
        v = f32(v)
    return 'k:0x%08x' % (v & 0xffffffff)


def code_write(arg, values, pop=0, ret_float=None, this=False, ret_eax=None):
    """x86 of a stub callee that stores float / int `values` at the pointer in stack argument `arg` (0-based;
    with this=True, arg None means ecx), optionally returns a float in st0 or a value in eax, and pops `pop`
    bytes: a deterministic model of an output-writing callee (Kernel math, constructors) for the emulation."""
    out = ''
    if arg is None:
        out += '89c8'                                   # mov eax, ecx
    else:
        out += '8b4424%02x' % (4 + 4 * arg)             # mov eax, [esp + 4 + 4 * arg]
    for i, v in enumerate(values):
        imm = struct.pack('<f', v) if isinstance(v, float) else struct.pack('<I', v & 0xffffffff)
        out += 'c780' + struct.pack('<I', 4 * i).hex() + imm.hex()     # mov dword [eax + 4i], imm
    if ret_float is not None:
        out += '68' + struct.pack('<f', ret_float).hex() + 'd90424' + '59'   # push; fld [esp]; pop ecx
    if ret_eax is not None:
        out += 'b8' + struct.pack('<I', ret_eax & 0xffffffff).hex()
    out += 'c2' + struct.pack('<H', pop).hex() if pop else 'c3'
    return out


def code_multi(writes, ret_float=None, pop=0, ret_eax=None):
    """x86 of a stub writing float / dword arrays through several pointer arguments: writes [(arg, [values])] or
    [(arg, [values], byte offset)], then st0 = ret_float and / or eax = ret_eax (if given), popping `pop` bytes"""
    out = ''
    for w in writes:
        arg, values = w[0], w[1]
        base = w[2] if len(w) > 2 else 0
        out += '8b4424%02x' % (4 + 4 * arg)
        for i, v in enumerate(values):
            imm = struct.pack('<f', v) if isinstance(v, float) else struct.pack('<I', v & 0xffffffff)
            out += 'c780' + struct.pack('<I', base + 4 * i).hex() + imm.hex()
    if ret_float is not None:
        out += '68' + struct.pack('<f', ret_float).hex() + 'd90424' + '59'
    if ret_eax is not None:
        out += 'b8' + struct.pack('<I', ret_eax & 0xffffffff).hex()
    return out + ('c2' + struct.pack('<H', pop).hex() if pop else 'c3')


def code_store_args(pairs, pop=0):
    """x86 of a stub that stores one float / dword through each of several pointer arguments:
    pairs [(arg index, value)], then returns popping `pop` bytes"""
    out = ''
    for arg, v in pairs:
        imm = struct.pack('<f', v) if isinstance(v, float) else struct.pack('<I', v & 0xffffffff)
        out += '8b4424%02x' % (4 + 4 * arg) + 'c700' + imm.hex()      # mov eax, [esp+..]; mov dword [eax], imm
    return out + ('c2' + struct.pack('<H', pop).hex() if pop else 'c3')


class Heap:
    """Objects placed at increasing addresses; .opts() gives the --mem options for all of them."""

    def __init__(self, base=0x20000000):
        self.next = base
        self.blocks = []
        self.nvt = 0
        self.pops = {}

    def alloc(self, size, *vals, align=16):
        a = self.next
        data = bytearray(pack(*vals))
        data += b'\0' * max(0, size - len(data))
        self.blocks.append((a, data))
        self.next = (a + max(size, len(data)) + align - 1 + 16) & ~(align - 1)
        return a

    def obj(self, size, fields):
        """size bytes, fields {offset: value (int / float / bytes)}"""
        data = bytearray(size)
        for off, v in fields.items():
            b = pack(v) if not isinstance(v, (bytes, bytearray)) else bytes(v)
            data[off:off + len(b)] = b
        return self.alloc(size, bytes(data))

    def put(self, addr, off, v):
        for i, (a, d) in enumerate(self.blocks):
            if a <= addr + off < a + len(d):
                b = pack(v)
                o = addr + off - a
                d[o:o + len(b)] = b
                return
        raise KeyError(hex(addr))

    def vtable(self, nslots=40, slots=None, pops=None):
        """a fake vftable: slot i = 0x70000000 + 0x1000 * table + 4 * i (or the given slots); pops {slot:
        bytes} are the callee-pop counts of the methods (thiscall: 4 per argument) given to emucheck (--pop)"""
        self.nvt += 1
        base = 0x70000000 + 0x1000 * self.nvt
        vals = [base + 4 * i for i in range(nslots)]
        for i, v in (slots or {}).items():
            vals[i] = v
        for i, n in (pops or {}).items():
            self.pops[vals[i]] = n
        return self.alloc(4 * nslots, *vals), base

    def opts(self):
        out = []
        for a, n in sorted(self.pops.items()):
            out += ['--pop', '%08x=%d' % (a, n)]
        for a, d in self.blocks:
            out += ['--mem', '%08x=%s' % (a, bytes(d).hex())]
        return out
