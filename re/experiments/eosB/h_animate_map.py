"""p4emu harness (eosB fork A): SEnvMgr::Animate 0x1000d8c0 as P4's h_animate.py (run unchanged, read only), plus a
real ship list at m_pRoot+0x79C, which P4 left empty ("the fast-generator walk not run"): EnvShipList {+0 items,
+4 count, +0x20 a VC7.1 std::multimap<int, T *> {+0 allocator, +4 head, +8 size}} with 0..4 ships (key =
ship+0xC8 << 16 | ship+0xC4) and a map of up to 6 nodes (a right-leaning chain in key order: left, parent, right,
key +0xC, value +0x10, colour +0x14, isnil +0x15) whose keys hit, miss or repeat the ships' keys and whose values'
+0x14 field is 0 or 1 (m_bGenActive both ways).  m_fGenTimer (+0x3F8?) is not set here: dt 0..400 of P4's
harness takes `dt + timer > 10` both ways."""
import os
import random
import runpy
import struct

_H = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'p4', 'h_animate.py'))


def case(seed, case, regs, args, opts, mem):
    _H['case'](seed, case, regs, args, opts, mem)
    rng = random.Random(seed * 7907 + case + 17)
    this = regs['ecx']
    root = struct.unpack('<I', mem.ovl[this + 0x394])[0] if (this + 0x394) in getattr(mem, 'ovl', {}) else None
    if not root:
        return
    nships = rng.randint(0, 4)
    keys = []
    items = mem.alloc(4 * max(nships, 1), fill=0)
    for k in range(nships):
        s = mem.alloc(0xd0, fill=0)
        hi, lo = rng.randint(0, 3), rng.randint(0, 3)
        mem.i(s + 0xc4, lo)
        mem.i(s + 0xc8, hi)
        keys.append(hi << 16 | lo)
        mem.i(items + 4 * k, s)
    nk = sorted(rng.choice(keys + [rng.randint(0, 3) << 16 | rng.randint(0, 3)]) if keys and rng.random() < 0.7
                else rng.randint(0, 3) << 16 | rng.randint(0, 3) for _ in range(rng.randint(0, 6)))
    lst = mem.alloc(0x40, fill=0)
    head = mem.alloc(0x20, fill=0)
    nodes = [mem.alloc(0x20, fill=0) for _ in nk]
    mem.i(lst, items, nships)
    mem.i(lst + 0x20, 0, head, len(nk))
    n = len(nodes)
    mem.raw(head, struct.pack('<IIIiIBB', nodes[0] if n else head, nodes[0] if n else head,
                              nodes[-1] if n else head, 0, 0, 1, 1))
    for i, nd in enumerate(nodes):
        val = mem.alloc(0x20, fill=0)
        mem.i(val + 0x14, rng.randint(0, 1))
        mem.raw(nd, struct.pack('<IIIiIBB', head, nodes[i - 1] if i else head, nodes[i + 1] if i + 1 < n else head,
                                nk[i], val, 0, 0))
    mem.i(root + 0x79c, lst)
