r"""fn_sim_bounds_col.py: realistic bounds (fn_bounds) on the generated inputs of run_fn_sim.py's SH3Collisions
cases, so that every input runs to its return (round 3): {case name: {'bounds': [(PATH, GEN), ...], ...}}, each
bound with its evidence from the original next to it."""
import random as _random
import struct

from fn_bounds import I, F, chain, array, const, node   # noqa: F401


def P(v):
    return struct.pack('<I', v & 0xffffffff)


# an sObject's parent chain (+0x2c, the walks to the root end at a null parent): its depth in the scene, 0 .. 4
_PARENTS = chain(0x2c, (0, 1, 2, 4, 3, 1, 0, 2, 1, 3, 2, 1))


def _OBJECT(first):
    """a controller's object +0x2c (read with no null test: Break 0x10001e79, Start 0x1000273a; a generated small int
    there is no object): a node's"""
    return (('ecx', 0x2c), lambda k, rng, put: P(node(first + k)))


def _zones(first, lengths, counts):
    """a ColisionableObject's zone list (+0x44: next +4, ends at a null next) of nodes whose zone (+0xc) has a
    sphere set (+0x2c) of counts(...) spheres (+0x18; their array +0x14: generated, 0x2c bytes each)"""
    def gen(k, rng, put):
        n = lengths[k % len(lengths)]
        nodes = [node(first + 64 * k + 3 * j) for j in range(n)]
        for j, a in enumerate(nodes):
            put(a + 4, P(nodes[j + 1] if j + 1 < n else 0))
            put(a + 0xc, P(a + 0x400))
            put(a + 0x400 + 0x2c, P(a + 0x800))
            put(a + 0x800 + 0x18, P(counts(rng)))
        return P(nodes[0] if nodes else 0)
    return gen


_STATIC_VT = node(4900)


def _fake_vtable(vt, n=40):
    """a vtable at vt whose slot i is the fake code address vt + 0x800 + 16 i (an indirect call there is a stub)"""
    def gen(k, rng, put):
        put(vt, b''.join(P(vt + 0x800 + 16 * i) for i in range(n)))
        return P(vt)
    return gen


def _restrict(k):
    """RestrictMovement: (radius +0x44 (0: the geometry's, input 0 and 1), the last position +0x88, the object's
    position now): a frame's movement, at most the radius on each axis"""
    r = _random.Random(6000 + k)
    rad = 0.0 if k < 2 else r.uniform(1.0, 8.0)
    last = [r.uniform(-100.0, 100.0) for _ in range(3)]
    step = rad or 1.0
    now = [v + r.uniform(-step, step) for v in last]
    return rad, last, now


_EFFECT_VT = node(5200)


def _effect(k, rng, put):
    """the damage effect's (arg0) virtual [0] (0x100064bd, no arguments) returns its data, whose +0x38 is the effect
    list (begin +4, end +8, 12-byte entries): none (a null begin, input 0; an empty list, input 1), then 1 .. 12"""
    _fake_vtable(_EFFECT_VT)(k, rng, put)
    data, vec, arr = node(5300 + k), node(5400 + k), node(5500 + 2 * k)
    n = (0, 0, 1)[k] if k < 3 else _random.Random(6100 + k).randint(2, 12)
    put(('ret', 'indirect:0x%08x' % (_EFFECT_VT + 0x800)), data)
    put(data + 0x38, P(vec))
    put(vec + 4, P(0 if k == 0 else arr) + P(arr + 12 * n))
    return P(_EFFECT_VT)


_CTL_VT = node(5600)
_FIND_CTL = 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
_FIND_BY_ID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'


def _found(k, rng, put):
    """utl::FindCtl / sRuntimeInstance::FindByID find a controller (a node with a fake vtable; the odd inputs: none
    found, a null)"""
    _fake_vtable(_CTL_VT)(k, rng, put)
    ctl = 0 if k % 2 else node(5700 + k)
    if ctl:
        put(ctl, P(_CTL_VT))
    put(('ret', _FIND_CTL), ctl)
    put(('ret', _FIND_BY_ID), ctl)
    # MsgNet's ID manager and messenger (singletons, called through their vtables: Break 0x10001f65 / 0x10001fd9,
    # 0x10002056): a node with the fake vtable
    single = node(5750 + k)
    put(single, P(_CTL_VT))
    put(('ret', 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'), single)
    put(('ret', 'imp:messagenet.dll!?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ'), single)
    return None


def _parts(k, rng, put):
    """the two broken parts (+0x19c, +0x1a0: 1.4b reads both and their geometry +0x28 with no null test in the
    children loop, 0x10001ed0-0x10001eea): two nodes, each with a geometry node"""
    parts = [node(5800 + 2 * k + j) for j in range(2)]
    for a in parts:
        put(a + 0x28, P(a + 0x400))
    return P(parts[0]) + P(parts[1])


def _start_self(k, rng, put):
    """Start: the controllers found (as Break's) and the object's own vtable, whose [5] (0x100027ca, when a part
    has no controller) makes one: a node with the fake vtable"""
    _found(k, rng, put)
    made = node(5900 + k)
    put(made, P(_CTL_VT))
    put(('ret', 'indirect:0x%08x' % (_CTL_VT + 0x800 + 16 * 5)), made)
    return P(_CTL_VT)


BOUNDS = {
    # The effect list's entry count ((end - begin) / 12, 0x100064d1-0x100064e5) bounds the search 0x10006500-0x10006526
    # for the entry to start; a generated vtable's [0] returned generated data, whose list could be ~2^28 entries long
    'DamageEffects::StartEffect': {'bounds': [(('arg0', 0), _effect)]},
    # The radius (+0x44, or the geometry's +0x94 when 0: 0x10008e2e-0x10008e52) halved is the step of 1.4b's sweep from
    # the last position (+0x88) to the object's (+0x2c, +0x90; the loop 0x10008ed0-0x10008f2d runs distance / step
    # times, each step 0x10008c40 pushes out of 4 zones): a radius 1 .. 8 and a frame's movement of at most it per axis
    # (generated positions 16 apart and radii of 0.125 made hundreds of steps)
    'RestrictMovement::Action': {'bounds': [
        (('ecx', 0), lambda k, rng, put: {0x44: struct.pack('<f', _restrict(k)[0]),
                                          0x88: struct.pack('<3f', *_restrict(k)[1])}),
        _OBJECT(5100),      # (the object +0x2c: read with no null test, 0x10008d9c / 0x10008e56)
        (('ecx', 0x2c, 0x90), lambda k, rng, put: struct.pack('<3f', *_restrict(k)[2])),
        (('ecx', 0x2c, 0x28), lambda k, rng, put: P(node(5000 + k))),      # (its geometry: read with no null test)
        (('ecx', 0x2c, 0x28, 0x94), F(1.0, 8.0, edges=(1.0, 8.0)))]},
    # the drawn grid (+0x4c)'s lines in x (+0x20: the loop 0x10013fb0-0x1001400b) and z (+0x24: the loop 0x10014020-
    # 0x1001407b): none, one, then 2 .. 32 of each
    'CStaticObject::BeforeRender': {'bounds': [(('ecx', 0x4c, 0), lambda k, rng, put: {
        0x20: I(2, 32, edges=(0, 1, 0, 1))(k, rng, put), 0x24: I(2, 32, edges=(0, 0, 1, 1))(k, rng, put)})]},
    # the mesh's spheres (array +4 of 0x2c bytes, count +0xc: the loop 0x1000efc4-0x1000f088) and boxes (array +8,
    # count +0x10: the loop 0x1000f0b0-0x1000f252, 0x34 bytes, 3 axes each): none, one, then 2 .. 8 of each
    'CZonesMesh::RayIntersect': {'bounds': [(('ecx', 0xc), I(2, 8, edges=(0, 1, 0, 1))),
                                            (('ecx', 0x10), I(2, 8, edges=(0, 0, 1, 1)))]},
    # the object's zones (arg0 +0x44, the walk 0x1000a2a0-0x1000a3cb ends at a null next) and their spheres (the loop
    # 0x1000a2c0-0x1000a3b6 runs to +0x18), as CollidePair's.  The static object (arg1)'s virtual [16] tests a sphere:
    # 2 arguments (pushed at 0x1000a2da / 0x1000a34a, no clean-up after the call 0x1000a34b: it pops 8); a generated
    # vtable's stub popped what emucheck guessed and the stack moved under 1.4b's loop: a fake vtable with that pop
    'SphereHit': {'bounds': [
        (('arg0', 0x44), _zones(3500, (0, 1, 2, 1, 3, 2, 1, 2, 3, 1, 2, 1), lambda rng: rng.randint(0, 4))),
        (('arg1', 0), _fake_vtable(_STATIC_VT))],
        'pops': {_STATIC_VT + 0x800 + 16 * 16: 8}},
    # each object's zones (arg0 / arg1 +0x44: next +4, the walks 0x1000b686-0x1000bead and 0x1000b7c1-0x1000be9a end at
    # a null next; 1.4b tests the first, 0x1000b674 / 0x1000b7b6), each zone's spheres (+0xc, +0x2c, count +0x18: the
    # loops 0x1000b940-0x1000bb51 and 0x1000ba20-0x1000bb2a): no zones, one, then 2 .. 3 of 0 .. 3 spheres
    'CollidePair': {'bounds': [
        (('arg0', 0x44), _zones(3500, (0, 1, 2, 1, 3, 2, 1, 2, 3, 1, 2, 1), lambda rng: rng.randint(0, 3))),
        (('arg1', 0x44), _zones(4400, (1, 0, 1, 2, 2, 3, 1, 2, 1, 3, 1, 2), lambda rng: rng.randint(0, 3)))]},
    # the object (+0x2c)'s children (+0x30, siblings +0x34: the walk 0x10001eb0-0x10001f4f ends at a null sibling;
    # the broken parts among them change parent): none, one, then a few
    # (the controllers found, 0x10001f96 / 0x100020ea / 0x1000214f, are called through their vtables; a generated
    # one's slot was a generated address: a fault on both sides)
    'ColisionableObject::Break': {'bounds': [
        _OBJECT(3400), (('ecx', 0), _found), (('ecx', 0x19c), _parts),
        (('ecx', 0x2c, 0x30), chain(0x34, (0, 1, 2, 3, 1, 2, 4, 1, 2, 3, 1, 2)))]},
    # the object's children (arg0 +0x30, siblings +0x34: the walk 0x100143f0-0x100144ac ends at a null sibling; each
    # with a geometry +0x28 gets 8 cells, 0x10014400-0x1001449e): none, one, then a few
    'CCellGrid::CCellGrid': {'bounds': [(('arg0', 0x30), chain(0x34, (0, 1, 2, 3, 1, 2, 4, 1, 2, 3, 1, 2)))]},
    # the object (+0x2c)'s parents: 1.4b walks to the root, 0x100029a2-0x100029b7; the zone controllers found
    # (0x100027ba / 0x100028d9, called through their vtables) and the parts (+0x19c, +0x1a0: each part's geometry
    # +0x28 read with no null test, 0x1000280f) as Break's
    'ColisionableObject::Start': {'bounds': [
        _OBJECT(3400), (('ecx', 0), _start_self), (('ecx', 0x19c), _parts), (('ecx', 0x2c, 0x2c), _PARENTS)]},
}
