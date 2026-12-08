// CameraEffects.cpp - "CameraEffects" (water drops / blur when the camera crosses the sea
// surface) and "CCameraGlareEffect" (CameraBehavior.act, __FILE__ .\CameraEffects.cpp; EngAlloc
// lines 18-20 must stay).  The classes are declared in CameraEffects.h (name not attested).
#include "CameraEffects.h"
// How the water effect works (CCameraEffects::Action): each frame the height d of the camera
// object above the sea surface (the game camera's sea, CBSea::GetHeight) is compared with the
// previous one.  Coming out of the water (d > 0 after d < 0) starts the "drops" effect for
// DropsDuration seconds; going under starts "blur" for BlurDuration.  Within Radius of the
// surface the effect time is scaled by the distance.  While the camera is active the effect
// type (0 none, 1 drops, 2 blur) and its intensity (remaining time / duration, 1 -> 0) are
// written into the game camera at +0x900 / +0x904, where the renderer reads them.
// The glare effect (type 3) is a test feature: keys 0x21 / 0x22 with 0x10 held (DirectInput
// key codes: F / G with Q) raise and lower it; full intensity after 3 s.
// (The comment lines here pad the EngAlloc calls to their original lines 18-20.)
// FUNCTION: CAMERABEHAVIOR 0x10002500
template <> CameraEffectsBase::RuntimeClass::RuntimeClass()
{
    ExportClass("CameraEffects", "Water effects on the camera", (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("DropsDuration", "float", "The duration of water drops effect [sec]", (void *)offsetof(CCameraEffects, m_fDropsDuration), 4,
        new(__FILE__, __LINE__) CCopyProp("BlurDuration", "float", "The duration of blur effect [sec]", (void *)offsetof(CCameraEffects, m_fBlurDuration), 4,
        new(__FILE__, __LINE__) CCopyProp("Radius", "float", "The radius of camera size [0.1m]", (void *)offsetof(CCameraEffects, m_fRadius), 4, 0))));
}
ENG_ASSERT_OFFSET(CCameraEffects, m_fDropsDuration, 0x48);
ENG_ASSERT_OFFSET(CCameraEffects, m_fBlurDuration, 0x4c);
ENG_ASSERT_OFFSET(CCameraEffects, m_fRadius, 0x50);
template <> CameraEffectsBase::RuntimeClass CameraEffectsBase::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> CameraEffectsBase::RuntimeClass CameraEffectsBase::rtClass{};
#endif
template <> inline CameraGlareBase::RuntimeClass::RuntimeClass()
    { ExportClass("CCameraGlareEffect", "Set the glare effect on the camera", (RuntimeCategory)1000, 0); }
template <> CameraGlareBase::RuntimeClass CameraGlareBase::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> CameraGlareBase::RuntimeClass CameraGlareBase::rtClass{};
#endif
#ifdef CAMERABEHAVIOR_CP
extern const int *g_cpCamVibration;     // CPCamera.cpp: &live->periscopeVibration, or 0 without the interface
#endif

// FUNCTION: CAMERABEHAVIOR 0x100025f0
void CCameraEffects::Action(float dt)
{
    if (!m_bFlag && m_pOwner && !m_pOwner->IsKindOf(GAMECAMERA_CLASSID))
        m_pOwner = 0;
    if (!m_pOwner)
        return;
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (obj->local.flag)
        obj->UpdateMatrix(0);
    sObject *cam = m_pOwner;
    if (!m_bFlag) {
        m_fDepth = obj->world.t[1] - CamSea(cam)->GetHeight(obj->world.t[0], obj->world.t[2]);
        m_bFlag = true;
        return;
    }
    float d = obj->world.t[1] - CamSea(cam)->GetHeight(obj->world.t[0], obj->world.t[2]);
#ifdef CAMERABEHAVIOR_CP
    // hsie.periscope_vibration (CPCamera.cpp): with the exe's vibration flag the two "crossed the surface"
    // tests see a previous height of -1 (H.sie's cave 0x1000bfd0); the radius tests read the real one
    float prev = g_cpCamVibration && *g_cpCamVibration == 1 ? -1.0f : m_fDepth;
#else
#define prev m_fDepth
#endif
    if (d > 0.0f) {
        if (prev < 0.0f) {
            m_fTime = m_fDropsDuration;
            m_nEffect = 1;
        } else if (m_fDepth < m_fRadius) {
            float t = (1.0f - d / m_fRadius) * m_fDropsDuration;
            if (t < m_fTime)
                t = m_fTime;
            m_nEffect = 1;
            m_fTime = t;
        }
    } else {
        if (prev > 0.0f) {
            m_fTime = m_fBlurDuration;
            m_nEffect = 2;
        } else if (m_fDepth > -m_fRadius) {
            float t = (d / m_fRadius + 1.0f) * m_fBlurDuration;
            if (t < m_fTime)
                t = m_fTime;
            m_nEffect = 2;
            m_fTime = t;
        }
    }
    m_fDepth = d;
    m_fTime -= dt;
    if (m_fTime < 0.0f) {
        m_fTime = 0;
        m_nEffect = 0;
    }
    if (m_bEnabled) {
        FLD(int, cam, 0x900) = m_nEffect;
        switch (m_nEffect) {            // a switch (codegen-recipes item 47): dec/je on the re-read m_nEffect
        case 1:
            FLD(float, cam, 0x904) = m_fTime / m_fDropsDuration; break;
        case 2:
            FLD(float, cam, 0x904) = m_fTime / m_fBlurDuration; break;
        default: FLD(float, cam, 0x904) = 0; }
    }
}
#ifndef CAMERABEHAVIOR_CP
#undef prev
#endif

// FUNCTION: CAMERABEHAVIOR 0x10002790
int CCameraEffects::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xCE48E004:
        m_bEnabled = false;
        break;
    case 0xCE48E005:
        m_bEnabled = true;
        break;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10002870
CCameraEffects::CCameraEffects(CCameraEffects &other) : CameraEffectsBase(other)
{
    m_fDropsDuration = other.m_fDropsDuration;
    m_fRadius = other.m_fRadius;
    m_fBlurDuration = other.m_fBlurDuration;
    m_fTime = 0;
    m_nEffect = 0;
    m_fDepth = 0;
    m_bEnabled = false;
}

// FUNCTION: CAMERABEHAVIOR 0x100028c0
void CCameraGlareEffect::Action(float dt)
{
    if (!m_bFlag) {
        if (m_pOwner && !m_pOwner->IsKindOf(GAMECAMERA_CLASSID))
            m_pOwner = 0;
        m_bFlag = true;
    }
    sObject *cam = m_pOwner;
    if (cam && target) {
        sInput *in = sInput::Input;
        if (in->keys[0x21] != 0.0f && in->keys[0x10] != 0.0f)
            m_fGlare += dt;
        if (in->keys[0x22] != 0.0f && in->keys[0x10] != 0.0f) {
            m_fGlare -= dt;
            if (m_fGlare == 0.0f)
                *(int *)&m_fGlare = 0x80800000;
        }
        if (m_fGlare < 0.0f) {
            FLD(int, cam, 0x900) = m_nSaved;    // written first: m_nSaved is loaded before the 0x904 store (item 52)
            FLD(float, cam, 0x904) = 0;
            m_fGlare = 0;
            return;
        }
        if (m_fGlare > 0.0f && FLD(int, cam, 0x900) == 0) {
            m_nSaved = 0;
            float f = m_fGlare * 0.33333334f;
            if (1.0f < f)
                f = 1.0f;
            FLD(float, cam, 0x904) = f;
            FLD(int, cam, 0x900) = 3;
        }
    }
}

// Header (CameraEffects.h, TRuntime.h) functions:
// FUNCTION: CAMERABEHAVIOR 0x100027c0
// CCameraGlareEffect::Message
// FUNCTION: CAMERABEHAVIOR 0x100027d0
// TRuntime<CCameraEffects,...>::GetClassID (folded with RuntimeClass::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100027e0
// TRuntime<CCameraEffects,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10002810
// TRuntime<CCameraEffects,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10002820
// TRuntime<CCameraGlareEffect,...>::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10002850
// TRuntime<CCameraGlareEffect,...>::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10002860
// TRuntime<CCameraGlareEffect,...>::GetClassID
// FUNCTION: CAMERABEHAVIOR 0x10002a00
// TRuntime<CCameraEffects,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x10002a30
// TRuntime<CCameraEffects,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10002aa0
// TRuntime<CCameraGlareEffect,...>::Clone
// FUNCTION: CAMERABEHAVIOR 0x10002b00
// TRuntime<CCameraGlareEffect,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000b7c0
// dynamic initializer
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
