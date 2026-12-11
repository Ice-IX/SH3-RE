// KGun.h - wpn_KGun, the K-gun depth charge thrower (SH3Sim; defined in KGun.cpp, here for the ship's
// AI (AIShip.cpp), which orders its throws).  Member names are ours.  Needs SimInline.h first
// (the copy constructor's SimDupBlock).
#ifndef SIM_KGUN_H
#define SIM_KGUN_H
#include "SimAttached.h"

#define KGUN_CLASSID            0x3EB22BBC

// A record (8 bytes).   // FITTED
struct SKGunRec
{
    int m_n0, m_n4;
};

// vftable 0x10035a48 (27 slots), 0xec bytes.
class wpn_KGun : public CSimAttached
{
public:
    char     *m_pAC;                        // +0xAC  owned by the original instance; "Barrel" name, then the arbor/charge object
    int       m_nB0;                        // +0xB0  "fire_effect" prototype
    int       m_nRecs;                      // +0xB4  "ammo_storage": (amun_DepthCharge prototype, charges left)
    SKGunRec *m_pRecs;                      // +0xB8  owned
    int       m_nItems;                     // +0xBC  "ranges" count
    int      *m_pItems;                     // +0xC0  owned; the throw ranges (floats, m)
    SSimAutoList m_List;                    // +0xC4  in the ship's list of K-guns (unit_Ship::m_pKGuns)
    float     m_fD4;                        // +0xD4  20: the detonation depth set (m, at least 20)
    float     m_fD8, m_fDC, m_fE0;          // +0xD8  throw speed (m/s); (int) charges still to throw; (int) the record thrown
    float     m_fE4;                        // +0xE4  15: "reload_time" (s)
    int       m_nE8;                        // +0xE8  (float) the reload countdown

    __declspec(noinline) wpn_KGun(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_pAC = 0;
        m_nB0 = 0;
        m_nRecs = 0;
        m_pRecs = 0;
        m_nItems = 0;
        m_pItems = 0;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
        m_nE8 = 0;
        m_fD4 = 20.0f;
        m_fE4 = 15.0f;
    }
    wpn_KGun(wpn_KGun &other) : CSimAttached(other)
    {
        m_pAC = other.m_pAC;
        m_nB0 = other.m_nB0;
        m_nRecs = other.m_nRecs;
        m_pRecs = (SKGunRec *)SimDupBlock(other.m_pRecs, m_nRecs * 8);
        m_nItems = other.m_nItems;
        m_pItems = (int *)SimDupBlock(other.m_pItems, m_nItems * 4);
        m_fD4 = other.m_fD4;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
        m_fE4 = other.m_fE4;
        m_nE8 = 0;
    }
    virtual ~wpn_KGun()
    {
        if (m_pRoot == this) {
            if (m_pAC)
                EngFree(m_pAC);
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
