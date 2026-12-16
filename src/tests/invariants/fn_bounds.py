r"""fn_bounds.py: realistic bounds on the generated inputs of the emulator differentials (run_fn_dll.py, run_fn_sim.py,
Stability/run_t7_fixa.py; round 3).

emucheck's generated memory holds dwords that are pointers and floats in +-[0.125, 8) at once (0x3e......-0x40......,
0xbe......-0xc0......): read as a loop count, a list's next pointer, an index or a length they make the function loop
for billions of iterations, and both sides ran into the instruction limit ("both timed out": only a prefix compared).
A case's `bounds` put realistic values at those places, each with its evidence from the original next to it:

    bounds=[(PATH, GEN), ...]

PATH = (base,): the register or stack argument itself; (base, off, ..., off): base 'ecx' / 'eax' / ... (the input register), 'argN' (the N-th stack argument) or an
address; every offset but the last is followed as a pointer (the dword there: the case's overlay, or the generated
memory of that input), the last one gives the place.  GEN(k, rng, put) -> bytes (or None: leave it), with
put(address, bytes) for the extra memory a generator builds (list nodes; put(('ret', callee), value): what a stubbed
callee returns); a dict {offset: bytes} sets several members
at once (values that depend on each other).  The generators: I (ints), F (floats),
chain (a linked list), array (a pointer to n elements), const.  The first inputs take a generator's `edges`
(the ends of the realistic range and just past them, where the original handles them), the rest are drawn at random
from the range.
"""
import random
import struct

import emucheck

NODES = 0x32000000          # list nodes / arrays a bound builds (generated memory, one page each; no generated pointer
                            # points there: pval's are 0x3e......-0x40......, 0xbe......-0xc0......)


def node(j):
    return NODES + j * 0x1000


def _dword(case, ov, addr, fill='mixed'):
    page = addr & ~(emucheck.PAGE - 1)
    keep = dict(emucheck.OVERLAYS)
    emucheck.OVERLAYS.clear()
    emucheck.OVERLAYS.update(ov)        # (bytes the case overlays inside this page)
    try:
        data = emucheck.page_content(1, case, page, fill)
    finally:
        emucheck.OVERLAYS.clear()
        emucheck.OVERLAYS.update(keep)
    return struct.unpack_from('<I', (data + _dword_next(case, ov, page, fill))[addr - page:addr - page + 4])[0] \
        if addr - page > emucheck.PAGE - 4 else struct.unpack_from('<I', data, addr - page)[0]


def _dword_next(case, ov, page, fill):
    keep = dict(emucheck.OVERLAYS)
    emucheck.OVERLAYS.clear()
    emucheck.OVERLAYS.update(ov)
    try:
        return emucheck.page_content(1, case, page + emucheck.PAGE, fill)[:4]
    finally:
        emucheck.OVERLAYS.clear()
        emucheck.OVERLAYS.update(keep)


def where(case, regs, args, ov, path):
    base = path[0]
    a = regs[base] if isinstance(base, str) and not base.startswith('arg') else \
        args[int(base[3:])] if isinstance(base, str) else base
    for o in path[1:-1]:
        a = _dword(case, ov, (a + o) & 0xffffffff)
    return (a + path[-1]) & 0xffffffff


def _pick(k, rng, edges, draw):
    return edges[k] if k < len(edges) else draw(rng)


def I(lo, hi, edges=(), size=4):
    """an int in [lo, hi]; edges: the first inputs' values"""
    fmt = {1: '<B', 2: '<H', 4: '<I'}[size]
    return lambda k, rng, put: struct.pack(fmt, _pick(k, rng, edges, lambda r: r.randint(lo, hi)) &
                                           ((1 << 8 * size) - 1))


def F(lo, hi, edges=()):
    """a float in [lo, hi]"""
    return lambda k, rng, put: struct.pack('<f', _pick(k, rng, edges, lambda r: r.uniform(lo, hi)))


def const(b):
    return lambda k, rng, put: b


def chain(next_off, lengths, fields=(), first=0):
    """a pointer to a null-terminated list: lengths[k % len] nodes (generated memory at node(first + ...)), each
    node's next pointer at next_off; fields [(offset, GEN)] set in every node"""
    def gen(k, rng, put):
        n = lengths[k % len(lengths)]
        nodes = [node(first + 64 * k % 4096 + j) for j in range(n)]
        for j, a in enumerate(nodes):
            put(a + next_off, struct.pack('<I', nodes[j + 1] if j + 1 < n else 0))
            for o, g in fields:
                b = g(k * 16 + j, rng, put)
                if b is not None:
                    put(a + o, b)
        return struct.pack('<I', nodes[0] if nodes else 0)
    return gen


def array(n, elem, first=0, count_at=None):
    """a pointer to an array of n elements (n: an int or GEN-like lengths sequence by k), elem(k, j, rng) -> bytes"""
    def gen(k, rng, put):
        m = n[k % len(n)] if isinstance(n, (list, tuple)) else n
        a = node(first + 64 * k % 4096)
        put(a, b''.join(elem(k, j, rng) for j in range(m)))
        return struct.pack('<I', a)
    return gen


def apply(cases, bounds, seed=1):
    """the cases [(regs, args, ov, ...)] with the bounds' bytes added to each overlay (a new list)"""
    out = []
    for k, c in enumerate(cases):
        regs, args, ov = c[0], c[1], dict(c[2] or {})
        rets = dict(c[3]) if len(c) > 3 else {}
        rng = random.Random(seed * 99991 + k)
        regs, args = dict(regs), list(args)
        for path, gen in bounds:
            def put(at, b, ov=ov):
                if isinstance(at, tuple):       # ('ret', callee name): a stubbed callee's eax (emucheck RET_OF)
                    rets[at[1]] = b
                else:
                    ov[at] = b
            if len(path) == 1:      # (a register or stack argument itself)
                b = gen(k, rng, put)
                if b is not None:
                    v = struct.unpack('<I', b[:4].ljust(4, b'\0'))[0]
                    if path[0].startswith('arg'):
                        args[int(path[0][3:])] = v
                    else:
                        regs[path[0]] = v
                continue
            a = where(k, regs, args, ov, path)
            b = gen(k, rng, put)
            if isinstance(b, dict):     # (several members: {offset from the place: bytes})
                for o, x in b.items():
                    ov[(a + o) & 0xffffffff] = x
            elif b is not None:
                ov[a] = b
        out.append((regs, args, ov) + ((rets,) + tuple(c[4:]) if rets or len(c) > 3 else ()))
    return out
