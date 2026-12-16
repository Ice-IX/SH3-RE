r"""fn_sim_bounds_sim2.py: realistic bounds (fn_bounds) on the generated inputs of run_fn_sim.py's SH3Sim cases (the rest), so that
every input runs to its return (round 3): {case name: {'bounds': [(PATH, GEN), ...], ...}}, each bound with its
evidence from the original next to it."""
import struct

from fn_bounds import I, F, chain, array, const, node   # noqa: F401


def P(v):
    return struct.pack('<I', v & 0xffffffff)


def _tree(lengths, sub, first):
    """an sObject's children (first child +0x30, next sibling +0x34; sObject's UpdateMatrix walk 0x10002ae0 recurses into
    both, ending at null): `lengths` children, each with `sub` children of its own (none below them)"""
    return chain(0x34, lengths, fields=[(0, const(P(_VT))), (0x30, chain(
        0x34, sub, fields=[(0, const(P(_VT))), (0x30, const(P(0)))], first=first + 1000))], first=first)


_VT = node(3000)        # a fake sObject vtable: slot i at _VT + 0x800 + 16 i (a stub; 'pops' gives what it pops)


def _object(j):
    """a unit's sObject (node j): read with no null test by the callers below; its vtable _VT"""
    def gen(k, rng, put):
        put(_VT, b''.join(P(_VT + 0x800 + 16 * i) for i in range(20)))
        put(node(j + k), P(_VT))
        return P(node(j + k))
    return gen


# sObject's virtual [9] (0x10002b45-0x10002b4b, 0x1000309a-0x1000309c: push 0, thiscall) pops 4
_OBJ_POPS = {_VT + 0x800 + 16 * 9: 4}
_LIST = (0, 1, 2, 5, 3, 8, 1, 4, 2, 6, 3, 1)       # list lengths of the 12 inputs: none, one, then a few
_ENGINES = I(1, 4, edges=(0, 1, 4))                # a unit's engines: none, one, four (the most of a ship / plane)

BOUNDS = {
    # the tubes +0xb0 (the array +0xac, 0x38 each; the loops 0x100133c0-0x10013403 and 0x10013413-...): 0, 1, 6 (a
    # Type IX's 4 bow + 2 stern), 7 just past, then 2 .. 5
    'wpn_SubTorpedoSys::Reload': {'bounds': [(('arg0', 0xb0), I(2, 5, edges=(0, 1, 6, 7)))]},
    # the FaT settings' count +0x13c (the table +0x140 of floats; the nearest-value loop 0x100234f2-0x10023521): 0 (no
    # loop, 0x100234ea), 1, 8, then 2 .. 7
    'amun_FaTorpedo::Set12C': {'bounds': [(('ecx', 0x13c), I(2, 7, edges=(0, 1, 8)))]},
    # the led groups (this +0x160, next +4: 0x1001a84b / 0x1001a929, ending at null), each group's ships (+0x104,
    # next +4: CAIShipGroup::Update's walk 0x10019250-0x100192aa and 0x1001a8b0-0x1001a905, ending at null)
    'cmdr_AIShip::RunGroups': {'bounds': [(('ecx', 0x160), chain(4, (0, 1, 2, 3, 1, 2, 3, 1, 2, 1, 3, 2), fields=[
        (0x104, chain(4, (0, 1, 2, 4, 3, 1, 0, 2), first=1000))]))]},
    # the unit's object +0x2c (ToTarget reads it with no null test, 0x10030f53-0x10030f56; a generated small int is no
    # object) and its children: first child +0x30, sibling +0x34 (UpdateMatrix's walk 0x10002ae0-0x10002b36 recurses
    # into both, ending at null); every object an sObject (its vtable _VT: the virtual [9] pops 4)
    'CSimUnitBase::MoveTo': {'bounds': [(('ecx', 0x2c), _object(2000)),
                                        (('ecx', 0x2c, 0x30), _tree(_LIST, (0, 1, 2, 0, 1), 0))], 'pops': _OBJ_POPS},
    'CSimUnitBase::ToTarget': {'bounds': [(('ecx', 0x2c), _object(2000)),
                                          (('ecx', 0x2c, 0x30), _tree(_LIST, (0, 1, 2, 0, 1), 0))], 'pops': _OBJ_POPS},
    # the plane's object +0x2c (read with no null test, 0x10003604-0x10003607) and its children (first +0x30, next
    # sibling +0x34: the bounds loop 0x10003613-0x100036b5 ends at null)
    'unit_Airplane::Init': {'bounds': [(('ecx', 0x2c), _object(2000)), (('ecx', 0x2c, 0x30), chain(0x34, _LIST))]},
    # the engines +0x324 (the array +0x320, 0x20 each; the loop 0x10007dc0-0x10008046)
    'unit_Ship::UpdateEngines': {'bounds': [(('ecx', 0x324), _ENGINES)]},
    # the engines +0x324 (the array +0x320, 0x20 each; the loop 0x10009f60-0x1000a53c)
    'unit_Submarine::UpdateEngines': {'bounds': [(('ecx', 0x324), _ENGINES)]},
    # Init's values (0x1000d329: the muzzle velocity x 0.1 at +0x1bc; 0x1000d33b-0x1000d41e: the drag +0x1c0, 0 for
    # none or bisected in (0, 1]): a gun's 300 .. 900 m/s, the drag 0 (the vacuum branch 0x1000d9e3), 1 (Init's
    # most), then 0.0005 .. 0.05; the elevation (arg0) 0 .. 45 degrees.  Generated floats (velocity 0.125 .. 8, any
    # drag) made the range search 0x1000dad0-0x1000db2c never reach its 5 m tolerance
    'wpn_Cannon::RangeAt': {'bounds': [(('ecx', 0x1bc), F(30.0, 90.0, edges=(30.0, 90.0))),
                                       (('ecx', 0x1c0), F(0.0005, 0.05, edges=(0.0, 1.0))),
                                       (('arg0',), F(0.0, 0.785, edges=(0.0, 0.785)))]},
    # the AI (this +0x80: read with no null test, 0x1002477b-0x10024781; a generated small int is none) and its
    # contacts (+0xe8; next +4: the loop 0x10024819-0x10024ce1 ends at null)
    'caller:CSimAIFightNet::SerializeState': {'bounds': [(('ecx', 0x80), lambda k, rng, put: P(node(2100 + k))),
                                                         (('ecx', 0x80, 0xe8), chain(4, _LIST))]},
    # the plane's engines (this +0x80, +0x324; the loop 0x10027fa0-0x10027fb0)
    # (follow: 1.4b passes SimSerShipRec's arguments in registers (LTCG: eax the engine, ebx the unit, 0x10027fa0-
    # 0x10027fa2), ours one on the stack: compared as a stubbed call, the argument counts differ; run on both sides)
    'caller:CSimAirplaneNet::SerializeState': {'bounds': [(('ecx', 0x80, 0x324), _ENGINES)],
                                               'follow': [(0x10027ad0, '?SimSerShipRec@@YAXPAUCMsgStream@MsgNet@@PAVunit_Ship@@H@Z')]},
    # the contacts +0xe8 of the commander the search runs on (the case's m_List2 commander 0x31001800, ebp there;
    # next +4: the search 0x1001b3b3-0x1001b3bd ends at null)
    'caller:cmdr_AIShip::ReportContact': {'bounds': [((0x31001800, 0xe8), chain(4, _LIST))]},
}
