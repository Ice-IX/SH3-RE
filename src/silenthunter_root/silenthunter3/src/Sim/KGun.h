// KGun.h - wpn_KGun, the K-gun depth charge thrower (SH3Sim; defined in KGun.cpp, here for the ship's
// AI (AIShip.cpp), which orders its throws).  Member names are ours.  Needs SimInline.h first
// (the copy constructor's SimDupBlock).
#ifndef SIM_KGUN_H
#define SIM_KGUN_H
#include "SimAttached.h"

#define KGUN_CLASSID            0x3EB22BBC

// A record (8 bytes).
struct SKGunRec
{
    sObject *m_pProto;                      // "type": the amun_DepthCharge prototype object
    int      m_nLeft;                       // "amount"
};

// vftable 0x10035a48 (27 slots), 0xec bytes.
class wpn_KGun : public CSimAttached
{
public:
    char     *m_pBarrel;                    // +0xAC  owned by the original instance; "Barrel" name, then the arbor/charge object
    intptr_t  m_nFireEffect;                // +0xB0  "fire_effect" prototype
    int       m_nRecs;                      // +0xB4  "ammo_storage": (amun_DepthCharge prototype, charges left)
    SKGunRec *m_pRecs;                      // +0xB8  owned
    int       m_nItems;                     // +0xBC  "ranges" count
    float    *m_pItems;                     // +0xC0  owned; the throw ranges ("ranges", m)
    SSimAutoList m_List;                    // +0xC4  in the ship's list of K-guns (unit_Ship::m_pKGuns)
    float     m_fDepth;                     // +0xD4  20: the detonation depth set (m, at least 20)
    float     m_fThrowSpeed, m_fChargesLeft, m_fThrowRec; // +0xD8  throw speed (m/s); (int) charges still to throw; (int) the record thrown
    float     m_fReloadTime;                // +0xE4  15: "reload_time" (s)
    int       m_nReloadLeft;                // +0xE8  (float) the reload countdown

    wpn_KGun(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
    {
        m_pBarrel = 0;
        m_nFireEffect = 0;
        m_nRecs = 0;
        m_pRecs = 0;
        m_nItems = 0;
        m_pItems = 0;
        m_fThrowSpeed = 0;
        m_fChargesLeft = m_fThrowRec = 0;
        m_nReloadLeft = 0;
        m_fDepth = 20.0f;
        m_fReloadTime = 15.0f;
    }
    wpn_KGun(wpn_KGun &other) : CSimAttached(other)
    {
        m_pBarrel = other.m_pBarrel;
        m_nFireEffect = other.m_nFireEffect;
        m_nRecs = other.m_nRecs;
        m_pRecs = (SKGunRec *)SimDupBlock(other.m_pRecs, m_nRecs * sizeof(SKGunRec));     // x64: 16-byte records (was * 8)
        m_nItems = other.m_nItems;
        m_pItems = (float *)SimDupBlock(other.m_pItems, m_nItems * 4);
        m_fDepth = other.m_fDepth;
        m_fThrowSpeed = 0;
        m_fChargesLeft = m_fThrowRec = 0;
        m_fReloadTime = other.m_fReloadTime;
        m_nReloadLeft = 0;
    }
    virtual ~wpn_KGun()
    {
        if (m_pRoot == this) {
            if (m_pBarrel)
                EngFree(m_pBarrel);
        }
        DeleteBindings();
        if (m_pRecs)
            EngFree(m_pRecs);
        if (m_pItems)
            EngFree(m_pItems);
    }
    virtual unsigned int GetClassID() { return KGUN_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == KGUN_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_KGun(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10010810
    virtual int Init();                                                    // 0x10010860
    virtual void Update(float dt);                                         // 0x10010a60
    virtual void CreateNet();                                              // 0x10010820
    virtual void Fire(int, int, float, float);                                // 26 0x100108f0
};

#endif // SIM_KGUN_H
