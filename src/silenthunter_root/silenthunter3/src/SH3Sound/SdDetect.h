// SdDetect.h - the sonar ping sound controller (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3sound\SdDetect.h"; Clone's EngAlloc
// is on line 30 and must stay there).
#ifndef SH3SOUND_SDDETECT_H
#define SH3SOUND_SDDETECT_H
#include "SdCommon.h"

#define SDDETECT_CLASSID 0x3130BBA5
#include "../Sim/AICmdr.h"   // cmdr_AIShip, CAIPoint

#include "../Sim/Sensor.h"   // obj_Sensor
//
//
//
//
//
//

class SdDetect : public sRenderController   // "SonarSound": the pings of a ship's active sonar heard aboard the player's boat
{
public:
    bool         m_bInit;           // +0x40
    SoundSourceCtl *m_pPing;           // +0x44  "Sonar.Ping"
    obj_Sensor  *m_pSonar;          // +0x48  the ship's sonar (SENSOR_CLASSID, m_nType 3)
    cmdr_AIShip *m_pPlatform;       // +0x4C  the AI commander of the ship carrying it (AISHIP_CLASSID)
    float        m_fTimer;          // +0x50  1000 (= idle): seconds to the next ping
    float        m_fRange;          // +0x54  sensor range
    float        m_fDist;           // +0x58  distance to the player (the contact's m_fRange)
    float        m_fSpeed;          // +0x5C  the contact's sonar detection rate (CAIPoint::m_afRate[3]; name kept)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) SdDetect(*this); }
    bool         m_bActive;         // +0x60  target flag 8 (meaning not established; ping without the random volume dip)
    int          m_nCount;          // +0x64  pingers ranked ahead of this one (+1)
    CListLink   *m_pLink;             // +0x68

    SdDetect(sRuntimeInstance **list, unsigned int);
    SdDetect(SdDetect &other);
    virtual __forceinline ~SdDetect() { if (m_pLink) delete m_pLink; }   // inlined into ??_G (no standalone copy in the image)
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    virtual void Recalc();
    virtual void Ping();
};

#endif // SH3SOUND_SDDETECT_H
