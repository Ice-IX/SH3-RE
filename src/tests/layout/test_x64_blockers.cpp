// test_x64_blockers.cpp -- TEST_PLAN.md T5: the first known x64 blocker, SH3Sim's torpedo system keeping pointers and
// torpedo types in int fields (docs/cleanup/CLEANUP_WORKPLAN.md section 6 item 13; SH3Sim/SubTorpedoSys.cpp,
// Sim/SubTorpedoSys.h).  Built by layout/run_tests.py for x86 (VC7.1 or VS2022: must pass) and, with --vs2022, for x64
// (informational until stage 3c fixes the blocker; it is not a run_all failure).
//
// What must hold on any architecture (the tests below):
//   1. STorpTube: the named members overlay the int arrays the copy constructor, the save (CSimSubTorpedoNet::
//      Serialize, SubTorpedoSys.cpp ~989-1005) and the loader use: m_pBlocked is m_n04[1], m_pRoom is m_n20[0],
//      m_pNext is m_n20[1] (the code writes one and reads the other);
//   2. a pointer stored the way the code stores it survives the field: LoadTube `t->m_n20[1] = (int)type;` (0x10012830)
//      read back as t->m_pNext; Reload `m_Banks[side].m_nLoadingTube = (int)t;` read back as (STorpTube *)
//      m_nLoadingTube (SubTorpedoSys.cpp ~668-673); SimTubeStore `a[j] = t->m_n20[1]` into the bank's storage
//      read as `int *` but owned as amun_Torpedo ** (m_ppSlots);
//   3. so on x64 the pointer must not be cut: the test uses a pointer above 4 GB there (VirtualAlloc MEM_TOP_DOWN).
// On x86 all three hold today.  On x64, today's code fails 1 (the union of int[5] with a bool and a pointer moves the
// pointer to +0x08 only by chance of alignment: m_n04[1] is +0x08, a pointer at +0x08 is 8 bytes and overlaps m_n04[2])
// and 2 (a 64-bit pointer through an int).  The fix (stage 3c, not here): typed members.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "Sim/SubTorpedoSys.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// a pointer value as the game would have one: heap on x86; on x64 also an address above 4 GB
static void *HighPointer()
{
#if defined(_WIN64)
    void *p = VirtualAlloc(0, 0x10000, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
    return p;
#else
    static char block[64];
    return block;
#endif
}

static void TestOverlay()
{
    CHECK(offsetof(STorpTube, m_pBlocked) == offsetof(STorpTube, m_n04) + 1 * sizeof(int));
    CHECK(offsetof(STorpTube, m_vPos) == offsetof(STorpTube, m_n04) + 2 * sizeof(int));
    CHECK(offsetof(STorpTube, m_pRoom) == offsetof(STorpTube, m_n20) + 0 * sizeof(int));
    CHECK(offsetof(STorpTube, m_pNext) == offsetof(STorpTube, m_n20) + 1 * sizeof(int));
    CHECK(offsetof(STorpTube, m_fLoad) == offsetof(STorpTube, m_n20) + 2 * sizeof(int));
    CHECK(offsetof(STorpTube, m_fLaunch) == offsetof(STorpTube, m_n20) + 4 * sizeof(int));
    CHECK(sizeof(((STorpTube *)0)->m_pNext) == sizeof(int));              // a torpedo type fits the int it is kept in
    CHECK(sizeof(((STorpBank *)0)->m_ppSlots[0]) == sizeof(int));         // the storage read as int *
}

static void TestPointerThroughInt()
{
    void *ptrs[3] = { HighPointer(), (void *)&g_fail, malloc(16) };
    for (int k = 0; k < 3; k++) {
        STorpTube tube;
        memset(&tube, 0, sizeof tube);
        amun_Torpedo *type = (amun_Torpedo *)ptrs[k];
        tube.m_n20[1] = (int)(intptr_t)type;                    // LoadTube 0x10012830 (SubTorpedoSys.cpp:377)
        CHECK(tube.m_pNext == type);
        STorpBank bank;
        memset(&bank, 0, sizeof bank);
        bank.m_nLoadingTube = (int)(intptr_t)&tube;            // Reload (SubTorpedoSys.cpp:668)
        CHECK((STorpTube *)(intptr_t)bank.m_nLoadingTube == &tube);
        amun_Torpedo *slots[4] = { 0, 0, 0, 0 };
        bank.m_ppSlots = slots;
        int *a = (int *)bank.m_ppSlots;                         // SimTubeStore: the storage as int *
        a[1] = tube.m_n20[1];
        CHECK(bank.m_ppSlots[1] == type);
        CHECK(bank.m_ppSlots[0] == 0 && bank.m_ppSlots[2] == 0);   // the int store did not spill into a neighbour
    }
    free(ptrs[2]);
}

int main(int argc, char **argv)
{
    bool x64 = argc > 1 && !strcmp(argv[1], "--x64");
    TestOverlay();
    TestPointerThroughInt();
    printf("test_x64_blockers (SubTorpedoSys pointer-in-int fields, %s): %d check(s) failed%s\n",
           sizeof(void *) == 8 ? "x64" : "x86", g_fail,
           x64 && g_fail ? " -- the x64 blocker is still present (stage 3c)" : "");
    return g_fail ? 1 : 0;
}
