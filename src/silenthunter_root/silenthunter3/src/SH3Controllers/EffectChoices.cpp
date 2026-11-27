// EffectChoices.cpp - "EffectChoices" (SH3Controllers.act, __FILE__ .\EffectChoices.cpp; EngAlloc
// lines 23-26 must stay).
#include "EffectChoices.h"
#include "../Utils/UtilsMisc.h"
#include "../Stability/Stability.h"
// EffInstanceProp (FITTED local vtable copy of CInstanceProp): SH3CtlCommon.h
// "EffectChoices": a one-shot switch placed first on an effect object (e.g. a splash or
// explosion template).  On its first Action the object's world position is tested against the
// "Water" condition: with Under set, true when the position is below Height, else when above.
// If true, the object is removed and replaced by a clone of "Alternative" (with its whole
// sub-hierarchy) at the same local position under the same parent; if the alternative is
// empty the object simply disappears.  Otherwise the controller removes itself.  Other code
// can ask for the condition alone through Message(0x134EC827).
// (Comment lines here pad the EngAlloc calls to their original lines 23-26.)

// FUNCTION: SH3CONTROLLERS 0x100060e0
EffectChoicesClass::EffectChoicesClass()
{
    ExportClass("EffectChoices", "Replace the object with another one", (RuntimeCategory)1000,
//
//
//
        new(__FILE__, __LINE__) CGroupProp("Water", "Water Condition", 0,
        new(__FILE__, __LINE__) CCopyProp("Under", "bool", "The condition is true when position is lower than height", (void *)0x48, 1,
        new(__FILE__, __LINE__) CCopyProp("Height", "float", "Height interaction", (void *)0x4C, 4,
        new(__FILE__, __LINE__) EffInstanceProp("Alternative", "object", "3D object referrence", (void *)0x44, (sRuntimeInstance **)&sObject::globallist, 0, 0, 0))), 0));
}
EffectChoicesClass g_EffectChoicesClass;

// FUNCTION: SH3CONTROLLERS 0x10006260
sRuntimeClass *EffectChoices::GetRuntimeClass() { return &g_EffectChoicesClass; }

// FUNCTION: SH3CONTROLLERS 0x10006360
void EffectChoices::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (obj)
    {
        if (FLD(void *, obj, 8))
            Trace("Warning: On object %s EffectChoices controller must be first!", FLD(char *, obj, 0x1C));
        obj->UpdateMatrix(0);
        sObject *choice = Choose(obj, (float *)((char *)obj + 0x90));
        if (choice != obj)
        {
            sController *c;
            for (c = this; c; c = (sController *)c->next)
                c->Stop();
            for (c = FLD(sController *, obj, 0xA0); c; c = (sController *)c->next)
                c->Stop();
            STAB_DO(if (FLD(sObject *, obj, 0x2C)) FLD(sObject *, obj, 0x2C)->RemoveChild(obj, true, true); else obj->_unk_0xae |= 0x18) STAB_ORIG(FLD(sObject *, obj, 0x2C)->RemoveChild(obj, true, true))   // COL-79: parentless: the deferred delete flags
            if (STAB_SEL(choice && FLD(sObject *, obj, 0x2C), choice))   // COL-79: no alternative clone without a parent (its transform is read below)
            {
                sObject *clone = (sObject *)choice->Clone();
                if (clone)
                {
                    clone->RecCloneSubHierarchy(choice);
                    clone->ChangeParent(FLD(sObject *, obj, 0x2C), false);
                    float *lp = (float *)((char *)clone + 0x5C);
                    float *op = (float *)((char *)obj + 0x5C);
                    lp[0] = op[0];
                    lp[1] = op[1];
                    lp[2] = op[2];
                    FLD(bool, clone, 0x68) = true;
                    float *m = (float *)((char *)FLD(sObject *, obj, 0x2C) + 0x6C);
                    float *wp = (float *)((char *)clone + 0x90);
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
