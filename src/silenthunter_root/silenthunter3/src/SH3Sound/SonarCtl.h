// SonarCtl.h - the hydrophone controller (name not attested: no __FILE__).  SH3Sound.act.
#ifndef SH3SOUND_SONARCTL_H
#define SH3SOUND_SONARCTL_H
#include "SdCommon.h"

extern sAutoList *g_pSonarList;
class SonarTarget;

// "SonarTarget": a sound of an object that the player's hydrophone can pick up.  Its sound
// (found by identifier) plays only while SonarCtl hears it; looping sounds start/stop with it,
// one-shot sounds play once when heard.
class SonarTarget : public TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>
{
public:
    char         m_szIdent[0x40];   // +0x48  "SoundIdentifier" ("hyd")
    SoundSourceCtl *m_pSound;          // +0x88
    bool         m_bHeard;          // +0x8C  set by SonarCtl this frame
    bool         m_bWasHeard;       // +0x8D
    float        m_fVolume;         // +0x90  100: source level (percent), set by the ship/submarine controllers from the engine
    CListLink   *m_pLink;           // +0x94  registration in g_pSonarList
    // GE-29 (new member, fixes on only): the lifetime of the sound FindSound picked.  FindSound searches the
    // children too, so a ship without its own "hyd" sound takes one of a child effect (a depth charge explosion);
    // when that effect is deleted m_pSound dangled.  Sound() refreshes m_pSound from it before use.
    sAutoPointer m_SoundRef;
    SoundSourceCtl *Sound();        // GE-29: m_pSound (with the fixes on: 0 once that sound is deleted)
    SonarTarget(sRuntimeInstance **list, sObject *owner);
    SonarTarget(SonarTarget &other);
    virtual inline ~SonarTarget() { if (m_pLink) delete m_pLink; }   // inlined into ??_G (no standalone copy)
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SonarTarget, 948706226, sController, CRuntimeProps>::IsKindOf(id); }
    virtual void Action(float dt);
};
// "SonarCtl": the player's hydrophone (on the player's boat, active in environment 4): a 10-degree
// beam on a bearing the player turns; targets in the beam or very near are heard
class SonarCtl : public TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>
{
public:
    float        m_fCos;            // +0x48  cos/sin of the beam half-width
    float        m_fSin;            // +0x4C
    float        m_fBeam;           // +0x50  0.1745 (10 deg), radians
    float        m_fRange;          // +0x54  4000 (world units)
    float        m_fNear;           // +0x58  10: heard all round within this distance
    float        m_fBearing;        // +0x5C  degrees relative to the boat (shown as 360 - bearing)
    float        m_vDir[3];         // +0x60  beam direction in the world (horizontal, normalised)
    float        m_fDot;            // +0x6C
    float        m_fDist;           // +0x70
    SonarTarget *m_pBest;           // +0x74  the loudest target of the last update
    bool         m_bOn;             // +0x78
    SonarCtl(sRuntimeInstance **list, sObject *owner);
    SonarCtl(SonarCtl &other); virtual ~SonarCtl() {}
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    virtual bool IsActive() { return g_nAmbientEnv == 4; }
    virtual void Turn(float d, bool relative)
    {
        float b = (relative ? m_fBearing : 0.0f) + d;
        if (b < 0.0f)
            m_fBearing = b + 360.0f;
        else if (b >= 360.0f)
            m_fBearing = b - 360.0f;
        else
            m_fBearing = b;
    }
    virtual sAutoList *GetTargets() { return g_pSonarList; }
};

template <> inline TRuntime<SonarCtl, 947903992, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("SonarCtl", "SonarCtl Render Controller.", (RuntimeCategory)1001, 0); }

#endif // SH3SOUND_SONARCTL_H
