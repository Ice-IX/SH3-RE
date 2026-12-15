"""cases.py: the P7 evidence runs (docs/dll-rebuild/P7.md), {function: [ec.py option list, ...]}, run by
runcases.py (each run at fpcw 0x027f and 0x007f unless it contains 'nofp').  Hand-made inputs come from mk.py;
fixed memory lives at 0x2000xxxx (outside the generated pointer ranges)."""
import itertools
import random

from mk import mem, args, k, Heap

A = 0x20000000
NAN = 0x7fc00000
VALS = [1.0, -2000000.0, 2000000.0, -1000000.0, 1000000.0, NAN]

CASES = {}


def add(func, *runs):
    CASES.setdefault(func, []).extend(list(r) for r in runs)


def ecx(v):
    return ['--reg', 'ecx=0x%08x' % v]


# ---------------------------------------------------------------- zone geometry
SPH, BOX = 0x2c, 0x34


def sphere(h, vt, typ=0, coll=1, c=(0.0, 0.0, 0.0), r=1.0, link=0):
    return h.obj(SPH, {0: vt, 4: 0, 8: typ, 0xc: bytes([coll]), 0x10: -1.0, 0x14: link, 0x18: 0,
                       0x1c: c[0], 0x20: c[1], 0x24: c[2], 0x28: r})


def box(h, vt, typ=0, lo=(-1.0, -1.0, -1.0), hi=(1.0, 1.0, 1.0)):
    return h.obj(BOX, {0: vt, 4: 1, 8: typ, 0xc: b'\0', 0x10: -1.0, 0x14: 0, 0x18: 0,
                       0x1c: lo[0], 0x20: lo[1], 0x24: lo[2], 0x28: hi[0], 0x2c: hi[1], 0x30: hi[2]})


MESH_POPS = {0: 4, 1: 0, 2: 4, 3: 4, 4: 4, 5: 4, 6: 8, 7: 8, 8: 8, 9: 24}     # CZonesMesh's virtuals
ZONE_POPS = {0: 4, 1: 4, 2: 4, 3: 4, 4: 4, 5: 4, 6: 8, 7: 0, 8: 4, 9: 4, 10: 8}  # CZone's


def mesh_remove_code(h):
    """RemoveSphere / RemoveBox of a fake mesh as real code that only shrinks the count (dec [ecx+0xc] /
    dec [ecx+0x10]; ret 4), so Validate's removal walk terminates as in the game"""
    return ['--code', 'indirect:0x%08x=ff490cc20400' % (h.mesh_vt + 16),
            '--code', 'indirect:0x%08x=ff4910c20400' % (h.mesh_vt + 20)]


def mesh(h, spheres, boxes, rng=None):
    """a CZonesMesh with the given zone descriptions ((type, coll, center, r) / (type, lo, hi))"""
    rng = rng or random.Random(1)
    mvt, mbase = h.vtable(12, pops=MESH_POPS)
    svt, _ = h.vtable(12, pops=ZONE_POPS)
    bvt, _ = h.vtable(12, pops=ZONE_POPS)
    h.mesh_vt = mbase
    sa = 0
    if spheres:
        data = b''
        from mk import pack
        for typ, coll, c, r in spheres:
            data += pack(svt, 0, typ, bytes([coll, 0, 0, 0]), -1.0, 0, 0, c[0], c[1], c[2], r)
        sa = h.alloc(len(data), data)
    ba = 0
    if boxes:
        data = b''
        from mk import pack
        for typ, lo, hi in boxes:
            data += pack(bvt, 1, typ, bytes([0, 0, 0, 0]), -1.0, 0, 0, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2])
        ba = h.alloc(len(data), data)
    m = h.obj(0x1c, {0: mvt, 4: sa, 8: ba, 0xc: len(spheres), 0x10: len(boxes), 0x14: 0, 0x18: 0})
    return m, sa, ba


def rv(rng, lo=-4.0, hi=4.0):
    return tuple(rng.uniform(lo, hi) for _ in range(3))


# InRange(v, def): each coordinate in / below / above range, on the bounds, NaN (the others in range), and
# mixed patterns.
pats = set()
for i in range(3):
    for v in VALS:
        p = [1.0, 1.0, 1.0]
        p[i] = v
        pats.add(tuple(p))
pats |= {(2000000.0, NAN, -2000000.0), (1.0, 2000000.0, 2000000.0), (NAN, NAN, NAN)}
add('?InRange@@YA_NPAMM@Z',
    *[['--cases', '4'] + args(k(A), 'f:-20:20') + mem(A, *p) for p in sorted(pats, key=repr)])

# Validate(report, remove): spheres with type -1 (collision on / off), out-of-range centers / radii, boxes with
# type -1, out-of-range min / max; report null or an object; remove 0 / 1.  Removal is a virtual call (stubbed),
# so the list does not shrink: the loop index walks back and forth as in the game only when the stub is
# followed; here each removal decrements i and the count stays, so the walk terminates on the next zone.
for seed in range(6):
    rng = random.Random(seed)
    h = Heap()
    sph = [(-1, 1, (0.0, 0.0, 0.0), 1.0), (-1, 0, (1.0, 2.0, 3.0), 2.0), (0, 1, (2e6, 0.0, 0.0), 1.0),
           (1, 1, (0.0, 0.0, 0.0), -3e6), (2, 0, (0.0, -2e6, 0.0), 1.0), (3, 1, rv(rng), 1.5), (4, 1, (0.0, 0.0, 0.0), 3e6)]
    rng.shuffle(sph)
    bxs = [(-1, (-1.0, -1.0, -1.0), (1.0, 1.0, 1.0)), (0, (-2e6, 0.0, 0.0), (1.0, 1.0, 1.0)),
           (1, (0.0, 0.0, 0.0), (0.0, 3e6, 0.0)), (2, rv(rng), rv(rng))]
    rng.shuffle(bxs)
    m, _, _ = mesh(h, sph, bxs, rng)
    if seed >= 4:                      # an empty mesh; a mesh of boxes only, one with the "collision" byte set
        m, _, ba = mesh(h, [], [] if seed == 4 else bxs, rng)
        for i in range(len(bxs) if ba else 0):
            h.put(ba, i * BOX + 0xc, 1)
    rep, _ = h.vtable(4, pops={0: 4})
    robj = h.obj(8, {0: rep})
    for remove in (0, 1):
        for report in (0, robj):
            add('?Validate@CZonesMesh@@UAE_NPAUIZoneReport@@_N@Z',
                ['--cases', '2', 'nofp'] + ecx(m) + args(k(report), k(remove)) + h.opts() +
                mesh_remove_code(h))

# Enable(bool) / GetRuntimeClass with the switch off and on / Message(msg, p1, p2) with every message.
add('?Enable@CZonesCtrlClass@@UAEX_N@Z', ['--cases', '20', 'nofp'] + args('i:0:1'))
add('?Enable@CZonesCtrl@@UAEX_N@Z', ['--cases', '20', 'nofp'] + args('i:0:1'))
for v in (0, 1):
    add('?GetRuntimeClass@CZonesCtrl@@UAEPAUsRuntimeClass@@XZ',
        ['--cases', '5', 'nofp', '--set', 'st_10020148=%d:1' % v])    # CZonesCtrl::s_bEnabled (pairs.py)
for seed in range(2):
    h = Heap()
    m, _, _ = mesh(h, [(0, 1, (0.0, 0.0, 0.0), 1.0)], [(0, (-1.0, -1.0, -1.0), (1.0, 1.0, 1.0))])
    for mp in (0, m):
        zc = h.obj(0x70, {0: 0x7fff0000, 0x2c: mp})
        for msg in (0, 1, 9999, 10000, 10001, 10002, 10003, 10004, 10005, 0x1D477B18):
            add('?Message@CZonesCtrl@@UAEHHII@Z',
                ['--cases', '4', 'nofp', '--seed', str(seed + 1)] + ecx(zc) + args(k(msg), 'i:0:1', 'x') + h.opts())
            if mp and msg in (0, 10001, 10004, 0x1D477B18):    # this == 0 (the others dereference it)
                add('?Message@CZonesCtrl@@UAEHHII@Z',
                    ['--cases', '4', 'nofp', '--seed', str(seed + 1)] + args(k(msg), 'i:0:1', 'x') +
                    ['--reg', 'ecx=0'])
add('?GetZoneCount@CZonesCtrl@@UAEHXZ', ['--cases', '100', 'nofp'])
add('?GetZoneCount@CZonesCtrl@@UAEHXZ', ['--cases', '10', 'nofp'] + ecx(A) + mem(A, *([0] * 12)))

# Box / sphere geometry: generated floats (every value class), both closest pointers.
for f in ('?Translate@CBoxZone@@UAEXPAM@Z', '?Translate@CSphereZone@@UAEXPAM@Z', '?GetCenter@CBoxZone@@UAEPAMXZ'):
    add(f, ['--cases', '300', '--fill', 'floats'])
for f in ('?Distance2@CBoxZone@@UAEMPAM0@Z', '?Distance2@CSphereZone@@UAEMPAM0@Z'):
    add(f, ['--cases', '300', '--fill', 'floats'], ['--cases', '100', '--fill', 'floats'] + args('p', 'z'))
    # points inside / on / outside a unit box / sphere
    for seed in range(4):
        rng = random.Random(seed)
        h = Heap()
        z = box(h, 0x7fff0000) if 'Box' in f else sphere(h, 0x7fff0000, r=rng.choice([0.0, 1.0, -1.0]))
        p = h.alloc(16, *[rng.choice([-2.0, -1.0, 0.0, 0.5, 1.0, 2.0]) for _ in range(3)])
        add(f, ['--cases', '3'] + ecx(z) + args(k(p), rng.choice(['p', 'z'])) + h.opts())

# SplitBox(i, axis): i below / in / beyond the count, axis 0..3; AddBox (virtual, stubbed) returning a zone or 0.
for seed in range(3):
    rng = random.Random(seed)
    h = Heap()
    m, _, _ = mesh(h, [], [(rng.randint(0, 5), rv(rng), rv(rng)) for _ in range(3)])
    for ret in ('', 'zero'):
        add('?SplitBox@CZonesMesh@@UAEPAVCBoxZone@@HH@Z',
            ['--cases', '40', '--seed', str(seed + 1)] + ecx(m) + args('i:-1:4', 'i:-1:4') + h.opts() +
            (['--ret-of', 'indirect:0x%08x=0' % (h.mesh_vt + 4 * 3)] if ret else []))

ENGALLOC = 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z'


def zmesh(seed, ns, nb, coll=None):
    rng = random.Random(seed)
    h = Heap()
    sph = [(rng.randint(-1, 5), (coll if coll is not None else rng.randint(0, 1)), rv(rng), rng.uniform(0.1, 3))
           for _ in range(ns)]
    bxs = []
    for _ in range(nb):
        lo = rv(rng)
        bxs.append((rng.randint(-1, 5), lo, tuple(x + rng.uniform(0.1, 3) for x in lo)))
    m, sa, ba = mesh(h, sph, bxs, rng)
    h.sph, h.bxs = sph, bxs
    return h, m, rng


# RemoveSphere / RemoveBox(i): i before, inside, at and beyond the end; the zone copy (operator=) inline.
for seed, (ns, nb) in enumerate([(1, 1), (3, 3), (5, 2)]):
    h, m, rng = zmesh(seed, ns, nb)
    for f, n in (('?RemoveSphere@CZonesMesh@@UAEXH@Z', ns), ('?RemoveBox@CZonesMesh@@UAEXH@Z', nb)):
        for i in range(-1, n + 2):
            add(f, ['--cases', '2', 'nofp'] + ecx(m) + args(k(i)) + h.opts())

# BuildCollision: no / an old collision list, spheres with and without the collision flag, EngAlloc failing.
for seed, (ns, coll) in enumerate([(0, None), (3, 0), (3, 1), (4, None), (6, None)]):
    h, m, rng = zmesh(seed, ns, 0, coll)
    for old in (0, 1):
        if old:
            zvt, _ = h.vtable(12, pops=ZONE_POPS)                  # (delete[] calls the vector deleting dtor)
            h.put(m, 0x14, h.alloc(4 + 2 * SPH, 2, zvt, *([0] * 10), zvt) + 4)  # new[] block: count, elements
        for fail in (0, 1):
            # (EngAlloc failing with collision spheres: both copy into NULL, an original bug; faults alike)
            add('?BuildCollision@CZonesMesh@@UAEXXZ',
                ['--cases', '2', 'nofp'] + ecx(m) + h.opts() + (['--ret-of', ENGALLOC + '=0'] if fail else []) +
                (['fault'] if fail and any(s[1] for s in h.sph) else []))

# AddSphere(s) / AddBox(b): to an empty and a filled mesh, b null, EngAlloc failing.
for seed, (ns, nb) in enumerate([(0, 0), (2, 3)]):
    h, m, rng = zmesh(seed, ns, nb)
    zb = h.alloc(24, *[rng.uniform(-3, 3) for _ in range(6)])
    for fail in (0, 1):
        ro = ['--ret-of', ENGALLOC + '=0'] if fail else []
        add('?AddSphere@CZonesMesh@@UAEPAVCSphereZone@@PAM@Z', ['--cases', '2', 'nofp'] + ecx(m) + args(k(zb)) +
            h.opts() + ro)
        for b in (0, zb):
            add('?AddBox@CZonesMesh@@UAEPAVCBoxZone@@PAM@Z', ['--cases', '2', 'nofp'] + ecx(m) + args(k(b)) +
                h.opts() + ro)

# RayIntersect(org, dir, dist, point, normal, filter): rays from random origins toward the zones, along the
# axes (dir components 0) and away from them; point / normal / filter null or not (filter: a stub whose return
# value varies by call).
for seed in range(8):
    h, m, rng = zmesh(seed, rng_n := (seed % 3) + 1, (seed % 4) + 1)
    org = h.alloc(12, *rv(rng, -6, 6))
    d = [rng.uniform(-1, 1) for _ in range(3)]
    if seed % 2:
        d[rng.randint(0, 2)] = 0.0
    if seed == 6:
        d = [0.0, 0.0, 1.0]
    dr = h.alloc(12, *d)
    dist = h.alloc(4, rng.choice([1000.0, 5.0, 0.5]))
    pt = h.alloc(12, 0, 0, 0)
    nm = h.alloc(36, *([0] * 9))
    for p_, n_, f_ in ((pt, nm, 0), (0, 0, 0), (pt, 0, 0x7f000000), (0, nm, 0x7f000000)):
        add('?RayIntersect@CZonesMesh@@UAEPAVCZone@@PAM0000P6A_NPAV2@@Z@Z',
            ['--cases', '3', '--seed', str(seed + 1)] + ecx(m) + args(k(org), k(dr), k(dist), k(p_), k(n_), k(f_)) +
            h.opts())
# rays aimed at a zone's center (hits), and the boundary rays of the unit box: q on a max face (inside in the
# original), on a min face, a grazing ray along a face.
import math  # noqa: E402
for seed in range(8, 16):
    h, m, rng = zmesh(seed, 2, 2)
    org = rv(rng, -8, 8)
    if seed % 2:
        c = h.sph[seed % 2][2]
    else:
        lo, hi = h.bxs[seed % 2][1], h.bxs[seed % 2][2]
        c = tuple((a + b) / 2 for a, b in zip(lo, hi))
    d = [c[i] - org[i] for i in range(3)]
    n = math.sqrt(sum(x * x for x in d)) or 1.0
    o = h.alloc(12, *org)
    dr = h.alloc(12, *[x / n for x in d])
    dist = h.alloc(4, 1000.0)
    pt = h.alloc(12, 0, 0, 0)
    nm = h.alloc(36, *([0] * 9))
    for p_, n_ in ((pt, nm), (0, 0)):
        add('?RayIntersect@CZonesMesh@@UAEPAVCZone@@PAM0000P6A_NPAV2@@Z@Z',
            ['--cases', '2'] + ecx(m) + args(k(o), k(dr), k(dist), k(p_), k(n_), k(0)) + h.opts())
for seed, dmax in ((20, 0.01), (21, 1000.0)):         # spheres only; a sphere hit beyond *dist
    h, m, rng = zmesh(seed, 2, 0)
    org = rv(rng, -8, 8)
    c = h.sph[0][2]
    d = [c[i] - org[i] for i in range(3)]
    n = math.sqrt(sum(x * x for x in d)) or 1.0
    o, dr, dist = h.alloc(12, *org), h.alloc(12, *[x / n for x in d]), h.alloc(4, dmax)
    add('?RayIntersect@CZonesMesh@@UAEPAVCZone@@PAM0000P6A_NPAV2@@Z@Z',
        ['--cases', '2'] + ecx(m) + args(k(o), k(dr), k(dist), k(0), k(0), k(0)) + h.opts())
for org, d in (((-1.0, 0.5, 1.0), (1.0, 0.0, 0.0)), ((-1.0, 0.5, 0.0), (1.0, 0.0, 0.0)),
               ((0.5, -1.0, 1.0), (0.0, 1.0, 0.0)), ((2.0, 0.5, 0.5), (-1.0, 0.0, 0.0)),
               ((0.5, 0.5, 3.0), (0.0, 0.0, -1.0)), ((-1.0, 1.0, 1.0), (1.0, 0.0, 0.0))):
    h = Heap()
    m, _, _ = mesh(h, [], [(0, (0.0, 0.0, 0.0), (1.0, 1.0, 1.0))])
    o, dr, dist = h.alloc(12, *org), h.alloc(12, *d), h.alloc(4, 1000.0)
    pt, nm = h.alloc(12, 0, 0, 0), h.alloc(36, *([0] * 9))
    add('?RayIntersect@CZonesMesh@@UAEPAVCZone@@PAM0000P6A_NPAV2@@Z@Z',
        ['--cases', '2'] + ecx(m) + args(k(o), k(dr), k(dist), k(pt), k(nm), k(0)) + h.opts())

# ---------------------------------------------------------------- objects of the zones user data
FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
SWEEP = 'imp:utils.dll!?Sweep@FullHSweep@utl@@SAPAUsRuntimeInstance@@PAUsObject@@PAUsVirtual@@IH@Z'
GETRTC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
IBB = '?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z'
RI_POPS = {0: 4, 1: 0, 2: 4, 3: 8, 4: 0, 5: 0, 6: 8, 7: 8, 8: 8, 9: 12, 10: 0, 11: 0, 12: 0, 13: 12, 14: 4}


def sobj(h, rng, name=1, sub=0, child=0, sibling=0):
    vt, _ = h.vtable(20, pops=RI_POPS)
    nm = h.alloc(8, b'obj\0') if name else 0
    w = [rng.uniform(-1, 1) for _ in range(12)]
    fields = {0: vt, 0x1c: nm, 0x20: sub, 0x30: child, 0x34: sibling}
    for i, v in enumerate(w):
        fields[0x6c + 4 * i] = v
    return h.obj(0xb4, fields)


def zctrl(h, rng, m, nstates=0, zones=None, damage=0):
    """a CZonesCtrl (0x6c bytes) on mesh m, with nstates CZoneStates (0x68 each, m_pZone +0x10)"""
    vt, base = h.vtable(20, pops=RI_POPS)
    st = 0
    if nstates:
        data = b''
        from mk import pack
        for i in range(nstates):
            data += pack(0x7ffe0000, 0, 0, 0, zones[i] if zones else 0) + b'\0' * (0x68 - 0x14)
        st = h.alloc(4 + len(data), nstates, data) + 4
    zc = h.obj(0x6c, {0: vt, 0x18: 1, 0x28: 0x7ffd0000, 0x2c: m, 0x30: 0, 0x34: 1, 0x38: st, 0x3c: 0x7ffc0000,
                      0x68: damage})
    return zc, base


# CZonesCtrl(list, owner, flag): no list (flag 0 / 1), an empty list, a list whose first node has no next, lists
# of 3-4 nodes where IsKindOf(ZONES) is true for some (removed and DeleteMe'd), one of them `this`.
for seed in range(10):
    rng = random.Random(seed)
    h = Heap()
    this = h.alloc(0x70, *([0] * 28))
    yes, ybase = h.vtable(20, pops=RI_POPS)
    no, nbase = h.vtable(20, pops=RI_POPS)
    nodes = []
    n = [0, 1, 3, 4][seed % 4]
    nxt = 0
    for i in range(n):
        nd = h.obj(0x20, {0: rng.choice([yes, no]), 4: nxt})
        nxt = nd
        nodes.append(nd)
    # sRefTarget(list) (stubbed) links this at the head in the game: the list is this -> nodes
    h.put(this, 4, nxt)
    head = h.alloc(4, this)
    ro = ['--ret-of', 'indirect:0x%08x=1' % (ybase + 8), '--ret-of', 'indirect:0x%08x=0' % (nbase + 8)]
    for lst, flag in ((0, 0), (0, 1), (head, 0), (head, 1)):
        add('??0CZonesCtrl@@QAE@PAPAUsRuntimeInstance@@I_N@Z',
            ['--cases', '2', 'nofp', '--mapname', 'vt_node=100197f4,??_7?$TListNode@VCZonesCtrl@@@@6B@'] +
            ecx(this) + args(k(lst), 'x', k(flag)) + h.opts() + ro)

# CZonesCtrl(other): with and without a damage owner, a mesh with 0 / some zones, no mesh, EngAlloc failing.
for seed, (ns, nb) in enumerate([(0, 0), (2, 1), (1, 3), (3, 0)]):
    h, m, rng = zmesh(seed, ns, nb)
    this = h.alloc(0x70, *([0] * 28))
    dmg = sobj(h, rng)
    for mp in (m, 0):
        for d in (0, dmg):
            other, _ = zctrl(h, rng, mp, damage=d)
            for fail in (0, 1):
                add('??0CZonesCtrl@@QAE@AAV0@@Z',
                    ['--cases', '2', 'nofp', '--mapname', 'vt_node=100197f4,??_7?$TListNode@VCZonesCtrl@@@@6B@'] +
                    ecx(this) + args(k(other)) + h.opts() + (['--ret-of', ENGALLOC + '=0'] if fail else []))

# Load(data, size): a damage owner or not; the class switch (CZonesCtrlClass::s_bEnabled, st_10020644) on / off;
# Validate's answer; zones removed (the report's indices, written by the stubbed Validate: none); DamageEffects'
# class there or not, the controller there or not, its creation failing; old states or none; zone count 0 / 3.
# Validate (a stub of real code): fills the collector (report = [esp+4]) with box / sphere indices and
# returns false, or returns true without reporting.
VALIDATE_CODE = [
    '8b442404' 'c7800801000002000000' 'c7400805000000' 'c7400c07000000'
    'c7800c02000001000000' 'c7800c01000003000000' '31c0' 'c20800',     # 2 boxes, 1 sphere
    '8b442404' 'c7800c02000002000000' 'c7800c01000004000000' 'c7801001000009000000' '31c0' 'c20800',
    '8b442404' 'c7800801000001000000' 'c7400806000000' '31c0' 'c20800',  # 1 box
    'b001' 'c20800']                                                    # all good
for seed in range(12):
    rng = random.Random(seed)
    h, m, _ = zmesh(seed, 2, 1)
    mvt = h.mesh_vt
    dmg = sobj(h, rng)
    obj = sobj(h, rng, name=seed % 3)
    zc, zbase = zctrl(h, rng, m, nstates=(2 if seed % 2 else 0), damage=(dmg if seed % 4 == 3 else 0))
    h.put(zc, 8, obj + 0x20)          # pprev: the object's subObjects link (the object is pprev - 0x20)
    devt, debase = h.vtable(8, pops={1: 0, 5: 12})
    de = h.obj(8, {0: devt})
    ctl, cbase = h.vtable(20, pops=RI_POPS)
    cobj = h.obj(0x40, {0: ctl})
    ro = ['--ret-of', 'indirect:0x%08x=%d' % (zbase + 44, [0, 3][seed % 2]),          # GetZoneCount
          '--code', 'indirect:0x%08x=%s' % (mvt + 32, VALIDATE_CODE[seed % 4]),       # Validate
          '--ret-of', GETRTC + '=%d' % (de if seed % 5 else 0),
          '--ret-of', FINDBYID + '=%d' % (0 if seed % 3 else cobj),
          '--ret-of', 'indirect:0x%08x=%d' % (debase + 20, cobj if seed % 7 else 0)]   # CreateInstance
    for en in (0, 1):
        add('?Load@CZonesCtrl@@UAEHPADH@Z',
            ['--cases', '2', 'nofp', '--set', 'st_10020644=%d:1' % en] + ecx(zc) + args('p', 'i:0:64') +
            h.opts() + ro)

# UpdateZones(obj): first call (no root yet: the object list is swept) or nested; the list found or not; zones
# found or not; the collision list there or not; zone types below / at / above the maximum of the zone props
# (or no props); siblings and children (the recursion is a stubbed call: its arguments are compared).
for seed in range(24):
    rng = random.Random(seed)
    h, m, _ = zmesh(seed, 2, 1)
    if seed % 3 == 0:
        h.put(m, 0x14, h.alloc(SPH, *([0] * 11)))
    zs = [sphere(h, 0x7ffb0000, typ=rng.choice([0, 3, 4, 5, 9])) for _ in range(3)]
    zc, zbase = zctrl(h, rng, m, nstates=3, zones=zs)
    sib = sobj(h, rng) if seed % 2 else 0
    chl = sobj(h, rng) if seed % 4 < 2 else 0
    obj = sobj(h, rng, name=seed % 5, child=chl, sibling=sib)
    lvt, _ = h.vtable(4, pops={0: 4, 1: 4, 2: 4})
    olist = h.obj(8, {0: lvt})
    props = h.obj(0x50, {0x2c: 4})
    root = [0, obj, 0x30303030][seed % 3]
    ro = ['--ret-of', 'indirect:0x%08x=%d' % (zbase + 44, [3, 3, 0, 1][(seed // 3) % 4]),
          '--ret-of', FINDBYID + '=%d' % (zc if seed % 6 != 5 else 0),
          '--ret-of', SWEEP + '=%d' % (olist if seed % 4 != 1 else 0)]
    add('?UpdateZones@@YAXPAUsObject@@@Z',
        ['--cases', '2', 'nofp', '--set', 'st_1002067c=%d' % root, '--set',
         '?g_pZonesProps@@3PAVCZonesProps@@A=%d' % (props if seed % 5 else 0)] + args(k(obj)) + h.opts() + ro +
        (['--set', 'st_10020678=%d' % olist] if root and seed % 2 else []))     # nested: the list of the root

# FindNearest(p, r, dist, index, flags, obj): obj 0 (this, its m_n30 object) or another object; zones found or
# not; sphere / box / other shapes; overlap and box tests both ways; flags 0..3; siblings / children.
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    zs = [sphere(h, 0x7ffb0000, c=rv(rng), r=rng.uniform(0.5, 2)) if rng.random() < 0.5 else
          box(h, 0x7ffb0000, lo=rv(rng, -2, 0), hi=rv(rng, 0, 2)) for _ in range(3)]
    h.put(zs[0], 4, 2) if seed % 5 == 4 else None
    zc, zbase = zctrl(h, rng, 0, nstates=3, zones=zs)
    sib = sobj(h, rng) if seed % 2 else 0
    chl = sobj(h, rng) if seed % 3 else 0
    obj = sobj(h, rng, child=chl, sibling=sib)
    h.put(zc, 0x30, obj)
    p = h.alloc(12, *rv(rng))
    dist = h.alloc(4, rng.uniform(0.5, 5))
    idx = h.alloc(4, 0x55)
    ro = ['--ret-of', 'indirect:0x%08x=3' % (zbase + 44),
          '--ret-of', FINDBYID + '=%d' % (zc if seed % 7 else 0),
          '--ret-of', IBB + '=%d' % (seed % 2)]
    for o in (0, obj):
        add('?FindNearest@CZonesCtrl@@QAEPAV1@PAMM0PAHIPAUsObject@@@Z',
            ['--cases', '3'] + ecx(zc) + args(k(p), 'f:0.5:3', k(dist), k(idx), k(seed % 4), k(o)) + h.opts() + ro)

# ---------------------------------------------------------------- SH3ColManager helpers
import struct as _st  # noqa: E402


def fret(value, pop):
    """x86 for a stub method that returns the float `value` in st0 and pops `pop` bytes:
    push imm32; fld dword [esp]; pop eax; ret pop"""
    return '68' + _st.pack('<f', value).hex() + 'd90424' + '58' + 'c2' + _st.pack('<H', pop).hex()


BODY_POPS = {19: 4, 25: 0, 26: 8, 27: 16, 28: 8, 29: 8, 32: 8, 33: 8, 36: 4}


def body(h, rng, mass=None):
    vt, base = h.vtable(40, pops=BODY_POPS)
    f = {0: vt, 0x40: bytes([1]), 0x58: mass if mass is not None else rng.uniform(0.1, 3)}
    for i in range(3):
        f[0x80 + 4 * i] = rng.uniform(-2, 2)
    for i in range(12):
        f[0x90 + 4 * i] = rng.uniform(-1, 1)
    return h.obj(0xd0, f), base


# SphereOverlap: generated floats, with point / normal null in turn; touching and separate spheres.
add('?SphereOverlap@@YAMPAM00000@Z', ['--cases', '300', '--fill', 'floats'],
    ['--cases', '100', '--fill', 'floats'] + args('p', 'p', 'p', 'p', 'z', 'p'),
    ['--cases', '100', '--fill', 'floats'] + args('p', 'p', 'p', 'p', 'p', 'z'),
    ['--cases', '100', '--fill', 'floats'] + args('p', 'p', 'p', 'p', 'z', 'z'))
# LinePlane(p, dir, plane, out): generated; a direction parallel to the plane (k == 0) with d 0 / not 0.
add('?LinePlane@@YAMPAM000@Z', ['--cases', '300', '--fill', 'floats'])
for d0 in (0.0, 1.0):
    h = Heap()
    p, dr = h.alloc(12, 1.0, 2.0, d0), h.alloc(12, 1.0, 0.0, 0.0)
    pl, out = h.alloc(16, 0.0, 0.0, 1.0, 0.0), h.alloc(12, 0, 0, 0)
    add('?LinePlane@@YAMPAM000@Z', ['--cases', '2'] + args(k(p), k(dr), k(pl), k(out)) + h.opts())
# GetTerrainQuad(terrain, x, z, quad): the height field's GetHeights (slot 2: two doubles and four pointers).
for seed in range(3):
    h = Heap()
    vt, _ = h.vtable(4, pops={2: 32})
    hf = h.obj(8, {0: vt})
    ter = h.obj(12, {8: hf})
    q = h.alloc(48, *([0] * 12))
    add('?GetTerrainQuad@@YAXPAUCTerrain@@HHPAY02M@Z',
        ['--cases', '20', '--seed', str(seed + 1)] + args(k(ter), 'i:-200:200', 'i:-200:200', k(q)) + h.opts())
# TerrainCell(x, z, ...): positions over the whole map, cell borders, negative / large coordinates.
for seed in range(6):
    rng = random.Random(seed)
    h = Heap()
    outs = [h.alloc(4, 0x55555555) for _ in range(6)]
    xs = [rng.uniform(-2.2e7, 2.2e7), rng.choice([0.0, 120000.0, -120000.0, 600.0, -0.5, 21600000.0]),
          rng.uniform(-1e6, 1e6)]
    for x in xs:
        z = rng.choice(xs)
        xd, zd = _st.unpack('<II', _st.pack('<d', x)), _st.unpack('<II', _st.pack('<d', z))
        add('?TerrainCell@@YAXNNPAH0PAI1PAM2@Z',
            ['--cases', '2'] + args(k(xd[0]), k(xd[1]), k(zd[0]), k(zd[1]), *[k(o) for o in outs]) + h.opts())
# RelativeTransform(tr, a, b, ...): the same and different objects (the callees, Kernel math, are stubbed).
# Both call TransformPoint (0x100016a0, p6, alias-safe since 2026-11-21) out of line: executed (followed); the
# Kernel math as models (kmath, below).
XFORM = ['--followmap', '100016a0=?TransformPoint@@YAXPAM00@Z']
add('?RelativeTransform@@YAXAAUTransform3D@@PAUsObject@@10@Z', ['--cases', '100'] + XFORM)
# ImpulseOnSurface(body, rebound, p, n) / ImpulseBetween(a, b, rebound, pa, pb, hit): rigid bodies with stub
# methods returning chosen floats (factors 0 / positive / negative, approach and separation velocities).
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    ba, abase = body(h, rng)
    bb, bbase = body(h, rng)
    p, n = h.alloc(12, *rv(rng)), h.alloc(12, *rv(rng, -1, 1))
    pb = h.alloc(12, *rv(rng))
    fa = [0.0, 1.0, -0.5, 2.5][seed % 4]
    fb = [0.0, 0.7, 3.0][seed % 3]
    code = ['--code', 'indirect:0x%08x=%s' % (abase + 4 * 28, fret(fa, 8)),
            '--code', 'indirect:0x%08x=%s' % (bbase + 4 * 28, fret(fb, 8)),
            '--code', 'indirect:0x%08x=%s' % (abase + 4 * 27, fret(fa + fb, 16)),
            '--code', 'indirect:0x%08x=%s' % (bbase + 4 * 27, fret(fb, 16)),
            '--code', 'indirect:0x%08x=%s' % (abase + 4 * 25, fret(rng.uniform(0, 5), 0))]
    # GetPointVelocity (slot 26, real code): v = constant vector per body (write 3 floats to [esp+4])
    for base, vv in ((abase, rv(rng)), (bbase, rv(rng))):
        c = '8b442404' + ''.join('c740%02x%s' % (4 * i, _st.pack('<f', vv[i]).hex()) for i in range(3)) + 'c20800'
        code += ['--code', 'indirect:0x%08x=%s' % (base + 4 * 26, c)]
    hit = h.obj(0x48, {0x10: rng.uniform(-1, 1), 0x14: rng.uniform(-1, 1), 0x18: rng.uniform(-1, 1)})
    add('?ImpulseOnSurface@@YAXPAUCRigidBody@@MPAM1@Z',
        ['--cases', '3'] + args(k(ba), 'f:0:1', k(p), k(n)) + h.opts() + code)
    add('?ImpulseBetween@@YAXPAUCRigidBody@@0MPAM1PAUSColPair@@@Z',
        ['--cases', '3'] + args(k(ba), k(bb), 'f:0:1', k(p), k(pb), k(hit)) + h.opts() + code)


def colobj(h, rng, nzones=2, nsph=2, zones_flag=1):
    """a ColisionableObject view: +0x44 the head of its zone-controller list (TListNode: next +4, owner +0xc),
    +0xd0 m_pZones; each controller (+0x2c mesh, +0x30 object) with nsph collision spheres (m_pAll)"""
    nxt = 0
    for _ in range(nzones):
        obj = sobj(h, rng)
        data = b''
        from mk import pack
        for _ in range(nsph):
            c = rv(rng, -3, 3)
            data += pack(0x7ffb0000, 0, 0, bytes([1, 0, 0, 0]), -1.0, 0, 0, c[0], c[1], c[2], rng.uniform(0.2, 2))
        allz = h.alloc(len(data) or 4, data or b'\0' * 4)
        m = h.obj(0x1c, {0: 0x7ffa0000, 0x14: allz, 0x18: nsph})
        zc = h.obj(0x6c, {0: 0x7ff90000, 0x2c: m, 0x30: obj})
        nxt = h.obj(0x10, {0: 0x7ff80000, 4: nxt, 0xc: zc})
    return h.obj(0x200, {0: 0x7ff70000, 0x44: nxt, 0xd0: zones_flag})


NORMALIZE = 'imp:kernel.dll!?Normalize@@YAMAAY02M0@Z'
# SphereHit(col, so, p, normal, depth): no zones, zones with 0..3 spheres; the collider's Collide (slot 16, two
# pointers) hitting or not; Normalize (stubbed) returning distances below / above the radius.
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    col = colobj(h, rng, nzones=seed % 3 + 1, nsph=seed % 4, zones_flag=0 if seed == 11 else 1)
    svt, sbase = h.vtable(20, pops={16: 8, 17: 4})
    so = h.obj(8, {0: svt})
    p, nrm, dep = h.alloc(12, *rv(rng)), h.alloc(12, 0, 0, 0), h.alloc(4, 0)
    hit = sobj(h, rng)
    ro = ['--ret-of', 'indirect:0x%08x=%d' % (sbase + 64, hit if seed % 3 else 0)] if seed % 4 != 1 else []
    ro += ['--code', '%s=%s' % (NORMALIZE, fret(rng.choice([0.1, 0.5, 1.5, 4.0]), 0))]
    add('?SphereHit@@YAPAUsObject@@PAVColisionableObject@@PAUCStaticCollider@@PAM22@Z',
        ['--cases', '3'] + args(k(col), k(so), k(p), k(nrm), k(dep)) + h.opts() + ro)

# ---------------------------------------------------------------- the Kernel math as deterministic models
from mk import code_write  # noqa: E402
T3D_CTOR = 'imp:kernel.dll!??0Transform3D@@QAE@_N@Z'
VIT = 'imp:kernel.dll!?VectorInverseTransform@@YAXAAY02MAAUTransform3D@@0@Z'
VIR = 'imp:kernel.dll!?VectorInverseRotate@@YAXAAY02MAAY122M0@Z'
MPT = 'imp:kernel.dll!?MatrixProductWithTranspose@@YAXAAY122M00@Z'
MP = 'imp:kernel.dll!?MatrixProduct@@YAXAAY122M00@Z'


def kmath(rng):
    """--code models of the Kernel math imports: each writes fixed (per run) random values to its output"""
    m9 = lambda: [rng.uniform(-1, 1) for _ in range(9)]       # noqa: E731
    return ['--code', '%s=%s' % (T3D_CTOR, code_write(None, m9() + list(rv(rng)) + [0], pop=4)),
            '--code', '%s=%s' % (VIT, code_write(0, list(rv(rng)))),
            '--code', '%s=%s' % (VIR, code_write(0, list(rv(rng, -1, 1)))),
            '--code', '%s=%s' % (MPT, code_write(0, m9())),
            '--code', '%s=%s' % (MP, code_write(0, m9())),
            '--code', '%s=%s' % (NORMALIZE, fret(rng.uniform(0.5, 3), 0))]


def colobj2(h, rng, nzones, nsph, zones_flag=1, target_same=False):
    """a ColisionableObject for CollidePair / the manager: zone controllers whose spheres have a real-code
    GetCenter (slot 7: lea eax, [ecx + 0x1c]; ret), m_Local (+0xd4), the target object (+0x2c)"""
    zvt, zbase = h.vtable(12, pops=ZONE_POPS)
    h.code = getattr(h, 'code', []) + ['--code', 'indirect:0x%08x=8d411cc3' % (zbase + 28)]
    nxt = 0
    objs = []
    for _ in range(nzones):
        obj = sobj(h, rng)
        objs.append(obj)
        data = b''
        from mk import pack
        for _ in range(nsph):
            c = rv(rng, -3, 3)
            data += pack(zvt, 0, 0, bytes([1, 0, 0, 0]), -1.0, 0, 0, c[0], c[1], c[2], rng.uniform(0.2, 2))
        allz = h.alloc(len(data) or 4, data or b'\0' * 4)
        m = h.obj(0x1c, {0: 0x7ffa0000, 0x14: allz, 0x18: nsph})
        zc = h.obj(0x6c, {0: 0x7ff90000, 0x2c: m, 0x30: obj})
        nxt = h.obj(0x10, {0: 0x7ff80000, 4: nxt, 0xc: zc})
    f = {0: 0x7ff70000, 0x44: nxt, 0xd0: zones_flag, 0x2c: objs[0] if (target_same and objs) else sobj(h, rng)}
    for i in range(13):
        f[0xd4 + 4 * i] = rng.uniform(-1, 1)
    return h.obj(0x200, f)


SWEPT = '?SweptSphere@@YAMPAM0000@Z'
# CollidePair(a, b, hit): no zones on either / one side; 1-2 zone controllers of 0-2 spheres each; the object
# its own target (RelativeTransform's copy path) or not; SweptSphere (stubbed) before / after 1; GetCenter real.
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    a = colobj2(h, rng, seed % 2 + 1, (seed // 2) % 3, zones_flag=0 if seed == 15 else 1, target_same=seed % 3 == 0)
    b = colobj2(h, rng, (seed // 3) % 2 + 1, 2, zones_flag=0 if seed in (14, 15) else 1, target_same=seed % 4 == 0)
    hit = h.alloc(0x48, *([0] * 18))
    ro = kmath(rng) + h.code + ['--code', '%s=%s' % (SWEPT, fret([0.3, 0.9, 1.5, 0.05][seed % 4], 0))]
    add('?CollidePair@@YA_NPAVColisionableObject@@0PAUSColPair@@@Z',
        ['--cases', '2'] + args(k(a), k(b), k(hit)) + h.opts() + ro)

# RelativeTransform(out, obj, root, tr): obj == root (the copy) or not; the Kernel math as models, so the in-place
# point transform out.t = tr * out.t sees defined values (the aliasing case the P7 fix is about).
for seed in range(6):
    h = Heap()
    rng = random.Random(seed)
    a = sobj(h, rng)
    b = a if seed % 3 == 0 else sobj(h, rng)
    t = h.alloc(0x34, *([0] * 13))
    t2 = h.alloc(0x34, *[rng.uniform(-1, 1) for _ in range(12)], 0)
    add('?RelativeTransform@@YAXAAUTransform3D@@PAUsObject@@10@Z',
        ['--cases', '3'] + args(k(t), k(a), k(b), k(t2)) + h.opts() + kmath(rng) + XFORM)

# ---------------------------------------------------------------- DamageMessages
# SweptSphere(s1, p1, s2, p2, tr): generated floats (TransformPoint followed); spheres that meet / miss.
add('?SweptSphere@@YAMPAM0000@Z', ['--cases', '300', '--fill', 'floats'] + XFORM)
for seed in range(10):
    rng = random.Random(seed)
    h = Heap()
    s1 = h.alloc(16, *rv(rng, -2, 2), rng.uniform(0.2, 2))
    s2 = h.alloc(16, *rv(rng, -2, 2), rng.uniform(0.2, 2))
    p1 = h.alloc(12, *rv(rng, -2, 2))
    p2 = h.alloc(12, *rv(rng, -2, 2))
    tr = h.alloc(48, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, *rv(rng, -1, 1))
    add('?SweptSphere@@YAMPAM0000@Z', ['--cases', '2'] + args(k(s1), k(p1), k(s2), k(p2), k(tr)) + h.opts() + XFORM)

# IsSubmerged(obj, flags): visible / not, a geometry with / without faces, box tops above / below the water;
# siblings and children by flags 0..3 (the recursion is a stubbed call).
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    gfields = {0x44 + 4 * i: rng.uniform(-3, 3) for i in range(0)}
    geo = h.alloc(0x200, *([0] * 128))
    obj = sobj(h, rng, child=sobj(h, rng) if seed % 2 else 0, sibling=sobj(h, rng) if seed % 3 else 0)
    h.put(obj, 0xac, 0x01000000 if seed % 5 else 0)      # visible (+0xaf)
    h.put(obj, 0x28, geo if seed % 7 else 0)
    add('?IsSubmerged@@YA_NPAUsObject@@I@Z', ['--cases', '4', '--fill', 'mixed'] + args(k(obj), 'i:0:3') +
        h.opts() + ['--mem', '%08x=%s' % (geo, bytes(rng.getrandbits(8) for _ in range(0x200)).hex())])
add('?IsSubmerged@@YA_NPAUsObject@@I@Z', ['--cases', '200'] + args('p', 'i:0:3'))

# The message streams: writing / reading, an error already set, room for 0..all bytes.
MS_FOLLOW = ['--followmap', '10015db0=?SerializeByte@CColMsgStream@@QAE_NPAE@Z',
             '--followmap', '10015e20=?SerializeShort@CColMsgStream@@QAE_NPAG@Z',
             '--followmap', '10003370=?WriteInt@CColMsgStream@@QAE_NI@Z',
             '--followmap', '10002340=?ReadInt@CColMsgStream@@QAE_NPAX@Z']


def stream(h, rng, writing, error, size, pos):
    buf = h.alloc(max(size, 4) + 8, bytes(rng.getrandbits(8) for _ in range(max(size, 4) + 8)))
    return h.obj(0x20, {0: 0x7ff60000, 4: buf, 8: size, 0xc: pos, 0x10: bytes([writing]), 0x18: bytes([error])})


for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    w, e = seed % 2, 1 if seed % 7 == 6 else 0
    size = rng.choice([0, 1, 2, 3, 5, 8, 12, 13, 40])
    s = stream(h, rng, w, e, size, rng.randint(0, max(size, 1)))
    v = h.alloc(16, rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32), 0)
    # SerializeShort: the original's 0x10015e20 against our CColMsgStream::SerializeShort (the report binds
    # GetID there: an sh3match misbind)
    add('p7_SerializeShort', ['--cases', '2', 'nofp', '--ret', 'bool', '--mapname',
                              'p7_SerializeShort=10015e20,?SerializeShort@CColMsgStream@@QAE_NPAG@Z'] +
        ecx(s) + args(k(v)) + h.opts())
    add('?SerializeDamagePos@@YAXPAVCColMsgStream@@PAUSDamagePos@@@Z',
        ['--cases', '2', 'nofp'] + args(k(s), k(v)) + h.opts())
    # CDamageMessage::Serialize: the zone states (count byte, then two bytes per zone)
    st = h.alloc(64, bytes(rng.getrandbits(8) for _ in range(64)))
    # (`this` is the IMessage base at +4: m_pStates +0x28, m_nStates +0x2c from it)
    msg = h.obj(0x40, {0x28: st, 0x2c: bytes([rng.randint(0, 5)])})
    add('?Serialize@CDamageMessage@@UAEXPAUCMsgStream@MsgNet@@@Z',
        ['--cases', '2', 'nofp'] + ecx(msg) + args(k(s)) + h.opts() + MS_FOLLOW)

# ---------------------------------------------------------------- SH3CollisionEffects
GETAP = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'
SPRINTF_NONE = []


def colfx(h, rng, body_mass):
    """a ColisionableObject view for the effects: +0x2c its object (world), +0xb0 armor, +0xc8 the rigid body
    (+0x58 mass) or none"""
    obj = sobj(h, rng)
    b = h.obj(0x60, {0x58: body_mass}) if body_mass is not None else 0
    return h.obj(0x100, {0x2c: obj, 0xb0: rng.uniform(0, 3), 0xc8: b}), obj


# OnCollision(pair) / OnImpact(hit): energies (negative / small / large), bodies with mass or none, the effects'
# auto pointers set or not (sAutoPointer::Get returns 0 / an object), the player's object (scene +0x7f8) or not;
# the stack objects passed to HitDamage compared (--deref 0x60), TransformPoint executed.
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    ma = rng.choice([None, 0.0, 0.05, 1.0, 3.0])
    mb = rng.choice([None, 0.0, 0.05, 1.0, 3.0])
    a, oa = colfx(h, rng, ma)
    b, ob = colfx(h, rng, mb)
    ea, eb = rng.choice([-5.0, 0.0, 0.01, 2.0, 2e5]), rng.choice([-1.0, 0.0, 0.3, 4.0, 3e5])
    pair = h.obj(0x48, {0: a, 4: b, 8: oa, 0xc: ob, 0x1c: rng.uniform(-1, 1), 0x20: rng.uniform(-1, 1),
                        0x24: rng.uniform(-1, 1), 0x28: rng.uniform(-1, 1), 0x2c: rng.uniform(-1, 1),
                        0x30: rng.uniform(-1, 1), 0x40: ea, 0x44: eb})
    props = h.obj(0x50, {0x44: rng.choice([0.5, 10.0])})
    scene = h.obj(0x800, {0x7f8: oa if seed % 3 == 0 else 0})
    this = h.obj(0x80, {0: 0x7ff50000})
    getret = ['--ret-of', GETAP + '=%d' % (0 if seed % 2 else scene)]
    common = ['--cases', '2', '--deref', '96', '--set', '?g_pZonesProps@@3PAVCZonesProps@@A=%d' % props] + \
        XFORM + h.opts() + getret
    # (a with a body, b without: both read b's NULL body (COL_MASS(b) before COL_BODY(b) is tested): an original
    # bug, reproduced; such runs fault alike)
    crash = ma is not None and mb is None and ea + eb >= 0
    add('?OnCollision@SH3CollisionEffects@@UAE_NPAD@Z', common + ecx(this) + args(k(pair)) + (['fault'] if crash else []))
    thit = h.obj(0x40, {0xc: rng.uniform(-5, 5), 0x10: rng.uniform(-5, 5), 0x14: rng.uniform(-5, 5),
                        0x18: 0.0, 0x1c: 1.0, 0x20: 0.0, 0x2c: rng.choice([-1.0, 0.0, 0.004, 3.0, 2e4, 2e5]),
                        0x30: a, 0x34: a})
    add('?OnImpact@SH3CollisionEffects@@UAE_NPAD@Z', common + ecx(this) + args(k(thit)) + kmath(rng))

# ---------------------------------------------------------------- SH3ColManager::TerrainCollide
from mk import code_store_args  # noqa: E402
CFN = 'imp:kernel.dll!?ComputeFaceNormal@@YAXAAUQuat@@AAY02M11_N@Z'
PITQ = 'imp:kernel.dll!?PointInsideTriangleQuad@@YAHAAY02M0000PAY02M@Z'
TC_FOLLOW = ['--follow', '?TerrainLocate@@YAIMMMMPAH0PAI100PAM2@Z', '--follow', '?TerrainCell@@YAXNNPAH0PAI1PAM2@Z',
             '--follow', '?LinePlane@@YAMPAM000@Z', '--follow', '?GetTerrainQuad@@YAXPAUCTerrain@@HHPAY02M@Z']
GETDIST = 'imp:utils.dll!?GetDistance@utl@@YAMAAY02M00000PAUQuat@@@Z'


def scene_for_terrain(h, rng, heights):
    hvt, hbase = h.vtable(4, pops={2: 32})
    hf = h.obj(8, {0: hvt})
    ter = h.obj(12, {8: hf})
    org = h.alloc(0x70, *([0] * 23), rng.uniform(-3e5, 3e5), 0, rng.uniform(-3e5, 3e5))   # +0x5c x, +0x64 z
    view = h.obj(0x2250, {0x2240: org})
    scene = h.obj(0x800, {0x79c: ter, 0xc4: view})
    code = ['--code', 'indirect:0x%08x=%s' % (hbase + 8, code_store_args(list(zip((4, 5, 6, 7), heights)), 32))]
    return scene, code


# TerrainCollide(p, radius, ray): no owner / no terrain; the sphere test (ray 0) above, touching and below the
# cell's heights; the ray march (ray given) down, up and along the axes, within / beyond tmax; the face plane
# (ComputeFaceNormal, modelled) and the triangle test (PointInsideTriangleQuad, stubbed) both ways; positions near
# the map's wrap lines.
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    hts = [rng.uniform(-30, 30) for _ in range(4)]
    scene, code = scene_for_terrain(h, rng, hts)
    this = h.obj(0x50, {0: 0x7ff40000, 0x44: scene if seed % 12 else 0})
    p = h.alloc(12, rng.choice([rng.uniform(-1e5, 1e5), 2.159e6]), rng.uniform(-5, 5),
                rng.choice([rng.uniform(-1e5, 1e5), -1.0799e6]))
    n = [rng.uniform(-1, 1) for _ in range(3)]
    nn = math.sqrt(sum(x * x for x in n)) or 1.0
    plane = [x / nn for x in n] + [rng.uniform(-5, 5)]
    from mk import code_multi
    code += ['--code', '%s=%s' % (CFN, code_write(0, plane)),
             '--ret-of', PITQ + '=%d' % (-1 if seed % 3 else 0),
             # utl::GetDistance (Utils): the closest point (arg 4) and its normal (arg 5), a signed distance
             '--code', '%s=%s' % (GETDIST, code_multi([(4, list(rv(rng, -100, 100))), (5, list(rv(rng, -1, 1)))],
                                                       ret_float=rng.choice([-3.0, 0.5, 4.0, 40.0])))]
    ray = 0
    if seed % 2:
        d = [rng.uniform(-1, 1) for _ in range(3)]
        if seed % 5 == 1:
            d[0] = 0.0
        if seed % 7 == 1:
            d[2] = 0.0
        ray = h.obj(0x28, {0x10: d[0], 0x14: d[1], 0x18: d[2], 0x1c: 0.0, 0x20: rng.choice([0.5, 50.0, 500.0])})
    add('?TerrainCollide@SH3ColManager@@UAEPAUSTerrainHit@@PAMMPAUsRayTracingParams@@@Z',
        ['--cases', '2', '--max-insns', '400000'] + ecx(this) + args(k(p), 'f:0.1:8', k(ray)) + h.opts() + code +
        TC_FOLLOW)

# ---------------------------------------------------------------- small members (generated inputs)
# The message constructors (the bool argument both ways), destructors, creators and the ??_E thunk; the
# CZonesProps constructor (type counts below 1, defaults beyond the count); the class constructor.
for f, a in (('??0CDamageObjMessage@@QAE@_N@Z', 'i:0:1'), ('??0CDamageObjMessage2@@QAE@_N@Z', 'i:0:1'),
             ('??0CShipBrakeMessage@@QAE@_N@Z', 'i:0:1')):
    add(f, ['--cases', '40', 'nofp'] + args(a))
for f in ('??1CDamageObjMessage2@@UAE@XZ', '??1CAmmoDamageMessage@@UAE@XZ',
          '?CreateObject@?$TColCreator@VCObjectDestroyedMessage@@$0EO@@@UAEPAVIBaseObject@MsgNet@@XZ',
          '?CreateObject@?$TColCreator@VCAmmoDamageMessage@@$0FA@@@UAEPAVIBaseObject@MsgNet@@XZ'):
    add(f, ['--cases', '40', 'nofp'])
    if 'CreateObject' in f:
        add(f, ['--cases', '4', 'nofp', '--ret-of', ENGALLOC + '=0'])
add('??_E?$TColMessage@$0EO@@@W3AEPAXI@Z', ['--cases', '40', 'nofp'] + args('i:0:3'))
add('??0CZonesProps@@QAE@HH@Z', ['--cases', '60', 'nofp'] + args('i:-2:6', 'i:-2:8'),
    ['--cases', '10', 'nofp', '--ret-of', ENGALLOC + '=0'] + args('i:1:4', 'i:0:4'))
add('??0CZonesCtrlClass@@QAE@XZ', ['--cases', '20', 'nofp'])

# CSaveDamageMessage::Serialize(s): the object found or not (the ID manager's FindObject, slot 21); its
# DamageEffects started, or started by Action (slot 9) or not; the first message (m_pData 0: state and count
# too) or a continuation; zone counts 0..6; writing with room for all / some zones (the 0xD0 reserve: the
# "more" flag) or an error; reading.
GDIM = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
for seed in range(20):
    rng = random.Random(seed)
    h = Heap()
    nz = rng.randint(0, 6)
    zvt, zbase = h.vtable(16, pops={11: 0})
    states = h.alloc(0x68 * max(nz, 1), bytes(rng.getrandbits(8) for _ in range(0x68 * max(nz, 1))))
    zones = h.obj(0x40, {0: zvt, 0x38: states})
    dvt, dbase = h.vtable(16, pops={9: 4})
    de = h.obj(0xb0, {0: dvt, 0x78: bytes([seed % 3 != 0]), 0x94: zones, 0xac: rng.getrandbits(32)})
    mvt, mbase = h.vtable(32, pops={21: 4})
    mgr = h.obj(8, {0: mvt})
    w, e = seed % 2, 1 if seed % 9 == 8 else 0
    size = rng.choice([8, 40, 300, 0x400])
    s = stream(h, rng, w, e, size, rng.randint(0, 4))
    msg = h.obj(0x40, {0x28: rng.choice([0, 0, 1, 2])})
    ro = ['--ret-of', GDIM + '=%d' % mgr,
          '--ret-of', 'indirect:0x%08x=%d' % (mbase + 4 * 21, 0 if seed % 7 == 3 else de + 0x40),
          '--ret-of', 'indirect:0x%08x=%d' % (zbase + 44, nz)]
    add('?Serialize@CSaveDamageMessage@@UAEXPAUCMsgStream@MsgNet@@@Z',
        ['--cases', '2', 'nofp'] + ecx(msg) + args(k(s)) + h.opts() + ro + MS_FOLLOW)

# ---------------------------------------------------------------- the manager's queries (Explode etc.)
COLLIST = 'st_100202d4'             # g_ColisionableObjects (pairs.py)
ISKIND = lambda cid: '8b442404' + '3d' + _st.pack('<I', cid).hex() + '0f94c0' + 'c20400'  # noqa: E731
EXPLOSSIVE, AMMOINFO = 0x3689B344, 0x368B14FE
IBB_IMP = '?IntersectSphereWithBB@utl@@YA_NAAY02MMAAY112M0@Z'


def geom(h, rng, faces=0, radius=None):
    f = {0x94: radius if radius is not None else rng.uniform(1, 30)}
    for i in range(3):
        f[0x70 + 4 * i] = rng.uniform(-20, -1)
        f[0x7c + 4 * i] = rng.uniform(1, 20)
        f[0x88 + 4 * i] = rng.uniform(-1, 1)
    return h.obj(0xa0, f)


def colobj3(h, rng, body=True, dist2=None):
    """a ColisionableObject for the manager's queries: its object (+0x2c, a geometry), body (+0xc8), the
    distance of the last query (+0x1c8)"""
    obj = sobj(h, rng)
    h.put(obj, 0x28, geom(h, rng))
    b, _ = body_obj(h, rng) if body else (0, 0)
    return h.obj(0x1d0, {0: 0x7ff30000, 0x2c: obj, 0xc8: b, 0x1c8: dist2 if dist2 is not None else
                         rng.choice([1.0, 100.0, 1e6])})


def body_obj(h, rng):
    return body(h, rng)


def col_list(h, cols):
    nxt = 0
    for c in reversed(cols):
        nxt = h.obj(0x10, {0: 0x7ff80000, 4: nxt, 0xc: c})
    return nxt


# Explode(p, radius, ammo, hit): ammo an explosive (armed or not; its ammo info found or not) / an ammo info /
# neither; radius 0 / below / above the info's; a hit with its target object or none; listeners called when the
# hit has a source; the area damage over the ColisionableObjects (near / far, the target skipped, no geometry),
# the sphere-box test both ways (IntersectSphereWithBB stubbed); FindExplosive (stubbed) found or not.
for seed in range(20):
    rng = random.Random(seed)
    h = Heap()
    cols = [colobj3(h, rng) for _ in range(seed % 4)]
    if cols and seed % 5 == 2:
        h.put(cols[0], 0x2c, sobj(h, rng))          # an object without geometry
    target = cols[0] if cols and seed % 3 else 0
    hit = h.obj(0x60, {0x44: (0x7ff20000 if seed % 2 else 0), 0x40: sobj(h, rng) if seed % 4 else 0,
                       0x5c: target})
    lst = h.obj(0x20, {})
    this = h.obj(0x50, {0: 0x7ff40000, 0x40: lst})
    avt, abase = h.vtable(16, pops={2: 4})
    kind = [EXPLOSSIVE, AMMOINFO, 0x12345678][seed % 3]
    tgt = sobj(h, rng)
    ammo = h.obj(0x60, {0: avt, 0x2c: tgt, 0x50: bytes([seed % 7 != 3])})
    ivt, ibase = h.vtable(16, pops={2: 4})
    info = h.obj(0x40, {0: ivt, 0x28: rng.choice([0.0, 5.0, 50.0])})
    ro0 = ['--code', 'indirect:0x%08x=%s' % (ibase + 8, ISKIND(AMMOINFO))]
    evt, ebase = h.vtable(8, pops={1: 4})
    expl = h.obj(8, {0: evt})
    p = h.alloc(12, *rv(rng, -10, 10))
    ro = ['--code', 'indirect:0x%08x=%s' % (abase + 8, ISKIND(kind)),
          '--ret-of', FINDBYID + '=%d' % (info if seed % 4 else 0),
          '--ret-of', IBB_IMP + '=%d' % (seed % 2),
          '--ret-of', '?FindExplosive@@YAPAUsRuntimeInstance@@PAUsObject@@H@Z=%d' % (expl if seed % 3 else 0),
          '--set', '%s=%d' % (COLLIST, col_list(h, cols) if cols else 0)] + ro0
    # (an object without geometry with a hit target: both read obj->geometry->radius before the geometry
    # test, an original bug; such runs fault alike)
    radius = rng.choice(['k:0', 'f:0.5:3', 'f:10:40'])
    crash = cols and seed % 5 == 2 and target and seed % 5 and radius != 'k:0'
    add('?Explode@SH3ColManager@@UAEXPAMMPAUsRuntimeInstance@@PAUSRayHit@@@Z',
        ['--cases', '2', '--deref', '96'] + ecx(this) + args(k(p), radius,
                                                             k(ammo if seed % 6 else info), k(hit if seed % 5 else 0))
        + h.opts() + ro + kmath(rng) + XFORM + (['fault'] if crash else []))


def meshgeom(h, rng, nfaces=3, ids=(1, 1), with_faces=True):
    """an sGeometry with faces: ID (+0xc, +0x10), numFaces (+0x2c), vertices (+0x38), faceIndices (+0x40),
    face planes (+0x44, normal + d), the bounding box (+0x70 / +0x7c), centre (+0x88), radius (+0x94)"""
    nv = nfaces + 2
    verts = h.alloc(12 * nv, *[rng.uniform(-5, 5) for _ in range(3 * nv)])
    idx = h.alloc(12 * nfaces, *[x for f in range(nfaces) for x in (f, f + 1, f + 2)])
    planes = []
    for _ in range(nfaces):
        n = rv(rng, -1, 1)
        l = math.sqrt(sum(x * x for x in n)) or 1.0
        planes += [x / l for x in n] + [rng.uniform(-3, 3)]
    pl = h.alloc(16 * nfaces, *planes)
    f = {0xc: ids[0], 0x10: ids[1], 0x2c: nfaces, 0x38: verts, 0x40: idx if with_faces else 0, 0x44: pl,
         0x94: rng.uniform(2, 10)}
    for i in range(3):
        f[0x70 + 4 * i] = rng.uniform(-6, -1)
        f[0x7c + 4 * i] = rng.uniform(1, 6)
    return h.obj(0xa0, f)


RTP_SLOT = ['--mapname', 'p7_rtp=10019118,__imp_?rtp@sObject@@2UsRayTracingParams@@A']
GEO_RAY = 'imp:kernel.dll!?RayIntersect@sGeometry@@QAEHAAY02M0MPAM_N@Z'
GETDIST3 = 'imp:utils.dll!?GetDistance@utl@@YAMAAY02M000PAY02M@Z'


def rtp(h, rng):
    """sObject::rtp (Kernel's ray, a data import): a hand-made copy, the IAT slot pointed at it (--set p7_rtp)"""
    d = rv(rng, -1, 1)
    r = h.obj(0x28, {0: 0, 4: rng.uniform(-5, 5), 8: rng.uniform(-5, 5), 0xc: rng.uniform(-5, 5),
                     0x10: d[0], 0x14: d[1], 0x18: d[2], 0x1c: 0.0, 0x20: rng.uniform(1, 100),
                     0x24: sobj(h, rng)})   # (the hit object: RayHit, stubbed, would have set it)
    return r, RTP_SLOT + ['--set', 'p7_rtp=%d' % r]


# RayHit(obj, flags, zone, normal): invisible / no geometry / IDs 0; a geometry with faces (sGeometry::RayIntersect,
# stubbed: a face index or -1) or without (the zones' mesh RayIntersect, slot 9: a sphere / box zone or none);
# flags 0..7 (siblings, children: the recursion is a stubbed call; 4: return the first hit).
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    r, rset = rtp(h, rng)
    g = meshgeom(h, rng, with_faces=seed % 2 == 0, ids=(1, 0) if seed % 11 == 5 else (1, 1))
    obj = sobj(h, rng, child=sobj(h, rng) if seed % 3 else 0, sibling=sobj(h, rng) if seed % 4 else 0)
    h.put(obj, 0x28, g if seed % 7 != 6 else 0)
    h.put(obj, 0xac, 0x01000000 if seed % 9 != 8 else 0)
    h2, m, _ = h, None, None
    mvt, mbase = h.vtable(12, pops=MESH_POPS)
    sph = h.alloc(SPH * 2, *([0] * 22))
    bxs = h.alloc(BOX * 2, *([0] * 26))
    mesh_o = h.obj(0x1c, {0: mvt, 4: sph, 8: bxs, 0xc: 2, 0x10: 2})
    zstates = h.alloc(0x68 * 4, *([0] * 104))
    zc = h.obj(0x6c, {0x2c: mesh_o, 0x38: zstates})
    zone = [0, sph + SPH, bxs, sph][seed % 4]
    if zone:
        h.put(zone, 4, 0 if zone in (sph, sph + SPH) else 1)
    zp, nrm = h.alloc(4, 0), h.alloc(12, 0, 0, 0)
    ro = rset + ['--ret-of', GEO_RAY + '=%d' % [0, 2, -1][seed % 3],
                 '--ret-of', FINDBYID + '=%d' % (zc if seed % 5 else 0),
                 '--ret-of', 'indirect:0x%08x=%d' % (mbase + 36, zone)] + kmath(rng)
    add('?RayHit@@YAHPAUsObject@@IPAPAUCZoneState@@PAM@Z',
        ['--cases', '2', 'nofp'] + args(k(obj), k(seed % 8), k(zp), k(nrm)) + h.opts() + ro)

# SphereObjectHit(obj, p, radius, point, normal, depth, flags): no geometry / IDs 0; the box test
# (IntersectSphereWithBB) both ways; the zones' collision spheres (SphereOverlap executed) deeper / not; the faces
# (PointInsideTriangleQuad: inside -1 / an edge; GetDistance below / above the best); the zone boxes (ClampToBox
# executed); siblings / children by flags.
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    g = meshgeom(h, rng, nfaces=rng.randint(1, 4), ids=(1, 0) if seed % 13 == 7 else (1, 1),
                 with_faces=seed % 3 != 0)
    obj = sobj(h, rng, child=sobj(h, rng) if seed % 2 else 0, sibling=sobj(h, rng) if seed % 5 else 0)
    h.put(obj, 0x28, g if seed % 11 != 10 else 0)
    h.put(obj, 0xac, 0x01000000 if seed % 6 != 5 else 0)
    lo = rv(rng, -3, 0)
    mz, _, _ = mesh(h, [(0, 1, rv(rng), 1.0)], [(0, lo, tuple(x + 2.0 for x in lo)), (1, rv(rng, -1, 0), (1.0, 1.0, 1.0))]
                    if seed % 2 else [], rng)
    if seed % 4 == 0:                   # collision spheres (m_pAll, m_n18)
        allz = h.alloc(SPH * 2, *([0] * 22))
        h.put(mz, 0x14, allz)
        h.put(mz, 0x18, 2)
        for i in range(2):
            for j, v in enumerate(rv(rng, -2, 2)):
                h.put(allz, i * SPH + 0x1c + 4 * j, v)
            h.put(allz, i * SPH + 0x28, rng.uniform(0.5, 3))
    zc = h.obj(0x6c, {0x2c: mz})
    p = h.alloc(12, *rv(rng, -4, 4))
    pt, nrm, dep = h.alloc(12, 0, 0, 0), h.alloc(12, 0, 0, 0), h.alloc(4, rng.choice([0.0, 0.5]))
    ro = ['--ret-of', IBB_IMP + '=%d' % (seed % 7 != 3),
          '--ret-of', FINDBYID + '=%d' % (zc if seed % 3 != 2 else 0),
          '--ret-of', PITQ + '=%d' % rng.choice([-1, 0, 1, 2]),
          '--code', '%s=%s' % (GETDIST3, code_multi([(3, list(rv(rng, -3, 3)))], ret_float=rng.uniform(0, 4))),
          '--follow', '?SphereOverlap@@YAMPAM00000@Z', '--follow', '?ClampToBox@@YAXPAM00@Z',
          '--follow', '?ScaleVector@@YAXPAM0M@Z'] + kmath(rng)
    add('?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z',
        ['--cases', '2'] + args(k(obj), k(p), 'f:0.5:4', k(pt), k(nrm), k(dep), k(seed % 4)) + h.opts() + ro)

STATICS = ['--mapname', 'p7_static=100206dc,?g_StaticObjects@@3PAUsAutoList@@A']
MGR_POPS = {15: 12, 16: 16, 14: 16, 17: 0}


def colobj4(h, rng, zones=True):
    """a ColisionableObject for RayCollide / Action: object + geometry, body, m_pHead zone controllers with
    collision spheres (a real-code GetCenter), m_Local, the centres (+0x13c / +0x148)"""
    c = colobj2(h, rng, 1 if zones else 0, 2)
    obj = sobj(h, rng)
    h.put(obj, 0x28, meshgeom(h, rng))
    h.put(c, 0x2c, obj)
    b, bb = body(h, rng)
    h.put(c, 0xc8, b)
    h.put(b, 0x3c, 1)                   # running
    h.pops[bb + 4 * 9] = 4              # Action(dt)
    h.bodies = getattr(h, 'bodies', []) + [b]
    h.bodybases = getattr(h, 'bodybases', []) + [bb]
    for i in range(3):
        h.put(c, 0x13c + 4 * i, rng.uniform(-5, 5))
        h.put(c, 0x148 + 4 * i, rng.uniform(-5, 5))
    return c


# RayCollide(from, to, radius, source): the sphere query (from 0: SphereObjectHit stubbed, a hit or none, near /
# far objects) and the ray (from given) with radius 0 (PointInBox executed, the ray box margin, RayHit stubbed)
# or > 0 (SweptSphere stubbed below / at 1, the zone spheres, RelativeTransform / TransformPoint executed); the
# source's own body skipped; no object hit: TerrainCollide (slot 15, stubbed: a hit or none), then the static
# colliders (Collide2, slot 17).
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    r, rset = rtp(h, rng)
    cols = [colobj4(h, rng, zones=seed % 3 != 0) for _ in range(seed % 3 + 1)]
    # the source: its body (+0x84) one of the objects' (skipped unless +0x9c is set) or another
    src = h.obj(0xa0, {0x84: h.bodies[0] if seed % 4 == 1 else 0x7ff10000, 0x9c: bytes([seed % 8 == 5])})
    mvt, mbase = h.vtable(20, pops=MGR_POPS)
    this = h.obj(0x50, {0: mvt})
    th = h.obj(0x40, {0xc: 1.0, 0x10: 2.0, 0x14: 3.0})
    svt, sbase = h.vtable(20, pops={16: 8, 17: 4})
    so = h.obj(8, {0: svt})
    statics = h.obj(0x10, {0: 0x7ff80000, 4: 0, 0xc: so}) if seed % 2 else 0
    frm = h.alloc(12, *rv(rng, -10, 10)) if seed % 4 else 0
    to = h.alloc(12, *rv(rng, -10, 10))
    radius = rng.choice(['k:0', 'f:0.5:3']) if frm else 'f:0.5:3'
    ro = rset + STATICS + ['--set', 'p7_static=%d' % statics, '--set', '%s=%d' % (COLLIST, col_list(h, cols)),
                           '--ret-of', '?SphereObjectHit@@YAPAUsObject@@PAU1@PAMM111I@Z=%d' % (
                               sobj(h, rng) if seed % 5 == 1 else 0),
                           # RayHit (stubbed by real code): sets rtp.hit when it reports a hit, as the real one
                           '--code', '?RayHit@@YAHPAUsObject@@IPAPAUCZoneState@@PAM@Z=%s' % (
                               ('c705' + _st.pack('<II', r + 0x24, sobj(h, rng)).hex() if seed % 3 else '') +
                               'b8' + _st.pack('<i', [-1, 0, 2][seed % 3]).hex() + 'c3'),
                           '--code', '%s=%s' % (SWEPT, fret([0.3, 1.0, 0.8][seed % 3], 0)),
                           '--ret-of', 'indirect:0x%08x=%d' % (mbase + 60, th if seed % 3 == 1 else 0),
                           '--ret-of', 'indirect:0x%08x=%d' % (sbase + 68, sobj(h, rng) if seed % 4 == 3 else 0),
                           '--follow', '?PointInBox@@YA_NPAM0@Z', '--follow', '?RotateVector@@YAXPAM00@Z',
                           '--follow', '?RelativeTransform@@YAXAAUTransform3D@@PAUsObject@@10@Z'] + \
        XFORM + kmath(rng) + h.code
    add('?RayCollide@SH3ColManager@@UAEPAUSRayHit@@PAM0MPAX@Z',
        ['--cases', '2'] + ecx(this) + args(k(frm), k(to), radius, k(src if seed % 3 else 0)) + h.opts() + ro)

VEC_COPY = '8b442404' '8b10' '8911' '8b5004' '895104' '8b5008' '895108' '8b500c' '89510c' '89c8' 'c20400'
VEC_CTOR = '??0?$vector@PAVIExplosive@@V?$allocator@PAVIExplosive@@@std@@@std@@QAE@ABV01@@Z'
SPHEREHIT = '?SphereHit@@YAPAUsObject@@PAVColisionableObject@@PAUCStaticCollider@@PAM22@Z'
COLPAIR = '?CollidePair@@YA_NPAVColisionableObject@@0PAUSColPair@@@Z'
CREATE = 'imp:kernel.dll!?Create@sRuntimeClass@@SAPAUsRuntimeInstance@@PADPAPAU2@II@Z'


def listeners(h, n):
    """CHitListeners (+0x04 the std::vector: +0x08 first, +0x0c last, +0x10 end) of n fake IExplosives"""
    els = []
    for _ in range(n):
        vt, _ = h.vtable(8, pops={1: 4, 2: 4, 3: 4})
        els.append(h.obj(8, {0: vt}))
    arr = h.alloc(4 * max(n, 1), *(els or [0]))
    return h.obj(0x20, {0: 0x7ff00000, 8: arr if n else 0, 0xc: arr + 4 * n if n else 0, 0x10: arr + 4 * n if n else 0})


# SH3ColManager::Action(dt): dt 0 (the commands object created when the scene has one) or not; per object: no
# body / a stopped body skipped; the terrain test (TerrainCollide, slot 15, stubbed: a hit of some depth or none)
# for the object and its zone spheres (ColXformZ); the static colliders (Collide, slot 16; SphereHit modelled:
# point, normal, depth); the deepest hit: SetPosition, the impulse (ImpulseOnSurface stubbed: arguments
# compared), energies (GetEnergy modelled), FindExplosive's OnImpact, the listeners' OnImpact (the vector copy
# modelled); the pairs: centres near / far, CollidePair modelled (a contact or none), with and without bodies,
# the rebound minimum, ImpulseBetween stubbed, the bodies' Action, the listeners' OnCollision.  The objects'
# centres are valid (m_bCenterValid set: ours calls the out-of-line UpdateCenter, the original has it inline;
# reviewed: P6's UpdateCenter has the original's code).
for seed in range(24):
    rng = random.Random(seed)
    h = Heap()
    n = [1, 2, 3][seed % 3]
    cols = [colobj4(h, rng, zones=(seed + i) % 2 == 0) for i in range(n)]
    for i, c in enumerate(cols):
        h.put(c, 0x1bc, 1)
        h.put(c, 0xbc, rng.choice([0.2, 0.5, 0.5]))
        if seed % 5 == i:
            h.put(c, 0xc8, 0)                            # no body
        elif seed % 7 == i:
            h.put(h.bodies[i], 0x3c, 0)                  # stopped
        if seed % 4 == 3 and i == 0:
            h.put(c, 0xd0, 0)                            # no zones
    ecode = []
    for bb in h.bodybases:                               # GetEnergy (slot 25): a float per body
        ecode += ['--code', 'indirect:0x%08x=%s' % (bb + 4 * 25, fret(rng.uniform(0, 50), 0))]
    mvt, mbase = h.vtable(20, pops=MGR_POPS)
    scene = h.obj(0x800, {0x7f8: sobj(h, rng) if seed % 2 else 0})
    this = h.obj(0x50, {0: mvt, 0x40: listeners(h, seed % 3), 0x44: scene if seed % 6 else 0})
    th = h.obj(0x40, {0x0c: 1.0, 0x10: -2.0, 0x14: 3.0, 0x18: 0.0, 0x1c: 1.0, 0x20: 0.0,
                      0x3c: rng.choice([0.0, 0.3, 1.2])})
    svt, sbase = h.vtable(20, pops={16: 8, 17: 4})
    so = h.obj(8, {0: svt})
    statics = h.obj(0x10, {0: 0x7ff80000, 4: 0, 0xc: so}) if seed % 2 else 0
    evt, ebase = h.vtable(8, pops={1: 4, 2: 4, 3: 4})
    expl = h.obj(8, {0: evt})
    ro = STATICS + ['--set', 'p7_static=%d' % statics, '--set', '%s=%d' % (COLLIST, col_list(h, cols)),
                    '--ret-of', 'indirect:0x%08x=%d' % (mbase + 60, th if seed % 3 != 2 else 0),
                    '--ret-of', 'indirect:0x%08x=%d' % (sbase + 64, 1 if seed % 4 else 0),
                    '--code', '%s=%s' % (SPHEREHIT, code_multi(
                        [(2, list(rv(rng))), (3, list(rv(rng, -1, 1))), (4, [rng.choice([0.0, 0.4, 2.0])])],
                        ret_eax=sobj(h, rng) if seed % 5 != 4 else 0)),
                    '--code', '%s=%s' % (COLPAIR, code_multi([(2, list(rv(rng)) + list(rv(rng)), 0x1c)],
                                                             ret_eax=1 if seed % 3 else 0)),
                    '--code', '%s=%s' % (VEC_CTOR, VEC_COPY),
                    '--ret-of', SWEEP + '=%d' % (expl if seed % 2 else 0)] + kmath(rng) + h.code + ecode
    add('?Action@SH3ColManager@@UAEXM@Z',
        # (also checked with --deref 12: the only remaining differences are the finder object's vptr passed to
        # FullHSweep::Sweep and Collide's uninitialised out-parameter, harness artefacts; P7.md)
        ['--cases', '2', '--max-insns', '600000'] + ecx(this) + args(rng.choice(['k:0', 'f:0.01:0.1'])) +
        h.opts() + ro)

# ---------------------------------------------------------------- SH3ZonesProps (Data\Zones.cfg)
INI = 'imp:filemanager.dll!'
INI_GETSTR = INI + '?GetPrivateProfileStringA@CIniFile@@UAE_NPBD00PADG@Z'
INI_GETF = INI + '?GetPrivateProfileFloat@CIniFile@@UAEMPBD0M@Z'
INI_GETI = INI + '?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z'
INI_GETYN = INI + '?GetPrivateProfileYesNo@CIniFile@@UAE_NPBD0_N@Z'
INI_GETPTR = INI + '?GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z'
ZPROPS = '?g_pZonesProps@@3PAVCZonesProps@@A'


def bump_alloc(h, size=0x2000):
    """x86 of a cdecl EngAlloc(size, file, line) stub: a bump allocator over a zeroed block of the heap"""
    block = h.alloc(size, b'\0' * size)
    cur = h.alloc(4, block)
    return ('a1' + _st.pack('<I', cur).hex() +             # mov eax, [cur]
            '8b4c2404' + '83c10f' + '83e1f0' +            # mov ecx, [esp + 4]; add ecx, 15; and ecx, -16
            '010d' + _st.pack('<I', cur).hex() + 'c3')     # add [cur], ecx; ret


def ini_getstring(counter, limit, text):
    """GetPrivateProfileString (thiscall, 5 args): the first `limit` calls return `text`, the later ones ''
    (a counter in memory: the same answers in the same call order on both sides)"""
    t = (text.encode() + b'\0').ljust(12, b'\0')[:12]
    out = 'ff05' + _st.pack('<I', counter).hex()                       # inc dword [counter]
    out += '8b442410'                                                   # mov eax, [esp + 0x10] (buf)
    out += '813d' + _st.pack('<II', counter, limit).hex()               # cmp dword [counter], limit
    out += '77' + '%02x' % 0x17                                         # ja empty (skip 3 stores + jmp)
    for i in range(3):
        out += 'c740%02x' % (4 * i) + t[4 * i:4 * i + 4].hex()          # mov dword [eax + 4i], ...
    out += 'eb03'                                                       # jmp done
    out += 'c60000'                                                     # empty: mov byte [eax], 0
    return out + 'b001c21400'                                           # done: mov al, 1; ret 0x14


# CZonesPropsData(list, owner): the props already loaded (g_pZonesProps: shared, refcount) or read: 0..3 zone
# types, an effect line with / without a comma, the owner's object library (+0xb4) or none (FindSubObjectByName
# stubbed: found / not), the getters modelled (strings by a counter, floats in st0, ints, yes / no), the cargo
# explosions and the global factors; the CZonesProps ctor executed.
for seed in range(16):
    rng = random.Random(seed)
    h = Heap()
    counter = h.alloc(4, 0)
    lim = [0, 1, 2, 4][seed % 4]
    owner = h.obj(0xc0, {0xb4: sobj(h, rng) if seed % 3 else 0})
    existing = h.obj(0x50, {0x18: 1}) if seed % 8 == 7 else 0
    this = h.alloc(0x24, *([0] * 9))
    ro = ['--set', '%s=%d' % (ZPROPS, existing),
          '--code', '%s=%s' % (INI_GETSTR, ini_getstring(counter, lim, rng.choice(['Keel, 50', 'Keel', 'Radio,7']))),
          '--code', '%s=%s' % (INI_GETF, fret(rng.choice([0.5, 2.0, 30.0, -1.0]), 12)),
          '--ret-of', INI_GETI + '=%d' % rng.choice([0, 1, 3, 100]),
          '--ret-of', INI_GETYN + '=%d' % (seed % 2),
          '--ret-of', INI_GETPTR + '=%d' % h.alloc(8, b'Ammo\0'),
          '--ret-of', 'imp:utils.dll!?FindSubObjectByName@utl@@YAPAUsObject@@PAU2@PAD@Z=%d' % (
              sobj(h, rng) if seed % 2 else 0),
          '--ret-of', 'imp:msvcr71.dll!_strchr=%d' % (h.alloc(8, b', 50\0') if seed % 5 != 2 else 0),
          '--follow', '??0CZonesProps@@QAE@HH@Z',
          # EngAlloc as a bump allocator over a zeroed block (the zone types' fields then start as 0, as the
          # stubbed CZoneType ctors leave them), so the cargo index stays inside s_CargoTypes
          '--code', '%s=%s' % (ENGALLOC, bump_alloc(h))]
    add('??0CZonesPropsData@@QAE@PAPAUsRuntimeInstance@@I@Z',
        ['--cases', '2', '--max-insns', '600000'] + ecx(this) + args('p', k(owner if seed % 4 else 0)) +
        h.opts() + ro)

# SaveConfig(): 1..3 zone types (categories none / valid, crash depths <= 0 / > 0, critical with / without a
# chance, effects with / without an object), the cargo explosions found or not, the globals; the CIniFile
# setters stubbed: their arguments (strings by content, floats as values) compared.
for seed in range(12):
    rng = random.Random(seed)
    h = Heap()
    nt = seed % 3 + 1
    names = h.alloc(0x40 * nt, b''.join(('Zone%d' % i).encode().ljust(0x40, b'\0') for i in range(nt)))
    from mk import pack
    types = b''
    for i in range(nt):
        effs = [(rng.choice([0.0, 0.123, 0.5, 0.995]), 1.0, sobj(h, rng) if rng.random() < 0.7 else 0)
                for _ in range(rng.randint(0, 3))]
        arr = h.alloc(12 * max(len(effs), 1), *[x for e in effs for x in e] or [0, 0, 0])
        vec = h.obj(0x10, {4: arr if effs else 0, 8: arr + 12 * len(effs) if effs else 0,
                           0xc: arr + 12 * len(effs) if effs else 0})
        types += pack(0x7fef0000, rng.uniform(0, 3), rng.uniform(0, 1), rng.choice([1.0 / 60, 0.5, 2.0]),
                      rng.choice([-1.0, 2.0]), rng.uniform(0, 50), rng.choice([-1.0, 0.0, 12.0]),
                      rng.uniform(0, 5), bytes([rng.randint(0, 1), 0, 0, 0]), rng.choice([0.0, 0.25]),
                      bytes([rng.randint(0, 1), 0, 0, 0]), rng.choice([-1, 0, 5, 13]), rng.randint(0, 3),
                      -1, vec, rng.choice([100, 250]), 0.01)
    tarr = h.alloc(len(types), types)
    cargo = b''
    for c in range(4):
        cargo += pack(c, ('Cargo%d' % c).encode().ljust(12, b'\0'), sobj(h, rng) if rng.random() < 0.6 else 0,
                      rng.uniform(0.5, 3))
    carr = h.alloc(len(cargo), cargo)
    props = h.obj(0x50, {0x28: names, 0x2c: nt, 0x30: tarr, 0x38: carr, 0x3c: 4, 0x40: rng.uniform(0.5, 3),
                         0x44: rng.uniform(1, 20)})
    this = h.obj(0x24, {0x1c: props})
    add('?SaveConfig@CZonesPropsData@@QAEXXZ', ['--cases', '2'] + ecx(this) + h.opts())
