// TextureChanger.cpp - TextureChanger (EffectManagers.act, fifth object, 0x10004b60-0x10004e71;
// name not attested).  A render controller that moves to the object's render controller list and
// offsets the texture coordinates of one texture channel by (OffsetX, OffsetY) while the object
// is rendered.
#include "StdAfx.h"
#include "EffectManagers.h"
#include "../Kernel/EngOperators.h"

// runs once: moves the controller to the object's render controller list (+0xA0), where the
// renderer calls BeforeRender/AfterRender
// FUNCTION: EFFECTMANAGERS 0x10004b60
void CTextureChanger::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sMaterial *mat = obj->geometry ? obj->geometry->materials[0] : 0;
    if (m_bFlag)
        return;
    if (!mat)
        Trace("WARNING: A texture changer is assigned on object %s with no materials\n", obj->name);
    obj = (sObject *)target;
    Remove();
    Link((sAutoList **)&obj->_unk_0xa0);
    m_bFlag = true;
}

// texture-coordinate generation on the channel with a translation of (OffsetX, OffsetY) while the
// object is drawn; AfterRender switches it off again
// FUNCTION: EFFECTMANAGERS 0x10004bc0
bool CTextureChanger::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (!render)
        return false;
    static Transform3D s_Offset(true);
    s_Offset.t[0] = m_fOffsetX;
    s_Offset.t[1] = m_fOffsetY;
    sCamera::EnableTexGen((unsigned char)m_nChannel, 0, 0, (TexGenMode)4, 0, &s_Offset, 0);
    return true;
}

// FUNCTION: EFFECTMANAGERS 0x10004c30
void CTextureChanger::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (render)
        sCamera::EnableTexGen((unsigned char)m_nChannel, 0, 0, (TexGenMode)4, 0, 0, 0);
}

// FUNCTION: EFFECTMANAGERS 0x10004ca0
template <> inline TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
{
    ExportClass("TextureChanger", "Changes texture properties on object' materials", (RuntimeCategory)1000,
        new CCopyProp("Channel", "int", "The texture channel to appply on", (void *)offsetof(CTextureChanger, m_nChannel), 4,
        new CCopyProp("OffsetX", "float", "The offset to apply on X", (void *)offsetof(CTextureChanger, m_fOffsetX), 4,
        new CCopyProp("OffsetY", "float", "The offset to apply on Y", (void *)offsetof(CTextureChanger, m_fOffsetY), 4, 0))));
}
ENG_ASSERT_OFFSET(CTextureChanger, m_nChannel, 0x48);
ENG_ASSERT_OFFSET(CTextureChanger, m_fOffsetX, 0x4c);
ENG_ASSERT_OFFSET(CTextureChanger, m_fOffsetY, 0x50);
template class TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>;
template <> TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<CTextureChanger, TEXTURECHANGER_CLASSID, sRenderController, CRuntimeProps>::rtClass{};
#endif

// Template members of this object (bound by sh3match):
// FUNCTION: EFFECTMANAGERS 0x10004c60
// TRuntime<CTextureChanger,...>::IsKindOf
// FUNCTION: EFFECTMANAGERS 0x10004c90
// TRuntime<CTextureChanger,...>::GetRuntimeClass
// FUNCTION: EFFECTMANAGERS 0x10004d90
// TRuntime<CTextureChanger,...>::GetClassID
// FUNCTION: EFFECTMANAGERS 0x10004da0
// ??_G TRuntime<CTextureChanger,...> / CTextureChanger
// FUNCTION: EFFECTMANAGERS 0x10004dc0
// TRuntime<CTextureChanger,...>::Clone
// FUNCTION: EFFECTMANAGERS 0x10004e20
// TRuntime<CTextureChanger,...>::RuntimeClass::CreateInstance
