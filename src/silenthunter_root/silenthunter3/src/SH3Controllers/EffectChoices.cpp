// EffectChoices.cpp - "EffectChoices" (SH3Controllers.act).
#include "EffectChoices.h"
#include "../Utils/UtilsMisc.h"
#include "../Stability/Stability.h"
// EffInstanceProp (local vtable copy of CInstanceProp): SH3CtlCommon.h
// "EffectChoices": a one-shot switch placed first on an effect object (e.g. a splash or
// explosion template).  On its first Action the object's world position is tested against the
// "Water" condition: with Under set, true when the position is below Height, else when above.
// If true, the object is removed and replaced by a clone of "Alternative" (with its whole
// sub-hierarchy) at the same local position under the same parent; if the alternative is
// empty the object simply disappears.  Otherwise the controller removes itself.  Other code
// can ask for the condition alone through Message(0x134EC827).

// FUNCTION: SH3CONTROLLERS 0x100060e0
EffectChoicesClass::EffectChoicesClass()
{
    ExportClass("EffectChoices", "Replace the object with another one", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CGroupProp("Water", "Water Condition", 0,
        new(__FILE__, __LINE__) CCopyProp("Under", "bool", "The condition is true when position is lower than height", (void *)offsetof(EffectChoices, m_bUnder), 1,
        new(__FILE__, __LINE__) CCopyProp("Height", "float", "Height interaction", (void *)offsetof(EffectChoices, m_fHeight), 4,
        new(__FILE__, __LINE__) EffInstanceProp("Alternative", "object", "3D object referrence", (void *)offsetof(EffectChoices, m_pAlt), (sRuntimeInstance **)&sObject::globallist, 0, 0, 0))), 0));
}
ENG_ASSERT_OFFSET(EffectChoices, m_pAlt, 0x44);
ENG_ASSERT_OFFSET(EffectChoices, m_bUnder, 0x48);
ENG_ASSERT_OFFSET(EffectChoices, m_fHeight, 0x4c);
EffectChoicesClass g_EffectChoicesClass;

// FUNCTION: SH3CONTROLLERS 0x10006260
sRuntimeClass *EffectChoices::GetRuntimeClass() { return &g_EffectChoicesClass; }

// FUNCTION: SH3CONTROLLERS 0x10006360
void EffectChoices::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (obj)
    {
        if (obj->pprev)
            Trace("Warning: On object %s EffectChoices controller must be first!", obj->name);
        obj->UpdateMatrix(0);
        sObject *choice = Choose(obj, obj->world.t);
        if (choice != obj)
        {
            sController *c;
            for (c = this; c; c = (sController *)c->next)
                c->Stop();
            for (c = (sController *)obj->renderControllers; c; c = (sController *)c->next)
                c->Stop();
            STAB_DO(if (obj->parent) obj->parent->RemoveChild(obj, true, true); else obj->_unk_0xae |= 0x18) STAB_ORIG(obj->parent->RemoveChild(obj, true, true))   // COL-79: parentless: the deferred delete flags
            if (STAB_SEL(choice && obj->parent, choice))   // COL-79: no alternative clone without a parent (its transform is read below)
            {
                sObject *clone = (sObject *)choice->Clone();
                if (clone)
                {
                    clone->RecCloneSubHierarchy(choice);
                    clone->ChangeParent(obj->parent, false);
                    float *lp = clone->local.t;
                    float *op = obj->local.t;
                    lp[0] = op[0];
                    lp[1] = op[1];
                    lp[2] = op[2];
                    clone->local.flag = true;
                    float *m = &obj->parent->world.m[0][0];
                    float *wp = clone->world.t;
                    float x = m[1] * lp[1] + m[2] * lp[2]; x = x + m[0] * lp[0] + m[9];
                    float y = m[4] * lp[1] + m[3] * lp[0]; y = y + m[5] * lp[2] + m[10];
                    float z = m[7] * lp[1] + m[6] * lp[0]; z = z + m[8] * lp[2] + m[11];
                    wp[2] = z; wp[0] = x; wp[1] = y;
                }
            }
            return;
        }
    }
    Remove();
    DeleteMe();
}

// Header (EffectChoices.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10006220
// EffectChoices::GetClassID (folded with EffectChoicesClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10006230
// EffectChoices::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10006270
// EffectChoices::Message
// FUNCTION: SH3CONTROLLERS 0x100062a0
// EffectChoices::Choose
// FUNCTION: SH3CONTROLLERS 0x100062e0
// EffectChoices::Clone
// FUNCTION: SH3CONTROLLERS 0x10006340
// EffInstanceProp::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100064b0
// EffectChoicesClass::CreateInstance
