"""w10.py: hand-made object worlds for the P10 evidence runs (cases.py).

Objects live in GENERATED memory (0x3f4xxxxx, inside emucheck's pointer range): only the fields a run fixes are
overlaid (--mem), every other byte stays emucheck's per-case content, so floats / flags vary per case.  The vptr
of an SH3Sim object is its REAL vftable on each side (ec.py --vtmem: each side its own address of the ??_7
symbol), so virtual calls reach named image functions with their real `ret n` pops.  Objects of other modules
(sh3.exe's AI host, the messenger) get fake vftables with given pops (mk.Heap.vtable; calls show as
indirect:0x7...).  Lists are built explicitly (sAutoList: +4 next, +8 the address of the link that points to
this node; SSimAutoList +0xC the payload) and end in 0, so walks terminate."""
import struct

from mk import Heap, pack, k  # noqa: F401


class W:
    def __init__(self, base=0x3f400000, heap=0x20100000):
        self.next = base
        self.fields = {}            # addr -> bytes
        self.vts = []               # (addr, symbol)
        self.heap = Heap(heap)

    def obj(self, size=0x200, fields=None, vt=None):
        """an object of `size` bytes at a fresh address; fields {offset: int / float / bytes}; vt: a ??_7 symbol
        (real vftable on each side) or an int (a fake table's address)"""
        a = self.next
        self.next = (a + size + 0x40 + 0xff) & ~0xff
        for off, v in (fields or {}).items():
            self.set(a, off, v)
        if isinstance(vt, str):
            self.vts.append((a, vt))
        elif vt is not None:
            self.set(a, 0, vt)
        return a

    def set(self, addr, off, v):
        b = bytes(v) if isinstance(v, (bytes, bytearray)) else pack(v)
        for i, x in enumerate(b):
            self.fields[addr + off + i] = x

    def byte(self, addr, off, v):
        self.fields[addr + off] = v & 0xff

    def vtable(self, nslots=40, pops=None):
        """a fake vftable for a foreign object (pops {slot: bytes}); returns (table, slot base)"""
        return self.heap.vtable(nslots, pops=pops)

    def autolist(self, head_at, payloads, node_size=0x10, vt=None, nodes=None):
        """an SSimAutoList chain: *head_at = first node; node +4 next, +8 address of the pointer to it, +0xC the
        payload; returns the node addresses (nodes: use these existing objects as the nodes instead)"""
        nodes = list(nodes) if nodes is not None else [self.obj(node_size, vt=vt) for _ in payloads]
        prev_link = head_at
        self.set(head_at, 0, nodes[0] if nodes else 0)
        for i, n in enumerate(nodes):
            self.set(n, 4, nodes[i + 1] if i + 1 < len(nodes) else 0)
            self.set(n, 8, prev_link)
            if payloads is not None and i < len(payloads) and payloads[i] is not None:
                self.set(n, 0xc, payloads[i])
            prev_link = n + 4
        return nodes

    def opts(self):
        out = []
        # contiguous runs of fixed bytes -> one --mem each
        run, start, last = b'', None, None
        for a in sorted(self.fields):
            if last is not None and a == last + 1:
                run += bytes([self.fields[a]])
            else:
                if start is not None:
                    out += ['--mem', '%08x=%s' % (start, run.hex())]
                start, run = a, bytes([self.fields[a]])
            last = a
        if start is not None:
            out += ['--mem', '%08x=%s' % (start, run.hex())]
        for a, s in self.vts:
            out += ['--vtmem', '%08x=%s' % (a, s)]
        return out + self.heap.opts()


_SIDES = {}
KERNEL = None       # our Kernel.dll (set by cases.py from P10_NEW: OUT\kernel\Kernel.dll of build_all_dlls)


def real_pops(vtable_sym, path, nslots=80):
    """{slot: pop bytes} of the real vftable `vtable_sym` of our build at `path` (copied from p8sim/mk8.py)"""
    import os
    import emucheck as E
    if path not in _SIDES:
        _SIDES[path] = E.Side('new', path, map_path=os.path.splitext(path)[0] + '.map')
    s = _SIDES[path]
    va = s.by_name[vtable_sym]
    out = {}
    for i in range(nslots):
        t = s.pe.u32(va + 4 * i)
        if not t or not s.pe.is_code(t):
            break
        p = s.callee_pop(t)
        if p is None:
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            ins = next(md.disasm(s.pe.read(t, 16), t), None)
            if ins is not None and ins.mnemonic == 'jmp' and ins.op_str.startswith('0x'):
                p = s.callee_pop(int(ins.op_str, 16))
            elif ins is not None and ins.mnemonic == 'jmp':
                imp = None
                for slot, name in s.pe.iat.items():
                    if '%#x' % slot in ins.op_str:
                        imp = name
                p = E.import_pop(imp) if imp else None
        out[i] = p or 0
    return out


def kobj(w, vt_sym='??_7sObject@@6B@', size=0x300, fields=None):
    """an object of a Kernel class (sObject ...) in W: a fake vftable with the real pops of our Kernel's table"""
    pops = real_pops(vt_sym, KERNEL)
    t, _ = w.vtable(max(pops) + 1, pops=pops)
    return w.obj(size, fields, vt=t)


IDMAN = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
MSGR = 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'
# callee pops of IIDManager / IMessenger (MessageNet/IMessageNet.h, the `ret N` of each slot; from p8sim)
IIDMAN_POPS = dict(enumerate([4, 12, 4, 0, 8, 4, 12, 0, 0, 4, 4, 8, 4, 8, 0, 4, 0, 4, 0, 8, 16, 4, 8, 16, 4]))
IMSGR_POPS = dict(enumerate([4, 12, 4, 8, 8, 0, 0, 0, 4, 0, 4, 0, 4, 4, 4, 8, 8, 4]))


def msgnet(w, time=12.5):
    """the ID manager and the messenger as fake objects whose methods pop what MessageNet's do; the
    messenger's slot 7 (the network clock, a float) returns `time` in st0 (real code)"""
    from mk import code_write
    mvt, _ = w.vtable(25, pops=IIDMAN_POPS)
    ivt, ibase = w.vtable(18, pops=IMSGR_POPS)
    man = w.heap.obj(0x20, {0: mvt})
    msgr = w.heap.obj(0x20, {0: ivt})
    return ['--ret-of', '%s=0x%08x' % (IDMAN, man), '--ret-of', '%s=0x%08x' % (MSGR, msgr),
            '--code', 'indirect:0x%08x=%s' % (ibase + 4 * 7, code_write(None, [], ret_float=time, this=True))]


def ecx(v):
    return ['--reg', 'ecx=0x%08x' % (v & 0xffffffff)]


def reg(r, v):
    return ['--reg', '%s=0x%08x' % (r, v & 0xffffffff)]
