r"""fn_sim_bounds_data.py: realistic bounds (fn_bounds) on the generated inputs of run_fn_sim.py's SimData /
MissionEngine / Multiplayer cases, so that every input runs to its return (round 3): {case name: {'bounds':
[(PATH, GEN), ...], ...}}, each bound with its evidence from the original next to it."""
import random as _random
import struct

from fn_bounds import I, F, chain, array, const, node   # noqa: F401
import known_findings


def P(v):
    return struct.pack('<I', v & 0xffffffff)


# a CUnitGroup's units: the array +0x28 of their count +0x2c (CUnitGroup's loops over them all, e.g. 0x10018714-
# 0x1001876c, 0x10018790-0x100187bf, 0x100193c0-0x100193d3): none, one, then a few to a convoy's 16
_UNITS = I(2, 16, edges=(0, 1))
# (ComputeCenterPoint sums 4 units a step, 0x10018902-0x1001894d, then the rest: 3, 4, 5 at its edges)
_UNITS4 = I(2, 16, edges=(0, 1, 3, 4, 5))

def _rnd_group(k, rng, put):
    """CreateGroupFromRndGroupInst: the group CreateRndGroupInst (a stub here) makes, a CUnitGroup of 1 .. 16 units
    (the loop 0x1000a980-0x1000a9a7 runs to its +0x2c), no group in input 0 (0x1000a90c)"""
    g = node(3000 + k) if k else 0
    put(('ret', '?CreateRndGroupInst@CMission@@QAEPAVCUnitGroup@@PAVCRandomUnitGroup@@H_N@Z'), g)
    if g:
        put(g + 0x2c, I(2, 16, edges=(1, 1, 0, 16))(k, rng, put))      # (k 1, 2, 3: 1, none, 16)
    return None


def _ptrs(first, n, count_off, counts):
    """a pointer to n pointers to nodes whose count count_off is counts(k, rng, put) (their arrays: generated)"""
    def gen(k, rng, put):
        a = node(first + 64 * k)
        objs = [node(first + 64 * k + 1 + j) for j in range(n(k, rng))]
        for o in objs:
            put(o + count_off, counts(k, rng, put))
        put(a, b''.join(P(o) for o in objs) or bytes(4))
        return {0: P(a), 4: P(len(objs))}
    return gen


def _short_name(first, null=True):
    """a pointer to a short 0-terminated name (input 0: none (null) or empty, 1: empty)"""
    def gen(k, rng, put):
        if k == 0 and null:
            return P(0)
        a = node(first + k)
        put(a, b'\0' if k <= 1 else ('Name%d' % rng.randrange(1000)).encode() + b'\0')
        return P(a)
    return gen


def _n(edges, lo, hi):
    return lambda k, rng: edges[k] if k < len(edges) else rng.randint(lo, hi)


def _samples(k):
    return (1, 4, 5)[k] if k < 3 else _random.Random(5000 + k).randint(2, 128)


BOUNDS = {
    # the samples (arg4: 1.4b scans them for the largest, 4 a step, 0x10008dc4-0x10008e84, then divides by their
    # number, 0x10008e9a idiv: 0 is no graph it is called with): 1, 4, 5 (the 4-step edge), then 2 .. 128
    # (_samples); the label (arg6: copied to a 0x400-byte stack buffer with no null test, 0x10008ec0-0x10008ee8):
    # empty or a short name
    # The current sample (arg3: the ring's newest, 1.4b draws arg3 + 1 .. arg4 - 1 then 0 .. arg3, 0x10008fc3-
    # 0x1000901f and after): within the samples.
    'NetworkMonitor::DrawGraph': {'bounds': [(('arg4',), lambda k, rng, put: P(_samples(k))),
                                             (('arg3',), lambda k, rng, put: P(_random.Random(5100 + k).randrange(
                                                 _samples(k)))),
                                             (('arg6',), _short_name(3300, null=False))]},
    # the random entry (arg1, a CRandomUnit): its number of units +0x2c (each drawn against +0x30, the loop 0x1000a1d4-
    # 0x1000a209; the units made, the loop 0x1000a3c0-0x1000a5d6): none, one, then 2 .. 8
    # The minimum (arg4: its callers in CreateRndGroupInst pass 1 for the first entry and 0 for the rest, 0x1000a71c /
    # 0x1000a7d9; 1.4b makes at least that many, 0x1000a20f-0x1000a21b).  The entry's loadout name +0x28 (StrDup'd for
    # every unit, 0x1000a4fd-0x1000a53d): none or a short name (a generated one has no terminating 0 for pages)
    'CMission::AddUnitsToGroupFromRandomEntry': {'bounds': [(('arg1', 0x2c), I(2, 8, edges=(0, 1))),
                                                            (('arg4',), I(0, 1, edges=(0, 1))),
                                                            (('arg1', 0x28), _short_name(3200))],
        # known_finding: the inlined StrDup passes __LINE__ 0x70 (112) to EngAlloc in 1.4b (push 0x70 at 0x1000a519,
        # file 0x1001a298), 69 in ours (SimExternalData.h); exactly that argument of EngAlloc, anything else fails
        'known_finding': {'id': 'StrDup __LINE__ 112 / 69 (open: move StrDup\'s EngAlloc to line 112?)',
                          'fix': known_findings.call_arg('EngAlloc', 2, 0x70, 69)}},
    # the mission's units (+0x27b0 / +0x27b4: 0x10008430-0x100084a9), groups (+0x27a0 / +0x27a4, each with its units
    # +0x28 / +0x2c: 0x100084c0-0x10008568) and random groups (+0x27c0 / +0x27c4, each with its entries +0x58 / +0x5c:
    # 0x10008582-0x1000861a): none, one, then a few of each (each step runs Random32 and
    # SubstractMinutesFromDateAndTime)
    'CMission::UpdateUnitsConfiguration': {'bounds': [
        (('ecx', 0x27b4), I(2, 6, edges=(0, 1))),
        (('ecx', 0x27a0), _ptrs(3100, _n((0, 1), 1, 3), 0x2c, I(0, 4, edges=(0, 1)))),
        (('ecx', 0x27c0), _ptrs(3900, _n((0, 1), 1, 3), 0x5c, I(0, 4, edges=(0, 1))))]},
    'CMission::CreateGroupFromRndGroupInst': {'bounds': [(('ecx',), _rnd_group)]},
    # the random group's instances: the array +0x68 of their count +0x6c (the loop 0x10001ac0-0x10001ade evolves each)
    'CMissionEngine::EvolveRandomGroup': {'bounds': [(('arg0', 0x6c), I(2, 8, edges=(0, 1)))]},
    'CUnitGroup::PivotAroundLeader': {'bounds': [(('ecx', 0x2c), _UNITS)]},
    'CUnitGroup::OffsetGroupUnitsPos': {'bounds': [(('ecx', 0x2c), _UNITS)]},
    'CUnitGroup::AutoArrangeGroupUnits': {'bounds': [(('ecx', 0x2c), _UNITS)]},
    'CUnitGroup::ComputeCenterPoint': {'bounds': [(('ecx', 0x2c), _UNITS4)]},
}
