// Airplane.h - unit_Airplane, the airplane unit (SH3Sim; defined in Airplane.cpp, here for the
// airplane's AI (AIAirplane.cpp), its bombs (Bomb.cpp) and its net side (SimNet.cpp)).  Member names
// are ours.
#ifndef SIM_AIRPLANE_H
#define SIM_AIRPLANE_H
#include <string.h>
#include "Hydro.h"

#define AIRPLANE_CLASSID        0x393E3683

// An airplane flown by the same rigid-body/hydro model as the ships: the hull's drag terms are
// reused with air-density coefficients, the wings are control surfaces (SAirWing) giving lift,
// and a simple autopilot (ComputeForces) steers towards a point.  It floats like a hydro unit when it
// comes down on the water.
class unit_Airplane : public unit_Ship
{
public:
    float    m_fDrag;                       // +0x348  "drag": wings' efficiency coefficient
    SAirWing m_Wings[3];                    // +0x34C  left, right, back
    int      m_nBombs;                      // +0x3D0  bombs in the bay (amun_Bomb::Init / Release)
    SSimAutoList *m_pBombs;                 // +0x3D4  the bomb bay: the bombs' amun_Bomb::m_List (m_nMember the bomb); the
                                            //         first bomb's back link is cleared when the airplane dies
    union {
        int  m_nOrderSpeedBits;                        // +0x3D8  (Message 2's p2: the bits)
        float m_fOrderSpeed;                //         ordered speed (m/s); 0 = autopilot off
    };
    float    m_fMinHeight;                  // +0x3DC  minimum height to keep (m)
    float    m_vTarget[3];                  // +0x3E0  the autopilot's target point (world metres)

    unit_Airplane(sRuntimeInstance **list, sObject *owner) : unit_Ship(list, owner)
    {
        m_nPoints = 4;
        m_bPutOnWater = false;
        m_fDrag = 1.0f;
        memset(m_Wings, 0, sizeof(m_Wings));
        m_nBombs = 0;
        m_pBombs = 0;
        m_nOrderSpeedBits = 0;
        m_fMinHeight = 10.0f;
        m_vTarget[0] = m_vTarget[1] = m_vTarget[2] = 0;
    }
    unit_Airplane(unit_Airplane &other) : unit_Ship(other)
    {
        m_fDrag = other.m_fDrag;
        memcpy(m_Wings, other.m_Wings, sizeof(m_Wings));
        m_nBombs = 0;
        m_pBombs = 0;
        m_nOrderSpeedBits = other.m_nOrderSpeedBits;
        m_fMinHeight = other.m_fMinHeight;
        m_vTarget[0] = other.m_vTarget[0];
        m_vTarget[1] = other.m_vTarget[1];
        m_vTarget[2] = other.m_vTarget[2];
    }
    virtual ~unit_Airplane()
    {
        if (m_pRoot == this) {
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 2; j++)
                    if (m_Wings[i].m_pObjects[j])
                        EngFree(m_Wings[i].m_pObjects[j]);
        }
        if (m_pBombs)
            m_pBombs->pprev = 0;
    }
    virtual unsigned int GetClassID() { return AIRPLANE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIRPLANE_CLASSID || unit_Ship::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new unit_Airplane(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Init();
    virtual void CreateNet();
    virtual void ComputeForces(float);
    virtual void DrawDebugText(sCamera *cam, int x, int y, char *buf);
};

#endif // SIM_AIRPLANE_H
