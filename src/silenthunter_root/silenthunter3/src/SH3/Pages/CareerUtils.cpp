// CareerUtils.cpp -- career / campaign helpers.  TU name reconstructed; code 0x43deb0-0x4445cf (0x4445d0-0x44647f: CampaignUtils.cpp),
// .rdata 0x5207cc-0x52097f ("German", "English", "%s\\data\\cfg\\Careers..." ...).  Image: sh3.exe.
//
// What lives here, in game terms: the bookkeeping that runs between patrols of a career --
// crew promotion / qualification candidates after a patrol, crew slot ranges per campaign,
// the career date (days in port, flotilla availability and base moves), the patrol start /
// end records and the files under <user>\data\cfg\Careers\<player>\ (Patrols_0.cfg,
// Careers_0.cfg, Crew_Career_<n>0.cfg).  The career state itself is CCareer (GameShared.h,
// owned by game/gameinfo.cpp), reached through GIC() = g_pGame->m_sim->m_gameInfo.
// Dates are packed as yyyymmdd ints and times as hhmm (or hhmmss) ints throughout.
#include "PagesC_ext.h"
#include "../CrewData.h"      // CCrewRange, g_CrewRanges, g_crewSlotPos
#include "CareerUtils.h"
#include "MenuUtils.h"
#include "PageMessage.h"
#include <direct.h>
#include <math.h>
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP4)
#include "../../CommunityPatches/CPHsieCrew.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_CAREER_COUNT_GRADES()
#define CP_CAREER_NULL_GRID(baseName)
#endif
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig (CGameSim::m_units): the radio log m_log2
#if defined(SH3MOD_ENABLED)                 // the mod API's career role and events (docs/modernization/MOD_API_STEP5_WORKPLAN.md G2)
#include "../../ModApi/ModHooks.h"
#include "../../ModApi/ModFilterHooks.h"
static __declspec(noinline) void ModCareerPatrolResult(int career, int patrol, const int* maxima, int promotionsMax);
static __declspec(noinline) void ModCareerOrders(int flot, int year);
static __declspec(noinline) void ModCareerSaved();
// StartNewPatrol: the owner's PatrolResult, after the game's crew medals (capped by q*) and promotions (by n)
#define CAREERMOD_PATROL_RESULT(career, patrol, q0, q1, q2, q3, q6, q7, q8, n) \
    if (SH3MOD_OWNED(SH3OV_CAREER)) { int careerModMax[7] = { q0, q1, q2, q3, q6, q7, q8 }; ModCareerPatrolResult(career, patrol, careerModMax, n); }
// UpdateCareerRank: the owner's PatrolOrders, after the game's draw
#define CAREERMOD_ORDERS(flot, year)        if (SH3MOD_OWNED(SH3OV_CAREER)) ModCareerOrders(flot, year);
// ::SaveCareer's end: SH3EV_CAREER_SAVED
#define CAREERMOD_SAVED()                   if (SH3MOD_LISTENING(SH3EV_CAREER_SAVED)) ModCareerSaved();
// (part 3) SH3F_PROMOTION, SH3F_MEDAL (StartNewPatrol, before the game's caps by the men it finds), SH3F_PATROL_ORDERS
// (UpdateCareerRank's index r), SH3F_REFIT_TIME (UpdatePortDate's days in base)
static __declspec(noinline) void ModCareerPromotions(int career, int patrol);
static __declspec(noinline) void ModCareerCrewMedals(int career, int patrol);
static __declspec(noinline) int ModCareerOrdersPick(int flot, int year, int r);
static __declspec(noinline) int ModCareerRefitDays(int career, int days);
#define CAREERMOD_PROMOTIONS(career, patrol) if (SH3MOD_FILTERING(SH3F_PROMOTION)) ModCareerPromotions(career, patrol);
#define CAREERMOD_CREW_MEDALS(career, patrol) if (SH3MOD_FILTERING(SH3F_MEDAL)) ModCareerCrewMedals(career, patrol);
#define CAREERMOD_ORDERS_PICK(flot, year, r) (SH3MOD_FILTERING(SH3F_PATROL_ORDERS) ? ModCareerOrdersPick(flot, year, r) : (r))
#define CAREERMOD_REFIT(career, days)       (SH3MOD_FILTERING(SH3F_REFIT_TIME) ? ModCareerRefitDays(career, days) : (days))
#else                                       // VC7.1: the game's code only
#define CAREERMOD_PATROL_RESULT(career, patrol, q0, q1, q2, q3, q6, q7, q8, n)
#define CAREERMOD_ORDERS(flot, year)
#define CAREERMOD_SAVED()
#define CAREERMOD_PROMOTIONS(career, patrol)
#define CAREERMOD_CREW_MEDALS(career, patrol)
#define CAREERMOD_ORDERS_PICK(flot, year, r) (r)
#define CAREERMOD_REFIT(career, days)       (days)
#define SH3MOD_RADIO_SOURCE(source, text)   (text)
#endif

// ---- globals of other TUs (game info, owner unknown; see game/gameinfo_decls.h); the crew globals: gameinfo_decls.h, ../CrewData.h
extern CIniFile g_subIni_8;                     // 0x5fdf18  Patrols_0.cfg
// The crew slots per category and campaign: g_crewSlotPos[mode][cat].y (gameinfo.cpp, ../CrewData.h).
extern int g_crewTotal;                            // 0x5fd91c  crew total
// (the player unit: CGameSim::m_player, a Kernel sObject)

// Tests whether the top of the player unit's bounding box (its geometry's bboxMax[1] plus its
// world height world.t[1]) is above 0.1.  The name is a reconstruction.
// FUNCTION: SH3 0x0043deb0
bool IsPlayerHullAboveWater()
{
    sObject* unit = g_pGame->m_sim->m_player;
    return unit->geometry->bboxMax[1] + unit->world.t[1] > 0.1f;  // bool: every caller tests al (0x4045f1)


}

// Maps an index 0..12 through a fixed 14-entry table (several inputs share an output; the last
// table entry is zero).  Callers use it to turn a rank / grade index into a display index.
// FUNCTION: SH3 0x0043def0
int MapRankIndex(int i)
{
    int map[14] = { 0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11 };
    return map[i];
}

extern int g_startHour;                         // 0x5f5fc0
extern int g_startMinute;                       // 0x5f5fc4
void UpdateCareerAfterDays();                   // 0x442760
extern int g_gameMode;                          // 0x5fd914  0..7: career / single mission / museum / custom
extern CIniFile g_playerSubIni_7;               // 0x5fed58  (gameinfo.cpp)
extern int g_subVersion;                        // 0x5f6040
#include "../../Menu/RadioReports.h"
extern CRadioReports* g_pRadioReports;          // 0x55408c (PageNetClassament.cpp)
extern char g_BoatNames[][5][0x100];            // 0x53d2d8 (campaign, version): "SSTypeIIA"...

#define GIC() (g_pGame->m_sim->m_gameInfo)

#include "CrewSlotForQual.h"   // FindCrewSlotForQual

// Keeps the gun-crew station of an equipment mount in step with what is mounted there.
// k is the 1-based index into CCareer::m_equip (mounts 1..6); the value there is an equipment id
// (>= 0), -1 (mount empty) or -100 (a third state; the callers treat it as "mount not available").
// The station of a mount is the compartment slot that requires qualification 0x18 (mount 1),
// 0x1a (mounts 2 and 6), 0x1b (mounts 3 and 5) or 0x1c (mount 4).  Mounting a gun enables the
// station (stores the qualification), emptying it frees the station (-1) unless the twin mount
// sharing it is still armed, and -100 propagates only when both mounts of a shared station have it.
// FUNCTION: SH3 0x0043e050
void CheckEquipmentCrewSlot(int k)
{
    CCareer* gi = GIC();
    int comp = -1;
    int slot = -1;
    int gun = gi->m_guns[k--];
    if (gun >= 0) {
        switch (k) {
        case 0:
            FindCrewSlotForQual(&comp, &slot, 0x18);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x18;
            break;
        case 1:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x1a;
            break;
        case 2:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x1b;
            break;
        case 3:
            FindCrewSlotForQual(&comp, &slot, 0x1c);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x1c;
            break;
        case 4:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x1b;
            break;
        case 5:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = 0x1a;
            break;
        }
    } else if (gun == -1) {
        switch (k) {
        case 0:
            FindCrewSlotForQual(&comp, &slot, 0x18);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = -1;
            break;
        case 1:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1 && gi->m_guns[2] == -1 && gi->m_guns[6] < 0)
                gi->m_compCrew[comp][slot] = -1;
            break;
        case 2:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1 && gi->m_guns[3] == -1 && gi->m_guns[5] < 0)
                gi->m_compCrew[comp][slot] = -1;
            break;
        case 3:
            FindCrewSlotForQual(&comp, &slot, 0x1c);
            if (comp != -1 && slot != -1)
                gi->m_compCrew[comp][slot] = -1;
            break;
        case 4:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1 && gi->m_guns[3] == -1 && gi->m_guns[5] < 0)
                gi->m_compCrew[comp][slot] = -1;
            break;
        case 5:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1 && gi->m_guns[2] == -1 && gi->m_guns[6] < 0)
                gi->m_compCrew[comp][slot] = -1;
            break;
        }
    } else {
        switch (k) {
        case 0:
            FindCrewSlotForQual(&comp, &slot, 0x18);
            if (comp != -1 && slot != -1 && gun == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        case 1:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1 && gi->m_guns[2] == -100 && gi->m_guns[6] == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        case 2:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1 && gi->m_guns[3] == -100 && gi->m_guns[5] == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        case 3:
            FindCrewSlotForQual(&comp, &slot, 0x1c);
            if (comp != -1 && slot != -1 && gun == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        case 4:
            FindCrewSlotForQual(&comp, &slot, 0x1b);
            if (comp != -1 && slot != -1 && gi->m_guns[3] == -100 && gi->m_guns[5] == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        case 5:
            FindCrewSlotForQual(&comp, &slot, 0x1a);
            if (comp != -1 && slot != -1 && gi->m_guns[2] == -100 && gi->m_guns[6] == -100)
                gi->m_compCrew[comp][slot] = -100;
            break;
        }
    }
}

// Creates <user>\data\cfg\Careers and <user>\data\cfg\Careers\<player> if they do not exist
// (path is scratch output, left holding the player folder).  The current directory is restored.
// FUNCTION: SH3 0x0043e4d0
void MakeCareerDir(char* path)
{
    char cwd[MAX_PATH] = "\0";
    GetCurrentDirectoryA(MAX_PATH, cwd);
    sprintf(path, "%s\\data\\cfg\\Careers", GetUserPath());
    if (_chdir(path) == -1) {
        _mkdir(path);
        _chdir(path);
    }
    sprintf(path, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), g_PlayerName);
    if (_chdir(path) == -1) {
        _mkdir(path);
        _chdir(path);
    }
    _chdir(cwd);
}

// Copies the torpedo room configuration of the career into the current patrol's career record.
// FUNCTION: SH3 0x0043e580
void StoreTubeConfig()
{
    int patrol = GIC()->m_curPatrol - 1;
    int career = GIC()->GetCurrentCareer();
    GIC()->m_careers[career][patrol].m_tubeCounts[0] = GIC()->m_tubeCounts[0];
    GIC()->m_careers[career][patrol].m_tubeCounts[1] = GIC()->m_tubeCounts[1];
    GIC()->m_careers[career][patrol].m_tubeCounts[2] = GIC()->m_tubeCounts[2];
    GIC()->m_careers[career][patrol].m_tubeCounts[3] = GIC()->m_tubeCounts[3];
    GIC()->m_careers[career][patrol].m_tubeCounts[4] = GIC()->m_tubeCounts[4];
    GIC()->m_careers[career][patrol].m_tubeCounts[5] = GIC()->m_tubeCounts[5];
    GIC()->m_careers[career][patrol].m_tubeCounts[6] = GIC()->m_tubeCounts[6];
    for (int a = 0; a < GIC()->m_careers[career][patrol].m_tubeCounts[0]; a++)
        GIC()->m_careers[career][patrol].m_foreTubeSlot[a] = GIC()->m_foreTube[a];
    for (int b = 0; b < GIC()->m_careers[career][patrol].m_tubeCounts[1]; b++)
        GIC()->m_careers[career][patrol].m_aftTubesSlot[b] = GIC()->m_aftTubes[b];
    for (int c = 0; c < GIC()->m_careers[career][patrol].m_tubeCounts[2]; c++)
        GIC()->m_careers[career][patrol].m_foreResInternSlot[c] = GIC()->m_foreResIntern[c];
    for (int d = 0; d < GIC()->m_careers[career][patrol].m_tubeCounts[3]; d++)
        GIC()->m_careers[career][patrol].m_foreResExternSlot[d] = GIC()->m_foreResExtern[d];
    for (int e = 0; e < GIC()->m_careers[career][patrol].m_tubeCounts[4]; e++)
        GIC()->m_careers[career][patrol].m_foreResExtraSlot[e] = GIC()->m_foreResExtra[e];
    for (int f = 0; f < GIC()->m_careers[career][patrol].m_tubeCounts[5]; f++)
        GIC()->m_careers[career][patrol].m_aftResInternSlot[f] = GIC()->m_aftResIntern[f];
    for (int g = 0; g < GIC()->m_careers[career][patrol].m_tubeCounts[6]; g++)
        GIC()->m_careers[career][patrol].m_aftResExternSlot[g] = GIC()->m_aftResExtern[g];
}

// True if the current player already has a Patrols_0.cfg (i.e. a career that has been started).
// FUNCTION: SH3 0x0043e9e0
bool PatrolsFileExists()
{
    char path[0x400];
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
    g_subIni_8.Destroy();
    g_subIni_8.CreateIniData(path);
    if (g_subIni_8.FileExist(path)) {
        g_subIni_8.Destroy();
        return true;
    }
    return false;
}

// Flags the crew members whose experience allows a promotion; returns their number.
// Records 0..12 are the officer slots, the rest are walked by category through g_CrewRanges.
// A member qualifies when he has made at least one patrol (m_patrols), his experience reaches the
// threshold of the next grade (basic.cfg [CREW_<g>] Experience) and, for the two grade steps
// that change a crew class, the boat's limits allow it: seaman -> petty officer (grade 2 -> 3)
// needs room under NrMaxPO and enough seamen left over NrMinSeamen (slots 30..32 never qualify);
// petty officer -> officer (grade 5 -> 6) the same with NrMinOff / NrMaxOff.  Grade 8 is the top.
STAB_SWITCH(FixPromotionMarks, 1)   // SH3A-25 (the same switch in PageBarracks.cpp ShowQualPage)
// FUNCTION: SH3 0x0043ea60
int MarkPromotions()
{
    int n = 0; SCrewRec* crew = g_crew;
    for (int i = 0; i < 13; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_patrols && g_crew[i].m_grade < 8 &&
            g_crew[i].m_exp >= g_crewExperience[g_crew[i].m_grade + 1]) {
            g_crew[i].m_prom = true;
            n++;
        }
    }
    for (int k = 0; k < 12; k++) {
        for (int j = g_CrewRanges[k].first; j < g_CrewRanges[k].last; j++) {
            if (g_crew[j].id == -1 || !g_crew[j].m_patrols)
                continue;
            // the experience test and flag store in each arm
            int g = crew[j].m_grade;
            if (g < 2) {
                if (crew[j].m_exp >= g_crewExperience[crew[j].m_grade + 1]) { crew[j].m_prom = true; n++; }
            } else if (g == 2) {
                // SH3A-25 (B, FixPromotionMarks): the minimum test was inverted (a seaman qualified only
                // when the boat had at most NrMinSeamen + 1 seamen); fixed: enough seamen left over the minimum
                if (j == 30 || j == 31 || j == 32 ||
                    g_nPettyOfficers + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxPO ||
                    (STAB_FIX(FixPromotionMarks) ? g_nSeamen - 1 < g_submarineCfg[g_CampaignMode].m_nrMinSeamen
                                                 : g_nSeamen - 1 > g_submarineCfg[g_CampaignMode].m_nrMinSeamen))
                    continue;
                if (crew[j].m_exp >= g_crewExperience[crew[j].m_grade + 1]) { crew[j].m_prom = true; n++; }
            } else if (g < 5) {
                if (crew[j].m_exp >= g_crewExperience[crew[j].m_grade + 1]) { crew[j].m_prom = true; n++; }
            } else if (g == 5) {
                // SH3A-25 (B, FixPromotionMarks): petty officers were compared with NrMinOff, inverted;
                // fixed: enough petty officers left over NrMinPO
                if ((STAB_FIX(FixPromotionMarks) ? g_nPettyOfficers - 1 < g_submarineCfg[g_CampaignMode].m_nrMinPO
                                                 : g_nPettyOfficers - 1 > g_submarineCfg[g_CampaignMode].m_nrMinOff) ||
                    g_nOfficers + 1 > g_submarineCfg[g_CampaignMode].m_nrMaxOff)
                    continue;
                if (crew[j].m_exp >= g_crewExperience[crew[j].m_grade + 1]) { crew[j].m_prom = true; n++; }
            }
        }
    }
    return n;
}

// Marks the qualifications each crew member can still receive; true if one is open.
// m_qualFlag[0..8] is the per-member "may take this qualification" mask: all set, then the
// qualifications already held (list[0..count)) cleared.  Officers (records 0..12) can hold up to
// three; petty officers (grade >= 3) in the category ranges only one.
// FUNCTION: SH3 0x0043ebb0
bool InitQualificationFlags()
{
    bool any = false; SCrewRec* crew = g_crew;
    for (int i = 0; i < 13; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_nQual < 3) {
            memset(crew[i].m_qualFlag, 1, 9);
            for (int j = 0; j < g_crew[i].m_nQual; j++)
                if ((unsigned int)g_crew[i].m_qual[j] < 9) g_crew[i].m_qualFlag[g_crew[i].m_qual[j]] = false;   // SH3A-12 (C9b: always): a crew-file qualification outside 0..8 cleared a byte elsewhere
            any = true;
        }
    }
    for (int k = 0; k < 12; k++) {
        for (int j = g_CrewRanges[k].first; j < g_CrewRanges[k].last; j++) {
            if (crew[j].id != -1 && crew[j].m_grade >= 3) {
                memset(crew[j].m_qualFlag, 1, 9);
                if (crew[j].m_nQual == 0)
                    any = true;
                else
                    if ((unsigned int)crew[j].m_qual[0] < 9) crew[j].m_qualFlag[crew[j].m_qual[0]] = false;   // SH3A-12 (C9b: always)
            }
        }
    }
    return any;
}

#define RECS (GIC()->m_careers[career][patrol])
#define PATS(i) (GIC()->m_patrols[career][i])

// Rebuilds the career record of the current patrol from the patrol records and saves it.
// The career record (SCareer) is a running total: tonnage and ship counts by class summed over
// all patrols so far, first patrol date, last patrol end date / flotilla / end location, crew
// losses, and one transfer entry per distinct flotilla served in (first date and patrol count).
// Then the current renown, experience, campaign, boat, guns, upgrades and tube loadout are
// copied in, medals are awarded (CCareer::PlayerAwardMedals) and the career file is written.
STAB_SWITCH(FixCareerFlotillaList, 1)   // SH3A-09
STAB_SWITCH(FixDepartureBaseLookup, 1)  // SH3A-19
STAB_SWITCH(FixFlotillaLastDay, 1)      // A3-G1-09
// FUNCTION: SH3 0x0043eca0
void ReloadCareerState()
{
    int patrol = GIC()->m_curPatrol - 1;
    int career = GIC()->GetCurrentCareer();
    RECS.m_careerNumber = patrol;
    RECS.m_patrols = GIC()->m_curPatrol;
    RECS.m_tonnageSunk = 0;
    RECS.m_merchantTotalTonnage = 0;
    RECS.m_warshipsTotalTonnage = 0;
    RECS.m_shipsSunkNb = 0;
    RECS.m_merchantTotalShipsSunk = 0;
    RECS.m_warshipsTotalShipsSunk = 0;
    strcpy(RECS.m_name, g_PlayerName);
    RECS.m_rank = g_PlayerRank;
    RECS.m_startCrtDate[0] = 0;
    RECS.m_startCrtDate[1] = 0;
    RECS.m_startCrtDate[2] = 0;
    RECS.m_startCrtDate[3] = 0;
    RECS.m_startCrtDate[4] = 0;
    RECS.m_startCrtDate[5] = 0;
    RECS.m_crtFlotilla = 0;
    RECS.m_crtBase = 0;
    RECS.m_patrolCraftSunk = 0;
    RECS.m_corvetteSunk = 0;
    RECS.m_frigateSunk = 0;
    RECS.m_destroyerEscortSunk = 0;
    RECS.m_destroyerSunk = 0;
    RECS.m_mineSweeperSunk = 0;
    RECS.m_lightCruiserSunk = 0;
    RECS.m_heavyCruiserSunk = 0;
    RECS.m_escortCarrierSunk = 0;
    RECS.m_aircraftCarrierSunk = 0;
    RECS.m_battleCruiserSunk = 0;
    RECS.m_battleShipSunk = 0;
    RECS.m_mineLayingShipSunk = 0;
    RECS.m_auxiliaryCruiserSunk = 0;
    RECS.m_offDead = 0;
    RECS.m_poDead = 0;
    RECS.m_seamenDead = 0;
    RECS.m_planesDownNb = 0;
    for (int t = 0; t < 10; t++)
        RECS.m_flotillas[t].m_flotilla = 0;
    int n = 0;
    for (int i = 0; i < GIC()->m_curPatrol; i++) {
        if (i == 0) {
            RECS.m_startCrtDate[0] = PATS(0).m_startMonth;
            RECS.m_startCrtDate[1] = PATS(0).m_startDay;
            RECS.m_startCrtDate[2] = PATS(0).m_startYear;
        }
        if (i == GIC()->m_curPatrol - 1) {
            RECS.m_startCrtDate[3] = PATS(i).m_endMonth;
            RECS.m_startCrtDate[4] = PATS(i).m_endDay;
            RECS.m_startCrtDate[5] = PATS(i).m_endYear;
            RECS.m_crtFlotilla = PATS(i).m_flotilla;
            RECS.m_crtBase = PATS(i).m_endLocation;
        }
        RECS.m_tonnageSunk += PATS(i).m_tonnage;
        RECS.m_merchantTotalTonnage += PATS(i).m_merchantTonnageSunk;
        RECS.m_warshipsTotalTonnage += PATS(i).m_warshipTonnageSunk;
        RECS.m_shipsSunkNb += PATS(i).m_kills;
        RECS.m_merchantTotalShipsSunk += PATS(i).m_merchantShipsSunkNb;
        RECS.m_warshipsTotalShipsSunk += PATS(i).m_warShipsSunkNb;
        RECS.m_patrolCraftSunk += PATS(i).m_warShipsSunkByClass[0];
        RECS.m_corvetteSunk += PATS(i).m_warShipsSunkByClass[1];
        RECS.m_frigateSunk += PATS(i).m_warShipsSunkByClass[2];
        RECS.m_destroyerEscortSunk += PATS(i).m_warShipsSunkByClass[3];
        RECS.m_destroyerSunk += PATS(i).m_warShipsSunkByClass[4];
        RECS.m_mineSweeperSunk += PATS(i).m_warShipsSunkByClass[5];
        RECS.m_lightCruiserSunk += PATS(i).m_warShipsSunkByClass[6];
        RECS.m_heavyCruiserSunk += PATS(i).m_warShipsSunkByClass[7];
        RECS.m_escortCarrierSunk += PATS(i).m_warShipsSunkByClass[8];
        RECS.m_aircraftCarrierSunk += PATS(i).m_warShipsSunkByClass[9];
        RECS.m_battleCruiserSunk += PATS(i).m_warShipsSunkByClass[10];
        RECS.m_battleShipSunk += PATS(i).m_warShipsSunkByClass[11];
        RECS.m_mineLayingShipSunk += PATS(i).m_warShipsSunkByClass[12];
        RECS.m_auxiliaryCruiserSunk += PATS(i).m_warShipsSunkByClass[13];
        RECS.m_planesDownNb += PATS(i).m_planesDownAndCasualties[0];
        RECS.m_offDead += PATS(i).m_planesDownAndCasualties[1];
        RECS.m_poDead += PATS(i).m_planesDownAndCasualties[2];
        RECS.m_seamenDead += PATS(i).m_planesDownAndCasualties[3];
        int j;
        // SH3A-09 (B, FixCareerFlotillaList): scan the n entries found so far, not i entries (from the
        // 15th patrol on j ran past m_flotillas[10] into m_crtFlotilla, the last patrol's flotilla).
        int jEnd = STAB_FIX_SEL(FixCareerFlotillaList, n, i);
        for (j = 0; j < jEnd; j++)
            if (RECS.m_flotillas[j].m_flotilla == PATS(i).m_flotilla)
                break;
        if (j == jEnd) {
            RECS.m_flotillas[n].m_flotilla = PATS(i).m_flotilla;
            n++;
        }
    }
    for (int k = 0; k < n; k++) {
        RECS.m_flotillas[k].m_nbPatrolsInFlotilla = 0;
        bool found = false;
        for (int m = 0; m < GIC()->m_curPatrol; m++) {
            if (PATS(m).m_flotilla == RECS.m_flotillas[k].m_flotilla) {
                RECS.m_flotillas[k].m_nbPatrolsInFlotilla++;
                if (!found) {
                    RECS.m_flotillas[k].m_startYearInFlotilla = PATS(m).m_startYear;
                    RECS.m_flotillas[k].m_startMonthInFlotilla = PATS(m).m_startMonth;
                    RECS.m_flotillas[k].m_startDayInFlotilla = PATS(m).m_startDay;
                    found = true;
                }
            }
        }
    }
    RECS.m_nbFlot = n;
    RECS.m_renown = g_PlayerRenown;
    RECS.m_experience = g_playerExperience;
    RECS.m_subType = g_CampaignMode;
    RECS.m_subVersion = g_subVersion;
    for (int e = 0; e < 2; e++)
        strcpy(RECS.m_e0[e], GIC()->m_e0[e]);
    RECS.m_z01[0] = GIC()->m_coningTower;
    for (int g = 0; g < 6; g++)
        RECS.m_z01[1 + g] = GIC()->m_guns[g + 1];
    for (int u = 0; u < 8; u++)
        RECS.m_upg[u] = GIC()->m_upgrades[u];
    for (int v = 10; v < 12; v++)
        RECS.m_boatConfig[7 + v] = GIC()->m_upgrades[v];
    RECS.m_departurePointLong = GIC()->m_departurePointLong;
    RECS.m_departurePointLat = GIC()->m_departurePointLat;
    RECS.m_departurePointHeading = GIC()->m_departurePointHeading;
    StoreTubeConfig();
    GIC()->PlayerAwardMedals();
    GIC()->SaveCareer(GIC()->m_curPatrol - 1, true);
}

// True when `kind' is none of the twelve regular compartment kinds (0..11).
// FUNCTION: SH3 0x0043ffa0
bool IsSpecialSlotKind(int kind)
{
    int kinds[12] = { 0, 9, 10, 1, 2, 3, 4, 5, 6, 7, 8, 11 };
    for (int i = 0; i < 12; i++)
        if (kind == kinds[i])
            return false;
    return true;
}

// Sets the crew record range [first, last) of each of the 12 crew categories for the current
// campaign.  The crew record array has a fixed layout: records 0..12 are the officer slots, and
// each category starts at a fixed index (13, 28, 30, 33, 43, 53, 67, 83, 99, 17, 20, 107); its
// length is the campaign's slot quota for that category.  In campaign modes 0 and 3 category 9
// is fixed at records 17..19.
// FUNCTION: SH3 0x00440020
void InitCrewRanges()
{
    g_CrewRanges[0].last = g_crewSlotPos[g_CampaignMode][0].y + 13;
    g_CrewRanges[1].last = g_crewSlotPos[g_CampaignMode][1].y + 28;
    g_CrewRanges[2].last = g_crewSlotPos[g_CampaignMode][2].y + 30;
    g_CrewRanges[3].last = g_crewSlotPos[g_CampaignMode][3].y + 33;
    g_CrewRanges[4].last = g_crewSlotPos[g_CampaignMode][4].y + 43;
    g_CrewRanges[5].last = g_crewSlotPos[g_CampaignMode][5].y + 53;
    g_CrewRanges[6].last = g_crewSlotPos[g_CampaignMode][6].y + 67;
    g_CrewRanges[7].last = g_crewSlotPos[g_CampaignMode][7].y + 83;
    g_CrewRanges[0].first = 13;
    g_CrewRanges[1].first = 28;
    g_CrewRanges[2].first = 30;
    g_CrewRanges[3].first = 33;
    g_CrewRanges[4].first = 43;
    g_CrewRanges[5].first = 53;
    g_CrewRanges[6].first = 67;
    g_CrewRanges[7].first = 83;
    g_CrewRanges[8].first = 99;
    g_CrewRanges[8].last = g_crewSlotPos[g_CampaignMode][8].y + 99;
    int mode = g_CampaignMode; if (mode == 0 || mode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_crewSlotPos[mode][9].y + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_crewSlotPos[mode][10].y + 20;
    g_CrewRanges[11].first = 107;
    g_CrewRanges[11].last = g_crewSlotPos[mode][11].y + 107;
}

// Counts the crew on board by SCrewRec::kind, the health status (0 -> *a, 1 -> *b, 2 -> *c; by the
// patrol report's use 1 is wounded and 2 dead): category ranges with a non-zero quota plus the
// officers (records 0..12 of grade >= 6; record 10 is skipped in campaign modes 0 and 3).  When
// the stored crew total g_crewTotal is larger, the remainder goes to *c.
// FUNCTION: SH3 0x00440180
void CountCrewGrades(int* a, int* b, int* c)
{
    CP_CAREER_COUNT_GRADES() InitCrewRanges();
    *a = 0;
    *b = 0;
    *c = 0;
    int k;
    for (k = 0; k < 12; k++) {
        for (int i = g_CrewRanges[k].first; i < g_CrewRanges[k].last; i++) {
            if (g_crew[i].id != -1 && g_crewSlotPos[g_CampaignMode][k].y) {
                switch (g_crew[i].m_healthStatus) {
                case 0: (*a)++; break;
                case 1: (*b)++; break;
                case 2: (*c)++; break;
                }
            }
        }
    }
    for (k = 0; k < 13; k++) {
        if (g_crew[k].id != -1 && g_crew[k].m_grade >= 6) {
            if (g_CampaignMode != 0 && g_CampaignMode != 3) {
                switch (g_crew[k].m_healthStatus) {
                case 0: (*a)++; break;
                case 1: (*b)++; break;
                case 2: (*c)++; break;
                }
            } else if (k != 10) {
                switch (g_crew[k].m_healthStatus) {
                case 0: (*a)++; break;
                case 1: (*b)++; break;
                case 2: (*c)++; break;
                }
            }
        }
    }
    if (g_crewTotal > *a + *b + *c)
        *c = g_crewTotal - *a - *b;
}

// Counts the dead crew (kind 2) by class: officers (grade >= 6) -> *a, petty officers
// (grades 3..5) -> *b, seamen (grades 0..2) -> *c.  StartNewPatrol stores the three counts in the
// patrol record as OffDead / PODead / SeamenDead.
// FUNCTION: SH3 0x00440290
void CountRatingGrades(int* a, int* b, int* c)
{
    *c = 0;
    *b = 0;
    *a = 0;
    int k;
    for (k = 0; k < 12; k++) {
        for (int i = g_CrewRanges[k].first; i < g_CrewRanges[k].last; i++) {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 2 && g_crewSlotPos[g_CampaignMode][k].y) {
                switch (g_crew[i].m_grade) {
                case 0:
                case 1:
                case 2:
                    (*c)++;
                    break;
                case 3:
                case 4:
                case 5:
                    (*b)++;
                    break;
                }
            }
        }
    }
    for (k = 0; k < 13; k++) {
        if (g_crew[k].id != -1 && g_crew[k].m_grade >= 6 && g_crew[k].m_healthStatus == 2) {
            if (g_CampaignMode != 0 && g_CampaignMode != 3) (*a)++;     // the two arms of CountCrewGrades
            else if (k != 10)
                (*a)++;
        }
    }
}

// One candidate test of CountCrewQualifications: crew record `slot' may receive crew medal `idx'
// (counted into *count) when he does not hold it yet (list[4 + idx] != idx) and has made a patrol.
// Ungraded medals (`qualified' false) also flag the member in quals[idx]; the graded ones
// (idx 1..3, the steps above the Iron Cross 2nd class) count only when every lower medal
// 0..idx-1 is already held.  The medal order matches SPatrol::m_nbMedals (see StartNewPatrol).
// FUNCTION: SH3 0x00440390
inline void CountNewSkill(int slot, int idx, int* count, bool qualified)   // inline: CountCrewQualifications' `false' calls are inlined (sh3.exe aligns the dead loop's label)
{
    SCrewRec* crew = g_crew;    // local alias of the global for the loop
    if (g_crew[slot].m_medalIdx[idx] == idx)
        return;
    if (!g_crew[slot].m_patrols)
        return;
    if (!qualified) {
        (*count)++;
        g_crew[slot].m_medal[idx] = true;
        return;
    }
    for (int j = 0; j < 4; j++) {
        int n = 0;
        if (j == idx && crew[slot].m_medalIdx[j] != j) {
            for (int m = 0; m < j; m++)
                if (crew[slot].m_medalIdx[m] == m)
                    n++;
            if (n == j)
                (*count)++;
        }
    }
}

// Counts the crew per grade and the qualifications each member can still receive (after a patrol:
// every member's patrol count goes up).
// off / po / sea: wounded (kind 1) officers / petty officers / seamen, who are also marked
// WasWounded.  q0..q8: crew members eligible for crew medal 0..8 (the wounded badge q8 only for
// the wounded; officer record 10 is skipped in campaign modes 0 and 3).
// FUNCTION: SH3 0x00440430
void CountCrewQualifications(int* off, int* po, int* sea, int* q8, int* q7, int* q6, int* q3, int* q2,
                             int* q1, int* q0)
{
    *q8 = 0;
    *sea = 0;
    *po = 0;
    *off = 0;
    int k;
    for (k = 0; k < 12; k++) {
        for (int j = g_CrewRanges[k].first; j < g_CrewRanges[k].last; j++) {
            if (g_crew[j].id == -1)
                continue;
            g_crew[j].m_patrols++;
            if (!g_crewSlotPos[g_CampaignMode][k].y)
                continue;
            if (g_crew[j].m_healthStatus == 1) {
                g_crew[j].m_wasWounded = true;
                switch (g_crew[j].m_grade) {
                case 0:
                case 1:
                case 2:
                    (*sea)++;
                    break;
                case 3:
                case 4:
                case 5:
                    (*po)++;
                    break;
                }
                CountNewSkill(j, 8, q8, false);
                CountNewSkill(j, 7, q7, false);
                CountNewSkill(j, 6, q6, false);
                CountNewSkill(j, 3, q3, true);
                CountNewSkill(j, 2, q2, true);
                CountNewSkill(j, 1, q1, true);
                CountNewSkill(j, 0, q0, false);
            }
            if (g_crew[j].m_healthStatus == 0) {
                CountNewSkill(j, 7, q7, false);
                CountNewSkill(j, 6, q6, false);
                CountNewSkill(j, 3, q3, true);
                CountNewSkill(j, 2, q2, true);
                CountNewSkill(j, 1, q1, true);
                CountNewSkill(j, 0, q0, false);
            }
        }
    }
    for (k = 0; k < 13; k++) {
        if (g_crew[k].id == -1 || g_crew[k].m_grade < 6)
            continue;
        g_crew[k].m_patrols++;
        if (g_crew[k].m_healthStatus == 1) {
            g_crew[k].m_wasWounded = true;
            if (g_CampaignMode != 0 && g_CampaignMode != 3) {
                (*off)++;
                CountNewSkill(k, 8, q8, false);
                CountNewSkill(k, 7, q7, false);
                CountNewSkill(k, 6, q6, false);
                CountNewSkill(k, 3, q3, true);
                CountNewSkill(k, 2, q2, true);
                CountNewSkill(k, 1, q1, true);
                CountNewSkill(k, 0, q0, false);
            } else if (k != 10) {
                (*off)++;
                CountNewSkill(k, 8, q8, false);
                CountNewSkill(k, 7, q7, false);
                CountNewSkill(k, 6, q6, false);
                CountNewSkill(k, 3, q3, true);
                CountNewSkill(k, 2, q2, true);
                CountNewSkill(k, 1, q1, true);
                CountNewSkill(k, 0, q0, false);
            }
        }
        if (g_crew[k].m_healthStatus == 0) {
            if (g_CampaignMode != 0 && g_CampaignMode != 3) {
                CountNewSkill(k, 7, q7, false);
                CountNewSkill(k, 6, q6, false);
                CountNewSkill(k, 3, q3, true);
                CountNewSkill(k, 2, q2, true);
                CountNewSkill(k, 1, q1, true);
                CountNewSkill(k, 0, q0, false);
            } else if (k != 10) {
                CountNewSkill(k, 7, q7, false);
                CountNewSkill(k, 6, q6, false);
                CountNewSkill(k, 3, q3, true);
                CountNewSkill(k, 2, q2, true);
                CountNewSkill(k, 1, q1, true);
                CountNewSkill(k, 0, q0, false);
            }
        }
    }
}

// First empty crew record (id -1) in a category whose quota is non-zero for campaign `side'
// (ranges from g_CrewRanges2); -1 if the boat is full.
// FUNCTION: SH3 0x004408a0
int FindFreeCrewSlot(int side)
{
    for (int k = 0; k < 12; k++) {
        for (int i = g_CrewRanges2[k].first; i < g_CrewRanges2[k].last; i++) {
            if (g_crew[i].id == -1 && g_crewSlotPos[side][k].y)
                return i;
        }
    }
    return -1;
}

// Sets the crew slot ranges and counts the crew per grade (career start).
// FUNCTION: SH3 0x00440900
void PrepareCareerStart()
{
    g_nOfficers = 0;
    g_nPettyOfficers = 0;
    g_nSeamen = 0;
    g_CrewRanges[0].last = g_crewSlotPos[g_CampaignMode][0].y + 13;
    g_CrewRanges[1].last = g_crewSlotPos[g_CampaignMode][1].y + 28;
    g_CrewRanges[2].last = g_crewSlotPos[g_CampaignMode][2].y + 30;
    g_CrewRanges[3].last = g_crewSlotPos[g_CampaignMode][3].y + 33;
    g_CrewRanges[4].last = g_crewSlotPos[g_CampaignMode][4].y + 43;
    g_CrewRanges[5].last = g_crewSlotPos[g_CampaignMode][5].y + 53;
    g_CrewRanges[6].last = g_crewSlotPos[g_CampaignMode][6].y + 67;
    g_CrewRanges[7].last = g_crewSlotPos[g_CampaignMode][7].y + 83;
    g_CrewRanges[0].first = 13;
    g_CrewRanges[1].first = 28;
    g_CrewRanges[2].first = 30;
    g_CrewRanges[3].first = 33;
    g_CrewRanges[4].first = 43;
    g_CrewRanges[5].first = 53;
    g_CrewRanges[6].first = 67;
    g_CrewRanges[7].first = 83;
    g_CrewRanges[8].first = 99;
    g_CrewRanges[8].last = g_crewSlotPos[g_CampaignMode][8].y + 99;
    int mode = g_CampaignMode; if (mode == 0 || mode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_crewSlotPos[mode][9].y + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_crewSlotPos[mode][10].y + 20;
    g_CrewRanges[11].first = 107;
    g_CrewRanges[11].last = g_crewSlotPos[mode][11].y + 107;
    int n = mode * 12;
    for (int k = 0; k < 12; k++, n++) {
        for (int j = g_CrewRanges[k].first; j < g_CrewRanges[k].last; j++) {
            if (g_crew[j].id != -1 && g_crewSlotPos[0][n].y) {
                if (g_crew[j].m_grade >= 3)
                    g_nPettyOfficers++;
                else if (g_crew[j].m_grade >= 0)
                    g_nSeamen++;
            }
        }
    }
    for (int i = 0; i < 13; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_grade >= 6) {
            if (mode != 0 && mode != 3)
                g_nOfficers++;
            else if (i != 10)
                g_nOfficers++;
        }
    }
    g_crewTotal = g_nSeamen + g_nPettyOfficers + g_nOfficers;
}

// The war period of the career start year: 1 for 1939-40, 2 for 1941-42, 3 for 1943-45, 0 otherwise.
// Campaign mode 3 starts late: 1943 / 1944 / 1945 are periods 1 / 2 / 3 there.
// FUNCTION: SH3 0x00440b20
int GetYearPeriod()
{
    int period = 0;
    switch (g_startYear) {
    case 1939:
    case 1940:
        period = 1;
        break;
    case 1941:
    case 1942:
        period = 2;
        break;
    case 1943:
    case 1944:
    case 1945:
        period = 3;
        break;
    }
    if (g_CampaignMode == 3) {
        switch (g_startYear) {
        case 1943: return 1;
        case 1944: return 2;
        case 1945: return 3;
        }
    }
    return period;
}

// The same for an explicit year; the late-start mapping applies to side 10.
// FUNCTION: SH3 0x00440ba0
int GetYearPeriod(int year, int side)
{
    int period = 0;
    switch (year) {
    case 1939:
    case 1940:
        period = 1;
        break;
    case 1941:
    case 1942:
        period = 2;
        break;
    case 1943:
    case 1944:
    case 1945:
        period = 3;
        break;
    }
    if (side == 10) {
        switch (year) {
        case 1943: return 1;
        case 1944: return 2;
        case 1945: return 3;
        }
    }
    return period;
}

// yyyymmdd -> year, month, day.
// FUNCTION: SH3 0x00440c10
void SplitDate(int date, int* year, int* month, int* day)
{
    *year = date / 10000;
    *month = (date - *year * 10000) / 100;
    *day = date - (*year * 100 + *month) * 100;
}

// sh3.exe's own copy of SimData's CEarthCoords::DistanceTo (SimData.h, non-DLL branch).
// FUNCTION: SH3 0x00440c70
double CEarthCoords::DistanceTo(CEarthCoords& o)
{
    double dx = m_dX - o.m_dX;
    double dz = m_dZ - o.m_dZ;
    float dy = m_fY - o.m_fY;
    return sqrt(dy * dy + dz * dz + dx * dx);
}

// Switches the menu strings and the simulation's text data to language `lang' (0 and 2 load the
// English simulation texts, 1 the German ones).
// FUNCTION: SH3 0x00440cb0
void SetTextLanguage(int lang)
{
    g_MenuStrings.Load(lang, g_pGame);
    CSimData* sim = (CSimData*)g_pGame->m_sim->m_simData;
    switch (lang) {
    case 0:
    case 2:
        sim->LoadLanguage("English");
        break;
    case 1:
        sim->LoadLanguage("German");
        break;
    }
}

// Moves the career date to the end of the last patrol plus the days in port (career modes) and
// stores it, with a random hour, in the player's submarine settings.
// Only when the days already spent in port (g_daysAtBase) are below the configured port stay
// (CCareer::m_1d9904 = basic.cfg [TIME] NbDaysInBase, in days) is the date recomputed: end of last patrol + stay * 1440 minutes.
// The hour and minute written to [PLAYER_SUBMARINE] CrtHour / CrtMin are random (0..23, 0..59).
// FUNCTION: SH3 0x00440d00
void UpdatePortDate()
{
    if (g_gameMode == 1 || g_gameMode == 7) {
        int career = GIC()->GetCurrentCareer();
        if (g_daysAtBase < GIC()->m_nbDaysInBase && GIC()->m_curPatrol && GIC()->m_bAdvancePortDate) {
            long date, time;
            int endDate = (GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endYear * 100 +
                           GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endMonth) * 100 +
                          GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endDay;
            int endTime = GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endHour * 100 +
                          GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endMin;
            g_daysAtBase = 0;
            AddMinutesToDateAndTime(endDate, endTime, CAREERMOD_REFIT(career, GIC()->m_nbDaysInBase) * 1440, &date, &time);
            SplitDate(date, &g_startYear, &g_startMonth, &g_startDay);
            g_startHour = time / 100;
            g_startMinute = time - g_startHour * 100;
        }
        g_playerSubIni_7.SetPrivateProfileInt("PLAYER_SUBMARINE", "CrtYear", g_startYear, NULL);
        g_playerSubIni_7.SetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMonth", g_startMonth, NULL);
        g_playerSubIni_7.SetPrivateProfileInt("PLAYER_SUBMARINE", "CrtDay", g_startDay, NULL);
        g_startHour = (int)(24.0 * (Random32() * 2.3283064365386963e-10));
        g_playerSubIni_7.SetPrivateProfileInt("PLAYER_SUBMARINE", "CrtHour", g_startHour, NULL);
        g_startMinute = (int)(60.0 * (Random32() * 2.3283064365386963e-10));
        g_playerSubIni_7.SetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMin", g_startMinute, NULL);
    }
}

// Picks the patrol area of the career and writes the departure point of the flotilla's base. (The base string id is an `int id` local: needed for the register choice.)
// The patrol area name is one of five random choices from the flotilla's table for the year,
// month and campaign.  The departure point (longitude / latitude in degrees, heading) comes from
// the base's unit in data/Campaigns/Campaign/Campaign_LND.mis, looked up by its name; with no
// base (m_base == -1) the stored departure point is written back unchanged.  The result goes to
// the [PLAYER_SUBMARINE] section of the player's submarine file.
// FUNCTION: SH3 0x00440f10
void UpdateCareerRank()
{
    int ver = g_subVersion;
    int mode = g_CampaignMode;
    int i;
    for (i = 0; i < 12; i++)
        if (g_subAmmoCfg[i].m_type == mode && g_subAmmoCfg[i].m_version == ver)
            break;
    if (GIC()->m_crtPort != -1) {
        int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
        int year = g_startYear - GIC()->m_flotillas[flot].m_date[0];
        int r = (int)(5.0 * (Random32() * 2.3283064365386963e-10));
        strcpy(GIC()->m_patrolArea, GIC()->m_flotillas[flot].m_months[year][g_startMonth - 1][g_CampaignMode][CAREERMOD_ORDERS_PICK(flot, year, r)]);
        CAREERMOD_ORDERS(flot, year)
    } else {
        strcpy(GIC()->m_patrolArea, "NULL");
    }
    int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
    int b;
    for (b = 0; b < 10; b++)
        if (GIC()->m_flotillas[flot].m_base[b] == GIC()->m_startLocation + 750)
            break;
    // SH3A-19 (B, FixDepartureBaseLookup): the home base is not in the flotilla's base list (b == 10 read
    // m_base[10]): keep the stored departure point and write it back, as with no base.
    bool noBaseEntry = GIC()->m_crtPort != -1 && b == 10 && STAB_FIX(FixDepartureBaseLookup);
    if (GIC()->m_crtPort != -1 && !noBaseEntry) {
        CMission mission;
        mission.Deserialize("data/Campaigns/Campaign/Campaign_LND.mis");
        int id = GIC()->m_flotillas[flot].m_base[b]; CUnit* unit = mission.FindUnitByName(g_MenuStrings.GetString(id), NULL);
        if (unit) {
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", unit->m_dX, NULL);
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", unit->m_dZ, NULL);
            g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", unit->m_fHeading, NULL);
        }
        GIC()->m_crtPort = GIC()->m_startLocation;
        GIC()->m_departurePointLong = GIC()->m_flotillas[flot].m_departurePointLong[b];
        GIC()->m_departurePointLat = GIC()->m_flotillas[flot].m_departurePointLat[b];
        GIC()->m_departurePointHeading = GIC()->m_flotillas[flot].m_heading[b];
    } else {
        if (noBaseEntry)
            GIC()->m_crtPort = GIC()->m_startLocation;    // SH3A-19: as the base branch does
        if (!noBaseEntry || GIC()->m_departurePointLong != 0.0 || GIC()->m_departurePointLat != 0.0) {   // A2-B-03: a point never set (0 / 0) is not written; the file keeps its last one, as the original's failed lookup left it
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", GIC()->m_departurePointLong, NULL);
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", GIC()->m_departurePointLat, NULL);
            g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", GIC()->m_departurePointHeading, NULL);
        }
    }
    g_playerSubIni_7.SaveFile(false);
}

// Records the start of the current patrol (port, departure point) and writes its description.
// Base location ids are menu string ids offset by 750 (m_startLocation + 750 is the string of the port).
// The description is menu string 0x2e filled with the boat name, position, heading, patrol area,
// port and end location.  Career modes only (g_gameMode 1 or 7).
// FUNCTION: SH3 0x004412d0
void UpdateCareerStatus()
{
    if (g_gameMode == 1 || g_gameMode == 7) {
        int cur = GIC()->m_curPatrol;
        int career = GIC()->GetCurrentCareer();
        GIC()->m_patrols[career][cur].m_desc[0] = 0;
        GIC()->m_careers[career][cur].m_crtPort = GIC()->m_crtPort;
        GIC()->m_patrols[career][cur].m_endLocation = GIC()->m_startLocation + 750;
        for (int k = 0; k < 2; k++)     // the two doubles m_departurePointLong, m_departurePointLat
            (&GIC()->m_careers[career][cur].m_departurePointLong)[k] = (&GIC()->m_departurePointLong)[k];
        GIC()->m_careers[career][cur].m_departurePointHeading = GIC()->m_departurePointHeading;
        if (GIC()->m_careers[career][cur].m_crtPort != GIC()->m_startLocation)
            CP_CAREER_NULL_GRID(GIC()->m_patrolArea) strcpy(GIC()->m_patrolArea, "NULL");
        // SH3A-62: a save at sea (m_crtPort -1) takes the departure point, port and heading from the previous
        // record, which LoadCareer fills from the current one; in the first patrol there is none (1.4b read
        // record -1, before the array) and LoadCareer filled record 0 instead.
        int prev = STAB_SEL(cur > 0 ? cur - 1 : cur, cur - 1);
        char* pos = FormatPosition(GIC()->m_crtPort == -1 ? GIC()->m_careers[career][prev].m_departurePointLong
                                                       : GIC()->m_careers[career][cur].m_departurePointLong,
                                   GIC()->m_crtPort == -1 ? GIC()->m_careers[career][prev].m_departurePointLat
                                                       : GIC()->m_careers[career][cur].m_departurePointLat,
                                   false);
        char* port;
        if (GIC()->m_crtPort == -1)
            port = GIC()->m_careers[career][prev].m_portName;
        else {
            int crt = GIC()->m_careers[career][cur].m_crtPort + 750;
            port = g_MenuStrings.GetString(crt);
        }
        float heading;
        if (GIC()->m_crtPort == -1)
            heading = *(float*)&GIC()->m_careers[career][prev].m_departurePointHeadingBits;
        else
            heading = *(float*)&GIC()->m_careers[career][cur].m_departurePointHeadingBits;
        int loc = GIC()->m_patrols[career][cur].m_endLocation;
        char* fmt = g_MenuStrings.GetString(0x2e);
        if (StabOn()) {   // UI-12: a checked format, cut to m_desc[0x200]
            char* boat_ = g_BoatNames[g_CampaignMode][g_subVersion] + 6;
            char* loc_ = g_MenuStrings.GetString(loc);
            unsigned int sl_ = StabSLen(boat_, pos, GIC()->m_patrolArea, port);
            if (StabSLen(loc_) > sl_)
                sl_ = StabSLen(loc_);
            StabFmtCut(GIC()->m_patrols[career][cur].m_desc, sizeof(GIC()->m_patrols[career][cur].m_desc), fmt, "ssfsss", sl_,
                       boat_, pos, (double)heading, GIC()->m_patrolArea, port, loc_);
        } else
        sprintf(GIC()->m_patrols[career][cur].m_desc, fmt, g_BoatNames[g_CampaignMode][g_subVersion] + 6, pos,
                (double)heading, GIC()->m_patrolArea, port, g_MenuStrings.GetString(loc));
    }
}

// Formats the last-write time of `file' in local time as "<month name> d, yyyy, hh:mm" (month
// names are menu strings 0x2b3..) and optionally returns it packed (yyyymmdd, hhmmss).  Used by
// the save / load lists.
// FUNCTION: SH3 0x004415e0
bool GetFileWriteTime(HANDLE file, char* out, long* date, long* time)
{
    FILETIME written, accessed, created;
    SYSTEMTIME local, st;
    if (!GetFileTime(file, &created, &accessed, &written))
        { STAB_DO(if (out) out[0] = 0; if (date) *date = 0; if (time) *time = 0) return false; }   // SH3B-06: no file: the outputs are defined (callers do not test the result)
    FileTimeToSystemTime(&written, &st);
    SystemTimeToTzSpecificLocalTime(NULL, &st, &local);
    int m = local.wMonth + 0x2b2; char* month = g_MenuStrings.GetString(m);
    wsprintfA(out, "%s %d, %d, %02d:%02d", month, local.wDay, local.wYear, local.wHour, local.wMinute);
    if (date || time) {
        *date = (local.wYear * 100 + local.wMonth) * 100 + local.wDay;
        *time = (local.wHour * 100 + local.wMinute) * 100 + local.wSecond;
    }
    return true;
}

extern CIniFile g_careers0Ini_0j;               // 0x5fe178  Careers_0.cfg (gameinfo.cpp)
extern int g_PlayerMedals[];                    // 0x5f6014  [10]

// Stores the state of the patrol just started into the patrol and career records and
// writes Patrols_0.cfg, Crew_Career_<n>0.cfg and Careers_0.cfg.
// FUNCTION: SH3 0x004416c0
void SaveCareer()
{
    char path[0x400];
    SYSTEMTIME st;
    int patrol = GIC()->m_curPatrol;
    int career = GIC()->GetCurrentCareer();
    PATS(patrol).m_startYear = g_startYear;
    PATS(patrol).m_startMonth = g_startMonth;
    PATS(patrol).m_startDay = g_startDay;
    PATS(patrol).m_startHour = g_startHour;
    PATS(patrol).m_startMin = g_startMinute;
    PATS(patrol).m_subType = g_CampaignMode;
    PATS(patrol).m_subVersion = g_subVersion;
    GetLocalTime(&st);
    PATS(patrol).m_realYear = st.wYear;
    PATS(patrol).m_realMonth = st.wMonth;
    PATS(patrol).m_realDay = st.wDay;
    PATS(patrol).m_realHour = st.wHour;
    PATS(patrol).m_realMin = st.wMinute;
    PATS(patrol).m_flotilla = GIC()->m_flotList[GIC()->m_flotillaIdx];
    PATS(patrol).m_startLocation = GIC()->m_startLocation + 750;
    PATS(patrol).m_endLocation = GIC()->m_startLocation + 750;
    int loc = PATS(patrol).m_startLocation; strcpy(RECS.m_portName, g_MenuStrings.GetString(loc));
    RECS.m_departurePointLong = GIC()->m_departurePointLong;
    RECS.m_departurePointLat = GIC()->m_departurePointLat;
    RECS.m_departurePointHeading = GIC()->m_departurePointHeading;
    RECS.m_rank = g_PlayerRank;
    PATS(patrol).m_renown = g_PlayerRenown;
    strcpy(PATS(patrol).m_subName, GIC()->m_subUnitName);
    strcpy(PATS(patrol).m_patrolArea, GIC()->m_patrolArea);
    for (int m = 0; m < 7; m++)
        PATS(patrol).m_nbMedals[m] = GIC()->m_medalsInPatrol[m];
    PATS(patrol).m_promotionsNb = GIC()->m_promotions;
    PATS(patrol).m_assignQual = GIC()->m_assignQual;
    PATS(patrol).m_planesDownAndCasualties[6] = 0;
    PATS(patrol).m_planesDownAndCasualties[5] = 0;
    PATS(patrol).m_planesDownAndCasualties[4] = 0;
    PATS(patrol).m_nbDaysInBase = GIC()->m_nbDaysInBase;
    MakeCareerDir(path);
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
    g_subIni_8.Destroy();
    g_subIni_8.CreateIniData(path);
    GIC()->SavePatrolsSection(patrol, career, &g_subIni_8, false);
    g_subIni_8.Destroy();
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d0.cfg", GetUserPath(), g_PlayerName, patrol);
    GIC()->SaveCrewFile(0, path);
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
    g_careers0Ini_0j.Destroy();
    g_careers0Ini_0j.CreateIniData(path);
    strcpy(RECS.m_name, g_PlayerName);
    RECS.m_rank = g_PlayerRank;
    RECS.m_z01[0] = GIC()->m_coningTower;
    RECS.m_crtBase = GIC()->m_startLocation + 750;
    RECS.m_crtPort = GIC()->m_crtPort;
    RECS.m_experience = g_playerExperience;
    RECS.m_renown = g_PlayerRenown;
    strcpy(RECS.m_e0[0], GIC()->m_e0[0]);
    for (int g = 0; g < 6; g++)
        RECS.m_z01[1 + g] = GIC()->m_guns[g + 1];
    for (int u = 0; u < 8; u++)
        RECS.m_upg[u] = GIC()->m_upgrades[u];
    for (int v = 8; v < 12; v++)
        RECS.m_boatConfig[7 + v] = GIC()->m_upgrades[v];
    RECS.m_tubeCounts[0] = GIC()->m_tubeCounts[0];
    for (int a = 0; a < GIC()->m_tubeCounts[0]; a++)
        RECS.m_foreTubeSlot[a] = GIC()->m_foreTube[a];
    RECS.m_tubeCounts[1] = GIC()->m_tubeCounts[1];
    for (int b = 0; b < GIC()->m_tubeCounts[1]; b++)
        RECS.m_aftTubesSlot[b] = GIC()->m_aftTubes[b];
    RECS.m_tubeCounts[2] = GIC()->m_tubeCounts[2];
    for (int c = 0; c < GIC()->m_tubeCounts[2]; c++)
        RECS.m_foreResInternSlot[c] = GIC()->m_foreResIntern[c];
    RECS.m_tubeCounts[3] = GIC()->m_tubeCounts[3];
    for (int d = 0; d < GIC()->m_tubeCounts[3]; d++)
        RECS.m_foreResExternSlot[d] = GIC()->m_foreResExtern[d];
    RECS.m_tubeCounts[4] = GIC()->m_tubeCounts[4];
    for (int e = 0; e < GIC()->m_tubeCounts[4]; e++)
        RECS.m_foreResExtraSlot[e] = GIC()->m_foreResExtra[e];
    RECS.m_tubeCounts[5] = GIC()->m_tubeCounts[5];
    for (int f = 0; f < GIC()->m_tubeCounts[5]; f++)
        RECS.m_aftResInternSlot[f] = GIC()->m_aftResIntern[f];
    RECS.m_tubeCounts[6] = GIC()->m_tubeCounts[6];
    for (int h = 0; h < GIC()->m_tubeCounts[6]; h++)
        RECS.m_aftResExternSlot[h] = GIC()->m_aftResExtern[h];
    for (int k = 0; k < 10; k++)
        RECS.m_medals[k] = g_PlayerMedals[k];
    GIC()->SaveCareerSection(patrol, 0, &g_careers0Ini_0j);
    g_careers0Ini_0j.Destroy();
    CAREERMOD_SAVED()
}

// Rebuilds the list of flotillas available at the career date, keeping the selected one.
// A flotilla is available from day 1 of its start month to day 31 of the end month of its last
// period.  Flotilla ids are menu string ids starting at 0x386 (index = id - 0x386).  If no
// flotilla is left at all the game exits.
// A3-G1-09 (B, FixFlotillaLastDay): the two list builders below dropped a flotilla on day 31 of its last month
// (`date < end'), while UpdateCareerDate still takes it as valid that day (`date <= end'): the boat changed flotilla
// a day early, without the transfer message, to list entry 0 or to the entry at the old index (GWX data: another
// flotilla than the regular transfer picks).  Fixed: `<=' in both, so the regular transfer runs on the 1st.
static inline bool StabFlotillaAt(int f, int date)
{
    int last = GIC()->m_flotillas[f].m_nbBases - 1;
    int end = (GIC()->m_flotillas[f].m_date1[last] * 100 + GIC()->m_flotillas[f].m_month1[last]) * 100 + 31;
    return date >= (GIC()->m_flotillas[f].m_date[0] * 100 + GIC()->m_flotillas[f].m_month[0]) * 100 + 1
        && (STAB_FIX(FixFlotillaLastDay) ? date <= end : date < end);
}
// V-01: is any flotilla available at `date' (the test of UpdateCareerAfterDays)?
static bool StabAnyFlotillaAt(int date)
{
    for (int f = 0; f < GIC()->m_nbFlotilla; f++)
        if (StabFlotillaAt(f, date))
            return true;
    return false;
}
// V-01: the flotilla to stay with when none is available any more: `sel' when it is a known flotilla id, otherwise
// the one that ends last; -1 without any flotilla data.
static int StabLastFlotilla(int sel)
{
    int best = -1, bestEnd = 0;
    for (int f = 0; f < GIC()->m_nbFlotilla; f++) {
        if (GIC()->m_flotillas[f].m_flotilla == sel)
            return sel;
        int last = GIC()->m_flotillas[f].m_nbBases - 1;
        if (last < 0)
            continue;
        int end = GIC()->m_flotillas[f].m_date1[last] * 100 + GIC()->m_flotillas[f].m_month1[last];
        if (best == -1 || end > bestEnd) {
            best = GIC()->m_flotillas[f].m_flotilla;
            bestEnd = end;
        }
    }
    return best;
}

// FUNCTION: SH3 0x00442760
void UpdateCareerAfterDays()
{
    int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
    int n = 0;
    if (GIC()->m_flotillaIdx == -1)
        GIC()->m_flotillaIdx = 0;
    int sel = GIC()->m_flotList[GIC()->m_flotillaIdx];
    int f;
    for (f = 0; f < GIC()->m_nbFlotilla; f++) {
        int last = GIC()->m_flotillas[f].m_nbBases - 1;
        int end = (GIC()->m_flotillas[f].m_date1[last] * 100 + GIC()->m_flotillas[f].m_month1[last]) * 100 + 31;
        if (date >= (GIC()->m_flotillas[f].m_date[0] * 100 + GIC()->m_flotillas[f].m_month[0]) * 100 + 1 && (STAB_FIX(FixFlotillaLastDay) ? date <= end : date < end)) {   // A3-G1-09
            GIC()->m_flotList[n] = GIC()->m_flotillas[f].m_flotilla;
            if (sel == GIC()->m_flotillas[f].m_flotilla)
                GIC()->m_flotillaIdx = n;
            n++;
        }
    }
    for (int i = n; i < GIC()->m_nbFlotilla; i++)
        GIC()->m_flotList[i] = -1;
    if (GIC()->m_flotList[GIC()->m_flotillaIdx] == -1) {
        GIC()->m_flotillaIdx = 0;
        if (GIC()->m_flotList[GIC()->m_flotillaIdx] == -1) {
            // V-01: no flotilla is left at this date (stock data: from 1 July 1945; GWX: 31 May 1945).  The original
            // leaves the game here without a word, also from the at-sea career tick (CGameInfo's 10-second update
            // -> UpdateCareerDate), which loses the patrol.  Fixed: the boat stays with the flotilla it had (or the
            // one that ended last), as the only list entry; the patrol end then closes the career ("war over").
            if (StabOn()) {
                int keep = StabLastFlotilla(sel);
                if (keep != -1) {
                    GIC()->m_flotList[0] = keep;
                    return;
                }
            }
            exit(0);
        }
    }
}

// Fills CGameInfo::m_flotList with the flotillas available at the career date.
// FUNCTION: SH3 0x00442980
void UpdateAvailableFlotillas()
{
    int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
    int n = 0;
    for (int f = 0; f < GIC()->m_nbFlotilla; f++) {
        int last = GIC()->m_flotillas[f].m_nbBases - 1;
        int end = (GIC()->m_flotillas[f].m_date1[last] * 100 + GIC()->m_flotillas[f].m_month1[last]) * 100 + 31;
        if (date >= (GIC()->m_flotillas[f].m_date[0] * 100 + GIC()->m_flotillas[f].m_month[0]) * 100 + 1 && (STAB_FIX(FixFlotillaLastDay) ? date <= end : date < end))   // A3-G1-09
            GIC()->m_flotList[n++] = GIC()->m_flotillas[f].m_flotilla;
    }
}

// Checks that the selected flotilla exists at the career date; otherwise rebuilds the flotilla
// list and selects (with a message) the first flotilla available.  Then moves the base when the
// flotilla relocated (with a message).
// FUNCTION: SH3 0x00442a80
void UpdateCareerDate()
{
    char text[100];
    char msg[100];
    int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
    int year = g_startYear;
    int date = (year * 100 + g_startMonth) * 100 + g_startDay;
    int last = GIC()->m_flotillas[flot].m_nbBases - 1;
    int end = (GIC()->m_flotillas[flot].m_date1[last] * 100 + GIC()->m_flotillas[flot].m_month1[last]) * 100 + 31;
    if (date >= (GIC()->m_flotillas[flot].m_date[0] * 100 + GIC()->m_flotillas[flot].m_month[0]) * 100 + 1 && date <= end) {
        UpdateCareerAfterDays();
    } else if (StabOn() && !StabAnyFlotillaAt(date)) {
        // V-01: the selected flotilla has ended and no other is available: the list is not cleared (the original
        // cleared it and UpdateCareerAfterDays then called exit(0), at sea from the 10-second career tick); the
        // boat keeps its flotilla and base.
    } else {
        GIC()->m_yearIdx = year - 1939;
        GIC()->m_flotList[0] = -1;
        GIC()->m_flotList[1] = -1;
        GIC()->m_flotList[2] = -1;
        GIC()->m_flotList[3] = -1;
        GIC()->m_flotList[4] = -1;
        GIC()->m_flotList[5] = -1;
        GIC()->m_flotList[6] = -1;
        GIC()->m_flotList[7] = -1;
        UpdateCareerAfterDays();
        GIC()->m_flotillaIdx = -1;
        for (int f = 0; f < GIC()->m_nbFlotilla; f++) {
            for (int n = 0; n < GIC()->m_flotillas[f].m_nbDate; n++) {
                int lastf = GIC()->m_flotillas[f].m_nbBases - 1;
                int endf = (GIC()->m_flotillas[f].m_date1[lastf] * 100 + GIC()->m_flotillas[f].m_month1[lastf]) * 100 + 31;
                if (date >= (GIC()->m_flotillas[f].m_date[0] * 100 + GIC()->m_flotillas[f].m_month[0]) * 100 + 1 &&
                    date <= endf) {
                    int i;
                    for (i = 0; i < 8; i++)
                        if (GIC()->m_flotillas[f].m_flotilla == GIC()->m_flotList[i])
                            break;
                    if (i == 8) {
                        i = 0;
                        if (GIC()->m_flotList[i] == -1) {
                            sprintf(text, "No more flotillas available");
                            MessageBoxA(NULL, text, "Engine Message", 0);
                            exit(0);
                        }
                    }
                    GIC()->m_flotillaIdx = i;
                    flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
                    char* fmt = g_MenuStrings.GetString(0x39);
                    STAB_DO(char* s_ = g_MenuStrings.GetString(flot + 0x386); StabFmtCut(msg, sizeof(msg), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(msg, fmt, g_MenuStrings.GetString(flot + 0x386)))   // UI-12
                    if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                        g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, &g_pGame->m_sim->m_units->m_log2,
                                                          SH3MOD_RADIO_SOURCE(SH3RS_CAREER, msg), 0, NULL, NULL);
                    else
                        g_pMessageBox->ShowOK(NULL, msg);
                    break;
                }
            }
            if (GIC()->m_flotillaIdx != -1)
                break;
        }
    }
    for (int i = 0; i < GIC()->m_flotillas[flot].m_nbBases; i++) {
        if (date >= (GIC()->m_flotillas[flot].m_date0[i] * 100 + GIC()->m_flotillas[flot].m_month0[i]) * 100 + 1 &&
            date <= (GIC()->m_flotillas[flot].m_date1[i] * 100 + GIC()->m_flotillas[flot].m_month1[i]) * 100 + 31 &&
            GIC()->m_startLocation != GIC()->m_flotillas[flot].m_base[i] - 750) {
            int base = GIC()->m_flotillas[flot].m_base[i];
            char* fmt = g_MenuStrings.GetString(0x2d);
            STAB_DO(char* s_ = g_MenuStrings.GetString(base); StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(text, fmt, g_MenuStrings.GetString(base)))   // UI-12
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, &g_pGame->m_sim->m_units->m_log2,
                                                  SH3MOD_RADIO_SOURCE(SH3RS_CAREER, text), 0, NULL, NULL);
            else
                g_pMessageBox->ShowOK(NULL, text);
            GIC()->m_startLocation = GIC()->m_flotillas[flot].m_base[i] - 750;
        }
    }
}

// Moves the career's base when the selected flotilla relocated at the career date (with a message).
// FUNCTION: SH3 0x00443060
void UpdateFlotillaBase()
{
    int flot = GIC()->m_flotList[GIC()->m_flotillaIdx] - 0x386;
    int year = g_startYear;
    int month = g_startMonth;
    for (int i = 0; i < GIC()->m_flotillas[flot].m_nbBases; i++) {
        int s = (GIC()->m_flotillas[flot].m_date0[i] * 100 + GIC()->m_flotillas[flot].m_month0[i]) * 100 + 1;
        int e = (GIC()->m_flotillas[flot].m_date1[i] * 100 + GIC()->m_flotillas[flot].m_month1[i]) * 100 + 31;
        int d = (year * 100 + month) * 100 + 1;
        if (d >= s && d <= e &&
            GIC()->m_startLocation != GIC()->m_flotillas[flot].m_base[i] - 750) {
            char text[100];
            int base = GIC()->m_flotillas[flot].m_base[i];
            char* fmt = g_MenuStrings.GetString(0x2d);
            STAB_DO(char* s_ = g_MenuStrings.GetString(base); StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(text, fmt, g_MenuStrings.GetString(base)))   // UI-12
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, &g_pGame->m_sim->m_units->m_log2,
                                                  SH3MOD_RADIO_SOURCE(SH3RS_CAREER, text), 0, NULL, NULL);
            else
                g_pMessageBox->ShowOK(NULL, text);
            GIC()->m_startLocation = GIC()->m_flotillas[flot].m_base[i] - 750;
        }
    }
}

// Moves the end location of a patrol of the career to the base its flotilla used at the end date.
// FUNCTION: SH3 0x00443250
void UpdateFlotillaBase(int career, int patrol)
{
    int year = GIC()->m_patrols[career][patrol].m_endYear;
    int flot = GIC()->m_patrols[career][patrol].m_flotilla - 0x386;
    int month = GIC()->m_patrols[career][patrol].m_endMonth;
    for (int i = 0; i < GIC()->m_flotillas[flot].m_nbBases; i++) {
        int s = (GIC()->m_flotillas[flot].m_date0[i] * 100 + GIC()->m_flotillas[flot].m_month0[i]) * 100 + 1;
        int e = (GIC()->m_flotillas[flot].m_date1[i] * 100 + GIC()->m_flotillas[flot].m_month1[i]) * 100 + 31;
        int d = (year * 100 + month) * 100 + 1;
        if (d >= s && d <= e &&
            GIC()->m_patrols[career][patrol].m_endLocation != GIC()->m_flotillas[flot].m_base[i]) {
            char text[100];
            int base = GIC()->m_flotillas[flot].m_base[i];
            char* fmt = g_MenuStrings.GetString(0x2d);
            STAB_DO(char* s_ = g_MenuStrings.GetString(base); StabFmtCut(text, sizeof(text), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(text, fmt, g_MenuStrings.GetString(base)))   // UI-12
            if (g_pGame->m_pageGame && ((MenuPage*)g_pGame->m_pageGame)->IsActive())
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, &g_pGame->m_sim->m_units->m_log2,
                                                  SH3MOD_RADIO_SOURCE(SH3RS_CAREER, text), 0, NULL, NULL);
            else
                g_pMessageBox->ShowOK(NULL, text);
            GIC()->m_patrols[career][patrol].m_endLocation = GIC()->m_flotillas[flot].m_base[i];
            GIC()->m_startLocation = GIC()->m_patrols[career][patrol].m_endLocation - 750;
        }
    }
}

extern CIniFile g_patrolsIni;                   // 0x5fdde8  Patrols.cfg (gameinfo.cpp)
extern float g_lastHull;                        // 0x566a28
void CountRatingGrades(int* a, int* b, int* c); // 0x440290

// Ends the current patrol: grows the patrol / career tables when full, fills in the patrol
// record (dates, crew counts, medals, promotions), saves Patrols.cfg and the career.
// The per-career patrol and career tables (111 careers) grow in steps of 25 records.
// Crew medal budget of the patrol (SPatrol::m_nbMedals, order 2nd class cross, 1st class cross,
// German cross, Knight's cross, front clasp, U-boat badge, wounded badge), basic.cfg
// [MEDALS_CREW]: U-boat badge <= renown / RenownStep; with T = warship + merchant tonnage (GRT):
// front clasp <= T / SunkInPatrol, 2nd class <= T / RenownStep2ndClass, 1st class <=
// T / SunkInPatrol1stClass, German cross <= T / SunkInPatrolGerman, Knight's cross <=
// T / SunkInPatrolKnights (zero below one step); each also capped by the eligible crew count.
// Promotions: 0..4 by the patrol renown against [PROMOTIONS] RenownStep0..3, capped by the crew
// members MarkPromotions finds.  The hull state is stored as a percentage of the boat's hull.
// FUNCTION: SH3 0x004434a0
void StartNewPatrol()
{
    GIC()->m_curPatrol++;
    if (GIC()->m_curPatrol >= GIC()->m_nPatrols) {
        void* tmp[111];
        for (int a = 0; a < 111; a++)
            { int n = GIC()->m_nPatrols + 25; tmp[a] = EngAlloc(n * sizeof(SPatrol), 0, 0); }
        STAB_DO(int z; for (z = 0; z < 111 && tmp[z]; z++) ; if (z < 111) { for (z = 0; z < 111; z++) { if (tmp[z]) EngFree(tmp[z]); } goto stabNoGrow23; }) for (int b = 0; b < 111; b++)   // SH3A-23: an allocation failed: keep the old tables (the patrol record still fits)
            memcpy(tmp[b], GIC()->m_patrols[b], GIC()->m_nPatrols * sizeof(SPatrol));
        for (int c = 0; c < 111; c++)
            EngFree(GIC()->m_patrols[c]);
        for (int d = 0; d < 111; d++)
            { int n = GIC()->m_nPatrols + 25; STAB_DO(GIC()->m_patrols[d] = (SPatrol*)tmp[d]) STAB_ORIG(GIC()->m_patrols[d] = (SPatrol*)EngAlloc(n * sizeof(SPatrol), 0, 0)) }   // SH3A-23: the grown copy becomes the table (no second allocation)
        for (int e = 0; e < 111; e++)
            STAB_ORIG(memcpy(GIC()->m_patrols[e], tmp[e], GIC()->m_nPatrols * sizeof(SPatrol)))
        for (int f = 0; f < 111; f++)
            STAB_ORIG(EngFree(tmp[f]))
        for (int g = 0; g < 111; g++)
            for (int k = GIC()->m_nPatrols; k < GIC()->m_nPatrols + 25; k++)
                GIC()->ResetPatrol(g, k);
        for (int h = 0; h < 111; h++)
            { int n = STAB_SEL((GIC()->m_nCareerSlots > GIC()->m_nPatrols ? GIC()->m_nCareerSlots : GIC()->m_nPatrols), GIC()->m_nPatrols) + 25; tmp[h] = EngAlloc(n * sizeof(SCareer), 0, 0); }   // SH3A-23: room for the own count and for every patrol index
        STAB_DO(int z; for (z = 0; z < 111 && tmp[z]; z++) ; if (z < 111) { for (z = 0; z < 111; z++) { if (tmp[z]) EngFree(tmp[z]); } goto stabNoGrow23; }) for (int j = 0; j < 111; j++)   // SH3A-23
            memcpy(tmp[j], GIC()->m_careers[j], STAB_SEL(GIC()->m_nCareerSlots, GIC()->m_nPatrols) * sizeof(SCareer));   // SH3A-23: the career table holds m_nCareerSlots records
        for (int m = 0; m < 111; m++)
            EngFree(GIC()->m_careers[m]);
        for (int n = 0; n < 111; n++)
            { int k = GIC()->m_nPatrols + 25; STAB_DO(GIC()->m_careers[n] = (SCareer*)tmp[n]) STAB_ORIG(GIC()->m_careers[n] = (SCareer*)EngAlloc(k * sizeof(SCareer), 0, 0)) }   // SH3A-23
        for (int o = 0; o < 111; o++)
            STAB_ORIG(memcpy(GIC()->m_careers[o], tmp[o], GIC()->m_nPatrols * sizeof(SCareer)))
        for (int p = 0; p < 111; p++)
            STAB_ORIG(EngFree(tmp[p]))
        for (int r = 0; r < 111; r++)
            for (int k = STAB_SEL(GIC()->m_nCareerSlots, GIC()->m_nPatrols); k < STAB_SEL(GIC()->m_nCareerSlots, GIC()->m_nPatrols) + 25; k++)   // SH3A-23: the new career records
                GIC()->ResetCareerRecord(r, k);
        GIC()->m_nPatrols += 25;
        GIC()->m_nCareerSlots += 25;
    } STAB_DO(stabNoGrow23: ;)   // SH3A-23: the target of a failed growth
    int patrol = GIC()->m_curPatrol - 1;
    int career = GIC()->GetCurrentCareer();
    SYSTEMTIME st;
    PATS(patrol).m_patrolNumber = patrol;
    PATS(patrol).m_endYear = g_pGame->m_sim->m_time.wYear;
    PATS(patrol).m_endMonth = g_pGame->m_sim->m_time.wMonth;
    PATS(patrol).m_endDay = g_pGame->m_sim->m_time.wDay;
    PATS(patrol).m_endHour = g_pGame->m_sim->m_time.wHour;
    PATS(patrol).m_endMin = g_pGame->m_sim->m_time.wMinute;
    GetLocalTime(&st);
    PATS(patrol).m_realYear = st.wYear;
    PATS(patrol).m_realMonth = st.wMonth;
    PATS(patrol).m_realDay = st.wDay;
    PATS(patrol).m_realHour = st.wHour;
    PATS(patrol).m_realMin = st.wMinute;
    PATS(patrol).m_subType = g_CampaignMode;
    PATS(patrol).m_subVersion = g_subVersion;
    UpdateFlotillaBase();
    PATS(patrol).m_endLocation = GIC()->m_startLocation + 750;
    strcpy(PATS(patrol).m_subName, GIC()->m_subUnitName);
    int q0;
    int q1;
    int q2;
    int q3;
    int q6;
    int q7;
    int q8;
    int sea;
    int po;
    int off;
    {
        int a = 0, b = 0, c = 0;
        CountRatingGrades(&a, &b, &c);
        PATS(patrol).m_planesDownAndCasualties[1] = a;
        PATS(patrol).m_planesDownAndCasualties[2] = b;
        PATS(patrol).m_planesDownAndCasualties[3] = c;
    }
    off = 0;
    po = 0;
    sea = 0;
    q8 = 0;
    q7 = 0;
    q6 = 0;
    q3 = 0;
    q2 = 0;
    q1 = 0;
    q0 = 0;
    CountCrewQualifications(&off, &po, &sea, &q8, &q7, &q6, &q3, &q2, &q1, &q0);
    PATS(patrol).m_planesDownAndCasualties[4] = off;
    PATS(patrol).m_planesDownAndCasualties[5] = po;
    PATS(patrol).m_planesDownAndCasualties[6] = sea;
    PATS(patrol).m_nbMedals[6] = q8;
    PATS(patrol).m_nbMedals[5] = q7;
    PATS(patrol).m_nbMedals[4] = q6;
    PATS(patrol).m_nbMedals[3] = q3;
    PATS(patrol).m_nbMedals[2] = q2;
    PATS(patrol).m_nbMedals[1] = q1;
    PATS(patrol).m_nbMedals[0] = q0;
    strcpy(PATS(patrol).m_patrolArea, GIC()->m_patrolArea);
    PATS(patrol).m_hullIntegrity = g_lastHull / GIC()->m_hull * 100.0f;
    if (PATS(patrol).m_renown >= GIC()->m_renownStepCrew) {
        if (PATS(patrol).m_nbMedals[5] > (int)(PATS(patrol).m_renown / GIC()->m_renownStepCrew))
            PATS(patrol).m_nbMedals[5] = (int)(PATS(patrol).m_renown / GIC()->m_renownStepCrew);
    } else
        PATS(patrol).m_nbMedals[5] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrol) {
        if (PATS(patrol).m_nbMedals[4] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol))
            PATS(patrol).m_nbMedals[4] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol);
    } else
        PATS(patrol).m_nbMedals[4] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_renownStep2ndClass) {
        if (PATS(patrol).m_nbMedals[0] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_renownStep2ndClass))
            PATS(patrol).m_nbMedals[0] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_renownStep2ndClass);
    } else
        PATS(patrol).m_nbMedals[0] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrol1stClass) {
        if (PATS(patrol).m_nbMedals[1] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol1stClass))
            PATS(patrol).m_nbMedals[1] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol1stClass);
    } else
        PATS(patrol).m_nbMedals[1] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrolGerman) {
        if (PATS(patrol).m_nbMedals[2] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolGerman))
            PATS(patrol).m_nbMedals[2] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolGerman);
    } else
        PATS(patrol).m_nbMedals[2] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrolKnights) {
        if (PATS(patrol).m_nbMedals[3] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolKnights))
            PATS(patrol).m_nbMedals[3] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolKnights);
    } else
        PATS(patrol).m_nbMedals[3] = 0;
    CAREERMOD_CREW_MEDALS(career, patrol)
    PATS(patrol).m_flotilla = GIC()->m_flotList[GIC()->m_flotillaIdx];
    if (PATS(patrol).m_renown >= GIC()->m_renownStep[3])
        PATS(patrol).m_promotionsNb = 4;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[2])
        PATS(patrol).m_promotionsNb = 3;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[1])
        PATS(patrol).m_promotionsNb = 2;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[0])
        PATS(patrol).m_promotionsNb = 1;
    else
        PATS(patrol).m_promotionsNb = 0;
    CAREERMOD_PROMOTIONS(career, patrol)
    int n = MarkPromotions();
    if (n < PATS(patrol).m_promotionsNb)
        PATS(patrol).m_promotionsNb = n;
    if (PATS(patrol).m_nbMedals[5] > q7)
        PATS(patrol).m_nbMedals[5] = q7;
    if (PATS(patrol).m_nbMedals[4] > q6)
        PATS(patrol).m_nbMedals[4] = q6;
    if (PATS(patrol).m_nbMedals[3] > q3)
        PATS(patrol).m_nbMedals[3] = q3;
    if (PATS(patrol).m_nbMedals[2] > q2)
        PATS(patrol).m_nbMedals[2] = q2;
    if (PATS(patrol).m_nbMedals[1] > q1)
        PATS(patrol).m_nbMedals[1] = q1;
    if (PATS(patrol).m_nbMedals[0] > q0)
        PATS(patrol).m_nbMedals[0] = q0;
    CAREERMOD_PATROL_RESULT(career, patrol, q0, q1, q2, q3, q6, q7, q8, n)
    PATS(patrol).m_assignQual = (char)InitQualificationFlags() != 0;
    GIC()->m_promotions = PATS(patrol).m_promotionsNb;
    GIC()->m_assignQual = PATS(patrol).m_assignQual;
    for (int m = 0; m < 7; m++)
        GIC()->m_medalsInPatrol[m] = PATS(patrol).m_nbMedals[m];
    PATS(patrol).m_nbDaysInBase = g_daysAtBase;
    GIC()->SavePatrolsSection(GIC()->m_curPatrol - 1, GIC()->GetCurrentCareer(), &g_patrolsIni, true);
    ReloadCareerState();
}

#if defined(SH3MOD_ENABLED)
// ---- the mod API's career role (SH3OV_CAREER) and events (5G G2): the helpers of the CAREERMOD_ macros above
// The patrol record as SH3CareerPatrol (PatrolResult here; SH3EV_PATROL_END in PageFinal.cpp)
__declspec(noinline) void ModCareerFillPatrol(SH3CareerPatrol* c, int career, int patrol)
{
    memset(c, 0, sizeof(*c));
    c->size = sizeof(*c);
    c->patrol = patrol + 1;
    SPatrol* p = &PATS(patrol);
    c->flotilla = p->m_flotilla;
    memcpy(c->area, p->m_patrolArea, sizeof(c->area) - 1);
    c->tonnage = p->m_tonnage;
    c->merchantTonnage = p->m_merchantTonnageSunk;
    c->warshipTonnage = p->m_warshipTonnageSunk;
    c->ships = p->m_kills;
    c->merchants = p->m_merchantShipsSunkNb;
    c->warships = p->m_warShipsSunkNb;
    c->aircraft = p->m_planesDownAndCasualties[0];
    c->completed = p->m_completedPatrol ? 1 : 0;
    c->gridReached = p->m_reachGridObjCompleted ? 1 : 0;
    c->gridPatrolled = p->m_patrolGridObjCompleted ? 1 : 0;
    c->hull = p->m_hullIntegrity;
    c->crewLost = p->m_planesDownAndCasualties[1] + p->m_planesDownAndCasualties[2] + p->m_planesDownAndCasualties[3];
    c->crewWounded = p->m_planesDownAndCasualties[4] + p->m_planesDownAndCasualties[5] + p->m_planesDownAndCasualties[6];
    c->renown = p->m_renown;
    c->careerRenown = g_PlayerRenown;
    for (int i = 0; i < 7; i++)
        c->crewMedals[i] = p->m_nbMedals[i];
    c->promotions = p->m_promotionsNb;
}

static __declspec(noinline) void ModCareerPatrolResult(int career, int patrol, const int* maxima, int promotionsMax)
{
    SH3CareerPatrol c;
    ModCareerFillPatrol(&c, career, patrol);
    int i;
    for (i = 0; i < 7; i++)
        c.crewMedalsMax[i] = maxima[i] > 0 ? maxima[i] : 0;
    c.promotionsMax = promotionsMax > 0 ? promotionsMax : 0;
    SH3CareerAwards a;
    a.renown = c.renown;
    for (i = 0; i < 7; i++)
        a.crewMedals[i] = c.crewMedals[i];
    a.promotions = c.promotions;
    if (SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_PATROL_RESULT, &c, &a) != SH3MOD_OK)
        return;
    SPatrol* p = &PATS(patrol);
    if (a.renown != p->m_renown) {          // (the career's renown moves with the patrol's)
        g_PlayerRenown += a.renown - p->m_renown;
        p->m_renown = a.renown;
    }
    for (i = 0; i < 7; i++)
        if (a.crewMedals[i] != p->m_nbMedals[i])
            p->m_nbMedals[i] = a.crewMedals[i];
    if (a.promotions != p->m_promotionsNb)
        p->m_promotionsNb = a.promotions;
}

static __declspec(noinline) void ModCareerOrders(int flot, int year)
{
    SH3PatrolOrders o;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    o.patrol = GIC()->m_curPatrol + 1;
    o.flotilla = GIC()->m_flotList[GIC()->m_flotillaIdx];
    o.year = g_startYear;
    o.month = g_startMonth;
    for (int k = 0; k < 5; k++)
        memcpy(o.choices[k], GIC()->m_flotillas[flot].m_months[year][g_startMonth - 1][g_CampaignMode][k], 10);
    SH3PatrolArea a;
    memset(&a, 0, sizeof(a));
    memcpy(a.name, GIC()->m_patrolArea, sizeof(GIC()->m_patrolArea) - 1);
    SH3PatrolArea given = a;
    if (SH3MOD_OVERRIDE(SH3OV_CAREER, SH3MOD_CAREER_ORDERS, &o, &a) != SH3MOD_OK)
        return;
    a.name[sizeof(a.name) - 1] = 0;         // (written only when the owner changed the copy it was given)
    if (memcmp(&a, &given, sizeof(a)) != 0 && strlen(a.name) < sizeof(GIC()->m_patrolArea))
        strcpy(GIC()->m_patrolArea, a.name);
}

// (part 3) the career's filters
static __declspec(noinline) void ModCareerPromotions(int career, int patrol)
{
    SH3CtxPromotion c = { sizeof(c), patrol + 1, PATS(patrol).m_renown };
    sh3i32 v = SH3MOD_FILTER_I32(SH3F_PROMOTION, &c, PATS(patrol).m_promotionsNb);
    if (v != PATS(patrol).m_promotionsNb)
        PATS(patrol).m_promotionsNb = v < 0 ? 0 : v;
}

static __declspec(noinline) void ModCareerCrewMedals(int career, int patrol)
{
    for (int i = 0; i < 7; i++) {
        SH3CtxCrewMedal c = { sizeof(c), patrol + 1, i, PATS(patrol).m_renown,
                              PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk };
        sh3i32 v = SH3MOD_FILTER_I32(SH3F_MEDAL, &c, PATS(patrol).m_nbMedals[i]);
        if (i == 6 && v > PATS(patrol).m_nbMedals[i])
            v = PATS(patrol).m_nbMedals[i];   // (the wound badges: the game's count is the men it found; 0..5 capped below)
        if (v != PATS(patrol).m_nbMedals[i])
            PATS(patrol).m_nbMedals[i] = v < 0 ? 0 : v;
    }
}

static __declspec(noinline) int ModCareerOrdersPick(int flot, int year, int r)
{
    SH3PatrolOrders o;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    o.patrol = GIC()->m_curPatrol + 1;
    o.flotilla = GIC()->m_flotList[GIC()->m_flotillaIdx];
    o.year = g_startYear;
    o.month = g_startMonth;
    for (int k = 0; k < 5; k++)
        memcpy(o.choices[k], GIC()->m_flotillas[flot].m_months[year][g_startMonth - 1][g_CampaignMode][k], 10);
    sh3i32 v = SH3MOD_FILTER_I32(SH3F_PATROL_ORDERS, &o, r);
    return v >= 0 && v < 5 ? v : r;
}

static __declspec(noinline) int ModCareerRefitDays(int career, int days)
{
    int last = GIC()->m_curPatrol - 1;      // (the caller's test: m_curPatrol is not 0)
    SH3CtxRefit c = { sizeof(c), last + 1, last >= 0 ? PATS(last).m_hullIntegrity : 100.0f };
    float f = SH3MOD_FILTER_F32(SH3F_REFIT_TIME, &c, (float)days);
    if (f == (float)days || f != f)
        return days;
    if (f < 0.0f)
        f = 0.0f;
    if (f > 3650.0f)
        f = 3650.0f;
    return (int)(f + 0.5f);
}

static __declspec(noinline) void ModCareerSaved()
{
    SH3EvCareerSaved e = { sizeof(e), GIC()->m_curPatrol + 1 };
    SH3MOD_RAISE(SH3EV_CAREER_SAVED, &e)
}
#endif
