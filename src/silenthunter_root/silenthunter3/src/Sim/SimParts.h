// SimParts.h - two attached parts that turn a sub-object of their target in one plane (file,
// class and member names are ours).  unit_Ship creates them (0x10006f40, 0x100075a0) with
// CSimAttached's attaching ctor 0x1002e570; their GetClassID/IsKindOf are inline (in Ship's
// range 0x100065b0-0x1000664f), their Action members lie in the Extensible object
// (0x1002f020, 0x1002f070; Extensible.cpp).  re/archive/docs/sh3sim.md.
#ifndef SIM_SIMPARTS_H
#define SIM_SIMPARTS_H
#include "SimAttached.h"

void SimRotate(float (*m)[3], int a, int b, float s, float c);           // 0x1000ba80 (Submarine.cpp)

#define SIMROTLINK_CLASSID      0x37C6BADB
#define SIMROTANGLE_CLASSID     0x37C6BFFF

// The visual half of the control surfaces (rudders, diveplanes, wings: SAirWing::Attach) and
// of the propellers (CSimRotAngle, unit_Ship::Init): each frame they set the sub-object's local
// rotation from the physics' angle; they also carry the part's damage value (CSimAttached).
// vftable 0x10034528, 0xbc bytes: the rotation's sine and cosine come from two values.
class CSimRotLink : public CSimAttached
{
public:
    int    m_nA;                            // +0xAC  first axis
    int    m_nB;                            // +0xB0  second axis
    float *m_pSin;                          // +0xB4
    float *m_pCos;                          // +0xB8

    CSimRotLink(sObject *host, CSimAttached **self, sObject *obj, int a, int b, float *ps, float *pc)
        : CSimAttached(host, self, obj, 1)
    {
        m_nA = a;
        m_nB = b;
        m_pSin = ps;
        m_pCos = pc;
    }
    virtual unsigned int GetClassID() { return SIMROTLINK_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMROTLINK_CLASSID || CSimAttached::IsKindOf(id); }
    virtual void Action(float dt);                                         // 9 0x1002f020
};

// vftable 0x100343e8, 0xb8 bytes: the rotation's angle comes from one value.
class CSimRotAngle : public CSimAttached
{
public:
    int    m_nA;                            // +0xAC  first axis
    int    m_nB;                            // +0xB0  second axis
    float *m_pAngle;                        // +0xB4

    CSimRotAngle(sObject *host, CSimAttached **self, sObject *obj, int a, int b, float *angle)
        : CSimAttached(host, self, obj, 1)
    {
        m_nA = a;
        m_nB = b;
        m_pAngle = angle;
    }
    virtual unsigned int GetClassID() { return SIMROTANGLE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMROTANGLE_CLASSID || CSimAttached::IsKindOf(id); }
    virtual void Action(float dt);                                         // 9 0x1002f070
};

#endif // SIM_SIMPARTS_H
