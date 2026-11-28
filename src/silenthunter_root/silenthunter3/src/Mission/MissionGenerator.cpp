// MissionGenerator.cpp -- builds a random single mission (quick mission / "Random" campaign mission): loads the Campaign_*.mis layers, filters them by date, picks the player's submarine, a target group, escorts and air cover, and writes the result with CMission::Serialize.  Line numbers matter: EngAlloc calls embed __LINE__ (22, 429, 450, 550, 692, 744).
#include "MissionGenerator.h"
#include "../Stability/Stability.h"
extern const float g_mg52a340 = -1000.0f; extern const float g_mg52a344 = 0.0f; static const char s_szCampaignDir[] = "Data/Campaigns/Campaign";   // g_mg52a340 / g_mg52a344: FITTED (fableL8): sh3.exe has -1000.0f and a zero dword at 0x52a340 in front of the directory name 0x52a348, which no code reads.  Read as this object's plain .rdata they are two named constants of a shared header whose uses fold (-1000.0f is MisContacts.h's kContactUnknown in four other Mission objects); the other reading is the last literal of MisUnits.obj and the padding of this object's 8-aligned plain section, i.e. the directory name and the layer table as one object.  Names unknown.
static const char s_aszCampaignLayers[3][256] = {
    "/Campaign_RND.mis",
    "/Campaign_LND.mis",
    "/Campaign_SRC.mis",
};
STAB_SWITCH(FixMpGeneratorScriptedLayer, 1)
STAB_SWITCH(FixMpGeneratorServiceDates, 1)
STAB_SWITCH(FixMpGeneratorShallowTest, 1)   // A3-G2-09
// the inline this TU saw (MapTools.cpp's 0x4ab1e0 body, called out of line): c2 knows it keeps `this' local (IsNearShallows' c)
inline void CEarthCoords::NormalizeCoords() { if (m_dX > 21600000.0) m_dX -= 43200000.0; if (m_dX < -21600000.0) m_dX += 43200000.0; if (m_dZ > 10800000.0) m_dZ -= 21600000.0; if (m_dZ < -10800000.0) m_dZ += 21600000.0; }

// FUNCTION: SH3 0x004bc5b0
CMissionGenerator::CMissionGenerator()
{
    SetDefaults();
    m_pTerrain = new(__FILE__, __LINE__) CTerrainTiles(24);
}
// Defaults: June 1943, daytime, random weather/sea, escort 3, traffic 4, German Type IIA.
// FUNCTION: SH3 0x004bc2e0
void CMissionGenerator::SetDefaults()
{
    m_nMonth = 6;
    m_nYear = 1943;
    m_nTimeOfDay = 1;
    m_nWeather = 0;
    m_nSeaState = 0;
    m_n14 = 0;
    m_nMissionType = 0;
    m_nEscort = 3;
    m_nTraffic = 4;
    m_n24 = 1;
    m_b28 = false;
    m_nDistance = 1;
    m_nEnabled = 8;
    m_n34 = 2;
    strcpy(m_szCountry, "German");
    strcpy(m_szSubClass, "SSTypeIIA");
}
// Start distance of the players from the target group (m): setting 0/1/2 = 2-3/3-5/5-6 km.
// FUNCTION: SH3 0x004bc370
double CMissionGenerator::GetSpawnDistance()
{
    switch (m_nDistance) {
    case 0:
        return RandomFloat(2000.0f, 3000.0f);
    case 1:
        return RandomFloat(3000.0f, 5000.0f);
    case 2:
        return RandomFloat(5000.0f, 6000.0f);
    }
    return 1000.0;
}
// a + b in degrees, wrapped into 0..360.
// FUNCTION: SH3 0x004bc400
float AddAngles(float a, float b)
{
    float r = a + b;
    while (r > 360.0f)
        r -= 360.0f;
    while (r < 0.0f)
        r += 360.0f;
    return r;
}
// The opposing side of side 1 or 2 (-1 for neutral/unknown).
// FUNCTION: SH3 0x004bc460
int OppositeSide(int side)
{
    if (side == 1)
        return 2;
    return side == 2 ? 1 : -1;
}

// Uniform random number in [0, 1).
static inline double Rand01()
{
    return (Random32() * 2.3283064365386963e-10);
}
static inline int RandomIndex(int n) { return (int)(Rand01() * n); }   // random index 0..n-1
static inline int RandomScaled(double range)
{
    double r = Rand01();
    return (int)(r * range);
}

static inline double RandomRange(double range)
{
    double r = Rand01();
    return r * range;
}
// yyyymmdd -> year, month, day
static inline void SplitDate(long date, long* year, long* month, long* day)
{
    *year = date / 10000;
    *month = (date - *year * 10000) / 100;
    *day = date - (*year * 100 + *month) * 100;
}

// hhmm -> hour, minute
static inline void SplitTime(long time, long* hour, long* minute)
{
    *hour = time / 100;
    *minute = time - *hour * 100;
}

static inline int FastFloatToInt(float f)
{
    f += 8388608.0f;
    return *(int*)&f & 0x7fffff;
}

// FUNCTION: SH3 0x004bc480
inline void GetMapSquare(double x, double z, int* lonSq, int* latSq, int* subX, int* subZ, float* offX, float* offZ)   // inline (FITTED, pb25): TerUtils.cpp has the same definition (its GetHeight frame)
{
    *lonSq = FastFloatToInt((float)floor((x + 21600000.0) * 8.333333333333334e-06)) - 180;
    *latSq = FastFloatToInt((float)ceil((z + 10800000.0) * 8.333333333333334e-06)) - 90;
    double dx = fabs(x - *lonSq * 120000.0);
    double dz = fabs(*latSq * 120000.0 - z);
    double fx = floor(dx * 0.005);
    double fz = floor(dz * 0.005);
    *subX = FastFloatToInt((float)fx);
    *subZ = FastFloatToInt((float)fz);
    *offX = dx - fx * 200.0;
    *offZ = dz - fz * 200.0;
}
// Start hour by time of day: morning 5-8, day 9-17, evening 18-21, night 22-08; random minute.
// FUNCTION: SH3 0x004bc5f0
void CMissionGenerator::GetStartTime(int* hour, int* minute)
{
    double r = Random32() * 2.3283064365386963e-10;
    *minute = (int)(r * 60.0);
    switch (m_nTimeOfDay) {
    case 0:
        *hour = RandomInt(4) + 5;
        break;
    case 1:
        *hour = RandomInt(9) + 9;
        break;
    case 2:
        *hour = RandomInt(4) + 18;
        break;
    case 3:
        *hour = (RandomInt(11) + 22) % 24;
        break;
    }
}
inline bool IsSmallShipUnit(CUnit* u) { return u->m_eType >= 0 && u->m_eType <= 4; }   // FITTED: the leader test goes through a CUnit* helper (its parameter copy gives the original's eax for the leader)
// FUNCTION: SH3 0x004bc6b0
bool CMissionGenerator::IsGroupAcceptable(CUnitGroup* group, int)
{
    int nSubs = 0;
    int nShips = 0;
    for (int i = 0; i < group->m_units.m_size; i++) {

        if (IsSurfaceShipType(group->m_units.m_data[i]->m_eType) && !IsSmallShipType(group->m_units.m_data[i]->m_eType))
            nShips++;
        if (IsSubmarineType(group->m_units.m_data[i]->m_eType))
            nSubs++;
    }
    if (m_nMissionType == 0 && nSubs <= 2)
        return false;
    if (m_nMissionType == 1 && nShips == 0)
        return false;
    if (m_nMissionType == 1 && IsSmallShipUnit(group->m_pLeader))
        return false;
    return true;
}
// A random group may be used if traffic is off, or one of its type-0..4 units exists in the roster that year.
// FUNCTION: SH3 0x004bc730
bool CMissionGenerator::IsDefAvailable(SRndGroupDef* def, long year)
{
    if (m_nTraffic == 0)
        return true;
    for (int i = 0; i < def->m_units.m_size; i++) {
        SRndUnitDef* u = def->m_units.m_data[i];
        if (!IsSmallShipType(u->m_eType))
            continue;
        if (u->m_pszClass) {
            SRosterEntry* r = (SRosterEntry*)CSimData::ms_pstSimData->m_roster.FindUnitRoster(u->m_pszCountry, u->m_pszClass);
            // MIS-38 (B, FixMpGeneratorServiceDates): a class entering or leaving service on the mission date
            // counts as available, as in the type-only branch below (<= / >=)
            if (STAB_FIX(FixMpGeneratorServiceDates)) {
                if (r && r->m_nFrom <= year && r->m_nTo >= year)
                    return true;
            } else
            if (STAB_SEL(r && r->m_nFrom < year && r->m_nTo > year, r->m_nFrom < year && r->m_nTo > year))   // MIS-16: unknown class: not available
                return true;
        } else {
            struct SCountryView { char _c[0x14]; SRosterEntry** m_pData; int m_nCount; };
            SCountryView* c = (SCountryView*)CSimData::ms_pstSimData->m_roster.FindCountryByName(u->m_pszCountry); STAB_DO(if (!c) continue)   // MIS-16
            for (int k = 0; k < c->m_nCount; k++) {
                SRosterEntry* r = c->m_pData[k];
                if (r->m_eType == u->m_eType && r->m_nFrom <= year && r->m_nTo >= year)
                    return true;
            }
        }
    }
    return false;
}
// Inside the air cover of any air base: distance to the base <= its air group's radius (km).
// FUNCTION: SH3 0x004bc800
bool CMissionGenerator::IsInsideZone(CEarthCoords pos, TVector<CEarthCoords*> centers, TVector<SZoneDef*> radii)
{
    for (int i = 0; i < radii.m_size; i++) {
        SZoneDef* r = radii.m_data[i];
        CEarthCoords* c = centers.m_data[i];
        if (r) {
            double dx = pos.m_dX - c->m_dX;
            double dz = pos.m_dZ - c->m_dZ;
            float dy = pos.m_fY - c->m_fY;
            if (!(sqrt(dy * dy + dz * dz + dx * dx) > r->m_fRadiusKm * 1000.0f))
                return true;
        }
    }
    return false;
}
// Delete every unit, group (except `keep`), random group, ordnance and objective/trigger/event.
// FUNCTION: SH3 0x004bc8f0
void CMissionGenerator::ClearMission(CMission* mission, CUnitGroup* keep)
{
    while (mission->m_units.m_size > 0)
        mission->DeleteUnit(NULL, mission->m_units.m_data[mission->m_units.m_size - 1]);
    int i = 0;
    do {
        CUnitGroup* g = mission->m_groups.m_data[i];
        if (g != keep)
            mission->DeleteGroup(g);
        else
            i++;
    } while (mission->m_groups.m_size > 1);
    while (mission->m_randomGroups.m_size > 0)
        mission->DeleteRandomGroup(mission->m_randomGroups.m_data[mission->m_randomGroups.m_size - 1]);
    while (mission->m_ordnance.m_size > 0)
        mission->DeleteOrdnanceUnit(mission->m_ordnance.m_data[mission->m_ordnance.m_size - 1]);
    ClearTypeIDVector(&mission->m_typeIDs27cc);
    ClearTypeIDVector(&mission->m_typeIDs27dc);
    ClearTypeIDVector((TVector<void*>*)&mission->m_objectives);
    ClearTypeIDVector((TVector<void*>*)&mission->m_triggers);
    ClearTypeIDVector((TVector<void*>*)&mission->m_events);
}
// Put a unit at spawn distance (+ extra) on `bearing` from `from`, heading back at it +-15 deg.
// FUNCTION: SH3 0x004bc9f0
void CMissionGenerator::PlaceNear(CUnit* unit, float bearing, CEarthCoords from, double extra)
{
    double dist = GetSpawnDistance() + extra;
    float a = bearing * 0.017453292f;
    CEarthCoords p = from;
    p.m_dX = sin(a) * dist + from.m_dX;
    p.m_dZ = cos(a) * dist + from.m_dZ;
    p.NormalizeCoords();
    unit->m_dX = p.m_dX;    // (pb24: plain stores; the FITTED pointer form retired with NormalizeCoords known)
    unit->m_dZ = p.m_dZ;
    double r = Random32() * 2.3283064365386963e-10;
    float jitter = (float)(r * 30.0) - 15.0f;
    float heading = (float)atan2(from.m_dX - p.m_dX, from.m_dZ - p.m_dZ) * 57.295776f;
    if (heading < 0.0f)
        heading += 360.0f;
    unit->m_fHeading = AddAngles(heading, jitter);
}
// Keep only air bases (406) of the loose units; date window -180 / +246 days (in minutes).
// FUNCTION: SH3 0x004bcae0
void CMissionGenerator::ApplyDates(CMission* mission)
{
    int i = 0;
    while (i < mission->m_units.m_size) {
        CUnit* u = mission->m_units.m_data[i];
        if (u->m_eType == 406)
            i++;
        else
            mission->DeleteUnit(NULL, u);
    }
    long date = (mission->m_nStartYear * 100 + mission->m_nStartMonth) * 100 + mission->m_nStartDay;
    long fromDate, toDate, time;
    SubstractMinutesFromDateAndTime(date, 0, 259200, &fromDate, &time);
    AddMinutesToDateAndTime(date, 0, 354240, &toDate, &time);
    mission->FilterMissionByDates(fromDate, toDate);
}

// FUNCTION: SH3 0x004bcb90
CMissionGenerator::~CMissionGenerator()
{
    CTerrainTiles* p = m_pTerrain;
    if (p) {
        p->~CTerrainTiles();
        EngFree(p);
    }
}
// Shallow-water test: any terrain height above -20 m in a 10 x 10 km grid (200 m steps) around the point.
// FUNCTION: SH3 0x004bcbb0 -- the map-square base in c's own fields (sh3.exe's slots c+8/c+0x10), the hoist of `i + c.m_dZ' needs NormalizeCoords known (pb24)
bool CMissionGenerator::IsNearShallows(CEarthCoords center)
{
    CEarthCoords c = center;
    c.m_dX = center.m_dX - 10000.0;
    c.m_dZ = center.m_dZ + 10000.0;
    c.NormalizeCoords();
    int lonSq, latSq, subX, subZ;
    float offX, offZ;
    GetMapSquare(c.m_dX, c.m_dZ, &lonSq, &latSq, &subX, &subZ, &offX, &offZ);
    c.m_dX = (lonSq * 600 + subX) * 200;
    c.m_dZ = (latSq * 600 - subZ) * 200;
    // A3-G2-09 (B, FixMpGeneratorShallowTest): c is the corner 10 km west and 10 km north of the point (z grows to
    // the north), but the loops below go 0..9.8 km east and 0..9.8 km further NORTH: the tested square lies north-west
    // of the point and does not contain it.  Fixed: the 20 km square centred on the point (east and south from the
    // corner), the same 2500 height samples at 400 m.
    if (STAB_FIX(FixMpGeneratorShallowTest)) {
        for (int si = 0; si < 20000; si += 400) {
            for (int sj = 0; sj < 20000; sj += 400) {
                double x = sj + c.m_dX;
                double z = c.m_dZ - si;
                if (x > 21600000.0)
                    x -= 43200000.0;
                if (x < -21600000.0)
                    x += 43200000.0;
                if (z > 10800000.0)
                    z -= 21600000.0;
                if (z < -10800000.0)
                    z += 21600000.0;
                if (m_pTerrain->GetHeight(x, z) > -20.0f)
                    return true;
            }
        }
        return false;
    }
    for (int i = 0; i < 10000; i += 200) {
        double di = i;      // sh3.exe: i and j share one fild slot (frame still 8 bytes larger)
        for (int j = 0; j < 10000; j += 200) {
            double x = j + c.m_dX;
            double z = di + c.m_dZ;
            if (x > 21600000.0)
                x -= 43200000.0;
            if (x < -21600000.0)
                x += 43200000.0;
            if (z > 10800000.0)
                z -= 21600000.0;
            if (z < -10800000.0)
                z += 21600000.0;
            if (m_pTerrain->GetHeight(x, z) > -20.0f)
                return true;
        }
    }
    return false;
}

// How a random mission is made (Generate, below):
//  1. The three layers Campaign_RND.mis, Campaign_LND.mis and Campaign_SRC.mis of
//     Data/Campaigns/Campaign are loaded into one CMission; month/year come from the settings,
//     weather and sea state are rolled (m_nWeather / m_nSeaState, 0 = random).
//  2. ApplyDates keeps, of the loose units, only the air bases (unit type 406) and filters the
//     mission to what is active from 180 days before to 246 days after the 1st of the month.
//  3. A CMissionEngine runs the mission forward one day (86400 s) at a time, for at most
//     186 days, until PickTargetGroup finds an enemy group that suits the settings.
//  4. ClearMission removes everything but that group, AddEscorts sets its number of ships,
//     AddPlayerSubs creates the players' boats around it, and the start time (GetStartTime) is
//     moved to local solar time: one hour per 1.8e6 map units (15 degrees) of the target's x.
// Map coordinates are metres-like map units, 120000 per degree (x = +-21600000 at 180 degrees
// E/W, z = +-10800000 at the poles); headings and bearings are degrees 0..360, x = sin, z = cos.
// Unit type ranges: 0-13 surface ships, 100-104 submarines, 200-203, 300-306, 400-408 (406 = air
// base); the names of the last three differ between sources (MisEvTrigObj.h: merchants, aircraft,
// land; PageMuseum.cpp: aircraft, land, ordnance).  AddEscorts calls its 0-4 units "merchants".
// The blank lines in this file are padding: AddEscorts, AddPlayerSubs and Generate are placed
// so that their EngAlloc calls keep sh3.exe's __LINE__ values (429/450, 550, 692/744).





































// Trims or fills the target group: the merchants (types 0..4) to the traffic setting and
// the warships to the escort setting, deleting random surplus units and cloning random
// units for missing ones.
// FUNCTION: SH3 0x004bcd60 (fableX11's TVector::resize early return; the leader a local behind the size test, the names map through `mission' in the escort loop, nMerchants declared first: the two frame slots)
void CMissionGenerator::AddEscorts(CMission* mission, CUnitGroup* group, long date)
{
    TVector<CUnit*> merchants;
    TVector<CUnit*> escorts;
    for (int k = 0; k < group->m_units.size(); k++) {
        CUnit* unit = group->m_units[k];
        if (unit == group->m_pLeader)
            continue;
        if (IsSmallShipType(unit->m_eType))
            merchants.push_back(unit);
        else
            escorts.push_back(unit);
    }

    int nMerchants = 0;
    int nEscorts = 0;
    switch (m_nEscort) {
    case 0: nEscorts = 4 - (int)(Rand01() * -5.0); break;
    case 1: nEscorts = 9 - (int)(Rand01() * -7.0); break;
    case 2: nEscorts = 15 - (int)(Rand01() * -11.0); break;
    case 3: nEscorts = 4 - (int)(Rand01() * -22.0); break;
    }
    if (m_nMissionType == 1) {
        int n = (int)(nEscorts * 0.25);
        nEscorts = 1;
        if (n >= 1)
            nEscorts = n;
    }
    switch (m_nTraffic) {
    case 0: nMerchants = 0; break;
    case 1: nMerchants = 1 - (int)(Rand01() * -2.0); break;
    case 2: nMerchants = 3 - (int)(Rand01() * -3.0); break;
    case 3: nMerchants = 6 - (int)(Rand01() * -12.0); break;
    case 4: nMerchants = (int)(Rand01() * 16.0); break;
    }

    int i;
    while (nMerchants < merchants.size()) {
        i = (int)(Rand01() * merchants.size());
        mission->DeleteUnit(group, merchants[i]);
        merchants.erase(i);
    }
    while (nEscorts < escorts.size()) {
        i = (int)(Rand01() * escorts.size());
        mission->DeleteUnit(group, escorts[i]);
        escorts.erase(i);
    }

    while (nMerchants > merchants.size()) {
        i = (int)(Rand01() * merchants.size());
        CUnit* unit = new(__FILE__, __LINE__) CUnit(merchants[i]);
        CClassRoster* roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(unit);
        char* name = STAB_SEL(roster ? mission->m_usedNames.GetNextAvailableName(roster, date) : 0, mission->m_usedNames.GetNextAvailableName(roster, date));   // MIS-16: no roster: the copy keeps its name
        if (name) {
            if (unit->m_pszName)
                EngFree(unit->m_pszName);
            unit->m_pszName = StrDup(name);
        }
        group->AddUnit(unit);
        merchants.push_back(unit);
    }


    if (escorts.size() == 0) {
        CUnit* leader = group->m_pLeader;   // a local behind the size test: esi over the push_back call (sh3.exe 0x4bd280)
        if (!IsSmallShipType(leader->m_eType))
            escorts.push_back(leader);
    }
    if (escorts.size()) {
        while (nEscorts > escorts.size()) {
            i = (int)(Rand01() * escorts.size());
            CUnit* unit = new(__FILE__, __LINE__) CUnit(escorts[i]);
            CClassRoster* roster = CSimData::ms_pstSimData->m_roster.FindUnitRoster(unit);
            char* name = STAB_SEL(roster ? mission->m_usedNames.GetNextAvailableName(roster, date) : 0, mission->m_usedNames.GetNextAvailableName(roster, date));   // MIS-16; as the merchant loop: c2 hoists the map's address behind the loop guard
            if (name) {
                if (unit->m_pszName)
                    EngFree(unit->m_pszName);
                unit->m_pszName = StrDup(name);
            }
            group->AddUnit(unit);
            escorts.push_back(unit);
        }
    }

    for (int m = 0; m < merchants.size(); m++) {
        CUnit* unit = merchants[m];
        switch (m_n24) {
        case 0: Random32();
        case 1: Random32();
        }
        unit->m_nCrewRating = 4;
    }
}

























































// Creates the human players' submarines (one per player, at least one) of the selected
// country/class and places them around the target group: one sub ahead of the group, or
// up to three rings of 90/90/180-degree sectors, then shuffles their positions.
// FUNCTION: SH3 0x004bd4c0
void CMissionGenerator::AddPlayerSubs(CMission* mission, CUnitGroup* group, long date)
{
    TVector<CUnit*> subs;
    group->AutoArrangeGroupUnits();
    CEarthCoords center;
    double radius;
    group->ComputeCenterPoint(center, radius);
    SimPlatforms()->FindPlatformByName(m_szSubClass);
    SClassRosterView* roster =
        (SClassRosterView*)CSimData::ms_pstSimData->m_roster.FindUnitRoster(m_szCountry, m_szSubClass);
    EUnitSide side = SimSides()->GetCountryDefSide(roster->m_pCountry->m_szName, date);
    int count = 1;
    if (m_nEnabled > count)
        count = m_nEnabled;
    for (int k = 0; k < count; k++) {
        {
            char* name = mission->m_usedNames.GetNextAvailableName((CClassRoster*)roster, date);
            CUnit* sub = new(__FILE__, __LINE__) CUnit((EUnitType)roster->m_eType, roster->m_pCountry->m_szName,
                                                       roster->m_szClass, name, side, (EUnitCommander)1, -1,
                                                       (ECargoType)-1, 0.0, 0.0, -16.0f, 0.0f, 0.0f, 0,
                                                       (ECrewRating)3);
            sub->m_ba0 = false;
            sub->m_bb4 = false;
            sub->m_nDate = (mission->m_nStartYear * 100 + mission->m_nStartMonth) * 100 + mission->m_nStartDay;
            if (!sub->m_pszName)
                sub->m_pszName = StrDup(roster->m_szDefName);
            mission->AddUnit(sub);
            subs.push_back(sub);
        }
    }

    if (subs.size() == 1) {
        float b = AddAngles(Rand01() * 90.0, -45.0f);
        b = AddAngles(b, group->m_pLeader->m_fHeading);
        PlaceNear(subs[0], b, center, radius);
        return;
    }

    for (int i = 0; i < subs.size(); i++) {
        CUnit* sub = subs[i];
        int players = m_nEnabled;
        if (i < players) {
            float step = 90.0f / players;
            float hi = (i + 1) * step - step * 0.25f;
            float lo = (i + 0.25f) * step;
            float b = lo >= hi ? hi : (float)(Rand01() * (hi - lo) + lo);
            b -= 45.0f;
            while (b > 360.0f)
                b -= 360.0f;
            while (b < 0.0f)
                b += 360.0f;
            b += group->m_pLeader->m_fHeading;
            while (b > 360.0f)
                b -= 360.0f;
            while (b < 0.0f)
                b += 360.0f;
            PlaceNear(sub, b, center, radius);
        } else if (i < players * 2) {
            int k = i - m_nEnabled;
            float step = 90.0f / m_nEnabled;
            float hi = (k + 1) * step - step * 0.25f;
            float lo = (k + 0.25f) * step;
            float b = lo >= hi ? hi : (float)(Rand01() * (hi - lo) + lo);
            b = AddAngles(AddAngles(b, 135.0f), group->m_pLeader->m_fHeading);
            PlaceNear(sub, b, center, radius);
        } else {
            int k = i - m_nEnabled * 2;
            float step = 180.0f / m_nEnabled;
            float hi = (k + 1) * step - step * 0.25f;
            float lo = (k + 0.25f) * step;
            float b = lo >= hi ? hi : (float)(Rand01() * (hi - lo) + lo);
            b = b < 90.0f ? AddAngles(b, 45.0f) : AddAngles(b, 135.0f);
            b = AddAngles(b, group->m_pLeader->m_fHeading);
            PlaceNear(sub, b, center, radius);
        }
    }

    if (m_nEnabled > 1) {
        for (int s = 0; s < m_nEnabled * 2; s++) {
            int a = RandomIndex(m_nEnabled);
            int c = RandomIndex(m_nEnabled);
            CUnit* ua = subs[a];
            CUnit* uc = subs[c];
            double x = ua->m_dX, z = ua->m_dZ;
            float h = ua->m_fHeading;
            ua->m_dX = uc->m_dX;
            ua->m_dZ = uc->m_dZ;
            ua->m_fHeading = uc->m_fHeading;
            uc->m_dX = x;
            uc->m_dZ = z;
            uc->m_fHeading = h;   // after z: sh3.exe copies h as an int through a spill slot (0x4bdbcb..0x4bdbee)
        }
    }
}


















































// Build a random mission and write it to `file`; false if disabled or no target was found.
// FUNCTION: SH3 0x004be820
bool CMissionGenerator::Generate(const char* file)
{
    if (!m_nEnabled || !file)
        return false;

    long savedType = m_nMissionType;
    if (m_nMissionType == 2)
    {
        double r = Rand01();
        m_nMissionType = (int)(r * 2.0);
    }
    m_pTerrain->Flush();

    CMission* mission = new(__FILE__, __LINE__) CMission;
    for (int i = 0; i < 3; i++) {
        char path[512];
        sprintf(path, "%s%s", s_szCampaignDir, s_aszCampaignLayers[i]);
        // MIS-17 (B, FixMpGeneratorScriptedLayer): the scripted layer is Campaign_SCR.mis (the table's
        // "Campaign_SRC.mis" does not exist), as gameinfo.cpp loads it for careers
        if (i == 2 && STAB_FIX(FixMpGeneratorScriptedLayer))
            sprintf(path, "%s%s", s_szCampaignDir, "/Campaign_SCR.mis");
        mission->Deserialize(path);
    }
    mission->m_n08 = 0;
    mission->m_bMultiplayer = m_nEnabled != 1;
    mission->m_nStartMonth = m_nMonth;
    mission->m_nStartYear = m_nYear;
    mission->m_nStartDay = 1;

    mission->m_nWeather276c = m_nWeather;
    if (mission->m_nWeather276c == 0) {
        mission->m_nWeather275c = RandomScaled(4.0);
        mission->m_nWeather2764 = RandomScaled(3.0);
    } else {
        mission->m_nWeather275c = 3;
        mission->m_nWeather2764 = 2;
    }
    mission->m_nWeather2768 = RandomScaled(3.0);
    mission->m_nWeather2770 = RandomScaled(3.0);
    mission->m_nWeather2760 = RandomScaled(3.0);
    mission->m_nWeather2774 = RandomScaled(360.0);
    if (m_nSeaState == 0)
        mission->m_fWeather2778 = RandomScaled(6.0);
    else if (m_nSeaState == 1)
        mission->m_fWeather2778 = 6 - RandomScaled(-5.0);
    else
        mission->m_fWeather2778 = 10 - RandomScaled(-5.0);
    mission->m_nWeather277c = RandomScaled(3.0);
    mission->m_nWeather2780 = 2 - RandomScaled(-94.0);
    mission->m_bWeather2784 = false;
    ApplyDates(mission);


















    CMissionEngine* engine = new(__FILE__, __LINE__) CMissionEngine;
    engine->Init(mission, Random32());
    long endDate, endTime;
    AddMinutesToDateAndTime(engine->m_nDate, engine->m_nTime, 267840, &endDate, &endTime);
    CUnitGroup* target;
    do {
        target = PickTargetGroup(mission, engine->m_nDate, engine->m_nTime);
        if (target) break;
        engine->Evolve(86400.0f);
    } while (engine->m_nDate < endDate);
    STAB_DO(if (target && !CSimData::ms_pstSimData->m_roster.FindUnitRoster(m_szCountry, m_szSubClass)) target = 0) if (!target) {   // MIS-16: no roster for the player's boat: fail as without a target.  the failure exit before the mission is written: sh3.exe picks its register between the loop and ClearMission (statement order, not layout)
        STAB_DO(engine->~CMissionEngine(); EngFree(engine); delete mission) m_nMissionType = savedType; return false; }   // MIS-23: free the campaign layers and their IDs as the success path does
    ClearMission(mission, target);
    AddEscorts(mission, target, engine->m_nDate);
    AddPlayerSubs(mission, target, engine->m_nDate);
    long date = engine->m_nDate;
    int hour, minute;
    GetStartTime(&hour, &minute);
    long startDate, startTime;
    float tzHours = (float)(target->m_pLeader->m_dX * 5.555555555555555e-07);
    AddMinutesToDateAndTime(date, hour * 100 + minute, (int)(tzHours * 60.0f), &startDate, &startTime);
    SplitDate(startDate, &mission->m_nStartYear, &mission->m_nStartMonth, &mission->m_nStartDay);
    SplitTime(startTime, &mission->m_nStartHour, &mission->m_nStartMinute);
    mission->Serialize(file);

    engine->~CMissionEngine();
    EngFree(engine);
    delete mission;
    m_nMissionType = savedType;
    return true;
}
// Air bases (type 406) of the enemy side active at date/time.
static inline bool IsActiveAirBase(CUnit* u, long date, long time)
{
    SUnitRoute* r = (SUnitRoute*)u;
    if (u->m_eType != 406) return false;
    long entry = r->m_nEntryDate, last = r->m_nExitDate;   // both read before the first date test (sh3.exe 0x4bdd64 / 0x4bde4f load +0xac above the jl)
    return date >= entry && date <= last && (date != entry || time >= r->m_nEntryTime) && (date != last || time <= r->m_nExitTime);
}

// Picks a random enemy group (existing or instanced from a random group) that fits the
// mission type and settings, outside/inside the air-cover zones, not about to end its
// route and not in shallow water; 0 if none.
// STUB: SH3 0x004bdc30 -- logic complete; register/stack allocation differs
CUnitGroup* CMissionGenerator::PickTargetGroup(CMission* mission, long date, long time)
{
    TVector<CEarthCoords*> airBases(256);
    TVector<SZoneDef*> airGroups(256);
    TVector<CUnitGroup*> groups(256);
    TVector<SRndGroupInst*> insts(256);
    TVector<SRndGroupDef*> rndGroups(256);
    int volatile enemy = m_n34 == 1 ? 2 : OppositeSide(m_n34);   // FITTED: length device: enemy read from its frame slot at each test (sh3.exe: 3051 bytes)
    int i;

    for (i = 0; i < mission->m_units.size(); i++) {
        CUnit* u = mission->m_units[i];
        if (u->m_nSide == enemy && IsActiveAirBase(u, date, time))
            airBases.push_back((CEarthCoords*)u);
    }
    for (int g = 0; g < mission->m_groups.size(); g++) {
        CUnitGroup* group = mission->m_groups[g];
        if (STAB_SEL(!group->m_pLeader || group->m_pLeader->m_nSide != enemy, group->m_pLeader->m_nSide != enemy))   // MIS-08: leaderless group
            continue;
        for (int k = 0; k < group->m_units.size(); k++) {
            CUnit* u = group->m_units[k];
            if (IsActiveAirBase(u, date, time))
                airBases.push_back((CEarthCoords*)u);
        }
    }
    for (i = 0; i < airBases.size(); i++) {
        CPlatform* platform = SimPlatforms()->FindPlatform((CUnit*)airBases[i]); STAB_DO(if (!platform) { airGroups.push_back((SZoneDef*)0); continue; })   // MIS-15: base of an unknown class: no zone
        long t = ((CUnit*)airBases[i])->m_eType;
        CAirGroup* air = t >= 400 && t <= 408 ? ((CLand*)platform)->GetAirGroup(date)
                                              : ((CSea*)platform)->GetAirGroup(date);
        airGroups.push_back((SZoneDef*)air);
    }

    for (int g2 = 0; g2 < mission->m_groups.size(); g2++) {
        CUnitGroup* group = mission->m_groups[g2];
        int n = group->m_units.size();
        if (n <= 2)
            continue;
        CUnit* leader = group->m_pLeader; STAB_DO(if (!leader) continue)   // MIS-08
        if (leader->m_nSide != enemy)
            continue;
        long t = leader->m_eType;
        if (!IsSurfaceShipType(t) && !IsSubmarineType(t))
            continue;
        if (m_nMissionType == 0 && !IsSubmarineType(t))
            continue;
        if (m_nMissionType == 1 && !IsSurfaceShipType(t))
            continue;
        if (m_nTraffic) {
            int k; bool found = false;
            for (k = 0; k < n; k++)
                if (IsSmallShipType(group->m_units[k]->m_eType))
                    { found = true; break; }   // flag: sh3.exe 0x4be0bb/0x4be0da leave the loop straight to continue / IsGroupAcceptable (no k == n test)
            if (!found)
                continue;
        }
        if (!IsGroupAcceptable(group, date))
            continue;
        bool inZone = IsInsideZone(*group->m_pLeader, airBases, airGroups);   // re-read after IsGroupAcceptable, as sh3.exe
        if (m_b28 && !inZone)
            continue;
        if (!m_b28 && inZone)
            continue;
        SUnitRoute* route = (SUnitRoute*)group->m_pLeader;
        if (route->m_nCurWaypoint == route->m_nWaypoints - 1) {
            CUnit* l = group->m_pLeader;
            CEarthCoords* wp = route->m_ppWaypoints[route->m_nWaypoints - 1];
            double dx = l->m_dX - wp->m_dX;
            double dz = l->m_dZ - wp->m_dZ;
            float dy = l->m_fY - wp->m_fY;
            if (sqrt(dy * dy + dz * dz + dx * dx) < 100000.0)
                continue;
        }
        groups.push_back(group);
    }

    for (int r = 0; r < mission->m_randomGroups.size(); r++) {
        SRndGroupDef* rg = (SRndGroupDef*)mission->m_randomGroups[r];
        if (STAB_SEL(!rg->m_insts.size() || (unsigned)rg->m_nLeader >= (unsigned)rg->m_units.size(), !rg->m_insts.size()))   // MIS-03: CommandEntry outside the unit list
            continue;
        SRndUnitDef* lead = rg->m_units[rg->m_nLeader];
        if (lead->m_nSide != enemy)
            continue;
        long t = lead->m_eType;
        if (!IsSurfaceShipType(t) && !IsSubmarineType(t))
            continue;
        if (m_nMissionType == 0 && !IsSubmarineType(t))
            continue;
        if (m_nMissionType == 1 && !IsSurfaceShipType(t))
            continue;
        if (!IsDefAvailable(rg, date))
            continue;
        for (int k = 0; k < rg->m_insts.size(); k++) {
            SRndGroupInst* inst = rg->m_insts[k];
            bool inZone = IsInsideZone(*inst, airBases, airGroups);
            if (m_b28 && !inZone) continue;   // two tests as in the group loop (sh3.exe 0x4be46f branches, no sete)
            if (!m_b28 && inZone) continue;
            if (inst->m_nCurWaypoint == inst->m_nWaypoints - 1) {
                CEarthCoords* wp = inst->m_ppWaypoints[inst->m_nWaypoints - 1];
                double dx = inst->m_dX - wp->m_dX;
                double dz = inst->m_dZ - wp->m_dZ;
                float dy = inst->m_fY - wp->m_fY;
                if (sqrt(dy * dy + dz * dz + dx * dx) < 100000.0)
                    continue;
            }
            rndGroups.push_back(rg);   // before insts: sh3.exe 0x4be4d4 grows +0x6c (rndGroups) first
            insts.push_back(inst);
        }
    }

    int total = insts.size() + groups.size();
    if (!total)
        return 0;
    int pick = (int)(Rand01() * total);
    CUnitGroup* group;   // one result for both picks: sh3.exe returns it from one tail (esi, 0x4be7c6)
    if (pick < groups.size()) {
        group = groups[pick];
        if (IsNearShallows(*group->m_pLeader))
            return 0;
    } else {
    pick -= groups.size();
    SRndGroupInst* inst = insts[pick];
    SRndGroupDef* rg = rndGroups[pick];
    if (IsNearShallows(*inst))
        return 0;
    for (int u = 0; u < rg->m_units.size(); u++)
        rg->m_units[u]->m_nProbability = 100;
    group = mission->CreateGroupFromRndGroupInst((CRandomUnitGroup*)rg, (CRandomUnitGroupInst*)inst);
    if (group) {
        if (m_nTraffic) {
            int k; bool found = false;
            for (k = 0; k < group->m_units.size(); k++)
                if (IsSmallShipType(group->m_units[k]->m_eType))
                    { found = true; break; }
            if (!found)
                group = 0;   // not a return: sh3.exe 0x4be7ae jumps to the shared xor esi,esi (0x4be7c0)
        }
        if (group && !IsGroupAcceptable(group, date))
            group = 0;
    } }
    return group;
}

// FUNCTION: SH3 0x004bc3c0 TVector<CUnitGroup*>::TVector(long) (../../../lib/include/TVector.h, emitted here)
// FUNCTION: SH3 0x004bc8c0 CEarthCoords::CEarthCoords(const CEarthCoords&) (implicit copy ctor, emitted here)
