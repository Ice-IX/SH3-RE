// MissionEngine.cpp - MissionEngine.dll: moves a CMission's units, groups and random
// groups along their waypoints as in-game time passes (sh3.exe drives it through
// CMissionEngine::Evolve).  Built with a precompiled header (StdAfx.cpp /Yc, this
// file /Yu): the compiler-generated copy constructor and operator= of the exported
// class are then emitted into StdAfx.obj, which is why they come last in the DLL.
// Exports come from __declspec(dllexport); see re/archive/docs/missionengine.md.
#include "StdAfx.h"
#include "../Stability/Stability.h"
#include "MisEngModHooks.h"  // the mod API's hook macros (step 5A A5; SH3OV_CAMPAIGN 5F F1)
HANDLE g_hModule;
static const double kMaxTravelTime = 1814400.0;   // 21 days; a named constant: it is in .rdata ahead of the vftable
// MIS-28 (B, FixTrafficSkipAfterRemoval): an evolve step that removed the list's current entry (the unit, group
// or instance itself: DeleteUnit / DeleteGroup / DeleteRandomGroup / DeleteRandomInst erase it at i) has moved
// the next entry to i; step back so the loop does not skip it.  Each call removes at most that one entry.
STAB_SWITCH(FixTrafficSkipAfterRemoval, 0)
#define MIS28_STEP_BACK(vec, before, i) \
    do { if (STAB_FIX(FixTrafficSkipAfterRemoval) && (vec).size() < (before)) (i)--; } while (0)

// The mod API (5F F1): SH3OV_CAMPAIGN's Init, Evolve and RandomSpawn, inside the engine's own random sequence.  Only in
// the VS2022 DLL (SH3MOD_DLL); the VC7.1 build compiles the original.
#if defined(SH3MOD_DLL)
#include <limits.h>                 // LONG_MIN, LONG_MAX
static __declspec(noinline) void ModCampaignInit(CMissionEngine *e)
{
    SH3CampaignInit c = { sizeof(c), e->m_nDate, e->m_nTime, e->m_pMission->m_units.size(),
                          e->m_pMission->m_groups.size(), e->m_pMission->m_randomGroups.size() };
    SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_INIT, &c, 0);
}
static __declspec(noinline) void ModCampaignEvolve(CMissionEngine *e, float dt)
{
    SH3CampaignStep c = { sizeof(c), dt, e->m_nDate, e->m_nTime, e->m_nPrevDate != e->m_nDate };
    SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_EVOLVE, &c, 0);
}
// A spawn attempt: the roll the test compares with the chance (the game's, or one that gives the owner's answer).
static __declspec(noinline) long ModCampaignRoll(CMissionEngine *e, CRandomUnitGroup *g, long n, long roll)
{
    SH3CampaignSpawn c = { sizeof(c), g->m_szName ? g->m_szName : "", g->m_nCategory, n, g->m_nSpawnChance, roll,
                           g->m_instances.size(), e->m_nDate, e->m_nTime, 0, g->m_dX, g->m_dZ };
    sh3i32 spawn = roll < g->m_nSpawnChance;
    if (SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, SH3MOD_CAMPAIGN_SPAWN, &c, &spawn) != SH3MOD_OK
        || (spawn != 0) == (roll < g->m_nSpawnChance))
        return roll;
    return spawn ? LONG_MIN : LONG_MAX;
}
#define CAMPMOD_INIT            if (SH3MOD_OWNED(SH3OV_CAMPAIGN)) ModCampaignInit(this);
#define CAMPMOD_EVOLVE(dt)      if (SH3MOD_OWNED(SH3OV_CAMPAIGN)) ModCampaignEvolve(this, dt);
#define CAMPMOD_ROLL(g, n, r)   if (SH3MOD_OWNED(SH3OV_CAMPAIGN)) r = ModCampaignRoll(this, g, n, r);
#else
#define CAMPMOD_INIT
#define CAMPMOD_EVOLVE(dt)
#define CAMPMOD_ROLL(g, n, r)
#endif

// FUNCTION: MISSIONENGINE 0x10001000
BOOL APIENTRY DllMain(HANDLE hModule, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        g_hModule = hModule;
        break;
    }
    return TRUE;
}
// An empty engine; Init binds it to a mission.
// FUNCTION: MISSIONENGINE 0x10001020
CMissionEngine::CMissionEngine()
{
    m_pMission = NULL;
    memset(&m_stStart, 0, sizeof(m_stStart));
    memset(&m_stCurrent, 0, sizeof(m_stCurrent));
    m_dTime = 0.0;
    m_nStartDate = 0;
    m_nStartTime = 0;
    m_nDate = 0;
    m_nTime = 0;
    m_fHours = 0.0f;
    m_nSeed = 0;
    m_pfnUnitRemoved = NULL;
}
// Resets the clock only (the mission pointer, seed and callback stay).
// FUNCTION: MISSIONENGINE 0x10001070
void CMissionEngine::Clear()
{
    memset(&m_stStart, 0, sizeof(m_stStart));
    memset(&m_stCurrent, 0, sizeof(m_stCurrent));
    m_dTime = 0.0;
    m_nStartDate = 0;
    m_nStartTime = 0;
    m_nDate = 0;
    m_nTime = 0;
    m_nPrevDate = 0;
    m_nPrevTime = 0;
    m_fHours = 0.0f;
}

// Random integer in [0, n).
// FUNCTION: MISSIONENGINE 0x100010b0
inline int RandomInt(int n)
{
    return (int)(n * (Random32() / 4294967296.0));
}

// Signed difference of two headings, in (-180, 180].
// FUNCTION: MISSIONENGINE 0x100010e0
inline float HeadingDiff(float a, float b)
{
    float d = a - b;
    if (d > 180.0f)
        d -= 360.0f;
    if (d < -180.0f)
        d += 360.0f;
    return d;
}

// The CEarthCoords members SimData.h leaves to its clients (sh3.exe has its own copies).
// Map coordinates are metres: X east-west wraps at +-21,600,000, Z north-south at +-10,800,000.
// FUNCTION: MISSIONENGINE 0x10001110
inline void CEarthCoords::NormalizeCoords()
{
    if (m_dX > 21600000.0)
        m_dX -= 43200000.0;
    if (m_dX < -21600000.0)
        m_dX += 43200000.0;
    if (m_dZ > 10800000.0)
        m_dZ -= 21600000.0;
    if (m_dZ < -10800000.0)
        m_dZ += 21600000.0;
}

// FUNCTION: MISSIONENGINE 0x10001190
inline void CEarthCoords::OffsetWithMeters(double dx, double dz, float dy)
{
    m_dX += dx;
    m_dZ += dz;
    m_fY += dy;
    NormalizeCoords();
}
// Bearing to `to` in degrees, 0..360, 0 = +Z (north), 90 = +X (east).
// FUNCTION: MISSIONENGINE 0x100011c0
inline float CEarthCoords::AngleTo(CEarthCoords &to)
{
    float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f;
    if (a < 0.0f)
        a += 360.0f;
    return a;
}

// FUNCTION: MISSIONENGINE 0x100011f0
CMissionEngine::~CMissionEngine()
{
    Clear();
    m_pMission = NULL;
}
// Game clock += dt seconds (ms resolution via FILETIME); keeps the previous yyyymmdd/hhmm values.
// FUNCTION: MISSIONENGINE 0x10001240
void CMissionEngine::AdvanceTime(double dt)
{
    DWORD before = (DWORD)(m_dTime * 1000.0);
    m_dTime += dt;
    DWORD ms = (DWORD)(m_dTime * 1000.0) - before;
    if (m_dTime > 3600.0)
    {
        m_dTime -= 3600.0;
        m_fHours += 1.0f;
    }
    FILETIME ft;
    STAB_DO(if (!SystemTimeToFileTime(&m_stCurrent, &ft)) { m_nPrevDate = m_nDate; m_nPrevTime = m_nTime; return; }) STAB_ORIG(SystemTimeToFileTime(&m_stCurrent, &ft))   // MIS-29: an invalid date keeps the clock
    ULARGE_INTEGER t;
    t.LowPart = ft.dwLowDateTime;
    t.HighPart = ft.dwHighDateTime;
    ULARGE_INTEGER d; d.LowPart = ms; d.HighPart = 0; t.QuadPart += d.QuadPart * 10000;
    ft.dwLowDateTime = t.LowPart;
    ft.dwHighDateTime = t.HighPart;
    FileTimeToSystemTime(&ft, &m_stCurrent);
    m_nPrevDate = m_nDate;
    m_nPrevTime = m_nTime;
    m_nDate = (m_stCurrent.wYear * 100 + m_stCurrent.wMonth) * 100 + m_stCurrent.wDay;
    m_nTime = m_stCurrent.wHour * 100 + m_stCurrent.wMinute;
}
// date/time inside [start, end]
static inline bool InPeriod(long startDate, long startTime, long endDate, long endTime, long date, long time)
{
    if (date < startDate || date > endDate)
        return false;
    if (date == startDate && time < startTime || date == endDate && time > endTime)
        return false;
    return true;
}
// Seconds since entering (entered) or leaving (left) [start, end] in the last step; whileInside if inside.
// FUNCTION: MISSIONENGINE 0x10001320
double CMissionEngine::GetInGameTime(long startDate, long startTime, long endDate, long endTime, double whileInside,
                                     bool &entered, bool &left, bool &inside)
{
    long date = m_nDate;
    long time = m_nTime;
    bool now = InPeriod(startDate, startTime, endDate, endTime, date, time);
    bool before = InPeriod(startDate, startTime, endDate, endTime, m_nPrevDate, m_nPrevTime);
    if (!now && !before)
    {
        inside = before;
        return 0.0;
    }
    if (now && !before)
    {
        double t = MinutesBetweenDates(startDate, startTime, date, time) * 60;
        t += (m_stCurrent.wSecond * 1000 + m_stCurrent.wMilliseconds) * 0.001;
        entered = true;
        return t;
    }
    if (!now && before)
    {
        double t = MinutesBetweenDates(endDate, endTime, date, time) * 60;
        t += (m_stCurrent.wSecond * 1000 + m_stCurrent.wMilliseconds) * 0.001;
        left = true;
        return t;
    }
    inside = true;
    return whileInside;
}
// Moves one unit (or, through its leader, a whole group) along its waypoints for dt game seconds;
// removes it past its exit date/time or at its last waypoint when DeleteOnLastWaypoint is set.
// FUNCTION: MISSIONENGINE 0x10001460
void CMissionEngine::EvolveUnit(CUnit *unit, double dt)
{
    if (!unit->m_bSpawned)
        return;
    if (unit->m_nCommander == 1 || unit->m_nCommander == 2)   // human-commanded units are not moved here
        return;
    if (unit->m_nExitDate < m_nDate || (unit->m_nExitDate == m_nDate && unit->m_nExitTime < m_nTime))
    {   // past its exit time: report (group members first, then the group) and delete
        if (unit->m_pGroup)
        {
            if (m_pfnUnitRemoved)
            {
                for (int i = 0; i < unit->m_pGroup->m_units.size(); i++)
                    m_pfnUnitRemoved(unit->m_pGroup->m_units[i]);
                m_pfnUnitRemoved((CUnit *)unit->m_pGroup);
            }
            m_pMission->DeleteGroup(unit->m_pGroup);
        }
        else
        {
            if (m_pfnUnitRemoved)
                m_pfnUnitRemoved(unit);
            m_pMission->DeleteUnit(NULL, unit);
        }
        return;
    }
    if (!InPeriod(unit->m_nEntryDate, unit->m_nEntryTime, unit->m_nExitDate, unit->m_nExitTime, m_nDate, m_nTime))
        return;
    int stabZeroLegs = -1; while (dt > 0.0 && unit->m_fSpeed != 0.0f)   // MIS-11: no-progress legs since the last progress or random transition, minus 1; used only with STAB_ENABLED
    {
        if (unit->m_waypoints.size() == 0 || unit->m_nCurWaypoint >= unit->m_waypoints.size())
        {   // no waypoint left: straight on along the heading (degrees, 0 = +Z)
            double dist = unit->m_fSpeed * 0.51499933f * dt;   // knots -> m/s (the game's factor 0.515)
            float rad = unit->m_fHeading * 0.017453292f;
            double dx = sin(rad) * dist;
            double dz = cos(rad) * dist;
            if (unit->m_pGroup)
                unit->m_pGroup->OffsetGroupUnitsPos(dx, dz, 0.0f);
            else
                unit->OffsetWithMeters(dx, dz, 0.0f);
            return;
        }
        CWaypoint *wp = unit->m_waypoints[unit->m_nCurWaypoint];
        double dx = wp->m_dX - unit->m_dX;
        double dz = wp->m_dZ - unit->m_dZ;
        float dy = wp->m_fY - unit->m_fY;
        double dist = sqrt(dy * dy + dz * dz + dx * dx);
        double time = dist / (unit->m_fSpeed * 0.51499933f);   // seconds to reach the waypoint
        if (time > dt)
        {   // not reached in this step: move part of the way
            double moved = unit->m_fSpeed * 0.51499933f * dt;
            double scale = 1.0 / dist;
            dx *= moved;
            dx *= scale;
            dz *= moved;
            dz *= scale;
            dy = (float)(dy * moved);
            dy = (float)(dy * scale);
            if (unit->m_pGroup)
                unit->m_pGroup->OffsetGroupUnitsPos(dx, dz, dy);
            else
                unit->OffsetWithMeters(dx, dz, dy);
            dt = 0.0;
            continue;
        }
        STAB_DO(if (!(time <= 0.0)) stabZeroLegs = -1; else if (++stabZeroLegs > unit->m_waypoints.size()) break) dt -= time;   // reached: the waypoint's speed applies to the next leg, the rest of dt continues (MIS-11: a full cycle of no-progress legs with fixed transitions ends)
        unit->m_fSpeed = wp->m_fSpeed;
        if (unit->m_pGroup)
            unit->m_pGroup->OffsetGroupUnitsPos(dx, dz, dy);
        else
            unit->OffsetWithMeters(dx, dz, dy);
        if (unit->m_nCurWaypoint == unit->m_waypoints.size() - 1 && unit->m_bDeleteOnLastWaypoint)
        {   // DeleteOnLastWaypoint (written out a second time, as in the original)
            if (unit->m_pGroup)
            {
                if (m_pfnUnitRemoved)
                {
                    for (int i = 0; i < unit->m_pGroup->m_units.size(); i++)
                        m_pfnUnitRemoved(unit->m_pGroup->m_units[i]);
                    m_pfnUnitRemoved((CUnit *)unit->m_pGroup);
                }
                m_pMission->DeleteGroup(unit->m_pGroup);
            }
            else
            {
                if (m_pfnUnitRemoved)
                    m_pfnUnitRemoved(unit);
                m_pMission->DeleteUnit(NULL, unit);
            }
            return;
        }
        long next; STAB_DO(if (wp->m_nJumpTo >= 0 && wp->m_nJumpChance > 0 && wp->m_nJumpChance < 100) stabZeroLegs = -1)   // MIS-11: a random transition (RandomInt is 0..99, 0x100010b0) may leave the cycle
        if (wp->m_nJumpTo >= 0 && RandomInt(100) < wp->m_nJumpChance)   // Loop / LoopProbability
            next = wp->m_nJumpTo;
        else
            next = unit->m_nCurWaypoint + 1;
        unit->m_nCurWaypoint = next;
        if (next < unit->m_waypoints.size())
        {
            float heading = unit->AngleTo(*unit->m_waypoints[next]);
            CUnitGroup *group = unit->m_pGroup;
            if (group)
            {   // a group turns as a formation: rotated around its leader by the heading change
                heading = HeadingDiff(heading, unit->m_fHeading);
                if (heading >= 0.0f)
                    group->PivotAroundLeader(heading);
                else
                    group->PivotAroundLeader(heading + 360.0f);
            }
            else
                unit->m_fHeading = heading;
        }
    }
}
// The same movement for one instance of a random group (no exit test; delete via the group flag).
// FUNCTION: MISSIONENGINE 0x10001810
void CMissionEngine::EvolveRandomGroupInstance(CRandomUnitGroupInst *inst, CRandomUnitGroup *group, double dt)
{
    if (!inst->m_bSpawned)
        return;
    int stabZeroLegs = -1; while (dt > 0.0 && inst->m_fSpeed != 0.0f)   // MIS-11 (see EvolveUnit)
    {
        if (inst->m_waypoints.size() == 0 || inst->m_nCurWaypoint >= inst->m_waypoints.size())
        {
            double dist = inst->m_fSpeed * 0.51499933f * dt;
            float rad = inst->m_fHeading * 0.017453292f;
            inst->OffsetWithMeters(sin(rad) * dist, cos(rad) * dist, 0.0f);
            return;
        }
        CWaypoint *wp = inst->m_waypoints[inst->m_nCurWaypoint];
        double dx = wp->m_dX - inst->m_dX;
        double dz = wp->m_dZ - inst->m_dZ;
        float dy = wp->m_fY - inst->m_fY;
        double dist = sqrt(dy * dy + dz * dz + dx * dx);
        double time = dist / (inst->m_fSpeed * 0.51499933f);
        if (time > dt)
        {
            double moved = inst->m_fSpeed * 0.51499933f * dt;
            double scale = 1.0 / dist;
            inst->m_dX += (moved * dx) * scale;
            inst->m_dZ += (moved * dz) * scale;
            inst->m_fY = (float)(inst->m_fY + (dy * moved) * scale);
            inst->NormalizeCoords();
            return;
        }
        STAB_DO(if (!(time <= 0.0)) stabZeroLegs = -1; else if (++stabZeroLegs > inst->m_waypoints.size()) break) dt -= time;   // MIS-11
        if (inst->m_nCurWaypoint == inst->m_waypoints.size() - 1 && group->m_bDeleteAtLastWP)
        {
            if (m_pfnUnitRemoved)
                m_pfnUnitRemoved((CUnit *)inst);
            group->DeleteRandomInst(inst);
            return;
        }
        inst->m_fSpeed = wp->m_fSpeed;
        inst->OffsetWithMeters(dx, dz, dy);
        long next; STAB_DO(if (wp->m_nJumpTo >= 0 && wp->m_nJumpChance > 0 && wp->m_nJumpChance < 100) stabZeroLegs = -1)   // MIS-11: a random transition (RandomInt is 0..99, 0x100010b0) may leave the cycle
        if (wp->m_nJumpTo >= 0 && RandomInt(100) < wp->m_nJumpChance)
            next = wp->m_nJumpTo;
        else
            next = inst->m_nCurWaypoint + 1;
        inst->m_nCurWaypoint = next;
        if (next < inst->m_waypoints.size())
            inst->m_fHeading = inst->AngleTo(*inst->m_waypoints[next]);
    }
}
// A group moves with its leader (EvolveUnit moves all members).
// FUNCTION: MISSIONENGINE 0x10001a70
void CMissionEngine::EvolveGroup(CUnitGroup *group, double dt)
{
    if (group->m_pLeader)
        EvolveUnit(group->m_pLeader, dt);
}

// Random groups: after their entry time, every SpawnInterval minutes a spawn attempt succeeds
// with SpawnProbability percent; a new instance copies the group's position, speed, heading,
// waypoints and report settings, is scattered by RandStartRadius, and is evolved by the time
// since its attempt.  Past the exit time the group is deleted once its last instance is gone.
// FUNCTION: MISSIONENGINE 0x10001a90
void CMissionEngine::EvolveRandomGroup(CRandomUnitGroup *group, double dt)
{
    if (!group->m_bSpawned)
        return;
    for (int i = 0; i < group->m_instances.size(); i++) {
        long before = group->m_instances.size();
        EvolveRandomGroupInstance(group->m_instances[i], group, dt);
        MIS28_STEP_BACK(group->m_instances, before, i);   // MIS-28
    }
    if (group->m_nExitDate < m_nDate || (group->m_nExitDate == m_nDate && group->m_nExitTime < m_nTime))
    {
        if (group->m_instances.size() == 0)
        {
            if (m_pfnUnitRemoved)
                m_pfnUnitRemoved((CUnit *)group);
            m_pMission->DeleteRandomGroup(group);
        }
        return;
    }
    if (group->m_nEntryDate > m_nDate || (group->m_nEntryDate == m_nDate && group->m_nEntryTime > m_nTime))
        return;
    if (m_nDate == m_nPrevDate && m_nTime == m_nPrevTime)
        return;
    long minutes = MinutesBetweenDates(group->m_nEntryDate, group->m_nEntryTime, m_nDate, m_nTime);
    STAB_DO(if (group->m_nSpawnInterval == 0) group->m_nSpawnInterval = 1) long last = minutes / group->m_nSpawnInterval;   // MIS-01: as DoInitialEvolve (exact 0 only)
    if (last == group->m_nLastSpawn)
        return;
    for (long n = group->m_nLastSpawn + 1; n <= last; n++)
    {
        long start = group->m_nSpawnInterval * n;
        long roll = RandomInt(100);   // (one call: the hook only adjusts the roll)
        CAMPMOD_ROLL(group, n, roll)
        if (roll < group->m_nSpawnChance)
        {
            CRandomUnitGroupInst *inst = new(__FILE__, __LINE__) CRandomUnitGroupInst;
            inst->m_bSpawned = true;
            inst->m_fSpeed = group->m_fSpeed;
            inst->m_fHeading = group->m_fHeading;
            inst->m_dX = group->m_dX;
            inst->m_dZ = group->m_dZ;
            inst->m_fY = group->m_fY;
            inst->m_nReportInterval = group->m_nReportInterval;
            inst->m_nReportChance = group->m_nReportChance;
            inst->m_dReportTimer = group->m_nReportInterval * 60;
            inst->m_nSpawnIndex = n;
            inst->CopyWaypointsFromList(group);
            inst->SetWaypointsParent(inst);
            inst->RandomizeWithDistance(group->m_fRandomRadius);
            inst->UpdateRandomWaypoints();
            group->AddRandomInst(inst);
            EvolveRandomGroupInstance(inst, group, (minutes - start) * 60 + m_stCurrent.wSecond
                + m_stCurrent.wMilliseconds * 0.001);
        }
    }
    group->m_nLastSpawn = last;
}

// One step for every unit, group and random group of the mission.
// FUNCTION: MISSIONENGINE 0x10001cf0
void CMissionEngine::EvolveObjects(double dt)
{
    int i;
    long before;   // MIS-28: the list sizes before each step
    for (i = 0; i < m_pMission->m_units.size(); i++) {
        before = m_pMission->m_units.size();
        EvolveUnit(m_pMission->m_units[i], dt);
        MIS28_STEP_BACK(m_pMission->m_units, before, i);
    }
    for (i = 0; i < m_pMission->m_groups.size(); i++) {
        before = m_pMission->m_groups.size();
        EvolveGroup(m_pMission->m_groups[i], dt);
        MIS28_STEP_BACK(m_pMission->m_groups, before, i);
    }
    for (i = 0; i < m_pMission->m_randomGroups.size(); i++) {
        before = m_pMission->m_randomGroups.size();
        EvolveRandomGroup(m_pMission->m_randomGroups[i], dt);
        MIS28_STEP_BACK(m_pMission->m_randomGroups, before, i);
    }
}

// At mission start: randomises the start positions and waypoints, then fast-forwards every unit
// and group with EvolveFromEntryDate from its entry time to now.  A random group is replayed
// from as far back as its travel time to the last waypoint (21 days if unknown), clamped to its
// entry time, so that its instances are spread along the route as if it had been running.
// FUNCTION: MISSIONENGINE 0x10001db0
void CMissionEngine::DoInitialEvolve()
{
    int i;
    for (i = 0; i < m_pMission->m_units.size(); i++)
    {
        CUnit *unit = m_pMission->m_units[i];
        unit->UpdateRandomWaypoints();
        unit->RandomizeWithDistance(unit->m_fRandomRadius);
        if (unit->m_bEvolveFromEntryDate && InPeriod(unit->m_nEntryDate, unit->m_nEntryTime, unit->m_nExitDate, unit->m_nExitTime, m_nDate, m_nTime)) {
            long before = m_pMission->m_units.size();
            EvolveUnit(unit, MinutesBetweenDates(unit->m_nEntryDate, unit->m_nEntryTime, m_nDate, m_nTime) * 60);
            MIS28_STEP_BACK(m_pMission->m_units, before, i);   // MIS-28: removed at its last waypoint
        }
    }
    for (i = 0; i < m_pMission->m_groups.size(); i++)
    {
        CUnitGroup *group = m_pMission->m_groups[i];
        CUnit *unit = group->m_pLeader; STAB_DO(if (!unit) continue)   // MIS-08: a leaderless group is not evolved (EvolveGroup skips it too)
        unit->UpdateRandomWaypoints();
        unit->RandomizeWithDistance(unit->m_fRandomRadius);
        if (unit->m_bEvolveFromEntryDate && InPeriod(unit->m_nEntryDate, unit->m_nEntryTime, unit->m_nExitDate, unit->m_nExitTime, m_nDate, m_nTime))
        {
            long minutes = MinutesBetweenDates(unit->m_nEntryDate, unit->m_nEntryTime, m_nDate, m_nTime);
            long before = m_pMission->m_groups.size();
            EvolveGroup(group, minutes * 60);
            MIS28_STEP_BACK(m_pMission->m_groups, before, i);   // MIS-28
        }
    }
    for (i = 0; i < m_pMission->m_randomGroups.size(); i++)
    {
        CRandomUnitGroup *group = m_pMission->m_randomGroups[i];
        if (InPeriod(group->m_nEntryDate, group->m_nEntryTime, group->m_nExitDate, group->m_nExitTime, m_nDate, m_nTime))
        {
            double t = group->ComputeTravelTimeToLastWP(group, group->m_fSpeed);
            if (t < 0.0)
                t = kMaxTravelTime;
            SubstractMinutesFromDateAndTime(m_nDate, m_nTime, (long)(t * (1.0 / 60.0)), &m_nPrevDate, &m_nPrevTime);
            if (!InPeriod(group->m_nEntryDate, group->m_nEntryTime, group->m_nExitDate, group->m_nExitTime, m_nPrevDate, m_nPrevTime))
            {
                t = 0.0;
                m_nPrevDate = group->m_nEntryDate;
                m_nPrevTime = group->m_nEntryTime;
            }
            long minutes = MinutesBetweenDates(group->m_nEntryDate, group->m_nEntryTime, m_nPrevDate, m_nPrevTime);
            if (group->m_nSpawnInterval == 0)
                group->m_nSpawnInterval = 1;
            group->m_nLastSpawn = minutes / group->m_nSpawnInterval;
            EvolveRandomGroup(group, t);
        }
    }
    m_nPrevDate = m_nDate;
    m_nPrevTime = m_nTime;
}

// Binds the mission, sets the clock to its start date/time, does the initial evolve and the
// first side/unit-configuration update.  `seed` is the engine's private random sequence.
// FUNCTION: MISSIONENGINE 0x100020c0
void CMissionEngine::Init(CMission *mission, unsigned int seed)
{
    if (!mission)
        return;
    m_nSeed = seed;
    m_pMission = mission;
    m_stStart.wYear = (WORD)mission->m_nStartYear;
    m_stStart.wMonth = (WORD)mission->m_nStartMonth;
    m_stStart.wDay = (WORD)mission->m_nStartDay;
    m_stStart.wHour = (WORD)mission->m_nStartHour;
    m_stStart.wMinute = (WORD)mission->m_nStartMinute;
    m_stStart.wSecond = 0;
    m_stStart.wMilliseconds = 0;
    m_stStart.wDayOfWeek = 0;
    m_nStartDate = (mission->m_nStartYear * 100 + mission->m_nStartMonth) * 100 + mission->m_nStartDay;
    m_nStartTime = mission->m_nStartHour * 100 + mission->m_nStartMinute;
    m_dTime = 0.0;
    m_stCurrent = m_stStart;
    m_nPrevDate = m_nDate = m_nStartDate;
    m_fHours = 0.0f;
    m_nPrevTime = m_nTime = m_nStartTime;
    DoInitialEvolve();
    m_pMission->UpdateSides(m_nDate, true);
    m_pMission->UpdateUnitsConfiguration();
    CAMPMOD_INIT
}

// One step of dt game seconds, called by sh3.exe.  The engine runs on its own random sequence
// (m_nSeed swapped in and out of the global generator), so its decisions do not depend on how
// much the rest of the game draws.  Sides are updated when the date changes.
// FUNCTION: MISSIONENGINE 0x100021b0
void CMissionEngine::Evolve(float dt)
{
    unsigned int seed = Random32();
    RandomSeed(m_nSeed);
    AdvanceTime(dt);
    EvolveObjects(dt);
    if (m_nPrevDate != m_nDate)
        m_pMission->UpdateSides(m_nDate, true);
    CAMPMOD_EVOLVE(dt)
    m_nSeed = Random32();
    RandomSeed(seed);
}

// The compiler-generated copy constructor and operator= follow (exported with the class).
// FUNCTION: MISSIONENGINE 0x10002220
// ??0CMissionEngine@@QAE@ABV0@@Z
// FUNCTION: MISSIONENGINE 0x100022b0
// ??4CMissionEngine@@QAEAAV0@ABV0@@Z
