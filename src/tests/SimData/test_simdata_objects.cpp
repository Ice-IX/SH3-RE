// Unit test for the self-contained logic of SimData/MissionObjects.cpp and SimData/Sides.cpp
// (SimData.dll 0x10001000-0x100054af): coordinate normalisation and distances, the waypoint
// list (insert, jump-to fix-ups, travel time) and the default-side lookup.  EngAlloc/EngFree are
// faked below; every other import is only referenced and bound to fake_unused by run_tests.py,
// so the test avoids the destructors and the ini-file code that would call them.
#include "../../silenthunter_root/silenthunter3/src/SimData/StdAfx.h"

extern "C" {
static int s_allocs, s_frees;
static void *FakeEngAlloc(unsigned int size, const char *, int) { s_allocs++; return calloc(1, size); }
static void FakeEngFree(void *p) { if (p) s_frees++; free(p); }
void *fake_EngAlloc = (void *)FakeEngAlloc;
void *fake_EngFree = (void *)FakeEngFree;
void *fake_unused = 0;
}

int HashCountryName(char *s);

static bool Near(double a, double b) { return fabs(a - b) < 1e-6 * (fabs(b) + 1.0); }

static int TestCoords()
{
    int fails = 0;
    CEarthCoords c(21600001.0, -10800001.0, 0.0f);
    c.NormalizeCoords();
    if (!Near(c.m_dX, -21599999.0) || !Near(c.m_dZ, 10799999.0)) fails++;
    // x lands exactly on the limit (kept), z crosses it and wraps
    c.OffsetWithMeters(-1.0, 2.0, 5.0f);
    if (!Near(c.m_dX, -21600000.0) || !Near(c.m_dZ, -10799999.0)) fails++;
    if (c.m_fY != 5.0f) fails++;

    CEarthCoords a(0.0, 0.0, 0.0f), b(3.0, 4.0, 12.0f);
    if (!Near(a.DistanceTo(b), 13.0) || !Near(b.DistanceTo(a), 13.0)) fails++;
    return fails;
}

static int TestWaypoints()
{
    int fails = 0;
    CWaypointList *list = new CWaypointList;   // not deleted: ~CWaypointList calls an import
    CWaypoint *w1 = list->AddWaypoint(1000.0, 0.0, 0.0f, 99, 0);
    CWaypoint *w2 = list->AddWaypoint(1000.0, 2000.0, 0.0f, 99, 0);
    if (list->m_waypoints.size() != 2 || list->m_waypoints[0] != w1 || list->m_waypoints[1] != w2) fails++;
    if (list->GetWaypointIndex(w2) != 1 || list->GetWaypointIndex(0) != -1) fails++;

    // Leg speeds: the first leg uses the given speed, later legs the previous waypoint's.
    w1->m_fSpeed = 5.0f;
    CMapPos from(0.0, 0.0, 0.0f);
    double t = list->ComputeTravelTimeToLastWP(&from, 10.0f);
    double expect = 1000.0 / (10.0f * 0.51499933f) + 2000.0 / (5.0f * 0.51499933f);
    if (!Near(t, expect)) fails++;
    if (list->ComputeTravelTimeToLastWP(&from, 0.0f) != -1.0) fails++;
    w1->m_fSpeed = 0.0f;
    if (list->ComputeTravelTimeToLastWP(&from, 10.0f) != -1.0) fails++;

    // Inserting in front shifts the jump targets at or after the index.
    w2->m_nJumpTo = 0;
    CWaypoint *w0 = list->AddWaypoint(0.0, 0.0, 0.0f, 0, 0);
    if (list->m_waypoints[0] != w0 || w2->m_nJumpTo != 1 || w1->m_nJumpTo != -1) fails++;
    // Deleting a waypoint clears the jumps to it and shifts the later ones down.
    w0->m_nJumpTo = 2;
    w2->m_nJumpTo = 1;
    list->DeleteWaypoint(w1);   // index 1 (the waypoint object itself is not freed)
    if (list->m_waypoints.size() != 2 || w2->m_nJumpTo != -1 || w0->m_nJumpTo != 1) fails++;

    list->SetWaypointsSpeed(7.0f);
    if (w0->m_fSpeed != 7.0f || w2->m_fSpeed != 7.0f) fails++;
    return fails;
}

static int TestSides()
{
    int fails = 0;
    if (HashCountryName("") != 0 || HashCountryName("ab") != 97 * 33 + 98) fails++;

    CDefaultSideList *sides = new CDefaultSideList;   // not deleted (see above)
    CDefSideEntry *e = new CDefSideEntry;
    if (e->m_nStartDate != 19380101 || e->m_nEndDate != 19451231 || e->m_szCountry) fails++;
    e->m_szCountry = "Italy";
    e->m_nHash = HashCountryName(e->m_szCountry);
    e->m_nSide = 2;
    e->m_nStartDate = 19400610;
    e->m_nEndDate = 19430908;
    sides->m_entries.push_back(e);
    if (sides->GetCountryDefSide("Italy", 19410101) != 2) fails++;
    if (sides->GetCountryDefSide("Italy", 19400609) != 0) fails++;    // before StartDate
    if (sides->GetCountryDefSide("Italy", 19430908) != 2) fails++;    // EndDate inclusive
    if (sides->GetCountryDefSide("Italia", 19410101) != 0) fails++;

    sides->m_dates.push_back(19430908);
    if (!sides->SideChangedDate(19430908) || sides->SideChangedDate(19400610)) fails++;
    return fails;
}

int test_simdata_objects()
{
    return TestCoords() + TestWaypoints() + TestSides();
}
