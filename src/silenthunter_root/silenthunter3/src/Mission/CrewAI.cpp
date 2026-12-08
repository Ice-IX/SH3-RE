// CrewAI.cpp -- the player sub's weapon stations (CWeaponStations) and the crew AI: crew tasks, gun crews, attack / alert / speed / target tasks and their configuration (Data/Cfg/CrewAI.cfg, g_CrewAI 0x554b18). Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.  TU: 0x4c03f0-0x4c48cf, rdata 0x52a948-0x52ab7b, .data 0x53d0cc-0x53d0f3, .bss 0x554b18; initializer 0x51b3f0, atexit 0x51ca60.  Name FITTED (no __FILE__ string). Split from MisFight.cpp (pb26): sh3.exe's MisFight .rdata range holds three plain-.rdata runs (cl puts every namespace-scope const of an object into one plain .rdata section ahead of its COMDATs): none at the air-strike head (0x52a700: its COMDATs, __FILE__ "MisFight.cpp" 0x52a724), -1000.0f at 0x52a758 (unreferenced) before the Contacts.cfg strings 0x52a75c-0x52a947 read only by CContactSettings::Load 0x4c0090, and -1000, 3, 30, -1000 at 0x52a948-0x52a957 (unreferenced) before the crew-task vftables 0x52a958 and CCrewAIConfig's strings 0x52a9c4. The start of this object inside 0x4c0090-0x4c125f is not fixed by data: CWeaponStations and the angle helpers (0x4c03f0-0x4c125f, no own .rdata) are kept here by caller grouping (the crew tasks call AngleDifference / MaxOf); FITTED.  The declarations below are MisFight.cpp's (shared).
#include "../Stability/Stability.h"




#include "MisFight.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"      // g_AirStrike
extern const float g_ca52a948 = -1000.0f; extern const float g_ca52a94c = 3.0f; extern const float g_ca52a950 = 30.0f; extern const float g_ca52a954 = -1000.0f; class SubCmd { public: int ExecuteCmd(int cmd, int p1, int p2, int p3); };   // (SubCmd: the crew's message receiver is the sub's command object, 0x512570 is SubCmd::ExecuteCmd, sh3commands/InOutCmd/SubCmd.h; MisFight.h's CCrewMsgHandler is the pointer's view: alias-decisions.md, fableL8.)  FITTED (fableL7): the object's plain .rdata 0x52a948-0x52a958, four constants no code reads (the first as MisContacts.h's kContactUnknown, then the run 3 / 30 / -1000 that MisTDC.obj has at 0x529e90: named constants of shared headers whose uses fold; names and headers unknown)
// Dynamic initializers (placed in the .CRT$XCU block) and the atexit destructor:
// FUNCTION: SH3 0x0051b3f0
// FUNCTION: SH3 0x0051ca60
CCrewAIConfig g_CrewAI;                             // 0x554b18

float CCrewAIConfig::ms_cannonRange[3] = { 1000.0f, 3000.0f, 5000.0f };
float CCrewAIConfig::ms_aaGunsRange[3] = { 300.0f, 700.0f, 1000.0f };
float CCrewAIConfig::ms_cannonSelectionRange = 8000.0f;
float CCrewAIConfig::ms_aaGunsSelectionRange = 2500.0f;
float CCrewAIConfig::ms_torpedoRange = 2000.0f;
float CCrewAIConfig::ms_deckGunsRange = 2000.0f;


static __forceinline void AirStrikeFoldPin(SAirStrikeState* s, bool b) { if (b) s->m_nAirTimer = 0; }
// FITTED (codegen-recipes item 80): a folded inline with a constant bool argument keeps the constant loops of UpdateAirStrikes rolled, as
// sh3.exe's 3-iteration sideShare loop (0x4bf9e7..0x4bf9fa) with its kept zero stores (0x4bf978..); the call emits no code.




// Once every g_AirStrike.m_nStepsBetweenSessions logic steps: collects the air bases
// (airfields and carriers) in range of the player and the possible targets, then for every
// base/target pair rolls an air strike, posts it to the clients and creates it.


// Spawns an air strike: `planes` aircraft of air group `group` of the base's platform fly from
// 41 km out to the target position and back; the second plane of each pair flies offset.




//////////////////////////////////////////////////////////////////////////////
// Crew AI tasks
//////////////////////////////////////////////////////////////////////////////

// The base task's compiler-generated members (shared by identical-code folding with the
// trivial derived ones):
// FUNCTION: SH3 0x004c2190
//   CCrewTask::`scalar deleting destructor'
// FUNCTION: SH3 0x004c1260
//   CCrewTask::GetClassID
// FUNCTION: SH3 0x004c1270
//   CCrewTask::IsKindOf
// FUNCTION: SH3 0x004c1290
//   CCrewTask::OnMessage
// FUNCTION: SH3 0x004c12a0
//   CTargetTask::GetClassID
// FUNCTION: SH3 0x004c12b0
//   CTargetTask::IsKindOf
// FUNCTION: SH3 0x004c21c0
//   CGunCrewTask::GetClassID
// FUNCTION: SH3 0x004c12d0
//   CGunCrewTask::IsKindOf
// FUNCTION: SH3 0x004c12f0
//   CGunCrewTask::Reset
// FUNCTION: SH3 0x004c21d0
//   CAlertTask::GetClassID
// FUNCTION: SH3 0x004c21e0
//   CAlertTask::IsKindOf
// FUNCTION: SH3 0x004c1660
//   CAlertTask::Reset
// FUNCTION: SH3 0x004c1640
//   CAttackTask::Reset
// FUNCTION: SH3 0x004c2300
//   CAttackTask::Start
// FUNCTION: SH3 0x004c22a0
//   CManGunsTask::GetClassID
// FUNCTION: SH3 0x004c22b0
//   CManGunsTask::IsKindOf
// FUNCTION: SH3 0x004c22d0
//   CSpeedTask::GetClassID
// FUNCTION: SH3 0x004c22e0
//   CSpeedTask::IsKindOf
// FUNCTION: SH3 0x004c1300
//   CSpeedTask::Reset
// FUNCTION: SH3 0x004c4000
//   CCrewAI::GetClassID
// FUNCTION: SH3 0x004c4010
//   CCrewAI::IsKindOf
// FUNCTION: SH3 0x004c4030
//   CCrewAI::`scalar deleting destructor'
// FUNCTION: SH3 0x004c2260
// (matches since the engine headers make the uncached imports noinline; codegen-recipes.md item 1)
//   CGunCrewTask::`scalar deleting destructor'

inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }
// FUNCTION: SH3 0x004c2200
// (m_deck and m_aa are initialised by SGunSettings(), FITTED, see MisFight.h)
CGunCrewTask::CGunCrewTask()


{
    Start();
}

// Crew orders arrive as command ids (the low 16 bits of `msg`; the same ids as the player's
// order buttons/keys, see sh3commands).  Every task sees every order (CCrewAI::Dispatch) and
// reacts to its own ones.  Man guns: 0x117 man the AA/deck stations (for their man time),
// 0x118 / 0x119 cancel.
// FUNCTION: SH3 0x004c3ba0
int CManGunsTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    switch (msg & 0xffff) {
    case 0x118:
    case 0x119:
        Reset();
        break;
    case 0x117:
        Reset();
        ManGuns();
        break;
    }
    return 0;
}

// Speed/target-tracking orders: 0x125 and 0x126 (0x126 = the "flank" variant, which tracks only
// types 0-13) start tracking the nearest recent contact, 0x124 stops.
// FUNCTION: SH3 0x004c3be0
int CSpeedTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    msg &= 0xffff;
    switch (msg) {
    case 0x125:
    case 0x126:
        Reset();
        if (m_nOrder != msg) {
            STAB_DO(if (g_pSubWeapon->m_pCtl) g_pSubWeapon->m_pCtl->m_nSpeedCmd = 0) STAB_ORIG(g_pSubWeapon->m_pCtl->m_nSpeedCmd = 0)   // MIS-65: no gun helper (Init found no tube system)
            m_n0c = 0;
        }
        m_nOrder = msg;
        break;
    case 0x124:
        Reset();
        break;
    }
    return 0;
}
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_CREWAI_SPEEDTASK(order)
#define CP_CREWAI_MANNED(w)                     w->m_bManned
#define CP_CREWAI_UNMAN(w)                      w->m_bManned = false
#endif
#line 155
// FUNCTION: SH3 0x004c3e80
void CSpeedTask::Update(float dt)
{ CP_CREWAI_SPEEDTASK(m_nOrder)
    if (m_nOrder >= 0x125 && m_nOrder <= 0x126)
        Execute(dt, m_nOrder == 0x126);
}

// FUNCTION: SH3 0x004c3eb0
// (matches since the engine headers make the uncached imports noinline; codegen-recipes.md item 1)
CCrewAI::CCrewAI(char* sim)
{
    m_pSim = sim;
    m_pos.m_dZ = 0.0;
    m_pos.m_dX = 0.0;
    m_n120 = -1;
    m_n124 = -1;
    m_pHandler = 0;
    m_p128 = 0;
    m_pWeapons = 0;
    m_pos.m_fY = 0;
    m_time = 0;
    m_attack.m_pOwner = this;
    m_alert.m_pOwner = this;
    m_gunCrew.m_pOwner = this;
    m_target.m_pOwner = this;
    m_manGuns.m_pOwner = this;
    m_speed.m_pOwner = this;
}

// FUNCTION: SH3 0x004c4050
// (matches since the engine headers make the uncached imports noinline; codegen-recipes.md item 1)
//   CCrewAI::~CCrewAI (inline, emitted for the deleting destructor)

// The unit's object as seen by the crew AI (CCrewAI::m_pHandler+0x84).
struct SCrewObjNode { char _a[0x20]; sRuntimeInstance* m_pSubObjects; char _b[0xa0 - 0x24]; sRuntimeInstance* m_pParts; };
struct SCrewObj { char _a[0x2c]; SCrewObjNode* m_pNode; };
struct SSideInfo { char _a[0x5c]; int m_nSide; };
struct SSensorRoot { char _a[0x28]; SSideInfo* m_pSide; };
int OppositeSide(int side);         // 0x4bc460 (MissionGenerator.cpp)

// Entry point of a crew order: on first use it finds the unit's weapon system (0x3b180ecd) and
// sensor root (side, enemy side), refreshes the mission time and the unit's position, then
// hands the order to every task.
// FUNCTION: SH3 0x004c4100
int CCrewAI::Dispatch(unsigned int msg, int a, int b, int c, CCrewMsgHandler* handler)
{
    if (g_pContactsMgr && g_pSubWeapon) {
        if (!m_pHandler)
            m_pHandler = handler;
        if (STAB_SEL(!m_pWeapons && m_pHandler && ((SCrewObj*)((void**)m_pHandler)[0x84 / 4]) && ((SCrewObj*)((void**)m_pHandler)[0x84 / 4])->m_pNode && ((SCrewObj*)((void**)m_pHandler)[0x84 / 4])->m_pNode->m_pParts, !m_pWeapons && m_pHandler))   // MIS-77: unit without node / parts
            m_pWeapons = (SWeaponSystem*)((SCrewObj*)((void**)m_pHandler)[0x84 / 4])->m_pNode->m_pParts->FindByID(0, 0x3b180ecd, 3);
        if (STAB_SEL(!m_p128 && m_pHandler && ((SCrewObj*)((void**)m_pHandler)[0x84 / 4]) && ((SCrewObj*)((void**)m_pHandler)[0x84 / 4])->m_pNode, !m_p128 && m_pHandler)) {   // MIS-77
            sRuntimeInstance* sub = ((SCrewObj*)((void**)m_pHandler)[0x84 / 4])->m_pNode->m_pSubObjects;
            if (sub) {
                m_p128 = sub->FindByID(0xa667529f, 0x7c5c6cff, 0);
                if (m_p128 && ((SSensorRoot*)m_p128)->m_pSide) {
                    m_n120 = ((SSensorRoot*)m_p128)->m_pSide->m_nSide;
                    m_n124 = OppositeSide(m_n120);
                }
            }
        }
        m_time = SecondsBetween((SYSTEMTIME*)&g_StartDate, (SYSTEMTIME*)(m_pSim + 0x82c));
        if (m_pHandler)
            GetUnitPosition(m_pSim, ((SUnitPos**)m_pHandler)[0x84 / 4], &m_pos);
        m_attack.OnMessage(msg, a, b, c);
        m_alert.OnMessage(msg, a, b, c);
        m_target.OnMessage(msg, a, b, c);
        m_gunCrew.OnMessage(msg, a, b, c);
        m_manGuns.OnMessage(msg, a, b, c);
        m_speed.OnMessage(msg, a, b, c);
    }
    return 0;
}

// Steering interface of the unit (crew unit +0x84 -> +0x118 handler's +0x84).
struct SHelm {
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual void SetRudder(int mode, float rate, int flags);     // +0c
};
float __cdecl GetSpeedKnots(struct SUnitSim* unit);       // 0x4b7f90 (Logging.cpp)
inline bool __cdecl IsAngleBetween(float a, float from, float to) { float x = a; float hi = to; if (to < from) { hi = to + 360.0f; if (a <= to) x = a + 360.0f; } return x >= from && x <= hi; }   // 0x490890: a header inline (COMDAT; RadioReports.obj's copy is the one the linker keeps). With the body in the TU c2 knows the call writes no memory: address-taken locals survive it (EvaluateTarget's from / to)
float __cdecl GetUnitHeading(struct SUnitSim* unit);     // 0x4b7f20 (Logging.cpp: heading of the unit's data, 0 if none)

// Damage model of the player's boat (crew unit object), as read by the attack task.
struct SDamageNode { char _a[0xa4]; float* m_pDamage; };            // +a4
struct SCompartment { char _a[0x10]; SDamageNode* m_pNode; char _b[0x20 - 0x14]; };
struct SDamageUnit {
    char _a[0x2d4];
    SDamageNode* m_pEngines[2];     // +2d4, +2d8
    char _b[0x320 - 0x2dc];
    SCompartment* m_pCompartments;  // +320
    int m_nCompartments;            // +324
    char _c[0x37c - 0x328];
    float** m_ppFlooding;           // +37c
};

float __cdecl GetUnitDepth(struct SUnitSim* unit);  // 0x4b8010 (Logging.cpp)
float __cdecl GetValue388(struct SUnitSim* unit);    // 0x4b7fe0 (UnitUtils.cpp; the maximum speed in knots)

// Torpedo attack run (orders 0xa8..0xab): dive to periscope depth, build up speed, then
// turn 90/180 degrees to port or starboard and report when the turn is complete.
// Details: phase 0 orders depth 25 m if shallower than 25 m; phase 1 waits for 80% of the
// maximum speed and the depth within 2 m, then orders the turn (0xa8 -90, 0xa9 -180, 0xaa +90,
// 0xab +180 degrees); phase 2 ends inside 30 degrees of the new heading.  Gives up after 450 s.
// The ForwardMessage ids (0x40093, 0x40097, 0x4009f, 0x400a0, 0x400a1, 0x400a2) are commands
// sent back to the boat (helm/depth/speed orders; exact meanings in sh3commands).
// FUNCTION: SH3 0x004c2440 (fable2: the time-out and both heading arms each end in their own `Reset(); return;' -- c2 merges the equal tails after RegForTemp, so every copy's vtable loads are rotation picks; item 147)
void CAttackTask::Attack(float dt)
{
    if (dt == 0.0f)
        m_n14 = 0;
    m_n18 += dt;
    if (m_n18 > 450.0f) {
        Reset();
        return;
    }
    switch (m_n14) {
    case 2:
        if ((m_n08 == 0xa8 || m_n08 == 0xa9) &&
            IsAngleBetween(GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]), AddAngles(m_n10, -30.0f), m_n10)) {
            ForwardMessage(0x400a1, 0, 0, 1);
            ForwardMessage(0x40093, 0, 0, 1);
            Reset();
            return;
        }
        if ((m_n08 == 0xaa || m_n08 == 0xab) &&
            IsAngleBetween(GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]), m_n10, AddAngles(m_n10, 30.0f))) {
            ForwardMessage(0x400a1, 0, 0, 1);
            ForwardMessage(0x40093, 0, 0, 1);
            Reset();
            return;
        }
        return;
    case 0: {
        ForwardMessage(0x40097, 0, 0, 1);
        ForwardMessage(0x400a1, 0, 0, 1);
        m_n1c = GetUnitDepth((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]);
        if (m_n1c >= -25.0f) {
            float depth = 25.0f;
            m_n1c = -25.0f;
            ForwardMessage(0x400a2, *(int*)&depth, 0, 1);
        }
        m_n14 = 1; }
    case 1: {
        float speed = GetSpeedKnots((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]);
        if (!(GetValue388((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]) * 0.8f < speed))
            return;
        float hi = m_n1c + 2.0f;
        float lo = m_n1c - 2.0f;
        float depth = GetUnitDepth((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]);
        if (!(depth >= lo && depth <= hi))   // NaN depth returns (sh3.exe: test ah,1/jne, test ah,41h/jp)
            return;
        m_n0c = GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]);
        switch (m_n08) {
        case 0xa8:
            ForwardMessage(0x4009f, 0, 0, 1);
            m_n10 = AddAngles(m_n0c, -90.0f);
            break;
        case 0xa9:
            ForwardMessage(0x4009f, 0, 0, 1);
            m_n10 = AddAngles(m_n0c, -180.0f);
            break;
        case 0xaa:
            ForwardMessage(0x400a0, 0, 0, 1);
            m_n10 = AddAngles(m_n0c, 90.0f);
            break;
        case 0xab:
            ForwardMessage(0x400a0, 0, 0, 1);
            m_n10 = AddAngles(m_n0c, 180.0f);
            break;
        }
        m_n14 = 2;
        return;
    }
    }
}

// Turn the boat to the ordered heading (order 0x9d).
// FUNCTION: SH3 0x004c2740 (two SetRudder calls; FITTED ref and casts)
void CAttackTask::Turn(int)
{
    float d = m_n10 - GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]);
    if (d > 180.0f)
        d -= 360.0f;
    if (d < -180.0f)
        d += 360.0f;
    if (fabs(d) < 1.0f) {
        Reset();
        ForwardMessage(0x400a1, 0, 0, 1);
        return;
    }
    float rate = (float)(d * 3.0f) * 0.017453292f;
    if (GetSpeedKnots((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]) > 0.0f) {   // two calls, helm reloaded per arm
        float& r = rate; r = (float)(-r); ((SHelm*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->SetRudder(0, (float)r, 0);   // FITTED: r keeps the store+reload; FITTED (tc2 pass): the two code-neutral (float) casts put the helm vptr load before the rate fstp (item 97)
    } else
        ((SHelm*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->SetRudder(0, rate, 0);

}

// FUNCTION: SH3 0x004c43b0
void CAttackTask::Update(float dt)
{
    if (!m_pOwner || !m_pOwner->m_pHandler)
        Reset();
    if (m_n08) {
        switch (m_n08) {
        case 0xa8: case 0xa9: case 0xaa: case 0xab:
            Attack(dt);
            break;
        case 0x9d:
            Turn(*(int*)&dt);
            break;
        }
    }
}

// 0xa8..0xab start an attack run (if CanAttack), 0x9d turns by `a` degrees; most other helm,
// depth and speed orders given directly by the player (c == 0) cancel a running attack.
// FUNCTION: SH3 0x004c42a0
int CAttackTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    msg &= 0xffff;
    switch (msg) {
    case 0xa8: case 0xa9: case 0xaa: case 0xab:
        Reset();
        if (CanAttack()) {
            m_n08 = msg;
            Attack(0);
        }
        return 0;
    case 0x9d:
        Reset();
        m_n08 = 0x9d;
        m_n10 = AddAngles(GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]), *(float*)&a);
        Turn(0);
        return 0;
    case 0x9e: case 0x9f: case 0xa0: case 0xa1:
        if (c)
            break;
        Reset();
        goto stop_attack;
    case 0x87: case 0x88: case 0x91: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: case 0x98:
    case 0x99: case 0x9b: case 0x9c: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7:
    case 0xad: case 0xae:
        if (c)
            break;
    stop_attack:
        if (m_n08 >= 0xa8 && m_n08 <= 0xab)
            Reset();
        break;
    }
    return 0;
}

int __cdecl RandomInt(int n);       // 0x417f30
struct SRouteWaypoint : public CEarthCoords {
    char _a[0x28 - 0x20];
    int m_nBranch;                  // +28 alternative next waypoint, -1 = none
    int m_nBranchChance;            // +2c percent
};
struct SRouteUnit : public CEarthCoords {   // the player's CUnit (CWaypointList at +0x20)
    char _a[0x28 - 0x20];
    SRouteWaypoint** m_ppWaypoints; // +28
    int m_nWaypoints;               // +2c
    char _b[0x34 - 0x30];
    int m_nNextWaypoint;            // +34
    char _c[0x78 - 0x38];
    float m_fHeading;               // +78
};
struct SRouteOwner { char _a[0x28]; SRouteUnit* m_pUnit; };

// Navigation along the plotted course while the alert task is in mode 1: advances the
// waypoint and orders the turn towards it.
// FUNCTION: SH3 0x004c2840
void CAlertTask::FollowCourse()
{
    if (m_n0c != 1)
        return;
    STAB_DO(if (!m_pOwner->m_p128 || !((SRouteOwner*)m_pOwner->m_p128)->m_pUnit) return) SRouteUnit* u = ((SRouteOwner*)m_pOwner->m_p128)->m_pUnit;   // MIS-77
    int n = u->m_nWaypoints;
    if (!n)
        Reset();
    if (u->m_nNextWaypoint >= n)
        return;
    SRouteWaypoint* wp = u->m_ppWaypoints[u->m_nNextWaypoint];
    if (u->FastDistanceTo(*wp) < 100.0f) {
        u->m_nNextWaypoint = (wp->m_nBranch >= 0 && RandomInt(100) < wp->m_nBranchChance) ? wp->m_nBranch
                                                                                         : u->m_nNextWaypoint + 1;
    }
    if (u->m_nNextWaypoint >= n) {
        Reset();
        return;
    }
    float bearing = u->AngleTo(*u->m_ppWaypoints[u->m_nNextWaypoint]);
    float heading = u->m_fHeading;
    if (GetSpeedKnots((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]) < 0.0f)
        bearing = AddAngles(bearing, 180.0f);
    float lo = AddAngles(bearing, -1.0f);
    float hi = AddAngles(bearing, 1.0f);
    if (IsAngleBetween(heading, lo, hi))
        return;
    if (m_pOwner->m_attack.m_n08 == 0x9d && IsAngleBetween(m_pOwner->m_attack.m_n10, lo, hi))
        return;
    float turn = AngleDifference(bearing, u->m_fHeading);
    ForwardMessage(0x4009d, *(int*)&turn, 0, 1);
}

//////////////////////////////////////////////////////////////////////////////
// Air strikes against the player (state lives in CMisUnitsConfig, MisUnitsConfig.cpp)
//////////////////////////////////////////////////////////////////////////////

class CGameSim;
extern CGameSim* g_pSim;         // 0x554a88 (MisUnitsConfig.cpp)
struct SSimView {                   // the members of CGameSim used here
    char _a[0x7f8];
    sRuntimeInstance* m_pPlayerRoot;    // +7f8
    char _b[0x800 - 0x7fc];
    sObject* m_pPlayerObj;          // +800
    char _c[0x808 - 0x804];
    sObject* m_pCamera;             // +808
};
inline SSimView* SimView() { return (SSimView*)g_pSim; }

struct SAircraftView {              // an aircraft controller (class 0x3880b761)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60();
    virtual float GetVisibility();  // +64
};
struct SAirWatch {
    char _a[0x10];
    SAircraftView* m_pCtl;          // +10
};


struct SAirBaseInfo {
    char _a[0x5c];
    int m_nSide;                    // +5c
};
struct SAirBaseList {
    char _a[0x88];
    SAirBaseInfo* m_pDefault;       // +88
    char _b[0x1b8 - 0x8c];
    SAirBaseInfo* m_pBases[32];     // +1b8
};


// Probability bookkeeping of the air-strike logic (fields of CMisUnitsConfig).
struct SAirStrikeOdds {
    char _a[0x5c];
    float m_fEnemyOdds;             // +5c
    float m_fFriendlyOdds;          // +60
    char _b[0x2c2c - 0x64];
    bool m_bServer;                 // +2c2c

    void OnRadioMessageSent();
    void OnContactReported();
    // 0x4bee10 is CMisUnitsConfig::UpdateAirStrikeOdds (MisFight.h)
};



struct SDetectorView {
    char _a[0x1a4];
    unsigned int m_nDetectFlags;    // +1a4
};


//////////////////////////////////////////////////////////////////////////////
// Weapon stations: per-frame update
//////////////////////////////////////////////////////////////////////////////
struct SUnitDataView { char _a[0x78]; int m_nSpeed; };
struct SRefNode : public sAutoList { sController* m_pCtl; };     // +0c
struct SCtlList : public sController {                           // the unit's sensor controller
    virtual void _v38(); virtual void _v3c(); virtual void _v40();
    virtual sAutoList* GetTargets();                             // +44
};
float GetObjectHeading(struct SObj2c* unit);                // 0x4b7f40 (Logging.cpp)

bool __cdecl IsOrdnanceType(int cls);      // 0x467360
bool IsStaticClass(int cls);            // 0x4b5800 (MisEvTrigObj.cpp)

// Views used by EvaluateTarget (weapon controller and the controllers of the units around).
struct SWeaponArc { float m_fFrom, m_fTo; };
struct SWeaponMount {               // CWeaponCtl as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual void GetTraverse(float* from, float* to, bool* full);   // +44
    virtual void _v48(); virtual void _v4c();
    virtual bool CanFireAt(float bearing);                          // +50
    char _a[0x48 - 0x04];
    unsigned char m_nTargetMask;    // +48 target classes the weapon may engage
    char _b[0x54 - 0x49];
    float m_fMaxRange;              // +54
    float m_fMinElevation;          // +58
    float m_fMaxElevation;          // +5c
    char _c[0x68 - 0x60];
    float m_fBallistic;             // +68
    char _d[0x74 - 0x6c];
    float m_fMuzzleSpeed;           // +74 0 = not ready
    char _e[0x80 - 0x78];
    float m_fElevation;             // +80
    char _f[0x9c - 0x84];
    SWeaponArc* m_pElevArcs;        // +9c
    int m_nElevArcs;                // +a0
    SWeaponArc* m_pBearingArcs;     // +a4
    int m_nBearingArcs;             // +a8
};
struct SShipShape {                 // +2c->+28 of a ship controller: hull extents
    char _a[0x74];
    float m_fTop;                   // +74
    char _b[0x80 - 0x78];
    float m_fBottom;                // +80
};
struct SShipData {                  // +2c of a ship controller
    char _a[0x28];
    SShipShape* m_pShape;           // +28
    char _b[0x60 - 0x2c];
    float m_fDraught;               // +60
    char _c[0x90 - 0x64];
    float m_vPos[3];                // +90
};
struct SDeckObject {                // one of the 6 superstructure parts (+0x4a0)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual float GetHeight(int part);                              // +70
};
struct SShipCtl {                   // sController of a ship as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);                         // +08
    char _a[0x2c - 0x04];
    SShipData* m_pData;             // +2c
    char _b[0x94 - 0x30];
    float m_fBeam;                  // +94
    char _c[0xac - 0x98];
    float m_fLength;                // +ac
    float m_vPos[3];                // +b0
    char _d[0x124 - 0xbc];
    float m_fMinCover;              // +124  (lower bound of the cover width: 0x4c08f8)
    char _e[0x12c - 0x128];
    float m_fCoverScale;            // +12c
    struct SContactPos* m_pUnit;    // +130
    char _f[0x188 - 0x134];
    float m_fCoverScale2;           // +188
    float m_fMinCover2;             // +18c  (lower bound, 0x4c0d38)
    char _g[0x4a0 - 0x190];
    SDeckObject* m_pDeck[6];        // +4a0
};
struct SRefNodeEx { char _a[0x04]; SRefNodeEx* m_pNext; char _b[0x0c - 0x08]; SShipCtl* m_pCtl; };
struct STerrainProbe {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual int Intersect(float* from, float len, struct STerrainRay* ray);   // +3c
};
struct STerrainRay {                // Kernel sRayTracingParams (0x28 bytes)
    void* m_pFilter;                // +00
    float m_org[3];                 // +04
    float m_dir[3];                 // +10
    float m_tmin;                   // +1c
    float m_tmax;                   // +20
    void* m_pHit;                   // +24
};
struct SSimTerrain { char _a[0x818]; STerrainProbe* m_pTerrain; };
int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860
bool __cdecl IsLandType(int cls);                          // 0x467340 (types 300-306)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
void __cdecl VecSub(float* out, float* a, float* b);                // 0x449be0
float AddAngles(float a, float b);                                  // 0x4bc400
// EvaluateTarget's traverse limits are function-level locals filled through GetTraverse's pointers: sh3.exe keeps them in esi / edi over the two IsAngleBetween calls at 0x4c0bc0 because IsAngleBetween is an inline function whose body c2 has seen (no memory writes), and their frame slots are never shared (address-taken for the whole function), fableC5.
// Vec3Diff: the inline vector difference of EvaluateTarget's first statement (name unknown; VecSub 0x449be0 itself stays a call here and in ComputeDeckGunAim). Through its pointer parameter &m_pCtl->m_vPos is formed once, and the caller's array elements get their symbol numbers at their first direct uses ([0] and [2] in the cover width, [1] in the loop's dot product): that product's operand order in sh3.exe (codegen-recipes item 167).
inline void Vec3Diff(float* out, float* a, float* b) { out[0] = a[0] - b[0]; out[1] = a[1] - b[1]; out[2] = a[2] - b[2]; }
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // FITTED stand-in for the inlined Clamp 0x4c0700 (defined after this function here)
// (Weapon-station helpers; moved here from the top of the file to make room for the
//  air-strike functions, whose __LINE__s are fixed.)
// FUNCTION: SH3 0x004c03f0
CWeaponStations::CWeaponStations(sObject* unit)
{
    m_bBusy = false;
    m_pUnit = unit;
    m_pWeapons = (SWeaponSystem*)((sRuntimeInstance*)((char**)unit)[0xa0 / 4])->FindByID(0, 0x3b180ecd, 3);
    m_pCtl = utl::FindCtl(m_pUnit, 0x2dd99997, true);
    m_n10 = STAB_SEL(m_pCtl ? *(int*)((char*)m_pCtl + 0x130) : 0, *(int*)((char*)m_pCtl + 0x130));   // MIS-77: unit without its controller 0x2dd99997 (0x4c0429; Update then returns)
    m_n14 = 0;
    m_n18 = 0;
    m_fBearing = 0.0f;
    m_pTurret = 0;
    m_n24 = 0;
    m_fDirection = 0.0f;
    m_b2c = false;
    m_bAuto = true;
    m_nSelected = -1;
}

// FUNCTION: SH3 0x004c0460
// (matches since the engine headers make the uncached imports noinline; codegen-recipes.md item 1)
int CWeaponStations::FindSelectedWeapon()
{
    STAB_RETV(!m_pWeapons, -1) for (int i = 0; i < 10; i++) {   // MIS-77: no weapon system (ctor): no weapon selected, which every caller handles
        CWeaponCtl* w = (CWeaponCtl*)m_pWeapons->m_slots[i].m_ptr.Get();
        if (w && (w->m_flags & 2))
            return i;
    }
    return -1;
}

// FUNCTION: SH3 0x004c04a0
// (bool: every caller tests al; the full-eax 0/1 comes from the && expression)
bool CWeaponStations::IsSelectedWeaponManned()
{
    int i = m_nSelected = FindSelectedWeapon();
    return i != -1 && m_pWeapons->IsManned(i);


}

// FUNCTION: SH3 0x004c04f0
bool CWeaponStations::IsAuto()
{
    return m_bAuto;
}

// FUNCTION: SH3 0x004c0500
void CWeaponStations::ToggleSelectedWeaponManned()
{
    m_nSelected = FindSelectedWeapon();
    if (m_nSelected != -1) {
        CWeaponCtl* w = (CWeaponCtl*)m_pWeapons->m_slots[m_nSelected].m_ptr.Get();
        if (w)
            w->m_bManned = !w->m_bManned;
    }
}

// FUNCTION: SH3 0x004c0540
void CWeaponStations::ToggleAuto()
{
    m_bAuto = !m_bAuto;
}

// FUNCTION: SH3 0x004c0550
void CWeaponStations::FireTurret()
{
    if (m_pTurret)
        m_pTurret->Fire(1);
}

// FUNCTION: SH3 0x004c0570
int CWeaponStations::GetTurretAmmo()
{
    if (m_pTurret)
        return m_pTurret->m_nAmmo;
    return 0;
}

// FUNCTION: SH3 0x004c0580
float CWeaponStations::GetSelectedWeaponElevation()
{
    m_nSelected = FindSelectedWeapon();
    if (m_nSelected != -1) {
        CWeaponCtl* w = (CWeaponCtl*)m_pWeapons->m_slots[m_nSelected].m_ptr.Get();
        if (w)
            return w->GetElevation();
    }
    return 0.0f;
}

// FUNCTION: SH3 0x004c05c0
float CWeaponStations::GetTurretBearing()
{
    if (m_pTurret && m_pTurret->CanAimAt(m_fBearing))
        return m_fBearing;
    return 0.0f;
}

// FUNCTION: SH3 0x004c05f0
void CWeaponStations::SetDirection(float d)
{
    if (d > 0.0f)
        m_fDirection = 1.0f;
    else
        m_fDirection = -1.0f;
}

// FUNCTION: SH3 0x004c0620
void CWeaponStations::SetSelectedWeaponFireMode(bool single)
{
    m_nSelected = FindSelectedWeapon();
    if (m_nSelected != -1 && m_pWeapons->m_bEnabled[m_nSelected]) {
        CWeaponCtl* w = (CWeaponCtl*)m_pWeapons->m_slots[m_nSelected].m_ptr.Get();
        if (w) {
            int mode = 2;
            if (!single)
                mode = 3;
            w->SetFireMode(mode);
        }
    }
}

// FUNCTION: SH3 0x004c0680
bool CWeaponStations::IsSelectedWeaponEnabled()
{
    // bool `a && b && c': full-eax 0/1 as in sh3.exe; the callers test al (alias-decisions, worker BI)
    return m_nSelected >= 0 && m_nSelected < 10 && m_pWeapons->m_bEnabled[m_nSelected];

}

// FUNCTION: SH3 0x004c06b0
float AngleDifference(float a, float b)
{
    float d = a - b;
    if (d > 180.0f)
        d -= 360.0f;
    if (d < -180.0f)
        d += 360.0f;
    return d;
}

// FUNCTION: SH3 0x004c06e0
float MaxOf(float a, float b)
{
    return a > b ? a : b;
}

// FUNCTION: SH3 0x004c0700
float Clamp(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// FUNCTION: SH3 0x004c0730
float ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to)
{
    double dx = to->m_dX - from->m_dX;
    double dz = to->m_dZ - from->m_dZ;
    double dy = to->m_fY - from->m_fY;
    float a = (float)atan2(dy, sqrt(dz * dz + dx * dx)) * 57.295776f;
    if (a < 0.0f)
        a += 360.0f;
    return AddAngles(a, -pitch);
}


// Can weapon `w` engage `unit` (controller `ctl`)?  Checks the target class, range,
// traverse and elevation arcs, the shell's arc against the target's superstructure and
// against any ship in between, and the terrain on the line of fire.  Returns the bearing
// to aim at and the elevation.
// FUNCTION: SH3 0x004c07a0
bool CWeaponStations::EvaluateTarget(CWeaponCtl* weapon, sController* target, sUnitContact* c, CUnit* unit,
                                     float* outBearing, float* outElevation)
{
    SWeaponMount* w = (SWeaponMount*)weapon;
    SShipCtl* tgt = (SShipCtl*)target;
    if (w->m_fMuzzleSpeed <= 0.0f)
        return false;
    float dir[3];
    Vec3Diff(dir, tgt->m_vPos, ((SShipCtl*)m_pCtl)->m_vPos);
    float range = Normalize(dir, dir);
    CEarthCoords* ownPos = (CEarthCoords*)((SShipCtl*)m_pCtl)->m_pUnit;
    float bearing = BearingTo(ownPos, *(float*)&m_n14, (CEarthCoords*)unit);
    float elevation = ElevationTo(ownPos, *(float*)&m_n18, (CEarthCoords*)unit);
    SShipData* data = tgt->m_pData;
    float top = (data->m_pShape->m_fTop + data->m_fDraught) * 10.0f;
    float bottom = (data->m_pShape->m_fBottom + data->m_fDraught) * 10.0f;
    float deck = 0.0f;
    if (tgt->IsKindOf(0x2e7a6593)) {
        for (int i = 0; i < 6; i++) {
            if (tgt->m_pDeck[i]) {
                float h = tgt->m_pDeck[i]->GetHeight(0);
                if (h > deck)
                    deck = h;
            }
        }
    }
    float cover = (float)fabs(dir[0] * tgt->m_fLength - dir[2] * tgt->m_fBeam) * tgt->m_fCoverScale;
    if (cover < tgt->m_fMinCover)
        cover = tgt->m_fMinCover;
    int group = GetTargetClassGroup(unit->m_eType);
    float elev = w->m_fElevation;
    if ((group == 0 || group == 1) && !(w->m_nTargetMask & 0x3f)) return false;
    if (group == 3 && !(w->m_nTargetMask & 0x33)) return false;
    if (group == 4 && !(w->m_nTargetMask & 0x31)) return false; if (group == 2 && !(w->m_nTargetMask & 0x3d)) return false;
    if (range > w->m_fMaxRange)
        return false;
    float from, to; bool full;
    w->GetTraverse(&from, &to, &full);
    if (!IsAngleBetween(bearing, from, to) || !w->CanFireAt(bearing))
        return false;
    if (w->m_fElevation < w->m_fMinElevation || w->m_fElevation > w->m_fMaxElevation)
        return false;
    int i;
    i = 0;
    if (w->m_nBearingArcs <= 0)
        return false;
    SWeaponArc* arcs;
    for (arcs = w->m_pBearingArcs; i < w->m_nBearingArcs; i++, arcs++) {
        if (IsAngleOutside(elevation, arcs->m_fFrom, arcs->m_fTo))
            goto inBearing;
    }
    return false;
inBearing:
    for (i = 0; i < w->m_nElevArcs; i++) {
        if (bearing >= w->m_pElevArcs[i].m_fFrom && bearing <= w->m_pElevArcs[i].m_fTo)
            goto inElevation;
    }
    return false;
inElevation:
    float v = bottom;
    float spread = cover;
    if (deck != 0.0f) {
        if (bottom <= w->m_fMinElevation) {
            spread = 0.1f;
            v = deck + bottom;
        } else
            v = deck * 0.2f + bottom;
    }
    v = ClampET(v, w->m_fMinElevation, w->m_fMaxElevation) - ClampET(top, w->m_fMinElevation, w->m_fMaxElevation);   // the visible span, in the same scratch variable
    if (v <= 0.001f)
        return false;
    float halfWidth = spread * v * 0.5f;
    float t = range / w->m_fMaxRange;
    float drop = t * w->m_fBallistic * t;
    float abs = ((CEarthCoords*)m_n10)->AngleTo(*(CEarthCoords*)unit);   // true bearing, not relative to the mount
    float inv = 1.0f / range;
    float slope = (float)(atan(inv * cover * 0.5f) * 57.295784f);
    float left = AddAngles(abs, -slope);
    float right = AddAngles(abs, slope);
    bool inR = IsAngleBetween(right, from, to);
    bool inL = IsAngleBetween(left, from, to);
    if (!inL)
        left = from;
    if (!inR)
        right = to;
    // arc width slope * 2.0f written at both uses: sh3.exe divides twice (0x4c0c1b, 0x4c0e66); a named local gives a shared reciprocal
    if ((float)fabs(AngleDifference(right, left) * halfWidth / (slope * 2.0f)) < drop)
        return false;
    if (!IsLandType(unit->m_eType)) {
        SRefNodeEx* n = (SRefNodeEx*)((SCtlList*)m_pCtl)->GetTargets();
        if (n) {                    // own is read behind the list test (sh3.exe 0x4c0c5f)
        SShipCtl* own = (SShipCtl*)m_pCtl;
        for (; n; n = n->m_pNext) {
            SShipCtl* other = n->m_pCtl;
            if (other == own || tgt == other)
                continue;
            CEarthCoords* ou = (CEarthCoords*)other->m_pUnit;
            if (!ou || IsLandType(*(int*)((char*)ou + 0x4c)))
                continue;
            float d[3];
            VecSub(d, other->m_vPos, own->m_vPos);
            float along = dir[0] * d[0] + dir[1] * d[1] + dir[2] * d[2];
            if (along <= 1.0f || along >= range)
                continue;
            float ocover = (float)fabs(dir[0] * other->m_fLength - dir[2] * other->m_fBeam) * other->m_fCoverScale2;
            if (ocover < other->m_fMinCover2)
                ocover = other->m_fMinCover2;
            float obearing = ((CEarthCoords*)m_n10)->AngleTo(*ou);
            t = 1.0f / along;           // t reused (sh3.exe multiplies ocover first: t is the older symbol)
            float oslope = (float)(atan(inv * (ocover * t * range) * 0.5f) * 57.295784f);   // the other hull's width projected to the target's range
            float oleft = AddAngles(obearing, -oslope);
            float oright = AddAngles(obearing, oslope);
            bool hitR = IsAngleBetween(right, oleft, oright);
            if ((data->m_pShape->m_fBottom + data->m_fDraught) * 10.0f - elev <
                ((other->m_pData->m_pShape->m_fBottom + other->m_pData->m_fDraught) * 10.0f - elev) * t * range)
                return false;
            if (IsAngleBetween(left, oleft, oright))
                left = oright;
            if (hitR)
                right = oleft;
        }
    }}
    float aim = (float)fabs(AngleDifference(right, left)) * halfWidth / (slope * 2.0f);
    if (aim < drop)
        return false;
    float from3[3], to3[3], aimPt[3];
    from3[0] = ((SShipCtl*)m_pCtl)->m_pData->m_vPos[0];
    from3[2] = ((SShipCtl*)m_pCtl)->m_pData->m_vPos[2];
    from3[1] = elev * 0.1f;
    aimPt[0] = tgt->m_pData->m_vPos[0];
    aimPt[2] = tgt->m_pData->m_vPos[2];
    aimPt[1] = (tgt->m_pData->m_pShape->m_fBottom - tgt->m_pData->m_pShape->m_fTop) * 0.3f + tgt->m_pData->m_vPos[1];
    to3[0] = aimPt[0] - from3[0];
    to3[1] = aimPt[1] - from3[1];
    to3[2] = aimPt[2] - from3[2];
    Normalize(to3, to3);
    STerrainRay ray;                // filter and hit are left unset, as in sh3.exe
    ray.m_tmin = 0.0f;
    ray.m_org[0] = from3[0];
    ray.m_org[1] = from3[1];
    ray.m_org[2] = from3[2];
    ray.m_dir[0] = to3[0];
    ray.m_dir[1] = to3[1];
    ray.m_dir[2] = to3[2];
    float far3 = (range + 5.0f) * 0.1f;
    ray.m_tmax = far3;
    if (((SSimTerrain*)g_pSim)->m_pTerrain->Intersect(from3, far3, &ray))
        return false;
    *outBearing = range;            // sh3.exe stores the range here (the caller's "bearing" slot)
    *outElevation = aim;
    return true;
}

// FUNCTION: SH3 0x004c0fd0
void CWeaponStations::TrackTargets(float dt, CWeaponCtl* w)
{
    m_fBearing = 0.0f;
    for (sAutoList* r = ((SCtlList*)m_pCtl)->GetTargets(); r; r = r->next) {
        sController* ctl = ((SRefNode*)r)->m_pCtl;
        if (ctl == m_pCtl)
            continue;
        CUnit* unit = *(CUnit**)((char*)ctl + 0x130);
        if (!unit || !unit->m_pszClass || !unit->m_pszName || !unit->m_pszCountry)
            continue;
        if (*(unsigned int*)unit->m_pszClass == 'LLUN' || *(unsigned int*)unit->m_pszName == 'LLUN' ||
            *(unsigned int*)unit->m_pszCountry == 'LLUN')
            continue;
        int type = unit->m_eType;
        if (IsOrdnanceType(type) || IsStaticClass(type))
            continue;
        sUnitContact* c = g_pContactsMgr->FindContact((SContactUnit*)unit);
        float bearing, range;
        if (EvaluateTarget(w, ctl, c, unit, &bearing, &range)) {
            if (m_fBearing == 0.0f || bearing < m_fBearing)
                m_fBearing = bearing;
            if (m_pTurret)
                m_pTurret->Track(bearing, range);
        }
    }
}

// FUNCTION: SH3 0x004c1100
__declspec(noinline) void CWeaponStations::Aim(float dt)
{
    CWeaponCtl* w;
    m_nSelected = FindSelectedWeapon();
    if (m_nSelected != -1)
        w = (CWeaponCtl*)m_pWeapons->m_slots[m_nSelected].m_ptr.Get();
    else
        w = 0;
    if (!w || !CP_CREWAI_MANNED(w) || !(m_nSelected >= 0 && m_nSelected < 10 && m_pWeapons->m_bEnabled[m_nSelected])) {
        if (m_pTurret)
            m_pTurret->SetActive(0);
        if (w)
            CP_CREWAI_UNMAN(w);
        m_b2c = false;
        return;
    }
    // (the turn-off path is an early return; written after the firing code it is placed last)
    if (m_pTurret)
        m_pTurret->SetActive(1);
    TrackTargets(dt, w);
    if (!(w->m_status & 1)) {
        if (m_bAuto)
            w->Fire(0, dt);
        else if (m_fDirection != 0.0f)
            w->Fire(m_fDirection > 0.0f ? 0 : 1, dt);
    }
    m_fDirection = 0.0f;
}

// FUNCTION: SH3 0x004c11f0
void CWeaponStations::Update(float dt)
{
    if (!m_bBusy) {
        m_bBusy = true;
        m_pTurret = (CTurretCtl*)utl::FindCtl(SimView()->m_pPlayerObj, 0xb16688c7, true);
        if (m_pTurret)
            m_pTurret->SetMode(m_n24);
        return;
    }
    STAB_RET(!m_pCtl) m_n14 = ((SUnitDataView*)*(void**)((char*)m_pCtl + 0x130))->m_nSpeed;   // MIS-77: no unit controller (ctor)
    *(float*)&m_n18 = GetObjectHeading((SObj2c*)m_pCtl);
    Aim(dt);
}

//////////////////////////////////////////////////////////////////////////////
// Crew task helpers
//////////////////////////////////////////////////////////////////////////////
struct SUnitPos {                   // unit data (sController+0x130)
    char _a[8];
    double m_dX;                    // +08
    double m_dZ;                    // +10
    float m_fY;                     // +18
};
struct SContactView {               // sUnitContact (MisContacts.h)
    char _a[0x34];
    unsigned long m_time;           // +34
    char _b[0x40 - 0x38];
    double m_dX;                    // +40
    double m_dZ;                    // +48
    float m_fY;                     // +50
};

// FUNCTION: SH3 0x004c23e0
bool IsInRange(sController* ctl, SContactView* c, float range)
{
    if (ctl && c) {
        SUnitPos* u = *(SUnitPos**)((char*)ctl + 0x130);
        double dx = u->m_dX - c->m_dX;
        double dz = u->m_dZ - c->m_dZ;
        float dy = u->m_fY - c->m_fY;
        if (!(sqrt(dy * dy + dz * dz + dx * dx) >= range))
            return true;
    }
    return false;
}

struct SAimTargetInfo { char _a[8]; int m_nType; };
struct SAimTarget {
    virtual void Refresh();
    char _a[0x10 - 4];
    SAimTargetInfo* m_pInfo;        // +10
    float m_fIntegrity;             // +14
};

// Data/Cfg/CrewAI.cfg, section [CrewAI] (metres): the three engagement ranges of the deck gun
// (defaults 1000/3000/5000) and the AA guns (300/700/1000) chosen by the range orders, the
// selection ranges for gun targets (8000 / 2500), and the recommended torpedo and deck gun
// ranges (2000 each; the torpedo one limits the torpedo officer's target pick).
// FUNCTION: SH3 0x004c1310
CCrewAIConfig::CCrewAIConfig()
    : m_ini("Data/Cfg/CrewAI.cfg", false)
{
    ms_cannonRange[0] = m_ini.GetPrivateProfileFloat("CrewAI", "Cannon range 1", 1000.0f);
    ms_cannonRange[1] = m_ini.GetPrivateProfileFloat("CrewAI", "Cannon range 2", 3000.0f);
    ms_cannonRange[2] = m_ini.GetPrivateProfileFloat("CrewAI", "Cannon range 3", 5000.0f);
    ms_aaGunsRange[0] = m_ini.GetPrivateProfileFloat("CrewAI", "AA guns range 1", 300.0f);
    ms_aaGunsRange[1] = m_ini.GetPrivateProfileFloat("CrewAI", "AA guns range 2", 700.0f);
    ms_aaGunsRange[2] = m_ini.GetPrivateProfileFloat("CrewAI", "AA guns range 3", 1000.0f);
    ms_cannonSelectionRange = m_ini.GetPrivateProfileFloat("CrewAI", "Cannon Selection Range", 8000.0f);
    ms_aaGunsSelectionRange = m_ini.GetPrivateProfileFloat("CrewAI", "AAGuns Selection Range", 2500.0f);
    ms_torpedoRange = m_ini.GetPrivateProfileFloat("CrewAI", "Recomended Torpedo Range", 2000.0f);
    ms_deckGunsRange = m_ini.GetPrivateProfileFloat("CrewAI", "Recomended Deck Guns Range", 2000.0f);
}

// FUNCTION: SH3 0x004c1440
float CCrewAIConfig::GetCannonSelectionRange()
{
    return ms_cannonSelectionRange;
}

// FUNCTION: SH3 0x004c1450
float CCrewAIConfig::GetAAGunsSelectionRange()
{
    return ms_aaGunsSelectionRange;
}


// FUNCTION: SH3 0x004c1460
void CCrewTask::ForwardMessage(unsigned int msg, int a, int b, int c)
{
    if (m_pOwner && m_pOwner->m_pHandler)
        ((SubCmd*)m_pOwner->m_pHandler)->ExecuteCmd(msg, a, b, c);
}

// MIS-77, the fixes on: CanAttack skipping a compartment without flooding value or node, and with 0 compartments
// flooding = damage = 0 (attack allowed, as the NaN path), no NaN.  A function of its own, called before any float
// is computed, so the original loop below keeps its sums in x87 registers (docs/stability/FLOAT_RESTORE.md).  The
// pointer chain the original re-reads is u at every read (nothing between the reads writes memory).
static bool CanAttackStab(SDamageUnit* u)
{
    float flooding = 0.0f;
    float damage = 0.0f;
    float engines = 0.0f;
    for (int i = 0; i < u->m_nCompartments; i++) {
        if (!u->m_ppFlooding[i] || !u->m_pCompartments[i].m_pNode)
            continue;
        flooding += *u->m_ppFlooding[i];
        damage += *u->m_pCompartments[i].m_pNode->m_pDamage;
    }
    float inv = u->m_nCompartments ? 1.0f / u->m_nCompartments : 0.0f;
    flooding = inv * flooding;
    damage = inv * damage;
    if (u->m_pEngines[0])
        engines = *u->m_pEngines[0]->m_pDamage;
    if (u->m_pEngines[1])
        engines = (engines + *u->m_pEngines[1]->m_pDamage) * 0.5f;
    return !(flooding > 0.2f) && !(engines > 0.2f) && !(damage > 0.2f);
}

// An attack is only ordered while hull, flooding and engines are all below 20% damage.
// FUNCTION: SH3 0x004c1480
bool CAttackTask::CanAttack()
{
    STAB_RETV(true, CanAttackStab((SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4]))   // MIS-77
    float flooding = 0.0f;
    float damage = 0.0f;
    float engines = 0.0f;   // FITTED: before u (sh3.exe stores engines = 0 before spilling u)
    SDamageUnit* u = (SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4];
    for (int i = 0; i < u->m_nCompartments; i++) {
        flooding += *((SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->m_ppFlooding[i];
        damage += *((SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->m_pCompartments[i].m_pNode->m_pDamage;
    }
    float inv = 1.0f / ((SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->m_nCompartments;
    flooding = inv * flooding;
    damage = inv * damage;
    if (((SDamageUnit*)((void**)m_pOwner->m_pHandler)[0x84 / 4])->m_pEngines[0])   // sh3.exe 0x4c15b0: tested through the re-read chain
        engines = *u->m_pEngines[0]->m_pDamage;
    if (u->m_pEngines[1])
        engines = (engines + *u->m_pEngines[1]->m_pDamage) * 0.5f;
    if (!(flooding > 0.2f) && !(engines > 0.2f) && !(damage > 0.2f))
        return true;
    return false;
}

// 0xb4: follow the plotted course from its first waypoint; helm and attack orders by the player
// (c == 0) stop it.
// FUNCTION: SH3 0x004c1670
int CAlertTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    switch (msg & 0xffff) {
    case 0xb4:
        if (m_pOwner && m_pOwner->m_p128) {
            char* p = ((char**)m_pOwner->m_p128)[0x28 / 4];
            if (p)
                *(int*)(p + 0x34) = 0;
        }
        m_n0c = 1;
        break;
    case 0x9d:
    case 0x9e:
    case 0x9f:
    case 0xa0:
    case 0xa1:
    case 0xa8:
    case 0xa9:
    case 0xaa:
    case 0xab:
        if (c == 0)
            Reset();
        break;
    }
    return 0;
}
// FUNCTION: SH3 0x004c1700
// FITTED (hA2): the two SGunSettings::Init() calls and the Zero3 helper give the original's store/push order (item 40)
void CGunCrewTask::Start()
{
    m_n08 = 0;
    m_n0c = 0;
    m_deck.Init();
    m_aa.Init();
    m_target2.Assign(0, 0, 0, 0);
    Zero3(&m_f38);
    Zero3(&m_f44);
    m_nac = 0;
    m_target.Assign(0, 0, 0, 0);
    m_pTargetObj = 0;
    m_fb0 = 1.0f;
    m_fb4 = 1.0f;
}









// Sweep callbacks used by the gun crews to find a target (return 0 to stop the sweep).
// FUNCTION: SH3 0x004c1780
SAimTarget* FindSurfaceTarget(sRefTarget* ref, SAimTarget* t, CGunCrewTask* task)
{
    if (t->m_fIntegrity >= 1.0f)
        return t;
    t->Refresh();
    switch (t->m_pInfo->m_nType) {
    case 13:
    case 16:
    case 41:
        task->m_pTargetObj = t;
        task->m_target.Assign(ref, 0, 0, 0);
        return 0;
    }
    return t;
}

// FUNCTION: SH3 0x004c17e0
SAimTarget* FindAirTarget(sRefTarget* ref, SAimTarget* t, CGunCrewTask* task)
{
    if (!(t->m_fIntegrity >= 1.0f)) {
        t->Refresh();
        if (t->m_pInfo->m_nType == 11) {
            task->m_pTargetObj = t;
            task->m_target.Assign(ref, 0, 0, 0);
            return 0;
        }
    }
    return t;
}

struct SSimSettings { char _a[0x98]; float m_fAAAccuracy; float m_fGunAccuracy; };   // +98, +9c
struct SSimRoot { char _a[0x20]; sRuntimeInstance* m_pRoot; char _b[0x83c - 0x24]; SSimSettings* m_pSettings; };

// FUNCTION: SH3 0x004c2ed0
void CGunCrewTask::FindRangefinder()
{
    m_nac = 0;
    sRuntimeInstance* r = ((SSimRoot*)((CCrewAI*)m_pOwner)->m_pSim)->m_pRoot->FindByID(0, 0x346f3cd1, 0);
    if (r)
        m_nac = r->Message(0x249855bf, 0, 0);
}

bool __cdecl HasDeckGun(struct SUnitSim* unit);    // 0x4b81a0
bool __cdecl HasAAGun(struct SUnitSim* unit);      // 0x4b8260

// Per frame: gun and AA accuracy from the realism settings (at least 0.5; they scale the
// random aim errors), then aim and fire the deck gun and the AA guns while the unit has them.
// FUNCTION: SH3 0x004c4780
void CGunCrewTask::Update(float dt)
{
    if (!m_pOwner || !m_pOwner->m_pHandler) {
        Reset();
        return;
    }
    float gun = m_pOwner->m_pSim ? ((SSimRoot*)m_pOwner->m_pSim)->m_pSettings->m_fGunAccuracy : 1.0f;
    m_fb0 = gun;
    float aa = m_pOwner->m_pSim ? ((SSimRoot*)m_pOwner->m_pSim)->m_pSettings->m_fAAAccuracy : 1.0f;
    m_fb4 = aa;
    m_fb0 = 0.5f > gun ? 0.5f : gun;
    m_fb4 = 0.5f > aa ? 0.5f : aa;
    if (!m_nac)
        FindRangefinder();
    if (HasDeckGun((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4])) {
        DeckGunAim();
        DeckGunFire();
    } else if (m_n08) {
        DeckGunStop();
    }
    if (HasAAGun((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4])) {
        AAGunAim();
        AAGunFire();
    } else if (m_n0c) {
        AAGunStop();
    }
}

struct SGameView { char _a[0x7f8]; void* m_pPlayer; };
struct SGameUIView { char _a[0x2c]; SGameView* m_pView; };
class SH3Commands { public: static SH3Commands* s_pSH3Commands; };  // 0x6307b8 (sh3commands), read as SGameUIView
void Selection_Set(sUnitContact* c, int kind, int param);   // 0x4b8bf0 (MisSelection.cpp)
struct SContactKind { char _a[0x11c]; int m_kind; };

// Target the nearest visual enemy contact within 8 km that passes the type filter (only for the
// player's own boat; own-boat and friendly contacts are skipped).
// FUNCTION: SH3 0x004c29b0
void CTargetTask::SelectNearestEnemy(bool (*filter)(int))
{
    sUnitContact* c = g_pContactsMgr->FindNearest(&m_pOwner->m_pos, m_pOwner->m_n124, 1, 8000.0f, filter);
    if (c && ((SContactKind*)c)->m_kind != 0 && ((SContactKind*)c)->m_kind != 3) {
        SGameView* v = SH3Commands::s_pSH3Commands ? ((SGameUIView*)SH3Commands::s_pSH3Commands)->m_pView : 0; STAB_DO(if (!v) return)   // MIS-66
        if (((void**)((void**)m_pOwner->m_pHandler)[0x84 / 4])[0x2c / 4] == v->m_pPlayer)
            Selection_Set(c, 2, 0);
    }
}

// FUNCTION: SH3 0x004c2a30
void CGunCrewTask::SelectNearestEnemyForGuns(bool (*filter)(int))
{
    sUnitContact* c = g_pContactsMgr->FindNearest(&m_pOwner->m_pos, m_pOwner->m_n124, 1, 8000.0f, filter);
    if (c && ((SContactKind*)c)->m_kind != 0 && ((SContactKind*)c)->m_kind != 3) {
        SGameView* v = SH3Commands::s_pSH3Commands ? ((SGameUIView*)SH3Commands::s_pSH3Commands)->m_pView : 0; STAB_DO(if (!v) return)   // MIS-66
        if (((void**)((void**)m_pOwner->m_pHandler)[0x84 / 4])[0x2c / 4] == v->m_pPlayer)
            Selection_Set(c, 3, 0);
    }
}

bool __cdecl IsSubmarineType(int cls);    // 0x4672e0
bool __cdecl IsSurfaceType(int cls);   // 0x467300
bool __cdecl IsWarshipOrSubClass(int cls);   // 0x490900 (types 0-13, 100-104)

// Gun crew orders.  Target: 0xf2 nearest type 100-104, 0xf3 nearest type 0-13, 0xf4 either,
// 0xf5 what is in the sights.  Deck gun: 0xff cease fire, 0xf6/0xf7 mode, 0xf8-0xfa range
// 1-3, 0xfb/0xfd/0xfe/0xfc target choice 0-3.  AA guns: 0x10a cease fire, 0x100/0x101 mode,
// 0x102-0x104 range 1-3, 0x105-0x107 and 0x108/0x109 the two other settings.
// FUNCTION: SH3 0x004c2cc0
int CGunCrewTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    switch (msg & 0xffff) {
    case 0xf2:
        Reset();
        SelectNearestEnemyForGuns(IsSubmarineType);
        return 0;
    case 0xf3:
        Reset();
        SelectNearestEnemyForGuns(IsSurfaceType);
        return 0;
    case 0xf4:
        Reset();
        SelectNearestEnemyForGuns(IsWarshipOrSubClass);
        return 0;
    case 0xf5:
        Reset();
        SelectTargetInSights();
        return 0;
    case 0xff:
        DeckGunStop();
        return 0;
    case 0xf6:
        m_deck.m_nMode = 0;
        return 0;
    case 0xf7:
        m_deck.m_nMode = 1;
        return 0;
    case 0xf8:
        m_deck.m_nRange = 0;
        return 0;
    case 0xf9:
        m_deck.m_nRange = 1;
        return 0;
    case 0xfa:
        m_deck.m_nRange = 2;
        return 0;
    case 0xfb:
        m_deck.m_nTarget = 0;
        m_target.Assign(0, 0, 0, 0);
        m_pTargetObj = 0;
        return 0;
    case 0xfd:
        m_deck.m_nTarget = 1;
        m_target.Assign(0, 0, 0, 0);
        m_pTargetObj = 0;
        return 0;
    case 0xfe:
        m_deck.m_nTarget = 2;
        m_target.Assign(0, 0, 0, 0);
        m_pTargetObj = 0;
        return 0;
    case 0xfc:
        m_deck.m_nTarget = 3;
        m_target.Assign(0, 0, 0, 0);
        m_pTargetObj = 0;
        return 0;
    case 0x10a:
        AAGunStop();
        return 0;
    case 0x100:
        m_aa.m_nMode = 0;
        return 0;
    case 0x101:
        m_aa.m_nMode = 1;
        return 0;
    case 0x102:
        m_aa.m_nRange = 0;
        return 0;
    case 0x103:
        m_aa.m_nRange = 1;
        return 0;
    case 0x104:
        m_aa.m_nRange = 2;
        return 0;
    case 0x105:
        m_aa.m_n0c = 0;
        return 0;
    case 0x106:
        m_aa.m_n0c = 1;
        return 0;
    case 0x107:
        m_aa.m_n0c = 2;
        return 0;
    case 0x108:
        m_aa.m_n10 = 0;
        return 0;
    case 0x109:
        m_aa.m_n10 = 1;
        return 0;
    }
    return 0;
}

// Target orders for the attack view: 0xe5 nearest type 100-104, 0xe6 nearest type 0-13,
// 0xe7 either, 0xe8 the best torpedo target (SelectAttackTarget).
// FUNCTION: SH3 0x004c46f0
int CTargetTask::OnMessage(unsigned int msg, int a, int b, int c)
{
    switch (msg & 0xffff) {
    case 0xe5:
        Reset();
        SelectNearestEnemy(IsSubmarineType);
        return 0;
    case 0xe6:
        Reset();
        SelectNearestEnemy(IsSurfaceType);
        return 0;
    case 0xe7:
        Reset();
        SelectNearestEnemy(IsWarshipOrSubClass);
        return 0;
    case 0xe8:
        Reset();
        SelectAttackTarget();
    }
    return 0;
}

struct SDiveAlarm { char _a[0x2c]; int m_bSurfaced; char _b[0x34 - 0x30]; int m_nState; };
struct SAlarmSource { char _a[0x28]; SDiveAlarm* m_pAlarm; };
class CRadioReports { public: void PlayCrewSound(int id); };   // 0x492800 (MisEvTrigObj.h)
extern CRadioReports* g_pRadioReports;                          // 0x55408c
bool SendCommand(int cmd, int a, int b, int c);             // 0x50fa20

// When the boat leaves the surface the alarm state is latched once: command 0x9c is sent and
// (after the first frame) crew sound 4 plays; then the course following of order 0xb4.
// FUNCTION: SH3 0x004c4410
void CAlertTask::Update(float dt)
{
    CCrewAI* ai = (CCrewAI*)m_pOwner;
    if (ai && ai->m_p128) {
        SDiveAlarm* al = ((SAlarmSource*)ai->m_p128)->m_pAlarm;
        if (al && !al->m_bSurfaced && al->m_nState != 1000000) {
            al->m_nState = 1000000;
            SendCommand(0x9c, 0, 0, 0);
            if (m_b08 && !al->m_bSurfaced)
                g_pRadioReports->PlayCrewSound(4);
        }
    }
    if (!m_b08)
        m_b08 = true;
    if (m_n0c)
        FollowCourse();
}

//////////////////////////////////////////////////////////////////////////////
// Gun crews: the gun controllers of the unit (sObject+0x2bc list)
//////////////////////////////////////////////////////////////////////////////
struct SGunCtl {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64();
    virtual bool CanAim(float bearing, float tolerance);   // +68
    virtual void _v6c(); virtual void _v70();
    virtual void SetTarget(float* pos, float* velocity);    // +74
    virtual void SetAimParams(float* params);               // +78
    virtual void SetElevation(float e);                     // +7c
    virtual void SetBearing(float b);                       // +80
    virtual void _v84(); virtual void _v88();
    virtual void SelectAmmo(int type);                      // +8c 0 armour piercing, 1 high explosive
    virtual void SetFuze(float t);                          // +90 AA shell fuze distance
    virtual void Fire(int n, int a, int b, int c);          // +94
    char _a[0xcc - 4];
    float m_fRestElevation;         // +cc
    char _a2[0xd4 - 0xd0];
    float m_fBearingError;          // +d4 radians
    char _b[0xe8 - 0xd8];
    float m_fRestBearing;           // +e8
    char _b2[0xf0 - 0xec];
    float m_fElevationError;        // +f0 radians
    char _c[0x130 - 0xf4];
    unsigned int m_nFlags;          // +130 bit 1: manual
    int m_nType;                    // +134 0 deck gun, 1 AA gun
    char _c2[0x13c - 0x138];
    int m_nAmmoAP;                  // +13c
    char _c3[0x144 - 0x140];
    int m_nAmmoHE;                  // +144
    char _c4[0x16c - 0x148];
    float m_fReload;                // +16c
    char _c5[0x17c - 0x170];
    int m_bReady;                   // +17c
    char _c6[0x184 - 0x180];
    float m_fTraverse;              // +184
    char _d[0x19c - 0x188];
    int m_n19c;                     // +19c
    char _e[0x1cc - 0x1a0];
    float m_aim[6];                 // +1cc
    float m_lead[3];                // +1e4
};
struct SGunNode { char _a[4]; SGunNode* m_pNext; char _b[4]; SGunCtl* m_pGun; };
struct SCrewUnitView {
    char _a[0x130];
    CEarthCoords* m_pPos;           // +130
    char _b[0x2bc - 0x134];
    SGunNode* m_pGuns;              // +2bc
};
inline SCrewUnitView* CrewUnit(CCrewAI* ai) { return (SCrewUnitView*)((void**)ai->m_pHandler)[0x84 / 4]; }

// FUNCTION: SH3 0x004c2310
// Can a gun of type `gun` (0 deck gun, 1 AA gun) of the unit `ctl` train on contact `c`?
// result: 0 yes, 1 no unit, 2 no contact, 3 no such gun, 4 out of the gun's arc.
// (MisContacts.cpp calls it for the player's deck and AA guns.)  FITTED (hA2): the bearing scaled in a second statement, a gun pointer local.
bool CheckGunTarget(sController* ctl, sUnitContact* c, int gun, int* result)
{
    if (ctl) {
        if (c) {
            if (result)
                *result = 3;
            float bearing = BearingTo(((SCrewUnitView*)ctl)->m_pPos, GetUnitHeading((SUnitSim*)ctl),
                                      (CEarthCoords*)((char*)c + 0x38)); bearing *= 0.017453292f;
            for (SGunNode* n = ((SCrewUnitView*)ctl)->m_pGuns; n; n = n->m_pNext) {
                SGunCtl* g = n->m_pGun; if (g->m_nType == gun) {
                    if (g->CanAim(bearing, 0.17453292f)) {
                        if (result)
                            *result = 0;
                        return true;
                    }
                    if (result)
                        *result = 4;
                }
            }
            return false;
        }
    } else {
        if (result)
            *result = 1;
        if (c)
            return false;
    }
    if (result)
        *result = 2;
    return false;
}

__forceinline void StopGun(SGunCtl* g)
{
    float* aim = g->m_aim;
    aim[5] = 0;
    aim[4] = 0;
    aim[3] = 0;
    aim[2] = 0;
    aim[1] = 0;
    aim[0] = 0;
    float* lead = g->m_lead;
    lead[2] = 0;
    lead[1] = 0;
    lead[0] = 0;
    if (!(g->m_nFlags & 2)) {
        g->SetBearing(g->m_fRestBearing);
        g->SetElevation(g->m_fRestElevation);
        g->m_n19c = 0;
    }
}

// Uniform random value in [lo, hi] (hi if the range is empty).
__forceinline float RandomBetween(float lo, float hi)
{
    if (lo >= hi)                   // operand order as RandomFloat 0x417ee0 (same test)
        return hi;
    double r = Random32() * 2.3283064365386963e-10;
    return (float)(r * (hi - lo) + lo);
}

// FUNCTION: SH3 0x004c1830
void CGunCrewTask::DeckGunStop()
{
    m_n08 = 0;
    m_target.Assign(0, 0, 0, 0);
    m_pTargetObj = 0;
    m_target2.Assign(0, 0, 0, 0);
    for (SGunNode* n = CrewUnit(m_pOwner)->m_pGuns; n; n = n->m_pNext) {
        if (n->m_pGun->m_nType == 0)
            StopGun(n->m_pGun);
    }
}

// FUNCTION: SH3 0x004c18f0
void CGunCrewTask::AAGunStop()
{
    m_n0c = 0;
    for (SGunNode* n = CrewUnit(m_pOwner)->m_pGuns; n; n = n->m_pNext) {
        if (n->m_pGun->m_nType == 1)
            StopGun(n->m_pGun);
    }
}

struct SWeaponState {               // SWeaponSystem tail
    char _a[0x204];
    float m_fCrew[10];              // +204
    float m_fReady[10];             // +22c
};
struct SWeaponCtlView { char _a[0x48]; int m_nKind; char _b[0x70 - 0x4c]; float m_fManTime; };

float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
struct SContactPos { char _a[0x38]; CEarthCoords m_pos; char _b[0x64 - 0x58]; float m_fHeading; };

__forceinline bool AnyGunCanAim(SGunNode* n, int type, float bearing)
{
    for (; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType == type && g->CanAim(bearing, 0.17453292f))
            return true;
    }
    return false;
}

// sUnitContact members used by the gun-sight target selection (MisContacts.h).
struct SSightContact {
    char _a[4];
    SSightContact* m_pNext;         // +04
    char _b[0x38 - 0x08];
    CEarthCoords m_pos;             // +38 newest sample
    char _c[0x64 - 0x58];
    float m_fHeading;               // +64
    char _d[0xf0 - 0x68];
    int m_nSamples;                 // +f0
    char _e[0xfc - 0xf4];
    int m_type;                     // +fc
    unsigned int m_flags;           // +100
    char _f[0x108 - 0x104];
    int m_side;                     // +108
    char _g[0x110 - 0x10c];
    bool m_bRemoved;                // +110
    char _h[0x11c - 0x111];
    int m_kind;                     // +11c
};
extern sUnitContact* g_pContactList;                        // 0x554694 (MisContacts.cpp)
bool __cdecl IsSeaUnitClass(int cls);                       // 0x490920: warship, submarine or merchant
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x4b6f10 (MisEvTrigObj.cpp)

// The deck gun crew picks the enemy ship that the gun can bear on, closest to beam-on.
// FITTED helper (tenth sweep): SelectTargetInSights' body after the player test, with the owner as a parameter (see 0x4c2ab0 below)
static __forceinline void SelectInSights(CGunCrewTask* t, CCrewAI* own, SCrewUnitView* unit)
{
    SSightContact* best = 0;
    float bestAngle = 3.4028235e38f;
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: cl knows it cannot alias pos, so one vptr store after the loads (sh3.exe 0x4c2aea..0x4c2b27)
    GetUnitHeading((SUnitSim*)unit);
    SSightContact* c = (SSightContact*)g_pContactList;
    if (c) {
        for (; c; c = c->m_pNext) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            CCrewAI* ai = t->m_pOwner; if (c->m_side != ai->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            if ((float)pos.DistanceTo(c->m_pos) >= CCrewAIConfig::ms_deckGunsRange)   // FITTED cast: sh3.exe 0x4c2bc6 fcomp [range] on the call result
                continue;
            SCrewUnitView* u = CrewUnit(ai);
            if (!u)
                continue;
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &c->m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 0, b)) {
                float off = (float)fabs(90.0f - (float)fabs(RelativeBearing(&c->m_pos, c->m_fHeading, &pos)));
                if (off < bestAngle) {
                    bestAngle = off;
                    best = c;
                }
            }
        }
        if (best) {
            Selection_Set((sUnitContact*)best, 3, 0);
            g_pRadioReports->PlayCrewSound(1);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(3);
}
// FUNCTION: SH3 0x004c2ab0 -- the CEarthCoords copy is made in the inlined SelectInSights (tenth sweep)
void CGunCrewTask::SelectTargetInSights()
{   SGameView* v = SH3Commands::s_pSH3Commands ? ((SGameUIView*)SH3Commands::s_pSH3Commands)->m_pView : 0; STAB_DO(if (!v) return) SCrewUnitView* unit = CrewUnit(m_pOwner); if (((void**)unit)[0x2c / 4] != v->m_pPlayer) return;   // MIS-66
    SelectInSights(this, m_pOwner, unit); }

// FUNCTION: SH3 0x004c2f20
bool CanDeckGunsAim(SContactView* c, CGunCrewTask* t)
{
    if (t->m_pOwner->m_time - c->m_time > 10)
        return false;
    SCrewUnitView* u = CrewUnit(t->m_pOwner);
    if (u) {
        float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &((SContactPos*)c)->m_pos);
        b *= 0.017453292f;
        if (AnyGunCanAim(u->m_pGuns, 0, b))
            return true;
    }
    return false;
}
// MIS-61 (B, FixGunCrewFriendlyTargets): "fire at will" picks only contacts of the side the crew fights
// (m_n124 = the opposite side of the own boat; neutrals, side 0, and friends are left alone), as every
// other target choice here does (SelectInSights).  Only the two gun crews: the sonar orders stay as they are.
STAB_SWITCH(FixGunCrewFriendlyTargets, 1)
static bool IsCrewEnemy(sUnitContact* c, CGunCrewTask* t)
{
    return ((SSightContact*)c)->m_side == t->m_pOwner->m_n124;
}
static bool CanDeckGunsAimEnemy(sUnitContact* c, void* t)
{
    return IsCrewEnemy(c, (CGunCrewTask*)t) && CanDeckGunsAim((SContactView*)c, (CGunCrewTask*)t);
}

// Unit object of a contact's tracked unit (sUnitContact::m_pUnit -> +04 -> +f8), for the
// gun crews' sAutoPointer.
struct SContactUnitRef { char _a[4]; struct SContactUnitObj* m_pObj; };
struct SContactUnitObj { char _a[0xf8]; sRefTarget* m_pTarget; };
struct SGunContact {
    char _a[0x34];
    unsigned long m_time;           // +34
    char _b[0xf4 - 0x38];
    SContactUnitRef* m_pUnit;       // +f4
    char _c[0x110 - 0xf8];
    bool m_bRemoved;                // +110
};
#include "GunTargets.h"   // g_pDeckTarget 0x5547f4 / g_pAAGunTarget 0x5547f8 (MisSelection.cpp: the contacts selected for the guns)
inline sRefTarget* ContactTarget(SGunContact* c)
{
    sRefTarget* t = 0;
    SContactUnitRef* r = c->m_pUnit;
    if (r && r->m_pObj)
        t = r->m_pObj->m_pTarget;
    return t;
}

// FUNCTION: SH3 0x004c2fb0
void CGunCrewTask::DeckGunAim()
{
    SGunContact* c = g_pDeckTarget;
    m_n08 = (int)c;
    if (c && c->m_bRemoved) {
        DeckGunStop();
        g_pDeckTarget = 0;
    }
    c = (SGunContact*)m_n08;
    if (c && m_pOwner->m_time - c->m_time > 10) {
        DeckGunStop();
        g_pDeckTarget = 0;
    }
    c = (SGunContact*)m_n08;
    if (c) {
        SCrewUnitView* u = CrewUnit(m_pOwner);
        bool ok = false;
        if (IsInRange((sController*)u, (SContactView*)c, CCrewAIConfig::ms_cannonSelectionRange) && u) {
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &((SContactPos*)c)->m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 0, b))
                ok = true;
        }
        if (!ok) {
            DeckGunStop();
            g_pDeckTarget = 0;
        }
    }
    if (m_deck.m_nMode == 1)
        return;
    if (m_n08) {
        if (!m_target2.Get()) {
            c = (SGunContact*)m_n08;
            m_target2.Assign(ContactTarget(c), 0, 0, 0);
        }
        return;
    }
    m_f40 = 0;
    m_f3c = 0;
    m_f38 = 0;
    m_target2.Assign(0, 0, 0, 0);
    float range = CCrewAIConfig::ms_cannonSelectionRange < 8000.0f ? CCrewAIConfig::ms_cannonSelectionRange : 8000.0f;
    m_n08 = (int)g_pContactsMgr->FindNearestEx(&m_pOwner->m_pos, m_pOwner->m_n124, 1, range, this, IsSeaUnitClass,
                                               STAB_FIX(FixGunCrewFriendlyTargets) ? CanDeckGunsAimEnemy   // MIS-61
                                               : (bool (*)(sUnitContact*, void*))CanDeckGunsAim);
    if (m_n08) {
        Selection_Set((sUnitContact*)m_n08, 3, 1);
        c = (SGunContact*)m_n08;
        m_target2.Assign(ContactTarget(c), 0, 0, 0);
    }
}

// g_pAAGunTarget 0x5547f8: GunTargets.h (MisSelection.cpp: contact selected for the AA guns)
extern int g_nSelFlakParam;             // 0x554800 (MisSelection.cpp): the AA guns' fire-at-will switch (was g_nAAGunFireAtWill here; the definer's name links)
bool __cdecl IsLandType(int cls);                  // 0x467340 (types 300-306)
bool __cdecl IsBowAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit);   // 0x490a70
bool CanAAGunsAim(SContactView* c, CGunCrewTask* t);
bool IsAircraftApproaching(SContactPos* c, CGunCrewTask* t);

// FUNCTION: SH3 0x004c3190
bool CanAAGunsAim(SContactView* c, CGunCrewTask* t)
{
    if (t->m_pOwner->m_time - c->m_time > 5)
        return false;
    SCrewUnitView* u = CrewUnit(t->m_pOwner);
    if (u) {
        float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &((SContactPos*)c)->m_pos);
        b *= 0.017453292f;
        if (AnyGunCanAim(u->m_pGuns, 1, b))
            return true;
    }
    return false;
}

// FUNCTION: SH3 0x004c3220
bool IsAircraftApproaching(SContactPos* c, CGunCrewTask* t)
{
    CCrewAI* ai = t->m_pOwner;
    if (IsAngleBetween(BearingTo(&c->m_pos, c->m_fHeading, &ai->m_pos), 315.0f, 45.0f)) {
        SCrewUnitView* u = CrewUnit(ai);
        if (u) {
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &c->m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 1, b))
                return true;
        }
    }
    return false;
}
// MIS-61 (B, FixGunCrewFriendlyTargets): the AA crew's accept tests with the side test in front
static bool CanAAGunsAimEnemy(sUnitContact* c, void* t)
{
    return IsCrewEnemy(c, (CGunCrewTask*)t) && CanAAGunsAim((SContactView*)c, (CGunCrewTask*)t);
}
static bool IsAircraftApproachingEnemy(sUnitContact* c, void* t)
{
    return IsCrewEnemy(c, (CGunCrewTask*)t) && IsAircraftApproaching((SContactPos*)c, (CGunCrewTask*)t);
}

// FUNCTION: SH3 0x004c32d0
void CGunCrewTask::AAGunAim()
{
    SGunContact* c = g_pAAGunTarget;
    m_n0c = (int)c;
    if (c && c->m_bRemoved) {
        g_pAAGunTarget = 0;
        AAGunStop();
    }
    c = (SGunContact*)m_n0c;
    if (c && m_pOwner->m_time - c->m_time > 5) {
        g_pAAGunTarget = 0;
        AAGunStop();
    }
    c = (SGunContact*)m_n0c;
    if (!g_nSelFlakParam) {
        if (c) {
            SCrewUnitView* u = CrewUnit(m_pOwner);
            bool ok = false;
            if (IsInRange((sController*)u, (SContactView*)c, CCrewAIConfig::ms_aaGunsSelectionRange) && u) {
                float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &((SContactPos*)c)->m_pos);
                b *= 0.017453292f;
                if (AnyGunCanAim(u->m_pGuns, 1, b))
                    ok = true;
            }
            if (!ok) {
                g_pAAGunTarget = 0;
                AAGunStop();
            }
        }
    } else if (c) {
        SCrewUnitView* u = CrewUnit(m_pOwner);
        bool ok = false;
        if (IsInRange((sController*)u, (SContactView*)c, CCrewAIConfig::ms_aaGunsSelectionRange) && u) {
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &((SContactPos*)c)->m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 1, b)) {
                if (m_aa.m_n10 || IsBowAspect(&((SContactPos*)m_n0c)->m_pos, &((SContactPos*)m_n0c)->m_fHeading,
                                         &m_pOwner->m_pos, 90.0f))
                    ok = true;
            }
        }
        if (!ok) {
            g_pAAGunTarget = 0;
            AAGunStop();
        }
    }
    if (m_aa.m_nMode == 1 || m_n0c)
        return;
    m_f4c = 0;
    m_f48 = 0;
    m_f44 = 0;
    float range = CCrewAIConfig::ms_aaGunsSelectionRange < 8000.0f ? CCrewAIConfig::ms_aaGunsSelectionRange : 8000.0f;
#define AA_FIND(filter, accept)     (int)g_pContactsMgr->FindNearestEx(&m_pOwner->m_pos, m_pOwner->m_n124, 1, range, this, filter, \
                                        STAB_FIX(FixGunCrewFriendlyTargets) ? accept##Enemy : (bool (*)(sUnitContact*, void*))accept)   // MIS-61
    if (m_aa.m_n0c == 2) {
        if (!m_aa.m_n10)
            m_n0c = AA_FIND(IsLandType, IsAircraftApproaching);
        else
            m_n0c = AA_FIND(IsLandType, CanAAGunsAim);
    } else if (m_aa.m_n0c == 1) {
        if (!m_aa.m_n10) {
            m_n0c = AA_FIND(IsAAGunType, IsAircraftApproaching);
            if (!m_n0c)
                m_n0c = AA_FIND(IsLandType, IsAircraftApproaching);
        } else {
            m_n0c = AA_FIND(IsAAGunType, CanAAGunsAim);
            if (!m_n0c)
                m_n0c = AA_FIND(IsLandType, CanAAGunsAim);
        }
    } else if (m_aa.m_n0c == 0) {
        if (!m_aa.m_n10) {
            m_n0c = AA_FIND(IsCannonType, IsAircraftApproaching);
            if (!m_n0c)
                m_n0c = AA_FIND(IsLandType, IsAircraftApproaching);
        } else {
            m_n0c = AA_FIND(IsCannonType, CanAAGunsAim);
            if (!m_n0c)
                m_n0c = AA_FIND(IsLandType, CanAAGunsAim);
        }
    }
#undef AA_FIND
    if (m_n0c)
        Selection_Set((sUnitContact*)m_n0c, 4, 1);
}

extern int g_nFireParam;                // 0x5547fc (MisSelection.cpp): the deck gun's fire-at-will switch (was g_nDeckGunFireAtWill here; the definer's name links)
float __cdecl RandomFloat(float lo, float hi);                          // 0x417ee0
// Newest report of a contact (MisContacts.h ContactSample; GetRenderPos at 0x4b26b0).
struct ContactSample {
    char _a[0x10];
    double m_dX;                    // +10 (contact +40)
    double m_dZ;                    // +18
    float m_fY;                     // +20
    char _b[0x28 - 0x24];
    float m_dir[3];                 // +28 (contact +58)
    char _c[0x40 - 0x34];
    void GetRenderPos(float* out);
};
struct SGunTargetContact {
    char _a[0x30];
    ContactSample m_sample;         // +30
    char _b[0xfc - 0x70];
    int m_type;                     // +fc
};

// FUNCTION: SH3 0x004c3610
void CGunCrewTask::DeckGunFire()
{
    SGunTargetContact* c = (SGunTargetContact*)m_n08;
    if (!c)
        return;
    float maxRange = CCrewAIConfig::ms_cannonRange[m_deck.m_nRange];
    if (!g_nFireParam)
        maxRange = CCrewAIConfig::ms_cannonRange[2];
    SCrewUnitView* u = CrewUnit(m_pOwner);
    CEarthCoords* p = u->m_pPos;
    double dx = p->m_dX - c->m_sample.m_dX;
    double dz = p->m_dZ - c->m_sample.m_dZ;
    float dy = p->m_fY - c->m_sample.m_fY;
    float dist = (float)sqrt(dy * dy + dz * dz + dx * dx);
    for (SGunNode* n = u->m_pGuns; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType != 0 || (g->m_nFlags & 2))
            continue;
        if (((SGunTargetContact*)m_n08)->m_type >= 0 && ((SGunTargetContact*)m_n08)->m_type <= 13) {
            if (g->m_nAmmoAP)
                g->SelectAmmo(0);
            else if (g->m_nAmmoHE)
                g->SelectAmmo(1);
        } else {
            if (g->m_nAmmoHE)
                g->SelectAmmo(1);
            else if (g->m_nAmmoAP)
                g->SelectAmmo(0);
        }
        if (g->m_fReload != 0.0f || g->m_fTraverse != 0.0f || !g->m_bReady)
            continue;
        float pos[3];
        ((SGunTargetContact*)m_n08)->m_sample.GetRenderPos(pos);
        pos[0] *= 10.0f;
        pos[1] *= 10.0f;
        pos[2] *= 10.0f;
        g->SetTarget(pos, ((SGunTargetContact*)m_n08)->m_sample.m_dir);
        g->SetAimParams(&m_f38);
        if (m_deck.m_nMode == 1)
            continue;
        if (dist > maxRange) {
            g->m_n19c = 0;
            continue;
        }
        if (g->m_n19c)
            continue;
        ComputeDeckGunAim(dist);
        g->SetAimParams(&m_f38);
        if (CCrewAIConfig::ms_cannonRange[0] * 0.5f <= dist) {
            g->m_fBearingError = RandomFloat(-1.0f, 1.0f) * 0.017453292f;
            g->m_fElevationError = RandomFloat(-0.1f, 0.2f) * 0.017453292f;
        }
        g->Fire(-1, 1, 0, 0);
    }
}

// Aim point of the target sub-object and its speed (vtable of SAimTarget::m_pInfo).
struct SAimInfoV {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual float* GetAimPoint();               // +1c
    virtual float GetSpeed(int mode);           // +20
};
struct SAimSweeper { virtual void _v00(); virtual void Sweep(void* list, void* cb, void* ctx); };
struct SDeckGunObj {
    char _a[0x2c];
    void* m_pTargets;               // +2c
    char _b[0x8c - 0x30];
    Transform3D m_xform;            // +8c
    char _c[0x180 - 0x8c - sizeof(Transform3D)];
    float m_fElevBase;              // +180
    char _d[0x188 - 0x184];
    float m_fSpread;                // +188
    char _e[0x198 - 0x18c];
    float m_fElevNear;              // +198
    char _f[0x1ac - 0x19c];
    float m_fElevFar;               // +1ac
};
void __cdecl TransformPoint(float* out, struct Transform3D* xform, float* in);    // 0x44c080 (PageGame.cpp)
void __cdecl VecSub(float* out, float* a, float* b);               // 0x449be0
void __cdecl VecScale(float* out, float* in, float s);             // 0x449c40
static __forceinline void DeckGunAimVector(float* aim, const float* ap, sRefTarget* t, CGunCrewTask* task) { float p[3]; float rp[3]; p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; TransformPoint(p, (Transform3D*)((char*)t + 0x6c), p); ((SGunTargetContact*)task->m_n08)->m_sample.GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); } static __forceinline bool AimDeckGunAtTarget(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; sRefTarget* t = task->m_target.Get(); DeckGunAimVector(aim, ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(), t, task); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = task->m_f3c - info->GetSpeed(1) * range * 10.0f; return true; } static __forceinline bool AimDeckGunAtTarget1(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; sRefTarget* t = task->m_target.Get(); DeckGunAimVector(aim, ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(), t, task); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = (float)(task->m_f3c - info->GetSpeed(1) * range * 10.0f); return true; }
// FUNCTION: SH3 0x004c1990 -- logic = sh3.exe (verified, eleventh sweep); the aim-point copy p = ap lives in DeckGunAimVector (p its own local, ap its parameter), so cl loads all three floats before the stores (sh3.exe 0x4c1a59, both target copies)
void CGunCrewTask::ComputeDeckGunAim(float range)
{
    float* aim = &m_f38;
    aim[2] = 0.0f;
    aim[1] = 0.0f;
    aim[0] = 0.0f;
    if (!m_n08)
        return;
    SDeckGunObj* gun = (SDeckGunObj*)m_target2.Get();
    if (!gun) {
        m_f3c = 5.0f;
        return;
    }
    range = range / CCrewAIConfig::ms_cannonRange[2] * 0.5f + (1.0f - m_fb4);
    void* list = gun->m_pTargets;
    float v;
    // (p/rp: the helper's own arrays; cl tail-merges IL-identical copies, so the two copies must differ in IL: see the helpers' comment below)
    // FITTED helpers DeckGunAimVector (the p copy's loads pass its stores: item 120 rule 1) and AimDeckGunAtTarget/-1 (line above the annotation): logic as sh3.exe 0x4c1a0c-0x4c1afc / 0x4c1b81-0x4c1c71; case 1's copy differs only by a redundant (float) on v, which stops cl tail-merging it into case 3 (sh3.exe keeps both)
#define DECKGUN_AIM_AT_TARGET(AIM, CALLBACK) if (!AIM(this, list, (void*)CALLBACK, aim, range, v)) goto deflt;
    switch (m_deck.m_nTarget) {
    case 3:
        DECKGUN_AIM_AT_TARGET(AimDeckGunAtTarget, FindAirTarget)
        break;
    case 2: {
        gun->m_xform.GetColumn(*(float(*)[3])aim, 2);
        float k = RandomFloat(-gun->m_fSpread, gun->m_fSpread) * (range * 0.1f + 0.4f);
        aim[0] *= k;
        aim[1] *= k;
        aim[2] *= k;
        float e = gun->m_fElevNear - gun->m_fElevBase;
        v = e - RandomFloat(-0.5f, range + 1.5f);
        break;
    }
    case 1:
        DECKGUN_AIM_AT_TARGET(AimDeckGunAtTarget1, FindSurfaceTarget)
        break;
    default:
    deflt: {
        gun->m_xform.GetColumn(*(float(*)[3])aim, 2);
        float k = RandomFloat(-gun->m_fSpread, gun->m_fSpread) * (range * 0.1f + 0.4f);
        aim[0] *= k;
        aim[1] *= k;
        aim[2] *= k;
        // no named e here (FITTED; either arm): the spill gets its own slot (sh3.exe 0x4c1ccf [0x14], case 2's e 0x4c1b5d [0x10]), so cl keeps both RandomFloat tails
        v = (gun->m_fElevFar - gun->m_fElevBase) - RandomFloat(0.2f - range, range + 2.0f);
        break;
    }
    }
#undef DECKGUN_AIM_AT_TARGET
    m_f3c = v;
    if (v < 1.0f)
        m_f3c = 1.0f;
}

// FUNCTION: SH3 0x004c1d20
bool IsAAGunType(int type)
{
    if (type == 0x12d || type == 0x12e || type == 0x12f)
        return true;
    return false;
}

// FUNCTION: SH3 0x004c1d40
bool IsCannonType(int type)
{
    if (type == 0x12c || type == 0x130 || type == 0x131)
        return true;
    return false;
}

// Aim error of the AA guns: grows with the range and with the crew's inaccuracy.
// FUNCTION: SH3 0x004c1d60
void CGunCrewTask::RandomizeAimError(float range)
{
    range = range / CCrewAIConfig::ms_aaGunsRange[2] * 0.5f + (1.0f - m_fb0);
    m_f44 = RandomBetween(-range, range);
    m_f48 = RandomBetween(-range, range);
    m_f4c = RandomBetween(-range, range);
}

// Man every enabled kind-2 station that has crew, is not ready yet (< 0.6) and can be manned; the
// order lasts the station's man time, then UnmanGuns (CManGunsTask::Update).
// FUNCTION: SH3 0x004c1e80 (slot test reads m_slots[i] directly, not through the inline GetWeapon)
void CManGunsTask::ManGuns()
{
    if (!m_pOwner->m_pWeapons)
        return;
    for (int i = 0; i < 10; i++) {
        if (!m_pOwner->m_pWeapons->m_slots[i].m_ptr.Get() || !m_pOwner->m_pWeapons->m_bEnabled[i])
            continue;
        SWeaponState* st = (SWeaponState*)m_pOwner->m_pWeapons;
        if (st->m_fCrew[i] == 0.0f || st->m_fReady[i] >= 0.6f)
            continue;
        CWeaponCtl* w = m_pOwner->m_pWeapons->GetWeapon(i);
        if (((SWeaponCtlView*)w)->m_nKind == 2 && (w->m_status & 2)) {
            m_nOrder = 0x117;
            m_fTimer = ((SWeaponCtlView*)w)->m_fManTime;
            w->m_bManned = true;
        }
    }
}

// FUNCTION: SH3 0x004c1f30
void CManGunsTask::UnmanGuns()
{
    if (!m_pOwner->m_pWeapons)
        return;
    for (int i = 0; i < 10; i++) {
        if (!m_pOwner->m_pWeapons->m_slots[i].m_ptr.Get() || !m_pOwner->m_pWeapons->m_bEnabled[i])
            continue;
        SWeaponState* st = (SWeaponState*)m_pOwner->m_pWeapons;
        if (st->m_fCrew[i] == 0.0f || st->m_fReady[i] >= 0.6f)
            continue;
        CWeaponCtl* w = m_pOwner->m_pWeapons->GetWeapon(i);
        if (((SWeaponCtlView*)w)->m_nKind == 2 && (w->m_status & 2))
            w->m_bManned = false;
    }
}

// FUNCTION: SH3 0x004c1fd0
void CManGunsTask::Update(float dt)
{
    if (m_nOrder == 0x117) {
        m_fTimer -= dt;
        if (m_fTimer < 0.0f) {
            Reset();
            UnmanGuns();
        }
    }
}

// A contact reported within the last 30 s of mission time.
// FUNCTION: SH3 0x004c2010
bool IsRecentContact(SContactView* c, CCrewTask* t)
{
    if (((CCrewAI*)t->m_pOwner)->m_time - c->m_time < 30)
        return true;
    return false;
}

// FUNCTION: SH3 0x004c2030
void CCrewAI::Start()
{
    m_pHandler = 0;
    m_p128 = 0;
    m_pWeapons = 0;
    m_attack.Start();
    m_alert.Start();
    m_gunCrew.Start();
    m_target.Start();
    m_manGuns.Start();
    m_speed.Start();
    m_pos.m_dZ = 0.0;
    m_pos.m_fY = 0;
    m_time = 0;
    m_pos.m_dX = 0.0;
}

// FUNCTION: SH3 0x004c20c0
void CCrewAI::Update(float dt)
{
    if (g_pContactsMgr && g_pSubWeapon && m_pHandler) {
        m_time = SecondsBetween((SYSTEMTIME*)&g_StartDate, (SYSTEMTIME*)(m_pSim + 0x82c));
        GetUnitPosition(m_pSim, ((SUnitPos**)m_pHandler)[0x84 / 4], &m_pos);
        m_attack.Update(dt);
        m_alert.Update(dt);
        m_gunCrew.Update(dt);
        m_target.Update(dt);
        m_manGuns.Update(dt);
        m_speed.Update(dt);
    }
}

// Lead point of a moving target for a projectile flight time t (sh3.exe 0x4a5010).
void __cdecl LerpVector(float* out, float* pos, float* velocity, float t);   // 0x4a5010 (NavMap.cpp)
float MaxOf(float a, float b);
inline float FastSqrt(float x)
{
    int i = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;   // unsigned shift: sh3.exe 0x4c3ad4 shr eax,1
    return *(float*)&i;
}

// FUNCTION: SH3 0x004c3880 -- AA gun fire control; the fuze block reads m_n0c once into tc (sh3.exe 0x4c3a62 ebp), the flight time passed straight to ComputeLead (eleventh sweep)
void CGunCrewTask::AAGunFire()
{
    SGunTargetContact* c = (SGunTargetContact*)m_n0c;
    if (!c)
        return;
    SCrewUnitView* u = CrewUnit(m_pOwner);
    CEarthCoords* up = u->m_pPos;
    double dx = up->m_dX - c->m_sample.m_dX;
    double dz = up->m_dZ - c->m_sample.m_dZ;
    float dy = up->m_fY - c->m_sample.m_fY;
    float dist = (float)sqrt(dy * dy + dz * dz + dx * dx);
    float maxRange = CCrewAIConfig::ms_aaGunsRange[m_aa.m_nRange];
    if (!g_nSelFlakParam)
        maxRange = CCrewAIConfig::ms_aaGunsRange[2];
    float fuze = 0.0f;   // fuze distance of the first AA gun, reused for the others
    for (SGunNode* n = u->m_pGuns; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType != 1 || (g->m_nFlags & 2))
            continue;
        if (*(int*)((char*)g + 0x14c))
            g->SelectAmmo(2);
        else if (g->m_nAmmoHE)
            g->SelectAmmo(1);
        else
            g->SelectAmmo(0);
        if (g->m_fReload != 0.0f || g->m_fTraverse != 0.0f || !g->m_bReady)
            continue;
        float pos[3];
        ((SGunTargetContact*)m_n0c)->m_sample.GetRenderPos(pos);
        pos[0] *= 10.0f;
        pos[1] *= 10.0f;
        pos[2] *= 10.0f;
        g->SetTarget(pos, ((SGunTargetContact*)m_n0c)->m_sample.m_dir);
        g->SetAimParams(&m_f44);
        if (m_aa.m_nMode == 1)
            continue;
        if (dist > maxRange) {
            g->m_n19c = 0;
            continue;
        }
        if (*(int*)((char*)g + 0x1a0) == 2) {
            if (fuze == 0.0f) {
                SGunTargetContact* tc = (SGunTargetContact*)m_n0c; SCrewUnitView* v = CrewUnit(m_pOwner);
                float lead[3];
                LerpVector(lead, pos, tc->m_sample.m_dir,
                            (float)v->m_pPos->DistanceTo(((SContactPos*)tc)->m_pos) * 0.0018181818f);
                VecSub(lead, (float*)((char*)v + 0xb0), lead);
                float d2 = lead[0] * lead[0] + lead[1] * lead[1] + lead[2] * lead[2];
                fuze = MaxOf(FastSqrt(d2), 200.0f);
                g->SetFuze(RandomFloat(0.9f, 1.1f) * fuze);
            }
            g->SetFuze(RandomFloat(0.9f, 1.1f) * fuze);
        } else if (*(float*)((char*)g + 0x1c4) != 0.0f) {
            g->SetFuze(0.0f);
        }
        RandomizeAimError(dist);
        g->SetAimParams(&m_f44);
        int burst = *(int*)((char*)g + 0x178);
        if (burst >= 10)
            burst = 10;
        g->Fire(-1, burst, 0, 0);
    }
}

// The torpedo-room/gun target the crew is working on (CSubTargeting+0x20 -> +0x1c).
struct SCrewTargetSlot { char _a[0x1c]; SGunContact* m_pTarget; };
struct SCrewTargetContact { char _a[0x38]; CEarthCoords m_pos; };
bool IsRecentContact(SContactView* c, CCrewTask* t);
struct SStationCtl {             // weapon controller seen by the torpedo-room orders
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void SetAngle(float a);   // +4c
    char _a[0x48 - 4];
    int m_nKind;                      // +48 8: torpedo tube
    char _b[0x74 - 0x4c];
    float m_fOffset;                  // +74
};

// Keep the boat's kind-8 stations trained on a target: without one, take the nearest contact
// with sensor flag 8 reported in the last 30 s within 25 km (crew sound 6; none: sound 5);
// every 9.98 s confirm it is still fresh (sound 7) or drop it (sound 8).  The stations are set
// to the bearing minus half their offset.
// FUNCTION: SH3 0x004c3c40 -- the <= 30 arm order places the existing-target branch after the loop as in sh3.exe; the heading's unit read without the CrewUnit inline (tenth sweep)
void CSpeedTask::Execute(float dt, bool flank)
{
    CCrewAI* ai = m_pOwner;
    if (!ai->m_pWeapons)
        return;
    m_n0c += dt;
    if (m_n0c >= 9.98f)
        m_n0c = 0;
    SCrewTargetContact* c;
    STAB_DO(if (!g_pSubWeapon->m_pCtl) return) SGunContact* t = ((SCrewTargetSlot*)g_pSubWeapon->m_pCtl)->m_pTarget;   // MIS-65
    if (!t) {
        m_n0c = 0;
        c = (SCrewTargetContact*)g_pContactsMgr->FindNearestEx(&ai->m_pos, ai->m_n124, 8, 25000.0f, this,
                                                               flank ? IsSurfaceType : IsSeaUnitClass,
                                                               (bool (*)(sUnitContact*, void*))IsRecentContact);
        if (!c) {
            g_pRadioReports->PlayCrewSound(5);
            Reset();
            return;
        }
        ((SCrewTargetSlot*)g_pSubWeapon->m_pCtl)->m_pTarget = (SGunContact*)c;
        g_pRadioReports->PlayCrewSound(6);
    } else {
        c = (SCrewTargetContact*)g_pContactsMgr->FindContact((SContactUnit*)t->m_pUnit);
        if (!c)
            goto lost;
        if (m_n0c == 0.0f) {
            if (SecondsBetween((SYSTEMTIME*)&g_StartDate, (SYSTEMTIME*)((char*)g_pSim + 0x82c)) - ((SGunContact*)c)->m_time <= 30)
                g_pRadioReports->PlayCrewSound(7);
            else goto lost;   // sh3.exe 0x4c3e49: ja to lost, PlayCrewSound(7) shares the (6) call
        }
    }
    { float bearing = BearingTo(&m_pOwner->m_pos, GetUnitHeading((SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]), &c->m_pos);   // no CrewUnit(): its by-value copy rotates the scratch registers. The block (to the return): the gotos to lost skip no initialization (C2362)
    for (int i = 0; i < 10; i++) {
        if (!m_pOwner->m_pWeapons->m_slots[i].m_ptr.Get() || !m_pOwner->m_pWeapons->m_bEnabled[i])
            continue;
        SWeaponSystem* w = m_pOwner->m_pWeapons;   // after the slot test: sh3.exe 0x4c3d40 reads m_pOwner->m_pWeapons fresh there

        if (w->m_fBusy[i] == 0.0f || w->m_fAngle[i] >= 0.6f)
            continue;
        CWeaponCtl* wc = (CWeaponCtl*)w->m_slots[i].m_ptr.Get();
        if (((SStationCtl*)wc)->m_nKind != 8 || !(wc->m_status & 2))
            continue;
        ((SStationCtl*)wc)->SetAngle(AddAngles(bearing, ((SStationCtl*)wc)->m_fOffset * -0.5f));
    }
    return; }
lost:
    m_n0c = 0;
    g_pRadioReports->PlayCrewSound(8);
    ((SCrewTargetSlot*)g_pSubWeapon->m_pCtl)->m_pTarget = 0;
    Reset();
}

// Torpedo targeting view of g_pSubTargeting (MisContacts.cpp CSubTargeting / MisEvTrigObj.h CTDC).
class CTubeSystem;   // MisEvTrigObj.h (0x4b82c0 takes the TDC's tube system)
class CTDC {
public:
    int GetNextTube(int t);             // 0x4b60c0
    int IsSternTube(int t);             // 0x4b62a0
    char _a[0x2c];
    CTubeSystem* m_pTubes;              // +2c
};
struct SSubTargetingView { CTDC* m_pTDC; };
int ComputeFiringSolution(CTubeSystem* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float minRange, float* gyro, float* gyro2);   // 0x4b82c0
struct SAttackContact {
    char _a[4];
    SAttackContact* m_pNext;        // +04
    char _b[0x38 - 0x08];
    CEarthCoords m_pos;             // +38
    char _c[0x64 - 0x58];
    float m_fHeading;               // +64
    float m_fSpeed;                 // +68
    char _d[0xf0 - 0x6c];
    int m_nSamples;                 // +f0
    char _e[0xfc - 0xf4];
    int m_type;                     // +fc
    unsigned int m_flags;           // +100
    char _f[0x108 - 0x104];
    int m_side;                     // +108
    char _g[0x110 - 0x10c];
    bool m_bRemoved;                // +110
    char _h[0x11c - 0x111];
    int m_kind;                     // +11c
};

// FITTED: in-TU copies (REAL bodies, byte-identical to the originals: AngleTo 0x4909c0, BearingTo 0x490a10, RelativeBearing 0x4b6f10,
// CEarthCoords::DistanceTo; SimData body) of the out-of-line callees that receive &pos. c2 gives a load through a pointer read from memory (the unit load [handler+0x84]) no order edge
// against the stores of the pos copy only when it knows the callees do not keep &pos; sh3.exe schedules the vptr / m_fY stores behind push esi / push eax (0x4c4535). Never inlined (auto_inline off, COMDAT); AngleTo is inlined into BearingTo as in sh3.exe.
#if _MSC_VER < 1900   // VS2022 (no /FORCE:MULTIPLE): the one definition each, RadioReports.cpp (AngleTo, BearingTo), MisTDC.cpp (RelativeBearing), CareerUtils.cpp (DistanceTo): the same bodies
inline float CEarthCoords::AngleTo(CEarthCoords& to) { float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f; if (a < 0.0f) a += 360.0f; return a; }
#pragma auto_inline(off)
inline float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to) { return AddAngles(from->AngleTo(*to), -heading); }
inline float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to) { float bearing = (float)atan2(to->m_dX - from->m_dX, to->m_dZ - from->m_dZ) * 57.295776f; if (bearing < 0.0f) bearing += 360.0f; float rel = AddAngles(bearing, -heading); if (rel > 180.0f) rel -= 360.0f; return rel; }
inline double CEarthCoords::DistanceTo(CEarthCoords& o) { double dx = m_dX - o.m_dX; double dz = m_dZ - o.m_dZ; float dy = m_fY - o.m_fY; return sqrt(dy * dy + dz * dz + dx * dx); }
#pragma auto_inline(on)
#endif
// The torpedo officer picks the contact needing the smallest gyro angle from the next tube.
// Candidates: visual sea-unit contacts of the enemy side closer than the recommended torpedo
// range (CrewAI.cfg); the solution assumes a torpedo of 15.45 m/s (30 kn).  Crew sound 0 when
// a target is found, 2 when none.
static __forceinline void SelectAttack(CTargetTask* t, CCrewAI* own, int side, SAttackContact*& best, float& bestGyro)   // FITTED helper (tenth sweep): the loop with the owner as a parameter
{
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: one vptr store after the loads (sh3.exe 0x4c4570..0x4c453d)
    float heading = GetUnitHeading((SUnitSim*)((void**)own->m_pHandler)[0x84 / 4]);
    SAttackContact* c = (SAttackContact*)g_pContactList;
    if (c) {
        for (; c; c = c->m_pNext) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            if (c->m_side != t->m_pOwner->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            float range = (float)pos.DistanceTo(c->m_pos);
            if (range >= CCrewAIConfig::ms_torpedoRange)
                continue;
            float bearing = BearingTo(&pos, heading, &c->m_pos); bearing = (float)(bearing * 0.017453292f);   // FITTED: the split (float) puts the fmul after the m_fHeading load (sh3.exe 0x4c460e)
            float aob = RelativeBearing(&c->m_pos, c->m_fHeading, &pos);
            float gyro0, gyro1;   // scalars, not an array: an array of two made cl 8-align the frame (sh3.exe has no and esp,-8)
            int ok = ComputeFiringSolution(((SSubTargetingView*)g_pSubWeapon)->m_pTDC->m_pTubes, bearing, range,
                                           aob * 0.017453292f, c->m_fSpeed * 0.51499933f, 15.44998f, 3.0f,
                                           &gyro0, &gyro1);
            float g;
            if (side == 0) {
                if (!(ok & 1))
                    continue;
                g = gyro0;
            } else if (side == 1) {
                if (!(ok & 2))
                    continue;
                g = gyro1;
            } else {
                continue;
            }
            g = (float)fabs(g);
            if (g < bestGyro) {
                bestGyro = g;
                best = c;
            }
        }
        if (best) {
            Selection_Set((sUnitContact*)best, 2, 0);
            g_pRadioReports->PlayCrewSound(0);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(2);
}
// FUNCTION: SH3 0x004c4490 -- FITTED (sonnet-4c4490c): the in-TU callee stand-ins above give the unit load no order edge against the pos copy's stores (sh3.exe 0x4c4535 sinks the vptr/m_fY stores behind push esi/push eax)
void CTargetTask::SelectAttackTarget()
{   SGameView* v = SH3Commands::s_pSH3Commands ? ((SGameUIView*)SH3Commands::s_pSH3Commands)->m_pView : 0;
    STAB_DO(if (!v || !g_pSubWeapon || !((SSubTargetingView*)g_pSubWeapon)->m_pTDC) return) if (((void**)CrewUnit(m_pOwner))[0x2c / 4] != v->m_pPlayer) return;   // MIS-66, MIS-65
    SAttackContact* best = 0; float bestGyro = 3.4028235e38f;
    CTDC* tdc = ((SSubTargetingView*)g_pSubWeapon)->m_pTDC;
    int side = ((SSubTargetingView*)g_pSubWeapon)->m_pTDC->IsSternTube(tdc->GetNextTube(-1));
    if (side == -1) return;
    SelectAttack(this, m_pOwner, side, best, bestGyro);
}

// All functions of the range are written.
// Written as first drafts (STUB): 0x4bf4d0 UpdateAirStrikes (EngAlloc line 244 exact;
// frame 0x10 larger), 0x4c07a0 EvaluateTarget (flow and calls only), 0x4bee70 CreateAirStrike (EngAlloc line 299 exact; the
// offset/heading math still differs in register use), 0x4c1990 ComputeDeckGunAim (sh3.exe keeps
// the two identical target-sweep blocks; cl tail-merges them; logic verified, eleventh sweep).
// (0x4c3880 AAGunFire matches since the eleventh sweep.)
