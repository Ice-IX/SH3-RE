// FadeObject.cpp - "FadeObject" (SH3Controllers.act, __FILE__ .\FadeObject.cpp; EngAlloc lines
// 21-22 must stay).  The scalar deleting destructor is ICF-folded (0x10011f60).
#include "FadeObject.h"
#include "../Stability/Stability.h"
// FUNCTION: SH3CONTROLLERS 0x10007370
FadeObjectClass::FadeObjectClass()
{
    ExportClass("FadeObject", "Fade out an object in specified time.", (RuntimeCategory)1001,
// "FadeObject" (render controller): from its first Action on, the object is drawn with a
// global transparency factor going linearly from 1 to 0 over "Time" seconds (default 0.5);
// then the object is deleted (removed from its parent) if "DeleteMe" is set (default), else
// only the controller removes itself and the object stays visible.
// BeforeRender draws the object itself (LowRender with blend functions 7/8, the controller
// stopped meanwhile so it is not re-entered) and returns false so the normal draw is skipped.
//
//
//
//
//
// (Comment lines here pad the EngAlloc calls to their original lines 21-22.)
        new(__FILE__, __LINE__) CCopyProp("Time", "float", "Time to fade", (void *)offsetof(FadeObject, m_fTime), 4,
        new(__FILE__, __LINE__) CCopyProp("DeleteMe", "bool", "Delete owner object after fading", (void *)offsetof(FadeObject, m_bDeleteMe), 1, 0)));
}
ENG_ASSERT_OFFSET(FadeObject, m_fTime, 0x40);
ENG_ASSERT_OFFSET(FadeObject, m_bDeleteMe, 0x44);
FadeObjectClass g_FadeObjectClass;

// FUNCTION: SH3CONTROLLERS 0x10007460
sRuntimeClass *FadeObject::GetRuntimeClass() { return &g_FadeObjectClass; }

// FUNCTION: SH3CONTROLLERS 0x10007470
void FadeObject::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (obj) {
        if (!m_bStarted) {
            m_fLeft = m_fTime;
            m_bStarted = true;
        }
        if (m_fLeft > 0)
            m_fLeft -= dt;
        if (STAB_SEL(!(m_fLeft > 0), m_fLeft < 0)) {   // COL-90: Time <= 0 (or a left time of exactly 0) ends the fade at once
            if (m_bDeleteMe) {
                if (obj->parent) {
                    obj->parent->RemoveChild(obj, true, true);
                    return;
                }
                STAB_DO(obj->_unk_0xae |= 0x18) STAB_ORIG(obj->DeleteMe())   // COL-76: parentless: the deferred delete flags (sObject::Action applies them after its loops)
                return;
            }
            Remove();
            DeleteMe();
        }
    }
}

// FUNCTION: SH3CONTROLLERS 0x100074f0
bool FadeObject::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    obj->_unk_0xb1 &= ~1;
    STAB_DO(sCamera::SetGlobalTransparencyFactor(m_fTime > 0 ? m_fLeft / m_fTime : 0.0f)) STAB_ORIG(sCamera::SetGlobalTransparencyFactor(m_fLeft / m_fTime))   // COL-90: no 0/0
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    Stop();
    cam->LowRender(obj, 1);
    Reset();
    sCamera::SetGlobalTransparencyFactor(1.0f);
    obj->_unk_0xb1 |= 1;
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    return false;
}

// Header (FadeObject.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10007420
// FadeObject::GetClassID (folded with FadeObjectClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10007430
// FadeObject::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10007570
// FadeObject::Clone
// FUNCTION: SH3CONTROLLERS 0x100075c0
// FadeObjectClass::CreateInstance
