r"""fn_sim_bounds_sim.py: realistic bounds (fn_bounds) on the generated inputs of run_fn_sim.py's SH3Sim cases, so that
every input runs to its return (round 3): {case name: {'bounds': [(PATH, GEN), ...], ...}}, each bound with its
evidence from the original next to it."""
import struct

from fn_bounds import I, F, chain, array, const, node   # noqa: F401


def P(v):
    return struct.pack('<I', v & 0xffffffff)


# list lengths of the 12 inputs (none, one, then a few: each element runs the same body)
L = (0, 1, 2, 5, 3, 8, 1, 4, 2, 6, 3, 1)
# a ship's engines (unit +0x320, 0x20 bytes each, their count +0x324): CSimShipNet::Action keeps one bit per engine in
# the byte +0x1b5 (0x100279ac-0x100279b4: shl dl, cl with the engine's index), so at most 8: none, one, 8, then 2 .. 7
ENGINES = I(2, 7, edges=(0, 1, 8))

BOUNDS = {
    # the auto list (eax: LTCG; next +4, 1.4b's walk 0x1001aa70-0x1001aacb ends at a null next)
    'SimAIShipNearest': {'bounds': [(('eax',), chain(4, L))]},
    # the object's parents (edi: LTCG; +0x2c, 1.4b's walk 0x10002b91-0x10002bf3 ends at a null parent or ebx)
    'SimPosIn': {'bounds': [(('edi', 0x2c), chain(0x2c, L))]},
    # the unit's group (esi: LTCG this; +0xa4 its AI, +0x74 the group): its members (+0x28, count +0x2c: the loop
    # 0x1001e535-0x1001e58e)
    'cmdr_AIUnit::NextWaypoint': {'bounds': [(('esi', 0xa4, 0x74, 0x2c), I(2, 8, edges=(0, 1)))]},
    # the ship's group (eax: LTCG; its unit +0xf8, +0x130, the group +0x74): its members (+0x28, count +0x2c: the loop
    # 0x1001bd82-0x1001bddb)
    'SimAIShipCenter': {'bounds': [(('eax', 0xf8, 0x130, 0x74, 0x2c), I(2, 8, edges=(0, 1)))]},
    # the ship's engines (edi: LTCG, the unit_Ship; +0x324, the loop 0x10007173-0x10007190): ENGINES
    'SShip300::Init': {'bounds': [(('edi', 0x324), ENGINES)]},
    # the point's ships (arg0 +0x104; next +4, the walk 0x10019150-0x100191b9 ends at a null next)
    'CAIShipGroup::Merge': {'bounds': [(('arg0', 0x104), chain(4, L))]},
    # the group's ships (ebx: LTCG this; +0x104, next +4: the walk 0x10019250-0x100192aa)
    'CAIShipGroup::Update': {'bounds': [(('ebx', 0x104), chain(4, L))]},
    # the contacts (this +0xe8; next +4, the walk 0x10017d50-0x10017e43 ends at a null next)
    'cmdr_AIFight::Scan': {'bounds': [(('ecx', 0xe8), chain(4, L))]},
    # the ship's engines (this +0x80, the unit; +0x324, the loop 0x10027990-0x100279c9): ENGINES
    'CSimShipNet::Action': {'bounds': [(('ecx', 0x80, 0x324), ENGINES)]},
    # the targets (ecx: LTCG, the commander; its unit +0xf8, +0x334; next +4, the walk 0x1001c4f0-0x1001c59a)
    'SimAIShipAttack': {'bounds': [(('ecx', 0xf8, 0x334), chain(4, L))]},
    # the ship's engines (this +0x324: the loop 0x10007335-0x100073df, unrolled by 4): ENGINES, with 4 and 5
    'unit_Ship::GetNoise': {'bounds': [(('ecx', 0x324), I(2, 7, edges=(0, 1, 8, 4, 5)))]},
    # dt (arg0): 1.4b steps the unit in 1 / 30 s slices (0x10030bab) until dt is used up: a frame's dt, 0 (no step,
    # 0x10030b75), one slice, 0.25 s, then 0 .. 0.25
    'CSimUnitBase::Update': {'bounds': [(('arg0',), F(0.0, 0.25, edges=(0.0, 1.0 / 30, 0.25)))]},
}
