// Unit test for the self-contained logic of SimData/Platforms.cpp and SimData/RandomUnits.cpp
// (SimData.dll 0x1000d5a0-0x1001168f, SIMDATA-B): the unit-type helpers of SimExternalData.h,
// the platform lookups (equipment/sensor by node and date, air group by date, platform by name
// hash) and the average unit count of a random group.  Objects whose constructors live in other
// TUs are built from zeroed memory; every import except EngAlloc/EngFree is only referenced.
#include "../../silenthunter_root/silenthunter3/src/SimData/StdAfx.h"
// The DLL view of SimData.h no longer pulls in SimExternalData.h (every SimData TU includes it
// after StdAfx.h, docs/simdata.md): HashName/IsAirType/... come from here.
#include "../../silenthunter_root/silenthunter3/src/SimData/SimExternalData.h"

extern "C" {
static void *FakeEngAlloc(unsigned int size, const char *, int) { return calloc(1, size); }
static void FakeEngFree(void *p) { free(p); }
void *fake_EngAlloc = (void *)FakeEngAlloc;
void *fake_EngFree = (void *)FakeEngFree;
void *fake_unused = 0;
}

template <class T> static T *Raw() { return (T *)calloc(1, sizeof(T)); }

static int TestTypeHelpers()
{
    int fails = 0;
    if (GetTypeCategory(0) != 0 || GetTypeCategory(13) != 0) fails++;
    if (GetTypeCategory(100) != 1 || GetTypeCategory(104) != 1) fails++;
    if (GetTypeCategory(105) != 6) fails++;          // range end of the submarines
    if (GetTypeCategory(200) != 2 || GetTypeCategory(300) != 3 || GetTypeCategory(408) != 4) fails++;
    if (GetTypeCategory(14) != 5 || GetTypeCategory(-1) != 5) fails++;
    if (!IsRangeEndType(203) || IsRangeEndType(204)) fails++;
    if (HashName("") != 0 || HashName("A") != 'A' || HashName("AB") != 'A' * 33 + 'B') fails++;
    return fails;
}

static int TestPlatform()
{
    int fails = 0;
    CPlatform *p = new CPlatform;   // ctor: TVectors through the fake EngAlloc
    CEquipment *e1 = Raw<CEquipment>(), *e2 = Raw<CEquipment>();
    e1->m_szNodeName = "GUN01"; e1->m_nStartDate = 19390101; e1->m_nEndDate = 19411231;
    e2->m_szNodeName = "GUN02"; e2->m_nStartDate = 19390101; e2->m_nEndDate = 19451231; e2->m_szLoadout = "AA";
    p->m_equipment.push_back(e1);
    p->m_equipment.push_back(e2);
    // node match uses only the first 3 characters; a loadout must match exactly
    if (p->GetEquipment("GUNxx", 19400101, 0) != e1) fails++;
    if (p->GetEquipment("GUN", 19420101, 0) != 0) fails++;          // e1 expired, e2 needs a loadout
    if (p->GetEquipment("GUN", 19420101, "AA") != e2) fails++;
    if (p->GetEquipment("GUN", 19420101, "AB") != 0) fails++;

    CSensorCfg *s = Raw<CSensorCfg>();
    s->m_szNodeName = "RAD"; s->m_nStartDate = 19400101; s->m_nEndDate = 19451231;
    p->m_sensors.push_back(s);
    if (p->GetSensor("RADAR", 19400101) != s || p->GetSensor("RADAR", 19391231) != 0) fails++;

    CSea *sea = new CSea;
    CAirGroup *g = Raw<CAirGroup>();
    g->m_nStartDate = 19400101; g->m_nEndDate = 19401231;
    sea->m_airGroups.push_back(g);
    if (sea->GetAirGroup(19400601) != g || sea->GetAirGroup(19410101) != 0) fails++;

    CPlatformsLibrary *lib = new CPlatformsLibrary;
    p->m_szClassName = "KDD";
    p->m_nNameHash = HashName(p->m_szClassName);
    p->m_eType = 2;
    lib->m_sea.push_back((void *&)p);
    if (lib->SeekPlatform("KDD", &lib->m_sea) != p || lib->SeekPlatform("KDE", &lib->m_sea) != 0) fails++;
    if (lib->FindPlatform("KDD", (EUnitType)2) != p || lib->FindPlatform("KDD", (EUnitType)3) != 0) fails++;
    if (lib->FindPlatformByName("KDD") != p) fails++;
    return fails;
}

static int TestRandomGroup()
{
    int fails = 0;
    CRandomUnitGroup *grp = Raw<CRandomUnitGroup>();
    grp->m_units.m_capacity = 4;
    grp->m_units.m_grow = 4;
    grp->m_units.m_data = (CRandomUnit **)calloc(4, sizeof(void *));
    CRandomUnit *a = Raw<CRandomUnit>(), *b = Raw<CRandomUnit>();
    a->m_nCount = 3; a->m_nSpawnChance = 50;    // 150 / 100 = 1
    b->m_nCount = 4; b->m_nSpawnChance = 100;   // 4
    grp->m_units.push_back(a);
    grp->m_units.push_back(b);
    if (grp->GetAverageUnitsNo() != 5) fails++;
    return fails;
}

int test_simdata_platforms()
{
    return TestTypeHelpers() + TestPlatform() + TestRandomGroup();
}
