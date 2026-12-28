// RadioReports.cpp -- sh3.exe 0x490820-0x492e0f (TU boundaries: Menu/TU_MAP.md).
// Skeleton: functions not reconstructed yet are STUBs whose placeholder bodies call
// menu_stub(addr) (never matches, references no import).
#include <math.h>
#include <string.h>
#include "TVector.h"
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I
struct sUnitContact; class CGameSim; class CMission; class CLogbook;
struct CDestroyedUnit;
float AddAngles(float a, float b);                              // 0x4bc400 (MissionGenerator)

// The weather / radio reports object (CGame::m_radioReports; methods 0x490db0.. below, declared in
// SH3/Pages/PagesF_ext.h).  Its ctor is this TU's first function and g_pRadioReports its .bss.
#include "RadioReports.h"

CRadioReports* g_pRadioReports;     // 0x55408c

// The mod API (step 3): SH3F_REPORT_TEXT at the three reports.  MOD_REPORT(kind, text, size, fill): fill sets the
// context's game values (statements, no commas); nothing outside the VS2022 sh3.exe.
#include "../ModApi/ModFilterHooks.h"
#if defined(SH3MOD_ENABLED)
static void ModReportText(char* text, int size, SH3CtxReport* ctx)
{
    char value[4096];                       // (on the stack; the game's buffer is written only when a mod changed it,
    ctx->maxLength = size - 1;              // and only up to the new text's end: a pass-through leaves every byte)
    size_t n = strlen(text);
    if (n > sizeof(value) - 1)
        n = sizeof(value) - 1;
    memcpy(value, text, n);
    value[n] = 0;
    SH3MOD_FILTER_VALUE(SH3F_REPORT_TEXT, ctx, value, sizeof(value));
    value[sizeof(value) - 1] = 0;
    if (value[n] == 0 && !memcmp(value, text, n))
        return;                             // (unchanged: also a text longer than the copy stays whole)
    n = strlen(value);
    if (n > (size_t)(size - 1))
        n = size - 1;
    memcpy(text, value, n);
    text[n] = 0;
}
#define MOD_REPORT(k_, t_, n_, f_) if (SH3MOD_FILTERING(SH3F_REPORT_TEXT)) { SH3CtxReport modCtx; memset(&modCtx, 0, sizeof(modCtx)); modCtx.size = sizeof(modCtx); modCtx.kind = k_; f_ ModReportText(t_, n_, &modCtx); }
// 5H H1: SH3F_RADIO_MESSAGE, SH3OV_RADIO's Message and SH3EV_RADIO_MESSAGE in ShowRadioMessage (every message the
// player receives; its caller set the source, SH3MOD_RADIO_SOURCE); SH3OV_RADIO's CanReceive in AreRadioReportsOn
static __declspec(noinline) bool ModRadioMessage(CGameSim* sim, char** text, bool* sound, char* from, char* title);
static __declspec(noinline) void ModRadioReceived(CGameSim* sim, char* text, bool sound, char* from, char* title);
static __declspec(noinline) bool ModRadioCanReceive(CGameSim* sim, bool game);
#define RADIOMOD_ASKED() (SH3MOD_OWNED(SH3OV_RADIO) || SH3MOD_FILTERING(SH3F_RADIO_MESSAGE) || SH3MOD_DLL_LISTENING(SH3EV_RADIO_MESSAGE))
#define RADIOMOD_MESSAGE() if (RADIOMOD_ASKED() && !ModRadioMessage(sim, &text, &sound, from, title)) return;
#define RADIOMOD_RECEIVED() if (SH3MOD_DLL_LISTENING(SH3EV_RADIO_MESSAGE) || sh3mod::g_radioSource) ModRadioReceived(sim, text, sound, from, title);
#define RADIOMOD_CAN_RECEIVE(bad) if (SH3MOD_OWNED(SH3OV_RADIO)) return ModRadioCanReceive(sim, !(bad));
// (part 2) SH3F_PLAYER_REPORT: the BdU's answer to the patrol report, after the game's
static __declspec(noinline) void ModPlayerReport(CGameSim* sim, int torpedoes, int tonnage);
#define RADIOMOD_PATROL_ANSWER(torpedoes, tonnage) if (SH3MOD_FILTERING(SH3F_PLAYER_REPORT)) ModPlayerReport(sim, torpedoes, tonnage);
#else
#define MOD_REPORT(k_, t_, n_, f_)
#define RADIOMOD_MESSAGE()
#define RADIOMOD_RECEIVED()
#define RADIOMOD_CAN_RECEIVE(bad)
#define RADIOMOD_PATROL_ANSWER(torpedoes, tonnage)
#endif

// FUNCTION: SH3 0x00490810
CRadioReports::CRadioReports()
{
    g_pRadioReports = this;
}

// FUNCTION: SH3 0x00490820
//   = TVector<sUnitContact*>::TVector() (TVector.h, compiler-emitted; so are resize 0x491f00, push_back 0x492a00)

// FUNCTION: SH3 0x00490860
bool IsAngleOutside(float a, float from, float to)
{
    return a >= from && a <= to;
}

// FUNCTION: SH3 0x00490890
#include "../Mission/AngleBetween.h"   // IsAngleBetween

// FUNCTION: SH3 0x00490900
inline bool IsWarshipOrSubClass(int cls)
{
    if ((cls >= 0 && cls <= 13) || (cls >= 100 && cls <= 104))
        return true;
    return false;
}

// FUNCTION: SH3 0x00490920
bool IsSeaUnitClass(int cls)
{
    if (IsWarshipOrSubClass(cls) || (cls >= 200 && cls <= 203))
        return true;
    return false;
}

#include "../SimData/SimData.h"
#include "../SH3/GameShared.h"
#include "MenuStub.h"

// ---- other TUs
#include "../SH3/Game.h"                                        // CGame, g_pGame (0x5449b0, Game.cpp)
// The simulation (CGame::m_sim; was an offset read of g_pGame + 0xd8).
inline CGameSim *GameSim() { return g_pGame->m_sim; }
extern float g_gaugeRecord2[];                                  // 0x5fd860 (gameinfo.cpp) boat equipment damage
float __cdecl GetUnitDepth(class unit_Ship* unit);              // 0x4b8010 (Mission/Logging.cpp)
#include "menuruntime.h"   // CMenuStrings, g_MenuStrings (Menubase)
extern CGameSim* g_pSim;                                        // 0x554a88 (Mission/MisUnitsConfig.cpp)
#include <stdio.h>
sRuntimeInstance* SendGameMessage(unsigned id, int msg, uintptr_t p1, uintptr_t p2, int* result);   // 0x402b50 (Game.cpp)
char* FormatPosition(double x, double y, bool grid);            // 0x448aa0 (SH3/Pages/MenuUtils)
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0 (Mission/Logging.cpp)
struct SGameTime;
extern struct _SYSTEMTIME g_StartDate;                            // 0x554a8c (Mission)
#include "../Mission/MisContacts.h"     // sUnitContact, g_pContactList, g_pOwnContact, g_pContactsMgr
#include "../Mission/MisUnitsConfig.h"  // CMisUnitsConfig (CGameSim::m_units): the air-strike odds
// The mission state is CMisUnitsConfig (CGameSim::m_units; the player unit m_pPlayerUnit, the logs m_log0..3: patrol
// log, radio log, radio messages, crew remarks), the mission start CMission (CGameSim::m_mission).
char* FormatDateTime(int date, int time, char* out);           // 0x448c70 (SH3/Pages/MenuUtils)
void CountCrewGrades(int* fit, int* wounded, int* lost);  // 0x440180 (SH3/Pages/CareerUtils.cpp)
int __cdecl RandomInt(int n);                                   // 0x417f30 (SH3/Pages/PageBarracks.cpp)

// The weather controller of the "Sky" object (interface at +0x40 of the runtime instance).
#include "../EnvSim/SEnvMgr.h"   // EnvSim (the sky's controller): its SEnvMgr's GetWeather (slot 5)
// FUNCTION: SH3 0x00490950
//   = CTypeID::GetTypeID (SimData.h client view, inline; vtable 0x5264d0)
// FUNCTION: SH3 0x00490960
//   = CTypeID::IsType
// FUNCTION: SH3 0x00490980
//   = CTypeID::Load / Save (empty, folded)
// FUNCTION: SH3 0x00490990
//   = CEarthCoords::GetTypeID (vtable 0x5264e4)
// FUNCTION: SH3 0x004909a0
//   = CEarthCoords::IsType

// FUNCTION: SH3 0x004909c0
float CEarthCoords::AngleTo(CEarthCoords& to)
{
    float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f;
    if (a < 0.0f)
        a += 360.0f;
    return a;
}

// FUNCTION: SH3 0x004909f0
//   = CTypeID / CEarthCoords scalar deleting destructor

// FUNCTION: SH3 0x00490a10
float BearingTo(CEarthCoords* from, float heading, CEarthCoords* to)
{
    return AddAngles(from->AngleTo(*to), -heading);
}

#include "../Stability/Stability.h"
STAB_SWITCH(FixContactAspectStern, 1)   // A3-G2-06
// True when the viewer is within limit degrees of the bow of pos.
// FUNCTION: SH3 0x00490a70
bool IsBowAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit)
{
    limit *= 0.5f;
    if (IsAngleBetween(BearingTo(pos, *heading, viewer), 360.0f - limit, limit))
        return true;
    return false;
}

// FUNCTION: SH3 0x00490ac0
bool IsSternAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit)
{
    limit *= 0.5f;
    // A3-G2-06 (B, FixContactAspectStern): `to' is `limit' (60) where the bow twin shows 180 + limit was meant;
    // with to < from IsAngleBetween wraps, so the stern arm took 120..300 degrees: a contact showing its port beam
    // (240..300) was reported "Moving away!" where the starboard beam gives "Constant distance!".  Fixed: 120..240.
    if (IsAngleBetween(BearingTo(pos, *heading, viewer), 180.0f - limit, STAB_FIX(FixContactAspectStern) ? 180.0f + limit : limit))
        return true;
    return false;
}

#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP6)
#include "../CommunityPatches/CPHooks.h"
#include "../CommunityPatches/CPHsieRadio.h"
#define CP_RADIO_CONTACT_REPLY(id)          cp::hooks::WolfpackContactReply(id)
#define CP_RADIO_BDU_REPLY(id, sim)         cp::hooks::BdUReply(id, sim, sim->m_units->m_destroyed.m_nTonnage[0], sim->m_units->m_destroyed.m_nTonnage[1], sim->m_units->m_destroyed.m_nTonnage[2])
#define CP_RADIO_TOO_SOON(m)                cp::hooks::WolfpackReportTooSoon(m)
#define CP_RADIO_FRESH(test)                (cp::hooks::WolfpackKeepAllContacts() || (test))
#define CP_RADIO_WOLFPACK_STEP(sim)         cp::hooks::WolfpackStep(sim);
#define CP_RADIO_CONVOY_SPEED(v)            cp::hooks::WolfpackConvoySpeed(v)
#define CP_RADIO_CONVOY_COURSE(v)           cp::hooks::WolfpackConvoyCourse(v)
#define CP_RADIO_SURRENDER_LINE(line)       cp::hooks::SurrenderPatrolReport(line);
#define CP_RADIO_SMOKE_FMT(fmt, id)         cp::hooks::SmokeOnHorizonFormat(fmt, id)
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_RADIO_CONTACT_REPLY(id)          id
#define CP_RADIO_BDU_REPLY(id, sim)         id
#define CP_RADIO_TOO_SOON(m)                m < 720
#define CP_RADIO_FRESH(test)                test
#define CP_RADIO_WOLFPACK_STEP(sim)
#define CP_RADIO_CONVOY_SPEED(v)            v
#define CP_RADIO_CONVOY_COURSE(v)           v
#define CP_RADIO_SURRENDER_LINE(line)
#define CP_RADIO_SMOKE_FMT(fmt, id)         fmt
#endif
#include "../Stability/Stability.h"
#include "../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
// FUNCTION: SH3 0x00490b10
void GetPatrolPortName(CGameSim* sim, char* out)
{
    int patrol = sim->m_gameInfo->m_curPatrol;
    int cur = sim->m_gameInfo->GetCurrentCareer();
    if (sim->m_gameInfo->m_crtPort == -1)
        strcpy(out, sim->m_gameInfo->m_careers[cur][patrol - 1].m_portName);
    else
    {
        patrol = sim->m_gameInfo->m_careers[cur][patrol].m_crtPort + 0x2ee;
        strcpy(out, g_MenuStrings.GetString(patrol));
    }
}

// FUNCTION: SH3 0x00490b90
void CRadioReports::OnMissionStart(CGameSim* sim)
{
    if (sim->m_units->m_pPlayerUnit) {
        CMission* s = sim->m_mission;
        int date = (s->m_nStartYear * 100 + s->m_nStartMonth) * 100 + s->m_nStartDay;
        int time = s->m_nStartHour * 100 + s->m_nStartMinute;
        char when[0x200];
        char port[0x200];
        char line[0x800];
        char text[0x1000];
        FormatDateTime(date, time, when);
        if (sim->m_mission->m_nMissionDataType == 1) {
            GetPatrolPortName(sim, port);
            int flot = sim->m_gameInfo->m_flotList[sim->m_gameInfo->m_flotillaIdx];
            char* fmt = g_MenuStrings.GetString(0x1036);
            if (StabOn()) {   // UI-12: a checked format (mods' / translations' specifiers, NULL, the 0x1000 bound)
                char* name_ = sim->m_units->m_pPlayerUnit->m_pszName;
                char* flot_ = g_MenuStrings.GetString(flot);
                StabFmt(text, sizeof(text), fmt, "dssss", StabSLen(name_, flot_, when, port), sim->m_gameInfo->m_curPatrol + 1,
                        name_, flot_, when, port);
            } else
            sprintf(text, fmt, sim->m_gameInfo->m_curPatrol + 1, sim->m_units->m_pPlayerUnit->m_pszName,
                    g_MenuStrings.GetString(flot), when, port);
            if (sim->m_units->m_pszPatrolArea) {
                fmt = g_MenuStrings.GetString(0x103b);
                if (StabOn()) {   // UI-12
                    char* grid_ = sim->m_units->m_pszPatrolArea;   // (+0x64 is the patrol grid's name, MisEvTrigObj.h m_pszGrid: the stock 0x103b takes it with %s)
                    StabFmt(line, sizeof(line), fmt, "s", StabSLen(grid_), grid_);
                    StabCat(text, sizeof(text), "", line);
                } else {
                sprintf(line, fmt, sim->m_units->m_pszPatrolArea);
                strcat(text, line);
                }
            }
        } else {
            char* fmt = g_MenuStrings.GetString(0x1037);
            CUnit* m = sim->m_units->m_pPlayerUnit;
            if (StabOn()) {   // UI-12
                char* pos_ = FormatPosition(m->m_dX, m->m_dZ, true);
                StabFmt(text, sizeof(text), fmt, "sss", StabSLen(m->m_pszName, when, pos_), m->m_pszName, when, pos_);
            } else
            sprintf(text, fmt, sim->m_units->m_pPlayerUnit->m_pszName, when, FormatPosition(m->m_dX, m->m_dZ, true));
        }
        sim->m_units->m_log0.AddEntry((CLogEntry*)new CLogText(text, 0, 0, date, time, 0));
    }
}

// FUNCTION: SH3 0x00490db0
void CRadioReports::OnPatrolEnd(CGameSim* sim)
{
    CountCrewGrades(&sim->m_units->m_nEndCrew[0], &sim->m_units->m_nEndCrew[1], &sim->m_units->m_nEndCrew[2]);
    long date, time;
    char crew[0x200];
    char line[0x200];
    char text[0x1000];
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    crew[0] = 0;
    CMisUnitsConfig* ms = sim->m_units;
    if (ms->m_nEndCrew[1] == 0 && ms->m_nEndCrew[2] == 0)
        strcpy(crew, "0");
    else {
        if (sim->m_units->m_nEndCrew[1] > 0) {
            sprintf(line, "%d %s", sim->m_units->m_nEndCrew[1], g_MenuStrings.GetString(0x1041));
            strcat(crew, line);
        }
        if (sim->m_units->m_nEndCrew[2] > 0) {
            sprintf(line, "%d %s", sim->m_units->m_nEndCrew[2], g_MenuStrings.GetString(0x1042));
            if (strlen(crew) > 5)
                strcat(crew, ", ");
            strcat(crew, line);
        }
    }
    int land = 0;
    int ships = 0;
    ms = sim->m_units;
    for (CDestroyedUnit* k = ms->m_destroyed.m_pFirst; k; k = (CDestroyedUnit*)k->next) {
        int cls = k->m_eType;
        if (cls >= 300 && cls <= 306)
            land++;
        else if (IsSeaUnitClass(cls))
            ships++;
    }
    int tons = ms->m_destroyed.m_nTonnage[0] + ms->m_destroyed.m_nTonnage[1] + ms->m_destroyed.m_nTonnage[2];
    STAB_DO(StabFmt(text, sizeof(text), g_MenuStrings.GetString(0x1040), "sddd", StabSLen(crew), crew, ships, land, tons)) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(0x1040), crew, ships, land, tons))   // UI-12
    sim->m_units->m_log0.AddEntry((CLogEntry*)new CLogText(text, 0, 0, date, time, 0));
}

#include "../Sim/SubTorpedoSys.h"   // wpn_SubTorpedoSys: the boat's torpedoes (CGameSim::m_player sub object 0x372026e5)
struct SAirStrikeOdds;

// FUNCTION: SH3 0x00491020
void CRadioReports::SendPatrolReport(CGameSim* sim)
{
    if (!sim->m_units->m_pPlayerUnit || !sim->m_player)
        return;
    wpn_SubTorpedoSys* w = (wpn_SubTorpedoSys*)((sRuntimeInstance*)sim->m_player)->FindSubObjectByID(0, 0x372026e5, 0);
    if (!w)
        return;
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (sim->m_units->m_nPatrolReports
        && MinutesBetweenDates(sim->m_units->m_nPatrolDate, sim->m_units->m_nPatrolTime, date, time) < 120)
        return;
    char header[0x100];
    char line[0x800];
    char text[0x1000];
    sprintf(header, "%s %s", FormatTime(time), g_MenuStrings.GetString(0x104a));
    strcpy(text, FormatDateTimeDDMMYY(date, time));
    char* fmt = g_MenuStrings.GetString(0x104b);
    CUnit* m = sim->m_units->m_pPlayerUnit;
    if (StabOn()) {   // UI-12 (cut to 0x200 like the lines below)
        char* pos_ = FormatPosition(m->m_dX, m->m_dZ, true);
        StabFmt(line, 0x200, fmt, "ss", StabSLen(m->m_pszName, pos_), m->m_pszName, pos_);
    } else
    sprintf(line, fmt, sim->m_units->m_pPlayerUnit->m_pszName, FormatPosition(m->m_dX, m->m_dZ, true));
    strcat(text, "\n");
    strcat(text, line);
    int torpedoes = 0;
    for (int i = 0; i < 2; i++) {
        int j;
        for (j = 0; j < w->m_Banks[i].m_nSlots; j++)
            if (w->m_Banks[i].m_ppSlots[j])
                torpedoes++;
        for (j = 0; j < w->m_Pairs[i].m_nPlaces; j++)
            if (w->m_Pairs[i].m_ppTypes[j])
                torpedoes++;
    }
    for (int k = 0; k < w->m_nTubes; k++)
        if (w->m_pTubes[k].m_pTorpedo)
            torpedoes++;
    STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x104c), "d", 0, torpedoes)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x104c), torpedoes))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
    CP_RADIO_SURRENDER_LINE(line) strcat(text, "\n");
    strcat(text, line);
    int subs = 0;
    int others = 0;
    int warships = 0;
    for (CDestroyedUnit* u = sim->m_units->m_destroyed.m_pFirst; u; u = (CDestroyedUnit*)u->next) {
        int cls = u->m_eType;
        if (IsWarshipOrSubClass(cls)) {
            if (cls == 101)
                subs++;
            else if (cls >= 0 && cls <= 13)
                warships++;
            else
                others++;
        }
    }
    if (subs) {
        STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x104d), "d", 0, subs)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x104d), subs))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
        strcat(text, "\n");
        strcat(text, line);
    }
    if (others) {
        STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x104e), "d", 0, others)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x104e), others))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
        strcat(text, "\n");
        strcat(text, line);
    }
    if (warships) {
        STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x104f), "d", 0, warships)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x104f), warships))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
        strcat(text, "\n");
        strcat(text, line);
    }
    int tonnage = sim->m_units->m_destroyed.m_nTonnage[2] + sim->m_units->m_destroyed.m_nTonnage[1] + sim->m_units->m_destroyed.m_nTonnage[0];
    if (tonnage) {
        STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x1050), "d", 0, tonnage)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x1050), tonnage))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
        strcat(text, "\n");
        strcat(text, line);
    }
    MOD_REPORT(SH3RK_PATROL, text, sizeof(text), modCtx.torpedoes = torpedoes; modCtx.tonnage = tonnage;)
    sim->m_units->m_log1.AddEntry((CLogEntry*)new CLogText(text, header, 2, date, time, 0));
    sim->m_units->OnRadioMessageSent();
    sim->m_units->m_nPatrolDate = date;
    sim->m_units->m_nPatrolTime = time;
    sim->m_units->m_nPatrolReports++;
    if (!torpedoes)
        sim->m_units->m_nPatrolAnswer = 2;
    else if (!tonnage)
        sim->m_units->m_nPatrolAnswer = 0;
    else
        sim->m_units->m_nPatrolAnswer = 1;
    RADIOMOD_PATROL_ANSWER(torpedoes, tonnage)
}

#if defined(SH3MOD_ENABLED)
static __declspec(noinline) void ModPlayerReport(CGameSim* sim, int torpedoes, int tonnage)
{
    SH3CtxPlayerReport c = { sizeof(c), torpedoes, tonnage, (sh3i32)sim->m_units->m_nPatrolReports };
    sh3i32 v = SH3MOD_FILTER_I32(SH3F_PLAYER_REPORT, &c, sim->m_units->m_nPatrolAnswer);
    if (v != sim->m_units->m_nPatrolAnswer && v >= 0 && v <= 2)
        sim->m_units->m_nPatrolAnswer = v;
}
#endif

// FUNCTION: SH3 0x004915d0
void CRadioReports::OnUnitKilled(CGameSim* sim, CMission* mission, CDestroyedUnit* unit)
{
    char when[0x200];
    char text[0x800];
    FormatDateTime(unit->m_nDate, unit->m_nTime, when);
    CEarthCoords pos(unit->m_pos[0], unit->m_pos[2], unit->m_pos[1]);
    int type = unit->m_eType;
    if (type >= 300 && type <= 306) {
        char* fmt = g_MenuStrings.GetString(0x1055);
        if (StabOn()) {   // UI-12
            char* pos_ = FormatPosition(pos.m_dX, pos.m_dZ, true);
            char* name_ = GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_eType);
            StabFmt(text, sizeof(text), fmt, "ss", StabSLen(pos_, name_), pos_, name_);
        } else
        sprintf(text, fmt, FormatPosition(pos.m_dX, pos.m_dZ, true), GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_eType));
    } else if (IsSeaUnitClass(type)) {
        char* fmt = g_MenuStrings.GetString(0x1054);
        if (StabOn()) {   // UI-12
            char* pos_ = FormatPosition(pos.m_dX, pos.m_dZ, true);
            char* name_ = GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_eType);
            StabFmt(text, sizeof(text), fmt, "ssd", StabSLen(pos_, name_), pos_, name_, unit->m_nTonnage);
        } else
        sprintf(text, fmt, FormatPosition(pos.m_dX, pos.m_dZ, true), GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_eType),
                unit->m_nTonnage);
    } else
        return;
    sim->m_units->m_log0.AddEntry((CLogEntry*)new CLogText(text, when, 0, unit->m_nDate, unit->m_nTime, 0));
    if (sim->m_gameInfo->IsCrewSlotFilled(1)) {
        char* s = 0;
        switch (unit->m_nSide) {               // the unit's side: neutral / allied / axis
        case 0: s = g_MenuStrings.GetString(0x102e); break;
        case 1: s = g_MenuStrings.GetString(0x102c); break;
        case 2: s = g_MenuStrings.GetString(0x102d); break;
        }
        sim->m_units->m_log3.AddEntry((CLogEntry*)new CLogText(s, FormatDateTime(unit->m_nDate, unit->m_nTime), 1,
                                                     unit->m_nDate, unit->m_nTime, 0));
    }
}

#if defined(SH3MOD_ENABLED)
static char s_modRadioText[4096];           // the text after SH3F_RADIO_MESSAGE, written only when a mod changed it
// The message's source stays in sh3mod::g_radioSource (the host's) until ModRadioReceived, at the message's end, or
// here when the game writes nothing.  false: the owner dropped the message
static __declspec(noinline) bool ModRadioMessage(CGameSim* sim, char** text, bool* sound, char* from, char* title)
{
    int source = sh3mod::g_radioSource;
    if (!sim->m_units->m_pPlayerUnit) {
        if (source)
            sh3mod::g_radioSource = SH3RS_OTHER;
        return true;                        // (the game writes nothing)
    }
    const char* f = from ? from : sim->m_getString(0x1061);
    const char* t = title ? title : sim->m_units->m_pPlayerUnit->m_pszName;
    if (SH3MOD_FILTERING(SH3F_RADIO_MESSAGE)) {
        char value[sizeof(s_modRadioText)];  // (on the stack, as ModReportText's)
        SH3CtxRadioMessage c = { sizeof(c), source, f, t, (sh3i32)sizeof(value) - 1 };
        size_t n = strlen(*text);
        if (n > sizeof(value) - 1)
            n = sizeof(value) - 1;
        memcpy(value, *text, n);
        value[n] = 0;
        sh3mod::g_radioBusy++;
        SH3MOD_FILTER_VALUE(SH3F_RADIO_MESSAGE, &c, value, sizeof(value));
        sh3mod::g_radioBusy--;
        value[sizeof(value) - 1] = 0;
        if (!(value[n] == 0 && !memcmp(value, *text, n))) {    // (the game's own text when unchanged)
            memcpy(s_modRadioText, value, strlen(value) + 1);
            *text = s_modRadioText;
        }
    }
    bool drops = source == SH3RS_CAMPAIGN;
    if (SH3MOD_OWNED(SH3OV_RADIO)) {
        SH3RadioIncoming m = { sizeof(m), source, f, t, *text, *sound ? 1 : 0, drops ? 1 : 0 };
        SH3RadioDelivery d = { 1, *sound ? 1 : 0, drops ? 1 : 0 };
        sh3mod::g_radioBusy++;
        int r = SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_MESSAGE, &m, &d);
        sh3mod::g_radioBusy--;
        if (r == SH3MOD_OK) {
            if (drops && !d.dropTimeCompression)
                sh3mod::g_radioTcDrop = false;   // (the caller's SH3MOD_RADIO_TC_DROP reads it once)
            if (!d.deliver) {
                if (drops)
                    sh3mod::g_radioTcDrop = false;   // (a dropped message drops no time compression either)
                if (source)
                    sh3mod::g_radioSource = SH3RS_OTHER;
                return false;
            }
            if ((d.sound != 0) != *sound)
                *sound = d.sound != 0;
        }
    }
    return true;
}

static __declspec(noinline) void ModRadioReceived(CGameSim* sim, char* text, bool sound, char* from, char* title)
{
    int source = sh3mod::g_radioSource;
    if (source)
        sh3mod::g_radioSource = SH3RS_OTHER;
    if (!SH3MOD_DLL_LISTENING(SH3EV_RADIO_MESSAGE))
        return;
    SH3RadioIncoming m = { sizeof(m), source, from ? from : sim->m_getString(0x1061), title, text, sound ? 1 : 0,
                           source == SH3RS_CAMPAIGN ? 1 : 0 };
    sh3mod::g_radioBusy++;
    SH3MOD_DLL_RAISE(SH3EV_RADIO_MESSAGE, &m)
    sh3mod::g_radioBusy--;
}

static __declspec(noinline) bool ModRadioCanReceive(CGameSim* sim, bool game)
{
    SH3RadioReception r = { sizeof(r), sim->m_gameInfo->IsCrewSlotFilled(3) ? 1 : 0,
                            g_gaugeRecord2[2] >= 0.6f || g_gaugeRecord2[5] >= 0.6f ? 1 : 0, 0.0f };
    unit_Submarine* ctl = sim->m_gameInfo->m_playerSub;
    if (ctl)
        r.depth = -GetUnitDepth((unit_Ship*)ctl);
    sh3i32 receive = game ? 1 : 0;
    if (SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CAN_RECEIVE, &r, &receive) != SH3MOD_OK)
        return game;
    return receive != 0;
}
#endif

// CGameSim+0x948: the menu string getter passed to the CGameSim ctor (GetMenuString), called through
// the member at each use.
// (the game's strings: CGameSim::m_getString, was the SIMSTR offset macro)
// FUNCTION: SH3 0x004917d0
void CRadioReports::ShowRadioMessage(CGameSim* sim, CLogbook* logbook, char* text, bool sound, char* from, char* title)
{
    RADIOMOD_MESSAGE()
    char* msg = new char[strlen(text) + 0x400];
    if (sim->m_units->m_pPlayerUnit) {
        long date, time;
        char header[0x100];
        char log[0x400];
        GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
        sprintf(header, "%s %s", FormatTime(time), g_MenuStrings.GetString(0x105e));
        if (!title)
            title = sim->m_units->m_pPlayerUnit->m_pszName;
        if (StabOn()) {   // UI-12: a checked format; the buffer holds three of the longest argument (the check's bound)
            char* from_ = from ? from : sim->m_getString(0x1061);
            unsigned int sl_ = StabSLen(from_, title, text), n_ = 3 * sl_ + 0x400;
            delete[] msg;
            msg = new char[n_];
            StabFmt(msg, n_, sim->m_getString(0x1060), "sss", sl_, from_, title, text);
        } else
        if (!from)
            sprintf(msg, sim->m_getString(0x1060), sim->m_getString(0x1061), title, text);
        else
            sprintf(msg, sim->m_getString(0x1060), from, title, text);
        CLogText* entry = new CLogText(msg, header, 3, date, time, 0);
        logbook->AddEntry((CLogEntry*)entry);
        STAB_DO(StabFmt(log, sizeof(log), g_MenuStrings.GetString(0x105f), "", 0)) STAB_ORIG(sprintf(log, g_MenuStrings.GetString(0x105f)))   // UI-12
        sim->m_gameInfo->PostLogMessage(log, 3, sim, 1, false, 0);
        if (sound)
            SendGameMessage(0x3f000000, 0xaaaa1003, 0x100, (uintptr_t)entry->m_pszText, 0);   // the text pointer as the message's int argument (an x64 issue: 3c)
        RADIOMOD_RECEIVED()
        delete[] msg;
    }
    STAB_DO(if (!sim->m_units->m_pPlayerUnit) delete[] msg)   // UI-49: no player unit: the buffer was leaked
}

// FUNCTION: SH3 0x00491980
bool CRadioReports::AreRadioReportsOn()
{
    CGameSim* sim = GameSim();
    bool bad = true;
    if (sim->m_gameInfo->IsCrewSlotFilled(3) && !(g_gaugeRecord2[2] >= 0.6f) && !(g_gaugeRecord2[5] >= 0.6f)) {
        unit_Submarine* ctl = sim->m_gameInfo->m_playerSub;
        if (ctl)
            bad = GetUnitDepth((unit_Ship*)ctl) < -20.0f;
    }
    RADIOMOD_CAN_RECEIVE(bad)
    if (bad)
        return false;
    return true;
}

// FUNCTION: SH3 0x00491a00
bool CRadioReports::HasPendingReport()
{
    CGameSim* sim = GameSim();
    bool bad = true;
    if (sim->m_gameInfo->m_bSurfaced && sim->m_gameInfo->IsCrewSlotFilled(3)
        && !(g_gaugeRecord2[2] >= 0.6f))
        bad = g_gaugeRecord2[5] >= 0.6f;
    if (bad)
        return false;
    return true;
}

// FUNCTION: SH3 0x00491a60
void CRadioReports::Update(CGameSim* sim)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    bool on = AreRadioReportsOn();
    long m = MinutesBetweenDates(sim->m_units->m_nReportDate, sim->m_units->m_nReportTime, date, time);
    if (sim->m_units->m_nReportsAcked != sim->m_units->m_nReports && m > 10) {
        if (m > 360) {
            if (on)
                ShowRadioMessage(sim, &sim->m_units->m_log2, SH3MOD_RADIO_SOURCE(SH3RS_CONTACT_REPLY, g_MenuStrings.GetString(0x1064)), false, 0, 0);
            sim->m_units->m_nReportsAcked = sim->m_units->m_nReports;
        } else if (on && RandomInt(100) <= 2) {
            ShowRadioMessage(sim, &sim->m_units->m_log2, SH3MOD_RADIO_SOURCE(SH3RS_CONTACT_REPLY, g_MenuStrings.GetString(CP_RADIO_CONTACT_REPLY(0x1064))), false, 0, 0);
            sim->m_units->m_nReportsAcked = sim->m_units->m_nReports;
        }
    }
    m = MinutesBetweenDates(sim->m_units->m_nPatrolDate, sim->m_units->m_nPatrolTime, date, time);
    if (sim->m_units->m_nPatrolReportsAcked != sim->m_units->m_nPatrolReports && m > 10) {
        if (m > 60) {
            if (on) {
                int id = sim->m_units->m_nPatrolAnswer + 0x1065;
                ShowRadioMessage(sim, &sim->m_units->m_log2, SH3MOD_RADIO_SOURCE(SH3RS_PATROL_REPLY, g_MenuStrings.GetString(CP_RADIO_BDU_REPLY(id, sim))), false, 0, 0);
            }
            sim->m_units->m_nPatrolReportsAcked = sim->m_units->m_nPatrolReports;
        } else if (on && RandomInt(100) <= 5) {
            int id = sim->m_units->m_nPatrolAnswer + 0x1065;
            ShowRadioMessage(sim, &sim->m_units->m_log2, SH3MOD_RADIO_SOURCE(SH3RS_PATROL_REPLY, g_MenuStrings.GetString(CP_RADIO_BDU_REPLY(id, sim))), false, 0, 0);
            sim->m_units->m_nPatrolReportsAcked = sim->m_units->m_nPatrolReports;
        }
    }
}

// FUNCTION: SH3 0x00491be0
void CRadioReports::Report()
{
    CGameSim* sim = g_pSim;
    if (sim->m_units->m_pPlayerUnit) {
        sRefTarget* sky = ((sRefTarget*)sObject::globallist)->FindByName("Sky");
        if (sky) {
            EnvSim* w = (EnvSim*)sky->FindSubObjectByID(0, ENVSIM_CLASSID, 0);
            if (w) {
                // (SEnvMgr::GetWeather's order; the format 0x1020 is "Clouds %s, Precipitations %s, Fog %s|Wind Speed
                // %d meters per second, direction %3d": strings 0x1004 + fog, 0x100e + clouds, 0x1018 + precipitation)
                int fog, clouds, precip, windHeading;
                float windSpeed;
                char buf[0x800];
                w->m_mgr.GetWeather(&fog, &clouds, &precip, &windHeading, &windSpeed);
                int id = fog + 0x1004;
                char* sFog = g_MenuStrings.GetString(id);
                id = precip + 0x1018;
                char* sPrecip = g_MenuStrings.GetString(id);
                id = clouds + 0x100e;
                char* sClouds = g_MenuStrings.GetString(id);
                char* fmt = g_MenuStrings.GetString(0x1020);
                STAB_DO(StabFmt(buf, sizeof(buf), fmt, "sssdd", StabSLen(sClouds, sPrecip, sFog), sClouds, sPrecip, sFog, (int)windSpeed, windHeading)) STAB_ORIG(sprintf(buf, fmt, sClouds, sPrecip, sFog, (int)windSpeed, windHeading))   // UI-12
                MOD_REPORT(SH3RK_WEATHER, buf, sizeof(buf), modCtx.fog = fog; modCtx.clouds = clouds; modCtx.precipitation = precip; modCtx.windHeading = windHeading; modCtx.windSpeed = windSpeed;)
                sim->m_gameInfo->PostLogMessage(buf, 1, sim, -1, false, 0);
            }
        }
    }
}

// Mission/MisContacts.cpp: the player's targeting (+0x20 -> +0x1c: the current target).
#include "../Mission/SubTargeting.h"
#include "../Mission/SonarStation.h"
// Mission/MisFight.h
#include "../Mission/ContactSettings.h"
static float s_lastSpeed = 0.0f;                                // 0x554090
static int s_lastBearing = 0;                                   // 0x554094

// The text of a periodic report on the current target: type, bearing, speed and aspect.  Returns
// 0 when nothing changed since the last report (repeat: only a new bearing or speed counts).
// FUNCTION: SH3 0x00491d00
char* CRadioReports::FormatContactReport(char* fmt, char* out, int* type, int* aspect, int* bearing,
                                         bool repeat, bool keepSpeed)
{
    if (!fmt || !out)
        return 0;
    STAB_RETV(!g_pOwnContact || !g_pSubWeapon, 0) sUnitContact* t = g_pSubWeapon->m_pSonarStation->m_pReportContact;   // MIS-67: no own contact yet (as the !t path)
    if (!t)
        return 0;
    CEarthCoords* pos = &t->m_samples[0].m_pos;
    bool changed = false;
    int b = (int)BearingTo(&g_pOwnContact->m_samples[0].m_pos, g_pOwnContact->m_samples[0].m_fHeading, pos);
    *bearing = b;
    if (!repeat || b != s_lastBearing) {
        changed = true;
        s_lastBearing = b;
    }
    float speed = t->m_samples[0].m_fSpeed;
    int speedId = 0x1087;
    float d = (float)fabs(speed) - (float)fabs(s_lastSpeed);
    if (fabs(d) > 1.0f) {
        changed = true;
        if (d < 0.0f)
            speedId = 0x1086;
        else
            speedId = 0x1088;
    }
    s_lastSpeed = speed;
    *aspect = 0;
    CEarthCoords* own = &g_pOwnContact->m_samples[0].m_pos;
    if (IsBowAspect(pos, &t->m_samples[0].m_fHeading, own, 120.0f))
        *aspect = 1;
    else if (IsSternAspect(pos, &t->m_samples[0].m_fHeading, own, 120.0f))
        *aspect = 2;
    int aspectId = *aspect + 0x348;
    if (!changed)
        return 0;
    *type = 0;
    int typeId = 0x335;
    if (t->m_type >= 100 && t->m_type <= 104) {
        *type = 1;
        typeId = 0x336;
    }
    if (!keepSpeed)
        speedId = g_ContactSettings.GetSpeedClass((float)fabs(t->m_samples[0].m_fSpeed), t->m_kind, t->m_type) + 0x1090;
    char* sSpeed = g_MenuStrings.GetString(speedId);
    char* sType = g_MenuStrings.GetString(typeId);
    char* sAspect = g_MenuStrings.GetString(aspectId);
    STAB_DO(StabFmt(out, 0x200, fmt, "sfss", StabSLen(sType, sSpeed, sAspect), sType, (double)s_lastBearing, sSpeed, sAspect)) STAB_ORIG(sprintf(out, fmt, sType, (double)s_lastBearing, sSpeed, sAspect))   // UI-12: out is PlayCrewSound's buf[0x200] (the only caller)
    MOD_REPORT(SH3RK_CONTACT, out, 0x200, modCtx.contactType = typeId - 0x335; modCtx.aspect = aspectId - 0x348; modCtx.bearing = s_lastBearing;)   // (from the locals: *type / *aspect are not read again)
    return out;
}

// FUNCTION: SH3 0x00491f00
//   = ?resize@?$TVector@PAUsUnitContact@@@@QAEXJ@Z (compiler-emitted from code above)

// Mission/MisContacts.cpp and SH3/Pages/PageMuseum.cpp helpers used by AddContact.
class unit_Ship;
float GetUnitHeading(unit_Ship* u);                              // 0x4b7f20 (Mission/Logging.cpp)
inline bool IsSubmarineClass(int cls) { if (cls >= 100 && cls <= 104) return true; return false; }   // folds with 0x4672e0 (PageMuseum's IsSubmarineType); named as MisEvTrigObj.h's copies
inline bool IsWarshipClass(int cls) { if (cls >= 0 && cls <= 13) return true; return false; }        // folds with 0x467300 (IsSurfaceType)
inline bool IsMerchantClass(int cls) { if (cls >= 200 && cls <= 203) return true; return false; }    // folds with 0x467320 (IsAirType)
inline bool IsLandRR(int cls) { if (cls >= 300 && cls <= 306) return true; return false; }           // folds with 0x467340 (IsLandType)
inline bool IsOrdnanceRR(int cls) { if (cls >= 400 && cls <= 408) return true; return false; }       // folds with 0x467360 (IsOrdnanceType)
char* GetCompassName(float heading);                            // 0x448a50 (SH3/Pages/MenuUtils.cpp)
bool IsEnemySide(int a, int b);                                 // 0x48d6c0 (SH3/Pages/PageNetResults.cpp)
inline bool IsEnemySideI(int a, int b) { return (a == 2 && b == 1) || (a == 1 && b == 2); }   // IsEnemySide's test as an inline
// A contact report of the crew (flags 1/2/0x10/0xc: new contact by sight/sound/..., 0x40: radio
// report of an enemy warship to the command).  Called by the contacts manager (MisContacts.cpp).
// FUNCTION: SH3 0x00491f70
void CRadioReports::AddContact(sUnitContact* c)
{
    char buf[0x1000];
    int v[7];
    STAB_RET(!g_pOwnContact) buf[0] = 0;   // MIS-67: a contact before the first targeting update (the own position is read below)
    CGameSim* sim = GameSim();
    unit_Ship* unit = (unit_Ship*)sim->m_gameInfo->m_playerSub;
    if (!unit) {
        unit = (unit_Ship*)((sRuntimeInstance*)sim->m_player)->FindSubObjectByID(0, 0x2dd99997, 0);
        if (!unit)
            return;
    }
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    CEarthCoords* pos = &c->m_samples[0].m_pos;
    CEarthCoords* own = &g_pOwnContact->m_samples[0].m_pos;
    int bearing = (int)BearingTo(own, GetUnitHeading(unit), pos);
    double dx = own->m_dX - pos->m_dX;
    double dz = own->m_dZ - pos->m_dZ;
    float dy = own->m_fY - pos->m_fY;
    float dist = (float)sqrt(dy * dy + dz * dz + dx * dx);
#if defined(SH3MOD_ENABLED)
    if (SH3MOD_FILTERING(SH3F_CONTACT_REPORT)) {    // the mod API (5D D1): SH3F_CONTACT_REPORT
        float mv[4] = { (float)bearing, dist, 0.0f, 0.0f };
        sh3mod::ContactReport(SH3CR_NEW_CONTACT, c, mv, SH3CRF_BEARING | SH3CRF_RANGE);
        bearing = (int)mv[0];
        dist = mv[1];
    }
#endif
    int range = 0x323;
    if (dist < 1000.0f)
        range = 0x321;
    else if (dist < 3000.0f)
        range = 0x322;
    if ((c->m_flags & 1) && !(c->m_prevFlags & 1)) {
        if (c->m_kind == 0 || c->m_kind == 3)
            return;
        int cls = c->m_type;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
        if (IsWarshipOrSubClass(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), CP_RADIO_SMOKE_FMT(sim->m_getString(0x32a), 0x32a), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, CP_RADIO_SMOKE_FMT(sim->m_getString(0x32a), 0x32a), bearing, sim->m_getString(range)))   // UI-12
            v[0] = 1;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_gameInfo->PostLogMessage(buf, 5, sim, 0, true, v);
        } else if (IsLandRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x32b), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, sim->m_getString(0x32b), bearing, sim->m_getString(range)))   // UI-12
            v[0] = 0;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_gameInfo->PostLogMessage(buf, 5, sim, 0, true, v);
        } else if (IsMerchantClass(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x32c), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, sim->m_getString(0x32c), bearing, sim->m_getString(range)))   // UI-12
            sim->m_gameInfo->PostLogMessage(buf, 5, sim, -1, false, 0);
        } else if (IsOrdnanceRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x32d), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, sim->m_getString(0x32d), bearing, sim->m_getString(range)))   // UI-12
            sim->m_gameInfo->PostLogMessage(buf, 5, sim, -1, false, 0);
        }
        return;
    }
    if ((c->m_flags & 2) && !(c->m_prevFlags & 2)) {
        if (c->m_kind == 0 || c->m_kind == 3)
            return;
        int cls = c->m_type;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
        if (IsWarshipOrSubClass(cls)) {            // the same report for both kinds, written per arm like the visual
            STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x32e), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, sim->m_getString(0x32e), bearing, sim->m_getString(range)))   // UI-12; contact above
            v[0] = 0;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_gameInfo->PostLogMessage(buf, 3, sim, 0, true, v);
        } else if (IsLandRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x32e), "ds", StabSLen(sim->m_getString(range)), bearing, sim->m_getString(range))) STAB_ORIG(sprintf(buf, sim->m_getString(0x32e), bearing, sim->m_getString(range)))   // UI-12
            v[0] = 0;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_gameInfo->PostLogMessage(buf, 3, sim, 0, true, v);
        }
        return;
    }
    if ((c->m_flags & 0x10) && !(c->m_prevFlags & 0x10)) {
        if (c->m_kind == 0 || c->m_kind == 3)
            return;
        STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x331), "", 0)) STAB_ORIG(sprintf(buf, sim->m_getString(0x331)))   // UI-12
        sim->m_gameInfo->PostLogMessage(buf, 3, sim, -1, false, 0);
        return;
    }
    if ((c->m_flags & 0xc) && !(c->m_prevFlags & 0xc)) {
        if (c->m_kind == 0 || c->m_kind == 3)
            return;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1;
        if (!IsWarshipOrSubClass(c->m_type) && !IsMerchantClass(c->m_type))
            return;
        int type = 0;
        if (IsWarshipClass(c->m_type) || IsMerchantClass(c->m_type))
            type = 1;
        else if (IsSubmarineClass(c->m_type))
            type = 2;
        int speed = g_ContactSettings.GetSpeedClass((float)fabs(c->m_samples[0].m_fSpeed), c->m_kind, c->m_type);
        int aspect = 0;
        CEarthCoords* op = &g_pOwnContact->m_samples[0].m_pos;
        if (IsBowAspect(pos, &c->m_samples[0].m_fHeading, op, 120.0f))
            aspect = 1;
        else if (IsSternAspect(pos, &c->m_samples[0].m_fHeading, op, 120.0f))
            aspect = 2;
        if (StabOn()) {   // UI-12
            char* t_ = sim->m_getString(type + 0x334);
            char* s_ = sim->m_getString(speed + 0x1090);
            char* a_ = sim->m_getString(aspect + 0x348);
            char* r_ = sim->m_getString(range);
            StabFmt(buf, sizeof(buf), sim->m_getString(0x32f), "sssds", StabSLen(t_, s_, a_, r_), t_, s_, a_, bearing, r_);
        } else
        sprintf(buf, sim->m_getString(0x32f), sim->m_getString(type + 0x334), sim->m_getString(speed + 0x1090), sim->m_getString(aspect + 0x348),
                bearing, sim->m_getString(range));
        v[0] = 0;
        v[1] = type;
        v[2] = aspect;
        v[3] = 0;
        v[4] = bearing;
        v[5] = range - 0x321;
        sim->m_gameInfo->PostLogMessage(buf, 4, sim, 1, true, v);
        return;
    }
    if ((c->m_flags & 0x40) && !(c->m_prevFlags & 0x40)) {
        long date, time;   // the radio report's own pair
        if (!AreRadioReportsOn())
            return;
        if (!sim->m_units->m_pPlayerUnit)
            return;
        int cls = c->m_type;
        if (!IsWarshipOrSubClass(cls))
            return;
        if (IsSubmarineClass(cls) && !c->m_nSizeClass)
            return;
        int knots = (int)c->m_samples[0].m_fSpeed;
        char* course = GetCompassName(c->m_samples[0].m_fHeading);   // GA-14: guarded in GetCompassName
        char* side = g_MenuStrings.GetString(0x109d);
        int s = c->m_side;
        if (!s) {
            side = g_MenuStrings.GetString(0x109a);
        } else {
            int mine = sim->m_units->m_pPlayerUnit->m_nSide;
            if (IsEnemySide(mine, s))
                side = g_MenuStrings.GetString(0x109c);
            else if (mine == s)
                side = g_MenuStrings.GetString(0x109b);
        }
        char* kind = 0;
        if (IsWarshipClass(c->m_type)) {
            if (!c->m_nSizeClass)
                kind = g_MenuStrings.GetString(0x10a4);
            else
                kind = g_MenuStrings.GetString(0x10a5);
        } else {
            switch (c->m_nSizeClass) {
            case 0: kind = g_MenuStrings.GetString(0x109f); break;
            case 1: kind = g_MenuStrings.GetString(0x10a0); break;
            case 2: kind = g_MenuStrings.GetString(0x10a1); break;
            case 3: kind = g_MenuStrings.GetString(0x10a2); break;
            }
        }
        char* where = FormatPosition(((&c->m_samples[0].m_pos))->m_dX, ((&c->m_samples[0].m_pos))->m_dZ, true);
        STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x330), "ssssd", StabSLen(side, kind, where, course), side, kind, where, course, knots)) STAB_ORIG(sprintf(buf, sim->m_getString(0x330), side, kind, where, course, knots))   // UI-12
        sim->m_gameInfo->PostLogMessage(buf, 3, sim, -1, false, 0);
        STAB_DO(StabFmt(buf, sizeof(buf), sim->m_getString(0x1063), "ssssd", StabSLen(side, kind, where, course), side, kind, where, course, knots)) STAB_ORIG(sprintf(buf, sim->m_getString(0x1063), side, kind, where, course, knots))   // UI-12

        char header[0x100];
        char text[0x1000];
        GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
        sprintf(header, "%s %s", FormatTime(time), sim->m_getString(0x1062));
        STAB_DO(StabFmt(text, sizeof(text), sim->m_getString(0x1060), "sss", StabSLen(sim->m_getString(0x1061), sim->m_units->m_pPlayerUnit->m_pszName, buf), sim->m_getString(0x1061), sim->m_units->m_pPlayerUnit->m_pszName, buf)) STAB_ORIG(sprintf(text, sim->m_getString(0x1060), sim->m_getString(0x1061), sim->m_units->m_pPlayerUnit->m_pszName, buf))   // UI-12
        sim->m_units->m_log2.AddEntry((CLogEntry*)new CLogText(text, header, 3, date, time, 0));
    }
}

// A crew remark in the message box (the sound is chosen from the values by the game info).
// FUNCTION: SH3 0x00492800
void CRadioReports::PlayCrewSound(int id)
{
    int v[7];
    v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
    CGameSim* sim = g_pSim;
    char buf[0x200] = "";
    char* s;
    switch (id) {
    case 0:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x41d), 2, sim, -1, false, 0);
        break;
    case 1:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x41d), 5, sim, -1, false, 0);
        break;
    case 2:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x11b2), 2, sim, -1, false, 0);
        break;
    case 3:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x11b2), 5, sim, -1, false, 0);
        break;
    case 4:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x1273), 1, sim, -1, false, 0);
        break;
    case 5:
        sim->m_gameInfo->PostLogMessage(sim->m_getString(0x1331), 4, sim, -1, false, 0);
        break;
    case 6:
        if (s = FormatContactReport(sim->m_getString(0x1337), buf, &v[0], &v[1], &v[3], false, true))
            sim->m_gameInfo->PostLogMessage(s, 4, sim, 5, true, v);
        break;
    case 7:
        if (s = FormatContactReport(sim->m_getString(0x1338), buf, &v[0], &v[3], &v[2], true, false))
            sim->m_gameInfo->PostLogMessage(s, 4, sim, 6, true, v);
        break;
    case 8:
        if (s = FormatContactReport(sim->m_getString(0x1339), buf, &v[0], &v[1], &v[2], false, false))
            sim->m_gameInfo->PostLogMessage(s, 4, sim, -1, false, 0);
        break;
    }
}

// FUNCTION: SH3 0x00492a00
//   = ?push_back@?$TVector@PAUsUnitContact@@@@QAEXABQAUsUnitContact@@@Z (compiler-emitted from code above)

// FUNCTION: SH3 0x00492a30
void CRadioReports::SendContactReport(CGameSim* sim)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    CMisUnitsConfig* ms = sim->m_units;
    if (!ms->m_pPlayerUnit)
        return;
    if (ms->m_nReports && CP_RADIO_TOO_SOON(MinutesBetweenDates(ms->m_nReportDate, ms->m_nReportTime, date, time)))
        return;
    if (STAB_SEL(!g_pContactsMgr || !g_pOwnContact, !g_pContactsMgr))   // MIS-67: the side filter reads the own contact
        return;
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)&g_pSim->m_time);
    TVector<sUnitContact*> contacts;
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        if (c->m_kind == 0 && !c->m_bRemoved && IsWarshipOrSubClass(c->m_type)
            && IsEnemySideI(g_pOwnContact->m_side, c->m_side)
            && CP_RADIO_FRESH((c->m_flags & 1) && now - c->m_samples[0].m_time <= 300) && c->m_nSizeClass >= 1) {
            sUnitContact* p = c;
            contacts.push_back(p);
        }
    }
    if (!contacts.size())
        return;
    char line[0x200];
    char header[0x100];
    char text[0x2000];
    CP_RADIO_WOLFPACK_STEP(sim) sprintf(header, "%s %s", FormatTime(time), g_MenuStrings.GetString(0x1068));
    strcpy(text, FormatDateTimeDDMMYY(date, time));
    char* fmt = g_MenuStrings.GetString(0x1069);
    CUnit* m = sim->m_units->m_pPlayerUnit;
    if (StabOn()) {   // UI-12
        char* pos_ = FormatPosition(m->m_dX, m->m_dZ, true);
        StabFmt(line, sizeof(line), fmt, "ss", StabSLen(m->m_pszName, pos_), m->m_pszName, pos_);
    } else
    sprintf(line, fmt, sim->m_units->m_pPlayerUnit->m_pszName, FormatPosition(m->m_dX, m->m_dZ, true));
    strcat(text, "\n");
    strcat(text, line);
    for (int i = 0; i < contacts.size(); i++) {
        sUnitContact* c = contacts[i];
        if (c->m_type >= 0 && c->m_type <= 13)
            { fmt = g_MenuStrings.GetString(0x106b); STAB_DO(StabFmt(line, sizeof(line), fmt, "dd", 0, (int)c->m_samples[0].m_fSpeed, (int)c->m_samples[0].m_fHeading)) STAB_ORIG(sprintf(line, fmt, (int)c->m_samples[0].m_fSpeed, (int)c->m_samples[0].m_fHeading)) }   // UI-12
        else
            { fmt = g_MenuStrings.GetString(0x106a); STAB_DO(StabFmt(line, sizeof(line), fmt, "dd", 0, CP_RADIO_CONVOY_SPEED((int)c->m_samples[0].m_fSpeed), CP_RADIO_CONVOY_COURSE((int)c->m_samples[0].m_fHeading))) STAB_ORIG(sprintf(line, fmt, CP_RADIO_CONVOY_SPEED((int)c->m_samples[0].m_fSpeed), CP_RADIO_CONVOY_COURSE((int)c->m_samples[0].m_fHeading))) }   // UI-12

        STAB_DO(if (strlen(text) + strlen(line) + 2 > sizeof(text)) break) strcat(text, "\n");   // UI-29: text[0x2000]; the report keeps the lines that fit
        strcat(text, line);
    }
    CLogText* e = new CLogText(text, header, 2, date, time, 0);
    sim->m_units->m_log1.AddEntry((CLogEntry*)e);
    sim->m_units->m_nReportDate = date;
    sim->m_units->m_nReportTime = time;
    sim->m_units->m_nReports++;
    sim->m_units->OnContactReported();
    sim->m_units->OnRadioMessageSent();
}


