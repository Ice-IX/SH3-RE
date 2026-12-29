// Unit tests for the torpedo list logic of GameInfoSensor.cpp (CGameInfoTorpedo::Insert,
// Unlink, GetTargetRange).  Objects are raw zeroed memory: the tested members only touch
// fields, so no engine constructor runs.  Built by run_tests.py with the original toolchain.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "GameInfoSensor_decls.h"     // amun_Torpedo, STorpedoTarget (Sim/Amun.h, as GameInfoSensor.cpp)
#include "GameInfoSensor.h"

static int s_failed, s_run;
#define CHECK(cond)                                                          \
    do {                                                                     \
        s_run++;                                                             \
        if (!(cond)) {                                                       \
            s_failed++;                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

static STorpedoTarget s_valid = { 0, { 0x1234, 0x5678 } };   // the target block: both id words set (unsigned ids since fd417819)

static CGameInfoTorpedo *MakeTorpedo(float range, float time, bool hasTarget)
{
    CGameInfoTorpedo *t = (CGameInfoTorpedo *)calloc(1, sizeof(CGameInfoTorpedo));
    if (hasTarget)
    {
        // the target torpedo (amun_Torpedo): only the fields TargetRange reads, at their offsets (x86 +0xA0 / +0xF8)
        char *u = (char *)calloc(1, sizeof(amun_Torpedo));
        *(STorpedoTarget **)(u + offsetof(amun_Torpedo, m_pTargetInfo)) = &s_valid;      // the target block
        *(float *)(u + offsetof(amun_Torpedo, m_fRunTimeLeft)) = range;           // the range to the target
        t->target = u;
    }
    t->m_time = time;
    return t;
}

static int Count()
{
    int n = 0;
    for (CGameInfoTorpedo *t = CGameInfoTorpedo::s_head; t; t = t->m_next)
        n++;
    return n;
}

static void TestRange()
{
    CGameInfoTorpedo *a = MakeTorpedo(5.0f, 0, true);
    CGameInfoTorpedo *b = MakeTorpedo(0, 0, false);
    CHECK(a->GetTargetRange() == 5.0f);
    CHECK(b->GetTargetRange() == 0.0f);
    a->m_time = 2.5f;
    CHECK(a->GetTime() == 2.5f);
}

static void TestInsertUnlink()
{
    CGameInfoTorpedo::s_head = 0;
    CGameInfoTorpedo *far1 = MakeTorpedo(300.0f, 1, true);
    CGameInfoTorpedo *near1 = MakeTorpedo(100.0f, 1, true);
    CGameInfoTorpedo *none1 = MakeTorpedo(0, 5.0f, false);
    CGameInfoTorpedo *none2 = MakeTorpedo(0, 2.0f, false);
    far1->Insert();
    near1->Insert();
    none1->Insert();
    none2->Insert();
    // ranged torpedoes ascending by range first, then unranged ones by running time
    CHECK(Count() == 4);
    CHECK(CGameInfoTorpedo::s_head == near1);
    CHECK(near1->m_next == far1);
    CHECK(far1->m_next == none2);
    CHECK(none2->m_next == none1);
    CHECK(none1->m_next == 0);

    CGameInfoTorpedo::s_current = far1;
    far1->Unlink();
    CHECK(CGameInfoTorpedo::s_current == 0);
    CHECK(Count() == 3);
    CHECK(near1->m_next == none2);
    near1->Unlink();
    CHECK(CGameInfoTorpedo::s_head == none2);
    near1->Unlink();                // not in the list: no change
    CHECK(Count() == 2);
}

int main()
{
    TestRange();
    TestInsertUnlink();
    printf("%d/%d checks passed\n", s_run - s_failed, s_run);
    return s_failed ? 1 : 0;
}
