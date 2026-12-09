// CampaignUtils.cpp -- the boat / campaign half of the career helpers (TU name is ours): code 0x4445d0-0x44647f, .rdata 0x520980-0x520a23,
// split from CareerUtils.cpp (ArrangeCrewForSide reloads the range bounds after FindFreeCrewSlot: another object).
// Image: sh3.exe.  In game terms: preparing the player's boat for a patrol or a new career --
// upgrade factors, crew count checks, moving the crew into another boat type's slots, the
// nearest friendly base, writing the boat's equipment to the player submarine file and Main.cfg,
// advancing the date in port, and loading the year's standard equipment.
// The declarations block below repeats CareerUtils.cpp's (same globals, same views).
#include "PagesC_ext.h"
#include "../CrewData.h"      // CCrewRange, CCrewMode, CCrewData g_CrewData (PageBarracks_ext.h's too)
#include "CareerUtils.h"
#include "MenuUtils.h"
#include "PageMessage.h"
#include <direct.h>
#include <math.h>
#include "../../Stability/Stability.h"
// ---- globals of other TUs (game info, owner unknown; see game/gameinfo_decls.h); the crew data are one object, g_CrewData (../GameShared.h)
#define g_CampaignMode g_CrewData.campaignMode  // 0x5f603c  nation / campaign index
extern CIniFile g_subIni_8;                     // 0x5fdf18  Patrols_0.cfg
// g_CrewRanges stays its own object here, not g_CrewData.ranges: PrepareCareerStart 0x440a7d keeps the bound across the counter stores.
extern CCrewRange g_CrewRanges[12];             // 0x56e720
extern CCrewRange g_CrewRanges2[12];            // 0x56e6c0
// Crew slots available per category and campaign (0x60 bytes per campaign).
struct CCrewQuota { struct { int count; int _4; } cat[12]; }; struct SSlotPos { int x, y; }; extern SSlotPos g_crewSlotPos[4][12];   // 0x5fd6b0 (gameinfo.cpp)
#define g_CrewQuota ((CCrewQuota*)&g_crewSlotPos[0][0].y)   // 0x5fd6b4.  FITTED (link name, fableL17): a view of gameinfo.cpp's object g_crewSlotPos[4][12] (0x5fd6b0, an {x, y} pair per campaign and crew category) from its first .y on; the "quota" is the .y column, and the original source presumably read g_crewSlotPos[mode][k].y.  Was an extern of its own that no object defines; same code (the relocation names g_crewSlotPos + 4).
extern int g_5fd91c;                            // 0x5fd91c  crew total
#define g_crew g_CrewData.recs                  // 0x5f6238  (GameShared.h's g_crew, a member of g_CrewData here)
#define g_crewExperience g_CrewData.f_56f2f8    // 0x56f2f8  [CREW_%d] "Experience"
struct CSimUnitU {              // CGameSim::m_7f8 as seen here
    char _pad_00[0x28];
    struct { char _pad[0x80]; float m_80; }* m_28;      // +0x28
    char _pad_2c[0x94 - 0x2c];
    float m_94;                 // +0x94
};

// Crew limits per submarine type: g_CrewData.modes (../GameShared.h CCrewMode, gameinfo's SSubmarineCfg fields);
// sh3.exe reloads the mode and counters after record stores (0x440430, 0x43ea60): one object with the records.
#define g_submarineCfg g_CrewData.modes         // 0x5fd330
#define g_nOfficers g_CrewData.i_5fcdfc         // 0x5fcdfc  crew per grade (gameinfo); 0x1a1.. "Not enough officers!"
#define g_nPettyOfficers g_CrewData.i_5fce00    // 0x5fce00
#define g_nSeamen g_CrewData.i_5fce04           // 0x5fce04
extern int g_startHour;                         // 0x5f5fc0
extern int g_startMinute; struct SCareerMedals; extern SCareerMedals g_5f5fc8;   // 0x5f5fc4; 0x5f5fc8 (game/gameinfo.cpp: the days in base, then the awarded medals, one object)
#define g_daysAtBase (*(int *)&g_5f5fc8)        // 0x5f5fc8
void UpdateCareerAfterDays();                   // 0x442760
extern int g_gameMode;                          // 0x5fd914  0..7: career / single mission / museum / custom
extern CIniFile g_playerSubIni_7;               // 0x5fed58  (gameinfo.cpp)
extern int g_subVersion;                        // 0x5f6040
#include "../../Menu/RadioReports.h"
extern CRadioReports* g_pRadioReports;          // 0x55408c (PageNetClassament.cpp)
extern char g_BoatNames[][5][0x100];            // 0x53d2d8 (campaign, version): "SSTypeIIA"...
// SimData CUnit (opaque in SimData.h) as read here.
struct CUnitPosZ {
    char _pad_0[8];
    double m_long;                              // +0x08
    double m_lat;                               // +0x10
    char _pad_18[0x78 - 0x18];
    float m_heading;                            // +0x78
};

#define GIC() (g_pGame->m_sim->m_gameInfo)

// FITTED: the inline FindCrewSlotForQual both career objects saw.  LoadPlayerSubmarine and SetCampaignDate keep
// comp/slot in the frame slots of dead locals, which cl does only when it has the callee's body (the address does
// not escape); with a declaration only both lose MATCH.  Its out-of-line copy folds into CareerUtils' 0x43df60.
inline void FindCrewSlotForQual(int* comp, int* slot, int qual)
{
    for (*comp = 0; *comp < 11; (*comp)++) {
        for (*slot = 0; *slot < GIC()->m_comps[g_CampaignMode][*comp].m_count; (*slot)++) {
            if (GIC()->m_comps[g_CampaignMode][*comp].m_slots[*slot] == qual) {
                *comp = GIC()->m_comps[g_CampaignMode][*comp].m_type;
                return;
            }
        }
    }
    *comp = -1;
    *slot = -1;
}

// The career (CCareer, CGameSim+0x83c) with the fields used by the boat upgrades.
// (CCareer: ../GameShared.h)
#define CareerU() ((CCareer*)g_pGame->m_sim->m_gameInfo)
// The player's boat object (sub-object 0x2e7a6593 of CGameSim::m_7f8) with the fields scaled here.
struct CBoatU {
    char _pad_0[0x1a4];
    float m_1a4;                                // +0x1a4
    char _pad_1a8[0x310 - 0x1a8];
    float m_310;                                // +0x310
    char _pad_314[0x318 - 0x314];
    float m_318;                                // +0x318
    float m_31c;                                // +0x31c
    char _pad_320[0x398 - 0x320];
    double m_398;                               // +0x398
    double m_3a0;                               // +0x3a0
};

// Applies the career's hull and engine upgrade levels to the player's boat object: the two
// doubles at +0x398 / +0x3a0 are multiplied by the hull factor of the level, +0x318 by the
// engine factor and +0x310 by its cube, then +0x1a4 / +0x31c are recomputed from them.  What the
// boat fields are (hit points, power, ...) is not established here.  The hull test compares the
// level with 0x4ef, an upgrade string id, as the original does.
// FUNCTION: SH3 0x004445d0
void ResetCampaignState()
{
    CBoatU* boat = (CBoatU*)g_pGame->m_sim->m_player->FindSubObjectByID(0, 0x2e7a6593, 0);
    if (!boat)
        return;
    if (CareerU()->m_upgrades[1] >= 0x4ef) {
        boat->m_398 *= CareerU()->m_equip[1].m_value[CareerU()->m_upgrades[1] - 0x4ef];
        boat->m_3a0 *= CareerU()->m_equip[1].m_value[CareerU()->m_upgrades[1] - 0x4ef];
    }
    if (CareerU()->m_upgrades[0] > 0) {
        boat->m_318 *= CareerU()->m_equip[0].m_value[CareerU()->m_upgrades[0] - 0x4ec];
        float* f = &CareerU()->m_equip[0].m_value[CareerU()->m_upgrades[0] - 0x4ec]; float k = *f; boat->m_310 = boat->m_310 * (k * (k * *f));  // cube: one factor read through the pointer
        float a = boat->m_318;
        boat->m_31c = boat->m_1a4 = boat->m_310 / (((a < 0 ? -a : a) + 1.0f) * boat->m_318 * a);
    }
}


// Checks the crew counts per class against the limits of boat type `side' (NrMinOff / NrMinPO /
// NrMinSeamen, NrMaxOff / NrMaxPO / NrMaxSeamen) and shows the matching message (menu strings
// 0x1a1..0x1a6).  Returns true when the counts are fine or only a minimum is violated, false when
// a maximum is exceeded (the asymmetry is the original's).
// FUNCTION: SH3 0x00444720
bool CheckCampaignDate(int side)
{
    if (g_nOfficers < g_submarineCfg[side].m_nrMinOff) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a1));
        return true;
    }
    if (g_nPettyOfficers < g_submarineCfg[side].m_nrMinPO) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a2));
        return true;
    }
    if (g_nSeamen < g_submarineCfg[side].m_nrMinSeamen) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a3));
        return true;
    }
    if (g_nOfficers > g_submarineCfg[side].m_nrMaxOff) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a4));
        return false;
    }
    if (g_nPettyOfficers > g_submarineCfg[side].m_nrMaxPO) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a5));
        return false;
    }
    if (g_nSeamen > g_submarineCfg[side].m_nrMaxSeamen) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a6));
        return false;
    }
    return true;
}

// The same checks for the current campaign's boat; false (after the message) on any violation,
// so the career cannot be started with too few or too many crew in a class.
// FUNCTION: SH3 0x004447f0
bool CheckCareerStart()
{
    if (g_nOfficers < g_submarineCfg[g_CampaignMode].m_nrMinOff) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a1));
        return false;
    }
    if (g_nPettyOfficers < g_submarineCfg[g_CampaignMode].m_nrMinPO) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a2));
        return false;
    }
    if (g_nSeamen < g_submarineCfg[g_CampaignMode].m_nrMinSeamen) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a3));
        return false;
    }
    if (g_nOfficers > g_submarineCfg[g_CampaignMode].m_nrMaxOff) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a4));
        return false;
    }
    if (g_nPettyOfficers > g_submarineCfg[g_CampaignMode].m_nrMaxPO) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a5));
        return false;
    }
    if (g_nSeamen > g_submarineCfg[g_CampaignMode].m_nrMaxSeamen) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x1a6));
        return false;
    }
    return true;
}


inline int MapRankIndexI(int i) { int map[14] = { 0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11 }; return map[i]; }   // MapRankIndex as ArrangeCrewForSide inlines it (13 values: an explicit 14th 0 lets cl hoist the stores out of the loop)
// The crew quota table as an int array: [side*12 + k][0..1] (0x5fd6b0; g_CrewQuota is [..][1]).
#define QUOTAZ(s12, k, f) (((int*)g_CrewQuota)[((s12) + (k)) * 2 + (f) - 1])

// Moves the crew records into the slot ranges of submarine type `side` (when changing boats);
// a member that does not fit gets a free slot, or the "no room" message.
// FUNCTION: SH3 0x004448b0 (the table's 13-value initializer (implicit 14th 0) keeps its stores in the swap loop as sh3.exe, the 14-value one is hoisted and the loop unrolled; `s12' gives the [side*12 + k] quota indexing; [8].last after the firsts as InitCrewRanges; the message per site; both range bounds are re-read after each FindFreeCrewSlot call: that callee is CareerUtils.cpp's, not this object's (codegen-recipes items 101, 116))
void ArrangeCrewForSide(int side)
{
    SCrewRec tmp;
    int s12 = side * 12;
    g_CrewRanges2[0].last = QUOTAZ(s12, 0, 1) + 13;
    g_CrewRanges2[1].last = QUOTAZ(s12, 1, 1) + 28;
    g_CrewRanges2[2].last = QUOTAZ(s12, 2, 1) + 30;
    g_CrewRanges2[3].last = QUOTAZ(s12, 3, 1) + 33;
    g_CrewRanges2[4].last = QUOTAZ(s12, 4, 1) + 43;
    g_CrewRanges2[5].last = QUOTAZ(s12, 5, 1) + 53;
    g_CrewRanges2[6].last = QUOTAZ(s12, 6, 1) + 67;
    g_CrewRanges2[7].last = QUOTAZ(s12, 7, 1) + 83;
    g_CrewRanges2[0].first = 13;
    g_CrewRanges2[1].first = 28;
    g_CrewRanges2[2].first = 30;
    g_CrewRanges2[3].first = 33;
    g_CrewRanges2[4].first = 43;
    g_CrewRanges2[5].first = 53;
    g_CrewRanges2[6].first = 67;
    g_CrewRanges2[7].first = 83;
    g_CrewRanges2[8].first = 99;
    g_CrewRanges2[8].last = QUOTAZ(s12, 8, 1) + 99;
    if (side == 0 || side == 3)
        g_CrewRanges2[9].last = 20;
    else
        g_CrewRanges2[9].last = g_CrewQuota[side].cat[9].count + 17;
    g_CrewRanges2[10].first = 20;
    g_CrewRanges2[9].first = 17;
    g_CrewRanges2[10].last = g_CrewQuota[side].cat[10].count + 20;
    g_CrewRanges2[11].first = 107;
    g_CrewRanges2[11].last = g_CrewQuota[side].cat[11].count + 107;
    if (side == 0 || side == 3) {
        for (int i = 0; i < 12; i++) {
            int r = MapRankIndexI(i);
            if (g_crew[i].id == -1 && QUOTAZ(s12, r, 0)) {
                tmp = g_crew[i];
                g_crew[i] = g_crew[10];
                g_crew[10] = tmp;
            }
        }
    }
    for (int k = 0; k < 12; k++) {
        for (int j = g_CrewRanges2[k].last; j < g_CrewRanges[k].last; j++) {
            if (g_crew[j].id != -1 && g_CrewQuota[g_CampaignMode].cat[k].count) {
                int f = FindFreeCrewSlot(side);
                if (f == -1) {
                    g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x61));
                    return;
                }
                tmp = g_crew[j];
                g_crew[j] = g_crew[f];
                g_crew[f] = tmp;
            }
        }
        for (int j = g_CrewRanges[k].last; j < g_CrewRanges2[k].last; j++) {
            if (g_crew[j].id != -1 && g_CrewQuota[g_CampaignMode].cat[k].count) {
                int f = FindFreeCrewSlot(side);
                if (f == -1) {
                    g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x61));
                    return;
                }
                tmp = g_crew[j];
                g_crew[j] = g_crew[f];
                g_crew[f] = tmp;
            }
        }
    }
}

// A unit of the mission objectives as FindNearbyBase reads it (SimData CUnit).
struct CObjUnitZ {
    char _pad_0[8];
    double m_x;                 // +0x08
    double m_z;                 // +0x10
    float m_y;                  // +0x18
    char _pad_1c[0x4c - 0x1c];
    int m_type;                 // +0x4c  0x197: base
    char _pad_50[0x5c - 0x50];
    int m_side;                 // +0x5c
    char _pad_60[0xa4 - 0x60];
    int m_startDate;            // +0xa4
    int m_startTime;            // +0xa8
    int m_endDate;              // +0xac
    int m_endTime;              // +0xb0
};
struct CObjGroupZ { char _pad_0[0x28]; CObjUnitZ** m_units; int m_count; };
struct CObjectivesZ {
    char _pad_0[0x27a0];
    CObjGroupZ** m_groups;      // +0x27a0
    int m_nGroups;              // +0x27a4
    char _pad_27a8[0x27b0 - 0x27a8];
    CObjUnitZ** m_units;        // +0x27b0
    int m_nUnits;               // +0x27b4
};
inline double UnitDistance(CObjUnitZ* a, CObjUnitZ* b)
{
    double dx = a->m_x - b->m_x;
    double dz = a->m_z - b->m_z;
    float dy = a->m_y - b->m_y;
    return sqrt(dy * dy + dz * dz + dx * dx);
}
struct CBaseUnitD;

// Returns a friendly base (unit type 0x197 of the player's side) within `range` of the player
// that exists at date/time, or NULL.
// FUNCTION: SH3 0x00444ca0
CBaseUnitD* FindNearbyBase(int player, struct CMissionObjectives* objectives, int date, int time, float range)
{
#define objs ((CObjectivesZ*)objectives)
    CObjUnitZ* p = (CObjUnitZ*)player;
    if (!p)
        return NULL;
    int i;
    for (i = 0; i < objs->m_nUnits; i++) {
        CObjUnitZ* u = objs->m_units[i];
        if (u->m_type == 0x197 && u->m_side == p->m_side && !(UnitDistance(u, p) > range)) {
            int start = u->m_startDate;
            int end = u->m_endDate;
            if (date >= start && date <= end && (date != start || time >= u->m_startTime) &&
                (date != end || time <= u->m_endTime))
                return (CBaseUnitD*)u;
        }
    }
    for (i = 0; i < objs->m_nGroups; i++) {
        CObjGroupZ* g = objs->m_groups[i];
        for (int j = 0; j < g->m_count; j++) {
            CObjUnitZ* u = g->m_units[j];
            if (u->m_type == 0x197 && u->m_side == p->m_side && !(UnitDistance(u, p) > range)) {
                int start = u->m_startDate;
                int end = u->m_endDate;
                if (date >= start && date <= end && (date != start || time >= u->m_startTime) &&
                    (date != end || time <= u->m_endTime))
                    return (CBaseUnitD*)u;
            }
        }
    }
    return NULL;
#undef objs
}

extern CIniFile g_MainCfg;                      // Main.cpp, 0x544698
// The special equipment names are looked up by the upgrade's string id (CCareer::m_upgrades[i])
// minus the string id of the first entry of its [EQUIP%d] / [SPECIAL%d] section.

// Writes the player's boat (type, equipment, special equipment, departure point) into the
// player submarine settings and Main.cfg. (The base string id is an `int id` local: needed for the register choice.)
// Main.cfg [PLAYER]: SubmarineType, SubmarineVersion, CurrentYear, ConingTower and the mount ids
// M01, A01, A02, S01..S03 (-1 empty, -100 not available).  The player submarine file
// [PLAYER_SUBMARINE]: ClassName, UnitName, Z01 (conning tower), the mount equipment names, E01/E02,
// and the special equipment keys SNK / SNK_MASK, H01 / H02, N01, R01, C01, BLD, ALB, TAR, each
// written only when the boat has the crew station for it (FindCrewSlotForQual) and the upgrade is
// fitted; "NULL" otherwise.  In career modes the patrol area and the departure point are written too.
STAB_SWITCH(FixDepartureBaseLookup, 1)  // SH3A-19
STAB_SWITCH(FixMissingAmmoTable, 1)     // SH3A-20
STAB_SWITCH(FixRadarModelLookup, 1)     // SH3A-21
// FUNCTION: SH3 0x00444e80
void LoadPlayerSubmarine(bool a)
{
    g_MainCfg.SetPrivateProfileInt("PLAYER", "SubmarineType", g_CampaignMode, NULL);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "SubmarineVersion", g_subVersion, NULL);
    g_playerSubIni_7.DeleteSection("PLAYER_SUBMARINE");
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "ClassName", GIC()->m_subClassName, NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "UnitName", GIC()->m_subUnitName, NULL);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "CurrentYear", g_startYear, NULL);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "ConingTower", GIC()->m_coningTower, NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "Z01", GIC()->m_gunCfg[0].m_dummy[GIC()->m_coningTower], NULL);
    char keys[7][4] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
    for (int k = 1; k < 7; k++) {
        if (GIC()->m_guns[k] == -1) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[k], "NULL", NULL);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[k], -1, NULL);
        } else if (GIC()->m_guns[k] == -100) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[k], "NULL", NULL);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[k], -100, NULL);
        } else {
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[k], GIC()->m_guns[k], NULL);
            for (int i = 0; i < GIC()->m_gunCfg[k].m_nbGuns; i++)
                if (GIC()->m_gunCfg[k].m_idx[i] == GIC()->m_guns[k])
                    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[k], GIC()->m_gunCfg[k].m_dummy[i], NULL);
        }
    }
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "E01", GIC()->m_e0[0], NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "E02", "NULL", NULL);
    int slot = -1;
    int comp = -1;
    FindCrewSlotForQual(&comp, &slot, 0x19);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "SNK", "NULL", NULL);
    if (comp != -1 && slot != -1) {
        if (GIC()->m_upgrades[7] > 0) {
            int n;
            if (g_CampaignMode == 1)
                n = 0;
            else if (g_CampaignMode == 2 && g_subVersion == 3)
                n = 2;
            else
                n = 1;
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "SNK", GIC()->m_equip[0].m_name[2][n], NULL);
        } else {
            int ver = g_subVersion;
            int mode = g_CampaignMode;
            int idx;
            for (idx = 0; idx < 12; idx++)
                if (g_subAmmoCfg[idx].m_type == mode && g_subAmmoCfg[idx].m_version == ver)
                    break;
            // SH3A-20 (B, FixMissingAmmoTable): no [SUBMARINE_AMMO] entry for the boat (idx 12): no SNK_MASK
            if (idx < 12 || !STAB_FIX(FixMissingAmmoTable))
                g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "SNK_MASK", g_subAmmoCfg[idx].m_snkMask, NULL);
        }
    }
    FindCrewSlotForQual(&comp, &slot, 4);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "H01", "NULL", NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "H02", "NULL", NULL);
    if (comp != -1 && slot != -1) {
        if (GIC()->m_upgrades[2] == 0x4f6 || GIC()->m_upgrades[2] == 0x4f8) {
            int i;
            for (i = 0; i < 3; i++)
                if (GIC()->m_equip[2].m_sub[GIC()->m_upgrades[2] - 0x4f6][i] == g_CampaignMode)
                    break;
            if (i != 3)
                g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "H01",
                                                         GIC()->m_equip[2].m_name[GIC()->m_upgrades[2] - 0x4f6][i], NULL);
        } else if (GIC()->m_upgrades[2] == 0x4f7) {
            int i;
            for (i = 0; i < 2; i++)
                if (GIC()->m_equip[2].m_sub[GIC()->m_upgrades[2] - 0x4f6][i] == g_CampaignMode)
                    break;
            if (i != 2)
                g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "H02",
                                                         GIC()->m_equip[2].m_name[GIC()->m_upgrades[2] - 0x4f6][i], NULL);
        }
    }
    FindCrewSlotForQual(&comp, &slot, 0x29);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "N01", "NULL", NULL);
    if (comp != -1 && slot != -1 && GIC()->m_upgrades[3] > 0)
        g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "N01", GIC()->m_equip[3].m_name[GIC()->m_upgrades[3] - 0x4f9][0], NULL);
    FindCrewSlotForQual(&comp, &slot, 6);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "R01", "NULL", NULL);
    if (comp != -1 && slot != -1 && GIC()->m_upgrades[4] > 0) {
        int i;
        for (i = 0; i < 2; i++)
            if (GIC()->m_equip[4].m_sub[GIC()->m_upgrades[4] - 0x4fb][i] == g_CampaignMode)
                break;
        // SH3A-21 (B, FixRadarModelLookup): the radar's entry does not list the boat type (i == 2): no
        // model, as for the hydrophone (the original wrote the entry's third name)
        if (i != 2 || !STAB_FIX(FixRadarModelLookup))
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "R01",
                                                     GIC()->m_equip[4].m_name[GIC()->m_upgrades[4] - 0x4fb][i], NULL);
    }
    FindCrewSlotForQual(&comp, &slot, 0x28);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "C01", "NULL", NULL);
    if (comp != -1 && slot != -1 && GIC()->m_upgrades[5] > 0)
        g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "C01", GIC()->m_equip[5].m_name[GIC()->m_upgrades[5] - 0x500][0], NULL);
    FindCrewSlotForQual(&comp, &slot, 0x2a);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "BLD", "NULL", NULL);
    if (comp != -1 && slot != -1 && GIC()->m_upgrades[6] > 0)
        g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "BLD", GIC()->m_equip[6].m_name[GIC()->m_upgrades[6] - 0x504][0], NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "ALB", "NULL", NULL);
    if (GIC()->m_upgrades[10] > 0)
        g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "ALB", GIC()->m_special[0].m_name[GIC()->m_upgrades[10] - 0x517][0], NULL);
    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "TAR", "NULL", NULL);
    if (GIC()->m_upgrades[11] > 0)
        g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "TAR", GIC()->m_special[1].m_name[GIC()->m_upgrades[11] - 0x519][0], NULL);
    if (g_gameMode == 1 || g_gameMode == 7) {
        if (a)
            UpdatePortDate();
        if (GIC()->m_crtPort != -1) {
            if (strcmpi(GIC()->m_patrolArea, "NULL"))
                g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", "PatrolArea", GIC()->m_patrolArea, NULL);
            int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
            GIC()->m_crtPort = GIC()->m_startLocation;
            int b;
            for (b = 0; b < GIC()->m_flotillas[flot].m_nbBases; b++)
                if (GIC()->m_startLocation == GIC()->m_flotillas[flot].m_base[b] - 750)
                    break;
            // SH3A-19 (B, FixDepartureBaseLookup): the home base is not in the flotilla's base list
            // (b == m_nbBases, an unset slot): keep the stored departure point and write it back.
            if (b == GIC()->m_flotillas[flot].m_nbBases && STAB_FIX(FixDepartureBaseLookup)) {
                // A2-B-03: only a point that was ever set (a new career has 0 / 0): else the file keeps its
                // last departure point, as the original's failed unit lookup left it
                if (GIC()->m_departurePointLong != 0.0 || GIC()->m_departurePointLat != 0.0) {
                    g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", GIC()->m_departurePointLong, NULL);
                    g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", GIC()->m_departurePointLat, NULL);
                    g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", GIC()->m_departurePointHeading, NULL);
                }
                g_playerSubIni_7.SaveFile(false);
                g_MainCfg.SaveFile(false);
                return;
            }
            GIC()->m_departurePointLong = GIC()->m_flotillas[flot].m_departurePointLong[b];
            GIC()->m_departurePointLat = GIC()->m_flotillas[flot].m_departurePointLat[b];
            GIC()->m_departurePointHeading = GIC()->m_flotillas[flot].m_heading[b];
            CMission mission;
            mission.Deserialize("data/Campaigns/Campaign/Campaign_LND.mis");
            int id = GIC()->m_flotillas[flot].m_base[b]; CUnitPosZ* unit = (CUnitPosZ*)mission.FindUnitByName(g_MenuStrings.GetString(id), NULL);
            if (unit) {
                g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", unit->m_long, NULL);
                g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", unit->m_lat, NULL);
                g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", unit->m_heading, NULL);
            }
        } else {
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", GIC()->m_departurePointLong, NULL);
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", GIC()->m_departurePointLat, NULL);
            g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", GIC()->m_departurePointHeading, NULL);
        }
    }
    g_playerSubIni_7.SaveFile(false);
    g_MainCfg.SaveFile(false);
}

// Spends `days' more days in port: adds them to g_daysAtBase and to the career date and time.
// A date past 9 May 1945 (19450509, the end of the war) is refused with a message.  The flotilla
// list is then rebuilt for the new date.
STAB_SWITCH(FixRefusedPortDays, 0)      // SH3A-34
// FUNCTION: SH3 0x00445a60
void AdvanceCareerDays(int days)
{
    long date, time;
    g_daysAtBase += days;
    AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay, g_startHour * 100 + g_startMinute,
                            days * 1440, &date, &time);
    if (date > 19450509) {
        g_pMessageBox->ShowOK(NULL, g_MenuStrings.GetString(0x79d));
        // SH3A-34 (B, FixRefusedPortDays): refused days are not counted as spent in port (the original kept
        // them in g_daysAtBase, which could cancel the mandatory port stay)
        if (STAB_FIX(FixRefusedPortDays))
            g_daysAtBase -= days;
        return;
    }
    g_startYear = date / 10000;
    g_startMonth = (date - g_startYear * 10000) / 100;
    g_startDay = date - (g_startYear * 100 + g_startMonth) * 100;
    g_startHour = time / 100;
    g_startMinute = time - g_startHour * 100;
    UpdateCareerAfterDays();
}

// One special equipment upgrade: the crew slot of qualification q and the upgrade level u.
#define SETUPGZ(q, i, u) \
    FindCrewSlotForQual(&comp, &slot, q); \
    if (comp != -1 && slot != -1) { \
        if (u < 0) { \
            GIC()->m_compCrew[comp][slot] = -1; \
            GIC()->m_upgrades[i] = -1; \
        } else { \
            GIC()->m_compCrew[comp][slot] = q; \
            GIC()->m_upgrades[i] = u; \
        } \
    } else if (u < 0) \
        GIC()->m_upgrades[i] = -1;

// Sets up the player's boat for the career date: boat type, compartments, the upgrades and
// equipment of the year (torpedo room configuration), then loads the player submarine.
// The per-year table is g_subAmmoCfg[idx] (the entry of this campaign / boat version), row
// yi = year - its first year: [0] engine, [1] hull, [2..7] special equipment levels (negative:
// none) and the guns row (conning tower, then mounts 1..6).  Every compartment slot is first reset
// to -100 (no slot) and then to the boat's slot layout.  In career modes a random patrol area of
// the flotilla is picked (one of five for the year and month).
// The upgrade levels of the year are read in index form, g_subAmmoCfg[idx].m_upgrades[yi][k] at every use
// (the original folds the symbol into each access: [esi+sym+off]; a named `int* upg` pointer gives
// `add esi,sym` instead, codegen-recipes item 13), hence the `upg` macro.  The ver/mode locals fix the
// edx/ecx loads of the g_subAmmoCfg search (as in LoadPlayerSubmarine); the `< 0` blocks come first in
// SETUPGZ and for upg[4] (branch layout); slot is initialised before comp (store order).
// FUNCTION: SH3 0x00445b60
void SetCampaignDate(int a)
{
    strcpy(GIC()->m_subClassName, g_BoatNames[g_CampaignMode][g_subVersion]);
    int idx;
    int ver = g_subVersion; int mode = g_CampaignMode;
    for (idx = 0; idx < 12; idx++)
        if (g_subAmmoCfg[idx].m_type == mode && g_subAmmoCfg[idx].m_version == ver) break;
    int year = g_startYear;
    for (int c = 0; c < 11; c++) {
        int s;
        for (s = 0; s < 15; s++)
            GIC()->m_compCrew[c][s] = -100;
        for (s = 0; s < GIC()->m_comps[g_CampaignMode][c].m_count; s++)
            GIC()->m_compCrew[c][s] = GIC()->m_comps[g_CampaignMode][GIC()->m_comps[g_CampaignMode][c].m_type].m_slots[s];
    }
    // SH3A-20 (B, FixMissingAmmoTable): no [SUBMARINE_AMMO] entry for the boat (idx 12) or no row for the
    // year: keep the previous engine, hull, special equipment, tower and mounts (their crew stations are
    // set again as usual) instead of reading past the tables.
    bool noRow = STAB_FIX(FixMissingAmmoTable)
              && (idx >= 12 || year - g_subAmmoCfg[idx].m_year[0] < 0
                  || year - g_subAmmoCfg[idx].m_year[0] >= StabClamp(g_subAmmoCfg[idx].m_nbYears, 1, 10));
    int keepUpg[10];
    int keepGuns[7];
    if (noRow) {
        keepUpg[0] = GIC()->m_upgrades[0];
        keepUpg[1] = GIC()->m_upgrades[1];
        for (int u = 2; u < 10; u++)
            keepUpg[u] = u < 8 ? GIC()->m_upgrades[u] : -100;
        keepGuns[0] = GIC()->m_coningTower;
        for (int g = 1; g < 7; g++)
            keepGuns[g] = GIC()->m_guns[g];
    }
    int yi = noRow ? 0 : year - g_subAmmoCfg[idx].m_year[0];
    if (g_gameMode == 1 || g_gameMode == 7) {
        int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
        int fy = year - GIC()->m_flotillas[flot].m_date[0];
        int r = (int)(5.0 * (Random32() * 2.3283064365386963e-10));
        strcpy(GIC()->m_patrolArea, GIC()->m_flotillas[flot].m_months[fy][g_startMonth - 1][g_CampaignMode][r]);
    }
#define upg (noRow ? keepUpg : g_subAmmoCfg[idx].m_upgrades[yi])   // index form at every use (see above); SH3A-20
    if (upg[0] >= 0)
        GIC()->m_upgrades[0] = upg[0];
    else
        GIC()->m_upgrades[0] = -1;
    if (upg[1] >= 0)
        GIC()->m_upgrades[1] = upg[1];
    else
        GIC()->m_upgrades[1] = -1;
    int slot = -1;
    int comp = -1;
    FindCrewSlotForQual(&comp, &slot, 4);
    if (comp != -1 && slot != -1) {
        if (upg[2] >= 0) {
            GIC()->m_compCrew[comp][slot] = 4;
            GIC()->m_upgrades[2] = upg[2];
        } else {
            GIC()->m_compCrew[comp][slot] = -1;
            GIC()->m_upgrades[2] = -1;
        }
        FindCrewSlotForQual(&comp, &slot, 0x2b);
        STAB_DO(if (comp != -1 && slot != -1) GIC()->m_compCrew[comp][slot] = (upg[2] < 0 ? upg[2] : 0x2b)) STAB_ORIG(GIC()->m_compCrew[comp][slot] = upg[2] < 0 ? upg[2] : 0x2b)   // SH3A-02: station 0x2b missing: m_compCrew[-1][-1]
    } else if (upg[2] < 0)
        GIC()->m_upgrades[2] = -1;
    SETUPGZ(0x29, 3, upg[3])
    FindCrewSlotForQual(&comp, &slot, 6);
    if (comp != -1 && slot != -1) {
        if (upg[4] < 0) {
            GIC()->m_compCrew[comp][slot] = -1;
            GIC()->m_upgrades[4] = -1;
        } else {
            GIC()->m_compCrew[comp][slot] = 6;
            GIC()->m_upgrades[4] = upg[4];
        }
        FindCrewSlotForQual(&comp, &slot, 3);
        STAB_DO(if (comp != -1 && slot != -1) GIC()->m_compCrew[comp][slot] = (upg[4] < 0 ? upg[4] : 3)) STAB_ORIG(GIC()->m_compCrew[comp][slot] = upg[4] < 0 ? upg[4] : 3)   // SH3A-02: station 3 missing
    } else if (upg[4] < 0)
        GIC()->m_upgrades[4] = -1;
    SETUPGZ(0x28, 5, upg[5])
    SETUPGZ(0x2a, 6, upg[6])
    SETUPGZ(0x19, 7, upg[7])
    GIC()->m_coningTower = noRow ? keepGuns[0] : g_subAmmoCfg[idx].m_guns[yi][0];   // SH3A-20
    for (int k = 1; k < 7; k++) {
        GIC()->m_guns[k] = noRow ? keepGuns[k] : g_subAmmoCfg[idx].m_guns[yi][k];
        CheckEquipmentCrewSlot(k);
    }
    LoadPlayerSubmarine((bool&)a);   // the original pushes the whole dword (a is probably a bool too)
}
#undef upg
