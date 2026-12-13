// SdDetect.h - the sonar ping sound controller (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\sh3sound\SdDetect.h"; Clone's EngAlloc
// is on line 30 and must stay there).
#ifndef SH3SOUND_SDDETECT_H
#define SH3SOUND_SDDETECT_H
#include "SdCommon.h"

#define SDDETECT_CLASSID 0x3130BBA5
//

//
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
    sRuntimeInstance *m_pSonar;     // +0x48  the ship's sonar sensor
    sObject     *m_pPlatform;       // +0x4C  the ship (platform) carrying it
    float        m_fTimer;          // +0x50  1000 (= idle): seconds to the next ping
    float        m_fRange;          // +0x54  sensor range
    float        m_fDist;           // +0x58  distance to the player (target +0xA0)
    float        m_fSpeed;          // +0x5C  target +0x70 (meaning not established)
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
