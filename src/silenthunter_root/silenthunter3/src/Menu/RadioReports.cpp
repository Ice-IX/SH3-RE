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

// The weather / radio reports object (CGame::m_ec; methods 0x490db0.. below, declared in
// SH3/Pages/PagesF_ext.h).  Its ctor is this TU's first function and g_pRadioReports its .bss.
class CRadioReports {
public:
    CRadioReports();
    void OnMissionStart(CGameSim* sim);                         // 0x490b90
    void OnPatrolEnd(CGameSim* sim);                            // 0x490db0
    void OnUnitKilled(CGameSim* sim, CMission* mission, CDestroyedUnit* unit);   // 0x4915d0
    void Update(CGameSim* sim);                                 // 0x491a60
    bool AreRadioReportsOn();                                   // 0x491980
    bool HasPendingReport();                                    // 0x491a00
    void ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title);   // 0x4917d0
    void SendContactReport(CGameSim* sim);                     // 0x492a30
    void Report();                                              // 0x491be0 (weather report)
    void PlayCrewSound(int id); void AddContact(sUnitContact* c);   // 0x492800, 0x491f70
    void SendPatrolReport(CGameSim* sim);                       // 0x491020
    char* FormatContactReport(char* fmt, char* out, int* type, int* aspect, int* bearing,
                              bool repeat, bool keepSpeed);     // 0x491d00
};

CRadioReports* g_pRadioReports;     // 0x55408c

// FUNCTION: SH3 0x00490810
CRadioReports::CRadioReports()
{
    g_pRadioReports = this;
}

// FUNCTION: SH3 0x00490820
//   = TVector<sUnitContact*>::TVector() (../../../lib/include\TVector.h line 23), emitted
//     by its use in SendContactReport (stub below); so are resize 0x491f00, push_back 0x492a00.

// FUNCTION: SH3 0x00490860
bool IsAngleOutside(float a, float from, float to)
{
    return a >= from && a <= to;
}

// FUNCTION: SH3 0x00490890
inline bool IsAngleBetween(float a, float from, float to)
{
    float x = a;
    float hi = to;
    if (to < from) {
        hi = to + 360.0f;
        if (a <= to)
            x = a + 360.0f;
    }
    return x >= from && x <= hi;
}

// FUNCTION: SH3 0x00490900
//   (inline: COMDAT callee, so AddContact reloads c->m_class after each call)
inline bool IsWarshipOrSubClass(int cls)
{
    if ((cls >= 0 && cls <= 13) || (cls >= 100 && cls <= 104))
        return true;
    return false;
}

// FUNCTION: SH3 0x00490920
//   (IsWarshipOrSubClass is inlined: /Ob2)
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
class CGame;
extern CGame* g_pGame;                                          // 0x5449b0 (Game.cpp)
#define GameSim() (*(CGameSim**)((char*)g_pGame + 0xd8))        // CGame::m_sim
extern float g_gaugeRecord2[];                                  // 0x5fd860 (gameinfo.cpp) boat equipment damage
float __cdecl GetUnitDepth(struct SUnitSim* unit);              // 0x4b8010 (Mission/Logging.cpp)
class CMenuStrings { public: virtual char* GetString(int i); };   // Menubase/menuruntime.h
extern CMenuStrings g_MenuStrings;                              // 0x566058 (menubase.cpp)
extern CGameSim* g_pSim;                                        // 0x554a88 (Mission/MisUnitsConfig.cpp)
#include <stdio.h>
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50 (Game.cpp)
char* FormatPosition(double x, double y, bool grid);            // 0x448aa0 (SH3/Pages/MenuUtils)
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0 (Mission/Logging.cpp)
struct SGameTime;
extern struct _SYSTEMTIME g_StartDate;                            // 0x554a8c (Mission)
struct CContactsManager;
extern CContactsManager* g_pContactsMgr;                        // 0x5546a0 (MisContacts.cpp)
// Mission/MisContacts.h: a contact (this TU's view)
struct sUnitContact {
    char _pad_00[4];
    sUnitContact* m_next;               // +0x04
    char _pad_08[0x34 - 0x08];
    unsigned long m_time;               // +0x34 seconds since mission start of the last report
    char _pad_38[0x64 - 0x38];
    float m_heading;                    // +0x64
    float m_speed;                      // +0x68
    char _pad_6c[0xfc - 0x6c];
    int m_class;                        // +0xfc
    unsigned int m_flags;               // +0x100
    unsigned int m_104;                 // +0x104 the m_flags bits already reported
    int m_side;                         // +0x108
    int m_10c;                          // +0x10c
    bool m_110;                         // +0x110
    char _pad_111[0x11c - 0x111];
    int m_11c;                          // +0x11c
};
extern sUnitContact* g_pContactList;                            // 0x554694 (MisContacts.cpp)
extern sUnitContact* g_pOwnContact;                             // 0x554698 (MisContacts.cpp)
// The mission (CGameSim::m_7ec +0x88) and the mission state (CGameSim::m_7ec) as the reports use them.
struct SMissionV {
    char _pad_00[8];
    double m_x;                         // +0x08
    double m_z;                         // +0x10
    char _pad_18[0x58 - 0x18];
    char* m_name; int m_side;           // +0x58, +0x5c the player's side
};
struct SMissionStateV {
    char _pad_00[0x34];
    long m_lastTime;                    // +0x34 last contact report
    long m_lastDate;                    // +0x38
    int m_nReports;                     // +0x3c
    int m_40;                           // +0x40 contact reports acknowledged by radio
    int m_nPatrolReports;               // +0x44
    int m_48;                           // +0x48 patrol reports acknowledged by radio
    long m_patrolTime;                  // +0x4c last patrol report
    long m_patrolDate;                  // +0x50
    int m_54;                           // +0x54 answer to the last patrol report (string 0x1065 + n)
    char _pad_58[0x64 - 0x58];
    int m_64;                           // +0x64
    char _pad_68[0x78 - 0x68];
    int m_78;                           // +0x78 crew counts per grade (CountCrewGrades)
    int m_7c;                           // +0x7c
    int m_80;                           // +0x80
    char _pad_84[0x88 - 0x84];
    SMissionV* m_mission;               // +0x88
    char _pad_8c[0x27b8 - 0x8c];
    CLogbook m_logA;                    // +0x27b8 patrol log
    CLogbook m_log;                     // +0x27c8 radio log
    CLogbook m_logRadio;                // +0x27d8 radio messages
    CLogbook m_logCrew;                 // +0x27e8 crew remarks
    struct SKilledV* m_killed;          // +0x27f8 destroyed units (Mission CDestroyedUnits)
    char _pad_27fc[0x2800 - 0x27fc];
    int m_2800, m_2804, m_2808;         // +0x2800 tonnage per category
};
#define MSTATE(sim) ((SMissionStateV*)(sim)->m_7ec)
// The mission start (CGameSim::m_7e4).
struct SMissionStartV {
    char _pad_00[8];
    int m_type;                         // +0x08 1: career patrol
    char _pad_0c[0x2788 - 0x0c];
    int m_hour, m_minute, m_year, m_month, m_day;   // +0x2788
};
// Mission/MisUnitsDestroyed.h
struct CDestroyedUnit : public sAutoList {
    char* m_pszName;                // +0c
    char* m_pszClass;               // +10
    int m_nTonnage;                 // +14
    int m_nType;                    // +18 unit type
    int m_nCategory;                // +1c 0..2: merchant / warship / other
    float m_pos[3];                 // +20 where it was sunk
    long m_nDate;                   // +2c yyyymmdd
    long m_nTime;                   // +30 hhmm
};
struct SKilledV {
    char _pad_00[4];
    SKilledV* m_next;                   // +0x04
    char _pad_08[0x18 - 0x08];
    int m_class;                        // +0x18
};
char* FormatDateTime(int date, int time, char* out);           // 0x448c70 (SH3/Pages/MenuUtils)
void CountCrewGrades(int* officers, int* petty, int* seamen);  // 0x440180 (SH3/Pages/CareerUtils.cpp)
int __cdecl RandomInt(int n);                                   // 0x417f30 (SH3/Pages/PageBarracks.cpp)
// Mission/MisFight.cpp
struct SAirStrikeOdds {
    void OnRadioMessageSent();                                  // 0x4bedb0
    void OnContactReported();                                   // 0x4bede0
};

// The weather controller of the "Sky" object (interface at +0x40 of the runtime instance).
struct IWeatherReport {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3(); virtual void _v4();
    virtual void GetReport(int* wind, int* sea, int* clouds, int* windDir, float* temp);   // slot 5
};
struct CWeatherCtl {
    char _pad_00[0x40];
    IWeatherReport m_report;            // +0x40
};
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
#define CP_RADIO_BDU_REPLY(id, sim)         cp::hooks::BdUReply(id, sim, MSTATE(sim)->m_2800, MSTATE(sim)->m_2804, MSTATE(sim)->m_2808)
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
#line 255
// FUNCTION: SH3 0x00490b10
void GetPatrolPortName(CGameSim* sim, char* out)
{
    int patrol = sim->m_career->m_curPatrol;
    int cur = sim->m_career->GetCurrentCareer();
    if (sim->m_career->m_base == -1)
        strcpy(out, sim->m_career->m_careers[cur][patrol - 1].m_portName);
    else
    {
        patrol = sim->m_career->m_careers[cur][patrol].m_16c + 0x2ee;
        strcpy(out, g_MenuStrings.GetString(patrol));
    }
}

// FUNCTION: SH3 0x00490b90
void CRadioReports::OnMissionStart(CGameSim* sim)
{
    if (MSTATE(sim)->m_mission) {
        SMissionStartV* s = (SMissionStartV*)sim->m_7e4;
        int date = (s->m_year * 100 + s->m_month) * 100 + s->m_day;
        int time = s->m_hour * 100 + s->m_minute;
        char when[0x200];
        char port[0x200];
        char line[0x800];
        char text[0x1000];
        FormatDateTime(date, time, when);
        if (((SMissionStartV*)sim->m_7e4)->m_type == 1) {
            GetPatrolPortName(sim, port);
            int flot = sim->m_career->m_flotList[sim->m_career->m_flotSel];
            char* fmt = g_MenuStrings.GetString(0x1036);
            if (StabOn()) {   // UI-12: a checked format (mods' / translations' specifiers, NULL, the 0x1000 bound)
                char* name_ = MSTATE(sim)->m_mission->m_name;
                char* flot_ = g_MenuStrings.GetString(flot);
                StabFmt(text, sizeof(text), fmt, "dssss", StabSLen(name_, flot_, when, port), sim->m_career->m_curPatrol + 1,
                        name_, flot_, when, port);
            } else
            sprintf(text, fmt, sim->m_career->m_curPatrol + 1, MSTATE(sim)->m_mission->m_name,
                    g_MenuStrings.GetString(flot), when, port);
            if (MSTATE(sim)->m_64) {
                fmt = g_MenuStrings.GetString(0x103b);
                if (StabOn()) {   // UI-12
                    char* grid_ = (char*)MSTATE(sim)->m_64;   // (m_64 is the patrol grid's name, MisEvTrigObj.h m_pszGrid: the stock 0x103b takes it with %s)
                    StabFmt(line, sizeof(line), fmt, "s", StabSLen(grid_), grid_);
                    StabCat(text, sizeof(text), "", line);
                } else {
                sprintf(line, fmt, MSTATE(sim)->m_64);
                strcat(text, line);
                }
            }
        } else {
            char* fmt = g_MenuStrings.GetString(0x1037);
            SMissionV* m = MSTATE(sim)->m_mission;
            if (StabOn()) {   // UI-12
                char* pos_ = FormatPosition(m->m_x, m->m_z, true);
                StabFmt(text, sizeof(text), fmt, "sss", StabSLen(m->m_name, when, pos_), m->m_name, when, pos_);
            } else
            sprintf(text, fmt, MSTATE(sim)->m_mission->m_name, when, FormatPosition(m->m_x, m->m_z, true));
        }
        MSTATE(sim)->m_logA.AddEntry((CLogEntry*)new CLogText(text, 0, 0, date, time, 0));
    }
}

// FUNCTION: SH3 0x00490db0
//   (`land' declared first fixes esi/edi; the tonnage sum in its own local fixes ecx/edx)
void CRadioReports::OnPatrolEnd(CGameSim* sim)
{
    CountCrewGrades(&MSTATE(sim)->m_78, &MSTATE(sim)->m_7c, &MSTATE(sim)->m_80);
    long date, time;
    char crew[0x200];
    char line[0x200];
    char text[0x1000];
    GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
    crew[0] = 0;
    SMissionStateV* ms = MSTATE(sim);
    if (ms->m_7c == 0 && ms->m_80 == 0)
        strcpy(crew, "0");
    else {
        if (MSTATE(sim)->m_7c > 0) {
            sprintf(line, "%d %s", MSTATE(sim)->m_7c, g_MenuStrings.GetString(0x1041));
            strcat(crew, line);
        }
        if (MSTATE(sim)->m_80 > 0) {
            sprintf(line, "%d %s", MSTATE(sim)->m_80, g_MenuStrings.GetString(0x1042));
            if (strlen(crew) > 5)
                strcat(crew, ", ");
            strcat(crew, line);
        }
    }
    int land = 0;
    int ships = 0;
    ms = MSTATE(sim);
    for (SKilledV* k = ms->m_killed; k; k = k->m_next) {
        int cls = k->m_class;
        if (cls >= 300 && cls <= 306)
            land++;
        else if (IsSeaUnitClass(cls))
            ships++;
    }
    int tons = ms->m_2800 + ms->m_2804 + ms->m_2808;
    STAB_DO(StabFmt(text, sizeof(text), g_MenuStrings.GetString(0x1040), "sddd", StabSLen(crew), crew, ships, land, tons)) STAB_ORIG(sprintf(text, g_MenuStrings.GetString(0x1040), crew, ships, land, tons))   // UI-12
    MSTATE(sim)->m_logA.AddEntry((CLogEntry*)new CLogText(text, 0, 0, date, time, 0));
}

// The boat's weapons (CGameSim::m_7f8 sub object 0x372026e5): tube sets, reserve racks, deck slots.
struct STubeSetV { int m_count; int* m_items; char _pad_08[0x20 - 0x08]; };
struct SRackV { int m_count; int* m_items; int _08; };
struct SSlotV { int m_torpedo; char _pad_04[0x38 - 0x04]; };
struct SWeaponsV {
    char _pad_00[0xac];
    SSlotV* m_slots;                    // +0xac
    int m_nSlots;                       // +0xb0
    STubeSetV m_sets[2];                // +0xb4
    SRackV m_racks[2];                  // +0xf4
};
struct SAirStrikeOdds;

// FUNCTION: SH3 0x00491020
void CRadioReports::SendPatrolReport(CGameSim* sim)
{
    if (!MSTATE(sim)->m_mission || !sim->m_7f8)
        return;
    SWeaponsV* w = (SWeaponsV*)((sRuntimeInstance*)sim->m_7f8)->FindSubObjectByID(0, 0x372026e5, 0);
    if (!w)
        return;
    long date, time;
    GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
    if (MSTATE(sim)->m_nPatrolReports
        && MinutesBetweenDates(MSTATE(sim)->m_patrolDate, MSTATE(sim)->m_patrolTime, date, time) < 120)
        return;
    char header[0x100];
    char line[0x800];
    char text[0x1000];
    sprintf(header, "%s %s", FormatTime(time), g_MenuStrings.GetString(0x104a));
    strcpy(text, FormatDateTimeDDMMYY(date, time));
    char* fmt = g_MenuStrings.GetString(0x104b);
    SMissionV* m = MSTATE(sim)->m_mission;
    if (StabOn()) {   // UI-12 (cut to 0x200 like the lines below)
        char* pos_ = FormatPosition(m->m_x, m->m_z, true);
        StabFmt(line, 0x200, fmt, "ss", StabSLen(m->m_name, pos_), m->m_name, pos_);
    } else
    sprintf(line, fmt, MSTATE(sim)->m_mission->m_name, FormatPosition(m->m_x, m->m_z, true));
    strcat(text, "\n");
    strcat(text, line);
    int torpedoes = 0;
    for (int i = 0; i < 2; i++) {
        int j;
        for (j = 0; j < w->m_sets[i].m_count; j++)
            if (w->m_sets[i].m_items[j])
                torpedoes++;
        for (j = 0; j < w->m_racks[i].m_count; j++)
            if (w->m_racks[i].m_items[j])
                torpedoes++;
    }
    for (int k = 0; k < w->m_nSlots; k++)
        if (w->m_slots[k].m_torpedo)
            torpedoes++;
    STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x104c), "d", 0, torpedoes)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x104c), torpedoes))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
    CP_RADIO_SURRENDER_LINE(line) strcat(text, "\n");
    strcat(text, line);
    int subs = 0;
    int others = 0;
    int warships = 0;
    for (SKilledV* u = MSTATE(sim)->m_killed; u; u = u->m_next) {
        int cls = u->m_class;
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
    int tonnage = MSTATE(sim)->m_2808 + MSTATE(sim)->m_2804 + MSTATE(sim)->m_2800;
    if (tonnage) {
        STAB_DO(StabFmt(line, 0x200, g_MenuStrings.GetString(0x1050), "d", 0, tonnage)) STAB_ORIG(sprintf(line, g_MenuStrings.GetString(0x1050), tonnage))   // UI-12 (each line cut to 0x200: text[0x1000] holds the seven)
        strcat(text, "\n");
        strcat(text, line);
    }
    MSTATE(sim)->m_log.AddEntry((CLogEntry*)new CLogText(text, header, 2, date, time, 0));
    ((SAirStrikeOdds*)sim->m_7ec)->OnRadioMessageSent();
    MSTATE(sim)->m_patrolDate = date;
    MSTATE(sim)->m_patrolTime = time;
    MSTATE(sim)->m_nPatrolReports++;
    if (!torpedoes)
        MSTATE(sim)->m_54 = 2;
    else if (!tonnage)
        MSTATE(sim)->m_54 = 0;
    else
        MSTATE(sim)->m_54 = 1;
}

// FUNCTION: SH3 0x004915d0
void CRadioReports::OnUnitKilled(CGameSim* sim, CMission* mission, CDestroyedUnit* unit)
{
    char when[0x200];
    char text[0x800];
    FormatDateTime(unit->m_nDate, unit->m_nTime, when);
    CEarthCoords pos(unit->m_pos[0], unit->m_pos[2], unit->m_pos[1]);
    int type = unit->m_nType;
    if (type >= 300 && type <= 306) {
        char* fmt = g_MenuStrings.GetString(0x1055);
        if (StabOn()) {   // UI-12
            char* pos_ = FormatPosition(pos.m_dX, pos.m_dZ, true);
            char* name_ = GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_nType);
            StabFmt(text, sizeof(text), fmt, "ss", StabSLen(pos_, name_), pos_, name_);
        } else
        sprintf(text, fmt, FormatPosition(pos.m_dX, pos.m_dZ, true), GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_nType));
    } else if (IsSeaUnitClass(type)) {
        char* fmt = g_MenuStrings.GetString(0x1054);
        if (StabOn()) {   // UI-12
            char* pos_ = FormatPosition(pos.m_dX, pos.m_dZ, true);
            char* name_ = GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_nType);
            StabFmt(text, sizeof(text), fmt, "ssd", StabSLen(pos_, name_), pos_, name_, unit->m_nTonnage);
        } else
        sprintf(text, fmt, FormatPosition(pos.m_dX, pos.m_dZ, true), GetDisplayName(unit->m_pszClass, (EUnitType)unit->m_nType),
                unit->m_nTonnage);
    } else
        return;
    MSTATE(sim)->m_logA.AddEntry((CLogEntry*)new CLogText(text, when, 0, unit->m_nDate, unit->m_nTime, 0));
    if (sim->m_career->IsCrewSlotFilled(1)) {
        char* s = 0;
        switch (unit->m_nCategory) {
        case 0: s = g_MenuStrings.GetString(0x102e); break;
        case 1: s = g_MenuStrings.GetString(0x102c); break;
        case 2: s = g_MenuStrings.GetString(0x102d); break;
        }
        MSTATE(sim)->m_logCrew.AddEntry((CLogEntry*)new CLogText(s, FormatDateTime(unit->m_nDate, unit->m_nTime), 1,
                                                     unit->m_nDate, unit->m_nTime, 0));
    }
}

// CGameSim+0x948: the menu string getter passed to the CGameSim ctor (GetMenuString), called through
// the member at each use.
#define SIMSTR (*(char* (**)(int))((char*)sim + 0x948))
// FUNCTION: SH3 0x004917d0
void CRadioReports::ShowRadioMessage(CGameSim* sim, CLogbook* logbook, char* text, bool sound, char* from, char* title)
{
    char* msg = new char[strlen(text) + 0x400];
    if (*(int*)((char*)sim->m_7ec + 0x88)) {
        long date, time;
        char header[0x100];
        char log[0x400];
        GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
        sprintf(header, "%s %s", FormatTime(time), g_MenuStrings.GetString(0x105e));
        if (!title)
            title = *(char**)(*(char**)((char*)sim->m_7ec + 0x88) + 0x58);
        if (StabOn()) {   // UI-12: a checked format; the buffer holds three of the longest argument (the check's bound)
            char* from_ = from ? from : SIMSTR(0x1061);
            unsigned int sl_ = StabSLen(from_, title, text), n_ = 3 * sl_ + 0x400;
            delete[] msg;
            msg = new char[n_];
            StabFmt(msg, n_, SIMSTR(0x1060), "sss", sl_, from_, title, text);
        } else
        if (!from)
            sprintf(msg, SIMSTR(0x1060), SIMSTR(0x1061), title, text);
        else
            sprintf(msg, SIMSTR(0x1060), from, title, text);
        CLogText* entry = new CLogText(msg, header, 3, date, time, 0);
        logbook->AddEntry((CLogEntry*)entry);
        STAB_DO(StabFmt(log, sizeof(log), g_MenuStrings.GetString(0x105f), "", 0)) STAB_ORIG(sprintf(log, g_MenuStrings.GetString(0x105f)))   // UI-12
        sim->m_career->PostLogMessage(log, 3, (CGameSimView*)sim, 1, false, 0);
        if (sound)
            SendGameMessage(0x3f000000, 0xaaaa1003, 0x100, ((unsigned*)entry)[5], 0);
        delete[] msg;
    }
}

// FUNCTION: SH3 0x00491980
//   (`bool bad = true; if (...) bad = ...; if (bad) return false; return true;' lays the false block
//   out first, as the original; MapTools ReadUnit/WriteUnit use the same shape)
bool CRadioReports::AreRadioReportsOn()
{
    CGameSim* sim = GameSim();
    bool bad = true;
    if (sim->m_career->IsCrewSlotFilled(3) && !(g_gaugeRecord2[2] >= 0.6f) && !(g_gaugeRecord2[5] >= 0.6f)) {
        int ctl = *(int*)((char*)sim->m_career + 0x281830);
        if (ctl)
            bad = GetUnitDepth((SUnitSim*)ctl) < -20.0f;
    }
    if (bad)
        return false;
    return true;
}

// FUNCTION: SH3 0x00491a00
bool CRadioReports::HasPendingReport()
{
    CGameSim* sim = GameSim();
    bool bad = true;
    if (sim->m_career->m_1da484 && sim->m_career->IsCrewSlotFilled(3)
        && !(g_gaugeRecord2[2] >= 0.6f))
        bad = g_gaugeRecord2[5] >= 0.6f;
    if (bad)
        return false;
    return true;
}

// FUNCTION: SH3 0x00491a60
//   (the patrol report is written like the first group: two calls with an `int id` each, which cl merges)
void CRadioReports::Update(CGameSim* sim)
{
    long date, time;
    GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
    bool on = AreRadioReportsOn();
    long m = MinutesBetweenDates(MSTATE(sim)->m_lastDate, MSTATE(sim)->m_lastTime, date, time);
    if (MSTATE(sim)->m_40 != MSTATE(sim)->m_nReports && m > 10) {
        if (m > 360) {
            if (on)
                ShowRadioMessage(sim, &MSTATE(sim)->m_logRadio, g_MenuStrings.GetString(0x1064), false, 0, 0);
            MSTATE(sim)->m_40 = MSTATE(sim)->m_nReports;
        } else if (on && RandomInt(100) <= 2) {
            ShowRadioMessage(sim, &MSTATE(sim)->m_logRadio, g_MenuStrings.GetString(CP_RADIO_CONTACT_REPLY(0x1064)), false, 0, 0);
            MSTATE(sim)->m_40 = MSTATE(sim)->m_nReports;
        }
    }
    m = MinutesBetweenDates(MSTATE(sim)->m_patrolDate, MSTATE(sim)->m_patrolTime, date, time);
    if (MSTATE(sim)->m_48 != MSTATE(sim)->m_nPatrolReports && m > 10) {
        if (m > 60) {
            if (on) {
                int id = MSTATE(sim)->m_54 + 0x1065;
                ShowRadioMessage(sim, &MSTATE(sim)->m_logRadio, g_MenuStrings.GetString(CP_RADIO_BDU_REPLY(id, sim)), false, 0, 0);
            }
            MSTATE(sim)->m_48 = MSTATE(sim)->m_nPatrolReports;
        } else if (on && RandomInt(100) <= 5) {
            int id = MSTATE(sim)->m_54 + 0x1065;
            ShowRadioMessage(sim, &MSTATE(sim)->m_logRadio, g_MenuStrings.GetString(CP_RADIO_BDU_REPLY(id, sim)), false, 0, 0);
            MSTATE(sim)->m_48 = MSTATE(sim)->m_nPatrolReports;
        }
    }
}

// FUNCTION: SH3 0x00491be0
//   (one `int id` reused for the three string indices puts them in eax)
void CRadioReports::Report()
{
    CGameSim* sim = g_pSim;
    if (*(int*)((char*)sim->m_7ec + 0x88)) {
        sRefTarget* sky = ((sRefTarget*)sObject::globallist)->FindByName("Sky");
        if (sky) {
            CWeatherCtl* w = (CWeatherCtl*)sky->FindSubObjectByID(0, 0x31e14cee, 0);
            if (w) {
                int wind, sea, clouds, dir;
                float temp;
                char buf[0x800];
                w->m_report.GetReport(&wind, &sea, &clouds, &dir, &temp);
                int id = wind + 0x1004;
                char* sWind = g_MenuStrings.GetString(id);
                id = clouds + 0x1018;
                char* sClouds = g_MenuStrings.GetString(id);
                id = sea + 0x100e;
                char* sSea = g_MenuStrings.GetString(id);
                char* fmt = g_MenuStrings.GetString(0x1020);
                STAB_DO(StabFmt(buf, sizeof(buf), fmt, "sssdd", StabSLen(sSea, sClouds, sWind), sSea, sClouds, sWind, (int)temp, dir)) STAB_ORIG(sprintf(buf, fmt, sSea, sClouds, sWind, (int)temp, dir))   // UI-12
                sim->m_career->PostLogMessage(buf, 1, (CGameSimView*)sim, -1, false, 0);
            }
        }
    }
}

// Mission/MisContacts.cpp: the player's targeting (+0x20 -> +0x1c: the current target).
struct CSubTargeting;
extern CSubTargeting* g_pSubWeapon;                             // 0x5546c4 (MisContacts.cpp)
// Mission/MisFight.h
class CContactSettings {
public:
    int GetSpeedClass(float speed, int category, int unitType); // 0x4c0370
};
extern CContactSettings g_ContactSettings;                      // 0x554aa0 (MisFight.cpp)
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
    STAB_RETV(!g_pOwnContact || !g_pSubWeapon, 0) sUnitContact* t = *(sUnitContact**)(*(char**)((char*)g_pSubWeapon + 0x20) + 0x1c);   // MIS-67: no own contact yet (as the !t path)
    if (!t)
        return 0;
    CEarthCoords* pos = (CEarthCoords*)((char*)t + 0x38);
    bool changed = false;
    int b = (int)BearingTo((CEarthCoords*)((char*)g_pOwnContact + 0x38), g_pOwnContact->m_heading, pos);
    *bearing = b;
    if (!repeat || b != s_lastBearing) {
        changed = true;
        s_lastBearing = b;
    }
    float speed = t->m_speed;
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
    CEarthCoords* own = (CEarthCoords*)((char*)g_pOwnContact + 0x38);
    if (IsBowAspect(pos, &t->m_heading, own, 120.0f))
        *aspect = 1;
    else if (IsSternAspect(pos, &t->m_heading, own, 120.0f))
        *aspect = 2;
    int aspectId = *aspect + 0x348;
    if (!changed)
        return 0;
    *type = 0;
    int typeId = 0x335;
    if (t->m_class >= 100 && t->m_class <= 104) {
        *type = 1;
        typeId = 0x336;
    }
    if (!keepSpeed)
        speedId = g_ContactSettings.GetSpeedClass((float)fabs(t->m_speed), t->m_11c, t->m_class) + 0x1090;
    char* sSpeed = g_MenuStrings.GetString(speedId);
    char* sType = g_MenuStrings.GetString(typeId);
    char* sAspect = g_MenuStrings.GetString(aspectId);
    STAB_DO(StabFmt(out, 0x200, fmt, "sfss", StabSLen(sType, sSpeed, sAspect), sType, (double)s_lastBearing, sSpeed, sAspect)) STAB_ORIG(sprintf(out, fmt, sType, (double)s_lastBearing, sSpeed, sAspect))   // UI-12: out is PlayCrewSound's buf[0x200] (the only caller)
    return out;
}

// FUNCTION: SH3 0x00491f00
//   = ?resize@?$TVector@PAUsUnitContact@@@@QAEXJ@Z (compiler-emitted from code above)

// Mission/MisContacts.cpp and SH3/Pages/PageMuseum.cpp helpers used by AddContact.
struct SUnitSim;
float GetUnitHeading(SUnitSim* u);                              // 0x4b7f20 (Mission/Logging.cpp)
inline bool IsSubmarineClass(int cls) { if (cls >= 100 && cls <= 104) return true; return false; }   // folds with 0x4672e0 (PageMuseum's IsSubmarineType).  SimData's unit type predicates with their bodies visible, as in sh3.exe's TU: AddContact's c->m_class loads are optimizer temps (eax), not rotation picks.  Named as MisEvTrigObj.h's copies (PageMuseum.obj alone defines the *Type names: test_type_helper_fold_groups)
inline bool IsWarshipClass(int cls) { if (cls >= 0 && cls <= 13) return true; return false; }        // folds with 0x467300 (IsSurfaceType)
inline bool IsMerchantClass(int cls) { if (cls >= 200 && cls <= 203) return true; return false; }    // folds with 0x467320 (IsAirType)
inline bool IsLandRR(int cls) { if (cls >= 300 && cls <= 306) return true; return false; }           // folds with 0x467340 (IsLandType)
inline bool IsOrdnanceRR(int cls) { if (cls >= 400 && cls <= 408) return true; return false; }       // folds with 0x467360 (IsOrdnanceType)
char* GetCompassName(float heading);                            // 0x448a50 (SH3/Pages/MenuUtils.cpp)
bool IsEnemySide(int a, int b);                                 // 0x48d6c0 (SH3/Pages/PageNetResults.cpp)
inline bool IsEnemySideI(int a, int b) { return (a == 2 && b == 1) || (a == 1 && b == 2); }   // FITTED: IsEnemySide's test as an inline (SendContactReport 0x492a30 loads c->m_side into ecx before the first compare, as by-value arguments)
// A contact report of the crew (flags 1/2/0x10/0xc: new contact by sight/sound/..., 0x40: radio
// report of an enemy warship to the command).  Called by the contacts manager (MisContacts.cpp).
// FUNCTION: SH3 0x00491f70
//   (the unit type predicates' bodies are visible in this TU; the sound contact's report is written per arm; the
//   radio report is a block with its own date / time: codegen-recipes item 181.  The 0xc branch reloads
//   c->m_class after each call since the predicates are not expanded here; `dist' is a float)
void CRadioReports::AddContact(sUnitContact* c)
{
    char buf[0x1000];
    int v[7];
    STAB_RET(!g_pOwnContact) buf[0] = 0;   // MIS-67: a contact before the first targeting update (the own position is read below)
    CGameSim* sim = GameSim();
    SUnitSim* unit = *(SUnitSim**)((char*)sim->m_career + 0x281830);
    if (!unit) {
        unit = (SUnitSim*)((sRuntimeInstance*)sim->m_7f8)->FindSubObjectByID(0, 0x2dd99997, 0);
        if (!unit)
            return;
    }
    long date, time;
    GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
    CEarthCoords* pos = (CEarthCoords*)((char*)c + 0x38);
    CEarthCoords* own = (CEarthCoords*)((char*)g_pOwnContact + 0x38);
    int bearing = (int)BearingTo(own, GetUnitHeading(unit), pos);
    double dx = own->m_dX - pos->m_dX;
    double dz = own->m_dZ - pos->m_dZ;
    float dy = own->m_fY - pos->m_fY;
    float dist = sqrt(dy * dy + dz * dz + dx * dx);
    int range = 0x323;
    if (dist < 1000.0f)
        range = 0x321;
    else if (dist < 3000.0f)
        range = 0x322;
    if ((c->m_flags & 1) && !(c->m_104 & 1)) {
        if (c->m_11c == 0 || c->m_11c == 3)
            return;
        int cls = c->m_class;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
        if (IsWarshipOrSubClass(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), CP_RADIO_SMOKE_FMT(SIMSTR(0x32a), 0x32a), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, CP_RADIO_SMOKE_FMT(SIMSTR(0x32a), 0x32a), bearing, SIMSTR(range)))   // UI-12
            v[0] = 1;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_career->PostLogMessage(buf, 5, (CGameSimView*)sim, 0, true, v);
        } else if (IsLandRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x32b), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, SIMSTR(0x32b), bearing, SIMSTR(range)))   // UI-12
            v[0] = 0;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_career->PostLogMessage(buf, 5, (CGameSimView*)sim, 0, true, v);
        } else if (IsMerchantClass(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x32c), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, SIMSTR(0x32c), bearing, SIMSTR(range)))   // UI-12
            sim->m_career->PostLogMessage(buf, 5, (CGameSimView*)sim, -1, false, 0);
        } else if (IsOrdnanceRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x32d), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, SIMSTR(0x32d), bearing, SIMSTR(range)))   // UI-12
            sim->m_career->PostLogMessage(buf, 5, (CGameSimView*)sim, -1, false, 0);
        }
        return;
    }
    if ((c->m_flags & 2) && !(c->m_104 & 2)) {
        if (c->m_11c == 0 || c->m_11c == 3)
            return;
        int cls = c->m_class;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
        if (IsWarshipOrSubClass(cls)) {            // the same report for both kinds, written per arm like the visual
            STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x32e), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, SIMSTR(0x32e), bearing, SIMSTR(range)))   // UI-12; contact above (c2 merges the arms after colouring;
            v[0] = 0;                              // the second copy's uses of `range' put it ahead of `pos')
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_career->PostLogMessage(buf, 3, (CGameSimView*)sim, 0, true, v);
        } else if (IsLandRR(cls)) {
            STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x32e), "ds", StabSLen(SIMSTR(range)), bearing, SIMSTR(range))) STAB_ORIG(sprintf(buf, SIMSTR(0x32e), bearing, SIMSTR(range)))   // UI-12
            v[0] = 0;
            v[1] = 0;
            v[2] = bearing;
            v[3] = range - 0x321;
            sim->m_career->PostLogMessage(buf, 3, (CGameSimView*)sim, 0, true, v);
        }
        return;
    }
    if ((c->m_flags & 0x10) && !(c->m_104 & 0x10)) {
        if (c->m_11c == 0 || c->m_11c == 3)
            return;
        STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x331), "", 0)) STAB_ORIG(sprintf(buf, SIMSTR(0x331)))   // UI-12
        sim->m_career->PostLogMessage(buf, 3, (CGameSimView*)sim, -1, false, 0);
        return;
    }
    if ((c->m_flags & 0xc) && !(c->m_104 & 0xc)) {
        if (c->m_11c == 0 || c->m_11c == 3)
            return;
        v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1;
        if (!IsWarshipOrSubClass(c->m_class) && !IsMerchantClass(c->m_class))
            return;
        int type = 0;
        if (IsWarshipClass(c->m_class) || IsMerchantClass(c->m_class))
            type = 1;
        else if (IsSubmarineClass(c->m_class))
            type = 2;
        int speed = g_ContactSettings.GetSpeedClass((float)fabs(c->m_speed), c->m_11c, c->m_class);
        int aspect = 0;
        CEarthCoords* op = (CEarthCoords*)((char*)g_pOwnContact + 0x38);
        if (IsBowAspect(pos, &c->m_heading, op, 120.0f))
            aspect = 1;
        else if (IsSternAspect(pos, &c->m_heading, op, 120.0f))
            aspect = 2;
        if (StabOn()) {   // UI-12
            char* t_ = SIMSTR(type + 0x334);
            char* s_ = SIMSTR(speed + 0x1090);
            char* a_ = SIMSTR(aspect + 0x348);
            char* r_ = SIMSTR(range);
            StabFmt(buf, sizeof(buf), SIMSTR(0x32f), "sssds", StabSLen(t_, s_, a_, r_), t_, s_, a_, bearing, r_);
        } else
        sprintf(buf, SIMSTR(0x32f), SIMSTR(type + 0x334), SIMSTR(speed + 0x1090), SIMSTR(aspect + 0x348),
                bearing, SIMSTR(range));
        v[0] = 0;
        v[1] = type;
        v[2] = aspect;
        v[3] = 0;
        v[4] = bearing;
        v[5] = range - 0x321;
        sim->m_career->PostLogMessage(buf, 4, (CGameSimView*)sim, 1, true, v);
        return;
    }
    if ((c->m_flags & 0x40) && !(c->m_104 & 0x40)) {
        long date, time;   // the radio report's own pair, at the head of its block: live with knots / course / side, so it shares a frame slot with the 0xc branch's temporaries (0x18) and not with them
        if (!AreRadioReportsOn())
            return;
        if (!MSTATE(sim)->m_mission)
            return;
        int cls = c->m_class;
        if (!IsWarshipOrSubClass(cls))
            return;
        if (IsSubmarineClass(cls) && !c->m_10c)
            return;
        int knots = (int)c->m_speed;
        char* course = GetCompassName(STAB_SEL(c->m_heading > -1e7f && c->m_heading < 1e7f ? c->m_heading : 0.0f, c->m_heading));   // GA-14
        char* side = g_MenuStrings.GetString(0x109d);
        int s = c->m_side;
        if (!s) {
            side = g_MenuStrings.GetString(0x109a);
        } else {
            int mine = MSTATE(sim)->m_mission->m_side;
            if (IsEnemySide(mine, s))
                side = g_MenuStrings.GetString(0x109c);
            else if (mine == s)
                side = g_MenuStrings.GetString(0x109b);
        }
        char* kind = 0;
        if (IsWarshipClass(c->m_class)) {
            if (!c->m_10c)
                kind = g_MenuStrings.GetString(0x10a4);
            else
                kind = g_MenuStrings.GetString(0x10a5);
        } else {
            switch (c->m_10c) {
            case 0: kind = g_MenuStrings.GetString(0x109f); break;
            case 1: kind = g_MenuStrings.GetString(0x10a0); break;
            case 2: kind = g_MenuStrings.GetString(0x10a1); break;
            case 3: kind = g_MenuStrings.GetString(0x10a2); break;
            }
        }
        char* where = FormatPosition(((CEarthCoords*)((char*)c + 0x38))->m_dX, ((CEarthCoords*)((char*)c + 0x38))->m_dZ, true);   // through c, not pos (sh3.exe 0x492681: [edi+0x48])
        STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x330), "ssssd", StabSLen(side, kind, where, course), side, kind, where, course, knots)) STAB_ORIG(sprintf(buf, SIMSTR(0x330), side, kind, where, course, knots))   // UI-12
        sim->m_career->PostLogMessage(buf, 3, (CGameSimView*)sim, -1, false, 0);
        STAB_DO(StabFmt(buf, sizeof(buf), SIMSTR(0x1063), "ssssd", StabSLen(side, kind, where, course), side, kind, where, course, knots)) STAB_ORIG(sprintf(buf, SIMSTR(0x1063), side, kind, where, course, knots))   // UI-12

        char header[0x100];
        char text[0x1000];
        GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
        sprintf(header, "%s %s", FormatTime(time), SIMSTR(0x1062));
        STAB_DO(StabFmt(text, sizeof(text), SIMSTR(0x1060), "sss", StabSLen(SIMSTR(0x1061), MSTATE(sim)->m_mission->m_name, buf), SIMSTR(0x1061), MSTATE(sim)->m_mission->m_name, buf)) STAB_ORIG(sprintf(text, SIMSTR(0x1060), SIMSTR(0x1061), MSTATE(sim)->m_mission->m_name, buf))   // UI-12
        MSTATE(sim)->m_logRadio.AddEntry((CLogEntry*)new CLogText(text, header, 3, date, time, 0));
    }
}

// A crew remark in the message box (the sound is chosen from the values by the game info).
// FUNCTION: SH3 0x00492800
//   (cases 6-8 post FormatContactReport's return value, which lets cl cross-jump the call tails;
//   the -1 stores come before `sim` and buf, which puts -1 in edx)
void CRadioReports::PlayCrewSound(int id)
{
    int v[7];
    v[0] = -1; v[1] = -1; v[2] = -1; v[3] = -1; v[4] = -1; v[5] = -1; v[6] = -1;
    CGameSim* sim = g_pSim;
    char buf[0x200] = "";
    char* s;
    switch (id) {
    case 0:
        sim->m_career->PostLogMessage(SIMSTR(0x41d), 2, (CGameSimView*)sim, -1, false, 0);
        break;
    case 1:
        sim->m_career->PostLogMessage(SIMSTR(0x41d), 5, (CGameSimView*)sim, -1, false, 0);
        break;
    case 2:
        sim->m_career->PostLogMessage(SIMSTR(0x11b2), 2, (CGameSimView*)sim, -1, false, 0);
        break;
    case 3:
        sim->m_career->PostLogMessage(SIMSTR(0x11b2), 5, (CGameSimView*)sim, -1, false, 0);
        break;
    case 4:
        sim->m_career->PostLogMessage(SIMSTR(0x1273), 1, (CGameSimView*)sim, -1, false, 0);
        break;
    case 5:
        sim->m_career->PostLogMessage(SIMSTR(0x1331), 4, (CGameSimView*)sim, -1, false, 0);
        break;
    case 6:
        if (s = FormatContactReport(SIMSTR(0x1337), buf, &v[0], &v[1], &v[3], false, true))
            sim->m_career->PostLogMessage(s, 4, (CGameSimView*)sim, 5, true, v);
        break;
    case 7:
        if (s = FormatContactReport(SIMSTR(0x1338), buf, &v[0], &v[3], &v[2], true, false))
            sim->m_career->PostLogMessage(s, 4, (CGameSimView*)sim, 6, true, v);
        break;
    case 8:
        if (s = FormatContactReport(SIMSTR(0x1339), buf, &v[0], &v[1], &v[2], false, false))
            sim->m_career->PostLogMessage(s, 4, (CGameSimView*)sim, -1, false, 0);
        break;
    }
}

// FUNCTION: SH3 0x00492a00
//   = ?push_back@?$TVector@PAUsUnitContact@@@@QAEXABQAUsUnitContact@@@Z (compiler-emitted from code above)

// FUNCTION: SH3 0x00492a30 (tc6 hB: inline side test, per-arm fmt, m_name reload; an early return for an empty
//   list, not an enclosing if: the vector / `p` frame slots and the strcat copy registers, permute.py)
void CRadioReports::SendContactReport(CGameSim* sim)
{
    long date, time;
    GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
    SMissionStateV* ms = (SMissionStateV*)sim->m_7ec;
    if (!ms->m_mission)
        return;
    if (ms->m_nReports && CP_RADIO_TOO_SOON(MinutesBetweenDates(ms->m_lastDate, ms->m_lastTime, date, time)))
        return;
    if (STAB_SEL(!g_pContactsMgr || !g_pOwnContact, !g_pContactsMgr))   // MIS-67: the side filter reads the own contact
        return;
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)((char*)g_pSim + 0x82c));
    TVector<sUnitContact*> contacts;
    for (sUnitContact* c = g_pContactList; c; c = c->m_next) {
        if (c->m_11c == 0 && !c->m_110 && IsWarshipOrSubClass(c->m_class)
            && IsEnemySideI(g_pOwnContact->m_side, c->m_side)
            && CP_RADIO_FRESH((c->m_flags & 1) && now - c->m_time <= 300) && c->m_10c >= 1) {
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
    SMissionV* m = ((SMissionStateV*)sim->m_7ec)->m_mission;
    if (StabOn()) {   // UI-12
        char* pos_ = FormatPosition(m->m_x, m->m_z, true);
        StabFmt(line, sizeof(line), fmt, "ss", StabSLen(m->m_name, pos_), m->m_name, pos_);
    } else
    sprintf(line, fmt, ((SMissionStateV*)sim->m_7ec)->m_mission->m_name, FormatPosition(m->m_x, m->m_z, true));
    strcat(text, "\n");
    strcat(text, line);
    for (int i = 0; i < contacts.size(); i++) {
        sUnitContact* c = contacts[i];
        if (c->m_class >= 0 && c->m_class <= 13)
            { fmt = g_MenuStrings.GetString(0x106b); STAB_DO(StabFmt(line, sizeof(line), fmt, "dd", 0, (int)c->m_speed, (int)c->m_heading)) STAB_ORIG(sprintf(line, fmt, (int)c->m_speed, (int)c->m_heading)) }   // UI-12
        else
            { fmt = g_MenuStrings.GetString(0x106a); STAB_DO(StabFmt(line, sizeof(line), fmt, "dd", 0, CP_RADIO_CONVOY_SPEED((int)c->m_speed), CP_RADIO_CONVOY_COURSE((int)c->m_heading))) STAB_ORIG(sprintf(line, fmt, CP_RADIO_CONVOY_SPEED((int)c->m_speed), CP_RADIO_CONVOY_COURSE((int)c->m_heading))) }   // UI-12

        STAB_DO(if (strlen(text) + strlen(line) + 2 > sizeof(text)) break) strcat(text, "\n");   // UI-29: text[0x2000]; the report keeps the lines that fit
        strcat(text, line);
    }
    CLogText* e = new CLogText(text, header, 2, date, time, 0);
    ((SMissionStateV*)sim->m_7ec)->m_log.AddEntry((CLogEntry*)e);
    ((SMissionStateV*)sim->m_7ec)->m_lastDate = date;
    ((SMissionStateV*)sim->m_7ec)->m_lastTime = time;
    ((SMissionStateV*)sim->m_7ec)->m_nReports++;
    ((SAirStrikeOdds*)sim->m_7ec)->OnContactReported();
    ((SAirStrikeOdds*)sim->m_7ec)->OnRadioMessageSent();
}


