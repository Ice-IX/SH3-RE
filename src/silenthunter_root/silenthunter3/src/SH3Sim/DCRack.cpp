// DCRack.cpp - wpn_DCRack, the depth charge rack (our file name; the runtime class name
// "wpn_DCRack" and its description are attested).  TU 9 of the map in re/archive/docs/sh3sim.md:
// 0x1000e960-0x1000f43f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a stern depth charge rack of an escort.  The ship's AI orders
// a pattern with Drop (charge type, count, depth); the rack's roll-off animation plays once per
// charge, and at the end of each cycle a depth charge object is cloned at the rack with the
// velocity and spin the animation's last keys give it plus the ship's own motion, and set to the
// ordered detonation depth (amun_DepthCharge then simulates it).  A rack with the mount value
// *m_pBoundDamage above 0.5 (by its use, the damage level) drops at most one more charge.  In multiplayer
// the master announces each pattern (message 0x975) and the clients replay it, queueing drops that
// arrive while their rack is still busy.
#include "SimAttached.h"
#include "SimUnit.h"
#include "Amun.h"
#include "../property/property.h"
#include "SimSer.h"

// The rack's net side (0x88 bytes, vftable 0x10038a40; its members are in TU 30).
class CSimDCRackNet : public CSimNetCtl
{
public:
    intptr_t m_nWaitList;                   // +0x84  the drops waiting for the rack (SSimWaitMsg)

    CSimDCRackNet(CSimController *ctl) : CSimNetCtl(ctl) { m_nWaitList = 0; }
    virtual ~CSimDCRackNet() { Refresh(); }           // 0x1002a8f0
    virtual unsigned int GetClassID();                                      // 0x10029ac0
    virtual bool IsKindOf(unsigned int id);                                 // 0x10029ad0
    virtual void Action(float dt);                                          // 0x1002aac0
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x1002aa30
    virtual int SendNetMessage(int msg, uintptr_t p1, uintptr_t p2);  // 0x1002a970
    virtual void Refresh();                                                 // 0x1002a8d0
    virtual void SerializeState(CMsgStream *s);                             // 0x1002ab20
};

#include "../Sim/DCRack.h"   // wpn_DCRack, SDCRackRec (moved there, cleanup C5)

class wpn_DCRackClass : public CRuntimeProps
{
public:
    wpn_DCRackClass();    // 0x1000ea10
    virtual unsigned int GetClassID() { return DCRACK_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new wpn_DCRack(list, (sObject *)id0);
    }
};

static wpn_DCRackClass s_DCRackClass;

// FUNCTION: SH3SIM 0x1000e960 wpn_DCRack::IsKindOf
// FUNCTION: SH3SIM 0x1000e9a0 wpn_DCRack::Clone
// FUNCTION: SH3SIM 0x1000e9d0 wpn_DCRack::GetClassID
// FUNCTION: SH3SIM 0x1000e9e0 wpn_DCRackClass::CreateInstance
// FUNCTION: SH3SIM 0x1000eb90 ??0wpn_DCRack@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1000ec40 ??_Gwpn_DCRack@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000ec60 ??0wpn_DCRack@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x1000ed40 ??1wpn_DCRack@@UAE@XZ

// FUNCTION: SH3SIM 0x1000ea10
wpn_DCRackClass::wpn_DCRackClass()
{
    ExportClass("wpn_DCRack", "wpn_DCRack Render Controller.", (RuntimeCategory)1000,
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(wpn_DCRack, m_pBarrel),
        new CListProp("ammo_storage", "The cannon's ammo storage.", (void *)offsetof(wpn_DCRack, m_pRecs), (void *)offsetof(wpn_DCRack, m_nRecs), sizeof(SDCRackRec),
            new CGroupProp("", "", 0,
                new CInstanceProp("type", "object->amun_DepthCharge", "The depth charge's type.", (void *)offsetof(SDCRackRec, m_pProto),
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)offsetof(SDCRackRec, m_nLeft), 4,0)),0),0)));
}
ENG_ASSERT_OFFSET(wpn_DCRack, m_pBarrel, 0xb0);
ENG_ASSERT_OFFSET(wpn_DCRack, m_pRecs, 0xb8);
ENG_ASSERT_OFFSET(wpn_DCRack, m_nRecs, 0xb4);
ENG_ASSERT_SIZE(SDCRackRec, 0x8);
ENG_ASSERT_OFFSET(SDCRackRec, m_pProto, 0x0);
ENG_ASSERT_OFFSET(SDCRackRec, m_nLeft, 0x4);
#include "../Stability/Stability.h"   // (after the class ctor: an include before it changes that ctor's stack slots)
// FUNCTION: SH3SIM 0x1000edc0
sRuntimeClass *wpn_DCRack::GetRuntimeClass()
{
    return &s_DCRackClass;
}

// FUNCTION: SH3SIM 0x1000edd0
void wpn_DCRack::CreateNet()
{
    new CSimDCRackNet(this);
}

#include "Hydro.h"   // unit_Ship::m_pRacks
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

void SimMulM3(float *out, SSimMat3 &m, float *v);                          // Hydro.cpp 0x10006520

// The rack object and its animation controller (shared with this one), the ship's rack list;
// the speed and spin a charge leaves the rack with, from the animation's last two keys of the
// position (0x19) and rotation (0x16) tracks, into the ship's frame.
// FUNCTION: SH3SIM 0x1000ee20
int wpn_DCRack::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    m_nRackObj = (intptr_t)target;
    sObject *o = SimFindNamed((sObject *)target, m_pBarrel);
    m_pBarrel = (char *)o;
    if (!o)
        return 1;
    if ((self = o->controllers) != 0)
        self->self = this;
    SimForAllCtls((sObject *)m_nRackObj, SimStopCtls, this, 0x12, false);
    running = false;
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nMember = (intptr_t)this;
    m_List.Link((sAutoList **)&((unit_Ship *)m_Link.m_pTarget)->m_pRacks);
    float *v = m_vReleaseVel;
    v[0] = v[1] = v[2] = 0;
    float *w = m_vReleaseSpin;
    w[0] = w[1] = w[2] = 0;
    sTransform3DController *a = (sTransform3DController *)self;   // the barrel's animation (class 0x17)
    if (a) {
        sKeyController *k = (sKeyController *)((sRuntimeInstance *)a->controllers)->FindByID(0, 0x19, 0);   // its position track
        if (k) {
#define KN (k->keyCount)                // the track's key count, re-read at each use
#define KT (k->keyTimes)                // its key times
            float d = STAB_SEL(KN >= 2 ? KT[KN - 1] - KT[KN - 2] : 0.0f, KT[KN - 1] - KT[KN - 2]);   // SIM-115: a track with fewer than 2 keys
            m_fKeyInterval = d;
            if (d != 0) {
                float *p = (float *)k->keyValues + 3 * (KN - 1);
                float *q = (float *)k->keyValues + 3 * (KN - 2);
                v[0] = p[0] - q[0];
                v[1] = p[1] - q[1];
                v[2] = p[2] - q[2];
                float inv = 1.0f / d;
                v[0] *= inv;
                v[1] *= inv;
                v[2] *= inv;
                SimMulM3(v, *(SSimMat3 *)a->pivot.m, v);
                SimMulM3(v, *(SSimMat3 *)a->post.m, v);
            }
        }
        k = (sKeyController *)((sRuntimeInstance *)a->controllers)->FindByID(0, 0x16, 0);   // its rotation track
        if (k) {
            float dt = STAB_SEL(KN >= 2 ? KT[KN - 1] - KT[KN - 2] : 0.0f, KT[KN - 1] - KT[KN - 2]);   // SIM-115
            if (dt != 0) {
                Quat *r = (Quat *)k->keyValues;
                Quat c = r[KN - 2];
                c.x *= -1.0f;
                c.y *= -1.0f;
                c.z *= -1.0f;
                QuatProduct(c, r[KN - 1], c);
                QuatToVersorAngle(c, c);
                double s = c.w / dt;
                w[0] = (float)(c.x * s);
                w[1] = (float)(c.y * s);
                w[2] = (float)(c.z * s);
                SimMulM3(w, *(SSimMat3 *)a->pivot.m, w);
                SimMulM3(w, *(SSimMat3 *)a->post.m, w);
            }
        }
    }
    return 0;
}

#undef KN
#undef KT

bool SimNetMaster(CSimController *c);                                       // Cannon.cpp 0x1000c0b0

// Start a drop of n charges (clamped to the record's stock) of record rec, set to detonate at
// depth (at least 20); not while the rack is under water (its height below 0) or the master's
// mount is damaged.  The rack animation runs and the master tells the net.
#include "SimModHooks.h"   // the mod API's weapon events (WP4; nothing without the API)
// FUNCTION: SH3SIM 0x1000f0c0
void wpn_DCRack::Drop(int rec, int n, float depth)
{
    if (((sObject *)target)->world.t[1] < 0)
        return;
    if (m_bMaster && *m_pBoundDamage > 0.5f)
        return;
    if (rec < 0 || rec >= m_nRecs)
        return;
    if (running)
        Update(0);
    *(int *)&m_fDropRec = rec;
    int max = m_pRecs[rec].m_nLeft;
    if (n < 0)
        n = 0;
    else if (n > max)
        n = max;
    *(int *)&m_fChargesLeft = n;
    if (SH3MOD_DLL_LISTENING(SH3EV_WEAPON_FIRED))
        SimModWeaponFired(SH3WK_DEPTH_CHARGE_RACK, (CSimUnitBase *)m_Link.m_pTarget, n, max);
    m_fDepth = depth > 20.0f ? depth : 20.0f;
    if (n && !(self && self->running)) {
        SimForAllCtls((sObject *)m_nRackObj, SimRunCtls, this, 0x12, false);
        if (SimNetMaster(this))
            m_pNet->Message(0x975, 0, 0);
    }
}
// Each step drops one charge of the record (m_fDropRec its index, m_fChargesLeft the charges left, both ints): a
// copy of its object at the rack, with the rack object under it, its tumble (m_vReleaseSpin) and speed
// (m_vReleaseVel) turned into the rack's parent frame plus the boat's point velocity; then the rack
// animation runs again.  Nothing to drop: the rack's controllers stop.
// FUNCTION: SH3SIM 0x1000f1d0
void wpn_DCRack::Update(float dt)
{
    if (!*(int *)&m_fChargesLeft) {
        SimForAllCtls((sObject *)m_nRackObj, SimStopCtls, this, 0x12, false);
        running = false;
        return;
    }
    if (!((sController *)m_Link.m_pTarget)->target)
        return;
    SDCRackRec *r = &m_pRecs[*(int *)&m_fDropRec];
    sObject *proto = r->m_pProto;
    if (proto) {
        r->m_nLeft--;
        CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
        sObject *parent = ((sObject *)u->target)->parent;
        sObject *o = (sObject *)proto->Clone();
        o->RecCloneSubHierarchy(proto);
        o->ChangeParent(parent, false);
        o->UpdateMatrix(1);
        o->local = ((sObject *)m_pBarrel)->world;
        o->local.flag = true;
        sObject *a = (sObject *)m_pBarrel;
        sObject *c;
        if (!a)
            c = 0;
        else {
            c = (sObject *)a->Clone();
            c->RecCloneSubHierarchy(a);
            c->ChangeParent(o, false);
            c->UpdateMatrix(1);
        }
        sRefTarget::DeleteList((sRefTarget **)&c->controllers);
        c->local.Init(true, true);
        o->UpdateMatrix(1);
        amun_DepthCharge *dc = (amun_DepthCharge *)SimFindCtl(o, 0x30022BA9, 0); STAB_DO(if (!dc) goto stab_nodc)   // SIM-115: a charge object without its controller
        SimMulM3(dc->m_vSpin, *(SSimMat3 *)&((sObject *)m_pBarrel)->parent->world, m_vReleaseSpin);
        float *vel = dc->m_vVel;
        SimMulM3(vel, *(SSimMat3 *)&((sObject *)m_pBarrel)->parent->world, m_vReleaseVel);
        float v[3];
        v[0] = o->local.t[0] * 10.0f;
        v[1] = o->local.t[1] * 10.0f;
        v[2] = o->local.t[2] * 10.0f;
        VectorInverseTransform(*(float (*)[3])v, u->m_Frame.T(), *(float (*)[3])v);
        u->GetPointVelocity(v, v);
        vel[0] += v[0] * 0.1f;
        vel[1] += v[1] * 0.1f;
        vel[2] += v[2] * 0.1f;
        dc->m_fDetonateDepth = m_fDepth;
        dc->m_Link.Set(m_Link.m_pTarget);
        dc->m_bMaster = m_bMaster;
        if (SH3MOD_DLL_LISTENING(SH3EV_ROUND_LAUNCHED))
            SimModRoundLaunched(SH3WK_DEPTH_CHARGE_RACK, dc, u);
    }
    STAB_DO(stab_nodc:) if (*m_pBoundDamage > 0.5f)   // SIM-115
        *(int *)&m_fChargesLeft = 1;
    running = --*(int *)&m_fChargesLeft == 0;
    if (!running && m_bMaster && m_pNet)
        m_pNet->Message(0x975, 0, 0);
    if (self) {
        self->Reset();
        self->Action(dt);
    }
}

// ---------------------------------------------------------------- CSimDCRackNet
// Its members are TU 30's (SimNet.cpp range 0x10029ac0-0x10029aff, 0x1002a8d0-0x1002ad8f); written
// here, where the class is declared.  m_nWaitList is the head of a list of received
// drops that wait for the rack (SSimAutoList records, m_nMsg the message).

// SimSerIntI: Sim/SimSer.h.

// SSimAutoList put into a list at once.
struct SSimWaitMsg : public sAutoList
{
    intptr_t m_nMsg;
    SSimWaitMsg(sAutoList **l, CSimMsg *m) : sAutoList(l) { m_nMsg = (intptr_t)m; }
};

// The compiler-generated members: the ??_G calls the dtor, which empties the wait list (Refresh's loop)
// before the bases' dtors (with an implicit dtor the waiting records leaked, still linked in the freed
// object's list); the three adjustor thunks of the bases at +0x40 / +0x44 / +0x7C.
// FUNCTION: SH3SIM 0x1002a8b0 ??_GCSimDCRackNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1002a8f0 ??1CSimDCRackNet@@UAE@XZ
// FUNCTION: SH3SIM 0x1002cd60 ??_ECSimDCRackNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1002cd70 ??_ECSimDCRackNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1002cd80 ??_ECSimDCRackNet@@WHM@AEPAXI@Z

// FUNCTION: SH3SIM 0x10029ac0
unsigned int CSimDCRackNet::GetClassID()
{
    return 0x2DD7CB04;
}

// FUNCTION: SH3SIM 0x10029ad0
bool CSimDCRackNet::IsKindOf(unsigned int id)
{
    return id == 0x2DD7CB04 || CSimNetCtl::IsKindOf(id);
}

// FUNCTION: SH3SIM 0x1002a8d0
void CSimDCRackNet::Refresh()
{
    while (m_nWaitList)
        delete (SSimAutoList *)m_nWaitList;
}

// FUNCTION: SH3SIM 0x1002a970
int CSimDCRackNet::SendNetMessage(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == 0x975) {
        wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
        sDCRackFireMsg *m = new sDCRackFireMsg(false);
        m->m_nRec = *(bool *)&r->m_fDropRec;
        m->m_nDepth = *(int *)&r->m_fDepth;
        SSimID id = m_ID;
        m->m_To.id = id.id;
        m->m_To.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x1002aa30
int CSimDCRackNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x975) {
        wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
        if (!*(int *)&r->m_fChargesLeft) {
            r->Drop(*(signed char *)&((sDCRackFireMsg *)msg)->m_nRec, 1, *(float *)&((sDCRackFireMsg *)msg)->m_nDepth);
            return 1;
        }
        msg->m_bStatic = true;
        new SSimWaitMsg((sAutoList **)&m_nWaitList, msg);
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x1002aac0
void CSimDCRackNet::Action(float)
{
    wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
    if (!r->m_bMaster && m_nWaitList && !*(int *)&r->m_fChargesLeft) {
        CSimMsg *msg = (CSimMsg *)((SSimAutoList *)m_nWaitList)->m_nMember;
        OnNetMessage(msg);
        if (m_nWaitList)
            delete (SSimAutoList *)m_nWaitList;
        if (msg)
            delete msg;
    }
}

// FUNCTION: SH3SIM 0x1002ab20
void CSimDCRackNet::SerializeState(CMsgStream *s)
{
    wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
    for (int i = 0; i < r->m_nRecs; i++)
        SimSerIntI(s, &r->m_pRecs[i].m_nLeft);
    SimSerIntI(s, &r->m_fDepth);
    SimSerIntI(s, &r->m_fChargesLeft);
    SimSerIntI(s, &r->m_fDropRec); STAB_DO(if (!s->writing && (*(int *)&r->m_fDropRec < 0 || *(int *)&r->m_fDropRec >= r->m_nRecs)) { *(int *)&r->m_fDropRec = 0; if (!r->m_nRecs) *(int *)&r->m_fChargesLeft = 0; })   // SIM-107: record index from the stream
}
