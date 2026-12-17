// AimCannon.cpp - "AimCannon" (SH3Controllers.act; no __FILE__ of its own: the first TU by link
// order, 0x10001000-0x100012a0; AimCannon.h is attested, the .cpp name is not).
#include <math.h>
#include "AimCannon.h"
#include "../Stability/Stability.h"
#include "../Sim/Cannon.h"            // wpn_Cannon (the gun controller)
#include "../Sim/SimUnit.h"           // CSimUnitBase (its unit)
AimCannonClass g_AimCannonClass;

// FUNCTION: SH3CONTROLLERS 0x10001040
sRuntimeClass *AimCannon::GetRuntimeClass() { return &g_AimCannonClass; }

// Per frame.  First call: looks up the gun controller (class 0x3657B05F) in the object's parents,
// takes it over (it stops running on its own; flag bit 2 at +0xB1 of the parent is set, meaning
// not known) or logs "Cannon not found!".  Then the object's Z axis, expressed in the barrel's
// frame, gives the bearing (atan2(x, z)) and elevation (atan2(y, horizontal length)) passed to
// the gun when its flags at +0x130 allow it (bit 1); the gun is updated, and the parent object
// gets the barrel's pitch and roll back so the sight moves with the gun.
// FUNCTION: SH3CONTROLLERS 0x100010f0
void AimCannon::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_bFound) {
        sRuntimeInstance *gun = 0;
        for (sObject *p = obj->parent; p; p = p->parent) {
            gun = p->FindSubObjectByID(0, CANNON_CLASSID, 0);
            if (gun) {
                m_Cannon.Assign((sRefTarget *)gun, 0, 0, 0);
                ((sController *)gun)->running = false;
                obj->parent->renderFlags |= 4;
                m_bFound = true;
                break;
            }
        }
        if (!gun)
            WriteMessage("Cannon not found!");
    }
    wpn_Cannon *gun = (wpn_Cannon *)m_Cannon.Get();
    if (!gun) {
        running = false;
        return;
    }
    STAB_RET(!obj->parent || !gun->m_Link.m_pTarget || !((CSimUnitBase *)gun->m_Link.m_pTarget)->target) MatrixProduct(obj->world.m, obj->local.m, obj->parent->world.m);
    float v[3];
    obj->world.GetColumn(v, 2);
    sObject *barrel = (sObject *)((CSimUnitBase *)gun->m_Link.m_pTarget)->target;
    VectorInverseRotate(v, barrel->world.m, v);
    if (gun->m_nMode & 2) {
        gun->OrderYaw((float)atan2(v[0], v[2]));
        float d = v[0] * v[0] + v[2] * v[2];
        *(unsigned int *)&d = (*(unsigned int *)&d >> 1) + 0x1FBC4B00;
        gun->OrderPitch((float)atan2(v[1], d));
    }
    gun->Action(dt);
    ((sObject *)gun->target)->UpdateMatrix(1);
    barrel = (sObject *)((CSimUnitBase *)gun->m_Link.m_pTarget)->target;
    barrel->world.ToRadAngles(v, (AxisMode)1);
    obj->parent->world.SetRotation(v[0], 0, v[2], (AxisMode)1);
    MatrixProduct(obj->parent->world.m, obj->parent->local.m, obj->parent->world.m);
    obj->parent->world.flag = true;
}

// Header (AimCannon.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10001000
// AimCannon::GetClassID (folded with AimCannonClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10001010
// AimCannon::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10001050
// AimCannon::Clone
// FUNCTION: SH3CONTROLLERS 0x100010a0
// AimCannonClass::CreateInstance
