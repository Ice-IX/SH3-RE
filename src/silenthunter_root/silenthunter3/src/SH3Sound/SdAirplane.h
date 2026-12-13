// SdAirplane.h - the airplane sound controller (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3sound\SdAirplane.h"; Clone's EngAlloc
// is on line 31 and must stay there).
#ifndef SH3SOUND_SDAIRPLANE_H
#define SH3SOUND_SDAIRPLANE_H
#include "SdCommon.h"

#define SDAIRPLANE_CLASSID 0x39D3571B
//

class SdAirplane : public sRenderController    // "AirplaneSound": engine, damaged engine and siren of one aircraft
{
public:
    float        m_fRpmScale;       // +0x40  0.5: the rpm of pitch 1.0 is this fraction of the engine's maximum
    float        m_fMaxRpm;         // +0x44  computed on the first running update
    SoundSourceCtl *m_pSound[3];       // +0x48  Engine, EngineDmg, Siren
    sRuntimeInstance *m_pEngine;    // +0x54  propulsion object (id 0x2DD99997; +0x40 running, +0x314 max angular speed)
    float        m_fRpm;            // +0x58
    float        m_fPitch;          // +0x5C  1.0
    float        m_fVolume;         // +0x60  100 (percent)
    float        m_fSirenTime;      // +0x64  seconds left of the siren
    sController *m_pDamage;         // +0x68  the damage controller (id 0x393F8A7E)
    int          m_nState;          // +0x6C  0 intact, 1 damage running, 2 damaged engine sound, 3 in the water (silent)
    bool         m_bInit;           // +0x70

    SdAirplane(sRuntimeInstance **list, unsigned int);
    SdAirplane(SdAirplane &other); virtual ~SdAirplane() {}
    virtual unsigned int GetClassID() { return SDAIRPLANE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SDAIRPLANE_CLASSID || id == SOUNDCTL_CLASSID || sRenderController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) SdAirplane(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }
    void Init();
};

#include "SdSim.h"   // unit_Ship, SonarTarget (ours)

#endif // SH3SOUND_SDAIRPLANE_H
