// SimAttached.h - the common base of the weapons, the extensible parts, the funnels and the
// sensors (FITTED file, class and member names; class id 0x37c6bada, vftable 0x10038f38,
// 0xac bytes).  Its out-of-line members (copy ctor 0x1002e4e0, the attaching ctor 0x1002e570,
// Bind 0x1002e650, Init 0x1002e6c0, DeleteMe 0x1002e6e0) are in TU 31 (SimLabel.cpp).
// re/docs/sh3sim.md.
#ifndef SIM_SIMATTACHED_H
#define SIM_SIMATTACHED_H
#include "Sim.h"

#define SIMATTACHED_CLASSID     0x37C6BADA

extern float g_fSim108;                     // 0x1003c108 (Sim.cpp, 1.0)
extern float g_fSimNullRef;                 // 0x10045990 (.bss; its TU is not written yet)   // FITTED name

// A controller attached to a sub-object of a unit (a gun, a periscope, a funnel, a propeller or
// a rudder part).  m_Link (CSimLinked) points at the host unit's controller; m_pA4 points at the
// part's damage value from the damage model's value source on the object (class 0x1D477B17;
// 0 = intact, 1 = destroyed, as the users read it), or at the constant 0 when there is none.
// Users scale their effect by (1 - *m_pA4).
class CSimAttached : public CSimLinked
{
public:
    CSimAttached **m_ppSelf;                // +0x9C  the owner's slot pointing at this part; cleared by the destructor
    int            m_nA0;                   // +0xA0  "bound": when the part object dies the controller survives as destroyed (DeleteMe)
    float         *m_pA4;                   // +0xA4  a value of the bound controller (the damage), or g_fSimNullRef (0)
    float         *m_pA8;                   // +0xA8  g_fSim108 (1.0)

    CSimAttached(sRuntimeInstance **list, sObject *owner) : CSimLinked(list, owner)
    {
        m_ppSelf = 0;
        m_nA0 = 0;
        m_pA4 = &g_fSimNullRef;
        m_pA8 = &g_fSim108;
    }
    CSimAttached(CSimAttached &other);                                     // 0x1002e4e0
    CSimAttached(sObject *host, CSimAttached **self, sObject *obj, int bound);   // 0x1002e570 (this in esi): attach to obj (or host), register in *self
    virtual ~CSimAttached()
    {
        if (m_ppSelf)
            *m_ppSelf = 0;
    }
    virtual unsigned int GetClassID() { return SIMATTACHED_CLASSID; }
    // (the chain skips CSimLinked's id)
    virtual bool IsKindOf(unsigned int id) { return id == SIMATTACHED_CLASSID || CSimController::IsKindOf(id); }
    virtual void DeleteMe();                                               // 0x1002e6e0
    virtual int Init();                                                    // 0x1002e6c0

    void Bind();                                                           // 0x1002e650 (this in ebx)
};

// The plain net side of a weapon (0x84 bytes): no messages of its own; Action does nothing, the
// other slots are in TU 30.   // FITTED macro
#define SIM_WEAPON_NET(NAME, ID)     class NAME : public CSimNetCtl     {     public:         NAME(CSimController *ctl) : CSimNetCtl(ctl) {}         virtual unsigned int GetClassID() { return ID; }         virtual bool IsKindOf(unsigned int id) { return id == ID || CSimNetCtl::IsKindOf(id); }         virtual void Action(float) {}         virtual int OnNetMessage(CSimMsg *msg);         virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);         virtual void SerializeState(CMsgStream *s);     };

#endif // SIM_SIMATTACHED_H
