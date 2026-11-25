"""cases9_defs.py: the per-function input generators of cases9.py (P9, docs/dll-rebuild/P9.md).

Each generator yields (label, run keyword arguments for h9.run).  Objects are hand-made in generated memory
(h9.Mem); vtables name the slots the code calls (decorated names: return kind, thiscall pops)."""
import struct

import h9
from c9lib import case, product, generic, ofat, CASES  # noqa: F401
from h9 import Mem, F, B, H, D  # noqa: F401

# --------------------------------------------------------------------------- standard vtables (Kernel.h, Sim.h)
BASE = {0: ('p:Dtor', 4), 1: ('i:GetClassID', 0), 2: ('b:IsKindOf', 4), 3: ('i:Message', 0xc),
        4: ('p:SweepSubObjects', 8)}


def ext(base, more):
    d = dict(base)
    d.update(more)
    return d


INST = ext(BASE, {5: ('p:Clone', 0), 6: ('p:GetRuntimeClass', 0), 7: ('i:Load', 8), 8: ('p:GetData', 8),
                  9: ('v:Action', 4), 10: ('v:DeleteMe', 0)})
OBJ = ext(INST, {11: ('v:AddChild', 4), 12: ('v:RemoveChild', 0xc), 13: ('v:ComputeSector', 4),
                 14: ('b:Render', 0xc), 15: ('v:AfterRender', 0xc), 16: ('p:HierarchySweep', 0xc)})
CTL = ext(INST, {11: ('v:Reset', 0), 12: ('v:Stop', 0), 13: ('v:Assign', 0xc), 14: ('b:BeforeRender', 0xc),
                 15: ('v:AfterRender', 0xc)})
SIMCTL = ext(CTL, {16: ('p:GetSimMan', 0), 17: ('p:Get44980', 0), 18: ('p:Get44984', 0), 19: ('p:Get44988', 4),
                   20: ('p:Get45988', 0), 21: ('v:Destroy', 4), 22: ('i:Init', 0), 23: ('v:Update', 4),
                   24: ('v:CreateNet', 0), 25: ('i:vf25', 0)})
UNIT = ext(SIMCTL, {25: ('f:GetEnergy', 0), 26: ('v:GetPointVelocity', 8), 27: ('f:vf27', 0x10),
                    28: ('f:GetImpulseFactor', 8), 29: ('v:ApplyImpulse', 8), 30: ('v:AddForce', 8),
                    31: ('p:AddDelayedImpulse', 0xc), 32: ('v:vf32', 8), 33: ('v:MoveTo', 8),
                    34: ('v:SetState', 0x10), 35: ('v:vf35', 4), 36: ('v:ToTarget', 4),
                    37: ('f:GetWetArea', 0xc), 38: ('f:GetLight', 4), 39: ('f:vf39', 0)})
# CSimNetCtl (Sim.h): 14 OnNetMessage, 15 SendNetMessage, 16 Refresh, 17 SerializeState
NETCTL = ext(CTL, {14: ('i:OnNetMessage', 4), 15: ('i:SendNetMessage', 0xc), 16: ('v:Refresh', 0),
                   17: ('v:SerializeState', 4)})


def fk(x):
    """An --args item: the float32 x exactly (k:<bits>)."""
    return 'k:%d' % struct.unpack('<I', struct.pack('<f', x))[0]


def vt(m, slots, extra=None, prefix='V'):
    s = dict(slots)
    s.update(extra or {})
    return m.vtable(s, prefix=prefix)


def mname(tag, prefix='V'):
    k, nm = tag.split(':', 1)
    r = {'f': 'M', 'i': 'H', 'b': '_N', 'v': 'X', 'p': 'PAX'}[k]
    return '?%s@%s@@UAE%sXZ' % (nm, prefix, r)


def stream(m, writing, error=0, pos=0, size=0x40, buf=None):
    """A CMsgStream (IMessageNet.h): +4 buffer, +8 size, +0xc pos, +0x10 writing, +0x18 error."""
    b = buf if buf is not None else m.obj({})
    return m.obj({4: b, 8: size, 0xc: pos, 0x10: B(writing), 0x18: B(error)})


def stream_cases():
    """(label, writing, error, pos, size): writing / reading, no error, an error already set, too short."""
    return [('w', 1, 0, 0, 0x80), ('r', 0, 0, 0, 0x80), ('w err', 1, 1, 0, 0x80), ('r err', 0, 1, 0, 0x80),
            ('w short', 1, 0, 0x7e, 0x80), ('r short', 0, 0, 0x7e, 0x80)]


def our(sym):
    """Our address of a map symbol."""
    orig, new = h9.sides()
    return new.by_name[sym]


def outvec(src_off, pop, argi=0, n=3, thiscall=True):
    """x86 code (hex) of a stub that writes n dwords of [ecx + src_off] (thiscall) to its argument argi (a
    pointer: an OUT vector) and returns with `ret pop`.  A plain stub leaves the caller's stack buffer as it was,
    and uninitialised stack differs between the two frame layouts (a harness artefact, not a difference)."""
    c = bytes([0x8b, 0x44, 0x24, 4 + 4 * argi])                     # mov eax, [esp + 4 + 4 * argi]
    for i in range(n):
        c += bytes([0x8b, 0x91]) + struct.pack('<I', src_off + 4 * i)   # mov edx, [ecx + off]
        c += bytes([0x89, 0x50, 4 * i]) if i else bytes([0x89, 0x10])    # mov [eax + 4i], edx
    c += (bytes([0xc2]) + struct.pack('<H', pop)) if pop else b'\xc3'
    return c.hex()


SIMWRITEINT ='100255b0=%08x'   # the original's out-of-line dword writer (MISSING in our reports): ours SimPutIntV


SER_HELPERS = ['?SimSerByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z', '?SimReadInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z',
               '?SimPutIntV@@YA_NPAUCMsgStream@MsgNet@@I@Z', '?SimReadByte@@YA_NPAUCMsgStream@MsgNet@@PAE@Z',
               '?SimWriteByte@@YA_NPAUCMsgStream@MsgNet@@E@Z', '?SimSerInt@@YA_NPAUCMsgStream@MsgNet@@PAX@Z',
               '?SimWriteFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z', '?SimReadFloats@@YA_NPAUCMsgStream@MsgNet@@PAMI@Z',
               '?SimSerDouble@@YA_NPAUCMsgStream@MsgNet@@PAN@Z', '?SimBlockBegin@@YAIPAUCMsgStream@MsgNet@@@Z',
               '?SimBlockEnd@@YAIPAUCMsgStream@MsgNet@@I@Z', '?SimSerShort@@YA_NPAUCMsgStream@MsgNet@@PAG@Z']
_FS = None


def follow_ser():
    """The stream helpers the SerializeState functions call (LTCG custom conventions on both sides: run for
    real, each side its own copy).  The original's out-of-line dword writer 0x100255b0 (SimWriteInt; no report
    binding in the original's reports at the start) pairs with our SimWriteInt, else SimPutIntV."""
    global _FS
    if _FS is None:
        orig, new = h9.sides()
        _FS = []
        for n in SER_HELPERS:
            ova, nva = h9.addrs(n)
            if ova and nva:
                _FS.append('%08x=%08x' % (ova, nva))
        if not any(x.startswith('100255b0') for x in _FS):
            w = new.by_name.get('?SimWriteInt@@YA_NPAUCMsgStream@MsgNet@@I@Z') or \
                new.by_name['?SimPutIntV@@YA_NPAUCMsgStream@MsgNet@@I@Z']
            _FS.append('100255b0=%08x' % w)
    return list(_FS)


# =========================================================================== BoldsLauncher
@case('1000bdc0')
def bolds_fire():
    # (Clone always returns an object: engine allocation)
    for o in product(sub=(0, 1), effect=(0, 1), bolds=(1, 3), net=(0, 1), master=(0, 1), bold=(0, 1),
                     clone=(1,)):
        if not o['sub'] and (o['effect'] or o['bolds'] != 1 or o['net'] or o['master'] or o['bold']):
            continue
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        clone = m.obj({}, vt=ovt) if o['clone'] else 0
        sub = m.obj({0x2c: m.obj({})}, vt=ovt) if o['sub'] else 0
        eff = m.obj({}, vt=ovt) if o['effect'] else 0
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')) if o['net'] else 0
        uvt = vt(m, UNIT, prefix='CSimUnitBase')
        unit = m.obj({0x130: m.obj({})}, vt=uvt, size=0x200)
        bold = m.obj({0x130: m.obj({})}, vt=uvt, size=0x200) if o['bold'] else 0
        target = m.obj({0x2c: m.obj({})}, vt=ovt)
        this = m.obj({0xac: sub, 0xb8: eff, 0xb0: o['bolds'], 0x54: net, 0x50: B(o['master']), 0x2c: target,
                      0x84: unit, 0xb4: F(2.5)}, size=0x100)
        ret_of = {'?Clone@sObject@@UAEPAXXZ': clone,
                  '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z': bold}
        code = {mname('v:GetPointVelocity', 'CSimUnitBase'): outvec(0xf4, 8)}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of, code=code))


@case('1002cd10')
def bolds_ser():
    for lab, w, err, pos, size in stream_cases():
        for n in (0, 5):
            m = Mem()
            ctl = m.obj({0xb0: n, 0xac: m.obj({})})
            this = m.obj({0x80: ctl})
            s = stream(m, w, err, pos, size, buf=m.obj({0: 0 if n == 0 else 0x05000000}))
            yield ('%s n %d' % (lab, n), dict(mem=m, ecx='k:%d' % this, args='k:%d' % s, follow=follow_ser()))


def ctl_list(m, kinds, prefix='C'):
    """An sAutoList chain (+4 next) of controllers whose IsKindOf (slot 2) returns kinds[i] (via ret_of of a
    per-kind vtable): returns (head, ret_of)."""
    head = 0
    ret_of = {}
    for i, k in reversed(list(enumerate(kinds))):
        p = '%s%s' % (prefix, 'Yes' if k else 'No')
        v = vt(m, CTL, prefix=p)
        ret_of[mname('b:IsKindOf', p)] = 1 if k else 0
        head = m.obj({4: head}, vt=v)
        if k:
            m.__dict__.setdefault('yes', []).insert(0, head)
    return head, ret_of


def base_init(name, vals=(0, 1)):
    return [(v, {name: v}) for v in vals]


INIT_SIMCTL = '?Init@CSimController@@UAEHXZ'


@case('1000c010')
def bolds_init():
    for r, ro in base_init(INIT_SIMCTL):
        for sub in (0, 1):
            m = Mem()
            subc = m.obj({0x2c: m.obj({})}, size=0x500) if sub else 0
            this = m.obj({0x2c: m.obj({})}, vt=vt(m, SIMCTL, prefix='wpn_BoldsLauncher'))
            ret_of = dict(ro)
            ret_of['?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z'] = subc
            yield ('init %d sub %d' % (r, sub), dict(mem=m, ecx='k:%d' % this, ret_of=ret_of))


# =========================================================================== Bomb
@case('1001f110')
def bomb_init():
    # the airplane controller is searched up the parents: in a's own lists (+0xa0, then +0x24 controllers)
    for r, ro in base_init('?Init@amun_DepthCharge@@UAEHXZ'):
        for where in ('noparent', 'empty', 'none', 'p1_a0', 'p1_24', 'p2_a0', 'p2_24', 'both'):
            for linked in (0, 1):
                m = Mem()
                ret_of = dict(ro)
                objs = []
                found = None
                for lvl in (1, 2):
                    a0 = [0, 1] if where == 'p%d_a0' % lvl or (where == 'both' and lvl == 1) else [0]
                    l24 = [0, 0, 1] if where == 'p%d_24' % lvl or where == 'both' else [0, 0]
                    if where == 'empty':
                        a0, l24 = [], []
                    m.yes = []
                    ha, r1 = ctl_list(m, a0, 'A%d' % lvl)
                    ya = list(m.yes)
                    m.yes = []
                    hc, r2 = ctl_list(m, l24, 'C%d' % lvl)
                    found = found or (ya + m.yes or [None])[0]
                    ret_of.update(r1)
                    ret_of.update(r2)
                    objs.append((ha, hc))
                p2 = m.obj({0x2c: 0, 0xa0: objs[1][0], 0x24: objs[1][1]})
                p1 = m.obj({0x2c: p2, 0xa0: objs[0][0], 0x24: objs[0][1]})
                target = m.obj({0x2c: 0 if where == 'noparent' else p1})
                this = m.obj({0x2c: target, 0x3c: B(1)}, size=0x200)
                if linked and not found:
                    continue
                if linked:
                    # m_Link (+0x58; its target +0x2c) already on the found controller: Set() skips the relink
                    m.put(this, {0x84: found})
                yield ('init %d where %s linked %d' % (r, where, linked),
                       dict(mem=m, ecx='k:%d' % this, ret_of=ret_of,
                            follow=['10002610=%08x' % our('?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z')]))


# =========================================================================== allocation failures
ENGALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'
ALLOC_CTR = 0x5ff00000


def nth_null_alloc(k):
    """--code for EngAlloc: the k-th call (0-based) returns NULL, the others distinct blocks 0x61000000 +
    0x100 * n (generated memory).  An intrinsic: its arguments are not recorded (the plain runs compare them)."""
    c = bytes([0xa1]) + struct.pack('<I', ALLOC_CTR)                 # mov eax, [ctr]
    c += bytes([0xff, 0x05]) + struct.pack('<I', ALLOC_CTR)          # inc dword [ctr]
    c += bytes([0x83, 0xf8, k])                                      # cmp eax, k
    c += bytes([0x74, 0x09])                                         # je null
    c += bytes([0xc1, 0xe0, 0x08])                                   # shl eax, 8
    c += bytes([0x05]) + struct.pack('<I', 0x61000000)               # add eax, 0x61000000
    c += b'\xc3\x31\xc0\xc3'                                         # ret; null: xor eax, eax; ret
    return {ENGALLOC: c.hex()}


def class_ctor(nalloc=40, follow=()):
    """A runtime-class constructor (ExportClass with a property chain): 3 generic runs, then one run per
    EngAlloc call that fails (each `new CxxProp` has its own null test)."""
    def g():
        for i in range(3):
            yield ('generic seed %d' % (i + 1), dict(seed=i + 1, follow=list(follow)))
        for k in range(nalloc):
            m = Mem()
            m.put(ALLOC_CTR, {0: 0})
            yield ('alloc %d null' % k, dict(mem=m, code=nth_null_alloc(k), follow=list(follow)))
    return g


def ctor_case(argspecs=('p,p', 'p,z'), n=2, **kw):
    """A constructor (list, owner): generic memory, owner given / null (the CSimController ctor's IsKindOf
    test of the owner), n seeds each."""
    def g():
        for a in argspecs:
            for i in range(n):
                d = dict(kw)
                d.update(args=a, seed=i + 1)
                yield ('args %s seed %d' % (a, i + 1), d)
    return g


for _a in ('1001eb20', '1000cc90', '1000eb90', '1001f650', '10020530', '100215c0'):
    CASES[_a] = ctor_case()
CASES['1000c1f0'] = ctor_case(('p', 'z'))        # CSimCannonNet(ctl)
@case('10021010')
def torpsteer_ctor():
    # LTCG convention on both sides: this in esi, the type in ecx
    for t in range(0, 8):
        for gs in (None, 0, 1):
            m = Mem()
            this = m.obj({}, size=0x100)
            g = 0 if gs is None else m.obj({0x28: gs})
            yield ('type %d gs %s' % (t, gs), dict(mem=m, regs={'ecx': str(t), 'esi': hex(this)},
                                                  ret_of={GETGS: g}))


GETGS = 'imp:utils.dll!?GetGameplaySettings@@YAPAUGameplaySettings@@XZ'


for _a in ('1000bbf0', '1000c440', '1000ea10', '1000f530', '10010310', '10010eb0', '10011580', '10013b80',
           '1001e9e0', '1001f340', '10020350', '10021180', '10022ec0', '100232b0', '10023580'):
    CASES[_a] = class_ctor()


# =========================================================================== net-class destructors
def follow_objmsg_dtor():
    """~CSimObjMsg (original 0x10002c70: `this` in esi, an LTCG convention; ours 0x10001050: ecx): run both."""
    return ['10002c70=%08x' % our('??1CSimObjMsg@@UAE@XZ')]


IMP_IDMGR = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
IMP_MSGR = 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'


def net_env(m):
    """ret_of for the MessageNet singletons with hand-made vtables (real pop counts): the ID manager's slot 0
    (Unregister(id), 1 argument) and the messenger's slot 2 (1 argument), Post (slot ...) as needed."""
    idm = m.obj({}, vt=m.vtable({0: ('v:Unregister', 4)}, prefix='IIDManager'))
    msgr = m.obj({}, vt=m.vtable({0: ('v:m0', 0), 1: ('v:m1', 0), 2: ('v:Remove', 4), 3: ('v:Post', 0xc)},
                                 prefix='IMessenger'))
    return {IMP_IDMGR: idm, IMP_MSGR: msgr}


# p9b round 2: MessageNet's real slot pops (p10sim/w10.py IIDMAN_POPS / IMSGR_POPS); the messenger's slot 7 is
# the network clock (a float, `time`)
IIDMAN_POPS = [4, 12, 4, 0, 8, 4, 12, 0, 0, 4, 4, 8, 4, 8, 0, 4, 0, 4, 0, 8, 16, 4, 8, 16, 4]
IMSGR_POPS = [4, 12, 4, 8, 8, 0, 0, 0, 4, 0, 4, 0, 4, 4, 4, 8, 8, 4]


def net_env2(m, time=12.5):
    idm = m.obj({}, vt=m.vtable({i: ('v:s%d' % i, p) for i, p in enumerate(IIDMAN_POPS)}, prefix='IIDManager2'))
    slots = {i: ('v:s%d' % i, p) for i, p in enumerate(IMSGR_POPS)}
    slots[7] = ('f:GetTime', 0)
    msgr = m.obj({}, vt=m.vtable(slots, prefix='IMessenger2'))
    return {IMP_IDMGR: idm, IMP_MSGR: msgr}, {mname('f:GetTime', 'IMessenger2'): fret(time)}


@case('1000c190', '1000c2c0', '1001ee80', '10020b60')
def net_dtors():
    for flag in (0, 1, 2, 3):
        for st in ((0xffff, 1, 0), (5, 0xff, 0x80), (5, 1, 0x80), (5, 1, 0)):
            m = Mem()
            f = {}
            for off in (0x40, 0x84, 0xcc):
                f.update({off + 0x38: H(st[0]), off + 0x3a: B(st[1]), off + 0x20: B(st[2])})
            this = m.obj(f, size=0x200)
            yield ('flag %d st %s' % (flag, st), dict(mem=m, ecx='k:%d' % this, args='k:%d' % flag,
                                                     follow=follow_objmsg_dtor(), ret_of=net_env(m)))


# =========================================================================== Bold
@case('1001e8a0')
def ammo_hit():
    for unit in (0, 1):
        for master in (0, 1):
            for rec in (0, 1, 2):
                if not unit and (master or rec):
                    continue
                m = Mem()
                nxt = m.obj({}, vt=vt(m, INST, prefix='CUnitIface')) if rec == 2 else 0
                f = m.obj({4: nxt}) if rec else 0
                u = m.obj({0x50: B(master), 0x130: f}, size=0x200) if unit else 0
                by = m.obj({0x58: u})
                this = m.obj({})
                yield ('unit %d master %d rec %d' % (unit, master, rec),
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % by))


def hydro_fields(m, n=2):
    """obj_Hydro's counted array (copied by its copy constructor): +0x29c count, +0x298 20-byte records."""
    return {0x29c: n, 0x298: m.obj({}) if n else 0}


def clone_case(follow, fields=hydro_fields):
    """A Clone (`new X(*this)`): EngAlloc succeeds (the copy constructor chain run for real: LTCG conventions
    differ) or fails."""
    def g():
        for null in (0, 1):
            for seed in (1, 2):
                m = Mem()
                this = m.obj(fields(m), size=0x400)
                kw = dict(mem=m, ecx='k:%d' % this, follow=list(follow), seed=seed)
                if null:
                    kw['ret_of'] = {ENGALLOC: 0}
                yield ('null %d seed %d' % (null, seed), kw)
    return g


CASES['1001e940'] = clone_case(['??0obj_Hydro@@QAE@AAV0@@Z'])


# =========================================================================== Shell
def hitmgr(m, hit):
    """CSimHitMgr (Amun.h): 14 Trace(from, to, radius, who) -> SSimHit*, 16 Explode(at, range, who, hit)."""
    v = m.vtable({14: ('p:Trace', 0x10), 16: ('v:Explode', 0x10)}, prefix='CSimHitMgr')
    return m.obj({}, vt=v), {mname('p:Trace', 'CSimHitMgr'): hit}


@case('100206f0')
def shell_update():
    vals = dict(dt=(0.0001, 0.03, 0.2), y=(5.0, 0.01, -0.4), splash=(0, 1), kind=(0, 1, 2),
                rng=(100.0, 0.001), effect=(0, 1), mgr=(0, 1), hit=(0, 1, 2), expl=(0, 1))
    bases = [dict(dt=0.2, y=5.0, splash=0, kind=0, rng=100.0, effect=0, mgr=0, hit=0, expl=0),
             dict(dt=0.2, y=0.01, splash=1, kind=1, rng=100.0, effect=0, mgr=1, hit=0, expl=0),
             dict(dt=0.03, y=5.0, splash=0, kind=0, rng=0.001, effect=1, mgr=1, hit=0, expl=0),
             dict(dt=0.2, y=5.0, splash=0, kind=0, rng=100.0, effect=0, mgr=1, hit=2, expl=1),
             dict(dt=0.2, y=-0.4, splash=1, kind=2, rng=0.001, effect=1, mgr=0, hit=1, expl=1)]
    for o in ofat(bases, **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        lst, ro = ctl_list(m, [[], [0], [0, 1]][o['kind']], 'Eff')
        clone = m.obj({0xa0: lst, 0x54: F(1.5)}, vt=ovt)
        target = m.obj({0x5c: F(1.0), 0x60: F(o['y']), 0x64: F(2.0), 0x2c: m.obj({})}, vt=ovt)
        hit = 0
        if o['hit']:
            hit = m.obj({0x3c: m.obj({}, vt=ovt) if o['hit'] == 2 else 0})
        mgr, ro2 = hitmgr(m, hit) if o['mgr'] else (0, {})
        game = m.obj({0x818: mgr}, size=0x900)
        this = m.obj({0x2c: target, 0x48: game, 0xac: m.obj({}, vt=ovt) if o['splash'] else 0,
                      0xb0: m.obj({}, vt=ovt) if o['expl'] else 0, 0xb4: m.obj({}, vt=ovt) if o['effect'] else 0,
                      0xb8: F(o['rng']), 0xbc: F(0.1), 0xc0: F(3.0), 0xc4: F(-5.0), 0xc8: F(1.0)},
                     vt=vt(m, SIMCTL, prefix='amun_Shell'), size=0x200)
        ret_of = dict(ro)
        ret_of.update(ro2)
        ret_of[mname('p:Clone', 'sObject')] = clone
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(o['dt']), ret_of=ret_of))


# =========================================================================== DepthCharge
@case('1001f970')
def dc_update():
    vals = dict(dt=(0.0001, 0.03, 0.2), y=(5.0, 0.01, -0.4, -29.99), ec=(0, 1), splash=(0, 1), kind=(0, 1, 2),
                bub=(0, 1), det=(100.0, 0.001), mgr=(0, 1), hit=(0, 1), above=(0, 1), under=(0, 1), water=(0, 1),
                vy=(-5.0, 2.0))
    bases = [dict(dt=0.2, y=5.0, ec=0, splash=0, kind=0, bub=0, det=100.0, mgr=0, hit=0, above=0, under=0,
                  water=0, vy=-5.0),
             dict(dt=0.2, y=0.01, ec=1, splash=1, kind=2, bub=1, det=100.0, mgr=1, hit=0, above=1, under=1,
                  water=1, vy=-5.0),
             dict(dt=0.03, y=-0.4, ec=0, splash=1, kind=1, bub=1, det=0.001, mgr=1, hit=1, above=1, under=1,
                  water=1, vy=-5.0),
             dict(dt=0.2, y=5.0, ec=1, splash=0, kind=0, bub=0, det=100.0, mgr=1, hit=1, above=1, under=0,
                  water=0, vy=2.0)]
    for o in ofat(bases, **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        lst, ro = ctl_list(m, [[], [0], [0, 1, 1]][o['kind']], 'Eff')
        clone = m.obj({0xa0: lst}, vt=ovt)
        target = m.obj({0x5c: F(1.0), 0x60: F(o['y']), 0x64: F(2.0), 0x2c: m.obj({})}, vt=ovt)
        hit = m.obj({}) if o['hit'] else 0
        mgr, ro2 = hitmgr(m, hit) if o['mgr'] else (0, {})
        game = m.obj({0x818: mgr}, size=0x900)
        o_ = lambda k: m.obj({}, vt=ovt) if o[k] else 0   # noqa: E731
        this = m.obj({0x2c: target, 0x48: game, 0xa8: F(0.5), 0xac: F(0.1), 0xb0: F(o['det']), 0xb8: F(30.0),
                      0xc0: o_('splash'), 0xc4: o_('bub'), 0xc8: o_('water'), 0xcc: o_('under'),
                      0xd0: o_('above'), 0xd4: F(1.0), 0xd8: F(o['vy']), 0xdc: F(0.5), 0xe0: F(0.2),
                      0xe4: F(-0.3), 0xe8: F(0.1), 0xec: B(o['ec'])},
                     vt=vt(m, SIMCTL, prefix='amun_DepthCharge'), size=0x200)
        ret_of = dict(ro)
        ret_of.update(ro2)
        ret_of[mname('p:Clone', 'sObject')] = clone
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(o['dt']), ret_of=ret_of))


@case('10020080')
def dc_hit():
    for d in ofat([dict(unit=1, dist='near', master=1, recs=2)], unit=(0, 1), dist=('near', 'far', 'zero', 'edge'),
                  master=(0, 1), recs=(0, 1, 2), rng=(30.0, 0.5)):
        unit, dist, master, recs = d['unit'], d['dist'], d['master'], d['recs']
        if True:
            if True:
                m = Mem()
                u = 0
                if unit:
                    nxt = m.obj({}, vt=vt(m, INST, prefix='CUnitIface')) if recs == 2 else 0
                    rec = m.obj({4: nxt}) if recs else 0
                    u = m.obj({0x50: B(master), 0x130: rec, 0x80: F(0.1), 0x84: F(0.2), 0x88: F(0.3)},
                              vt=vt(m, UNIT, prefix='CSimUnitBase'), size=0x200)
                p = {'near': (1.0, 2.0, 3.0), 'far': (500.0, 2.0, 3.0), 'zero': (0.0, 0.0, 0.0),
                     'edge': (30.0, 0.0, 0.0)}[dist]
                by = m.obj({0: F(p[0]), 4: F(p[1]), 8: F(p[2]), 0xc: F(0.5), 0x10: F(0.6), 0x14: F(0.7),
                            0x58: u})
                target = m.obj({0x5c: F(0.0), 0x60: F(0.0), 0x64: F(0.0)})
                # (Normalize is a stub: its length is the stub's st0, in [-8, 8); range 0.5 clamps it)
                this = m.obj({0x2c: target, 0xb8: F(d.get('rng', 30.0)), 0xbc: F(1000.0)}, size=0x200)
                yield ('%s' % d,
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % by,
                            follow=['?Hit@CSimAmmo@@UAEXPAVCSimController@@@Z']))


# =========================================================================== Hedgehog
def kinds_obj(m, ovt, a0, ctl, prefix):
    """An sObject whose _unk_0xa0 / controllers lists hold controllers with IsKindOf results a0 / ctl."""
    la, r1 = ctl_list(m, a0, prefix + 'A')
    lc, r2 = ctl_list(m, ctl, prefix + 'C')
    r1.update(r2)
    return m.obj({0xa0: la, 0x24: lc}, vt=ovt), r1


@case('1000fab0')
def hh_vf26():
    vals = dict(proto=(0, 1), launches=(0, 2), master=(0, 1), dmg=(0.1, 0.7),
                slots=('empty', 'half', 'odd', 'full'), speed=(60.0, 20.0), found=('a0', 'ctl', 'none', 'empty'))
    bases = [dict(proto=1, launches=2, master=1, dmg=0.1, slots='empty', speed=60.0, found='a0'),
             dict(proto=1, launches=2, master=0, dmg=0.7, slots='half', speed=20.0, found='ctl')]
    for o in ofat(bases, **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        clone, ro = kinds_obj(m, ovt, {'a0': [0, 1], 'ctl': [], 'none': [0], 'empty': []}[o['found']],
                              {'a0': [0], 'ctl': [0, 1], 'none': [0, 0], 'empty': []}[o['found']], 'HH')
        geo = m.obj({0x78: F(-0.4)})
        proto = m.obj({0x28: geo}, vt=ovt) if o['proto'] else 0
        slots = {}
        for i in range(24):
            full = {'empty': 0, 'half': i % 4 == 0, 'odd': i % 4 == 3, 'full': 1}[o['slots']]
            slots[0xd0 + 4 * i] = m.obj({}) if full else 0
        dmg = m.obj({0: F(o['dmg'])})
        f = {0xac: proto, 0xb4: o['launches'], 0x50: B(o['master']), 0xa4: dmg, 0xb8: F(172.0), 0xbc: F(61.0),
             0x148: F(o['speed']), 0x2c: m.obj({}, vt=ovt)}
        f.update(slots)
        this = m.obj(f, size=0x200)
        ret_of = dict(ro)
        ret_of[mname('p:Clone', 'sObject')] = clone
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of))


@case('1002b5e0')
def hh_ser():
    for lab, w, err, pos, size in stream_cases() + [('w late', 1, 0, 0, 0x15), ('r late', 0, 0, 0, 0x15)]:
        for fill in (0, 1, 2):
            m = Mem()
            ovt = vt(m, OBJ, prefix='sObject')
            f = {0xb4: 3, 0x134: F(1.5), 0x13c: F(0.5), 0x144: F(0.25), 0x14c: 2, 0x3c: B(1)}
            for i in range(24):
                if fill == 2 or (fill and i % 3):
                    o = m.obj({0x2c: m.obj({}, vt=ovt) if i % 2 else 0}, vt=ovt)
                    f[0xd0 + 4 * i] = m.obj({0x2c: o})
                else:
                    f[0xd0 + 4 * i] = 0
            ctl = m.obj(f, size=0x200)
            this = m.obj({0x80: ctl})
            buf = m.obj({0: 0x03000000, 4: 0x0000c03f, 8: 0, 0xc: 0x0000803e, 0x10: 0x02000000, 0x14: 1,
                         0x18: 0x5a5aa5}, size=0x100)
            s = stream(m, w, err, pos, size, buf=buf)
            yield ('%s fill %d' % (lab, fill), dict(mem=m, ecx='k:%d' % this, args='k:%d' % s, follow=follow_ser()))


# =========================================================================== copy constructors
CC_ATTACHED = '??0CSimAttached@@QAE@AAV0@@Z'
CC_AMMO = '??0CSimAmmo@@QAE@AAV0@@Z'
CC_TURRET = '??0obj_Turret@@QAE@AAV0@@Z'


def copy_case(conv, arrays, follow, extra=None):
    """A copy constructor with an LTCG convention: conv 'ebx' (this in ebx, the source on the stack), 'eax'
    (this in eax), 'stack' (this, source on the stack).  arrays: [(count offset, pointer offset)] of the owned
    blocks it duplicates: each run gives them counts 0 / 2 and pointers null / set; EngAlloc returns fresh
    blocks.  The base copy constructors run for real (follow)."""
    def g():
        for n in (0, 2):
            for p in (0, 1):
                for seed in (1, 2):
                    m = Mem()
                    f = dict(extra(m) if extra else {})
                    for co, po in arrays:
                        f[co] = n
                        f[po] = m.obj({}) if p else 0
                    other = m.obj(f, size=0x400)
                    this = m.obj({}, size=0x400)
                    kw = dict(mem=m, follow=list(follow), seed=seed)
                    if conv == 'ebx':
                        kw.update(regs={'ebx': hex(this)}, args='k:%d' % other)
                    elif conv == 'eax':
                        kw.update(regs={'eax': hex(this)}, args='k:%d' % other)
                    else:
                        kw.update(args='k:%d,k:%d' % (this, other))
                    yield ('n %d p %d seed %d' % (n, p, seed), kw)
    return g


def turret_arrays():
    return [(0x118, 0x114)]


CASES['10010660'] = copy_case('ebx', [(0xb4, 0xb8), (0xbc, 0xc0)], [CC_ATTACHED])          # wpn_KGun
CASES['1000ec60'] = copy_case('ebx', [(0xb4, 0xb8)], [CC_ATTACHED])                         # wpn_DCRack
CASES['100142c0'] = copy_case('ebx', turret_arrays(), [CC_ATTACHED])                         # obj_Turret
def game_date(m, y, mo):
    """A CGameSim with the campaign date (+0x82c year, +0x82e month; SimDateBefore)."""
    return m.obj({0x82c: H(y), 0x82e: H(mo)}, size=0x900)


@case('100216d0')
def torp_copy():
    base = copy_case('ebx', [(0xc4, 0xcc)], [CC_AMMO, '??0STorpSteer@@QAE@H@Z'])
    for lab, kw in base():
        yield lab, kw
    for t in range(12):
        for y, mo in ((1940, 3), (1941, 5), (1941, 4), (1943, 6), (1943, 7), (1944, 1)):
            if t not in (0, 1, 7) and (y, mo) not in ((1941, 5), (1941, 4)):
                continue
            m = Mem()
            g = game_date(m, y, mo)
            other = m.obj({0xa8: t, 0x48: g, 0xc4: 0, 0xcc: 0}, size=0x400)
            this = m.obj({0x48: g}, size=0x400)     # (m_pGame: the base copy ctor chain does not run to it)
            yield ('type %d date %d-%d' % (t, y, mo), dict(mem=m, regs={'ebx': hex(this)}, args='k:%d' % other,
                                                          follow=[CC_AMMO, '??0STorpSteer@@QAE@H@Z']))
            if t == 2:      # `new STorpSteer` fails (no speeds block: the only EngAlloc)
                yield ('type 2 date %d-%d alloc null' % (y, mo),
                       dict(mem=m, regs={'ebx': hex(this)}, args='k:%d' % other, ret_of={ENGALLOC: 0},
                            follow=[CC_AMMO, '??0STorpSteer@@QAE@H@Z']))
CASES['1000ce40'] = copy_case('eax', [(0x18c, 0x190), (0x118, 0x114)], [CC_TURRET, CC_ATTACHED])  # wpn_Cannon
CASES['10011d70'] = copy_case('stack', [(0xb0, 0xac), (0xb4, 0xb8), (0xd4, 0xd8), (0xf4, 0xf8), (0x100, 0x104)],
                              [CC_ATTACHED])                                                   # wpn_SubTorpedoSys


# =========================================================================== Torpedo
def torp_explode_obj(m, o):
    ovt = vt(m, OBJ, prefix='sObject')
    lst, ro = ctl_list(m, [[], [0], [0, 1, 1]][o.get('kind', 2)], 'Eff')
    clone = m.obj({0xa0: lst, 0x54: F(1.5)}, vt=ovt)
    target = m.obj({0x5c: F(1.0), 0x60: F(-3.0), 0x64: F(2.0), 0x2c: m.obj({})}, vt=ovt) if o.get('target', 1) else 0
    o_ = lambda k: m.obj({}, vt=ovt) if o.get(k, 1) else 0   # noqa: E731
    f = {0x2c: target, 0xd8: o_('water'), 0xdc: o_('under'), 0xe0: o_('above')}
    ro[mname('p:Clone', 'sObject')] = clone
    return f, ro


@case('10021ab0')
def torp_explode():
    vals = dict(target=(0, 1), y=(5.0, -1.0), above=(0, 1), water=(0, 1), under=(0, 1), kind=(0, 1, 2))
    for o in ofat([dict(target=1, y=5.0, above=1, water=1, under=1, kind=2),
                   dict(target=1, y=-1.0, above=1, water=1, under=1, kind=2)], **vals):
        m = Mem()
        f, ro = torp_explode_obj(m, o)
        this = m.obj(f, size=0x200)
        at = m.obj({0: F(1.0), 4: F(o['y']), 8: F(3.0)})
        # LTCG convention on both sides: (this, at) on the stack, ret 8
        yield ('%s' % o, dict(mem=m, args='k:%d,k:%d' % (this, at), ret_of=ro))


@case('10021c70')
def torp_detonate():
    for o in ofat([dict(hit=1, master=1, net=1, mgr=1, y=-1.0)], hit=(0, 1), master=(0, 1), net=(0, 1),
                  mgr=(0, 1), y=(5.0, -1.0)):
        m = Mem()
        f, ro = torp_explode_obj(m, {})
        mgr, ro2 = hitmgr(m, 0) if o['mgr'] else (0, {})
        ro.update(ro2)
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')) if o['net'] else 0
        f.update({0x48: m.obj({0x818: mgr}, size=0x900), 0x50: B(o['master']), 0x54: net})
        this = m.obj(f, size=0x200)
        hit = m.obj({0: F(1.0), 4: F(o['y']), 8: F(3.0)}) if o['hit'] else 0
        # LTCG convention on both sides: this in esi, the hit in ebx
        yield ('%s' % o, dict(mem=m, regs={'esi': hex(this), 'ebx': hex(hit)}, ret_of=ro,
                              follow=['?Explode@amun_Torpedo@@QAEXPAM@Z']))


# =========================================================================== FaTorpedo
@case('10023450')
def fa_copy():
    # LTCG convention on both sides: this in ebx, the source in eax
    for n in (0, 1, 3):
        for src in (0, 1):
            m = Mem()
            legs = m.obj({0: F(800.0), 4: F(1600.0), 8: F(1200.0)}) if src else 0
            other = m.obj({0x13c: n, 0x140: legs}, size=0x200)
            this = m.obj({}, size=0x200)
            yield ('n %d src %d' % (n, src), dict(mem=m, regs={'eax': hex(other), 'ebx': hex(this)}))


@case('100234d0')
def fa_set12c():
    for n in (0, 1, 3):
        for v in (0.0, 900.0, 1500.0, float('nan')):
            for legs in ((800.0, 1600.0, 1200.0), (800.0, 800.0, float('nan'))):
                m = Mem()
                p = m.obj({0: F(legs[0]), 4: F(legs[1]), 8: F(legs[2])})
                this = m.obj({0x13c: n, 0x140: p}, size=0x200)
                yield ('n %d v %g legs %s' % (n, v, legs), dict(mem=m, ecx='k:%d' % this, args=fk(v)))


# =========================================================================== AcousticTorpedo
@case('10023630')
def acoustic_init():
    for r, ro in base_init('?Init@amun_Torpedo@@UAEHXZ'):
        for sr in (100.0, 400.0, 900.0, float('nan')):
            for k in (0.5, 1.0, 700.0, float('nan')):
                m = Mem()
                this = m.obj({0x120: F(sr), 0x124: F(k)}, size=0x200)
                yield ('init %d sr %g k %g' % (r, sr, k), dict(mem=m, ecx='k:%d' % this, ret_of=ro))


# p9b: amun_AcousticTorpedo::vf29 (0x100236b0), the homing.  Units of s_p44980 (sAutoList nodes: +4 next,
# +0xC the unit) described by (ship, y, gc, thrust, drag, len, pos x, pos z, fwd x, fwd z); the torpedo's
# target object's local frame (+0x38: m, +0x5C: t).
ACU_UNIT = dict(ship=1, y=-2.0, gc=1.0, thrust=1.0e5, drag=100.0, ln=60.0, x=200.0, z=150.0, fx=0.6, fz=0.8)
ACU_SETS = {
    'one': [{}],
    'notship': [dict(ship=0)],
    'above': [dict(y=5.0)],
    'gc0': [dict(y=1.0)],                                   # y - gc == 0: processed
    'quiet': [dict(thrust=500.0)],                          # noise < 0.1
    'neg_thrust': [dict(thrust=-1.0e5)],                    # fabs
    'far': [dict(x=9000.0, z=9000.0)],                      # attenuated below 0.1
    'behind': [dict(fx=-0.6, fz=-0.8)],                     # source directivity
    'left': [dict(x=-200.0)],
    'ahead0': [dict(x=0.0, z=300.0)],                       # side == 0
    'two': [dict(), dict(x=-250.0, z=100.0, thrust=3.0e5)],
    'two_rev': [dict(x=-250.0, z=100.0, thrust=3.0e5), dict()],
    'mixed': [dict(ship=0), dict(y=5.0), dict(thrust=500.0), dict(x=-150.0, z=-120.0), dict(x=300.0, z=40.0)],
    'nan': [dict(thrust=float('nan'))],
    'zero_d': [dict(x=0.0, z=0.0, ln=0.0, y=-0.0)],
    'tbehind': [dict(x=0.0, z=-300.0, thrust=3.0e4)],       # the torpedo's directivity rejects it (dirt 0.1)
    'behind_q': [dict(fx=-0.6, fz=-0.8, thrust=5000.0)],    # the source's directivity rejects it (dirc 0.2)
}


@case('100236b0', note='53-bit exception: the propellers\' height d[1] stays unrounded in a register in ours, '
                        'the original stores it as a float (exact at the game\'s 24-bit precision; 4 source forms tried, '
                        'P9.md)')
def acoustic_vf29():
    vals = dict(run=('over', 'under', 'equal'), timer=(1.0, 0.1, 0.05), units=tuple(ACU_SETS) + ('empty',),
                dirc=(0.2, 1.0, 0.0), dirt=(0.1, 1.0), turn=(0.0, 1.0))
    bases = [dict(run='over', timer=0.1, units='one', dirc=0.2, dirt=0.1, turn=0.0),
             dict(run='over', timer=0.05, units='mixed', dirc=1.0, dirt=1.0, turn=1.0)]
    seen = 0
    for o in ofat(bases, **vals):
        m = Mem()
        units = ACU_SETS.get(o['units'], [])
        head = 0
        for i, uo in reversed(list(enumerate(units))):
            u = dict(ACU_UNIT)
            u.update(uo)
            p = 'ShipYes' if u['ship'] else 'ShipNo'
            uvt = vt(m, {2: ('b:IsKindOf', 4)}, prefix=p)
            fx, fz = u['fx'], u['fz']
            unit = m.obj({0x94: F(fx), 0xa0: F(0.0), 0xac: F(fz), 0xb0: F(u['x']), 0xb4: F(u['y']),
                          0xb8: F(u['z']), 0x180: F(u['gc']), 0x188: F(u['ln']), 0x31c: F(u['drag']),
                          0x328: F(u['thrust'])}, vt=uvt, size=0x400)
            head = m.obj({4: head, 0xc: unit})
        c, s_ = (1.0, 0.0) if not o['turn'] else (0.8, 0.6)
        T = m.obj({0x38: F(c), 0x3c: F(0.0), 0x40: F(-s_), 0x50: F(s_), 0x54: F(0.0), 0x58: F(c),
                   0x5c: F(1.0), 0x60: F(-0.5), 0x64: F(-2.0)})
        run = {'over': 900.0, 'under': 100.0, 'equal': 400.0}[o['run']]
        this = m.obj({0x2c: T, 0x104: F(run), 0x120: F(400.0), 0x124: F((3.0 / 700.0) ** 2), 0x128: F(o['dirt']),
                      0x12c: F(o['dirc']), 0x130: F(o['timer']), 0x108: F(0.7)}, size=0x200)
        ret_of = {mname('b:IsKindOf', 'ShipYes'): 1, mname('b:IsKindOf', 'ShipNo'): 0}
        seen += 1
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.1), ret_of=ret_of,
                              sets=[('?s_p44980@CSimController@@2PAXA', 0, head, 4)], follow=['10004330=%08x' % our('?SimRsqrt@@YAMM@Z')]))


# =========================================================================== p9b: the net SerializeState functions
def ser_runs(make_ctl, set_off=None, sizes=(0x100, 0x40, 0x15, 0x6)):
    """Writing / reading, an error already set, and streams too short at several points; make_ctl(m, var)
    builds the controller for var 0 / 1 (e.g. a flag that selects a branch); set_off: the buffer offset of a
    byte the reading side branches on (0 / 1 there)."""
    for w in (1, 0):
        for err in (0, 1):
            for size in (sizes if not err else sizes[:1]):
                for var in (0, 1):
                    m = Mem()
                    ctl = make_ctl(m, var)
                    this = m.obj({0x80: ctl, 0x40: m.obj({})}, size=0x200)
                    bf = {0: 0x01000000, 4: 0x02000000, 8: 0x0000803f}
                    if set_off is not None:
                        bf[set_off] = B(var)
                    buf = m.obj(bf, size=0x200)
                    s = stream(m, w, err, 0, size, buf=buf)
                    yield ('w %d err %d size %#x var %d' % (w, err, size, var),
                           dict(mem=m, ecx='k:%d' % this, args='k:%d' % s, follow=follow_ser()))


def _cannon_ser_ctl(m, var):
    f = {0x130: 3, 0x1cc: F(0.0), 0x1d0: F(0.0), 0x1d4: F(0.0)}
    if var == 1:
        f.update({0x1cc: F(12.5), 0x1d0: F(-3.0), 0x1d4: F(0.0)})
    elif var == 2:
        f.update({0x1d0: F(-3.0)})
    elif var == 3:
        f.update({0x1d4: F(7.0)})
    return m.obj(f, size=0x400)


def _cannon_ser_runs():
    for lab, kw in ser_runs(_cannon_ser_ctl, set_off=0x38, sizes=every_boundary(0x60, (0x39, 0x3a))):
        yield lab, kw
    for var in (2, 3):      # (the v[1] / v[2] tests of the "target point set" flag)
        for lab, kw in ser_runs(lambda m, v, var=var: _cannon_ser_ctl(m, var), set_off=0x38, sizes=(0x200,)):
            yield lab.replace('var', 'v%d' % var), kw


def every_boundary(n, extra=()):
    """Stream sizes that make each helper of a serializer of n bytes the first to run out of room."""
    return (0x200,) + tuple(range(0, n + 4, 4)) + tuple(extra)


CASES['10029fe0'] = _cannon_ser_runs


# =========================================================================== p9b: obj_Turret
TURRET_FOLLOW = ['?SimWrap@@YAXPAMMM@Z', '?SimClampAngle@@YAMMMM@Z']
NAN = float('nan')


def turret_obj(m, dmg=0.1, lim=(0.5, 5.5, -0.2, 1.2), recs=(), yaw14=1.0, pitch14=0.3, extra=None):
    """An obj_Turret: +0xA4 damage, +0xBC/+0xC0 the yaw sector, +0xC4/+0xC8 the pitch limits, +0x114 / +0x118
    the "Fire" sectors (16 bytes: yaw lo, hi, pitch lo, hi), +0xE0 / +0xFC the current yaw / pitch."""
    rp = 0
    if recs:
        f = {}
        for i, r in enumerate(recs):
            for j, v in enumerate(r):
                f[16 * i + 4 * j] = F(v)
        rp = m.obj(f)
    fld = {0xa4: m.obj({0: F(dmg)}), 0xbc: F(lim[0]), 0xc0: F(lim[1]), 0xc4: F(lim[2]), 0xc8: F(lim[3]),
           0x114: rp, 0x118: len(recs), 0xe0: F(yaw14), 0xfc: F(pitch14)}
    fld.update(extra or {})
    return m.obj(fld, size=0x300)


TREC_SETS = {'none': (), 'one': ((0.5, 2.0, -0.1, 0.8),), 'two': ((3.0, 4.0, 0.0, 0.5), (0.8, 1.5, -0.2, 1.0)),
             'wrap': ((5.0, 1.0, -0.2, 1.2),), 'miss': ((3.0, 3.5, 0.0, 0.1),)}


@case('10015070', note='run with EMUCHECK_READS=0: the original loads the upper pitch limit eagerly (an extra '
                        'read of its own member +0xC8), the only read-set difference')
def turret_vf26():
    vals = dict(dmg=(0.1, 0.6, 0.9, NAN), yaw=(1.0, 7.5, -1.0, 6.0, 0.2, NAN), pitch=(0.3, -0.5, 1.5, 4.0, -0.2, NAN),
                recs=tuple(TREC_SETS), lim=('norm', 'wrap', 'full'))
    lims = {'norm': (0.5, 5.5, -0.2, 1.2), 'wrap': (5.0, 1.5, -0.5, 1.5), 'full': (0.0, 6.283185, -1.5, 1.5)}
    for o in ofat([dict(dmg=0.1, yaw=1.0, pitch=0.3, recs='none', lim='norm'),
                   dict(dmg=0.1, yaw=1.0, pitch=0.3, recs='two', lim='norm'),
                   dict(dmg=0.1, yaw=0.2, pitch=0.3, recs='wrap', lim='wrap')], **vals):
        m = Mem()
        this = turret_obj(m, o['dmg'], lims[o['lim']], TREC_SETS[o['recs']])
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='%s,%s' % (fk(o['yaw']), fk(o['pitch'])),
                              follow=TURRET_FOLLOW))


@case('100151e0', note='run with EMUCHECK_READS=0: the original loads the sector record\'s upper pitch limit '
                        '(+0xC) eagerly, the only read-set difference')
def turret_vf27():
    vals = dict(yaw=(1.0, 3.2, 0.2, 5.5, NAN), pitch=(0.3, -0.5, 1.5, 0.05, NAN), recs=tuple(TREC_SETS))
    for o in ofat([dict(yaw=1.0, pitch=0.3, recs='one'), dict(yaw=3.2, pitch=0.05, recs='two'),
                   dict(yaw=0.2, pitch=0.3, recs='wrap')], **vals):
        m = Mem()
        this = turret_obj(m, recs=TREC_SETS[o['recs']], yaw14=o['yaw'], pitch14=o['pitch'])
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, follow=TURRET_FOLLOW))


def turret_part(m):
    v = m.vtable({0: ('v:SetAngle', 8)}, prefix='CSimTurretPart')
    return m.obj({}, vt=v)


TURRET_UPD_FOLLOW = TURRET_FOLLOW + ['?SimApproach@@YA_NPAMMMM@Z', '?SimRotate@@YAXPAY02MHHMM@Z']


@case('100152c0')
def turret_update():
    vals = dict(y=(0.0, -0.5), dmg=(0.1, 0.6, NAN), same=(0, 1), d=(0.0, 0.5, -0.5, 4.0, -4.0, NAN),
                sector=('full', 'norm', 'wrap', 'edge', 'lo0', 'exact'), spd=(0.1, 100.0), parts=('none', 'p0', 'p1', 'both', 'nullb4'),
                obj=(0, 1), dp=(0.0, 0.3, -0.3))
    secs = {'full': (0.0, 6.283185), 'norm': (0.5, 5.5), 'wrap': (5.0, 1.5), 'edge': (1.0, 2.0), 'lo0': (0.0, 3.0), 'exact': (2.0, 1.5)}
    for o in ofat([dict(y=0.0, dmg=0.1, same=0, d=0.5, sector='full', spd=0.1, parts='none', obj=1, dp=0.3),
                   dict(y=0.0, dmg=0.1, same=0, d=-4.0, sector='norm', spd=100.0, parts='both', obj=1, dp=-0.3),
                   dict(y=0.0, dmg=0.1, same=0, d=4.0, sector='wrap', spd=0.1, parts='p1', obj=0, dp=0.0),
                   dict(y=0.0, dmg=0.1, same=0, d=0.5, sector='edge', spd=100.0, parts='p0', obj=1, dp=0.3)],
                  **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        tgt = m.obj({0x94: F(o['y'])}, vt=ovt)
        lo, hi = secs[o['sector']]
        cur = 1.5
        want = cur if o['same'] else cur + o['d']
        p = {'none': (0, 0), 'p0': (1, 0), 'p1': (0, 1), 'both': (1, 1), 'nullb4': (0, 0)}[o['parts']]
        ex = {0x2c: tgt, 0xcc: F(0.0), 0xd0: F(0.2), 0xdc: F(want), 0xe0: F(cur), 0xe4: F(o['spd']),
              0xe8: F(0.0), 0xec: F(0.1), 0xf8: F(0.4 + (0 if o['same'] else o['dp'])), 0xfc: F(0.4),
              0x100: F(o['spd']),
              0x104: turret_part(m) if p[0] else 0, 0x108: turret_part(m) if p[1] else 0,
              0x10c: turret_part(m) if p[0] else 0, 0x110: turret_part(m) if p[1] else 0,
              0xb4: m.obj({}, vt=ovt, size=0x100) if o['obj'] else 0, 0xb8: m.obj({}, vt=ovt) if o['obj'] else 0}
        this = turret_obj(m, o['dmg'], (lo, hi, -0.2, 1.2), extra=ex)
        if not o['obj'] and not p[0] and o['parts'] != 'nullb4':
            m.put(this, {0xb4: m.obj({}, size=0x100)})      # (m_pB4 is written through at the end; nullb4:
            #                                                  no train object: both sides fault there)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.05), follow=TURRET_UPD_FOLLOW))


def obj_cloning(m, prefix, clone_fields=None):
    """An sObject whose Clone (slot 5) returns a fresh sObject (its own vtable) with clone_fields."""
    cvt = vt(m, OBJ, prefix=prefix + 'Copy')
    clone = m.obj(clone_fields or {}, vt=cvt, size=0x200)
    ovt = vt(m, OBJ, prefix=prefix)
    return m.obj({}, vt=ovt, size=0x200), {mname('p:Clone', prefix): clone}, clone


# =========================================================================== p9b: wpn_KGun::Update
@case('10010a60')
def kgun_update():
    vals = dict(timer=(0.0, 0.5, 0.01), dmg=(0.1, 0.6, NAN), tgt=(0, 1), count=(0, 2), proto=(0, 1), master=(0, 1),
                net=(0, 1), fx=(0, 1))
    for o in ofat([dict(timer=0.0, dmg=0.1, tgt=1, count=2, proto=1, master=1, net=1, fx=1),
                   dict(timer=0.0, dmg=0.1, tgt=1, count=2, proto=1, master=0, net=0, fx=0),
                   dict(timer=0.5, dmg=0.1, tgt=1, count=2, proto=1, master=1, net=1, fx=1)], **vals):
        m = Mem()
        ret_of = {}
        dc = m.obj({}, size=0x200)
        ret_of['?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z'] = dc
        proto = 0
        if o['proto']:
            proto, r1, oc = obj_cloning(m, 'KProto', {0x5c: F(1.0), 0x60: F(-2.0), 0x64: F(3.0)})
            ret_of.update(r1)
        ac, r2, _ = obj_cloning(m, 'KAC')
        ret_of.update(r2)
        fx = 0
        if o['fx']:
            fx, r3, _ = obj_cloning(m, 'KFx')
            ret_of.update(r3)
        recs = m.obj({0: proto, 4: 5, 8: proto, 0xc: 5})
        uvt = vt(m, UNIT, prefix='CSimUnitBase')
        tobj = m.obj({0x2c: m.obj({}, size=0x200)}, size=0x200)
        u = m.obj({0x2c: tobj if o['tgt'] else 0}, vt=uvt, size=0x200)
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')) if o['net'] else 0
        this = m.obj({0xe8: F(o['timer']), 0xa4: m.obj({0: F(o['dmg'])}), 0xa8: m.obj({0: F(0.8)}), 0x84: u,
                      0xdc: o['count'], 0xe0: 1, 0xb8: recs, 0xac: ac, 0xd8: F(40.0), 0xd4: F(25.0),
                      0x50: B(o['master']), 0x54: net, 0xb0: fx, 0xe4: F(2.0),
                      0x2c: m.obj({}, vt=vt(m, OBJ, prefix='sObject'), size=0x200)}, size=0x200)
        code = {mname('v:GetPointVelocity', 'CSimUnitBase'): outvec(0xf4, 8)}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.05), ret_of=ret_of, code=code,
                              follow=['?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z', '?SimRandom@@YAMMM@Z']))


@case('10014fa0', '10014ff0')
def turret_turn():
    # LTCG convention on both sides: this in esi, the angle on the stack
    for a in (0.0, 0.5, -0.7, 7.0, -7.0, 3.3, NAN):
        for base in (0.0, 1.0, 6.0, -3.0):
            m = Mem()
            this = turret_obj(m, extra={0xd4: F(base), 0xf0: F(base)})
            yield ('a %g base %g' % (a, base), dict(mem=m, regs={'esi': hex(this)}, args=fk(a), follow=TURRET_FOLLOW))


# =========================================================================== p9b: the torpedo data computer
TDC_FOLLOW = ['?SimTdcSolve@@YAXPAMPAVwpn_SubTorpedoSys@@00@Z', '?SimTdcIntercept@@YAMPAMMMMMM@Z']


@case('10013000')
def tdc_vf33():
    # target bearing (rad), range (m), course (rad), speed (m/s); torpedo speed; boat velocity; tube points
    vals = dict(brg=(0.3, -2.5, 3.0, 0.0), rng=(800.0, 50.0, 3000.0, 0.0), crs=(1.0, 4.0, 0.3), spd=(5.0, 0.0, 14.0, 30.0),
                tsp=(15.45, 20.6, 0.0, 1.0e-30), vel=('zero', 'fwd', 'side'), pts=('std', 'zero', 'neg'),
                ej=(1.2, 0.0))
    # (special: a target as fast as the torpedo on a course that makes vx exactly 0, so a == 0 (the linear
    # case), with b != 0 and b == 0; a target running away faster than the torpedo (no solution); one
    # close ahead (the second root))
    special = [dict(brg=3.1415925, rng=800.0, crs=0.0, spd=5.0, tsp=5.0, vel='zero', pts='zero', ej=0.0),
               dict(brg=3.1415925, rng=0.0, crs=0.0, spd=0.0, tsp=0.0, vel='zero', pts='zero', ej=0.0),
               dict(brg=3.1415925, rng=-800.0, crs=0.0, spd=5.0, tsp=5.0, vel='zero', pts='zero', ej=0.0),
               dict(brg=0.0, rng=3000.0, crs=0.0, spd=30.0, tsp=15.45, vel='zero', pts='std', ej=1.2),
               dict(brg=0.0, rng=30.0, crs=3.1415925, spd=14.0, tsp=15.45, vel='zero', pts='std', ej=1.2),
               dict(brg=0.0, rng=100.0, crs=0.0, spd=15.0, tsp=15.45, vel='fwd', pts='std', ej=1.2),
               dict(brg=0.0, rng=800.0, crs=1.0, spd=0.0, tsp=1.0e-30, vel='zero', pts='zero', ej=0.0)]
    for crs in (0.0, 1.5, 3.1415925, 4.7):
        for brg in (0.0, 3.1415925):
            special.append(dict(brg=brg, rng=1000.0, crs=crs, spd=20.0, tsp=15.45, vel='zero', pts='std', ej=1.2))
    for o in list(ofat([dict(brg=0.3, rng=800.0, crs=1.0, spd=5.0, tsp=15.45, vel='fwd', pts='std', ej=1.2),
                        dict(brg=-2.5, rng=3000.0, crs=4.0, spd=14.0, tsp=20.6, vel='side', pts='neg', ej=0.0)],
                       **vals)) + special:
        m = Mem()
        v = {'zero': (0.0, 0.0, 0.0), 'fwd': (0.0, 0.0, 4.0), 'side': (2.0, 0.0, 1.0)}[o['vel']]
        u = m.obj({0x2a0: F(v[0]), 0x2a4: F(v[1]), 0x2a8: F(v[2])}, size=0x400)
        p = {'std': (12.0, -9.0), 'zero': (0.0, 0.0), 'neg': (-3.0, 3.0)}[o['pts']]
        this = m.obj({0x84: u, 0x10c: F(o['brg']), 0x110: F(o['rng']), 0x114: F(o['crs']), 0x118: F(o['spd']),
                      0x11c: F(o['tsp']), 0x144: F(o['ej']), 0x134: F(p[0]), 0x138: F(p[1])}, size=0x200)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, follow=TDC_FOLLOW))


# =========================================================================== p9b: amun_Torpedo::Update
TORP_UPD_FOLLOW = ['?SimApproach@@YA_NPAMMMM@Z', '?SimRandom@@YAMMM@Z',
                   # (LTCG conventions: Explode (this, at) on the stack, Detonate this esi / hit ebx, Dud this
                   # esi; their decorated names say thiscall, so a stub's ecx would be compared: run them)
                   '?Explode@amun_Torpedo@@QAEXPAM@Z', '?Detonate@amun_Torpedo@@QAEXPAUSSimHit@@@Z',
                   '?Dud@amun_Torpedo@@QAEXXZ']
RANDOM32 = 'imp:kernel.dll!?Random32@@YAIXZ'


@case('10021fc0')
def torp_update():
    vals = dict(dt=(0.03, 0.12, 0.0001), y=(-5.0, 0.5, -40.0, 0.02), sea=(0.0, 3.0), master=(0, 1), eng=(0.0, 5.0),
                v1=(0.0, 0.4, -0.2), run=(0.5, 50.0, 900.0), steer=('none', 'unarmed', 'contact', 'magnetic'),
                hit=('none', 'unit', 'own', 'nounit'), mgr=(0, 1), splash=(0, 1), dud=(0, 1),
                prox=(0, 1), rnd=(0x10000000, 0xf0000000), f28=(0.0, 0.9))
    bases = [dict(dt=0.03, y=-5.0, sea=0.0, master=1, eng=5.0, v1=0.4, run=50.0, steer='contact', hit='unit', mgr=1,
                  splash=0, dud=1, prox=0, rnd=0x10000000, f28=0.0),
             dict(dt=0.12, y=0.02, sea=0.0, master=1, eng=5.0, v1=-0.2, run=900.0, steer='magnetic', hit='none',
                  mgr=1, splash=1, dud=0, prox=1, rnd=0xf0000000, f28=0.9),
             dict(dt=0.12, y=0.5, sea=3.0, master=0, eng=0.0, v1=0.0, run=0.5, steer='none', hit='none', mgr=0,
                  splash=1, dud=0, prox=0, rnd=0x10000000, f28=0.0)]
    for o in ofat(bases, **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        ret_of = {}
        geo = m.obj({0x94: F(0.4)})
        c, s_ = 0.8, 0.6
        tgt = m.obj({0x28: geo, 0x2c: m.obj({}, vt=ovt), 0x38: F(c), 0x3c: F(0.0), 0x40: F(-s_), 0x44: F(0.0),
                     0x48: F(1.0), 0x4c: F(0.0), 0x50: F(s_), 0x54: F(0.0), 0x58: F(c),
                     0x5c: F(10.0), 0x60: F(o['y']), 0x64: F(-20.0)}, vt=ovt, size=0x200)
        seavt = m.vtable({17: ('f:Height', 8)}, prefix='CSimSea')
        ret_of[mname('f:Height', 'CSimSea')] = 0     # (a float stub returns its st0: generated)
        hit = 0
        unit = m.obj({0xf4: F(1.0), 0xf8: F(0.0), 0xfc: F(-0.5)}, vt=vt(m, UNIT, prefix='CSimUnitBase'),
                     size=0x200)
        own = m.obj({}, size=0x200)
        if o['hit'] != 'none':
            hit = m.obj({0: F(10.2), 4: F(o['y']), 8: F(-19.5), 0x18: F(0.0), 0x1c: F(0.0), 0x20: F(-1.0),
                         0x24: F(0.3), 0x28: F(0.0), 0x2c: F(0.9),
                         0x58: {'unit': unit, 'own': own, 'nounit': 0}[o['hit']]})
        mgr, ro2 = hitmgr(m, hit) if o['mgr'] else (0, {})
        ret_of.update(ro2)
        game = m.obj({0x2a8: seavt, 0x818: mgr}, size=0x900)
        steer = 0
        if o['steer'] != 'none':
            st = {0: F(0.0 if o['steer'] != 'unarmed' else 1.0e6), 4: F(-0.9), 8: F(0.5), 0xc: F(-0.5), 0x10: F(0.7),
                  0x14: F(0.0), 0x18: F(0.9), 0x1c: F(1.0), 0x20: F(1.0), 0x24: B(o['steer'] == 'magnetic'),
                  0x28: F(o['f28']), 0x2c: F(1.0)}
            steer = m.obj(st)
        splash = 0
        if o['splash']:
            splash, r3, sc = obj_cloning(m, 'TSplash')
            ret_of.update(r3)
            lst, ro4 = ctl_list(m, [0, 1], 'Spl')
            m.put(sc, {0xa0: lst})
            ret_of.update(ro4)
        dud = 0
        if o['dud']:
            dud, r5, _ = obj_cloning(m, 'TDud')
            ret_of.update(r5)
        tvt = vt(m, SIMCTL, {29: ('v:vf29', 4)}, prefix='amun_Torpedo')
        this = m.obj({0x2c: tgt, 0x48: game, 0x50: B(o['master']), 0x84: own, 0xbc: F(5.0), 0xc0: F(0.35),
                      0xd0: splash, 0xd4: dud, 0xe8: steer, 0xd8: 0, 0xdc: 0, 0xe0: 0,
                      0x54: m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')), 0xf4: F(0.2), 0xf8: F(0.04), 0xfc: F(o['eng']),
                      0x100: F(5000.0), 0x104: F(o['run']), 0x108: F(0.1), 0x10c: F(0.0), 0x110: F(0.16),
                      0x114: F(0.05), 0x118: F(o['v1']), 0x11c: F(4.0)}, vt=tvt, size=0x200)
        simman = m.obj({0xdb8: F(1.0)}, size=0x1000)
        ret_of[RANDOM32] = o['rnd']
        if not o['prox']:
            m.put(steer, {}) if steer else None
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(o['dt']), ret_of=ret_of,
                              sets=[('?s_pSimMan@CSimController@@2PAV_SimMan@@A', 0, simman, 4)],
                              follow=TORP_UPD_FOLLOW))


# =========================================================================== p9b: wpn_Cannon::Update
CANNON_UPD_FOLLOW = ['?TurnYaw@obj_Turret@@QAEXM@Z', '?TurnPitch@obj_Turret@@QAEXM@Z', '?SimAsin@@YAMM@Z',
                     '?SimAngDist2@@YAMMM@Z', '?SimRandom@@YAMMM@Z', '?SimWrap@@YAXPAMMM@Z',
                     '?SimClampAngle@@YAMMMM@Z',
                     # (Shoot: this edi, an LTCG convention; CSimLink::Set: esi / eax)
                     '?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z', '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z']


@case('1000df30')
def cannon_update():
    vals = dict(tr=(0.0, 0.3), y=(1.0, -1.0), mode=(0, 1, 2, 3), crew=(0.0, 1.0), dmg=(0.1, 0.6, NAN),
                aim=('none', 'set'), recoil=(0.0, 0.3, 0.01), reload=(0.0, 0.5, 0.01), clip=(0, 3),
                intv=(0.0, 0.2), order=(0, 2), ok=(0, 1), b199=(0, 1), tol=(1.0, 0.0), len_=(0.5, 5.0),
                stor=(0, 4), anim=(0, 1), parts=(0, 1))
    bases = [dict(tr=0.0, y=1.0, mode=1, crew=1.0, dmg=0.1, aim='set', recoil=0.0, reload=0.0, clip=3, intv=0.0,
                  order=2, ok=1, b199=0, tol=1.0, len_=5.0, stor=4, anim=1, parts=1),
             dict(tr=0.3, y=1.0, mode=3, crew=1.0, dmg=0.1, aim='none', recoil=0.3, reload=0.0, clip=3, intv=0.2,
                  order=2, ok=1, b199=1, tol=1.0, len_=5.0, stor=4, anim=0, parts=0),
             dict(tr=0.0, y=1.0, mode=0, crew=1.0, dmg=0.1, aim='set', recoil=0.0, reload=0.5, clip=0, intv=0.0,
                  order=0, ok=0, b199=1, tol=0.0, len_=0.5, stor=0, anim=1, parts=1)]
    for o in ofat(bases, **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        ret_of = {}
        b4 = m.obj({0x90: F(5.0), 0x94: F(o['y']), 0x98: F(-3.0)}, size=0x100)
        uo = m.obj({0x38: F(0.8), 0x3c: F(0.0), 0x40: F(-0.6), 0x44: F(0.0), 0x48: F(1.0), 0x4c: F(0.0),
                    0x50: F(0.6), 0x54: F(0.0), 0x58: F(0.8)}, vt=ovt, size=0x200)
        u = m.obj({0x2c: uo, 0xf4: F(1.0), 0xf8: F(0.0), 0xfc: F(2.0)}, vt=vt(m, UNIT, prefix='CSimUnitBase'),
                  size=0x200)
        barrel = m.obj({0x40: F(0.1), 0x4c: F(0.2), 0x58: F(0.9), 0x6c: F(0.0), 0x74: F(0.0), 0x78: F(1.0),
                        0x90: F(0.5), 0x94: F(1.0), 0x98: F(0.2)}, vt=ovt, size=0x200)
        anim = m.obj({}, vt=m.vtable({7: ('v:Play', 8)}, prefix='CSimAnimView')) if o['anim'] else 0
        protos = {}
        for t in range(4):
            if o['stor']:
                p, r, cl = obj_cloning(m, 'Shell%d' % t)
                ret_of.update(r)
                protos[t] = p
            else:
                protos[t] = 0
        ammo = m.obj({}, size=0x200)
        ret_of['?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z'] = ammo
        muz = m.obj({0: F(0.0), 4: F(0.5), 8: F(1.0), 0xc: F(0.3), 0x10: F(0.5), 0x14: F(1.0)})
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl'))
        cvt = vt(m, SIMCTL, {26: ('b:vf26', 8), 33: ('f:vf33', 8)}, prefix='wpn_Cannon')
        ret_of[mname('b:vf26', 'wpn_Cannon')] = o['ok']
        aim = (0.0, 0.0, 0.0) if o['aim'] == 'none' else (300.0, 10.0, -200.0)
        part = turret_part(m) if o['parts'] else 0
        f = {0x1b8: F(o['tr']), 0xb4: b4, 0x130: o['mode'], 0x16c: F(o['recoil']), 0xdc: F(1.0), 0xe0: F(1.2),
             0xf8: F(0.1), 0xfc: F(0.15), 0x84: u, 0xa8: m.obj({0: F(o['crew'])}), 0xa4: m.obj({0: F(o['dmg'])}),
             0x1cc: F(aim[0]), 0x1d0: F(aim[1]), 0x1d4: F(aim[2]), 0x1e4: F(1.0), 0x1e8: F(0.0), 0x1ec: F(-1.0),
             0x1d8: F(2.0), 0x1dc: F(0.0), 0x1e0: F(1.0), 0x1bc: F(70.0), 0x168: F(0.5), 0x170: F(0.03),
             0x158: barrel, 0x15c: F(0.5), 0x160: F(1.0), 0x164: F(0.2), 0x10c: part, 0x110: part,
             0x184: F(o['reload']), 0x180: F(1.0), 0x188: anim, 0x17c: o['clip'], 0x178: 3,
             0x138: protos[0], 0x13c: o['stor'], 0x140: protos[1], 0x144: o['stor'], 0x148: protos[2],
             0x14c: o['stor'], 0x150: protos[3], 0x154: o['stor'], 0x1a0: 1, 0x1a4: 0, 0x18c: 2, 0x190: muz,
             0x194: 0, 0x1a8: F(0.25), 0x1ac: F(o['intv']), 0x19c: o['order'], 0x199: B(o['b199']),
             0x198: B(0), 0xd8: F(1.0), 0xd0: F(0.0), 0xf4: F(0.1), 0x1b0: F(o['tol']), 0x1b4: F(o['tol']),
             0x134: 1, 0x1c4: F(100.0), 0x12c: m.obj({}), 0x50: B(1), 0x54: net, 0x2c: m.obj({}, vt=ovt),
             0xbc: F(0.0), 0xc0: F(6.2831855), 0xc4: F(-0.2), 0xc8: F(1.2)}
        this = m.obj(f, vt=cvt, size=0x300)
        code = {mname('v:GetPointVelocity', 'CSimUnitBase'): outvec(0xf4, 8)}
        ret_of[mname('f:vf33', 'wpn_Cannon')] = 0
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.05), ret_of=ret_of, code=code,
                              follow=CANNON_UPD_FOLLOW))


# =========================================================================== p9b: DCRack / KGun SerializeState
def _recs_ser_ctl(m, var):
    """A launcher with var (0 / 1) -> 0 / 3 charge records (+0xB4 count, +0xB8 8-byte records)."""
    n = 3 if var else 0
    recs = m.obj({8 * i + 4: 10 + i for i in range(n)}) if n else 0
    return m.obj({0xb4: n, 0xb8: recs, 0xbc: 7, 0xd4: 1, 0xd8: 2, 0xdc: 3, 0xe0: 4, 0xe8: 5}, size=0x200)


CASES['1002ab20'] = lambda: ser_runs(_recs_ser_ctl, sizes=every_boundary(0x20))
CASES['1002b100'] = lambda: ser_runs(_recs_ser_ctl, sizes=every_boundary(0x24))


# =========================================================================== p9b: wpn_Searchlight's ??_G
@case('10010f80')
def searchlight_g():
    # (the dtor chain: DeleteBindings / ~sAutoList imports are stubs, ~obj_Turret runs for real)
    for root in (0, 1):
        for beam in (0, 1):
            for flag in (0, 1):
                m = Mem()
                this = m.obj({0x130: m.obj({}) if beam else 0, 0x114: 0, 0x118: 0}, size=0x200)
                if root:
                    m.put(this, {0x44: this})
                yield ('root %d beam %d flag %d' % (root, beam, flag),
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % flag))


# =========================================================================== p9b: wpn_Cannon::vf33 (the elevation)
FASTSIN = 'imp:kernel.dll!?fastsin@@YAMM@Z'


@case('1000d6c0')
def cannon_vf33():
    # drag 0: the ballistic formula (disc < 0: out of range); drag > 0: the bisection (r * drag >= 1: out of
    # reach; the sine of the current pitch as the start, clamped); fastsin is a stub (its st0: generated)
    for drag in (0.0, 0.0003, 0.002, 0.05):
        for dist in (100.0, 3000.0, 15000.0, 0.0, -50.0):
            for h in (0.0, -20.0, 300.0):
                for spd in (70.0, 20.0):
                    m = Mem()
                    this = m.obj({0x1bc: F(spd), 0x1c0: F(drag), 0xc8: F(1.2), 0xf4: F(0.3)}, size=0x300)
                    yield ('drag %g dist %g h %g spd %g' % (drag, dist, h, spd),
                           dict(mem=m, ecx='k:%d' % this, args='%s,%s' % (fk(dist), fk(h))))


# =========================================================================== p9b: CSimDCRackNet's ??_G (and dtor)
# a waiting record's deleting dtor: the sAutoList unlink (*pprev = next; next->pprev = pprev), ret 4
UNLINK = '8b41088b51048910' + '85d27403894208' + 'c20400'


@case('1002a8b0')
def dcracknet_g():
    for flag in (0, 1):
        for n in (0, 1, 3):
            for st in ((0xffff, 1, 0), (5, 1, 0x80)):
                m = Mem()
                f = {}
                for off in (0x40, 0x84, 0xcc):
                    f.update({off + 0x38: H(st[0]), off + 0x3a: B(st[1]), off + 0x20: B(st[2])})
                this = m.obj(f, size=0x200)
                rv = m.vtable({0: ('p:Dtor', 4)}, prefix='SSimWaitMsg')
                recs = [m.obj({}, vt=rv) for _ in range(n)]
                prev = this + 0x84
                for i, r in enumerate(recs):
                    m.put(r, {4: recs[i + 1] if i + 1 < n else 0, 8: prev})
                    prev = r + 4
                m.put(this, {0x84: recs[0] if n else 0})
                yield ('flag %d n %d st %s' % (flag, n, st),
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % flag, ret_of=net_env(m),
                            code={mname('p:Dtor', 'SSimWaitMsg'): UNLINK},
                            follow=follow_objmsg_dtor() + ['1002a8f0=%08x' % our('??1CSimDCRackNet@@UAE@XZ')]))


# =========================================================================== p9b: wpn_SubTorpedoSys::Reload
@case('10013360')
def tdc_reload():
    vals = dict(auto=(0, 1), loading=('none', 'bow', 'stern'), blocked=(0, 1), master=(0, 1), dmg=(0.1, 0.55, 0.9),
                crew=(1.0, 0.0, 0.5), lt=(60.0, 0.0), prog=(0.5, 0.001), unload=(0, 1), store=('free', 'full'),
                xfer=('none', 'one', 'two'), xprog=(0.5, 0.001), dt=(0.1, 5.0), pre=(0, 1), nt=(4, 0),
                nstor=(3, 0))
    for o in ofat([dict(auto=1, loading='bow', blocked=0, master=1, dmg=0.1, crew=1.0, lt=60.0, prog=0.5, unload=0,
                        store='free', xfer='two', xprog=0.5, dt=0.1),
                   dict(auto=0, loading='none', blocked=0, master=1, dmg=0.1, crew=1.0, lt=60.0, prog=0.001,
                        unload=0, store='free', xfer='two', xprog=0.001, dt=5.0),
                   dict(auto=0, loading='bow', blocked=0, master=0, dmg=0.1, crew=1.0, lt=60.0, prog=0.001,
                        unload=0, store='free', xfer='none', xprog=0.5, dt=5.0, pre=1)], **vals):
        o.setdefault('pre', 0)
        o.setdefault('nt', 4)
        o.setdefault('nstor', 3)
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        tubes = {}
        blk = m.obj({0: B(o['blocked'])})
        for i, (stern, torp, prog) in enumerate(((0, 0, 0.0), (0, 1, 0.0), (1, 0, 0.0), (1, 1, 0.0))):
            p = prog
            if (o['loading'] == 'bow' and i == 0) or (o['loading'] == 'stern' and i == 2):
                p = o['prog']
            tobj = m.obj({0x2c: m.obj({}, vt=ovt)}) if (torp or p) else 0
            base = 0x38 * i
            tubes.update({base: tobj, base + 8: blk, base + 0x14: F(-3.0 if stern else 3.0), base + 0x28: F(p),
                          base + 0x2c: B(o['unload']), base + 0x24: 7})
        tp = m.obj(tubes, size=0x400)
        stor = m.obj({0: 11, 4: 0 if o['store'] == 'free' else 12, 8: 13})
        xp = {'none': (0, 0), 'one': (1, 0), 'two': (2, 1)}[o['xfer']]
        pf = m.obj({0: F(0.0 if not xp[0] else o['xprog']), 4: F(0.8)})
        pt = m.obj({0: 21, 4: 22})
        dmg = m.obj({0: F(o['dmg'])})
        crew = m.obj({0: F(o['crew'])})
        f = {0x148: 0, 0xac: tp, 0xb0: o['nt'], 0x141: B(o['auto']), 0x50: B(o['master'])}
        for side in (0, 1):
            b = 0xb4 + 0x20 * side
            f.update({b: o['nstor'], b + 4: stor, b + 8: F(o['lt']), b + 0xc: F(o['lt']), b + 0x10: crew,
                      b + 0x14: dmg, b + 0x18: (tp + 0x38 * 2 * side) if o['pre'] else 0, b + 0x1c: 0})
            pa = 0xf4 + 12 * side
            f.update({pa: xp[0], pa + 4: pt, pa + 8: pf})
        this = m.obj(f, vt=vt(m, SIMCTL, {30: ('i:vf30', 8)}, prefix='wpn_SubTorpedoSys'), size=0x200)
        # LTCG convention on both sides: (this, dt) on the stack
        yield ('%s' % o, dict(mem=m, args='k:%d,%s' % (this, fk(o['dt']))))


# =========================================================================== p9b: wpn_SubTorpedoSys::Launch
@case('10013690')
def tdc_launch():
    vals = dict(prog=(1.0, 0.5, 0.01, 0.0), stern=(0, 1), blocked=(0, 1), master=(0, 1), wait=(0.0, 2.0),
                fx=(0, 1), net=(0, 1), ej=(1.2, 0.5), dt=(0.05, 2.0), nt=(1, 2))
    for o in ofat([dict(prog=1.0, stern=0, blocked=0, master=1, wait=0.0, fx=1, net=1, ej=1.2, dt=0.05, nt=2),
                   dict(prog=0.01, stern=1, blocked=0, master=1, wait=0.0, fx=0, net=1, ej=0.5, dt=2.0, nt=1)],
                  **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        ret_of = {}
        tubes = {}
        for i in range(o['nt']):
            geo = m.obj({0x78: F(0.7)})
            tobj = m.obj({0x18: 1, 0x28: geo, 0x38: F(1.0), 0x48: F(1.0), 0x58: F(1.0), 0x5c: F(0.5), 0x60: F(-1.0),
                          0x64: F(-4.0 if o['stern'] else 4.0)}, vt=ovt, size=0x200)
            torp = m.obj({0x2c: tobj, 0x114: F(0.1), 0x118: F(0.0), 0x11c: F(0.3)},
                         vt=vt(m, CTL, prefix='amun_Torpedo'), size=0x200)
            b = 0x38 * i
            tubes.update({b: torp, b + 8: m.obj({0: B(o['blocked'])}), b + 0xc: F(0.2), b + 0x10: F(-1.0),
                          b + 0x14: F(-3.0 if o['stern'] else 3.0), b + 0x30: F(o['prog'] if i == 0 else 0.0)})
        tp = m.obj(tubes, size=0x200)
        fx = 0
        if o['fx']:
            fx, r, _ = obj_cloning(m, 'TubeFx')
            ret_of.update(r)
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')) if o['net'] else 0
        u = m.obj({0x2a0: F(0.5), 0x2a4: F(0.0), 0x2a8: F(3.0)}, size=0x400)
        tgt = m.obj({0x2c: m.obj({}, vt=ovt)}, vt=ovt, size=0x200)
        f = {0x148: 0, 0xac: tp, 0xb0: o['nt'], 0x50: B(o['master']), 0x13c: fx, 0x54: net, 0x84: u, 0x2c: tgt,
             0x144: F(o['ej']), 0xb4 + 0x1c: F(o['wait']), 0xd4 + 0x1c: F(o['wait'])}
        this = m.obj(f, vt=vt(m, SIMCTL, {28: ('i:vf28', 8)}, prefix='wpn_SubTorpedoSys'), size=0x200)
        # LTCG convention on both sides: this in ebx, dt on the stack
        yield ('%s' % o, dict(mem=m, regs={'ebx': hex(this)}, args=fk(o['dt']), ret_of=ret_of))


# =========================================================================== p9b: wpn_Cannon::vf28 (the mode)
@case('1000db40')
def cannon_vf28():
    for cur in (0, 1, 2, 3):
        for new in (0, 1, 2, 3):
            for rl in (0.0, 0.7, NAN):
                m = Mem()
                this = turret_obj(m, extra={0x130: cur, 0x184: F(rl), 0x180: F(1.5), 0xcc: F(0.5), 0xe8: F(0.1),
                                            0xdc: F(1.0), 0xe0: F(1.2), 0xf8: F(0.3), 0xfc: F(0.2), 0xd4: F(0.0),
                                            0xf0: F(0.0)})
                yield ('cur %d new %d reload %g' % (cur, new, rl),
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % new,
                            follow=['?TurnYaw@obj_Turret@@QAEXM@Z', '?TurnPitch@obj_Turret@@QAEXM@Z'] +
                            TURRET_FOLLOW))


# =========================================================================== p9b: wpn_Searchlight::Update
@case('10011280')
def searchlight_update():
    vals = dict(tgt=('none', 'ahead', 'up', 'down', 'below', 'vup', 'vdown'), sweep=(0.0, 0.5, -0.5),
                sw2=(0.0, 0.45, 0.5), beam=(0, 1))
    for o in ofat([dict(tgt='ahead', sweep=0.5, sw2=0.0, beam=1), dict(tgt='up', sweep=0.0, sw2=0.0, beam=0)],
                  **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        tp = {'none': None, 'ahead': (300.0, 20.0, 500.0), 'up': (0.0, 5000.0, 0.0), 'down': (0.0, -5000.0, 0.0),
              'below': (100.0, -30.0, -200.0), 'vup': (10.0, 5000.0, -10.0),     # (exactly above / below:
              'vdown': (10.0, -5000.0, -10.0)}[o['tgt']]                         #  the +-1 limits)
        p = m.obj({0: F(tp[0]), 4: F(tp[1]), 8: F(tp[2])}) if tp else 0
        host = m.obj({0x38: F(0.8), 0x3c: F(0.0), 0x40: F(-0.6), 0x44: F(0.0), 0x48: F(1.0), 0x4c: F(0.0),
                      0x50: F(0.6), 0x54: F(0.0), 0x58: F(0.8)}, vt=ovt, size=0x200)
        link = m.obj({0x2c: host}, size=0x100)
        b4 = m.obj({0x90: F(1.0), 0x94: F(2.0), 0x98: F(-1.0)}, vt=ovt, size=0x200)
        beam = m.obj({}, vt=ovt, size=0x200) if o['beam'] else 0
        this = turret_obj(m, extra={0x134: p, 0x84: link, 0xb4: b4, 0x130: beam, 0x138: F(o['sweep']),
                                    0x13c: F(0.2), 0x140: F(o['sw2']), 0xd4: F(0.3), 0xf0: F(0.0), 0xd0: F(0.0),
                                    0xec: F(0.0)})
        m.put(this, {0: vt(m, SIMCTL, {27: ('b:vf27', 0)}, prefix='wpn_Searchlight')})
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.05),
                              follow=TURRET_UPD_FOLLOW + ['?TurnPitch@obj_Turret@@QAEXM@Z']))


# =========================================================================== p9b: wpn_DCRack::Update
@case('1000f1d0')
def dcrack_update():
    vals = dict(count=(0, 1, 3), tgt=(0, 1), proto=(0, 1), dmg=(0.1, 0.5, 0.9, NAN), master=(0, 1), net=(0, 1),
                selfp=(0, 1))
    for o in ofat([dict(count=3, tgt=1, proto=1, dmg=0.1, master=1, net=1, selfp=1),
                   dict(count=1, tgt=1, proto=1, dmg=0.9, master=1, net=1, selfp=0)], **vals):
        m = Mem()
        ret_of = {}
        dc = m.obj({}, size=0x200)
        ret_of['?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z'] = dc
        proto = 0
        if o['proto']:
            proto, r1, _ = obj_cloning(m, 'DProto', {0x5c: F(1.0), 0x60: F(-2.0), 0x64: F(3.0)})
            ret_of.update(r1)
        b0, r2, _ = obj_cloning(m, 'DB0')
        ret_of.update(r2)
        m.put(b0, {0x2c: m.obj({}, size=0x200)})
        recs = m.obj({0: proto, 4: 5, 8: proto, 0xc: 5})
        tobj = m.obj({0x2c: m.obj({}, size=0x200)}, size=0x200)
        u = m.obj({0x2c: tobj if o['tgt'] else 0}, vt=vt(m, UNIT, prefix='CSimUnitBase'), size=0x200)
        net = m.obj({}, vt=vt(m, NETCTL, prefix='CSimNetCtl')) if o['net'] else 0
        this = m.obj({0xdc: o['count'], 0x84: u, 0xb8: recs, 0xe0: 1, 0xb0: b0, 0xbc: F(25.0),
                      0xc0: F(0.0), 0xc4: F(-1.0), 0xc8: F(2.0), 0xcc: F(0.1), 0xd0: F(0.0), 0xd4: F(0.3),
                      0xa4: m.obj({0: F(o['dmg'])}), 0x50: B(o['master']), 0x54: net, 0xac: m.obj({}, size=0x100)},
                     vt=vt(m, SIMCTL, prefix='wpn_DCRack'), size=0x200)
        m.put(this, {0x28: this if o['selfp'] else 0})
        code = {mname('v:GetPointVelocity', 'CSimUnitBase'): outvec(0xf4, 8)}
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args=fk(0.05), ret_of=ret_of, code=code,
                              follow=['?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z']))


# =========================================================================== p9b: CSimCannonNet::SendNetMessage
@case('10029e40')
def cannonnet_send():
    # (one factor at a time; the messenger with MessageNet's real pops: the earlier version's wrong Post pop
    # made every run walk off into generated code until max-insns)
    for o in ofat([dict(msg=0x973, p1=1, mz=3, mask=0)], msg=(0x973, 0x974, 0), p1=(0, 1, 0x101, 0xff),
                  mz=(0, 3, 7), mask=(0, 0x81)):
        m = Mem()
        ammo = m.obj({0xb8: F(250.0), 0xc0: F(1.0), 0xc4: F(2.0), 0xc8: F(3.0)})
        ctl = m.obj({0x1a4: o['mz']}, size=0x300)
        this = m.obj({0x80: ctl, 0x78: 0x12345678, 0x10d: B(o['mask'])}, size=0x300)
        ro, code = net_env2(m)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,k:%d' % (o['msg'], o['p1'], ammo),
                              ret_of=ro, code=code))


@case('10029f00')
def cannonnet_onnet():
    vals = dict(type=(0x973, 0x972), mask=(0, 1, 0x81, 0xff), tracer=(0.0, 0.5), posted=(12.5, 12.0),
                protos=(0, 1))
    for o in ofat([dict(type=0x973, mask=0x81, tracer=0.0, posted=12.0, protos=1),
                   dict(type=0x973, mask=0xff, tracer=0.5, posted=12.5, protos=0)], **vals):
        m = Mem()
        ovt = vt(m, OBJ, prefix='sObject')
        ro, code = net_env2(m)
        msg = m.obj({}, vt=m.vtable({1: ('i:GetObjectType', 0)}, prefix='CSimMsgIn'))
        ro[mname('i:GetObjectType', 'CSimMsgIn')] = o['type']
        # the cannon (as in cannon_update, for Shoot run for real)
        barrel = m.obj({0x40: F(0.1), 0x4c: F(0.2), 0x58: F(0.9), 0x6c: F(0.0), 0x78: F(1.0)}, vt=ovt, size=0x200)
        protos = {}
        for t in range(4):
            if o['protos']:
                p, r, cl = obj_cloning(m, 'NShell%d' % t)
                ro.update(r)
                protos[t] = p
            else:
                protos[t] = 0
        atgt = m.obj({}, vt=vt(m, OBJ, prefix='AmmoObj'), size=0x200)
        ammo = m.obj({0x2c: atgt}, size=0x200)
        ro[SIMFINDCTL] = ammo
        muz = m.obj({4 * i: F(0.1 * i) for i in range(24)})
        u = m.obj({0x2c: m.obj({}, vt=ovt)}, vt=vt(m, UNIT, prefix='CSimUnitBase'), size=0x200)
        f = {0x158: barrel, 0x190: muz, 0x194: 0, 0x138: protos[0], 0x140: protos[1], 0x148: protos[2],
             0x150: protos[3], 0x1b8: F(o['tracer']), 0x12c: m.obj({}), 0x84: u, 0x1c0: F(0.0), 0x168: F(0.5),
             0x50: B(0), 0x54: 0, 0x2c: m.obj({}, vt=ovt)}
        ctl = m.obj(f, vt=vt(m, SIMCTL, prefix='wpn_Cannon'), size=0x300)
        data = {0x114 + 4 * i: F(0.5 + 0.1 * i) for i in range(24)}
        data.update({0x80: ctl, 0xe4: F(o['posted']), 0x10c: B(2), 0x10d: B(o['mask']), 0x110: F(150.0)})
        this = m.obj(data, size=0x300)
        # (p9c: without prototypes Shoot (FUNC-EQ itself) returns 0 at once, the original after a speculative
        # read of the cannon's +0x158 that ours makes only past the test, a false one-sided read: stubbed there
        # with its real result 0, its arguments compared)
        fol = ['?Set@CSimLink@@QAEXPAUsRefTarget@@@Z']
        if o['protos']:
            fol.append('?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z')
        else:
            ro['?Shoot@wpn_Cannon@@QAEPAVCSimAmmo@@HHPAMM_N@Z'] = 0
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % msg, ret_of=ro, code=code, follow=fol))


def subnet_world(m, ro, ntubes=2, torp=True, doors=True):
    """the torpedo room for the net functions: tubes (+0xAC) with a torpedo controller (+0, its target an
    object), door controllers (+0x18 / +0x1C), the room's vtable (vf34 slot 34, Update slot 23)."""
    ovt = vt(m, OBJ, prefix='sObject')
    tubes = {}
    for i in range(ntubes):
        b = 0x38 * i
        tobj = m.obj({0x18: 1, 0x2c: m.obj({}, vt=ovt)}, vt=ovt, size=0x200)
        tp = m.obj({0x2c: tobj, 0xa8: 3, 0xfc: F(15.0), 0xbc: F(4.0), 0xf4: F(0.3), 0xf8: F(0.1)},
                   vt=vt(m, CTL, prefix='TorpCtl%d' % i), size=0x200) if torp else 0
        d1 = m.obj({}, size=0x100) if doors else 0
        d2 = m.obj({}, size=0x100) if doors and i == 0 else 0
        tubes.update({b: tp, b + 0x18: d1, b + 0x1c: d2, b + 0x14: F(3.0 - 6 * i), b + 0x30: F(0.0),
                      b + 0x14 + 0: F(3.0 - 6 * i)})
    tpp = m.obj(tubes, size=0x200)
    u = m.obj({}, size=0x200)
    w = m.obj({0xac: tpp, 0xb0: ntubes, 0x84: u, 0x148: 0, 0x2c: m.obj({}, vt=ovt)},
              vt=vt(m, SIMCTL, {28: ('i:vf28', 8), 34: ('v:vf34', 8)}, prefix='wpn_SubTorpedoSys'), size=0x300)
    return w


@case('1002bae0')
def subnet_ser():
    """writing (the room's state as built) / reading (a buffer of one repeated byte: 0x00 = type 0 / count 0,
    0xFF = -1, 0x01 = large values), error set or not, the stream ending at several points."""
    def be(*xs):
        return b''.join(struct.pack('>i', x) for x in xs)

    def bef(*xs):
        return b''.join(struct.pack('>f', x) for x in xs)
    # a well-formed state for the reading side: flags, eject time; tube 0 (type 2, 3 objects, a velocity, door
    # open, next type 2, the reload state), tube 1 (no torpedo, shut, next -1); the banks (2 stored types each,
    # the tube being loaded 0 / -1); the reserves (1 each); the TDC values, the timers, the pending bits
    good = (bytes([1, 0, 1]) + be(0x3f99999a) +
            be(2, 3) + bef(0.5, 0.0, 1.0) + bytes([1]) + be(2, 7) + bytes([1]) + be(0x3f000000, 0) +
            be(-1) + bytes([0]) + be(-1, 0) + bytes([0]) + be(0, 0) +
            be(2, 1, -1, 0, 3) + be(2, 4, 11, -1, 0) +
            be(1, 3, 0x3f000000) + be(2, -1, 0, 12, 0) +     # (p9c: a reserve type 12, out of range)
            be(*range(12)) + be(1))
    # p9c: the stream ending at EVERY byte (each helper's room test fails first somewhere; 2 cases per
    # run: the inputs are all hand-made), writing the state as built and reading, and an error already set
    # in both directions.  Truncated reads: the reading side's `type` / `n` / `next` / `idx` locals keep
    # whatever their stack slot held when their read fails (an original bug: uninitialised locals; with
    # `good`, the original's slot held 2 and ours 3, frame layouts, not comparable).  So the truncated
    # reads read `ones`, the same layout with every int 1 (one stored type per bank / reserve, both tubes
    # loaded): a failed read then leaves 1 (an earlier read's value) in both builds.
    ones = (bytes([1, 0, 1]) + be(1) +
            (be(1, 1) + bef(0.5, 0.0, 1.0) + bytes([1]) + be(1, 1) + bytes([1]) + be(1, 1)) * 2 +
            be(1, 1, 1, 1) * 2 + be(1, 1, 1) * 2 + be(*[1] * 13))
    combos = []
    for torp in (1, 0):
        combos += [(1, 0x00, 0, sz, torp, 16 if sz == 0x400 else 2) for sz in (0x400,) + tuple(range(0, 0x100))]
        combos += [(1, 0x00, 1, 0x400, torp, 16), (0, 'good', 1, 0x400, torp, 16)]
        combos += [(0, fl, 0, 0x400, torp, 16) for fl in (0x00, 0xff)]
        combos += [(0, 'good', 0, 0x400, torp, 16), (0, 'ones', 1, 0x400, torp, 16)]
        # (p9c: no tubes at all, writing and reading; writing with a torpedo loading next in each tube)
        combos += [(1, 'nt0', 0, 0x400, torp, 16), (0, 'goodnt0', 0, 0x400, torp, 16),
                   (1, 'next', 0, 0x400, torp, 16)]
        combos += [(0, 'ones', 0, sz, torp, 16 if sz == 0x400 else 2)
                   for sz in (0x400,) + tuple(range(0, len(ones) + 2))]
    for w_, fill, err, size, torp, ncases in combos:
            m = Mem()
            ro, code = net_env2(m)
            w = subnet_world(m, ro, torp=torp)
            tp = struct.unpack('<I', m.over[w + 0xac])[0]
            # (door controllers with a vtable: the reading side runs their Action(5))
            for i in range(2):
                for k in (0x18, 0x1c):
                    d = m.over.get(tp + 0x38 * i + k)
                    if d and struct.unpack('<I', d)[0]:
                        m.put(struct.unpack('<I', d)[0], {0: vt(m, CTL, prefix='DoorCtl')})
                m.put(tp + 0x38 * i, {0x24: 0, 0x20 + 4: 0})
            ttype = m.obj({0xa8: 4}, size=0x200)
            if fill == 'next':
                for i in range(2):
                    m.put(tp + 0x38 * i, {0x24: ttype})
            stor = m.obj({0: ttype, 4: 0, 8: ttype})
            prog = m.obj({0: F(0.5), 4: F(0.0), 8: F(1.0)})
            f = {0x140: B(1), 0x141: B(0), 0x142: B(1), 0x144: F(1.2), 0x148: 3}
            for side in (0, 1):
                f.update({0xb4 + 0x20 * side: 3, 0xb8 + 0x20 * side: stor,
                          0xcc + 0x20 * side: (tp + 0x38 * side) if side == 0 else 0,
                          0xd0 + 0x20 * side: 2, 0xf4 + 12 * side: 3, 0xf8 + 12 * side: stor,
                          0xfc + 12 * side: prog})
                if fill == 'ones':      # (the counts a failed count read leaves: 1 as well)
                    f.update({0xb4 + 0x20 * side: 1, 0xf4 + 12 * side: 1})
            m.put(w, f)
            if fill in ('nt0', 'goodnt0'):
                m.put(w, {0xb0: 0})
            this = m.obj({0x80: w}, size=0x200)
            if w_:
                bf = {}
            elif fill in ('good', 'ones', 'goodnt0'):
                src = {'ones': ones, 'good': good, 'goodnt0': good[:7] + good[7 + 38 + 22:]}[fill]  # (no tubes)
                bf = {i: B(b) for i, b in enumerate(src)}
            else:
                bf = {i: B(fill) for i in range(0x400)}
            buf = m.obj(bf, size=0x400)
            s = stream(m, w_, err, 0, size, buf=buf)
            yield ('w %d fill %s err %d size %#x torp %d' % (w_, fill, err, size, torp),
                   dict(mem=m, ecx='k:%d' % this, args='k:%d' % s, ret_of=ro, code=code, cases=ncases,
                        sets=[('?g_apSimTorpedoes@@3PAPAVamun_Torpedo@@A', 4 * j, ttype, 4)
                              for j in range(11)],
                        follow=follow_ser()))


@case('1002b770')
def subnet_send():
    # (p9c: alloc 0, EngAlloc failing: both builds skip the message ctor and then fault writing the NULL
    # message's fields, the original's missing test)
    for o in ofat([dict(msg=0x978, p1=1, p2=1, alloc=1), dict(msg=0x97a, p1=0, p2=0, alloc=0)],
                  msg=(0x978, 0x979, 0x97a, 0x977), p1=(0, 1, 0x101), p2=(0, 1, 5), alloc=(1, 0)):
        m = Mem()
        ro, code = net_env2(m)
        w = subnet_world(m, ro)
        ro[ENGALLOC] = m.obj({}, size=0x100) if o['alloc'] else 0
        this = m.obj({0x80: w, 0x78: 0x00120034, 0x7c: 0x56}, vt=vt(m, NETCTL, prefix='CSimNetCtl'), size=0x200)
        # (the message ctors: P10's out-of-line functions with an LTCG convention, run for real)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d,k:%d,k:%d' % (o['msg'], o['p1'], o['p2']),
                              ret_of=ro, code=code,
                              follow=['??0sOpenTubeMsg@@QAE@_N@Z', '??0sFireTubeMsg@@QAE@_N@Z',
                                      '??0sEndFireTubeMsg@@QAE@_N@Z']))


@case('1002b8f0')
def subnet_onnet():
    vals = dict(type=(0x978, 0x979, 0x97a, 0x977), tube=(0, 1), open=(0, 1), doors=(1, 0), torp=(1, 0),
                posted=(12.0, 12.5), stern=(0, 1), ttgt=(1, 0))
    # (p9c: bases for the open-door message (tube 0 has both doors, tube 1 only the outer one) and the
    # end-of-fire message (a torpedo with / without an object, no torpedo))
    for o in ofat([dict(type=0x979, tube=1, open=1, doors=1, torp=1, posted=12.0, stern=0, ttgt=1),
                   dict(type=0x978, tube=0, open=1, doors=1, torp=1, posted=12.0, stern=0, ttgt=1),
                   dict(type=0x97a, tube=0, open=0, doors=1, torp=1, posted=12.0, stern=0, ttgt=1)], **vals):
        m = Mem()
        ro, code = net_env2(m)
        w = subnet_world(m, ro, torp=o['torp'], doors=o['doors'])
        if o['torp'] and not o['ttgt']:
            tp0 = struct.unpack('<I', m.over[w + 0xac])[0]
            for i in range(2):
                tc = struct.unpack('<I', m.over[tp0 + 0x38 * i])[0]
                m.put(tc, {0x2c: 0})
        msg = m.obj({0x18: F(o['posted']), 0x38: B(o['tube']), 0x39: B(o['open']), 0x3c: 0x41700000,
                     0x40: 0x40800000, 0x44: 0x3e99999a, 0x48: 0x3dcccccd},
                    vt=m.vtable({1: ('i:GetObjectType', 0)}, prefix='CSimMsgIn'))
        ro[mname('i:GetObjectType', 'CSimMsgIn')] = o['type']
        tp = struct.unpack('<I', m.over[w + 0xac])[0]
        m.put(tp + 0x38 * o['tube'], {0x14: F(-3.0 if o['stern'] else 3.0)})
        this = m.obj({0x80: w, 0x2c: m.obj({0x2c: m.obj({})}, size=0x200)}, vt=vt(m, NETCTL, prefix='CSimNetCtl'),
                     size=0x200)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % msg, ret_of=ro, code=code,
                              follow=['?Set@CSimLink@@QAEXPAUsRefTarget@@@Z']))


@case('1002ae40')
def kgunnet_onnet():
    # (p9c: ac 0, no arm object: both builds then pass the NULL clone's +0x24 / +0x38 on, an original bug)
    vals = dict(type=(0x976, 0x975), rec=(1, 0, -1), proto=(1, 0), flash=(1, 0), posted=(12.0, 12.5), ac=(1, 0))
    for o in ofat([dict(type=0x976, rec=1, proto=1, flash=1, posted=12.0, ac=1)], **vals):
        m = Mem()
        ro, code = net_env2(m)
        msg = m.obj({0x18: F(o['posted']), 0x38: B(o['rec']), 0x3c: 0x41c80000, 0x40: F(1.0), 0x44: F(-2.0),
                     0x48: F(0.5)}, vt=m.vtable({1: ('i:GetObjectType', 0)}, prefix='CSimMsgIn'))
        ro[mname('i:GetObjectType', 'CSimMsgIn')] = o['type']
        dc = m.obj({}, vt=vt(m, SIMCTL, prefix='amun_DepthCharge'), size=0x200)
        ro[SIMFINDCTL] = dc
        proto = 0
        if o['proto']:
            proto, r1, _ = obj_cloning(m, 'KNProto')
            ro.update(r1)
        ac, r2, _ = obj_cloning(m, 'KNAC')
        ro.update(r2)
        fx = 0
        if o['flash']:
            fx, r3, _ = obj_cloning(m, 'KNFx')
            ro.update(r3)
        recs = m.obj({0: proto, 4: 5, 8: proto, 0xc: 5, 0x10: proto, 0x14: 5}) + 8   # (index -1 / 0 / 1)
        tobj = m.obj({0x2c: m.obj({}, size=0x200)}, size=0x200)
        u = m.obj({0x2c: tobj}, size=0x200)
        ctl = m.obj({0xb8: recs, 0xac: ac if o['ac'] else 0, 0xb0: fx, 0x84: u, 0x2c: m.obj({}, size=0x200)}, size=0x200)
        this = m.obj({0x80: ctl}, size=0x200)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, args='k:%d' % msg, ret_of=ro, code=code,
                              follow=['?SimRandom@@YAMMM@Z', '?Set@CSimLink@@QAEXPAUsRefTarget@@@Z']))


# =========================================================================== p9b: amun_Torpedo::Hit
@case('10022d80')
def torp_hit():
    for unit in (0, 1):
        for master in (0, 1):
            for rec in (0, 1, 2):
                if not unit and (master or rec):
                    continue
                m = Mem()
                nxt = m.obj({}, vt=vt(m, INST, prefix='CUnitIface')) if rec == 2 else 0
                f = m.obj({4: nxt}) if rec else 0
                u = m.obj({0x50: B(master), 0x130: f, 0x80: F(0.1), 0x84: F(0.2), 0x88: F(0.3)},
                          vt=vt(m, UNIT, prefix='CSimUnitBase'), size=0x200) if unit else 0
                by = m.obj({0xc: F(1.5), 0x10: F(-2.0), 0x14: F(3.0), 0x58: u})
                this = m.obj({0xe4: F(2000.0)}, size=0x200)
                yield ('unit %d master %d rec %d' % (unit, master, rec),
                       dict(mem=m, ecx='k:%d' % this, args='k:%d' % by,
                            follow=['?Hit@CSimAmmo@@UAEXPAVCSimController@@@Z']))


# =========================================================================== p9b round 2: object trees for the Inits
def isk_code(*ids):
    """x86 of a thiscall IsKindOf(id) stub: true for the given class ids (ret 4)."""
    out = bytearray()
    for i in ids:
        out += bytes([0x81, 0x7c, 0x24, 0x04]) + struct.pack('<I', i)   # cmp dword [esp+4], id  (8 bytes)
        out += b'\x74\x00'                                              # je yes (patched below)
    out += b'\x32\xc0\xc2\x04\x00'                                      # xor al, al ; ret 4
    yes = len(out)
    out += b'\xb0\x01\xc2\x04\x00'                                      # yes: mov al, 1 ; ret 4
    for k in range(len(ids)):
        je_at = 10 * k + 8
        out[je_at + 1] = yes - (je_at + 2)
    return bytes(out).hex()


def fret(value, pop=0):
    """x86 of a stub returning the float value in st0 (ret pop)."""
    c = b'\x68' + struct.pack('<f', value) + b'\xd9\x04\x24\x58'
    return (c + (b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3')).hex()


class Tree:
    """sObjects with names (+0x1C), child (+0x30) / sibling (+0x34) / parent (+0x2C) links, a local matrix
    (+0x38, rows) and controller lists (+0xA0, +0x24) and sub-objects (+0x20), for SimFindByName (run for
    real) and the inline controller walks."""

    def __init__(self, m):
        self.m = m
        self.vt = vt(m, OBJ, prefix='sObject')

    def node(self, name, parent=0, rot=0.0, size=0x200):
        import math
        m = self.m
        nm = m.obj({0: ('raw', name.encode() + b'\0')}) if name is not None else 0
        c, s = math.cos(rot), math.sin(rot)
        o = m.obj({0x1c: nm, 0x2c: parent, 0x30: 0, 0x34: 0, 0x20: 0, 0x24: 0, 0xa0: 0,
                   0x38: F(c), 0x3c: F(0.0), 0x40: F(s), 0x44: F(0.0), 0x48: F(1.0), 0x4c: F(0.0),
                   0x50: F(-s), 0x54: F(0.0), 0x58: F(c), 0x5c: F(0.0), 0x60: F(0.0), 0x64: F(0.0)},
                  vt=self.vt, size=size)
        if parent:
            first = m.over.get(parent + 0x30)
            first = struct.unpack('<I', first)[0] if first else 0
            m.put(o, {0x34: first})
            m.put(parent, {0x30: o})
        return o

    def ctls(self, o, kinds, off=0xa0, prefix='Ctl', extra=None):
        """a controller chain at o+off; kinds[i]: the class ids its IsKindOf accepts; returns the controllers."""
        m = self.m
        out = []
        head = 0
        code = {}
        for i, ids in reversed(list(enumerate(kinds))):
            p = '%s%d_%x' % (prefix, i, o & 0xffffff)
            v = vt(m, INST, extra, prefix=p)
            code[mname('b:IsKindOf', p)] = isk_code(*ids)
            head = m.obj({4: head}, vt=v, size=0x200)
            out.insert(0, (head, p))
        m.put(o, {off: head})
        return out, code


def name(m, s):
    return m.obj({0: ('raw', s.encode() + b'\0')}) if s is not None else 0


PART_KINDS = {'none': None, 'missing': 'missing', 'a42': [0xA42D1514], 'ef3': [0xEF37EFE4], 'noctl': [],
              'msg0': [0xA42D1514], 'empty': 'empty', 'bare': []}
# (p9c: 'noctl' = only other classes' controllers in both lists; 'bare' = no controllers at all)


@case('100144b0')
def turret_init():
    vals = dict(base=(0, 1), p0=tuple(PART_KINDS) + ('empty',), p1=('none', 'a42'), p2=tuple(PART_KINDS),
                p3=('none', 'ef3'), lim=('def', 'narrow', 'wide', 'low', 'high', 'hionly'),
                mlim=('def', 'tight', 'big', 'neg'), b4=('name', 'empty', 'null', 'missing'),
                b8=('name', 'missing', 'empty', 'detached', 'null', 'self', 'rootself'),
                above=('none', 'turret', 'turret_restr', 'other', 'both', 'noflag', 'restr_norecs', 'yaw_only',
                       'pitch_only', 'hionly', 'nullrecs', 'recwrap'),
                recs=(0, 2, 'nullptr', 3), rot=(0.0, 0.7, -0.7), tgt=(1, 0), utgt=('root', 'other'))
    # (p9c: lim / above 'hionly': the default lower limit with another upper one (0..200 / 0..300 yaw,
    # -90..40 / -90..60 pitch: the second operand of each "not the default" test); b8 'null': no barrel name;
    # above 'nullrecs': a turret above with sectors counted but no block, 'recwrap': 0x10000000 sectors (the
    # block size wraps to 0: no copy; both builds then fault in the conversion loop over the NULL block);
    # recs 3: a third sector above the upper / below the lower limits; utgt 'other': the unit's object is
    # not above the train (the parent walk runs to the root))
    bases = [dict(base=0, p0='a42', p1='none', p2='ef3', p3='none', lim='def', mlim='def', b4='name', b8='name',
                  above='turret', recs=2, rot=0.7, tgt=1),
             dict(base=0, p0='none', p1='a42', p2='none', p3='ef3', lim='narrow', mlim='tight', b4='null',
                  b8='name', above='turret_restr', recs=0, rot=0.0, tgt=1),
             dict(base=0, p0='noctl', p1='none', p2='none', p3='none', lim='def', mlim='def', b4='empty',
                  b8='missing', above='none', recs=2, rot=-0.7, tgt=1),
             dict(base=0, p0='a42', p1='a42', p2='ef3', p3='ef3', lim='wide', mlim='big', b4='name', b8='name',
                  above='both', recs=2, rot=0.7, tgt=1)]
    for o in ofat(bases, **vals):
        m = Mem()
        t = Tree(m)
        ret_of = {INIT_SIMCTL: o['base'], '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z': 0}
        code = {}
        root = t.node('root')
        unit = m.obj({0x2c: root if o.get('utgt', 'root') == 'root' else t.node('elsewhere')}, size=0x100)
        mid = t.node('mid', root, rot=o['rot'])
        train = t.node('TR', mid, rot=o['rot'])
        barrel = t.node('BA', train if o['b8'] != 'detached' else 0, rot=0.3)
        # the turrets above the train (in mid's sub-objects)
        if o['above'] != 'none':
            ab = o['above']
            kinds = [[0x3663F640]] if ab not in ('other', 'both') else ([[]] if ab == 'other' else [[], [0x3663F640]])
            rr = m.obj({0: F(10.0), 4: F(50.0), 8: F(-5.0), 0xc: F(30.0), 0x10: F(100.0), 0x14: F(200.0),
                        0x18: F(0.0), 0x1c: F(10.0)})
            lst, cd = t.ctls(mid, kinds, off=0x20, prefix='Above')
            code.update(cd)
            yr = ab in ('turret_restr', 'both', 'restr_norecs', 'yaw_only')
            pr = ab in ('turret_restr', 'both', 'restr_norecs', 'pitch_only')
            hi = ab == 'hionly'
            for c, _ in lst:
                m.put(c, {0xac: B(0 if ab == 'noflag' else 1), 0xb0: F(100.0 if ab == 'noflag' else 300.0),
                          0xbc: F(20.0 if yr else 0.0), 0xc0: F(300.0 if yr or hi else 360.0),
                          0xc4: F(-10.0 if pr else -90.0), 0xc8: F(60.0 if pr or hi else 90.0),
                          0x114: 0 if ab == 'nullrecs' else rr,
                          0x118: {'nullrecs': 2, 'recwrap': 0x10000000}.get(
                              ab, 2 if ab in ('turret_restr', 'both') else 0)})
        names = []
        for i, pk in enumerate((o['p0'], o['p1'], o['p2'], o['p3'])):
            kinds = PART_KINDS[pk]
            if kinds is None:
                names.append(0)
                continue
            nm = 'P%d' % i
            names.append(name(m, {'missing': 'nothere%d' % i, 'empty': ''}.get(pk, nm)))
            if pk in ('missing', 'empty'):
                continue
            po = t.node(nm, train)
            if pk == 'noctl':       # (p9c: both lists hold other classes' controllers only: the walks run off)
                for wh in (0xa0, 0x24):
                    _, cd = t.ctls(po, [[0x12345678], [0x777]], off=wh, prefix='NoPart%d_%x' % (i, wh))
                    code.update(cd)
            if kinds:
                lst, cd = t.ctls(po, [[0x12345678], kinds], off=0xa0 if i % 2 == 0 else 0x24, prefix='PartCtl%d' % i)
                code.update(cd)
                pv = m.vtable({0: ('v:SetAngle', 8), 4: ('f:GetMin', 0), 5: ('f:GetMax', 0)},
                              prefix='TPart%d' % i)
                part = m.obj({}, vt=pv)
                lims = {'def': ((0.0, 360.0), (-90.0, 90.0)), 'narrow': ((30.0, 200.0), (-5.0, 40.0)),
                        'wide': ((-30.0, 500.0), (-120.0, 120.0)), 'low': ((-50.0, -10.0), (-150.0, -100.0)),
                        'high': ((400.0, 600.0), (100.0, 150.0)),
                        'hionly': ((0.0, 200.0), (-90.0, 40.0))}[o['lim']]
                lo, hi = lims[0] if i < 2 else lims[1]
                code[mname('f:GetMin', 'TPart%d' % i)] = fret(lo)
                code[mname('f:GetMax', 'TPart%d' % i)] = fret(hi)
                ret_of[mname('i:Message', lst[1][1])] = 0 if pk == 'msg0' else part
        b4 = {'name': name(m, 'TR'), 'empty': name(m, ''), 'null': 0, 'missing': name(m, 'XX')}[o['b4']]
        b8 = {'name': name(m, 'BA'), 'missing': name(m, 'YY'), 'empty': name(m, ''), 'detached': name(m, 'BA'),
              'null': 0, 'self': name(m, 'TR'), 'rootself': name(m, 'root')}[o['b8']]
        # (p9c 'self': the barrel is the train itself: its parent walk never meets the train and runs to the
        # root; 'rootself': no train name (the train is the root) and the barrel the root: no parent at all)
        if o['b8'] == 'rootself':
            b4 = 0
        if o['b8'] == 'detached':       # (the barrel elsewhere in the tree: its parent chain misses the train)
            m.put(barrel, {0x2c: mid})
            m.put(root, {0x34: 0})
            first = m.over.get(mid + 0x30)
            m.put(barrel, {0x34: struct.unpack('<I', first)[0] if first else 0})
            m.put(mid, {0x30: barrel})
        recs = m.obj({0: F(0.0), 4: F(90.0), 8: F(-10.0), 0xc: F(45.0), 0x10: F(100.0), 0x14: F(400.0),
                      0x18: F(-100.0), 0x1c: F(100.0), 0x20: F(500.0), 0x24: F(10.0), 0x28: F(120.0),
                      0x2c: F(-120.0)}) if o['recs'] not in (0, 'nullptr') else 0
        ret_of[ENGALLOC] = m.obj({}, size=0x100)
        ml = {'def': (0.0, 360.0, -90.0, 90.0), 'tight': (40.0, 100.0, -20.0, 30.0),
              'big': (-50.0, 500.0, -120.0, 120.0), 'neg': (-10.0, -5.0, 100.0, 110.0)}[o['mlim']]
        this = m.obj({0x2c: root if o['tgt'] else 0, 0x84: unit, 0x104: names[0], 0x108: names[1],
                      0x10c: names[2], 0x110: names[3], 0xb4: b4, 0xb8: b8, 0xac: B(0), 0xb0: F(200.0),
                      0xbc: F(ml[0]), 0xc0: F(ml[1]), 0xc4: F(ml[2]), 0xc8: F(ml[3]), 0xe4: F(20.0),
                      0x100: F(10.0), 0x114: recs, 0x118: 0 if o['recs'] == 0 else (3 if o['recs'] == 3 else 2)},
                     size=0x300)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of, code=code,
                              cases=2 if o['above'] == 'recwrap' else 16,
                              follow=['?SimFindByName@@YAPAUsObject@@PAU1@PBD@Z', '?Bind@CSimAttached@@QAEXXZ'] +
                              TURRET_FOLLOW +
                              ['?TurnYaw@obj_Turret@@QAEXM@Z', '?TurnPitch@obj_Turret@@QAEXM@Z']))


FINDCTL = '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z'
SIMFINDCTL = '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z'
SIMFINDBYNAME = '?SimFindByName@@YAPAUsObject@@PAU1@PBD@Z'


@case('1000d100')
def cannon_init():
    vals = dict(unit=(1, 0), anim=('none', 'missing', 'a42', 'ef3', 'noctl', 'msg0', 'empty'), tinit=(0, 1),
                barrel=('name', 'missing_b8', 'missing_none', 'empty', 'null'), nammo=(2, 0, -1), geom=(1, 0),
                stor=('full', 'empty'), rng=(0.0, 1500.0, 30000.0, 1.0, 300.0, 6000.0),
                ang=(45.0, 100.0, -5.0, 0.0, 6000.0, 1.0), mode=(1, 0), aa=(0, 5), clip=(1, 8), tgt=(1, 0),
                b4=(1, 0))
    bases = [dict(unit=1, anim='a42', tinit=0, barrel='name', nammo=2, geom=1, stor='full', rng=1500.0, ang=45.0,
                  mode=1, aa=5, clip=1),
             dict(unit=1, anim='none', tinit=0, barrel='missing_b8', nammo=2, geom=0, stor='empty', rng=0.0,
                  ang=45.0, mode=0, aa=0, clip=8)]
    for o in ofat(bases, **vals):
        m = Mem()
        t = Tree(m)
        code = {}
        root = t.node('root')
        train = t.node('TR', root)
        bobj = t.node('BR', train)
        geo = m.obj({0x84: F(0.35)})
        m.put(bobj, {0x28: geo if o['geom'] else 0, 0x5c: F(0.1), 0x60: F(0.2), 0x64: F(0.3)})
        unit = m.obj({4: 0}, size=0x100) if o['unit'] else 0
        ret_of = {FINDCTL: unit, '?Init@obj_Turret@@UAEHXZ': o['tinit']}
        an = 0
        o.setdefault('tgt', 1)
        o.setdefault('b4', 1)
        if o['anim'] != 'none':
            an = name(m, {'missing': 'nothere', 'empty': ''}.get(o['anim'], 'AN'))
            if o['anim'] not in ('missing', 'empty'):
                ao = t.node('AN', root)
                kinds = {'a42': [0xA42D1514], 'ef3': [0xEF37EFE4], 'noctl': [], 'msg0': [0xA42D1514]}[o['anim']]
                if kinds:
                    lst, cd = t.ctls(ao, [[0x11111111], kinds], off=0x24, prefix='AnCtl')
                    code.update(cd)
                    ret_of[mname('i:Message', lst[1][1])] = 0 if o['anim'] == 'msg0' else m.obj({})
        b158 = {'name': name(m, 'BR'), 'empty': name(m, ''), 'null': 0}.get(o['barrel'], name(m, 'nothere2'))
        b8 = 0 if o['barrel'] == 'missing_none' else bobj
        ammo = m.obj({0: F(1.0), 4: F(2.0), 8: F(3.0), 0xc: F(-1.0), 0x10: F(2.5), 0x14: F(0.5)})
        full = o['stor'] == 'full'
        st = {0x138: m.obj({}) if full else 0, 0x13c: 10, 0x140: m.obj({}) if full else 0, 0x144: 20,
              0x148: m.obj({}) if full else 0, 0x14c: o['aa'], 0x150: m.obj({}) if full else 0, 0x154: 4}
        f = {0x2c: root if o['tgt'] else 0, 0x188: an, 0x158: b158, 0xb4: train if o['b4'] else 0, 0xb8: b8,
             0x18c: o['nammo'], 0x190: ammo,
             0x170: F(3.0), 0x1b0: F(1.0), 0x1b4: F(2.0), 0x1c8: F(o['rng']), 0x1bc: F(700.0), 0x1c0: F(o['ang']),
             0x134: o['mode'], 0x178: o['clip'], 0x12c: 0}
        f.update(st)
        this = m.obj(f, vt=vt(m, SIMCTL, prefix='wpn_Cannon'), size=0x300)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of, code=code,
                              follow=[SIMFINDBYNAME, SIMFINDCTL]))


FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def findbyid_code(table):
    """x86 of a thiscall FindByID(a, id, b) stub (ret 0xc): table {id: result}, else 0."""
    out = bytearray()
    fix = []
    for i, r in table.items():
        out += b'\x81\x7c\x24\x08' + struct.pack('<I', i)              # cmp dword [esp+8], id
        out += b'\x75\x08'                                              # jne next (8 bytes on)
        out += b'\xb8' + struct.pack('<I', r) + b'\xc2\x0c\x00'         # mov eax, r ; ret 0xc
    out += b'\x31\xc0\xc2\x0c\x00'                                      # xor eax, eax ; ret 0xc
    return bytes(out).hex()


@case('1000ee20')
def dcrack_init():
    vals = dict(base=(0, 1), rack=('name', 'missing', 'null', 'empty', 'notarget'), selfp=(1, 0), unit=(1, 0),
                k19=(1, 0), k16=(1, 0),
                dt=(0.5, 0.0), n=(2, 3))
    for o in ofat([dict(base=0, rack='name', selfp=1, unit=1, k19=1, k16=1, dt=0.5, n=3),
                   dict(base=0, rack='name', selfp=1, unit=1, k19=1, k16=1, dt=0.0, n=2)], **vals):
        m = Mem()
        t = Tree(m)
        code = {}
        root = t.node('root')
        rack = t.node('RK', root)
        n = o['n']
        times = m.obj({4 * i: F(1.0 + i * o['dt']) for i in range(n)})
        vec = m.obj({4 * i: F(0.5 * i - 1.0) for i in range(3 * n)})
        quat = m.obj({4 * i: F(0.1 * (i % 4) + 0.2) for i in range(4 * n)})
        k19 = m.obj({0x4c: n, 0x50: times, 0x54: vec}) if o['k19'] else 0
        k16 = m.obj({0x4c: n, 0x50: times, 0x54: quat}) if o['k16'] else 0
        sub = m.obj({}, vt=vt(m, INST, prefix='Keys'), size=0x100)
        a = 0
        if o['selfp']:
            a = m.obj({0x24: sub, 0x28: 0, 0x90: F(1.0), 0x94: F(0.0), 0x98: F(0.0), 0x9c: F(0.0), 0xa0: F(1.0),
                       0xa4: F(0.0), 0xa8: F(0.0), 0xac: F(0.0), 0xb0: F(1.0), 0xc4: F(0.8), 0xc8: F(0.0),
                       0xcc: F(0.6), 0xd0: F(0.0), 0xd4: F(1.0), 0xd8: F(0.0), 0xdc: F(-0.6), 0xe0: F(0.0),
                       0xe4: F(0.8)}, vt=vt(m, CTL, prefix='RackAnim'), size=0x200)
        m.put(rack, {0x24: a})
        code[FINDBYID] = findbyid_code({0x19: k19, 0x16: k16})
        unit = m.obj({0x330: 0}, size=0x400) if o['unit'] else 0
        ret_of = {INIT_SIMCTL: o['base'], SIMFINDCTL: 0, FINDCTL: unit}
        b0 = {'name': name(m, 'RK'), 'missing': name(m, 'nothere'), 'null': 0, 'empty': name(m, ''),
              'notarget': name(m, 'RK')}[o['rack']]
        this = m.obj({0x2c: root if o['rack'] != 'notarget' else 0, 0xb0: b0, 0x84: unit},
                     vt=vt(m, SIMCTL, prefix='wpn_DCRack'), size=0x300)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of, code=code,
                              follow=[SIMFINDBYNAME, '?Bind@CSimAttached@@QAEXXZ',
                                      '?SimMulM3@@YAXPAMAAUSSimMat3@@0@Z']))


@case('100120e0')
def subtorp_init():
    vals = dict(base=(0, 1), ntubes=(2, 0), door=('both', 'inner', 'none', 'missing', 'noctl', 'empty'),
                dlist=(0x24, 0xa0), types=('valid', 'none', 'bad'), settings=('none', 'off', 'on'), gauges=(1, 0, 2),
                src=(1, 0, 2), gwhere=(0x20, 0xa0, 0x24), swhere=(0x20, 0xa0, 0x24), kinds=('fore_aft', 'other'),
                unit=(1, 0), eject=(1.2, 0.1), game=(1, 0), tgt=(1, 0), alloc=(1, 0), stor=('mixed', 'zero'),
                nvalid=(2, 0))
    for o in ofat([dict(base=0, ntubes=2, door='both', dlist=0x24, types='valid', settings='on', gauges=1, src=1,
                        gwhere=0x20, swhere=0x20, kinds='fore_aft', unit=1, eject=1.2, game=1, tgt=1, alloc=1,
                        stor='mixed'),
                   dict(base=0, ntubes=2, door='inner', dlist=0xa0, types='bad', settings='off', gauges=1, src=1,
                        gwhere=0x24, swhere=0xa0, kinds='other', unit=1, eject=0.1, game=1, tgt=1, alloc=1,
                        stor='zero')], **vals):
        m = Mem()
        t = Tree(m)
        code = {}
        ret_of = {INIT_SIMCTL: o['base']}
        root = t.node('root')
        game = m.obj({0x20: 0, 0x24: 0, 0xa0: 0}, size=0x900)
        # the torpedo types: g_apSimTorpedoes[type] -> a controller whose target is the prototype; its clone
        # holds the torpedo controller (class 0x2F39AE75) in its +0xA0 list
        sets = []
        tvt = vt(m, OBJ, prefix='TProto')
        clone = m.obj({0x28: m.obj({0x84: F(0.6)}), 0x20: 0, 0x24: 0}, vt=vt(m, OBJ, prefix='TClone'), size=0x200)
        ret_of[mname('p:Clone', 'TProto')] = clone
        lst, cd = t.ctls(clone, [[0x2F39AE75]], off=0xa0, prefix='TorpCtl', extra={12: ('v:Stop', 0)})
        code.update(cd)
        proto = m.obj({}, vt=tvt, size=0x200)
        ttype = m.obj({0x2c: proto}, size=0x200)
        tab = {4 * i: ttype for i in range(11)}
        m.put(m.alloc(0x100), {})
        tubes = {}
        for i in range(2):
            b = 0x38 * i
            dn = [0, 0]
            if o['door'] in ('both', 'inner', 'missing', 'noctl', 'empty'):
                for k in range(2 if o['door'] == 'both' else 1):
                    nm = 'D%d%d' % (i, k)
                    dn[k] = name(m, {'missing': 'nothere', 'empty': ''}.get(o['door'], nm))
                    if o['door'] not in ('missing', 'empty'):
                        do = t.node(nm, root)
                        m.put(do, {0x28: m.obj({0x70: F(-1.0), 0x74: F(-0.5), 0x78: F(3.0 - 6 * i), 0x7c: F(1.0),
                                                0x80: F(0.5)})})
                        # (a non-door controller first, then the door's, in the chosen list)
                        _, cd = t.ctls(do, [[0x77]] + ([] if o['door'] == 'noctl' else [[0x12]]),
                                       off=o['dlist'], prefix='Door%d%d' % (i, k), extra={11: ('v:Reset', 0)})
                        code.update(cd)
            ty = {'valid': i + 1, 'none': -1, 'bad': 11}[o['types']]
            tubes.update({b: ty, b + 0x18: dn[0], b + 0x1c: dn[1], b + 0x14: F(3.0 - 6 * i)})
        tp = m.obj(tubes, size=0x200)
        # the bound values: the game's gauges (class 0x346F3CD1) and the target's source (0x1D477B17)
        # (p9c: 2 = every one of the three lists holds only another class's controller: each walk runs off
        # its end; nvalid: the source's record count, 2 or 0)
        if o['gauges'] == 2:
            for wh in (0x20, 0xa0, 0x24):
                _, cd = t.ctls(game, [[0x55]], off=wh, prefix='NoGauges%x' % wh)
                code.update(cd)
        if o['src'] == 2:
            for wh in (0x20, 0xa0, 0x24):
                _, cd = t.ctls(root, [[0x56]], off=wh, prefix='NoSrc%x' % wh)
                code.update(cd)
        if o['gauges'] == 1:
            _, cd = t.ctls(game, [[0x55], [0x346F3CD1]], off=o['gwhere'], prefix='Gauges')
            code.update(cd)
        if o['src'] == 1:
            recs = m.alloc(0x200)
            vv = m.vtable({7: ('p:Value', 0)}, prefix='ValObj')
            kind = (0x24, 0x25) if o['kinds'] == 'fore_aft' else (3, 0x26)
            vals_ = [m.obj({0: F(0.0), 4: F(0.0), 8: F(2.0)}), m.obj({0: F(0.0), 4: F(0.0), 8: F(-2.0)})]
            for j in range(2):
                vo = m.obj({8: kind[j]}, vt=m.vtable({7: ('p:Value', 0)}, prefix='ValObj%d' % j))
                ret_of[mname('p:Value', 'ValObj%d' % j)] = vals_[j]
                m.put(recs + 0x68 * j, {0x10: vo})
            srcl, cd = t.ctls(root, [[0x56], [0x1D477B17]], off=o['swhere'], prefix='Src',
                              extra={11: ('i:IsValid', 0)})
            code.update(cd)
            ret_of[mname('i:IsValid', srcl[1][1])] = o.get('nvalid', 2)
            m.put(srcl[1][0], {0x38: recs})
        gs = {'none': 0, 'off': m.obj({0x2c: 0}), 'on': m.obj({0x2c: 1})}[o['settings']]
        unit = m.obj({0x494: 0}, size=0x600) if o['unit'] else 0
        ret_of[FINDCTL] = unit
        ret_of[SIMFINDCTL] = 0
        ret_of[ENGALLOC] = m.obj({}, size=0x200) if o['alloc'] else 0
        stor = m.obj({0: 1, 4: 3, 8: 20, 0xc: -1})
        ns = 4 if o['stor'] == 'mixed' else 0
        f = {0x2c: root if o['tgt'] else 0, 0x48: game if o['game'] else 0, 0x4c: gs, 0xac: tp,
             0xb0: o['ntubes'], 0x84: unit, 0x144: F(o['eject'])}
        for side in (0, 1):
            f.update({0xb4 + 0x20 * side: ns, 0xb8 + 0x20 * side: stor, 0xbc + 0x20 * side: F(2.0),
                      0xc0 + 0x20 * side: F(5.0), 0xf4 + 12 * side: ns, 0xf8 + 12 * side: stor})
        this = m.obj(f, vt=vt(m, SIMCTL, prefix='wpn_SubTorpedoSys'), size=0x300)
        tab_addr = m.obj(tab)
        yield ('%s' % o, dict(mem=m, ecx='k:%d' % this, ret_of=ret_of, code=code,
                              sets=[('?g_apSimTorpedoes@@3PAPAVamun_Torpedo@@A', 4 * j, ttype, 4)
                                    for j in range(11)],
                              follow=[SIMFINDBYNAME, '?LoadTube@wpn_SubTorpedoSys@@QAEXPAUSTorpTube@@PAVamun_Torpedo@@@Z',
                                      SIMFINDCTL, '??0CSimAttached@@QAE@PAUsObject@@PAPAV0@0H@Z',
                                      '?Bind@CSimAttached@@QAEXXZ']))
