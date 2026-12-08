// SubFolow.cpp - "SubFolow" (CameraBehavior.act, __FILE__ .\SubFolow.cpp; EngAlloc line 22 must
// stay).
#include "SubFolow.h"

// "SubFolow" (sic): when its camera is activated (0xCE48E005), the object is moved to the
// player's submarine (the game camera's object pointer at +0x7F8) at the world height "Y".
// Note: Y is documented as [0.1m] but is stored into the world position unscaled.
// On its first Action the controller moves itself from the controller list to the object's
// sub-object list (so it no longer runs every frame) and remembers the submarine.
//
// (The comment lines here pad the EngAlloc call to its original line, 22.)
//
//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x1000af20
template <> CSubFolowBase::RuntimeClass::RuntimeClass()
{
    ExportClass("SubFolow", "Follow the submarin accordingly with parameters.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Y", "float?=1.f", "The height above water [0.1m]", (void *)offsetof(CSubFolow, m_fY), 4, 0));
}
ENG_ASSERT_OFFSET(CSubFolow, m_fY, 0x48);
template <> CSubFolowBase::RuntimeClass CSubFolowBase::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> CSubFolowBase::RuntimeClass CSubFolowBase::rtClass{};
#endif

// FUNCTION: CAMERABEHAVIOR 0x1000af90
void CSubFolow::Action(float dt)
{
    if (m_bFlag)
        return;
    if (m_pOwner && !m_pOwner->IsKindOf(GAMECAMERA_CLASSID))
        m_pOwner = 0;
    if (m_pOwner)
        m_Sub.Assign(FLD(sRefTarget *, m_pOwner, 0x7F8), 0, 0, 0);
    m_pObj = (sObject *)target;
    Remove();
    Link((sAutoList **)&m_pObj->subObjects);
    m_bFlag = true;
}

// FUNCTION: CAMERABEHAVIOR 0x1000b080
int CSubFolow::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0xCE48E005 && m_pObj) {
        if (m_Sub.Get()) {
            float *s = ((sObject *)m_Sub.Get())->world.t;
            float *d = m_pObj->world.t;
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
            m_pObj->world.t[1] = m_fY;
            if (m_pObj->parent)
                LocalFromWorld(m_pObj->local, m_pObj->world, m_pObj->parent->world);
            else
                m_pObj->local = m_pObj->world;
            m_pObj->local.flag = true;
            m_pObj->UpdateMatrix(1);
            return 0;
        }
        return 0;
    }
    return 0;
}

// Header (SubFolow.h, TRuntime.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x1000b000
// TRuntime<CSubFolow,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x1000b030
// TRuntime<CSubFolow,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x1000b040
// TRuntime<CSubFolow,...>::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x1000b050
// CSubFolow::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x1000b140
// TRuntime<CSubFolow,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x1000b1a0
// TRuntime<CSubFolow,...>::RuntimeClass::CreateInstance
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
