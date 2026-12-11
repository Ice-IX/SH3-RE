// Hedgehog.h - wpn_Hedgehog, the Hedgehog ahead-throwing mortar (SH3Sim; defined in Hedgehog.cpp, here for the
// ship's AI (AIShip.cpp), which fires its salvos).  Member names are ours.
#ifndef SIM_HEDGEHOG_H
#define SIM_HEDGEHOG_H
#include <string.h>
#include "SimAttached.h"

#define HEDGEHOG_CLASSID        0x3EBEA788

// vftable 0x10035778 (28 slots), 0x150 bytes.
class wpn_Hedgehog : public CSimAttached
{
public:
    int      m_nAC, m_nB0, m_nB4;           // +0xAC  "bomb" prototype, "fire_effect" prototype, "launches" (salvos left)
    float    m_fB8, m_fBC;                  // +0xB8  172, 61: "max_range", "diameter" (m)
    SSimAutoList m_List;                    // +0xC0  in the ship's list of hedgehogs (unit_Ship::m_pHedgehogs)
    int      m_nD0[24];                     // +0xD0  the loaded bombs (amun_DepthCharge controllers), two per spigot pair
    float    m_f130;                        // +0x130  180: "reload_time" (s)
    int      m_n134;                        // +0x134  (float) the reload countdown
    float    m_f138, m_f13C, m_f140, m_f144, m_f148, m_f14C;   // +0x138  delay between salvos, delay to the next salvo, ripple duration, ripple timer, launch speed (m/s), (int) salvos ordered

    __declspec(noinline) wpn_Hedgehog(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_nAC = 0;
        m_nB0 = 0;
        m_nB4 = 0;
        m_fB8 = 172.0f;
        m_fBC = 61.0f;
        memset(m_nD0, 0, sizeof(m_nD0));
        m_n134 = 0;
        m_f138 = m_f13C = 0;
        m_f140 = m_f144 = 0;
        m_f148 = m_f14C = 0;
        m_f130 = 180.0f;
    }
    wpn_Hedgehog(wpn_Hedgehog &other) : CSimAttached(other)
    {
        m_nAC = other.m_nAC;
        m_nB0 = other.m_nB0;
        m_nB4 = other.m_nB4;
        m_fB8 = other.m_fB8;
        m_fBC = other.m_fBC;
        memset(m_nD0, 0, sizeof(m_nD0));
        m_f130 = other.m_f130;
        m_n134 = 0;
        m_f138 = m_f13C = 0;
        m_f140 = m_f144 = 0;
        m_f148 = m_f14C = 0;
    }
    virtual ~wpn_Hedgehog() {}   // declared: the original's ??_G stores this class's vptr first
    virtual unsigned int GetClassID() { return HEDGEHOG_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == HEDGEHOG_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_Hedgehog(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000f920
    virtual int Init();                                                    // 0x1000f970
    virtual void Update(float dt);                                         // 0x1000fe20
    virtual void CreateNet();                                              // 0x1000f930
    virtual bool vf26();                                                   // 26 0x1000fab0  load the spigots
    virtual void Fire(int n, float a, float b);                                     // 27 0x1000fda0
};

#endif // SIM_HEDGEHOG_H
