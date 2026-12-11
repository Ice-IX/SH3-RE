// UnitInstance.h -- CUnitInstance, a unit placed in the world: the sub-object (ids 0xa667529f /
// 0x7c5c6cff) under the unit's 3d object that ties it to its mission unit (part of sh3.exe, the
// scene TU; read by the Mission's contacts and targeting and by SH3Sim's units).
#ifndef GAME_UNITINSTANCE_H
#define GAME_UNITINSTANCE_H
#include "../Kernel/Kernel.h"
#include "../Mission/SelTarget.h"

class CUnit;
class CGameSim;

// vtable 0x52d634, 0x34 bytes.
class CUnitInstance : public sRefTarget
{
public:
    CUnit      *m_unit;                         // +0x28  the mission unit (CMisUnitsConfig::OnUnitRemoved when it goes)
    SelTarget  *m_selTarget;                    // +0x2c  the selection target (made by the targeting; deleted with this)
    CGameSim   *m_scene;                        // +0x30

    CUnitInstance(sRuntimeInstance **list, CUnit *unit, CGameSim *scene);  // 0x4d6930
    virtual ~CUnitInstance();                   // inline, scene.cpp below CGameSim
    virtual unsigned int GetClassID() { return 0x7c5c6cff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x7c5c6cff || sRefTarget::IsKindOf(id); }
};

#endif // GAME_UNITINSTANCE_H
