r"""check_gwx_collision.py ORIGINAL NEW [--map NEW.map] [--json OUT]: TEMPORARY (GWX-DLL compatibility) check
of a from-source Kernel.dll for GWX's patched SH3Collisions.act (H.sie V16B1 "Collision Damages Fix",
docs/community-patches/INVENTORY.md hsie.collision_damage).  Remove together with build_kernel.py's
`gwx_collision` filler when our own SH3Collisions applies CollisionDamageFactor in
ColisionableObject::HitDamage.

The fix's cave (at sAmmoDamageInfo::GetDamage) scales the damage only when
  [esp+0x1c0] == 0x004d741f    the return address of sh3.exe's CGameSim::Action call m_818->Action(dt), i.e.
                               SH3ColManager::Action's own return slot (frames ColMgr 0xc4 + OnCollision 0xc0
                               + HitDamage 0x38 = 0x1bc = 0x1c0 - the cave's push)
  [esp+0x1ac] & 0xffff == 0xe8a0   ColMgr's entry - 0x14: an uninitialised local of SH3ColManager::Action.
                               It still holds what the scene loop's last o->Action(step) (sObject::Action,
                               entered at the same esp) left there: the return address of its child call,
                               `call [edx+24h]` at +0xbd, ret +0xc0 (0x1000e8a0 in the original)
(KERNEL_ASSESSMENT.md section 12 has the whole chain and the slot analysis.)  So for Kernel.dll:

  1. sObject::Action's child-loop call returns to an address ending in 0xe8a0 (the function at ....e7e0);
  2. sObject::Action's code equals the original's instruction by instruction (relocated operands and the
     rel32 call to ComposeTransform compared by name), and the return slot of every call lies at the same
     depth (the child call's at entry - 0x14): the stale slot is written exactly as in the original;
  3. the two out-of-line callees whose frames can reach the slot after the child loop, sRefTarget::DeleteMe
     (vftable slot 10, called at +0x110 with its return slot at entry - 0xc) and ComposeTransform (called
     before the loop; its stack shape, and its whole code with the call to MatrixProduct by name), equal the
     original's code, and DeleteMe's own return address into the slot does not end in 0xe8a0.
Reads both images as data (pefile + capstone); nothing is executed.  Exit 1 on a failure.
Library use: check(original, new, map) -> {'failures': [...], 'info': [...]}.
Pipeline role: core (TEMPORARY), called by build_kernel.py when it builds the GWX layout (the default).
"""
import argparse
import json
import os
import struct
import sys

ACTION = '?Action@sObject@@UAEXM@Z'
DELETEME = '?DeleteMe@sRefTarget@@UAEXXZ'
COMPOSE = '?ComposeTransform@@YAXAAUTransform3D@@00@Z'
MATRIX = '?MatrixProduct@@YAXAAY122M00@Z'     # ComposeTransform's callee (named for the code comparison)
VFT = '??_7sObject@@6B@'
CHILD_CALL = 0xbd          # `call dword ptr [edx+0x24]` in the children loop
CHILD_RET_LOW16 = 0xe8a0
CHILD_SLOT = -0x14         # its return slot, relative to sObject::Action's entry esp
# the original's addresses (Kernel.dll 1.4, the reports): function -> address (code up to its last ret)
ORIGINAL = {ACTION: 0x1000e7e0, DELETEME: 0x10001820, COMPOSE: 0x10001180, MATRIX: 0x1000a930}


class Img:
    def __init__(self, path):
        import capstone
        import pefile
        self.pe = pefile.PE(path, fast_load=False)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True
        self.relocs = set()
        for blk in getattr(self.pe, 'DIRECTORY_ENTRY_BASERELOC', []):
            for e in blk.entries:
                if e.type == 3:
                    self.relocs.add(self.base + e.rva)
        self.exports = {}
        if hasattr(self.pe, 'DIRECTORY_ENTRY_EXPORT'):
            for e in self.pe.DIRECTORY_ENTRY_EXPORT.symbols:
                if e.name:
                    self.exports[e.name.decode()] = self.base + e.address

    def read(self, va, n):
        return self.pe.get_data(va - self.base, n)

    def dword(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]

    def function(self, va, limit=0x400):
        """instructions from va to the last ret reachable (linear; stops at the first int3 after a ret)"""
        out = []
        data = self.read(va, limit)
        last_ret = None
        for i in self.md.disasm(data, va):
            if i.mnemonic == 'int3' and last_ret is not None:
                break
            out.append(i)
            if i.mnemonic == 'ret':
                last_ret = len(out)
        return out[:last_ret] if last_ret else out


def read_map(path):
    names = {}
    with open(path, encoding='latin1') as f:
        for ln in f:
            p = ln.split()
            if len(p) >= 3 and ':' in p[0] and len(p[2]) == 8:
                try:
                    names.setdefault(p[1], int(p[2], 16))
                except ValueError:
                    pass
    return names


def same_code(o, oi, n, ni, o_names, n_names):
    """[] if the instruction lists are the same code; relocated fields and rel32 call targets by name."""
    diffs = []
    if len(oi) != len(ni):
        return ['%d instructions, original %d' % (len(ni), len(oi))]
    o0, n0 = oi[0].address, ni[0].address
    for a, b in zip(oi, ni):
        if a.size != b.size or a.mnemonic != b.mnemonic or a.address - o0 != b.address - n0:
            diffs.append('+%#x: %s %s / original %s %s' % (b.address - n0, b.mnemonic, b.op_str, a.mnemonic, a.op_str))
            continue
        ab, bb = bytearray(a.bytes), bytearray(b.bytes)
        for k in range(a.size):
            if any(a.address + k - j in o.relocs for j in range(4)):
                ab[k] = 0
            if any(b.address + k - j in n.relocs for j in range(4)):
                bb[k] = 0
        if a.mnemonic in ('call', 'jmp') and a.bytes[0] in (0xe8, 0xe9):
            ta, tb = a.operands[0].imm, b.operands[0].imm
            inside = o0 <= ta < oi[-1].address + oi[-1].size
            if inside:
                if ta - o0 != tb - n0:
                    diffs.append('+%#x: branch to +%#x / original +%#x' % (b.address - n0, tb - n0, ta - o0))
            elif o_names.get(ta) is None or o_names.get(ta) != n_names.get(tb):
                diffs.append('+%#x: call %s / original %s' % (b.address - n0, n_names.get(tb, hex(tb)),
                                                                o_names.get(ta, hex(ta))))
            continue
        if bytes(ab) != bytes(bb):
            diffs.append('+%#x: %s %s / original %s %s' % (b.address - n0, b.mnemonic, b.op_str, a.mnemonic, a.op_str))
    return diffs


def stack_shape(insns):
    """[(offset, push/pop/call/ret/esp arithmetic)]: what a function writes on the stack, and where"""
    o0 = insns[0].address
    return [(i.address - o0, 'call rel32' if i.bytes[0] == 0xe8 else ('%s %s' % (i.mnemonic, i.op_str)).strip())
            for i in insns
            if i.mnemonic in ('push', 'pop', 'call', 'ret') or i.op_str.startswith('esp,')]


def call_slots(img, insns):
    """{offset of a call: its return slot relative to the entry esp}: a walk over the instructions with
    every branch followed (sObject::Action: pushes / pops only; its calls are thiscall virtuals, which pop
    the argument pushes since the previous call, or the register-argument ComposeTransform)."""
    from capstone import x86
    by = {i.address: i for i in insns}
    entry = insns[0].address
    saves = {x86.X86_REG_EBX, x86.X86_REG_EBP, x86.X86_REG_ESI, x86.X86_REG_EDI}
    slots, seen, bad = {}, {}, []
    work = [(entry, 0, 0, frozenset())]
    while work:
        va, d, pend, written = work.pop()
        while va in by:
            if va in seen:
                if seen[va] != d:
                    bad.append(va - entry)
                break
            seen[va] = d
            i = by[va]
            m = i.mnemonic
            if m == 'push':
                op = i.operands[0]
                if not (op.type == x86.X86_OP_REG and op.reg in saves and op.reg not in written):
                    pend += 1
                d -= 4
            elif m == 'pop':
                d += 4
            elif m == 'call':
                slots[va - entry] = d - 4
                d += 4 * pend if i.bytes[0] == 0xff else 0
                pend = 0
            elif m == 'ret':
                if d:
                    bad.append(va - entry)
                break
            elif m == 'jmp':
                va = i.operands[0].imm
                continue
            elif m.startswith('j'):
                work.append((i.operands[0].imm, d, pend, written))
            if m != 'push':
                for r in i.regs_access()[1]:
                    written = written | {r}
            va += i.size
    return slots, bad


def check(original, new, new_map=None):
    new_map = new_map or os.path.splitext(new)[0] + '.map'
    failures, info = [], []
    o, n = Img(original), Img(new)
    names = read_map(new_map)
    n_names = {v: k for k, v in names.items()}
    o_names = {v: k for k, v in ORIGINAL.items()}
    for k in (ACTION, DELETEME, COMPOSE, MATRIX):
        if k not in names:
            failures.append('%s not in the map' % k)
    if failures:
        return {'failures': failures, 'info': info}
    act = names[ACTION]
    ret = act + CHILD_CALL + 3
    info.append('sObject::Action at 0x%08x, child-loop return 0x%08x (original 0x%08x)'
                % (act, ret, ORIGINAL[ACTION] + CHILD_CALL + 3))
    if n.read(act + CHILD_CALL, 3) != b'\xff\x52\x24':
        failures.append('sObject::Action +%#x is not call [edx+0x24]' % CHILD_CALL)
    if ret & 0xffff != CHILD_RET_LOW16:
        failures.append('child-loop return address 0x%08x does not end in %04x' % (ret, CHILD_RET_LOW16))
    for k in (ACTION, DELETEME, COMPOSE):
        oi = o.function(ORIGINAL[k])
        ni = n.function(names[k])
        d = same_code(o, oi, n, ni, o_names, n_names)
        if d:
            failures.append('%s differs from the original: %s' % (k, '; '.join(d[:4])))
        else:
            info.append('%s: %d instructions, the original\'s code' % (k, len(ni)))
    # ComposeTransform: for the slot only its stack shape matters (its pushes land in the slot region before
    # the child loop overwrites it); reported separately.  Its whole code is compared above as well: since
    # 2026-11-21 (kcompose, KERNEL_ASSESSMENT.md section 13) the functional build emits the original's
    # out-of-line copy instruction for instruction, x87 summation order included.
    so, sn = stack_shape(o.function(ORIGINAL[COMPOSE])), stack_shape(n.function(names[COMPOSE]))
    if so != sn:
        failures.append('ComposeTransform stack shape %s / original %s' % (sn, so))
    else:
        info.append('ComposeTransform: the original\'s stack shape (%s)' % ', '.join('+%#x %s' % x for x in sn))
    os_, ob = call_slots(o, o.function(ORIGINAL[ACTION]))
    ns, nb = call_slots(n, n.function(act))
    if ob or nb:
        failures.append('stack walk inconsistent at %s / %s' % (nb, ob))
    if ns != os_:
        failures.append('call depths differ: %s / original %s' % (ns, os_))
    if ns.get(CHILD_CALL) != CHILD_SLOT:
        failures.append('child-loop return slot at entry%+#x, expected %+#x' % (ns.get(CHILD_CALL, 0), CHILD_SLOT))
    info.append('return slots (entry-relative): ' + ', '.join('+%#x: %#x' % (c, -s) for c, s in sorted(ns.items())))
    # the vftable's slot 10 (DeleteMe) and DeleteMe's own return address into the slot
    vft = n.exports.get(VFT) or names.get(VFT)
    if vft is None or n.dword(vft + 0x28) != names[DELETEME]:
        failures.append('sObject vftable slot 10 is not sRefTarget::DeleteMe')
    dm = n.function(names[DELETEME])
    dret = [i.address + i.size for i in dm if i.mnemonic == 'call']
    if any(r & 0xffff == CHILD_RET_LOW16 for r in dret):
        failures.append('DeleteMe\'s return address ends in %04x' % CHILD_RET_LOW16)
    return {'failures': failures, 'info': info}


def print_result(res, out=sys.stdout):
    out.write('gwx collision check (TEMPORARY): %s\n' % ('FAIL' if res['failures'] else 'PASS'))
    for x in res['info']:
        out.write('  ' + x + '\n')
    for x in res['failures']:
        out.write('  FAIL ' + x + '\n')


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('original')
    ap.add_argument('new')
    ap.add_argument('--map')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    res = check(a.original, a.new, a.map)
    print_result(res)
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(res, f, indent=1)
    return 1 if res['failures'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
