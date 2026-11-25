"""cases.py: the P8 evidence runs (docs/dll-rebuild/P8.md), {function (original address): [ec.py option list,
...]}, run by runcases.py (each run at fpcw 0x027f and 0x007f unless it contains 'nofp').  Objects live in
generated memory at fixed addresses (mk8.gobj: per-case contents, a few fields fixed); fake vftables (Heap at
0x2000xxxx) carry the pops of the real ones (mk8.vt_of)."""
import random

from mk8 import Heap, mem, args, k, f32, gobj, ecx, reg, regmap, tree, vt_of, real_pops, kernel_path  # noqa: F401
from mk8 import code_write, code_multi, kmath, VPROD, VIROT  # noqa: F401

CASES = {}
NAN = 0x7fc00000
THIS = 0x3f200000          # `this` (generated memory, fixed address)
GAME = 0x3f300000          # CGameSim (m_pGame, +0x48)
SCENE = 0x3f310000         # GAME + 0xc4
OBJ = 0x3f320000           # the target sObject (+0x2c)
OTHER = 0x3f400000         # a second object (copy sources, arguments)


def add(func, *runs):
    CASES.setdefault(func, []).extend(list(r) for r in runs)


def kvt(h, cls='sObject'):
    """a fake vftable with the pops of Kernel's ??_7<cls>@@6B@ (our Kernel.dll build)"""
    return vt_of(h, '??_7%s@@6B@' % cls, kernel_path())


IDMAN = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
MSGR = 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'
ENGALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


# callee pops of IIDManager / IMessenger (MessageNet/IMessageNet.h, the `ret N` of each slot)
IIDMAN_POPS = dict(enumerate([4, 12, 4, 0, 8, 4, 12, 0, 0, 4, 4, 8, 4, 8, 0, 4, 0, 4, 0, 8, 16, 4, 8, 16, 4]))
IMSGR_POPS = dict(enumerate([4, 12, 4, 8, 8, 0, 0, 0, 4, 0, 4, 0, 4, 4, 4, 8, 8, 4]))


def msgnet(h):
    """the ID manager and the messenger as fake objects whose methods pop what MessageNet's do"""
    mvt, _ = h.vtable(25, pops=IIDMAN_POPS)
    ivt, _ = h.vtable(18, pops=IMSGR_POPS)
    man = h.obj(0x20, {0: mvt})
    msgr = h.obj(0x20, {0: ivt})
    return ['--ret-of', '%s=0x%08x' % (IDMAN, man), '--ret-of', '%s=0x%08x' % (MSGR, msgr)]


def lifecycle(fn, cases='3', extra=(), fields=None, depth=8, this=THIS, skip=()):
    """a run of a host (CreateInstance / Clone / CreateNet / ??_G: fixed thiscall entries) with every
    direct callee chain followed (the LTCG-internal ctors / dtors and their custom conventions), the object
    in generated memory (`this` +0x44 = this: CSimController's copy walks its +0x44 chain to the root)"""
    h = Heap()
    f = {0x44: this}
    f.update(fields or {})
    return ['--cases', cases, 'nofp'] + ecx(this) + gobj(this, f) + tree(depth, *skip) + msgnet(h) + \
        list(extra) + h.opts()


# ================================================================ Sim.cpp
# ToScene / ToSceneScaled (pos, out): the custom register convention names out / pos edx / ecx in the original,
# ecx / edx in ours (same instructions otherwise).
for f in ('10001230', '100012c0'):
    add(f, ['--cases', '100', '--fill', 'floats'] + regmap(('ecx', 'edx'), ('edx', 'ecx')))

# CSimController::Init: no game / no target; the target under the world root or not; already behind +0x814 or
# not; the sibling chain empty or two long.
for seed in range(8):
    h = Heap()
    wvt, _ = kvt(h)
    world = h.obj(0x100, {0: wvt})
    game, tgt = seed & 1, seed & 2
    under, behind, chain = seed & 4, seed & 1 and seed & 2 and seed & 4, seed % 3
    m814 = 0x3f330000
    s1 = h.obj(0x40, {0x34: 0})
    s0 = h.obj(0x40, {0x34: s1})
    o = gobj(THIS, {0x48: GAME if game or seed >= 6 else 0, 0x2c: OBJ if tgt or seed >= 6 else 0}) + \
        gobj(GAME, {0xc4: SCENE, 0x814: m814}) + gobj(SCENE, {0x2240: world}) + \
        gobj(OBJ, {0x2c: world if under else 0x3f340000}) + \
        gobj(m814, {0x34: OBJ if behind else (0 if chain == 0 else s0)})
    add('10001350', ['--cases', '4', 'nofp', '--seed', str(seed + 1)] + ecx(THIS) + o + h.opts())

# CSimController::Action(dt): started or not; Init (slot 22) returning 0 / 1 / 2.
for started in (0, 1):
    for r in (0, 1, 2):
        h = Heap()
        vt, base = vt_of(h, '??_7CSimController@@6B@')
        add('100013e0', ['--cases', '4', 'nofp'] + ecx(THIS) + gobj(THIS, {0: vt, 0x40: bytes([started])}) +
            ['--ret-of', 'indirect:0x%08x=%d' % (base + 4 * 22, r)] + h.opts())

# CSimController::Message(msg, p1, p2): SETNET with create / delete, with and without a net object; QUERYKIND
# (IsKindOf slot 2 true / false); another message.
for msg in (0xf2127783, 0x9b191bf3, 1):
    for net in (0, 1):
        for a1 in (0, 1):
            for r in (0, 1):
                h = Heap()
                vt, base = vt_of(h, '??_7CSimController@@6B@')
                nvt, _ = h.vtable(20, pops={0: 4, 16: 0})
                netobj = h.obj(0x10, {0: nvt})
                pa = h.obj(4, {0: bytes([1, a1, 0, 0])})
                add('10001440', ['--cases', '2', 'nofp'] + ecx(THIS) +
                    gobj(THIS, {0: vt, 0x54: netobj if net else 0}) + args(k(msg), k(pa), 'x') +
                    ['--ret-of', 'indirect:0x%08x=%d' % (base + 8, r)] + h.opts())

# CSimLinked::FindController(obj (eax), this, id, p): obj given / null (then the target, null or not); the
# class found in the _unk_0xa0 list, the controllers list, an ancestor, nowhere; p 0 / a kind answered or not.
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    cvts = []
    ctls = []
    for i in range(3):
        vt, base = vt_of(h, '??_7CSimController@@6B@')
        cvts.append(base)
        ctls.append(h.obj(0x60, {0: vt}))
    h.put(ctls[0], 4, ctls[1])          # a two-controller list (next at +4)
    parent = h.obj(0xb0, {0xa0: 0, 0x24: ctls[2], 0x2c: 0})
    o = h.obj(0xb0, {0xa0: ctls[0] if seed & 1 else 0, 0x24: ctls[2] if seed & 2 else 0,
                     0x2c: parent if seed & 4 else 0})
    p = rng.choice([0, 0x1234])
    ret = []
    for b in cvts:      # IsKindOf true for one controller (by the seed), Message's answer 0 / a pointer
        ret += ['--ret-of', 'indirect:0x%08x=%d' % (b + 8, 1 if rng.random() < 0.4 else 0),
                '--ret-of', 'indirect:0x%08x=%d' % (b + 12, rng.choice([0, 0x3f500000]))]
    tgt = rng.choice([0, o])
    add('10001580', ['--cases', '2', 'nofp', '--seed', str(seed + 1)] +
        reg('eax', o if seed < 9 else 0) + args(k(THIS), 'x', k(p)) + gobj(THIS, {0x2c: tgt}) + ret + h.opts())

# _SimMan::~_SimMan (the original takes `this` on the stack, ours in ecx) and its ??_G (which calls it): with a
# net object or none; ??_G with flags 0 / 1 and the destructor followed.
for net in (0, 1):
    h = Heap()
    nvt, _ = h.vtable(4, pops={0: 4})
    netobj = h.obj(0x10, {0: nvt})
    o = gobj(THIS, {0x54: netobj if net else 0})
    add('100017b0', ['--cases', '3', 'nofp'] + regmap(('ecx', 'arg0')) + ['--esp-delta', '4'] +
        args(k(THIS)) + o + h.opts())
    for fl in (0, 1):
        add('10001730', ['--cases', '3', 'nofp'] + ecx(THIS) + args(k(fl)) + o + tree(2) + h.opts())

# CSimObjMsg::~CSimObjMsg (this in esi in the original, ecx in ours): id 0xffff or not, kind byte 0xff or not,
# the flag byte (+0x20) signed or not.
for idv in (0xffff, 7):
    for kind in (0xff, 3):
        for flag in (0x80, 0):
            h = Heap()
            mvt, _ = h.vtable(4, pops={0: 4})
            ivt, _ = h.vtable(4, pops={2: 4})
            man = h.obj(8, {0: mvt})
            msgr = h.obj(8, {0: ivt})
            add('10002c70', ['--cases', '3', 'nofp'] + regmap(('ecx', 'esi')) +
                reg('esi', THIS) + gobj(THIS, {0x38: bytes([idv & 0xff, idv >> 8, kind, 0]), 0x20: bytes([flag])}) +
                ['--ret-of', 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ=0x%08x' % man,
                 '--ret-of', 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ=0x%08x' % msgr] +
                h.opts())

# _SimMan::Message(msg, light): SIMMSG_LIGHT (0xf235) or another; IsKindOf(0xB) true / false; class 0xD / 0xE /
# other; the 0xE light named "SunLight" or not.  CSimLink::Set (MATCH) is followed.
for msg in (0xf235, 3):
    for kind in (0, 1):
        for cid in (0xd, 0xe, 0x11):
            for nm in (b'SunLight\0', b'MoonLight'):
                h = Heap()
                vt, base = kvt(h, 'sRefTarget')
                name = h.alloc(16, nm)
                light = h.obj(0x40, {0: vt, 0x1c: name})
                add('10001db0', ['--cases', '2', 'nofp'] + ecx(THIS) + gobj(THIS, {0x60: 3}) +
                    args(k(msg), k(light), 'x') + tree(1) +
                    ['--ret-of', 'indirect:0x%08x=%d' % (base + 8, kind),
                     '--ret-of', 'indirect:0x%08x=%d' % (base + 4, cid)] + h.opts())

# _SimMan::Update(dt): the light state changed or not (the sweep, slot 16); 1..4 light slots, empty or of class
# 0xD / 0xE / other; dt 0 or not; the sea time equal to the last one (st_1004598c, pairs.py) or not.
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    wvt, _ = kvt(h)
    world = h.obj(0x100, {0: wvt})
    lvt, lbase = kvt(h, 'sRefTarget')
    n = rng.randint(1, 4)
    fields = {0x5c: rng.choice([0, 5]), 0x60: n, 0x48: GAME}
    for i in range(n):
        if rng.random() < 0.8:
            fields[0xd4 + 0x44 * i] = 0x3f600000 + 0x1000 * i      # a light in generated memory
            fields.update({})
    lights = []
    for i in range(n):
        if (0xd4 + 0x44 * i) in fields:
            lights += gobj(0x3f600000 + 0x1000 * i, {0: lvt})
    t = rng.choice([1.5, 2.5])
    same = seed % 3 != 0
    o = gobj(THIS, fields) + gobj(GAME, {0xc4: SCENE, 0x368: 0x3f700000, 0x3d8: t}) + \
        gobj(SCENE, {0x2240: world}) + gobj(0x3f700000, {0x38: 0x3f710000}) + lights + ['--set', 'st_1004598c=0x%08x' % f32(t if same else 9.0)]
    dt = 'k:0x00000000' if seed % 4 == 3 else 'f:0.01:0.1'
    add('10001a10', ['--cases', '2', '--seed', str(seed + 1)] + ecx(THIS) + o + ['--args', dt] +
        ['--ret-of', 'indirect:0x%08x=%d' % (lbase + 4, rng.choice([0xd, 0xe, 0x11]))] + h.opts())

# SimUpdateMatrices(obj, flags, act): obj null / a tree (siblings and children); flags 0..3; act 0 / 1; the
# 0xb1 bit 4 on some nodes (Action, slot 5 of sObject, instead of UpdateMatrix).
for seed in range(8):
    rng = random.Random(seed)
    h = Heap()
    vt, _ = kvt(h)

    def node(depth):
        kids = rng.randint(0, 2) if depth < 3 else 0
        child = 0
        for _ in range(kids):
            c = node(depth + 1)
            h.put(c, 0x34, child)
            child = c
        return h.obj(0xc0, {0: vt, 0x30: child, 0x34: 0, 0xb1: bytes([4 if rng.random() < 0.3 else 0])})
    root = node(0)
    sib = node(1)
    h.put(root, 0x34, sib)
    for flags in range(4):
        for act in (0, 1):
            add('10002ae0', ['--cases', '1', 'nofp'] + args(k(root if seed else 0), k(flags), k(act)) + h.opts())


# ================================================================ object life cycles (all units)
# Constructors, copy constructors, destructors and the net classes' members have LTCG register conventions that
# differ between the two links; they are run inside their fixed-convention hosts with every callee chain
# followed: CreateInstance (ctor), Clone (copy ctor), CreateNet (net ctor), ??_G (dtor; flags 0 / 1).
def host(fn, h_va, *extra, **kw):
    add(fn, ['--host', h_va] + lifecycle(h_va, extra=extra, **kw))


def creatinst(fn, h_va):
    """CreateInstance(list, a, b): the new object is EngAlloc'ed (generated memory, the same on both sides)"""
    host(fn, h_va, '--args', 'p,x,x')


# Airplane.cpp (CSimHydroNet / CSimAirplaneNet: Airplane is the first TU that uses them)
for fl in (0, 1):
    add('10002e30', lifecycle('10002e30', extra=args(k(fl))))       # ??_GCSimHydroNet
    add('10002f70', lifecycle('10002f70', extra=args(k(fl))))       # ??_GCSimAirplaneNet
    add('10002f90', ['--host', '10002f70'] + lifecycle('10002f70', extra=args(k(fl))))   # ~CSimAirplaneNet
host('10002ea0', '100035d0')            # CSimAirplaneNet ctor <- unit_Airplane::CreateNet
# obj_Hydro's part of a copy: the 20-byte records (+0x298, count +0x29C) copied or none
HYDRO_COPY = [{0x298: 0x3f480000, 0x29c: 3}, {0x298: 0, 0x29c: 3}, {0x298: 0x3f480000, 0x29c: 0}]
# unit_Ship's part: the 32-byte propeller records (+0x320, count +0x324)
SHIP_COPY = [dict(HYDRO_COPY[0], **{}), dict(HYDRO_COPY[1]), dict(HYDRO_COPY[2])]
for _d, _s in zip(SHIP_COPY, ({0x320: 0x3f490000, 0x324: 2}, {0x320: 0, 0x324: 0},{0x320: 0x3f490000, 0x324: 0})):
    _d.update(_s)
for f in SHIP_COPY:
    host('10003170', '10003170', fields=f)            # unit_Airplane::Clone
    host('100034b0', '10003170', fields=f)            # unit_Airplane copy ctor <- Clone
creatinst('10003420', '100031b0')       # unit_Airplane(list, owner) <- CreateInstance
add('100031e0', ['--cases', '3', 'nofp'])                          # unit_AirplaneClass ctor (no inputs)

# Hydro.cpp
for f in HYDRO_COPY:
    host('10004750', '10004750', fields=f)            # obj_Hydro::Clone
    host('10004fb0', '10004750', fields=f)            # obj_Hydro copy ctor <- Clone
creatinst('10004dd0', '10004790')                     # obj_Hydro(list, owner) <- CreateInstance
add('100047c0', ['--cases', '3', 'nofp'])             # obj_HydroClass ctor

# Ship.cpp
for fl in (0, 1):
    add('10006710', lifecycle('10006710', extra=args(k(fl))))       # ??_GCSimShipNet
    add('10006730', ['--host', '10006710'] + lifecycle('10006710', extra=args(k(fl))))   # ~CSimShipNet
for f in SHIP_COPY:
    host('10006790', '10006790', fields=f)            # unit_Ship::Clone
    host('10006d00', '10006790', fields=f)            # unit_Ship copy ctor <- Clone
                                                      # unit_ShipClass ctor: below (followed base ctor only)

# Submarine.cpp
for fl in (0, 1):
    add('10008620', lifecycle('10008620', extra=args(k(fl))))       # ??_GCSimSubNet
for f in SHIP_COPY:
    host('100086a0', '100086a0', fields=f)            # unit_Submarine::Clone
    host('10008f80', '100086a0', fields=f)            # unit_Submarine copy ctor <- Clone
add('10008710', ['--cases', '3', 'nofp'])             # unit_SubmarineClass ctor

# the other class constructors (no inputs): Extensible, Funnel, Sensor, _SimLabel
for f in ('1002e730', '1002f670', '1002fab0', '1002e460'):
    add(f, ['--cases', '3', 'nofp'])
# and every class constructor with its base-class constructor chain followed
for f in ('100047c0', '1002e730', '1002f670', '1002fab0', '1002e460'):
    add(f, ['--cases', '3', 'nofp'] + tree(4))


def proptree(h, seed):
    """a CRuntimeProps property tree (CProperty: +4 child, +8 next, +0xC name) as ExportClass would leave it in
    m_pProps (+0x18): class -> group -> [entries]; "Surfaced" / "Submerged" groups whose "drag" entry has a
    3-long child chain (unit_ShipClass trims the third: delete through slot 0, pop 4)"""
    rng = random.Random(seed)
    vt, _ = h.vtable(10, pops={0: 4})

    def prop(name, child=0, nxt=0):
        nm = h.alloc(len(name) + 1, name.encode() + b'\0')
        return h.obj(0x18, {0: vt, 4: child, 8: nxt, 0xc: nm})

    def chain(names, kids=None):
        nxt = 0
        for i in reversed(range(len(names))):
            nxt = prop(names[i], (kids or {}).get(i, 0), nxt)
        return nxt
    groups = []
    for g in rng.sample(['Surfaced', 'Submerged', 'Other', 'Surfaced'], rng.randint(0, 4)):
        c2 = chain(['a', 'b', 'c'][:rng.choice([3, 3, 2])])
        entries = rng.sample(['speed', 'drag', 'mass'], rng.randint(1, 3))
        groups.append((g, chain(entries, {entries.index('drag'): c2} if 'drag' in entries else {})))
    first = chain([g for g, _ in groups], {i: e for i, (_, e) in enumerate(groups)})
    top = prop('group', first)
    return prop('class', top)


# unit_ShipClass / unit_AirplaneClass / unit_SubmarineClass walk the inherited tree after ExportClass
for f in ('10006800', '100031e0', '10008710'):
    for seed in range(6):
        h = Heap()
        # (LTCG convention of both links: `this` on the stack, ret 4)
        add(f, ['--cases', '2', 'nofp'] + args(k(THIS)) + gobj(THIS, {0x18: proptree(h, seed)}) + tree(4) +
            h.opts())


# ================================================================ SimUnit.cpp: the rigid body (CSimUnitBase)
# Generated floats everywhere (--fill floats); the Kernel math imports run our Kernel's real code (mk8.kmath).
P1, P2, P3, P4 = 0x3f500000, 0x3f510000, 0x3f520000, 0x3f530000
KM = kmath(VPROD, VIROT)
add('100305b0', ['--cases', '200', '--fill', 'floats'] + ecx(THIS))                            # GetEnergy
add('100306c0', ['--cases', '200', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P2)) + KM)  # GetImpulseFactor
add('10030780', ['--cases', '200', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P2), k(OTHER), k(P3)) + KM)
add('10030920', ['--cases', '200', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P2)) + KM)  # ApplyImpulse
add('10030a10', ['--cases', '200', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P2)) + KM)  # AddForce
# the aliasing cases of the callers: r == n, the same body as `other`
add('100306c0', ['--cases', '50', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P1)) + KM)
add('10030780', ['--cases', '50', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(P2), k(THIS), k(P2)) + KM)

KM_ALL = kmath(VPROD, VIROT, '?MatrixTranspose@@YAXAAY122M@Z', '?Normalize@@YAMAAY02M0@Z',
               '?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z')


def unit_obj(h, extra=None, cls='CSimUnitBase'):
    """`this` = a unit (vptr with the real pops of cls) whose target (+0x2c) is OBJ, a scene object with
    Kernel's sObject vftable, its parent (+0x2c of OBJ, scene units) another one with a world transform"""
    vt, base = vt_of(h, '??_7%s@@6B@' % cls)
    ovt, obase = kvt(h)
    f = {0: vt, 0x2c: OBJ}
    f.update(extra or {})
    return gobj(THIS, f) + gobj(OBJ, {0: ovt, 0x2c: 0x3f330000, 0x30: 0, 0xb1: b'\0'}) + \
        gobj(0x3f330000, {0: ovt}), base, obase


# CSimUnitBase::Update(dt): no step (dt <= 0.0005), one step, several steps (dt > 1/30) and a remainder;
# vf35 (the forces) stubbed; ToTarget(false) followed.
for dt in (0.0, 0.0004, 0.0006, 0.01, 0.0333, 0.05, 0.1, 0.25):
    h = Heap()
    o, base, _ = unit_obj(h)
    add('10030b50', ['--cases', '6', '--fill', 'floats'] + ecx(THIS) + o + args(k(dt)) + KM_ALL + tree(1) +
        h.opts())
# ToTarget(refresh): refresh 0 / 1; SimRefresh (inline) with the 0xb1 bit 4 set / clear, a child or none
for refresh in (0, 1):
    for b1 in (0, 4):
        for child in (0, 0x3f340000):
            h = Heap()
            o, _, _ = unit_obj(h)
            cvt, _ = kvt(h)
            o += gobj(OBJ, {0xb1: bytes([b1]), 0x30: child}) + gobj(0x3f340000, {0: cvt, 0x30: 0, 0x34: 0,
                                                                              0xb1: b'\0'})
            add('10030f50', ['--cases', '20', '--fill', 'floats'] + ecx(THIS) + o + args(k(refresh)) + tree(2) +
                KM_ALL + h.opts())
            # MoveTo(pos, n): the target present (same SimRefresh variants) or none
            add('10031060', ['--cases', '20', '--fill', 'floats'] + ecx(THIS) + o + args(k(P1), 'i:0:3') +
                tree(2) + KM_ALL + h.opts())
h = Heap()
o, _, _ = unit_obj(h, {0x2c: 0})
add('10031060', ['--cases', '5', 'nofp'] + ecx(THIS) + o + args(k(P1), 'x') + h.opts())

# CSimUnit::GetWetArea(dir, lo, hi): the band below / around / above the box; NaN-free generated floats
for lo, hi in ((-100.0, 100.0), (0.0, 1.0), (-1.0, 0.5), (5.0, 2.0), (-0.5, 0.5)):
    add('100313f0', ['--cases', '60', '--fill', 'floats'] + ecx(THIS) + args(k(P1), k(lo), k(hi)))
add('100313f0', ['--cases', '100', '--fill', 'floats'] + ecx(THIS) + args(k(P1), 'f:-4:4', 'f:-4:4'))

# CSimUnit::GetLight(dir): s_pSimMan's lights: 0..4 slots, empty or of class 0xD / 0xE / 0x10 / 0x11 (GetClassID
# slot 1, by light: separate fake vftables), point lights in / out of range, spot cones
SIMMAN = 0x3f800000
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    n = rng.randint(0, 4)
    lights = []
    rets = []
    fields = {0x60: n}
    for i in range(n):
        if rng.random() < 0.85:
            vt, base = kvt(h, 'sRefTarget')
            la = 0x3f900000 + 0x1000 * i
            fields[0xd4 + 0x44 * i] = la
            lights += gobj(la, {0: vt, 0xe4: rng.choice([0.01, 0.5, 4.0, 1000.0]),
                                0xe8: rng.choice([5.0, 45.0, 170.0])})
            rets += ['--ret-of', 'indirect:0x%08x=%d' % (base + 4, rng.choice([0xd, 0xe, 0x10, 0x11]))]
        else:
            fields[0xd4 + 0x44 * i] = 0
    o = gobj(SIMMAN, fields) + gobj(THIS, {0x2c: OBJ}) + lights + rets + \
        ['--set', '?s_pSimMan@CSimController@@2PAV_SimMan@@A=0x%08x' % SIMMAN]
    add('100314c0', ['--cases', '6', '--fill', 'floats', '--seed', str(seed + 1)] + ecx(THIS) + o +
        args(k(P1)) + h.opts())


# ================================================================ Extensible.cpp
# GetHeight(abs) / SetHeight(h, abs): the travel C4..C8 (+0xC4, +0xC8) normal, empty (C4 == C8) and reversed;
# h below / inside / above, on the bounds, NaN; SetTarget (slot 27) stubbed: its argument compared.
EXT_VALS = [-1.0, 0.0, 0.25, 1.0, 2.0, 5.0, NAN]
for c4, c8 in ((0.0, 2.0), (1.0, 1.0), (3.0, 1.0), (-1.0, 4.0)):
    for ab in (0, 1):
        add('1002eb10', ['--cases', '10', '--fill', 'floats'] + ecx(THIS) + gobj(THIS, {0xc4: c4, 0xc8: c8}) +
            args(k(ab)))
        for hv in EXT_VALS:
            h = Heap()
            vt, _ = vt_of(h, '??_7obj_Extensible@@6B@')
            add('1002eb50', ['--cases', '2'] + ecx(THIS) + gobj(THIS, {0: vt, 0xc4: c4, 0xc8: c8}) +
                args(k(hv if hv != NAN else NAN), k(ab)) + h.opts())

def fret_code(value, pop):
    """x86 of a stub method returning the float `value` in st0, popping `pop` bytes (p7col's fret)"""
    import struct as _st
    return '68' + _st.pack('<f', value).hex() + 'd90424' + '58' + 'c2' + _st.pack('<H', pop).hex()


CTL_INIT = '?Init@CSimController@@UAEHXZ'
FINDCTL = '?FindController@CSimLinked@@QAEPAUsRuntimeInstance@@PAUsObject@@II@Z'
SUB = 0x3fa00000           # the unit a part is mounted on (m_Link.m_pTarget, +0x84)
GEOM = 0x3fa10000          # OBJ's geometry (+0x28)


def part(extra, init=0, found=1):
    """a CSimAttached part: CSimController::Init stubbed (returns init), Bind followed (its SimFindCtl
    stubbed), FindController stubbed (returns found; the link +0x84 = SUB already set); OBJ the target"""
    f = {0x2c: OBJ, 0x84: SUB}
    f.update(extra)
    # (OBJ's parent is the unit's target: SimPosIn walks the parent chain up to it)
    return ecx(THIS) + gobj(THIS, f) + gobj(OBJ, {0x28: GEOM, 0x20: 0, 0x2c: 0x3fa20000}) + \
        gobj(SUB, {0x2c: 0x3fa20000}) + \
        ['--ret-of', '%s=%d' % (CTL_INIT, init), '--ret-of', '%s=%d' % (FINDCTL, found)] + \
        tree(3, 'FindController', CTL_INIT, 'SimFindCtl')


# obj_Extensible::Init: Init failing, FindController failing, then type 0..5; ext_time below / above 0.001;
# max_height 0 (from the geometry) or given
for seed, (init, found) in enumerate([(1, 1), (0, 0)] + [(0, 1)] * 8):
    rng = random.Random(seed)
    o = part({0xac: rng.randint(0, 5), 0xb0: rng.choice([0.0, 0.0005, 2.0, 10.0]),
              0xc0: rng.choice([0.0, 3.0])}, init, found)
    add('1002e960', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o)

# obj_Snorkel::Update(dt): upright (bCC) or swung; the fraction at 0, 1, between; the wanted one equal / not;
# the depth (+0xD0) above / below GetHeight(true) (slot 28, stubbed float) and NaN; damage 0 / 0.5 / 1.
SNORKEL_VT = '??_7obj_Snorkel@@6B@'
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    vt, base = vt_of(h, SNORKEL_VT)
    dmg = h.alloc(4, rng.choice([0.0, 0.5, 1.0]))
    b8 = rng.choice([0.0, 1.0, 0.5])
    o = ecx(THIS) + gobj(THIS, {0: vt, 0x2c: OBJ, 0x84: SUB, 0xa4: dmg, 0xb4: rng.choice([b8, 0.0, 1.0]),
                                0xb8: b8, 0xcc: bytes([seed & 1]),
                                0xd0: rng.choice([-5.0, 0.0, 5.0, NAN])}) + \
        ['--code', 'indirect:0x%08x=%s' % (base + 4 * 28, fret_code(rng.choice([-1.0, 1.0, 3.0]), 4))]
    add('1002ef10', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + args('f:0:0.2') +
        tree(1) + h.opts())

# obj_Pendulum::Init: linked already / found on the target / on the scene's +0x7F8 / nowhere (m_pGame 0 or
# not); the hull started, started by its Action, or not
for seed in range(10):
    rng = random.Random(seed)
    h = Heap()
    hvt, _ = vt_of(h, '??_7CSimUnit@@6B@')
    ovt, obase = kvt(h)
    hull = 0x3fb00000
    found = rng.choice([0, 1])
    # FindController (obj eax, this on the stack, ret 0xc) modelled: found -> it links the hull (+0x84)
    import struct as _st
    fc = ('8b442404c78084000000' + _st.pack('<I', hull).hex() + 'b8' + _st.pack('<I', hull).hex() + 'c20c00') \
        if found else '31c0c20c00'
    o = ecx(THIS) + gobj(THIS, {0x2c: OBJ, 0x84: rng.choice([0, hull]), 0x48: rng.choice([0, GAME]),
                                0xb0: rng.choice([0.5, 2.0])}) + \
        gobj(OBJ, {0x28: GEOM}) + gobj(GEOM, {0x74: rng.choice([-1.0, -0.25, 2.0])}) + \
        gobj(hull, {0: hvt, 0x40: bytes([rng.choice([0, 1])]), 0x2c: 0x3fb10000}) + \
        gobj(0x3fb10000, {0: ovt}) + gobj(GAME, {0x7f8: 0x3fb20000}) + \
        ['--code', '%s=%s' % (FINDCTL, fc)] + KM_ALL
    add('1002f1b0', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o +
        tree(2, 'FindController') + h.opts())

# obj_Pendulum::Update(dt): dt / the hull's last step (+0xF0) at or below 0.0005; the first step (bCC) or a
# swing of one / several sub-steps; the acceleration above 1 g or not (small / large positions)
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    hull = 0x3fb00000
    hvt, _ = vt_of(h, '??_7CSimUnit@@6B@')
    pvt, _ = vt_of(h, '??_7obj_Pendulum@@6B@')
    ovt, _ = kvt(h)
    o = ecx(THIS) + gobj(THIS, {0: pvt, 0x2c: OBJ, 0x84: hull, 0xcc: bytes([seed % 4 == 0]),
                                0xac: rng.choice([1.0, 50.0]), 0xb0: rng.choice([0.1, 3.0])}) + \
        gobj(hull, {0: hvt, 0xf0: rng.choice([0.0004, 0.03, 0.1, NAN])}) + gobj(OBJ, {0: ovt})
    dt = rng.choice([0.0, 0.0004, 0.02, 0.1, 0.35, NAN])
    add('1002f2f0', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + args(k(dt)) + KM_ALL +
        tree(2) + h.opts())

# obj_Funnel::Init: Init / FindController failing; no smoke source; the clone (slot of sObject::Clone)
# found by SimFindCtl or not; the shaft index below / in / above the ship's count
for seed in range(10):
    rng = random.Random(seed)
    h = Heap()
    ovt, obase = kvt(h)
    src = h.obj(0x100, {0: ovt})
    svt, sbase = h.vtable(16, pops={14: 24})
    smoke = h.obj(0x10, {0: svt})
    clone = 0x3fc00000
    o = part({0xac: src if seed % 5 else 0, 0xb0: rng.randint(-1, 4)}, 1 if seed == 1 else 0,
             0 if seed == 2 else 1) + gobj(SUB, {0x324: rng.randint(0, 3), 0x308: 0x3fc10000}) + \
        ['--ret-of', 'indirect:0x%08x=0x%08x' % (obase + 4 * 5, clone),      # sRuntimeInstance::Clone
         '--ret-of', '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z=0x%08x' % (smoke if seed & 1 else 0)]
    add('1002f980', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + h.opts())


# ================================================================ Hydro.cpp
# obj_Hydro::vf35(dt) (the hydrodynamics): 1 / 2 / 4 / 10 hydro points, 0..2 flooding parts (level 0 or
# not), WaveHeight stubbed (st0: generated, so the point is in the air, at the surface or submerged);
# AddForce (slot 30) stubbed with its force vector compared (--deref 12)
HYDRO_VT = '??_7obj_Hydro@@6B@'
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    vt, _ = vt_of(h, HYDRO_VT)
    recs = 0x3fd00000
    nrec = rng.randint(0, 2)
    lv = [h.alloc(4, rng.choice([0.0, 0.5, 1.0])) for _ in range(2)]
    o = ecx(THIS) + gobj(THIS, {0: vt, 0x294: rng.choice([1, 2, 4, 10]), 0x298: recs, 0x29c: nrec}) + \
        gobj(recs, {16: lv[0], 36: lv[1]}) + ['--set', '?s_pSimMan@CSimController@@2PAV_SimMan@@A=0x%08x' % SIMMAN]
    add('10005b00', ['--cases', '4', '--fill', 'floats', '--seed', str(seed + 1), '--deref', '12'] + o +
        args('f:0.005:0.1') + KM_ALL + h.opts())


# ================================================================ units: a hand-made unit_Ship-like object
def ship(h, rng, cls, nrec=None, extra=None):
    """this = a unit of class cls (real vftable pops), nrec propellers (+0x320 / +0x324) each with an engine
    (SShip300: running / damage value pointers, the rpm and damage arrays), a rotating part (+0x10: target
    with a world position, damage pointer +0xA4) or none, declutched or not; m_pGame with a sea (+0x2A8,
    slot 17 Height stubbed as a float); everything else generated floats"""
    vt, base = vt_of(h, '??_7%s@@6B@' % cls)
    n = rng.randint(0, 3) if nrec is None else nrec
    recs = 0x3fe00000
    eng = 0x3fe10000
    f = {0: vt, 0x2c: OBJ, 0x48: GAME, 0x320: recs if n else 0, 0x324: n}
    o = []
    for i in range(n):
        pa = 0x3fe20000 + 0x1000 * i
        dmg = h.alloc(4, rng.choice([0.0, 0.0, 0.5, 1.0]))
        # (every propeller has its rotating part: unit_Ship::Init creates one for each record)
        o += gobj(recs + 0x20 * i, {4: eng, 0x10: pa,
                                    0x1c: bytes([rng.random() < 0.2])})
        o += gobj(pa, {0x2c: rng.choice([OBJ, 0]), 0xa4: dmg})
    on = h.alloc(4, rng.choice([0.0, 1.0]))
    edmg = h.alloc(4, rng.choice([0.0, 0.1, 0.5, 1.0]))
    dmgs = [h.alloc(4, rng.choice([0.0, 0.3])) for _ in range(4)]
    parr = h.alloc(16, *dmgs)
    rpm = h.alloc(16, 0, 0, 0, 0)
    o += gobj(eng, {0: on, 4: edmg, 8: rpm, 0xc: parr})
    svt, sbase = h.vtable(20, pops={17: 8})
    o += gobj(GAME, {0x2a8: svt})
    f.update(extra or {})
    return ecx(THIS) + gobj(THIS, f) + o + \
        ['--code', 'indirect:0x%08x=%s' % (sbase + 4 * 17, fret_code(rng.choice([-1.0, 0.0, 3.0]), 8))], base


# unit_Ship::vf42 / unit_Submarine::vf42 (the propellers): 0..3 propellers in every state above, dt small / 1
for f, cls in (('10007d80', 'unit_Ship'), ('10009f20', 'unit_Submarine')):
    for seed in range(16):
        rng = random.Random(seed)
        h = Heap()
        o, _ = ship(h, rng, cls, extra={0x32c: rng.choice([0.0, 0.5, 100.0])})
        add(f, ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + args(rng.choice(['f:0:0.1', 'k:0x3f800000'])) +
            tree(1) + h.opts())

# Message(msg, p1, p2) of unit_Ship / unit_Submarine: QUERYKIND with the two interface ids and another; the
# rudder order 0 (p1 a float below / inside / above 40 deg, NaN); other messages (obj_Hydro's, stubbed)
for f, cls in (('100080e0', 'unit_Ship'), ('1000b370', 'unit_Submarine')):
    for msg, p1s in ((0x9b191bf3, (0xbefc9973, 0x4b911073, 5)), (0, (f32(-1.0), f32(0.2), f32(1.0), NAN)),
                     (1, (0, 1, 2)), (2, (0, 1)), (3, (0, 1, 7)), (0x900fde93, (0, 1)), (0x1234, (0,))):
        for p1 in p1s:
            h = Heap()
            vt, _ = vt_of(h, '??_7%s@@6B@' % cls)
            pvt, _ = vt_of(h, '??_7CSimUnitBase@@6B@')
            part = h.obj(0x10, {0: pvt})            # m_p4A0[0] a part (ApplyImpulse slot 29), [1] none
            add(f, ['--cases', '4', 'nofp'] + ecx(THIS) + gobj(THIS, {0: vt, 0x4a0: part, 0x4a4: 0}) + args(k(msg), k(p1 & 0xffffffff), 'i:0:1' if msg == 2 else 'p') +
                tree(1, 'Message@unit_Ship', 'Message@obj_Hydro') +       # (SimClamp keeps ecx: run it)
                h.opts())

# vf40 (the debug text) of unit_Airplane / unit_Ship / unit_Submarine: generated floats, 0..2 propellers,
# the rudder (+0x2F0) 0 or not, the speeds small / large; sprintf / WriteText / obj_Hydro::vf40 stubbed
for f, cls in (('100040a0', 'unit_Airplane'), ('100081a0', 'unit_Ship'), ('1000b450', 'unit_Submarine')):
    for seed in range(10):
        rng = random.Random(seed)
        h = Heap()
        # (unit_Ship's vf40 tests m_nRecs; the airplane's and the submarine's read their first propeller
        # unconditionally: a unit of theirs always has one)
        o, _ = ship(h, rng, cls, rng.randint(0 if cls == 'unit_Ship' else 1, 2), {0x2f4: rng.choice([0.0, 0.3])})
        add(f, ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + args('p', 'i:0:600', 'i:0:400', 'p') +
            h.opts())

# SSub41C::Blow(sub, p, dt, lim): the custom convention names `this` / sub ecx / edx in the original, edx / ecx
# in ours.  lim <= 0 / above / below the air left (+0x480); p above / below lim; the rate or the tank limit
for lim in (0.0, -1.0, 0.5, 3.0, 50.0, 'f:0.125:8'):
    for pv in (0.25, 2.0, 'f:0.125:8'):
        sp = lambda v: v if isinstance(v, str) else k(v)        # noqa: E731
        add('1000a690', ['--cases', '30', '--fill', 'floats'] + regmap(('ecx', 'edx'), ('edx', 'ecx')) +
            args(sp(pv), 'f:0.01:1', sp(lim)))

# GetWetArea(dir, lo, hi) of unit_Ship (the hull box over the waterline) and unit_Submarine (the hull part
# +0x49C and the six masts +0x4A0.., Top = slot 28 of the part, a float stub); CSimUnit's part followed
for lo, hi in ((-100.0, 100.0), (0.0, 1.0), (-1.0, 0.5), (5.0, 2.0), (-3.0, 3.0)):
    for seed in range(3):
        rng = random.Random(seed)
        add('100071d0', ['--cases', '10', '--fill', 'floats', '--seed', str(seed + 1)] + ecx(THIS) +
            gobj(THIS, {0x2c: rng.choice([OBJ, 0])}) + gobj(OBJ, {0x28: GEOM}) + args(k(P1), k(lo), k(hi)) + tree(1))
        h = Heap()
        pvt, pbase = vt_of(h, '??_7obj_Extensible@@6B@')
        parts = {}
        o = []
        for i in range(7):
            pa = 0x3ff00000 + 0x1000 * i
            parts[0x49c + 4 * i] = pa if rng.random() < 0.7 else 0
            o += gobj(pa, {0: pvt, 0x2c: rng.choice([OBJ, OBJ, 0])})
        o += ['--code', 'indirect:0x%08x=%s' % (pbase + 4 * 28, fret_code(rng.choice([-2.0, 0.5, 4.0]), 4))]
        add('10009b20', ['--cases', '10', '--fill', 'floats', '--seed', str(seed + 1)] + ecx(THIS) +
            gobj(THIS, parts) + gobj(OBJ, {0x28: GEOM}) + o + args(k(P1), k(lo), k(hi)) + tree(1) + h.opts())


# ================================================================ the units' Init
SIMFINDCTL = '?SimFindCtl@@YAPAUsRuntimeInstance@@PAUsObject@@I_N@Z'
FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def init_env(h, rng, cls, extra=None, gauges=True):
    """a unit to start: this (class cls, real vftable pops; target OBJ, game GAME), OBJ without sub-objects and
    with a geometry; SimFindCtl stubbed to return one object G that serves as the game's gauges (+0x1C -> +0x30
    the 0x44-byte kind table) and as the target's value source (IsValid slot 11 = n records of 0x68 bytes at
    +0x38, each +0x10 a value object: kind +8, Value slot 7 -> a float[3]), or 0; FindByID returning a record
    with a speed table or 0"""
    vt, base = vt_of(h, '??_7%s@@6B@' % cls)
    gvt, gbase = h.vtable(16, pops={11: 0, 2: 4})
    vvt, vbase = h.vtable(10, pops={7: 0})
    n = rng.randint(0, 3)
    G, X, T, R, V, F, FP = (0x3fe40000, 0x3fe41000, 0x3fe42000, 0x3fe43000, 0x3fe44000, 0x3fe45000,
                            0x3fe46000)
    o = gobj(G, {0: gvt, 0x1c: X, 0x38: R}) + gobj(X, {0x30: T})
    for kk in range(4):
        o += gobj(T + 0x44 * kk, {8: rng.choice([0.0, 25.0])})
    for i in range(n):
        o += gobj(R + 0x68 * i, {0x10: V + 0x100 * i}) + gobj(V + 0x100 * i, {0: vvt, 8: rng.randint(0, 3)})
    o += gobj(F, {0x28: rng.choice([0, FP])})
    f = {0: vt, 0x2c: OBJ, 0x48: GAME, 0x294: rng.choice([1, 2, 3, 4, 10]), 0x324: 0}
    f.update(extra or {})
    # (no sub-objects / controllers of their own: HydroFind's inline walk, then the stubbed SimFindCtl)
    o += ecx(THIS) + gobj(THIS, f) + gobj(OBJ, {0x28: GEOM, 0x20: 0, 0x24: 0, 0xa0: 0}) + \
        gobj(GAME, {0x20: 0, 0x24: 0, 0xa0: 0})
    o += ['--ret-of', '%s=0x%08x' % (SIMFINDCTL, G if gauges and rng.random() < 0.7 else 0),
          '--ret-of', 'indirect:0x%08x=%d' % (gbase + 4 * 11, n),
          '--ret-of', 'indirect:0x%08x=0x%08x' % (vbase + 4 * 7, 0x3fe47000),
          '--ret-of', '%s=0x%08x' % (FINDBYID, rng.choice([0, F]))]
    return o, base


# obj_Hydro::Init: CSimUnit::Init failing / passing (stubbed), the geometry generated (length / beam / draught
# of either sign), 1..10 hydro points, the flooding parts found or not; SetBox / SetState / SSimFound::Find
# followed
for seed in range(20):
    rng = random.Random(seed)
    h = Heap()
    o, _ = init_env(h, rng, 'obj_Hydro', {0x180: rng.choice([0.0, 2.0]), 0x190: bytes([rng.randint(0, 1)]),
                                          0x198: rng.choice([0.0, 3.0]), 0x194: rng.choice([0.0, 500.0]),
                                          0x1a8: rng.choice([0.0, 900.0]), 0x1ac: rng.choice([0.0, 6.0]),
                                          0x17c: rng.choice([0.0, 800.0]), 0x184: rng.choice([0.3, 0.5])})
    add('100051e0', ['--cases', '3', '--seed', str(seed + 1)] + o +
        ['--ret-of', '?Init@CSimUnit@@UAEHXZ=%d' % (seed == 0)] + tree(2, 'Init@CSimUnit', 'SimFindCtl') + h.opts())


def wing(h, rng, at, two=None):
    """gobj overlays of a SAirWing at `at`: its parts (CSimRotLink: damage pointer +0xA4, axes +0xAC / +0xB0
    in 0..2), the second part present or not"""
    o = []
    parts = []
    for i in range(2):
        if i == 1 and not (rng.random() < 0.5 if two is None else two):
            parts.append(0)
            continue
        pa = 0x3fe80000 + 0x1000 * len(h.blocks) + 0x100 * i
        a = rng.randint(0, 2)
        b = (a + rng.randint(1, 2)) % 3
        o += gobj(pa, {0xa4: h.alloc(4, rng.choice([0.0, 0.5, 1.0])), 0xac: a, 0xb0: b})
        parts.append(pa)
    return gobj(at, {0: parts[0], 4: parts[1]}) + o


# SAirWing::Act (the rudders' and wings' forces; custom convention: this edi, unit esi) inside unit_Ship::vf35
# (MATCH host: obj_Hydro::vf35 and vf42 stubbed, Act followed); GetImpulseFactor / AddForce are virtual calls of
# the unit (stubbed, AddForce's force vector compared with --deref 12)
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    o, _ = ship(h, rng, 'unit_Ship', 0, {0x2b8: rng.choice([0.0, 0.05, 1.0]),
                                        0x17c: rng.choice([1.0, 1e9]), 0x2e8: rng.choice([0.5, 1e10])})
    o += wing(h, rng, THIS + 0x2d4)
    add('10007a00', ['--host', '10008070', '--cases', '3', '--fill', 'floats', '--seed', str(seed + 1),
                     '--deref', '12'] + o + args('f:0.01:0.2') + KM_ALL +
        tree(1, 'vf35@obj_Hydro', 'vf42@unit_Ship', 'SimApproach') + h.opts())

# unit_Airplane::vf35: unit_Ship::vf35 stubbed, the three wings (Act followed), the autopilot off (+0x3D8 0) or
# on, the target point / height / speed varied
for seed in range(20):
    rng = random.Random(seed)
    h = Heap()
    o, _ = ship(h, rng, 'unit_Airplane', 0, {0x3d8: rng.choice([0.0, 0.0, 50.0, 200.0]),
                                            0x3dc: rng.choice([0.0, 100.0, 3000.0]),
                                            0x320: 0x3fe00000, 0x324: 1})
    for i in range(3):
        o += wing(h, rng, THIS + 0x34c + 0x2c * i)
    # (nofpx: the original keeps s / d[1] / h2 in other places, memory or x87, so the stored-value multiset
    # differs by temporaries; outputs, calls with their vectors and reads compared - P8.md)
    add('10003990', ['nofpx', '--cases', '3', '--fill', 'floats', '--seed', str(seed + 1), '--deref', '12'] + o +
        args('f:0.01:0.2') + KM_ALL + tree(1, 'vf35@unit_Ship', 'SimApproach') + h.opts())

# obj_Hydro::vf32(parts, n) (the break-up): no target / 0..3 parts with geometries; the runtime class category
# 1001 or not (GetRuntimeClass slot 6 returns a hand-made class); the net object (+0x54) and the game record's
# owner (m_p +0x130 -> [1]) present or not; the new obj_Hydro (EngAlloc'ed, its ctor followed) calls its real
# virtuals (Assign / Reset / Init: stubbed in-image calls by name)
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    vt, base = vt_of(h, HYDRO_VT)
    ovt, _ = kvt(h, 'sRefTarget')
    owner = h.obj(0x10, {0: ovt})
    rec = h.obj(0x10, {4: owner if rng.random() < 0.7 else 0})
    rc = h.obj(0x20, {0x12: bytes([0xe9, 0x03]) if seed & 1 else bytes([0, 0])})
    n = rng.randint(0, 3)
    parts = [0x3fe90000 + 0x1000 * i for i in range(n)]
    arr = h.alloc(16, *(parts + [0] * (4 - n)))
    o = ecx(THIS) + gobj(THIS, {0: vt, 0x2c: OBJ if seed % 6 else 0, 0x54: rng.choice([0, 0x3fe98000]),
                                0x130: rng.choice([0, rec]), 0x48: GAME}) + gobj(OBJ, {0x28: GEOM})
    for p in parts:
        o += gobj(p, {0x28: GEOM + 0x100})
    o += ['--ret-of', 'indirect:0x%08x=0x%08x' % (base + 4 * 6, rc)]
    add('100061a0', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o + args(k(arr), k(n)) +
        tree(3, 'Send@CSimNetCtl', 'SimSetVisibleIf') + msgnet(h) + h.opts())


# unit_Submarine::vf35 (the boat's systems): the depth keeper on / off (+0x418), the air intake, the engines
# (the record's owner the diesel or the motor record), the four tanks in every relation of level / wanted (the
# blowing flags), the compressor, the realism settings (+0x4C: switch [1] off / on / none), the front planes
# folding, the depth alarms (+0x340 an object or none); the helpers (Blow / Vent / Flood / Pump / DepthCtl /
# SetEngines / Act / SimApproach / SimRotate) followed, unit_Ship::vf35 stubbed
SUBV = [0.0, 0.5, 1.0, 0.9]
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    o, _ = ship(h, rng, 'unit_Submarine', rng.randint(1, 2))
    svt, _ = kvt(h, 'sRefTarget')
    alarm = h.obj(0x10, {0: svt})
    sett = h.alloc(8, bytes([rng.randint(0, 1) for _ in range(8)]))
    f = {0x418: rng.choice([0.0, 0.0, 30.0]), 0x348: rng.choice([0.0, 1.0, 0.5]), 0x3b8: rng.choice([0.0, 0.01, 3.0]),
         0x340: rng.choice([0, alarm]), 0x4c: rng.choice([0, sett]), 0x414: rng.choice([0.0, 0.5]),
         0x488: h.alloc(4, rng.choice([0.0, 0.5])), 0x46c: h.alloc(4, rng.choice([0.0, 0.5]))}
    for base_t in (0x41c, 0x430, 0x444, 0x458):
        f[base_t + 8] = rng.choice(SUBV)
        f[base_t + 0xc] = rng.choice(SUBV)
        f[base_t + 0x10] = bytes([rng.randint(0, 1), 0, 0, 0])
    eng = 0x3fe10000
    o += gobj(0x3fe00000, {4: rng.choice([eng, THIS + 0x370, THIS + 0x300])}) + gobj(THIS, f)
    o += wing(h, rng, THIS + 0x3bc) + wing(h, rng, THIS + 0x3e8)
    add('1000ad20', ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1), '--deref', '12'] + o +
        args('f:0.01:0.5') + KM_ALL + tree(2, 'vf35@', 'vf42@') + h.opts())     # (the base steps stubbed)


# unit_Ship / unit_Submarine / unit_Airplane ::Init: the base Init stubbed (fails / passes), the environment of
# init_env, 0..2 propellers (+0x320 records whose name +0x10 is a string or none), the rudders' / wings' / planes'
# names (none: SimFindByName stubbed, returning an object or 0), the game's effects (+0xB4); the parts' ctors
# (EngAlloc'ed), Attach, SShip300::Init and SimPosIn followed
BASE_INIT = {'10007450': '?Init@obj_Hydro@@UAEHXZ', '10009230': '?Init@unit_Ship@@UAEHXZ',
             '10003600': '?Init@unit_Ship@@UAEHXZ'}
for f, cls in (('10007450', 'unit_Ship'), ('10009230', 'unit_Submarine'), ('10003600', 'unit_Airplane')):
    for seed in range(14):
        rng = random.Random(seed)
        h = Heap()
        nrec = rng.randint(0, 2)
        name = h.alloc(8, b'prop1\0')
        recs = h.alloc(0x40, *([0] * 16))
        part = h.obj(0xc0, {})          # a rotating part (the airplane's base Init, stubbed, would have made it)
        air = cls == 'unit_Airplane'
        for i in range(nrec):
            h.put(recs, 0x20 * i + 0x10, part if air else rng.choice([name, 0]))
        extra = {0x320: recs if nrec else 0, 0x324: nrec, 0x2d4: part if air else rng.choice([0, name]),
                 0x2d8: rng.choice([0, name]),
                 0x188: rng.choice([10.0, 50.0]), 0x184: rng.choice([0.1, 0.3, 0.9]),
                 0x310: rng.choice([0.0, 1000.0]), 0x318: rng.choice([0.0, 20.0])}
        if cls == 'unit_Submarine':     # obj_Hydro's flooding records (copied and extended by the boat's Init)
            extra.update({0x298: 0x3fed0000, 0x29c: rng.randint(0, 2)})
        o, _ = init_env(h, rng, cls, extra)
        # (no game effects: the propellers' bubble clones are reviewed side by side, P8.md)
        o += gobj(GAME, {0xb4: 0}) + gobj(OBJ, {0x30: 0})
        # the object SimFindByName finds: no sub-objects (Bind, inside the parts' ctors, walks them) and a world
        o += gobj(0x3feb0000, {0x20: 0, 0x2c: OBJ})
        o += ['--ret-of', '%s=%d' % (BASE_INIT[f], seed == 0),
              '--ret-of', '?SimFindByName@@YAPAUsObject@@PAU1@PBD@Z=0x%08x' % rng.choice([0, 0x3feb0000])]
        add(f, ['--cases', '3', '--fill', 'floats', '--seed', str(seed + 1)] + o +
            tree(6, BASE_INIT[f].split('@')[0][1:] + '@' + BASE_INIT[f].split('@')[1], 'SimFindCtl', 'SimFindByName') +
            msgnet(h) + h.opts())

# Functions with an LTCG convention that only run inside a host's followed chain get the host's runs as their
# own evidence: SAirWing::Attach and SShip300::Init (unit_Ship::Init; Attach also in unit_Airplane::Init),
# CSimAttached::Bind (obj_Extensible::Init, obj_Funnel::Init)
for fn, hosts in (('10006f40', ('10007450', '10003600')), ('100070b0', ('10007450',)),
                  ('1002e650', ('1002e960', '1002f980'))):
    for hv in hosts:
        add(fn, *[['--host', hv] + [x for x in r] for r in CASES[hv] if '--host' not in r])
