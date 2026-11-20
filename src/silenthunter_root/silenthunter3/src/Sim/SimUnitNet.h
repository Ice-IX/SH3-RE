// SimUnitNet.h - the network controllers of the units (FITTED file, class and member names).
// Their out-of-line members are TU 30 (SimNet.cpp, 0x10027170-0x1002cd8f); their ctors,
// GetClassID/IsKindOf and dtors are inline COMDATs emitted with the first unit object that uses
// them (Airplane, 0x10002cf0-0x10002fff).  re/docs/sh3sim.md.
#ifndef SIM_SIMUNITNET_H
#define SIM_SIMUNITNET_H
#include "Sim.h"

#define SIMUNITNET_CLASSID      0x2DD7CB01
#define SIMHYDRONET_CLASSID     0x2EDD9D43

// A net message's resend setup: the master resends it every `period` seconds.   // FITTED
// `resend` is the short period of a burst (SimNetDue, SimNet.cpp: m_n24 sends left in the burst);
// the master starts with one burst send so a new object is announced at once.
inline void SimNetSetup(CSimTargetMsg *m, float period, float resend, CSimNetCtl *net)
{
    m->m_f2C = period;
    m->m_f30 = resend;
    m->m_pTarget = net;
    if (net && net->m_pCtl->m_bMaster) {
        m->m_f28 = resend;
        m->m_n24 = 1;
    }
}
inline void SimNetSetup(CSimTargetMsg *m, float period, CSimNetCtl *net) { SimNetSetup(m, period, 0.25f, net); }

// Post a net message to the net controller's ID (0x10023950, SimNetEx.cpp: net ecx, message eax;
// the other senders inline the same code).   // FITTED name; FITTED noinline (one caller)
__declspec(noinline) void SimNetPost(CSimNetCtl *net, CSimTargetMsg *m);

// The net side of a CSimUnitBase (0x128 bytes, vftable 0x10033920; created by
// CSimUnitBase::CreateNet).  The ??_G is 0x10020b60 (ICF survivor).
class CSimUnitNet : public CSimNetCtl
{
public:
    int        m_n84;                       // +0x84
    sObjPosMsg m_Pos;                       // +0x88  the position message (period 4 s; 5 s for ships)
    float      m_v110[3];                   // +0x110 remote copy: position correction still to blend in (m)
    float      m_v11C[3];                   // +0x11C remote copy: rotation correction (angles, rad)

    __forceinline CSimUnitNet(CSimController *ctl) : CSimNetCtl(ctl), m_Pos(false) { Refresh(); }   // FITTED forceinline: inlined in every caller in the original
    virtual unsigned int GetClassID() { return SIMUNITNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMUNITNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x100271e0
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10027400
    virtual void Refresh();                                                 // 0x10027170
    virtual void SerializeState(CMsgStream *s);                             // 0x100275d0
};

// The net side of an obj_Hydro (vftable 0x10033b98): adds the hydrostatics message.  Its ctor
// is out of line (0x10002d30, this eax, controller ebx: called by Hydro, Ship and Airplane).
class CSimHydroNet : public CSimUnitNet
{
public:
    sHydroStatMsg m_Hydro;                  // +0x128

    CSimHydroNet(CSimController *ctl) : CSimUnitNet(ctl), m_Hydro(false) { SimNetSetup(&m_Hydro, 0.25f, this); }
    virtual unsigned int GetClassID() { return SIMHYDRONET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMHYDRONET_CLASSID || CSimUnitNet::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x10027720
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x100277a0
    virtual void Refresh();                                                 // 0x100276e0
    virtual void SerializeState(CMsgStream *s);                             // 0x10027800
};

#define SIMAIRPLANENET_CLASSID  0x2DD7CA03

// The net side of a unit_Airplane (0x1e8 bytes, vftable 0x10033848): adds the command message.
// Ctor 0x10002ea0 (this edi, controller ebx), dtor 0x10002f90 (this edi).
class CSimAirplaneNet : public CSimHydroNet
{
public:
    sAirplaneCmdMsg m_Cmd;                  // +0x170

    CSimAirplaneNet(CSimController *ctl) : CSimHydroNet(ctl), m_Cmd(false) { Refresh(); }
    virtual unsigned int GetClassID() { return SIMAIRPLANENET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMAIRPLANENET_CLASSID || CSimHydroNet::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x10027d30
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10027e70
    virtual void Refresh();                                                 // 0x10027cb0
    virtual void SerializeState(CMsgStream *s);                             // 0x10027f30
};

#define SIMSHIPNET_CLASSID      0x2DD7CA02

// The net side of a unit_Ship (0x1d8 bytes, vftable 0x100344e0): adds the ship command message.
// Ctor 0x10006650 (this edi, controller ebx), ??_G 0x10006710, dtor 0x10006730 (this edi).
class CSimShipNet : public CSimHydroNet
{
public:
    sShipCmdMsg m_Cmd;                      // +0x170

    CSimShipNet(CSimController *ctl) : CSimHydroNet(ctl), m_Cmd(false) { Refresh(); }
    virtual unsigned int GetClassID() { return SIMSHIPNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMSHIPNET_CLASSID || CSimHydroNet::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x100278c0
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10027a10
    virtual void Refresh();                                                 // 0x10027830
    virtual void SerializeState(CMsgStream *s);                             // 0x10027b80
};

#define SIMSUBNET_CLASSID       0x2DD7CA04

// The net side of a unit_Submarine (0x230 bytes, vftable 0x10034940): adds the depth message.
// Ctor 0x10008530 (this eax, controller ecx), ??_G 0x10008620 (this edi).
class CSimSubNet : public CSimShipNet
{
public:
    sSubDepthMsg m_Depth;                   // +0x1D8

    CSimSubNet(CSimController *ctl) : CSimShipNet(ctl), m_Depth(false) { SimNetSetup(&m_Depth, 5.0f, this); }
    virtual unsigned int GetClassID() { return SIMSUBNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMSUBNET_CLASSID || CSimShipNet::IsKindOf(id); }
    virtual void Action(float dt);                                          // 0x100287e0
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x100288d0
    virtual void Refresh();                                                 // 0x100287a0
    virtual void SerializeState(CMsgStream *s);                             // 0x10028980
};

#endif // SIM_SIMUNITNET_H
