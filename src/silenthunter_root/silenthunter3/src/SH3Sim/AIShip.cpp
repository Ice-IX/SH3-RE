// AIShip.cpp - cmdr_AIShip, the ship AI commander (FITTED file name; the runtime class name
// "cmdr_AIShip" and its description are attested).  TU 19 of the map in re/docs/sh3sim.md:
// about 0x10018f60-0x1001ddbf (the class ctor 0x10019340 is the anchor).  Member names FITTED
// (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI captain of a surface ship (merchant or warship).  On top
// of cmdr_AIFight's detection and gunnery it:
// - steers: the group's waypoints, or a station in the formation (the offset to the leader kept
//   in the leader's heading frame), or the current order of its order list (go to, hold/search,
//   turn away, wait, zigzag, follow, station, attack), plus collision and shallow-water avoidance
//   (vf38);
// - spots incoming torpedoes (vf30): the "noise sources" it scans are the running torpedoes
//   (CSimController::s_p44984, filled by amun_Torpedo::Init) of types 0, 1 and 7 (the T_I family,
//   by the type enum; presumably because of their visible wake), within the visibility range
//   clamped to 10-600 m; a spotted torpedo makes the ship evade and, if it has no contact yet,
//   gives a rough contact 1.5-2.5 km away on the bearing of the torpedo;
// - reacts to being attacked by an unseen unit (a contact towards the attacker; at night its guns
//   may fire at once);
// - organises anti-submarine work: a new submarine contact makes the formation leader form hunt
//   or search groups of the free escorts (CAIShipGroup; roles drawn at random), and the members
//   run attack runs with depth charge racks, K-guns and hedgehogs (SimAIShipAttack), star shells
//   at night;
// - watches its own damage and flooding (vf39): the first damage breaks a ship out of its
//   formation; 80% damage or a list past 60 degrees makes the commander leave the ship (the AI
//   stops controlling it).
// The detailed rules and constants are at each function below.
#include "AICmdr.h"
#include "SimUnit.h"
#include "SimMath.h"
#include <math.h>
#include "../Stability/Stability.h"
STAB_SWITCH(FixAswWaitAndListen, 0)
STAB_SWITCH(FixAIAfterLoad, 1)            // AI-01
extern float g_fSimNullRef;               // 0x10045990 (Torpedo.cpp)

// unit_Ship's engine record (+0x320): +0x04 the owner (+0x18 its maximum speed).   // FITTED view
struct SShipRecView { int m_n0; char *m_pOwner; };

// unit_Ship's slot 41 (stop: speed and course order).   // FITTED view
class CSimShipView : public CSimUnit
{
public:
    virtual void vf40();
    virtual void Stop(float speed, int course);                            // 41 (the throttle)
};

// A group of ships on one task (cmdr_AIShip +0x160 owns them, +0x164 is the one this ship
// follows): its kind (2..4), a timer, a link, the group's contact and its members (the followers'
// +0x150 entries).  0x108 bytes, vftable 0x10036c20.   // FITTED name and member names
class CAIShipGroup : public sAutoList
{
public:
    int           m_nType;                  // +0x0C  0 none
    float         m_fTime;                  // +0x10  3600 s
    CSimLink      m_Link;                   // +0x14
    CAIPoint      m_Point;                  // +0x58  the group's contact
    float         m_f100;                   // +0x100 the time since the contact was last refreshed
    SSimAutoList *m_pMembers;               // +0x104

    CAIShipGroup(sAutoList **list) : sAutoList(list), m_Point(0)
    {
        m_nType = 0;
        m_fTime = 3600.0f;
        m_f100 = 0;
        m_pMembers = 0;
    }
    virtual ~CAIShipGroup() { Clear(); }
    __declspec(noinline) void Clear();      // 0x10019080 (this esi; FITTED noinline)
    void Merge(CAIPoint *p);                // 0x10019130 (this on the stack, p eax)
    bool Update(float dt);                  // 0x10019210 (this ebx)
};

// The orders of a ship (cmdr_AIShip +0x14C, run in order by vf37/vf38): 1 go to a position, 2 hold
// a position (search), 3 turn away, 4 wait, 5 zigzag.  Their dtors are trivial (??_G 0x10019320,
// the ICF survivor of the SSimAutoList family).   // FITTED names
class CAIShipOrder : public sAutoList
{
public:
    int    m_nType;                         // +0x0C
    CAIShipOrder() : sAutoList(0) {}
};

class CAIShipTurn : public CAIShipOrder     // 0x14 bytes, vftable 0x10036c48
{
public:
    float  m_f10;                           // +0x10  the turn (signed)
    CAIShipTurn() { m_nType = 3; m_f10 = 0; }
};

class CAIShipWait : public CAIShipOrder     // 0x14 bytes, vftable 0x10036c34
{
public:
    float  m_f10;                           // +0x10  seconds
    CAIShipWait() { m_nType = 4; m_f10 = 600.0f; }
};

class CAIShipZig : public CAIShipOrder      // 0x1c bytes, vftable 0x10036c0c
{
public:
    float  m_f10, m_f14, m_f18;             // +0x10  side, speed, time
    CAIShipZig() { m_nType = 5; m_f10 = 1.0f; m_f14 = 4.634994f; m_f18 = 900.0f; }
};

class CAIShipPosBase : public CAIShipOrder
{
public:
    float  m_f10, m_f14, m_f18;             // +0x10  a position
    bool   m_b1C;                           // +0x1C
    CAIShipPosBase() { m_f10 = m_f14 = m_f18 = 0; m_b1C = false; }
};

class CAIShipPos : public CAIShipPosBase    // 0x20 bytes, vftable 0x10036d60
{
public:
    CAIShipPos() { m_nType = 2; }
};

class CAIShipGo : public CAIShipPosBase     // 0x2c bytes, vftable 0x10036d74
{
public:
    float  m_f20;                           // +0x20  300
    float  m_f24;                           // +0x24  the speed
    float  m_f28;                           // +0x28
    __declspec(noinline) CAIShipGo();       // 0x100192e0 (this esi; FITTED noinline)
    __forceinline CAIShipGo(int) { m_nType = 1; m_f20 = 300.0f; m_f24 = 7.7249904f; m_f28 = 0; }   // FITTED: the inlined copies in vf32
};

// SimRandom with constant bounds, inlined by LTCG in the original.   // FITTED
__forceinline float SimRandomI(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    double r = Random32() * (1.0 / 4294967296.0);
    return (float)(r * (hi - lo)) + lo;
}

// Vector helpers on positions (the original addresses the frame's position through a pointer).   // FITTED
inline void SimSub3(float *d, const float *a, const float *b)
{
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
}
inline void SimMad3(float *d, const float *a, float k, const float *b)
{
    d[0] = a[0] * k + b[0];
    d[1] = a[1] * k + b[1];
    d[2] = a[2] * k + b[2];
}

// A fast square root through the float's exponent (as AIFight.cpp's).   // FITTED
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// An exponentially distributed random time (as AIFight.cpp's).   // FITTED
__forceinline float SimRandExp() { return 22.18071f - (float)log((float)Random32() + 1.1754944e-38f); }
__forceinline float SimClampI(float x, float lo, float hi) { if (x < lo) return lo; if (x > hi) return hi; return x; }   // FITTED (P10: SimAIShipKeep's inline clamp on the register value)

static cmdr_AIShipClass s_AIShipClass;

// FUNCTION: SH3SIM 0x10018f60 CSimAIShipNet::GetClassID
// FUNCTION: SH3SIM 0x10018f70 CSimAIShipNet::IsKindOf
// FUNCTION: SH3SIM 0x10019010 cmdr_AIShip::Clone
// FUNCTION: SH3SIM 0x10019040 cmdr_AIShip::GetClassID
// FUNCTION: SH3SIM 0x10019050 cmdr_AIShipClass::CreateInstance
// FUNCTION: SH3SIM 0x100194c0 ??_Gcmdr_AIShip@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1001dd50 ??_GCSimCountLink@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10018fb0 ??_GCAIShipGroup@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10019320 ??_GCAIShipGo@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x10019080
void CAIShipGroup::Clear()
{
    m_nType = 0;
    m_fTime = 3600.0f;
    m_Point.Reset();
    m_f100 = 0;
    while (m_pMembers)
        ((cmdr_AIShip *)m_pMembers->m_nC)->Unfollow();
}

// Take a member's contact of the same unit: a newer one (higher level, or more than a second
// younger) is copied into the member's point (keeping its age and flags); the youngest becomes
// the group's contact, whose level does not drop for a minute.
// FUNCTION: SH3SIM 0x10019130
void CAIShipGroup::Merge(CAIPoint *p)
{
    CAIPoint *best = 0;
    for (SSimAutoList *m = m_pMembers; m; m = (SSimAutoList *)m->next) {
        CAIPoint *q = (CAIPoint *)((cmdr_AIShip *)m->m_nC)->m_nFC;
        if (q && q->m_Link.m_pTarget == p->m_Link.m_pTarget) {
            if (p->m_nC > q->m_nC || (p->m_nC == q->m_nC && p->m_f10 + 1.0f < q->m_f10)) {
                float t = q->m_f10;
                unsigned int f = q->m_nFlags;
                q->CopyFrom(p);
                q->m_f10 = t;
                q->m_nFlags = f;
            } else if (!best || best->m_f10 > q->m_f10)
                best = q;
        }
    }
    if (best) {
        int n = m_Point.m_nC;
        m_Point.CopyFrom(best);
        if (n > m_Point.m_nC && m_f100 < 60.0f) {
            m_Point.m_nC = n;
            return;
        }
        m_f100 = 0;
    }
}

// The group's timer; when it runs out, the members that left their orders or no longer fight the
// group's target leave; true while members remain.
// FUNCTION: SH3SIM 0x10019210
bool CAIShipGroup::Update(float dt)
{
    if (!m_nType)
        return false;
    if ((m_fTime -= dt) <= 0)
        return false;
    for (SSimAutoList *m = m_pMembers; m; m = (SSimAutoList *)m->next) {
        cmdr_AIShip *c = (cmdr_AIShip *)m->m_nC;
        if (*(float *)&c->m_n18C != 0 || !c->m_p14C ||
            (m_Point.m_Link.m_pTarget && (!c->m_nFC ||
              ((CAIPoint *)c->m_nFC)->m_Link.m_pTarget != m_Point.m_Link.m_pTarget)) ||
            (!m_Point.m_Link.m_pTarget && c->m_nFC && ((CAIPoint *)c->m_nFC)->m_Link.m_pTarget))
            c->Unfollow();
    }
    if (m_pMembers) {
        m_f100 += dt;
        return true;
    }
    return false;
}

// FUNCTION: SH3SIM 0x100192e0
CAIShipGo::CAIShipGo()
{
    m_f28 = 0;
    m_nType = 1;
    m_f20 = 300.0f;
    m_f24 = 7.7249904f;
}

// FUNCTION: SH3SIM 0x10019340
cmdr_AIShipClass::cmdr_AIShipClass()
{
    ExportClass("cmdr_AIShip", "Ship unit AI commander.", (RuntimeCategory)1001, 0);
}

// FUNCTION: SH3SIM 0x100193b0 ??0cmdr_AIShip@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x100194e0 ??0cmdr_AIShip@@QAE@AAV0@@Z

cmdr_AIShip::cmdr_AIShip(sRuntimeInstance **list, sObject *owner) : cmdr_AIFight(list, owner)
{
    m_nF8 = 0;
    m_nFC = 0;
    m_n148 = 0;
    m_p14C = 0;
    m_p160 = (sVirtual *)(m_p164 = 0);
    m_List2.m_nC = (int)this;
    m_f168 = 100.0f;
    m_f16C = m_f170 = m_f174 = 0;
    m_f178 = m_f17C = m_f180 = 0;
    m_n184 = 0;
    m_n188 = 0;
    m_n18C = m_n190 = 0;
}

cmdr_AIShip::cmdr_AIShip(cmdr_AIShip &other) : cmdr_AIFight(other)
{
    m_nF8 = 0;
    m_nFC = 0;
    m_n148 = 0;
    m_p14C = 0;
    m_List2.m_nC = (int)this;
    m_p160 = (sVirtual *)(m_p164 = 0);
    m_f168 = *(unsigned short *)((char *)m_pGame + 0x82c) < 1942 ? 100.0f : 500.0f;
    m_f16C = m_f170 = m_f174 = 0;
    m_f178 = m_f17C = m_f180 = 0;
    m_n184 = 0;
    m_n188 = 0;
    m_n18C = m_n190 = 0;
}

// FUNCTION: SH3SIM 0x10019600
cmdr_AIShip::~cmdr_AIShip()
{
    if (m_bStarted) {
        while (m_p14C)
            delete m_p14C;
        if (m_p164)
            Unfollow();
        while (m_p160)
            delete m_p160;
    }
}

// Drop a link that targets t (the leader's follow link, +0x14 of its record).   // FITTED name
// FUNCTION: SH3SIM 0x1001dd70
bool SimLinkDrop(CSimLink *l, sRefTarget *t)    // true when the link is empty afterwards
{
    if (l->m_pTarget == t) {
        SimUnlink(l);
        return true;
    }
    return l->m_pTarget == 0;
}

// Leave the leader this ship follows: its orders (+0x14C) go, the follower list entry and the
// leader's link.
// FUNCTION: SH3SIM 0x100190d0
void cmdr_AIShip::Unfollow()
{
    if (this) {
        while (m_p14C)
            delete m_p14C;
        m_List2.Remove();
        if (m_p164) {
            SimLinkDrop((CSimLink *)((char *)m_p164 + 0x14), this);
            m_p164 = 0;
        }
    }
}

// FUNCTION: SH3SIM 0x1001a800
void cmdr_AIShip::DropFollowers()
{
    if (m_p164)
        Unfollow();
    while (m_p160)
        delete m_p160;
}

// The fire priority of a target kind for the commander kind (vf35).   // FITTED name
int g_aAIShipPrio[7][7] = {
    { 0, 0, 0, 0, 0, 0, 0 },
    { 0, 2, 2, 3, 4, 0, 0 },
    { 0, 4, 3, 2, 1, 2, 0 },
    { 0, 4, 3, 2, 1, 4, 0 },
    { 0, 1, 3, 2, 4, 0, 0 },
    { 0, 4, 1, 4, 3, 1, 0 },
    { 0, 0, 0, 0, 0, 0, 0 },
};

// The centre of the ship's formation (the free members other than kind 2), else the ship's position.
// FUNCTION: SH3SIM 0x1001bd40
void SimAIShipCenter(cmdr_AIShip *s, float *c)
{
    CSimUnit *u = (CSimUnit *)s->m_nF8;
    SAIFormation *f = (*(SAIGroup **)((char *)u + 0x130))->m_pFormation;
    if (f) {
        c[0] = c[1] = c[2] = 0;
        int n = 0;
        for (int i = 0; i < f->m_nGroups; i++) {
            cmdr_AIShip *m = (cmdr_AIShip *)f->m_ppGroups[i]->m_pCmdr;
            if (m && *(float *)&m->m_n18C == 0 && m->m_nKind != 2) {
                CSimUnit *mu = (CSimUnit *)m->m_nF8;
                n++;
                c[0] += mu->m_Frame.t[0];
                c[1] += mu->m_Frame.t[1];
                c[2] += mu->m_Frame.t[2];
            }
        }
        if (n) {
            float k = 1.0f / n;
            c[0] *= k;
            c[1] *= k;
            c[2] *= k;
        }
        return;
    }
    c[0] = u->m_Frame.t[0];
    c[1] = u->m_Frame.t[1];
    c[2] = u->m_Frame.t[2];
}

// The ship's way out: away from the formation's centre, else its heading.
// FUNCTION: SH3SIM 0x1001be30
void SimAIShipDir(cmdr_AIShip *s, float *d)
{
    CSimUnit *u = (CSimUnit *)s->m_nF8;
    if ((*(SAIGroup **)((char *)u + 0x130))->m_pFormation) {
        SimAIShipCenter(s, d);
        u = (CSimUnit *)s->m_nF8;
        d[0] = u->m_Frame.t[0] - d[0];
        d[1] = u->m_Frame.t[1] - d[1];
        d[2] = u->m_Frame.t[2] - d[2];
        Normalize(*(float (*)[3])d, *(float (*)[3])d);
        return;
    }
    d[0] = u->m_Frame.r.m[0][2];
    d[1] = u->m_Frame.r.m[1][2];
    d[2] = u->m_Frame.r.m[2][2];
}

// FUNCTION: SH3SIM 0x100196e0
sRuntimeClass *cmdr_AIShip::GetRuntimeClass()
{
    return &s_AIShipClass;
}

// FUNCTION: SH3SIM 0x100196f0
void cmdr_AIShip::CreateNet()
{
    new CSimAIShipNet(this);
}

// The ship (m_nF8); in a formation, the offset to the leader's position in the leader's heading
// frame, and the group's waypoints moved sideways by it; no orders, no followers.
// FUNCTION: SH3SIM 0x10019740
int cmdr_AIShip::Init()
{
    int r = cmdr_AIFight::Init();
    if (r)
        return r;
    if (!m_Link.m_pTarget->IsKindOf(0x2DD99997))
        { STAB_DO(extern float g_fSim108; for (SSimAutoList *w = m_pD8->m_pWeapons; w; w = (SSimAutoList *)w->next) if (*(float **)((char *)w->m_nC + 0xA8) == &m_fSkill) *(float **)((char *)w->m_nC + 0xA8) = &g_fSim108) return 1; }   // SIM-116: the commander is deleted
    m_nF8 = (int)m_Link.m_pTarget;
    m_n184 = 0;
    m_f16C = m_f170 = m_f174 = 0;
    m_f178 = m_f17C = m_f180 = 0;
    SAIFormation *f = m_pGroup->m_pFormation;
    if (f && f->m_pLeader && f->m_pLeader != m_pGroup) {
        SSimFrame t;
        t.T().Init(true, false);
        char *l = (char *)f->m_pLeader;
        sObject *o = *(sObject **)((char *)m_pGame->m_pScene + 0x2240);
        t.t[2] = (float)(*(double *)(l + 0x10) * 0.1 - o->local.t[2]);    // P10: the double 0.1, and the
        t.t[1] = *(float *)(l + 0x18) * 0.1f - o->local.t[1];              // original's order (z, y, x)
        t.t[0] = (float)(*(double *)(l + 8) * 0.1 - o->local.t[0]);
        t.T().Rotate(1, -(*(float *)(l + 0x78) * 0.017453292f), 1);
        VectorInverseTransform(*(float (*)[3])&m_f16C, t.T(), ((sObject *)target)->local.t);
        m_f16C *= 10.0f;
        m_f170 *= 10.0f;
        m_f174 *= 10.0f;
        float px = t.t[0] * 10.0f;
        float pz = t.t[2] * 10.0f;
        SAIGroup *g = *(SAIGroup **)((char *)m_nF8 + 0x130);
        for (int i = 0; i < g->m_nWaypoints; i++) {
            char *w = (char *)g->m_ppWaypoints[i];
            double x = *(double *)(w + 8);
            double z = *(double *)(w + 0x10);
            float dx = (float)x - px;
            float dz = (float)z - pz;
            float l2 = dx * dx + dz * dz;
            float y;
            *(int *)&y = 0x5F3485BD - (*(int *)&l2 >> 1);
            float k = (1.5f - y * y * l2 * 0.5f) * m_f16C * y;
            *(double *)(w + 8) = k * dz + (float)*(double *)(w + 8);
            *(double *)(w + 0x10) = (float)*(double *)(w + 0x10) - k * dx;
            g = *(SAIGroup **)((char *)m_nF8 + 0x130);
            px = (float)x;
            pz = (float)z;
        }
    }
    if (*((char *)m_pGroup + 0xB5))
        *(float **)((char *)m_nF8 + 0x300) = &g_fSimNullRef;
    while (m_p14C)
        delete m_p14C;
    DropFollowers();
    m_n188 = 0;
    m_n18C = 0;
    m_n190 = 0;
    return 0;
}

// AI-01 (FixAIAfterLoad): the end of a load makes every controller master (CSimNetCtl::ConfigObject(0) ->
// SIMMSG_SETNET -> Refresh), but the original CSimAIShipNet::Refresh does not set `running` again, and
// cmdr_AIUnit::Update has cleared it if the commander was updated while its unit was still a slave.  The
// shore battery's unit (unit_CostalDefense) has no network side, so it is never made master and its
// commander stops on the next frame.  Here, for a started commander that is master:
// - it must still drive its unit (Leave clears the record's m_pCmdr and `running`: a commander that has
//   left its unit stays stopped, and a battery whose commander has left stays a slave as before);
// - a unit controller without a network side becomes master with its commander;
// - the commander runs again.
// A slave commander (a network client's copy, a replay) is not touched.  Refresh is called only from
// SIMMSG_SETNET (Sim.cpp) and the net constructors.
void SimAIAfterLoadRefresh(CSimController *c)
{
    if (!STAB_FIX(FixAIAfterLoad) || !c || !c->m_bMaster || !c->m_bStarted)
        return;
    cmdr_AIUnit *cmdr = (cmdr_AIUnit *)c;
    CSimController *unit = (CSimController *)cmdr->m_Link.m_pTarget;
    SAIGroup *g = cmdr->m_pGroup;
    if (!unit || !g)
        return;
    SAIGroup **rec = (SAIGroup **)unit->Message(SIMMSG_QUERYKIND, SIMMSG_IID_TARGET, 0);   // the unit's live record (cleared with it)
    if (!rec || *rec != g || g->m_pCmdr != cmdr)
        return;
    if (*(unsigned long *)((char *)g + 0xC0) & 1)   // AI-01: the unit is booked as sunk (CUnit::m_nFlags, RegisterKill): its commander stays stopped, as in v1.3, also with FixSunkShipsReturn off
        return;
    if (!unit->m_pNet)
        unit->m_bMaster = true;
    c->running = true;
}

// AI-01 (FixAIAfterLoad): the waypoint part of Init once more (SIMMSG_AI_RESHIFT).  While a save loads,
// Init runs inside sh3.exe's SetupUnit, before SetupGroup copies the leader's waypoints to the group's
// units, so the copies lack the sideways shift by the station offset.  sh3.exe sends the message right
// after the copy: the leader's record and the world origin are those Init saw; the station offset is
// Init's (m_f16C).
void cmdr_AIShip::ReshiftWaypoints()
{
    SAIFormation *f = m_pGroup->m_pFormation;
    if (!f || !f->m_pLeader || f->m_pLeader == m_pGroup)
        return;
    char *l = (char *)f->m_pLeader;
    sObject *o = *(sObject **)((char *)m_pGame->m_pScene + 0x2240);
    float px = (float)(*(double *)(l + 8) * 0.1 - o->local.t[0]) * 10.0f;
    float pz = (float)(*(double *)(l + 0x10) * 0.1 - o->local.t[2]) * 10.0f;
    SAIGroup *g = *(SAIGroup **)((char *)m_nF8 + 0x130);
    for (int i = 0; g && i < g->m_nWaypoints; i++) {
        char *w = (char *)g->m_ppWaypoints[i];
        double x = *(double *)(w + 8);
        double z = *(double *)(w + 0x10);
        float dx = (float)x - px;
        float dz = (float)z - pz;
        float l2 = dx * dx + dz * dz;
        float y;
        *(int *)&y = 0x5F3485BD - (*(int *)&l2 >> 1);
        float k = (1.5f - y * y * l2 * 0.5f) * m_f16C * y;
        *(double *)(w + 8) = k * dz + (float)*(double *)(w + 8);
        *(double *)(w + 0x10) = (float)*(double *)(w + 0x10) - k * dx;
        g = *(SAIGroup **)((char *)m_nF8 + 0x130);
        px = (float)x;
        pz = (float)z;
    }
}

// The fight steps, then the ship's: its heading (+0x178/+0x180), target choice (35), the moves
// (36, 37, 38) and every 0.9-1.1 s slot 39.
// FUNCTION: SH3SIM 0x100199d0
void cmdr_AIShip::Update(float dt)
{
    cmdr_AIUnit::Update(dt);
    if (!running)
        return;
    m_bDD = false;
    vf30(dt);
    vf31();
    vf33();
    vf34(dt);
    if (!running)
        return;
    CSimUnit *s = (CSimUnit *)m_nF8;
    m_f180 = s->m_Frame.r.m[2][2];
    m_f178 = s->m_Frame.r.m[0][2];
    m_f17C = 0;
    vf35();
    vf36(dt);
    vf37(dt);
    vf38();
    if ((m_f188 -= dt) <= 0) {
        m_f188 = SimRandomI(0.9f, 1.1f);
        vf39();
    }
}

// The world origin moved (0x4A342CBD: the shift in p2, scene units): the groups' contacts and the
// position orders move with it.  An attack by an unknown unit (0x2DD7AA03: p1 +0x84 the attacker)
// gives a contact of its commander between the own heading and the attacker's bearing, 1.5-2.5 km
// away; at night the guns engage it at once unless slot 32 takes it.
// FUNCTION: SH3SIM 0x10019ad0
int cmdr_AIShip::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case SIMMSG_AI_RESHIFT:                 // AI-01: only sent by a build with the fix, while a save loads (every unit a slave)
        if (STAB_FIX(FixAIAfterLoad) && m_bStarted && !m_bMaster && m_pGroup && m_nF8 && m_pGame && m_pGame->m_pScene)
            ReshiftWaypoints();
        return 0;
    case 0x4A342CBD: {
        float *v = (float *)p2;
        float d[3];
        d[0] = v[0] * 10.0f;
        d[1] = v[1] * 10.0f;
        d[2] = v[2] * 10.0f;
        for (CAIShipGroup *g = (CAIShipGroup *)m_p160; g; g = (CAIShipGroup *)g->next) {
            g->m_Point.m_f74 -= d[0];
            g->m_Point.m_f78 -= d[1];
            g->m_Point.m_f7C -= d[2];
        }
        for (CAIShipPos *o = (CAIShipPos *)m_p14C; o; o = (CAIShipPos *)o->next) {
            if (o->m_nType > 0 && o->m_nType < 3) {
                o->m_f10 -= d[0];
                o->m_f14 -= d[1];
                o->m_f18 -= d[2];
            }
        }
        break;
    }
    case 0x2DD7AA03: {
        CSimUnit *u = *(CSimUnit **)(p1 + 0x84);
        SAIGroup *g;
        cmdr_AIUnit *c;
        if (u && (g = *(SAIGroup **)((char *)u + 0x130)) != 0 && (c = g->m_pCmdr) != 0) {
            CAIPoint *p;
            for (p = m_pE8; p; p = (CAIPoint *)p->next)
                if (p->m_Link.m_pTarget == c)
                    break;
            if (!p) {
                p = NewPoint();
                p->m_nFlags = p->m_n18 = p->m_n10 = 0;
                p->m_nC = 1;
                p->SetUnit(c);
                p->m_n1C = c->m_nKind;
                float d[3];
                SimAIShipDir(this, d);
                float w[3];
                SimSub3(w, u->m_Frame.t, ((CSimUnit *)m_nF8)->m_Frame.t);
                FastNormalize(w, w);
                float r = SimRandom(0, 1.0f);
                float *v = &p->m_f80;
                v[0] = (w[0] - d[0]) * r + d[0];
                v[1] = (w[1] - d[1]) * r + d[1];
                v[2] = (w[2] - d[2]) * r + d[2];
                FastNormalize(*(float (*)[3])v, *(float (*)[3])v);
                float dist = SimRandom(1500.0f, 2500.0f);
                p->m_fDist = dist;
                SimMad3(&p->m_f74, v, dist, ((CSimUnit *)m_nF8)->m_Frame.t);
                p->m_n9C = 0;
                Activate(p);
                if (!vf32((int)p) && s_pSimMan->m_fLight < 0.21f)
                    Engage(&p->m_f74, 0, 0);
            }
        }
        break;
    }
    }
    return cmdr_AIFight::Message(msg, p1, p2);
}

// Stop the ship (slot 41), drop orders and followers, hide the unit's visual marks.
// FUNCTION: SH3SIM 0x10019d70
void cmdr_AIShip::Leave(int p)
{
    cmdr_AIFight::Leave(p);
    ((CSimShipView *)m_nF8)->Stop(0, -1);
    while (m_p14C)
        delete m_p14C;
    DropFollowers();
    SimSetVisibleIf((sObject *)target, 0, false);
}

// Hand the formation to the nearest member that is free and not of kind 2 (its offset becomes
// the origin of the others'), with this ship's followers and orders; else disband it.
// FUNCTION: SH3SIM 0x10019df0
void cmdr_AIShip::LeaveFormation()
{
    if (Leader() != this)
        return;
    SAIFormation *f = m_pGroup->m_pFormation;
    if (!f)
        return;
    cmdr_AIShip *best = 0;
    float bestD = 3.402823466e+38f;
    int i;
    for (i = 0; i < f->m_nGroups; i++) {
        cmdr_AIShip *c = (cmdr_AIShip *)f->m_ppGroups[i]->m_pCmdr;
        if (c && c != this && *(float *)&c->m_n18C == 0 && c->m_nKind != 2) {
            float y = *(float *)&c->m_n184;
            float z = c->m_f174 * 0.1f;
            float x = c->m_f16C * 0.01f;
            float d = x * x + z * z + y * y;
            if (d < bestD) {
                best = c;
                bestD = d;
            }
        }
    }
    if (best) {
        AIHost()->Promote(best->m_pGroup);
        for (i = 0; i < f->m_nGroups; i++) {
            cmdr_AIShip *c = (cmdr_AIShip *)f->m_ppGroups[i]->m_pCmdr;
            if (c && c != best) {
                c->m_f16C -= best->m_f16C;
                c->m_f170 -= best->m_f170;
                c->m_f174 -= best->m_f174;
            }
        }
        best->m_f16C = best->m_f170 = best->m_f174 = 0;
        while (m_p160) {
            sAutoList *a = (sAutoList *)m_p160;
            a->Remove();
            a->Link((sAutoList **)&best->m_p160);
        }
        while (m_p14C) {
            sAutoList *a = (sAutoList *)m_p14C;
            sAutoList **pp = (sAutoList **)&best->m_p14C;
            while (*pp)
                pp = &(*pp)->next;
            a->Remove();
            a->Link(pp);
        }
    } else
        AIHost()->Disband(f);
}

// A new contact point starts from the current target's flags, age and position.
// FUNCTION: SH3SIM 0x1001a220
CAIPoint *cmdr_AIShip::NewPoint()
{
    CAIPoint *p = cmdr_AIFight::NewPoint();
    if (m_nFC) {
        p->m_n18 = ((CAIPoint *)m_nFC)->m_nFlags;
        p->m_n10 = ((CAIPoint *)m_nFC)->m_n10;
        SimCopy(&p->m_f74, &((CAIPoint *)m_nFC)->m_f74);
    } else if (p->m_n18) {
        p->m_n18 = 0;
        p->m_n10 = 0;
        p->m_f74 = p->m_f78 = p->m_f7C = 0;
    }
    return p;
}

// FUNCTION: SH3SIM 0x1001a420
void cmdr_AIShip::ClearPoints()
{
    cmdr_AIFight::ClearPoints();
    m_nFC = 0;
    m_Target.Clear();
}

// A noise source of the sim (CSimController::s_p44984's entries): kind 0, 1 or 7, the unit it
// belongs to (+0x84), its object (+0x2C) and its local velocity (+0x114).   // FITTED view
struct SSimNoise
{
    char       _0[0x2C];
    sObject   *m_pObj;                      // +0x2C
    char       _30[0x84 - 0x30];
    CSimUnit  *m_pUnit;                     // +0x84
    char       _88[0xA8 - 0x88];
    int        m_nKind;                     // +0xA8
    char       _AC[0x114 - 0xAC];
    float      m_vV[3];                     // +0x114
};

void SimMadV(float *out, const float *base, const float *dir, float k);   // 0x10004300 (Airplane.cpp)

// After the fight's scan: hear the noise sources within the visibility range (10-600 m) that
// close in faster than 0.1; each one is heard after an exponential time (longer at night, in
// waves, far away, while busy; much shorter for the last one heard); the first one heard by a
// ship without contacts gives a contact 1.5-2.5 km out in its direction.
// (The "noise sources" are the running torpedoes, kinds = torpedo types 0, 1, 7: in game terms a
// lookout spotting a torpedo wake; mean spotting time ~ 30 * dist / range / light * (waves + 1).)
// FUNCTION: SH3SIM 0x1001a490
void cmdr_AIShip::vf30(float dt)
{
    float t = dt + m_fE4;
    cmdr_AIFight::vf30(dt);
    if (m_fE4 != 0)
        return;
    int old = m_n148;
    m_n148 = 0;
    for (SSimAutoList *e = (SSimAutoList *)s_p44984; e; e = (SSimAutoList *)e->next) {
        SSimNoise *n = (SSimNoise *)e->m_nC;
        if (n->m_nKind != 0 && n->m_nKind != 1 && n->m_nKind != 7)
            continue;
        CSimUnit *me = (CSimUnit *)m_nF8;
        float dx = n->m_pObj->world.t[0] * 10.0f - me->m_Frame.t[0];
        float dz = n->m_pObj->world.t[2] * 10.0f - me->m_Frame.t[2];
        float d2 = dz * dz + dx * dx;
        float r = s_pSimMan->m_fDB4;
        if (r < 10.0f)
            r = 10.0f;
        else if (r > 600.0f)
            r = 600.0f;
        if (!(r * r < d2)) {
            float d = SimFastSqrt(d2);
            float inv = 1.0f / d;
            dx *= inv;
            dz = inv * dz;
            float *m = &n->m_pObj->world.m[0][0];
            float vz = m[6] * n->m_vV[0] + m[7] * n->m_vV[1] + m[8] * n->m_vV[2];
            float vx = m[0] * n->m_vV[0] + m[1] * n->m_vV[1] + m[2] * n->m_vV[2];
            float closing = (me->m_vV[0] - vx * 10.0f) * dx + dz * (me->m_vV[2] - vz * 10.0f);
            if (!(closing <= 0.1f)) {
                float k = d / r * 30.0f;
                float l = s_pSimMan->GetLight();
                if (l < 0.0001f)
                    l = 0.0001f;
                else if (l > 1.0f)
                    l = 1.0f;
                float tm = k / l;
                tm *= s_pSimMan->m_fWaves + 1.0f;
                if (m_pE8)
                    tm *= 0.4f;
                if ((int)n == old)
                    tm *= 0.01f;
                if (SimRandExp() * tm < t) {
                    m_n148 = (int)n;
                    SAIGroup *g;
                    cmdr_AIUnit *c;
                    if (!m_pE8 && n->m_pUnit && (g = *(SAIGroup **)((char *)n->m_pUnit + 0x130)) != 0 &&
                        (c = g->m_pCmdr) != 0) {
                        CAIPoint *p = NewPoint();
                        p->m_nC = 1;
                        p->m_nFlags = p->m_n18 = p->m_n10 = 0;
                        p->SetUnit(c);
                        p->m_n1C = c->m_nKind;
                        float *v = &p->m_f80;
                        v[0] = dx;
                        v[1] = 0;
                        v[2] = dz;
                        float dist = SimRandom(1500.0f, 2500.0f);
                        p->m_fDist = dist;
                        SimMadV(&p->m_f74, ((CSimUnit *)m_nF8)->m_Frame.t, v, dist);
                        p->m_n9C = 0;
                        Activate(p);
                    }
                }
            }
        }
    }
}

cmdr_AIShip *SimAIShipNearest(SSimAutoList *l, float *pos, float *minD, float maxD);

// Append an order to a ship's list.
// FUNCTION: SH3SIM 0x1001bc20
void SimAIShipAppend(cmdr_AIShip *s, sAutoList *o)
{
    sAutoList **pp = (sAutoList **)&s->m_p14C;
    while (*pp)
        pp = &(*pp)->next;
    o->Remove();
    o->Link(pp);
}

// The same, inlined in vf32.   // FITTED
__forceinline void SimAIShipAdd(cmdr_AIShip *s, sAutoList *o)
{
    sAutoList **pp = (sAutoList **)&s->m_p14C;
    while (*pp)
        pp = &(*pp)->next;
    o->Remove();
    o->Link(pp);
}

// The formation's extent: b[0]/b[3] the smallest/largest side offset (+0x16C), b[2]/b[5] along
// the course (+0x174), over the free members other than kind 2.
// FUNCTION: SH3SIM 0x1001bc50
void SimAIShipBox(cmdr_AIShip *s, float *b)
{
    b[0] = b[1] = b[2] = 0;
    b[3] = b[4] = b[5] = 0;
    SAIFormation *f = (*(SAIGroup **)((char *)s->m_nF8 + 0x130))->m_pFormation;
    if (!f)
        return;
    for (int i = 0; i < f->m_nGroups; i++) {
        cmdr_AIShip *m = (cmdr_AIShip *)f->m_ppGroups[i]->m_pCmdr;
        if (m && *(float *)&m->m_n18C == 0 && m->m_nKind != 2) {
            if (m->m_f16C < b[0])
                b[0] = m->m_f16C;
            else if (m->m_f16C > b[3])
                b[3] = m->m_f16C;
            if (m->m_f174 < b[2])
                b[2] = m->m_f174;
            else if (m->m_f174 > b[5])
                b[5] = m->m_f174;
        }
    }
}

// Join a group: the ship's orders and its old group go.   // FITTED
__forceinline void SimAIShipJoin(cmdr_AIShip *c, CAIShipGroup *g)
{
    if (c) {
        while (c->m_p14C)
            delete c->m_p14C;
        c->m_List2.Remove();
        if (c->m_p164) {
            CSimLink *l = (CSimLink *)((char *)c->m_p164 + 0x14);
            if (l->m_pTarget == c)
                SimUnlink(l);
            c->m_p164 = 0;
        }
        c->m_List2.Link((sAutoList **)&g->m_pMembers);
        c->m_p164 = (cmdr_AIShip *)g;
    }
}

// A turn-away order: a random turn of 0.15-0.5 to a random side, none for an unskilled crew.   // FITTED
__forceinline void SimAIShipTurnAway(cmdr_AIShip *me, cmdr_AIShip *c)
{
    CAIShipTurn *o = new CAIShipTurn;
    int a = 1;
    if (!(me->m_fSkill - 0.1f > SimRandomI(0, 1.0f)))
        a = 0;
    float side = -1.0f;
    if (!(SimRandomI(-1.0f, 1.0f) < 0))
        side = 1.0f;
    o->m_f10 = SimRandomI(0.15f, 0.5f) * a * side;
    SimAIShipAdd(c, o);
}

// A new submarine contact p (kind 1) for the formation's leader: without orders, the ship first
// heads for its next waypoint.  A group of the contact takes p in (its members' points); else the
// free escorts of the formation (or the nearest follower of another group) become the candidates,
// and a role is drawn among 1 hunt (up to 3 nearest, p confirmed), 2 hunt with a waiting leader,
// 3 search (p unconfirmed), 4 a night search ahead of the convoy (only when p is near and ahead);
// the chosen role's group gets the ships, their points and their orders.
// FUNCTION: SH3SIM 0x1001aae0
bool cmdr_AIShip::vf32(int pp)
{
    CAIPoint *p = (CAIPoint *)pp;
    SAIFormation *f = m_pGroup->m_pFormation;
    if (f && f->m_pLeader && f->m_pLeader != m_pGroup && STAB_SEL(f->m_pLeader->m_pCmdr && f->m_pLeader->m_pCmdr != this && f->m_pLeader->m_pCmdr->IsKindOf(AIFIGHT_CLASSID), f->m_pLeader->m_pCmdr != this))   // SIM-04 / SIM-16: no or a non-fight leader commander
        return ((cmdr_AIFight *)Leader())->vf32(pp);
    if (p->m_n1C != 1)
        return false;
    if (!m_p14C) {
        SAIGroup *g = *(SAIGroup **)((char *)m_nF8 + 0x130);
        if (g->m_nWaypoint < g->m_nWaypoints) {
            float v[3];
            g = *(SAIGroup **)((char *)m_nF8 + 0x130);
            ToScene(v, (SSimPos *)g->m_ppWaypoints[g->m_nWaypoint]);
            SimSub3(v, v, ((CSimUnit *)m_nF8)->m_Frame.t);
            v[1] = 0;
            float d = Normalize(*(float (*)[3])v, *(float (*)[3])v);
            CSimUnit *u = (CSimUnit *)m_nF8;
            float k = *(float *)((char *)*(SAIGroup **)((char *)u + 0x130) + 0x7C) * 1853.9976f;
            if (!(d < k))
                d = k;
            v[0] *= d;
            v[1] *= d;
            v[2] *= d;
            v[0] += u->m_Frame.t[0];
            v[1] += u->m_Frame.t[1];
            v[2] += u->m_Frame.t[2];
            CAIShipGo *o = new CAIShipGo;
            o->m_f10 = v[0];
            o->m_f14 = v[1];
            o->m_f18 = v[2];
            o->m_f20 = 1000.0f;
            o->m_f28 = 0.5f;
            o->m_f24 = *(float *)((char *)*(SAIGroup **)((char *)m_nF8 + 0x130) + 0x7C) * 0.51499933f;
            SimAIShipAppend(this, o);
        }
    }
    CAIShipGroup **groups = (CAIShipGroup **)&m_p160;
    CAIShipGroup *g, *next;
    for (g = *groups; g; g = next) {
        next = (CAIShipGroup *)g->next;
        if (g->m_Point.m_Link.m_pTarget == p->m_Link.m_pTarget) {
            if (p->m_Link.m_pTarget) {
                g->Merge(p);
                return false;
            }
            if (p->m_nC > 0)
                delete g;
        }
    }
    sAutoList *list = 0;
    int n = 0;
    f = (*(SAIGroup **)((char *)m_nF8 + 0x130))->m_pFormation;
    if (f) {
        for (int i = 0; i < f->m_nGroups; i++) {
            cmdr_AIShip *c = (cmdr_AIShip *)f->m_ppGroups[i]->m_pCmdr;
            if (c && c->m_nKind == 2 && !c->m_p164) {
                c->m_List2.Link(&list);
                n++;
            }
        }
        if (n)
            goto found;
    } else if (!m_p164 && m_nKind == 2) {
        m_List2.Link(&list);
        n = 1;
        goto found;
    }
    {
        cmdr_AIShip *best = 0;
        float bestD = 3.402823466e+38f;
        for (g = *groups; g; g = (CAIShipGroup *)g->next) {
            if ((!g->m_pMembers || !g->m_pMembers->next) && g->m_Point.m_nC && g->m_Point.m_nC >= p->m_nC)
                continue;
            float d = 0;
            cmdr_AIShip *c = SimAIShipNearest(g->m_pMembers, &p->m_f74, &d, bestD);
            if (c) {
                bestD = d;
                best = c;
            }
        }
        if (!best)
            return false;
        best->Unfollow();
        best->m_List2.Link(&list);
        n = 1;
    }
found:
    float off[3];
    SimAIShipCenter(this, off);
    float *pos = &p->m_f74;
    off[0] = pos[0] - off[0];
    off[2] = pos[2] - off[2];
    float box[6];
    SimAIShipBox(this, box);
    sAutoList *roles[6];
    float w[6];
    int k;
    for (k = 0; k < 6; k++) {
        w[k] = 0;
        roles[k] = 0;
        switch (k - 1) {
        case 0:
            if (p->m_nC >= 2) {
                w[k] = 1.0f;
                float d = 0;
                int m = n > 3 ? 3 : n >= 2 ? 2 : n;
                if (!m)
                    break;
                do {
                    cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                    if (c)
                        new SSimAutoList(&roles[k], (int)c);
                } while (--m);
            }
            break;
        case 1:
            if (p->m_nC >= 2 && n >= 2) {
                w[k] = 1.0f;
                float d = 0;
                int m = n >= 3 ? 3 : n;
                if (m) {
                    do {
                        cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                        if (c)
                            new SSimAutoList(&roles[k], (int)c);
                    } while (--m);
                }
                for (sAutoList *e = list; e; e = e->next)
                    ;
                // SIM-08 (B, FixAswWaitAndListen): the original zeroes the weight it has just set, so the
                // "one ship holds station, the others run in" group (kind 2) is never chosen; the fix keeps it.
                if (!STAB_FIX(FixAswWaitAndListen))
                    w[k] = 0;
            }
            break;
        case 2:
            if (p->m_nC < 2) {
                w[k] = 1.0f;
                float d = 0;
                cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                if (c)
                    new SSimAutoList(&roles[k], (int)c);
            }
            break;
        case 3:
            if (p->m_nC <= 2 && s_pSimMan->m_fLight < 0.21f && p->m_fDist < 5000.0f &&
                off[2] * m_f180 + m_f17C * 0.0f + off[0] * m_f178 > 2000.0f) {
                w[k] = 1.5f;
                for (sAutoList *e = list; e; e = e->next) {
                    cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nC;
                    if (!(*(float *)&c->m_n184 > 500.0f) && !(c->m_f174 < box[2]))
                        new SSimAutoList(&roles[k], (int)c);
                }
            }
            break;
        }
    }
    int role = 0;
    float bestW = 0;
    for (k = 0; k < 6; k++) {
        if (roles[k] && w[k] != 0) {
            float r = SimRandomI(0, w[k]);
            if (r >= bestW) {           // P10: the original's form (NaN: not taken)
                bestW = r;
                role = k;
            }
        }
    }
    if (role > 0) {
        CAIShipGroup *ng = new CAIShipGroup((sAutoList **)groups);
        ng->m_nType = role;
        sAutoList **rl = &roles[role];
        for (sAutoList *e = *rl; e; e = e->next) {
            cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nC;
            SimAIShipJoin(c, ng);
            CAIPoint *q;
            for (q = c->m_pE8; q; q = (CAIPoint *)q->next)
                if (q->m_Link.m_pTarget == p->m_Link.m_pTarget)
                    break;
            if (!q) {
                q = c->NewPoint();
                c->Activate(q);
            }
            if (p->m_nC > q->m_nC)
                q->CopyFrom(p);
            c->m_nFC = (int)q;
        }
        ng->m_Point.CopyFrom(p);
        p->m_nFlags |= 0x40;
        switch (ng->m_nType) {
        case 1:
            for (sAutoList *e = *rl; e; e = e->next)
                SimAIShipTurnAway(this, (cmdr_AIShip *)((SSimAutoList *)e)->m_nC);
            break;
        case 2: {
            sAutoList *e = *rl;
            SimAIShipAdd((cmdr_AIShip *)((SSimAutoList *)e)->m_nC, new CAIShipWait);
            for (e = e->next; e; e = e->next)
                SimAIShipTurnAway(this, (cmdr_AIShip *)((SSimAutoList *)e)->m_nC);
            break;
        }
        case 3: {
            cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)*rl)->m_nC;
            if (!c)
                break;
            ng->m_fTime = 1200.0f;
            if (s_pSimMan->m_fLight < 0.21f) {
                CAIShipPos *o = new CAIShipPos;
                o->m_f10 = pos[0];
                o->m_f14 = pos[1];
                o->m_f18 = pos[2];
                SimAIShipAdd(c, o);
            }
            CAIShipGo *o = new CAIShipGo(0);
            o->m_f10 = pos[0];
            o->m_f14 = pos[1];
            o->m_f18 = pos[2];
            SimAIShipAdd(c, o);
            CAIShipZig *z = new CAIShipZig;
            z->m_f10 = SimRandomI(-1.0f, 1.0f) < 0 ? -1.0f : 1.0f;
            z->m_f14 = 7.7249904f;
            z->m_f18 = ng->m_fTime * 2;
            SimAIShipAdd(c, z);
            break;
        }
        case 4:
            for (sAutoList *e = *rl; e; e = e->next) {
                cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nC;
                CAIShipGo *o = new CAIShipGo(0);
                SimSub3(&o->m_f10, pos, ((CSimUnit *)c->m_nF8)->m_Frame.t);
                float d = o->m_f18 * m_f180 + o->m_f14 * m_f17C + o->m_f10 * m_f178 - 1000.0f;
                if (!(d > 0))
                    d = 0;
                SimMad3(&o->m_f10, &m_f178, d, ((CSimUnit *)c->m_nF8)->m_Frame.t);
                o->m_f24 = 15.449981f;      // P10: 0x4177331f, the original's constant (15.44998f was one ulp off)
                SimAIShipAdd(c, o);
                SimAIShipAdd(c, new CAIShipPos);
                CAIShipGo *o2 = new CAIShipGo(0);
                o2->m_f18 = -m_f178;
                o2->m_f10 = m_f180;
                o2->m_f14 = 0;
                SimMad3(&o2->m_f10, &o2->m_f10, (c->m_f16C < 0 ? -1.0f : 1.0f) * 500.0f, &o->m_f10);
                o2->m_f24 = 4.634994f;
                SimAIShipAdd(c, o2);
            }
            break;
        }
    }
    for (k = 0; k < 6; k++)
        while (roles[k])
            delete roles[k];
    while (list)
        list->Remove();
    return true;
}

// Choose the target among the contacts: the highest g_aAIShipPrio, then the fewest attackers
// (+0xD0 of the contact's commander), then the nearest (100 m hysteresis); tell the leader of
// every contact (slot 32), keep the followed ship's; count this ship as an attacker of it; the
// master sends sContactMsg.
// FUNCTION: SH3SIM 0x1001a2b0
void cmdr_AIShip::vf35()
{
    if (!m_bDD)
        return;
    int old = m_nFC;
    m_nFC = 0;
    m_Target.Clear();
    CAIPoint *p = m_pE8;
    if (p) {
        int bestPrio = -1;
        int bestN = 0x7FFFFFFF;
        float bestDist = 3.402823466e+38f;
        do {
            int pr = g_aAIShipPrio[m_nKind][p->m_n1C];
            int n = p->m_Link.m_pTarget ? ((cmdr_AIUnit *)p->m_Link.m_pTarget)->m_nD0 + 1 : 0x7FFFFFFF;
            if (pr >= bestPrio && (pr != bestPrio || (n <= bestN && (bestN != n || !(p->m_fDist + 100.0f > bestDist))))) {   // P10: NaN takes
                m_nFC = (int)p;
                bestDist = p->m_fDist;
                bestPrio = pr;
                bestN = n;
            }
            p = (CAIPoint *)p->next;
        } while (p);
        p = m_pE8;
        do {
            STAB_DO(cmdr_AIUnit *ld = Leader(); if (ld && ld->IsKindOf(AIFIGHT_CLASSID)) ((cmdr_AIFight *)ld)->vf32((int)p)) STAB_ORIG(((cmdr_AIFight *)Leader())->vf32((int)p))   // SIM-04 / SIM-16
            if (m_p164 && p->m_Link.m_pTarget == *(sRefTarget **)((char *)m_p164 + 0xA4))
                m_nFC = (int)p;
            p = (CAIPoint *)p->next;
        } while (p);
        cmdr_AIUnit *u;
        if (m_nFC && (u = (cmdr_AIUnit *)((CAIPoint *)m_nFC)->m_Link.m_pTarget) != 0)
            m_Target.Set(u, &u->m_nD0);
    }
    if (m_bMaster && m_pNet)
        m_pNet->Message(0x981, m_nFC, old);
}

// Run the groups this ship leads: a group whose time ran out, with a single member (kind 2), whose
// contact is confirmed (kind 3), or, at night, with a contact above level 2 (kind 4) is dropped; a
// kind-4 group at night sends its members' search orders 1 km out.  A follower at night may fire
// a star shell (Engage) 1-2.5 km towards its group's contact.
// FUNCTION: SH3SIM 0x1001a830
void cmdr_AIShip::vf36(float dt)
{
    CAIShipGroup *next;
    for (CAIShipGroup *g = (CAIShipGroup *)m_p160; g; g = next) {
        next = (CAIShipGroup *)g->next;
        if (g->Update(dt)) {
            switch (g->m_nType) {
            case 2:
                if (g->m_pMembers->next)
                    continue;
                break;
            case 3:
                if (g->m_Point.m_nC < 2)
                    continue;
                break;
            case 4:
                if (g->m_Point.m_nC > 2 || !(s_pSimMan->m_fLight < 0.21f))
                    break;
                for (SSimAutoList *m = g->m_pMembers; m; m = (SSimAutoList *)m->next) {
                    cmdr_AIShip *c = (cmdr_AIShip *)m->m_nC;
                    CAIShipPos *o = (CAIShipPos *)c->m_p14C;
                    if (o->m_nType == 2) {
                        float *v = &o->m_f10;
                        SimAIShipDir(c, v);
                        SimMad3(v, v, 1000.0f, ((CSimUnit *)c->m_nF8)->m_Frame.t);
                    }
                }
                continue;
            default:
                continue;
            }
        }
        delete g;
    }
    if (m_p164 && s_pSimMan->m_fLight < 0.21f && SimRandExp() * 600.0f < dt) {
        CAIShipGroup *g = (CAIShipGroup *)m_p164;
        CSimUnit *u = (CSimUnit *)m_nF8;
        float d[3];
        SimSub3(d, &g->m_Point.m_f74, u->m_Frame.t);
        FastNormalize(d, d);
        float r = SimRandomI(1000.0f, 2500.0f);
        SimMad3(d, d, r, ((CSimUnit *)m_nF8)->m_Frame.t);
        Engage(d, 0, 0);
    }
}

// The nearest ship of a member list farther than *minD (squared) and nearer than maxD; *minD gets
// its distance.
// FUNCTION: SH3SIM 0x1001aa60
cmdr_AIShip *SimAIShipNearest(SSimAutoList *l, float *pos, float *minD, float maxD)
{
    cmdr_AIShip *best = 0;
    for (; l; l = (SSimAutoList *)l->next) {
        CSimUnit *u = (CSimUnit *)((cmdr_AIShip *)l->m_nC)->m_nF8;
        float dx = u->m_Frame.t[0] - pos[0];
        float dy = u->m_Frame.t[1] - pos[1];
        float dz = u->m_Frame.t[2] - pos[2];
        float d = dx * dx + dy * dy + dz * dz;
        if (d > *minD && d < maxD) {
            best = (cmdr_AIShip *)l->m_nC;
            maxD = d;
        }
    }
    *minD = maxD;
    return best;
}

// The throttle for a wanted speed v (m/s): the error over 1.03 kn plus the cruise ratio of the
// ship's forward speed (+0x2A8) to its maximum (+0x318).   // FITTED
__forceinline float SimAIShipThrottle(CSimUnit *u, float v)
{
    float s = *(float *)((char *)u + 0x2A8);
    return (v - s) * 0.970875f + s / *(float *)((char *)u + 0x318);
}

// A weapon of the ship's racks and throwers (unit_Ship +0x330/+0x334/+0x338).   // FITTED view
class CSimAIWpn
{
public:
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19();
    virtual void v20(); virtual void v21(); virtual void v22(); virtual void v23(); virtual void v24();
    virtual void v25();
    virtual void Fire(int n, int burst, float depth);                       // 26
    virtual void Launch(int n, int a, int b);                               // 27
};  class CSimAIKGun { public: virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4(); virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9(); virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14(); virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19(); virtual void v20(); virtual void v21(); virtual void v22(); virtual void v23(); virtual void v24(); virtual void v25(); virtual void Fire(int rec, int n, float depth, float dist); };   // P10: the +0x334 K-guns' slot 26 is wpn_KGun::Fire(rec, n, depth, dist) (KGun.cpp), 4 arguments

// Keep station on the leader: the offset off (in the leader's heading frame) plus up to 300 m
// ahead of it; turn back when it is far behind; returns the distance to the station.
// FUNCTION: SH3SIM 0x1001c6b0
float __stdcall SimAIShipKeep(cmdr_AIShip *me, cmdr_AIShip *lead, float *off, float *speed, float *rudder)     // FITTED: __stdcall (the original ret 4)
{
    CSimUnit *lu = (CSimUnit *)lead->m_nF8;
    float d[3];
    d[1] = 0;   // P10: the x difference rounded to the float d[0] first, the z difference kept (the original)
    d[0] = lu->m_Frame.t[0] - ((CSimUnit *)me->m_nF8)->m_Frame.t[0]; float dz = lu->m_Frame.t[2] - ((CSimUnit *)me->m_nF8)->m_Frame.t[2];
    d[0] = off[2] * lead->m_f178 + lead->m_f180 * off[0] + d[0]; d[2] = (lead->m_f180 * off[2] - off[0] * lead->m_f178) + dz;
    float dist = SimFastSqrt(d[0] * d[0] + d[2] * d[2]);       // P10: before `ahead`, as the original (which
    float ahead = SimClampI(*(float *)((char *)lu + 0x2A8) * 200.0f, -300.0f, 300.0f);  // then clamps the
    // unrounded product (53-bit)



    d[0] = ahead * lu->m_Frame.r.m[0][2] + d[0];
    d[2] = ahead * lu->m_Frame.r.m[2][2] + d[2];
    float len = Normalize(*(float (*)[3])d, *(float (*)[3])d);
    CSimUnit *mu = (CSimUnit *)me->m_nF8;
    float fwd = d[0] * mu->m_Frame.r.m[0][2] + d[2] * mu->m_Frame.r.m[2][2];
    float side = d[0] * mu->m_Frame.r.m[0][0] + d[2] * mu->m_Frame.r.m[2][0];
    if (len > 300.0f && fwd < 0) {
        *rudder = -(side < 0 ? -1.0f : 1.0f);      // P10: the original's form (NaN: -1)
        *speed = 1.0f;
        return dist;
    }
    if (fabs(*(float *)((char *)mu + 0x2A8)) > 0.10299987f) {
        float r = side * -4.0f;
        if (r < -1.0f)
            *rudder = -1.0f;
        else {
            if (r > 1.0f)
                r = 1.0f;
            *rudder = r;
        }
    }
    float v = (fwd * len - ahead) * 0.01f + (*(float *)((char *)lu + 0x2A8) - *(float *)((char *)mu + 0x2A8)) * 0.970875f;
    if (v < 0) {
        *speed = 0;
        return dist;
    }
    if (v > 1.0f)
        v = 1.0f;
    *speed = v;
    return dist;
}

// Follow the group's guide (order 6): keep station on it, or as the guide steer for the contact,
// against the heading; without a guide leave the group.
// FUNCTION: SH3SIM 0x1001c930
void SimAIShipFollow(cmdr_AIShip *me, float *rudder, float *speed)
{
    CAIShipPos *o = (CAIShipPos *)*(sVirtual * volatile *)&me->m_p14C; cmdr_AIShip *l = (cmdr_AIShip *)((CAIShipGroup *)me->m_p164)->m_Link.m_pTarget;   // P10: the order read first, as the original
    if (l) {
        if (me != l) {
            SimAIShipKeep(me, l, &o->m_f10, speed, rudder);
            return;
        }
        if (me->m_nFC) {
            CSimUnit *u = (CSimUnit *)me->m_nF8;
            *speed = *(float *)((char *)u + 0x2A8) / *(float *)((char *)u + 0x318) + (7.7249904f - *(volatile float *)((char *)u + 0x2A8)) * 0.970875f;   // P10: the speed reloaded, as the original
            float d[3];
            d[0] = ((CAIPoint *)me->m_nFC)->m_f74 - ((CSimUnit *)me->m_nF8)->m_Frame.t[0];
            d[1] = 0;
            d[2] = ((CAIPoint *)me->m_nFC)->m_f7C - ((CSimUnit *)me->m_nF8)->m_Frame.t[2];
            Normalize(*(float (*)[3])d, *(float (*)[3])d);
            u = (CSimUnit *)me->m_nF8;
            me->m_f178 = u->m_Frame.r.m[0][2];
            me->m_f17C = u->m_Frame.r.m[1][2];
            me->m_f180 = u->m_Frame.r.m[2][2];
            float r = (d[2] * me->m_f178 - d[0] * me->m_f180) * 4.0f;
            if (r < -0.8f)
                r = -0.8f;
            else if (r > 0.8f)
                r = 0.8f;
            *rudder = r;
            if (d[0] * me->m_f178 + d[1] * me->m_f17C + d[2] * me->m_f180 < 0) {
                *rudder = r * -1.0f;
                return;
            }
            *rudder = r * 1.0f;
            return;
        }
    }
    me->Unfollow();
}

// Hold a station on the contact p (order 4): turn across its bearing, close to the order's range t
// ahead of it, or run at full speed past it.
// FUNCTION: SH3SIM 0x1001bea0
void __stdcall SimAIShipStation(cmdr_AIShip *s, CAIPoint *p, float *rudder, float *speed, float t)     // FITTED: __stdcall (the original ret 8)
{
    CSimUnit *u = (CSimUnit *)s->m_nF8;
    float fwd = u->m_Frame.r.m[0][2] * p->m_f80 + u->m_Frame.r.m[2][2] * p->m_f88;
    float r = (u->m_Frame.r.m[0][0] * p->m_f80 + u->m_Frame.r.m[2][0] * p->m_f88) * -4.0f;
    if (r < -1.0f)
        r = -1.0f;
    else if (r > 1.0f)
        r = 1.0f;
    *rudder = r;
    float v;
    if (fwd <= 0) {         // P10: the original's tests (NaN: the distance path; r NaN: 0.8)
        *rudder = (r < 0 ? -1.0f : 1.0f) * 0.8f;
        v = 25.749968f;
    } else {
        v = (((CAIPoint *)s->m_nFC)->m_fDist - t) * 0.06666667f;
    }



    *speed = SimAIShipThrottle((CSimUnit *)s->m_nF8, v);
}

// The attack run on the contact p (order 3): aim at its position led by its sinking time, a zigzag
// (*state) between 0.5 and 3 km; take the group's attack slot when 50-500 m ahead (else stay out
// of the way), drop the depth charges at the stern when over it (at a rate by the contact's age),
// throw the side throwers (+0x334: the K-guns' list, see KGun.cpp) when abreast and close, fire
// the ahead-thrower (+0x338: the Hedgehog's list, see Hedgehog.cpp) at its range.
// Numbers: the lead is skill * contact speed * contact depth / 3 (the charges sink at about 3 m/s);
// rack drops need more than 6 kt (3.09 m/s) and more than 15 m of water, one drop per
// max(200 / (n * own speed) - 0.5, 2) s on average (n = 4, 2 for a contact older than 60 s); the
// charge depth is the contact's depth +-25 m, limited to m_f168 (100 m before 1942, 500 m after).
// The approach speed is flank unless the contact is near (2 km) and only heard: then its speed +
// 5 kt, at least 12 kt.
// FUNCTION: SH3SIM 0x1001bfa0
void __stdcall SimAIShipAttack(cmdr_AIShip *me, CAIPoint *p, float *state, float *rudder, float *speed, float dt)     // FITTED: __stdcall (the original ret 0xc)
{
    float lead = -p->m_f78;
    if (!(lead > 0))            // P10: the original's NaN-aware forms in this function (NaN: as the original)
        lead = 0;
    CSimUnit *u = (CSimUnit *)me->m_nF8;
    lead = me->m_fSkill * p->m_fSpeed * lead * 0.33333334f;
    float d[3];
    d[0] = lead * p->m_f8C + p->m_f74;      // P10: the lead point rounded to the floats d[] first, then the
    d[1] = lead * p->m_f90 + p->m_f78;      // ship's position subtracted (the original's two steps, 53-bit)
    d[2] = lead * p->m_f94 + p->m_f7C; SimSub3(d, d, u->m_Frame.t);
    float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
    u = (CSimUnit *)me->m_nF8;
    float fwd = d[0] * u->m_Frame.r.m[0][2] + d[2] * u->m_Frame.r.m[2][2];
    float side = d[0] * u->m_Frame.r.m[0][0] + d[2] * u->m_Frame.r.m[2][0];
    float v;
    if ((p->m_nFlags & 3) || p->m_fDist > 2000.0f)
        v = 25.749968f;
    else {
        v = p->m_fSpeed + 2.5749967f;
        if (v < 6.179992f)
            v = 6.179992f;
    }
    if (!(fwd <= -100.0f)) {
        if (!(p->m_fDist > 500.0f) || !(p->m_fDist < 3000.0f) || !state || *state == 0) {
            float r = side * -4.0f;
            if (r < -1.0f)
                r = -1.0f;
            else if (r > 1.0f)
                r = 1.0f;
            *rudder = r;
        } else {
            float r = -side;
            *rudder = r;
            if (r * *state < 0 && fabs(*state) < fabs(r))
                *state = -*state;
            *rudder = *state < 0 ? -1.0f : 1.0f;
        }
    } else {
        *rudder = (-side < 0 ? -1.0f : 1.0f) * 0.8f;
        v = 25.749968f;
    }
    float lat = fabs(side) * dist;
    volatile float lon = fwd * dist;        // P10: the original tests the float in memory (rounded): 53-bit
#define g ((CAIShipGroup *)me->m_p164)      // P10: read in the branches only, as the original
    if (lon <= -50.0f || dist > 600.0f) {
        if (STAB_SEL(g && g->m_Link.m_pTarget == me && g->m_Link.m_pTarget, g->m_Link.m_pTarget == me && g->m_Link.m_pTarget))   // SIM-05: no hunt group
            SimUnlink(&g->m_Link);
    } else if (lon >= 50.0f && STAB_SEL(lon < 500.0f && g, lon < 500.0f)) {   // SIM-05: no hunt group
        sRefTarget *t = g->m_Link.m_pTarget;
        if (!t)
            g->m_Link.Set(me);
        else if (t != me) {
            v = 0;
            goto done;
        }
    }
#undef g
    if (lat < 200.0f && fabs(lon) < 200.0f && (v = 25.749968f, !(p->m_nFlags & 1) || p->m_f78 < -7.0f)) {
        u = (CSimUnit *)me->m_nF8;
        char *s = (char *)u;
        if (fabs(lon - *(float *)(s + 0x114)) < 100.0f && *(float *)(s + 0x2A8) > 3.089996f && me->m_fC0 < -15.0f) {
            int n = 4;
            if (!(p->m_f10 < 60.0f))
                n = 2;
            float rate = SimMax(200.0f / (n * *(float *)(s + 0x2A8)) - 0.5f, 2.0f);
            for (SSimAutoList *e = *(SSimAutoList **)(s + 0x330); e; e = (SSimAutoList *)e->next) {
                CSimAIWpn *w = (CSimAIWpn *)e->m_nC;
                if (!*(int *)((char *)w + 0xDC) && SimRandExp() * rate < dt)
                    w->Fire(0, 1, SimClamp(SimRandom(-25.0f, 25.0f) - p->m_f78, 0, me->m_f168));
            }
            *rudder = 0;
        }
        volatile float along = fabs(fwd) * dist;   // P10: stored and reloaded, as the original
        if (along < 50.0f && lat < 150.0f) {
            float k = *(float *)((char *)me->m_nF8 + 0x2A8) * 0.04f;
            if (!(k < 2.0f))
                k = 2.0f;
            for (SSimAutoList *e = *(SSimAutoList **)((char *)me->m_nF8 + 0x334); e; e = (SSimAutoList *)e->next) {
                CSimAIWpn *w = (CSimAIWpn *)e->m_nC;
                if (!*(int *)((char *)w + 0xDC) && *(float *)((char *)w + 0xE8) == 0 && SimRandExp() < k * dt)
                    ((CSimAIKGun *)w)->Fire(0, 1, SimClamp(SimRandom(-25.0f, 25.0f) - p->m_f78, 0, me->m_f168), lat);   // P10: the throw distance, as the original
            }
            *rudder = 0;
        }
        SSimAutoList *h = *(SSimAutoList **)((char *)me->m_nF8 + 0x338);
        if (h && lat < 30.0f) {
            CSimAIWpn *w = (CSimAIWpn *)h->m_nC;
            char *wc = (char *)w;
            if (!*(int *)(wc + 0x14C)) {
                if (*(int *)(wc + 0xB4) && *(float *)(wc + 0xB8) - 30.0f < along && along < *(float *)(wc + 0xB8) + 30.0f) {
                    w->Launch(1, 0, 0);
                    sVirtual *net = *(sVirtual **)((char *)me->m_nF8 + 0x344);
                    if (net)
                        net->Message(0x11, (unsigned int)me->target, (unsigned int)me->target);
                }
                if (!*(int *)(wc + 0x14C))
                    goto done;
            }
            *rudder = 0;
            v = 0.5f - *(float *)((char *)me->m_nF8 + 0x2A8);
        }
    }
done:
    *speed = SimAIShipThrottle((CSimUnit *)me->m_nF8, v);
}

// The steering: without orders the next waypoint (or the formation station: escorts may break off
// on a sweep), else the current order; slot 3 of the ship sets the rudder, slot 41 the throttle
// (less while flooding).  Evading (+0x148) turns hard away at full speed.
// FUNCTION: SH3SIM 0x1001cab0
void cmdr_AIShip::vf37(float dt)
{
    CAIShipOrder *o = (CAIShipOrder *)m_p14C;
    float rudder = 0;
    float speed = 0;
    if (!o) {
        CSimUnit *u = (CSimUnit *)m_nF8;
        SAIGroup *g = *(SAIGroup **)((char *)u + 0x130);
        if (g->m_nWaypoint < g->m_nWaypoints) {
            SSimPos *w = (SSimPos *)g->m_ppWaypoints[g->m_nWaypoint];
            sObject *o0 = *(sObject **)((char *)m_pGame->m_pScene + 0x2240);
            float d[3];
            volatile float *vd = d; vd[0] = (float)(w->x - o0->local.t[0] * 10.0f); vd[1] = w->y - o0->local.t[1] * 10.0f;   // P10: the original's
            vd[2] = (float)(w->z - o0->local.t[2] * 10.0f); vd[0] = vd[0] - u->m_Frame.t[0]; vd[1] = vd[1] - u->m_Frame.t[1]; vd[2] = vd[2] - u->m_Frame.t[2];   // steps, each stored:
            vd[1] = 0;                              // the double minus the origin, then the ship
            float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
            SAIFormation *f = m_pGroup->m_pFormation;
            cmdr_AIShip *l;
            if (!f || !f->m_pLeader || f->m_pLeader == m_pGroup || STAB_SEL((l = (cmdr_AIShip *)f->m_pLeader->m_pCmdr) == this || !l, (l = (cmdr_AIShip *)f->m_pLeader->m_pCmdr) == this)) {   // SIM-04: no leader commander: own steering
                u = (CSimUnit *)m_nF8;
                speed = (float)(*(float *)((char *)*(SAIGroup **)((char *)u + 0x130) + 0x7C) * 0.51499933f) /   // P10: the product
                        *(float *)((char *)(*(SShipRecView **)((char *)u + 0x320))->m_pOwner + 0x18);   // first, as the original
                rudder = (d[2] * u->m_Frame.r.m[0][2] - d[0] * u->m_Frame.r.m[2][2]) * 4.0f;
                if (!(*(SAIGroup **)((char *)u + 0x130))->m_pFormation)
                    rudder = SimClamp(rudder, -1.0f, 1.0f);
                else
                    rudder = SimClamp(rudder, -0.5f, 0.5f);
            } else {
                float k = SimAIShipKeep(this, l, &m_f16C, &speed, &rudder);
                *(float *)&m_n184 = k;
                if (m_nKind == 2 && k < 50.0f && SimRandExp() < dt * 0.00083333335f) {
                    CAIShipGo *go = new CAIShipGo;
                    go->m_f24 = (float)fabs(*(float *)((char *)l->m_nF8 + 0x2A8)) + 2.5749967f;
                    float *v = &go->m_f10;
                    SimAIShipDir(this, v);
                    SimMadV(v, ((CSimUnit *)l->m_nF8)->m_vV, v, go->m_f24);
                    go->m_f14 = 0;
                    SimMadV(v, ((CSimUnit *)m_nF8)->m_Frame.t, v, SimRandom(0.8f, 1.2f) * 800.0f);
                    go->m_f28 = (SimRandom(-1.0f, 1.0f) < 0 ? -1.0f : 1.0f) * 0.86f;   // P10: the original's forms (NaN)
                    SimAIShipAppend(this, go);
                }
            }
            if (dist < 1000.0f)
                NextWaypoint();
        }
    } else {
        switch (o->m_nType) {
        case 1: {
            CAIShipGo *go = (CAIShipGo *)o;
            CSimUnit *u = (CSimUnit *)m_nF8;
            speed = SimAIShipThrottle(u, go->m_f24);
            float d[3];
            d[2] = go->m_f18 - u->m_Frame.t[2];
            d[0] = go->m_f10 - u->m_Frame.t[0];
            d[1] = 0;
            float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
            m_f17C = d[1];
            m_f178 = d[0];
            m_f180 = d[2];
            float c = d[2] * ((CSimUnit *)m_nF8)->m_Frame.r.m[0][2] - d[0] * ((CSimUnit *)m_nF8)->m_Frame.r.m[2][2];
            if (go->m_f28 == 0)
                rudder = SimClamp(c * 4.0f, -1.0f, 1.0f);
            else {
                if (c * go->m_f28 < 0 && fabs(go->m_f28) < fabs(c))
                    go->m_f28 = -go->m_f28;
                rudder = go->m_f28 < 0 ? -1.0f : 1.0f;
            }
            if (!(dist < go->m_f20))
                break;
            delete o;
            break;
        }
        default:
            delete o;
            break;
        case 2:
            Engage(&((CAIShipPos *)o)->m_f10, 0, 0);
            delete o;
            break;
        case 3:
            if (m_nFC && ((CAIPoint *)m_nFC)->m_Link.m_pTarget) {
                SimAIShipAttack(this, (CAIPoint *)m_nFC, &((CAIShipTurn *)o)->m_f10, &rudder, &speed, dt);
                break;
            }
            delete o;
            break;
        case 4:
            if (!m_nFC)
                delete o;
            else
                SimAIShipStation(this, (CAIPoint *)m_nFC, &rudder, &speed, ((CAIShipWait *)o)->m_f10);
            break;
        case 5: {
            CAIShipZig *z = (CAIShipZig *)o;
            speed = SimAIShipThrottle((CSimUnit *)m_nF8, z->m_f14);
            SimApproach(&z->m_f10, 0, 1.0f / z->m_f18, dt);
            rudder = z->m_f10;
            if (rudder == 0)
                delete o;
            break;
        }
        case 6:
            SimAIShipFollow(this, &rudder, &speed);
            break;
        }
    }
    if (m_n148) {
        float s = speed;
        rudder = -(rudder < 0 ? -1.0f : 1.0f);
        speed = -1.0f;
        if (!(s < 0))
            speed = 1.0f;
    }
    float r = rudder * 0.6981317f;
    ((CSimUnit *)m_nF8)->Message(0, *(unsigned int *)&r, 0);
    float fl = *(float *)&m_n190 < 0.5f ? *(float *)&m_n190 : 0.5f;
    if (speed < -1.0f)
        speed = -1.0f;
    else if (speed > 1.0f)
        speed = 1.0f;
    ((CSimShipView *)m_nF8)->Stop((1.0f - (fl + fl)) * speed, -1);
}

bool SimAIHostile(cmdr_AIUnit *me, cmdr_AIUnit *u);   // 0x1001e310 (AIUnit.cpp)

// The sim's hit manager (CGameSim +0x818: slot 17 its colliders, each with slot 17 a probe) and
// terrain (+0x79C, +8: slot 1 the height).   // FITTED views
struct SSimProbe
{
    int   m_n0;
    float m_vP[3];                          // +0x04 from
    float m_vD[3];                          // +0x10 direction
    int   m_n1C;
    float m_fLen;                           // +0x20
    int   m_n24;
};
class CSimProbeCtl
{
public:
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14();
    virtual void v15(); virtual void v16();
    virtual SSimAutoList *Probe(SSimProbe *p);                              // 17
}; class CSimProbeMgr { public: virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4(); virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9(); virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14(); virtual void v15(); virtual void v16(); virtual SSimAutoList *Probes(); };  // m_pGame+0x818: slot 17 takes NO argument (the original pushes none; passing one unbalanced vf38's stack: crash 2026-11-26)
class CSimHeight
{
public:
    virtual void v0();
    virtual float Height(double x, double z);                               // 1
};

// Collision avoidance (unit_Ship's raw offsets: +0x188 length, +0x18C beam, +0x17C mass,
// +0x180 draught, +0x1AC): against every unit of CSimController::s_p44980 within reach that is
// not an airplane or a hostile submarine, steer off the nearest crossing (SimAsin of the miss
// distance) and slow down or back off before the earliest collision; back off before a collider
// ahead (hit manager probe) and from shallow water on either side.
// FUNCTION: SH3SIM 0x1001d110
void cmdr_AIShip::vf38()
{
#define SHIP_F(u, o) (*(float *)((char *)(u) + (o)))
    float rec0 = **(float **)((char *)m_nF8 + 0x320);
    float speed = 3.402823466e+38f;
    float rudder = 3.402823466e+38f;
    float bestD = 3.402823466e+38f;
    float bestT = 3.402823466e+38f;
    for (SSimAutoList *e = (SSimAutoList *)s_p44980; e; e = (SSimAutoList *)e->next) {
        CSimUnit *o = (CSimUnit *)e->m_nC;
        CSimUnit *s = (CSimUnit *)m_nF8;
        float dx = o->m_Frame.t[0] - s->m_Frame.t[0];
        float dz = o->m_Frame.t[2] - s->m_Frame.t[2];
        float d2 = dx * dx + dz * dz;
        float rr = SHIP_F(s, 0x188) + SHIP_F(o, 0x188);
        if (!(rr > 400.0f))     // P10: the original's NaN-aware forms in this function (NaN: as the original)
            rr = 400.0f;
        SAIGroup *g;
        cmdr_AIUnit *c;
        if (!(d2 > rr * rr) && !(d2 < 0.1f) && (*(int *)((char *)o + 0x130) || !(SHIP_F(o, 0x17C) < 2000.0f)) &&
            !o->IsKindOf(0x393E3683) &&
            (!o->IsKindOf(0x2E7A6593) || (g = *(SAIGroup **)((char *)o + 0x130)) == 0 || (c = g->m_pCmdr) == 0 ||
             !SimAIHostile(this, c) || !(SHIP_F(m_nF8, 0x17C) > 812837.6f)) &&
            !(((CSimUnit *)m_nF8)->m_Frame.t[1] - SHIP_F(m_nF8, 0x180) > o->m_Frame.t[1] - SHIP_F(o, 0x180) + SHIP_F(o, 0x1AC) + 20.0f)) {
            float d = SimFastSqrt(d2);
            float inv = 1.0f / d;
            dx *= inv;
            dz = inv * dz;
            float rv[3];
            rv[0] = ((CSimUnit *)m_nF8)->m_vV[0] - o->m_vV[0];
            rv[1] = 0;
            rv[2] = ((CSimUnit *)m_nF8)->m_vV[2] - o->m_vV[2];
            float close = rv[0] * dx + rv[2] * dz;
            float t;
            if (!(close <= 0.1f))
                t = d / close;
            else
                t = 1.7014117e+38f;
            s = (CSimUnit *)m_nF8;
            if (d <= bestD && (SHIP_F(s, 0x2A8) < 0.51499933f || dx * s->m_vV[0] + dz * s->m_vV[2] > 0)) {
                Normalize(*(float (*)[3])rv, *(float (*)[3])rv);
                float cr = rv[0] * dz - rv[2] * dx;
                float a = SHIP_F(m_nF8, 0x188) > SHIP_F(m_nF8, 0x18C) ? SHIP_F(m_nF8, 0x188) : SHIP_F(m_nF8, 0x18C);
                float b = SHIP_F(o, 0x188) > SHIP_F(o, 0x18C) ? SHIP_F(o, 0x188) : SHIP_F(o, 0x18C);
                float m = (fabs(cr) * d - (b + a) * 0.5f) - 200.0f;
                if (m < 0) {
                    float sg = -1.0f;
                    if (!(cr < 0))
                        sg = 1.0f;
                    float as = SimAsin(inv * m);
                    rudder = as * sg + as * sg;
                    bestD = d;
                }
            }
            if (t <= bestT) {
                s = (CSimUnit *)m_nF8;
                float hs = fabs(dx * s->m_Frame.r.m[0][2] + dz * s->m_Frame.r.m[2][2]) * SHIP_F(s, 0x188) * 0.5f;
                if (hs < SHIP_F(s, 0x18C))
                    hs = SHIP_F(s, 0x18C) * 0.5f;
                float ho = fabs(dx * o->m_Frame.r.m[0][2] + dz * o->m_Frame.r.m[2][2]) * SHIP_F(o, 0x188) * 0.5f;
                if (ho < SHIP_F(o, 0x18C))
                    ho = SHIP_F(o, 0x18C) * 0.5f;
                if (!(close > 0))
                    close = 0;
                float m = close * 15.0f + 100.0f;
                float lim = m + ho + hs;
                if (!(d < lim) || ((s = (CSimUnit *)m_nF8, !(SHIP_F(s, 0x2A8) < 0.5f)) && !(dx * s->m_vV[0] + dz * s->m_vV[2] > 0))) {
                    if (rec0 != 0 && SHIP_F(o, 0x2A8) < 0.5f && SHIP_F(m_nF8, 0x2A8) < 0.5f && fabs(rudder) > 0.08726646f) {
                        speed = -2.0599973f / SHIP_F(*(char **)(*(char **)((char *)m_nF8 + 0x320) + 4), 0x18);
                        bestT = t;
                    }
                } else {
                    float f = dx * ((CSimUnit *)m_nF8)->m_Frame.r.m[0][2] + dz * ((CSimUnit *)m_nF8)->m_Frame.r.m[2][2];
                    if (!(f <= 0)) {
                        if (d < m * 0.5f + ho + hs || SHIP_F(s, 0x2A8) < 0.51499933f || SHIP_F(s, 0x17C) <= SHIP_F(o, 0x17C)) {
                            bestT = t;
                            speed = (lim - d) / m * -2.0f;
                        }
                    } else {
                        speed = 1.0f;
                        bestT = t;
                    }
                }
            }
        }
    }
    CSimUnit *s = (CSimUnit *)m_nF8;
    if (**(float **)((char *)s + 0x320) != 0 || fabs(SHIP_F(s, 0x2A8)) > 0.51499933f) {
        CSimProbeMgr *hm = *(CSimProbeMgr **)((char *)m_pGame + 0x818);
        if (hm) {
            SSimProbe p;
            p.m_vD[0] = s->m_Frame.r.m[0][2];
            sObject *obj = (sObject *)((CSimController *)m_Link.m_pTarget)->target;
            p.m_vD[1] = s->m_Frame.r.m[1][2];
            p.m_vD[2] = s->m_Frame.r.m[2][2];
            if (SHIP_F(s, 0x2A8) < 0) {
                p.m_vD[0] *= -1.0f;
                p.m_vD[1] *= -1.0f;
                p.m_vD[2] *= -1.0f;
            }
            p.m_n1C = 0;
            p.m_fLen = (SHIP_F(s, 0x188) * 0.6f + fabs(SHIP_F(s, 0x2A8)) * 30.0f) * 0.1f;
            p.m_vP[2] = obj->world.t[2];
            p.m_vP[0] = obj->world.t[0];
            p.m_n0 = 0;
            p.m_vP[1] = (*(float *)((char *)obj->geometry + 0x74) + obj->world.t[1]) - 0.1f;
            p.m_n24 = 0;
            for (SSimAutoList *e = hm->Probes(); e; e = (SSimAutoList *)e->next) {
                if (((CSimProbeCtl *)e->m_nC)->Probe(&p))
                    speed = SimAIShipThrottle((CSimUnit *)m_nF8, -0.5f);
            }
        }
        char *tr = *(char **)((char *)m_pGame + 0x79C);
        CSimHeight *h;
        if (tr && (h = *(CSimHeight **)(tr + 8)) != 0) {
            float side = -1.0f;
            do {
                CSimUnit *u = (CSimUnit *)m_nF8;
                float k = side * SHIP_F(u, 0x188) * 0.65f;
                volatile float px = u->m_Frame.r.m[0][2] * k + u->m_Frame.t[0]; px = u->m_vV[0] * 30.0f + px;   // P10: the
                sObject *o0 = *(sObject **)((char *)m_pGame->m_pScene + 0x2240);   // original rounds the probe point to float,
                float pz1 = u->m_Frame.r.m[2][2] * k + u->m_Frame.t[2]; volatile float pz = u->m_vV[2] * 30.0f + pz1;   // then
                double wx = o0->local.t[0] * 10.0f + px;                           // the world position in the register
                double wz = o0->local.t[2] * 10.0f + pz;                           // against double bounds
                if (wx > 2.16e7)
                    wx -= 4.32e7;
                if (wx < -2.16e7)
                    wx += 4.32e7;
                if (wz > 1.08e7)
                    wz -= 2.16e7;
                if (wz < -1.08e7)
                    wz += 2.16e7;
                float ht = h->Height(wx, wz);
                if (((CSimUnit *)m_nF8)->m_Frame.t[1] - SHIP_F(m_nF8, 0x180) - 1.0f < ht) {
                    u = (CSimUnit *)m_nF8;
                    speed = (-0.5f - SHIP_F(u, 0x2A8)) * side * 0.970875f + SHIP_F(u, 0x2A8) / SHIP_F(u, 0x318);
                }
                side += 2.0f;
            } while (side < 2.0f);
        }
    }
    if (rudder != 3.402823466e+38f)
        ((CSimUnit *)m_nF8)->Message(0, *(unsigned int *)&rudder, 0);
    if (speed != 3.402823466e+38f)
        ((CSimShipView *)m_nF8)->Stop(speed, -1);
#undef SHIP_F
}

// The ship's damage (+0x18C, unit_Ship's raw offsets: the two hull parts +0x2D4/+0x2D8, the
// engines' records +0x320/+0x324 and the compartments +0x298/+0x29C) and the flooding
// (+0x190, weighted).  The first damage in a formation makes the ship leave it; 80% damage or a
// list past 60 degrees makes the commander leave the ship.
// FUNCTION: SH3SIM 0x1001da20
void cmdr_AIShip::vf39()
{
    float old = *(float *)&m_n18C;
    char *s = (char *)m_nF8;
    float *dmg = (float *)&m_n18C;
    *dmg = **(float **)(*(char **)(s + 0x2D4) + 0xA4);
    if (*(char **)(s + 0x2D8))
        *dmg = (*dmg + **(float **)(*(char **)(s + 0x2D8) + 0xA4)) * 0.5f;
    for (int i = 0; i < *(int *)((char *)m_nF8 + 0x324); i++) {
        char *r = *(char **)(s + 0x320) + i * 0x20;
        *dmg += 1.0f - (1.0f - *(*(float ***)(*(char **)(r + 4) + 0xC))[i]) * (1.0f - **(float **)(*(char **)(r + 0x10) + 0xA4));
    }
    float w = 0;
    float *flood = (float *)&m_n190;
    *flood = 0;
    for (int j = 0; j < *(int *)((char *)m_nF8 + 0x29C); j++) {
        char *c = *(char **)(s + 0x298) + j * 0x14;
        if (**(float **)(c + 0x10) != 0) {
            *flood += **(float **)(c + 0x10) * *(float *)(c + 0xC);
            w += *(float *)(c + 0xC);
        }
    }
    float d = (*dmg += w);
    if (d != 0) {
        if (m_pGroup->m_pFormation && old == 0) {
            LeaveFormation();
            while (m_p14C)
                delete m_p14C;
            if (m_p164)
                Unfollow();
            while (m_p160)
                delete m_p160;
        }
        if (w >= 0.8f || ((CSimUnit *)m_nF8)->m_Frame.r.m[1][1] < 0.5f)   // P10: the flooding weight, as the original (not d)
            Leave(0);
    }
}

// Retarget the link and move the counted reference (the old target's count down, the new one's up).
// FUNCTION: SH3SIM 0x1001dc30
void CSimCountLink::Set(sRefTarget *t, int *count)
{
    if (m_pCount != count) {
        if (m_pCount)
            --*m_pCount;
        m_pCount = count;
        if (count)
            ++*count;
    }
    if (m_pTarget != t) {
        Remove();
        m_pTarget = t;
        if (t)
            Link((sAutoList **)&t->subObjects);
        else
            Notify();
    }
}

// FUNCTION: SH3SIM 0x1001dcf0
CSimCountLink::~CSimCountLink()
{
    Clear();
}
// FUNCTION: SH3SIM 0x1001dca0 ?Clear@CSimCountLink@@
//   CSimCountLink::Clear (gap2)
