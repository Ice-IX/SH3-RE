// MisFight.cpp -- mission-level combat: air attacks on the player (0x4bed20-0x4c008f).
// Contact settings (ContactSettings.cpp) and the weapon stations / crew AI (CrewAI.cpp) are split off.
// Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.
#include "MisFight.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"      // g_AirStrike
#include "../Stability/Stability.h"
// Dynamic initializers (placed in the .CRT$XCU block) and the atexit destructor:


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
#ifdef CP_ENABLED                   // community-patch hooks (stiebler.cam_ship, WP8; docs/community-patches/PLAN.md)
#include "../CommunityPatches/CPStieblerSim.h"
#else                               // community patches off: the vanilla behaviour
#define CP_CAM_SQUADRON(rangeKm)
#define CP_CAM_CLAMP(planes)
#define CP_CAM_PLANE(name)
#define CP_CAM_RETURN               return
#define CP_CAM_STRIKE_END()
#endif
static inline bool IsEnemySide(int a, int b) { return a == 2 && b == 1 || a == 1 && b == 2; }   // sides 1 / 2 are at war (static: PageNetResults has an IsEnemySide of its own)
#include "MisFight_inlines.h"   // Zero3, ClampET

// The mod API (5D D3): SH3OV_AIRSTRIKE, SH3F_AIRSTRIKE_ODDS / SIZE, SH3EV_AIRSTRIKE, SpawnAirStrike, the AirStrike.*
// tunables.  Nothing outside the VS2022 sh3.exe.
#if defined(SH3MOD_ENABLED)
#include "../ModApi/ModFilterHooks.h"
#include "../ModApi/ModTunableTable.h"
#define AIR_TUNED(index, def) SH3MOD_TUNED(index, def)
// A level's change at a site (SH3F_AIRSTRIKE_ODDS): a result that is not finite or below 0 keeps the game's.
static void ModAirLevel(float *level, int site, int which, float before, float floor)
{
    SH3CtxAirStrikeOdds c = { sizeof(c), site, which, SH3_NO_UNIT, SH3_NO_UNIT, before, floor };
    float v = SH3MOD_FILTER_F32(SH3F_AIRSTRIKE_ODDS, &c, *level);
    if (v - v == 0.0f && v >= 0.0f)
        *level = v;
}
#define MOD_AIR_LEVEL(level, site, which, before, floor) \
    if (SH3MOD_FILTERING(SH3F_AIRSTRIKE_ODDS)) ModAirLevel(&(level), site, which, before, floor);
#define MOD_AIR_BEFORE(name, value) float name = (value);

// Whether this logic step runs an air session (the server): the game's test with AirStrike.FogLimit, then
// SH3OV_AIRSTRIKE's Session.  The game counts no step in fog.
static bool ModAirSessionDue(CMisUnitsConfig *s)
{
    if (!s->m_bServer)
        return false;
    int limit = (int)SH3MOD_TUNED(SH3TUN_AIR_FOG_LIMIT, 1.0);
    int fog = g_pSim->m_mission->m_nFog;
    sh3i32 run = 0;
    if (!(fog > limit))
        run = --s->m_nAirTimer <= 0;
    if (SH3MOD_OWNED(SH3OV_AIRSTRIKE)) {
        SH3AirSession c = { sizeof(c), fog, limit, s->m_nAirTimer, g_AirStrike.m_nStepsBetweenSessions, s->m_fEnemyOdds,
                            s->m_fFriendlyOdds, g_AirStrike.m_fDefaultProbability };
        SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_SESSION, &c, &run);
    }
    return run != 0;
}

// One base and target's roll as UpdateAirStrikes makes it (the same random numbers in the same order), with
// SH3F_AIRSTRIKE_ODDS before it, SH3F_AIRSTRIKE_SIZE and SH3OV_AIRSTRIKE's Pair after it, SH3EV_AIRSTRIKE for a strike.
static void ModAirPair(CMisUnitsConfig *s, CUnit *base, CUnit *target, CAirGroup *ag, TVector<CAirSquadron*> &cands,
                       float crew, double dist, float odds, char dark, double nearSub, int playerSide)
{
    double subRadius = AIR_TUNED(SH3TUN_AIR_SUB_GROUP_RADIUS, 50000.0);
    SH3AirPair p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.base = SH3MOD_UNIT_HANDLE(base);
    p.target = SH3MOD_UNIT_HANDLE(target);
    p.distance = (float)dist;
    p.squadrons = ag->m_nSquadrons;
    p.inRange = cands.size();
    p.dark = dark ? 1 : 0;
    p.subGroupNear = nearSub < subRadius ? 1 : 0;
    if (SH3MOD_FILTERING(SH3F_AIRSTRIKE_ODDS)) {
        float level = g_AirStrike.m_fDefaultProbability;
        int which = 0;
        if (IsEnemySide(target->m_nSide, playerSide)) {
            level = s->m_fFriendlyOdds;
            which = SH3AL_FRIENDLY;
        } else if (target->m_nSide == playerSide) {
            level = s->m_fEnemyOdds;
            which = SH3AL_ENEMY;
        }
        SH3CtxAirStrikeOdds c = { sizeof(c), SH3AO_PAIR, which, p.base, p.target, level,
                                  g_AirStrike.m_fDefaultProbability };
        float v = SH3MOD_FILTER_F32(SH3F_AIRSTRIKE_ODDS, &c, odds);
        if (v - v == 0.0f && v >= 0.0f && cands.size() > 0)    // (no squadron can fly: the chance stays the game's 0)
            odds = v;
    }
    p.chance = odds;
    float roll = (float)RandomDouble();
    p.roll = roll;
    int pick = -1, planes = 0;
    if (roll < odds) {
        pick = (int)(RandomDouble() * cands.size());
        for (int k = 0; k < ag->m_nSquadrons; k++) {
            if (cands[pick] == ag->m_squadrons[k]) {
                pick = k;
                break;
            }
        }
        if (nearSub < subRadius) {
            planes = 8 - (int)(RandomDouble() * -5.0);
        } else {
            int size = 1; if (target->m_pGroup) size = target->m_pGroup->m_units.size();
            size /= 2; int half = size < 4 ? 4 : size < 12 ? size : 12;
            CAirSquadron* sq = ag->m_squadrons[pick];
            CP_CAM_SQUADRON(sq->m_pPlatform->m_fMaxRadius) float r = sq->m_pPlatform->m_fMaxRadius * 1000.0f;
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
        p.gameStrike = 1;
        p.squadronPlanes = ag->m_squadrons[pick]->m_nPlanes;
    }
    p.squadron = pick;
    p.planes = planes;
    if (pick >= 0 && SH3MOD_FILTERING(SH3F_AIRSTRIKE_SIZE)) {
        int n = SH3MOD_FILTER_I32(SH3F_AIRSTRIKE_SIZE, &p, planes);
        if (n >= 1 && n <= SH3_AIRSTRIKE_PLANES_MAX)
            planes = n;
    }
    bool strike = pick >= 0;
    int source = SH3AS_GAME;
    if (SH3MOD_OWNED(SH3OV_AIRSTRIKE)) {
        p.planes = planes;
        SH3AirDecision d = { strike ? 1 : 0, pick, planes };
        if (SH3MOD_OVERRIDE(SH3OV_AIRSTRIKE, SH3MOD_AIR_PAIR, &p, &d) == SH3MOD_OK
            && (d.strike != (strike ? 1 : 0) || (d.strike && (d.squadron != pick || d.planes != planes)))) {
            source = SH3AS_OWNER;
            strike = false;
            int sq = d.squadron;
            if (sq < 0 && cands.size())
                for (int k = 0; k < ag->m_nSquadrons; k++)
                    if (cands[0] == ag->m_squadrons[k]) {
                        sq = k;
                        break;
                    }
            if (d.strike && sq >= 0 && sq < ag->m_nSquadrons && ag->m_squadrons[sq]->m_pPlatform && d.planes >= 1
                && d.planes <= SH3_AIRSTRIKE_PLANES_MAX) {
                strike = true;
                pick = sq;
                planes = d.planes;
            }
        }
    }
    if (!strike)
        return;
    int seed = Random32();
    CCreateAirStrikeMsg* msg = new(__FILE__, __LINE__) CCreateAirStrikeMsg(false);
    msg->Init(s->m_id, base, pick, planes, target, seed, *base, *target);
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    s->CreateAirStrike((CTypeID*)base, pick, planes, (CTypeID*)target, seed, *base, *target);
    if (SH3MOD_DLL_LISTENING(SH3EV_AIRSTRIKE)) {
        SH3EvAirStrike ev = { sizeof(ev), source, p.base, p.target, pick, planes, (sh3u32)seed, (float)dist };
        SH3MOD_DLL_RAISE(SH3EV_AIRSTRIKE, &ev)
    }
}

// SpawnAirStrike (the adapter, ModGame.cpp): checks (create false) or makes a strike as UpdateAirStrikes does.
int ModAirStrikeMake(CUnit *base, int squadron, int planes, CUnit *target, unsigned seed, bool create, float *distance)
{
    CMisUnitsConfig *s = g_pSim ? g_pSim->m_units : 0;
    if (!s || !s->m_bServer)
        return SH3MOD_E_STATE;
    if (!IsAirBaseType(base->m_eType))
        return SH3MOD_E_UNSUPPORTED;
    CPlatform* plat = g_pSim->m_simData->m_platforms.FindPlatform(base);
    if (!plat)
        return SH3MOD_E_UNSUPPORTED;
    CAirGroup* ag;
    if (base->m_eType >= 400 && base->m_eType <= 408)
        ag = ((CLand*)plat)->GetAirGroup(s->m_nDate);
    else
        ag = ((CSea*)plat)->GetAirGroup(s->m_nDate);
    if (!ag)
        return SH3MOD_E_UNSUPPORTED;
    if (squadron < 0 || squadron >= ag->m_nSquadrons || !ag->m_squadrons[squadron]->m_pPlatform)
        return SH3MOD_E_INVALID;
    double dx = base->m_dX - target->m_dX, dz = base->m_dZ - target->m_dZ;
    float dy = base->m_fY - target->m_fY;
    *distance = (float)sqrt(dy * dy + dz * dz + dx * dx);
    if (!create)
        return SH3MOD_OK;
    CCreateAirStrikeMsg* msg = new(__FILE__, __LINE__) CCreateAirStrikeMsg(false);
    msg->Init(s->m_id, base, squadron, planes, target, (int)seed, *base, *target);
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    s->CreateAirStrike((CTypeID*)base, squadron, planes, (CTypeID*)target, (int)seed, *base, *target);
    return SH3MOD_OK;
}
#else
#define AIR_TUNED(index, def) (def)
#define MOD_AIR_LEVEL(level, site, which, before, floor)
#define MOD_AIR_BEFORE(name, value)
#endif

// Once every g_AirStrike.m_nStepsBetweenSessions logic steps: collects the air bases
// (airfields and carriers) in range of the player and the possible targets, then for every
// base/target pair rolls an air strike, posts it to the clients and creates it.
// FUNCTION: SH3 0x004bf4d0
void CMisUnitsConfig::UpdateAirStrikes()
{
    CMisUnitsConfig* s = this;
#if defined(SH3MOD_ENABLED)
    if (s->m_bServer && sh3mod::g_airQueued)
        sh3mod::AirSpawnRun();              // the mod API (5D D3): SpawnAirStrike's strikes
    if (SH3MOD_OWNED(SH3OV_AIRSTRIKE) || sh3mod::g_tunablesSet) {
        if (!ModAirSessionDue(s))           // (SH3OV_AIRSTRIKE's Session, AirStrike.FogLimit)
            return;
    } else
#endif
    if (!s->m_bServer || g_pSim->m_mission->m_nFog > 1 || --s->m_nAirTimer > 0)
        return;
    s->m_nAirTimer = g_AirStrike.m_nStepsBetweenSessions;
    char dark = (char)IsAirWatchDark(this);
    int playerSide = GetAirBaseSide(this);
    MOD_AIR_BEFORE(modEnemy, s->m_fEnemyOdds)
    MOD_AIR_BEFORE(modFriendly, s->m_fFriendlyOdds)
    float v = s->m_fEnemyOdds - g_AirStrike.m_fAttenuation;
    s->m_fEnemyOdds = v > g_AirStrike.m_fDefaultProbability ? v : g_AirStrike.m_fDefaultProbability;
    v = s->m_fFriendlyOdds - g_AirStrike.m_fAttenuation;
    s->m_fFriendlyOdds = v > g_AirStrike.m_fDefaultProbability ? v : g_AirStrike.m_fDefaultProbability;
    MOD_AIR_LEVEL(s->m_fEnemyOdds, SH3AO_DECAY, SH3AL_ENEMY, modEnemy, g_AirStrike.m_fDefaultProbability)
    MOD_AIR_LEVEL(s->m_fFriendlyOdds, SH3AO_DECAY, SH3AL_FRIENDLY, modFriendly, g_AirStrike.m_fDefaultProbability)
    TVector<CUnit*> bases(256);
    TVector<CEarthCoords*> targets(256);
    double nearestSub[3];
    int i, j;
    nearestSub[0] = 3.402823466e+38F;
    nearestSub[1] = 3.402823466e+38F;
    nearestSub[2] = 3.402823466e+38F;
    for (i = 0; i < g_pSim->m_mission->m_units.size();) {
        CUnit* u = g_pSim->m_mission->m_units[i];
        if (STAB_SEL(InMissionWindow(s, u) && (unsigned)u->m_nSide <= 2, InMissionWindow(s, u))) {   // MIS-14: a side outside 0..2 indexes nearestSub/sideCount
            if (IsAirBaseType(u->m_eType) && DistanceToPlayer(u) < g_AirStrike.m_dMaxRange)
                bases.push_back(u);
            if (!IsNoTargetType(u->m_eType)) {
                if (u->m_eType == 407) nearestSub[u->m_nSide] = nearestSub[u->m_nSide] < DistanceToPlayer(u) ? nearestSub[u->m_nSide] : DistanceToPlayer(u);
                else if (u->m_bPersistent && DistanceToPlayer(u) < AIR_TUNED(SH3TUN_AIR_TARGET_RADIUS, 10000.0))
                    targets.push_back(u);
            }
        }
        i++;
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.size(); i++) {
        CUnitGroup* g = g_pSim->m_mission->m_groups[i];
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
            else if (u->m_bPersistent && DistanceToPlayer(u) < AIR_TUNED(SH3TUN_AIR_TARGET_RADIUS, 10000.0))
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
            CUnit* u = bases[i]; sideCount[u->m_nSide] += 1.0f; }
        float inv = 1.0f / (float)bases.size();
        for (i = 0; i < 3; i++)
            sideShare[i] = inv * sideCount[i];
    }
    for (int b = 0; b < bases.size(); b++) {
        CUnit* base = bases[b];
        float crew = (&g_AirStrike.m_fPoorAirbase)[STAB_SEL(StabClamp(base->m_nCrewRating, 0, 4), base->m_nCrewRating)];   // MIS-32
        CPlatform* plat = g_pSim->m_simData->m_platforms.FindPlatform(base); STAB_DO(if (!plat) continue)   // MIS-15
        CAirGroup* ag;
        if (base->m_eType >= 400 && base->m_eType <= 408)
            ag = ((CLand*)plat)->GetAirGroup(s->m_nDate);
        else
            ag = ((CSea*)plat)->GetAirGroup(s->m_nDate);
        if (!ag)
            continue;
        for (int t = 0; t < targets.size(); t++) {
            TVector<CAirSquadron*> cands;
            CUnit* target = (CUnit*)targets[t];
            double dx = base->m_dX - target->m_dX;
            double dz = base->m_dZ - target->m_dZ;
            float dy = base->m_fY - target->m_fY;
            double dist = sqrt(dy * dy + dz * dz + dx * dx);
            if (!(ag->m_fMaxRadius * 1000.0f < dist)) {
                if (!IsEnemySide(base->m_nSide, target->m_nSide))
                    continue; {
                    float odds = g_AirStrike.m_fDefaultProbability;
                    if (IsEnemySide(target->m_nSide, playerSide))
                        odds = s->m_fFriendlyOdds;
                    else if (target->m_nSide == playerSide)
                        odds = s->m_fEnemyOdds;
                    float power = 0.0f; v = 0.0f;   // v: the reach sum
                    for (int k = 0; k < ag->m_nSquadrons; k++) {
                        CAirSquadron* sq = ag->m_squadrons[k];
                        CAir* def = sq->m_pPlatform; STAB_DO(if (!def) continue)   // MIS-04/MIS-15: squadron of an unknown aircraft class
                        if (dark && def->m_nFirstDate > s->m_nDate)
                            continue;
                        if (nearestSub[target->m_nSide] < AIR_TUNED(SH3TUN_AIR_SUB_GROUP_RADIUS, 50000.0) && def->m_eType != 301)
                            continue;
                        float r = def->m_fMaxRadius * 1000.0f;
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
#if defined(SH3MOD_ENABLED)
                    if (SH3MOD_OWNED(SH3OV_AIRSTRIKE) || SH3MOD_FILTERING(SH3F_AIRSTRIKE_ODDS)
                        || SH3MOD_FILTERING(SH3F_AIRSTRIKE_SIZE) || SH3MOD_DLL_LISTENING(SH3EV_AIRSTRIKE)) {
                        ModAirPair(s, base, target, ag, cands, crew, dist, odds, dark, nearestSub[target->m_nSide],
                                   playerSide);    // (the same roll, then the mod API's filters, owner and event)
                        continue;
                    }
#endif
                    if ((float)RandomDouble() < odds) {
                        int pick = (int)(RandomDouble() * cands.size());
                        for (int k = 0; k < ag->m_nSquadrons; k++) {
                            if (cands[pick] == ag->m_squadrons[k]) {
                                pick = k;
                                break;
                            }
                        }
                        int planes;
                        if (nearestSub[target->m_nSide] < AIR_TUNED(SH3TUN_AIR_SUB_GROUP_RADIUS, 50000.0)) {
                            planes = 8 - (int)(RandomDouble() * -5.0);
                        } else {
                            int size = 1; if (target->m_pGroup) size = target->m_pGroup->m_units.size();
                            size /= 2; int half = size < 4 ? 4 : size < 12 ? size : 12;   // half the group size, clamped to 4..12
                            CAirSquadron* sq = ag->m_squadrons[pick];
                            CP_CAM_SQUADRON(sq->m_pPlatform->m_fMaxRadius) float r = sq->m_pPlatform->m_fMaxRadius * 1000.0f;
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
                        CCreateAirStrikeMsg* msg = new(__FILE__, __LINE__) CCreateAirStrikeMsg(false);
                        msg->Init(s->m_id, base, pick, planes, target, seed, *base, *target);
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
// FUNCTION: SH3 0x004bee70
void CMisUnitsConfig::CreateAirStrike(CTypeID* baseObj, int group, int planes, CTypeID* targetObj, int seed,
                                      CEarthCoords from, CEarthCoords to)
{
    CUnit* base = (CUnit*)baseObj;
    CPlatform* plat = g_pSim->m_simData->m_platforms.FindPlatform(base); STAB_DO(if (!plat) CP_CAM_RETURN)   // MIS-15
    CAirGroup* ag;
    if (base->m_eType >= 400 && base->m_eType <= 408)
        ag = ((CLand*)plat)->GetAirGroup(m_nDate);
    else
        ag = ((CSea*)plat)->GetAirGroup(m_nDate);
    if (!ag)
        CP_CAM_RETURN;
    CAir* def = ag->m_squadrons[group]->m_pPlatform; STAB_DO(if (!def) CP_CAM_RETURN)   // MIS-04: squadron of an unknown aircraft class
    CClassRoster* roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(base->m_pszCountry, def->m_szClassName);
    if (!roster)
        CP_CAM_RETURN;
    CLoadout* loadout = 0;
    for (int l = 0; l < def->m_loadouts.m_size; l++) {
        CLoadout* ld = (CLoadout*)def->m_loadouts.m_data[l];
        if (ld->m_nStartDate <= m_nDate && ld->m_nEndDate >= m_nDate) {
            int tt = ((CUnit*)targetObj)->m_eType;
            if (tt >= 200 && tt <= 203 && ld->m_nType == 5)
                loadout = ld;
            if (ld->m_nType == 2 && !loadout)
                loadout = ld;
            if (tt >= 6 && tt <= 11 && ld->m_nType == 3)
                loadout = ld;
        }
    }
    // MIS-33: base and target at one point (exact 0 only).  dist == 0 exactly when the three differences are 0 (the
    // squares of nonzero x87 values do not underflow), so the test is made before the float block (FLOAT_RESTORE.md).
    bool onePoint = StabOn() && from.m_dX - to.m_dX == 0.0 && from.m_dZ - to.m_dZ == 0.0 && from.m_fY - to.m_fY == 0.0f;
    double offX = from.m_dX - to.m_dX;
    double offZ = from.m_dZ - to.m_dZ;
    double dx = from.m_dX - to.m_dX, dz = from.m_dZ - to.m_dZ; float dy = from.m_fY - to.m_fY;
    double dist = sqrt(dy * dy + dz * dz + dx * dx);
    double stepX = offX / dist * AIR_TUNED(SH3TUN_AIR_START_DISTANCE, 41000.0);
    double stepZ = offZ / dist * AIR_TUNED(SH3TUN_AIR_START_DISTANCE, 41000.0);
    if (onePoint) {
        stepX = AIR_TUNED(SH3TUN_AIR_START_DISTANCE, 41000.0);
        stepZ = 0.0;
    }
    TVector<CUnit*> group2;
    for (int i = 0; i < planes; i++) {
        char* name = g_pSim->m_mission->m_usedNames.GetNextAvailableName(roster, m_nDate);
        if (!name)
            CP_CAM_RETURN;
        CP_CAM_PLANE(name) CUnit* u = new(__FILE__, __LINE__) CUnit((EUnitType)def->m_eType, base->m_pszCountry, def->m_szClassName, name,
                                                 (EUnitSide)base->m_nSide, (EUnitCommander)0, -1, (ECargoType)-1,
                                                 to.m_dX + stepX, to.m_dZ + stepZ, from.m_fY, 0.0f,
                                                 def->m_fMaxSpeed * 0.8f, 1500, (ECrewRating)base->m_nCrewRating);
        u->m_bDeleteOnLastWaypoint = true;
        u->m_bEvolveFromEntryDate = false;
        u->m_nDate = m_nDate;
        g_pSim->m_mission->AddUnit(u);
        u->AddWaypoint(to.m_dX, to.m_dZ, 100.0f, u->m_waypoints.m_size, u);
        u->AddWaypoint(to.m_dX + stepX, to.m_dZ + stepZ, 1500.0f, u->m_waypoints.m_size, u);
        u->SetWaypointsSpeed(def->m_fMaxSpeed * 0.8f);
        if (loadout)
            u->m_pszLoadout = StrDup(loadout->m_szName);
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
            r = RandomUnit(10000.0);    // r, a reused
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

//////////////////////////////////////////////////////////////////////////////
// Crew AI tasks
//////////////////////////////////////////////////////////////////////////////

// The base task's compiler-generated members (shared by identical-code folding with the
// trivial derived ones):

#include "MisFightSim.h"   // the engine classes read by MisFight.cpp / CrewAI.cpp / ContactSettings.cpp
int OppositeSide(int side);         // 0x4bc460 (MissionGenerator.cpp)


float __cdecl GetSpeedKnots(class unit_Ship* unit);       // 0x4b7f90 (Logging.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);           // 0x490890
float __cdecl GetUnitHeading(class unit_Ship* unit);     // 0x4b7f20 (Logging.cpp: heading of the unit's data, 0 if none)


// An attack is only ordered while hull, flooding and engines are all below 20% damage.

float __cdecl GetUnitDepth(class unit_Ship* unit);  // 0x4b8010 (Logging.cpp)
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


// Darkness for the air logic: the sim manager's scene light (_SimMan, class 0x3880b761) below 0.21.
// FUNCTION: SH3 0x004bed20
int IsAirWatchDark(CMisUnitsConfig* w)
{
    if (!w->m_pSimMan)
        w->m_pSimMan = (_SimMan*)utl::FindCtl(g_pSim->m_lights, 0x3880b761, false);
    if (w->m_pSimMan && w->m_pSimMan->GetLight() < 0.21f)
        return 1;
    return 0;
}


// The player's side: of the own boat, else of the first multiplayer boat (CMisUnitsConfig +0x88 / +0x1b8).
// FUNCTION: SH3 0x004bed70
int GetAirBaseSide(CMisUnitsConfig* l)
{
    if (l->m_pPlayerUnit)
        return l->m_pPlayerUnit->m_nSide;
    for (int i = 0; i < 32; i++) {
        if (l->m_pPlayers[i])
            return l->m_pPlayers[i]->m_nSide;
    }
    return 0;
}


// FUNCTION: SH3 0x004bedb0
void CMisUnitsConfig::OnRadioMessageSent()
{
    float p = g_AirStrike.m_fDefaultProbability + g_AirStrike.m_fEnemyRadioIncrease;
    MOD_AIR_BEFORE(modBefore, m_fEnemyOdds)
    m_fEnemyOdds = p > m_fEnemyOdds ? p : m_fEnemyOdds;
    MOD_AIR_LEVEL(m_fEnemyOdds, SH3AO_RADIO, SH3AL_ENEMY, modBefore, p)   // (the mod API, 5D D3)
}

// FUNCTION: SH3 0x004bede0
void CMisUnitsConfig::OnContactReported()
{
    float p = g_AirStrike.m_fFriendlyReportIncrease + g_AirStrike.m_fDefaultProbability;
    MOD_AIR_BEFORE(modBefore, m_fFriendlyOdds)
    m_fFriendlyOdds = p > m_fFriendlyOdds ? p : m_fFriendlyOdds;
    MOD_AIR_LEVEL(m_fFriendlyOdds, SH3AO_REPORT, SH3AL_FRIENDLY, modBefore, p)
}


// Called every logic step: while the player's boat is detected (detection flags & 0xf of its
// commander, cmdr_AIHumanSub: m_Point.m_nLevel) the enemy odds are at least default + the detection increase.
// FUNCTION: SH3 0x004bee10
void CMisUnitsConfig::UpdateAirStrikeOdds()
{
    if (m_bServer && g_pSim->m_player) {
        cmdr_AIHumanSub* d = (cmdr_AIHumanSub*)g_pSim->m_player->FindSubObjectByID(0, 0x3924fc6b, 0);
        if (d && (d->m_Point.m_nLevel & 0xf)) {
            float p = g_AirStrike.m_fDefaultProbability + g_AirStrike.m_fEnemyDetectionIncrease;
            MOD_AIR_BEFORE(modBefore, m_fEnemyOdds)
            m_fEnemyOdds = p > m_fEnemyOdds ? p : m_fEnemyOdds;
            MOD_AIR_LEVEL(m_fEnemyOdds, SH3AO_DETECTED, SH3AL_ENEMY, modBefore, p)
        }
    }
}

float GetObjectHeading(sController* unit);                // 0x4b7f40 (Logging.cpp)

bool __cdecl IsOrdnanceType(int cls);      // 0x467360
bool IsStaticClass(int cls);            // 0x4b5800 (MisEvTrigObj.cpp)

int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860
bool __cdecl IsLandType(int cls);                          // 0x467340 (types 300-306)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
void __cdecl VecSub(float* out, float* a, float* b);                // 0x449be0
float AddAngles(float a, float b);                                  // 0x4bc400
// Can weapon `w` engage `unit` (controller `ctl`)?  Checks the target class, range,
// traverse and elevation arcs, the shell's arc against the target's superstructure and
// against any ship in between, and the terrain on the line of fire.  Returns the bearing
// to aim at and the elevation.

//////////////////////////////////////////////////////////////////////////////
// Crew task helpers
//////////////////////////////////////////////////////////////////////////////

// Sweep callbacks used by the gun crews to find a target (return 0 to stop the sweep).

bool __cdecl HasDeckGun(class unit_Ship* unit);    // 0x4b81a0
bool __cdecl HasAAGun(class unit_Ship* unit);      // 0x4b8260


void Selection_Set(sUnitContact* c, int kind, int param);   // 0x4b8bf0 (MisSelection.cpp)

bool __cdecl IsSubmarineType(int cls);    // 0x4672e0
bool __cdecl IsSurfaceType(int cls);   // 0x467300
bool __cdecl IsWarshipOrSubClass(int cls);   // 0x490900 (types 0-13, 100-104)

// CRadioReports::PlayCrewSound 0x492800: Menu/RadioReports.h (through MisFight.h)
extern CRadioReports* g_pRadioReports;                          // 0x55408c
bool SendCommand(int cmd, intptr_t a, intptr_t b, intptr_t c);             // 0x50fa20


#include "GunCrewHelpers.h"     // CrewUnit, StopGun, RandomBetween, AnyGunCanAim, SelectInSights, ContactTarget, FastSqrt

// Aim error of the AA guns: grows with the range and with the crew's inaccuracy.

#include "GunTargets.h"   // g_pDeckTarget 0x5547f4 / g_pAAGunTarget 0x5547f8 (MisSelection.cpp: the contacts selected for the guns)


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

// Lead point of a moving target for a projectile flight time t (sh3.exe 0x4a5010).
void __cdecl ComputeLead(float* out, float* pos, float* velocity, float t);
float MaxOf(float a, float b);


// The torpedo-room/gun target the crew is working on (CSubTargeting+0x20 -> +0x1c).
bool IsRecentContact(sUnitContact* c, CCrewTask* t);


// Torpedo targeting view of g_pSubTargeting (MisContacts.cpp CSubTargeting / MisEvTrigObj.h CTDC).
class wpn_SubTorpedoSys;   // Sim/SubTorpedoSys.h (0x4b82c0 takes the TDC's tube system)
#include "TDC.h"
int ComputeFiringSolution(wpn_SubTorpedoSys* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float depth, float* gyro, float* gyro2);   // 0x4b82c0


