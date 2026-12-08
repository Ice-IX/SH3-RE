// BoldsLauncher.cpp - wpn_BoldsLauncher, the submarine's decoy ("bold") launcher (FITTED file
// name; the runtime class name "wpn_BoldsLauncher", its description and the property names are
// attested).  TU 7 of the map in re/docs/sh3sim.md: 0x1000bac0-0x1000c0af.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the U-boat's decoy ejector.  It attaches itself to the
// submarine (unit_Submarine + 0x498 points to it) and holds a stopped Bold object as a template.
// Each Fire ejects one decoy: an eject effect, a copy of the template released into the world with
// the boat's velocity at that point plus "eject_speed" (m/s) along the ejector axis, its contact
// record copying two fields of the submarine's (+0x4C, +0x5C; by their place, side/identity
// information, not identified).  The last decoy is the template itself.  "bolds_count" is the
// supply (default 10).
#include "SimAttached.h"
#include "SimUnit.h"
#include "Amun.h"
#include "../property/property.h"

#define BOLDSLAUNCHER_CLASSID   0x779778B3
#define SIMBOLDSNET_CLASSID     0xADA53BE3
#define SUBMARINE_CLASSID       0x2E7A6593

// The launcher's net side (0x84 bytes, vftable 0x10034ef8; members in TU 30).
class CSimBoldsNet : public CSimNetCtl
{
public:
    CSimBoldsNet(CSimController *ctl) : CSimNetCtl(ctl) {}
    virtual unsigned int GetClassID() { return SIMBOLDSNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMBOLDSNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Action(float) {}
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x1002ccd0
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x1002cc30
    virtual void SerializeState(CMsgStream *s);                            // 0x1002cd10
};

// vftable 0x10034f40 (27 slots), 0xbc bytes.
class wpn_BoldsLauncher : public CSimAttached
{
public:
    sObject *m_pSub;                        // +0xAC  the submarine's object
    int      m_nBolds;                      // +0xB0  "bolds_count"
    float    m_fSpeed;                      // +0xB4  "eject_speed"
    sObject *m_pEffect;                     // +0xB8  "eject_effect"

    __declspec(noinline) wpn_BoldsLauncher(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_pSub = 0;
        m_pEffect = 0;
        m_nBolds = 10;
        m_fSpeed = 5.0f;
    }
    wpn_BoldsLauncher(wpn_BoldsLauncher &other) : CSimAttached(other)
    {
        m_pSub = other.m_pSub;
        m_nBolds = other.m_nBolds;
        m_fSpeed = other.m_fSpeed;
        m_pEffect = other.m_pEffect;
    }
    virtual unsigned int GetClassID() { return BOLDSLAUNCHER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BOLDSLAUNCHER_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_BoldsLauncher(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000bd70
    virtual int Init();                                                    // 0x1000c010
    virtual void CreateNet();                                              // 0x1000bd80
    virtual int Fire();                                                  // 26 0x1000bdc0
};

class wpn_BoldsLauncherClass : public CRuntimeProps
{
public:
    wpn_BoldsLauncherClass()
    {
        ExportClass("wpn_BoldsLauncher", "wpn_BoldsLauncherSys Render Controller.", (RuntimeCategory)1000,
            new CCopyProp("bolds_count", "int", "The number of available bolds.", (void *)offsetof(wpn_BoldsLauncher, m_nBolds), 4,
            new CCopyProp("eject_speed", "float", "The bold's eject speed [m/s].", (void *)offsetof(wpn_BoldsLauncher, m_fSpeed), 4,
            new CInstanceProp("eject_effect", "object", "The bold's eject effect.", (void *)offsetof(wpn_BoldsLauncher, m_pEffect),
                (sRuntimeInstance **)sObject::globallist, 0, 0, 0))));
    }
    virtual unsigned int GetClassID() { return BOLDSLAUNCHER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new wpn_BoldsLauncher(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(wpn_BoldsLauncher, m_nBolds, 0xb0);
ENG_ASSERT_OFFSET(wpn_BoldsLauncher, m_fSpeed, 0xb4);
ENG_ASSERT_OFFSET(wpn_BoldsLauncher, m_pEffect, 0xb8);

static wpn_BoldsLauncherClass s_BoldsLauncherClass;

// FUNCTION: SH3SIM 0x1000bac0 CSimBoldsNet::GetClassID
// FUNCTION: SH3SIM 0x1000bad0 CSimBoldsNet::IsKindOf
// FUNCTION: SH3SIM 0x1000bb00 wpn_BoldsLauncher::IsKindOf
// FUNCTION: SH3SIM 0x1000bb40 wpn_BoldsLauncher::Clone
// FUNCTION: SH3SIM 0x1000bbb0 wpn_BoldsLauncher::GetClassID
// FUNCTION: SH3SIM 0x1000bbc0 wpn_BoldsLauncherClass::CreateInstance
// FUNCTION: SH3SIM 0x1000bbf0 ??0wpn_BoldsLauncherClass@@QAE@XZ
// FUNCTION: SH3SIM 0x1000bcf0 ??_GCInstanceProp@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000bd10 ??0wpn_BoldsLauncher@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z

// FUNCTION: SH3SIM 0x1000bd70
sRuntimeClass *wpn_BoldsLauncher::GetRuntimeClass()
{
    return &s_BoldsLauncherClass;
}

// FUNCTION: SH3SIM 0x1000bd80
void wpn_BoldsLauncher::CreateNet()
{
    new CSimBoldsNet(this);
}

// Eject one Bold: the eject effect and a copy of the launcher's Bold object at its place (the
// last one itself), released into the world with the boat's point velocity plus the eject
// speed along its axis.
// FUNCTION: SH3SIM 0x1000bdc0
int wpn_BoldsLauncher::Fire()
{
    if (!m_pSub)
        return 1;
    if (m_pEffect) {
        sObject *e = SimSpawn(m_pEffect, m_pSub->parent, 0);
        e->local = m_pSub->local;
        e->local.flag = true;
        e->Action(0);
    }
    sObject *b = m_pSub;
    if (--m_nBolds <= 0)
        m_pSub = 0;
    else {
        if (b)
            b = SimSpawn(b, b->parent, 0);
        b->local = m_pSub->local;
        b->local.flag = true;
        if (m_pNet)
            m_pNet->Send(b, true, false);
    }
    b->ChangeParent(((sObject *)target)->parent, true);
    SimForAllCtls(b, SimResetCtls, 0, 0, true);
    CSimUnitBase *bold = (CSimUnitBase *)SimFindCtl(b, 0x4F976C43, 0);
    if (m_bMaster && m_pNet)
        m_pNet->Message(0x97B, (unsigned int)bold, 0);
    b->Action(0);
    if (bold) {
        CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
        float v[3];
        VectorInverseTransform(v, u->m_Frame.T(), *(float (*)[3])bold->m_Frame.t);
        u->GetPointVelocity(v, v);
        float s = m_fSpeed;
        float ax[3] = { bold->m_Frame.r.m[0][2], bold->m_Frame.r.m[1][2], bold->m_Frame.r.m[2][2] };   // FITTED (the Bold's axis as a local copy)
        v[0] += ax[0] * s;
        v[1] += ax[1] * s;
        v[2] += ax[2] * s;
        double m = *(float *)((char *)bold + 0x17C);          // obj_Hydro's mass
        bold->m_vP[0] = m * v[0];
        bold->m_vP[1] = m * v[1];
        bold->m_vP[2] = m * v[2];
        *(int *)(*(char **)((char *)bold + 0x130) + 0x4C) = *(int *)(*(char **)((char *)u + 0x130) + 0x4C);
        *(int *)(*(char **)((char *)bold + 0x130) + 0x5C) = *(int *)(*(char **)((char *)u + 0x130) + 0x5C);
    }
    return 0;
}

// FUNCTION: SH3SIM 0x1000c010
int wpn_BoldsLauncher::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    m_pSub = (sObject *)target;
    CSimController *sub = (CSimController *)FindController(0, SUBMARINE_CLASSID, 0);
    if (!sub)
        return 1;
    m_ppSelf = (CSimAttached **)((char *)sub + 0x498);
    if (m_ppSelf)
        *m_ppSelf = this;
    Remove();
    Link((sAutoList **)&((sObject *)sub->target)->subObjects);
    Assign(sub->target, 0, 0);
    SimForAllCtls(m_pSub, SimStopCtls, 0, 0, true);
    return 0;
}

// ---------------------------------------------------------------- CSimBoldsNet
// Its members are TU 30's (SimNet.cpp range 0x1002cc30-0x1002cd5f); written here, where the class
// is declared (FITTED placement).
bool SimWriteInt(CMsgStream *s, unsigned int x);                        // 0x100255b0 (SimNetEx.cpp)

// FUNCTION: SH3SIM 0x1002cc30
int CSimBoldsNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x97B) {
        sBoldFireMsg *m = new sBoldFireMsg(false);
        SSimID id = m_ID;
        SIDNet &to = m->m_To;
        to.id = id.id;
        to.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x1002ccd0
int CSimBoldsNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x97B) {
        ((wpn_BoldsLauncher *)m_pCtl)->Fire();
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x1002cd10
void CSimBoldsNet::SerializeState(CMsgStream *s)
{
    wpn_BoldsLauncher *l = (wpn_BoldsLauncher *)m_pCtl;
    int *n = &l->m_nBolds;
    if (s->writing)
        SimWriteInt(s, *n);
    else
        SimReadInt(s, n);
    if (!s->writing && !*n)
        l->m_pSub = 0;
}
