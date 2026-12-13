// SdShipCtl.h - the ship sound controller (name not attested: no __FILE__).  SH3Sound.act.
#ifndef SH3SOUND_SDSHIPCTL_H
#define SH3SOUND_SDSHIPCTL_H
#include "SdCommon.h"

class SdShipCtl : public TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>
{
public:
    float        m_fStdByMaxRpm;    // +0x48  "StdByMaxRpm" 0.5: fraction of the engine's maximum at which pitch is 1.0
    float        m_fMaxRpm;         // +0x4C  that reference rpm (computed once)
    float        m_fLodDistance;    // +0x50  "LodDistance" 30 (engine units)
    bool         m_bLowDetail;      // +0x54  the "mix" loop plays instead of the detailed sounds
    SoundSourceCtl *m_pSound[5];       // +0x58  Sink, Engine, Propeller, Shipwake, mix
    sRuntimeInstance *m_pEngine;    // +0x6C  propulsion object (id 0x2DD99997)
    sController *m_pHydro;          // +0x70  SonarTarget
    sController *m_pHydroProp;      // +0x74  SonarTarget "hyd_propeller"
    float        m_fRpm;            // +0x78
    float        m_fPitch;          // +0x7C  1: engine
    float        m_fVolume;         // +0x80  100 (percent)
    float        m_fPropPitch;      // +0x84  1: propeller
    bool         m_bSinking;        // +0x88
    int          m_nId;             // +0x8C  creation number (g_nShipCount)

    SdShipCtl(sRuntimeInstance **list, sObject *owner);
    SdShipCtl(SdShipCtl &other); virtual ~SdShipCtl() {}
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::IsKindOf(id); }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    void Init();
};
#include "SdSim.h"   // unit_Ship, SonarTarget (ours)

#endif // SH3SOUND_SDSHIPCTL_H
