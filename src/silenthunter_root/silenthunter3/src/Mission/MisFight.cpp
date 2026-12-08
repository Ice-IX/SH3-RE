// MisFight.cpp -- mission-level combat: air attacks on the player (0x4bed20-0x4c008f).
// Contact settings (ContactSettings.cpp) and the weapon stations / crew AI (CrewAI.cpp) were split off in pb26.
// Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.
#include "MisFight.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"      // g_AirStrike
#include "../Stability/Stability.h"
// Dynamic initializers (placed in the .CRT$XCU block) and the atexit destructor:
//
//
//
//
//

//
//
//
//
//
//

// How air strikes work (sh3.exe; the server runs them in the 91 s mission logic step,
// settings from Data/Cfg/AirStrike.cfg, CAirStrikeSettings in MisUnitsDestroyed.h):
// - Two odds values, against the player's side ("enemy") and for it ("friendly"), fall by the
//   attenuation factor every air session but never below the default probability.  Being
//   detected (UpdateAirStrikeOdds), sending a radio message and sending a contact report raise
//   them to at least default + the configured increase.
// - An air session runs every "Logic Steps Between Air Sessions" steps, not in bad weather
//   (CMission weather +0x275c > 1).  Bases: air bases and carriers (types 406, 8, 9) in their
//   time window within "Maximum Aircraft Range" of a player boat.  Targets: spawned units
//   within 10 km of a player, except types 300-306, 105, 203, 408; type 407 units only record
//   the nearest one per side (within 50 km only type-301 squadrons fly, 8-12 planes).
// - For each base and each enemy target inside the range of the base's current air group:
//   odds = (friendly or enemy odds by the target's side) * sum over the squadrons in range of
//   planes * crew modifier * 1e8 / r^2 (r = aircraft range in m) * sum of ((r - d) / r + 1),
//   times the base side's share of all bases, times the night modifier in darkness (camera
//   visibility < 0.21).  A strike happens when a uniform random number in [0, 1) is below it.
// - Strike size: half the target group (4..12) * ceil((r - d) / r * 3 + 1) * crew modifier
//   (* night modifier), a random count of that, 1..squadron size.  The crew modifier is the
//   "Poor".."Elite Airbase Modifier" of the base's crew rating.
// - CreateAirStrike puts the planes 41 km out from the target towards the base, flying at 80%
//   of their speed to the target (altitude 100 m) and back out (1500 m); loadout by target type
//   (kind 5 for types 200-203, kind 3 for 6-11, else kind 2); pairs are offset 350/150 m and
//   100 m up, everything jittered with the strike's random seed.  Clients get a
//   CCreateAirStrikeMsg with the same seed and build the same strike.
//
#ifdef CP_ENABLED                   // community-patch hooks (stiebler.cam_ship, WP8; docs/community-patches/PLAN.md)
#include "../CommunityPatches/CPStieblerSim.h"
#else                               // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_CAM_SQUADRON(rangeKm)
#define CP_CAM_CLAMP(planes)
#define CP_CAM_PLANE(name)
#define CP_CAM_RETURN               return
#define CP_CAM_STRIKE_END()
#endif
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
static inline bool IsEnemySide(int a, int b) { return a == 2 && b == 1 || a == 1 && b == 2; }   // static (fableL2): PageNetResults defines the linked ?IsEnemySide@@YA_NHH@Z 0x48d6c0 with another body (LNK2005 in a link from the objects).  fableC6: sides 1 / 2 are at war; by-value parameters (UpdateAirStrikes compares playerSide in memory, 0x4bfb54)
static __forceinline void AirStrikeFoldPin(SAirStrikeState* s, bool b) { if (b) s->m_nAirTimer = 0; }
// FITTED (codegen-recipes item 80): a folded inline with a constant bool argument keeps the constant loops of UpdateAirStrikes rolled, as
// sh3.exe's 3-iteration sideShare loop (0x4bf9e7..0x4bf9fa) with its kept zero stores (0x4bf978..); the call emits no code.




// Once every g_AirStrike.m_nStepsBetweenSessions logic steps: collects the air bases
// (airfields and carriers) in range of the player and the possible targets, then for every
// base/target pair rolls an air strike, posts it to the clients and creates it.
// STUB: SH3 0x004bf4d0 -- logic complete (EngAlloc line 244 exact); parC4: sh3.exe's 0xa8 frame and this in ebx (sides read from the units, loop 1 without an increment clause so loop 2's targets.push_back stays a call as in sh3.exe); fableC6: both side tests, the x87 operand orders, the roll, the clamp and the base loop's head are sh3.exe's (719 of 828 instructions identical, was 612; 3018 bytes); fableX11's TVector::resize early return: 3005 / 3005 bytes, 9 differing (the frame slot solved); left: the sq / def registers of the squadron loop only (sh3.exe sq ecx / def esi; diff_classes.md fableS10)
void CMisUnitsConfig::UpdateAirStrikes()
{
    SAirStrikeState* s = (SAirStrikeState*)this;
    if (!s->m_bServer || ((SStrikeSim*)g_pSim)->m_pMission->m_nWeather275c > 1 || --s->m_nAirTimer > 0)
        return;
    s->m_nAirTimer = g_AirStrike.m_nStepsBetweenSessions; AirStrikeFoldPin(s, false);
    char dark = (char)IsAirWatchDark((SAirWatch*)this);
    int playerSide = GetAirBaseSide((SAirBaseList*)this);
    float v = s->m_fEnemyOdds - g_AirStrike.m_fAttenuation;
    s->m_fEnemyOdds = v > g_AirStrike.m_fDefaultProbability ? v : g_AirStrike.m_fDefaultProbability;
    v = s->m_fFriendlyOdds - g_AirStrike.m_fAttenuation;
    s->m_fFriendlyOdds = v > g_AirStrike.m_fDefaultProbability ? v : g_AirStrike.m_fDefaultProbability;
    TVector<CUnit*> bases(256);
    TVector<CEarthCoords*> targets(256);   // element type != CUnit*: the derived-to-base conversion passes push_back a temp (sh3.exe 0x4bf72d / 0x4bf8fb)
    double nearestSub[3];
    int i, j;
    nearestSub[0] = 3.402823466e+38F;
    nearestSub[1] = 3.402823466e+38F;
    nearestSub[2] = 3.402823466e+38F;   // stores unrolled as sh3.exe 0x4bf5a9..
    for (i = 0; i < ((SStrikeSim*)g_pSim)->m_pMission->m_units.size();) {   // parC4: no increment clause and no continue (sh3.exe increments in the latch; item 12: loop 2's targets.push_back stays a call)
        CUnit* u = ((SStrikeSim*)g_pSim)->m_pMission->m_units[i];
        if (STAB_SEL(InMissionWindow(s, u) && (unsigned)u->m_nSide <= 2, InMissionWindow(s, u))) {   // MIS-14: a side outside 0..2 indexes nearestSub/sideCount
            if (IsAirBaseType(u->m_eType) && DistanceToPlayer(u) < g_AirStrike.m_dMaxRange)
                bases.push_back(u);
            if (!IsNoTargetType(u->m_eType)) {
                if (u->m_eType == 407) nearestSub[u->m_nSide] = nearestSub[u->m_nSide] < DistanceToPlayer(u) ? nearestSub[u->m_nSide] : DistanceToPlayer(u);
                else if (u->m_bPersistent && DistanceToPlayer(u) < 10000.0)
                    targets.push_back(u);
            }
        }
        i++;
    }
    for (i = 0; i < ((SStrikeSim*)g_pSim)->m_pMission->m_groups.size(); i++) {
        CUnitGroup* g = ((SStrikeSim*)g_pSim)->m_pMission->m_groups[i];
        if (!g->m_pLeader)
            continue;
        for (j = 0; j < g->m_units.size(); j++) {
            CUnit* u = g->m_units[j];
            if (STAB_SEL(!InMissionWindow(s, u) || (unsigned)u->m_nSide > 2, !InMissionWindow(s, u)))   // MIS-14
                continue;
            if (IsAirBaseType(u->m_eType) && DistanceToPlayer(u) < g_AirStrike.m_dMaxRange)
                bases.push_back(u);
            if (g->m_pLeader != u)
                continue;
            if (IsNoTargetType(u->m_eType))
                continue;
            if (u->m_eType == 407)
                nearestSub[u->m_nSide] = nearestSub[u->m_nSide] < DistanceToPlayer(u) ? nearestSub[u->m_nSide] : DistanceToPlayer(u);
            else if (u->m_bPersistent && DistanceToPlayer(u) < 10000.0)
                targets.push_back(u);
        }
    }
    if (!bases.size())
        return;
    float sideShare[3];
    {
        float sideCount[3];
        sideCount[0] = 0.0f;
        sideCount[1] = 0.0f;
        sideCount[2] = 0.0f;
        sideShare[0] = 0.0f;
        sideShare[1] = 0.0f;
        sideShare[2] = 0.0f;
        for (i = 0; i < bases.size(); i++) {
            CUnit* u = bases[i]; sideCount[u->m_nSide] += 1.0f; }   // fableC6: the element in a named local is no rotation pick: the base loop below starts its loads at eax as in sh3.exe (0x4bfa10)
        float inv = 1.0f / (float)bases.size();
        for (i = 0; i < 3; i++)
            sideShare[i] = inv * sideCount[i];
    }
    for (int b = 0; b < bases.size(); b++) {
        CUnit* base = bases[b];
        float crew = (&g_AirStrike.m_fPoorAirbase)[STAB_SEL(StabClamp(base->m_nCrewRating, 0, 4), base->m_nCrewRating)];   // MIS-32
        CPlatform* plat = ((SStrikeSim*)g_pSim)->m_pSimData->m_platforms.FindPlatform(base); STAB_DO(if (!plat) continue)   // MIS-15
        SAirGroupInfo* ag;
        if (base->m_eType >= 400 && base->m_eType <= 408)
            ag = (SAirGroupInfo*)((CLand*)plat)->GetAirGroup(s->m_nDate);
        else
            ag = (SAirGroupInfo*)((CSea*)plat)->GetAirGroup(s->m_nDate);
        if (!ag)
            continue;
        for (int t = 0; t < targets.size(); t++) {
            TVector<SAirSquadron*> cands;
            CUnit* target = (CUnit*)targets[t];
            double dx = base->m_dX - target->m_dX;
            double dz = base->m_dZ - target->m_dZ;
            float dy = base->m_fY - target->m_fY;
            double dist = sqrt(dy * dy + dz * dz + dx * dx);
            if (!(ag->m_fRange * 1000.0f < dist)) {
                if (!IsEnemySide(base->m_nSide, target->m_nSide))
                    continue; {   // fableC6: the inline test + continue gives sh3.exe's shared `jne` (0x4bfb2d..0x4bfb3b); the brace keeps the line count (EngAlloc line 244)
                    float odds = g_AirStrike.m_fDefaultProbability;
                    if (IsEnemySide(target->m_nSide, playerSide))   // sh3.exe: second half out of line behind the squadron loop (0x4bfcbb)
                        odds = s->m_fFriendlyOdds;
                    else if (target->m_nSide == playerSide)
                        odds = s->m_fEnemyOdds;
                    float power = 0.0f; v = 0.0f;   // fableC6: the reach sum is the function's scratch float `v` (older than odds and power: sh3.exe's operand orders, item 167)
                    for (int k = 0; k < ag->m_nSquadrons; k++) {
                        SAirSquadron* sq = ag->m_pSquadrons[k];
                        SAirPlaneDef* def = sq->m_pDef; STAB_DO(if (!def) continue)   // MIS-04/MIS-15: squadron of an unknown aircraft class
                        if (dark && def->m_nFrom > s->m_nDate)
                            continue;
                        if (nearestSub[target->m_nSide] < 50000.0 && def->m_eType != 301)
                            continue;
                        float r = def->m_fRange * 1000.0f;
                        if (0.001f > r)
                            r = 0.001f;
                        if (r < dist)
                            continue;
                        power += (float)sq->m_nPlanes * crew * 100000000.0f
                                 / (r * r);
                        v = v + ((float)(r - dist) / r + 1.0f);
                        cands.push_back(sq);
                    }
                    odds = (power * odds * v) * sideShare[base->m_nSide];
                    if (dark)
                        odds *= g_AirStrike.m_fNight;
                    if ((float)RandomDouble() < odds) {
                        int pick = (int)(RandomDouble() * cands.size());
                        for (int k = 0; k < ag->m_nSquadrons; k++) {
                            if (cands[pick] == ag->m_pSquadrons[k]) {
                                pick = k;
                                break;
                            }
                        }
                        int planes;
                        if (nearestSub[target->m_nSide] < 50000.0) {
                            planes = 8 - (int)(RandomDouble() * -5.0);
                        } else {
                            int size = 1; if (target->m_pGroup) size = target->m_pGroup->m_units.size();
                            size /= 2; int half = size < 4 ? 4 : size < 12 ? size : 12;   // fableC6: the clamped count is its own variable (stores 4 / size / 12 at 0x4bfe1c..) and carries the plane count below (one frame symbol of weight 8)
                            SAirSquadron* sq = ag->m_pSquadrons[pick];
                            CP_CAM_SQUADRON(sq->m_pDef->m_fRange) float r = sq->m_pDef->m_fRange * 1000.0f;
                            if (0.001f > r)
                                r = 0.001f;
                            float f = (float)ceil((float)(r - dist) / r * 3.0f + 1.0f); half = (int)((float)half * f * crew);
                            if (dark)
                                half = (int)(half * g_AirStrike.m_fNight);
                            planes = (int)(RandomDouble() * half);
                            if (planes < 1)
                                planes = 1;
                            CP_CAM_CLAMP(&sq->m_nPlanes) if (planes >= sq->m_nPlanes)
                                planes = sq->m_nPlanes;
                        }
                        int seed = Random32();
                        CCreateAirStrikeMsg* msg = new(__FILE__, __LINE__) CCreateAirStrikeMsg(false); /*@244*/
                        msg->Init(s->m_id, (SNetEntity*)base, pick, planes, (SNetEntity*)target, seed, *base, *target);
                        MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
                        CreateAirStrike((CTypeID*)base, pick, planes, (CTypeID*)target, seed, *base, *target);
                    }
                }
            }
        }
    }
}


// Spawns an air strike: `planes` aircraft of air group `group` of the base's platform fly from
// 41 km out to the target position and back; the second plane of each pair flies offset.
// FUNCTION: SH3 0x004bee70 -- parC3: the distance is the TU's dx/dz/dy/dist idiom (UpdateAirStrikes) recomputed from the coordinates, and both offsets are divided by it (c2 makes the 1/dist reciprocal; dist has two uses, so it is an x87 variable)
void CMisUnitsConfig::CreateAirStrike(CTypeID* baseObj, int group, int planes, CTypeID* targetObj, int seed,
                                      CEarthCoords from, CEarthCoords to)
{
    SStrikeBase* base = (SStrikeBase*)baseObj;
    CPlatform* plat = ((SStrikeSim*)g_pSim)->m_pSimData->m_platforms.FindPlatform((CUnit*)base); STAB_DO(if (!plat) CP_CAM_RETURN)   // MIS-15
    CAirGroup* ag;
    if (base->m_eType >= 400 && base->m_eType <= 408)
        ag = ((CLand*)plat)->GetAirGroup(((SUnitsConfigView*)this)->m_nDate);
    else
        ag = ((CSea*)plat)->GetAirGroup(((SUnitsConfigView*)this)->m_nDate);
    if (!ag)
        CP_CAM_RETURN;
    SAircraftDef* def = ((SAirGroupView*)ag)->m_pEntries[group]->m_pDef; STAB_DO(if (!def) CP_CAM_RETURN)   // MIS-04: squadron of an unknown aircraft class
    CClassRoster* roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(base->m_pszCountry, def->m_pszClass);
    if (!roster)
        CP_CAM_RETURN;
    SAirLoadout* loadout = 0;
    for (int l = 0; l < def->m_nLoadouts; l++) {
        SAirLoadout* ld = def->m_ppLoadouts[l];
        if (ld->m_nFrom <= ((SUnitsConfigView*)this)->m_nDate && ld->m_nTo >= ((SUnitsConfigView*)this)->m_nDate) {
            int tt = ((SStrikeTarget*)targetObj)->m_eType;
            if (tt >= 200 && tt <= 203 && ld->m_nKind == 5)
                loadout = ld;
            if (ld->m_nKind == 2 && !loadout)
                loadout = ld;
            if (tt >= 6 && tt <= 11 && ld->m_nKind == 3)
                loadout = ld;
        }
    }
    // MIS-33: base and target at one point (exact 0 only).  dist == 0 exactly when the three differences are 0 (the
    // squares of nonzero x87 values do not underflow), so the test is made before the original's float block, which
    // then keeps dx and dist in x87 registers (cl folds the two divisions into one reciprocal): FLOAT_RESTORE.md.
    bool onePoint = StabOn() && from.m_dX - to.m_dX == 0.0 && from.m_dZ - to.m_dZ == 0.0 && from.m_fY - to.m_fY == 0.0f;
    double offX = from.m_dX - to.m_dX;
    double offZ = from.m_dZ - to.m_dZ;
    double dx = from.m_dX - to.m_dX, dz = from.m_dZ - to.m_dZ; float dy = from.m_fY - to.m_fY;
    double dist = sqrt(dy * dy + dz * dz + dx * dx);
    double stepX = offX / dist * 41000.0;
    double stepZ = offZ / dist * 41000.0;
    if (onePoint) {
        stepX = 41000.0;
        stepZ = 0.0;
    }
    TVector<CUnit*> group2;
    for (int i = 0; i < planes; i++) {
        char* name = ((SStrikeSim*)g_pSim)->m_pMission->m_usedNames.GetNextAvailableName(roster, ((SUnitsConfigView*)this)->m_nDate);
        if (!name)
            CP_CAM_RETURN;
        CP_CAM_PLANE(name) CUnit* u = new(__FILE__, __LINE__) CUnit((EUnitType)def->m_eType, base->m_pszCountry, def->m_pszClass, name,
                                                 (EUnitSide)base->m_nSide, (EUnitCommander)0, -1, (ECargoType)-1,
                                                 to.m_dX + stepX, to.m_dZ + stepZ, from.m_fY, 0.0f,
                                                 def->m_fSpeed * 0.8f, 1500, (ECrewRating)base->m_nCrewRating);
        u->m_ba0 = true;
        u->m_bb4 = false;
        u->m_nDate = ((SUnitsConfigView*)this)->m_nDate;
        ((SStrikeSim*)g_pSim)->m_pMission->AddUnit(u);
        u->AddWaypoint(to.m_dX, to.m_dZ, 100.0f, u->m_waypoints.m_size, u);
        u->AddWaypoint(to.m_dX + stepX, to.m_dZ + stepZ, 1500.0f, u->m_waypoints.m_size, u);
        u->SetWaypointsSpeed(def->m_fSpeed * 0.8f);
        if (loadout)
            u->m_pszLoadout = StrDup(loadout->m_pszName);
        group2.push_back(u);
    }
    unsigned int oldSeed = Random32();
    RandomSeed(seed);
    float up = 0.0f, lx = 0.0f, lz = 0.0f, px = 0.0f, pz = 0.0f;
    for (int n = 0; n < group2.size(); n++) {
        CUnit* u = group2[n];
        int odd = n % 2;
        if (odd == 0) {
            up = RandomUnit(200.0);
            float r = RandomUnit(5000.0);
            float a = RandomUnit(359.0);
            lx = (float)sin(a) * r;
            lz = (float)cos(a) * r;
            r = RandomUnit(10000.0);    // r, a reused (pb23: sh3.exe keeps both pairs in r's and a's slots)
            a = RandomUnit(359.0);
            px = (float)sin(a) * r;
            pz = (float)cos(a) * r;
        }
        CEarthCoords* wp0 = (CEarthCoords*)u->m_waypoints[0];
        CEarthCoords* wp1 = (CEarthCoords*)u->m_waypoints[1];
        u->m_dX += px;
        u->m_dZ += pz;
        u->m_fY += up;
        u->NormalizeCoords();
        wp0->m_dX += lx;
        wp0->m_dZ += lz;
        wp0->m_fY += up;
        wp0->NormalizeCoords();
        float h = (float)atan2(wp0->m_dX - u->m_dX, wp0->m_dZ - u->m_dZ) * 57.295776f;
        if (h < 0.0f)
            h += 360.0f;
        u->m_fHeading = h;
        if (odd == 1) {
            float a = h * 0.017453292f - 3.1415925f;
            float s = (float)sin(a), c = (float)cos(a);
            float ox = 350.0f * c - 150.0f * s;
            float oz = -150.0f * c - 350.0f * s;
            u->m_dX += ox;
            u->m_dZ += oz;
            u->m_fY += 100.0f;
            u->NormalizeCoords();
            wp0->m_dX += ox;
            wp0->m_dZ += oz;
            wp0->m_fY += 100.0f;
            wp0->NormalizeCoords();
            wp1->m_dX += ox;
            wp1->m_dZ += oz;
            wp1->m_fY += 100.0f;
            wp1->NormalizeCoords();
        }
    }
    RandomSeed(oldSeed); CP_CAM_STRIKE_END()
}

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//


//////////////////////////////////////////////////////////////////////////////
// Crew AI tasks
//////////////////////////////////////////////////////////////////////////////

// The base task's compiler-generated members (shared by identical-code folding with the
// trivial derived ones):
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//









//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//

// The unit's object as seen by the crew AI (CCrewAI::m_pHandler+0x84).
struct SCrewObjNode { char _a[0x20]; sRuntimeInstance* m_pSubObjects; char _b[0xa0 - 0x24]; sRuntimeInstance* m_pParts; };
struct SCrewObj { char _a[0x2c]; SCrewObjNode* m_pNode; };
struct SSideInfo { char _a[0x5c]; int m_nSide; };
struct SSensorRoot { char _a[0x28]; SSideInfo* m_pSide; };
int OppositeSide(int side);         // 0x4bc460 (MissionGenerator.cpp)

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Steering interface of the unit (crew unit +0x84 -> +0x118 handler's +0x84).
struct SHelm {
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual void SetRudder(int mode, float rate, int flags);     // +0c
};
float __cdecl GetSpeedKnots(struct SUnitSim* unit);       // 0x4b7f90 (Logging.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);           // 0x490890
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

// An attack is only ordered while hull, flooding and engines are all below 20% damage.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

float __cdecl GetUnitDepth(struct SUnitSim* unit);  // 0x4b8010 (Logging.cpp)
float __cdecl GetMaxSpeedKnots(void* unit);    // 0x4b7fe0 (Logging.cpp)

// Torpedo attack run (orders 0xa8..0xab): dive to periscope depth, build up speed, then
// turn 90/180 degrees to port or starboard and report when the turn is complete.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Turn the boat to the ordered heading (order 0x9d).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

// Darkness for the air logic: the camera's aircraft-visibility value (controller 0x3880b761) below 0.21.
// FUNCTION: SH3 0x004bed20
int IsAirWatchDark(SAirWatch* w)
{
    if (!w->m_pCtl)
        w->m_pCtl = (SAircraftView*)utl::FindCtl(SimView()->m_pCamera, 0x3880b761, false);
    if (w->m_pCtl && w->m_pCtl->GetVisibility() < 0.21f)
        return 1;
    return 0;
}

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

// The player's side: of the own boat, else of the first multiplayer boat (CMisUnitsConfig +0x88 / +0x1b8).
// FUNCTION: SH3 0x004bed70
int GetAirBaseSide(SAirBaseList* l)
{
    if (l->m_pDefault)
        return l->m_pDefault->m_nSide;
    for (int i = 0; i < 32; i++) {
        if (l->m_pBases[i])
            return l->m_pBases[i]->m_nSide;
    }
    return 0;
}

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

// FUNCTION: SH3 0x004bedb0
void SAirStrikeOdds::OnRadioMessageSent()
{
    float p = g_AirStrike.m_fDefaultProbability + g_AirStrike.m_fEnemyRadioIncrease;
    m_fEnemyOdds = p > m_fEnemyOdds ? p : m_fEnemyOdds;
}

// FUNCTION: SH3 0x004bede0
void SAirStrikeOdds::OnContactReported()
{
    float p = g_AirStrike.m_fFriendlyReportIncrease + g_AirStrike.m_fDefaultProbability;
    m_fFriendlyOdds = p > m_fFriendlyOdds ? p : m_fFriendlyOdds;
}

struct SDetectorView {
    char _a[0x1a4];
    unsigned int m_nDetectFlags;    // +1a4
};

// Called every logic step: while the player's boat is detected (detection flags & 0xf of its
// controller 0x3924fc6b) the enemy odds are at least default + the detection increase.
// FUNCTION: SH3 0x004bee10
void CMisUnitsConfig::UpdateAirStrikeOdds()
{
    if (m_bServer && SimView()->m_pPlayerRoot) {
        SDetectorView* d = (SDetectorView*)SimView()->m_pPlayerRoot->FindSubObjectByID(0, 0x3924fc6b, 0);
        if (d && (d->m_nDetectFlags & 0xf)) {
            float p = g_AirStrike.m_fDefaultProbability + g_AirStrike.m_fEnemyDetectionIncrease;
            m_fEnemyOdds = p > m_fEnemyOdds ? p : m_fEnemyOdds;
        }
    }
}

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
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // FITTED stand-in for the inlined Clamp 0x4c0700 (defined after this function here)
// Can weapon `w` engage `unit` (controller `ctl`)?  Checks the target class, range,
// traverse and elevation arcs, the shell's arc against the target's superstructure and
// against any ship in between, and the terrain on the line of fire.  Returns the bearing
// to aim at and the elevation.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//

struct SAimTargetInfo { char _a[8]; int m_nType; };
struct SAimTarget {
    virtual void Refresh();
    char _a[0x10 - 4];
    SAimTargetInfo* m_pInfo;        // +10
    float m_fIntegrity;             // +14
};

// Sweep callbacks used by the gun crews to find a target (return 0 to stop the sweep).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//

struct SSimSettings { char _a[0x98]; float m_fAAAccuracy; float m_fGunAccuracy; };   // +98, +9c
struct SSimRoot { char _a[0x20]; sRuntimeInstance* m_pRoot; char _b[0x83c - 0x24]; SSimSettings* m_pSettings; };

//
//
//
//
//
//
//
//

bool __cdecl HasDeckGun(struct SUnitSim* unit);    // 0x4b81a0
bool __cdecl HasAAGun(struct SUnitSim* unit);      // 0x4b8260

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

struct SGameView { char _a[0x7f8]; void* m_pPlayer; };
struct SGameUIView { char _a[0x2c]; SGameView* m_pView; };
class SH3Commands { public: static SH3Commands* s_pSH3Commands; };  // 0x6307b8 (sh3commands), read as SGameUIView
void Selection_Set(sUnitContact* c, int kind, int param);   // 0x4b8bf0 (MisSelection.cpp)
struct SContactKind { char _a[0x11c]; int m_kind; };

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

bool __cdecl IsSubmarineType(int cls);    // 0x4672e0
bool __cdecl IsSurfaceType(int cls);   // 0x467300
bool __cdecl IsWarshipOrSubClass(int cls);   // 0x490900 (types 0-13, 100-104)

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

struct SDiveAlarm { char _a[0x2c]; int m_bSurfaced; char _b[0x34 - 0x30]; int m_nState; };
struct SAlarmSource { char _a[0x28]; SDiveAlarm* m_pAlarm; };
class CRadioReports { public: void PlayCrewSound(int id); };   // 0x492800 (MisEvTrigObj.h)
extern CRadioReports* g_pRadioReports;                          // 0x55408c
bool SendCommand(int cmd, int a, int b, int c);             // 0x50fa20

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//

struct SWeaponState {               // SWeaponSystem tail
    char _a[0x204];
    float m_fCrew[10];              // +204
    float m_fReady[10];             // +22c
};
struct SWeaponCtlView { char _a[0x48]; int m_nKind; char _b[0x70 - 0x4c]; float m_fManTime; };

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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
extern SSightContact* g_pContactList;                       // 0x554694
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
    SSightContact* c = g_pContactList;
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
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// g_pAAGunTarget 0x5547f8: GunTargets.h (MisSelection.cpp: contact selected for the AA guns)
extern int g_nAAGunFireAtWill;          // 0x554800 (MisSelection.cpp)
bool __cdecl IsLandType(int cls);                  // 0x467340 (types 300-306)
bool __cdecl IsBowAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit);   // 0x490a70
bool CanAAGunsAim(SContactView* c, CGunCrewTask* t);
bool IsAircraftApproaching(SContactPos* c, CGunCrewTask* t);

//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

extern int g_nDeckGunFireAtWill;         // 0x5547fc (MisSelection.cpp)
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

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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
void __cdecl VecTransform(float* out, void* xform, float* in);    // 0x44c080
void __cdecl VecSub(float* out, float* a, float* b);               // 0x449be0
void __cdecl VecScale(float* out, float* in, float s);             // 0x449c40
static __forceinline bool AimDeckGunAtTarget(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((SGunTargetContact*)task->m_n08)->m_sample.GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = task->m_f3c - info->GetSpeed(1) * range * 10.0f; return true; } static __forceinline bool AimDeckGunAtTarget1(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((SGunTargetContact*)task->m_n08)->m_sample.GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = (float)(task->m_f3c - info->GetSpeed(1) * range * 10.0f); return true; }
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Lead point of a moving target for a projectile flight time t (sh3.exe 0x4a5010).
void __cdecl ComputeLead(float* out, float* pos, float* velocity, float t);
float MaxOf(float a, float b);
inline float FastSqrt(float x)
{
    int i = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;   // unsigned shift: sh3.exe 0x4c3ad4 shr eax,1
    return *(float*)&i;
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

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

// The torpedo officer picks the contact needing the smallest gyro angle from the next tube.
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
//
//
//
//
//
//
//
//
//
//

// (Weapon-station helpers; moved here from the top of the file to make room for the
//  air-strike functions, whose __LINE__s are fixed.)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//


// All functions of the range are written.
// Written as first drafts (STUB): 0x4bf4d0 UpdateAirStrikes (EngAlloc line 244 exact;
// frame 0x10 larger), 0x4c07a0 EvaluateTarget (flow and calls only), 0x4bee70 CreateAirStrike (EngAlloc line 299 exact; the
// offset/heading math still differs in register use), 0x4c1990 ComputeDeckGunAim (sh3.exe keeps
// the two identical target-sweep blocks; cl tail-merges them; logic verified, eleventh sweep).
// (0x4c3880 AAGunFire matches since the eleventh sweep.)
