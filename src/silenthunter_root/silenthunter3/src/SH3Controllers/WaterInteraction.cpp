// WaterInteraction.cpp - "WaterInteraction" (SH3Controllers.act).  The scalar deleting destructor
// is ICF-folded (0x10010ba0).
#include "WaterInteraction.h"
#include "../Stability/Stability.h"

STAB_SWITCH(FixWaterCrossingDepth, 1)
// FUNCTION: SH3CONTROLLERS 0x10012c60
WaterInteractionClass::WaterInteractionClass()
{
    ExportClass("WaterInteraction", "WaterInteraction Action Controller.", (RuntimeCategory)1000,
// "WaterInteraction": reacts when its object crosses the water surface, e.g. a falling shell,
// debris or a bomb.  Each frame the object's world height minus "Depth" is compared with the
// previous frame's; a sign change (in either direction) triggers:
//   StopAllParticles  message 0x3E9 to the particle generators (classes 0x2D4176A5,
//                     0x39EEEBA5) of the object (default on)
//   CreateObject      a clone of this object (with its hierarchy) is created at the crossing
//                     point, e.g. a splash; WorldLink: under the outermost ancestor below the
//                     scene (kind 9) instead of the object's own parent
//   DeleteMe          the object is removed (default off)
// Note: Depth is subtracted only on the path that recomputes the world height from the
// parent; when the world transform is current, the plain world height is used.
        new(__FILE__, __LINE__) CCopyProp("StopAllParticles", "bool", "Stop all particle generators when the object enter in the water (Y becomes negative).", (void *)offsetof(WaterInteraction, m_bStopAllParticles), 1,
        new(__FILE__, __LINE__) EffInstanceProp("CreateObject", "object", "3D object referrence", (void *)offsetof(WaterInteraction, m_pCreateObject), (sRuntimeInstance **)&sObject::globallist, 0, 0,
        new(__FILE__, __LINE__) CCopyProp("WorldLink", "bool", "Link the new created object to world (instead of generator's parent).", (void *)offsetof(WaterInteraction, m_bWorldLink), 1,
        new(__FILE__, __LINE__) CCopyProp("Depth", "float", "Depth interaction", (void *)offsetof(WaterInteraction, m_fDepth), 4,
        new(__FILE__, __LINE__) CCopyProp("DeleteMe", "bool", "Delete owner object at interaction", (void *)offsetof(WaterInteraction, m_bDeleteMe), 1, 0))))));
}
ENG_ASSERT_OFFSET(WaterInteraction, m_pCreateObject, 0x40);
ENG_ASSERT_OFFSET(WaterInteraction, m_bWorldLink, 0x4d);
ENG_ASSERT_OFFSET(WaterInteraction, m_fDepth, 0x48);
ENG_ASSERT_OFFSET(WaterInteraction, m_bDeleteMe, 0x4e);
ENG_ASSERT_OFFSET(WaterInteraction, m_bStopAllParticles, 0x4c);
WaterInteractionClass g_WaterInteractionClass;

// FUNCTION: SH3CONTROLLERS 0x10012e30
sRuntimeClass *WaterInteraction::GetRuntimeClass() { return &g_WaterInteractionClass; }

// FUNCTION: SH3CONTROLLERS 0x10012ef0
void WaterInteraction::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return; STAB_RET(!obj->parent)   // COL-77: a parentless object (obj->parent->world below)
    float y;
    if (obj->local.flag || obj->parent->world.flag)
    {
        float *m = obj->parent->world.m[1];
        y = obj->local.t[2] * m[2] + obj->local.t[1] * m[1] + obj->local.t[0] * m[0] + obj->parent->world.t[1] - m_fDepth;
    }
    else
        // COL-77 (B, FixWaterCrossingDepth): Depth on this path too; the original uses the plain world height
        // here, so with Depth != 0 an object alternating between moved and unmoved frames sees false crossings
        // (spurious clones, an early DeleteMe)
        y = STAB_FIX_SEL(FixWaterCrossingDepth, obj->world.t[1] - m_fDepth, obj->world.t[1]);
    if (y * m_fLastY < 0.0f) {
        if (m_bStopAllParticles)
            for (sRuntimeInstance *c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next)
                if (c->IsKindOf(0x2D4176A5) || c->IsKindOf(0x39EEEBA5))
                    c->Message(0x3E9, 0, 0);
        if (m_pCreateObject) {
            sObject *p = obj;
            sObject *o = (sObject *)m_pCreateObject->Clone();
            while (m_bWorldLink && p->parent && !p->parent->IsKindOf(9))
                p = p->parent;
            if (STAB_SEL(o != 0, true)) { o->ChangeParent(STAB_SEL(p->parent ? p->parent : obj->parent, p->parent), false);   // COL-77: no clone / no kind-9 ancestor: the object's own parent
            o->RecCloneSubHierarchy((sObject *)m_pCreateObject);
            VectorInverseTransform(o->local.t, o->parent->world, obj->world.t);
            o->local.flag = true; }   // COL-77
        }
        if (m_bDeleteMe)
            obj->parent->RemoveChild(obj, true, true);
    }
    m_fLastY = y;
}

// Header (WaterInteraction.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10012df0
// WaterInteraction::GetClassID (folded with WaterInteractionClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10012e00
// WaterInteraction::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10012e40
// WaterInteraction::Clone
// FUNCTION: SH3CONTROLLERS 0x10012ea0
// WaterInteractionClass::CreateInstance
