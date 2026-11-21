"""TEMPORARY (GWX-DLL compatibility): emulation of OUR community-patch sh3.exe's scene step around
`m_818->Action(dt)` (CGameSim::Action -> cp::gwx::SceneActionCall -> the kept `call [eax+24h]` at 0x4d741c ->
`jmp cp_gwx_SceneActionBack` -> back into CGameSim::Action), docs/dll-rebuild/KERNEL_ASSESSMENT.md section 12.

Our own built exe (build_cp.py output: CP_EXE_DIR, default E:\\SH3\\build\\cp_mod_msaa2; nothing original is
executed) is mapped into unicorn and run from the scene loop (`mov ecx, [esi+0x814]`) to the instruction
after the wrapper call, with a fake CGameSim (esi), two fake scene objects in the m_814 sibling list and a
fake collision manager (m_818).  Their Action (vftable slot 9) is a hook that records esp, [esp], [esp+4],
ecx, eax and returns like a thiscall `ret 4`; the scene objects leave a mark at their entry - 0x14 (what
sObject::Action's child call leaves there).  Asserted, as in GWX's exe (both calls at one esp):
  * the manager is entered at the scene objects' entry esp, [entry] = 0x4d741f, [entry+4] = dt,
    ecx = m_818, eax = its vftable;
  * the stale slot [entry - 0x14] (GWX's SH3Collisions' [esp+0x1ac]) holds the LAST scene object's mark;
  * back in CGameSim::Action: esp as before, ebx / esi / ebp unchanged (edi is the loop's own `next`).
(With the wrapper of before 2026-11-21, CP_EXE_DIR=build\\cp_mod_msaa1, the manager is entered 0x14 deeper and
the test fails.)
Skipped when the build or unicorn is missing.  Remove with CPGwxSceneAction.cpp.
"""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

CP_DIR = os.environ.get('CP_EXE_DIR', r'E:\SH3\build\cp_mod_msaa2')
RET_ADDR = 0x4d741f
ACTION = '?Action@CGameSim@@UAEXM@Z'
WRAPPER = '?SceneActionCall@gwx@cp@@YAXPAXM@Z'

try:
    import unicorn
    from unicorn import x86_const as X
except ImportError:          # pragma: no cover
    unicorn = None


def _map(path):
    out = {}
    for ln in open(path, encoding='latin1'):
        p = ln.split()
        if len(p) >= 3 and ':' in p[0] and len(p[2]) == 8:
            try:
                out.setdefault(p[1], int(p[2], 16))
            except ValueError:
                pass
    return out


@unittest.skipUnless(unicorn is not None and os.path.exists(os.path.join(CP_DIR, 'sh3.exe')),
                     'unicorn or the CP build missing')
class SceneActionEmu(unittest.TestCase):
    def test_manager_at_loop_depth(self):
        import capstone
        import pefile
        exe = os.path.join(CP_DIR, 'sh3.exe')
        pe = pefile.PE(exe)
        base = pe.OPTIONAL_HEADER.ImageBase
        names = _map(os.path.join(CP_DIR, 'sh3.map'))
        fva, wva = names[ACTION], names[WRAPPER]
        # the loop start and the instruction after the wrapper call, found in the code
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        ins = list(md.disasm(pe.get_data(fva - base, 0x1000), fva))
        start = [i.address for i in ins if i.mnemonic == 'mov' and i.op_str == 'ecx, dword ptr [esi + 0x814]']
        after = [i.address + i.size for i in ins if i.mnemonic == 'call' and i.op_str == hex(wva)]
        self.assertEqual(len(after), 1)
        start = [a for a in start if a < after[0]][-1]
        k = next(x for x, i in enumerate(ins) if i.address == after[0])
        self.assertEqual((ins[k].mnemonic, ins[k].op_str), ('add', 'esp, 8'))
        stop = ins[k].address + ins[k].size                                      # past `add esp, 8`

        uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
        size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
        uc.mem_map(base, size)
        for s in pe.sections:
            uc.mem_write(base + s.VirtualAddress, s.get_data())
        heap, stack, hooks = 0x20000000, 0x30000000, 0x40000000
        for a in (heap, stack, hooks):
            uc.mem_map(a, 0x10000)
        uc.mem_write(hooks, b'\xc3' * 0x100)
        LOOP_HOOK, MGR_HOOK = hooks + 0x10, hooks + 0x20
        sim, root, o1, o2, mgr = heap, heap + 0x1000, heap + 0x2000, heap + 0x3000, heap + 0x4000
        vft_loop, vft_mgr = heap + 0x5000, heap + 0x5100
        w32 = lambda a, v: uc.mem_write(a, struct.pack('<I', v))   # noqa: E731
        w32(sim + 0x814, root)
        w32(sim + 0x818, mgr)
        w32(root + 0x34, o1)
        for o, nxt in ((o1, o2), (o2, 0)):
            w32(o, vft_loop)
            w32(o + 0x34, nxt)
        w32(mgr, vft_mgr)
        w32(vft_loop + 0x24, LOOP_HOOK)
        w32(vft_mgr + 0x24, MGR_HOOK)
        dt = struct.unpack('<I', struct.pack('<f', 0.5))[0]
        regs = {X.UC_X86_REG_EBX: 0x11111111, X.UC_X86_REG_ESI: sim, X.UC_X86_REG_EDI: 0x33333333,
                X.UC_X86_REG_EBP: dt}
        for r, v in regs.items():
            uc.reg_write(r, v)
        esp0 = stack + 0x8000
        uc.reg_write(X.UC_X86_REG_ESP, esp0)
        seen = []

        def rd(a):
            return struct.unpack('<I', uc.mem_read(a, 4))[0]

        def hook(uc_, addr, size_, user):
            if addr not in (LOOP_HOOK, MGR_HOOK):
                return
            esp = uc_.reg_read(X.UC_X86_REG_ESP)
            seen.append({'who': 'loop' if addr == LOOP_HOOK else 'mgr', 'esp': esp, 'ret': rd(esp),
                         'dt': rd(esp + 4), 'ecx': uc_.reg_read(X.UC_X86_REG_ECX),
                         'eax': uc_.reg_read(X.UC_X86_REG_EAX), 'stale': rd(esp - 0x14)})
            if addr == LOOP_HOOK:
                w32(esp - 0x14, 0x1000e8a0 + len(seen))     # a mark per object: the last one must be seen
            else:
                for r in (X.UC_X86_REG_EAX, X.UC_X86_REG_ECX, X.UC_X86_REG_EDX):
                    uc_.reg_write(r, 0xdeadbeef)
            ret = rd(esp)
            uc_.reg_write(X.UC_X86_REG_ESP, esp + 8)        # thiscall ret 4
            uc_.reg_write(X.UC_X86_REG_EIP, ret)
        uc.hook_add(unicorn.UC_HOOK_CODE, hook, begin=hooks, end=hooks + 0xff)
        uc.emu_start(start, stop, count=10000)

        self.assertEqual([s['who'] for s in seen], ['loop', 'loop', 'mgr'], seen)
        l1, l2, m = seen
        self.assertEqual(l1['esp'], l2['esp'])
        self.assertEqual(m['esp'], l2['esp'], 'manager entered at %#x, scene objects at %#x' % (m['esp'], l2['esp']))
        self.assertEqual(m['ret'], RET_ADDR)
        self.assertEqual(m['dt'], dt)
        self.assertEqual((m['ecx'], m['eax']), (mgr, vft_mgr))
        self.assertEqual(m['stale'], 0x1000e8a0 + 2, 'stale slot %#x' % m['stale'])
        self.assertEqual(uc.reg_read(X.UC_X86_REG_ESP), esp0)
        for r, v in regs.items():
            if r != X.UC_X86_REG_EDI:                       # (the loop itself keeps `next` in edi)
                self.assertEqual(uc.reg_read(r), v)
        self.assertEqual(uc.reg_read(X.UC_X86_REG_EIP), stop)


if __name__ == '__main__':
    unittest.main()
