// MisUnitsConfig.cpp -- configuration of the mission units: the player's own submarine
#include "MisContacts.h"   // (first: the object's plain .rdata head 0x52a034 is that header's kContactUnknown) (PlayerSettings.cfg), multiplayer slots and the registration of the mission's units.
#include "MisUnitsConfig.h"
#include "MisNet.h"
// Part of sh3.exe (Mission subsystem).  The lone `//` lines of this file are padding left where code moved to MisUnits.cpp.
// pb27: split at 0x4b9a50 (plain -1000.0f 0x52a0c8 after this object's COMDATs heads the next object): the rest of the class (0x4b9a50-0x4bc2df) is MisUnits.cpp; lines kept (__LINE__ user at line 52).
#include "../Stability/Stability.h"
// FUNCTION: SH3 0x004b8d60
int CMisUnitsConfig::GetPlayerPlatformValue()
{
    if (m_pPlayerUnit) {
        SPlatformInfo* p = (SPlatformInfo*)g_pSim->m_pSimData->m_platforms.FindPlatform(m_pPlayerUnit);
        if (p)
            return p->m_n30;
    }
    return 0;
}

// FUNCTION: SH3 0x004b8d90
int CMisUnitsConfig::GetPlayerSlot(CUnit* unit)
{
    return unit->m_nPlayer;
}

// ---------------------------------------------------------------------------
// Player's submarine from Data/Cfg/PlayerSettings.cfg
// ---------------------------------------------------------------------------
// FUNCTION: SH3 0x004b8da0
CIniFile* CMisUnitsConfig::GetPlayerSettings(CUnit* unit)
{ if (g_pSim->m_pMission->m_bMultiplayer == 1) return &m_playerSettings[unit->m_nPlayer]; return &m_settings; }
// FUNCTION: SH3 0x004b8de0
// (two separate early returns: the second one's exit enters the ~CIniFile tail after its 'lea ecx,&ini')
void CMisUnitsConfig::SetupPlayerUnit()   // start date/time from <user>/Data/Cfg/PlayerSettings.cfg; when not multiplayer and CMission+0x08 is set (presumably a career patrol) also the patrol area and the player's boat at its departure point
{
    CIniFile ini(0, false);
    char path[1024];
    ini.Empty();
    sprintf(path, "%s/Data/Cfg/PlayerSettings.cfg", GetUserPath());
    ini.CreateIniData(path);
    g_pSim->m_pMission->m_nStartYear = ini.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtYear", g_pSim->m_pMission->m_nStartYear);
    g_pSim->m_pMission->m_nStartMonth = ini.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMonth", g_pSim->m_pMission->m_nStartMonth);
    g_pSim->m_pMission->m_nStartDay = ini.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtDay", g_pSim->m_pMission->m_nStartDay);
    g_pSim->m_pMission->m_nStartHour = ini.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtHour", g_pSim->m_pMission->m_nStartHour);
    g_pSim->m_pMission->m_nStartMinute = ini.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMin", g_pSim->m_pMission->m_nStartMinute);
    if (g_pSim->m_pMission->m_bMultiplayer == 1) return; if (!g_pSim->m_pMission->m_n08) return; {
        m_pszPatrolArea = StrDup(ini.GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "PatrolArea", 0));
        m_n68 = 0;
        char* cls = ini.GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "ClassName", 0);
        char* name = ini.GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "UnitName", 0);
        double lon = ini.GetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", 0.0);
        double lat = ini.GetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", 0.0); float heading = ini.GetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", 0.0f);
        CUnit* unit = new (EngAlloc(sizeof(CUnit), __FILE__, __LINE__))
            CUnit((EUnitType)200, "German", cls, name, (EUnitSide)2, (EUnitCommander)1, -1,
                  (ECargoType)-1, lon, lat, 0.0f, heading, 0.0f, 0, (ECrewRating)3);
        unit->m_ba0 = false;
        unit->m_bb4 = false;
        CMission* m = g_pSim->m_pMission;
        unit->m_nDate = (m->m_nStartYear * 100 + m->m_nStartMonth) * 100 + m->m_nStartDay;
        g_pSim->m_pMission->AddUnit(unit);
    }
}


// FUNCTION: SH3 0x004b90d0
void CMisUnitsConfig::ApplyPlayerNames()
{
    if (g_pSim->m_pMission->m_bMultiplayer == 0) {
        if (m_pPlayerUnit) {
            CIniFile* ini = GetPlayerSettings(m_pPlayerUnit);
            char* cls = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "ClassName", 0);
            char* name = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "UnitName", 0);
            if (cls) {
                EngFree(m_pPlayerUnit->m_pszClass);
                m_pPlayerUnit->m_pszClass = StrDup(cls);
            }
            if (name) {
                EngFree(m_pPlayerUnit->m_pszName);
                m_pPlayerUnit->m_pszName = StrDup(name);
            }
        }
    } else if (g_pSim->m_pMission->m_bMultiplayer == 1) {
        for (int i = 0; i < 32; i++) {
            CUnit* unit = m_pPlayers[i];
            if (!unit)
                continue;
            CIniFile* ini = GetPlayerSettings(unit);
            char* cls = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "ClassName", 0);
            char* name = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "UnitName", 0);
            if (cls) {
                EngFree(unit->m_pszClass);
                unit->m_pszClass = StrDup(cls);
            }
            if (name) {
                EngFree(unit->m_pszName);
                unit->m_pszName = StrDup(name);
            }
        }
    }
}

// (sh3.exe's out-of-line copy of the inline GetPlayerSettings, 0x4b8da0, is defined out of class after GetPlayerSlot)
//
#ifdef CP_ENABLED                   // community-patch hook (stiebler.radar_on_turms, WP8; docs/community-patches/PLAN.md)
#include "../CommunityPatches/CPStieblerSim.h"
#else                               // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_RADAR_TURMS(key, r)      r
#endif
#line 104
extern char g_UnitSkin[0x280];            // 0x554808 (defined below)
bool __cdecl IsSurfaceType(int cls);       // 0x467300 (types 0-13)
bool __cdecl IsSubmarineType(int cls);     // 0x4672e0 (types 100-104)
bool __cdecl IsLandType(int cls);  // 0x467340 (types 300-306)

// Platform data used for unit textures (SimData CPlatform).
struct SPlatformSkin {
    char _p00[0x10];
    char* m_pszTexture;         // +10 texture base name
    char _p14[0x64 - 0x14];
    int m_nTextures;            // +64 number of hull texture variants
};
struct SNamedCfg {              // CSensorCfg / CEquipment
    char _c00[0x08];
    char* m_pszModel;           // +08
};
struct SFlotillaSkin {          // flotilla emblems (SSimData+0x34)
    char _f00[0x08];
    char* m_pszTexture;         // +08
    char _f0c[0x18 - 0x0c];
    int m_nIndex;               // +18
};

// Texture / model name for one equipment slot of a unit ("K" flotilla emblem, "FLG"/"FLS"
// flags, "TXR" hull texture, "E" emblem, "SNK" snorkel, sensors, other equipment).
// FUNCTION: SH3 0x004b9260
char* CMisUnitsConfig::GetUnitTexture(CUnit* unit, char* key, int* index)
{
    char name[128] = "";
    *index = 0;
    if (!unit || !key)
        return 0;
    if (key[0] == 'K' || key[0] == 'k') {
        if (unit->m_eType >= 100 && unit->m_eType <= 104) {
            SSimData* sd = g_pSim->m_pSimData;
            int flotilla = unit->m_n64;
            if (STAB_SEL(flotilla >= 0 && flotilla < sd->m_nFlotillas, flotilla < sd->m_nFlotillas)) {   // MIS-13: CargoExt -1
                SFlotillaSkin* f = (SFlotillaSkin*)sd->m_ppFlotillas[flotilla];
                *index = f->m_nIndex;
                return f->m_pszTexture;
            }
        }
        return 0;
    }
    if (!_strnicmp(key, "FLG", 3)) {
        int type = unit->m_eType;
        if (IsSurfaceType(type))
            sprintf(g_UnitSkin, "%s_FLG", unit->m_pszCountry);
        else if (IsSubmarineType(type))
            sprintf(g_UnitSkin, "%s_FLGC", unit->m_pszCountry);
        else if (IsLandType(type))
            sprintf(g_UnitSkin, "Data/Markings/CRM_%sMrk.tga", unit->m_pszCountry);
        else
            sprintf(g_UnitSkin, "NULL", unit->m_pszCountry);
        return g_UnitSkin;
    }
    if (!_strnicmp(key, "FLS", 3)) {
        int type = unit->m_eType;
        if (IsSurfaceType(type))
            sprintf(g_UnitSkin, "%s_FLS", unit->m_pszCountry);
        else if (IsSubmarineType(type))
            sprintf(g_UnitSkin, "%s_FLSC", unit->m_pszCountry);
        else
            sprintf(g_UnitSkin, "NULL", unit->m_pszCountry);
        return g_UnitSkin;
    }
    {
        if (!_strnicmp(key, "TXR", 3)) {
            SPlatformSkin* plat = (SPlatformSkin*)g_pSim->m_pSimData->m_platforms.FindPlatform(unit);
            if (!plat || !plat->m_nTextures)
                return 0;
            sprintf(g_UnitSkin, "%s_T%02d.tga", plat->m_pszTexture, PseudoRandom(unit->m_pszName, plat->m_nTextures) + 1);
            return g_UnitSkin;
        }
        CIniFile* ini = GetPlayerSettings(unit);
        if (key[0] == 'E' || key[0] == 'e') {
            if (!unit->m_nCommander) {
                strcpy(g_UnitSkin, "NULL");
                return g_UnitSkin;
            }
            strncpy(name, key, 3);
            return ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", name, "NULL");
        }
        if (!_strnicmp(key, "SNK", 3)) {
            if (!unit->m_nCommander) { SNamedCfg* eq = (SNamedCfg*)g_pSim->m_pSimData->m_platforms.FindUnitEquipment(unit, key); return eq ? eq->m_pszModel : 0; } else { // sh3.exe 0x4b942b: jne to the commander arm, the lookup falls through
                strncpy(name, key, 3);
                char* r = ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", name, "NULL");
                if (*(int*)r != 'LLUN')
                    return r;
                return ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", "SNK_MASK", "NULL");
            }
        } else {
            char c = (char)tolower(key[0]);
            bool sensor = false;
            if (c == 'o' || c == 'r' || c == 'h' || c == 'n' || c == 'c' || c == 'd')
                sensor = true;
            if (!unit->m_nCommander) {   // the two lookups are written out in both arms, equipment first (sh3.exe 0x4b94df / 0x4b9541 test `sensor` twice)
                if (!sensor) { SNamedCfg* eq = (SNamedCfg*)g_pSim->m_pSimData->m_platforms.FindUnitEquipment(unit, key); return eq ? eq->m_pszModel : 0; }
                SNamedCfg* cfg = (SNamedCfg*)g_pSim->m_pSimData->m_platforms.FindUnitSensor(unit, key);
                return cfg ? cfg->m_pszModel : 0;
            }
            strncpy(name, key, 3);
            char* r = CP_RADAR_TURMS(key, ini->GetPrivateProfileStringPtr("PLAYER_SUBMARINE", name, 0));
            if (r)
                return r;
            if (!sensor) { SNamedCfg* eq = (SNamedCfg*)g_pSim->m_pSimData->m_platforms.FindUnitEquipment(unit, key); return eq ? eq->m_pszModel : 0; }
            SNamedCfg* cfg = (SNamedCfg*)g_pSim->m_pSimData->m_platforms.FindUnitSensor(unit, key);
            return cfg ? cfg->m_pszModel : 0;
        }
    }
}

extern SYSTEMTIME g_StartDate;      // 0x554a8c (defined below)
struct SRosterClass {           // SimData CClassRoster
    char _c00[0x08];
    char* m_pszClass;           // +08
    char _c0c[0x10 - 0x0c];
    long m_nDate;               // +10 date the class enters service
    char _c14[0x1c - 0x14];
    SNameEntry* m_pNames;       // +1c
};

// Registers every unit / class name that can appear in the mission (placed units, group
// members, random-group templates and all classes of every nation in service within 155 days)
// with the used-names map, so generated units get unique names.
// FUNCTION: SH3 0x004b95f0
void CMisUnitsConfig::RegisterUsedNames()
{
    MsgNet::TIDManager<MsgNet::IBaseObject>* mgr = MsgNet::GetDefaultIDManager();
    if (mgr)
        mgr->SetCrtWorld(0xff);
    long date, time, lastDate, lastTime;
    GetDateTimeFromSystemTime(&g_StartDate, &date, &time);
    AddMinutesToDateAndTime(date, time, 155 * 24 * 60, &lastDate, &lastTime);
    int i, j;
    for (i = 0; i < g_pSim->m_pMission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_pMission->m_units.m_data[i];
        SPlatformSkin* plat = (SPlatformSkin*)g_pSim->m_pSimData->m_platforms.FindPlatform(unit); STAB_DO(if (!plat) continue)   // MIS-05
        g_pSim->LoadUnit(unit->m_pszClass, plat->m_pszTexture, unit->m_eType, unit->m_nSide);
    }
    for (i = 0; i < g_pSim->m_pMission->m_groups.m_size; i++) {
        for (j = 0; j < g_pSim->m_pMission->m_groups.m_data[i]->m_units.m_size; j++) {
            CUnit* unit = g_pSim->m_pMission->m_groups.m_data[i]->m_units.m_data[j];
            SPlatformSkin* plat = (SPlatformSkin*)g_pSim->m_pSimData->m_platforms.FindPlatform(unit); STAB_DO(if (!plat) continue)   // MIS-05
            g_pSim->LoadUnit(unit->m_pszClass, plat->m_pszTexture, unit->m_eType, unit->m_nSide);
        }
    }
    for (i = 0; i < g_pSim->m_pMission->m_randomGroups.m_size; i++) {
        for (j = 0; j < g_pSim->m_pMission->m_randomGroups.m_data[i]->m_units.m_size; j++) {
            SRandomUnitDef* def = (SRandomUnitDef*)g_pSim->m_pMission->m_randomGroups.m_data[i]->m_units.m_data[j];
            if (def->m_pszClass) {
                SPlatformSkin* plat = (SPlatformSkin*)g_pSim->m_pSimData->m_platforms.FindPlatform(def->m_pszClass, (EUnitType)def->m_nType); STAB_DO(if (!plat) continue)   // MIS-05
                g_pSim->LoadUnit(def->m_pszClass, plat->m_pszTexture, def->m_nType, def->m_nSide);
            } else {
                CCountry* country = g_pSim->m_pSimData->m_roster.FindCountryByName(def->m_pszCountry); STAB_DO(if (!country) continue)   // MIS-05
                long side = def->m_nSide;
                TVector<void*> classes;
                classes.clear();
                country->FindClassRosterByType((EUnitType)def->m_nType, classes);
                for (int k = 0; k < classes.m_size; k++) {
                    SRosterClass* cls = (SRosterClass*)classes.m_data[k];
                    if (STAB_SEL(cls->m_nDate <= lastDate && cls->m_pNames, cls->m_nDate <= lastDate))   // MIS-05: roster class without a platform
                        g_pSim->LoadUnit(cls->m_pszClass, cls->m_pNames->m_pszNames,
                                         (int)cls->m_pNames->m_pszClass, side);
                }
            }
        }
    }
    for (i = 0; i < g_pSim->m_pSimData->m_roster.m_countries.m_size; i++) {
        SNationRoster* nation = (SNationRoster*)g_pSim->m_pSimData->m_roster.m_countries.m_data[i];
        long side = g_pSim->m_pSimData->m_sides.GetCountryDefSide(nation->m_pszName, date);
        for (j = 0; j < nation->m_lists[2].m_size; j++) {
            SRosterClass* cls = (SRosterClass*)nation->m_lists[2].m_data[j];
            if (STAB_SEL(cls->m_nDate <= lastDate && cls->m_pNames, cls->m_nDate <= lastDate)) {   // MIS-05
                SNameEntry* names = cls->m_pNames;
                g_pSim->LoadUnit(names->m_pszCountry, names->m_pszNames, (int)names->m_pszClass, side);
            }
        }
    }
    if (mgr)
        mgr->SetCrtWorldAsLocalMachine();
}

//
//
//
//
//
//

inline double UnitDistance(CUnit* a, CUnit* b)
{
    double d[3];
    d[0] = a->m_dX - b->m_dX;
    d[1] = a->m_dZ - b->m_dZ;
    d[2] = a->m_fY - b->m_fY;
    return sqrt(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
}
inline double ZoneDistance(CMapZone* a, CUnit* b)
{
    double d[3];
    d[0] = a->m_dX - b->m_dX;
    d[1] = a->m_dZ - b->m_dZ;
    d[2] = a->m_fY - b->m_fY;
    return sqrt(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
}

// Distance between two units in metres (scalar form; sh3.exe re-evaluates it at each use).
inline double UnitRange(CUnit* a, CUnit* b)
{
    double dx = a->m_dX - b->m_dX;
    double dz = a->m_dZ - b->m_dZ;
    float dy = a->m_fY - b->m_fY;
    return sqrt(dy * dy + dz * dz + dx * dx);
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//

// (ShowUnitObject's sweep callback is PageGame's CMessageFinder, SH3/MessageFinder.h; used in MisUnits.cpp)
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

extern SYSTEMTIME g_StartDate;

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//


// Registers the unit names of all nations with the name map (sea, sub and air units only).
// FUNCTION: SH3 0x004b9970
void CMisUnitsConfig::RegisterNationNames()
{
    MsgNet::TIDManager<MsgNet::IBaseObject>* mgr = MsgNet::GetDefaultIDManager();
    if (mgr)
        mgr->SetCrtWorld(0xff);
    for (int i = 0; i < g_pSim->m_pSimData->m_roster.m_countries.m_size; i++) {
        SNationRoster* nation = (SNationRoster*)g_pSim->m_pSimData->m_roster.m_countries.m_data[i];
        for (int k = 0; k < 4; k++) {
            if (k == 3)
                continue;
            for (int j = 0; j < nation->m_lists[k].m_size; j++) {
                SRosterUnit* u = nation->m_lists[k][j];
                int t = u->m_nType;
                if (t == 105 || t == 203 || t == 306 || t == 408)
                    continue;
                SNameEntry* n = u->m_pNames; STAB_DO(if (!n) continue)   // MIS-05 (RegisterNationNames)
                g_pSim->LoadUnit(n->m_pszCountry, n->m_pszNames, (int)n->m_pszClass, 0);
            }
        }
    }
    if (mgr)
        mgr->SetCrtWorldAsLocalMachine();
}

// Lets every kill-related objective and trigger look at a unit-destroyed event.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Instantiates the random groups the player has come close to (server only).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Books a kill: names map, contacts, the killer's tally and (for the player) the objectives.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

void __cdecl AddOrdersLogEntry(CGameSim* sim);   // 0x4769e0 (PageMissionOrder.cpp)

// One step of the mission logic: evolves the mission engine and runs all the mission rules
// with the same random seed, so that every machine computes the same result.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

void __cdecl CountCrewGrades(int* a, int* b, int* c);   // 0x440180 (SH3 CareerUtils.cpp)

// Starts the mission: network ids, mission engine, player settings files and radio messages.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//

// Sends the periodic logic update every 91 seconds of game time (server only).
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// ---------------------------------------------------------------------------
// Server side of the unit/group events: each one is broadcast as a MisNet message
// ---------------------------------------------------------------------------

//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//

//
//
//
//
//
//
//
//
//
//

extern const double g_dDespawnRange;      // 0x52a330
extern const double g_dSpawnRange;        // 0x52a338

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Per-step unit housekeeping: random groups, despawning, spawning (server only).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//

struct SKillerCtl { char _k00[0x174]; unsigned short m_nNetID; };   // controller 0x3420f55b

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// ---------------------------------------------------------------------------
// CGunTargeting: deck gun / AA gun of the player's boat (created by CSubTargeting)
// ---------------------------------------------------------------------------
unsigned long __cdecl SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to);   // 0x4b83b0 (Logging.cpp)
float __cdecl GetSpeedKnots(struct SUnitSim* unit);                       // 0x4b7f90 (Logging.cpp)

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

// .bss of this TU (0x554808; g_pSim 0x554a88 / g_StartDate 0x554a8c are MisUnits.cpp's)
char g_UnitSkin[0x280];          // 0x554808 texture name returned by GetUnitTexture
//
//
