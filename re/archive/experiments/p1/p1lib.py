r"""p1lib.py: helpers of package P1's hand-made emucheck worlds (docs/dll-rebuild/P1.md).

Harness lesson (KERNEL_ASSESSMENT.md section 6, "unknown COM pop counts"): a virtual call through a GENERATED
vftable goes to a random address whose callee-pop count emucheck cannot know (0 assumed).  A thiscall virtual with
arguments then leaves esp 4 * n bytes low on both sides, and every later [esp + x] read of the caller reads another
slot: the two builds, whose frames differ, then part ways (a false FAIL), or agree on garbage (a false PASS).  So
every object whose virtuals a function calls gets a hand-made vftable here whose slot i is the fixed stub address
VSTUB(base, i), and the slot's pop count is passed with --pop.
"""
import struct

# thiscall pops of the engine's vftable slots (Kernel.h): sVirtual 0 dtor(flags) 1 GetClassID 2 IsKindOf(id)
# 3 Message(msg, p1, p2); sAutoList 4 SweepSubObjects(finder, flags); sRuntimeInstance 5 Clone 6 GetRuntimeClass
# 7 Load(data, size) 8 GetData(what, size*); sRefTarget 9 Action(dt) 10 DeleteMe; sController 11 Reset 12 Stop
# 13 Assign(target, p34, p38); 14.. class specific (given by the caller)
ENGINE_POPS = [4, 0, 4, 12, 8, 0, 0, 8, 8, 4, 0, 0, 0, 12]
# sRuntimeClass: 0 dtor 1 GetClassID 2 IsKindOf 3 Message 4 SweepSubObjects 5 CreateInstance(list, id0, id1)
# 6 GetInfo 7 Load(inst, data, size) 8 GetData(inst, what, size*)
RUNTIMECLASS_POPS = [4, 0, 4, 12, 8, 12, 0, 12, 12]

d = lambda x: struct.pack('<I', x & 0xffffffff).hex()
f = lambda x: struct.pack('<f', x).hex()
b = lambda x: struct.pack('<B', x & 0xff).hex()


def engalloc(heapvar=0x50f00000, heap=0x51000000, fail_at=0):
    """(fail_at=N: the N-th call returns NULL; the call count is kept at heapvar + 4)"""
    if fail_at:
        cnt = heapvar + 4
        code = ('ff05' + d(cnt) + '833d' + d(cnt) + '%02x' % fail_at + '7503' + '31c0' + 'c3' +
                'a1' + d(heapvar) + '8b4c2404' + '8908' + '8d4c081f' + '83e1f0' + '890d' + d(heapvar) + '83c010' +
                'c3')
        return (['--code', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=' + code],
                [('%08x' % heapvar, d(heap) + d(0))])
    return _engalloc(heapvar, heap)


def _engalloc(heapvar, heap):
    """--code / --mem for EngAlloc(size, file, line) as a bump allocator (cdecl).  The size is stored in the
    16-byte block header, so it is compared as a written value: a stubbed EngAlloc whose cdecl arguments are
    popped later (`call edi` ... `add esp, 0x18`) is recorded with no arguments at all, and a wrong size would
    go unseen.  The block contents are generated memory (as uninitialised heap)."""
    code = ('a1' + d(heapvar) + '8b4c2404' + '8908' + '8d4c081f' + '83e1f0' + '890d' + d(heapvar) + '83c010' + 'c3')
    return (['--code', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=' + code],
            [('%08x' % heapvar, d(heap))])


def logger(name, nargs, slot, ret=None, pop=0):
    """--code for a callee that stores its first nargs stack arguments at slot, slot + 4, ... (compared as
    writes; --code callees are otherwise recorded without arguments) and returns ret (eax kept if None)."""
    code = ''
    for i in range(nargs):
        code += '8b4424%02x' % (4 + 4 * i) + 'a3' + d(slot + 4 * i)
    if ret is not None:
        code += 'b8' + d(ret)
    code += ('c2' + struct.pack('<H', pop).hex()) if pop else 'c3'
    return ['--code', '%s=%s' % (name, code)]


def appender(name, logvar, log, pop=0):
    """--code / --mem for a one-argument callee (EngFree) that appends its argument to the list at log (the
    write pointer at logvar): every call's argument is compared as a written value, in call order."""
    code = 'a1' + d(logvar) + '8b4c2404' + '8908' + '83c004' + 'a3' + d(logvar)
    code += ('c2' + struct.pack('<H', pop).hex()) if pop else 'c3'
    return ['--code', '%s=%s' % (name, code)], [('%08x' % logvar, d(log))]


def vstub(stubs, i):
    return stubs + 0x10 * i


def vtable(addr, stubs, pops):
    """--mem for a vftable at addr whose slot i is vstub(stubs, i); --pop for every slot with a pop."""
    mem = [('%08x' % addr, ''.join(d(vstub(stubs, i)) for i in range(len(pops))))]
    popargs = []
    for i, n in enumerate(pops):    # (0 too: a known 0 makes the call's argument count "sized", not unknown)
        popargs += ['--pop', '%08x=%d' % (vstub(stubs, i), n)]
    return mem, popargs


def memargs(mem):
    out = []
    for a, h in mem:
        out += ['--mem', '%s=%s' % (a, h)]
    return out
