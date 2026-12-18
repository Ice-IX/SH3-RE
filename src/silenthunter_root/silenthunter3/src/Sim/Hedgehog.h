// Hedgehog.h - wpn_Hedgehog, the Hedgehog ahead-throwing mortar (SH3Sim; defined in Hedgehog.cpp, here for the
// ship's AI (AIShip.cpp), which fires its salvos).  Member names are ours.
#ifndef SIM_HEDGEHOG_H
#define SIM_HEDGEHOG_H
#include <string.h>
#include "SimAttached.h"

#define HEDGEHOG_CLASSID        0x3EBEA788
class amun_DepthCharge;                 // Amun.h

// vftable 0x10035778 (28 slots), 0x150 bytes.
class wpn_Hedgehog : public CSimAttached
{
public:
    sObject *m_pBombProto;                  // +0xAC  "bomb": the charge's prototype object
    intptr_t m_nFireEffect; int m_nLaunches;    // +0xB0  "fire_effect" prototype (an sObject), "launches" (salvos left)
    float    m_fMaxRange, m_fDiameter;      // +0xB8  172, 61: "max_range", "diameter" (m)
    SSimAutoList m_List;                    // +0xC0  in the ship's list of hedgehogs (unit_Ship::m_pHedgehogs)
    amun_DepthCharge *m_pBombs[24];         // +0xD0  the loaded bombs (their controllers), two per spigot pair
    float    m_fReloadTime;                 // +0x130  180: "reload_time" (s)
    int      m_nReloadLeft;                 // +0x134  (float) the reload countdown
    float    m_fSalvoDelay, m_fSalvoWait, m_fRippleTime, m_fRippleTimer, m_fLaunchSpeed, m_fSalvosOrdered; // +0x138  delay between salvos, delay to the next salvo, ripple duration, ripple timer, launch speed (m/s), (int) salvos ordered

    wpn_Hedgehog(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
    {
        m_pBombProto = 0;
        m_nFireEffect = 0;
        m_nLaunches = 0;
        m_fMaxRange = 172.0f;
        m_fDiameter = 61.0f;
        memset(m_pBombs, 0, sizeof(m_pBombs));
        m_nReloadLeft = 0;
        m_fSalvoDelay = m_fSalvoWait = 0;
        m_fRippleTime = m_fRippleTimer = 0;
        m_fLaunchSpeed = m_fSalvosOrdered = 0;
        m_fReloadTime = 180.0f;
    }
    wpn_Hedgehog(wpn_Hedgehog &other) : CSimAttached(other)
    {
        m_pBombProto = other.m_pBombProto;
        m_nFireEffect = other.m_nFireEffect;
        m_nLaunches = other.m_nLaunches;
        m_fMaxRange = other.m_fMaxRange;
        m_fDiameter = other.m_fDiameter;
        memset(m_pBombs, 0, sizeof(m_pBombs));
        m_fReloadTime = other.m_fReloadTime;
        m_nReloadLeft = 0;
        m_fSalvoDelay = m_fSalvoWait = 0;
        m_fRippleTime = m_fRippleTimer = 0;
        m_fLaunchSpeed = m_fSalvosOrdered = 0;
    }
    virtual ~wpn_Hedgehog() {}
    virtual unsigned int GetClassID() { return HEDGEHOG_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == HEDGEHOG_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_Hedgehog(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000f920
    virtual int Init();                                                    // 0x1000f970
    virtual void Update(float dt);                                         // 0x1000fe20
    virtual void CreateNet();                                              // 0x1000f930
    virtual bool LoadSpigots();                                                   // 26 0x1000fab0  load the spigots
    virtual void Fire(int n, float a, float b);                                     // 27 0x1000fda0
};

#endif // SIM_HEDGEHOG_H
