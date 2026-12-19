// DCRack.h - wpn_DCRack, the depth charge rack (SH3Sim; defined in DCRack.cpp, here for the ship's AI
// (AIShip.cpp), which drops its patterns).  Member names are ours.
#ifndef SIM_DCRACK_H
#define SIM_DCRACK_H
#include <string.h>
#include "SimAttached.h"

#define DCRACK_CLASSID          0x36C9E4E5

// A charge record (8 bytes).
// An "ammo_storage" entry: m_pProto the amun_DepthCharge prototype object ("type"), m_nLeft the charges left ("amount").
struct SDCRackRec
{
    sObject *m_pProto;
    int      m_nLeft;
};

// vftable 0x10035678 (27 slots), 0xf4 bytes.
class wpn_DCRack : public CSimAttached
{
public:
    intptr_t    m_nRackObj;                 // +0xAC  the rack's own object (its controllers run the animation)
    char       *m_pBarrel;                  // +0xB0  owned by the original instance; "Barrel" name, then the charge's visual object on the rack
    int         m_nRecs;                    // +0xB4  "ammo_storage" count
    SDCRackRec *m_pRecs;                    // +0xB8  owned
    float       m_fDepth;                   // +0xBC  20: the ordered detonation depth (m, at least 20)
    float       m_vReleaseVel[3];           // +0xC0  the release velocity from the animation (rack's frame)
    float       m_vReleaseSpin[3];          // +0xCC  the release spin from the animation
    float       m_fKeyInterval, m_fChargesLeft, m_fDropRec; // +0xD8  the animation's last key interval; (int) charges still to drop; (int) the record dropped
    SSimAutoList m_List;                    // +0xE4  in the ship's list of racks (unit_Ship::m_pRacks)

    wpn_DCRack(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
    {
        m_nRackObj = 0;
        m_pBarrel = 0;
        m_nRecs = 0;
        m_pRecs = 0;
        m_fDepth = 20.0f;
        m_vReleaseVel[0] = m_vReleaseVel[1] = m_vReleaseVel[2] = 0;
        m_vReleaseSpin[0] = m_vReleaseSpin[1] = m_vReleaseSpin[2] = 0;
        m_fKeyInterval = 0;
        m_fChargesLeft = m_fDropRec = 0;
    }
    wpn_DCRack(wpn_DCRack &other) : CSimAttached(other)
    {
        m_nRackObj = 0;
        m_pBarrel = other.m_pBarrel;
        m_nRecs = other.m_nRecs;
        unsigned int size = m_nRecs * sizeof(SDCRackRec);     // x64: 16-byte records (was * 8)
        if (other.m_pRecs && size) {
            m_pRecs = (SDCRackRec *)EngAlloc(size, 0, 0);
            memcpy(m_pRecs, other.m_pRecs, size);
        } else
            m_pRecs = 0;
        m_fDepth = other.m_fDepth;
        m_vReleaseVel[0] = m_vReleaseVel[1] = m_vReleaseVel[2] = 0;
        m_vReleaseSpin[0] = m_vReleaseSpin[1] = m_vReleaseSpin[2] = 0;
        m_fKeyInterval = 0;
        m_fChargesLeft = m_fDropRec = 0;
    }
    virtual ~wpn_DCRack()
    {
        if (m_pRoot == this) {
            if (m_pBarrel)
                EngFree(m_pBarrel);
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
