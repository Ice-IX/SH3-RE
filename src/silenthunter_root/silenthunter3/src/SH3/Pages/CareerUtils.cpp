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
#include "../CrewData.h"      // CCrewRange, CCrewMode, CCrewData g_CrewData (PageBarracks_ext.h's too)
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
#include "../../Stability/Stability.h"   // (in front of #line 18: no line moves)
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#line 18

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

// Tests two float fields of the simulation's player unit (sum above 0.1).  The name is a
// reconstruction; what the two fields measure is not established.
// FUNCTION: SH3 0x0043deb0
bool IsCampaignOver()
{
    CSimUnitU* unit = (CSimUnitU*)g_pGame->m_sim->m_player;
    return unit->m_28->m_80 + unit->m_94 > 0.1f;  // bool: every caller tests al (0x4045f1)


}

// Maps an index 0..12 through a fixed 14-entry table (several inputs share an output; the last
// table entry is zero).  Callers use it to turn a rank / grade index into a display index.
// FUNCTION: SH3 0x0043def0
int MapRankIndex(int i)
{
    int map[14] = { 0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11 };
    return map[i];
}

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

// Searches the compartments (11) of the boat of the current campaign for a crew slot whose
// required qualification is `qual'.  On success *comp is the compartment's type and *slot the
// slot index in it; otherwise both are -1.
// FUNCTION: SH3 0x0043df60
inline void FindCrewSlotForQual(int* comp, int* slot, int qual)   // inline (FITTED): CampaignUtils.cpp has the same definition, see there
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
    GIC()->m_careers[career][patrol].m_448[0] = GIC()->m_tubeCounts[0];
    GIC()->m_careers[career][patrol].m_448[1] = GIC()->m_tubeCounts[1];
    GIC()->m_careers[career][patrol].m_448[2] = GIC()->m_tubeCounts[2];
    GIC()->m_careers[career][patrol].m_448[3] = GIC()->m_tubeCounts[3];
    GIC()->m_careers[career][patrol].m_448[4] = GIC()->m_tubeCounts[4];
    GIC()->m_careers[career][patrol].m_448[5] = GIC()->m_tubeCounts[5];
    GIC()->m_careers[career][patrol].m_448[6] = GIC()->m_tubeCounts[6];
    for (int a = 0; a < GIC()->m_careers[career][patrol].m_448[0]; a++)
        GIC()->m_careers[career][patrol].m_foreTubeSlot[a] = GIC()->m_foreTube[a];
    for (int b = 0; b < GIC()->m_careers[career][patrol].m_448[1]; b++)
        GIC()->m_careers[career][patrol].m_aftTubesSlot[b] = GIC()->m_aftTubes[b];
    for (int c = 0; c < GIC()->m_careers[career][patrol].m_448[2]; c++)
        GIC()->m_careers[career][patrol].m_foreResInternSlot[c] = GIC()->m_foreResIntern[c];
    for (int d = 0; d < GIC()->m_careers[career][patrol].m_448[3]; d++)
        GIC()->m_careers[career][patrol].m_foreResExternSlot[d] = GIC()->m_foreResExtern[d];
    for (int e = 0; e < GIC()->m_careers[career][patrol].m_448[4]; e++)
        GIC()->m_careers[career][patrol].m_foreResExtraSlot[e] = GIC()->m_foreResExtra[e];
    for (int f = 0; f < GIC()->m_careers[career][patrol].m_448[5]; f++)
        GIC()->m_careers[career][patrol].m_aftResInternSlot[f] = GIC()->m_aftResIntern[f];
    for (int g = 0; g < GIC()->m_careers[career][patrol].m_448[6]; g++)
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
// A member qualifies when he has made at least one patrol (m_40), his experience reaches the
// threshold of the next grade (basic.cfg [CREW_<g>] Experience) and, for the two grade steps
// that change a crew class, the boat's limits allow it: seaman -> petty officer (grade 2 -> 3)
// needs room under NrMaxPO and enough seamen left over NrMinSeamen (slots 30..32 never qualify);
// petty officer -> officer (grade 5 -> 6) the same with NrMinOff / NrMaxOff.  Grade 8 is the top.
STAB_SWITCH(FixPromotionMarks, 1)   // SH3A-25 (the same switch in PageBarracks.cpp ShowQualPage)
// FUNCTION: SH3 0x0043ea60 (the reloads of g_CrewRanges[k].last / mode / counters: the flag store through `crew' and g_CrewData; the per-arm experience tests: the merged `jmp' tail)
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
            // the experience test and flag store in each arm (sh3.exe cross-jumps the copies); FITTED: through `crew', the id test on g_crew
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
// m_da[0..8] is the per-member "may take this qualification" mask: all set, then the
// qualifications already held (list[0..count)) cleared.  Officers (records 0..12) can hold up to
// three; petty officers (grade >= 3) in the category ranges only one.
// FUNCTION: SH3 0x0043ebb0 (recipe 13: writes through the `crew' alias of g_crew make cl reload g_CrewRanges[k].last, as the original; FITTED mix of alias and global forms)
bool InitQualificationFlags()
{
    bool any = false; SCrewRec* crew = g_crew;
    for (int i = 0; i < 13; i++) {
        if (g_crew[i].id != -1 && g_crew[i].m_nQual < 3) {
            memset(crew[i].m_qualFlag, 1, 9);
            for (int j = 0; j < g_crew[i].m_nQual; j++)
                { STAB_DO(if ((unsigned int)g_crew[i].m_qual[j] < 9) g_crew[i].m_qualFlag[g_crew[i].m_qual[j]] = false) STAB_ORIG(g_crew[i].m_qualFlag[g_crew[i].m_qual[j]] = false) }   // SH3A-12: a crew-file qualification outside 0..8 cleared a byte elsewhere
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
                    { STAB_DO(if ((unsigned int)crew[j].m_qual[0] < 9) crew[j].m_qualFlag[crew[j].m_qual[0]] = false) STAB_ORIG(crew[j].m_qualFlag[crew[j].m_qual[0]] = false) }   // SH3A-12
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
    RECS.m_14c[0] = 0;
    RECS.m_14c[1] = 0;
    RECS.m_14c[2] = 0;
    RECS.m_14c[3] = 0;
    RECS.m_14c[4] = 0;
    RECS.m_14c[5] = 0;
    RECS.m_164 = 0;
    RECS.m_168 = 0;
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
    RECS.m_1b8 = 0;
    RECS.m_1bc = 0;
    RECS.m_1c0 = 0;
    RECS.m_planesDownNb = 0;
    for (int t = 0; t < 10; t++)
        RECS.m_flotillas[t].m_flotilla = 0;
    int n = 0;
    for (int i = 0; i < GIC()->m_curPatrol; i++) {
        if (i == 0) {
            RECS.m_14c[0] = PATS(0).m_startMonth;
            RECS.m_14c[1] = PATS(0).m_startDay;
            RECS.m_14c[2] = PATS(0).m_startYear;
        }
        if (i == GIC()->m_curPatrol - 1) {
            RECS.m_14c[3] = PATS(i).m_endMonth;
            RECS.m_14c[4] = PATS(i).m_endDay;
            RECS.m_14c[5] = PATS(i).m_endYear;
            RECS.m_164 = PATS(i).m_flotilla;
            RECS.m_168 = PATS(i).m_endLocation;
        }
        RECS.m_tonnageSunk += PATS(i).m_tonnage;
        RECS.m_merchantTotalTonnage += PATS(i).m_merchantTonnageSunk;
        RECS.m_warshipsTotalTonnage += PATS(i).m_warshipTonnageSunk;
        RECS.m_shipsSunkNb += PATS(i).m_kills;
        RECS.m_merchantTotalShipsSunk += PATS(i).m_merchantShipsSunkNb;
        RECS.m_warshipsTotalShipsSunk += PATS(i).m_warShipsSunkNb;
        RECS.m_patrolCraftSunk += PATS(i).m_088[0];
        RECS.m_corvetteSunk += PATS(i).m_088[1];
        RECS.m_frigateSunk += PATS(i).m_088[2];
        RECS.m_destroyerEscortSunk += PATS(i).m_088[3];
        RECS.m_destroyerSunk += PATS(i).m_088[4];
        RECS.m_mineSweeperSunk += PATS(i).m_088[5];
        RECS.m_lightCruiserSunk += PATS(i).m_088[6];
        RECS.m_heavyCruiserSunk += PATS(i).m_088[7];
        RECS.m_escortCarrierSunk += PATS(i).m_088[8];
        RECS.m_aircraftCarrierSunk += PATS(i).m_088[9];
        RECS.m_battleCruiserSunk += PATS(i).m_088[10];
        RECS.m_battleShipSunk += PATS(i).m_088[11];
        RECS.m_mineLayingShipSunk += PATS(i).m_088[12];
        RECS.m_auxiliaryCruiserSunk += PATS(i).m_088[13];
        RECS.m_planesDownNb += PATS(i).m_5f00[0];
        RECS.m_1b8 += PATS(i).m_5f00[1];
        RECS.m_1bc += PATS(i).m_5f00[2];
        RECS.m_1c0 += PATS(i).m_5f00[3];
        int j;
        // SH3A-09 (B, FixCareerFlotillaList): scan the n entries found so far, not i entries (from the
        // 15th patrol on j ran past m_flotillas[10] into m_164, the last patrol's flotilla).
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
    RECS.m_1c4 = g_CampaignMode;
    RECS.m_1c8 = g_subVersion;
    for (int e = 0; e < 2; e++)
        strcpy(RECS.m_e0[e], GIC()->m_e0[e]);
    RECS.m_z01[0] = GIC()->m_coningTower;
    for (int g = 0; g < 6; g++)
        RECS.m_z01[1 + g] = GIC()->m_guns[g + 1];
    for (int u = 0; u < 8; u++)
        RECS.m_upg[u] = GIC()->m_upgrades[u];
    for (int v = 10; v < 12; v++)
        RECS.m_3cc[7 + v] = GIC()->m_upgrades[v];
    RECS.m_170 = GIC()->m_departurePointLong;
    RECS.m_178 = GIC()->m_departurePointLat;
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
    g_CrewRanges[0].last = g_CrewQuota[g_CampaignMode].cat[0].count + 13;
    g_CrewRanges[1].last = g_CrewQuota[g_CampaignMode].cat[1].count + 28;
    g_CrewRanges[2].last = g_CrewQuota[g_CampaignMode].cat[2].count + 30;
    g_CrewRanges[3].last = g_CrewQuota[g_CampaignMode].cat[3].count + 33;
    g_CrewRanges[4].last = g_CrewQuota[g_CampaignMode].cat[4].count + 43;
    g_CrewRanges[5].last = g_CrewQuota[g_CampaignMode].cat[5].count + 53;
    g_CrewRanges[6].last = g_CrewQuota[g_CampaignMode].cat[6].count + 67;
    g_CrewRanges[7].last = g_CrewQuota[g_CampaignMode].cat[7].count + 83;
    g_CrewRanges[0].first = 13;
    g_CrewRanges[1].first = 28;
    g_CrewRanges[2].first = 30;
    g_CrewRanges[3].first = 33;
    g_CrewRanges[4].first = 43;
    g_CrewRanges[5].first = 53;
    g_CrewRanges[6].first = 67;
    g_CrewRanges[7].first = 83;
    g_CrewRanges[8].first = 99;
    g_CrewRanges[8].last = g_CrewQuota[g_CampaignMode].cat[8].count + 99;
    int mode = g_CampaignMode; if (mode == 0 || mode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_CrewQuota[mode].cat[9].count + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_CrewQuota[mode].cat[10].count + 20;
    g_CrewRanges[11].first = 107;
    g_CrewRanges[11].last = g_CrewQuota[mode].cat[11].count + 107;
}

// Counts the crew on board by SCrewRec::kind, the health status (0 -> *a, 1 -> *b, 2 -> *c; by the
// patrol report's use 1 is wounded and 2 dead): category ranges with a non-zero quota plus the
// officers (records 0..12 of grade >= 6; record 10 is skipped in campaign modes 0 and 3).  When
// the stored crew total g_5fd91c is larger, the remainder goes to *c.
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
            if (g_crew[i].id != -1 && g_CrewQuota[g_CampaignMode].cat[k].count) {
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
    if (g_5fd91c > *a + *b + *c)
        *c = g_5fd91c - *a - *b;
}

// Counts the dead crew (kind 2) by class: officers (grade >= 6) -> *a, petty officers
// (grades 3..5) -> *b, seamen (grades 0..2) -> *c.  StartNewPatrol stores the three counts in the
// patrol record as OffDead / PODead / SeamenDead.
// FUNCTION: SH3 0x00440290 (g_CampaignMode is re-read after the counter stores: g_CrewData; the officer test in two arms as CountCrewGrades)
void CountRatingGrades(int* a, int* b, int* c)
{
    *c = 0;
    *b = 0;
    *a = 0;
    int k;
    for (k = 0; k < 12; k++) {
        for (int i = g_CrewRanges[k].first; i < g_CrewRanges[k].last; i++) {
            if (g_crew[i].id != -1 && g_crew[i].m_healthStatus == 2 && g_CrewQuota[g_CampaignMode].cat[k].count) {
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
// 0..idx-1 is already held.  The medal order matches SPatrol::m_5f1c (see StartNewPatrol).
// FUNCTION: SH3 0x00440390
inline void CountNewSkill(int slot, int idx, int* count, bool qualified)   // inline: CountCrewQualifications' `false' calls are inlined (sh3.exe aligns the dead loop's label)
{
    SCrewRec* crew = g_crew;    // local alias of the global for the loop (codegen-recipes item 27)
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
// FUNCTION: SH3 0x00440430 (the unqualified checks are inlined CountNewSkill(.., false) calls: sh3.exe aligns the labels after them, which are the dead loop's; the mode reloads after the record stores come from g_CrewData)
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
            if (!g_CrewQuota[g_CampaignMode].cat[k].count)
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
            if (g_crew[i].id == -1 && g_CrewQuota[side].cat[k].count)
                return i;
        }
    }
    return -1;
}

// Sets the crew slot ranges and counts the crew per grade (career start).
// STUB: SH3 0x00440900 (535 of 535 bytes; fableS6 / S7: InitCrewRanges' statements as the head, the quota through a second counter n (two pointer induction variables), the officers counted per arm as in CountCrewGrades (g_nOfficers is then the promoted counter); left, ONE fact: sh3.exe reads g_CrewRanges[k].last in the guard and again for the trip count, ours keeps the optimizer's bound variable in a register and the campaign mode in esi; oracle `ben:182:-1:0')
void PrepareCareerStart()
{
    g_nOfficers = 0;
    g_nPettyOfficers = 0;
    g_nSeamen = 0;
    g_CrewRanges[0].last = g_CrewQuota[g_CampaignMode].cat[0].count + 13;
    g_CrewRanges[1].last = g_CrewQuota[g_CampaignMode].cat[1].count + 28;
    g_CrewRanges[2].last = g_CrewQuota[g_CampaignMode].cat[2].count + 30;
    g_CrewRanges[3].last = g_CrewQuota[g_CampaignMode].cat[3].count + 33;
    g_CrewRanges[4].last = g_CrewQuota[g_CampaignMode].cat[4].count + 43;
    g_CrewRanges[5].last = g_CrewQuota[g_CampaignMode].cat[5].count + 53;
    g_CrewRanges[6].last = g_CrewQuota[g_CampaignMode].cat[6].count + 67;
    g_CrewRanges[7].last = g_CrewQuota[g_CampaignMode].cat[7].count + 83;
    g_CrewRanges[0].first = 13;
    g_CrewRanges[1].first = 28;
    g_CrewRanges[2].first = 30;
    g_CrewRanges[3].first = 33;
    g_CrewRanges[4].first = 43;
    g_CrewRanges[5].first = 53;
    g_CrewRanges[6].first = 67;
    g_CrewRanges[7].first = 83;
    g_CrewRanges[8].first = 99;
    g_CrewRanges[8].last = g_CrewQuota[g_CampaignMode].cat[8].count + 99;
    int mode = g_CampaignMode; if (mode == 0 || mode == 3)
        g_CrewRanges[9].last = 20;
    else
        g_CrewRanges[9].last = g_CrewQuota[mode].cat[9].count + 17;
    g_CrewRanges[10].first = 20;
    g_CrewRanges[9].first = 17;
    g_CrewRanges[10].last = g_CrewQuota[mode].cat[10].count + 20;
    g_CrewRanges[11].first = 107;
    g_CrewRanges[11].last = g_CrewQuota[mode].cat[11].count + 107;
    int n = mode * 12;
    for (int k = 0; k < 12; k++, n++) {
        for (int j = g_CrewRanges[k].first; j < g_CrewRanges[k].last; j++) {
            if (g_crew[j].id != -1 && g_CrewQuota[0].cat[n].count) {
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
    g_5fd91c = g_nSeamen + g_nPettyOfficers + g_nOfficers;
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
        if (g_daysAtBase < GIC()->m_nbDaysInBase && GIC()->m_curPatrol && GIC()->m_1d9cec) {
            long date, time;
            int endDate = (GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endYear * 100 +
                           GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endMonth) * 100 +
                          GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endDay;
            int endTime = GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endHour * 100 +
                          GIC()->m_patrols[career][GIC()->m_curPatrol - 1].m_endMin;
            g_daysAtBase = 0;
            AddMinutesToDateAndTime(endDate, endTime, GIC()->m_nbDaysInBase * 1440, &date, &time);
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
        strcpy(GIC()->m_patrolArea, GIC()->m_flotillas[flot].m_months[year][g_startMonth - 1][g_CampaignMode][r]);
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
        int id = GIC()->m_flotillas[flot].m_base[b]; CUnitPosZ* unit = (CUnitPosZ*)mission.FindUnitByName(g_MenuStrings.GetString(id), NULL);
        if (unit) {
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", unit->m_long, NULL);
            g_playerSubIni_7.SetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", unit->m_lat, NULL);
            g_playerSubIni_7.SetPrivateProfileFloat("PLAYER_SUBMARINE", "DeparturePointHeading", unit->m_heading, NULL);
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
// FUNCTION: SH3 0x004412d0 (the two double stores are a FITTED loop of two (cur*0xba qword index); the `crt' local for the port string id gives sh3.exe's scratch-register phase from the port block on (fmt stored right after GetString(0x2e)))
void UpdateCareerStatus()
{
    if (g_gameMode == 1 || g_gameMode == 7) {
        int cur = GIC()->m_curPatrol;
        int career = GIC()->GetCurrentCareer();
        GIC()->m_patrols[career][cur].m_desc[0] = 0;
        GIC()->m_careers[career][cur].m_16c = GIC()->m_crtPort;
        GIC()->m_patrols[career][cur].m_endLocation = GIC()->m_startLocation + 750;
        for (int k = 0; k < 2; k++)     // FITTED loop of two (0x4413a7: `imul eax, cur, 0xba` qword index)
            (&GIC()->m_careers[career][cur].m_170)[k] = (&GIC()->m_departurePointLong)[k];
        GIC()->m_careers[career][cur].m_departurePointHeading = GIC()->m_departurePointHeading;
        if (GIC()->m_careers[career][cur].m_16c != GIC()->m_startLocation)
            CP_CAREER_NULL_GRID(GIC()->m_patrolArea) strcpy(GIC()->m_patrolArea, "NULL");
        char* pos = FormatPosition(GIC()->m_crtPort == -1 ? GIC()->m_careers[career][cur - 1].m_170
                                                       : GIC()->m_careers[career][cur].m_170,
                                   GIC()->m_crtPort == -1 ? GIC()->m_careers[career][cur - 1].m_178
                                                       : GIC()->m_careers[career][cur].m_178,
                                   false);
        char* port;
        if (GIC()->m_crtPort == -1)
            port = GIC()->m_careers[career][cur - 1].m_portName;
        else {
            int crt = GIC()->m_careers[career][cur].m_16c + 750;
            port = g_MenuStrings.GetString(crt);
        }
        float heading;
        if (GIC()->m_crtPort == -1)
            heading = *(float*)&GIC()->m_careers[career][cur - 1].m_180;
        else
            heading = *(float*)&GIC()->m_careers[career][cur].m_180;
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
    RECS.m_170 = GIC()->m_departurePointLong;
    RECS.m_178 = GIC()->m_departurePointLat;
    RECS.m_departurePointHeading = GIC()->m_departurePointHeading;
    RECS.m_rank = g_PlayerRank;
    PATS(patrol).m_renown = g_PlayerRenown;
    strcpy(PATS(patrol).m_subName, GIC()->m_subUnitName);
    strcpy(PATS(patrol).m_patrolArea, GIC()->m_patrolArea);
    for (int m = 0; m < 7; m++)
        PATS(patrol).m_5f1c[m] = GIC()->m_medalsInPatrol[m];
    PATS(patrol).m_5f38 = GIC()->m_promotions;
    PATS(patrol).m_5f40 = GIC()->m_assignQual;
    PATS(patrol).m_5f00[6] = 0;
    PATS(patrol).m_5f00[5] = 0;
    PATS(patrol).m_5f00[4] = 0;
    PATS(patrol).m_6dd4 = GIC()->m_nbDaysInBase;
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
    RECS.m_168 = GIC()->m_startLocation + 750;
    RECS.m_16c = GIC()->m_crtPort;
    RECS.m_experience = g_playerExperience;
    RECS.m_renown = g_PlayerRenown;
    strcpy(RECS.m_e0[0], GIC()->m_e0[0]);
    for (int g = 0; g < 6; g++)
        RECS.m_z01[1 + g] = GIC()->m_guns[g + 1];
    for (int u = 0; u < 8; u++)
        RECS.m_upg[u] = GIC()->m_upgrades[u];
    for (int v = 8; v < 12; v++)
        RECS.m_3cc[7 + v] = GIC()->m_upgrades[v];
    RECS.m_448[0] = GIC()->m_tubeCounts[0];
    for (int a = 0; a < GIC()->m_tubeCounts[0]; a++)
        RECS.m_foreTubeSlot[a] = GIC()->m_foreTube[a];
    RECS.m_448[1] = GIC()->m_tubeCounts[1];
    for (int b = 0; b < GIC()->m_tubeCounts[1]; b++)
        RECS.m_aftTubesSlot[b] = GIC()->m_aftTubes[b];
    RECS.m_448[2] = GIC()->m_tubeCounts[2];
    for (int c = 0; c < GIC()->m_tubeCounts[2]; c++)
        RECS.m_foreResInternSlot[c] = GIC()->m_foreResIntern[c];
    RECS.m_448[3] = GIC()->m_tubeCounts[3];
    for (int d = 0; d < GIC()->m_tubeCounts[3]; d++)
        RECS.m_foreResExternSlot[d] = GIC()->m_foreResExtern[d];
    RECS.m_448[4] = GIC()->m_tubeCounts[4];
    for (int e = 0; e < GIC()->m_tubeCounts[4]; e++)
        RECS.m_foreResExtraSlot[e] = GIC()->m_foreResExtra[e];
    RECS.m_448[5] = GIC()->m_tubeCounts[5];
    for (int f = 0; f < GIC()->m_tubeCounts[5]; f++)
        RECS.m_aftResInternSlot[f] = GIC()->m_aftResIntern[f];
    RECS.m_448[6] = GIC()->m_tubeCounts[6];
    for (int h = 0; h < GIC()->m_tubeCounts[6]; h++)
        RECS.m_aftResExternSlot[h] = GIC()->m_aftResExtern[h];
    for (int k = 0; k < 10; k++)
        RECS.m_medals[k] = g_PlayerMedals[k];
    GIC()->SaveCareerSection(patrol, 0, &g_careers0Ini_0j);
    g_careers0Ini_0j.Destroy();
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

// FUNCTION: SH3 0x00442760 (`last' and `end' computed before the test: sh3.exe's `dec' of the period index, no flotilla pointer; the -1 fill with its own counter copied from n)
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
// FUNCTION: SH3 0x00442980 (`end' computed before the test, as UpdateCareerAfterDays)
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
// STUB: SH3 0x00442a80 (`last'/`end' before the first test as UpdateCareerAfterDays and a `year' local give sh3.exe's first block; lastf and the scan's end date `endf' inside the n loop (sh3.exe hoists both after the nbDate guard and keeps GIC() in eax across the n loop); left: ours keeps GIC() in a frame slot across the scan's back edge (frame 4 bytes larger), the final loop's registers)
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
                        g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, (CLogbook*)((char*)g_pGame->m_sim->m_units + 0x27d8),
                                                          msg, 0, NULL, NULL);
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
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, (CLogbook*)((char*)g_pGame->m_sim->m_units + 0x27d8),
                                                  text, 0, NULL, NULL);
            else
                g_pMessageBox->ShowOK(NULL, text);
            GIC()->m_startLocation = GIC()->m_flotillas[flot].m_base[i] - 750;
        }
    }
}

// Moves the career's base when the selected flotilla relocated at the career date (with a message).
// FUNCTION: SH3 0x00443060 (the date computed in the loop from year/month locals: cl hoists it after the zero-trip test and keeps it in memory, as sh3.exe; s/e locals as CPageCareerMain::UpdateBase)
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
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, (CLogbook*)((char*)g_pGame->m_sim->m_units + 0x27d8),
                                                  text, 0, NULL, NULL);
            else
                g_pMessageBox->ShowOK(NULL, text);
            GIC()->m_startLocation = GIC()->m_flotillas[flot].m_base[i] - 750;
        }
    }
}

// Moves the end location of a patrol of the career to the base its flotilla used at the end date.
// FUNCTION: SH3 0x00443250 (0x443060's form: the date computed in the loop from year/month locals (year, flot, month: sh3.exe's load order), s/e locals)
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
                g_pRadioReports->ShowRadioMessage(g_pGame->m_sim, (CLogbook*)((char*)g_pGame->m_sim->m_units + 0x27d8),
                                                  text, 0, NULL, NULL);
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
// record (dates, crew counts, medals, promotions), saves Patrols.cfg and the career. FITTED: the grown size is an int local in its own block in the four alloc loops.
// The per-career patrol and career tables (111 careers) grow in steps of 25 records.
// Crew medal budget of the patrol (SPatrol::m_5f1c, order 2nd class cross, 1st class cross,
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
        PATS(patrol).m_5f00[1] = a;
        PATS(patrol).m_5f00[2] = b;
        PATS(patrol).m_5f00[3] = c;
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
    PATS(patrol).m_5f00[4] = off;
    PATS(patrol).m_5f00[5] = po;
    PATS(patrol).m_5f00[6] = sea;
    PATS(patrol).m_5f1c[6] = q8;
    PATS(patrol).m_5f1c[5] = q7;
    PATS(patrol).m_5f1c[4] = q6;
    PATS(patrol).m_5f1c[3] = q3;
    PATS(patrol).m_5f1c[2] = q2;
    PATS(patrol).m_5f1c[1] = q1;
    PATS(patrol).m_5f1c[0] = q0;
    strcpy(PATS(patrol).m_patrolArea, GIC()->m_patrolArea);
    PATS(patrol).m_5f44 = g_lastHull / GIC()->m_hull * 100.0f;
    if (PATS(patrol).m_renown >= GIC()->m_renownStepCrew) {
        if (PATS(patrol).m_5f1c[5] > (int)(PATS(patrol).m_renown / GIC()->m_renownStepCrew))
            PATS(patrol).m_5f1c[5] = (int)(PATS(patrol).m_renown / GIC()->m_renownStepCrew);
    } else
        PATS(patrol).m_5f1c[5] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrol) {
        if (PATS(patrol).m_5f1c[4] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol))
            PATS(patrol).m_5f1c[4] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol);
    } else
        PATS(patrol).m_5f1c[4] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_renownStep2ndClass) {
        if (PATS(patrol).m_5f1c[0] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_renownStep2ndClass))
            PATS(patrol).m_5f1c[0] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_renownStep2ndClass);
    } else
        PATS(patrol).m_5f1c[0] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrol1stClass) {
        if (PATS(patrol).m_5f1c[1] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol1stClass))
            PATS(patrol).m_5f1c[1] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrol1stClass);
    } else
        PATS(patrol).m_5f1c[1] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrolGerman) {
        if (PATS(patrol).m_5f1c[2] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolGerman))
            PATS(patrol).m_5f1c[2] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolGerman);
    } else
        PATS(patrol).m_5f1c[2] = 0;
    if (PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk >= GIC()->m_sunkInPatrolKnights) {
        if (PATS(patrol).m_5f1c[3] > (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolKnights))
            PATS(patrol).m_5f1c[3] = (int)((PATS(patrol).m_warshipTonnageSunk + PATS(patrol).m_merchantTonnageSunk) / GIC()->m_sunkInPatrolKnights);
    } else
        PATS(patrol).m_5f1c[3] = 0;
    PATS(patrol).m_flotilla = GIC()->m_flotList[GIC()->m_flotillaIdx];
    if (PATS(patrol).m_renown >= GIC()->m_renownStep[3])
        PATS(patrol).m_5f38 = 4;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[2])
        PATS(patrol).m_5f38 = 3;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[1])
        PATS(patrol).m_5f38 = 2;
    else if (PATS(patrol).m_renown >= GIC()->m_renownStep[0])
        PATS(patrol).m_5f38 = 1;
    else
        PATS(patrol).m_5f38 = 0;
    int n = MarkPromotions();
    if (n < PATS(patrol).m_5f38)
        PATS(patrol).m_5f38 = n;
    if (PATS(patrol).m_5f1c[5] > q7)
        PATS(patrol).m_5f1c[5] = q7;
    if (PATS(patrol).m_5f1c[4] > q6)
        PATS(patrol).m_5f1c[4] = q6;
    if (PATS(patrol).m_5f1c[3] > q3)
        PATS(patrol).m_5f1c[3] = q3;
    if (PATS(patrol).m_5f1c[2] > q2)
        PATS(patrol).m_5f1c[2] = q2;
    if (PATS(patrol).m_5f1c[1] > q1)
        PATS(patrol).m_5f1c[1] = q1;
    if (PATS(patrol).m_5f1c[0] > q0)
        PATS(patrol).m_5f1c[0] = q0;
    PATS(patrol).m_5f40 = (char)InitQualificationFlags() != 0;
    GIC()->m_promotions = PATS(patrol).m_5f38;
    GIC()->m_assignQual = PATS(patrol).m_5f40;
    for (int m = 0; m < 7; m++)
        GIC()->m_medalsInPatrol[m] = PATS(patrol).m_5f1c[m];
    PATS(patrol).m_6dd4 = g_daysAtBase;
    GIC()->SavePatrolsSection(GIC()->m_curPatrol - 1, GIC()->GetCurrentCareer(), &g_patrolsIni, true);
    ReloadCareerState();
}
