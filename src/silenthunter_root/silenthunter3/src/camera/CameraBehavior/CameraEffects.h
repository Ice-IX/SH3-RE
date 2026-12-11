// CameraEffects.h - the camera water effects (name not attested: no __FILE__; the Clone and
// CreateInstance allocations are TRuntime.h's).  re/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_CAMERAEFFECTS_H
#define CAMERABEHAVIOR_CAMERAEFFECTS_H
#include "CBCommon.h"
#include "TRuntime.h"

class CCameraEffects;
class CCameraGlareEffect;
typedef TRuntime<CCameraEffects, (int)0xF4037813, sController, CRuntimeProps> CameraEffectsBase;
typedef TRuntime<CCameraGlareEffect, (int)0xB55FB063, sController, CRuntimeProps> CameraGlareBase;

// Water drops after the camera leaves the sea, blur after it dives (the owner is the game camera:
// its effect type at +0x900 and intensity at +0x904).
class CCameraEffects : public CameraEffectsBase
{
public:
    float m_fDropsDuration;         // +0x48  "DropsDuration" [s]
    float m_fBlurDuration;          // +0x4C  "BlurDuration" [s]
    float m_fRadius;                // +0x50  "Radius" [0.1 m]
    float m_fTime;                  // +0x54  remaining effect time
    float m_fDepth;                 // +0x58  height above the sea at the last Action
    int   m_nEffect;                // +0x5C  0 none, 1 drops, 2 blur
    bool  m_bEnabled;               // +0x60

    __forceinline CCameraEffects(sRuntimeInstance **list, sObject *owner) : CameraEffectsBase(list, owner)
    {
        m_fDropsDuration = 1.0f;
        m_fBlurDuration = 1.0f;
        m_fRadius = 0.03f;
        m_fTime = 0;
        m_nEffect = 0;
        m_fDepth = 0;
        m_bEnabled = false;
    }
    CCameraEffects(CCameraEffects &other);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
};

// Glare on the camera, raised and lowered with two keys.
class CCameraGlareEffect : public CameraGlareBase
{
public:
    float m_fGlare;                 // +0x48
    int   m_nSaved;                 // +0x4C  the owner's effect when the glare started

    CCameraGlareEffect(sRuntimeInstance **list, sObject *owner) : CameraGlareBase(list, owner) { m_fGlare = 0; m_nSaved = 0; }
    CCameraGlareEffect(CCameraGlareEffect &other) : CameraGlareBase(other) { m_fGlare = 0; m_nSaved = 0; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2) { return 0; }
    virtual void Action(float dt);
};

#include "CBScene.h"   // CamScene (ours, after the __LINE__ users)

#endif // CAMERABEHAVIOR_CAMERAEFFECTS_H
