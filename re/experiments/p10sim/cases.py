"""cases.py: the P10 evidence runs (docs/dll-rebuild/P10.md), {function: [ec.py option list, ...]}, run by
runcases.py (each run at fpcw 0x027f and 0x007f unless it contains 'nofp').  Hand-made inputs come from mk.py;
fixed memory lives at 0x2000xxxx (outside the generated pointer ranges).

The byte-stream helpers of SimNetEx / SimNet / SimMessages (SimSerInt, SimReadInt, ...) are LTCG statics whose
register conventions differ between the original and our link; every caller's run executes them for real on
both sides (FOLLOW), so a caller is compared by what reaches the stream and the objects, not by the helper's
convention.  The helpers themselves are compared with ec.py --regmap / --esp-delta."""
import os
import sys

sys.path.insert(0, os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools')))
from mk import mem, args, k, Heap, pack  # noqa: E402,F401
import w10  # noqa: E402

# our Kernel.dll (pops of the Kernel classes' fake vftables): P10_KERNEL, else build_all_dlls' OUT\kernel
w10.KERNEL = os.environ.get('P10_KERNEL') or os.path.normpath(os.path.join(
    os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'build', 'p10', 'b0', 'kernel', 'Kernel.dll'))

CASES = {}

S = 0x20000000          # the hand-made CMsgStream
BUF = 0x3f100000        # its buffer: generated memory (the same bytes on both sides)


# functions with no x87 instruction of their own on either side (the doubles their followed stream helpers
# copy are loads / stores, which the precision control does not round): one precision only
NOFP = {'10015900', '10016950', '100193b0', '1001a220', '1001e410', '10023950', '10024300', '10024450',
        '10024510', '10024580', '100245e0', '10024630', '10024670', '100246d0', '10025400', '10025560', '10025730',
        '10025890', '10025940', '10025980', '10025af0', '10025b50', '10025bc0', '10025c00', '10025cd0',
        '10025d10', '10025d50', '10025ea0', '10026030', '10026160', '100262b0', '10026300', '10026340',
        '10026390', '100266e0', '10026830', '10026900', '10026970', '100269e0', '100275d0', '10027800',
        '10027ad0', '10027b80', '10029c60', '1002cf70', '1002d010', '1002d440', '1002d4f0', '1002d5e0'}


def add(func, *runs):
    """runs of FUNC (24 cases each unless the run says --cases)"""
    CASES.setdefault(func, []).extend(list(r) + ([] if '--cases' in r else ['--cases', '24']) +
                                      ([] if '--max-insns' in r else ['--max-insns', '100000']) +
                                      (['nofp'] if (func in NOFP or '--nan-rate' in r) and 'nofp' not in r else [])
                                      for r in runs)
    # (the NaN-filled runs at 53-bit only: which way a NaN compare goes does not depend on the precision)


def stream(writing, error=0, size=0x1000, pos=8, at=S, buf=BUF):
    """CMsgStream: +4 buffer, +8 size, +0xc pos, +0x10 writing, +0x18 error"""
    return mem(at, 0, buf, size, pos, bytes([writing, 0, 0, 0]), 0, bytes([error, 0, 0, 0]))


# every stream variant: read / write, enough room, room for a few bytes only (the overflow branch in the
# middle of a Serialize), the error flag already set
STREAMS = [(0, 0, 0x1000), (1, 0, 0x1000), (0, 0, 8 + 10), (1, 0, 8 + 10), (0, 1, 0x1000), (1, 1, 0x1000),
           (0, 0, 8 + 3), (1, 0, 8 + 5),
           (0, 0, 8), (1, 0, 8), (0, 0, 8 + 1), (1, 0, 8 + 7)]     # (P10 coverage: no room at all / one byte)

HELPERS = ['?SimSerByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z', '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z',
           '?SimReadByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z', '?SimWriteByte@@YA_NPAUCMsgStream@MsgNet@@E@Z',
           '?SimSerInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z', '?SimWriteFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z',
           '?SimReadFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z', '?SimPutIntV@@YA_NPAUCMsgStream@MsgNet@@I@Z',
           '?SimPutDouble@@YAXPAE_K@Z', '?SimSerDouble@@YA_NPAUCMsgStream@MsgNet@@PAN@Z',
           '?SimSerShort@@YA_NPAUCMsgStream@MsgNet@@PAG@Z', '?SimBlockBegin@@YAIPAUCMsgStream@MsgNet@@@Z',
           '?SimBlockEnd@@YAIPAUCMsgStream@MsgNet@@I@Z']
# the original's out-of-line SimWriteInt (0x100255b0, no report binding: LTCG inlined our copy, and our
# folded copy is SimPutIntV's code)
FOLLOW = ['--followmap', '100255b0=?SimWriteInt@@YA_NPAUCMsgStream@MsgNet@@I@Z']
for h in HELPERS:
    FOLLOW += ['--follow', h]
# SimNet's pose / link / position helpers (DIFF themselves: tested alone below, followed in their callers)
SERHELP = ['?SimSerPos@@YAXPAUCMsgStream@MsgNet@@PAVCSimNetCtl@@PAM_N@Z',
           '?SimSerPose@@YAXPAVCSimNetCtl@@PAVCSimController@@PAUCMsgStream@MsgNet@@@Z',
           '?SimSerLink@@YAXPAUCMsgStream@MsgNet@@PAVCSimController@@@Z',
           '?SimSerShipRec@@YAXPAUCMsgStream@MsgNet@@PAVunit_Ship@@H@Z']
FOLLOW2 = list(FOLLOW)
for h in SERHELP:
    FOLLOW2 += ['--follow', h]
# Kernel calls whose OUTPUT the serializers write to the stream: a stub writes nothing, so the stream would
# carry each side's uninitialised stack (frame layout) - real code that writes fixed values instead
from mk import code_write  # noqa: E402
KCODE = ['--code', 'imp:kernel.dll!?ToRadAngles@Transform3D@@QAEXAAY02MW4AxisMode@@@Z=' +
         code_write(0, [0.25, -1.5, 3.0], pop=8)]
FOLLOW2 += KCODE
# Kernel's ~sAutoList (thiscall): unlinks the node (+8 the pointer to it set to +4 the next; the next's +8 to
# that pointer) - deleting an order (its deleting destructor executed) then leaves the commander's list
UNLINK = ['--code', 'imp:kernel.dll!??1sAutoList@@UAE@XZ=8b410885c0740c8b5104891085d27403894208c3']
DEL_ORDERS = list(UNLINK)
for _o in ('Go', 'Pos', 'Turn', 'Wait', 'Zig'):
    DEL_ORDERS += ['--follow', '??_ECAIShip%s@@UAEPAXI@Z' % _o]


def ser_runs(func, follow=FOLLOW2, extra=(), streams=STREAMS):
    """a Serialize / SerializeState(CMsgStream *): this = generated, the stream as its argument"""
    for w, e, sz in streams:
        add(func, stream(w, e, sz) + args(k(S)) + list(follow) + list(extra))


# ---------------------------------------------------------------- the stream helpers themselves
def helper_runs(func, regs, extra=()):
    for w, e, sz in STREAMS:
        add(func, stream(w, e, sz) + regs + list(extra))


# SimReadInt: original stream eax, destination ecx; ours stream ecx, destination esi
helper_runs('10024580', ['--reg', 'eax=0x%08x' % S, '--regmap', 'ecx=eax', '--regmap', 'esi=ecx'])
# SimPutIntV: original stream ecx, value on the stack (ret 4); ours stream ecx, value edx (ret)
helper_runs('100245e0', ['--reg', 'ecx=0x%08x' % S, '--regmap', 'edx=arg0', '--esp-delta', '4'])
# SimReadByte / SimWriteByte: stream eax, argument on the stack; the original pops it (ret 4), ours not
helper_runs('10024630', ['--reg', 'eax=0x%08x' % S, '--esp-delta', '4'])
helper_runs('10024670', ['--reg', 'eax=0x%08x' % S, '--esp-delta', '4'])
# SimSerInt: original stream eax, pointer ecx; ours stream ecx, pointer eax (its SimReadInt tail executed)
helper_runs('10024450', ['--reg', 'eax=0x%08x' % S, '--regmap', 'ecx=eax', '--regmap', 'eax=ecx',
                         '--follow', '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z'])
# SimWriteFloats: original stream ecx, floats ebx, count edi; ours stream ecx, floats on the stack, count edi
for n in (0, 1, 3):
    helper_runs('100244b0', ['--reg', 'ecx=0x%08x' % S, '--reg', 'edi=%d' % n, '--regmap', 'arg0=ebx'])
# SimReadFloats: original stream ecx, floats eax, count edi; ours stream esi, floats ecx, count on the stack
for n in (0, 1, 3):
    helper_runs('10024510', ['--reg', 'ecx=0x%08x' % S, '--reg', 'edi=%d' % n, '--regmap', 'esi=ecx',
                             '--regmap', 'ecx=eax', '--regmap', 'arg0=edi'])
# SimPutDouble: destination eax, the double on the stack (same convention)
add('10025560', [])
# SimSerDouble: stream esi, pointer eax (same convention); SimPutDouble executed.  The stream buffer holds
# signalling-NaN patterns in some cases (see P10.md: the read path's x87 copy)
for w, e, sz in STREAMS:
    add('100254e0', stream(w, e, sz) + ['--reg', 'esi=0x%08x' % S, '--follow', '?SimPutDouble@@YAXPAE_K@Z'])
SNAN = pack(0x00000001, 0x7ff00000, 0x00000001, 0x7ff00000, 0x00000001, 0x7ff00000)
for w in (0, 1):
    add('100254e0', stream(w, 0, 0x1000, 0, buf=0x20001000) + ['--mem', '20001000=' + SNAN.hex(),
        '--reg', 'esi=0x%08x' % S, '--reg', 'eax=0x20001008', '--follow', '?SimPutDouble@@YAXPAE_K@Z'])
# SimBlockEnd (the block length patch-up)
for w, e, sz in STREAMS:
    add('1002d440', stream(w, e, sz) + args(k(S), 'i:0:8'))

# ---------------------------------------------------------------- Serialize members of the messages
for f in ['10025890', '10025940', '10025bc0', '10025cd0', '10025d50', '10025ea0', '10026300',
          # the eight Serialize bodies P10 wrote (placeholders before; unannotated in the reports until then)
          '10025980', '10025af0', '10025b50', '10025c00', '10026030', '10026160', '100262b0', '10026390']:
    ser_runs(f)
    ser_runs(f, extra=['--nan-rate', '0.2'], streams=STREAMS[:2])
# sShipCmdMsg's count byte (+0x44 of the message: +0x40 of its IMessage `this`) and sCannonFireMsg's mask
# (+0x41 / +0x3d): every count 0..8 and negative, masks with low / high / sign bits
for cnt in (0, 1, 3, 8, 0x80):
    for w_ in (0, 1):
        add('10025980', stream(w_) + mem(0x3f600040, bytes([cnt])) + ['--reg', 'ecx=0x3f600000'] + args(k(S)) +
            list(FOLLOW2))
for msk in (0, 1, 2, 0x81, 0x7f, 0xff, 0x40):
    for w_ in (0, 1):
        add('10025c00', stream(w_) + mem(0x3f60003c, bytes([msk & 1, msk])) + ['--reg', 'ecx=0x3f600000'] +
            args(k(S)) + list(FOLLOW2))

# ---------------------------------------------------------------- the net controllers
# A CSimNetCtl (Sim.h): sController at +0, IBaseObject +0x40, IMessage +0x44, ISaveLoad +0x7c, m_pCtl +0x80
# (the ctor's vftable stores).  Every vptr is the class's REAL vftable on each side; m_pCtl is a controller of
# the served class (real vftable) whose target (+0x2c) is a Kernel sObject (fake table, our Kernel's pops).
NET_CTL = {'CSimNetCtl': 'unit_Ship', 'CSimManNet': '_SimMan', 'CSimUnitNet': 'unit_Ship',
           'CSimHydroNet': 'obj_Hydro', 'CSimShipNet': 'unit_Ship', 'CSimAirplaneNet': 'unit_Airplane',
           'CSimSubNet': 'unit_Submarine', 'CSimTurretNet': 'obj_Turret', 'CSimBombNet': 'amun_Bomb',
           'CSimAIUnitNet': 'cmdr_AIUnit', 'CSimAIFightNet': 'cmdr_AIFight', 'CSimAIShipNet': 'cmdr_AIShip',
           'CSimExtensibleNet': 'obj_Extensible', 'CSimTorpedoNet': 'amun_Torpedo'}


def net_world(cls, ctl_fields=None, net_fields=None, obj_fields=None):
    """(W, net address, ctl address, sObject address)"""
    import w10
    w = w10.W()
    obj = w10.kobj(w, fields=obj_fields)
    cf = {0x2c: obj}
    if NET_CTL[cls] in ('unit_Ship', 'unit_Submarine', 'unit_Airplane'):
        # (obj_Hydro.h) +0x320 the propeller records (2 x 0x20 bytes), +0x324 their count, +0x340 a controller
        # found in Init (its slot 3 Set(int, int, int))
        vt340, _ = w.vtable(8, pops={3: 12})
        cf.update({0x320: w.obj(0x40), 0x324: 2, 0x340: w.obj(0x20, vt=vt340)})
    cf.update(ctl_fields or {})
    ctl = w.obj(0x600, cf, vt='??_7%s@@6B@' % NET_CTL[cls])
    vcls = cls
    nf = {0x80: ctl}
    nf.update(net_fields or {})
    net = w.obj(0x200, nf, vt='??_7%s@@6BsController@@@' % vcls)
    w.set(ctl, 0x54, net)                                   # (the controller's m_pNet)
    for off, base in ((0x40, 'IBaseObject@MsgNet@@'), (0x44, 'IMessage@MsgNet@@'), (0x7c, 'ISaveLoad@MsgNet@@')):
        w.vts.append((net + off, '??_7%s@@6B%s@' % (vcls, base)))
    return w, net, ctl, obj


# SimSerShipRec reads its owner kind into an uninitialised byte: when that read fails (a read stream already
# in error or out of room) the byte is whatever the stack holds, in the original as in ours (an original
# bug, P10.md); its callers' runs leave out the failing read streams, review covers them.
SHIPREC_STREAMS = [s_ for s_ in STREAMS if s_[0] == 1 or (s_[1] == 0 and s_[2] == 0x1000)]
SHIPREC_FUNCS = ('10027b80', '10028980', '10027f30', '10027ad0',
                 # SimSerPose's angles: on a failed read the uninitialised float a[3] goes to SetRotation (the
                 # same original bug); its callers
                 '10023bc0', '10024300', '1002cf70')


def fight_points(w, ctl, n):
    """cmdr_AIFight's contact list +0xe8: n CAIPoints (real vftable), their link targets (+0x4c) a unit with a
    net (+0x54, its ID +0x78) or none"""
    pts = []
    for i in range(n):
        u = 0
        if i % 2 == 0:
            nt = w.obj(0x100, {0x78: 0x00021234}, vt='??_7CSimShipNet@@6BsController@@@')
            u = w.obj(0x600, {0x54: nt}, vt='??_7unit_Ship@@6B@')
        pts.append(w.obj(0xa8, {0x4c: u}, vt='??_7CAIPoint@@6B@'))
    if pts:
        w.autolist(ctl + 0xe8, None, nodes=pts)
    else:
        w.set(ctl, 0xe8, 0)


def net_ser_runs(func, cls, this_off=0, extra=()):
    for w_, e, sz in (SHIPREC_STREAMS if func in SHIPREC_FUNCS else STREAMS):
        w, net, ctl, obj = net_world(cls)
        mn = []
        if cls in ('CSimAIFightNet', 'CSimAIShipNet'):
            fight_points(w, ctl, 2 if w_ else 0)
            # reading: NewPoint (the commander's slot 28) returns one hand-made point; the block length comes
            # from the stream: 4 + 2 points' worth (0x83 bytes each) at the stream's position
            np_ = w.obj(0xa8, {4: 0, 8: 0, 0x4c: 0, 0x50: 0, 0x54: 0}, vt='??_7CAIPoint@@6B@')
            w.vts.append((np_ + 0x20, '??_7CSimLink@@6B@'))       # (its link: no target, owner, notify slot)
            scene = w.obj(0x2300, {0x2240: w10.kobj(w)})
            w.set(ctl, 0x48, w.obj(0x900, {0xc4: scene}))         # (the commander's game: SimSerPosD's origin)
            mn += ['--ret-of', '?NewPoint@cmdr_AIFight@@UAEPAVCAIPoint@@XZ=0x%08x' % np_,
                   '--ret-of', '?NewPoint@cmdr_AIShip@@UAEPAVCAIPoint@@XZ=0x%08x' % np_]
        mn += w10.msgnet(w)          # (SimSerLink's ID manager)
        add(func, stream(w_, e, sz) + mn + w.opts() + ['--reg', 'ecx=0x%08x' % (net + this_off)] + args(k(S)) +
            list(FOLLOW2) + list(extra))


NET_SER = [('1002d4f0', 'CSimUnitNet', 0x44), ('1002d5e0', 'CSimManNet', 0), ('100275d0', 'CSimUnitNet', 0),
           ('10027800', 'CSimHydroNet', 0), ('10027b80', 'CSimShipNet', 0), ('10027f30', 'CSimAirplaneNet', 0),
           ('10028980', 'CSimSubNet', 0), ('10029c60', 'CSimTurretNet', 0), ('10023bc0', 'CSimBombNet', 0),
           ('100246d0', 'CSimAIUnitNet', 0), ('10024760', 'CSimAIFightNet', 0), ('10025730', 'CSimExtensibleNet', 0),
           ('10024300', 'CSimTorpedoNet', 0)]
for f, c, o in NET_SER:
    if f != '1002d5e0':                 # (CSimManNet's: the ammunition worlds below)
        net_ser_runs(f, c, o)

# CSimManNet::SerializeState: writing walks the world's children from m_n84 (sObject +0x34 sibling) and
# writes one sized block per started shell / depth charge without a net (their controllers in the
# object's +0x24 list, real vftables; GetClassID / IsKindOf / GetSlot executed); reading parses such blocks
# (a hand-made big-endian buffer), finds the registered ammunition prototype through s_ap44988[slot],
# spawns a copy (Clone returns a hand-made object whose controller list holds the copy's controller) and
# reads the fields into it; a depth charge also looks for its launcher on the unit (+0x330 / +0x334 lists).
AMMO = {'shell': ('amun_Shell', 0x2F9CF7DC), 'dc': ('amun_DepthCharge', 0x30022BA9), 'ship': ('unit_Ship', 0)}
AMMO_FOLLOW = []
for c_ in ('amun_Shell', 'amun_DepthCharge', 'unit_Ship'):
    AMMO_FOLLOW += ['--follow-vt', '??_7%s@@6B@:1,2,25' % c_]


def manet_write(kinds, size=0x1000, started=1, hasnet=0):
    w, net, ctl, obj = net_world('CSimManNet')
    objs = []
    scene = w.obj(0x2300, {0x2240: w10.kobj(w)})
    game = w.obj(0x900, {0xc4: scene})
    for kd in kinds:
        cls = AMMO[kd][0]
        c = w.obj(0x200, {0x40: bytes([started]), 0x54: hasnet, 4: 0, 0x2c: w10.kobj(w), 0x48: game, 0x84: 0},
                  vt='??_7%s@@6B@' % cls)
        o = w10.kobj(w, fields={0xa0: 0, 0x24: c})
        objs.append(o)
    for i, o in enumerate(objs):
        w.set(o, 0x34, objs[i + 1] if i + 1 < len(objs) else 0)
    w.set(net, 0x84, objs[0] if objs else 0)
    return stream(1, 0, size) + w.opts() + ['--reg', 'ecx=0x%08x' % net] + args(k(S)) + list(FOLLOW2) + \
        AMMO_FOLLOW + ['--follow-tree', '2', 'nofp']


for kinds in ([], ['shell'], ['dc'], ['ship'], ['shell', 'dc', 'ship', 'dc']):
    add('1002d5e0', manet_write(kinds))
add('1002d5e0', manet_write(['shell', 'dc'], size=8 + 0x50), manet_write(['dc', 'shell'], started=0),
    manet_write(['dc'], hasnet=1))

RBUF = 0x20020000


def be(*v):
    return b''.join(int(x & 0xffffffff).to_bytes(4, 'big') for x in v)


def kobj_vt(w, fields=None, size=0x300):
    """a Kernel sObject (fake table with our Kernel's pops); returns (object, the table's slot base)"""
    pops = w10.real_pops('??_7sObject@@6B@', w10.KERNEL)
    t, base = w.vtable(max(pops) + 1, pops=pops)
    return w.obj(size, fields, vt=t), base


def manet_read_run(blocks, launcher=None, registered=True):
    """blocks: [(kind, slot)]; launcher None / 'rack' / 'kgun': the depth charge's unit holds a launcher
    whose slot holds the prototype; registered: s_ap44988[slot] holds the prototype's controller"""
    w, net, ctl, obj = net_world('CSimManNet')
    data = b''
    extra = []
    for kd, slot in blocks:
        cls, cid = AMMO[kd]
        data += be(0x40, cid, slot) + bytes(range(0x34))
        copyc = w.obj(0x200, {4: 0}, vt='??_7%s@@6B@' % cls)
        copyo, _ = kobj_vt(w, {0x24: copyc, 0xa0: 0, 0x30: 0})
        proto, pbase = kobj_vt(w)
        unit = 0
        if launcher:
            rec = w.obj(0xc0, {0xb4: 1, 0xb8: w.obj(8, {0: proto}), 0xb0: w10.kobj(w), 0xac: w10.kobj(w)})
            unit = w.obj(0x400, {0x330: 0, 0x334: 0})
            w.autolist(unit + (0x330 if launcher == 'rack' else 0x334), [rec])
        w.set(copyc, 0x84, unit)
        reg = w.obj(0x200, {0x2c: proto, 0x84: unit}, vt='??_7%s@@6B@' % cls)
        if registered:
            extra += ['--set', '?s_ap44988@CSimController@@2PAPAXA+%d=0x%08x' % (4 * slot, reg)]
        # the prototype's Clone (sObject slot 5) returns the copy
        extra += ['--code', 'indirect:0x%08x=b8%sc3' % (pbase + 4 * 5, copyo.to_bytes(4, 'little').hex())]
    w.heap.blocks.append((RBUF, bytearray(be(4 + len(data)) + data)))
    # (_SimMan's Get44988, CSimController slot 19 = vt+0x4c (0x1002d99d / 0x1002dc63), executed: it reads
    # s_ap44988[slot]; the game's scene world for World(): the controller's +0x48 game, +0xc4 scene, its world.
    # Audit 2026-12-01: the slot was 35, past the table (original 0x100013e0, ours 0: page 0 was followed on our
    # side only); and the ID manager is a fake object with MessageNet's pops, so that SimSerLink's
    # GetDefaultIDManager()->vt[0x54](id) (0x1002d13e, one stack argument) pops its argument on both sides.)
    scene = w.obj(0x2300, {0x2240: w10.kobj(w)})
    w.set(ctl, 0x48, w.obj(0x900, {0xc4: scene}))
    extra += w10.msgnet(w)
    return stream(0, 0, 0x1000, 0, buf=RBUF) + w.opts() + extra + ['--reg', 'ecx=0x%08x' % net] + args(k(S)) + \
        list(FOLLOW2) + AMMO_FOLLOW + ['--follow-vt', '??_7_SimMan@@6B@:19', '--follow-tree', '2', 'nofp']
# (P10: with CSimController::Get44988 executed too, the spawn paths run into the Kernel object cloning with
# generated objects and diverge in the callees; those paths are reviewed side by side in P10.md instead)


for blocks in ([], [('shell', 1)], [('dc', 2)], [('shell', 3), ('dc', 5)], [('ship', 4)]):
    add('1002d5e0', manet_read_run(blocks))
for launcher in ('rack', 'kgun'):
    add('1002d5e0', manet_read_run([('dc', 2)], launcher=launcher))
add('1002d5e0', manet_read_run([('dc', 2), ('shell', 6)], registered=False))
# Action(dt) / OnNetMessage(msg) / SendNetMessage(msg, p1, p2) of the nets: master / remote (the controller's
# +0x50) and started (+0x40) both ways, dt below / above the 1 s clamp, NaN-filled members in some runs; the
# direct callees with the same name on both sides are executed (follow-tree: the base members, SimNetDue,
# SimNetPost and the stream helpers, LTCG conventions); the messenger is the fake of w10.msgnet.
NET_TREE = ['--follow-tree', '3']


def net_runs(func, cls, argsets, nan=(0.0, 0.25), master=(0, 1), started=(1,), msgtype=None):
    for m in master:
        for st in started:
            for a in argsets:
                for nr in nan:
                    w, net, ctl, obj = net_world(cls, ctl_fields={0x50: bytes([m]), 0x40: bytes([st])})
                    extra = []
                    if cls == 'CSimTorpedoNet':
                        # (the torpedo's own members - P9's Update / Explode / Dud / ToSceneScaled - are calls of
                        # this function compared by name and arguments, not executed on generated objects)
                        extra += ['--no-follow', '@amun_']
                    if msgtype is not None:         # a received message: GetObjectType (IBaseObject slot 1)
                        vt, base = w.vtable(30, pops={1: 0})
                        msg = w.obj(0x100, vt=vt)
                        extra += ['--code', 'indirect:0x%08x=b8%08xc3' % (base + 4, int.from_bytes(
                            (a & 0xffffffff).to_bytes(4, 'little'), 'big'))]
                        a_args = args(k(msg))
                    else:
                        a_args = args(*a)
                    r = w10.msgnet(w) + w.opts() + ['--reg', 'ecx=0x%08x' % net] + a_args + NET_TREE + extra
                    if nr:
                        r += ['--nan-rate', str(nr)]
                    add(func, r)


DTS = [('f:0:0.9',), ('f:1:5',), (k(0.0),)]
for f, c in [('100271e0', 'CSimUnitNet'), ('10027720', 'CSimHydroNet'), ('100278c0', 'CSimShipNet'),
             ('10027d30', 'CSimAirplaneNet'), ('100287e0', 'CSimSubNet'), ('10029b40', 'CSimTurretNet'),
             ('10025640', 'CSimExtensibleNet'), ('10023d60', 'CSimTorpedoNet')]:
    net_runs(f, c, DTS, started=(0, 1))
for f, c, types in [('10027400', 'CSimUnitNet', (0x96d, 0x96e)), ('100277a0', 'CSimHydroNet', (0x96e, 0x96d)),
                    ('10027a10', 'CSimShipNet', (0x96f, 0x96e)), ('10027e70', 'CSimAirplaneNet', (0x970, 0x96d)),
                    ('100288d0', 'CSimSubNet', (0x971, 0x96f)), ('10029bf0', 'CSimTurretNet', (0x972, 0x96d)),
                    ('10023aa0', 'CSimBombNet', (0x97c, 0x96d)), ('10025400', 'CSimAIShipNet', (0x981, 0x96d)),
                    ('100256d0', 'CSimExtensibleNet', (0x980, 0x96d)),
                    ('10024090', 'CSimTorpedoNet', (0x97d, 0x97e, 0x97f, 0x96d))]:
    net_runs(f, c, types, started=(0, 1), msgtype=True)
for f, c, ids in [('10023990', 'CSimBombNet', (0x97c, 0x96d)), ('100252b0', 'CSimAIShipNet', (0x981, 0x96d)),
                  ('10023fb0', 'CSimTorpedoNet', (0x97f, 0x97d, 0x96d))]:
    net_runs(f, c, [(k(i), 'p', 'p') for i in ids])
    # (P10 coverage: the message allocation fails)
    w, net, ctl, obj = net_world(c, ctl_fields={0x50: bytes([1]), 0x40: bytes([1])})
    add(f, w10.msgnet(w) + w.opts() + ['--reg', 'ecx=0x%08x' % net] + args(k(ids[0]), 'p', 'p') + NET_TREE +
        ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'] + (['fault'] if f != '100252b0' else []))
    # (the bomb / torpedo nets then use the null message on both sides: faults alike; the AI ship net's first
    # message id returns before it)

# the message ctors (bool: both values; this esi, sTorpedoPosMsg's eax), the creators (EngAlloc + the ctor,
# executed), the initializer _$E13
for f, r in [('10025d10', 'esi'), ('10025fc0', 'esi'), ('100260d0', 'eax'), ('10026200', 'esi'), ('10026340', 'esi')]:
    for b in (0, 1):
        add(f, ['--reg', '%s=0x3f500000' % r, '--follow-tree', '2', 'nofp'] + args(k(b)))
# (the message ctors executed on both sides: one side calls (or tail-jumps to) its out-of-line ctor where the
# other inlines it)
# (sAirplaneCmdMsg's: the original jumps to its out-of-line 0x10025a70, ours inlines it; the annotation binds
# our never-called initializer _$E13, so this follows the original's ctor only)
CTOR_FOLLOW = ['--followmap', '10025a70=_$E13']
for _m in ('KGunFire', 'OpenTube', 'FireTube', 'EndFireTube'):
    CTOR_FOLLOW += ['--follow', '??0s%sMsg@@QAE@_N@Z' % _m]
for f in ['10026610', '100266e0', '10026830', '10026900', '10026970', '100269e0']:
    add(f, ['--follow-tree', '3', 'nofp'] + CTOR_FOLLOW,
        ['--follow-tree', '3', 'nofp', '--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'] + CTOR_FOLLOW)
# (0x10025a70, sAirplaneCmdMsg's ctor: inlined in ours, its annotation binds our _$E13: no run of its own; the
# CreateObject 0x10026610 runs execute it on the original's side)
# the deleting destructor 0x10026250 (sBombFireMsg / sTorpedoExplMsg; this ecx, flags on the stack): the
# message registered with the messenger or not (+0x20 sign bit), delete or not
for reg_ in (0, 0x80):
    for fl in (0, 1):
        w = w10.W()
        mo = w.obj(0x80, {0x20: bytes([reg_])})
        mn = w10.msgnet(w)
        add('10026250', mn + w.opts() + ['--reg', 'ecx=0x%08x' % mo, 'nofp'] + args(k(fl)))
# the IMessage adjustor thunks (sub ecx, 4; jmp ??_E): this = the IMessage subobject
for f in ('10027120', '10027140', '10027150', '10027160'):
    for fl in (0, 1):
        w = w10.W()
        mo = w.obj(0x80, {0x20: bytes([0])})
        add(f, w10.msgnet(w) + w.opts() + ['--reg', 'ecx=0x%08x' % (mo + 4), '--follow-tree', '1', 'nofp'] +
            args(k(fl)))
add('10026b50', ['--follow-tree', '3', 'nofp'], ['--follow-tree', '3', 'nofp', '--ret-of',
                                                  'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'])

# SimNet's pose / link / position / ship-record helpers and SimNetPost (LTCG conventions, regin.py):
#   SimNetPost   original net ecx, msg eax;            ours net eax, msg ecx
#   SimSerPos    original s eax, v edi, scaled bl, net on the stack (ret 4); ours scaled on the stack too (ret)
#   SimSerPose   original net ecx, ctl eax, s on the stack (ret 4);            ours s edx (ret)
#   SimSerLink   s edi, ctl on the stack; the original pops it (ret 4), ours not
#   SimSerShipRec s esi, index eax; the ship ebx in the original, on the stack in ours
for nr in (0.0, 0.25):
    nanr = ['--nan-rate', str(nr)] if nr else []
    w, net, ctl, obj = net_world('CSimShipNet')
    add('10023950', w10.msgnet(w) + w.opts() + ['--reg', 'ecx=0x%08x' % net, '--reg', 'eax=p', '--regmap', 'eax=ecx',
                                                '--regmap', 'ecx=eax'] + nanr)
    for w_, e, sz in STREAMS:
        for scaled in (0, 1):
            w, net, ctl, obj = net_world('CSimShipNet')
            base = stream(w_, e, sz) + w.opts() + list(FOLLOW2) + ['--follow-tree', '2'] + nanr
            add('1002ce60', base + ['--reg', 'eax=0x%08x' % S, '--reg', 'edi=p', '--reg', 'ebx=%d' % scaled,
                                    '--regmap', 'arg1=ebx', '--esp-delta', '4'] + args(k(net)))
        w, net, ctl, obj = net_world('CSimShipNet')
        mn = w10.msgnet(w)                  # (before w.opts(): its objects live in w's heap)
        base = stream(w_, e, sz) + w.opts() + list(FOLLOW2) + ['--follow-tree', '2'] + nanr
        if (w_, e, sz) in SHIPREC_STREAMS:
            add('1002cf70', base + ['--reg', 'ecx=0x%08x' % net, '--reg', 'eax=0x%08x' % ctl, '--regmap', 'edx=arg0',
                                    '--esp-delta', '4'] + args(k(S)))
        add('1002d010', base + mn + ['--reg', 'edi=0x%08x' % S, '--esp-delta', '4', '--no-follow',
                                                'CSimLink'] + args(k(ctl)))     # (Set: MATCH, its walk not run)
        for idx in ((0, 1, 3) if (w_, e, sz) in SHIPREC_STREAMS else ()):
            add('10027ad0', base + ['--reg', 'esi=0x%08x' % S, '--reg', 'ebx=0x%08x' % ctl, '--reg', 'eax=%d' % idx,
                                    '--regmap', 'arg0=ebx'])


# ================================================================ the AI commanders
# A commander (AICmdr.h): +0x48 game, +0x50 master, +0x58 m_Link (its target +0x84: the unit), +0xa4 the
# group, +0xac m_List, +0xc8 the hostility timer (double), +0xd8.. cmdr_AIFight, +0xf8.. cmdr_AIShip.
# The unit (unit_Ship, real vftable): +0x48 game, +0x50 master, +0x8c frame (t at +0xb0), +0x130 its group.
# The game: +0x7ec the AI host (fake table, CSimAIHost's pops), +0x79c the world (+8: the terrain, slot 1
# Height(double, double) -> float: real code returning 0.0 in st0, pops 16), +0xc4 the scene (+0x2240: the
# origin object, generated).  The group (SAIGroup): +4 its commander, +0x4c type, +0x5c side, +0x74 the
# formation, +0x98 skill; the formation (SAIFormation): +0x28 groups, +0x2c count, +0x34 leader.
HOST_POPS = {5: 8, 6: 12, 7: 4, 8: 4, 9: 4}


def ai_world(cls='cmdr_AIUnit', master=1, side=0, form=None, lead_other=False, hostile=None, height=-30.0,
             skill=None, unit_master=None, world=True, others=1, light=0.1):
    """(w, ids, extra options): one commander of `cls` with its unit, group and game; `form` None: no
    formation, else the number of member groups (the first is ours unless lead_other), each with a commander
    (the other commanders are cmdr_AIUnit objects of their own units)"""
    from mk import code_write
    w = w10.W()
    hvt, hbase = w.vtable(12, pops=HOST_POPS)
    host = w.heap.obj(0x10, {0: hvt})
    tvt, tbase = w.vtable(4, pops={1: 16})
    terrain = w.heap.obj(0x10, {0: tvt})
    extra = ['--code', 'indirect:0x%08x=%s' % (tbase + 4, code_write(None, [], ret_float=height, this=True,
                                                                       pop=16))]
    wld = w.obj(0x20, {8: terrain}) if world else 0
    scene = w.obj(0x2300, {0x2240: w10.kobj(w)})
    game = w.obj(0x900, {0x7ec: host, 0x79c: wld, 0x818: 0, 0xc4: scene})   # (+0x818: no probe manager)
    ids = {'game': game, 'host': host, 'hbase': hbase}
    # the statics the AI reads: s_pSimMan (a _SimMan, real vftable; +0xdac the light: night below 0.21) and the
    # units' list s_p44980 (two units of their own, filled below)
    simman = w.obj(0xe00, {0xdac: light}, vt='??_7_SimMan@@6B@')
    ids['simman'] = simman
    extra += ['--set', '?s_pSimMan@CSimController@@2PAV_SimMan@@A=0x%08x' % simman]

    def commander(c, g, u, m):
        f = {0x48: game, 0x50: bytes([m]), 0x84: u, 0xa4: g, 0x3c: bytes([1]), 0x40: bytes([1])}
        if hostile is not None:
            f[0xc8] = struct.pack('<d', hostile)
        a = w.obj(0x240, f, vt='??_7%s@@6B@' % c)
        w.set(a, 0x44, a)           # (CSimController +0x44: the root of a clone chain, itself)
        return a

    import struct
    um = master if unit_master is None else unit_master
    group = w.obj(0x100, {0x5c: side, 0x4c: 1, 0x98: skill if skill is not None else 2, 0x74: 0})
    # the unit's scene object (+0x2c): no attached / own controllers, no children (Init walks them)
    uobj = w10.kobj(w, fields={0xa0: 0, 0x24: 0, 0x30: 0})
    # (+0x2b8: the armament, unit_Ship's SIMMSG_IID_178 interface: no guns, no lights, one sensor)
    unit = w.obj(0x600, {0x48: game, 0x50: bytes([um]), 0x130: group, 0x40: bytes([1]), 0x2c: uobj,
                         0x2bc: 0, 0x2c0: 0, 0x2c4: w.obj(0x100)},
                 vt='??_7unit_Ship@@6B@')
    me = commander(cls, group, unit, master)
    w.set(group, 4, me)
    ids.update(me=me, unit=unit, group=group, uobj=uobj)
    if form is not None:
        groups = [group]
        for i in range(form - 1):
            g = w.obj(0x100, {0x5c: side ^ (3 if i % 2 else 0), 0x74: 0})
            u = w.obj(0x600, {0x48: game, 0x50: bytes([1]), 0x130: g}, vt='??_7unit_Ship@@6B@')
            c = commander('cmdr_AIUnit', g, u, 1) if i < others else 0
            w.set(g, 4, c)
            groups.append(g)
        arr = w.obj(4 * len(groups), {4 * i: g for i, g in enumerate(groups)})
        leader = groups[1] if lead_other and len(groups) > 1 else group
        fm = w.obj(0x40, {0x28: arr, 0x2c: len(groups), 0x34: leader})
        for g in groups:
            w.set(g, 0x74, fm)
        ids.update(form=fm, groups=groups)
    # s_p44980: our unit and another (unit_Ship, a group of the other side) as SSimAutoList nodes
    g3 = w.obj(0x100, {0x5c: 3, 4: 0, 0x74: 0})
    u3 = w.obj(0x600, {0x48: game, 0x130: g3, 0x2c: w10.kobj(w, fields={0xa0: 0, 0x24: 0, 0x30: 0})},
               vt='??_7unit_Ship@@6B@')
    head = w.obj(0x10)
    nodes = w.autolist(head, [unit, u3], vt='??_7SSimAutoList@@6B@')
    for n_ in nodes:
        w.set(n_, 8, 0)
    extra += ['--set', '?s_p44980@CSimController@@2PAXA=0x%08x' % nodes[0]]
    return w, ids, extra


def ai_run(func, w, ids, extra, this=None, a=(), nan=0.0, tree=3, more=()):
    r = w.opts() + list(extra) + ['--reg', 'ecx=0x%08x' % (this or ids['me'])] + \
        (args(*a) if a else []) + ['--follow-tree', str(tree)] + list(more)
    if nan:
        r += ['--nan-rate', str(nan)]
    add(func, r)


# ---------------------------------------------------------------- AIUnit
# Update(dt): master / not, the hostility timer (0, running down, running out), world / none, a formation
# leader other than us (the 25 km leash) or ours
for m in (0, 1):
    for hst in (0.0, 100.0, 0.25):
        for form, lo in ((None, False), (3, True), (3, False)):
            w, ids, ex = ai_world(master=m, unit_master=m, hostile=hst, form=form, lead_other=lo)
            ai_run('1001e5a0', w, ids, ex, a=(k(0.5),))
    w, ids, ex = ai_world(world=False, form=3, lead_other=True)
    ai_run('1001e5a0', w, ids, ex, a=('f:0:2',), nan=0.25)
# Message(msg, p1, p2): leave, an ammunition hit by a commander's round (neutral / not; same formation /
# not), a deleted link, another message
MSGS = [0x2DD7AA02, 0x2DD7AA03, 0x3FD9A7C3, 0x96D]
for msg in MSGS:
    for side in (0, 1):
        for form, lo in ((None, False), (3, True)):
            w, ids, ex = ai_world(side=side, form=form, lead_other=lo)
            # p1: a round's commander-like object whose +0x84 unit carries a group with a commander
            g2 = w.obj(0x100, {0x5c: 3, 0x74: ids.get('form', 0)})
            u2 = w.obj(0x600, {0x130: g2}, vt='??_7unit_Ship@@6B@')
            c2 = w.obj(0x240, {0x84: u2, 0xa4: g2, 0x48: ids['game']}, vt='??_7cmdr_AIUnit@@6B@')
            w.set(g2, 4, c2)
            rnd = w.obj(0x100, {0x84: u2})
            ai_run('1001e250', w, ids, ex, a=(k(msg), k(rnd), 'p'))
# LeaveFormation: master / not, no formation, our formation (members with / without commanders), another's
for m in (0, 1):
    for form, lo, oth in ((None, False, 1), (3, False, 0), (3, False, 2), (3, True, 2), (1, False, 0)):
        w, ids, ex = ai_world(master=m, form=form, lead_other=lo, others=oth)
        ai_run('1001e410', w, ids, ex)
# SimAIHostile(me on the stack - the original pops it -, u edx): sides 0..3, u's group commander u / other,
# u's hostility timer 0 / set, u null
for sm in (0, 1, 2, 3):
    for su in (0, 1, 2, 3):
        for hst in (0.0, 5.0):
            w, ids, ex = ai_world(side=sm)
            g2 = w.obj(0x100, {0x5c: su})
            u = w.obj(0x240, {0xa4: g2, 0xc8: __import__('struct').pack('<d', hst)}, vt='??_7cmdr_AIUnit@@6B@')
            w.set(g2, 4, u)
            add('1001e310', w.opts() + ['--reg', 'edx=0x%08x' % u, '--esp-delta', '4'] + args(k(ids['me'])))
w, ids, ex = ai_world()
add('1001e310', w.opts() + ['--reg', 'edx=0', '--esp-delta', '4'] + args(k(ids['me'])))
w, ids, ex = ai_world()
g2 = w.obj(0x100, {0x5c: 3, 4: 0})
u = w.obj(0x240, {0xa4: g2}, vt='??_7cmdr_AIUnit@@6B@')
add('1001e310', w.opts() + ['--reg', 'edx=0x%08x' % u, '--esp-delta', '4'] + args(k(ids['me'])))
for nog in (0,):
    w, ids, ex = ai_world()
    u = w.obj(0x240, {0xa4: 0}, vt='??_7cmdr_AIUnit@@6B@')
    add('1001e310', w.opts() + ['--reg', 'edx=0x%08x' % u, '--esp-delta', '4'] + args(k(ids['me'])))
# the copy ctor (this ecx, the source eax): a source commander with its fields generated
for cls in ('cmdr_AIUnit',):
    w, ids, ex = ai_world(cls)
    ai_run('1001df00', w, ids, ex, this=0x3f700000, more=['--reg', 'eax=0x%08x' % ids['me'], 'nofp'])
# Init: no game / host, a linked unit or none (FindController), the unit started / not, the group query
for game in (0, 1):
    for linked in (0, 1):
        for skill in (0, 3, 7):
            w, ids, ex = ai_world(skill=skill)
            if not game:
                w.set(ids['me'], 0x48, 0)
            if not linked:
                w.set(ids['me'], 0x84, 0)
            if skill == 3:      # the scene object with an attached and an own controller and two children
                for off in (0xa0, 0x24):
                    w.set(ids['uobj'], off, w10.kobj(w, '??_7sController@@6B@', fields={4: 0}))
                ch2 = w10.kobj(w, fields={0x34: 0})
                w.set(ids['uobj'], 0x30, w10.kobj(w, fields={0x34: ch2}))
            # (FindController: a stub that finds nothing - the CSimLinked member is MATCH)
            ai_run('1001e040', w, ids, ex, more=['--no-follow', 'FindController', '--ret-of',
                                                  '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z=0'])
# (P10 coverage) not linked yet: FindController (Kernel-like search, here code that links the unit and returns
# it) finds the unit, started or not; the unit answers its group (unit_Ship::Message executed); the group's
# type of each unit kind band (SimAIKind: 1-4, 5-13, 100-104, 200-203, 300-306, 400-408, none)
for gtype, started in ((2, 1), (7, 1), (102, 1), (201, 1), (303, 1), (405, 1), (50, 1), (0, 1), (3, 0)):
    w, ids, ex = ai_world()
    me, unit = ids['me'], ids['unit']
    w.set(me, 0x84, 0)
    w.byte(unit, 0x40, started)
    w.set(ids['group'], 0x4c, gtype)
    # (absolute stores: `this` is a stack argument in the original, ecx in ours; both pop 12)
    code = 'c705%s%sb8%sc20c00' % ((me + 0x84).to_bytes(4, 'little').hex(), unit.to_bytes(4, 'little').hex(),
                                  unit.to_bytes(4, 'little').hex())
    ai_run('1001e040', w, ids, ex, more=['--no-follow', 'FindController', '--code',
                                         '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z=' + code,
                                         '--follow', '?Message@unit_Ship@@UAEHHII@Z', '--cases', '8'])


# ---------------------------------------------------------------- AIShip / AIFight / AIAirplane / AIHumanSub
# the ship commanders' Init: FindController a stub finding nothing (as AIUnit's), the unit's Message executed
# (it answers the armament interface, +0x2b8)
INIT_MORE = ['--no-follow', 'FindController', '--ret-of',
             '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z=0',
             '--follow', '?Message@unit_Ship@@UAEHHII@Z']
ORDER_VT = {1: 'CAIShipGo', 2: 'CAIShipPos', 3: 'CAIShipTurn', 4: 'CAIShipWait', 5: 'CAIShipZig', 6: 'CAIShipPos'}


def ship_world(cls='cmdr_AIShip', order=None, fc=False, npts=0, follow=None, kind=1, form=None, lead_other=False,
               master=1, side=0, flags=0, m148=0, dd=1, units=0, groups=(), light=0.1):
    """an AI ship (or derived) commander: +0xf8 its unit; order None / 1..6 (a CAIShip order of that type in
    +0x14c); fc: a contact CAIPoint in +0xfc (its link target a unit_Ship with a group of side 3); npts
    contacts in the +0xe8 list (the same kind); follow None / 'self' / 'other': the followed group +0x164
    (CAIShipGroup, its link target this ship / another ship commander); kind +0xa8; units: that many ship
    commanders in s_p44980-like lists are not built (the static lists stay as the image has them)"""
    w, ids, ex = ai_world(cls, master=master, side=side, form=form, lead_other=lead_other, light=light)
    me, unit = ids['me'], ids['unit']
    w.set(me, 0xf8, unit)
    # the ship's damage view vf39 reads (unit_Ship): +0x2d4 / +0x2d8 parts whose +0xa4 points at a damage
    # float, +0x320 / +0x324 one propeller record (+4: its shaft, +0xc a table of float pointers; +0x10 a part),
    # +0x298 / +0x29c one flooding compartment (+0xc weight, +0x10 a pointer to its level)
    def fptr(v):
        return w.obj(0x10, {0: v})

    def part(v):
        return w.obj(0xb0, {0xa4: fptr(v)})
    dmg = 0.0 if kind != 5 else 0.3
    w.set(unit, 0x2d4, part(dmg))
    w.set(unit, 0x2d8, part(dmg) if npts else 0)
    shaft = w.obj(0x20, {0xc: w.obj(0x10, {0: fptr(0.25)})})
    rec = w.obj(0x20, {4: shaft, 0x10: part(0.5)})
    w.set(unit, 0x320, rec)
    w.set(unit, 0x324, 1)
    comp = w.obj(0x14, {0xc: 2.0, 0x10: fptr(0.1 if kind == 5 else 0.0)})
    w.set(unit, 0x298, comp)
    w.set(unit, 0x29c, 1)
    # m_Target (+0x100, CSimCountLink: real vftable, no target, no counter, no owner) and the commander's net
    # (+0x54: a CSimAIShipNet, real vftables, serving this commander)
    w.vts.append((me + 0x100, '??_7CSimCountLink@@6B@'))
    for off in (0x104, 0x12c, 0x130, 0x134, 0x144):
        w.set(me, off, 0)
    nt = w.obj(0x100, {0x80: me}, vt='??_7CSimAIShipNet@@6BsController@@@')
    w.set(me, 0x54, nt)
    # the groups this ship leads (+0x160): CAIShipGroup objects of the given types (time left 0 / 100 s, the
    # contact's count 1 / 3, one member: a ship commander holding a position order)
    gl = []
    for i, gt in enumerate(groups):
        # (the member keeps its order: no reaction time +0x18c, no contact +0xfc; the group's point no target)
        mem_c = w.obj(0x240, {0xf8: w.obj(0x600, {}, vt='??_7unit_Ship@@6B@'), 0x18c: 0, 0xfc: 0},
                      vt='??_7cmdr_AIShip@@6B@')
        o = w.obj(0x40, {0xc: 2, 4: 0, 8: mem_c + 0x14c}, vt='??_7CAIShipPos@@6B@')   # (+8: its list's head)
        w.set(mem_c, 0x14c, o)
        mh = w.obj(0x10)
        mnodes = w.autolist(mh, [mem_c], vt='??_7SSimAutoList@@6B@')
        g = w.obj(0x108, {0xc: gt, 0x10: 0.0 if i % 2 else 100.0, 0x64: 3 if i % 2 else 1, 0x104: mnodes[0],
                          0x14 + 0x2c: 0, 0x58 + 0x4c: 0}, vt='??_7CAIShipGroup@@6B@')
        w.vts.append((g + 0x14, '??_7CSimLink@@6B@'))
        w.vts.append((g + 0x58, '??_7CAIPoint@@6B@'))
        gl.append(g)
    if gl:
        w.autolist(me + 0x160, None, nodes=gl)
    else:
        w.set(me, 0x160, 0)
    w.set(me, 0xa8, kind)
    w.set(me, 0x148, m148)
    w.byte(me, 0xdd, dd)
    pts = []

    def point(f=flags):
        g = w.obj(0x100, {0x5c: 3})
        u = w.obj(0x600, {0x130: g, 0x48: ids['game']}, vt='??_7unit_Ship@@6B@')
        c = w.obj(0x240, {0x84: u, 0xa4: g, 0xf8: u}, vt='??_7cmdr_AIShip@@6B@')
        w.set(g, 4, c)
        p = w.obj(0xa8, {0x14: f, 0x4c: c, 0x1c: kind}, vt='??_7CAIPoint@@6B@')
        return p
    if npts:
        heads = [point() for _ in range(npts)]
        w.autolist(me + 0xe8, None, nodes=heads)
        pts = heads
    w.set(me, 0xfc, point() if fc else 0)
    if order is not None:
        o = w.obj(0x40, {0xc: order}, vt='??_7%s@@6B@' % ORDER_VT[order])
        w.set(o, 4, 0)
        w.set(o, 8, me + 0x14c)
        w.set(me, 0x14c, o)
    else:
        w.set(me, 0x14c, 0)
    if follow is None:
        w.set(me, 0x164, 0)
    else:
        lead = me if follow == 'self' else w.obj(0x240, {0xf8: w.obj(0x600, {}, vt='??_7unit_Ship@@6B@'),
                                                        0x14c: 0}, vt='??_7cmdr_AIShip@@6B@')
        g = w.obj(0x108, {0x14 + 0x2c: lead, 0xc: 2, 0x104: 0}, vt='??_7CAIShipGroup@@6B@')
        w.set(me, 0x164, g)
    ids.update(pts=pts)
    return w, ids, ex


# the statics (conventions from regin.py, the same on both sides unless noted)
for form in (None, 1, 3):
    for others in (0, 2):
        w, ids, ex = ai_world('cmdr_AIShip', form=form, others=others)
        w.set(ids['me'], 0xf8, ids['unit'])
        add('1001bd40', w.opts() + ['--reg', 'eax=0x%08x' % ids['me'], '--reg', 'ecx=0x3f7f0000', '--follow-tree', '2'])
        add('1001bc50', w.opts() + ['--reg', 'eax=0x%08x' % ids['me'], '--reg', 'edx=0x3f7f0000', '--follow-tree', '2'])
        add('1001be30', w.opts() + ['--reg', 'edi=0x%08x' % ids['me'], '--reg', 'esi=0x3f7f0000', '--follow-tree', '2'])
        for nr in (0.25,):
            add('1001bc50', w.opts() + ['--reg', 'eax=0x%08x' % ids['me'], '--reg', 'edx=0x3f7f0000', '--nan-rate', str(nr)])
# SimAIShipNearest(l: eax in the original, edx in ours; pos ecx; minD edi; maxD on the stack, popped by the
# original only)
for n in (0, 1, 3):
    w, ids, ex = ship_world()
    nodes = []
    if n:
        cs = []
        for i in range(n):
            u = w.obj(0x600, {}, vt='??_7unit_Ship@@6B@')
            cs.append(w.obj(0x240, {0xf8: u}, vt='??_7cmdr_AIShip@@6B@'))
        head = w.obj(0x10)
        nodes = w.autolist(head, cs)
    for mx in ('f:0:8', k(3.0e38)):
        add('1001aa60', w.opts() + ['--reg', 'eax=0x%08x' % (nodes[0] if nodes else 0), '--reg', 'ecx=p',
                                    '--reg', 'edi=p', '--regmap', 'edx=eax', '--esp-delta', '4'] + args(mx))
        add('1001aa60', w.opts() + ['--reg', 'eax=0x%08x' % (nodes[0] if nodes else 0), '--reg', 'ecx=p',
                                    '--reg', 'edi=p', '--regmap', 'edx=eax', '--esp-delta', '4',
                                    '--nan-rate', '0.25'] + args(mx))
# SimAIShipKeep(me edi, lead eax, off ecx; speed, rudder on the stack: stdcall ret 4 means one stack arg) -
# the same on both sides
for nr in (0.0, 0.25):
    for spd in (0.0, 5.0, 0.05):
        w, ids, ex = ship_world()
        lu = w.obj(0x600, {0x2a8: spd}, vt='??_7unit_Ship@@6B@')
        lead = w.obj(0x240, {0xf8: lu}, vt='??_7cmdr_AIShip@@6B@')
        w.set(ids['unit'], 0x2a8, spd)
        r = w.opts() + ['--reg', 'edi=0x%08x' % ids['me'], '--reg', 'eax=0x%08x' % lead, '--reg', 'ecx=p',
                        '--follow-tree', '2'] + args('p', 'p')
        add('1001c6b0', r + (['--nan-rate', str(nr)] if nr else []))
# SimAIShipStation(s edx, p ecx, rudder esi; speed, t on the stack)
for nr in (0.0, 0.25):
    for t in ('f:0:100', k(1.0e4)):
        w, ids, ex = ship_world(fc=True)
        add('1001bea0', w.opts() + ['--reg', 'edx=0x%08x' % ids['me'], '--reg', 'ecx=p', '--reg', 'esi=p',
                                    '--follow-tree', '2'] + args('p', t) + (['--nan-rate', str(nr)] if nr else []))
# SimAIShipAttack(me ecx, p ebx, state eax (the caller vf37 0x1001cc71: eax = &order->m_f10, ecx = this; P10:
# the earlier runs had me / state swapped); rudder, speed, dt on the stack
for nr in (0.0, 0.25):
    for fl in (0, 1, 3):
        for state in (0, 1):
            w, ids, ex = ship_world(fc=True, follow='other', flags=fl)
            pt = w.obj(0xa8, {0x14: fl}, vt='??_7CAIPoint@@6B@')
            st = w.obj(0x10, {0: 1.0 if state else 0.0})
            add('1001bfa0', w.opts() + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'ebx=0x%08x' % pt,
                                        '--reg', 'eax=0x%08x' % st, '--regmap', 'edi=ebx',
                                        '--follow-tree', '2'] + args('p', 'p', 'f:0:2') +
                (['--nan-rate', str(nr)] if nr else []))
# (P10 coverage) the attack geometry by Normalize's direction and distance (Kernel code), the contact's
# flags / range / depth, the followed group's link (free / ours / another's), the throwers (+0x330), racks
# (+0x334) and the hedgehog-like launcher (+0x338) with a table whose Fire / Launch (26 / 27) are calls
def attack_world(dirn, dist, fl, pdist, state, glink, weapons):
    from mk import code_write
    w, ids, ex = ship_world(fc=True, follow='other', flags=fl)
    me, u = ids['me'], ids['unit']
    for off, v in ((0x8c, 1.0), (0x94, 0.0), (0xa4, 0.0), (0xac, 1.0), (0x114, dist * dirn[2]), (0x2a8, 5.0),
                   (0x330, 0), (0x334, 0), (0x338, 0), (0x344, 0)):
        w.set(u, off, v)
    w.set(me, 0xc0, -30.0)
    w.set(me, 0xbc, 0.7)
    w.set(me, 0x168, 80.0)
    g = w.obj(0x108, {0xc: 2, 0x14 + 0x2c: {'free': 0, 'me': me, 'other': ids['unit']}[glink], 0x14 + 0x30: 0,
                      0x14 + 0x34: 0}, vt='??_7CAIShipGroup@@6B@')
    w.vts.append((g + 0x14, '??_7CSimLink@@6B@'))
    w.set(me, 0x164, g)
    if weapons:
        wvt, wbase = w.vtable(30, pops={26: 12, 27: 12})
        thr = [w.obj(0x100, {0: wvt, 0xdc: i, 0xe8: 0.0}) for i in range(2)]
        w.autolist(u + 0x330, thr)
        kvt, _ = w.vtable(30, pops={26: 16})     # (K-guns: wpn_KGun::Fire(rec, n, depth, dist), 4 arguments)
        w.autolist(u + 0x334, [w.obj(0x100, {0: kvt, 0xdc: 0, 0xe8: 0.0}), w.obj(0x100, {0: kvt, 0xdc: 0, 0xe8: 1.0})])
        w.autolist(u + 0x338, [w.obj(0x200, {0: wvt, 0x14c: 0, 0xb4: 1, 0xb8: dist * 0.9})])
        w.set(u, 0x344, w.obj(0x20, {0: w.vtable(12, pops={3: 12})[0]}))     # (Message: slot 3, 3 args)
    pt = w.obj(0xa8, {0x14: fl, 0x78: -40.0, 0x98: pdist, 0x9c: 4.0, 0x10: 30.0, 0x74: 0.0, 0x7c: 500.0,
                      0x8c: 0.0, 0x90: 0.0, 0x94: 1.0}, vt='??_7CAIPoint@@6B@')
    st = w.obj(0x10, {0: state})
    ex = list(ex) + ['--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' + code_write(0, list(dirn), ret_float=dist)]
    return w, ids, ex, pt, st


for dirn, dist in (((0.0, 0.0, 1.0), 120.0), ((0.0, 0.0, -1.0), 300.0), ((0.6, 0.0, 0.8), 1000.0),
                   ((0.05, 0.0, 0.998), 40.0), ((0.2, 0.0, 0.98), 400.0)):
    for fl, pdist, state in ((0, 1000.0, 1.0), (1, 300.0, 0.0), (0, 4000.0, -1.0)):
        for glink in ('free', 'me', 'other'):
            w, ids, ex, pt, st = attack_world(dirn, dist, fl, pdist, state, glink, glink != 'other')
            add('1001bfa0', w.opts() + ex + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'ebx=0x%08x' % pt,
                                             '--reg', 'eax=0x%08x' % st, '--regmap', 'edi=ebx',
                                             '--follow-tree', '2', '--cases', '8'] + args('p', 'p', 'f:0.5:2'))
# SimAIShipFollow(me: ecx in the original / edx in ours, rudder eax, speed: edx in the original / ecx in ours)
for follow in ('self', 'other', None):
    for fc in (False, True):
        for nr in (0.0, 0.25):
            w, ids, ex = ship_world(follow=follow or 'other', fc=fc, order=2)
            if follow is None:
                w.set(ids['me'], 0x164, w.obj(0x108, {0x40: 0}, vt='??_7CAIShipGroup@@6B@'))
            # (the same registers on both sides since the order is read first; Unfollow deletes the orders:
            # their deleting destructors executed)
            add('1001c930', w.opts() + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=p', '--reg', 'edx=p',
                                        '--follow', '??_GCAIShipPos@@UAEPAXI@Z', '--follow-tree', '2'] + UNLINK +
                (['--nan-rate', str(nr)] if nr else []))

# the members: vf30 (dt), vf35, vf36 (dt), vf37 (dt), vf38, vf39, Update (dt), Init, LeaveFormation, NewPoint,
# vf32 (contact), Merge, the ctors
for nr in (0.0, 0.25):
    for order in (None, 1, 2, 3, 4, 5, 6):
        for fc in (False, True):
            w, ids, ex = ship_world(order=order, fc=fc, follow='other' if order == 6 else None, m148=0)
            ai_run('1001cab0', w, ids, ex, a=('f:0:2',), nan=nr)
    for npts in (0, 1, 3):
        for kind in (1, 2, 5):
            for follow in (None, 'other'):
                w, ids, ex = ship_world(npts=npts, kind=kind, follow=follow, fc=bool(npts),
                                        groups=((2, 3, 4) if npts == 3 else (4,) if npts == 1 else ()),
                                        light=0.5 if kind == 5 else 0.1, m148=npts == 1)
                ai_run('1001a2b0', w, ids, ex, nan=nr)
                ai_run('1001a490', w, ids, ex, a=('f:0:2',), nan=nr)
                ai_run('1001a830', w, ids, ex, a=('f:0:2',), nan=nr,
                       more=(['--cases', '4', '--max-insns', '30000'] if npts else []) + DEL_ORDERS)   # (slow walks)
    for form in (None, 3):
        for m in (0, 1):
            w, ids, ex = ship_world(form=form, master=m, light=0.5 if m else 0.1, npts=1, fc=True)
            ai_run('1001d110', w, ids, ex, nan=nr)
            ai_run('1001da20', w, ids, ex, nan=nr)
            ai_run('100199d0', w, ids, ex, a=('f:0:2',), nan=nr)
            ai_run('10019df0', w, ids, ex, nan=nr)
            w.set(ids['me'], 0xf0, 0)       # (no engaged guns: ReleaseUnits' loop ends by kernel Remove, a stub)
            ai_run('10019740', w, ids, ex, nan=nr, more=INIT_MORE)
            if form:        # (a formation led by another group: the station from the leader's double position)
                w, ids, ex = ship_world(form=form, master=m, light=0.5 if m else 0.1, npts=1, fc=True,
                                        lead_other=True)
                w.set(ids['me'], 0xf0, 0)
                ai_run('10019740', w, ids, ex, nan=nr, more=INIT_MORE)
            ai_run('1001a220', w, ids, ex, nan=nr)
# 2026-11-26 (an in-game crash on entering the world): vf38 with a probe manager at game+0x818 (slot 17 takes
# NO argument and returns the probe list, empty here; the worlds above have none) and the unit under way
# (|+0x2a8| > 0.515), the block that pushed an extra argument there and unbalanced the stack
for nr in (0.0, 0.25):
    for m in (0, 1):
        from mk import code_write
        w, ids, ex = ship_world(master=m, npts=1, fc=True)
        pvt, pbase = w.vtable(18, pops={17: 0})
        w.set(ids['game'], 0x818, w.heap.obj(0x10, {0: pvt}))
        w.set(ids['unit'], 0x2a8, 1.0)
        ex = list(ex) + ['--code', 'indirect:0x%08x=%s' % (pbase + 0x44, code_write(None, [], this=True, ret_eax=0))]
        ai_run('1001d110', w, ids, ex, nan=nr)
# vf39 (the damage state): damage and flooding weight each below / above the 0.8 limit (the original tests
# the flooding weight), in a formation (left on the first damage) or not
for nr in (0.0, 0.25):
    for dmgp, lvl, wt in ((0.9, 0.0, 2.0), (0.9, 0.2, 0.5), (0.1, 0.2, 0.9), (0.0, 0.0, 0.0)):
        for form in (None, 3):
            w, ids, ex = ship_world(form=form, npts=1, fc=True, kind=5)
            u = ids['unit']
            w.set(u, 0x2d4, w.obj(0xb0, {0xa4: w.obj(0x10, {0: dmgp})}))
            w.set(u, 0x2d8, 0)
            w.set(u, 0x324, 0)
            w.set(u, 0x298, w.obj(0x14, {0xc: wt, 0x10: w.obj(0x10, {0: lvl})}))
            w.set(ids['me'], 0x18c, 0.0)
            ai_run('1001da20', w, ids, ex, nan=nr, more=DEL_ORDERS)
for kind in (1, 5):
    for npts in (0, 2):
        for form in (None, 3):
            w, ids, ex = ship_world(npts=npts, kind=kind, form=form, fc=True)
            pt = w.obj(0xa8, {0x1c: kind, 0x14: 1}, vt='??_7CAIPoint@@6B@')
            ai_run('1001aae0', w, ids, ex, a=(k(pt),))
# vf32's group roles (P10 coverage): Kernel's sAutoList Link / Remove as real code (the role lists are built
# with them), EngAlloc a bump allocator (the new groups, list nodes and orders), the contact a ship of the
# other side; formation members ship commanders of kind 2 (one already following a group) or none; our kind
# 2 (we take the role ourselves) or 1; the contact's count 1 / 2 / 3; a group of ours on the same contact
# (merge), on another one, or none; night (the star-shell role) or day; a waypoint (the go order) or none
import struct  # noqa: E402
KLIST = ['--code', 'imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z=' +
         '8b44240485c074188b10895104' + '85d27407894a0883420804' + '8941088908c20400' + '894108c20400',
         '--code', 'imp:kernel.dll!?Remove@sAutoList@@QAEXXZ=' +
         '8b410885c074058b51048910' + '8b510485d27403894208' + '33c0894108894104c3',
         '--code', 'imp:kernel.dll!??0sAutoList@@QAE@PAPAU0@@Z=' +     # (next = 0, Link(list), eax = this)
         'c7410400000000' + '8b44240485c0741a8b10895104' + '85d27407894a0883420804' + '8941088908' + '8bc1c20400' +
         '8941088bc1c20400']


# cmdr_AIShip::vf30's noise scan (P10 coverage): the scan due (period +0xE0 passed), no contacts and no
# commanders in s_p45988, the noise list s_p44984: noises of kinds 0 / 1 / 7 / 3 at distances inside / outside
# the fog-limited range, closing or opening, of a unit with a group commander or without; light low / high
def vf30_world(kinds, fog, light, ours_e8, old):
    w, ids, ex = ship_world(light=light)
    me, u = ids['me'], ids['unit']
    w.set(me, 0xe0, 0.5)
    w.set(me, 0xe4, 1.0)
    w.set(me, 0xe8, 0)
    w.set(me, 0xec, 0)
    w.set(ids['simman'], 0xdb4, fog)
    w.set(ids['simman'], 0xdb8, 0.5)
    for off, v in ((0xb0, 0.0), (0xb4, 0.0), (0xb8, 0.0), (0xf4, 0.0), (0xf8, 0.0), (0xfc, 8.0)):
        w.set(u, off, v)
    noises = []
    for i, kind in enumerate(kinds):
        dist = (20.0, 45.0, 3.0, 300.0)[i % 4]           # (world units: x 10)
        obj = w10.kobj(w, fields={0x6c: 1.0, 0x70: 0.0, 0x74: 0.0, 0x78: 0.0, 0x7c: 1.0, 0x80: 0.0,
                                  0x84: 0.0, 0x88: 0.0, 0x8c: 1.0, 0x90: 3.0 * (i - 1), 0x94: 0.0, 0x98: dist})
        cu = w.obj(0x600, {0x130: w.obj(0x100, {4: w.obj(0x240, {0xa8: 1}, vt='??_7cmdr_AIUnit@@6B@')})
                           if i % 2 == 0 else 0}, vt='??_7unit_Ship@@6B@')
        n = w.obj(0x120, {0x2c: obj, 0x84: cu, 0xa8: kind, 0x114: 0.0, 0x118: 0.0,
                          0x11c: -2.0 if i % 3 else 1.5})
        noises.append(n)
    head = w.obj(0x10)
    nodes = w.autolist(head, noises, vt='??_7SSimAutoList@@6B@')
    w.set(me, 0x148, noises[0] if old else 0)
    ex = list(ex) + ['--set', '?s_p44984@CSimController@@2PAXA=0x%08x' % nodes[0],
                     '--set', '?s_p45988@CSimController@@2PAXA=0'] + KLIST + bump_alloc(w) + DEL_ORDERS
    if ours_e8:
        q = w.obj(0xa8, {4: 0, 8: me + 0xe8, 0x4c: 0}, vt='??_7CAIPoint@@6B@')
        w.vts.append((q + 0x20, '??_7CSimLink@@6B@'))
        w.set(me, 0xe8, q)
    return w, ids, ex


# the original's CAIShipGroup ctor stores the vftable 0x10036c5c into its link (+0x14): a second, unnamed table
# whose 11 slots are CSimLink's (0x100332cc) one by one (a link class without overrides in the original's
# source); ours stores CSimLink's: named as the same table for the comparison (P10.md)
LINK_DUP = ['--mapname', 'CSimLinkVt2=10036c5c,??_7CSimLink@@6B@']


def bump_alloc(w):
    """--code for EngAlloc (cdecl): eax = *ctr, *ctr += 0x200, from an arena (generated memory, alike on both sides)"""
    arena = w.obj(0x4000)
    ctr = w.obj(0x10, {0: arena})
    return ['--code', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=a1%s8105%s00020000c3' % (
        struct.pack('<I', ctr).hex(), struct.pack('<I', ctr).hex())]


def vf32_world(form, mykind, pc, grp, light, wp, lead_other=False, mfollow=False, e8=False, f174=50.0):
    w, ids, ex = ship_world(form=form, fc=True, kind=mykind, light=light, lead_other=lead_other)
    me, unit = ids['me'], ids['unit']
    target = w.obj(0x600, {0x130: w.obj(0x100, {0x5c: 3})}, vt='??_7unit_Ship@@6B@')
    for off, v in ((0x15c, me), (0x150, 0), (0x154, 0), (0x158, 0), (0x178, 0.6), (0x17c, 0.0), (0x180, 0.8),
                   (0x184, 100.0), (0x174, f174), (0xe8, 0), (0x164, 0), (0x14c, 0)):
        w.set(me, off, v)
    w.vts.append((me + 0x150, '??_7SSimAutoList@@6B@'))
    for off, v in ((0xb0, 100.0), (0xb4, 0.0), (0xb8, 200.0)):
        w.set(unit, off, v)
    grp_ = ids['group']
    w.set(grp_, 0x7c, 12.0)
    if wp:
        pos = w.obj(0x20, {8: struct.pack('<d', 5000.0), 0x10: struct.pack('<d', 9000.0), 0x18: 0.0})
        w.set(grp_, 0x28, w.obj(8, {0: pos}))
        w.set(grp_, 0x2c, 1)
        w.set(grp_, 0x34, 0)
    else:
        w.set(grp_, 0x2c, 0)
        w.set(grp_, 0x34, 0)
    if form:
        for i, g in enumerate(ids['groups'][1:]):
            u = w.obj(0x600, {0x130: g, 0xb0: 300.0 + 400 * i, 0xb4: 0.0, 0xb8: -200.0 * i, 0x2a8: 4.0},
                      vt='??_7unit_Ship@@6B@')
            c = w.obj(0x240, {0xa8: 2, 0xf8: u, 0x84: u, 0xa4: g, 0x48: ids['game'], 0xe8: 0, 0x14c: 0,
                              0x150: 0, 0x154: 0, 0x158: 0, 0x184: 300.0 * i, 0x174: 80.0 - 60 * i,
                              0x164: 0 if i == 0 else w.obj(0x108, {}, vt='??_7CAIShipGroup@@6B@')},
                      vt='??_7cmdr_AIShip@@6B@')
            w.set(c, 0x15c, c)
            w.vts.append((c + 0x150, '??_7SSimAutoList@@6B@'))
            w.set(g, 4, c)
            if lead_other and i == 0:   # (the leader answers: a table whose slot 32 returns true, compared as a call)
                lvt, lbase = w.vtable(60, pops={32: 4})
                w.vts[:] = [(a_, s_) for a_, s_ in w.vts if a_ != c]
                w.set(c, 0, lvt)
                ex = list(ex) + ['--code', 'indirect:0x%08x=b001c20400' % (lbase + 4 * 32)]
    p = w.obj(0xa8, {0xc: pc, 0x14: 1, 0x1c: 1, 0x4c: 0 if grp == 'null' else target, 0x74: 900.0, 0x78: 0.0,
                     0x7c: 3800.0, 0x98: 3000.0, 0x9c: 3.0, 0x8c: 0.0, 0x90: 0.0, 0x94: 1.0}, vt='??_7CAIPoint@@6B@')
    w.vts.append((p + 0x20, '??_7CSimLink@@6B@'))
    if e8:              # (our contact list already holds a point on this unit: reused, not a new one)
        q = w.obj(0xa8, {0xc: 1, 0x4c: target, 4: 0, 8: me + 0xe8}, vt='??_7CAIPoint@@6B@')
        w.vts.append((q + 0x20, '??_7CSimLink@@6B@'))
        w.set(me, 0xe8, q)
    if grp:
        mc = me
        if mfollow:     # (the group's member: another ship commander, already following a group of its own)
            mu = w.obj(0x600, {0x130: ids['group'], 0xb0: 700.0, 0xb4: 0.0, 0xb8: 900.0}, vt='??_7unit_Ship@@6B@')
            fg = w.obj(0x108, {0xc: 2, 0x104: 0}, vt='??_7CAIShipGroup@@6B@')
            w.vts.append((fg + 0x14, '??_7CSimLink@@6B@'))
            mc = w.obj(0x240, {0xa8: 1, 0xf8: mu, 0x84: mu, 0xa4: ids['group'], 0x48: ids['game'], 0xe8: 0,
                               0x14c: 0, 0x150: 0, 0x154: 0, 0x158: 0, 0x164: fg, 0x184: 0.0, 0x174: 9.0e3},
                       vt='??_7cmdr_AIShip@@6B@')
            w.set(fg, 0x14 + 0x2c, mc)
            w.set(fg, 0x14 + 0x30, 0)
            w.set(fg, 0x14 + 0x34, 0)
            w.set(mc, 0x15c, mc)
            w.vts.append((mc + 0x150, '??_7SSimAutoList@@6B@'))
        mem = w.obj(0x10, {0xc: mc, 4: 0})
        g = w.obj(0x108, {0xc: 3, 0x10: 100.0, 0x104: mem, 0x58 + 0x4c: target if grp == 'same' else 0,
                          0x58 + 0xc: 1 if grp != 'other' else 3}, vt='??_7CAIShipGroup@@6B@')
        w.vts.append((g + 0x14, '??_7CSimLink@@6B@'))
        w.vts.append((g + 0x58, '??_7CAIPoint@@6B@'))
        w.autolist(me + 0x160, None, nodes=[g])
    else:
        w.set(me, 0x160, 0)
    return w, ids, ex + KLIST + bump_alloc(w) + DEL_ORDERS + LINK_DUP + [
        '--follow', '?NewPoint@cmdr_AIShip@@UAEPAVCAIPoint@@XZ',     # (the members' new points: real code, on
        '--follow', '?Activate@cmdr_AIFight@@QAEXPAVCAIPoint@@@Z'], p   # the bump allocator)


for form in (None, 3):
    for mykind in (2, 1):
        for pc in (1, 2, 3):
            for grp in (None, 'same', 'other'):
                for light in ((0.1, 0.5) if pc <= 2 else (0.5,)):
                    w, ids, ex, p = vf32_world(form, mykind, pc, grp, light, wp=(pc != 2))
                    ai_run('1001aae0', w, ids, ex, a=(k(p),), more=['--cases', '8', '--max-insns', '400000'])
# (the leader's commander answering for the formation; a null contact on a group; the nearest group member
# following a group already; a contact already in our list; tall ships for the star-shell role)
for lead_other, grp, mfollow, e8, f174 in ((True, None, False, False, 50.0), (False, 'null', False, False, 50.0),
                                           (False, 'other', True, False, 50.0), (False, 'other', True, True, 9e3),
                                           (False, None, False, True, 9e3), (False, 'same', False, True, 9e3)):
    for pc in (1, 2):
        for light in (0.1, 0.5):
            w, ids, ex, p = vf32_world(3 if lead_other else None, 1 if mfollow else 2, pc, grp, light, wp=False,
                                       lead_other=lead_other, mfollow=mfollow, e8=e8, f174=f174)
            ai_run('1001aae0', w, ids, ex, a=(k(p),),
                   more=['--cases', '8', '--max-insns', '400000'])
# cmdr_AIShip::LeaveFormation (P10 coverage): we lead a formation of four groups whose commanders are ship
# commanders (damaged / kind 2 / eligible at various offsets, or none eligible: the formation is disbanded);
# our led groups and orders are handed to the successor (Kernel's list code real)
def lf_world(cands, groups, orders, neg=False, lead_mine=False):
    w, ids, ex = ship_world(form=4, lead_other=lead_mine)
    me = ids['me']
    if lead_mine:       # (the formation's leader is another group whose commander is we: the compiler's second copy)
        cands = cands[1:]
        w.set(ids['groups'][1], 4, me)
    for i, (dmg, kind) in enumerate(cands):
        g = ids['groups'][i + 1 + (1 if lead_mine else 0)]
        u = w.obj(0x600, {0x130: g}, vt='??_7unit_Ship@@6B@')
        sg = -1.0 if neg and i % 2 else 1.0
        c = w.obj(0x240, {0xa8: kind, 0xf8: u, 0x84: u, 0xa4: g, 0x48: ids['game'], 0x14c: 0, 0x160: 0,
                          0x18c: dmg, 0x184: 50.0 * (i + 1), 0x174: sg * (300.0 - 100 * i), 0x16c: sg * 40.0 * (i + 1),
                          0x170: 1.0}, vt='??_7cmdr_AIShip@@6B@')
        w.set(g, 4, c)
    w.set(me, 0x16c, 5.0)
    w.set(me, 0x170, 6.0)
    w.set(me, 0x174, 7.0)
    if groups:
        gs = [w.obj(0x108, {0xc: 2}, vt='??_7CAIShipGroup@@6B@') for _ in range(groups)]
        w.autolist(me + 0x160, None, nodes=gs)
    else:
        w.set(me, 0x160, 0)
    if orders:
        os_ = [w.obj(0x40, {0xc: 2}, vt='??_7CAIShipPos@@6B@') for _ in range(orders)]
        w.autolist(me + 0x14c, None, nodes=os_)
    else:
        w.set(me, 0x14c, 0)
    return w, ids, ex + KLIST


for cands in (((0.0, 1), (0.2, 1), (0.0, 2)), ((0.3, 1), (0.0, 2), (0.1, 5)), ((0.0, 5), (0.0, 1), (0.0, 1))):
    for groups, orders in ((0, 0), (2, 1)):
        w, ids, ex = lf_world(cands, groups, orders)
        ai_run('10019df0', w, ids, ex, more=['--cases', '8'])
        w, ids, ex = lf_world(cands, groups, orders, lead_mine=True)
        ai_run('10019df0', w, ids, ex, more=['--cases', '8'])
    # (the formation box / centre over ship commanders at offsets on both sides, some damaged or kind 2)
    for neg in (False, True):
        w, ids, ex = lf_world(cands, 0, 0, neg=neg)
        w.set(ids['me'], 0xf8, ids['unit'])
        add('1001bc50', w.opts() + ex + ['--reg', 'eax=0x%08x' % ids['me'], '--reg', 'edx=0x3f7f0000',
                                         '--follow-tree', '2', '--cases', '8'])
        add('1001bd40', w.opts() + ex + ['--reg', 'eax=0x%08x' % ids['me'], '--reg', 'ecx=0x3f7f0000',
                                         '--follow-tree', '2', '--cases', '8'])
# vf37 without orders in a formation led by another ship (P10 coverage): the station kept on the leader
# (SimAIShipKeep executed), as an escort (kind 2: the sweep order drawn) or not; the leader's group led by
# us (no keeping) as the other case
for kind in (2, 1):
    for near in (0, 1):
        w, ids, ex = ship_world(form=3, lead_other=True, kind=kind, order=None)
        g1 = ids['groups'][1]
        lu = w.obj(0x600, {0x130: g1, 0x2a8: 6.0, 0xb0: 10.0 if near else 900.0, 0xb4: 0.0,
                           0xb8: 20.0 if near else 1500.0, 0x94: 0.0, 0xac: 1.0, 0x8c: 1.0, 0xa4: 0.0,
                           0xf4: 0.0, 0xf8: 0.0, 0xfc: 6.0}, vt='??_7unit_Ship@@6B@')
        lc = w.obj(0x240, {0xf8: lu, 0x84: lu, 0xa4: g1, 0xa8: 1, 0x48: ids['game']}, vt='??_7cmdr_AIShip@@6B@')
        w.set(g1, 4, lc)
        w.set(ids['me'], 0x16c, 30.0)
        w.set(ids['me'], 0x170, 0.0)
        w.set(ids['me'], 0x174, -200.0 if near else -50.0)
        ai_run('1001cab0', w, ids, ex + KLIST + bump_alloc(w) + DEL_ORDERS, a=('f:0.5:3',),
               more=['--cases', '8', '--max-insns', '200000'])
for kinds in ((0, 1, 7, 3), (7, 0, 1, 2)):
    for fog in (5.0, 300.0, 5000.0):
        for light in (0.00001, 0.5, 2.0):
            for ours_e8, old in ((0, 0), (1, 1)):
                w, ids, ex = vf30_world(kinds, fog, light, ours_e8, old)
                ai_run('1001a490', w, ids, ex, a=('f:0.6:1',), more=['--cases', '8', '--max-insns', '60000'])
# Merge(this on the stack, p eax)
for has in (0, 1):
    w, ids, ex = ship_world(fc=True)
    g = w.obj(0x108, {0x2c + 0x14: ids['unit'] if has else 0, 0xc: 2}, vt='??_7CAIShipGroup@@6B@')
    pt = w.obj(0xa8, {0x4c: ids['unit'] if has else 0}, vt='??_7CAIPoint@@6B@')
    add('10019130', w.opts() + ['--reg', 'eax=0x%08x' % pt, '--follow-tree', '2'] + args(k(g)))
# (P10 coverage) Merge with members whose current target point is on the same unit: the new point is better
# (count / age), worse, or equal and older; the group's point count kept when the best member's is lower
for pc, pf10, gpc, f100 in ((3, 5.0, 1, 10.0), (1, 50.0, 3, 10.0), (2, 1.0, 3, 100.0), (2, 9.0, 1, 10.0)):
    w, ids, ex = ship_world(fc=True)
    tgt = ids['unit']
    nodes = []
    for i, (qc, qf10) in enumerate(((2, 20.0), (2, 4.0), (1, 30.0))):
        q = w.obj(0xa8, {0xc: qc, 0x10: qf10, 0x14: 1, 0x4c: tgt if i < 2 else 0}, vt='??_7CAIPoint@@6B@')
        w.vts.append((q + 0x20, '??_7CSimLink@@6B@'))
        c = w.obj(0x240, {0xfc: q}, vt='??_7cmdr_AIShip@@6B@')
        nodes.append(c)
    mh = w.obj(0x10)
    mn = w.autolist(mh, nodes, vt='??_7SSimAutoList@@6B@')
    g = w.obj(0x108, {0x104: mn[0], 0xc: 2, 0x58 + 0xc: gpc, 0x100: f100, 0x14 + 0x2c: 0}, vt='??_7CAIShipGroup@@6B@')
    w.vts.append((g + 0x58, '??_7CAIPoint@@6B@'))
    w.vts.append((g + 0x58 + 0x20, '??_7CSimLink@@6B@'))
    pt = w.obj(0xa8, {0xc: pc, 0x10: pf10, 0x4c: tgt}, vt='??_7CAIPoint@@6B@')
    w.vts.append((pt + 0x20, '??_7CSimLink@@6B@'))
    add('10019130', w.opts() + ex + KLIST + ['--reg', 'eax=0x%08x' % pt, '--follow-tree', '2', '--cases', '8'] +
        args(k(g)))
# the ship commander ctors (this esi; the copy's source eax) and CAIShipGo's
w, ids, ex = ship_world()
add('100193b0', w.opts() + ['--reg', 'esi=0x3f700000', '--follow-tree', '3', 'nofp'] + args('p', 'p'))
add('100194e0', w.opts() + ['--reg', 'esi=0x3f700000', '--reg', 'eax=0x%08x' % ids['me'], '--follow-tree', '3', 'nofp'])

# Detect with sensors (P10 coverage): the armament's four sensor slots (lookout / radar / hydrophone / sonar;
# one switched off, one empty), Normalize and VectorInverseRotate as Kernel code writing fixed directions
# (in / out of the bearing window), the detection factors of g_SimDetection set (all, or none), the fog range,
# the contact's last-pass flags (none / this sensor / another), the contact on this unit or another
DET = '?g_SimDetection@@3PAUSSimDetection@@A'


def detect_world(dist, bear, factors, n18, same, sens, player=None):
    from mk import code_write
    w, ids, ex = ship_world('cmdr_AIFight', npts=1, flags=1, side=0)
    if player is not None:      # (the contact is the player's boat: its commander's +0x198 point, linked to
        pobj = w10.kobj(w)      # us / to no one / to another commander)
        w.set(ids['game'], 0x7f8, pobj)
    else:
        pobj = None
    pt = ids['pts'][0]
    w2u = w.obj(0x600, {0x130: w.obj(0x100, {0x5c: 3}), 0xb0: 900.0, 0xb4: 5.0, 0xb8: 2400.0,
                        0x10c: -5.0, 0x110: -8.0, 0x114: -20.0, 0x118: 5.0, 0x11c: 12.0, 0x120: 20.0,
                        0x124: 6.0, 0x128: 10.0, 0x12c: 40.0, 0xf4: 2.0, 0xf8: 0.0, 0xfc: 3.0},
                 vt='??_7unit_Ship@@6B@')
    u = w.obj(0x240, {0x84: w2u, 0xa4: w.obj(0x100, {0x5c: 3}), 0xa8: 1, 0xc8: struct.pack('<d', 10.0),
                      0x198 + 0x4c: 0}, vt='??_7cmdr_AIUnit@@6B@')
    if pobj is not None:
        w.set(w2u, 0x2c, pobj)
        w.set(u, 0x198 + 0x4c, {'me': ids['me'], 'none': 0, 'other': ids['unit']}[player])
        for off in (0x198 + 0x30 + 0x20, 0x198 + 0x34 + 0x20, 0x198 + 0x64, 0x198 + 0x68, 0x198 + 0x6c,
                    0x198 + 0x70):
            w.set(u, off, 0)
        w.vts.append((u + 0x198, '??_7CAIPoint@@6B@'))
        w.vts.append((u + 0x198 + 0x20, '??_7CSimLink@@6B@'))
    sensors = []
    for t in range(4):
        if t == 3:
            sensors.append(0)
            continue
        s = w.obj(0x100, {0xac: t, 0xb0: 10.0, 0xb4: 8000.0, 0xb8: -50.0 if t == 2 else 0.0, 0xbc: 100.0,
                          0xc0: -0.5, 0xc4: 1.0, 0xc8: -1.0, 0xcc: 1.0, 0xd0: 0.0, 0xd4: sens,
                          0xd8: bytes([0 if t == 1 and not factors else 1])})
        sensors.append(s)
    arm = w.obj(0x20, {0: 0, 4: 0, 8: 0, 0xc: sensors[0], 0x10: sensors[1], 0x14: sensors[2], 0x18: sensors[3]})
    w.set(ids['me'], 0xd8, arm)
    w.set(pt, 0x18, n18)
    w.set(pt, 0x4c, u if same else 0)
    w.set(pt, 0x10, 30.0)
    for off, v in ((0x74, 905.0), (0x78, 4.0), (0x7c, 2390.0)):
        w.set(pt, off, v)
    w.set(ids['simman'], 0xdb4, 5000.0)
    w.set(ids['simman'], 0xdb8, 1.5)
    ex = list(ex) + [
        '--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' + code_write(0, [0.6, 0.0, 0.8], ret_float=dist),
        '--code', 'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z=' + code_write(0, [0.3, 0.1, bear])]
    if factors:
        ex += ['--mapname', 'SimDetection=1003c128,%s' % DET]     # (the original's array: no report name)
        for t in range(3):
            for i, v in enumerate((0.5, 0.2, 0.0, 0.01, 0.5, 0.8, 0.3, 0.02, 0.5, 0.5, 0.7)):
                if i == 2:
                    continue
                ex += ['--set', '%s+%d=0x%08x' % ('SimDetection', 44 * t + 4 * i, struct.unpack('<I', struct.pack('<f', v))[0])]
    return w, ids, ex, pt, u


for player in ('me', 'none', 'other'):
    for factors in (0, 1):
        w, ids, ex, pt, u = detect_world(3000.0, 0.9, factors, 1, 1, 0.0, player=player)
        add('10016d40', w.opts() + ex + KLIST + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=0x%08x' % pt,
                                                 '--follow-tree', '2', '--cases', '8'] +
            args(k(ids['me']), k(u), 'f:0:10'))
for dist, bear in ((3000.0, 0.9), (3000.0, -0.9), (0.05, 0.9), (9000.0, 0.9)):
    for factors in (0, 1):
        for n18 in (0, 1, 2):
            for same in (0, 1):
                if dist != 3000.0 and (n18 or same):
                    continue
                w, ids, ex, pt, u = detect_world(dist, bear, factors, n18, same, 0.0 if n18 != 2 else 0.3)
                add('10016d40', w.opts() + ex + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=0x%08x' % pt,
                                                 '--follow-tree', '2', '--cases', '8'] +
                    args(k(ids['me']), k(u), 'f:0:10'))     # (this, u, t on the stack; p in eax)

# AIFight: Detect(p eax, u, t), vf33, Engage(pos eax, delay, range), the CAIPoint ctor (this esi, list eax)
for nr in (0.0, 0.25):
    for side in (0, 3):
        for flags in (0, 1, 0x10):
            w, ids, ex = ship_world('cmdr_AIFight', npts=1, flags=flags, side=side)
            pt = ids['pts'][0]
            w2u = w.obj(0x600, {0x130: w.obj(0x100, {0x5c: 3})}, vt='??_7unit_Ship@@6B@')
            u = w.obj(0x240, {0x84: w2u, 0xa4: w.obj(0x100, {0x5c: 3 ^ side})}, vt='??_7cmdr_AIUnit@@6B@')
            add('10016d40', w.opts() + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=0x%08x' % pt,
                                        '--follow-tree', '2'] + args(k(ids['me']), k(u), 'f:0:10') +
                (['--nan-rate', str(nr)] if nr else []))
    for dd in (0, 1):
        for npts in (0, 2):
            for eng in (0, 1):
                w, ids, ex = ship_world('cmdr_AIFight', npts=npts, dd=dd, flags=1)
                # the armament (+0xd8, the unit's +0x2b8): two guns (wpn_Cannon vftable; an AA gun and a
                # cannon, ammunition of each kind but the last; one under AI control, one not), no lights;
                # the engaged list (+0xf0): none, or one gun firing (kept) and one reloaded (released)
                def gun(cls, fl, firing, reload):
                    return w.obj(0x200, {0x130: fl, 0x134: cls, 0x13c: 8, 0x144: 4, 0x14c: 0, 0x16c: reload,
                                         0x178: 12, 0x17c: 0, 0x180: 1.5, 0x19c: firing, 0x1a0: 0},
                                 vt='??_7wpn_Cannon@@6B@')
                arm = ids['unit'] + 0x2b8
                w.set(ids['me'], 0xd8, arm)
                w.autolist(arm + 4, [gun(0, 0, 0, 0.0), gun(1, 2, 0, 0.0), gun(1, 0, 1, 0.0)])
                w.set(arm, 8, 0)
                if eng:
                    w.autolist(ids['me'] + 0xf0, [gun(1, 0, 1, 0.0), gun(0, 0, 0, 0.0)])
                else:
                    w.set(ids['me'], 0xf0, 0)
                ai_run('10018170', w, ids, ex, nan=nr)
    if nr == 0.0:
        # (P10 coverage) contacts of every kind / state / range, guns of both classes with each ammunition
        # mix and loaded kind, a gun firing at the loaded kind, the searchlights by night / day
        for night, mix in ((1, 0), (1, 1), (0, 2), (1, 3)):
            w, ids, ex = ship_world('cmdr_AIFight', npts=0, dd=1, flags=1, light=0.1 if night else 0.5)
            me = ids['me']
            tu = w.obj(0x600, {0x8c: 1.0, 0x94: 0.0, 0xa4: 0.0, 0xac: 1.0, 0xb4: 2.0, 0x10c: -5.0, 0x110: -3.0,
                               0x114: -20.0, 0x118: 5.0, 0x11c: 8.0, 0x120: 20.0}, vt='??_7unit_Ship@@6B@')
            tc = w.obj(0x240, {0x84: tu}, vt='??_7cmdr_AIUnit@@6B@')
            pts = []
            for i, (fl, kind, dist) in enumerate(((1, 1, 1500.0), (0x3, 5, 800.0), (0, 2, 4500.0), (1, 3, 1900.0))):
                p = w.obj(0xa8, {0x14: fl ^ (mix & 1), 0x1c: kind, 0x98: dist + 100 * mix, 0xa4: 0.3 * i,
                                 0x4c: tc, 0x74: 100.0 * i, 0x78: -10.0 * (kind == 5), 0x7c: dist,
                                 0x8c: 0.0, 0x90: 0.0, 0x94: 1.0, 0x9c: 3.0}, vt='??_7CAIPoint@@6B@')
                w.vts.append((p + 0x20, '??_7CSimLink@@6B@'))
                pts.append(p)
            w.autolist(me + 0xe8, None, nodes=pts[:1 + mix])

            def gun2(cls, a0, a1, a2, loaded, firing):
                return w.obj(0x200, {0x130: 0, 0x134: cls, 0x13c: a0, 0x144: a1, 0x14c: a2, 0x16c: 0.0, 0x178: 4 + 8 * cls,
                                     0x17c: cls, 0x180: 0.5, 0x19c: firing, 0x1a0: loaded, 0x154: 1},
                             vt='??_7wpn_Cannon@@6B@')
            arm = ids['unit'] + 0x2b8
            w.set(me, 0xd8, arm)
            w.autolist(arm + 4, [gun2(0, 5, 0, 3, 1, 0), gun2(1, 0, 4, 0, 0, 1), gun2(1, 6, 2, 2, 2, mix & 1),
                                 gun2(0, 0, 0, 0, 0, 0)])
            lights = [w.obj(0x200, {0x130: 0}, vt='??_7wpn_Searchlight@@6B@') for _ in range(2)]
            w.autolist(arm + 8, lights)
            w.set(me, 0xf0, 0)
            ai_run('10018170', w, ids, ex + KLIST, more=['--cases', '8', '--max-insns', '200000'])
    for d, f4, rng in (('f:0:2', None, 'f:0:5000'), (k(0.0), None, 'f:0:5000'), ('f:0:2', 0.0, 'f:0:5000'),
                       ('f:0:2', 0.0, k(0.0))):
        w, ids, ex = ship_world('cmdr_AIFight')
        if f4 is not None:
            # (free to engage: +0xf4 0; the lights: none and one target, each case; the armament: a gun under
            # AI control with a mount, one not under AI control, one without a mount)
            w.set(ids['me'], 0xf4, f4)
            sm = ids['simman']
            w.set(sm, 0x60, 2)
            w.set(sm, 0x64 + 0x2c, 0)
            w.set(sm, 0x64 + 0x44 + 0x2c, w.obj(0x100, {}, vt='??_7CSimLink@@6B@'))
            arm = ids['unit'] + 0x2b8
            w.set(ids['me'], 0xd8, arm)
            guns = [w.obj(0x200, {0x130: fl, 0x154: mnt}, vt='??_7wpn_Cannon@@6B@')
                    for fl, mnt in ((2, 1), (0, 0), (0, 1))]
            w.autolist(arm + 4, guns)
        add('10018af0', w.opts() + list(ex) + ['--reg', 'ecx=0x%08x' % ids['me'], '--reg', 'eax=p', '--follow-tree', '2'] +
            args(k(ids['me']), d, rng) + (['--nan-rate', str(nr)] if nr else []))   # (this on the stack: ret 0xc)
w, ids, ex = ship_world('cmdr_AIFight')
add('10016950', w.opts() + ['--reg', 'esi=0x3f700000', '--reg', 'eax=p', '--follow-tree', '3', 'nofp'])

# AIHumanSub::Init, AIAirplane: the class ctor and vf37 (dt)
for form in (None, 3):
    w, ids, ex = ship_world('cmdr_AIHumanSub', form=form)
    w.set(ids['me'], 0xf0, 0)
    ai_run('10018ea0', w, ids, ex, more=INIT_MORE)
add('10015900', ['--reg', 'ecx=0x3f700000', '--follow-tree', '3', 'nofp'])
for nr in (0.0, 0.25):
    for order in (None, 1, 2, 3):
        for fc in (False, True):
            w, ids, ex = ship_world('cmdr_AIAirplane', order=order, fc=fc)
            ai_run('10015a00', w, ids, ex, a=('f:0:2',), nan=nr)


# cmdr_AIAirplane::vf37's attack (P10 coverage): a target point with its unit, the bomb bay (two bombs whose
# Release, slot 27, takes the bomb out of the bay), the dive / pull-up / lead / approach branches by the
# distance and side Normalize reports (Kernel code), level bomber or dive bomber, bomb run lined up or not
def airplane_world(dist, side, level, lined):
    from mk import code_write
    w, ids, ex = ship_world('cmdr_AIAirplane', fc=False)
    me, u = ids['me'], ids['unit']
    vt, base = w.vtable(30, pops={27: 4})
    bombs = [w.obj(0x100, {0: vt}) for _ in range(2)]
    w.autolist(u + 0x3d4, bombs)
    w.set(u, 0x3d0, 2)
    ex = list(ex) + ['--code', 'indirect:0x%08x=a1%s8b4004a3%sc20400' % (
        base + 4 * 27, struct.pack('<I', u + 0x3d4).hex(), struct.pack('<I', u + 0x3d4).hex())]
    pvt, _ = w.vtable(12, pops={3: 12})     # (sVirtual::Message: slot 3, 3 args)
    for off, v in ((0x318, 60.0), (0x2a8, 70.0), (0x340, w.obj(0x20, {0: pvt})), (0x3dc, 0.0),
                   (0xb0, 1000.0), (0xb4, 300.0), (0xb8, 2000.0), (0x8c, 1.0), (0x90, 0.0), (0x94, 0.0),
                   (0xa4, 0.0), (0xa8, 0.0), (0xac, 1.0), (0xf4, 0.0), (0xf8, -2.0), (0xfc, 60.0)):
        w.set(u, off, v)
    tu = w.obj(0x600, {0x118: 5.0, 0x11c: 6.0, 0x120: 20.0}, vt='??_7unit_Ship@@6B@')
    tc = w.obj(0x240, {0x84: tu}, vt='??_7cmdr_AIUnit@@6B@')
    fwd = 600.0 if lined else 3000.0
    t = w.obj(0xa8, {0x14: 1, 0x4c: tc, 0x74: 1000.0 + (0.0 if lined else 200.0), 0x78: 2.0, 0x7c: 2000.0 + fwd,
                     0x8c: 0.0, 0x90: 0.0, 0x94: 1.0, 0x9c: 5.0}, vt='??_7CAIPoint@@6B@')
    w.vts.append((t + 0x20, '??_7CSimLink@@6B@'))
    w.set(me, 0xfc, t)
    w.set(me, 0xbc, 0.8)
    w.set(me, 0x198, 80.0)
    w.byte(me, 0x19c, level)
    ex += ['--code', 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z=' + code_write(0, [0.0, 0.0, side], ret_float=dist)]
    return w, ids, ex


for dist, side in ((150.0, -1.0), (1000.0, 1.0), (500.0, -1.0), (1200.0, -1.0)):
    for level in (0, 1):
        for lined in (0, 1):
            w, ids, ex = airplane_world(dist, side, level, lined)
            ai_run('10015a00', w, ids, ex, a=('f:0.05:1',), more=['--cases', '8', '--max-insns', '60000'])
