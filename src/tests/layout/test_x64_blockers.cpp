// test_x64_blockers.cpp -- TEST_PLAN.md T5: the first known x64 blocker, SH3Sim's torpedo system keeping pointers and
// torpedo types in int fields (docs/cleanup/CLEANUP_WORKPLAN.md section 6 item 13; SH3Sim/SubTorpedoSys.cpp,
// Sim/SubTorpedoSys.h), fixed with typed members.  Built by layout/run_tests.py for x86 (VC7.1 and VS2022) and, with
// --vs2022, for x64: every build must pass.
//
// What is checked:
//   1. the types: the tube's door flag pointer, compartment and next torpedo type, the bank's tube being loaded and
//      the storage places, the reserve's types and the eject effect are pointers of their own type (were int
//      fields / int * reads: m_n04[1], m_n20[0..1], m_nLoadingTube, (int *)m_p4, m_nEjectEffect);
//   2. x86: every offset and size is 1.4b's (STorpTube 0x38, STorpBank 0x20, STorpPair 0xc, wpn_SubTorpedoSys 0x14c;
//      the code's raw offsets, the .sim properties' and sh3.exe's readers depend on them); x64: no field overlaps
//      the next one, and the dword views (m_nOpenWord, m_anPosBits, m_anLoadBits: zeroed, saved and compared as ints) overlay the
//      fields they stand for;
//   3. a pointer stored the way the code stores it comes back whole: LoadTube's m_pNext, Reload's m_pLoadingTube,
//      SimTubeStore's place, with a pointer above 4 GB on x64 (VirtualAlloc MEM_TOP_DOWN);
//   4. a torpedo type kept in a pointer field (the .sim's "torpedo" property writes 4 bytes at the start of the tube's
//      m_pTorpedo and of each storage place; the port page writes the places with TorpTypeSlot): TorpTypeOf reads
//      it back, -1..10, also when only the low 32 bits were written over other bytes.
#if defined(_WIN64)     // the headers' x86 layout assertions (the x64 layout is LAYOUT_TABLE.tsv's)
#define ENG_STATIC_ASSERT(c)
#define ENG_ASSERT_SIZE(t, n)
#define ENG_ASSERT_OFFSET(t, m, n)
#endif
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
    return VirtualAlloc(0, 0x10000, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
#else
    static char block[64];
    return block;
#endif
}

template <class T> static int IsType(T, T) { return 1; }

static void TestTypes()
{
    STorpTube *t = 0;           // (only in sizeof: unevaluated)
    STorpBank *b = 0;
    STorpPair *p = 0;
    wpn_SubTorpedoSys *w = 0;
    bool *pb = 0;
    CSimAttached *room = 0;
    amun_Torpedo *type = 0;
    amun_Torpedo **slots = 0;
    STorpTube *tube = 0;
    float *prog = 0;
    sObject *fx = 0;
    // (deduction of T from both arguments fails to compile when the member is of another type)
    CHECK(sizeof(IsType(t->m_pBlocked, pb)) == sizeof(int));
    CHECK(sizeof(IsType(t->m_pRoom, room)) == sizeof(int));
    CHECK(sizeof(IsType(t->m_pNext, type)) == sizeof(int));
    CHECK(sizeof(IsType(b->m_ppSlots, slots)) == sizeof(int));
    CHECK(sizeof(IsType(b->m_pLoadingTube, tube)) == sizeof(int));
    CHECK(sizeof(IsType(p->m_ppTypes, slots)) == sizeof(int));
    CHECK(sizeof(IsType(p->m_pfProgress, prog)) == sizeof(int));
    CHECK(sizeof(IsType(w->m_pEjectEffect, fx)) == sizeof(int));
    CHECK(sizeof(t->m_pNext) == sizeof(void *) && sizeof(b->m_pLoadingTube) == sizeof(void *));
    CHECK(sizeof(b->m_ppSlots[0]) == sizeof(void *));               // a storage place holds a pointer
}

static void TestLayout()
{
#if !defined(_WIN64)
    // x86: 1.4b's layout
    CHECK(sizeof(STorpTube) == 0x38);
    CHECK(offsetof(STorpTube, m_nOpenWord) == 0x04 && offsetof(STorpTube, m_bOpen) == 0x04);
    CHECK(offsetof(STorpTube, m_pBlocked) == 0x08);
    CHECK(offsetof(STorpTube, m_vPos) == 0x0c && offsetof(STorpTube, m_anPosBits) == 0x0c);
    CHECK(offsetof(STorpTube, m_pDoor) == 0x18 && offsetof(STorpTube, m_pExtDoor) == 0x1c);
    CHECK(offsetof(STorpTube, m_pRoom) == 0x20);
    CHECK(offsetof(STorpTube, m_pNext) == 0x24);
    CHECK(offsetof(STorpTube, m_fLoad) == 0x28 && offsetof(STorpTube, m_anLoadBits) == 0x28);
    CHECK(offsetof(STorpTube, m_bLoading) == 0x2c);
    CHECK(offsetof(STorpTube, m_fLaunch) == 0x30 && offsetof(STorpTube, m_fGyro) == 0x34);
    CHECK(sizeof(STorpBank) == 0x20 && offsetof(STorpBank, m_ppSlots) == 0x04 && offsetof(STorpBank, m_pCrew) == 0x10);
    CHECK(offsetof(STorpBank, m_pLoadingTube) == 0x18 && offsetof(STorpBank, m_fLaunchWait) == 0x1c);
    CHECK(sizeof(STorpPair) == 0x0c && offsetof(STorpPair, m_ppTypes) == 0x04 && offsetof(STorpPair, m_pfProgress) == 0x08);
    CHECK(sizeof(wpn_SubTorpedoSys) == 0x14c);
    CHECK(offsetof(wpn_SubTorpedoSys, m_pTubes) == 0xac && offsetof(wpn_SubTorpedoSys, m_Banks) == 0xb4);
    CHECK(offsetof(wpn_SubTorpedoSys, m_Pairs) == 0xf4 && offsetof(wpn_SubTorpedoSys, m_pEjectEffect) == 0x13c);
    CHECK(offsetof(wpn_SubTorpedoSys, m_nPending) == 0x148);
#endif
    // any target: fields in order, none overlapping the next
    CHECK(offsetof(STorpTube, m_bOpen) >= sizeof(void *));
    CHECK(offsetof(STorpTube, m_pBlocked) >= offsetof(STorpTube, m_bOpen) + 4);
    CHECK(offsetof(STorpTube, m_vPos) >= offsetof(STorpTube, m_pBlocked) + sizeof(bool *));
    CHECK(offsetof(STorpTube, m_pDoor) >= offsetof(STorpTube, m_vPos) + 3 * sizeof(float));
    CHECK(offsetof(STorpTube, m_pRoom) >= offsetof(STorpTube, m_pExtDoor) + sizeof(char *));
    CHECK(offsetof(STorpTube, m_pNext) >= offsetof(STorpTube, m_pRoom) + sizeof(void *));
    CHECK(offsetof(STorpTube, m_fLoad) >= offsetof(STorpTube, m_pNext) + sizeof(void *));
    CHECK(offsetof(STorpBank, m_pLoadingTube) >= offsetof(STorpBank, m_pDamage) + sizeof(float *));
    CHECK(offsetof(STorpBank, m_fLaunchWait) >= offsetof(STorpBank, m_pLoadingTube) + sizeof(STorpTube *));
    // the dword views: m_nOpenWord = the door flag's dword, m_anPosBits[0..2] = m_vPos, m_anLoadBits[0..3] = m_fLoad, m_bLoading's
    // dword, m_fLaunch, m_fGyro (Init zeroes them, SerializeState saves them, Launch compares m_anLoadBits[2] with 1.0f)
    CHECK(offsetof(STorpTube, m_nOpenWord) == offsetof(STorpTube, m_bOpen));
    CHECK(offsetof(STorpTube, m_anPosBits) == offsetof(STorpTube, m_vPos));
    CHECK(offsetof(STorpTube, m_anLoadBits) + 0 * sizeof(int) == offsetof(STorpTube, m_fLoad));
    CHECK(offsetof(STorpTube, m_anLoadBits) + 1 * sizeof(int) == offsetof(STorpTube, m_bLoading));
    CHECK(offsetof(STorpTube, m_anLoadBits) + 2 * sizeof(int) == offsetof(STorpTube, m_fLaunch));
    CHECK(offsetof(STorpTube, m_anLoadBits) + 3 * sizeof(int) == offsetof(STorpTube, m_fGyro));
    STorpTube t;
    memset(&t, 0, sizeof t);
    t.m_fLaunch = 1.0f;
    CHECK(t.m_anLoadBits[2] == 0x3F800000);                // Launch: `m_anLoadBits[2] == 0x3F800000` is m_fLaunch == 1.0f
    t.m_anPosBits[2] = 0x40000000;
    CHECK(t.m_vPos[2] == 2.0f);
}

static void TestPointers()
{
    void *ptrs[3] = { HighPointer(), (void *)&g_fail, malloc(16) };
    for (int k = 0; k < 3; k++) {
        STorpTube tube;
        memset(&tube, 0, sizeof tube);
        amun_Torpedo *type = (amun_Torpedo *)ptrs[k];
        tube.m_pNext = type;                                    // LoadTube 0x10012830
        CHECK(tube.m_pNext == type);
        CHECK(tube.m_pRoom == 0 && tube.m_fLoad == 0);           // nothing spilled into the neighbours
        STorpBank bank;
        memset(&bank, 0, sizeof bank);
        bank.m_pLoadingTube = &tube;                             // Reload
        CHECK(bank.m_pLoadingTube == &tube && bank.m_fLaunchWait == 0 && bank.m_pDamage == 0);
        amun_Torpedo *slots[4] = { 0, 0, 0, 0 };
        bank.m_ppSlots = slots;
        bank.m_ppSlots[1] = tube.m_pNext;                        // SimTubeStore
        CHECK(slots[1] == type);
        CHECK(slots[0] == 0 && slots[2] == 0);
    }
    free(ptrs[2]);
}

static void TestTypeInPointer()
{
    for (int type = -1; type <= 10; type++) {
        // the port page: TorpTypeSlot into the place, Init: TorpTypeOf
        amun_Torpedo *slot = TorpTypeSlot(type);
        CHECK(TorpTypeOf(slot) == type);
        // the .sim's property: 4 bytes at the start of a field that held other bytes
        STorpTube t;
        memset(&t, 0xcc, sizeof t);
        *(int *)&t.m_pTorpedo = type;
        CHECK(TorpTypeOf(t.m_pTorpedo) == type);
        amun_Torpedo *places[3];
        memset(places, 0xcc, sizeof places);
        *(int *)&places[1] = type;                                // the storage list's element: sizeof(amun_Torpedo *)
        CHECK(TorpTypeOf(places[1]) == type);
        CHECK(*(int *)&places[0] == (int)0xcccccccc && *(int *)&places[2] == (int)0xcccccccc);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    TestTypes();
    TestLayout();
    TestPointers();
    TestTypeInPointer();
    printf("test_x64_blockers (SubTorpedoSys typed pointer fields, %s): %d check(s) failed\n",
           sizeof(void *) == 8 ? "x64" : "x86", g_fail);
    return g_fail ? 1 : 0;
}
