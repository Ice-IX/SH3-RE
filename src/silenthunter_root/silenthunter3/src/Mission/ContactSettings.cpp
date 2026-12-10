// ContactSettings.cpp -- the contact classification settings (Data/Cfg/Contacts.cfg, g_ContactSettings 0x554aa0).
// Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.  TU: 0x4c0090-0x4c03ef, rdata 0x52a758-0x52a947,
// .bss 0x554aa0; initializer 0x51b3e0.  Name FITTED (no __FILE__ string).
// Split from MisFight.cpp (pb26): sh3.exe's MisFight .rdata range holds three plain-.rdata runs (cl puts every
// namespace-scope const of an object into one plain .rdata section ahead of its COMDATs): none at the air-strike
// head (0x52a700: its COMDATs, __FILE__ "MisFight.cpp" 0x52a724), -1000.0f at 0x52a758 (unreferenced) before the
// Contacts.cfg strings 0x52a75c-0x52a947 read only by CContactSettings::Load 0x4c0090, and -1000, 3, 30, -1000 at
// 0x52a948-0x52a957 (unreferenced) before the crew-task vftables 0x52a958 and CCrewAIConfig's strings 0x52a9c4.
// The declarations below are MisFight.cpp's (shared).
#include "MisFight.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"      // g_AirStrike
extern const float g_cs52a758 = -1000.0f;   // FITTED (fableL7): the object's plain .rdata is one -1000.0f at 0x52a758 that no code reads (in MisContacts.obj and three more it is MisContacts.h's kContactUnknown; this TU has its own views of that header's classes and cannot include it yet)
// Dynamic initializers (placed in the .CRT$XCU block) and the atexit destructor:
// FUNCTION: SH3 0x0051b3e0
CContactSettings g_ContactSettings;                 // 0x554aa0


// Data/Cfg/Contacts.cfg.  [ContactSettings]: display ranges of opportunity / important radio
// contacts (100 / 1000 km; CampaignRadioMessages.cpp ReportUnit), decay times in seconds (important radio 172800 = 2 days,
// opportunity radio 32400 = 9 h, imprecise sensor 600, precise sensor 60; MisContacts.cpp) and the
// group sizes from which a contact counts as single/small/medium/large (0/3/7/13 units).
// [ContactRange]: short/medium/long thresholds in metres (1000/3000/20000).  [ContactSpeeds]:
// per category Merchant/Warship/Air/Convoy four speed thresholds "a,b,c,d" in knots (presumably)
// for the speed classes of the contact display.
// FUNCTION: SH3 0x004c0090
void CContactSettings::Load()
{
    CIniFile ini("Data/Cfg/Contacts.cfg", false);
    m_displayRangeOpportunity = ini.GetPrivateProfileFloat("ContactSettings", "Display Range To Opportunity Radio Contacts", 100.0f);
    m_displayRangeImportant = ini.GetPrivateProfileFloat("ContactSettings", "Display Range To Important Radio Contacts", 1000.0f);
    m_decayImportantRadio = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Important Radio Contacts", 172800);
    m_decayOpportunityRadio = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Opportunity Radio Contacts", 32400);
    m_decayImpreciseSensor = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Imprecise Sensor Contacts", 600);
    m_decayPreciseSensor = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Precise Sensor Contacts", 60);
    m_minSize[0] = ini.GetPrivateProfileInt("ContactSettings", "Single Contact Min Size", 0);
    m_minSize[1] = ini.GetPrivateProfileInt("ContactSettings", "Small Contact Min Size", 3);
    m_minSize[2] = ini.GetPrivateProfileInt("ContactSettings", "Medium Contact Min Size", 7);
    m_minSize[3] = ini.GetPrivateProfileInt("ContactSettings", "Large Contact Min Size", 13);
    m_range[0] = ini.GetPrivateProfileFloat("ContactRange", "Short", 1000.0f);
    m_range[1] = ini.GetPrivateProfileFloat("ContactRange", "Medium", 3000.0f);
    m_range[2] = ini.GetPrivateProfileFloat("ContactRange", "Long", 20000.0f);

    const char* p;
    int i;
    // Each list is "v0,v1,v2,v3": parse a value, then skip past the next comma.
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Merchant", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[0][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Warship", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[1][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Air", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[2][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Convoy", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[3][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
}

static __forceinline void AirStrikeFoldPin(SAirStrikeState* s, bool b) { if (b) s->m_nAirTimer = 0; }
// FITTED (codegen-recipes item 80): a folded inline with a constant bool argument keeps the constant loops of UpdateAirStrikes rolled, as
// sh3.exe's 3-iteration sideShare loop (0x4bf9e7..0x4bf9fa) with its kept zero stores (0x4bf978..); the call emits no code.




// Once every g_AirStrike.m_nStepsBetweenSessions logic steps: collects the air bases
// (airfields and carriers) in range of the player and the possible targets, then for every
// base/target pair rolls an air strike, posts it to the clients and creates it.


// Spawns an air strike: `planes` aircraft of air group `group` of the base's platform fly from
// 41 km out to the target position and back; the second plane of each pair flies offset.

// Size class 0..3 of a contact by its number of units (Contacts.cfg minimum sizes).
// FUNCTION: SH3 0x004c0320
int CContactSettings::GetSizeClass(int count)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (count < m_minSize[i + 1])
            break;
    }
    return i;
}

// FUNCTION: SH3 0x004c0340
int CContactSettings::GetRangeClass(float range)
{
    for (int i = 0; i < 3; i++) {
        if (range < m_range[i])
            return i;
    }
    return 2;
}

// Speed class 0..4 against one of the four [ContactSpeeds] tables: category 1/2 use the Merchant
// table for types 100-104, Air for 300-306, else Warship; category 0/3 use Convoy.  (The
// table names are Contacts.cfg's; how they pair with unit types is the code's.)
// FUNCTION: SH3 0x004c0370
int CContactSettings::GetSpeedClass(float speed, int category, int unitType)
{
    int table = 1;
    switch (category) {
    case 1:
    case 2:
        if (unitType >= 100 && unitType <= 104)
            table = 0;
        else if (unitType >= 300 && unitType <= 306)
            table = 2;
        break;
    case 0:
    case 3:
        table = 3;
        break;
    }
    int i;
    for (i = 0; i < 4; i++) {
        if (speed < m_speed[table][i])
            break;
    }
    return i;
}





//////////////////////////////////////////////////////////////////////////////
// Crew AI tasks
//////////////////////////////////////////////////////////////////////////////

// The base task's compiler-generated members (shared by identical-code folding with the
// trivial derived ones):


inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }




















#include "MisFight_views.h"   // the views shared with MisFight.cpp / CrewAI.cpp / ContactSettings.cpp
int OppositeSide(int side);         // 0x4bc460 (MissionGenerator.cpp)


float __cdecl GetSpeedKnots(struct SUnitSim* unit);       // 0x4b7f90 (Logging.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);           // 0x490890
float __cdecl GetUnitHeading(struct SUnitSim* unit);     // 0x4b7f20 (Logging.cpp: heading of the unit's data, 0 if none)


// An attack is only ordered while hull, flooding and engines are all below 20% damage.

float __cdecl GetUnitDepth(struct SUnitSim* unit);  // 0x4b8010 (Logging.cpp)
float __cdecl GetMaxSpeedKnots(void* unit);    // 0x4b7fe0 (Logging.cpp)

// Torpedo attack run (orders 0xa8..0xab): dive to periscope depth, build up speed, then
// turn 90/180 degrees to port or starboard and report when the turn is complete.

// Turn the boat to the ordered heading (order 0x9d).



int __cdecl RandomInt(int n);       // 0x417f30

// Navigation along the plotted course while the alert task is in mode 1: advances the
// waypoint and orders the turn towards it.

//////////////////////////////////////////////////////////////////////////////
// Air strikes against the player (state lives in CMisUnitsConfig, MisUnitsConfig.cpp)
//////////////////////////////////////////////////////////////////////////////

class CGameSim;
extern CGameSim* g_pSim;         // 0x554a88 (MisUnitsConfig.cpp)










float GetObjectHeading(sController* unit);                // 0x4b7f40 (Logging.cpp)

bool __cdecl IsOrdnanceType(int cls);      // 0x467360
bool IsStaticClass(int cls);            // 0x4b5800 (MisEvTrigObj.cpp)

int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860
bool __cdecl IsLandType(int cls);                          // 0x467340 (types 300-306)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
void __cdecl VecSub(float* out, float* a, float* b);                // 0x449be0
float AddAngles(float a, float b);                                  // 0x4bc400
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // FITTED stand-in for the inlined Clamp 0x4c0700 (defined after this function here)
// Can weapon `w` engage `unit` (controller `ctl`)?  Checks the target class, range,
// traverse and elevation arcs, the shell's arc against the target's superstructure and
// against any ship in between, and the terrain on the line of fire.  Returns the bearing
// to aim at and the elevation.




//////////////////////////////////////////////////////////////////////////////
// Crew task helpers
//////////////////////////////////////////////////////////////////////////////




// Sweep callbacks used by the gun crews to find a target (return 0 to stop the sweep).




bool __cdecl HasDeckGun(struct SUnitSim* unit);    // 0x4b81a0
bool __cdecl HasAAGun(struct SUnitSim* unit);      // 0x4b8260


void Selection_Set(sUnitContact* c, int kind, int param);   // 0x4b8bf0 (MisSelection.cpp)



bool __cdecl IsSubmarineType(int cls);    // 0x4672e0
bool __cdecl IsSurfaceType(int cls);   // 0x467300
bool __cdecl IsWarshipOrSubClass(int cls);   // 0x490900 (types 0-13, 100-104)



// CRadioReports::PlayCrewSound 0x492800: Menu/RadioReports.h (through MisFight.h)
extern CRadioReports* g_pRadioReports;                          // 0x55408c
bool SendCommand(int cmd, int a, int b, int c);             // 0x50fa20


inline SCrewUnitView* CrewUnit(CCrewAI* ai) { return (SCrewUnitView*)((void**)ai->m_pHandler)[0x84 / 4]; }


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

// Aim error of the AA guns: grows with the range and with the crew's inaccuracy.






float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10

__forceinline bool AnyGunCanAim(SGunNode* n, int type, float bearing)
{
    for (; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType == type && g->CanAim(bearing, 0.17453292f))
            return true;
    }
    return false;
}

bool __cdecl IsSeaUnitClass(int cls);                       // 0x490920: warship, submarine or merchant
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x4b6f10 (MisEvTrigObj.cpp)

// The deck gun crew picks the enemy ship that the gun can bear on, closest to beam-on.
// FITTED helper (tenth sweep): SelectTargetInSights' body after the player test, with the owner as a parameter (see 0x4c2ab0 below)
static __forceinline void SelectInSights(CGunCrewTask* t, CCrewAI* own, SCrewUnitView* unit)
{
    sUnitContact* best = 0;
    float bestAngle = 3.4028235e38f;
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: cl knows it cannot alias pos, so one vptr store after the loads (sh3.exe 0x4c2aea..0x4c2b27)
    GetUnitHeading((SUnitSim*)unit);
    sUnitContact* c = g_pContactList;
    if (c) {
        for (; c; c = (sUnitContact*)c->next) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            CCrewAI* ai = t->m_pOwner; if (c->m_side != ai->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            if ((float)pos.DistanceTo(c->m_samples[0].m_pos) >= CCrewAIConfig::ms_deckGunsRange)   // FITTED cast: sh3.exe 0x4c2bc6 fcomp [range] on the call result
                continue;
            SCrewUnitView* u = CrewUnit(ai);
            if (!u)
                continue;
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &c->m_samples[0].m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 0, b)) {
                float off = (float)fabs(90.0f - (float)fabs(RelativeBearing(&c->m_samples[0].m_pos, c->m_samples[0].m_fHeading, &pos)));
                if (off < bestAngle) {
                    bestAngle = off;
                    best = c;
                }
            }
        }
        if (best) {
            Selection_Set(best, 3, 0);
            g_pRadioReports->PlayCrewSound(1);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(3);
}


#include "GunTargets.h"   // g_pDeckTarget 0x5547f4 / g_pAAGunTarget 0x5547f8 (MisSelection.cpp: the contacts selected for the guns)
inline sRefTarget* ContactTarget(sUnitContact* c)
{
    sRefTarget* t = 0;
    CTypeID* r = c->m_pUnit;
    if (r && r->m_lTypeID)
        t = ((SContactUnitObj*)r->m_lTypeID)->m_pTarget;
    return t;
}


// g_pAAGunTarget 0x5547f8: GunTargets.h (MisSelection.cpp: contact selected for the AA guns)
extern int g_nAAGunFireAtWill;          // 0x554800 (MisSelection.cpp)
bool __cdecl IsLandType(int cls);                  // 0x467340 (types 300-306)
bool __cdecl IsBowAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit);   // 0x490a70
bool CanAAGunsAim(sUnitContact* c, CGunCrewTask* t);
bool IsAircraftApproaching(sUnitContact* c, CGunCrewTask* t);




extern int g_nDeckGunFireAtWill;         // 0x5547fc (MisSelection.cpp)
float __cdecl RandomFloat(float lo, float hi);                          // 0x417ee0


void __cdecl VecTransform(float* out, void* xform, float* in);    // 0x44c080
void __cdecl VecSub(float* out, float* a, float* b);               // 0x449be0
void __cdecl VecScale(float* out, float* in, float s);             // 0x449c40
static __forceinline bool AimDeckGunAtTarget(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((sUnitContact*)task->m_n08)->m_samples[0].GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = task->m_f3c - info->GetSpeed(1) * range * 10.0f; return true; } static __forceinline bool AimDeckGunAtTarget1(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((sUnitContact*)task->m_n08)->m_samples[0].GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = (float)(task->m_f3c - info->GetSpeed(1) * range * 10.0f); return true; }

// Lead point of a moving target for a projectile flight time t (sh3.exe 0x4a5010).
void __cdecl ComputeLead(float* out, float* pos, float* velocity, float t);
float MaxOf(float a, float b);
inline float FastSqrt(float x)
{
    int i = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;   // unsigned shift: sh3.exe 0x4c3ad4 shr eax,1
    return *(float*)&i;
}


// The torpedo-room/gun target the crew is working on (CSubTargeting+0x20 -> +0x1c).
bool IsRecentContact(sUnitContact* c, CCrewTask* t);


// Torpedo targeting view of g_pSubTargeting (MisContacts.cpp CSubTargeting / MisEvTrigObj.h CTDC).
class CTubeSystem;   // MisEvTrigObj.h (0x4b82c0 takes the TDC's tube system)
#include "TDC.h"
int ComputeFiringSolution(CTubeSystem* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float minRange, float* gyro, float* gyro2);   // 0x4b82c0

// The torpedo officer picks the contact needing the smallest gyro angle from the next tube.
static __forceinline void SelectAttack(CTargetTask* t, CCrewAI* own, int side, sUnitContact*& best, float& bestGyro)   // FITTED helper (tenth sweep): the loop with the owner as a parameter
{
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: one vptr store after the loads (sh3.exe 0x4c4570..0x4c453d)
    float heading = GetUnitHeading((SUnitSim*)((void**)own->m_pHandler)[0x84 / 4]);
    sUnitContact* c = g_pContactList;
    if (c) {
        for (; c; c = (sUnitContact*)c->next) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            if (c->m_side != t->m_pOwner->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            float range = (float)pos.DistanceTo(c->m_samples[0].m_pos);
            if (range >= CCrewAIConfig::ms_torpedoRange)
                continue;
            float bearing = BearingTo(&pos, heading, &c->m_samples[0].m_pos); bearing = (float)(bearing * 0.017453292f);   // FITTED: the split (float) puts the fmul after the m_fHeading load (sh3.exe 0x4c460e)
            float aob = RelativeBearing(&c->m_samples[0].m_pos, c->m_samples[0].m_fHeading, &pos);
            float gyro0, gyro1;   // scalars, not an array: an array of two made cl 8-align the frame (sh3.exe has no and esp,-8)
            int ok = ComputeFiringSolution(g_pSubWeapon->m_pTDC->m_pTubes, bearing, range,
                                           aob * 0.017453292f, c->m_samples[0].m_fSpeed * 0.51499933f, 15.44998f, 3.0f,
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
            Selection_Set(best, 2, 0);
            g_pRadioReports->PlayCrewSound(0);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(2);
}

// (Weapon-station helpers; moved here from the top of the file to make room for the
//  air-strike functions, whose __LINE__s are fixed.)


















// All functions of the range are written.
// Written as first drafts (STUB): 0x4bf4d0 UpdateAirStrikes (EngAlloc line 244 exact;
// frame 0x10 larger), 0x4c07a0 EvaluateTarget (flow and calls only), 0x4bee70 CreateAirStrike (EngAlloc line 299 exact; the
// offset/heading math still differs in register use), 0x4c1990 ComputeDeckGunAim (sh3.exe keeps
// the two identical target-sweep blocks; cl tail-merges them; logic verified, eleventh sweep).
// (0x4c3880 AAGunFire matches since the eleventh sweep.)
