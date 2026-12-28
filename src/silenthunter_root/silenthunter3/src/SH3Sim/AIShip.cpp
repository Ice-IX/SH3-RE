// AIShip.cpp - cmdr_AIShip, the ship AI commander (our file name; the runtime class name
// "cmdr_AIShip" and its description are attested).  TU 19 of the map in re/archive/docs/sh3sim.md:
// about 0x10018f60-0x1001ddbf (the class ctor 0x10019340 is the anchor).  Member names are ours
// (Sim/AICmdr.h).
//
// Image: SH3Sim.act.  In game terms: the AI captain of a surface ship (merchant or warship).  On top
// of cmdr_AIFight's detection and gunnery it:
// - steers: the group's waypoints, or a station in the formation (the offset to the leader kept
//   in the leader's heading frame), or the current order of its order list (go to, hold/search,
//   turn away, wait, zigzag, follow, station, attack), plus collision and shallow-water avoidance
//   (AvoidCollisions);
// - spots incoming torpedoes (Scan): the "noise sources" it scans are the running torpedoes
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
// - watches its own damage and flooding (CheckDamage): the first damage breaks a ship out of its
//   formation; 80% damage or a list past 60 degrees makes the commander leave the ship (the AI
//   stops controlling it).
// The detailed rules and constants are at each function below.
#include "AICmdr.h"
#include "SimUnit.h"
#include "Hydro.h"     // obj_Hydro, unit_Ship (the ships' fields)
#include "AIShipParts.h"   // CAIShipGroup, CAIShipOrder (shared with sh3.exe's mod API)
#include "Amun.h"      // CSimAmmo (SIMMSG_AMMOHIT's round)
#include "SimAIHost.h"   // cmdr_AIUnit::AIHost: the mission's CMisUnitsConfig
#include "SimAttached.h"   // CSimAttached::m_pCrewFactor (the weapons' skill)
#include "SimMath.h"
#include <math.h>
#include "../Stability/Stability.h"
STAB_SWITCH(FixAswWaitAndListen, 0)
STAB_SWITCH(FixAIAfterLoad, 1)            // AI-01
// The AI's tunables (5E E2): a tunable's value as a float or an int (the plain constant without the mod API)
#if defined(SH3MOD_DLL)
#include "../ModApi/ModTunableTable.h"
#define AI_TUNED(index, def)        ((float)SH3MOD_TUNED(index, def))
#define AI_TUNED_INT(index, def)    ((int)SH3MOD_TUNED(index, def))
#else
#define AI_TUNED(index, def)        (def)
#define AI_TUNED_INT(index, def)    (def)
#endif
#define AI_NIGHT                    AI_TUNED(SH3TUN_AI_NIGHT_LIGHT, 0.21f)
#define AI_SHIP_PRIORITY(o, t)      AI_TUNED_INT(SH3TUN_AI_SHIP_PRIORITY + (o) * 7 + (t), g_aAIShipPrio[o][t])
extern float g_fSimNullRef;               // 0x10045990 (Torpedo.cpp)

// The ships as obj_Hydro / unit_Ship (Sim/Hydro.h).  The length and beam are floats held in ints.
#define AIHydro(u)      ((obj_Hydro *)(u))
#define AIShipOf(u)     ((unit_Ship *)(u))
#define AIHydroLen(u)   (AIHydro(u)->m_fLength)
#define AIHydroBeam(u)  (AIHydro(u)->m_fBeam)

class CAIShipTurn : public CAIShipOrder     // 0x14 bytes, vftable 0x10036c48
{
public:
    float  m_fTurn;                         // +0x10  signed
    CAIShipTurn() { m_nType = 3; m_fTurn = 0; }
};

class CAIShipWait : public CAIShipOrder     // 0x14 bytes, vftable 0x10036c34
{
public:
    float  m_fTime;                         // +0x10  seconds
    CAIShipWait() { m_nType = 4; m_fTime = 600.0f; }
};

class CAIShipZig : public CAIShipOrder      // 0x1c bytes, vftable 0x10036c0c
{
public:
    float  m_fSide, m_fSpeed, m_fTime;      // +0x10
    CAIShipZig() { m_nType = 5; m_fSide = 1.0f; m_fSpeed = 4.634994f; m_fTime = 900.0f; }
};

class CAIShipPosBase : public CAIShipOrder
{
public:
    float  m_fX, m_fY, m_fZ;                // +0x10  a position
    bool   m_unused_1C;                     // +0x1C  set false by the ctor; nothing reads it (all modules checked)
    CAIShipPosBase() { m_fX = m_fY = m_fZ = 0; m_unused_1C = false; }
};

class CAIShipPos : public CAIShipPosBase    // 0x20 bytes, vftable 0x10036d60
{
public:
    CAIShipPos() { m_nType = 2; }
};

class CAIShipGo : public CAIShipPosBase     // 0x2c bytes, vftable 0x10036d74
{
public:
    float  m_fRadius;                       // +0x20  the arrival distance (300)
    float  m_fSpeed;                        // +0x24
    float  m_fSide;                         // +0x28  the turn side (its sign)
    CAIShipGo();       // 0x100192e0
    inline CAIShipGo(int) { m_nType = 1; m_fRadius = 300.0f; m_fSpeed = 7.7249904f; m_fSide = 0; }   // the inline form used by ReportContact
};

// SimRandom with constant bounds, inline.
inline float SimRandomI(float lo, float hi)
{
    if (lo >= hi)
        return hi;
    double r = Random32() * (1.0 / 4294967296.0);
    return (float)(r * (hi - lo)) + lo;
}

#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp
#include "../Sim/SimScene.h"   // CGameSim (ours)
#include "../game/Terrain.h"    // CTerrain::m_tiles
#include "../game/TerUtils.h"   // CTerrainTiles::GetHeight (was the CSimHeight view)


inline float SimClampI(float x, float lo, float hi) { if (x < lo) return lo; if (x > hi) return hi; return x; }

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
    m_fSinceRefresh = 0;
    while (m_pMembers)
        ((cmdr_AIShip *)m_pMembers->m_nMember)->Unfollow();
}

// Take a member's contact of the same unit: a newer one (higher level, or more than a second
// younger) is copied into the member's point (keeping its age and flags); the youngest becomes
// the group's contact, whose level does not drop for a minute.
// FUNCTION: SH3SIM 0x10019130
void CAIShipGroup::Merge(CAIPoint *p)
{
    CAIPoint *best = 0;
    for (SSimAutoList *m = m_pMembers; m; m = (SSimAutoList *)m->next) {
        CAIPoint *q = (CAIPoint *)((cmdr_AIShip *)m->m_nMember)->m_nTargetPoint;
        if (q && q->m_Link.m_pTarget == p->m_Link.m_pTarget) {
            if (p->m_nLevel > q->m_nLevel || (p->m_nLevel == q->m_nLevel && p->m_fUnseenTime + 1.0f < q->m_fUnseenTime)) {
                float t = q->m_fUnseenTime;
                unsigned int f = q->m_nFlags;
                q->CopyFrom(p);
                q->m_fUnseenTime = t;
                q->m_nFlags = f;
            } else if (!best || best->m_fUnseenTime > q->m_fUnseenTime)
                best = q;
        }
    }
    if (best) {
        int n = m_Point.m_nLevel;
        m_Point.CopyFrom(best);
        if (n > m_Point.m_nLevel && m_fSinceRefresh < 60.0f) {
            m_Point.m_nLevel = n;
            return;
        }
        m_fSinceRefresh = 0;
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
        cmdr_AIShip *c = (cmdr_AIShip *)m->m_nMember;
        if (*(float *)&c->m_nDamageBits != 0 || !c->m_pOrders ||
            (m_Point.m_Link.m_pTarget && (!c->m_nTargetPoint ||
              ((CAIPoint *)c->m_nTargetPoint)->m_Link.m_pTarget != m_Point.m_Link.m_pTarget)) ||
            (!m_Point.m_Link.m_pTarget && c->m_nTargetPoint && ((CAIPoint *)c->m_nTargetPoint)->m_Link.m_pTarget))
            c->Unfollow();
    }
    if (m_pMembers) {
        m_fSinceRefresh += dt;
        return true;
    }
    return false;
}

// FUNCTION: SH3SIM 0x100192e0
CAIShipGo::CAIShipGo()
{
    m_fSide = 0;
    m_nType = 1;
    m_fRadius = 300.0f;
    m_fSpeed = 7.7249904f;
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
    m_nShip = 0;
    m_nTargetPoint = 0;
    m_nTorpedoSeen = 0;
    m_pOrders = 0;
    m_pLedGroups = (sVirtual *)(m_pFollowGroup = 0);
    m_List2.m_nMember = (intptr_t)this;
    m_fMaxDCDepth = 100.0f;
    m_fStationSide = m_fStationUp = m_fStationAlong = 0;
    m_fHeadingX = m_fHeadingY = m_fHeadingZ = 0;
    m_nStationDistBits = 0;
    m_nNextDamageCheckBits = 0;
    m_nDamageBits = m_nFloodBits = 0;
}

cmdr_AIShip::cmdr_AIShip(cmdr_AIShip &other) : cmdr_AIFight(other)
{
    m_nShip = 0;
    m_nTargetPoint = 0;
    m_nTorpedoSeen = 0;
    m_pOrders = 0;
    m_List2.m_nMember = (intptr_t)this;
    m_pLedGroups = (sVirtual *)(m_pFollowGroup = 0);
    m_fMaxDCDepth = m_pGame->m_time.wYear < AI_TUNED_INT(SH3TUN_AI_CHARGE_DEPTH_YEAR, 1942) ?
                    AI_TUNED(SH3TUN_AI_CHARGE_DEPTH_EARLY, 100.0f) : AI_TUNED(SH3TUN_AI_CHARGE_DEPTH_LATE, 500.0f);
    m_fStationSide = m_fStationUp = m_fStationAlong = 0;
    m_fHeadingX = m_fHeadingY = m_fHeadingZ = 0;
    m_nStationDistBits = 0;
    m_nNextDamageCheckBits = 0;
    m_nDamageBits = m_nFloodBits = 0;
}

// FUNCTION: SH3SIM 0x10019600
cmdr_AIShip::~cmdr_AIShip()
{
    if (m_bStarted) {
        while (m_pOrders)
            delete m_pOrders;
        if (m_pFollowGroup)
            Unfollow();
        while (m_pLedGroups)
            delete m_pLedGroups;
    }
}

// Drop a link that targets t (the leader's follow link, +0x14 of its record).   // our name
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
        while (m_pOrders)
            delete m_pOrders;
        m_List2.Remove();
        if (m_pFollowGroup) {
            SimLinkDrop(&m_pFollowGroup->m_Link, this);
            m_pFollowGroup = 0;
        }
    }
}

// FUNCTION: SH3SIM 0x1001a800
void cmdr_AIShip::DropFollowers()
{
    if (m_pFollowGroup)
        Unfollow();
    while (m_pLedGroups)
        delete m_pLedGroups;
}

// The fire priority of a target kind for the commander kind (ChooseTarget).   // our name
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
    CSimUnit *u = (CSimUnit *)s->m_nShip;
    CUnitGroup *f = AIHydro(u)->m_p->m_pGroup;
    if (f) {
        c[0] = c[1] = c[2] = 0;
        int n = 0;
        for (int i = 0; i < f->m_units.m_size; i++) {
            cmdr_AIShip *m = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
            if (m && *(float *)&m->m_nDamageBits == 0 && m->m_nKind != 2) {
                CSimUnit *mu = (CSimUnit *)m->m_nShip;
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
    CSimUnit *u = (CSimUnit *)s->m_nShip;
    if (AIHydro(u)->m_p->m_pGroup) {
        SimAIShipCenter(s, d);
        u = (CSimUnit *)s->m_nShip;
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

// The ship (m_nShip); in a formation, the offset to the leader's position in the leader's heading
// frame, and the group's waypoints moved sideways by it; no orders, no followers.
// FUNCTION: SH3SIM 0x10019740
int cmdr_AIShip::Init()
{
    int r = cmdr_AIFight::Init();
    if (r)
        return r;
    if (!m_Link.m_pTarget->IsKindOf(0x2DD99997))
        { STAB_DO(extern float g_fSim108; for (SSimAutoList *w = m_pArmament->m_pWeapons; w; w = (SSimAutoList *)w->next) if (((CSimAttached *)w->m_nMember)->m_pCrewFactor == &m_fSkill) ((CSimAttached *)w->m_nMember)->m_pCrewFactor = &g_fSim108) return 1; }   // SIM-116: the commander is deleted
    m_nShip = (intptr_t)m_Link.m_pTarget;
    m_nStationDistBits = 0;
    m_fStationSide = m_fStationUp = m_fStationAlong = 0;
    m_fHeadingX = m_fHeadingY = m_fHeadingZ = 0;
    CUnitGroup *f = m_pRecord->m_pGroup;
    if (f && f->m_pLeader && f->m_pLeader != m_pRecord) {
        SSimFrame t;
        t.T().Init(true, false);
        CUnit *l = f->m_pLeader;
        sObject *o = m_pGame->m_loader->World();
        t.t[2] = (float)(l->m_dZ * 0.1 - o->local.t[2]);
        t.t[1] = l->m_fY * 0.1f - o->local.t[1];
        t.t[0] = (float)(l->m_dX * 0.1 - o->local.t[0]);
        t.T().Rotate(1, -(l->m_fHeading * 0.017453292f), 1);
        VectorInverseTransform(*(float (*)[3])&m_fStationSide, t.T(), ((sObject *)target)->local.t);
        m_fStationSide *= 10.0f;
        m_fStationUp *= 10.0f;
        m_fStationAlong *= 10.0f;
        float px = t.t[0] * 10.0f;
        float pz = t.t[2] * 10.0f;
        CUnit *g = AIHydro((void *)m_nShip)->m_p;
        for (int i = 0; i < g->m_waypoints.m_size; i++) {
            CWaypoint *w = g->m_waypoints.m_data[i];
            double x = w->m_dX;
            double z = w->m_dZ;
            float dx = (float)x - px;
            float dz = (float)z - pz;
            float l2 = dx * dx + dz * dz;
            float y;
            *(int *)&y = 0x5F3485BD - (*(int *)&l2 >> 1);
            float k = (1.5f - y * y * l2 * 0.5f) * m_fStationSide * y;
            w->m_dX = k * dz + (float)w->m_dX;
            w->m_dZ = (float)w->m_dZ - k * dx;
            g = AIHydro((void *)m_nShip)->m_p;
            px = (float)x;
            pz = (float)z;
        }
    }
    if (m_pRecord->m_bDockedShip)
        AIShipOf(m_nShip)->m_Engine.m_pOn = &g_fSimNullRef;
    while (m_pOrders)
        delete m_pOrders;
    DropFollowers();
    m_nNextDamageCheckBits = 0;
    m_nDamageBits = 0;
    m_nFloodBits = 0;
    return 0;
}

// AI-01 (FixAIAfterLoad): the end of a load makes every controller master (CSimNetCtl::ConfigObject(0) ->
// SIMMSG_SETNET -> Refresh), but the original CSimAIShipNet::Refresh does not set `running` again, and
// cmdr_AIUnit::Update has cleared it if the commander was updated while its unit was still a slave.  The
// shore battery's unit (unit_CostalDefense) has no network side, so it is never made master and its
// commander stops on the next frame.  Here, for a started commander that is master:
// - it must still drive its unit (Leave clears the record's commander and `running`: a commander that has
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
    CUnit *g = cmdr->m_pRecord;
    if (!unit || !g)
        return;
    SSimFound *rec = (SSimFound *)unit->Message(SIMMSG_QUERYKIND, SIMMSG_IID_TARGET, 0);   // the unit's live record (cleared with it)
    if (!rec || rec->m_p != g || SimUnitCmdr(g) != cmdr)
        return;
    if (g->m_nFlags & 1)   // AI-01: the unit is booked as sunk (CUnit::m_nFlags, RegisterKill): its commander stays stopped, as in v1.3, also with FixSunkShipsReturn off
        return;
    if (!unit->m_pNet)
        unit->m_bMaster = true;
    c->running = true;
}

// AI-01 (FixAIAfterLoad): the waypoint part of Init once more (SIMMSG_AI_RESHIFT).  While a save loads,
// Init runs inside sh3.exe's SetupUnit, before SetupGroup copies the leader's waypoints to the group's
// units, so the copies lack the sideways shift by the station offset.  sh3.exe sends the message right
// after the copy: the leader's record and the world origin are those Init saw; the station offset is
// Init's (m_fStationSide).
void cmdr_AIShip::ReshiftWaypoints()
{
    CUnitGroup *f = m_pRecord->m_pGroup;
    if (!f || !f->m_pLeader || f->m_pLeader == m_pRecord)
        return;
    CUnit *l = f->m_pLeader;
    sObject *o = m_pGame->m_loader->World();
    float px = (float)(l->m_dX * 0.1 - o->local.t[0]) * 10.0f;
    float pz = (float)(l->m_dZ * 0.1 - o->local.t[2]) * 10.0f;
    CUnit *g = AIHydro((void *)m_nShip)->m_p;
    for (int i = 0; g && i < g->m_waypoints.m_size; i++) {
        CWaypoint *w = g->m_waypoints.m_data[i];
        double x = w->m_dX;
        double z = w->m_dZ;
        float dx = (float)x - px;
        float dz = (float)z - pz;
        float l2 = dx * dx + dz * dz;
        float y;
        *(int *)&y = 0x5F3485BD - (*(int *)&l2 >> 1);
        float k = (1.5f - y * y * l2 * 0.5f) * m_fStationSide * y;
        w->m_dX = k * dz + (float)w->m_dX;
        w->m_dZ = (float)w->m_dZ - k * dx;
        g = AIHydro((void *)m_nShip)->m_p;
        px = (float)x;
        pz = (float)z;
    }
}

#if defined(SH3MOD_DLL)
// The mod API's AI unit controls (docs/modernization/MOD_API_STEP7_WORKPLAN.md WP2): the controls a mod set on this
// ship's unit.  Asked only while a mod controls a unit (SH3MOD_UNITS_CONTROLLED: the host is there and has one), so
// without a control the ships run exactly the game's code; the VC7.1 build has none of it.
#include "SimModHooks.h"
static bool ModUnitControl(cmdr_AIShip *me, SH3ModUnitControl *c)
{
    return me->m_pRecord && SH3MOD_UNIT_CONTROL(SH3MOD_UNIT_HANDLE(me->m_pRecord), c) == SH3MOD_OK;
}

// SH3OV_UNIT_AI (MOD_API_STEP5_WORKPLAN.md E1): asked only while a mod owns the role.
static SH3ModOverrideMatch ModAIMatch(cmdr_AIShip *me)
{
    CUnit *u = me->m_pRecord;
    SH3ModOverrideMatch m = { SH3SCOPE_SIDE | SH3SCOPE_CLASS | SH3SCOPE_UNITS, u ? (sh3i32)u->m_nSide : 0,
                              u ? u->m_pszClass : 0, SH3MOD_UNIT_HANDLE(u), 0, 0 };
    return m;
}
static SH3Unit ModPointUnit(intptr_t point)
{
    cmdr_AIUnit *u = point ? (cmdr_AIUnit *)((CAIPoint *)point)->m_Link.m_pTarget : 0;
    return u ? SH3MOD_UNIT_HANDLE(u->m_pRecord) : SH3_NO_UNIT;
}
static int s_modTask;                       // GroupTask (5E E2): the task ReportContact forms now, 0 for the game's
static int ModContacts(cmdr_AIShip *me)
{
    int n = 0;          // (a count for the mod, at most 1000: no walk the game itself needs)
    for (CAIPoint *p = me->m_pContacts; p && n < 1000; p = (CAIPoint *)p->next)
        n++;
    return n;
}
static __declspec(noinline) void ModAIThink(cmdr_AIShip *me)
{
    if (!me->m_pRecord)
        return;
    SH3ModOverrideMatch m = ModAIMatch(me);
    SH3AIThink t = { sizeof(t), m.unit, me->m_nKind, ModContacts(me), ModPointUnit(me->m_nTargetPoint) };
    SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_THINK, &t, 0);
}
// SH3EV_AI_STATE (5E E2): the ship's state, reported each frame while a mod listens; the host raises it on a change.
static __declspec(noinline) void ModAIState(cmdr_AIShip *me)
{
    const CAIShipGroup *g = (const CAIShipGroup *)me->m_pLedGroups;
    if (!g)
        g = me->m_pFollowGroup;
    int kind = g ? g->m_nType : 0;
    const CAIShipOrder *o = (const CAIShipOrder *)me->m_pOrders;
    SH3EvAIState ev = { sizeof(ev), SH3MOD_UNIT_HANDLE(me->m_pRecord), SH3AIST_PATROL, 0,
                        ModPointUnit(me->m_nTargetPoint), kind, o ? o->m_nType : SH3AIO_NONE };
    if (me->m_nTorpedoSeen)
        ev.state = SH3AIST_EVADE;
    else if (me->m_nTargetPoint || kind == 1 || kind == 2)
        ev.state = SH3AIST_ATTACK;
    else if (kind)
        ev.state = SH3AIST_SEARCH;
    else if (me->m_pContacts)
        ev.state = SH3AIST_ALERT;
    SH3MOD_DLL_RAISE(SH3EV_AI_STATE, &ev);
}
// A decision: the game's choice `game`, the owner's answer (AIAirplane.cpp asks through it too).
__declspec(noinline) int SimModAIDecide(cmdr_AIShip *me, int decision, int game, SH3Unit about, float damage,
                                        float flooding)
{
    if (!me->m_pRecord)
        return game;
    SH3ModOverrideMatch m = ModAIMatch(me);
    SH3AIDecide d = { sizeof(d), decision, m.unit, me->m_nKind, game, about, ModContacts(me), damage, flooding };
    SH3AIChoice c = { game, SH3_NO_UNIT };
    if (SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &c) != SH3MOD_OK)
        return game;
    return c.choice;
}
SH3Unit SimModAIPointUnit(intptr_t point)
{
    return ModPointUnit(point);
}
// A yes / no decision.
static bool ModAIDecide(cmdr_AIShip *me, int decision, bool game, float damage = 0.0f, float flooding = 0.0f,
                        SH3Unit about = SH3_NO_UNIT)
{
    return SimModAIDecide(me, decision, game ? 1 : 0, about, damage, flooding) != 0;
}
// SH3AD_GIVE_UP for a group whose Update reported it due: the game drops it as RunGroups' switch does.  -1: the
// game's way (the owner agrees, or was not asked); else the owner's 1 drop, 0 keep.
static int ModAIGiveUp(cmdr_AIShip *me, CAIShipGroup *g, bool night)
{
    bool drop;
    switch (g->m_nType) {
    case 2:
        drop = !g->m_pMembers->next;
        break;
    case 3:
        drop = g->m_Point.m_nLevel >= 2;
        break;
    case 4:
        drop = g->m_Point.m_nLevel > 2 || !night;
        break;
    default:
        drop = false;
        break;
    }
    bool owner = ModAIDecide(me, SH3AD_GIVE_UP, drop, 0.0f, 0.0f, ModPointUnit((intptr_t)&g->m_Point));
    return owner == drop ? -1 : owner ? 1 : 0;
}
// Make the contact of unit t the ship's target (SH3_NO_UNIT: none); false when it has no contact of t.
static bool ModSetTarget(cmdr_AIShip *me, SH3Unit t)
{
    CAIPoint *pick = 0;
    if (t != SH3_NO_UNIT) {
        for (CAIPoint *p = me->m_pContacts; p; p = (CAIPoint *)p->next)
            if (ModPointUnit((intptr_t)p) == t) {
                pick = p;
                break;
            }
        if (!pick)
            return false;
    }
    me->m_nTargetPoint = (intptr_t)pick;
    me->m_Target.Clear();
    cmdr_AIUnit *u;
    if (pick && (u = (cmdr_AIUnit *)pick->m_Link.m_pTarget) != 0)
        me->m_Target.Set(u, &u->m_nAttackers);
    return true;
}
// The target after ChooseTarget's choice: the owner's, when it names one of the contacts' units (or none; not one of
// its contacts: the game's stands).
static __declspec(noinline) void ModAITarget(cmdr_AIShip *me)
{
    if (!me->m_pRecord)
        return;
    SH3ModOverrideMatch m = ModAIMatch(me);
    SH3Unit game = ModPointUnit(me->m_nTargetPoint);
    SH3AIDecide d = { sizeof(d), SH3AD_TARGET, m.unit, me->m_nKind, 0, game, ModContacts(me), 0.0f, 0.0f };
    SH3AIChoice c = { 0, game };
    if (SH3MOD_OVERRIDE_AT(SH3OV_UNIT_AI, &m, SH3MOD_AI_DECIDE, &d, &c) != SH3MOD_OK || c.target == game)
        return;
    ModSetTarget(me, c.target);
}
static void ModCommands(cmdr_AIShip *me);  // (5E E2, below: the weapons' headers come later)
#endif

// The fight steps, then the ship's: its heading (+0x178/+0x180), target choice (35), the moves
// (36, 37, 38) and every 0.9-1.1 s slot 39.
// FUNCTION: SH3SIM 0x100199d0
void cmdr_AIShip::Update(float dt)
{
    cmdr_AIUnit::Update(dt);
    if (!running)
        return;
    m_bContactsScanned = false;
    Scan(dt);
#if defined(SH3MOD_DLL)
    // A weapons hold (SH3UC_WEAPONS_HOLD): this frame counts as one whose scan held no contacts, so the flag's three
    // readers (ShareContact, FireControl, ChooseTarget) share nothing and open no fire (the reads Prize Rules
    // patches); guns already firing finish their rounds.  The ship drops its target when a scan pass ran (the pass
    // may have recycled the target's point: ChooseTarget, which would pick again, does not run), as ChooseTarget
    // clears it, and tells the other machines as it does.
    {
        SH3ModUnitControl mc;
        if (SH3MOD_UNITS_CONTROLLED && ModUnitControl(this, &mc) && (mc.flags & SH3UC_WEAPONS_HOLD)) {
            if (m_bContactsScanned && m_nTargetPoint) {
                intptr_t old = m_nTargetPoint;
                m_nTargetPoint = 0;
                m_Target.Clear();
                if (m_bMaster && m_pNet)
                    m_pNet->Message(0x981, 0, old);
            }
            m_bContactsScanned = false;
        }
    }
#endif
    ShareContact();
    FireControl();
    CountDownTimer(dt);
    if (!running)
        return;
    CSimUnit *s = (CSimUnit *)m_nShip;
    m_fHeadingZ = s->m_Frame.r.m[2][2];
    m_fHeadingX = s->m_Frame.r.m[0][2];
    m_fHeadingY = 0;
#if defined(SH3MOD_DLL)
    if (m_bContactsScanned && SH3MOD_OWNED(SH3OV_UNIT_AI))     // the mod API (5E E1): SH3OV_UNIT_AI's Think
        ModAIThink(this);
#endif
    ChooseTarget();
#if defined(SH3MOD_DLL)
    if (SH3MOD_UNIT_COMMANDS && m_pRecord)  // the mod API (5E E2): the AI actions
        ModCommands(this);
#endif
    RunGroups(dt);
    Navigate(dt);
    AvoidCollisions();
    if ((m_fNextDamageCheck -= dt) <= 0) {
        m_fNextDamageCheck = SimRandomI(0.9f, 1.1f);
        CheckDamage();
    }
#if defined(SH3MOD_DLL)
    if (m_pRecord && SH3MOD_DLL_LISTENING(SH3EV_AI_STATE))     // the mod API (5E E2): SH3EV_AI_STATE
        ModAIState(this);
#endif
}

// The world origin moved (0x4A342CBD: the shift in p2, scene units): the groups' contacts and the
// position orders move with it.  An attack by an unknown unit (0x2DD7AA03: p1 the round, its m_Link the attacker)
// gives a contact of its commander between the own heading and the attacker's bearing, 1.5-2.5 km
// away; at night the guns engage it at once unless slot 32 takes it.
// FUNCTION: SH3SIM 0x10019ad0
intptr_t cmdr_AIShip::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case SIMMSG_AI_RESHIFT:                 // AI-01: only sent by a build with the fix, while a save loads (every unit a slave)
        if (STAB_FIX(FixAIAfterLoad) && m_bStarted && !m_bMaster && m_pRecord && m_nShip && m_pGame && m_pGame->m_loader)
            ReshiftWaypoints();
        return 0;
    case 0x4A342CBD: {
        float *v = (float *)p2;
        float d[3];
        d[0] = v[0] * 10.0f;
        d[1] = v[1] * 10.0f;
        d[2] = v[2] * 10.0f;
        for (CAIShipGroup *g = (CAIShipGroup *)m_pLedGroups; g; g = (CAIShipGroup *)g->next) {
            g->m_Point.m_fPosX -= d[0];
            g->m_Point.m_fPosY -= d[1];
            g->m_Point.m_fPosZ -= d[2];
        }
        for (CAIShipPos *o = (CAIShipPos *)m_pOrders; o; o = (CAIShipPos *)o->next) {
            if (o->m_nType > 0 && o->m_nType < 3) {
                o->m_fX -= d[0];
                o->m_fY -= d[1];
                o->m_fZ -= d[2];
            }
        }
        break;
    }
    case 0x2DD7AA03: {
        CSimUnit *u = (CSimUnit *)((CSimAmmo *)p1)->m_Link.m_pTarget;   // (the round's shooter)
        CUnit *g;
        cmdr_AIUnit *c;
        if (u && (g = AIHydro(u)->m_p) != 0 && (c = SimUnitCmdr(g)) != 0) {
            CAIPoint *p;
            for (p = m_pContacts; p; p = (CAIPoint *)p->next)
                if (p->m_Link.m_pTarget == c)
                    break;
            if (!p) {
                p = NewPoint();
                p->m_nFlags = p->m_nLastFlags = p->m_nUnseenTimeBits = 0;
                p->m_nLevel = 1;
                p->SetUnit(c);
                p->m_nKind = c->m_nKind;
                float d[3];
                SimAIShipDir(this, d);
                float w[3];
                SimSub3(w, u->m_Frame.t, ((CSimUnit *)m_nShip)->m_Frame.t);
                FastNormalize(w, w);
                float r = SimRandom(0, 1.0f);
                float *v = &p->m_fDirX;
                v[0] = (w[0] - d[0]) * r + d[0];
                v[1] = (w[1] - d[1]) * r + d[1];
                v[2] = (w[2] - d[2]) * r + d[2];
                FastNormalize(*(float (*)[3])v, *(float (*)[3])v);
                float dist = SimRandom(1500.0f, 2500.0f);
                p->m_fDist = dist;
                SimMad3(&p->m_fPosX, v, dist, ((CSimUnit *)m_nShip)->m_Frame.t);
                p->m_nSpeedBits = 0;
                Activate(p);
#if defined(SH3MOD_DLL)
                if (!ReportContact((intptr_t)p)) {
                    bool fire = s_pSimMan->m_fLight < AI_NIGHT;
                    if (SH3MOD_OWNED(SH3OV_UNIT_AI))    // the mod API (5E E1): SH3AD_GUN_FIRE
                        fire = ModAIDecide(this, SH3AD_GUN_FIRE, fire, 0.0f, 0.0f, SH3MOD_UNIT_HANDLE(g));
                    if (fire)
                        Engage(&p->m_fPosX, 0, 0);
                }
#else
                if (!ReportContact((intptr_t)p) && s_pSimMan->m_fLight < AI_NIGHT)
                    Engage(&p->m_fPosX, 0, 0);
#endif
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
    AIShipOf(m_nShip)->OrderPropeller(0, -1);
    while (m_pOrders)
        delete m_pOrders;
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
    CUnitGroup *f = m_pRecord->m_pGroup;
    if (!f)
        return;
    cmdr_AIShip *best = 0;
    float bestD = 3.402823466e+38f;
    int i;
    for (i = 0; i < f->m_units.m_size; i++) {
        cmdr_AIShip *c = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
        if (c && c != this && *(float *)&c->m_nDamageBits == 0 && c->m_nKind != 2) {
            float y = *(float *)&c->m_nStationDistBits;
            float z = c->m_fStationAlong * 0.1f;
            float x = c->m_fStationSide * 0.01f;
            float d = x * x + z * z + y * y;
            if (d < bestD) {
                best = c;
                bestD = d;
            }
        }
    }
    if (best) {
        AIHost()->SetGroupLeader(best->m_pRecord);
        for (i = 0; i < f->m_units.m_size; i++) {
            cmdr_AIShip *c = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
            if (c && c != best) {
                c->m_fStationSide -= best->m_fStationSide;
                c->m_fStationUp -= best->m_fStationUp;
                c->m_fStationAlong -= best->m_fStationAlong;
            }
        }
        best->m_fStationSide = best->m_fStationUp = best->m_fStationAlong = 0;
        while (m_pLedGroups) {
            sAutoList *a = (sAutoList *)m_pLedGroups;
            a->Remove();
            a->Link((sAutoList **)&best->m_pLedGroups);
        }
        while (m_pOrders) {
            sAutoList *a = (sAutoList *)m_pOrders;
            sAutoList **pp = (sAutoList **)&best->m_pOrders;
            while (*pp)
                pp = &(*pp)->next;
            a->Remove();
            a->Link(pp);
        }
    } else
        AIHost()->DisbandGroup(f);
}

// A new contact point starts from the current target's flags, age and position.
// FUNCTION: SH3SIM 0x1001a220
CAIPoint *cmdr_AIShip::NewPoint()
{
    CAIPoint *p = cmdr_AIFight::NewPoint();
    if (m_nTargetPoint) {
        p->m_nLastFlags = ((CAIPoint *)m_nTargetPoint)->m_nFlags;
        p->m_nUnseenTimeBits = ((CAIPoint *)m_nTargetPoint)->m_nUnseenTimeBits;
        SimCopy(&p->m_fPosX, &((CAIPoint *)m_nTargetPoint)->m_fPosX);
    } else if (p->m_nLastFlags) {
        p->m_nLastFlags = 0;
        p->m_nUnseenTimeBits = 0;
        p->m_fPosX = p->m_fPosY = p->m_fPosZ = 0;
    }
    return p;
}

// FUNCTION: SH3SIM 0x1001a420
void cmdr_AIShip::ClearPoints()
{
    cmdr_AIFight::ClearPoints();
    m_nTargetPoint = 0;
    m_Target.Clear();
}

#include "../Sim/Torpedo.h"   // amun_Torpedo: the running torpedoes (s_p44984)

void SimMadV(float *out, const float *base, const float *dir, float k);   // 0x10004300 (Airplane.cpp)

// After the fight's scan: hear the noise sources within the visibility range (10-600 m) that
// close in faster than 0.1; each one is heard after an exponential time (longer at night, in
// waves, far away, while busy; much shorter for the last one heard); the first one heard by a
// ship without contacts gives a contact 1.5-2.5 km out in its direction.
// (The "noise sources" are the running torpedoes, kinds = torpedo types 0, 1, 7: in game terms a
// lookout spotting a torpedo wake; mean spotting time ~ 30 * dist / range / light * (waves + 1).)
// FUNCTION: SH3SIM 0x1001a490
void cmdr_AIShip::Scan(float dt)
{
    float t = dt + m_fSinceScan;
    cmdr_AIFight::Scan(dt);
    if (m_fSinceScan != 0)
        return;
    intptr_t old = m_nTorpedoSeen;
    m_nTorpedoSeen = 0;
    for (SSimAutoList *e = (SSimAutoList *)s_p44984; e; e = (SSimAutoList *)e->next) {
        amun_Torpedo *n = (amun_Torpedo *)e->m_nMember;
        sObject *o = (sObject *)n->target;
        if (n->m_nType != 0 && n->m_nType != 1 && n->m_nType != 7)
            continue;
        CSimUnit *me = (CSimUnit *)m_nShip;
        float dx = o->world.t[0] * 10.0f - me->m_Frame.t[0];
        float dz = o->world.t[2] * 10.0f - me->m_Frame.t[2];
        float d2 = dz * dz + dx * dx;
        float r = s_pSimMan->m_fFogRange;
        if (r < 10.0f)
            r = 10.0f;
        else if (r > 600.0f)
            r = 600.0f;
        if (!(r * r < d2)) {
            float d = SimFastSqrt(d2);
            float inv = 1.0f / d;
            dx *= inv;
            dz = inv * dz;
            float *m = &o->world.m[0][0];
            float vz = m[6] * n->m_vLocalVel[0] + m[7] * n->m_vLocalVel[1] + m[8] * n->m_vLocalVel[2];
            float vx = m[0] * n->m_vLocalVel[0] + m[1] * n->m_vLocalVel[1] + m[2] * n->m_vLocalVel[2];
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
                if (m_pContacts)
                    tm *= 0.4f;
                if ((intptr_t)n == old)
                    tm *= 0.01f;
                if ((float)(SimRandExpX87() * tm) < t) {
                    m_nTorpedoSeen = (intptr_t)n;
                    CUnit *g;
                    cmdr_AIUnit *c;
                    if (!m_pContacts && n->m_Link.m_pTarget && (g = AIHydro(n->m_Link.m_pTarget)->m_p) != 0 &&
                        (c = SimUnitCmdr(g)) != 0) {
                        CAIPoint *p = NewPoint();
                        p->m_nLevel = 1;
                        p->m_nFlags = p->m_nLastFlags = p->m_nUnseenTimeBits = 0;
                        p->SetUnit(c);
                        p->m_nKind = c->m_nKind;
                        float *v = &p->m_fDirX;
                        v[0] = dx;
                        v[1] = 0;
                        v[2] = dz;
                        float dist = SimRandom(1500.0f, 2500.0f);
                        p->m_fDist = dist;
                        SimMadV(&p->m_fPosX, ((CSimUnit *)m_nShip)->m_Frame.t, v, dist);
                        p->m_nSpeedBits = 0;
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
    sAutoList **pp = (sAutoList **)&s->m_pOrders;
    while (*pp)
        pp = &(*pp)->next;
    o->Remove();
    o->Link(pp);
}

// The same, inlined in ReportContact.
inline void SimAIShipAdd(cmdr_AIShip *s, sAutoList *o)
{
    sAutoList **pp = (sAutoList **)&s->m_pOrders;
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
    CUnitGroup *f = AIHydro((void *)s->m_nShip)->m_p->m_pGroup;
    if (!f)
        return;
    for (int i = 0; i < f->m_units.m_size; i++) {
        cmdr_AIShip *m = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
        if (m && *(float *)&m->m_nDamageBits == 0 && m->m_nKind != 2) {
            if (m->m_fStationSide < b[0])
                b[0] = m->m_fStationSide;
            else if (m->m_fStationSide > b[3])
                b[3] = m->m_fStationSide;
            if (m->m_fStationAlong < b[2])
                b[2] = m->m_fStationAlong;
            else if (m->m_fStationAlong > b[5])
                b[5] = m->m_fStationAlong;
        }
    }
}

// Join a group: the ship's orders and its old group go.
inline void SimAIShipJoin(cmdr_AIShip *c, CAIShipGroup *g)
{
    if (c) {
        while (c->m_pOrders)
            delete c->m_pOrders;
        c->m_List2.Remove();
        if (c->m_pFollowGroup) {
            CSimLink *l = &c->m_pFollowGroup->m_Link;
            if (l->m_pTarget == c)
                SimUnlink(l);
            c->m_pFollowGroup = 0;
        }
        c->m_List2.Link((sAutoList **)&g->m_pMembers);
        c->m_pFollowGroup = g;
    }
}

// A turn-away order: a random turn of 0.15-0.5 to a random side, none for an unskilled crew.
inline void SimAIShipTurnAway(cmdr_AIShip *me, cmdr_AIShip *c)
{
    CAIShipTurn *o = new CAIShipTurn;
    int a = 1;
    if (!(me->m_fSkill - 0.1f > SimRandomI(0, 1.0f)))
        a = 0;
    float side = -1.0f;
    if (!(SimRandomI(-1.0f, 1.0f) < 0))
        side = 1.0f;
    o->m_fTurn = SimRandomI(0.15f, 0.5f) * a * side;
    SimAIShipAdd(c, o);
}

// A new submarine contact p (kind 1) for the formation's leader: without orders, the ship first
// heads for its next waypoint.  A group of the contact takes p in (its members' points); else the
// free escorts of the formation (or the nearest follower of another group) become the candidates,
// and a role is drawn among 1 hunt (up to 3 nearest, p confirmed), 2 hunt with a waiting leader,
// 3 search (p unconfirmed), 4 a night search ahead of the convoy (only when p is near and ahead);
// the chosen role's group gets the ships, their points and their orders.
// FUNCTION: SH3SIM 0x1001aae0
bool cmdr_AIShip::ReportContact(intptr_t pp)
{
    CAIPoint *p = (CAIPoint *)pp;
    CUnitGroup *f = m_pRecord->m_pGroup;
    if (f && f->m_pLeader && f->m_pLeader != m_pRecord && STAB_SEL(SimUnitCmdr(f->m_pLeader) && SimUnitCmdr(f->m_pLeader) != this && SimUnitCmdr(f->m_pLeader)->IsKindOf(AIFIGHT_CLASSID), SimUnitCmdr(f->m_pLeader) != this))   // SIM-04 / SIM-16: no or a non-fight leader commander
        return ((cmdr_AIFight *)Leader())->ReportContact(pp);
    if (p->m_nKind != 1)
        return false;
    if (!m_pOrders) {
        CUnit *g = AIHydro((void *)m_nShip)->m_p;
        if (g->m_nCurWaypoint < g->m_waypoints.m_size) {
            float v[3];
            g = AIHydro((void *)m_nShip)->m_p;
            ToScene(v, g->m_waypoints.m_data[g->m_nCurWaypoint]);
            SimSub3(v, v, ((CSimUnit *)m_nShip)->m_Frame.t);
            v[1] = 0;
            float d = Normalize(*(float (*)[3])v, *(float (*)[3])v);
            CSimUnit *u = (CSimUnit *)m_nShip;
            float k = AIHydro(u)->m_p->m_fSpeed * 1853.9976f;
            if (!(d < k))
                d = k;
            v[0] *= d;
            v[1] *= d;
            v[2] *= d;
            v[0] += u->m_Frame.t[0];
            v[1] += u->m_Frame.t[1];
            v[2] += u->m_Frame.t[2];
            CAIShipGo *o = new CAIShipGo;
            o->m_fX = v[0];
            o->m_fY = v[1];
            o->m_fZ = v[2];
            o->m_fRadius = 1000.0f;
            o->m_fSide = 0.5f;
            o->m_fSpeed = AIHydro((void *)m_nShip)->m_p->m_fSpeed * 0.51499933f;
            SimAIShipAppend(this, o);
        }
    }
    CAIShipGroup **groups = (CAIShipGroup **)&m_pLedGroups;
    CAIShipGroup *g, *next;
    for (g = *groups; g; g = next) {
        next = (CAIShipGroup *)g->next;
        if (g->m_Point.m_Link.m_pTarget == p->m_Link.m_pTarget) {
            if (p->m_Link.m_pTarget) {
                g->Merge(p);
                return false;
            }
            if (p->m_nLevel > 0)
                delete g;
        }
    }
    sAutoList *list = 0;
    int n = 0;
    f = AIHydro((void *)m_nShip)->m_p->m_pGroup;
    if (f) {
        for (int i = 0; i < f->m_units.m_size; i++) {
            cmdr_AIShip *c = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
            if (c && c->m_nKind == 2 && !c->m_pFollowGroup) {
                c->m_List2.Link(&list);
                n++;
            }
        }
        if (n)
            goto found;
    } else if (!m_pFollowGroup && m_nKind == 2) {
        m_List2.Link(&list);
        n = 1;
        goto found;
    }
    {
        cmdr_AIShip *best = 0;
        float bestD = 3.402823466e+38f;
        for (g = *groups; g; g = (CAIShipGroup *)g->next) {
            if ((!g->m_pMembers || !g->m_pMembers->next) && g->m_Point.m_nLevel && g->m_Point.m_nLevel >= p->m_nLevel)
                continue;
            float d = 0;
            cmdr_AIShip *c = SimAIShipNearest(g->m_pMembers, &p->m_fPosX, &d, bestD);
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
    float *pos = &p->m_fPosX;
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
            if (p->m_nLevel >= 2) {
                w[k] = 1.0f;
                float d = 0;
                int m = n > 3 ? 3 : n >= 2 ? 2 : n;
                if (!m)
                    break;
                do {
                    cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                    if (c)
                        new SSimAutoList(&roles[k], (intptr_t)c);
                } while (--m);
            }
            break;
        case 1:
            if (p->m_nLevel >= 2 && n >= 2) {
                w[k] = 1.0f;
                float d = 0;
                int m = n >= 3 ? 3 : n;
                if (m) {
                    do {
                        cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                        if (c)
                            new SSimAutoList(&roles[k], (intptr_t)c);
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
            if (p->m_nLevel < 2) {
                w[k] = 1.0f;
                float d = 0;
                cmdr_AIShip *c = SimAIShipNearest((SSimAutoList *)list, pos, &d, 3.402823466e+38f);
                if (c)
                    new SSimAutoList(&roles[k], (intptr_t)c);
            }
            break;
        case 3:
            if (p->m_nLevel <= 2 && s_pSimMan->m_fLight < AI_NIGHT && p->m_fDist < 5000.0f &&
                off[2] * m_fHeadingZ + m_fHeadingY * 0.0f + off[0] * m_fHeadingX > 2000.0f) {
                w[k] = 1.5f;
                for (sAutoList *e = list; e; e = e->next) {
                    cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nMember;
                    if (!(*(float *)&c->m_nStationDistBits > 500.0f) && !(c->m_fStationAlong < box[2]))
                        new SSimAutoList(&roles[k], (intptr_t)c);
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
            if (r >= bestW) {           // NaN: not taken, as 1.4b
                bestW = r;
                role = k;
            }
        }
    }
#if defined(SH3MOD_DLL)
    if (s_modTask)                          // the mod API (5E E2): GroupTask's task, when escorts can take it
        role = roles[s_modTask] ? s_modTask : 0;
    else if (SH3MOD_OWNED(SH3OV_UNIT_AI)) { // the mod API (5E E1): SH3AD_ESCORT_TASK (a task with escorts for it)
        int t = SimModAIDecide(this, SH3AD_ESCORT_TASK, role, ModPointUnit(pp), 0.0f, 0.0f);
        if (t == 0 || (t > 0 && t <= 4 && roles[t]))
            role = t;
    }
#endif
    if (role > 0) {
        CAIShipGroup *ng = new CAIShipGroup((sAutoList **)groups);
        ng->m_nType = role;
#if defined(SH3MOD_DLL)
        float gt = AI_TUNED(SH3TUN_AI_GROUP_TIME, 3600.0f);    // (the constructor's 3600 s: written only when set)
        if (gt != ng->m_fTime)
            ng->m_fTime = gt;
#endif
        sAutoList **rl = &roles[role];
        for (sAutoList *e = *rl; e; e = e->next) {
            cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nMember;
            SimAIShipJoin(c, ng);
            CAIPoint *q;
            for (q = c->m_pContacts; q; q = (CAIPoint *)q->next)
                if (q->m_Link.m_pTarget == p->m_Link.m_pTarget)
                    break;
            if (!q) {
                q = c->NewPoint();
                c->Activate(q);
            }
            if (p->m_nLevel > q->m_nLevel)
                q->CopyFrom(p);
            c->m_nTargetPoint = (intptr_t)q;
        }
        ng->m_Point.CopyFrom(p);
        p->m_nFlags |= 0x40;
        switch (ng->m_nType) {
        case 1:
            for (sAutoList *e = *rl; e; e = e->next)
                SimAIShipTurnAway(this, (cmdr_AIShip *)((SSimAutoList *)e)->m_nMember);
            break;
        case 2: {
            sAutoList *e = *rl;
            SimAIShipAdd((cmdr_AIShip *)((SSimAutoList *)e)->m_nMember, new CAIShipWait);
            for (e = e->next; e; e = e->next)
                SimAIShipTurnAway(this, (cmdr_AIShip *)((SSimAutoList *)e)->m_nMember);
            break;
        }
        case 3: {
            cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)*rl)->m_nMember;
            if (!c)
                break;
            ng->m_fTime = AI_TUNED(SH3TUN_AI_SEARCH_TIME, 1200.0f);
            if (s_pSimMan->m_fLight < AI_NIGHT) {
                CAIShipPos *o = new CAIShipPos;
                o->m_fX = pos[0];
                o->m_fY = pos[1];
                o->m_fZ = pos[2];
                SimAIShipAdd(c, o);
            }
            CAIShipGo *o = new CAIShipGo(0);
            o->m_fX = pos[0];
            o->m_fY = pos[1];
            o->m_fZ = pos[2];
            SimAIShipAdd(c, o);
            CAIShipZig *z = new CAIShipZig;
            z->m_fSide = SimRandomI(-1.0f, 1.0f) < 0 ? -1.0f : 1.0f;
            z->m_fSpeed = 7.7249904f;
            z->m_fTime = ng->m_fTime * 2;
            SimAIShipAdd(c, z);
            break;
        }
        case 4:
            for (sAutoList *e = *rl; e; e = e->next) {
                cmdr_AIShip *c = (cmdr_AIShip *)((SSimAutoList *)e)->m_nMember;
                CAIShipGo *o = new CAIShipGo(0);
                SimSub3(&o->m_fX, pos, ((CSimUnit *)c->m_nShip)->m_Frame.t);
                float d = o->m_fZ * m_fHeadingZ + o->m_fY * m_fHeadingY + o->m_fX * m_fHeadingX - 1000.0f;
                if (!(d > 0))
                    d = 0;
                SimMad3(&o->m_fX, &m_fHeadingX, d, ((CSimUnit *)c->m_nShip)->m_Frame.t);
                o->m_fSpeed = 15.449981f;      // 0x4177331f, 1.4b's constant
                SimAIShipAdd(c, o);
                SimAIShipAdd(c, new CAIShipPos);
                CAIShipGo *o2 = new CAIShipGo(0);
                o2->m_fZ = -m_fHeadingX;
                o2->m_fX = m_fHeadingZ;
                o2->m_fY = 0;
                SimMad3(&o2->m_fX, &o2->m_fX, (c->m_fStationSide < 0 ? -1.0f : 1.0f) * 500.0f, &o->m_fX);
                o2->m_fSpeed = 4.634994f;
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
void cmdr_AIShip::ChooseTarget()
{
    if (!m_bContactsScanned)
        return;
    intptr_t old = m_nTargetPoint;
    m_nTargetPoint = 0;
    m_Target.Clear();
    CAIPoint *p = m_pContacts;
    if (p) {
        int bestPrio = -1;
        int bestN = 0x7FFFFFFF;
        float bestDist = 3.402823466e+38f;
        do {
            int pr = AI_SHIP_PRIORITY(m_nKind, p->m_nKind);
            int n = p->m_Link.m_pTarget ? ((cmdr_AIUnit *)p->m_Link.m_pTarget)->m_nAttackers + 1 : 0x7FFFFFFF;
            if (pr >= bestPrio && (pr != bestPrio || (n <= bestN && (bestN != n || !(p->m_fDist + 100.0f > bestDist))))) {   // NaN: taken, as 1.4b
                m_nTargetPoint = (intptr_t)p;
                bestDist = p->m_fDist;
                bestPrio = pr;
                bestN = n;
            }
            p = (CAIPoint *)p->next;
        } while (p);
        p = m_pContacts;
        do {
            STAB_DO(cmdr_AIUnit *ld = Leader(); if (ld && ld->IsKindOf(AIFIGHT_CLASSID)) ((cmdr_AIFight *)ld)->ReportContact((intptr_t)p)) STAB_ORIG(((cmdr_AIFight *)Leader())->ReportContact((intptr_t)p))   // SIM-04 / SIM-16
            if (m_pFollowGroup && p->m_Link.m_pTarget == m_pFollowGroup->m_Point.m_Link.m_pTarget)
                m_nTargetPoint = (intptr_t)p;
            p = (CAIPoint *)p->next;
        } while (p);
        cmdr_AIUnit *u;
        if (m_nTargetPoint && (u = (cmdr_AIUnit *)((CAIPoint *)m_nTargetPoint)->m_Link.m_pTarget) != 0)
            m_Target.Set(u, &u->m_nAttackers);
    }
#if defined(SH3MOD_DLL)
    if (SH3MOD_OWNED(SH3OV_UNIT_AI))        // the mod API (5E E1): SH3AD_TARGET
        ModAITarget(this);
#endif
    if (m_bMaster && m_pNet)
        m_pNet->Message(0x981, m_nTargetPoint, old);
}

// Run the groups this ship leads: a group whose time ran out, with a single member (kind 2), whose
// contact is confirmed (kind 3), or, at night, with a contact above level 2 (kind 4) is dropped; a
// kind-4 group at night sends its members' search orders 1 km out.  A follower at night may fire
// a star shell (Engage) 1-2.5 km towards its group's contact.
// FUNCTION: SH3SIM 0x1001a830
void cmdr_AIShip::RunGroups(float dt)
{
    CAIShipGroup *next;
    for (CAIShipGroup *g = (CAIShipGroup *)m_pLedGroups; g; g = next) {
        next = (CAIShipGroup *)g->next;
        if (g->Update(dt)) {
#if defined(SH3MOD_DLL)
            if (SH3MOD_OWNED(SH3OV_UNIT_AI)) {  // the mod API (5E E1): SH3AD_GIVE_UP
                int r = ModAIGiveUp(this, g, s_pSimMan->m_fLight < AI_NIGHT);
                if (r == 0)
                    continue;
                if (r == 1) {
                    delete g;
                    continue;
                }
            }
#endif
            switch (g->m_nType) {
            case 2:
                if (g->m_pMembers->next)
                    continue;
                break;
            case 3:
                if (g->m_Point.m_nLevel < 2)
                    continue;
                break;
            case 4:
                if (g->m_Point.m_nLevel > 2 || !(s_pSimMan->m_fLight < AI_NIGHT))
                    break;
                for (SSimAutoList *m = g->m_pMembers; m; m = (SSimAutoList *)m->next) {
                    cmdr_AIShip *c = (cmdr_AIShip *)m->m_nMember;
                    CAIShipPos *o = (CAIShipPos *)c->m_pOrders;
                    if (o->m_nType == 2) {
                        float *v = &o->m_fX;
                        SimAIShipDir(c, v);
                        SimMad3(v, v, 1000.0f, ((CSimUnit *)c->m_nShip)->m_Frame.t);
                    }
                }
                continue;
            default:
                continue;
            }
        }
        delete g;
    }
    if (m_pFollowGroup && s_pSimMan->m_fLight < AI_NIGHT && (float)(SimRandExpX87() * 600.0f) < dt) {
        CAIShipGroup *g = m_pFollowGroup;
#if defined(SH3MOD_DLL)
        if (SH3MOD_OWNED(SH3OV_UNIT_AI) &&      // the mod API (5E E1): SH3AD_STAR_SHELL
            !ModAIDecide(this, SH3AD_STAR_SHELL, true, 0.0f, 0.0f, ModPointUnit((intptr_t)&g->m_Point)))
            return;
#endif
        CSimUnit *u = (CSimUnit *)m_nShip;
        float d[3];
        SimSub3(d, &g->m_Point.m_fPosX, u->m_Frame.t);
        FastNormalize(d, d);
        float r = SimRandomI(1000.0f, 2500.0f);
        SimMad3(d, d, r, ((CSimUnit *)m_nShip)->m_Frame.t);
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
        CSimUnit *u = (CSimUnit *)((cmdr_AIShip *)l->m_nMember)->m_nShip;
        float dx = u->m_Frame.t[0] - pos[0];
        float dy = u->m_Frame.t[1] - pos[1];
        float dz = u->m_Frame.t[2] - pos[2];
        float d = dx * dx + dy * dy + dz * dz;
        if (d > *minD && d < maxD) {
            best = (cmdr_AIShip *)l->m_nMember;
            maxD = d;
        }
    }
    *minD = maxD;
    return best;
}

// The throttle for a wanted speed v (m/s): the error over 1.03 kn plus the cruise ratio of the
// ship's forward speed to its maximum (max_speed).
inline float SimAIShipThrottle(CSimUnit *u, float v)
{
    float s = AIHydro(u)->m_vBodyVel.v[2];
    return (v - s) * 0.970875f + s / AIShipOf(u)->m_Engine.m_fMaxSpeed;
}

// The ship's racks, K-guns and hedgehogs (unit_Ship::m_pRacks / m_pKGuns / m_pHedgehogs).
#include "../Sim/DCRack.h"
#include "../Sim/KGun.h"
#include "../Sim/Hedgehog.h"

// Keep station on the leader: the offset off (in the leader's heading frame) plus up to 300 m
// ahead of it; turn back when it is far behind; returns the distance to the station.
// FUNCTION: SH3SIM 0x1001c6b0
float __stdcall SimAIShipKeep(cmdr_AIShip *me, cmdr_AIShip *lead, float *off, float *speed, float *rudder)
{
    CSimUnit *lu = (CSimUnit *)lead->m_nShip;
    float d[3];
    d[1] = 0;
    d[0] = lu->m_Frame.t[0] - ((CSimUnit *)me->m_nShip)->m_Frame.t[0]; float dz = lu->m_Frame.t[2] - ((CSimUnit *)me->m_nShip)->m_Frame.t[2];
    d[0] = off[2] * lead->m_fHeadingX + lead->m_fHeadingZ * off[0] + d[0]; d[2] = (lead->m_fHeadingZ * off[2] - off[0] * lead->m_fHeadingX) + dz;
    float dist = SimFastSqrt(d[0] * d[0] + d[2] * d[2]);
    float ahead = SimClampI(AIHydro(lu)->m_vBodyVel.v[2] * 200.0f, -300.0f, 300.0f);

    d[0] = ahead * lu->m_Frame.r.m[0][2] + d[0];
    d[2] = ahead * lu->m_Frame.r.m[2][2] + d[2];
    float len = Normalize(*(float (*)[3])d, *(float (*)[3])d);
    CSimUnit *mu = (CSimUnit *)me->m_nShip;
    float fwd = d[0] * mu->m_Frame.r.m[0][2] + d[2] * mu->m_Frame.r.m[2][2];
    float side = d[0] * mu->m_Frame.r.m[0][0] + d[2] * mu->m_Frame.r.m[2][0];
    if (len > 300.0f && fwd < 0) {
        *rudder = -(side < 0 ? -1.0f : 1.0f);      // NaN: -1, as 1.4b
        *speed = 1.0f;
        return dist;
    }
    if (fabs(AIHydro(mu)->m_vBodyVel.v[2]) > 0.10299987f) {
        float r = side * -4.0f;
        if (r < -1.0f)
            *rudder = -1.0f;
        else {
            if (r > 1.0f)
                r = 1.0f;
            *rudder = r;
        }
    }
    float v = (fwd * len - ahead) * 0.01f + (AIHydro(lu)->m_vBodyVel.v[2] - AIHydro(mu)->m_vBodyVel.v[2]) * 0.970875f;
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
    CAIShipPos *o = (CAIShipPos *)me->m_pOrders; cmdr_AIShip *l = (cmdr_AIShip *)me->m_pFollowGroup->m_Link.m_pTarget;
    if (l) {
        if (me != l) {
            SimAIShipKeep(me, l, &o->m_fX, speed, rudder);
            return;
        }
        if (me->m_nTargetPoint) {
            CSimUnit *u = (CSimUnit *)me->m_nShip;
            *speed = AIHydro(u)->m_vBodyVel.v[2] / AIShipOf(u)->m_Engine.m_fMaxSpeed + (7.7249904f - AIHydro(u)->m_vBodyVel.v[2]) * 0.970875f;
            float d[3];
            d[0] = ((CAIPoint *)me->m_nTargetPoint)->m_fPosX - ((CSimUnit *)me->m_nShip)->m_Frame.t[0];
            d[1] = 0;
            d[2] = ((CAIPoint *)me->m_nTargetPoint)->m_fPosZ - ((CSimUnit *)me->m_nShip)->m_Frame.t[2];
            Normalize(*(float (*)[3])d, *(float (*)[3])d);
            u = (CSimUnit *)me->m_nShip;
            me->m_fHeadingX = u->m_Frame.r.m[0][2];
            me->m_fHeadingY = u->m_Frame.r.m[1][2];
            me->m_fHeadingZ = u->m_Frame.r.m[2][2];
            float r = (d[2] * me->m_fHeadingX - d[0] * me->m_fHeadingZ) * 4.0f;
            if (r < -0.8f)
                r = -0.8f;
            else if (r > 0.8f)
                r = 0.8f;
            *rudder = r;
            if (d[0] * me->m_fHeadingX + d[1] * me->m_fHeadingY + d[2] * me->m_fHeadingZ < 0) {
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
void __stdcall SimAIShipStation(cmdr_AIShip *s, CAIPoint *p, float *rudder, float *speed, float t)
{
    CSimUnit *u = (CSimUnit *)s->m_nShip;
    float fwd = u->m_Frame.r.m[0][2] * p->m_fDirX + u->m_Frame.r.m[2][2] * p->m_fDirZ;
    float r = (u->m_Frame.r.m[0][0] * p->m_fDirX + u->m_Frame.r.m[2][0] * p->m_fDirZ) * -4.0f;
    if (r < -1.0f)
        r = -1.0f;
    else if (r > 1.0f)
        r = 1.0f;
    *rudder = r;
    float v;
    if (fwd <= 0) {         // NaN: the distance path; r NaN: 0.8 (as 1.4b)
        *rudder = (r < 0 ? -1.0f : 1.0f) * 0.8f;
        v = 25.749968f;
    } else {
        v = (((CAIPoint *)s->m_nTargetPoint)->m_fDist - t) * 0.06666667f;
    }

    *speed = SimAIShipThrottle((CSimUnit *)s->m_nShip, v);
}

// The attack run on the contact p (order 3): aim at its position led by its sinking time, a zigzag
// (*state) between 0.5 and 3 km; take the group's attack slot when 50-500 m ahead (else stay out
// of the way), drop the depth charges at the stern when over it (at a rate by the contact's age),
// throw the side throwers (+0x334: the K-guns' list, see KGun.cpp) when abreast and close, fire
// the ahead-thrower (+0x338: the Hedgehog's list, see Hedgehog.cpp) at its range.
// Numbers: the lead is skill * contact speed * contact depth / 3 (the charges sink at about 3 m/s);
// rack drops need more than 6 kt (3.09 m/s) and more than 15 m of water, one drop per
// max(200 / (n * own speed) - 0.5, 2) s on average (n = 4, 2 for a contact older than 60 s); the
// charge depth is the contact's depth +-25 m, limited to m_fMaxDCDepth (100 m before 1942, 500 m after).
// The approach speed is flank unless the contact is near (2 km) and only heard: then its speed +
// 5 kt, at least 12 kt.
// FUNCTION: SH3SIM 0x1001bfa0
void __stdcall SimAIShipAttack(cmdr_AIShip *me, CAIPoint *p, float *state, float *rudder, float *speed, float dt)
{
    float lead = -p->m_fPosY;
    if (!(lead > 0))            // the NaN-aware forms of 1.4b throughout this function
        lead = 0;
    CSimUnit *u = (CSimUnit *)me->m_nShip;
    lead = me->m_fSkill * p->m_fSpeed * lead * 0.33333334f;
    float d[3];
    d[0] = lead * p->m_fHeadX + p->m_fPosX;
    d[1] = lead * p->m_fHeadY + p->m_fPosY;
    d[2] = lead * p->m_fHeadZ + p->m_fPosZ; SimSub3(d, d, u->m_Frame.t);
    float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
    u = (CSimUnit *)me->m_nShip;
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
    float lat = (float)(fabs(side) * dist);
    float lon = fwd * dist;
#define g (me->m_pFollowGroup)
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
    if (lat < 200.0f && fabs(lon) < 200.0f && (v = 25.749968f, !(p->m_nFlags & 1) || p->m_fPosY < -7.0f)) {
#if defined(SH3MOD_DLL)
        bool release = !SH3MOD_OWNED(SH3OV_UNIT_AI) ||  // the mod API (5E E1): SH3AD_ASW_RELEASE
                       ModAIDecide(me, SH3AD_ASW_RELEASE, true, 0.0f, 0.0f, ModPointUnit((intptr_t)p));
#define MOD_RELEASED(c) ((c) && release)      // (after the game's roll)
#else
#define MOD_RELEASED(c) (c)
#endif
        u = (CSimUnit *)me->m_nShip;
        char *s = (char *)u;
        if (fabs(lon - u->m_vBoxMin[2]) < 100.0f && AIHydro(s)->m_vBodyVel.v[2] > AI_TUNED(SH3TUN_AI_CHARGE_MIN_SPEED, 3.089996f) &&
            me->m_fTerrainHeight < -AI_TUNED(SH3TUN_AI_CHARGE_MIN_WATER, 15.0f)) {   // (box min z; the forward speed)
            int n = 4;
            if (!(p->m_fUnseenTime < 60.0f))
                n = 2;
            float rate = SimMax(AI_TUNED(SH3TUN_AI_CHARGE_SPACING, 200.0f) / (n * AIHydro(s)->m_vBodyVel.v[2]) - 0.5f, 2.0f);
            for (SSimAutoList *e = AIShipOf(s)->m_pRacks; e; e = (SSimAutoList *)e->next) {
                wpn_DCRack *w = (wpn_DCRack *)e->m_nMember;
                if (!*(int *)&w->m_fChargesLeft && MOD_RELEASED((float)(SimRandExpX87() * rate) < dt))
                    w->Drop(0, 1, SimClamp(SimRandom(-AI_TUNED(SH3TUN_AI_CHARGE_SPREAD, 25.0f), AI_TUNED(SH3TUN_AI_CHARGE_SPREAD, 25.0f)) - p->m_fPosY, 0,
                                     me->m_fMaxDCDepth));
            }
            *rudder = 0;
        }
        float along = (float)(fabs(fwd) * dist);
        if (along < 50.0f && lat < 150.0f) {
            float k = AIHydro((void *)me->m_nShip)->m_vBodyVel.v[2] * 0.04f;
            if (!(k < 2.0f))
                k = 2.0f;
            for (SSimAutoList *e = AIShipOf(me->m_nShip)->m_pKGuns; e; e = (SSimAutoList *)e->next) {
                wpn_KGun *w = (wpn_KGun *)e->m_nMember;
                if (!*(int *)&w->m_fChargesLeft && *(float *)&w->m_nReloadLeft == 0 && MOD_RELEASED(SimRandExp() < k * dt))
                    w->Fire(0, 1, SimClamp(SimRandom(-AI_TUNED(SH3TUN_AI_CHARGE_SPREAD, 25.0f), AI_TUNED(SH3TUN_AI_CHARGE_SPREAD, 25.0f)) - p->m_fPosY, 0,
                                     me->m_fMaxDCDepth), lat);
            }
            *rudder = 0;
        }
        SSimAutoList *h = AIShipOf(me->m_nShip)->m_pHedgehogs;
        if (h && lat < 30.0f) {
            wpn_Hedgehog *w = (wpn_Hedgehog *)h->m_nMember;
            if (!*(int *)&w->m_fSalvosOrdered) {
                if (MOD_RELEASED(w->m_nLaunches) && w->m_fMaxRange - 30.0f < along && along < w->m_fMaxRange + 30.0f) {
                    w->Fire(1, 0, 0);
                    sVirtual *net = (sVirtual *)AIShipOf(me->m_nShip)->m_nEventCamera;
                    if (net)
                        net->Message(0x11, (uintptr_t)me->target, (uintptr_t)me->target);
                }
                if (!*(int *)&w->m_fSalvosOrdered)
                    goto done;
            }
            *rudder = 0;
            v = 0.5f - AIHydro((void *)me->m_nShip)->m_vBodyVel.v[2];
        }
#undef MOD_RELEASED
    }
done:
    *speed = SimAIShipThrottle((CSimUnit *)me->m_nShip, v);
}

#if defined(SH3MOD_DLL)
// A mod's order (SH3UC_ORDER): steer to its point at its speed, as an own "go" order (CAIShipGo, Navigate's case 1)
// steers; within its radius the order has arrived (the host ends it and tells the mod).
static void ModSteer(cmdr_AIShip *me, const SH3ModUnitControl &mc, float *rudder, float *speed)
{
    CSimUnit *u = (CSimUnit *)me->m_nShip;
    sObject *o0 = me->m_pGame->m_loader->World();
    float d[3];
    d[0] = (float)(mc.orderX - o0->local.t[0] * 10.0f) - u->m_Frame.t[0];
    d[1] = 0;
    d[2] = (float)(mc.orderZ - o0->local.t[2] * 10.0f) - u->m_Frame.t[2];
    float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
    *speed = SimAIShipThrottle(u, mc.orderSpeed * 0.51499933f);
    *rudder = SimClamp((d[2] * u->m_Frame.r.m[0][2] - d[0] * u->m_Frame.r.m[2][2]) * 4.0f, -1.0f, 1.0f);
    if (dist < mc.orderRadius)
        SH3MOD_UNIT_DONE(SH3MOD_UNIT_HANDLE(me->m_pRecord), SH3UC_ORDER);
}

// The AI actions (5E E2: UnitSetTarget .. UnitReleaseBombs), one-shot, as the ship's own AI uses the weapons.
void SimModReleaseBombs(cmdr_AIShip *me, int count);   // AIAirplane.cpp

// UnitOrders (5E E2): an order of the ship's own kinds (Navigate's cases), or 0 for one it can't take now (an attack
// run or a follow order outside a group: SimAIShipAttack and SimAIShipFollow read the group).
static CAIShipOrder *ModNewOrder(cmdr_AIShip *me, const SH3ModUnitCommand &c)
{
    sObject *o0 = me->m_pGame->m_loader->World();
    float x = (float)(c.x - o0->local.t[0] * 10.0f);
    float z = (float)(c.z - o0->local.t[2] * 10.0f);
    switch (c.count & ~SH3MOD_ORDER_REPLACE) {
    case SH3AO_GO: {
        CAIShipGo *o = new CAIShipGo(0);
        o->m_fX = x;
        o->m_fZ = z;
        o->m_fRadius = c.range;
        o->m_fSpeed = c.depth * 0.51499933f;
        o->m_fSide = c.side;
        return o;
    }
    case SH3AO_STAR_SHELL: {
        CAIShipPos *o = new CAIShipPos;
        o->m_fX = x;
        o->m_fZ = z;
        return o;
    }
    case SH3AO_ATTACK_RUN: {
        if (!me->m_pFollowGroup)
            return 0;
        CAIShipTurn *o = new CAIShipTurn;
        o->m_fTurn = c.range;
        return o;
    }
    case SH3AO_STATION: {
        CAIShipWait *o = new CAIShipWait;
        o->m_fTime = c.range;
        return o;
    }
    case SH3AO_ZIGZAG: {
        CAIShipZig *o = new CAIShipZig;
        o->m_fSide = c.side;
        o->m_fSpeed = c.depth * 0.51499933f;
        o->m_fTime = c.range;
        return o;
    }
    case SH3AO_FOLLOW: {
        if (!me->m_pFollowGroup)
            return 0;
        CAIShipPos *o = new CAIShipPos;     // (its position: the station offset SimAIShipKeep keeps)
        o->m_nType = 6;
        o->m_fX = me->m_fStationSide;
        o->m_fY = me->m_fStationUp;
        o->m_fZ = me->m_fStationAlong;
        return o;
    }
    }
    return 0;
}
static void ModCommand(cmdr_AIShip *me, const SH3ModUnitCommand &c)
{
    const unsigned kAirplaneCmdr = 0x393F8A7E;     // cmdr_AIAirplane (AIAirplane.cpp's AIAIRPLANE_CLASSID)
    bool air = me->IsKindOf(kAirplaneCmdr);
    if (air != (c.kind == SH3MOD_CMD_RELEASE_BOMBS))
        return;                             // (the host checked the unit's type; its commander is the other kind)
    unit_Ship *s = AIShipOf(me->m_nShip);
    switch (c.kind) {
    case SH3MOD_CMD_TARGET: {
        intptr_t old = me->m_nTargetPoint;
        if (ModSetTarget(me, c.target) && me->m_nTargetPoint != old && me->m_bMaster && me->m_pNet)
            me->m_pNet->Message(0x981, me->m_nTargetPoint, old);
        break;
    }
    case SH3MOD_CMD_DROP_CHARGES:
        for (SSimAutoList *e = s->m_pRacks; e; e = (SSimAutoList *)e->next) {
            wpn_DCRack *w = (wpn_DCRack *)e->m_nMember;
            if (!*(int *)&w->m_fChargesLeft)
                w->Drop(0, 1, SimClamp(c.depth, 0, me->m_fMaxDCDepth));
        }
        break;
    case SH3MOD_CMD_THROW_CHARGES:
        for (SSimAutoList *e = s->m_pKGuns; e; e = (SSimAutoList *)e->next) {
            wpn_KGun *w = (wpn_KGun *)e->m_nMember;
            if (!*(int *)&w->m_fChargesLeft && *(float *)&w->m_nReloadLeft == 0)
                w->Fire(0, 1, SimClamp(c.depth, 0, me->m_fMaxDCDepth), c.range);
        }
        break;
    case SH3MOD_CMD_HEDGEHOG:
        if (SSimAutoList *h = s->m_pHedgehogs) {
            wpn_Hedgehog *w = (wpn_Hedgehog *)h->m_nMember;
            if (!*(int *)&w->m_fSalvosOrdered && w->m_nLaunches) {
                w->Fire(1, 0, 0);
                sVirtual *net = (sVirtual *)s->m_nEventCamera;
                if (net)
                    net->Message(0x11, (uintptr_t)me->target, (uintptr_t)me->target);
            }
        }
        break;
    case SH3MOD_CMD_STAR_SHELL: {
        sObject *o0 = me->m_pGame->m_loader->World();
        float p[3] = { (float)(c.x - o0->local.t[0] * 10.0f), 0.0f, (float)(c.z - o0->local.t[2] * 10.0f) };
        me->Engage(p, 0, 0);
        break;
    }
    case SH3MOD_CMD_LEAVE_FORMATION:        // (as CheckDamage at the first damage)
        if (me->m_pRecord->m_pGroup) {
            me->LeaveFormation();
            while (me->m_pOrders)
                delete me->m_pOrders;
            if (me->m_pFollowGroup)
                me->Unfollow();
            while (me->m_pLedGroups)
                delete me->m_pLedGroups;
        }
        break;
    case SH3MOD_CMD_RELEASE_BOMBS:
        SimModReleaseBombs(me, c.count);
        break;
    case SH3MOD_CMD_ORDER: {
        if (c.count & SH3MOD_ORDER_REPLACE)
            while (me->m_pOrders)
                delete me->m_pOrders;
        if (CAIShipOrder *o = ModNewOrder(me, c))
            SimAIShipAppend(me, o);
        break;
    }
    case SH3MOD_CMD_GROUP_TASK:             // (as a contact report of that submarine contact, with the mod's task)
        for (CAIPoint *q = me->m_pContacts; q; q = (CAIPoint *)q->next)
            if (q->m_nKind == 1 && ModPointUnit((intptr_t)q) == c.target) {
                s_modTask = c.count;
                me->ReportContact((intptr_t)q);
                s_modTask = 0;
                break;
            }
        break;
    }
}
static void ModCommands(cmdr_AIShip *me)
{
    SH3Unit h = SH3MOD_UNIT_HANDLE(me->m_pRecord);
    SH3ModUnitCommand c;
    while (SH3MOD_UNIT_COMMAND(h, &c) == SH3MOD_OK)
        ModCommand(me, c);
}

// A mod made this ship its group's leader (GroupSetLeader, SH3MOD_UC_LEADER_NOW): hand the formation over as
// LeaveFormation does (the mission's leader through the host, the others' station offsets from this ship's), the
// old leader keeping station where it was; this ship's own offset is cleared (a leader has none).
static void ModTakeLead(cmdr_AIShip *me)
{
    CUnitGroup *f = me->m_pRecord->m_pGroup;
    if (f && f->m_pLeader != me->m_pRecord) {
        me->AIHost()->SetGroupLeader(me->m_pRecord);
        for (int i = 0; i < f->m_units.m_size; i++) {
            cmdr_AIShip *c = (cmdr_AIShip *)SimUnitCmdr(f->m_units.m_data[i]);
            if (c && c != me) {
                c->m_fStationSide -= me->m_fStationSide;
                c->m_fStationUp -= me->m_fStationUp;
                c->m_fStationAlong -= me->m_fStationAlong;
            }
        }
        me->m_fStationSide = me->m_fStationUp = me->m_fStationAlong = 0;
    }
    SH3MOD_UNIT_DONE(SH3MOD_UNIT_HANDLE(me->m_pRecord), SH3UC_LEADER);
}
// SH3F_AI_ORDER (5E E2): the head order as SH3AIOrderEntry gives it, to the filter; a changed value goes back into
// the order when it is one UnitOrders would take (only what changed: the game's values stay bit for bit), kind 0
// drops it and the next order is asked.  Returns the order the ship steers by now.
static bool ModChanged(const void *a, const void *b, size_t n) { return memcmp(a, b, n) != 0; }
static __declspec(noinline) CAIShipOrder *ModOrderFilter(cmdr_AIShip *me, CAIShipOrder *o)
{
    while (o) {
        SH3CtxAIOrder c = { sizeof(c), SH3MOD_UNIT_HANDLE(me->m_pRecord), 0 };
        for (const CAIShipOrder *p = o; p && c.orders < 1000; p = (const CAIShipOrder *)p->next)
            c.orders++;
        SH3AIOrderEntry e;
        memset(&e, 0, sizeof(e));
        e.kind = o->m_nType;
        float ox = 0, oz = 0;
        if (o->m_nType == SH3AO_GO || o->m_nType == SH3AO_STAR_SHELL) {
            sObject *w = me->m_pGame->m_loader->World();
            ox = w->local.t[0] * 10.0f;
            oz = w->local.t[2] * 10.0f;
            e.x = (double)((CAIShipPosBase *)o)->m_fX + ox;
            e.z = (double)((CAIShipPosBase *)o)->m_fZ + oz;
        }
        switch (o->m_nType) {
        case SH3AO_GO:
            e.speed = ((CAIShipGo *)o)->m_fSpeed / 0.51499933f;
            e.value = ((CAIShipGo *)o)->m_fRadius;
            e.side = ((CAIShipGo *)o)->m_fSide;
            break;
        case SH3AO_ATTACK_RUN:
            e.value = ((CAIShipTurn *)o)->m_fTurn;
            break;
        case SH3AO_STATION:
            e.value = ((CAIShipWait *)o)->m_fTime;
            break;
        case SH3AO_ZIGZAG:
            e.speed = ((CAIShipZig *)o)->m_fSpeed / 0.51499933f;
            e.value = ((CAIShipZig *)o)->m_fTime;
            e.side = ((CAIShipZig *)o)->m_fSide;
            break;
        }
        SH3AIOrderEntry was = e;
        SH3MOD_FILTER_VALUE(SH3F_AI_ORDER, &c, &e, sizeof(e));
        if (e.kind == 0) {
            delete o;
            o = (CAIShipOrder *)me->m_pOrders;
            continue;
        }
        bool speed = ModChanged(&e.speed, &was.speed, 4) && e.speed > 0 && e.speed <= 100.0f;
        bool side = ModChanged(&e.side, &was.side, 4) && e.side >= -1.0f && e.side <= 1.0f;
        bool value = ModChanged(&e.value, &was.value, 4) && e.value == e.value;
        bool pos = (ModChanged(&e.x, &was.x, 8) || ModChanged(&e.z, &was.z, 8)) && e.x == e.x && e.z == e.z &&
                   fabs(e.x) < 1e8 && fabs(e.z) < 1e8;
        switch (o->m_nType) {
        case SH3AO_GO:
            if (speed)
                ((CAIShipGo *)o)->m_fSpeed = e.speed * 0.51499933f;
            if (value && e.value >= 50.0f && e.value <= 1e6f)
                ((CAIShipGo *)o)->m_fRadius = e.value;
            if (side)
                ((CAIShipGo *)o)->m_fSide = e.side;
            // (fall through: the position)
        case SH3AO_STAR_SHELL:
            if (pos) {
                ((CAIShipPosBase *)o)->m_fX = (float)(e.x - ox);
                ((CAIShipPosBase *)o)->m_fZ = (float)(e.z - oz);
            }
            break;
        case SH3AO_ATTACK_RUN:
            if (value && e.value >= -1.0f && e.value <= 1.0f)
                ((CAIShipTurn *)o)->m_fTurn = e.value;
            break;
        case SH3AO_STATION:
            if (value && e.value > 0 && e.value <= 1e6f)    // (as UnitOrders takes)
                ((CAIShipWait *)o)->m_fTime = e.value;
            break;
        case SH3AO_ZIGZAG:
            if (speed)
                ((CAIShipZig *)o)->m_fSpeed = e.speed * 0.51499933f;
            if (value && e.value > 0 && e.value <= 1e6f)
                ((CAIShipZig *)o)->m_fTime = e.value;
            if (side && e.side != 0)
                ((CAIShipZig *)o)->m_fSide = e.side;
            break;
        }
        break;
    }
    return o;
}
// SH3F_UNIT_MAX_SPEED (5E E2): the engines' top speed in knots, to the filter; a lower answer caps the order.
static __declspec(noinline) float ModMaxSpeed(cmdr_AIShip *me, float speed)
{
    float top = AIShipOf(me->m_nShip)->m_Engine.m_fMaxSpeed / 0.51499933f;
    SH3CtxUnitMaxSpeed c = { sizeof(c), SH3MOD_UNIT_HANDLE(me->m_pRecord), me->m_nKind,
                             *(const float *)&me->m_nDamageBits, *(const float *)&me->m_nFloodBits };
    float v = SH3MOD_FILTER_F32(SH3F_UNIT_MAX_SPEED, &c, top);
    if (!(top > 0) || !(v < top))           // (a NaN: the game's)
        return speed;
    float k = v > 0 ? v / top : 0.0f;
    return speed > k ? k : speed < -k ? -k : speed;
}
#endif

// The steering: without orders the next waypoint (or the formation station: escorts may break off
// on a sweep), else the current order; slot 3 of the ship sets the rudder, slot 41 the throttle
// (less while flooding).  Evading (+0x148) turns hard away at full speed.
// FUNCTION: SH3SIM 0x1001cab0
void cmdr_AIShip::Navigate(float dt)
{
    CAIShipOrder *o = (CAIShipOrder *)m_pOrders;
#if defined(SH3MOD_DLL)
    if (o && SH3MOD_FILTERING(SH3F_AI_ORDER))      // the mod API (5E E2): SH3F_AI_ORDER
        o = ModOrderFilter(this, o);
#endif
    float rudder = 0;
    float speed = 0;
    if (!o) {
        CSimUnit *u = (CSimUnit *)m_nShip;
        CUnit *g = AIHydro(u)->m_p;
        if (g->m_nCurWaypoint < g->m_waypoints.m_size) {
            CWaypoint *w = g->m_waypoints.m_data[g->m_nCurWaypoint];
            sObject *o0 = m_pGame->m_loader->World();
            float d[3];
            float *vd = d; vd[0] = (float)(w->m_dX - o0->local.t[0] * 10.0f); vd[1] = w->m_fY - o0->local.t[1] * 10.0f;
            vd[2] = (float)(w->m_dZ - o0->local.t[2] * 10.0f); vd[0] = vd[0] - u->m_Frame.t[0]; vd[1] = vd[1] - u->m_Frame.t[1]; vd[2] = vd[2] - u->m_Frame.t[2];
            vd[1] = 0;
            float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
            CUnitGroup *f = m_pRecord->m_pGroup;
            cmdr_AIShip *l;
            if (!f || !f->m_pLeader || f->m_pLeader == m_pRecord || STAB_SEL((l = (cmdr_AIShip *)SimUnitCmdr(f->m_pLeader)) == this || !l, (l = (cmdr_AIShip *)SimUnitCmdr(f->m_pLeader)) == this)) {   // SIM-04: no leader commander: own steering
                u = (CSimUnit *)m_nShip;
                speed = (float)(AIHydro(u)->m_p->m_fSpeed * 0.51499933f) /
                        AIShipOf(u)->m_pRecs->m_pOwner->m_fMaxSpeed;
                rudder = (d[2] * u->m_Frame.r.m[0][2] - d[0] * u->m_Frame.r.m[2][2]) * 4.0f;
                if (!AIHydro(u)->m_p->m_pGroup)
                    rudder = SimClamp(rudder, -1.0f, 1.0f);
                else
                    rudder = SimClamp(rudder, -0.5f, 0.5f);
            } else {
                float k = SimAIShipKeep(this, l, &m_fStationSide, &speed, &rudder);
                *(float *)&m_nStationDistBits = k;
                if (m_nKind == 2 && k < 50.0f && SimRandExp() < dt * 0.00083333335f) {
                    CAIShipGo *go = new CAIShipGo;
                    go->m_fSpeed = (float)fabs(AIHydro((void *)l->m_nShip)->m_vBodyVel.v[2]) + 2.5749967f;
                    float *v = &go->m_fX;
                    SimAIShipDir(this, v);
                    SimMadV(v, ((CSimUnit *)l->m_nShip)->m_vV, v, go->m_fSpeed);
                    go->m_fY = 0;
                    SimMadV(v, ((CSimUnit *)m_nShip)->m_Frame.t, v, SimRandom(0.8f, 1.2f) * 800.0f);
                    go->m_fSide = (SimRandom(-1.0f, 1.0f) < 0 ? -1.0f : 1.0f) * 0.86f;   // NaN as 1.4b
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
            CSimUnit *u = (CSimUnit *)m_nShip;
            speed = SimAIShipThrottle(u, go->m_fSpeed);
            float d[3];
            d[2] = go->m_fZ - u->m_Frame.t[2];
            d[0] = go->m_fX - u->m_Frame.t[0];
            d[1] = 0;
            float dist = Normalize(*(float (*)[3])d, *(float (*)[3])d);
            m_fHeadingY = d[1];
            m_fHeadingX = d[0];
            m_fHeadingZ = d[2];
            float c = d[2] * ((CSimUnit *)m_nShip)->m_Frame.r.m[0][2] - d[0] * ((CSimUnit *)m_nShip)->m_Frame.r.m[2][2];
            if (go->m_fSide == 0)
                rudder = SimClamp(c * 4.0f, -1.0f, 1.0f);
            else {
                if (c * go->m_fSide < 0 && fabs(go->m_fSide) < fabs(c))
                    go->m_fSide = -go->m_fSide;
                rudder = go->m_fSide < 0 ? -1.0f : 1.0f;
            }
            if (!(dist < go->m_fRadius))
                break;
            delete o;
            break;
        }
        default:
            delete o;
            break;
        case 2:
            Engage(&((CAIShipPos *)o)->m_fX, 0, 0);
            delete o;
            break;
        case 3:
            if (m_nTargetPoint && ((CAIPoint *)m_nTargetPoint)->m_Link.m_pTarget) {
                SimAIShipAttack(this, (CAIPoint *)m_nTargetPoint, &((CAIShipTurn *)o)->m_fTurn, &rudder, &speed, dt);
                break;
            }
            delete o;
            break;
        case 4:
            if (!m_nTargetPoint)
                delete o;
            else
                SimAIShipStation(this, (CAIPoint *)m_nTargetPoint, &rudder, &speed, ((CAIShipWait *)o)->m_fTime);
            break;
        case 5: {
            CAIShipZig *z = (CAIShipZig *)o;
            speed = SimAIShipThrottle((CSimUnit *)m_nShip, z->m_fSpeed);
            SimApproach(&z->m_fSide, 0, 1.0f / z->m_fTime, dt);
            rudder = z->m_fSide;
            if (rudder == 0)
                delete o;
            break;
        }
        case 6:
            SimAIShipFollow(this, &rudder, &speed);
            break;
        }
    }
#if defined(SH3MOD_DLL)
    // The mods' controls: a leader takeover, an order (the torpedo evasion below still wins over it), a hold (wins
    // over everything; the flooding still slows the ship).  The game's own steering above ran as without them.
    SH3ModUnitControl mc;
    bool modded = SH3MOD_UNITS_CONTROLLED && ModUnitControl(this, &mc);
    if (modded && (mc.flags & SH3MOD_UC_LEADER_NOW))
        ModTakeLead(this);
    if (modded && (mc.flags & SH3UC_ORDER))
        ModSteer(this, mc, &rudder, &speed);
#endif
    if (m_nTorpedoSeen) {
        float s = speed;
        rudder = -(rudder < 0 ? -1.0f : 1.0f);
        speed = -1.0f;
        if (!(s < 0))
            speed = 1.0f;
    }
#if defined(SH3MOD_DLL)
    if (modded && (mc.flags & SH3UC_HOLD)) {
        rudder = mc.rudder;
        speed = mc.throttle;
    }
    if (SH3MOD_FILTERING(SH3F_UNIT_MAX_SPEED))     // (5E E2: SH3F_UNIT_MAX_SPEED)
        speed = ModMaxSpeed(this, speed);
#endif
    float r = rudder * 0.6981317f;
    ((CSimUnit *)m_nShip)->Message(0, *(unsigned int *)&r, 0);
    float fl = *(float *)&m_nFloodBits < 0.5f ? *(float *)&m_nFloodBits : 0.5f;
    if (speed < -1.0f)
        speed = -1.0f;
    else if (speed > 1.0f)
        speed = 1.0f;
    AIShipOf(m_nShip)->OrderPropeller((1.0f - (fl + fl)) * speed, -1);
}

bool SimAIHostile(cmdr_AIUnit *me, cmdr_AIUnit *u);   // 0x1001e310 (AIUnit.cpp)

// The sim's hit manager (CGameSim::m_colManager, SH3Collisions' SH3ColManager): GetStaticObjects (slot 17, no
// argument) lists the static objects, each probed with a ray (CStaticObject::Collide2).
#include "../SH3Collisions/StaticObject.h"

// Collision avoidance (obj_Hydro's length and beam, m_fMassKg mass, m_fGCHeight centre of gravity height,
// m_Coef[1].m_fDraught the submerged draught, m_vBodyVel.v[2] the forward speed; unit_Ship's engines): against every unit of CSimController::s_p44980 within reach that is
// not an airplane or a hostile submarine, steer off the nearest crossing (SimAsin of the miss
// distance) and slow down or back off before the earliest collision; back off before a collider
// ahead (hit manager probe) and from shallow water on either side.
// FUNCTION: SH3SIM 0x1001d110
void cmdr_AIShip::AvoidCollisions()
{
    float rec0 = AIShipOf((void *)m_nShip)->m_pRecs->m_fOrder;
    float speed = 3.402823466e+38f;
    float rudder = 3.402823466e+38f;
    float bestD = 3.402823466e+38f;
    float bestT = 3.402823466e+38f;
    for (SSimAutoList *e = (SSimAutoList *)s_p44980; e; e = (SSimAutoList *)e->next) {
        CSimUnit *o = (CSimUnit *)e->m_nMember;
        CSimUnit *s = (CSimUnit *)m_nShip;
        float dx = o->m_Frame.t[0] - s->m_Frame.t[0];
        float dz = o->m_Frame.t[2] - s->m_Frame.t[2];
        float d2 = dx * dx + dz * dz;
        float rr = AIHydroLen(s) + AIHydroLen(o);
        if (!(rr > 400.0f))     // NaN as 1.4b
            rr = 400.0f;
        CUnit *g;
        cmdr_AIUnit *c;
        if (!(d2 > rr * rr) && !(d2 < 0.1f) && (AIHydro(o)->m_p || !(AIHydro(o)->m_fMassKg < 2000.0f)) &&
            !o->IsKindOf(0x393E3683) &&
            (!o->IsKindOf(0x2E7A6593) || (g = AIHydro(o)->m_p) == 0 || (c = SimUnitCmdr(g)) == 0 ||
             !SimAIHostile(this, c) || !(AIHydro((void *)m_nShip)->m_fMassKg > 812837.6f)) &&
            !(((CSimUnit *)m_nShip)->m_Frame.t[1] - AIHydro((void *)m_nShip)->m_fGCHeight > o->m_Frame.t[1] - AIHydro(o)->m_fGCHeight + AIHydro(o)->m_Coef[1].m_fDraught + 20.0f)) {
            float d = SimFastSqrt(d2);
            float inv = 1.0f / d;
            dx *= inv;
            dz = inv * dz;
            float rv[3];
            rv[0] = ((CSimUnit *)m_nShip)->m_vV[0] - o->m_vV[0];
            rv[1] = 0;
            rv[2] = ((CSimUnit *)m_nShip)->m_vV[2] - o->m_vV[2];
            float close = rv[0] * dx + rv[2] * dz;
            float t;
            if (!(close <= 0.1f))
                t = d / close;
            else
                t = 1.7014117e+38f;
            s = (CSimUnit *)m_nShip;
            if (d <= bestD && (AIHydro(s)->m_vBodyVel.v[2] < 0.51499933f || dx * s->m_vV[0] + dz * s->m_vV[2] > 0)) {
                Normalize(*(float (*)[3])rv, *(float (*)[3])rv);
                float cr = rv[0] * dz - rv[2] * dx;
                float a = AIHydroLen((void *)m_nShip) > AIHydroBeam((void *)m_nShip) ? AIHydroLen((void *)m_nShip) : AIHydroBeam((void *)m_nShip);
                float b = AIHydroLen(o) > AIHydroBeam(o) ? AIHydroLen(o) : AIHydroBeam(o);
                float m = (float)((fabs(cr) * d - (b + a) * 0.5f) - 200.0f);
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
                s = (CSimUnit *)m_nShip;
                float hs = (float)(fabs(dx * s->m_Frame.r.m[0][2] + dz * s->m_Frame.r.m[2][2]) * AIHydroLen(s) * 0.5f);
                if (hs < AIHydroBeam(s))
                    hs = AIHydroBeam(s) * 0.5f;
                float ho = (float)(fabs(dx * o->m_Frame.r.m[0][2] + dz * o->m_Frame.r.m[2][2]) * AIHydroLen(o) * 0.5f);
                if (ho < AIHydroBeam(o))
                    ho = AIHydroBeam(o) * 0.5f;
                if (!(close > 0))
                    close = 0;
                float m = close * 15.0f + 100.0f;
                float lim = m + ho + hs;
                if (!(d < lim) || ((s = (CSimUnit *)m_nShip, !(AIHydro(s)->m_vBodyVel.v[2] < 0.5f)) && !(dx * s->m_vV[0] + dz * s->m_vV[2] > 0))) {
                    if (rec0 != 0 && AIHydro(o)->m_vBodyVel.v[2] < 0.5f && AIHydro((void *)m_nShip)->m_vBodyVel.v[2] < 0.5f && fabs(rudder) > 0.08726646f) {
                        speed = -2.0599973f / AIShipOf((void *)m_nShip)->m_pRecs->m_pOwner->m_fMaxSpeed;
                        bestT = t;
                    }
                } else {
                    float f = dx * ((CSimUnit *)m_nShip)->m_Frame.r.m[0][2] + dz * ((CSimUnit *)m_nShip)->m_Frame.r.m[2][2];
                    if (!(f <= 0)) {
                        if (d < m * 0.5f + ho + hs || AIHydro(s)->m_vBodyVel.v[2] < 0.51499933f || AIHydro(s)->m_fMassKg <= AIHydro(o)->m_fMassKg) {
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
    CSimUnit *s = (CSimUnit *)m_nShip;
    if (AIShipOf(s)->m_pRecs->m_fOrder != 0 || fabs(AIHydro(s)->m_vBodyVel.v[2]) > 0.51499933f) {
        SH3ColManager *hm = SimHitMgr(m_pGame);
        if (hm) {
            sRayTracingParams p;
            p.dir[0] = s->m_Frame.r.m[0][2];
            sObject *obj = (sObject *)((CSimController *)m_Link.m_pTarget)->target;
            p.dir[1] = s->m_Frame.r.m[1][2];
            p.dir[2] = s->m_Frame.r.m[2][2];
            if (AIHydro(s)->m_vBodyVel.v[2] < 0) {
                p.dir[0] *= -1.0f;
                p.dir[1] *= -1.0f;
                p.dir[2] *= -1.0f;
            }
            p.tmin = 0;
            p.tmax = (float)((AIHydroLen(s) * 0.6f + fabs(AIHydro(s)->m_vBodyVel.v[2]) * 30.0f) * 0.1f);
            p.org[2] = obj->world.t[2];
            p.org[0] = obj->world.t[0];
            p.filter = 0;
            p.org[1] = (obj->geometry->bboxMin[1] + obj->world.t[1]) - 0.1f;
            p.hit = 0;
            for (TListNode<CStaticObject> *e = (TListNode<CStaticObject> *)hm->GetStaticObjects(); e; e = (TListNode<CStaticObject> *)e->next) {
                if (e->owner->Collide2(&p))
                    speed = SimAIShipThrottle((CSimUnit *)m_nShip, -0.5f);
            }
        }
        CTerrain *tr = m_pGame->m_terrain;
        CTerrainTiles *h;
        if (tr && (h = tr->m_tiles) != 0) {
            float side = -1.0f;
            do {
                CSimUnit *u = (CSimUnit *)m_nShip;
                float k = side * AIHydroLen(u) * 0.65f;
                // the probe point: 1.4b rounds px (both steps) and pz to float in memory (0x1001d88e / 0x1001d8b5 /
                // 0x1001d8d0) before the double world position; `volatile` keeps that rounding under x87 (VC7.1
                // build), under SSE2 a float is rounded anyway (TEST_DECISIONS.md item 15, FNSIM-3)
                volatile float px = u->m_Frame.r.m[0][2] * k + u->m_Frame.t[0]; px = u->m_vV[0] * 30.0f + px;
                sObject *o0 = m_pGame->m_loader->World();
                float pz1 = u->m_Frame.r.m[2][2] * k + u->m_Frame.t[2]; volatile float pz = u->m_vV[2] * 30.0f + pz1;
                double wx = o0->local.t[0] * 10.0f + px;
                double wz = o0->local.t[2] * 10.0f + pz;
                if (wx > 2.16e7)
                    wx -= 4.32e7;
                if (wx < -2.16e7)
                    wx += 4.32e7;
                if (wz > 1.08e7)
                    wz -= 2.16e7;
                if (wz < -1.08e7)
                    wz += 2.16e7;
                float ht = h->GetHeight(wx, wz);
                if (((CSimUnit *)m_nShip)->m_Frame.t[1] - AIHydro((void *)m_nShip)->m_fGCHeight - 1.0f < ht) {
                    u = (CSimUnit *)m_nShip;
                    speed = (-0.5f - AIHydro(u)->m_vBodyVel.v[2]) * side * 0.970875f + AIHydro(u)->m_vBodyVel.v[2] / AIShipOf(u)->m_Engine.m_fMaxSpeed;
                }
                side += 2.0f;
            } while (side < 2.0f);
        }
    }
#if defined(SH3MOD_DLL)
    {   // a mod's hold (SH3UC_HOLD): its throttle and rudder stand (Navigate set them); no avoidance over them
        SH3ModUnitControl mc;
        if (SH3MOD_UNITS_CONTROLLED && ModUnitControl(this, &mc) && (mc.flags & SH3UC_HOLD))
            return;
    }
#endif
    if (rudder != 3.402823466e+38f)
        ((CSimUnit *)m_nShip)->Message(0, *(unsigned int *)&rudder, 0);
    if (speed != 3.402823466e+38f)
        AIShipOf(m_nShip)->OrderPropeller(speed, -1);
}

// The ship's damage (+0x18C: the rudders' parts, after Init the CSimAttached in m_Rudders.m_pObjects, the
// propellers' engine and part damage, the flooded parts' shares) and the flooding (+0x190, weighted).  The first damage in a formation makes the ship leave it; 80% damage or a
// list past 60 degrees makes the commander leave the ship.
// FUNCTION: SH3SIM 0x1001da20
void cmdr_AIShip::CheckDamage()
{
    float old = *(float *)&m_nDamageBits;
    unit_Ship *s = AIShipOf(m_nShip);
    float *dmg = (float *)&m_nDamageBits;
    *dmg = *((CSimAttached *)s->m_Rudders.m_pObjects[0])->m_pBoundDamage;
    if (s->m_Rudders.m_pObjects[1])
        *dmg = (*dmg + *((CSimAttached *)s->m_Rudders.m_pObjects[1])->m_pBoundDamage) * 0.5f;
    for (int i = 0; i < AIShipOf(m_nShip)->m_nRecs; i++) {
        SShipRec *r = &s->m_pRecs[i];
        *dmg += 1.0f - (1.0f - *((float **)r->m_pOwner->m_pPropDamage)[i]) * (1.0f - *((CSimAttached *)r->m_pProp)->m_pBoundDamage);
    }
    float w = 0;
    float *flood = (float *)&m_nFloodBits;
    *flood = 0;
    for (int j = 0; j < AIHydro((void *)m_nShip)->m_nWet; j++) {
        SHydroWet *c = &s->m_pWet[j];
        if (*c->m_pLevel != 0) {
            *flood += *c->m_pLevel * c->m_fShare;
            w += c->m_fShare;
        }
    }
    float d = (*dmg += w);
    if (d != 0) {
#if defined(SH3MOD_DLL)
        bool modLeave = m_pRecord->m_pGroup && old == 0;
        if (modLeave && SH3MOD_OWNED(SH3OV_UNIT_AI))    // the mod API (5E E1): SH3AD_LEAVE_FORMATION
            modLeave = ModAIDecide(this, SH3AD_LEAVE_FORMATION, true, d, *flood);
        if (modLeave) {
#else
        if (m_pRecord->m_pGroup && old == 0) {
#endif
            LeaveFormation();
            while (m_pOrders)
                delete m_pOrders;
            if (m_pFollowGroup)
                Unfollow();
            while (m_pLedGroups)
                delete m_pLedGroups;
        }
#if defined(SH3MOD_DLL)
        bool modRetire = w >= 0.8f || ((CSimUnit *)m_nShip)->m_Frame.r.m[1][1] < 0.5f;
        if (SH3MOD_OWNED(SH3OV_UNIT_AI))    // (SH3AD_RETIRE)
            modRetire = ModAIDecide(this, SH3AD_RETIRE, modRetire, d, *flood);
        if (modRetire)
            Leave(0);
#else
        if (w >= 0.8f || ((CSimUnit *)m_nShip)->m_Frame.r.m[1][1] < 0.5f)   // the flooding weight (not d), as 1.4b
            Leave(0);
#endif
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
//   CSimCountLink::Clear
