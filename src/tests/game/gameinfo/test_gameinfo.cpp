// Unit tests for the self-contained logic of gameinfo.cpp (the real TU, compiled as for
// matching, is linked in; engine imports are stubbed by run_tests.py).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gameinfo_decls.h"   // gameinfo.h and gameinfo.cpp's globals (g_AcademyResults, g_CampaignMode, g_crew); gameinfo.h no longer includes it

// The globals the tested functions read (g_AcademyResults, g_examPassed, g_CampaignMode, g_crew) are gameinfo.cpp's
// own since the TU took over its .bss (they were defined here while they belonged to other objects).

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

static CGameInfo *NewInfo()
{
    // The object is plain memory for the members tested here (no constructor run).
    return (CGameInfo *)calloc(1, sizeof(CGameInfo));
}

static void TestClassify(CGameInfo *gi)
{
    int out = 0;
    gi->Classify(3, 1, &out); CHECK(out == 2 * 3 + 0x4e);
    gi->Classify(3, 3, &out); CHECK(out == 2 * 3 + 0x4f);
    gi->Classify(3, 4, &out); CHECK(out == 0x53);
    gi->Classify(3, 9, &out); CHECK(out == 0x55);
}

static void TestHullMessage(CGameInfo *gi)
{
    int out = 0;
    gi->m_nTorpedoesRunning = 0;
    gi->m_nTorpedoesOnTarget = 5;
    gi->GetHullMessage(&out, 2, 1, 0);
    CHECK(out == 4 + 0x16);
    CHECK(gi->m_nTorpedoesOnTarget == 0 && gi->m_unreportedHits == 0 && gi->m_nTorpedoesOnTargetSeen == 0);
    gi->m_nTorpedoesRunning = 1;
    gi->m_nTorpedoesOnTarget = 7;
    gi->m_unreportedHits = 3;
    gi->GetHullMessage(&out, 1, 2, 0);
    CHECK(out == 2 + 2 + 0x16);
    CHECK(gi->m_unreportedHits == 2 && gi->m_nTorpedoesOnTargetSeen == 7);
    CHECK(!gi->HullChanged());
    gi->m_nTorpedoesOnTarget = 8;
    CHECK(gi->HullChanged() && gi->m_nTorpedoesOnTargetSeen == 8);
}

static void TestPopEarliest(CGameInfo *gi)
{
    static SPatrol patrol;
    SPatrol *patrols = &patrol;
    gi->m_patrols[0] = patrols;
    patrol.m_nSaves = 3;
    long dates[3] = { 19400105, 19400101, 19400101 };
    long times[3] = { 100, 1200, 800 };
    CHECK(gi->PopEarliest(0, 0, dates, times) == 2);
    CHECK(dates[2] == 29990101 && times[2] == 2400);
    CHECK(gi->PopEarliest(0, 0, dates, times) == 1);
    CHECK(gi->PopEarliest(0, 0, dates, times) == 0);
    CHECK(gi->PopEarliest(0, 0, dates, times) == 3);    // all consumed: count
}

static void TestExamGrade(CGameInfo *gi)
{
    for (int i = 0; i < 5; i++) {
        gi->m_examLimits[i][0] = 10.0f;
        gi->m_examLimits[i][1] = 20.0f;
        gi->m_examLimits[i][2] = 30.0f;
    }
    g_AcademyResults[0] = 5.0f;  CHECK(gi->GetExamGrade(0) == 1);
    g_AcademyResults[1] = 15.0f; CHECK(gi->GetExamGrade(1) == 2);
    g_AcademyResults[2] = 25.0f; CHECK(gi->GetExamGrade(2) == 3);
    g_AcademyResults[3] = 30.0f; CHECK(gi->GetExamGrade(3) == 4);
}

static void TestCrewSlots(CGameInfo *gi)
{
    for (int i = 0; i < 40; i++)
        g_crew[i].id = -1;
    CHECK(!gi->IsCrewSlotFilled(0));
    g_crew[2].id = 7;
    g_crew[2].m_healthStatus = 1;
    CHECK(gi->IsCrewSlotFilled(0));
    g_crew[2].m_healthStatus = 2;
    CHECK(!gi->IsCrewSlotFilled(0));
    g_crew[29].id = 1;
    CHECK(gi->IsCrewSlotFilled(3));     // slot table { 2, 3, 4, 29, 28, 0 }
}

static void TestFindMedal(CGameInfo *gi)
{
    g_CampaignMode = 1;
    gi->m_comps[1][4].m_count = 3;
    gi->m_comps[1][4].m_slots[2] = 1234;
    int group = -1, idx = -1;
    gi->FindMedal(1234, &group, &idx);
    CHECK(group == 4 && idx == 2);
    group = idx = -1;
    gi->FindMedal(999, &group, &idx);
    CHECK(group == -1 && idx == -1);
}

int main()
{
    CGameInfo *gi = NewInfo();
    TestClassify(gi);
    TestHullMessage(gi);
    TestPopEarliest(gi);
    TestExamGrade(gi);
    TestCrewSlots(gi);
    TestFindMedal(gi);
    free(gi);
    printf(g_fail ? "%d FAILED\n" : "all gameinfo tests passed\n", g_fail);
    return g_fail ? 1 : 0;
}
