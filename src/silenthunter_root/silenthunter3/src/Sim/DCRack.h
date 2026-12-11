// DCRack.h - wpn_DCRack, the depth charge rack (SH3Sim; defined in DCRack.cpp, here for the ship's AI
// (AIShip.cpp), which drops its patterns).  Member names are ours.
#ifndef SIM_DCRACK_H
#define SIM_DCRACK_H
#include <string.h>
#include "SimAttached.h"

#define DCRACK_CLASSID          0x36C9E4E5

// A charge record (8 bytes).   // FITTED
// An "ammo_storage" entry: m_n0 the amun_DepthCharge prototype object, m_n4 the charges left.
struct SDCRackRec
{
    int m_n0, m_n4;
};

// vftable 0x10035678 (27 slots), 0xf4 bytes.
class wpn_DCRack : public CSimAttached
{
public:
    int         m_nAC;                      // +0xAC  the rack's own object (its controllers run the animation)
    char       *m_pB0;                      // +0xB0  owned by the original instance; "Barrel" name, then the charge's visual object on the rack
    int         m_nRecs;                    // +0xB4  "ammo_storage" count
    SDCRackRec *m_pRecs;                    // +0xB8  owned
    float       m_fBC;                      // +0xBC  20: the ordered detonation depth (m, at least 20)
    float       m_vC0[3];                   // +0xC0  the release velocity from the animation (rack's frame)
    float       m_vCC[3];                   // +0xCC  the release spin from the animation
    float       m_fD8, m_fDC, m_fE0;        // +0xD8  the animation's last key interval; (int) charges still to drop; (int) the record dropped
    SSimAutoList m_List;                    // +0xE4  in the ship's list of racks (unit_Ship::m_pRacks)

    __declspec(noinline) wpn_DCRack(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_nAC = 0;
        m_pB0 = 0;
        m_nRecs = 0;
        m_pRecs = 0;
        m_fBC = 20.0f;
        m_vC0[0] = m_vC0[1] = m_vC0[2] = 0;
        m_vCC[0] = m_vCC[1] = m_vCC[2] = 0;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
    }
    wpn_DCRack(wpn_DCRack &other) : CSimAttached(other)
    {
        m_nAC = 0;
        m_pB0 = other.m_pB0;
        m_nRecs = other.m_nRecs;
        unsigned int size = m_nRecs * 8;
        if (other.m_pRecs && size) {
            m_pRecs = (SDCRackRec *)EngAlloc(size, 0, 0);
            memcpy(m_pRecs, other.m_pRecs, size);
        } else
            m_pRecs = 0;
        m_fBC = other.m_fBC;
        m_vC0[0] = m_vC0[1] = m_vC0[2] = 0;
        m_vCC[0] = m_vCC[1] = m_vCC[2] = 0;
        m_fD8 = 0;
        m_fDC = m_fE0 = 0;
    }
    virtual ~wpn_DCRack()
    {
        if (m_pRoot == this) {
            if (m_pB0)
                EngFree(m_pB0);
        }
        DeleteBindings();
        if (m_pRecs)
            EngFree(m_pRecs);
    }
    virtual unsigned int GetClassID() { return DCRACK_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == DCRACK_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_DCRack(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000edc0
    virtual int Init();                                                    // 0x1000ee20
    virtual void Update(float dt);                                         // 0x1000f1d0
    virtual void CreateNet();                                              // 0x1000edd0
    virtual void Drop(int rec, int n, float depth);                        // 26 0x1000f0c0
};

#endif // SIM_DCRACK_H
