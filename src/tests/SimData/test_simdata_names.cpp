// Unit test for SimData/UnitNames.cpp (SimData.dll 0x1000b8d0-0x1000ce6f): name hashing in
// sNameInfo, the plain CUnitNamesList, the multimap based CUnitNamesMap and the "<Display>#<n>"
// name generator of CUsedNamesMap.  EngAlloc/EngFree are faked; Sides.cpp supplies
// HashCountryName and Mission.cpp the out-of-line CUsedNamesMap ctor/dtor.  The class roster is a zeroed block (its constructor lives in another TU).
#include "../../silenthunter_root/silenthunter3/src/SimData/StdAfx.h"

extern "C" {
static void *FakeEngAlloc(unsigned int size, const char *, int) { return calloc(1, size); }
static void FakeEngFree(void *p) { free(p); }
void *fake_EngAlloc = (void *)FakeEngAlloc;
void *fake_EngFree = (void *)FakeEngFree;
void *fake_unused = 0;
}

static long Hash(const char *s)
{
    long h = 0;
    while (*s)
        h = h * 33 + *s++;
    return h;
}

static int TestInfo()
{
    int fails = 0;
    sNameInfo a;
    if (a.m_szName || a.m_eType != (EUnitType)-1 || a.m_nHash) fails++;
    sNameInfo b("U-47", "Type VIIB", 0, (EUnitType)100, 0);
    if (strcmp(b.m_szName, "U-47") || strcmp(b.m_szClass, "Type VIIB")) fails++;
    if (b.m_nHash != Hash("U-47") || b.m_nClassHash != Hash("Type VIIB")) fails++;
    return fails;
}

static int TestList()
{
    int fails = 0;
    CUnitNamesList list;
    list.AddUnit("Alpha", "C1", 0, (EUnitType)1, 0);
    list.AddUnit("Beta", "C1", 0, (EUnitType)1, 0);
    if (list.m_names.size() != 2 || !list.IsUnitInList("Beta") || list.IsUnitInList("Gamma")) fails++;
    list.RemoveUnit("Alpha");
    if (list.m_names.size() != 1 || list.IsUnitInList("Alpha")) fails++;
    list.Clear();
    if (list.m_names.size() != 0) fails++;
    return fails;
}

static int TestMap()
{
    int fails = 0;
    char *mem = (char *)calloc(1, sizeof(CClassRoster));
    CClassRoster *roster = (CClassRoster *)mem;
    roster->m_szClassName = "Flower";
    roster->m_eType = 3;
    roster->m_nAppearanceDate = 19400101;
    roster->m_nDisappearanceDate = 19451231;
    roster->m_szDisplayName = "K";

    CUsedNamesMap names;
    names.AddUnit("K#1", "Flower", roster, (EUnitType)3, 0);
    names.AddUnit("K#4", "Flower", roster, (EUnitType)3, 0);
    names.AddUnit("K#9", "Other", roster, (EUnitType)3, 0);     // other class: ignored
    names.AddUnit("K#7", "Flower", roster, (EUnitType)5, 0);    // other type: ignored
    if (!names.IsUnitInList("K#4") || names.IsUnitInList("K#2")) fails++;
    char *next = names.GetNextAvailableName(roster, 19420101);
    if (!next || strcmp(next, "K#5")) fails++;
    if (names.GetNextAvailableName(roster, 19390101)) fails++;   // before the class exists
    if (!names.NamesAvailable(roster, 19451231) || names.NamesAvailable(roster, 19460101)) fails++;
    names.RemoveUnit("K#4");
    if (names.IsUnitInList("K#4")) fails++;
    next = names.GetNextAvailableName(roster, 19420101);
    if (!next || strcmp(next, "K#2")) fails++;
    names.Clear();
    if (names.IsUnitInList("K#1")) fails++;
    free(mem);
    return fails;
}

int test_simdata_names()
{
    return TestInfo() + TestList() + TestMap();
}
