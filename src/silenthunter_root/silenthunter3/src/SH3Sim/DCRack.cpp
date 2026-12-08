// DCRack.cpp - wpn_DCRack, the depth charge rack (our file name; the runtime class name
// "wpn_DCRack" and its description are attested).  TU 9 of the map in re/docs/sh3sim.md:
// 0x1000e960-0x1000f43f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a stern depth charge rack of an escort.  The ship's AI orders
// a pattern with Drop (charge type, count, depth); the rack's roll-off animation plays once per
// charge, and at the end of each cycle a depth charge object is cloned at the rack with the
// velocity and spin the animation's last keys give it plus the ship's own motion, and set to the
// ordered detonation depth (amun_DepthCharge then simulates it).  A rack with the mount value
// *m_pA4 above 0.5 (by its use, the damage level) drops at most one more charge.  In multiplayer
// the master announces each pattern (message 0x975) and the clients replay it, queueing drops that
// arrive while their rack is still busy.
#include "SimAttached.h"
#include "SimUnit.h"
#include "Amun.h"
#include "../property/property.h"
#include "SimSer.h"

#define DCRACK_CLASSID          0x36C9E4E5

// The rack's net side (0x88 bytes, vftable 0x10038a40; its members are in TU 30).
class CSimDCRackNet : public CSimNetCtl
{
public:
    int m_n84;                              // +0x84

    CSimDCRackNet(CSimController *ctl) : CSimNetCtl(ctl) { m_n84 = 0; }
    __declspec(noinline) virtual ~CSimDCRackNet() { Refresh(); }           // 0x1002a8f0 (this edi; FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID();                                      // 0x10029ac0
    virtual bool IsKindOf(unsigned int id);                                 // 0x10029ad0
    virtual void Action(float dt);                                          // 0x1002aac0
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x1002aa30
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x1002a970
    virtual void Refresh();                                                 // 0x1002a8d0
    virtual void SerializeState(CMsgStream *s);                             // 0x1002ab20
};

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
    SSimAutoList m_List;                    // +0xE4  in the ship's list of racks (unit + 0x330)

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

class wpn_DCRackClass : public CRuntimeProps
{
public:
    __declspec(noinline) wpn_DCRackClass();    // 0x1000ea10 (FITTED noinline: out of line in the original)
    virtual unsigned int GetClassID() { return DCRACK_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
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
        new CAllocStrProp("Barrel", "Visual barrel object.", (char **)offsetof(wpn_DCRack, m_pB0),
        new CListProp("ammo_storage", "The cannon's ammo storage.", (void *)offsetof(wpn_DCRack, m_pRecs), (void *)offsetof(wpn_DCRack, m_nRecs), 8,
            new CGroupProp("", "", 0,
                new CInstanceProp("type", "object->amun_DepthCharge", "The depth charge's type.", 0,
                    (sRuntimeInstance **)sObject::globallist, 0, 0,
                new CCopyProp("amount", "int", "The shells amount of this type", (void *)0x4, 4,0)),0),0)));
}
ENG_ASSERT_OFFSET(wpn_DCRack, m_pB0, 0xb0);
ENG_ASSERT_OFFSET(wpn_DCRack, m_pRecs, 0xb8);
ENG_ASSERT_OFFSET(wpn_DCRack, m_nRecs, 0xb4);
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

// SimFindByName behind the original's inline null tests (our name, as Cannon.cpp).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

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
    m_nAC = (int)target;
    sObject *o = SimFindNamed((sObject *)target, m_pB0);
    m_pB0 = (char *)o;
    if (!o)
        return 1;
    if ((self = o->controllers) != 0)
        self->self = this;
    SimForAllCtls((sObject *)m_nAC, SimStopCtls, this, 0x12, false);
    running = false;
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    m_List.m_nC = (int)this;
    m_List.Link((sAutoList **)((char *)m_Link.m_pTarget + 0x330));
    float *v = m_vC0;   // FITTED (the original addresses both vectors through registers)
    v[0] = v[1] = v[2] = 0;
    float *w = m_vCC;   // FITTED
    w[0] = w[1] = w[2] = 0;
    sController *a = self;
    if (a) {
        char *k = (char *)((sRuntimeInstance *)a->controllers)->FindByID(0, 0x19, 0);
        if (k) {
#define KN (*(int *)(k + 0x4C))         // our view: the track's key count, re-read at each use
#define KT (*(float **)(k + 0x50))      // our view: its key times
            float d = STAB_SEL(KN >= 2 ? KT[KN - 1] - KT[KN - 2] : 0.0f, KT[KN - 1] - KT[KN - 2]);   // SIM-115: a track with fewer than 2 keys
            m_fD8 = d;
            if (d != 0) {
                float *p = *(float **)(k + 0x54) + 3 * (KN - 1);
                float *q = *(float **)(k + 0x54) + 3 * (KN - 2);
                v[0] = p[0] - q[0];
                v[1] = p[1] - q[1];
                v[2] = p[2] - q[2];
                float inv = 1.0f / d;
                v[0] *= inv;
                v[1] *= inv;
                v[2] *= inv;
                SimMulM3(v, *(SSimMat3 *)((char *)a + 0x90), v);
                SimMulM3(v, *(SSimMat3 *)((char *)a + 0xC4), v);
            }
        }
        k = (char *)((sRuntimeInstance *)a->controllers)->FindByID(0, 0x16, 0);
        if (k) {
            float dt = STAB_SEL(KN >= 2 ? KT[KN - 1] - KT[KN - 2] : 0.0f, KT[KN - 1] - KT[KN - 2]);   // SIM-115
            if (dt != 0) {
                Quat *r = *(Quat **)(k + 0x54);
                Quat c = r[KN - 2];
                c.x *= -1.0f;
                c.y *= -1.0f;
                c.z *= -1.0f;
                QuatProduct(c, r[KN - 1], c);
                QuatToVersorAngle(c, c);
                double s = c.w / dt;
                w[0] = c.x * s;
                w[1] = c.y * s;
                w[2] = c.z * s;
                SimMulM3(w, *(SSimMat3 *)((char *)a + 0x90), w);
                SimMulM3(w, *(SSimMat3 *)((char *)a + 0xC4), w);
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
// FUNCTION: SH3SIM 0x1000f0c0
void wpn_DCRack::Drop(int rec, int n, float depth)
{
    if (((sObject *)target)->world.t[1] < 0)
        return;
    if (m_bMaster && *m_pA4 > 0.5f)
        return;
    if (rec < 0 || rec >= m_nRecs)
        return;
    if (running)
        Update(0);
    *(int *)&m_fE0 = rec;
    int max = m_pRecs[rec].m_n4;
    if (n < 0)
        n = 0;
    else if (n > max)
        n = max;
    *(int *)&m_fDC = n;
    m_fBC = depth > 20.0f ? depth : 20.0f;
    if (n && !(self && self->running)) {
        SimForAllCtls((sObject *)m_nAC, SimRunCtls, this, 0x12, false);
        if (SimNetMaster(this))
            m_pNet->Message(0x975, 0, 0);
    }
}
// Each step drops one charge of the record (m_fE0 its index, m_fDC the charges left, both ints): a
// copy of its object at the rack, with the rack object under it, its tumble (m_vCC) and speed
// (m_vC0) turned into the rack's parent frame plus the boat's point velocity; then the rack
// animation runs again.  Nothing to drop: the rack's controllers stop.
// FUNCTION: SH3SIM 0x1000f1d0
void wpn_DCRack::Update(float dt)
{
    if (!*(int *)&m_fDC) {
        SimForAllCtls((sObject *)m_nAC, SimStopCtls, this, 0x12, false);
        running = false;
        return;
    }
    if (!((sController *)m_Link.m_pTarget)->target)
        return;
    SDCRackRec *r = &m_pRecs[*(int *)&m_fE0];
    sObject *proto = (sObject *)r->m_n0;
    if (proto) {
        r->m_n4--;
        CSimUnitBase *u = (CSimUnitBase *)m_Link.m_pTarget;
        sObject *parent = ((sObject *)u->target)->parent;
        sObject *o = (sObject *)proto->Clone();
        o->RecCloneSubHierarchy(proto);
        o->ChangeParent(parent, false);
        o->UpdateMatrix(1);
        o->local = ((sObject *)m_pB0)->world;
        o->local.flag = true;
        sObject *a = (sObject *)m_pB0;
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
        SimMulM3(dc->m_vE0, *(SSimMat3 *)&((sObject *)m_pB0)->parent->world, m_vCC);
        float *vel = dc->m_vVel;   // FITTED
        SimMulM3(vel, *(SSimMat3 *)&((sObject *)m_pB0)->parent->world, m_vC0);
        float v[3];
        v[0] = o->local.t[0] * 10.0f;
        v[1] = o->local.t[1] * 10.0f;
        v[2] = o->local.t[2] * 10.0f;
        VectorInverseTransform(*(float (*)[3])v, u->m_Frame.T(), *(float (*)[3])v);
        u->GetPointVelocity(v, v);
        vel[0] += v[0] * 0.1f;
        vel[1] += v[1] * 0.1f;
        vel[2] += v[2] * 0.1f;
        dc->m_fDetonateDepth = m_fBC;
        dc->m_Link.Set(m_Link.m_pTarget);
        dc->m_bMaster = m_bMaster;
    }
    STAB_DO(stab_nodc:) if (*m_pA4 > 0.5f)   // SIM-115
        *(int *)&m_fDC = 1;
    running = --*(int *)&m_fDC == 0;
    if (!running && m_bMaster && m_pNet)
        m_pNet->Message(0x975, 0, 0);
    if (self) {
        self->Reset();
        self->Action(dt);
    }
}

// ---------------------------------------------------------------- CSimDCRackNet
// Its members are TU 30's (SimNet.cpp range 0x10029ac0-0x10029aff, 0x1002a8d0-0x1002ad8f); written
// here, where the class is declared (FITTED placement).  m_n84 is the head of a list of received
// drops that wait for the rack (SSimAutoList records, m_nC the message).

// SimSerIntI: Sim/SimSer.h.

// SSimAutoList put into a list at once.   // FITTED
struct SSimWaitMsg : public sAutoList
{
    int m_nC;
    SSimWaitMsg(sAutoList **l, CSimMsg *m) : sAutoList(l) { m_nC = (int)m; }
};

// The compiler-generated members (in TU 30's range in the original, emitted here in our link):
// the ??_G calls the out-of-line dtor (this edi), which empties the wait list (Refresh's loop)
// before the bases' dtors (p10 found the ??_G unbound; with the implicit dtor ours was the folded
// CSimNetCtl one and leaked the waiting records, still linked in the freed object's list); the
// three adjustor thunks of the bases at +0x40 / +0x44 / +0x7C.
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
    while (m_n84)
        delete (SSimAutoList *)m_n84;
}

// FUNCTION: SH3SIM 0x1002a970
int CSimDCRackNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x975) {
        wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
        sDCRackFireMsg *m = new sDCRackFireMsg(false);
        m->m_b38 = *(bool *)&r->m_fE0;
        m->m_n3C = *(int *)&r->m_fBC;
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
        if (!*(int *)&r->m_fDC) {
            r->Drop(*(signed char *)&((sDCRackFireMsg *)msg)->m_b38, 1, *(float *)&((sDCRackFireMsg *)msg)->m_n3C);
            return 1;
        }
        *((unsigned char *)msg + 8) = 1;
        new SSimWaitMsg((sAutoList **)&m_n84, msg);
        return 1;
    }
    return CSimNetCtl::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x1002aac0
void CSimDCRackNet::Action(float)
{
    wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
    if (!r->m_bMaster && m_n84 && !*(int *)&r->m_fDC) {
        CSimMsg *msg = (CSimMsg *)((SSimAutoList *)m_n84)->m_nC;
        OnNetMessage(msg);
        if (m_n84)
            delete (SSimAutoList *)m_n84;
        if (msg)
            delete msg;
    }
}

// FUNCTION: SH3SIM 0x1002ab20
void CSimDCRackNet::SerializeState(CMsgStream *s)
{
    wpn_DCRack *r = (wpn_DCRack *)m_pCtl;
    for (int i = 0; i < r->m_nRecs; i++)
        SimSerIntI(s, &r->m_pRecs[i].m_n4);
    SimSerIntI(s, &r->m_fBC);
    SimSerIntI(s, &r->m_fDC);
    SimSerIntI(s, &r->m_fE0); STAB_DO(if (!s->writing && (*(int *)&r->m_fE0 < 0 || *(int *)&r->m_fE0 >= r->m_nRecs)) { *(int *)&r->m_fE0 = 0; if (!r->m_nRecs) *(int *)&r->m_fDC = 0; })   // SIM-107: record index from the stream
}
