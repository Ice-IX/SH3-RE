// SelTarget.h -- the selection target of a unit's 3d object (sh3.exe, Mission subsystem; defined in
// MisSelection.cpp).  Made on demand by the targeting (MisTargeting.cpp) and kept in the unit's
// CUnitInstance (game/UnitInstance.h); deleting it clears the selection's references to it.
#ifndef MISSION_SELTARGET_H
#define MISSION_SELTARGET_H
#include "../Kernel/Kernel.h"

// Controller of a 3d object linking it to its selection target (defined in MisSelection.cpp).
struct SelTarget : public sRefTarget {
    sObject* m_pObject;             // +28 the unit's 3d object
    SelTarget();               // 0x4b8600
    virtual ~SelTarget();
};

#endif // MISSION_SELTARGET_H
