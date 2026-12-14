// gameinfo.cpp -- CGameInfo: careers, patrols, crew, renown, medals, crew messages
// (sh3.exe 0x4db650-0x50039f).  Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.
// ORDINAL PIN (not original source; listed in TU_MAP.md; re/docs/codegen-recipes.md item 11).  cl 13.10 breaks some register ties by the
// creation ordinals (mod 64) of the symbols a function uses: string literals get theirs where
// the TU first mentions them, in-class inline bodies at the end of their class.  __FILE__ is
// mentioned here, before any #include, so QueueMessage 0x4ef9e0 (edx/edi of the final Insert
// call) only depends on the distance from here to the end of CMsgRecord in gameinfo.h; the
// 17 typedef names centre that distance in the matching window (-21..+21 declarations of
// slack for edits of the engine headers or gameinfo_decls.h).  Nothing here is emitted.
inline const char *GameInfoFilePin() { return __FILE__; }
typedef int GiPin0, GiPin1, GiPin2, GiPin3, GiPin4, GiPin5, GiPin6, GiPin7, GiPin8, GiPin9, GiPin10, GiPin11, GiPin12, GiPin13, GiPin14, GiPin15, GiPin16;

#include <stdio.h>
#include <string.h>
#include <io.h>
#include <direct.h>
#include "gameinfo_decls.h"   // (its own declarations, then gameinfo.h)
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP7)
#include "../CommunityPatches/CPStieblerCmd.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_PATROL_READ(endYear, flotilla)
#define CP_DATED_REPORT_25B                 DatedCrewReport
#define CP_FIDO_KIND(kind)
#define CP_FIDO_AFTER_CONTACTS()
#endif
#include "../Stability/Stability.h"      // (before the #line: no __LINE__ below moves)
#include "../Stability/StabFile.h"         // StabCleanSaveLeftovers
#include "../Mission/MisUnitsHelpers.h"   // CMisUnitsConfig (CGameSim::m_units)
STAB_SWITCH(FixSavedCrewReports, 1)        // SIM-208 (agent B3)
STAB_SWITCH(FixDangerStateTest, 0)         // SIM-209 (agent B3)
STAB_SWITCH(FixMessageQueueOverflow, 1)    // SIM-207 (new switch; default 1, user 2026-11-27)
STAB_SWITCH(FixCrewReportTimeout, 1)       // A3-G2-12
STAB_SWITCH(FixPlayerRankEvolution, 1)     // A3-G2-04
STAB_SWITCH(FixMedalExperienceSum, 0)      // A3-G2-03 (user decision: default 0)
STAB_SWITCH(FixProfileScanKeepsRank, 1)    // A3-G2-18
STAB_SWITCH(FixTorpedoHitMorale, 1)        // A3-G1-17
STAB_SWITCH(FixNewCareerCancel, 1)         // A3-G1-03 part (b) (the switch of PageCareerNew.cpp)
STAB_SWITCH(FixPortTorpedoLoadout, 0)      // A3-G1-39 (changes the career file: default 0; the switch of PageTorpedo.cpp)
STAB_SWITCH(FixCareerStatusText, 1)        // CAREER-STATUS (the WarOver key read in Init; the line is PageCareerHist.cpp)

// A3-G1-39 (B, FixPortTorpedoLoadout): the torpedo loadout arranged in port is kept in the career record as one more
// key of the section [CAREER nnn] of the current patrol in Careers_0.cfg:
//   PortTorpedoLoadout=1,<renown>,<boat type>,<version>,<6 slot counts>,<39 slot types>     or     PortTorpedoLoadout=0
// ("1" is the form's number; "0" = no arrangement).  Written by SaveCareerSection for the working file
// (flag 0) and the current patrol only, read by LoadCareer; the page side is in SH3/Pages/PageTorpedo.cpp.
// <renown> (rounded) ties the key to the record it was written with: a game without the switch, or the original
// game, keeps the key when it rewrites the section but does not update it; when the renown then differs (anything
// was bought or earned) the stale arrangement is not taken.  No other key and no other file changes.
#define STAB_PORT_N 47                      // as PageTorpedo.cpp: type, version, 6 counts, 39 slot types
int  StabPortLoadoutGet(int patrol, int *out);              // PageTorpedo.cpp
void StabPortLoadoutLoaded(int patrol, const int *vals);
void StabPortLoadoutReset();
static int StabPortRenown(float r)
{
    if (!(r > -1.0e9f && r < 1.0e9f))
        return 0;
    return (int)(r >= 0 ? r + 0.5f : r - 0.5f);
}
// Reads "1,<renown>,<47 values>"; 1 when the text has exactly that form and the renown is the record's (+-1)
static int StabPortParse(const char *s, int renown, int *out)
{
    int vals[STAB_PORT_N + 2], n = 0;
    for (;;) {
        int neg = 0, v = 0, digits = 0;
        while (*s == ' ' || *s == '\t')
            s++;
        if (*s == '-') {
            neg = 1;
            s++;
        }
        while (*s >= '0' && *s <= '9') {
            if (v > 100000000)
                return 0;
            v = v * 10 + (*s++ - '0');
            digits++;
        }
        if (!digits || n >= STAB_PORT_N + 2)
            return 0;
        vals[n++] = neg ? -v : v;
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
            s++;
        if (*s != ',')
            break;
        s++;
    }
    if (*s || n != STAB_PORT_N + 2 || vals[0] != 1 || vals[1] - renown > 1 || renown - vals[1] > 1)
        return 0;
    for (n = 0; n < STAB_PORT_N; n++)
        out[n] = vals[n + 2];
    return 1;
}
// A3-G1-17: the hit counter (m_1feaa0) a loaded save brought in.  The barracks page keeps its own "hits at the last
// morale update" (CPageBarracks::m_2624), which is neither saved nor reset, so with a non-zero morale gain per hit
// every load would pay the save's hits again.  With the fix on GetValue1feaa0 counts from the load.
static int s_stabHitBase = 0;
#line 18
extern const float g_gi52dea4 = -1000.0f;   // FITTED (fableL19): the object's plain .rdata is one -1000.0f at 0x52dea4 that no code reads, in front of CMsgRecord's vftable 0x52dea8 (as ContactSettings.obj's 0x52a758 and four more objects': MisContacts.h's kContactUnknown, a named header constant whose uses fold); external linkage keeps it emitted
// sh3.exe globals of other TUs used below
extern char g_reportIdx[200];       // 0x566898  crew report -> message slot (-1: none; CheckTorpedoReports)
extern int  g_startHour;            // 0x5f5fc0
extern int  g_startMinute;          // 0x5f5fc4
extern bool  g_voiceCommand;        // 0x541c58
extern bool  g_loadingMovie;        // 0x541c59
extern bool  g_Music;               // 0x541c5a
extern bool  g_dynamicShadows;      // 0x541c5b
extern bool  g_FullScreen;          // 0x541c5c
extern bool  g_Synchronized;        // 0x541c5d
extern bool  g_EventCamera;         // 0x541c5e
extern bool  g_TextureResHigh;      // 0x541c64
extern float g_ParticleDensity;     // 0x541c68
extern int   g_playerPatrols;       // 0x5f5f94
extern int   g_playerShipsSunk;     // 0x5f5f98
extern int   g_playerTonnage;       // 0x5f5f9c
extern int   g_playerTorpedoes;     // 0x5f5fa0
extern float g_renownAcademy;       // 0x5f5fb0
extern int   g_subVersion;          // 0x5f6040
extern char  g_subName[];           // 0x5f6044
extern bool  g_subEmblem;           // 0x5f6050
extern int   g_subEmblemIdx;        // 0x5f6054
extern float g_gaugeRecord[];       // 0x5fd830  last value of each gauge
extern float g_gaugeRecord2[];      // 0x5fd860
extern float g_lastHull;            // 0x566a28
#include "../SH3/CrewData.h"       // SSlotPos
extern SSlotPos g_crewSlotPos[4][12];           // 0x5fd6b0
extern SSlotPos g_crewSlotPosDefault[4][12];    // 0x541ad8
extern int  g_gameMode;            // 0x5fd914  0..7: career / single mission / museum / custom
extern char g_LastMission[];        // 0x5fce08
extern char g_customMission[];      // 0x5fd208
extern int  g_startYear;            // 0x5f5fb4
extern int  g_startMonth;           // 0x5f5fb8
extern int  g_startDay;             // 0x5f5fbc
extern int g_crewConfigIdx;         // 0x541c60
#define g_daysAtBase (*(int *)&g_5f5fc8)   // 0x5f5fc8  days in base after the patrol (ini NbDaysInBase): the first member of g_5f5fc8 (the block at the end of the file; declared in gameinfo_decls.h)
struct SCompCrew
{
    int crew[15];
    int count;
};

// .bss: the configuration files gameinfo works on (19 dynamic initializers 0x51b6e0..,
// the annotations above each one: its `_$E` initializer and atexit destructor thunk;
// atexit destructors 0x51cce0..).
// .bss layout = reverse of cl's end-of-TU scope-table walk (re/docs/cl-data-order.md);
// the suffixes were chosen with re/tools/clorder.py solve so that the layout follows
// the definition order, as in the original.
extern int g_nbCareer;              // 0x5fd920  number of careers (defined behind the module's data at the end of the file)

// FUNCTION: SH3 0x0051b6e0
// FUNCTION: SH3 0x0051cce0
CIniFile g_crewIni_a;                 // 0x5fd928
// FUNCTION: SH3 0x0051b700
// FUNCTION: SH3 0x0051ccf0
CIniFile g_crewCfgIni_8;              // 0x5fda58
// FUNCTION: SH3 0x0051b720
// FUNCTION: SH3 0x0051cd00
CIniFile g_submarineIni_a;              // 0x5fdb88
// FUNCTION: SH3 0x0051b740
// FUNCTION: SH3 0x0051cd10
CIniFile g_careerIni_e;              // 0x5fdcb8
// FUNCTION: SH3 0x0051b760
// FUNCTION: SH3 0x0051cd20
CIniFile g_patrolsIni;              // 0x5fdde8  <player>\Patrols.cfg
// FUNCTION: SH3 0x0051b780
// FUNCTION: SH3 0x0051cd30
CIniFile g_subIni_8;              // 0x5fdf18
// FUNCTION: SH3 0x0051b7a0
// FUNCTION: SH3 0x0051cd40
CIniFile g_careersIni;              // 0x5fe048  <player>\Careers.cfg
// FUNCTION: SH3 0x0051b7c0
// FUNCTION: SH3 0x0051cd50
CIniFile g_careers0Ini_0j;              // 0x5fe178
// FUNCTION: SH3 0x0051b7e0
// FUNCTION: SH3 0x0051cd60
CIniFile g_academyIni_s;              // 0x5fe2a8
// FUNCTION: SH3 0x0051b800
// FUNCTION: SH3 0x0051cd70
CIniFile g_basicIni_ey;              // 0x5fe3d8
// FUNCTION: SH3 0x0051b820
// FUNCTION: SH3 0x0051cd80
CIniFile g_spareIni;              // 0x5fe508
// FUNCTION: SH3 0x0051b840
// FUNCTION: SH3 0x0051cd90
CIniFile g_msgIniCH;                // 0x5fe638  data\cfg\Message_CH.cfg
// FUNCTION: SH3 0x0051b860
// FUNCTION: SH3 0x0051cda0
CIniFile g_msgIniNA_o;                // 0x5fe768
// FUNCTION: SH3 0x0051b880
// FUNCTION: SH3 0x0051cdb0
CIniFile g_msgIniWA_2;                // 0x5fe898
// FUNCTION: SH3 0x0051b8a0
// FUNCTION: SH3 0x0051cdc0
CIniFile g_msgIniWE_7;                // 0x5fe9c8
// FUNCTION: SH3 0x0051b8c0
// FUNCTION: SH3 0x0051cdd0
CIniFile g_msgIniSO;                // 0x5feaf8
// FUNCTION: SH3 0x0051b8e0
// FUNCTION: SH3 0x0051cde0
CIniFile g_msgIniRA_g;                // 0x5fec28
// FUNCTION: SH3 0x0051b900
// FUNCTION: SH3 0x0051cdf0
CIniFile g_playerSubIni_7;              // 0x5fed58
// FUNCTION: SH3 0x0051b920
// FUNCTION: SH3 0x0051ce00
CIniFile g_flotillaIni_8;              // 0x5fee88
// ---- career folder helpers (they scan the current directory, which the callers set)

// Counts the career files (Careers_0.cfg) of the current directory.
// FUNCTION: SH3 0x004db680
void CountCareerFiles(int *count)
{
    _finddata_t fd;
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && strstr(fd.name, "Careers_0.cfg"))
            (*count)++;
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// True if the current directory holds a Careers.cfg.
// FUNCTION: SH3 0x004db730
bool HasCareersFile()
{
    _finddata_t fd;
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return false;
    }
    do {
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && strstr(fd.name, "Careers.cfg"))
            return true;
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    return false;
}
// ISaveLoad: writes the pending crew messages of the 6 categories next to a save game as <file>\<name>.hlm/.nav/.wea/.rad/.son/.wat (this object and m_pMsg are posted to the messenger around it).
// FUNCTION: SH3 0x004db7f0
int CGameInfo::InstantSave(IMessenger *messenger, char const *const file, char const *const name)
{
    messenger->Post(this, 0, 0);
    char ext[6][5] = { ".hlm", ".nav", ".wea", ".rad", ".son", ".wat" };
    char path[1024];
    // A3-FIX-01 (A): the six lists belong to the save set (StabFile.h): written as <file>.sh3tmp, which the commit
    // in Multiplayer.act's CPageModeC::Load (the only caller) puts in place with the rest of the save or not at all
    // (written in place, a refused or failed save left the new lists next to the old .sav).  A list without an
    // active message writes nothing, as before, and the old file of that name stays.  Off: the original.
    bool stabTmp = StabSaveSetUsesTmp(file, name) != 0;
    for (int i = 0; i < 6; i++) {
        sprintf(path, stabTmp ? "%s\\%s%s" STAB_TMP_SUFFIX : "%s\\%s%s", file, name, ext[i]);
        m_msgLists[i].Save(path, i);
    }
    messenger->Post(m_pMsg, 0, 0);
    return 1;
}
// IBaseObject: CGameInfo exposes ISaveLoad (save games) and IMessage (network/message object).
// FUNCTION: SH3 0x004db910
void *CGameInfo::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == IID_ISAVELOAD)
        return static_cast<ISaveLoad *>(this);
    if (iid == IID_IMESSAGE)
        return static_cast<IMessage *>(this);
    return 0;
}
// The companion message object only exposes IMessage.
// FUNCTION: SH3 0x004db940
void *CGameInfoMsg::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == IID_IMESSAGE)
        return static_cast<IMessage *>(this);
    return 0;
}
// Returns both network ids (this object's and its message object's) to the default id manager.
// FUNCTION: SH3 0x004db960
void CGameInfo::ReleaseIDs()
{
    MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
    m_id.SetNil();
    MsgNet::GetDefaultIDManager()->ReleaseID(m_pMsg->m_id);
    m_pMsg->m_id.SetNil();
}
// Deletes the idx-th pending message (out-of-range indices are ignored; ~sAutoList unlinks the node).
// FUNCTION: SH3 0x004db9b0
inline void CMsgList::RemoveAt(int idx)
{
    if (idx < m_count && m_count) {
        sAutoList *p = m_head;
        int i = 0;
        for (; i < idx && p; i++)
            p = p->next;
        if (i == idx && p) {
            delete p;
            m_count--;
        }
    }
}
// Deletes every pending message of the list, last first.
// FUNCTION: SH3 0x004dba00
void CMsgList::RemoveAll()
{
    if (m_count) {
        for (int i = m_count - 1; i >= 0; i--)
            RemoveAt(i);
    }
}

// Defined here, after RemoveAll (not in the class body): ~CGameInfo inlines it and is
// compiled in place (0x4e4460, before Load) only when this body is already compiled.
inline CMsgList::~CMsgList()
{
    RemoveAll();
    STAB_DO(while (m_head) delete m_head)   // SIM-207 (category A part): the nodes Insert's double decrement hid from m_count (~sAutoList unlinks)
}

// Message idx of the list, or 0; drops it when it has timed out.
// FUNCTION: SH3 0x004dba50
CMsgRecord *CMsgList::GetActive(CGameSim *sim, int idx)
{
    if (idx >= m_count || !m_count)
        return 0;
    CMsgRecord *p = m_head;
    int i = 0;
    for (; i < idx && p; i++)
        p = (CMsgRecord *)p->next;
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (i != idx)
        return 0;
    // A3-G2-12 (B, FixCrewReportTimeout): the age was a difference of two HHMM numbers and ignored the date: a
    // report queued at hh:45 with Timeout 20 expired at (hh+1):00 (55 > 20), one queued before midnight never
    // (negative).  Fixed: real minutes between (m_date, m_time) and now.  A record without a usable date (0 in an
    // old message file) keeps the original test.
    if (STAB_FIX(FixCrewReportTimeout) && p->m_date > 0 && p->m_time >= 0 && p->m_time < 2400) {
        if ((float)MinutesBetweenDates(p->m_date, p->m_time, date, time) <= p->m_timeout)
            return p;
    } else
    if ((float)(time - p->m_time) <= p->m_timeout)
        return p;
    RemoveAt(i);
    return 0;
}
// Writes the still-active messages of category cat as [Msg%d] sections to file (only if one exists; note: every pass asks GetActive for index 0, as the original does).
// FUNCTION: SH3 0x004dbae0
void CMsgList::Save(const char *file, int cat)
{
    CIniFile ini;
    ini.Empty();
    bool any = false;
    char sec[28];
    char key[28];
    // SIM-208 (B, FixSavedCrewReports): the original asks for message 0 in every pass (the first report is written
    // once per queued report and the others are lost) and numbers the sections by the pass (a timed-out head
    // leaves Msg0 out, and Load stops at the first gap).  The fix walks the list, steps on only past a kept
    // message (GetActive drops a timed-out one at idx and the next moves up) and numbers the sections 0, 1, 2...
    // The file's form is unchanged.
    bool fix = STAB_FIX(FixSavedCrewReports);
    int out = 0;
    for (int i = 0; i < g_pGame->m_sim->m_gameInfo->m_msgLists[cat].m_count; i++) {
        CMsgList &list = g_pGame->m_sim->m_gameInfo->m_msgLists[cat];
        int before = list.m_count;
        CMsgRecord *rec = list.GetActive(g_pGame->m_sim, fix ? i : 0);
        if (fix && !rec && list.m_count < before)
            i--;   // dropped: the next message is at i now
        if (rec) {
            any = true;
            sprintf(sec, "Msg%d", fix ? out++ : i);
            ini.SetPrivateProfileInt(sec, "MsgId", rec->m_id, 0);
            ini.SetPrivateProfileFloat(sec, "Priority", rec->m_priority, 0);
            ini.SetPrivateProfileFloat(sec, "Timeout", rec->m_timeout, 0);
            ini.SetPrivateProfileInt(sec, "NbParam", rec->m_nParams, 0);
            for (int p = 0; p < rec->m_nParams; p++) {
                sprintf(key, "Param%d", p);
                ini.SetPrivateProfileInt(sec, key, rec->m_param[p], 0);
                sprintf(key, "Val%d", p);
                ini.SetPrivateProfileInt(sec, key, rec->m_val[p], 0);
                for (int k = 0; k < rec->m_param[p]; k++) {
                    sprintf(key, "MsgOgg%d%d", p, k);
                    ini.SetPrivateProfileString(sec, key, rec->m_ogg[p][k], 0);
                }
            }
            ini.SetPrivateProfileInt(sec, "CrtDate", rec->m_date, 0);
            ini.SetPrivateProfileInt(sec, "CrtTime", rec->m_time, 0);
        }
    }
    if (any)
        ini.SaveFileAs(file);
}
// Reads the 100 message templates [Msg0..Msg99] of category cat (0 CH helm, 1 NA navigation, 2 WE weapons, 3 RA radio, 4 SO sonar, 5 WA watch) from data\cfg\Message_XX.cfg.
// FUNCTION: SH3 0x004dbd70
void CGameInfo::LoadMessageTemplates(int cat)
{
    CIniFile *ini = 0;
    switch (cat) {
    case 0: g_msgIniCH.CreateIniData("data\\cfg\\Message_CH.cfg"); ini = &g_msgIniCH; break;
    case 1: g_msgIniNA_o.CreateIniData("data\\cfg\\Message_NA.cfg"); ini = &g_msgIniNA_o; break;
    case 2: g_msgIniWE_7.CreateIniData("data\\cfg\\Message_WE.cfg"); ini = &g_msgIniWE_7; break;
    case 3: g_msgIniRA_g.CreateIniData("data\\cfg\\Message_RA.cfg"); ini = &g_msgIniRA_g; break;
    case 4: g_msgIniSO.CreateIniData("data\\cfg\\Message_SO.cfg"); ini = &g_msgIniSO; break;
    case 5: g_msgIniWA_2.CreateIniData("data\\cfg\\Message_WA.cfg"); ini = &g_msgIniWA_2; break;
    }
    char sec[28];
    char key[36];
    for (int i = 0; i < 100; i++) {
        CMsgRecord *rec = &m_msgTemplates[cat][i];
        sprintf(sec, "Msg%d", i);
        rec->m_id = ini->GetPrivateProfileInt(sec, "MsgId", -1);
        rec->m_priority = ini->GetPrivateProfileFloat(sec, "Priority", 100.0f);
        rec->m_timeout = ini->GetPrivateProfileFloat(sec, "Timeout", 0);
        rec->m_nParams = 0;
        for (int p = 0; p < 7; p++) {
            sprintf(key, "Param%d", p);
            rec->m_param[p] = ini->GetPrivateProfileInt(sec, key, 0); STAB_DO(if (rec->m_param[p] > 7) rec->m_param[p] = 7)   // SIM-210: m_ogg[p][7]
            if (rec->m_param[p])
                rec->m_nParams++;
            rec->m_val[p] = 0;
            char (*ogg)[0x3c] = rec->m_ogg[p];
            for (int k = 0; k < rec->m_param[p]; k++) {
                sprintf(key, "MsgOgg%d%d", p, k);
                ini->GetPrivateProfileString(sec, key, "We_have_to_surface_sir", ogg[k], 0x3b);
            }
        }
    }
}
// (padding: keeps the EngAlloc __LINE__ values of the original)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
// Crew head models (defined below): fills one SHeadSet from the data/Crew/Head folders.
void LoadCrewHeads(SHeadSet *set, bool officer);
// Constructor: allocates the per-career patrol and career tables, reads the configuration (Init) and resets the front-end state.
// FUNCTION: SH3 0x004fdda0
CGameInfo::CGameInfo(void *owner, bool bStatic) : CMessage(bStatic)
{
    char path[1024];
    int i, j;

    m_pMsg = new(__FILE__, __LINE__) CGameInfoMsg(this, true);
    LoadCrewHeads(&m_headSets[0], true);
    LoadCrewHeads(&m_headSets[1], false);
    m_1d9cec = true;
    m_curPatrol = 0;
    g_MainCfg.GetPrivateProfileString("PLAYER", "Name", "", g_PlayerName, 0x31);

    // Patrols.cfg of the current player
    // (<user path>\data\cfg\Careers\<player>\; [INIT] Size = patrol slots per career, 75 for a new
    // player).  111 careers are allocated, each with that many SPatrol / SCareer records.
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
    g_patrolsIni.CreateIniData(path);
    if (g_patrolsIni.FileExist(path)) {
        m_nPatrols = g_patrolsIni.GetPrivateProfileInt("INIT", "Size", 0); STAB_DO(if (m_nPatrols <= 0) m_nPatrols = 75)   // SIM-201/SH3A-23: Size missing or 0
    } else      // braced: STAB_DO is an `if`, an unbraced else bound to it (SIM-201 correction 2026-11-30)
        m_nPatrols = 75;
    for (i = 0; i < 111; i++) {
        m_patrols[i] = new(__FILE__, __LINE__) SPatrol[m_nPatrols];
        for (j = 0; j < m_nPatrols; j++)
            ResetPatrol(i, j);
    }
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
    g_careersIni.CreateIniData(path);
    if (g_careersIni.FileExist(path)) {
        m_nCareerSlots = g_careersIni.GetPrivateProfileInt("INIT", "Size", 0); STAB_DO(if (m_nCareerSlots <= 0) m_nCareerSlots = 75)   // SIM-201/SH3A-23: Size missing or 0
    } else      // braced, as above (SIM-201)
        m_nCareerSlots = 75; STAB_DO(if (m_nCareerSlots < m_nPatrols) m_nCareerSlots = m_nPatrols)   // SH3A-23 (both branches): career records are indexed by patrol
    for (i = 0; i < 111; i++) {
        m_careers[i] = new(__FILE__, __LINE__) SCareer[m_nCareerSlots];
        for (j = 0; j < m_nCareerSlots; j++)
            ResetCareerRecord(i, j);
    }
    // Init reads the static configuration (main cfg, basic.cfg, Flotilla.cfg, ...).
    g_nbCareer = 0;
    m_curCareer = 0;
    m_flotillaIdx = -1;
    m_yearIdx = -1;
    m_1d9e40 = 0;
    m_patrolArea[0] = 0;
    Init();
    // Patrol counters; m_sim is the owner (the game sim view); listens to the game event source.
    for (i = 0; i < 7; i++)
        m_medalsInPatrol[i] = 0;
    m_assignQual = false;
    m_promotions = 0;
    m_sim = (CGameSim *)owner;
    m_1da364 = false;
    m_1da368 = GetLibrary(0x2ab52f64);
    m_1da360 = 0;
    m_281834 = 0;
    strcpy(m_e0[0], "NULL");
    strcpy(m_e0[1], "NULL");

    sRuntimeInstance *ctl = m_sim->subObjects->FindByID(0, 0x36261551, 0);
    if (ctl) {
        IHitListeners *src = (IHitListeners *)ctl->Message(0x95bc8d4, 0, 0);
        if (src)
            src->Register(this);
    }

    m_1fea58 = 0;
    m_bSilentRunning = false;
    for (i = 0; i < 11; i++) {
        m_030[i] = 0;
        m_074[i] = 0;
    }
    // Crew report id -> message template slot (-1: the report has no queued message).
    char reports[200] = {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1,  6,  7, -1, -1, -1,  3,  4,  0,
         2, -1, -1, -1,  5,  8, -1, -1, -1, -1,  1,  9, 10, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1,
    };
    memcpy(g_reportIdx, reports, sizeof(reports));
    // No flotilla / year / base chosen yet, no guns, upgrades or torpedo tube loads (-1).
    m_1fea7c = 0;
    m_1fea68 = 0;
    for (i = 0; i < 11; i++) {
        m_flags1da43c[i] = false;
        m_flags1da43c[i + 11] = false;
    }
    m_usedHeads[0].m_n = 0;
    m_usedHeads[1].m_n = 0;
    m_flotillaIdx = -1;
    m_yearIdx = -1;
    m_startLocation = -1;
    for (i = 0; i < 10; i++) {
        m_flotList[i] = -1;
        m_guns[i] = -1;
        m_upgrades[i] = -1;
        m_foreTube[i] = -1;
    }
    m_coningTower = -1;
    m_savedBoatType = -1;
    m_upgrades[10] = -1;
    m_upgrades[11] = -1;
    m_1d9ec0 = -1;
    m_1d9ec4 = -1;
    for (i = 0; i < 7; i++)
        m_tubeCounts[i] = 0;
    for (i = 0; i < 2; i++) {
        m_aftTubes[i] = -1;
        m_foreResExtra[i] = -1;
        m_aftResIntern[i] = -1;
    }
    for (i = 0; i < 4; i++)
        m_aftResExtern[i] = -1;
    for (i = 0; i < 17; i++)
        m_foreResIntern[i] = -1;
    for (i = 0; i < 8; i++)
        m_foreResExtern[i] = -1;
    m_examIdx = -1;
}

// ===================================================================== the large functions


// Writes the [PATROL %03d] section of patrol idx of the career into ini (Patrols.cfg or
// a copy of it) and saves the file.  Saving a patrol into Patrols.cfg makes its end
// date the start date of the next patrol (unless keepStartDate).
// FUNCTION: SH3 0x004dbfa0
void CGameInfo::SavePatrolsSection(int idx, int career, CIniFile *ini, bool keepStartDate)
{
    char section[36];
    char key[50];
    int i, j, k, l, m, n;
    ini->SetPrivateProfileInt("INIT", "Patrols", m_curPatrol, 0);
    ini->SetPrivateProfileInt("INIT", "Size", m_nPatrols, 0);
    sprintf(section, "PATROL %03d", idx);
    ini->SetPrivateProfileInt(section, "PatrolNumber", m_patrols[career][idx].m_patrolNumber, 0);
    ini->SetPrivateProfileInt(section, "StartYear", m_patrols[career][idx].m_startYear, 0);
    ini->SetPrivateProfileInt(section, "StartMonth", m_patrols[career][idx].m_startMonth, 0);
    ini->SetPrivateProfileInt(section, "StartDay", m_patrols[career][idx].m_startDay, 0);
    ini->SetPrivateProfileInt(section, "StartHour", m_patrols[career][idx].m_startHour, 0);
    ini->SetPrivateProfileInt(section, "StartMin", m_patrols[career][idx].m_startMin, 0);
    ini->SetPrivateProfileInt(section, "EndYear", m_patrols[career][idx].m_endYear, 0);
    ini->SetPrivateProfileInt(section, "EndMonth", m_patrols[career][idx].m_endMonth, 0);
    ini->SetPrivateProfileInt(section, "EndDay", m_patrols[career][idx].m_endDay, 0);
    ini->SetPrivateProfileInt(section, "EndHour", m_patrols[career][idx].m_endHour, 0);
    ini->SetPrivateProfileInt(section, "EndMin", m_patrols[career][idx].m_endMin, 0);
    ini->SetPrivateProfileInt(section, "RealYear", m_patrols[career][idx].m_realYear, 0);
    ini->SetPrivateProfileInt(section, "RealMonth", m_patrols[career][idx].m_realMonth, 0);
    ini->SetPrivateProfileInt(section, "RealDay", m_patrols[career][idx].m_realDay, 0);
    ini->SetPrivateProfileInt(section, "RealHour", m_patrols[career][idx].m_realHour, 0);
    ini->SetPrivateProfileInt(section, "RealMin", m_patrols[career][idx].m_realMin, 0);
    ini->SetPrivateProfileInt(section, "StartLocation", m_patrols[career][idx].m_startLocation, 0);
    ini->SetPrivateProfileInt(section, "EndLocation", m_patrols[career][idx].m_endLocation, 0);
    ini->SetPrivateProfileInt(section, "SubType", m_patrols[career][idx].m_subType, 0);
    ini->SetPrivateProfileInt(section, "SubVersion", m_patrols[career][idx].m_subVersion, 0);
    ini->SetPrivateProfileString(section, "SubName", m_patrols[career][idx].m_subName, 0);
    ini->SetPrivateProfileString(section, "PatrolArea", m_patrols[career][idx].m_patrolArea, 0);
    if (ini == &g_patrolsIni && !keepStartDate) {
        g_startYear = m_patrols[career][idx].m_endYear;
        g_startMonth = m_patrols[career][idx].m_endMonth;
        g_startDay = m_patrols[career][idx].m_endDay;
        g_startHour = m_patrols[career][idx].m_endHour;
        g_startMinute = m_patrols[career][idx].m_endMin;
    }
    ini->SetPrivateProfileFloat(section, "TonnageSunk", m_patrols[career][idx].m_tonnage, 0);
    ini->SetPrivateProfileFloat(section, "MerchantTonnageSunk", m_patrols[career][idx].m_merchantTonnageSunk, 0);
    ini->SetPrivateProfileFloat(section, "WarshipTonnageSunk", m_patrols[career][idx].m_warshipTonnageSunk, 0);
    ini->SetPrivateProfileInt(section, "ShipsSunkNb", m_patrols[career][idx].m_kills, 0);
    ini->SetPrivateProfileInt(section, "WarShipsSunkNb", m_patrols[career][idx].m_warShipsSunkNb, 0);

    int warSunk[14] = {
        m_patrols[career][idx].m_088[0], m_patrols[career][idx].m_088[1],
        m_patrols[career][idx].m_088[2], m_patrols[career][idx].m_088[3],
        m_patrols[career][idx].m_088[4], m_patrols[career][idx].m_088[5],
        m_patrols[career][idx].m_088[6], m_patrols[career][idx].m_088[7],
        m_patrols[career][idx].m_088[8], m_patrols[career][idx].m_088[9],
        m_patrols[career][idx].m_088[10], m_patrols[career][idx].m_088[11],
        m_patrols[career][idx].m_088[12], m_patrols[career][idx].m_088[13]
    };
    char warKeys[14][50] = {
        "PatrolCraftSunkNb", "CorvetteSunkNb", "FrigateSunkNb", "DestroyerEscortSunkNb",
        "DestroyerSunkNb", "MineSweeperSunkNb", "LightCruiserSunkNb", "HeavyCruiserSunkNb",
        "EscortCarrierSunkNb", "AircraftCarrierSunkNb", "BattleCruiserSunkNb", "BattleShipSunkNb",
        "MineLayingShipSunkNb", "AuxiliaryCruiserSunkNb"
    };
    for (i = 0; i < 14; i++) {
        ini->SetPrivateProfileInt(section, warKeys[i], warSunk[i], 0);
        for (j = 0; j < STAB_SEL(StabClamp(warSunk[i], 0, 20), warSunk[i]); j++) {   // SIM-214: [14][20] lists
            sprintf(key, "WarShipsSide%d_%d", i, j);
            ini->SetPrivateProfileInt(section, key, m_patrols[career][idx].m_0c0[i][j], 0);
            sprintf(key, "ClassNameWarShips%d_%d", i, j);
            ini->SetPrivateProfileString(section, key, m_patrols[career][idx].m_classNameWarShips[i][j], 0);
        }
    }

    ini->SetPrivateProfileInt(section, "MerchantShipsSunkNb", m_patrols[career][idx].m_merchantShipsSunkNb, 0);
    char merchantKeys[4][50] = { "SupplyShipNb", "FuelTankerNb", "CargoShipNb", "TroopTransportNb" };
    for (k = 0; k < 4; k++) {
        ini->SetPrivateProfileInt(section, merchantKeys[k], m_patrols[career][idx].m_289c[k], 0);
        for (l = 0; l < STAB_SEL(StabClamp(m_patrols[career][idx].m_289c[k], 0, 20), m_patrols[career][idx].m_289c[k]); l++) {   // SIM-214
            sprintf(key, "MerchantShipsSide%d_%d", k, l);
            ini->SetPrivateProfileInt(section, key, m_patrols[career][idx].m_merchantShipsSide[k][l], 0);
            sprintf(key, "ClassNameMerchant%d_%d", k, l);
            ini->SetPrivateProfileString(section, key, m_patrols[career][idx].m_classNameMerchant[k][l], 0);
        }
    }

    ini->SetPrivateProfileInt(section, "PlanesDownNb", m_patrols[career][idx].m_5f00[0], 0);
    char aircraftKeys[7][50] = {
        "FighterAircraftNb", "BomberAircraftNb", "DiveBomberAircraftNb", "TorpedoBomberAircraftNb",
        "ScoutAircraftNb", "HelicopterNb", "AirENVIRONMENTALNb"
    };
    for (m = 0; m < 7; m++) {
        ini->SetPrivateProfileInt(section, aircraftKeys[m], m_patrols[career][idx].m_334c[m], 0);
        for (n = 0; n < STAB_SEL(StabClamp(m_patrols[career][idx].m_334c[m], 0, 20), m_patrols[career][idx].m_334c[m]); n++) {   // SIM-214
            sprintf(key, "AircraftSide%d_%d", m, n);
            ini->SetPrivateProfileInt(section, key, m_patrols[career][idx].m_aircraftSide[m][n], 0);
            sprintf(key, "ClassNameAircraft%d_%d", m, n);
            ini->SetPrivateProfileString(section, key, m_patrols[career][idx].m_classNameAircraft[m][n], 0);
        }
    }

    ini->SetPrivateProfileYesNo(section, "CompletedPatrol", m_patrols[career][idx].m_2898, 0);
    ini->SetPrivateProfileYesNo(section, "PatrolGridObjCompleted", m_patrols[career][idx].m_patrolGridObjCompleted, 0);
    ini->SetPrivateProfileYesNo(section, "ReachGridObjCompleted", m_patrols[career][idx].m_reachGridObjCompleted, 0);
    ini->SetPrivateProfileInt(section, "OffDead", m_patrols[career][idx].m_5f00[1], 0);
    ini->SetPrivateProfileInt(section, "PODead", m_patrols[career][idx].m_5f00[2], 0);
    ini->SetPrivateProfileInt(section, "SeamenDead", m_patrols[career][idx].m_5f00[3], 0);
    ini->SetPrivateProfileInt(section, "OffWounded", m_patrols[career][idx].m_5f00[4], 0);
    ini->SetPrivateProfileInt(section, "POWounded", m_patrols[career][idx].m_5f00[5], 0);
    ini->SetPrivateProfileInt(section, "SeamenWounded", m_patrols[career][idx].m_5f00[6], 0);
    ini->SetPrivateProfileInt(section, "NbMedalsWounded", m_patrols[career][idx].m_5f1c[6], 0);
    ini->SetPrivateProfileInt(section, "NbMedalsUboat", m_patrols[career][idx].m_5f1c[5], 0);
    ini->SetPrivateProfileInt(section, "NbMedalsFront", m_patrols[career][idx].m_5f1c[4], 0);
    ini->SetPrivateProfileInt(section, "NbMedalsKnights", m_patrols[career][idx].m_5f1c[3], 0);
    ini->SetPrivateProfileInt(section, "NbMedalsGerman", m_patrols[career][idx].m_5f1c[2], 0);
    ini->SetPrivateProfileInt(section, "NbMedals1stCross", m_patrols[career][idx].m_5f1c[1], 0);
    ini->SetPrivateProfileInt(section, "NbMedals2ndCross", m_patrols[career][idx].m_5f1c[0], 0);
    ini->SetPrivateProfileInt(section, "PromotionsNb", m_patrols[career][idx].m_5f38, 0);
    ini->SetPrivateProfileYesNo(section, "AssignQual", m_patrols[career][idx].m_5f40, 0);
    ini->SetPrivateProfileInt(section, "Flotilla", m_patrols[career][idx].m_flotilla, 0);
    ini->SetPrivateProfileInt(section, "NbDaysInBase", m_patrols[career][idx].m_6dd4, 0);
    ini->SetPrivateProfileFloat(section, "HullIntegrity", m_patrols[career][idx].m_5f44, 0);
    ini->SetPrivateProfileFloat(section, "DeltaRenown", m_patrols[career][idx].m_renown, 0);
    ini->SetPrivateProfileInt(section, "NbSaves", m_patrols[career][idx].m_nSaves, 0);
    ini->SetPrivateProfileYesNo(section, "ChangedRank", m_patrols[career][idx].m_6dd0, 0);
    unsigned short cwd[130] = { 0 };    // (sic: zeroed as 130 words, unused)
    GetCurrentDirectoryA(260, (char *)cwd);
    ini->SaveFile(true);
}

// Deletes the files of a folder, then the folder.
// FUNCTION: SH3 0x004dd8e0
void CGameInfo::DeleteFolder(const char *dir)
{
    char path[260];
    _finddata_t fd;
    sprintf(path, "%s\\*", dir);
    long h = _findfirst(path, &fd);
    if (h != -1) {
        do {
            if (fd.name[0] != '.') {
                sprintf(path, "%s\\%s", dir, fd.name);
                remove(path);
            }
        } while (_findnext(h, &fd) == 0);
        _findclose(h);
        RemoveDirectoryA(dir);
    }
}

// Keys of the boat equipment in a [CAREER %03d] section of Careers.cfg, in the order
// of g_gaugeRecord2[] and SCareer::m_equipment[].
#define CAREER_EQUIPMENT_KEYS \
    "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna", "Hydrophone", \
    "LRRadio", "Radar", "MainPump", "FuelTank", "StarboardDieselEngine", "PortDieselEngine", \
    "StarboardElectricEngine", "PortElectricEngine", "Compressor", "BowTorpedoTubes", \
    "BowDivePlanes", "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes", \
    "RudderFort", "RudderStarboard", "PropellerFort", "PropellerStarboard", "DeckGun", "Snorkel", \
    "FlakGun1", "FlakGun2", "FlakGun3", "ActiveSonar", "StarboardCreepElectricEngine", \
    "PortCreepElectricEngine", "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4", \
    "BowTorpedoTubes2", "BowTorpedoTubes3", "BowTorpedoTubes4", "BowTorpedoTubes5", \
    "BowTorpedoTubes6", "RadarWarningReceiver", "Sonar", "Decoy_Launcher", "Hydrophones_Receivers"
#define N_CAREER_EQUIPMENT 44

// Reads the boat equipment keys of the [CAREER %03d] section of the current patrol into
// g_gaugeRecord2.
// FUNCTION: SH3 0x004dd990
void CGameInfo::LoadCareerEquipment()
{
    char section[36];
    sprintf(section, "CAREER %03d", m_curPatrol - 1);
    char keys[N_CAREER_EQUIPMENT][50] = { CAREER_EQUIPMENT_KEYS };
    for (int i = 0; i < N_CAREER_EQUIPMENT; i++)
        g_gaugeRecord2[i] = g_careersIni.GetPrivateProfileFloat(section, keys[i], 0.0f);
}

// Writes g_gaugeRecord2 as the boat equipment keys of the [CAREER idx] section and clears
// the equipment of career record [career][idx].
// FUNCTION: SH3 0x004deba0
void CGameInfo::SaveCareerEquipment(int career, int idx)
{
    char section[36];
    sprintf(section, "CAREER %03d", idx);
    char keys[N_CAREER_EQUIPMENT][50] = { CAREER_EQUIPMENT_KEYS };
    for (int i = 0; i < N_CAREER_EQUIPMENT; i++) {
        m_careers[career][idx].m_equipment[i] = 0.0f;
        g_careersIni.SetPrivateProfileFloat(section, keys[i], g_gaugeRecord2[i], 0);
    }
}
// Sanity check of a career / slot index pair: an "Engine Message" box names the function fn.
// FUNCTION: SH3 0x004dfdf0
void CGameInfo::CheckIndex(int player_idx, int idx, const char *fn)
{
    char msg[100];
    if (player_idx < 0) {
        sprintf(msg, "player_idx < 0 in %s", fn);
        MessageBoxA(0, msg, "Engine Message", 0);
    }
    if (idx < 0) {
        sprintf(msg, "idx < 0 in %s", fn);
        MessageBoxA(0, msg, "Engine Message", 0);
    }
}
// Clears patrol record [career][idx]: no dates, no boat (-1), nothing sunk, hull 100, no renown.
// FUNCTION: SH3 0x004dfe60
void CGameInfo::ResetPatrol(int career, int idx)
{
    CheckIndex(career, idx, "ResetPatrol");
    m_patrols[career][idx].m_000[0] = 0;
    m_patrols[career][idx].m_000[1] = 0;
    m_patrols[career][idx].m_000[2] = 0;
    m_patrols[career][idx].m_000[3] = 0;
    m_patrols[career][idx].m_000[4] = 0;
    m_patrols[career][idx].m_000[5] = 0;
    m_patrols[career][idx].m_000[6] = 0;
    m_patrols[career][idx].m_000[7] = 0;
    m_patrols[career][idx].m_000[8] = 0;
    m_patrols[career][idx].m_000[9] = 0;
    m_patrols[career][idx].m_000[10] = 0;
    m_patrols[career][idx].m_000[11] = 0;
    m_patrols[career][idx].m_000[12] = 0;
    m_patrols[career][idx].m_000[13] = 0;
    m_patrols[career][idx].m_000[14] = 0;
    m_patrols[career][idx].m_000[15] = 0;
    m_patrols[career][idx].m_000[16] = 0;
    m_patrols[career][idx].m_000[17] = 0;
    m_patrols[career][idx].m_subType = -1;
    m_patrols[career][idx].m_subVersion = -1;
    m_patrols[career][idx].m_subName[0] = 0;
    m_patrols[career][idx].m_patrolArea[0] = 0;
    m_patrols[career][idx].m_070[0] = 0;
    m_patrols[career][idx].m_070[1] = 0;
    m_patrols[career][idx].m_070[2] = 0;
    m_patrols[career][idx].m_070[3] = 0;
    m_patrols[career][idx].m_070[4] = 0;
    m_patrols[career][idx].m_070[5] = 0;
    m_patrols[career][idx].m_5f00[0] = 0;
    m_patrols[career][idx].m_5f00[1] = 0;
    m_patrols[career][idx].m_5f00[2] = 0;
    m_patrols[career][idx].m_5f00[3] = 0;
    m_patrols[career][idx].m_flotilla = 0;
    m_patrols[career][idx].m_5f00[4] = 0;
    m_patrols[career][idx].m_5f00[5] = 0;
    m_patrols[career][idx].m_5f00[6] = 0;
    int i, j;
    for (i = 0; i < 7; i++)
        m_patrols[career][idx].m_5f1c[i] = 0;
    m_patrols[career][idx].m_5f38 = 0;
    m_patrols[career][idx].m_5f40 = 0;
    m_patrols[career][idx].m_nSaves = -1;
    m_patrols[career][idx].m_6dd4 = 0;
    m_patrols[career][idx].m_088[0] = 0;
    m_patrols[career][idx].m_088[1] = 0;
    m_patrols[career][idx].m_088[2] = 0;
    m_patrols[career][idx].m_088[3] = 0;
    m_patrols[career][idx].m_088[4] = 0;
    m_patrols[career][idx].m_088[5] = 0;
    m_patrols[career][idx].m_088[6] = 0;
    m_patrols[career][idx].m_088[7] = 0;
    m_patrols[career][idx].m_088[8] = 0;
    m_patrols[career][idx].m_088[9] = 0;
    m_patrols[career][idx].m_088[10] = 0;
    m_patrols[career][idx].m_088[11] = 0;
    m_patrols[career][idx].m_088[12] = 0;
    m_patrols[career][idx].m_088[13] = 0;
    for (i = 0; i < 14; i++)
        for (j = 0; j < 20; j++)
            m_patrols[career][idx].m_0c0[i][j] = -100;
    for (i = 0; i < 4; i++)
        m_patrols[career][idx].m_289c[i] = 0;
    for (i = 0; i < 7; i++)
        m_patrols[career][idx].m_334c[i] = 0;
    m_patrols[career][idx].m_nSaves = 0;
    m_patrols[career][idx].m_5f44 = 100.0f;
    m_patrols[career][idx].m_renown = 0;
    m_patrols[career][idx].m_6dd0 = 0;
}

// Loads the naval academy exam results of the current player.
// FUNCTION: SH3 0x004e02c0
void CGameInfo::LoadAcademyResults()
{
    char key[28];
    char path[1024];
    sprintf(path, "%s\\data\\cfg\\NavalAcademy.log", GetUserPath());
    g_academyIni_s.Destroy();
    g_academyIni_s.CreateIniData(path);
    for (int i = 0; i < 5; i++) {
        sprintf(key, "Exam%d", i);
        g_examPassed[i] = g_academyIni_s.GetPrivateProfileBool("PLAYER", key, false);
        sprintf(key, "Result%d", i);
        g_AcademyResults[i] = g_academyIni_s.GetPrivateProfileFloat("PLAYER", key, -1.0f);
    }
}
// Writes <user path>\data\cfg\NavalAcademy.log (player name, rank, Exam%d passed, Result%d); makes sure the player's career folder exists first.
// FUNCTION: SH3 0x004e0380
void CGameInfo::SaveAcademyResults()
{
    char key[28];
    unsigned short cwd[130] = { 0 };    // (sic: zeroed as 130 words)
    char dir[1024];
    char path[1024];
    GetCurrentDirectoryA(260, (char *)cwd);
    sprintf(dir, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), g_PlayerName);
    if (chdir(dir) == -1) {
        mkdir(dir);
        chdir(dir);
    }
    chdir((char *)cwd);
    sprintf(path, "%s\\data\\cfg\\NavalAcademy.log", GetUserPath());
    g_academyIni_s.Destroy();
    g_academyIni_s.CreateIniData(path);
    g_academyIni_s.SetPrivateProfileString("PLAYER", "Name", g_PlayerName, 0);
    g_academyIni_s.SetPrivateProfileInt("PLAYER", "Rank", g_PlayerRank, 0);
    for (int i = 0; i < 5; i++) {
        sprintf(key, "Exam%d", i);
        g_academyIni_s.SetPrivateProfileBool("PLAYER", key, g_examPassed[i], 0);
        sprintf(key, "Result%d", i);
        g_academyIni_s.SetPrivateProfileFloat("PLAYER", key, g_AcademyResults[i], 0);
    }
    g_academyIni_s.SaveFile(false);
}

// U-boat aces (g_basicIni_ey, opened by Init on data\cfg\UboatAces.cfg despite its name): per [ITEM%d] a name and NbVal dated tonnage values.
// FUNCTION: SH3 0x004e0510
void CGameInfo::LoadAces()
{
    char sec[28];
    char key[28];
    m_nAces = g_basicIni_ey.GetPrivateProfileInt("INIT", "Nb", 0); STAB_DO(if (m_nAces > 40) m_nAces = 40)   // SIM-210: m_aceName[40]
    for (int i = 0; i < m_nAces; i++) {
        sprintf(sec, "ITEM%d", i);
        g_basicIni_ey.GetPrivateProfileString(sec, "Name", "", m_aceName[i], 0xff);
        m_aceNbVal[i] = g_basicIni_ey.GetPrivateProfileInt(sec, "NbVal", 0); STAB_DO(if (m_aceNbVal[i] > 100) m_aceNbVal[i] = 100)   // SIM-210: m_aceDate[40][100]
        for (int j = 0; j < m_aceNbVal[i]; j++) {
            sprintf(key, "Date%d", j);
            m_aceDate[i][j] = g_basicIni_ey.GetPrivateProfileInt(sec, key, 0);
            sprintf(key, "Month%d", j);
            m_aceMonth[i][j] = g_basicIni_ey.GetPrivateProfileInt(sec, key, 0);
            sprintf(key, "Day%d", j);
            m_aceDay[i][j] = g_basicIni_ey.GetPrivateProfileInt(sec, key, 0);
            sprintf(key, "Tonnage%d", j);
            m_aceTonnage[i][j] = g_basicIni_ey.GetPrivateProfileFloat(sec, key, 0);
        }
    }
}
// Index of the career being played (in the m_patrols / m_careers tables).
// FUNCTION: SH3 0x004e06d0
int CGameInfo::GetCurrentCareer()
{
    return m_curCareer;
}

// Index of the earliest (date, time) pair of the patrol's events; consumes it (dates are
// YYYYMMDD, times HHMM; 29990101 / 2400 mark a used entry).
// FUNCTION: SH3 0x004e06e0
int CGameInfo::PopEarliest(int career, int idx, long *dates, long *times)
{
    int best = m_patrols[career][idx].m_nSaves;
    long bestDate = 29990101;
    long bestTime = 2400;
    int n = best;
    for (int i = 0; i < n; i++) {
        if (bestDate > dates[i] || (bestDate == dates[i] && bestTime > times[i])) {
            bestTime = times[i];
            bestDate = dates[i];
            best = i;
        }
    }
    if (bestDate != 29990101) {
        dates[best] = 29990101;
        times[best] = 2400;
    }
    return best;
}
// Reads the CREW_MEMBER_%d sections of a crew file into the crew records (the same
// keys as LoadCrewConfig, without the grade counts).
// FUNCTION: SH3 0x004e0770
void CGameInfo::LoadCrewFile(int, const char *file)
{
    char sec[52];
    char key[52];
    char flagKey[20];
    g_crewIni_a.Destroy();
    g_crewIni_a.CreateIniData(file);
    for (int i = 0; i < 121; i++) {
        int k;
        sprintf(sec, "CREW_MEMBER_%d", i);
        g_crewIni_a.GetPrivateProfileString(sec, "Name", "", g_crew[i].name, 49);
        g_crew[i].m_index = g_crewIni_a.GetPrivateProfileInt(sec, "Index", 0);
        g_crew[i].id = g_crewIni_a.GetPrivateProfileInt(sec, "NrComp", -1);
        g_crew[i].m_type = g_crewIni_a.GetPrivateProfileInt(sec, "Type", 0);
        g_crew[i].m_grade = g_crewIni_a.GetPrivateProfileInt(sec, "Grad", 0); STAB_DO(if (i != 1) g_crew[i].m_grade = StabClamp(g_crew[i].m_grade, 0, 8))   // SH3A-46/SH3A-13: Grad indexes the 9-entry crew tables; record 1 keeps its value as in the original (H.sie stores the BdU tonnage there, GROUNDWORK.md 2.5; SAVE_COMPAT_REVIEW.md)
        g_crew[i].m_renown = g_crewIni_a.GetPrivateProfileFloat(sec, "Renown", 0);
        g_crew[i].m_patrols = g_crewIni_a.GetPrivateProfileInt(sec, "Patrols", 0);
        g_crew[i].m_4c = false;
        g_crew[i].m_ac = false;
        g_crew[i].m_morale = g_crewIni_a.GetPrivateProfileFloat(sec, "Morale", 0);
        g_crew[i].m_fatigue = g_crewIni_a.GetPrivateProfileFloat(sec, "Fatigue", 0);
        g_crew[i].m_healthStatus = g_crewIni_a.GetPrivateProfileInt(sec, "HealthStatus", 0);
        g_crew[i].m_wasWounded = g_crewIni_a.GetPrivateProfileYesNo(sec, "WasWounded", false);
        g_crew[i].m_hitPoints = g_crewIni_a.GetPrivateProfileFloat(sec, "HitPoints", 0);
        g_crew[i].m_exp = g_crewIni_a.GetPrivateProfileFloat(sec, "Experience", 0);
        g_crew[i].m_rank = g_crewIni_a.GetPrivateProfileInt(sec, "Rank", 0);
        g_crew[i].m_nQual = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "NrQual", 0), 0, 3), g_crewIni_a.GetPrivateProfileInt(sec, "NrQual", 0));   // GW-LoadCrewFile: crew-file values bounded
        for (k = 0; k < g_crew[i].m_nQual; k++) {
            if (g_crew[i].m_type) {
                sprintf(key, "Qualification%d", k);
                g_crew[i].m_qual[k] = g_crewIni_a.GetPrivateProfileInt(sec, key, 0);
            }
        }
        if (g_crew[i].m_type == 2)
            g_crew[i].m_special = g_crewIni_a.GetPrivateProfileInt(sec, "SpecialAbility", -1);
        for (k = 0; k < 9; k++) {
            sprintf(key, "MedalsInx%d", k);
            g_crew[i].m_medalIdx[k] = g_crewIni_a.GetPrivateProfileInt(sec, key, -1);
        }
        if (g_crew[i].m_grade >= 6) {
            g_crew[i].m_head = g_crewIni_a.GetPrivateProfileInt(sec, "HeadIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_head >= (unsigned)StabClamp(m_headSets[0].m_nNations, 0, 20), g_crew[i].m_head > m_headSets[0].m_nNations - 1))
                g_crew[i].m_head = STAB_SEL(StabWrap(g_crew[i].m_head, StabClamp(m_headSets[0].m_nNations, 0, 20)), g_crew[i].m_head % m_headSets[0].m_nNations);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_headTga = g_crewIni_a.GetPrivateProfileInt(sec, "HeadTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_headTga >= (unsigned)m_headSets[0].m_nHeadTga[g_crew[i].m_head], g_crew[i].m_headTga > m_headSets[0].m_nHeadTga[g_crew[i].m_head] - 1))
                g_crew[i].m_headTga = STAB_SEL(StabWrap(g_crew[i].m_headTga, m_headSets[0].m_nHeadTga[g_crew[i].m_head]), g_crew[i].m_headTga % m_headSets[0].m_nHeadTga[g_crew[i].m_head]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_body = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0), 0, 1), g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0));   // GW-LoadCrewFile: crew-file values bounded
            if (g_crew[i].m_body == 0)
                g_crew[i].m_headTga = 0;
            g_crew[i].m_bodyTga = g_crewIni_a.GetPrivateProfileInt(sec, "BodyTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_bodyTga >= (unsigned)m_headSets[0].m_nTga[g_crew[i].m_body], g_crew[i].m_bodyTga > m_headSets[0].m_nTga[g_crew[i].m_body] - 1))
                g_crew[i].m_bodyTga = STAB_SEL(StabWrap(g_crew[i].m_bodyTga, m_headSets[0].m_nTga[g_crew[i].m_body]), g_crew[i].m_bodyTga % m_headSets[0].m_nTga[g_crew[i].m_body]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_hasHelmet = g_crewIni_a.GetPrivateProfileYesNo(sec, "HasHelmet", false);
            g_crew[i].m_helmet = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetIdx", 0);
            g_crew[i].m_helmetTga = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetTgaIdx", 0);
        } else {
            g_crew[i].m_head = g_crewIni_a.GetPrivateProfileInt(sec, "HeadIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_head >= (unsigned)StabClamp(m_headSets[1].m_nNations, 0, 20), g_crew[i].m_head > m_headSets[1].m_nNations - 1))
                g_crew[i].m_head = STAB_SEL(StabWrap(g_crew[i].m_head, StabClamp(m_headSets[1].m_nNations, 0, 20)), g_crew[i].m_head % m_headSets[1].m_nNations);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_headTga = g_crewIni_a.GetPrivateProfileInt(sec, "HeadTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_headTga >= (unsigned)m_headSets[1].m_nHeadTga[g_crew[i].m_head], g_crew[i].m_headTga > m_headSets[1].m_nHeadTga[g_crew[i].m_head] - 1))
                g_crew[i].m_headTga = STAB_SEL(StabWrap(g_crew[i].m_headTga, m_headSets[1].m_nHeadTga[g_crew[i].m_head]), g_crew[i].m_headTga % m_headSets[1].m_nHeadTga[g_crew[i].m_head]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_body = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0), 0, 1), g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0));   // GW-LoadCrewFile: crew-file values bounded
            if (g_crew[i].m_body == 0)
                g_crew[i].m_headTga = 0;
            g_crew[i].m_bodyTga = g_crewIni_a.GetPrivateProfileInt(sec, "BodyTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_bodyTga >= (unsigned)m_headSets[1].m_nTga[g_crew[i].m_body], g_crew[i].m_bodyTga > m_headSets[1].m_nTga[g_crew[i].m_body] - 1))
                g_crew[i].m_bodyTga = STAB_SEL(StabWrap(g_crew[i].m_bodyTga, m_headSets[1].m_nTga[g_crew[i].m_body]), g_crew[i].m_bodyTga % m_headSets[1].m_nTga[g_crew[i].m_body]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_hasHelmet = g_crewIni_a.GetPrivateProfileYesNo(sec, "HasHelmet", false);
            g_crew[i].m_helmet = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetIdx", 0);
            g_crew[i].m_helmetTga = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetTgaIdx", 0);
        }
        g_crew[i].m_voice = g_crewIni_a.GetPrivateProfileInt(sec, "VoiceIdx", 0);
        g_crew[i].m_prom = g_crewIni_a.GetPrivateProfileYesNo(sec, "Prom", false);
        for (k = 0; k < 9; k++) {
            sprintf(flagKey, "Medal%d", k);
            g_crew[i].m_medal[k] = g_crewIni_a.GetPrivateProfileYesNo(sec, flagKey, false);
            sprintf(flagKey, "Qual%d", k);
            g_crew[i].m_qualFlag[k] = g_crewIni_a.GetPrivateProfileYesNo(sec, flagKey, false);
        }
    }
}

// Writes the 121 crew records as CREW_MEMBER_%d sections to a crew file.
// FUNCTION: SH3 0x004e0cc0
void CGameInfo::SaveCrewFile(int, const char *file)
{
    char sec[52];
    char key[52];
    char flagKey[20];
    g_crewIni_a.Destroy();
    g_crewIni_a.CreateIniData(file);
    for (int i = 0; i < 121; i++) {
        int k;
        sprintf(sec, "CREW_MEMBER_%d", i);
        g_crewIni_a.SetPrivateProfileString(sec, "Name", g_crew[i].name, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Index", g_crew[i].m_index, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "NrComp", g_crew[i].id, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Type", g_crew[i].m_type, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Grad", g_crew[i].m_grade, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Renown", g_crew[i].m_renown, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Patrols", g_crew[i].m_patrols, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Morale", g_crew[i].m_morale, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Fatigue", g_crew[i].m_fatigue, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HealthStatus", g_crew[i].m_healthStatus, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "WasWounded", g_crew[i].m_wasWounded, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "HitPoints", g_crew[i].m_hitPoints, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Experience", g_crew[i].m_exp, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Rank", g_crew[i].m_rank, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "NrQual", g_crew[i].m_nQual, 0);
        for (k = 0; k < g_crew[i].m_nQual; k++) {
            if (g_crew[i].m_type) {
                sprintf(key, "Qualification%d", k);
                g_crewIni_a.SetPrivateProfileInt(sec, key, g_crew[i].m_qual[k], 0);
            }
        }
        if (g_crew[i].m_type == 2)
            g_crewIni_a.SetPrivateProfileInt(sec, "SpecialAbility", g_crew[i].m_special, 0);
        for (k = 0; k < 9; k++) {
            sprintf(key, "MedalsInx%d", k);
            g_crewIni_a.SetPrivateProfileInt(sec, key, g_crew[i].m_medalIdx[k], 0);
        }
        g_crewIni_a.SetPrivateProfileInt(sec, "HeadIdx", g_crew[i].m_head, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HeadTgaIdx", g_crew[i].m_headTga, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "BodyIdx", g_crew[i].m_body, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "BodyTgaIdx", g_crew[i].m_bodyTga, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "HasHelmet", g_crew[i].m_hasHelmet, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HelmetIdx", g_crew[i].m_helmet, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HelmetTgaIdx", g_crew[i].m_helmetTga, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "VoiceIdx", g_crew[i].m_voice, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "Prom", g_crew[i].m_prom, 0);
        for (k = 0; k < 9; k++) {
            sprintf(flagKey, "Medal%d", k);
            g_crewIni_a.SetPrivateProfileYesNo(sec, flagKey, g_crew[i].m_medal[k], 0);
            sprintf(flagKey, "Qual%d", k);
            g_crewIni_a.SetPrivateProfileYesNo(sec, flagKey, g_crew[i].m_qualFlag[k], 0);
        }
    }
    g_crewIni_a.SaveFile(false);
}
// Start-of-patrol reset: report flags, hull memory (200 = unknown), gauge memories, crew slot positions.
// FUNCTION: SH3 0x004e10e0 (fableX7: FITTED + pinned, see the m_reported fill; was STUB 99 B: m_reported's zero in ecx, not the shared eax = `cur:544:eax`)
void CGameInfo::ResetPatrolState()
{
    m_281830 = 0;
    m_1d9cf7 = false;
    m_1fea64 = false;
    g_lastHull = 200.0f;
    memset(g_gaugeRecord, 0, 8 * sizeof(float));   // item 17: sh3.exe's `xor eax,eax` + eight eax stores,
    int i;                                         // the same eax then feeds the rep stosd below
    memset(g_gaugeRecord2, 0, 0x2c * sizeof(float));
    m_hull = 200.0f;
    m_1fea6c = 0;
    m_1fea78 = 0;
    m_1fea60 = 0;
    m_1da35c = false;
    m_1fea70 = 0;
    m_1feaa0 = 0; s_stabHitBase = 0;   // A3-G1-17
    m_1fea84 = 0;
    m_1fea88 = 0;
    m_1fea8c = false;
    m_1fead5 = false;
    m_1fea94 = false;
    m_1fea80 = 0;
    m_1feab4 = false;
    m_1feab5 = false;
    m_1feac4 = 0;
    m_bTorpedoFired = false;
    m_bLaunchRequest = false;
    m_1feac8 = false;
    m_1feac9 = false;
    m_1fea98 = 0;
    m_1fea9c = 0;
    m_1feac0 = 0;
    m_1fea90 = 0;
    m_1feaca = false;
    m_1feaa4 = 0;
    m_1feaa8 = 0;
    m_1feaac = 0;
    m_1feab0 = 0;
    m_1fead0 = false;
    m_1fead1 = false;
    m_1fead2 = false;
    m_1fead3 = false;
    m_1fead4 = false;
    m_1feacb = false;
    m_1feacd = false;
    m_1feacc = false;
    m_1feacf = false;
    m_1feace = false;
    bool none[6]; memset(none, 0, sizeof(none));   // FITTED (pinned, codegen-recipes item 190): m_reported's zero must be a colourer variable (a local cleared by memset, unknown to
    *(int *)&m_reported[0] = *(int *)&none[0]; *(short *)&m_reported[4] = *(short *)&none[4];   // the optimizer), not a rotation temp; was `for (i = 0; i < 6; i++) m_reported[i] = false;`
    for (i = 0; i < 4; i++)
        for (int j = 0; j < 12; j++) {
            g_crewSlotPos[i][j].x = g_crewSlotPosDefault[i][j].x;
            g_crewSlotPos[i][j].y = g_crewSlotPosDefault[i][j].y;
        }
    m_bSilentRunning = false;
}

// Writes the settings and the player record to the main configuration file.
// FUNCTION: SH3 0x004e1270
void SavePlayerSettings()
{
    g_MainCfg.SetPrivateProfileYesNo("SETTINGS", "LoadingMovie", g_loadingMovie, 0);
    g_MainCfg.SetPrivateProfileYesNo("SETTINGS", "VoiceCommand", g_voiceCommand, 0);
    g_MainCfg.SetPrivateProfileYesNo("SOUND", "Music", g_Music, 0);
    g_MainCfg.SetPrivateProfileYesNo("SETTINGS", "EventCamera", g_EventCamera, 0);
    g_MainCfg.SetPrivateProfileYesNo("VIDEO", "DynamicShadows", g_dynamicShadows, 0);
    g_MainCfg.SetPrivateProfileYesNo("VIDEO", "FullScreen", g_FullScreen, 0);
    g_MainCfg.SetPrivateProfileYesNo("VIDEO", "Synchronized", g_Synchronized, 0);
    g_MainCfg.SetPrivateProfileFloat("VIDEO", "ParticleDensity", g_ParticleDensity, 0);
    g_MainCfg.SetPrivateProfileYesNo("VIDEO", "TextureResolutionHigh", g_TextureResHigh, 0);
    g_MainCfg.SetPrivateProfileString("PLAYER", "Name", g_PlayerName, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "Rank", g_PlayerRank, 0);
    g_MainCfg.SetPrivateProfileFloat("PLAYER", "Experience", g_playerExperience, 0);
    g_MainCfg.SetPrivateProfileFloat("PLAYER", "Renown", g_PlayerRenown, 0);
    g_MainCfg.SetPrivateProfileFloat("PLAYER", "RenownNavalAcademy", g_renownAcademy, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "NrOff", g_nOfficers, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "Patrols", g_playerPatrols, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "ShipsSunk", g_playerShipsSunk, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "TorpedoesFired", g_playerTorpedoes, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "TotalTonnage", g_playerTonnage, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "SubmarineType", g_CampaignMode, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "SubmarineVersion", g_subVersion, 0);
    g_MainCfg.SetPrivateProfileString("PLAYER", "SubmarineName", g_subName, 0);
    g_MainCfg.SetPrivateProfileYesNo("PLAYER", "SubmarineEmblem", g_subEmblem, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "SubmarineEmblemIdx", g_subEmblemIdx, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "NrPettyOff", g_nPettyOfficers, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "NrSeamen", g_nSeamen, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "CurrentYear", g_startYear, 0);
    g_MainCfg.SetPrivateProfileString("PLAYER", "LastMission", g_LastMission, 0);
    g_MainCfg.SetPrivateProfileInt("PLAYER", "Careers", g_nbCareer, 0);
    g_MainCfg.SetPrivateProfileInt("SETTINGS", "TextsLanguage", GetLanguage(0), 0);
    g_MainCfg.SetPrivateProfileInt("SETTINGS", "VoicesLanguage", GetLanguage(1), 0);
    g_MainCfg.SetPrivateProfileInt("SETTINGS", "KeybLanguage", GetLanguage(2), 0);
    g_MainCfg.SaveFile(false);
}

// Same as CGameInfo::SaveCrewFile, as a free function (crew templates).
// FUNCTION: SH3 0x004e15f0
void SaveCrewTemplate(const char *file)
{
    char sec[52];
    char key[52];
    char flagKey[20];
    g_crewIni_a.Destroy();
    g_crewIni_a.CreateIniData(file);
    for (int i = 0; i < 121; i++) {
        int k;
        sprintf(sec, "CREW_MEMBER_%d", i);
        g_crewIni_a.SetPrivateProfileString(sec, "Name", g_crew[i].name, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Index", g_crew[i].m_index, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "NrComp", g_crew[i].id, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Type", g_crew[i].m_type, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Grad", g_crew[i].m_grade, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Renown", g_crew[i].m_renown, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Patrols", g_crew[i].m_patrols, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Morale", g_crew[i].m_morale, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Fatigue", g_crew[i].m_fatigue, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HealthStatus", g_crew[i].m_healthStatus, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "WasWounded", g_crew[i].m_wasWounded, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "HitPoints", g_crew[i].m_hitPoints, 0);
        g_crewIni_a.SetPrivateProfileFloat(sec, "Experience", g_crew[i].m_exp, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "Rank", g_crew[i].m_rank, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "NrQual", g_crew[i].m_nQual, 0);
        for (k = 0; k < g_crew[i].m_nQual; k++) {
            if (g_crew[i].m_type) {
                sprintf(key, "Qualification%d", k);
                g_crewIni_a.SetPrivateProfileInt(sec, key, g_crew[i].m_qual[k], 0);
            }
        }
        if (g_crew[i].m_type == 2)
            g_crewIni_a.SetPrivateProfileInt(sec, "SpecialAbility", g_crew[i].m_special, 0);
        for (k = 0; k < 9; k++) {
            sprintf(key, "MedalsInx%d", k);
            g_crewIni_a.SetPrivateProfileInt(sec, key, g_crew[i].m_medalIdx[k], 0);
        }
        g_crewIni_a.SetPrivateProfileInt(sec, "HeadIdx", g_crew[i].m_head, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HeadTgaIdx", g_crew[i].m_headTga, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "BodyIdx", g_crew[i].m_body, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "BodyTgaIdx", g_crew[i].m_bodyTga, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "HasHelmet", g_crew[i].m_hasHelmet, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HelmetIdx", g_crew[i].m_helmet, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "HelmetTgaIdx", g_crew[i].m_helmetTga, 0);
        g_crewIni_a.SetPrivateProfileInt(sec, "VoiceIdx", g_crew[i].m_voice, 0);
        g_crewIni_a.SetPrivateProfileYesNo(sec, "Prom", g_crew[i].m_prom, 0);
        for (k = 0; k < 9; k++) {
            sprintf(flagKey, "Medal%d", k);
            g_crewIni_a.SetPrivateProfileYesNo(sec, flagKey, g_crew[i].m_medal[k], 0);
            sprintf(flagKey, "Qual%d", k);
            g_crewIni_a.SetPrivateProfileYesNo(sec, flagKey, g_crew[i].m_qualFlag[k], 0);
        }
    }
    g_crewIni_a.SaveFile(false);
}
// ---- per-frame crew report helpers (used by UpdateReports / UpdateMonitoring further down)
// FUNCTION: SH3 0x004e1a00
void CGameInfo::GetValue1feaa0(int *out)
{
    *out = STAB_FIX(FixTorpedoHitMorale) ? m_1feaa0 - s_stabHitBase : m_1feaa0; }   // A3-G1-17: hits since the load (see s_stabHitBase)
// FUNCTION: SH3 0x004e1a10
bool CGameInfo::OnCollision(SColPair *) { return false; } bool CGameInfo::OnImpact(STerrainHit *) { return false; }   // the listener's defaults overridden out of line, at the address (fableL16): OnImpact and PageEffects.obj's IExplosive::OnHit / OnCollision / OnImpact (vtable 0x523490) fold into OnCollision
// FUNCTION: SH3 0x004e1a20
int CGameInfo::IsPlayerAtSurface(CGameSim *sim)
{
    if (sim->m_gameInfo->m_1da484)
        return 0;
    if (!(PlayerUnit(sim)->geometry->bboxMax[1] + PlayerUnit(sim)->world.t[1] > 0.1f))   // surfaced: depth + m_94 not above 0.1 (scene units)
        return 1;
    return 0;
}
// Damage report id for a destroyed part: kind 1 -> 0x4e + 2a, kind 3 -> 0x4f + 2a, kind 4 -> 0x53, else 0x55.
// FUNCTION: SH3 0x004e1a70
void CGameInfo::Classify(int a, int kind, int *out)
{
    switch (kind)
    {
    case 1: *out = 2 * a + 0x4e; break;
    case 3: *out = 2 * a + 0x4f; break;
    case 4: *out = 0x53; break;
    default: *out = 0x55; break;
    }
}
// One damage gauge (0..1 damage, idx into g_gaugeRecord): counts it as intact / not worse / worse than last frame; a gauge 1..8 near 1 (> 0.99) yields a report.
// FUNCTION: SH3 0x004e1ac0
void CGameInfo::UpdateGauge(float f, float f2, int idx, int *cntEq, int *cntLE, int *cntGT,
                            int a, int kind, int *out, int)
{
    if (f > 0.99f && idx > 0 && idx < 9)
        Classify(a, kind, out);
    if (f2 > 0.99f && idx > 0 && idx < 9)
        *out = 0x54;
    if (f == 0.0f)
        ++*cntEq;
    else if (f <= g_gaugeRecord[idx])
        ++*cntLE;
    else
        ++*cntGT;
    g_gaugeRecord[idx] = f;
}
// Same for the 44 equipment gauges (g_gaugeRecord2); items 22/23 (the two propellers) report once both are destroyed.
// FUNCTION: SH3 0x004e1b70
void CGameInfo::UpdateGauge2(float f, int idx, int *cntEq, int *cntLE, int *cntGT, int *cnt,
                             int a, int kind, int *out)
{
    if (f > 0.99f && (idx == 22 || idx == 23)) {
        if (++*cnt == 2)
            Classify(a, kind, out);
    }
    if (f == 0.0f)
        ++*cntEq;
    else if (f <= g_gaugeRecord2[idx])
        ++*cntLE;
    else
        ++*cntGT;
    g_gaugeRecord2[idx] = f;
}
// Hull integrity of the player's boat (model object 0x3420f55b) compared with last frame's (g_lastHull).
// FUNCTION: SH3 0x004e1c00
void CGameInfo::UpdateHull(CGameSim *sim, int *cntEq, int *cntGE, int *cntLT, int a, int *out, int)
{
    ColisionableObject *hull = (ColisionableObject *)((sRuntimeInstance *)PlayerUnit(sim)->_unk_0xa0)->FindByID(0, COLOBJECT_CLASSID, 0);
    if (!hull)
        return;
    m_hull = hull->m_fHitPoints;
    if (hull->m_fMaxHitPoints == hull->m_fHitPoints)
        ++*cntEq;
    else if (hull->m_fMaxHitPoints >= g_lastHull)
        ++*cntGE;
    else
        ++*cntLT;
    if (hull->m_fMaxHitPoints <= 0.0f || hull->m_fMaxHitPoints > m_hull) {
        Classify(a, hull->m_nDamageType, out);
        g_lastHull = 0;
        return;
    }
    g_lastHull = hull->m_fMaxHitPoints;
}
// True once per change of the hull report counter m_1fea6c.
// FUNCTION: SH3 0x004e1cd0
bool CGameInfo::HullChanged()
{
    if (m_1fea78 != m_1fea6c) {
        m_1fea78 = m_1fea6c;
        return true;
    }
    return false;
}
// Counts the removed enemy contacts (side 1 vs 2; m_bRemoved: the unit left the mission, e.g. sunk) of the contact list
// that a sensor reported; true when the count changed to a non-zero value.
// FUNCTION: SH3 0x004e1cf0
bool CGameInfo::UpdateEnemyContacts()
{
    int n = 0;
    for (sUnitContact *c = g_pContactList; c; c = (sUnitContact *)c->next) {
        int side = c->m_side;
        if ((m_side == 2 && side == 1) || (m_side == 1 && side == 2)) {
            if ((c->m_flags & 0xf) && c->m_bRemoved && c->m_kind && c->m_kind != 3)
                n++;
        }
    }
    if (m_1fea88 == n)
        return false;
    m_1fea88 = n;
    return n > 0;
}

// FUNCTION: SH3 0x004e1d70
bool CGameInfo::Get1fea8c()
{
    return m_1fea8c;
}
// True if a sensor-reported enemy contact that is not removed is in the list.
// FUNCTION: SH3 0x004e1d80
bool CGameInfo::HasUnseenEnemyContacts()
{
    int n = 0;
    for (sUnitContact *c = g_pContactList; c; c = (sUnitContact *)c->next) {
        int side = c->m_side;
        if ((m_side == 2 && side == 1) || (m_side == 1 && side == 2)) {
            if ((c->m_flags & 0xf) && !c->m_bRemoved && c->m_kind && c->m_kind != 3)
                n++;
        }
    }
    return n > 0;
}
// Sums the damage records of the player's unit into dmgA / dmgB (by the m_134 flag; skipped while flooding) and counts flooded compartments per group.
// FUNCTION: SH3 0x004e1df0
void CGameInfo::CountDamage(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB)
{
    sRuntimeInstance *obj = ((sRuntimeInstance *)PlayerUnit(sim))->FindSubObjectByID(0, 0x2e7a6593, 0);
    unit_Submarine *unit = (unit_Submarine *)obj;
    if (!flood) {
        for (SSimAutoList *n = unit->SSimArmament::m_pWeapons; n; n = (SSimAutoList *)n->next) {
            wpn_Cannon *r = (wpn_Cannon *)n->m_pCtl;
            if (r->m_n138[1]) { if (!r->m_n134) *dmgA += r->m_n138[1]; else *dmgB += r->m_n138[1]; }
            if (r->m_n138[3]) { if (!r->m_n134) *dmgA += r->m_n138[3]; else *dmgB += r->m_n138[3]; }
            if (r->m_n138[5]) { if (!r->m_n134) *dmgA += r->m_n138[5]; else *dmgB += r->m_n138[5]; }
            if (r->m_n138[7]) { if (!r->m_n134) *dmgA += r->m_n138[7]; else *dmgB += r->m_n138[7]; }
        }
    }
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < unit->m_pWeapons->m_Banks[k].m_n0; i++)
            if (unit->m_pWeapons->m_Banks[k].m_ppSlots[i])
                compartments[k]++;
    }
}
// Danger test: damaged/flooding and an enemy ship (types 0..13, 100..104 -> *type 1) or aircraft (300..306 -> 2) within 1000 m / 4500 m.
// FUNCTION: SH3 0x004e1f00
bool CGameInfo::CheckShipsInRange(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB, int *type)
{
    CountDamage(sim, flood, compartments, dmgA, dmgB);
    if (!compartments[0] && !compartments[1] && !*dmgA && *dmgB)
        return false;
    for (sUnitContact *c = g_pContactList; c; c = (sUnitContact *)c->next) {
        int mine = m_side, side = c->m_side;
        if ((mine == 2 && side == 1) || (mine == 1 && side == 2)) {
            if ((c->m_flags & 0xf) && !c->m_bRemoved && c->m_kind && c->m_kind != 3) {
                // SIM-209 (B, FixDangerStateTest): test the damage sums, not the (always set) pointers.  (Chosen before
                // the distance, so the original's tests of dist stay one expression: docs/stability/FLOAT_RESTORE.md.)
                bool testA = STAB_FIX(FixDangerStateTest) ? *dmgA != 0 : dmgA != 0;
                bool testB = STAB_FIX(FixDangerStateTest) ? *dmgB != 0 : dmgB != 0;
                float dist = c->DistanceTo(&g_pOwnContact->m_samples[0].m_pos);
                if ((c->m_type >= 0 && c->m_type <= 13) || (c->m_type >= 100 && c->m_type <= 104))
                    *type = 1;
                if (c->m_type >= 300 && c->m_type <= 306)
                    *type = 2;
                if (!flood && ((testA && (c->m_flags & 1)) || (testB && dist < 1000.0f)))
                    return true;
                if (compartments[1] + compartments[0] && dist < 4500.0f)
                    return true;
            }
        }
    }
    return false;
}

#include "../Kernel/FastMath.h"   // FastSqrt
#line 1428

// Approximate distance between two positions (FastSqrt).
__forceinline float FastDistance(const float *a, const float *b)
{
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    float dz = a[2] - b[2];
    return FastSqrt(dz * dz + dy * dy + dx * dx);
}
// Same distance test against the current target of the source contact (scene units x 10 = metres).
// FUNCTION: SH3 0x004e2070
bool CGameInfo::CheckContactDistance(CGameSim *sim, int flood, int *compartments, int *dmgA, int *dmgB)
{
    SelTarget *target;
    if (g_pSourceContact && g_pSourceContact->m_pSubObj && (target = g_pSourceContact->m_pSubObj->m_selTarget) != 0) {
        bool fix = STAB_FIX(FixDangerStateTest);   // SIM-209 (B, FixDangerStateTest): the values, not the pointers
        if (!compartments[0] && !compartments[1] && (fix ? !*dmgA && *dmgB : !dmgA && dmgB))
            return false;
        float dist = FastDistance(PlayerUnit(sim)->world.t, target->m_pObject->world.t) * 10.0f;
        if (!flood) {
            if (fix ? *dmgA != 0 : dmgA != 0)
                return true;
            if ((fix ? *dmgB != 0 : dmgB != 0) && dist < 1000.0f)
                return true;
        }
        if (compartments[1] + compartments[0] && dist < 4500.0f)
            return true;
    }
    return false;
}
// Hull report id 0x16 + (b + 2a) (a 2 / b 1 -> 0x1a), and the hull report counters.
// FUNCTION: SH3 0x004e2170
void CGameInfo::GetHullMessage(int *out, int a, int b, int)
{
    int k = (a == 2 && b == 1) ? 4 : b + a * 2;
    *out = k + 0x16;
    if (m_1fea68 == 0) {
        m_1fea70 = 0;
        m_1fea6c = 0;
        m_1fea78 = 0;
        return;
    }
    m_1fea70--;
    m_1fea78 = m_1fea6c;
}
// Periscope depth: the boat's m_74 depth value + m_94 above -1.2.
// FUNCTION: SH3 0x004e21d0
bool CGameInfo::IsPeriscopeDepth(CGameSim *sim)
{
    return PlayerUnit(sim)->geometry->bboxMin[1] + PlayerUnit(sim)->world.t[1] > -1.2f;   // bool: CheckContactsInRange
    // tests the result with `test al,al` (0x4efe40); the comparison form gives the original `mov eax,1` / `xor eax,eax`
    // (an int declaration made the caller test eax).
}

// Deletes the files of a folder (all of them, or those named "<name>.*"), then the folder.
// FUNCTION: SH3 0x004e2200
void CGameInfo::DeleteFiles(const char *dir, const char *name)
{
    char cwd[1024];
    char buf[1024];
    _finddata_t fd;
    getcwd(cwd, 260);
    int res = chdir(dir);
    if (res == -1)
        return;
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h); STAB_DO(chdir(cwd))     // GW-DeleteFiles: back to the old folder
        return;
    }
    do {
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && !(fd.attrib & _A_SUBDIR)) {
            if (!name)
                remove(fd.name);
            else {
                sprintf(buf, "%s.", name);
                if (STAB_SEL(strstr(fd.name, buf) == fd.name || (strstr(fd.name, "crew_config_") == fd.name && strstr(fd.name + 12, buf) == fd.name + 12), strstr(fd.name, buf) != 0))   // GW-DeleteFiles: only "<name>.*" and "crew_config_<name>.*"
                    remove(fd.name);
            }
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    if (res == 0)
        chdir(cwd);
    RemoveDirectoryA(dir);
}
// Deletes the current player's Patrols.cfg, Log_%d.cfg and Crew_Career_%d.cfg files; with all also the _0 backups and the per-patrol save folders.
// FUNCTION: SH3 0x004e2350
void CGameInfo::DeleteCareerFiles(bool all)
{
    char path[1024];
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
    remove(path);
    if (all) {
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
        remove(path);
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
        remove(path);
    }
    for (int i = 0; i < m_nPatrols; i++) {
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName, i);
        remove(path);
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d.cfg", GetUserPath(), g_PlayerName, i);
        remove(path);
        if (all) {
            sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d0.cfg", GetUserPath(), g_PlayerName, i);
            remove(path);
            sprintf(path, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
            DeleteFiles(path, 0);
        }
    }
}
// Deletes the current player's Careers.cfg.
// FUNCTION: SH3 0x004e24a0
void CGameInfo::DeleteCareersCfg()
{
    char path[1024];
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
    remove(path);
}
// Removes the (then empty) career folder of the current player.
// FUNCTION: SH3 0x004e24e0
void CGameInfo::RemovePlayerFolder()
{
    char path[1024];
    sprintf(path, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), g_PlayerName);
    RemoveDirectoryA(path);
}

// Grade (1 best .. 4) of naval academy exam i.
// FUNCTION: SH3 0x004e2520
int CGameInfo::GetExamGrade(int i)
{
    if (g_AcademyResults[i] < m_examLimits[i][0])
        return 1;
    if (g_AcademyResults[i] < m_examLimits[i][1])
        return 2;
    if (g_AcademyResults[i] < m_examLimits[i][2])
        return 3;
    return 4;
}
// Adds AcademyBonus renown once if any naval academy exam was passed with a result.
// FUNCTION: SH3 0x004e2590
void CGameInfo::ApplyAcademyBonus()
{
    LoadAcademyResults();
    for (int i = 0; i < 5; i++) {
        if (g_examPassed[i] && g_AcademyResults[i] != -1.0f && GetExamGrade(i) >= 1) {
            g_PlayerRenown += m_academyBonus;
            return;
        }
    }
}

// Patrol results from the units destroyed: tonnage and counts per type, the list of
// sunk ships and the renown (scaled by the realism setting).
// FUNCTION: SH3 0x004e25f0 (the second bonus block's fxch / fadd st(1) form: its bonus is a double, fableB2)
void CGameInfo::UpdateRenownInPatrol(CGameSim *sim)
{
    int patrol = m_curPatrol;
    int career = m_curCareer;
    CDestroyedUnit *u = sim->m_units->m_destroyed.m_pFirst;
    CheckIndex(career, patrol, "UpdateRenownInPatrol");
    m_patrols[career][patrol].m_warshipTonnageSunk = 0;
    m_patrols[career][patrol].m_merchantTonnageSunk = 0;
    int nMerchants = 0;
    int nWarships = 0;
    int nPlanes = 0;
    float renown = 0;
    int nType0 = 0, nType1 = 0, nType2 = 0, nType3 = 0, nType4 = 0, nType5 = 0, nType6 = 0;
    int nType7 = 0, nType8 = 0, nType9 = 0, nType10 = 0, nType11 = 0, nType12 = 0, nType13 = 0;
    int realismPct = GetGameplaySettings()->GetCurrentRealismPercentage();
    float realism;   // renown factor: 0.25 at 0 % realism .. 1.0 at 100 %
    if (realismPct == 0)
        realism = 0.25f;
    else
        realism = realismPct * 0.0075f + 0.25f;
    switch (m_side) {   // the mission's tonnage tally of the player's side
    case 1:
        m_patrols[career][patrol].m_tonnage = (float)g_pGame->m_sim->m_units->m_destroyed.m_nTonnage[2];
        break;
    case 2:
        m_patrols[career][patrol].m_tonnage = (float)g_pGame->m_sim->m_units->m_destroyed.m_nTonnage[1];
        break;
    }
    int n = 0;
    for (int i = 0; i < sim->m_units->m_destroyed.m_nCount; i++) {
        CPlatform *pl = sim->m_simData->m_platforms.FindPlatform(u->m_pszClass, u->m_eType);
        if (pl) {
            renown = STAB_SEL((unsigned)u->m_nSide < 3 ? m_sideRenown[u->m_nSide] : 0.0f, m_sideRenown[u->m_nSide]) * pl->m_fRenown * realism + renown;   // side factor ([RENOWN] NEUTRAL/ALLIED/AXIS) x the unit's renown value x realism
            if (STAB_SEL(u->m_eType >= 0 && u->m_eType <= 104 && n < 100, u->m_eType >= 0 && u->m_eType <= 104)) {   // ships: warships 0..13, merchants 100..104 (aircraft are 300..306)   // SIM-213: m_sunkShips[100]; a side outside 0..2 gives no renown
                STAB_DO(StabCopy(m_patrols[career][patrol].m_sunkShips[n].m_name, u->m_pszName, 0x1e)) STAB_ORIG(strcpy(m_patrols[career][patrol].m_sunkShips[n].m_name, u->m_pszName))   // SIM-213: 0x1e-byte field
                STAB_DO(StabCopy(m_patrols[career][patrol].m_sunkShips[n].m_class, u->m_pszClass, 0x1e)) STAB_ORIG(strcpy(m_patrols[career][patrol].m_sunkShips[n].m_class, u->m_pszClass))
                m_patrols[career][patrol].m_sunkShips[n].m_tonnage = (float)u->m_nTonnage;
                n++;
            }
            if (u->m_eType >= 0 && u->m_eType <= 13) {
                m_patrols[career][patrol].m_warshipTonnageSunk += u->m_nTonnage;
                nWarships++;
                if (u->m_eType == 0) nType0++;
                if (u->m_eType == 1) nType1++;
                if (u->m_eType == 2) nType2++;
                if (u->m_eType == 3) nType3++;
                if (u->m_eType == 4) nType4++;
                if (u->m_eType == 5) nType5++;
                if (u->m_eType == 6) nType6++;
                if (u->m_eType == 7) nType7++;
                if (u->m_eType == 8) nType8++;
                if (u->m_eType == 9) nType9++;
                if (u->m_eType == 10) nType10++;
                if (u->m_eType == 11) nType11++;
                if (u->m_eType == 12) nType12++;
                if (u->m_eType == 13) nType13++;
            }
            if (u->m_eType >= 100 && u->m_eType <= 104) {
                m_patrols[career][patrol].m_merchantTonnageSunk += u->m_nTonnage;
                nMerchants++;
            }
            if (u->m_eType >= 300 && u->m_eType <= 306)
                nPlanes++;
            float r = STAB_SEL((unsigned)u->m_nSide < 3 ? m_sideRenown[u->m_nSide] : 0.0f, m_sideRenown[u->m_nSide]) * pl->m_fRenown;
            if (r > 0)
                m_careers[career][patrol].m_experience += r * realism;
        }
        u = (CDestroyedUnit *)u->next;
    }
    m_patrols[career][patrol].m_088[0] = nType0;
    m_patrols[career][patrol].m_088[1] = nType1;
    m_patrols[career][patrol].m_088[2] = nType2;
    m_patrols[career][patrol].m_088[3] = nType3;
    m_patrols[career][patrol].m_088[4] = nType4;
    m_patrols[career][patrol].m_088[5] = nType5;
    m_patrols[career][patrol].m_088[6] = nType6;
    m_patrols[career][patrol].m_088[7] = nType7;
    m_patrols[career][patrol].m_088[8] = nType8;
    m_patrols[career][patrol].m_088[9] = nType9;
    m_patrols[career][patrol].m_088[10] = nType10;
    m_patrols[career][patrol].m_088[11] = nType11;
    m_patrols[career][patrol].m_088[12] = nType12;
    m_patrols[career][patrol].m_088[13] = nType13;
    m_patrols[career][patrol].m_tonnage = m_patrols[career][patrol].m_warshipTonnageSunk + m_patrols[career][patrol].m_merchantTonnageSunk;
    m_patrols[career][patrol].m_merchantShipsSunkNb = nMerchants;
    m_patrols[career][patrol].m_warShipsSunkNb = nWarships;
    m_patrols[career][patrol].m_kills = nWarships + nMerchants;
    m_patrols[career][patrol].m_5f00[0] = nPlanes;
    if (sim->m_units->m_bGridReached) {   // objective bonuses: reached the patrol grid, patrolled it, completed the patrol
        float bonus = realism * m_renownReachGridObjCompleted;
        renown += bonus;
        m_careers[career][patrol].m_experience += bonus;
    }
    m_patrols[career][patrol].m_reachGridObjCompleted = sim->m_units->m_bGridReached;
    if (sim->m_units->m_bGridDone) {
        double bonus = realism * m_renownPatrolGridObjCompleted;   // a double here (the two other blocks: float): sh3.exe adds it
        renown += bonus;                                           // into renown in place (fxch / fadd st(1) / fxch, 0x4e2b11)
        m_careers[career][patrol].m_experience += (float)bonus;           // and stores m_experience without the lea'd address
    }
    m_patrols[career][patrol].m_patrolGridObjCompleted = sim->m_units->m_bGridDone;
    if (m_1da35c && (m_patrols[career][patrol].m_merchantShipsSunkNb || m_patrols[career][patrol].m_warShipsSunkNb || m_patrols[career][patrol].m_5f00[0])) {
        float bonus = realism * m_renownCompletedPatrol;
        renown += bonus;
        m_careers[career][patrol].m_experience += bonus;
    }
    m_patrols[career][patrol].m_2898 = m_1da35c;
    m_patrols[career][patrol].m_renown = renown;
    g_PlayerRenown += m_patrols[career][patrol].m_renown;
    g_playerExperience = m_careers[career][patrol].m_experience;
}

// Recomputes the results and the renown of the last patrol from the sunk ship lists
// stored in the patrol record (career test page).
// FUNCTION: SH3 0x004e2c10
void CGameInfo::UpdateRenownForTest(CGameSim *sim)
{
    int patrol = m_curPatrol - 1;
    int career = m_curCareer;
    CheckIndex(career, patrol, "UpdateRenownForTest");
    int nWarType[14];
    nWarType[0] = m_patrols[career][patrol].m_088[0];
    nWarType[1] = m_patrols[career][patrol].m_088[1];
    nWarType[2] = m_patrols[career][patrol].m_088[2];
    nWarType[3] = m_patrols[career][patrol].m_088[3];
    nWarType[4] = m_patrols[career][patrol].m_088[4];
    nWarType[5] = m_patrols[career][patrol].m_088[5];
    nWarType[6] = m_patrols[career][patrol].m_088[6];
    nWarType[7] = m_patrols[career][patrol].m_088[7];
    nWarType[8] = m_patrols[career][patrol].m_088[8];
    nWarType[9] = m_patrols[career][patrol].m_088[9];
    nWarType[10] = m_patrols[career][patrol].m_088[10];
    nWarType[11] = m_patrols[career][patrol].m_088[11];
    nWarType[12] = m_patrols[career][patrol].m_088[12];
    nWarType[13] = m_patrols[career][patrol].m_088[13];
    float renown = 0;
    m_patrols[career][patrol].m_warshipTonnageSunk = 0;
    int nWarships = 0;
    int w, wi, m, mi, a, ai;    // one pair of counters per ship kind (warships, merchants, aircraft)
    for (w = 0; w < 14; w++) {
        int n = nWarType[w];
        nWarships += n;
        for (wi = 0; wi < n; wi++) {
            CPlatform *pl = sim->m_simData->m_platforms.FindPlatformByName(m_patrols[career][patrol].m_classNameWarShips[w][wi]);
            if (pl) {
                renown += m_sideRenown[m_patrols[career][patrol].m_0c0[w][wi]] * pl->m_fRenown;
                m_patrols[career][patrol].m_warshipTonnageSunk += pl->m_fDisplacement;
                if (m_sideRenown[m_patrols[career][patrol].m_0c0[w][wi]] * pl->m_fRenown > 0)
                    m_careers[career][patrol].m_experience += m_sideRenown[m_patrols[career][patrol].m_0c0[w][wi]] * pl->m_fRenown;
            }
        }
    }
    m_patrols[career][patrol].m_merchantTonnageSunk = 0;
    int nMerchants = 0;
    for (m = 0; m < 4; m++) {
        nMerchants += m_patrols[career][patrol].m_289c[m];
        for (mi = 0; mi < m_patrols[career][patrol].m_289c[m]; mi++) {
            CPlatform *pl = sim->m_simData->m_platforms.FindPlatformByName(m_patrols[career][patrol].m_classNameMerchant[m][mi]);
            if (pl) {
                renown += m_sideRenown[m_patrols[career][patrol].m_merchantShipsSide[m][mi]] * pl->m_fRenown;
                m_patrols[career][patrol].m_merchantTonnageSunk += pl->m_fDisplacement;
                if (m_sideRenown[m_patrols[career][patrol].m_merchantShipsSide[m][mi]] * pl->m_fRenown > 0)
                    m_careers[career][patrol].m_experience += m_sideRenown[m_patrols[career][patrol].m_merchantShipsSide[m][mi]] * pl->m_fRenown;
            }
        }
    }
    float planeTonnage = 0;
    int nPlanes = 0;
    for (a = 0; a < 7; a++) {
        nPlanes += m_patrols[career][patrol].m_334c[a];
        for (ai = 0; ai < m_patrols[career][patrol].m_334c[a]; ai++) {
            CPlatform *pl = sim->m_simData->m_platforms.FindPlatformByName(m_patrols[career][patrol].m_classNameAircraft[a][ai]);
            if (pl) {
                renown += m_sideRenown[m_patrols[career][patrol].m_aircraftSide[a][ai]] * pl->m_fRenown;
                planeTonnage += pl->m_fDisplacement;
                if (m_sideRenown[m_patrols[career][patrol].m_aircraftSide[a][ai]] * pl->m_fRenown > 0)
                    m_careers[career][patrol].m_experience += m_sideRenown[m_patrols[career][patrol].m_aircraftSide[a][ai]] * pl->m_fRenown;
            }
        }
    }
    m_patrols[career][patrol].m_tonnage = m_patrols[career][patrol].m_warshipTonnageSunk + m_patrols[career][patrol].m_merchantTonnageSunk + planeTonnage;
    m_patrols[career][patrol].m_merchantShipsSunkNb = nMerchants;
    m_patrols[career][patrol].m_warShipsSunkNb = nWarships;
    m_patrols[career][patrol].m_kills = nMerchants + nWarships;
    m_patrols[career][patrol].m_5f00[0] = nPlanes;
    if (m_patrols[career][patrol].m_reachGridObjCompleted) {
        renown += m_renownReachGridObjCompleted;
        m_careers[career][patrol].m_experience += m_renownReachGridObjCompleted;
    }
    if (m_patrols[career][patrol].m_patrolGridObjCompleted) {
        renown += m_renownPatrolGridObjCompleted;
        m_careers[career][patrol].m_experience += m_renownPatrolGridObjCompleted;
    }
    if (m_patrols[career][patrol].m_2898) {
        renown += m_renownCompletedPatrol;
        m_careers[career][patrol].m_experience = m_careers[career][patrol].m_experience + m_renownCompletedPatrol;
    }
    m_patrols[career][patrol].m_renown = renown;
    g_PlayerRenown += m_patrols[career][patrol].m_renown;
    g_playerExperience += m_careers[career][patrol].m_experience;
}
// Rank from the career renown: 11 above m_rankRenown[0], 12 above [1] (up to [2]); sets ChangedRank on a change.
// FUNCTION: SH3 0x004e3290
void CGameInfo::EvolvePlayerRank(bool inCareer)
{
    // FITTED: the `& 0xffff` (no effect on a bool) keeps this test apart from the two below: sh3.exe tests
    // inCareer twice in a row (0x4e3295 / 0x4e32a8) and threads only the second and third test
    int career = (inCareer & 0xffff) ? m_curCareer : 0;
    int patrol = inCareer ? m_curPatrol - 1 : 0;
    if (inCareer)
        CheckIndex(career, patrol, "EvolvePlayerRank");
    // A3-G2-04 (B, FixPlayerRankEvolution): the original gives 11 / 12 only while the unspent renown lies inside
    // (RankLevel1, RankLevel2] / (RankLevel2, RankLevel3]: nothing above RankLevel3 (rank 13, menu string 173 and
    // CPageTransfer::CanTransfer wait for it), and a rank-12 player whose balance drops back (a boat bought) is
    // demoted to 11 with ChangedRank set.  Fixed: 13 above RankLevel3, and the rank never goes down.
    if (STAB_FIX(FixPlayerRankEvolution)) {
        int rank = g_PlayerRank;
        if (g_PlayerRenown > m_rankRenown[2])
            rank = 13;
        else if (g_PlayerRenown > m_rankRenown[1])
            rank = 12;
        else if (g_PlayerRenown > m_rankRenown[0])
            rank = 11;
        if (rank > g_PlayerRank) {
            m_patrols[career][patrol].m_6dd0 = true;
            g_PlayerRank = rank;
        }
    } else {
    if (g_PlayerRenown > m_rankRenown[0] && g_PlayerRenown <= m_rankRenown[1]) {
        if (g_PlayerRank != 11)
            m_patrols[career][patrol].m_6dd0 = true;
        g_PlayerRank = 11;
    }
    if (g_PlayerRenown > m_rankRenown[1] && g_PlayerRenown <= m_rankRenown[2]) {
        if (g_PlayerRank != 12)
            m_patrols[career][patrol].m_6dd0 = true;
        g_PlayerRank = 12;
    }
    }
    if (inCareer)
        m_careers[career][patrol].m_rank = g_PlayerRank;
}
// Finds crew slot id in the compartments of the campaign's boat type: (*group, *idx) = (compartment, slot).
// FUNCTION: SH3 0x004e3390
void CGameInfo::FindMedal(int id, int *group, int *idx)
{
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < m_comps[g_CampaignMode][i].m_count; j++) {
            if (m_comps[g_CampaignMode][i].m_slots[j] == id) {
                *group = i;
                *idx = j;
                return;
            }
        }
    }
}
// True if key crew slot k (records 2, 3, 4, 29, 28, 0) is assigned and its man is not in health state 2 (presumably dead/incapacitated).
// FUNCTION: SH3 0x004e33f0
bool CGameInfo::IsCrewSlotFilled(int k)
{
    int slots[6] = { 2, 3, 4, 29, 28, 0 };
    int s = slots[k];
    if (g_crew[s].id != -1 && g_crew[s].m_healthStatus != 2)
        return true;
    return false;
}

// Head model files of one nation/kind folder (the two folder entries are passed by value).
// FUNCTION: SH3 0x004e3460
void FindHeadModels(bool helmet, bool officer, _finddata_t nation, _finddata_t kind, char (*datNames)[100], int idx, char (*tgaNames)[100])
{
    _finddata_t fd;
    chdir(kind.name);
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h); STAB_DO(chdir(".."))   // SIM-218: back out of the kind folder
        return;
    }
    do { STAB_DO(if (strlen(nation.name) + strlen(kind.name) + strlen(fd.name) + 22 > 100) continue)   // SIM-218: paths that do not fit the 100-byte slots
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0) {
            if (strstr(fd.name, ".dat")) {
                if (helmet && officer)
                    sprintf(datNames[idx], "data/Crew/Head/OFF/%s/%s/%s", nation.name, kind.name, fd.name);
                else
                    sprintf(datNames[idx], "data/Crew/Head/POS/%s/%s/%s", nation.name, kind.name, fd.name);
            }
            if (strstr(fd.name, ".tga") && !strstr(fd.name, "_B.tga")) {
                if (helmet && officer)
                    sprintf(tgaNames[idx], "data/Crew/Head/OFF/%s/%s/%s", nation.name, kind.name, fd.name);
                else
                    sprintf(tgaNames[idx], "data/Crew/Head/POS/%s/%s/%s", nation.name, kind.name, fd.name);
            }
        }
    } while (_findnext(h, &fd) == 0);
    STAB_DO(_findclose(h)) chdir("..");   // SIM-218: the find handle
}
// The .dat model and the first .tga texture (not a *_B.tga) of the current directory, as paths under dir.
// FUNCTION: SH3 0x004e3640
void FindHeadFiles(const char *dir, char *datFile, char *tgaFile)
{
    _finddata_t fd;
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do { STAB_DO(if (strlen(dir) + strlen(fd.name) + 2 > 100) continue)   // SIM-218
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0) {
            if (strstr(fd.name, ".dat"))
                sprintf(datFile, "%s/%s", dir, fd.name);
            if (strstr(fd.name, ".tga") && !strstr(fd.name, "_B.tga"))
                sprintf(tgaFile, "%s/%s", dir, fd.name);
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}
// Appends every .tga (not *_B.tga) of the current directory to names.
// FUNCTION: SH3 0x004e3760
void CollectTgaFiles(const char *dir, char (*names)[100], int *count)
{
    _finddata_t fd;
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do { STAB_DO(if (*count >= 10 || strlen(dir) + strlen(fd.name) + 2 > 100) continue)   // SIM-218: m_tga[kind][10], 100-byte slots
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0
            && strstr(fd.name, ".tga") && !strstr(fd.name, "_B.tga")) {
            sprintf(names[*count], "%s/%s", dir, fd.name);
            (*count)++;
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}
// One body folder (data/Crew/Body/BodyNN): its .dat model and the textures of its OFF_TGA (officers) or POS_TGA subfolder.
// FUNCTION: SH3 0x004e3860
void ScanHeadFolder(SHeadSet *set, const char *dir, int kind, bool officer)
{
    char sub[256];
    _finddata_t fd;
    chdir(dir);
    int *count = &set->m_nTga[kind];
    char (*names)[100] = set->m_tga[kind];
    *count = 0; STAB_DO(set->m_dat[kind][0] = 0)   // SIM-218: no stale model name
    memset(names, 0, sizeof(set->m_tga[kind]));
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do { STAB_DO(if (strlen(dir) + strlen(fd.name) + 2 > 100) continue)   // SIM-218
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0) {
            if (strstr(fd.name, ".dat"))
                sprintf(set->m_dat[kind], "%s/%s", dir, fd.name);
            if (fd.attrib & _A_SUBDIR) {
                if (officer) {
                    if (!strstr(fd.name, "OFF_TGA"))
                        continue;
                    chdir("./OFF_TGA");
                } else {
                    if (!strstr(fd.name, "POS_TGA"))
                        continue;
                    chdir("./POS_TGA");
                }
                sprintf(sub, "%s/%s", dir, fd.name);
                CollectTgaFiles(sub, names, count);
                chdir("../");
            }
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}
__forceinline void HelmetFiles(const char *in, const char *path, const char *out, char *dat, char *tga, const char *nation) { chdir(in); FindHeadFiles(path, dat, tga); chdir(out); chdir(nation); }
// FUNCTION: SH3 0x004e3a30 (gi7: the helmet arms through the inline HelmetFiles, FITTED shape: sh3.exe's argument order, chdir in ebx, officer re-read)
void LoadCrewHeads(SHeadSet *set, bool officer)
{
    char cwd[260];
    _finddata_t nation;
    _finddata_t kind;
    getcwd(cwd, 260);
    int res;
    if (officer)
        res = chdir("data/Crew/Head/OFF");
    else
        res = chdir("data/Crew/Head/POS");
    memset(set->m_headDat, 0, sizeof(set->m_headDat));
    memset(set->m_helmetDat, 0, sizeof(set->m_helmetDat));
    memset(set->m_hphonesDat, 0, sizeof(set->m_hphonesDat));
    memset(set->m_casketDat, 0, sizeof(set->m_casketDat));
    memset(set->m_headTga, 0, sizeof(set->m_headTga));
    memset(set->m_helmetTga, 0, sizeof(set->m_helmetTga));
    memset(set->m_hphonesTga, 0, sizeof(set->m_hphonesTga));
    memset(set->m_casketTga, 0, sizeof(set->m_casketTga));
    set->m_nNations = 0;
    for (int i = 0; i < 20; i++)
        set->m_nHeadTga[i] = 0;
    // One entry per nation folder: head model + textures, headphones, helmet; then bodies and caskets.
    long h = _findfirst("*", &nation);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do { STAB_DO(if (set->m_nNations >= 20) break)   // SIM-218: 20 nation folders
        if ((nation.attrib & _A_SUBDIR) && strcmp(nation.name, ".") != 0 && strcmp(nation.name, "..") != 0) {
            chdir(nation.name);
            long h2 = _findfirst("*", &kind);
            if (h2 == -1) {
                _findclose(h2); STAB_DO(_findclose(h); if (res == 0) chdir(cwd))   // SIM-218
                return;
            }
            chdir("../../../HPhones");
            FindHeadFiles("data/Crew/HPhones", set->m_hphonesDat[set->m_nNations], set->m_hphonesTga[set->m_nNations]);
            // (gi7) sh3.exe computes the helmet arrays' addresses before the first chdir (0x4e3c01: esi/edi) and
            // ends each arm with its own chdir(nation.name) argument (0x4e3c22/0x4e3c5b, only the call shared):
            // the arms are calls of an inline helper whose arguments are evaluated first.  FITTED (the helper's
            // name and parameter order are not visible in the binary).
            if (officer)
                HelmetFiles("../Helmet/OFF", "data/Crew/Helmet/OFF", "../../Head/OFF",
                            set->m_helmetDat[set->m_nNations], set->m_helmetTga[set->m_nNations], nation.name);
            else
                HelmetFiles("../Helmet/POS", "data/Crew/Helmet/POS", "../../Head/POS",
                            set->m_helmetDat[set->m_nNations], set->m_helmetTga[set->m_nNations], nation.name);
            do {
                if (strcmp(kind.name, ".") != 0 && strcmp(kind.name, "..") != 0) {
                    if (kind.attrib & _A_SUBDIR) {
                        if (strcmp(kind.name, "Helmet") == 0)
                            FindHeadModels(true, officer, nation, kind, set->m_helmetDat, set->m_nNations, set->m_helmetTga);
                        else if (strcmp(kind.name, "HPhones") == 0)
                            FindHeadModels(false, officer, nation, kind, set->m_hphonesDat, set->m_nNations, set->m_hphonesTga);
                    }
                    if (STAB_SEL(strstr(kind.name, ".tga") && !strstr(kind.name, "_B.tga") && set->m_nHeadTga[set->m_nNations] < 10 && strlen(nation.name) + strlen(kind.name) + 21 < 100, strstr(kind.name, ".tga") && !strstr(kind.name, "_B.tga"))) {   // SIM-218: m_headTga[20][10][100]
                        if (officer)
                            sprintf(set->m_headTga[set->m_nNations][set->m_nHeadTga[set->m_nNations]], "data/Crew/Head/OFF/%s/%s", nation.name, kind.name);
                        else
                            sprintf(set->m_headTga[set->m_nNations][set->m_nHeadTga[set->m_nNations]], "data/Crew/Head/POS/%s/%s", nation.name, kind.name);
                        set->m_nHeadTga[set->m_nNations]++;
                    }
                    if (STAB_SEL(strlen(nation.name) + strlen(kind.name) + 21 < 100 ? strstr(kind.name, ".dat") : 0, strstr(kind.name, ".dat"))) {   // SIM-218
                        if (officer)
                            sprintf(set->m_headDat[set->m_nNations], "data/Crew/Head/OFF/%s/%s", nation.name, kind.name);
                        else
                            sprintf(set->m_headDat[set->m_nNations], "data/Crew/Head/POS/%s/%s", nation.name, kind.name);
                    }
                }
            } while (_findnext(h2, &kind) == 0); STAB_DO(_findclose(h2))   // SIM-218: the find handle
            chdir("..");
            set->m_nNations++;
        }
    } while (_findnext(h, &nation) == 0);
    _findclose(h);
    if (res == 0)
        chdir(cwd);
    ScanHeadFolder(set, "data/Crew/Body/Body01", 0, officer);
    if (res == 0)
        chdir(cwd);
    ScanHeadFolder(set, "data/Crew/Body/Body02", 1, officer);
    if (res == 0)
        chdir(cwd);
    chdir("data/Crew/Casket/Casket01");
    FindHeadFiles("data/Crew/Casket/Casket01", set->m_casketDat[0], set->m_casketTga[0]);
    if (res == 0)
        chdir(cwd);
    chdir("data/Crew/Casket/Casket02");
    FindHeadFiles("data/Crew/Casket/Casket02", set->m_casketDat[1], set->m_casketTga[1]);
    if (res == 0)
        chdir(cwd);
}
// The mission's date as YYYYMMDD.
inline long MissionDate(CMission *m)
{
    long *d = &m->m_nStartYear;      // year, month, day
    return (d[0] * 100 + d[1]) * 100 + d[2];
}

// Loads the campaign layers (or the museum / custom mission) into the mission object.
// FUNCTION: SH3 0x004e3fb0
void CGameInfo::LoadMission(CMission *mission)
{
    long date, dateFrom, dateTo, time;
    CMission *m = mission;   // FITTED: register-tie lever (codegen-recipes #20); item #29 says a real reference difference should explain it; none found yet (TU_MAP pass 17)
    switch (g_gameMode) {   // campaign layers: RND (random traffic), SCR (scripted), LND (land units), filtered to 180 days before .. 120 days after the date (minutes)
    case 0:
    case 4:
    case 6:
        m->Deserialize("data/Campaigns/Campaign/Campaign_RND.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_SCR.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_LND.mis");
        m->Deserialize(g_LastMission);
        date = MissionDate(m);
        SubstractMinutesFromDateAndTime(date, 0, 259200, &dateFrom, &time);
        AddMinutesToDateAndTime(date, 0, 172800, &dateTo, &time);
        m->FilterMissionByDates(dateFrom, dateTo);
        break;
    case 1:
    case 5:
    case 7:
        m->Deserialize("data/Campaigns/Campaign/Campaign_RND.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_SCR.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_LND.mis");
        date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
        SubstractMinutesFromDateAndTime(date, 0, 259200, &dateFrom, &time);
        AddMinutesToDateAndTime(date, 0, 172800, &dateTo, &time);
        m->FilterMissionByDates(dateFrom, dateTo);
        strncpy(m->m_szBriefing, m_patrols[m_curCareer][m_curPatrol].m_desc, 10000);
        break;
    case 3:
        m->Deserialize("data/Museum/Museum.mis");
        break;
    case 2:
        m->Deserialize(g_customMission);
        break;
    }
}
// Event flag 0x2e raised and its report (m_reported[0]) not yet given.
// FUNCTION: SH3 0x004e4180
bool CGameInfo::IsFlagSet46a()
{
    // bool: the callers test al; the body still ends in the full-eax 0/1
    // (an if/return true chain would give mov al,1).
    return m_flags1da43c[0x2e] && !m_reported[0];
}
// Any of the event flags 0x30..0x32 raised and not yet reported (m_reported[3..5]).
// FUNCTION: SH3 0x004e41a0
bool CGameInfo::HasPendingFlags()
{
    // bool, as IsFlagSet46a (alias-decisions.md, worker BJ).
    // (blank comment lines keep the line count of the file)
    //
    //
    //
    //
    return (m_flags1da43c[0x30] && !m_reported[3]) || (m_flags1da43c[0x31] && !m_reported[4]) || (m_flags1da43c[0x32] && !m_reported[5]);
}
// The message object CGameInfo posts around a save (InstantSave); registers its own network id.
// FUNCTION: SH3 0x004e41f0 -- 2026-11-10 second sweep: m_owner stored first, the flags updated through a pointer (item 5 indirection; FITTED)
CGameInfoMsg::CGameInfoMsg(CGameInfo *owner, bool bStatic) : CMessage(bStatic)
{
    m_owner = owner;
    unsigned short *flags = &m_Flags; *flags |= 0x104;
    if (m_id.IsNil()) {
        SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
    }
}

// Clears the pending messages and reloads them from the save game being loaded.
// FUNCTION: SH3 0x004e42f0
void CGameInfo::ResetMessages()
{
    char ext[6][5] = { ".hlm", ".nav", ".wea", ".rad", ".son", ".wat" };
    char path[1024];
    for (int i = 0; i < 6; i++) {
        m_msgLists[i].RemoveAll();
        sprintf(path, "%s\\%s%s", GetSaveLoadPath(), GetSaveLoadFile(), ext[i]);
        m_msgLists[i].Load(path, i);
    }
}
// Receiving the message object (on a load, presumably) reloads the pending crew messages.
// FUNCTION: SH3 0x004e43d0
bool CGameInfoMsg::OnReceive(IMessenger *messenger)
{
    m_owner->ResetMessages();
    return true;
}
// Registers this object and its message object with the default id manager (when they have no id yet).
// FUNCTION: SH3 0x004e43e0
void CGameInfo::RegisterIDs()
{
    SetFlags(0x104);
    if (m_id.IsNil()) {
        SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
    }
    if (m_pMsg->m_id.IsNil()) {
        CGameInfoMsg *msg = m_pMsg;
        SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(msg);
        m_pMsg->m_id = id;
    }
}
// Frees the message object, the patrol and career tables and the log book.
// FUNCTION: SH3 0x004e4460 (matches since the ~sAutoList noinline / inline ~ISaveLoad header fixes)
CGameInfo::~CGameInfo()
{
    delete m_pMsg;
    int i;
    for (i = 0; i < 111; i++)
        { STAB_DO(delete[] m_patrols[i]) STAB_ORIG(delete m_patrols[i]) }   // SIM-212: new[] blocks
    for (i = 0; i < 111; i++)
        { STAB_DO(delete[] m_careers[i]) STAB_ORIG(delete m_careers[i]) }
    m_log.Clear();
}
// Inserts rec in priority order; a message with the same id already queued only gets the new date (rec is freed); at most 20 entries.
// FUNCTION: SH3 0x004e45e0
void CMsgList::Insert(CMsgRecord *rec, long date, long time)
{
    sAutoList **pp = (sAutoList **)&m_head;
    while (*pp && !(((CMsgRecord *)*pp)->m_priority >= rec->m_priority))
        pp = &(*pp)->next;
    for (CMsgRecord *q = (CMsgRecord *)*pp; q; q = (CMsgRecord *)q->next) {
        if (q->m_id == rec->m_id) {
            // A3-G2-11: rec's own date / time are not set yet on the QueueMessage path (uninitialised heap; only
            // CMsgList::Load fills them, with the values it also passes here): the re-date takes the arguments
            q->m_date = STAB_SEL(date, rec->m_date);
            q->m_time = STAB_SEL(time, rec->m_time);
            delete rec;
            return;
        }
    }
    rec->m_date = date;
    rec->m_time = time;
    rec->Link(pp);
    if (++m_count > 20) {
        RemoveAt(m_count - 1);
        // SIM-207 (B, FixMessageQueueOverflow): RemoveAt already counted the removal; the original's second
        // decrement leaves a node past m_count that is never shown or timed out, but swallows later messages of
        // the same id (the scan above walks it) and survives RemoveAll.  The fix keeps m_count = the node count.
        if (!STAB_FIX(FixMessageQueueOverflow))
        m_count--;   // (RemoveAt already counted the removal: the count drops by two, as in sh3.exe)
    }
}
#line 606  // layout
// Reads the [Msg%d] sections of a saved message file back into list cat (until a missing MsgId).
// FUNCTION: SH3 0x004e46b0
void CMsgList::Load(const char *file, int cat)
{
    CIniFile ini(file, false);
    char sec[28];
    char key[28];
    int i = 0;
    sprintf(sec, "Msg%d", i);
    int id = ini.GetPrivateProfileInt(sec, "MsgId", -1);
    while (id != -1) {
        CMsgRecord *rec = new(__FILE__, __LINE__) CMsgRecord;
        rec->m_id = id;
        rec->m_priority = ini.GetPrivateProfileFloat(sec, "Priority", 0);
        rec->m_timeout = ini.GetPrivateProfileFloat(sec, "Timeout", 0);
        rec->m_nParams = STAB_SEL(StabClamp(ini.GetPrivateProfileInt(sec, "NbParam", 0), 0, 7), ini.GetPrivateProfileInt(sec, "NbParam", 0));   // GW-CMsgList::Load: m_param / m_val / m_ogg hold 7
        for (int p = 0; p < rec->m_nParams; p++) {
            sprintf(key, "Param%d", p);
            rec->m_param[p] = STAB_SEL(StabClamp(ini.GetPrivateProfileInt(sec, key, 0), 0, 7), ini.GetPrivateProfileInt(sec, key, 0));   // GW-CMsgList::Load: m_ogg[p] holds 7
            sprintf(key, "Val%d", p);
            rec->m_val[p] = ini.GetPrivateProfileInt(sec, key, -1);
            for (int k = 0; k < rec->m_param[p]; k++) {
                sprintf(key, "MsgOgg%d%d", p, k);
                ini.GetPrivateProfileString(sec, key, "", rec->m_ogg[p][k], 0x3b);
            }
        }
        rec->m_date = ini.GetPrivateProfileInt(sec, "CrtDate", 0);
        rec->m_time = ini.GetPrivateProfileInt(sec, "CrtTime", 0);
        g_pGame->m_sim->m_gameInfo->m_msgLists[cat].Insert(rec, rec->m_date, rec->m_time);
        sprintf(sec, "Msg%d", ++i);
        id = ini.GetPrivateProfileInt(sec, "MsgId", -1);
    }
}

// Loads patrol idx of the current career (Patrols_0.cfg / Careers_0.cfg of the player)
// as the current one: drops the later patrols (mode 3: also their save folders),
// restores the date, flotilla, equipment and crew slots, (mode 1) the crew.
// FUNCTION: SH3 0x004fe8d0
void CGameInfo::LoadCareer(int idx, int mode)
{
    char section[36];
    int quals[6];
    char path[1024];
    char dir[1024];
    char crewFile[1024];
    int career = m_curCareer;
    CheckIndex(career, idx, "LoadCareer");
    m_1d9cf7 = false;
    ReInitPatrolsFile(0);
    ReInitCareerFile(0);
    int i;
    for (i = idx; i < m_curPatrol; i++) {
        ResetPatrol(career, i);
        ResetCareerRecord(career, i);
        if (i != idx && mode == 3) {
            sprintf(dir, "%s\\data\\cfg\\Careers\\%s\\%d", GetUserPath(), g_PlayerName, i);
            DeleteFolder(dir);
        }
    }
    m_curPatrol = idx;
    g_patrolsIni.SetPrivateProfileInt("INIT", "Patrols", idx, 0);
    g_patrolsIni.SaveFile(true);
    // Patrol idx of the backup Patrols_0.cfg: boat, area, start date, flotilla, base, medals, days in base.
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols_0.cfg", GetUserPath(), g_PlayerName);
    g_subIni_8.Destroy();
    g_subIni_8.CreateIniData(path);
    if (g_subIni_8.FileExist(path)) {
        sprintf(section, "PATROL %03d", idx);
        g_subIni_8.GetPrivateProfileString(section, "SubName", "", m_patrols[career][idx].m_subName, 0x13);
        g_subIni_8.GetPrivateProfileString(section, "PatrolArea", "", m_patrolArea, 9);
        strcpy(m_patrols[career][idx].m_patrolArea, m_patrolArea);
        g_startYear = g_subIni_8.GetPrivateProfileInt(section, "StartYear", 0);
        g_startMonth = g_subIni_8.GetPrivateProfileInt(section, "StartMonth", 0);
        g_startDay = g_subIni_8.GetPrivateProfileInt(section, "StartDay", 0);
        g_startHour = g_subIni_8.GetPrivateProfileInt(section, "StartHour", 0);
        g_startMinute = g_subIni_8.GetPrivateProfileInt(section, "StartMin", 0);
        int flotilla = g_subIni_8.GetPrivateProfileInt(section, "Flotilla", 0);
        bool any = false;
        for (i = 0; i < 10; i++)
            if (m_flotList[i] != -1)
                any = true;
        if (!any)
            UpdateAvailableFlotillas();
        for (i = 0; i < 10; i++) {
            if (m_flotList[i] == -1)
                break;
            if (m_flotList[i] == flotilla)
                m_flotillaIdx = i;
        }
        m_startLocation = g_subIni_8.GetPrivateProfileInt(section, "StartLocation", 0);
        m_patrols[career][idx].m_startLocation = m_startLocation;
        m_patrols[career][idx].m_renown = g_subIni_8.GetPrivateProfileFloat(section, "DeltaRenown", 0);
        g_PlayerRenown = m_patrols[career][idx].m_renown;
        m_startLocation -= 750;   // base location ids are stored with an offset of 750; m_startLocation is the base index
        g_CampaignMode = g_subIni_8.GetPrivateProfileInt(section, "SubType", 0);
        g_subVersion = g_subIni_8.GetPrivateProfileInt(section, "SubVersion", 0);
        m_patrols[career][idx].m_5f1c[6] = g_subIni_8.GetPrivateProfileInt(section, "NbMedalsWounded", 0);
        m_patrols[career][idx].m_5f1c[5] = g_subIni_8.GetPrivateProfileInt(section, "NbMedalsUboat", 0);
        m_patrols[career][idx].m_5f1c[4] = g_subIni_8.GetPrivateProfileInt(section, "NbMedalsFront", 0);
        m_patrols[career][idx].m_5f1c[3] = g_subIni_8.GetPrivateProfileInt(section, "NbMedalsKnights", 0);
        m_patrols[career][idx].m_5f1c[2] = g_subIni_8.GetPrivateProfileInt(section, "NbMedalsGerman", 0);
        m_patrols[career][idx].m_5f1c[1] = g_subIni_8.GetPrivateProfileInt(section, "NbMedals1stCross", 0);
        m_patrols[career][idx].m_5f1c[0] = g_subIni_8.GetPrivateProfileInt(section, "NbMedals2ndCross", 0);
        m_patrols[career][idx].m_5f38 = g_subIni_8.GetPrivateProfileInt(section, "PromotionsNb", 0);
        m_patrols[career][idx].m_5f40 = g_subIni_8.GetPrivateProfileYesNo(section, "AssignQual", false);
        m_patrols[career][idx].m_6dd4 = g_subIni_8.GetPrivateProfileInt(section, "NbDaysInBase", 0);
        g_daysAtBase = m_patrols[career][idx].m_6dd4;
        if (idx > 0) {
            sprintf(section, "PATROL %03d", idx - 1);
            if (g_daysAtBase < g_patrolsIni.GetPrivateProfileInt(section, "NbDaysInBase", 0))
                g_daysAtBase = m_nbDaysInBase;
            else
                g_daysAtBase = 0;
        }
        g_subIni_8.Destroy();
    }
    m_yearIdx = g_startYear - 1939;
    strcpy(m_subUnitName, m_patrols[career][idx].m_subName);
    // Career record idx from the backup Careers_0.cfg, then the date-dependent career state.
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers_0.cfg", GetUserPath(), g_PlayerName);
    g_careers0Ini_0j.Destroy();
    g_careers0Ini_0j.CreateIniData(path);
    bool stabRecRead = false;       // A3-G1-03 (b): record idx was read from Careers_0.cfg
    int stabPort[STAB_PORT_N];      // A3-G1-39
    bool stabPortOk = false;
    if (g_careers0Ini_0j.FileExist(path)) {
        ReadCareerSectionFile(idx, &g_careers0Ini_0j);
        stabRecRead = true;
        if (STAB_FIX(FixPortTorpedoLoadout)) {      // A3-G1-39: the arrangement made in port for this patrol
            char text[768];
            sprintf(section, "CAREER %03d", idx);
            text[0] = 0;
            g_careers0Ini_0j.GetPrivateProfileString(section, "PortTorpedoLoadout", "", text, sizeof(text));
            text[sizeof(text) - 1] = 0;
            stabPortOk = StabPortParse(text, StabPortRenown(m_careers[career][idx].m_renown), stabPort) != 0;
        }
        g_careers0Ini_0j.Destroy();
    }
    if (STAB_FIX(FixPortTorpedoLoadout))            // A3-G1-39: the torpedo page rebuilds its room for this record
        StabPortLoadoutLoaded(idx, stabPortOk ? stabPort : 0);
    UpdateCareerAfterDays();
    // The boat as recorded: conning tower, guns, upgrades, E01/E02, renown, medals, port, torpedo loads.
    g_PlayerRank = m_careers[career][idx].m_rank;
    m_coningTower = m_careers[career][idx].m_3cc[0];
    for (i = 0; i < 6; i++)
        m_guns[i + 1] = m_careers[career][idx].m_3cc[i + 1];
    for (i = 0; i < 10; i++)
        m_upgrades[i] = m_careers[career][idx].m_3cc[i + 7];
    for (i = 10; i < 12; i++)     // ALB, TAR (a single 12-trip loop is not unrolled)
        m_upgrades[i] = m_careers[career][idx].m_3cc[i + 7];
    {
        // slot: scratch (E0x copy counter), then the crew slot found
        int slot;
        for (slot = 0; slot < 2; slot++)
            strcpy(m_e0[slot], m_careers[career][idx].m_e0[slot]);
        if (mode != 1) {
            if (idx == 0) {
                g_PlayerRenown = m_patrols[career][0].m_renown;
                g_playerExperience = 0;
            } else {
                g_PlayerRenown = m_careers[career][idx].m_renown;
                g_playerExperience = m_careers[career][idx].m_experience;
            }
        } else if (stabRecRead && STAB_FIX(FixNewCareerCancel)) {
            // A3-G1-03 part (b) (B, FixNewCareerCancel): mode 1 restores rank, emblem and renown but left the
            // experience global as it was: zeroed by "New career" (PageCareerNew.cpp), or the previous player's after
            // a change of player (PageSetPlayerName.cpp).  The record just read from Careers_0.cfg has the value
            // (::SaveCareer writes it with this section: CareerUtils.cpp `RECS.m_experience = g_playerExperience`).
            g_playerExperience = m_careers[career][idx].m_experience;
        }
        for (i = 0; i < 10; i++)
            g_PlayerMedals[i] = m_careers[career][idx].m_medals[i];

        m_crtPort = m_careers[career][idx].m_16c;
        if (m_careers[career][idx].m_16c != m_careers[career][idx].m_168 - 750)
            m_crtPort = -1;
        if (m_crtPort == -1) {   // port does not match the base: the recorded departure point (long/lat/heading) is carried over
            if (idx > 0) {
                m_careers[career][idx - 1].m_170 = m_careers[career][idx].m_170;
                m_careers[career][idx - 1].m_178 = m_careers[career][idx].m_178;
                m_careers[career][idx - 1].m_180 = m_careers[career][idx].m_180;
            } else {
                m_careers[career][idx].m_170 = m_departurePointLong;
                m_careers[career][idx].m_178 = m_departurePointLat;
                m_careers[career][idx].m_departurePointHeading = m_departurePointHeading;
            }
        }

        m_tubeCounts[0] = m_careers[career][idx].m_448[0];
        for (i = 0; i < m_tubeCounts[0]; i++)
            m_foreTube[i] = m_careers[career][idx].m_foreTubeSlot[i];
        m_tubeCounts[1] = m_careers[career][idx].m_448[1];
        for (i = 0; i < m_tubeCounts[1]; i++)
            m_aftTubes[i] = m_careers[career][idx].m_aftTubesSlot[i];
        m_tubeCounts[2] = m_careers[career][idx].m_448[2];
        for (i = 0; i < m_tubeCounts[2]; i++)
            m_foreResIntern[i] = m_careers[career][idx].m_foreResInternSlot[i];
        m_tubeCounts[3] = m_careers[career][idx].m_448[3];
        for (i = 0; i < m_tubeCounts[3]; i++)
            m_foreResExtern[i] = m_careers[career][idx].m_foreResExternSlot[i];
        m_tubeCounts[4] = m_careers[career][idx].m_448[4];
        for (i = 0; i < m_tubeCounts[4]; i++)
            m_foreResExtra[i] = m_careers[career][idx].m_foreResExtraSlot[i];
        m_tubeCounts[5] = m_careers[career][idx].m_448[5];
        for (i = 0; i < m_tubeCounts[5]; i++)
            m_aftResIntern[i] = m_careers[career][idx].m_aftResInternSlot[i];
        m_tubeCounts[6] = m_careers[career][idx].m_448[6];
        for (i = 0; i < m_tubeCounts[6]; i++)
            m_aftResExtern[i] = m_careers[career][idx].m_aftResExternSlot[i];
        // the medals and promotions of the patrol so far
        for (i = 0; i < 7; i++)
            m_medalsInPatrol[i] = m_patrols[career][idx].m_5f1c[i];
        m_promotions = m_patrols[career][idx].m_5f38;
        m_assignQual = m_patrols[career][idx].m_5f40;

        // crew slots per compartment: the ids of the compartment's crew group
        for (i = 0; i < 11; i++) {
            int j;
            for (j = 0; j < 15; j++)
                m_compCrew[i][j] = -100;
            for (j = 0; j < m_comps[g_CampaignMode][i].m_count; j++)
                m_compCrew[i][j] = m_comps[g_CampaignMode][m_comps[g_CampaignMode][i].m_type].m_slots[j];
        }
        {
            int comp;
            for (comp = 1; comp < 7; comp++)
                CheckEquipmentCrewSlot(comp);
            // no crew slot for the qualifications of missing equipment
            slot = -1;
            comp = -1;
            quals[0] = 4;
            quals[1] = 0x29;
            quals[2] = 6;
            quals[3] = 0x28;
            quals[4] = 0x2a;
            quals[5] = 0x19;
            for (i = 0; i < 6; i++) {
                if (m_upgrades[i + 2] == -1) {
                    FindCrewSlotForQual(&comp, &slot, quals[i]);
                    if (comp != -1 && slot != -1)
                        m_compCrew[comp][slot] = -1;
                }
            }
            if (m_upgrades[4] == -1) {
                FindCrewSlotForQual(&comp, &slot, 3);
                if (comp != -1 && slot != -1)
                    m_compCrew[comp][slot] = -1;
            }
        }
    }
    if (mode == 1) {
        sprintf(crewFile, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d0.cfg", GetUserPath(), g_PlayerName, idx);
        LoadCrewFile(idx, crewFile);
    }
    UpdateCareerStatus();
    ::SaveCareer();
    m_281838 = false;
}

#undef GROUP_COMPARTMENT

// Restarts the career at patrol idx: drops the later patrols, reloads the career
// records and copies the state of record idx into the game (date, rank, renown, boat
// configuration, flotilla, compartment crew).
// FUNCTION: SH3 0x004ff730 (gi7: the first loop counts with its own `for (int i`, which sets the lea base/index order at 0x50003a as the gi5 zero-trip pin did (codegen-recipes items 82, 91); the pin is gone)
void CGameInfo::SetDatesForCareer(int idx, int)
{
    char section[32];
    int specialty[6];
    char file[1024];
    int career = m_curCareer;
    CheckIndex(career, idx, "SetDatesForCareer");
    m_1d9cf7 = 0;
    ReInitPatrolsFile(0);
    ReInitCareerFile(0);
    int nPatrols = idx + 1;
    int i;
    for (int i = idx + 1; i < m_curPatrol; i++) {
        ResetPatrol(career, i);
        ResetCareerRecord(career, i);
    }
    for (i = 0; i < nPatrols; i++)
        ReadCareerSectionFile(i, &g_careersIni);
    strcpy(g_PlayerName, m_careers[career][idx].m_name);
    m_curPatrol = nPatrols;
    g_patrolsIni.SetPrivateProfileInt("INIT", "Patrols", nPatrols, 0);
    g_patrolsIni.SaveFile(true);
    g_startMonth = m_careers[career][idx].m_14c[3];
    g_startDay = m_careers[career][idx].m_14c[4];
    g_startYear = m_careers[career][idx].m_14c[5];
    g_startMinute = m_patrols[career][idx].m_startMin;
    g_startHour = m_patrols[career][idx].m_startHour;
    g_PlayerRank = m_careers[career][idx].m_rank;
    bool anyFlotilla = false;
    for (i = 0; i < 10; i++)
        if (m_flotList[i] != -1)
            anyFlotilla = true;
    if (!anyFlotilla)
        UpdateAvailableFlotillas();
    {
        int flotilla = m_careers[career][idx].m_164;
        for (i = 0; i < 10; i++) {
            if (m_flotList[i] == -1)
                break;
            if (m_flotList[i] == flotilla)
                m_flotillaIdx = i;
        }
    }
    m_yearIdx = g_startYear - 1939;
    sprintf(section, "PATROL %03d", idx);
    m_patrols[career][idx].m_6dd4 = g_patrolsIni.GetPrivateProfileInt(section, "NbDaysInBase", 0);
    g_daysAtBase = m_patrols[career][idx].m_6dd4;
    AdvanceCareerDays(g_daysAtBase);
    strcpy(m_subUnitName, m_patrols[career][idx].m_subName);
    UpdateCareerAfterDays();
    m_startLocation = m_careers[career][idx].m_168 - 750;
    m_coningTower = m_careers[career][idx].m_3cc[0];
    for (i = 0; i < 6; i++)
        m_guns[i + 1] = m_careers[career][idx].m_3cc[i + 1];
    for (i = 0; i < 10; i++)
        m_upgrades[i] = m_careers[career][idx].m_3cc[i + 7];
    for (i = 10; i < 12; i++)
        m_upgrades[i] = m_careers[career][idx].m_3cc[i + 7];
    {
        int slot;
        for (slot = 0; slot < 2; slot++)
            strcpy(m_e0[slot], m_careers[career][idx].m_e0[slot]);
        g_CampaignMode = m_careers[career][idx].m_1c4;
        g_subVersion = m_careers[career][idx].m_1c8;
        for (i = 0; i < 7; i++)
            m_medalsInPatrol[i] = m_patrols[career][idx].m_5f1c[i];
        m_promotions = m_patrols[career][idx].m_5f38;
        m_assignQual = m_patrols[career][idx].m_5f40;
        g_PlayerRenown = m_careers[career][idx].m_renown;
        g_playerExperience = m_careers[career][idx].m_experience;
        for (i = 0; i < 10; i++)
            g_PlayerMedals[i] = m_careers[career][idx].m_medals[i];
        m_crtPort = m_careers[career][idx].m_16c;
        if (m_crtPort == -1) {
            if (idx > 0) {
                m_careers[career][idx - 1].m_170 = m_careers[career][idx].m_170;
                m_careers[career][idx - 1].m_178 = m_careers[career][idx].m_178;
                m_careers[career][idx - 1].m_180 = m_careers[career][idx].m_180;
            } else {
                m_departurePointLong = m_careers[career][idx].m_170;
                m_departurePointLat = m_careers[career][idx].m_178;
                m_departurePointHeading = m_careers[career][idx].m_departurePointHeading;
            }
        }
        m_tubeCounts[0] = m_careers[career][idx].m_448[0];
        for (i = 0; i < m_tubeCounts[0]; i++)
            m_foreTube[i] = m_careers[career][idx].m_foreTubeSlot[i];
        m_tubeCounts[1] = m_careers[career][idx].m_448[1];
        for (i = 0; i < m_tubeCounts[1]; i++)
            m_aftTubes[i] = m_careers[career][idx].m_aftTubesSlot[i];
        m_tubeCounts[2] = m_careers[career][idx].m_448[2];
        for (i = 0; i < m_tubeCounts[2]; i++)
            m_foreResIntern[i] = m_careers[career][idx].m_foreResInternSlot[i];
        m_tubeCounts[3] = m_careers[career][idx].m_448[3];
        for (i = 0; i < m_tubeCounts[3]; i++)
            m_foreResExtern[i] = m_careers[career][idx].m_foreResExternSlot[i];
        m_tubeCounts[4] = m_careers[career][idx].m_448[4];
        for (i = 0; i < m_tubeCounts[4]; i++)
            m_foreResExtra[i] = m_careers[career][idx].m_foreResExtraSlot[i];
        m_tubeCounts[5] = m_careers[career][idx].m_448[5];
        for (i = 0; i < m_tubeCounts[5]; i++)
            m_aftResIntern[i] = m_careers[career][idx].m_aftResInternSlot[i];
        m_tubeCounts[6] = m_careers[career][idx].m_448[6];
        for (i = 0; i < m_tubeCounts[6]; i++)
            m_aftResExtern[i] = m_careers[career][idx].m_aftResExternSlot[i];
        strcpy(m_patrolArea, m_patrols[career][idx].m_patrolArea);
        {
            int comp;
            for (comp = 0; comp < 11; comp++) {
                for (i = 0; i < 15; i++)
                    m_compCrew[comp][i] = -100;
                for (i = 0; i < m_comps[g_CampaignMode][comp].m_count; i++)
                    m_compCrew[comp][i] = m_comps[g_CampaignMode][m_comps[g_CampaignMode][comp].m_type].m_slots[i];
            }
            // free the slots of the specialists whose equipment the boat does not carry
            slot = -1;
            comp = -1;
            specialty[0] = 4;
            specialty[1] = 0x29;
            specialty[2] = 6;
            specialty[3] = 0x28;
            specialty[4] = 0x2a;
            specialty[5] = 0x19;
            for (i = 0; i < 6; i++) {
                if (m_upgrades[i + 2] == -1) {
                    FindCrewSlotForQual(&comp, &slot, specialty[i]);
                    if (comp != -1 && slot != -1)
                        m_compCrew[comp][slot] = -1;
                }
            }
            if (m_upgrades[4] == -1) {
                FindCrewSlotForQual(&comp, &slot, 3);
                if (comp != -1 && slot != -1)
                    m_compCrew[comp][slot] = -1;
            }
        }
    }
    for (i = 1; i < 7; i++)
        CheckEquipmentCrewSlot(i);
    sprintf(file, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d.cfg", GetUserPath(), g_PlayerName, idx);
    LoadCrewFile(idx, file);
}
__forceinline void DatedCrewReport(CGameInfo *, CGameSim *, int, int, int, long, long);
// FUNCTION: SH3 0x00500210 (logic fix: the crew message is queued only with the log entry, DatedCrewReport)
bool CGameInfo::OnHit(SRayHit *hit)
{
    amun_Torpedo *src = (amun_Torpedo *)hit->m_pSource;
    if (src->m_pA0 && hit->m_pBody && ((obj_Hydro *)hit->m_pBody)->m_p) {   // a torpedo hit on an enemy unit before the end of its run (distance run below its range): hit counters + crew report 0x255
        int side = ((obj_Hydro *)hit->m_pBody)->m_p->m_nSide, mine = m_side;
        if ((mine == 2 && side == 1) || (mine == 1 && side == 2)) {
            if (src->m_vFC[2] < src->m_vFC[1]) {
                m_1fea70++;
                m_1feaa0++;
                { long date, time; GetDateTimeFromSystemTime(&m_sim->m_time, &date, &time); DatedCrewReport(this, m_sim, 0x255, 2, 0, date, time); }
            }
        }
    }
    return false;
}
// Saves career record idx to Careers.cfg and (crew) the crew to Crew_Career_<idx>.cfg.
// FUNCTION: SH3 0x004f0250
void CGameInfo::SaveCareer(int idx, bool crew)
{
    char path[1024];
    SaveCareerSection(idx, 1, &g_careersIni);
    if (crew) {
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d.cfg", GetUserPath(), g_PlayerName, idx);
        SaveCrewFile(idx, path);
    }
}
// Re-opens Careers.cfg of the player (or of the named player); grows the career records by 25 slots when needed and reads the file.
// FUNCTION: SH3 0x004f02c0
void CGameInfo::ReInitCareerFile(const char *player)
{
    char path[1024];
    char dir[1024];
    SCareer *tmp[111];
    g_careersIni.Destroy();
    int career = m_curCareer;
    CheckIndex(career, m_curPatrol, "ReInitCareerFile");
    if (player == 0) {
        unsigned short cwd[130] = { 0 };    // (sic: zeroed as 130 words)
        GetCurrentDirectoryA(260, (char *)cwd);
        sprintf(dir, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), g_PlayerName);
        if (chdir(dir) == -1) {
            mkdir(dir);
            chdir(dir);
        }
        chdir((char *)cwd);
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
        g_careersIni.CreateIniData(path);
    } else {
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), player);
        g_careersIni.CreateIniData(path);
    }
    if (g_careersIni.FileExist(path)) {
        if (m_curPatrol >= m_nCareerSlots) {   // (the EngAlloc line numbers below are literals: the original's)
        int i;
        for (i = 0; i < 111; i++)
            tmp[i] = new(__FILE__, 2185) SCareer[STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25)];   // SIM-201: at least m_curPatrol + 1 records; the reset covers the new records of this table
        for (i = 0; i < 111; i++)
            memcpy(tmp[i], m_careers[i], m_nCareerSlots * sizeof(SCareer));
        for (i = 0; i < 111; i++)
            delete[] m_careers[i];
        for (i = 0; i < 111; i++)
            m_careers[i] = new(__FILE__, 2188) SCareer[STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25)];
        for (i = 0; i < 111; i++)
            memcpy(m_careers[i], tmp[i], m_nCareerSlots * sizeof(SCareer));
        for (i = 0; i < 111; i++)
            delete[] tmp[i];
        for (i = 0; i < 111; i++)
            for (int j = STAB_SEL(m_nCareerSlots, m_nPatrols); j < STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nPatrols + 25); j++)
                ResetCareerRecord(i, j);
        g_careersIni.SetPrivateProfileInt("INIT", "Size", STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25), 0);
        g_careersIni.SaveFile(false);
        }
        ReadCareerFile();
    } else
        ResetCareerRecord(career, m_curPatrol);
}

// Re-creates Patrols.cfg of the player (or of the named player); grows the patrol
// records by 25 slots when needed and reads the file.
// FUNCTION: SH3 0x004f05c0
void CGameInfo::ReInitPatrolsFile(const char *player)
{
    SPatrol *tmp[111];
    char path[1024];
    char dir[1024];
    g_patrolsIni.Destroy();
    unsigned short cwd[130] = { 0 };    // (sic: zeroed as 130 words)
    GetCurrentDirectoryA
(260, (char *)cwd);
    int career = m_curCareer;
    CheckIndex(career, m_curPatrol, "ReInitPatrolsFile");
    if (player == 0) {
        sprintf(dir, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), g_PlayerName);
        if (chdir(dir) == -1) {
            mkdir(dir);
            chdir(dir);
        }
        chdir((char *)cwd);
        GetCurrentDirectoryA(260, (char *)cwd);
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
        g_patrolsIni.CreateIniData(path);
    } else {
        sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), player);
        g_patrolsIni.CreateIniData(path);
    }
    if (g_patrolsIni.FileExist(path)) {
        m_curPatrol = g_patrolsIni.GetPrivateProfileInt("INIT", "Patrols", 0);
        if (m_curPatrol >= m_nPatrols) {
        int i;
        for (i = 0; i < 111; i++)
            tmp[i] = new(__FILE__, 2271) SPatrol[STAB_SEL((m_curPatrol + 1 > m_nPatrols + 25 ? m_curPatrol + 1 : m_nPatrols + 25), m_nPatrols + 25)];   // SIM-201: at least m_curPatrol + 1 records
        for (i = 0; i < 111; i++)
            memcpy(tmp[i], m_patrols[i], m_nPatrols * sizeof(SPatrol));
        for (i = 0; i < 111; i++)
            delete[] m_patrols[i];
        for (i = 0; i < 111; i++)
            m_patrols[i] = new(__FILE__, 2274) SPatrol[STAB_SEL((m_curPatrol + 1 > m_nPatrols + 25 ? m_curPatrol + 1 : m_nPatrols + 25), m_nPatrols + 25)];
        for (i = 0; i < 111; i++)
            memcpy(m_patrols[i], tmp[i], m_nPatrols * sizeof(SPatrol));
        for (i = 0; i < 111; i++)
            delete[] tmp[i];
        for (i = 0; i < 111; i++)
            for (int j = STAB_SEL(m_nPatrols, m_nPatrols); j < STAB_SEL((m_curPatrol + 1 > m_nPatrols + 25 ? m_curPatrol + 1 : m_nPatrols + 25), m_nPatrols + 25); j++)
                ResetPatrol(i, j);
        g_patrolsIni.SetPrivateProfileInt("INIT", "Size", STAB_SEL((m_curPatrol + 1 > m_nPatrols + 25 ? m_curPatrol + 1 : m_nPatrols + 25), m_nPatrols + 25), 0);
        g_patrolsIni.SaveFile(false);
        }
        ReadPatrolsFile(m_curPatrol, player == 0);
    } else {
        ResetCareerRecord(career, m_curPatrol);
        m_curPatrol = 0;
        // A3-G2-19: a named profile without Patrols.cfg (the career-list scan) kept whatever patrol record the
        // slot held before (the statement above is ReInitCareerFile's; Init's own else resets patrol 0).  Only for
        // the named-profile calls: the in-career refreshes (player == 0) stay as they are.
        STAB_DO(if (player != 0) ResetPatrol(career, 0))
    }
}

// Scans <user>/data/Cfg/Careers for the career folders (g_nbCareer), drops the folders
// without a Careers file when there are more than 110 and re-initialises the
// Patrols.cfg/Careers.cfg of every other player, then those of the current one.
// FUNCTION: SH3 0x004f0920
void CGameInfo::LoadCareerList()
{
    int last = -1;
    char cwd[260];              // SIM-206 correction: 1.4b's buffer is 512 bytes (getcwd([esp+0x244], 0x104), dir at +0x444)
    char dir[1024];
    char names[100][50];
    _finddata_t fd;
    getcwd(cwd, 260);           // (was cwd[256] + getcwd(cwd, 256) when on: failed for a 256..259-char cwd, chdir(cwd) then used garbage)
    sprintf(dir, "%s/data/Cfg/Careers", GetUserPath());
    int res = chdir(dir);
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && (fd.attrib & _A_SUBDIR)) {
            chdir(fd.name);
            STAB_DO(int stabPrev = last; CountCareerFiles(&last); if (last != stabPrev) { last = stabPrev; if (stabPrev + 1 < 100 && strlen(fd.name) < 50) { last = stabPrev + 1; strcpy(names[last], fd.name); } }) STAB_ORIG(CountCareerFiles(&last))   // SIM-206: a name only for a counted folder, at most 100 (names[100][50])
            chdir("../");
            STAB_ORIG(strcpy(names[last], fd.name))
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    if (last == -1)
        g_nbCareer = 0;
    else
        g_nbCareer = last + 1;
    if (res == 0)
        chdir(cwd);
    m_curCareer = 0;
    if (g_nbCareer > 110) {
        char cwd2[260];         // SIM-206 correction: getcwd is told 260 (1.4b 0x4f0920: cwd2 is the 256 bytes F+0x33c .. F+0x43c in front of the dead `dir`; getcwd is told 0x104 there too, the 4 bytes over go into `dir`)
        char dir2[1024];
        char path[1024];
        _finddata_t fd2;
        getcwd(cwd2, 260);
        sprintf(dir2, "%s/data/Cfg/Careers", GetUserPath());
        res = chdir(dir2);
        long h2 = _findfirst("*", &fd2);
        if (h2 == -1) {
            _findclose(h2);
            return;
        }
        do {
            if (strcmp(fd2.name, ".") != 0 && strcmp(fd2.name, "..") != 0 && (fd2.attrib & _A_SUBDIR)) {
                chdir(fd2.name);
                if (!HasCareersFile()) {
                    chdir("../");
                    sprintf(path, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), fd2.name);
                    DeleteFolder(path);
                } else
                    chdir("../");
            }
        } while (_findnext(h2, &fd2) == 0);
        _findclose(h2);
        if (res == 0)
            chdir(cwd2);
        LoadCareerList();
    }
    // A3-G2-18 (B, FixProfileScanKeepsRank): reading the other profiles' files (for the career list) runs
    // ReadCareerFile, which copies each profile's rank into g_PlayerRank and its medals into g_PlayerMedals; a
    // current player without a finished patrol then kept the last other profile's rank (main menu title, written
    // to main.cfg) and, with a career file but no patrol, its medals.  Fixed: the rank is the one the caller had
    // (Init: main.cfg [PLAYER] Rank) and the medals start as "none" before the player's own files are read.
    int keepRank = g_PlayerRank;
    for (int i = 0; i < g_nbCareer; i++) {
        if (strcmp(names[i], g_PlayerName) != 0) {
            ReInitPatrolsFile(names[i]);
            ReInitCareerFile(names[i]);
            m_curCareer++;
        }
    }
    if (STAB_FIX(FixProfileScanKeepsRank)) {
        g_PlayerRank = keepRank;
        for (int mk = 0; mk < 10; mk++)
            g_PlayerMedals[mk] = -1;
    }
    ReInitPatrolsFile(g_PlayerName);
    ReInitCareerFile(g_PlayerName);
}
#define GI_SCS_PINS for (int zq0 = 0; zq0 < 0; zq0++) ; for (int zq1 = 0; zq1 < 0; zq1++) ; for (int zq2 = 0; zq2 < 0; zq2++) ; for (int zq3 = 0; zq3 < 0; zq3++) ; for (int zq4 = 0; zq4 < 0; zq4++) ; for (int zq5 = 0; zq5 < 0; zq5++) ; for (int zq6 = 0; zq6 < 0; zq6++) ; for (int zq7 = 0; zq7 < 0; zq7++) ; for (int zq8 = 0; zq8 < 0; zq8++) ; for (int zq9 = 0; zq9 < 0; zq9++) ; for (int zq10 = 0; zq10 < 0; zq10++) ; for (int zq11 = 0; zq11 < 0; zq11++) ; for (int zq12 = 0; zq12 < 0; zq12++) ; for (int zq13 = 0; zq13 < 0; zq13++) ; for (int zq14 = 0; zq14 < 0; zq14++) ; for (int zq15 = 0; zq15 < 0; zq15++) ; for (int zq16 = 0; zq16 < 0; zq16++) ; for (int zq17 = 0; zq17 < 0; zq17++) ; for (int zq18 = 0; zq18 < 0; zq18++) ; for (int zq19 = 0; zq19 < 0; zq19++) ; for (int zq20 = 0; zq20 < 0; zq20++) ; for (int zq21 = 0; zq21 < 0; zq21++) ; for (int zq22 = 0; zq22 < 0; zq22++) ; for (int zq23 = 0; zq23 < 0; zq23++) ;  // FITTED (gi8): 24 zero-trip loops, each with its own counter; no code. SaveCareerSection needs >= 23 more IL locals than its source has for sh3.exe's lea/add choice (item 92)
// FUNCTION: SH3 0x004e4940 (gi8: the flotilla-loop `lea ecx,[edi+iv]` / `add iv,edi` choice and the operand orders after it follow the number of IL locals (codegen-recipes item 92): GI_SCS_PINS before SaveFile supplies them)
void CGameInfo::SaveCareerSection(int idx, int flag, CIniFile *ini)
{
    int career;
    char section[36];
    char key[256];
    int fl, e0, z, u, at, m, ft, aft, fri, fre, frx, ari, are, eq;    // one counter per loop
    ini->SetPrivateProfileInt("INIT", "Careers", m_curPatrol, 0);
    ini->SetPrivateProfileInt("INIT", "Size", m_nCareerSlots, 0);
    career = m_curCareer;
    CheckIndex(career, idx, "SaveCareersCfgSection");
    sprintf(section, "CAREER %03d", idx);
    ini->SetPrivateProfileInt(section, "CareerNumber", m_careers[career][idx].m_careerNumber, 0);
    ini->SetPrivateProfileInt(section, "Patrols", m_careers[career][idx].m_patrols, 0);
    ini->SetPrivateProfileFloat(section, "TonnageSunk", m_careers[career][idx].m_tonnageSunk, 0);
    ini->SetPrivateProfileFloat(section, "MerchantTotalTonnage", m_careers[career][idx].m_merchantTotalTonnage, 0);
    ini->SetPrivateProfileFloat(section, "WarshipsTotalTonnage", m_careers[career][idx].m_warshipsTotalTonnage, 0);
    ini->SetPrivateProfileInt(section, "ShipsSunkNb", m_careers[career][idx].m_shipsSunkNb, 0);
    ini->SetPrivateProfileInt(section, "MerchantTotalShipsSunk", m_careers[career][idx].m_merchantTotalShipsSunk, 0);
    ini->SetPrivateProfileInt(section, "WarshipsTotalShipsSunk", m_careers[career][idx].m_warshipsTotalShipsSunk, 0);
    ini->SetPrivateProfileInt(section, "PatrolCraftSunk", m_careers[career][idx].m_patrolCraftSunk, 0);
    ini->SetPrivateProfileInt(section, "CorvetteSunk", m_careers[career][idx].m_corvetteSunk, 0);
    ini->SetPrivateProfileInt(section, "FrigateSunk", m_careers[career][idx].m_frigateSunk, 0);
    ini->SetPrivateProfileInt(section, "DestroyerEscortSunk", m_careers[career][idx].m_destroyerEscortSunk, 0);
    ini->SetPrivateProfileInt(section, "DestroyerSunk", m_careers[career][idx].m_destroyerSunk, 0);
    ini->SetPrivateProfileInt(section, "MineSweeperSunk", m_careers[career][idx].m_mineSweeperSunk, 0);
    ini->SetPrivateProfileInt(section, "LightCruiserSunk", m_careers[career][idx].m_lightCruiserSunk, 0);
    ini->SetPrivateProfileInt(section, "HeavyCruiserSunk", m_careers[career][idx].m_heavyCruiserSunk, 0);
    ini->SetPrivateProfileInt(section, "EscortCarrierSunk", m_careers[career][idx].m_escortCarrierSunk, 0);
    ini->SetPrivateProfileInt(section, "AircraftCarrierSunk", m_careers[career][idx].m_aircraftCarrierSunk, 0);
    ini->SetPrivateProfileInt(section, "BattleCruiserSunk", m_careers[career][idx].m_battleCruiserSunk, 0);
    ini->SetPrivateProfileInt(section, "BattleShipSunk", m_careers[career][idx].m_battleShipSunk, 0);
    ini->SetPrivateProfileInt(section, "MineLayingShipSunk", m_careers[career][idx].m_mineLayingShipSunk, 0);
    ini->SetPrivateProfileInt(section, "AuxiliaryCruiserSunk", m_careers[career][idx].m_auxiliaryCruiserSunk, 0);
    ini->SetPrivateProfileInt(section, "PlanesDownNb", m_careers[career][idx].m_planesDownNb, 0);
    ini->SetPrivateProfileInt(section, "NbFlot", m_careers[career][idx].m_nbFlot, 0);
    strcpy(m_careers[career][idx].m_name, g_PlayerName);
    ini->SetPrivateProfileString(section, "PlayerName", m_careers[career][idx].m_name, 0);
    m_careers[career][idx].m_rank = g_PlayerRank;
    ini->SetPrivateProfileInt(section, "PlayerRank", m_careers[career][idx].m_rank, 0);
    ini->SetPrivateProfileInt(section, "StartMonth", m_careers[career][idx].m_14c[0], 0);
    ini->SetPrivateProfileInt(section, "StartDay", m_careers[career][idx].m_14c[1], 0);
    ini->SetPrivateProfileInt(section, "StartYear", m_careers[career][idx].m_14c[2], 0);
    ini->SetPrivateProfileInt(section, "CrtMonth", m_careers[career][idx].m_14c[3], 0);
    ini->SetPrivateProfileInt(section, "CrtDay", m_careers[career][idx].m_14c[4], 0);
    ini->SetPrivateProfileInt(section, "CrtYear", m_careers[career][idx].m_14c[5], 0);
    ini->SetPrivateProfileInt(section, "CrtFlotilla", m_careers[career][idx].m_164, 0);
    ini->SetPrivateProfileInt(section, "CrtBase", m_careers[career][idx].m_168, 0);
    ini->SetPrivateProfileInt(section, "CrtPort", m_careers[career][idx].m_16c, 0);
    ini->SetPrivateProfileString(section, "PortName", m_careers[career][idx].m_portName, 0);
    ini->SetPrivateProfileDouble(section, "DeparturePointLong", m_careers[career][idx].m_170, 0);
    ini->SetPrivateProfileDouble(section, "DeparturePointLat", m_careers[career][idx].m_178, 0);
    ini->SetPrivateProfileFloat(section, "DeparturePointHeading", m_careers[career][idx].m_departurePointHeading, 0);
    for (fl = 0; fl < m_careers[career][idx].m_nbFlot; fl++) {
        sprintf(key, "Flotilla%d", fl);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_flotillas[fl].m_flotilla, 0);
        sprintf(key, "NbPatrolsInFlotilla%d", fl);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_flotillas[fl].m_nbPatrolsInFlotilla, 0);
        sprintf(key, "StartYearInFlotilla%d", fl);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_flotillas[fl].m_startYearInFlotilla, 0);
        sprintf(key, "StartMonthInFlotilla%d", fl);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_flotillas[fl].m_startMonthInFlotilla, 0);
        sprintf(key, "StartDayInFlotilla%d", fl);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_flotillas[fl].m_startDayInFlotilla, 0);
    }
    for (e0 = 0; e0 < 2; e0++) {
        sprintf(key, "E0%d", e0 + 1);
        ini->SetPrivateProfileString(section, key, m_careers[career][idx].m_e0[e0], 0);
    }
    ini->SetPrivateProfileInt(section, "OffDead", m_careers[career][idx].m_1b8, 0);
    ini->SetPrivateProfileInt(section, "PODead", m_careers[career][idx].m_1bc, 0);
    ini->SetPrivateProfileInt(section, "SeamenDead", m_careers[career][idx].m_1c0, 0);
    ini->SetPrivateProfileInt(section, "SubType", m_careers[career][idx].m_1c4, 0);
    ini->SetPrivateProfileInt(section, "SubVersion", m_careers[career][idx].m_1c8, 0);
    char z01Keys[7][5] = { "Z01", "M01", "A01", "A02", "S01", "S02", "S03" };
    for (z = 0; z < 7; z++)
        ini->SetPrivateProfileInt(section, z01Keys[z], m_careers[career][idx].m_z01[z], 0);
    char upgKeys[10][50] = { "SuperChargerUpg", "BatteriesUpg", "HydrophoneUpg", "SonarUpg", "RadarUpg",
        "RadarWarningReceiverUpg", "Decoy_LauncherUpg", "SnorkelUpg", "SonarCoatingsUpg", "RadarCoatingsUpg" };
    for (u = 0; u < 10; u++)
        ini->SetPrivateProfileInt(section, upgKeys[u], m_careers[career][idx].m_upg[u], 0);
    char albTarKeys[2][5] = { "ALB", "TAR" };
    for (at = 0; at < 2; at++)
        ini->SetPrivateProfileInt(section, albTarKeys[at], m_careers[career][idx].m_albTar[at], 0);
    ini->SetPrivateProfileInt(section, "ForeTubes", m_careers[career][idx].m_foreTubes, 0);
    ini->SetPrivateProfileInt(section, "AftTubes", m_careers[career][idx].m_aftTubes, 0);
    ini->SetPrivateProfileInt(section, "ForeResIntern", m_careers[career][idx].m_foreResIntern, 0);
    ini->SetPrivateProfileInt(section, "ForeResExtern", m_careers[career][idx].m_foreResExtern, 0);
    ini->SetPrivateProfileInt(section, "ForeResExtra", m_careers[career][idx].m_foreResExtra, 0);
    ini->SetPrivateProfileInt(section, "AftResIntern", m_careers[career][idx].m_aftResIntern, 0);
    ini->SetPrivateProfileInt(section, "AftResExtern", m_careers[career][idx].m_aftResExtern, 0);
    ini->SetPrivateProfileFloat(section, "Renown", m_careers[career][idx].m_renown, 0);
    ini->SetPrivateProfileBool(section, "Finished", m_careers[career][idx].m_5c8, 0);
    ini->SetPrivateProfileBool(section, "WarOver", m_careers[career][idx].m_5c9, 0);
    ini->SetPrivateProfileFloat(section, "Experience", m_careers[career][idx].m_experience, 0);
    for (m = 0; m < 10; m++) {
        sprintf(key, "Medal%d", m);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_medals[m], 0);
    }
    for (ft = 0; ft < m_careers[career][idx].m_foreTubes; ft++) {
        sprintf(key, "ForeTube%d", ft);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_foreTubeSlot[ft], 0);
    }
    for (aft = 0; aft < m_careers[career][idx].m_aftTubes; aft++) {
        sprintf(key, "AftTubes%d", aft);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_aftTubesSlot[aft], 0);
    }
    for (fri = 0; fri < m_careers[career][idx].m_foreResIntern; fri++) {
        sprintf(key, "ForeResIntern%d", fri);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_foreResInternSlot[fri], 0);
    }
    for (fre = 0; fre < m_careers[career][idx].m_foreResExtern; fre++) {
        sprintf(key, "ForeResExtern%d", fre);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_foreResExternSlot[fre], 0);
    }
    for (frx = 0; frx < m_careers[career][idx].m_foreResExtra; frx++) {
        sprintf(key, "ForeResExtra%d", frx);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_foreResExtraSlot[frx], 0);
    }
    for (ari = 0; ari < m_careers[career][idx].m_aftResIntern; ari++) {
        sprintf(key, "AftResIntern%d", ari);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_aftResInternSlot[ari], 0);
    }
    for (are = 0; are < m_careers[career][idx].m_aftResExtern; are++) {
        sprintf(key, "AftResExtern%d", are);
        ini->SetPrivateProfileInt(section, key, m_careers[career][idx].m_aftResExternSlot[are], 0);
    }
    // A3-G1-39 (B, FixPortTorpedoLoadout, default 0): the arrangement made in port, in the working file's record
    // of the current patrol (::SaveCareer: flag 0, Careers_0.cfg).  "0" when there is none, so that a key left by
    // an earlier course of the career does not stay.  Off: the key is not written (and not removed).
    if (flag == 0 && idx == m_curPatrol && STAB_FIX(FixPortTorpedoLoadout)) {
        int port[STAB_PORT_N];
        char text[768];
        if (StabPortLoadoutGet(idx, port)) {
            int n = sprintf(text, "1,%d", StabPortRenown(m_careers[career][idx].m_renown));
            for (int pk = 0; pk < STAB_PORT_N; pk++)
                n += sprintf(text + n, ",%d", port[pk]);
        } else
            strcpy(text, "0");
        ini->SetPrivateProfileString(section, "PortTorpedoLoadout", text, 0);
    }
    char equipment[44][50] = { "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna",
        "Hydrophone", "LRRadio", "Radar", "MainPump", "FuelTank", "StarboardDieselEngine", "PortDieselEngine",
        "StarboardElectricEngine", "PortElectricEngine", "Compressor", "BowTorpedoTubes", "BowDivePlanes",
        "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes", "RudderFort",
        "RudderStarboard", "PropellerFort", "PropellerStarboard", "DeckGun", "Snorkel", "FlakGun1", "FlakGun2",
        "FlakGun3", "ActiveSonar", "StarboardCreepElectricEngine", "PortCreepElectricEngine",
        "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4", "BowTorpedoTubes2",
        "BowTorpedoTubes3", "BowTorpedoTubes4", "BowTorpedoTubes5", "BowTorpedoTubes6",
        "RadarWarningReceiver", "Sonar", "Decoy_Launcher", "Hydrophones_Receivers" };
    for (eq = 0; eq < 44; eq++)
        ini->SetPrivateProfileFloat(section, equipment[eq], m_careers[career][idx].m_equipment[eq], 0);
    GI_SCS_PINS ini->SaveFile(false);    // GI_SCS_PINS: FITTED (gi8), see the #define above the function
}

// Reads the [PATROL %03d] sections 0..count-1 of Patrols.cfg into the patrol records of
// the current career (the mirror of SavePatrolsSection).  own: the file of the current
// player; the flotilla base of each patrol is then brought up to date.
// FUNCTION: SH3 0x004e7090
void CGameInfo::ReadPatrolsFile(int count, bool own)
{
    char section[36];
    char key[36];
    int i, j, k, l, m, n, s;
    int career = m_curCareer;
    CheckIndex(career, count, "ReadPatrolsFile");
    for (int idx = 0; idx < count; idx++) {
        sprintf(section, "PATROL %03d", idx);
        m_patrols[career][idx].m_patrolNumber = g_patrolsIni.GetPrivateProfileInt(section, "PatrolNumber", -1);
        m_patrols[career][idx].m_startYear = g_patrolsIni.GetPrivateProfileInt(section, "StartYear", 0);
        m_patrols[career][idx].m_startMonth = g_patrolsIni.GetPrivateProfileInt(section, "StartMonth", 0);
        m_patrols[career][idx].m_startDay = g_patrolsIni.GetPrivateProfileInt(section, "StartDay", 0);
        m_patrols[career][idx].m_startHour = g_patrolsIni.GetPrivateProfileInt(section, "StartHour", 0);
        m_patrols[career][idx].m_startMin = g_patrolsIni.GetPrivateProfileInt(section, "StartMin", 0);
        m_patrols[career][idx].m_endYear = g_patrolsIni.GetPrivateProfileInt(section, "EndYear", 0);
        m_patrols[career][idx].m_endMonth = g_patrolsIni.GetPrivateProfileInt(section, "EndMonth", 0);
        m_patrols[career][idx].m_endDay = g_patrolsIni.GetPrivateProfileInt(section, "EndDay", 0);
        m_patrols[career][idx].m_endHour = g_patrolsIni.GetPrivateProfileInt(section, "EndHour", 0);
        m_patrols[career][idx].m_endMin = g_patrolsIni.GetPrivateProfileInt(section, "EndMin", 0);
        m_patrols[career][idx].m_realYear = g_patrolsIni.GetPrivateProfileInt(section, "RealYear", 0);
        m_patrols[career][idx].m_realMonth = g_patrolsIni.GetPrivateProfileInt(section, "RealMonth", 0);
        m_patrols[career][idx].m_realDay = g_patrolsIni.GetPrivateProfileInt(section, "RealDay", 0);
        m_patrols[career][idx].m_realHour = g_patrolsIni.GetPrivateProfileInt(section, "RealHour", 0);
        m_patrols[career][idx].m_realMin = g_patrolsIni.GetPrivateProfileInt(section, "RealMin", 0);
        m_patrols[career][idx].m_startLocation = g_patrolsIni.GetPrivateProfileInt(section, "StartLocation", 0);
        m_patrols[career][idx].m_endLocation = g_patrolsIni.GetPrivateProfileInt(section, "EndLocation", 0);
        m_patrols[career][idx].m_flotilla = g_patrolsIni.GetPrivateProfileInt(section, "Flotilla", 0); CP_PATROL_READ(m_patrols[career][idx].m_endYear, m_patrols[career][idx].m_flotilla)   // (community-patch build: stiebler.null_grid_fix)
        if (own)
            UpdateFlotillaBase(career, idx);
        m_patrols[career][idx].m_subType = g_patrolsIni.GetPrivateProfileInt(section, "SubType", 0);
        m_patrols[career][idx].m_subVersion = g_patrolsIni.GetPrivateProfileInt(section, "SubVersion", 0);
        g_patrolsIni.GetPrivateProfileString(section, "SubName", "", m_patrols[career][idx].m_subName, 0x13);
        g_patrolsIni.GetPrivateProfileString(section, "PatrolArea", "", m_patrols[career][idx].m_patrolArea, 9);
        m_patrols[career][idx].m_tonnage = g_patrolsIni.GetPrivateProfileFloat(section, "TonnageSunk", 0);
        m_patrols[career][idx].m_merchantTonnageSunk = g_patrolsIni.GetPrivateProfileFloat(section, "MerchantTonnageSunk", 0);
        m_patrols[career][idx].m_warshipTonnageSunk = g_patrolsIni.GetPrivateProfileFloat(section, "WarshipTonnageSunk", 0);
        m_patrols[career][idx].m_kills = g_patrolsIni.GetPrivateProfileInt(section, "ShipsSunkNb", 0);
        m_patrols[career][idx].m_merchantShipsSunkNb = g_patrolsIni.GetPrivateProfileInt(section, "MerchantShipsSunkNb", 0);
        m_patrols[career][idx].m_warShipsSunkNb = g_patrolsIni.GetPrivateProfileInt(section, "WarShipsSunkNb", 0);
        m_patrols[career][idx].m_088[0] = g_patrolsIni.GetPrivateProfileInt(section, "PatrolCraftSunkNb", 0);
        m_patrols[career][idx].m_088[1] = g_patrolsIni.GetPrivateProfileInt(section, "CorvetteSunkNb", 0);
        m_patrols[career][idx].m_088[2] = g_patrolsIni.GetPrivateProfileInt(section, "FrigateSunkNb", 0);
        m_patrols[career][idx].m_088[3] = g_patrolsIni.GetPrivateProfileInt(section, "DestroyerEscortSunkNb", 0);
        m_patrols[career][idx].m_088[4] = g_patrolsIni.GetPrivateProfileInt(section, "DestroyerSunkNb", 0);
        m_patrols[career][idx].m_088[5] = g_patrolsIni.GetPrivateProfileInt(section, "MineSweeperSunkNb", 0);
        m_patrols[career][idx].m_088[6] = g_patrolsIni.GetPrivateProfileInt(section, "LightCruiserSunkNb", 0);
        m_patrols[career][idx].m_088[7] = g_patrolsIni.GetPrivateProfileInt(section, "HeavyCruiserSunkNb", 0);
        m_patrols[career][idx].m_088[8] = g_patrolsIni.GetPrivateProfileInt(section, "EscortCarrierSunkNb", 0);
        m_patrols[career][idx].m_088[9] = g_patrolsIni.GetPrivateProfileInt(section, "AircraftCarrierSunkNb", 0);
        m_patrols[career][idx].m_088[10] = g_patrolsIni.GetPrivateProfileInt(section, "BattleCruiserSunkNb", 0);
        m_patrols[career][idx].m_088[11] = g_patrolsIni.GetPrivateProfileInt(section, "BattleShipSunkNb", 0);
        m_patrols[career][idx].m_088[12] = g_patrolsIni.GetPrivateProfileInt(section, "MineLayingShipSunkNb", 0);
        m_patrols[career][idx].m_088[13] = g_patrolsIni.GetPrivateProfileInt(section, "AuxiliaryCruiserSunkNb", 0);

        int warSunk[14] = {
            m_patrols[career][idx].m_088[0], m_patrols[career][idx].m_088[1],
            m_patrols[career][idx].m_088[2], m_patrols[career][idx].m_088[3],
            m_patrols[career][idx].m_088[4], m_patrols[career][idx].m_088[5],
            m_patrols[career][idx].m_088[6], m_patrols[career][idx].m_088[7],
            m_patrols[career][idx].m_088[8], m_patrols[career][idx].m_088[9],
            m_patrols[career][idx].m_088[10], m_patrols[career][idx].m_088[11],
            m_patrols[career][idx].m_088[12], m_patrols[career][idx].m_088[13]
        };
        for (i = 0; i < 14; i++) {
            for (j = 0; j < STAB_SEL(StabClamp(warSunk[i], 0, 20), warSunk[i]); j++) {   // SIM-214
                sprintf(key, "WarShipsSide%d_%d", i, j);
                m_patrols[career][idx].m_0c0[i][j] = g_patrolsIni.GetPrivateProfileInt(section, key, 0);
                sprintf(key, "ClassNameWarShips%d_%d", i, j);
                g_patrolsIni.GetPrivateProfileString(section, key, "", m_patrols[career][idx].m_classNameWarShips[i][j], 0x1d);
            }
        }

        char merchantKeys[4][50] = { "SupplyShipNb", "FuelTankerNb", "CargoShipNb", "TroopTransportNb" };
        for (k = 0; k < 4; k++) {
            m_patrols[career][idx].m_289c[k] = g_patrolsIni.GetPrivateProfileInt(section, merchantKeys[k], 0);
            for (l = 0; l < STAB_SEL(StabClamp(m_patrols[career][idx].m_289c[k], 0, 20), m_patrols[career][idx].m_289c[k]); l++) {   // SIM-214
                sprintf(key, "MerchantShipsSide%d_%d", k, l);
                m_patrols[career][idx].m_merchantShipsSide[k][l] = g_patrolsIni.GetPrivateProfileInt(section, key, 0);
                sprintf(key, "ClassNameMerchant%d_%d", k, l);
                g_patrolsIni.GetPrivateProfileString(section, key, "", m_patrols[career][idx].m_classNameMerchant[k][l], 0x1d);
            }
        }

        char aircraftKeys[7][50] = {
            "FighterAircraftNb", "BomberAircraftNb", "DiveBomberAircraftNb", "TorpedoBomberAircraftNb",
            "ScoutAircraftNb", "HelicopterNb", "AirENVIRONMENTALNb"
        };
        for (m = 0; m < 7; m++) {
            m_patrols[career][idx].m_334c[m] = g_patrolsIni.GetPrivateProfileInt(section, aircraftKeys[m], 0);
            for (n = 0; n < STAB_SEL(StabClamp(m_patrols[career][idx].m_334c[m], 0, 20), m_patrols[career][idx].m_334c[m]); n++) {   // SIM-214
                sprintf(key, "AircraftSide%d_%d", m, n);
                m_patrols[career][idx].m_aircraftSide[m][n] = g_patrolsIni.GetPrivateProfileInt(section, key, 0);
                sprintf(key, "ClassNameAircraft%d_%d", m, n);
                g_patrolsIni.GetPrivateProfileString(section, key, "", m_patrols[career][idx].m_classNameAircraft[m][n], 0x1d);
            }
        }

        m_patrols[career][idx].m_2898 = g_patrolsIni.GetPrivateProfileYesNo(section, "CompletedPatrol", false);
        m_patrols[career][idx].m_patrolGridObjCompleted = g_patrolsIni.GetPrivateProfileYesNo(section, "PatrolGridObjCompleted", false);
        m_patrols[career][idx].m_reachGridObjCompleted = g_patrolsIni.GetPrivateProfileYesNo(section, "ReachGridObjCompleted", false);
        for (s = 0; s < STAB_SEL(StabClamp(m_patrols[career][idx].m_kills, 0, 100), m_patrols[career][idx].m_kills); s++) {   // SIM-214: m_sunkShips[100]
            sprintf(key, "ShipSunkName%d", s);
            g_patrolsIni.GetPrivateProfileString(section, key, "", m_patrols[career][idx].m_sunkShips[s].m_name, 0x1d);
            sprintf(key, "ShipSunkClassName%d", s);
            g_patrolsIni.GetPrivateProfileString(section, key, "", m_patrols[career][idx].m_sunkShips[s].m_class, 0x1d);
            sprintf(key, "ShipSunkTonnage%d", s);
            m_patrols[career][idx].m_sunkShips[s].m_tonnage = g_patrolsIni.GetPrivateProfileFloat(section, key, 0);
        }
        m_patrols[career][idx].m_5f00[0] = g_patrolsIni.GetPrivateProfileInt(section, "PlanesDownNb", 0);
        m_patrols[career][idx].m_5f00[1] = g_patrolsIni.GetPrivateProfileInt(section, "OffDead", 0);
        m_patrols[career][idx].m_5f00[2] = g_patrolsIni.GetPrivateProfileInt(section, "PODead", 0);
        m_patrols[career][idx].m_5f00[3] = g_patrolsIni.GetPrivateProfileInt(section, "SeamenDead", 0);
        m_patrols[career][idx].m_5f00[4] = g_patrolsIni.GetPrivateProfileInt(section, "OffWounded", 0);
        m_patrols[career][idx].m_5f00[5] = g_patrolsIni.GetPrivateProfileInt(section, "POWounded", 0);
        m_patrols[career][idx].m_5f00[6] = g_patrolsIni.GetPrivateProfileInt(section, "SeamenWounded", 0);
        m_patrols[career][idx].m_5f1c[6] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedalsWounded", 0);
        m_patrols[career][idx].m_5f1c[5] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedalsUboat", 0);
        m_patrols[career][idx].m_5f1c[4] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedalsFront", 0);
        m_patrols[career][idx].m_5f1c[3] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedalsKnights", 0);
        m_patrols[career][idx].m_5f1c[2] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedalsGerman", 0);
        m_patrols[career][idx].m_5f1c[1] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedals1stCross", 0);
        m_patrols[career][idx].m_5f1c[0] = g_patrolsIni.GetPrivateProfileInt(section, "NbMedals2ndCross", 0);
        m_patrols[career][idx].m_5f38 = g_patrolsIni.GetPrivateProfileInt(section, "PromotionsNb", 0);
        m_patrols[career][idx].m_5f40 = g_patrolsIni.GetPrivateProfileYesNo(section, "AssignQual", false);
        m_patrols[career][idx].m_nSaves = g_patrolsIni.GetPrivateProfileInt(section, "NbSaves", -1);
        // (sic: read from the submarine file, written to Patrols.cfg)  A3-G2-17: with the fixes on, from Patrols.cfg like its neighbours
        m_patrols[career][idx].m_6dd4 = STAB_SEL(g_patrolsIni, g_subIni_8).GetPrivateProfileInt(section, "NbDaysInBase", 0);
        m_patrols[career][idx].m_5f44 = g_patrolsIni.GetPrivateProfileFloat(section, "HullIntegrity", 100.0f);
        m_patrols[career][idx].m_renown = g_patrolsIni.GetPrivateProfileFloat(section, "DeltaRenown", 0);
        m_patrols[career][idx].m_6dd0 = g_patrolsIni.GetPrivateProfileYesNo(section, "ChangedRank", false);
    }
}
// End of patrol: every crew member aboard gains experience 1 (completed) + ships sunk + aircraft / 3 + tonnage / 10000 t.
// FUNCTION: SH3 0x004e8510
void CGameInfo::EvolveCrewExperience()
{
    int patrol = m_curPatrol;
    int career = m_curCareer;
    CheckIndex(patrol, patrol, "EvolveCrewExperience");
    // no SPatrol pointer local: each test re-forms m_patrols[career][patrol] (pointer then lives in ecx, as in sh3.exe)
    int bonus = 0;
    if (m_patrols[career][patrol].m_2898)
        bonus = 1;
    if (m_patrols[career][patrol].m_kills)
        bonus += m_patrols[career][patrol].m_kills;
    if (m_patrols[career][patrol].m_5f00[0])
        bonus += m_patrols[career][patrol].m_5f00[0] / 3;
    if (m_patrols[career][patrol].m_tonnage > 10000.0f)
        bonus += (int)m_patrols[career][patrol].m_tonnage / 10000;
    for (int i = 0; i < 121; i++)
        if (g_crew[i].id != -1)
            g_crew[i].m_exp += bonus;
}

// Medals of the last patrol: renown thresholds (medals 4..10), three patrols with the
// flag and a 10000 t patrol (1), undamaged returns (2, 3); mirrored in g_PlayerMedals.
// FUNCTION: SH3 0x004e86a0 (gi7: the first reset loop, the block 7/9 loops and the medal copy count with their own `for (int i` (codegen-recipes item 91: the two `lea` operand orders follow the number of IL locals); was STUB: 2 B: two `lea r,[a+b]` operand orders in the block 8/9 sums; frame slots now the original's with the block 8 loop's own `for (int i`; rebuilt from sh3.exe: -1 per medal block, medal loop of 7; FITTED: nFull/nIntact also count block 7)
void CGameInfo::PlayerAwardMedals()
{
    int career = m_curCareer;
    int last = m_curPatrol - 1;
    CheckIndex(career, last, "PlayerAwardMedals");
    float renown = 0;
    int i;
    for (int i = 0; i < 7; i++)
        m_careers[career][last].m_medals[i] = -1;
    for (i = 0; i < m_curPatrol; i++)
        renown += m_careers[career][i].m_experience;
    // A3-G2-03 (B, FixMedalExperienceSum, default 0): m_experience ("Experience") is already the running total at the end
    // of each patrol, so the loop above adds totals up (500 + 1500 per patrol: 2000, 5500, 10500, ..).  Fixed: the
    // total itself.  Off by default: the thresholds of stock and GWX (MedalScore up to 80000) are played against
    // the sum.  (The fixed test has a loop of its own: the original's compares keep the sum in its x87 register,
    // docs/stability/FLOAT_RESTORE.md.)
    if (STAB_FIX(FixMedalExperienceSum) && last >= 0) {
        float total = m_careers[career][last].m_experience;
        for (i = 0; i < 7; i++)
            if (total >= m_medalRenown[i])
                m_careers[career][last].m_medals[i] = 4 + i;
    } else {
        for (i = 0; i < 7; i++)
            if (renown >= m_medalRenown[i])
                m_careers[career][last].m_medals[i] = 4 + i;
    }
    m_careers[career][last].m_medals[7] = -1;
    int nFull = 0, nIntact = 0;   // FITTED: block 7 reuses the block 8/9 counters (sh3.exe slot sharing)
    for (int i = 0; i < last + 1; i++) {
        if (m_patrols[career][i].m_2898)
            nFull++;
        if (m_patrols[career][i].m_tonnage >= 10000.0f)
            nIntact++;
    }
    if (nFull >= 3 && nIntact)
        m_careers[career][last].m_medals[7] = 1;
    m_careers[career][last].m_medals[8] = -1;
    nFull = 0, nIntact = 0;
    for (int i = 0; i < last + 1; i++) {
        if (m_patrols[career][i].m_2898 && m_patrols[career][i].m_5f44 == 100.0f)
            nFull++;
        if (m_patrols[career][i].m_2898 && m_patrols[career][i].m_5f00[3] + m_patrols[career][i].m_5f00[2] + m_patrols[career][i].m_5f00[1] == 0)
            nIntact++;

    }
    if (nFull >= 2 && nIntact >= 2)
        m_careers[career][last].m_medals[8] = 2;
    m_careers[career][last].m_medals[9] = -1;
    nFull = 0;
    nIntact = 0;
    for (int i = 0; i < last + 1; i++) {
        if (m_patrols[career][i].m_2898 && m_patrols[career][i].m_5f44 == 100.0f)
            nFull++;
        if (m_patrols[career][i].m_2898 && m_patrols[career][i].m_5f00[3] + m_patrols[career][i].m_5f00[2] + m_patrols[career][i].m_5f00[1] == 0)
            nIntact++;

    }
    if (nFull >= 4 && nIntact >= 4)
        m_careers[career][last].m_medals[9] = 3;
// Summary of the medal slots m_medals[] (value = medal id, -1: not awarded):
//   [0..6]  medals 4..10 once the summed per-patrol experience/renown value (SCareer m_experience,
//           all patrols so far) reaches MedalScore%d (m_medalRenown[i]);
//   [7]     medal 1: at least 3 completed patrols and one patrol of >= 10000 t;
//   [8]     medal 2: at least 2 completed patrols with hull integrity 100 and at least 2
//           completed patrols without dead crew;
//   [9]     medal 3: the same with 4 patrols each.
// (Counted over patrols 0..last of the current career; the result is copied to
// g_PlayerMedals.)
//
//
    for (int i = 0; i < 10; i++)
        g_PlayerMedals[i] = m_careers[career][last].m_medals[i];
}
// Reads the [CAREER %03d] section idx of ini (Careers.cfg or its backup) into career record idx (the mirror of SaveCareerSection).
// FUNCTION: SH3 0x004e8e90
void CGameInfo::ReadCareerSectionFile(int idx, CIniFile *ini)
{
    int career = m_curCareer;
    char section[36];
    char key[100];
    // one counter per loop (shared counters give other spill slots)
    int fl, e0, z, u, at, m, ft, aft, fri, fre, frx, ari, are, eq;
    sprintf(section, "CAREER %03d", idx);
    CheckIndex(career, idx, "ReadCareerSectionFile");
    m_careers[career][idx].m_careerNumber = ini->GetPrivateProfileInt(section, "CareerNumber", 0);
    m_careers[career][idx].m_patrols = ini->GetPrivateProfileInt(section, "Patrols", 0);
    m_careers[career][idx].m_tonnageSunk = ini->GetPrivateProfileFloat(section, "TonnageSunk", 0);
    m_careers[career][idx].m_merchantTotalTonnage = ini->GetPrivateProfileFloat(section, "MerchantTotalTonnage", 0);
    m_careers[career][idx].m_warshipsTotalTonnage = ini->GetPrivateProfileFloat(section, "WarshipsTotalTonnage", 0);
    m_careers[career][idx].m_shipsSunkNb = ini->GetPrivateProfileInt(section, "ShipsSunkNb", 0);
    m_careers[career][idx].m_merchantTotalShipsSunk = ini->GetPrivateProfileInt(section, "MerchantTotalShipsSunk", 0);
    m_careers[career][idx].m_warshipsTotalShipsSunk = ini->GetPrivateProfileInt(section, "WarshipsTotalShipsSunk", 0);
    ini->GetPrivateProfileString(section, "PlayerName", "", m_careers[career][idx].m_name, 0x1d);
    m_careers[career][idx].m_rank = ini->GetPrivateProfileInt(section, "PlayerRank", 10);
    m_careers[career][idx].m_14c[0] = ini->GetPrivateProfileInt(section, "StartMonth", 0);
    m_careers[career][idx].m_14c[1] = ini->GetPrivateProfileInt(section, "StartDay", 0);
    m_careers[career][idx].m_14c[2] = ini->GetPrivateProfileInt(section, "StartYear", 0);
    m_careers[career][idx].m_14c[3] = ini->GetPrivateProfileInt(section, "CrtMonth", 0);
    m_careers[career][idx].m_14c[4] = ini->GetPrivateProfileInt(section, "CrtDay", 0);
    m_careers[career][idx].m_14c[5] = ini->GetPrivateProfileInt(section, "CrtYear", 0);
    m_careers[career][idx].m_164 = ini->GetPrivateProfileInt(section, "CrtFlotilla", 0);
    m_careers[career][idx].m_168 = ini->GetPrivateProfileInt(section, "CrtBase", 0);
    m_careers[career][idx].m_16c = ini->GetPrivateProfileInt(section, "CrtPort", 0);
    ini->GetPrivateProfileString(section, "PortName", "", m_careers[career][idx].m_portName, 0x32);
    m_careers[career][idx].m_170 = ini->GetPrivateProfileDouble(section, "DeparturePointLong", 0.0);
    m_careers[career][idx].m_178 = ini->GetPrivateProfileDouble(section, "DeparturePointLat", 0.0);
    m_careers[career][idx].m_departurePointHeading = ini->GetPrivateProfileFloat(section, "DeparturePointHeading", 0);
    m_careers[career][idx].m_patrolCraftSunk = ini->GetPrivateProfileInt(section, "PatrolCraftSunk", 0);
    m_careers[career][idx].m_corvetteSunk = ini->GetPrivateProfileInt(section, "CorvetteSunk", 0);
    m_careers[career][idx].m_frigateSunk = ini->GetPrivateProfileInt(section, "FrigateSunk", 0);
    m_careers[career][idx].m_destroyerEscortSunk = ini->GetPrivateProfileInt(section, "DestroyerEscortSunk", 0);
    m_careers[career][idx].m_destroyerSunk = ini->GetPrivateProfileInt(section, "DestroyerSunk", 0);
    m_careers[career][idx].m_mineSweeperSunk = ini->GetPrivateProfileInt(section, "MineSweeperSunk", 0);
    m_careers[career][idx].m_lightCruiserSunk = ini->GetPrivateProfileInt(section, "LightCruiserSunk", 0);
    m_careers[career][idx].m_heavyCruiserSunk = ini->GetPrivateProfileInt(section, "HeavyCruiserSunk", 0);
    m_careers[career][idx].m_escortCarrierSunk = ini->GetPrivateProfileInt(section, "EscortCarrierSunk", 0);
    m_careers[career][idx].m_aircraftCarrierSunk = ini->GetPrivateProfileInt(section, "AircraftCarrierSunk", 0);
    m_careers[career][idx].m_battleCruiserSunk = ini->GetPrivateProfileInt(section, "BattleCruiserSunk", 0);
    m_careers[career][idx].m_battleShipSunk = ini->GetPrivateProfileInt(section, "BattleShipSunk", 0);
    m_careers[career][idx].m_mineLayingShipSunk = ini->GetPrivateProfileInt(section, "MineLayingShipSunk", 0);
    m_careers[career][idx].m_auxiliaryCruiserSunk = ini->GetPrivateProfileInt(section, "AuxiliaryCruiserSunk", 0);
    m_careers[career][idx].m_planesDownNb = ini->GetPrivateProfileInt(section, "PlanesDownNb", 0);
    m_careers[career][idx].m_nbFlot = ini->GetPrivateProfileInt(section, "NbFlot", 0);
    for (fl = 0; fl < m_careers[career][idx].m_nbFlot; fl++) {
        sprintf(key, "Flotilla%d", fl);
        m_careers[career][idx].m_flotillas[fl].m_flotilla = ini->GetPrivateProfileInt(section, key, 0);
        sprintf(key, "NbPatrolsInFlotilla%d", fl);
        m_careers[career][idx].m_flotillas[fl].m_nbPatrolsInFlotilla = ini->GetPrivateProfileInt(section, key, 0);
        sprintf(key, "StartYearInFlotilla%d", fl);
        m_careers[career][idx].m_flotillas[fl].m_startYearInFlotilla = ini->GetPrivateProfileInt(section, key, 0);
        sprintf(key, "StartMonthInFlotilla%d", fl);
        m_careers[career][idx].m_flotillas[fl].m_startMonthInFlotilla = ini->GetPrivateProfileInt(section, key, 0);
        sprintf(key, "StartDayInFlotilla%d", fl);
        m_careers[career][idx].m_flotillas[fl].m_startDayInFlotilla = ini->GetPrivateProfileInt(section, key, 0);
    }
    for (e0 = 0; e0 < 2; e0++) {
        sprintf(key, "E0%d", e0 + 1);
        ini->GetPrivateProfileString(section, key, "NULL", m_careers[career][idx].m_e0[e0], 0xff);
    }
    m_careers[career][idx].m_1b8 = ini->GetPrivateProfileInt(section, "OffDead", 0);
    m_careers[career][idx].m_1bc = ini->GetPrivateProfileInt(section, "PODead", 0);
    m_careers[career][idx].m_1c0 = ini->GetPrivateProfileInt(section, "SeamenDead", 0);
    m_careers[career][idx].m_1c4 = ini->GetPrivateProfileInt(section, "SubType", 0);
    m_careers[career][idx].m_1c8 = ini->GetPrivateProfileInt(section, "SubVersion", 0);
    char z01Keys[7][5] = { "Z01", "M01", "A01", "A02", "S01", "S02", "S03" };
    for (z = 0; z < 7; z++)
        m_careers[career][idx].m_z01[z] = ini->GetPrivateProfileInt(section, z01Keys[z], 0);
    char upgKeys[10][50] = { "SuperChargerUpg", "BatteriesUpg", "HydrophoneUpg", "SonarUpg", "RadarUpg",
        "RadarWarningReceiverUpg", "Decoy_LauncherUpg", "SnorkelUpg", "SonarCoatingsUpg", "RadarCoatingsUpg" };
    for (u = 0; u < 10; u++)
        m_careers[career][idx].m_upg[u] = ini->GetPrivateProfileInt(section, upgKeys[u], 0);
    char albTarKeys[2][5] = { "ALB", "TAR" };
    for (at = 0; at < 2; at++)
        m_careers[career][idx].m_albTar[at] = ini->GetPrivateProfileInt(section, albTarKeys[at], 0);
    m_careers[career][idx].m_foreTubes = ini->GetPrivateProfileInt(section, "ForeTubes", 0);
    m_careers[career][idx].m_aftTubes = ini->GetPrivateProfileInt(section, "AftTubes", 0);
    m_careers[career][idx].m_foreResIntern = ini->GetPrivateProfileInt(section, "ForeResIntern", 0);
    m_careers[career][idx].m_foreResExtern = ini->GetPrivateProfileInt(section, "ForeResExtern", 0);
    m_careers[career][idx].m_foreResExtra = ini->GetPrivateProfileInt(section, "ForeResExtra", 0);
    m_careers[career][idx].m_aftResIntern = ini->GetPrivateProfileInt(section, "AftResIntern", 0);
    m_careers[career][idx].m_aftResExtern = ini->GetPrivateProfileInt(section, "AftResExtern", 0);
    m_careers[career][idx].m_renown = ini->GetPrivateProfileFloat(section, "Renown", 0);
    m_careers[career][idx].m_5c8 = ini->GetPrivateProfileBool(section, "Finished", false);
    m_careers[career][idx].m_5c9 = ini->GetPrivateProfileBool(section, "WarOver", false);
    m_careers[career][idx].m_experience = ini->GetPrivateProfileFloat(section, "Experience", 0);
    for (m = 0; m < 10; m++) {
        sprintf(key, "Medal%d", m);
        m_careers[career][idx].m_medals[m] = ini->GetPrivateProfileInt(section, key, -1);
        g_PlayerMedals[m] = m_careers[career][idx].m_medals[m];
    }
    for (ft = 0; ft < m_careers[career][idx].m_foreTubes; ft++) {
        sprintf(key, "ForeTube%d", ft);
        m_careers[career][idx].m_foreTubeSlot[ft] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (aft = 0; aft < m_careers[career][idx].m_aftTubes; aft++) {
        sprintf(key, "AftTubes%d", aft);
        m_careers[career][idx].m_aftTubesSlot[aft] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (fri = 0; fri < m_careers[career][idx].m_foreResIntern; fri++) {
        sprintf(key, "ForeResIntern%d", fri);
        m_careers[career][idx].m_foreResInternSlot[fri] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (fre = 0; fre < m_careers[career][idx].m_foreResExtern; fre++) {
        sprintf(key, "ForeResExtern%d", fre);
        m_careers[career][idx].m_foreResExternSlot[fre] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (frx = 0; frx < m_careers[career][idx].m_foreResExtra; frx++) {
        sprintf(key, "ForeResExtra%d", frx);
        m_careers[career][idx].m_foreResExtraSlot[frx] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (ari = 0; ari < m_careers[career][idx].m_aftResIntern; ari++) {
        sprintf(key, "AftResIntern%d", ari);
        m_careers[career][idx].m_aftResInternSlot[ari] = ini->GetPrivateProfileInt(section, key, -1);
    }
    for (are = 0; are < m_careers[career][idx].m_aftResExtern; are++) {
        sprintf(key, "AftResExtern%d", are);
        m_careers[career][idx].m_aftResExternSlot[are] = ini->GetPrivateProfileInt(section, key, -1);
    }
    char equipment[44][50] = { "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna",
        "Hydrophone", "LRRadio", "Radar", "MainPump", "FuelTank", "StarboardDieselEngine", "PortDieselEngine",
        "StarboardElectricEngine", "PortElectricEngine", "Compressor", "BowTorpedoTubes", "BowDivePlanes",
        "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes", "RudderFort",
        "RudderStarboard", "PropellerFort", "PropellerStarboard", "DeckGun", "Snorkel", "FlakGun1", "FlakGun2",
        "FlakGun3", "ActiveSonar", "StarboardCreepElectricEngine", "PortCreepElectricEngine",
        "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4", "BowTorpedoTubes2",
        "BowTorpedoTubes3", "BowTorpedoTubes4", "BowTorpedoTubes5", "BowTorpedoTubes6",
        "RadarWarningReceiver", "Sonar", "Decoy_Launcher", "Hydrophones_Receivers" };
    for (eq = 0; eq < 44; eq++)
        m_careers[career][idx].m_equipment[eq] = ini->GetPrivateProfileFloat(section, equipment[eq], 0);
}
#define GI_RCF_PINS for (int zq0 = 0; zq0 < 0; zq0++) ; for (int zq1 = 0; zq1 < 0; zq1++) ; for (int zq2 = 0; zq2 < 0; zq2++) ; for (int zq3 = 0; zq3 < 0; zq3++) ; for (int zq4 = 0; zq4 < 0; zq4++) ; for (int zq5 = 0; zq5 < 0; zq5++) ; for (int zq6 = 0; zq6 < 0; zq6++) ; for (int zq7 = 0; zq7 < 0; zq7++) ; for (int zq8 = 0; zq8 < 0; zq8++) ; for (int zq9 = 0; zq9 < 0; zq9++) ; for (int zq10 = 0; zq10 < 0; zq10++) ; for (int zq11 = 0; zq11 < 0; zq11++) ; for (int zq12 = 0; zq12 < 0; zq12++) ; for (int zq13 = 0; zq13 < 0; zq13++) ; for (int zq14 = 0; zq14 < 0; zq14++) ; for (int zq15 = 0; zq15 < 0; zq15++) ; for (int zq16 = 0; zq16 < 0; zq16++) ; for (int zq17 = 0; zq17 < 0; zq17++) ; for (int zq18 = 0; zq18 < 0; zq18++) ; for (int zq19 = 0; zq19 < 0; zq19++) ; for (int zq20 = 0; zq20 < 0; zq20++) ; for (int zq21 = 0; zq21 < 0; zq21++) ; for (int zq22 = 0; zq22 < 0; zq22++) ; for (int zq23 = 0; zq23 < 0; zq23++) ; for (int zq24 = 0; zq24 < 0; zq24++) ; for (int zq25 = 0; zq25 < 0; zq25++) ; for (int zq26 = 0; zq26 < 0; zq26++) ; for (int zq27 = 0; zq27 < 0; zq27++) ; for (int zq28 = 0; zq28 < 0; zq28++) ; for (int zq29 = 0; zq29 < 0; zq29++) ; for (int zq30 = 0; zq30 < 0; zq30++) ; for (int zq31 = 0; zq31 < 0; zq31++) ; for (int zq32 = 0; zq32 < 0; zq32++) ; for (int zq33 = 0; zq33 < 0; zq33++) ; for (int zq34 = 0; zq34 < 0; zq34++) ; for (int zq35 = 0; zq35 < 0; zq35++) ; for (int zq36 = 0; zq36 < 0; zq36++) ; for (int zq37 = 0; zq37 < 0; zq37++) ; for (int zq38 = 0; zq38 < 0; zq38++) ; for (int zq39 = 0; zq39 < 0; zq39++) ; for (int zq40 = 0; zq40 < 0; zq40++) ; for (int zq41 = 0; zq41 < 0; zq41++) ; for (int zq42 = 0; zq42 < 0; zq42++) ; for (int zq43 = 0; zq43 < 0; zq43++) ; for (int zq44 = 0; zq44 < 0; zq44++) ; for (int zq45 = 0; zq45 < 0; zq45++) ; for (int zq46 = 0; zq46 < 0; zq46++) ; for (int zq47 = 0; zq47 < 0; zq47++) ; for (int zq48 = 0; zq48 < 0; zq48++) ; for (int zq49 = 0; zq49 < 0; zq49++) ; for (int zq50 = 0; zq50 < 0; zq50++) ; for (int zq51 = 0; zq51 < 0; zq51++) ; for (int zq52 = 0; zq52 < 0; zq52++) ; for (int zq53 = 0; zq53 < 0; zq53++) ; for (int zq54 = 0; zq54 < 0; zq54++) ; for (int zq55 = 0; zq55 < 0; zq55++) ; for (int zq56 = 0; zq56 < 0; zq56++) ; for (int zq57 = 0; zq57 < 0; zq57++) ; for (int zq58 = 0; zq58 < 0; zq58++) ; for (int zq59 = 0; zq59 < 0; zq59++) ; for (int zq60 = 0; zq60 < 0; zq60++) ; for (int zq61 = 0; zq61 < 0; zq61++) ; for (int zq62 = 0; zq62 < 0; zq62++) ; for (int zq63 = 0; zq63 < 0; zq63++) ; for (int zq64 = 0; zq64 < 0; zq64++) ; for (int zq65 = 0; zq65 < 0; zq65++) ; for (int zq66 = 0; zq66 < 0; zq66++) ; for (int zq67 = 0; zq67 < 0; zq67++) ; for (int zq68 = 0; zq68 < 0; zq68++) ; for (int zq69 = 0; zq69 < 0; zq69++) ; for (int zq70 = 0; zq70 < 0; zq70++) ; for (int zq71 = 0; zq71 < 0; zq71++) ; for (int zq72 = 0; zq72 < 0; zq72++) ; for (int zq73 = 0; zq73 < 0; zq73++) ; for (int zq74 = 0; zq74 < 0; zq74++) ; for (int zq75 = 0; zq75 < 0; zq75++) ; for (int zq76 = 0; zq76 < 0; zq76++) ; for (int zq77 = 0; zq77 < 0; zq77++) ; for (int zq78 = 0; zq78 < 0; zq78++) ; for (int zq79 = 0; zq79 < 0; zq79++) ; for (int zq80 = 0; zq80 < 0; zq80++) ; for (int zq81 = 0; zq81 < 0; zq81++) ; for (int zq82 = 0; zq82 < 0; zq82++) ; for (int zq83 = 0; zq83 < 0; zq83++) ; for (int zq84 = 0; zq84 < 0; zq84++) ; for (int zq85 = 0; zq85 < 0; zq85++) ; for (int zq86 = 0; zq86 < 0; zq86++) ; for (int zq87 = 0; zq87 < 0; zq87++) ; for (int zq88 = 0; zq88 < 0; zq88++) ; for (int zq89 = 0; zq89 < 0; zq89++) ; for (int zq90 = 0; zq90 < 0; zq90++) ; for (int zq91 = 0; zq91 < 0; zq91++) ; for (int zq92 = 0; zq92 < 0; zq92++) ; for (int zq93 = 0; zq93 < 0; zq93++) ; for (int zq94 = 0; zq94 < 0; zq94++) ; for (int zq95 = 0; zq95 < 0; zq95++) ;  // FITTED (gi8): 96 zero-trip loops, each with its own counter; no code (item 92: ReadCareerFile matches with 77..129 of them after its last statement)
// Reads the [CAREER %03d] sections of Careers.cfg into the records 0..m_curPatrol-1 of the
// current career; for the last one also loads Crew_Career_<n>.cfg and the player rank.
// FUNCTION: SH3 0x004eb490 (gi8: the medal and tube loops count with their own `for (int k` (sh3.exe keeps their counters in the flotilla IV's slot [esp+10h], the flotilla k alone in [esp+18h]); GI_RCF_PINS restores the IL-local count that the lea/add and `[a+b]` operand-order ties read, codegen-recipes item 92)
void CGameInfo::ReadCareerFile()
{
    char section[36];
    char key[1024];
    int career = m_curCareer;
    CheckIndex(career, m_curPatrol, "ReadCareerFile");
    for (int i = 0; i < m_curPatrol; i++) {
        sprintf(section, "CAREER %03d", i);
        m_careers[career][i].m_careerNumber = g_careersIni.GetPrivateProfileInt(section, "CareerNumber", 0);
        m_careers[career][i].m_patrols = g_careersIni.GetPrivateProfileInt(section, "Patrols", 0);
        m_careers[career][i].m_tonnageSunk = g_careersIni.GetPrivateProfileFloat(section, "TonnageSunk", 0.0f);
        m_careers[career][i].m_merchantTotalTonnage = g_careersIni.GetPrivateProfileFloat(section, "MerchantTotalTonnage", 0.0f);
        m_careers[career][i].m_warshipsTotalTonnage = g_careersIni.GetPrivateProfileFloat(section, "WarshipsTotalTonnage", 0.0f);
        m_careers[career][i].m_shipsSunkNb = g_careersIni.GetPrivateProfileInt(section, "ShipsSunkNb", 0);
        m_careers[career][i].m_merchantTotalShipsSunk = g_careersIni.GetPrivateProfileInt(section, "MerchantTotalShipsSunk", 0);
        m_careers[career][i].m_warshipsTotalShipsSunk = g_careersIni.GetPrivateProfileInt(section, "WarshipsTotalShipsSunk", 0);
        g_careersIni.GetPrivateProfileString(section, "PlayerName", "", m_careers[career][i].m_name, 29);
        m_careers[career][i].m_rank = g_careersIni.GetPrivateProfileInt(section, "PlayerRank", 10);
        m_careers[career][i].m_14c[0] = g_careersIni.GetPrivateProfileInt(section, "StartMonth", 0);
        m_careers[career][i].m_14c[1] = g_careersIni.GetPrivateProfileInt(section, "StartDay", 0);
        m_careers[career][i].m_14c[2] = g_careersIni.GetPrivateProfileInt(section, "StartYear", 0);
        m_careers[career][i].m_14c[3] = g_careersIni.GetPrivateProfileInt(section, "CrtMonth", 0);
        m_careers[career][i].m_14c[4] = g_careersIni.GetPrivateProfileInt(section, "CrtDay", 0);
        m_careers[career][i].m_14c[5] = g_careersIni.GetPrivateProfileInt(section, "CrtYear", 0);
        m_careers[career][i].m_164 = g_careersIni.GetPrivateProfileInt(section, "CrtFlotilla", 0);
        m_careers[career][i].m_168 = g_careersIni.GetPrivateProfileInt(section, "CrtBase", 0);
        m_careers[career][i].m_16c = g_careersIni.GetPrivateProfileInt(section, "CrtPort", 0);
        g_careersIni.GetPrivateProfileString(section, "PortName", "", m_careers[career][i].m_portName, 49);
        m_careers[career][i].m_patrolCraftSunk = g_careersIni.GetPrivateProfileInt(section, "PatrolCraftSunk", 0);
        m_careers[career][i].m_corvetteSunk = g_careersIni.GetPrivateProfileInt(section, "CorvetteSunk", 0);
        m_careers[career][i].m_frigateSunk = g_careersIni.GetPrivateProfileInt(section, "FrigateSunk", 0);
        m_careers[career][i].m_destroyerEscortSunk = g_careersIni.GetPrivateProfileInt(section, "DestroyerEscortSunk", 0);
        m_careers[career][i].m_destroyerSunk = g_careersIni.GetPrivateProfileInt(section, "DestroyerSunk", 0);
        m_careers[career][i].m_mineSweeperSunk = g_careersIni.GetPrivateProfileInt(section, "MineSweeperSunk", 0);
        m_careers[career][i].m_lightCruiserSunk = g_careersIni.GetPrivateProfileInt(section, "LightCruiserSunk", 0);
        m_careers[career][i].m_heavyCruiserSunk = g_careersIni.GetPrivateProfileInt(section, "HeavyCruiserSunk", 0);
        m_careers[career][i].m_escortCarrierSunk = g_careersIni.GetPrivateProfileInt(section, "EscortCarrierSunk", 0);
        m_careers[career][i].m_aircraftCarrierSunk = g_careersIni.GetPrivateProfileInt(section, "AircraftCarrierSunk", 0);
        m_careers[career][i].m_battleCruiserSunk = g_careersIni.GetPrivateProfileInt(section, "BattleCruiserSunk", 0);
        m_careers[career][i].m_battleShipSunk = g_careersIni.GetPrivateProfileInt(section, "BattleShipSunk", 0);
        m_careers[career][i].m_mineLayingShipSunk = g_careersIni.GetPrivateProfileInt(section, "MineLayingShipSunk", 0);
        m_careers[career][i].m_auxiliaryCruiserSunk = g_careersIni.GetPrivateProfileInt(section, "AuxiliaryCruiserSunk", 0);
        m_careers[career][i].m_058 = g_careersIni.GetPrivateProfileInt(section, "PlanesDownNb", 0);
        m_careers[career][i].m_05c = g_careersIni.GetPrivateProfileInt(section, "NbFlot", 0);
        int k;
        for (k = 0; k < m_careers[career][i].m_05c; k++) {
            sprintf(key, "Flotilla%d", k);
            m_careers[career][i].m_flotillas[k].m_flotilla = g_careersIni.GetPrivateProfileInt(section, key, 0);
            sprintf(key, "NbPatrolsInFlotilla%d", k);
            m_careers[career][i].m_flotillas[k].m_nbPatrolsInFlotilla = g_careersIni.GetPrivateProfileInt(section, key, 0);
            sprintf(key, "StartYearInFlotilla%d", k);
            m_careers[career][i].m_flotillas[k].m_startYearInFlotilla = g_careersIni.GetPrivateProfileInt(section, key, 0);
            sprintf(key, "StartMonthInFlotilla%d", k);
            m_careers[career][i].m_flotillas[k].m_startMonthInFlotilla = g_careersIni.GetPrivateProfileInt(section, key, 0);
            sprintf(key, "StartDayInFlotilla%d", k);
            m_careers[career][i].m_flotillas[k].m_startDayInFlotilla = g_careersIni.GetPrivateProfileInt(section, key, 0);
        }
        for (k = 0; k < 2; k++) {
            sprintf(key, "E0%d", k + 1);
            g_careersIni.GetPrivateProfileString(section, key, "NULL", m_careers[career][i].m_e0[k], 255);
        }
        m_careers[career][i].m_1b8 = g_careersIni.GetPrivateProfileInt(section, "OffDead", 0);
        m_careers[career][i].m_1bc = g_careersIni.GetPrivateProfileInt(section, "PODead", 0);
        m_careers[career][i].m_1c0 = g_careersIni.GetPrivateProfileInt(section, "SeamenDead", 0);
        m_careers[career][i].m_1c4 = g_careersIni.GetPrivateProfileInt(section, "SubType", 0);
        m_careers[career][i].m_1c8 = g_careersIni.GetPrivateProfileInt(section, "SubVersion", 0);
        char zoneKeys[7][5] = { "Z01", "M01", "A01", "A02", "S01", "S02", "S03" };
        for (k = 0; k < 7; k++)
            m_careers[career][i].m_3cc[k] = g_careersIni.GetPrivateProfileInt(section, zoneKeys[k], 0);
        char upgKeys[10][50] = {
            "SuperChargerUpg", "BatteriesUpg", "HydrophoneUpg", "SonarUpg", "RadarUpg",
            "RadarWarningReceiverUpg", "Decoy_LauncherUpg", "SnorkelUpg", "SonarCoatingsUpg", "RadarCoatingsUpg"
        };
        for (k = 0; k < 10; k++)
            m_careers[career][i].m_3cc[7 + k] = g_careersIni.GetPrivateProfileInt(section, upgKeys[k], 0);
        char flagKeys[2][5] = { "ALB", "TAR" };
        for (k = 0; k < 2; k++)
            m_careers[career][i].m_3cc[17 + k] = g_careersIni.GetPrivateProfileInt(section, flagKeys[k], 0);
        m_careers[career][i].m_448[0] = g_careersIni.GetPrivateProfileInt(section, "ForeTubes", 0);
        m_careers[career][i].m_448[1] = g_careersIni.GetPrivateProfileInt(section, "AftTubes", 0);
        m_careers[career][i].m_448[2] = g_careersIni.GetPrivateProfileInt(section, "ForeResIntern", 0);
        m_careers[career][i].m_448[3] = g_careersIni.GetPrivateProfileInt(section, "ForeResExtern", 0);
        m_careers[career][i].m_448[4] = g_careersIni.GetPrivateProfileInt(section, "ForeResExtra", 0);
        m_careers[career][i].m_448[5] = g_careersIni.GetPrivateProfileInt(section, "AftResIntern", 0);
        m_careers[career][i].m_448[6] = g_careersIni.GetPrivateProfileInt(section, "AftResExtern", 0);
        m_careers[career][i].m_renown = g_careersIni.GetPrivateProfileFloat(section, "Renown", 0.0f);
        m_careers[career][i].m_5c8 = g_careersIni.GetPrivateProfileBool(section, "Finished", false);
        m_careers[career][i].m_5c9 = g_careersIni.GetPrivateProfileBool(section, "WarOver", false);
        m_careers[career][i].m_experience = g_careersIni.GetPrivateProfileFloat(section, "Experience", 0.0f);
        for (int k = 0; k < 10; k++) {
            sprintf(key, "Medal%d", k);
            m_careers[career][i].m_medals[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
            g_PlayerMedals[k] = m_careers[career][i].m_medals[k];
        }
        for (int k = 0; k < m_careers[career][i].m_448[0]; k++) {
            sprintf(key, "ForeTube%d", k);
            m_careers[career][i].m_foreTubeSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[1]; k++) {
            sprintf(key, "AftTubes%d", k);
            m_careers[career][i].m_aftTubesSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[2]; k++) {
            sprintf(key, "ForeResIntern%d", k);
            m_careers[career][i].m_foreResInternSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[3]; k++) {
            sprintf(key, "ForeResExtern%d", k);
            m_careers[career][i].m_foreResExternSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[4]; k++) {
            sprintf(key, "ForeResExtra%d", k);
            m_careers[career][i].m_foreResExtraSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[5]; k++) {
            sprintf(key, "AftResIntern%d", k);
            m_careers[career][i].m_aftResInternSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        for (int k = 0; k < m_careers[career][i].m_448[6]; k++) {
            sprintf(key, "AftResExtern%d", k);
            m_careers[career][i].m_aftResExternSlot[k] = g_careersIni.GetPrivateProfileInt(section, key, -1);
        }
        char equipKeys[44][50] = {
            "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna", "Hydrophone",
            "LRRadio", "Radar", "MainPump", "FuelTank", "StarboardDieselEngine",
            "PortDieselEngine", "StarboardElectricEngine", "PortElectricEngine", "Compressor", "BowTorpedoTubes",
            "BowDivePlanes", "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes",
            "RudderFort", "RudderStarboard", "PropellerFort", "PropellerStarboard", "DeckGun",
            "Snorkel", "FlakGun1", "FlakGun2", "FlakGun3", "ActiveSonar",
            "StarboardCreepElectricEngine", "PortCreepElectricEngine", "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4",
            "BowTorpedoTubes2", "BowTorpedoTubes3", "BowTorpedoTubes4", "BowTorpedoTubes5", "BowTorpedoTubes6",
            "RadarWarningReceiver", "Sonar", "Decoy_Launcher", "Hydrophones_Receivers"
        };
        for (k = 0; k < 44; k++)
            m_careers[career][i].m_equipment[k] = g_careersIni.GetPrivateProfileFloat(section, equipKeys[k], 0.0f);
        if (i == m_curPatrol - 1) {
            sprintf(key, "%s\\data\\cfg\\Careers\\%s\\Crew_Career_%d.cfg", GetUserPath(), g_PlayerName, i);
            LoadCrewFile(i, key);
            g_PlayerRank = m_careers[career][i].m_rank;
        }
    }
GI_RCF_PINS }   // GI_RCF_PINS: FITTED (gi8), see the #define above the function

// Clears the boat equipment of the current patrol: the career record, g_gaugeRecord2 and
// the keys of its [CAREER %03d] section.
// FUNCTION: SH3 0x004eda80
void CGameInfo::ResetCareerEquipment()
{
    char section[36];
    sprintf(section, "CAREER %03d", m_curPatrol - 1);
    char keys[N_CAREER_EQUIPMENT][50] = { CAREER_EQUIPMENT_KEYS };
    int career = m_curCareer;
    int idx = m_curPatrol - 1;
    for (int i = 0; i < N_CAREER_EQUIPMENT; i++) {
        m_careers[career][idx].m_equipment[i] = 0.0f;
        g_gaugeRecord2[i] = 0.0f;
        g_careersIni.SetPrivateProfileFloat(section, keys[i], 0.0f, 0);
    }
}

// Clears career record [career][idx] ("NULL" names, -1 ids) and its equipment.
// FUNCTION: SH3 0x004eece0 (m_3cc and m_medals/g_PlayerMedals reset by loops of 7/10/2 and 10: sh3.exe indexes them with idx*0x174)
void CGameInfo::ResetCareerRecord(int career, int idx)
{
    int i; CheckIndex(career, idx, "ResetCareer");
    m_careers[career][idx].m_000[0] = 0;
    m_careers[career][idx].m_000[1] = 0;
    m_careers[career][idx].m_000[2] = 0;
    m_careers[career][idx].m_000[5] = 0;
    m_careers[career][idx].m_058 = 0;
    m_careers[career][idx].m_05c = 1;
    m_careers[career][idx].m_060 = 0;
    m_careers[career][idx].m_064 = 0;
    m_careers[career][idx].m_070 = 0;
    m_careers[career][idx].m_06c = 0;
    m_careers[career][idx].m_068 = 0;
    strcpy(m_careers[career][idx].m_1cc, "NULL");
    strcpy(m_careers[career][idx].m_2cc, "NULL");
    m_careers[career][idx].m_1b8 = 0;
    m_careers[career][idx].m_1bc = 0;
    m_careers[career][idx].m_1c0 = 0;
    m_careers[career][idx].m_1c4 = -1;
    m_careers[career][idx].m_1c8 = -1;
    for (i = 0; i < 7; i++) m_careers[career][idx].m_3cc[i] = -1;     // conning tower + guns (Z01 .. S03)
    for (i = 7; i < 17; i++) m_careers[career][idx].m_3cc[i] = -1;    // the ten *Upg upgrades
    for (i = 17; i < 19; i++) m_careers[career][idx].m_3cc[i] = -1;   // ALB, TAR
    // (the blank lines in this function keep the file's line numbering)















    m_careers[career][idx].m_448[0] = -1;
    m_careers[career][idx].m_448[1] = -1;
    m_careers[career][idx].m_448[2] = -1;
    m_careers[career][idx].m_448[3] = -1;
    m_careers[career][idx].m_448[4] = -1;
    m_careers[career][idx].m_448[5] = -1;
    m_careers[career][idx].m_448[6] = -1;
    m_careers[career][idx].m_418 = 0;
    m_careers[career][idx].m_5c8 = false;
    m_careers[career][idx].m_5c9 = false;
    m_careers[career][idx].m_experience = g_playerExperience;
    for (i = 0; i < 10; i++) { m_careers[career][idx].m_medals[i] = -1; g_PlayerMedals[i] = -1; }



















    m_careers[career][idx].m_000[3] = 0;
    m_careers[career][idx].m_000[4] = 0;
    m_careers[career][idx].m_000[6] = 0;
    m_careers[career][idx].m_000[7] = 0;
    m_careers[career][idx].m_000[8] = 0;
    m_careers[career][idx].m_000[9] = 0;
    m_careers[career][idx].m_000[10] = 0;
    m_careers[career][idx].m_000[11] = 0;
    m_careers[career][idx].m_000[12] = 0;
    m_careers[career][idx].m_000[13] = 0;
    m_careers[career][idx].m_000[14] = 0;
    m_careers[career][idx].m_000[15] = 0;
    m_careers[career][idx].m_000[16] = 0;
    m_careers[career][idx].m_000[17] = 0;
    m_careers[career][idx].m_000[18] = 0;
    m_careers[career][idx].m_000[19] = 0;
    m_careers[career][idx].m_000[20] = 0;
    m_careers[career][idx].m_000[21] = 0;
    m_careers[career][idx].m_name[0] = 0;
    m_careers[career][idx].m_rank = 10;
    m_careers[career][idx].m_14c[0] = 0;
    m_careers[career][idx].m_14c[1] = 0;
    m_careers[career][idx].m_14c[2] = 0;
    m_careers[career][idx].m_14c[3] = 0;
    m_careers[career][idx].m_14c[4] = 0;
    m_careers[career][idx].m_14c[5] = 0;
    m_careers[career][idx].m_164 = -1;
    m_careers[career][idx].m_168 = 0;
    m_careers[career][idx].m_16c = 0;
    m_careers[career][idx].m_180 = 0;
    m_careers[career][idx].m_184 = false;
    m_careers[career][idx].m_170 = 0.0;
    m_careers[career][idx].m_178 = 0.0;
    SaveCareerEquipment(career, idx);
}
#line 2690  // layout

// Loads all static configuration at start-up (called once from the constructor):
// crew_config, medals, submarine, basic (renown, crew, compartments, boats, equipment),
// UboatAces, playersettings and Flotilla.cfg, the [PLAYER] settings of the main cfg,
// then the Careers.cfg and Patrols.cfg records of the current player.  The career and
// patrol parts are older copies of ReadCareerFile / ReadPatrolsFile (slightly different
// keys: "DeparturePoint*" and "Finished" twice here, no wounded/medal counters).
// FUNCTION: SH3 0x004f0c60 (gi7: the 18 loops in career's slot count with one function-scope `cnt`, the other loops with their own `for (int`; was STUB: 32392 bytes = the original size, frame 0x15d0 = the original's (gi2); gi6: g_submarineCfg[s], m_comps[s][k], m_flotillas[k] and m_coningTypes[i] indexed at each use as in sh3.exe (no reference locals, the gi5 pin dropped), NbStartingDate/NbDate stored where sh3.exe stores them; left: scalar spill slot packing, game/TU_MAP.md gi6)
void CGameInfo::Init()
{
    char path[1024];
    char cfgPath[1024]; char sec[16];   // FITTED (gi2): sh3.exe frame slots: Careers/Patrols.cfg path, careers section
    char str[52]; char key[31]; char name[52];   // FITTED: Nivel/RankLevel/Medal* key; late key (<= 32: slot 0x40); flotilla/basic key = late section
    char subkey[28];   // FITTED size (slot 0xb8..0xd4)
    char text[0x31];
    SCareer *tmpCareers[111];
    // (gi2) block buffers: careers key 36, patrols sec 36 / key 32 (sh3.exe slots 0x94 / 0xd4); guns[7][4], sides, section at function scope: they keep their own slots
    int i, j, k, cnt;   // (gi7) cnt: the one counter of the 18 top-level/Flotilla loops that share career's frame slot in sh3.exe (0x4f0c60, [esp+0x10]); the careers/patrols, kills and crew-slot loops count with their own `for (int i`

    g_crewIni_a.CreateIniData("data\\cfg\\crew_config_VII_1.cfg");   // (the variable names of these globals are guesses
    g_crewCfgIni_8.CreateIniData("data\\cfg\\medals.cfg");             //  and do not all match the files they hold:
    g_submarineIni_a.CreateIniData("data\\cfg\\submarine.cfg");
    g_careerIni_e.CreateIniData("data\\cfg\\basic.cfg");               //  g_careerIni_e is basic.cfg,
    g_basicIni_ey.CreateIniData("data\\cfg\\UboatAces.cfg");           //  g_basicIni_ey is UboatAces.cfg)
    LoadAces();
    sprintf(path, "%s\\data\\cfg\\playersettings.cfg", GetUserPath());
    g_playerSubIni_7.CreateIniData(path);
    g_flotillaIni_8.CreateIniData("data\\cfg\\Flotilla.cfg");

    // ---- main configuration: settings and the current player
    g_loadingMovie = g_MainCfg.GetPrivateProfileYesNo("SETTINGS", "LoadingMovie", false);
    g_voiceCommand = g_MainCfg.GetPrivateProfileYesNo("SETTINGS", "VoiceCommand", false);
    g_Music = g_MainCfg.GetPrivateProfileYesNo("SOUND", "Music", false);
    g_EventCamera = g_MainCfg.GetPrivateProfileYesNo("SETTINGS", "EventCamera", false);
    g_dynamicShadows = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "DynamicShadows", false);
    g_FullScreen = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "FullScreen", false);
    g_Synchronized = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "Synchronized", false);
    g_ParticleDensity = g_MainCfg.GetPrivateProfileFloat("VIDEO", "ParticleDensity", 100.0f);
    g_TextureResHigh = g_MainCfg.GetPrivateProfileYesNo("VIDEO", "TextureResolutionHigh", true);
    g_MainCfg.GetPrivateProfileString("PLAYER", "Name", "", g_PlayerName, 0x31);
    SetCurrentPlayer(g_PlayerName);
    g_PlayerRank = g_MainCfg.GetPrivateProfileInt("PLAYER", "Rank", 0);
    g_playerExperience = g_MainCfg.GetPrivateProfileFloat("PLAYER", "Experience", 0);
    g_PlayerRenown = g_MainCfg.GetPrivateProfileFloat("PLAYER", "Renown", 0);
    g_renownAcademy = g_MainCfg.GetPrivateProfileFloat("PLAYER", "RenownNavalAcademy", 0);
    g_playerPatrols = g_MainCfg.GetPrivateProfileInt("PLAYER", "Patrols", 0);
    g_playerShipsSunk = g_MainCfg.GetPrivateProfileInt("PLAYER", "ShipsSunk", 0);
    g_playerTorpedoes = g_MainCfg.GetPrivateProfileInt("PLAYER", "TorpedoesFired", 0);
    g_playerTonnage = g_MainCfg.GetPrivateProfileInt("PLAYER", "TotalTonnage", 0);
    g_CampaignMode = g_MainCfg.GetPrivateProfileInt("PLAYER", "SubmarineType", 0);
    g_subVersion = g_MainCfg.GetPrivateProfileInt("PLAYER", "SubmarineVersion", 0);
    LoadAcademyResults();
    m_coningTower = g_MainCfg.GetPrivateProfileInt("PLAYER", "ConingTower", -1);
    g_nbCareer = g_MainCfg.GetPrivateProfileInt("PLAYER", "Careers", 0);
    LoadCareerList();

        char guns[7][4] = { "", "M01", "A01", "A02", "S01", "S02", "S03" };
        for (int i = 1; i < 7; i++) {
            if (g_MainCfg.EntryExists("PLAYER", guns[i]))
                m_guns[i] = g_MainCfg.GetPrivateProfileInt("PLAYER", guns[i], -1);
            else
                m_guns[i] = -100;
        }

    for (int i = 0; i < 10; i++)
        m_1d9e90[i] = -1;
    g_MainCfg.GetPrivateProfileString("PLAYER", "SubmarineName", "", g_subName, 9);
    g_subEmblem = g_MainCfg.GetPrivateProfileYesNo("PLAYER", "SubmarineEmblem", false);
    g_subEmblemIdx = g_MainCfg.GetPrivateProfileInt("PLAYER", "SubmarineEmblemIdx", -1);
    g_startYear = g_MainCfg.GetPrivateProfileInt("PLAYER", "CurrentYear", 0);
    g_MainCfg.GetPrivateProfileString("PLAYER", "LastMission", "Data/SingleMissions/Test/Test.mis",
                                      g_LastMission, 0x3ff);

    { char key[36];   // ---- Careers.cfg of the current player
    sprintf(cfgPath, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
    int career = m_curCareer;
    g_careersIni.Destroy();
    g_careersIni.CreateIniData(cfgPath);
    if (g_careersIni.FileExist(cfgPath)) {
        m_curPatrol = g_careersIni.GetPrivateProfileInt("INIT", "Careers", 0);
        if (m_curPatrol >= m_nCareerSlots) {
            for (int i = 0; i < 111; i++) tmpCareers[i] = new(__FILE__, __LINE__) SCareer[STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25)];   // SIM-201: at least m_curPatrol + 1 records
            for (int i = 0; i < 111; i++) memcpy(tmpCareers[i], m_careers[i], m_nCareerSlots * sizeof(SCareer));
            for (int i = 0; i < 111; i++) delete[] m_careers[i];
            for (int i = 0; i < 111; i++) m_careers[i] = new(__FILE__, __LINE__) SCareer[STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25)];
            for (int i = 0; i < 111; i++)
                memcpy(m_careers[i], tmpCareers[i], m_nCareerSlots * sizeof(SCareer));
            for (int i = 0; i < 111; i++)
                delete[] tmpCareers[i];
            for (int i = 0; i < 111; i++)
                for (int j = STAB_SEL(m_nCareerSlots, m_nPatrols); j < STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nPatrols + 25); j++)     // (sic: m_nPatrols; SIM-201: the new career records)
                    ResetCareerRecord(i, j);
            g_careersIni.SetPrivateProfileInt("INIT", "Size", STAB_SEL((m_curPatrol + 1 > m_nCareerSlots + 25 ? m_curPatrol + 1 : m_nCareerSlots + 25), m_nCareerSlots + 25), 0);
            g_careersIni.SaveFile(false);
        }
        for (int n = 0; n < m_curPatrol; n++) {

            sprintf(sec, "CAREER %03d", n);
            m_careers[career][n].m_careerNumber = g_careersIni.GetPrivateProfileInt(sec, "CareerNumber", 0);
            m_careers[career][n].m_patrols = g_careersIni.GetPrivateProfileInt(sec, "Patrols", 0);
            m_careers[career][n].m_tonnageSunk = g_careersIni.GetPrivateProfileFloat(sec, "TonnageSunk", 0);
            m_careers[career][n].m_merchantTotalTonnage = g_careersIni.GetPrivateProfileFloat(sec, "MerchantTotalTonnage", 0);
            m_careers[career][n].m_warshipsTotalTonnage = g_careersIni.GetPrivateProfileFloat(sec, "WarshipsTotalTonnage", 0);
            m_careers[career][n].m_shipsSunkNb = g_careersIni.GetPrivateProfileInt(sec, "ShipsSunkNb", 0);
            m_careers[career][n].m_merchantTotalShipsSunk = g_careersIni.GetPrivateProfileInt(sec, "MerchantTotalShipsSunk", 0);
            m_careers[career][n].m_warshipsTotalShipsSunk = g_careersIni.GetPrivateProfileInt(sec, "WarshipsTotalShipsSunk", 0);
            g_careersIni.GetPrivateProfileString(sec, "PlayerName", "", m_careers[career][n].m_name, 0x1d);
            m_careers[career][n].m_rank = g_careersIni.GetPrivateProfileInt(sec, "PlayerRank", 10);
            m_careers[career][n].m_14c[0] = g_careersIni.GetPrivateProfileInt(sec, "StartMonth", 0);
            m_careers[career][n].m_14c[1] = g_careersIni.GetPrivateProfileInt(sec, "StartDay", 0);
            m_careers[career][n].m_14c[2] = g_careersIni.GetPrivateProfileInt(sec, "StartYear", 0);
            m_careers[career][n].m_14c[3] = g_careersIni.GetPrivateProfileInt(sec, "CrtMonth", 0);
            m_careers[career][n].m_14c[4] = g_careersIni.GetPrivateProfileInt(sec, "CrtDay", 0);
            m_careers[career][n].m_14c[5] = g_careersIni.GetPrivateProfileInt(sec, "CrtYear", 0);
            m_careers[career][n].m_164 = g_careersIni.GetPrivateProfileInt(sec, "CrtFlotilla", 0);
            m_careers[career][n].m_168 = g_careersIni.GetPrivateProfileInt(sec, "CrtBase", 0);
            m_careers[career][n].m_16c = g_careersIni.GetPrivateProfileInt(sec, "CrtPort", 0);
            g_careersIni.GetPrivateProfileString(sec, "PortName", "", m_careers[career][n].m_portName, 0x31);
            m_departurePointLong = g_careersIni.GetPrivateProfileDouble(sec, "DeparturePointLong", 0.0);
            m_departurePointLat = g_careersIni.GetPrivateProfileDouble(sec, "DeparturePointLat", 0.0);
            m_departurePointHeading = g_careersIni.GetPrivateProfileFloat(sec, "DeparturePointHeading", 0);
            m_careers[career][n].m_170 = m_departurePointLong;
            m_careers[career][n].m_178 = m_departurePointLat;
            m_careers[career][n].m_departurePointHeading = m_departurePointHeading;
            m_careers[career][n].m_000[8 + 0] = g_careersIni.GetPrivateProfileInt(sec, "PatrolCraftSunk", 0);
            m_careers[career][n].m_000[8 + 1] = g_careersIni.GetPrivateProfileInt(sec, "CorvetteSunk", 0);
            m_careers[career][n].m_000[8 + 2] = g_careersIni.GetPrivateProfileInt(sec, "FrigateSunk", 0);
            m_careers[career][n].m_000[8 + 3] = g_careersIni.GetPrivateProfileInt(sec, "DestroyerEscortSunk", 0);
            m_careers[career][n].m_000[8 + 4] = g_careersIni.GetPrivateProfileInt(sec, "DestroyerSunk", 0);
            m_careers[career][n].m_000[8 + 5] = g_careersIni.GetPrivateProfileInt(sec, "MineSweeperSunk", 0);
            m_careers[career][n].m_000[8 + 6] = g_careersIni.GetPrivateProfileInt(sec, "LightCruiserSunk", 0);
            m_careers[career][n].m_000[8 + 7] = g_careersIni.GetPrivateProfileInt(sec, "HeavyCruiserSunk", 0);
            m_careers[career][n].m_000[8 + 8] = g_careersIni.GetPrivateProfileInt(sec, "EscortCarrierSunk", 0);
            m_careers[career][n].m_000[8 + 9] = g_careersIni.GetPrivateProfileInt(sec, "AircraftCarrierSunk", 0);
            m_careers[career][n].m_000[8 + 10] = g_careersIni.GetPrivateProfileInt(sec, "BattleCruiserSunk", 0);
            m_careers[career][n].m_000[8 + 11] = g_careersIni.GetPrivateProfileInt(sec, "BattleShipSunk", 0);
            m_careers[career][n].m_000[8 + 12] = g_careersIni.GetPrivateProfileInt(sec, "MineLayingShipSunk", 0);
            m_careers[career][n].m_000[8 + 13] = g_careersIni.GetPrivateProfileInt(sec, "AuxiliaryCruiserSunk", 0);
            m_careers[career][n].m_058 = g_careersIni.GetPrivateProfileInt(sec, "PlanesDownNb", 0);
            m_careers[career][n].m_05c = g_careersIni.GetPrivateProfileInt(sec, "NbFlot", 0);
            for (int i = 0; i < m_careers[career][n].m_05c; i++) {
                sprintf(key, "Flotilla%d", i);
                m_careers[career][n].m_flotillas[i].m_flotilla = g_careersIni.GetPrivateProfileInt(sec, key, 0);
                sprintf(key, "NbPatrolsInFlotilla%d", i);
                m_careers[career][n].m_flotillas[i].m_nbPatrolsInFlotilla = g_careersIni.GetPrivateProfileInt(sec, key, 0);
                sprintf(key, "StartYearInFlotilla%d", i);
                m_careers[career][n].m_flotillas[i].m_startYearInFlotilla = g_careersIni.GetPrivateProfileInt(sec, key, 0);
                sprintf(key, "StartMonthInFlotilla%d", i);
                m_careers[career][n].m_flotillas[i].m_startMonthInFlotilla = g_careersIni.GetPrivateProfileInt(sec, key, 0);
                sprintf(key, "StartDayInFlotilla%d", i);
                m_careers[career][n].m_flotillas[i].m_startDayInFlotilla = g_careersIni.GetPrivateProfileInt(sec, key, 0);
            }
            for (int i = 0; i < 2; i++) {
                sprintf(key, "E0%d", i + 1);
                g_careersIni.GetPrivateProfileString(sec, key, "NULL", m_careers[career][n].m_e0[i], 0xff);
            }
            m_careers[career][n].m_1b8 = g_careersIni.GetPrivateProfileInt(sec, "OffDead", 0);
            m_careers[career][n].m_1bc = g_careersIni.GetPrivateProfileInt(sec, "PODead", 0);
            m_careers[career][n].m_1c0 = g_careersIni.GetPrivateProfileInt(sec, "SeamenDead", 0);
            m_careers[career][n].m_1c4 = g_careersIni.GetPrivateProfileInt(sec, "SubType", 0);
            m_careers[career][n].m_1c8 = g_careersIni.GetPrivateProfileInt(sec, "SubVersion", 0);
            char guns[7][5] = { "Z01", "M01", "A01", "A02", "S01", "S02", "S03" };
            for (int i = 0; i < 7; i++)
                m_careers[career][n].m_3cc[i] = g_careersIni.GetPrivateProfileInt(sec, guns[i], 0);
            char upgrades[10][50] = { "SuperChargerUpg", "BatteriesUpg", "HydrophoneUpg", "SonarUpg",
                                      "RadarUpg", "RadarWarningReceiverUpg", "Decoy_LauncherUpg",
                                      "SnorkelUpg", "SonarCoatingsUpg", "RadarCoatingsUpg" };
            for (int i = 0; i < 10; i++)
                m_careers[career][n].m_3cc[7 + i] = g_careersIni.GetPrivateProfileInt(sec, upgrades[i], 0);
            char extras[2][5] = { "ALB", "TAR" };
            for (int i = 0; i < 2; i++)
                m_careers[career][n].m_3cc[17 + i] = g_careersIni.GetPrivateProfileInt(sec, extras[i], 0);
            m_careers[career][n].m_448[0] = g_careersIni.GetPrivateProfileInt(sec, "ForeTubes", 0);
            m_careers[career][n].m_448[1] = g_careersIni.GetPrivateProfileInt(sec, "AftTubes", 0);
            m_careers[career][n].m_448[2] = g_careersIni.GetPrivateProfileInt(sec, "ForeResIntern", 0);
            m_careers[career][n].m_448[3] = g_careersIni.GetPrivateProfileInt(sec, "ForeResExtern", 0);
            m_careers[career][n].m_448[4] = g_careersIni.GetPrivateProfileInt(sec, "ForeResExtra", 0);
            m_careers[career][n].m_448[5] = g_careersIni.GetPrivateProfileInt(sec, "AftResIntern", 0);
            m_careers[career][n].m_448[6] = g_careersIni.GetPrivateProfileInt(sec, "AftResExtern", 0);
            m_careers[career][n].m_renown = g_careersIni.GetPrivateProfileFloat(sec, "Renown", 0);
            m_careers[career][n].m_5c8 = g_careersIni.GetPrivateProfileBool(sec, "Finished", false);
            m_careers[career][n].m_5c9 = g_careersIni.GetPrivateProfileBool(sec, STAB_FIX_SEL(FixCareerStatusText, "WarOver", "Finished"), false);     // (sic: 1.4b reads "Finished"; CAREER-STATUS reads "WarOver")
            m_careers[career][n].m_experience = g_careersIni.GetPrivateProfileFloat(sec, "Experience", 0);
            for (int i = 0; i < 10; i++) {
                sprintf(key, "Medal%d", i);
                m_careers[career][n].m_medals[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
                g_PlayerMedals[i] = m_careers[career][n].m_medals[i];
            }
            for (int i = 0; i < m_careers[career][n].m_448[0]; i++) {
                sprintf(key, "ForeTube%d", i);
                m_careers[career][n].m_foreTubeSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[1]; i++) {
                sprintf(key, "AftTubes%d", i);
                m_careers[career][n].m_aftTubesSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[2]; i++) {
                sprintf(key, "ForeResIntern%d", i);
                m_careers[career][n].m_foreResInternSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[3]; i++) {
                sprintf(key, "ForeResExtern%d", i);
                m_careers[career][n].m_foreResExternSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[4]; i++) {
                sprintf(key, "ForeResExtra%d", i);
                m_careers[career][n].m_foreResExtraSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[5]; i++) {
                sprintf(key, "AftResIntern%d", i);
                m_careers[career][n].m_aftResInternSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            for (int i = 0; i < m_careers[career][n].m_448[6]; i++) {
                sprintf(key, "AftResExtern%d", i);
                m_careers[career][n].m_aftResExternSlot[i] = g_careersIni.GetPrivateProfileInt(sec, key, -1);
            }
            char damage[44][50] = {
                "AttackPeriscope", "ObservationPeriscope", "RadioAntenna", "RadarAntenna",
                "Hydrophone", "LRRadio", "Radar", "MainPump", "FuelTank",
                "StarboardDieselEngine", "PortDieselEngine", "StarboardElectricEngine",
                "PortElectricEngine", "Compressor", "BowTorpedoTubes", "BowDivePlanes",
                "ForwardBatteries", "AftBatteries", "SternTorpedoTubes", "SternDivePlanes",
                "RudderFort", "RudderStarboard", "PropellerFort", "PropellerStarboard",
                "DeckGun", "Snorkel", "FlakGun1", "FlakGun2", "FlakGun3", "ActiveSonar",
                "StarboardCreepElectricEngine", "PortCreepElectricEngine",
                "SternTorpedoTubes2", "SternTorpedoTubes3", "SternTorpedoTubes4",
                "BowTorpedoTubes2", "BowTorpedoTubes3", "BowTorpedoTubes4",
                "BowTorpedoTubes5", "BowTorpedoTubes6", "RadarWarningReceiver", "Sonar",
                "Decoy_Launcher", "Hydrophones_Receivers" };
            for (int i = 0; i < 44; i++)
                m_careers[career][n].m_equipment[i] = g_careersIni.GetPrivateProfileFloat(sec, damage[i], 0);
        }
    } else {

        m_careers[career][0].m_careerNumber = 0;
        m_careers[career][0].m_patrols = 0;
        m_careers[career][0].m_000[2] = 0;                   // TonnageSunk
        m_careers[career][0].m_shipsSunkNb = 0;
        m_careers[career][0].m_05c = 1;
    }
    }
    { char sec[36]; char key[32]; int career; SPatrol *tmpPatrols[111];   // ---- Patrols.cfg
    career = m_curCareer;
    {   // CheckIndex(career, m_curPatrol, "Init"), written out (the original has it inline)
        int idx = m_curPatrol;
        char msg[100];
        const char *fn = "Init";
        if (career < 0) {
            sprintf(msg, "player_idx < 0 in %s", fn);
            MessageBoxA(0, msg, "Engine Message", 0);
        }
        if (idx < 0) {
            sprintf(msg, "idx < 0 in %s", fn);
            MessageBoxA(0, msg, "Engine Message", 0);
        }
    }
    sprintf(cfgPath, "%s\\data\\cfg\\Careers\\%s\\Patrols.cfg", GetUserPath(), g_PlayerName);
    g_patrolsIni.Destroy();
    g_patrolsIni.CreateIniData(cfgPath);
    if (g_patrolsIni.FileExist(cfgPath)) {
        m_curPatrol = g_patrolsIni.GetPrivateProfileInt("INIT", "Patrols", 0);
        if (m_curPatrol >= m_nPatrols) {
// (padding: keeps the EngAlloc __LINE__ values of the original)
//
//
//
//
//
//
//
//
//
//
//
//
//
            for (int i = 0; i < 111; i++) tmpPatrols[i] = new(__FILE__, __LINE__) SPatrol[m_nPatrols + 25];
            for (int i = 0; i < 111; i++) memcpy(tmpPatrols[i], m_patrols[i], m_nPatrols * sizeof(SPatrol));
            for (int i = 0; i < 111; i++) delete[] m_patrols[i];
            for (int i = 0; i < 111; i++) m_patrols[i] = new(__FILE__, __LINE__) SPatrol[m_nPatrols + 25];
            for (int i = 0; i < 111; i++)
                memcpy(m_patrols[i], tmpPatrols[i], m_nPatrols * sizeof(SPatrol));
            for (int i = 0; i < 111; i++)
                delete[] tmpPatrols[i];
            for (int i = 0; i < 111; i++)
                for (int j = m_nPatrols; j < m_nPatrols + 25; j++)
                    ResetPatrol(i, j);
            g_patrolsIni.SetPrivateProfileInt("INIT", "Size", m_nPatrols + 25, 0);
            g_patrolsIni.SaveFile(false);
        }
        for (int n = 0; n < m_curPatrol; n++) {

            sprintf(sec, "PATROL %03d", n);
            m_patrols[career][n].m_000[0] = g_patrolsIni.GetPrivateProfileInt(sec, "PatrolNumber", -1);
            m_patrols[career][n].m_000[1] = g_patrolsIni.GetPrivateProfileInt(sec, "StartYear", 0);
            m_patrols[career][n].m_000[2] = g_patrolsIni.GetPrivateProfileInt(sec, "StartMonth", 0);
            m_patrols[career][n].m_000[3] = g_patrolsIni.GetPrivateProfileInt(sec, "StartDay", 0);
            m_patrols[career][n].m_000[4] = g_patrolsIni.GetPrivateProfileInt(sec, "StartHour", 0);
            m_patrols[career][n].m_000[5] = g_patrolsIni.GetPrivateProfileInt(sec, "StartMin", 0);
            m_patrols[career][n].m_000[6] = g_patrolsIni.GetPrivateProfileInt(sec, "EndYear", 0);
            m_patrols[career][n].m_000[7] = g_patrolsIni.GetPrivateProfileInt(sec, "EndMonth", 0);
            m_patrols[career][n].m_000[8] = g_patrolsIni.GetPrivateProfileInt(sec, "EndDay", 0);
            m_patrols[career][n].m_000[9] = g_patrolsIni.GetPrivateProfileInt(sec, "EndHour", 0);
            m_patrols[career][n].m_000[10] = g_patrolsIni.GetPrivateProfileInt(sec, "EndMin", 0);
            m_patrols[career][n].m_000[11] = g_patrolsIni.GetPrivateProfileInt(sec, "RealYear", 0);
            m_patrols[career][n].m_000[12] = g_patrolsIni.GetPrivateProfileInt(sec, "RealMonth", 0);
            m_patrols[career][n].m_000[13] = g_patrolsIni.GetPrivateProfileInt(sec, "RealDay", 0);
            m_patrols[career][n].m_000[14] = g_patrolsIni.GetPrivateProfileInt(sec, "RealHour", 0);
            m_patrols[career][n].m_000[15] = g_patrolsIni.GetPrivateProfileInt(sec, "RealMin", 0);
            m_patrols[career][n].m_000[16] = g_patrolsIni.GetPrivateProfileInt(sec, "StartLocation", 0);
            m_patrols[career][n].m_000[17] = g_patrolsIni.GetPrivateProfileInt(sec, "EndLocation", 0);
            m_patrols[career][n].m_subType = g_patrolsIni.GetPrivateProfileInt(sec, "SubType", 0);
            m_patrols[career][n].m_subVersion = g_patrolsIni.GetPrivateProfileInt(sec, "SubVersion", 0);
            g_patrolsIni.GetPrivateProfileString(sec, "SubName", "", m_patrols[career][n].m_subName, 0x13);
            g_patrolsIni.GetPrivateProfileString(sec, "PatrolArea", "", m_patrols[career][n].m_patrolArea, 9);
            m_patrols[career][n].m_tonnage = g_patrolsIni.GetPrivateProfileFloat(sec, "TonnageSunk", 0);
            m_patrols[career][n].m_merchantTonnageSunk = g_patrolsIni.GetPrivateProfileFloat(sec, "MerchantTonnageSunk", 0);
            m_patrols[career][n].m_warshipTonnageSunk = g_patrolsIni.GetPrivateProfileFloat(sec, "WarshipTonnageSunk", 0);
            m_patrols[career][n].m_kills = g_patrolsIni.GetPrivateProfileInt(sec, "ShipsSunkNb", 0);
            m_patrols[career][n].m_merchantShipsSunkNb = g_patrolsIni.GetPrivateProfileInt(sec, "MerchantShipsSunkNb", 0);
            m_patrols[career][n].m_warShipsSunkNb = g_patrolsIni.GetPrivateProfileInt(sec, "WarShipsSunkNb", 0);
            m_patrols[career][n].m_088[0] = g_patrolsIni.GetPrivateProfileInt(sec, "PatrolCraftSunkNb", 0);
            m_patrols[career][n].m_088[1] = g_patrolsIni.GetPrivateProfileInt(sec, "CorvetteSunkNb", 0);
            m_patrols[career][n].m_088[2] = g_patrolsIni.GetPrivateProfileInt(sec, "FrigateSunkNb", 0);
            m_patrols[career][n].m_088[3] = g_patrolsIni.GetPrivateProfileInt(sec, "DestroyerEscortSunkNb", 0);
            m_patrols[career][n].m_088[4] = g_patrolsIni.GetPrivateProfileInt(sec, "DestroyerSunkNb", 0);
            m_patrols[career][n].m_088[5] = g_patrolsIni.GetPrivateProfileInt(sec, "MineSweeperSunkNb", 0);
            m_patrols[career][n].m_088[6] = g_patrolsIni.GetPrivateProfileInt(sec, "LightCruiserSunkNb", 0);
            m_patrols[career][n].m_088[7] = g_patrolsIni.GetPrivateProfileInt(sec, "HeavyCruiserSunkNb", 0);
            m_patrols[career][n].m_088[8] = g_patrolsIni.GetPrivateProfileInt(sec, "EscortCarrierSunkNb", 0);
            m_patrols[career][n].m_088[9] = g_patrolsIni.GetPrivateProfileInt(sec, "AircraftCarrierSunkNb", 0);
            m_patrols[career][n].m_088[10] = g_patrolsIni.GetPrivateProfileInt(sec, "BattleCruiserSunkNb", 0);
            m_patrols[career][n].m_088[11] = g_patrolsIni.GetPrivateProfileInt(sec, "BattleShipSunkNb", 0);
            m_patrols[career][n].m_088[12] = g_patrolsIni.GetPrivateProfileInt(sec, "MineLayingShipSunkNb", 0);
            m_patrols[career][n].m_088[13] = g_patrolsIni.GetPrivateProfileInt(sec, "AuxiliaryCruiserSunkNb", 0);
            int warships[14];
            warships[0] = m_patrols[career][n].m_088[0]; warships[1] = m_patrols[career][n].m_088[1]; warships[2] = m_patrols[career][n].m_088[2]; warships[3] = m_patrols[career][n].m_088[3]; warships[4] = m_patrols[career][n].m_088[4]; warships[5] = m_patrols[career][n].m_088[5]; warships[6] = m_patrols[career][n].m_088[6];
            warships[7] = m_patrols[career][n].m_088[7]; warships[8] = m_patrols[career][n].m_088[8]; warships[9] = m_patrols[career][n].m_088[9]; warships[10] = m_patrols[career][n].m_088[10]; warships[11] = m_patrols[career][n].m_088[11]; warships[12] = m_patrols[career][n].m_088[12]; warships[13] = m_patrols[career][n].m_088[13];
            for (int i = 0; i < 14; i++) {
                for (int j = 0; j < STAB_SEL(StabClamp(warships[i], 0, 20), warships[i]); j++) {   // SIM-214
                    sprintf(key, "WarShipsSide%d_%d", i, j);
                    m_patrols[career][n].m_0c0[i][j] = g_patrolsIni.GetPrivateProfileInt(sec, key, 0);
                    sprintf(key, "ClassNameWarShips%d_%d", i, j);
                    g_patrolsIni.GetPrivateProfileString(sec, key, "", m_patrols[career][n].m_classNameWarShips[i][j], 0x1d);
                }
            }
            char merchants[4][50] = { "SupplyShipNb", "FuelTankerNb", "CargoShipNb", "TroopTransportNb" };
            for (int i = 0; i < 4; i++) {
                m_patrols[career][n].m_289c[i] = g_patrolsIni.GetPrivateProfileInt(sec, merchants[i], 0);
                for (int j = 0; j < STAB_SEL(StabClamp(m_patrols[career][n].m_289c[i], 0, 20), m_patrols[career][n].m_289c[i]); j++) {   // SIM-214
                    sprintf(key, "MerchantShipsSide%d_%d", i, j);
                    m_patrols[career][n].m_merchantShipsSide[i][j] = g_patrolsIni.GetPrivateProfileInt(sec, key, 0);
                    sprintf(key, "ClassNameMerchant%d_%d", i, j);
                    g_patrolsIni.GetPrivateProfileString(sec, key, "", m_patrols[career][n].m_classNameMerchant[i][j], 0x1d);
                }
            }
            char aircraft[7][50] = { "FighterAircraftNb", "BomberAircraftNb", "DiveBomberAircraftNb",
                                     "TorpedoBomberAircraftNb", "ScoutAircraftNb", "HelicopterNb",
                                     "AirENVIRONMENTALNb" };
            for (int i = 0; i < 7; i++) {
                m_patrols[career][n].m_334c[i] = g_patrolsIni.GetPrivateProfileInt(sec, aircraft[i], 0);
                for (int j = 0; j < STAB_SEL(StabClamp(m_patrols[career][n].m_334c[i], 0, 20), m_patrols[career][n].m_334c[i]); j++) {   // SIM-214
                    sprintf(key, "AircraftSide%d_%d", i, j);
                    m_patrols[career][n].m_aircraftSide[i][j] = g_patrolsIni.GetPrivateProfileInt(sec, key, 0);
                    sprintf(key, "ClassNameAircraft%d_%d", i, j);
                    g_patrolsIni.GetPrivateProfileString(sec, key, "", m_patrols[career][n].m_classNameAircraft[i][j], 0x1d);
                }
            }
            m_patrols[career][n].m_2898 = g_patrolsIni.GetPrivateProfileYesNo(sec, "CompletedPatrol", false);
            m_patrols[career][n].m_patrolGridObjCompleted = g_patrolsIni.GetPrivateProfileYesNo(sec, "PatrolGridObjCompleted", false);
            m_patrols[career][n].m_reachGridObjCompleted = g_patrolsIni.GetPrivateProfileYesNo(sec, "ReachGridObjCompleted", false);
            for (int i = 0; i < STAB_SEL(StabClamp(m_patrols[career][n].m_kills, 0, 100), m_patrols[career][n].m_kills); i++) {   // SIM-214
                sprintf(key, "ShipSunkName%d", i);
                g_patrolsIni.GetPrivateProfileString(sec, key, "", m_patrols[career][n].m_sunkShips[i].m_name, 0x1d);
                sprintf(key, "ShipSunkClassName%d", i);
                g_patrolsIni.GetPrivateProfileString(sec, key, "", m_patrols[career][n].m_sunkShips[i].m_class, 0x1d);
                sprintf(key, "ShipSunkTonnage%d", i);
                m_patrols[career][n].m_sunkShips[i].m_tonnage = g_patrolsIni.GetPrivateProfileFloat(sec, key, 0);
            }
            m_patrols[career][n].m_5f00[0] = g_patrolsIni.GetPrivateProfileInt(sec, "PlanesDownNb", 0);
            m_patrols[career][n].m_5f00[1] = g_patrolsIni.GetPrivateProfileInt(sec, "OffDead", 0);
            m_patrols[career][n].m_5f00[2] = g_patrolsIni.GetPrivateProfileInt(sec, "PODead", 0);
            m_patrols[career][n].m_5f00[3] = g_patrolsIni.GetPrivateProfileInt(sec, "SeamenDead", 0);
            m_patrols[career][n].m_flotilla = g_patrolsIni.GetPrivateProfileInt(sec, "Flotilla", 0);
            m_patrols[career][n].m_5f44 = g_patrolsIni.GetPrivateProfileFloat(sec, "HullIntegrity", 100.0f);
            m_patrols[career][n].m_renown = g_patrolsIni.GetPrivateProfileFloat(sec, "DeltaRenown", 0);
            m_patrols[career][n].m_6dd0 = g_patrolsIni.GetPrivateProfileYesNo(sec, "ChangedRank", false);
        }
    } else
        ResetPatrol(career, 0);
    }
    // ---- playersettings.cfg: the player's boat
    g_playerSubIni_7.GetPrivateProfileString("PLAYER_SUBMARINE", "ClassName", "", m_subClassName, 0x18);
    g_playerSubIni_7.GetPrivateProfileString("PLAYER_SUBMARINE", "UnitName", "", m_subUnitName, 9);
    g_startYear = g_playerSubIni_7.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtYear", 0);
    g_startMonth = g_playerSubIni_7.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMonth", 0);
    g_startDay = g_playerSubIni_7.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtDay", 0);
    g_startHour = g_playerSubIni_7.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtHour", 0);
    g_startMinute = g_playerSubIni_7.GetPrivateProfileInt("PLAYER_SUBMARINE", "CrtMin", 0);

    // ---- Flotilla.cfg (the 11-entry year rows: [0] then 10 more, unrolled in sh3.exe 0x4f517e)
    m_nbFlotilla = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", "NbFlotilla", 0); STAB_DO(m_nbFlotilla = StabClamp(m_nbFlotilla, 0, 8))   // SIM-210/SH3A-36: the career page has 8 flotilla button sets (m_flotillas[10])
    m_nbFlotilla2 = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", "NbFlotilla", 0); STAB_DO(m_nbFlotilla2 = StabClamp(m_nbFlotilla2, 0, 8))
    for (int i = 0; i < 10; i++)
        { m_flotillasByYear[i][0] = -1; for (int j = 0; j < 10; j++)
            m_flotillasByYear[i][1 + j] = -1; }
    for (int k = 0; k < m_nbFlotilla; k++) {
        // (gi6) m_flotillas[k] / m_coningTypes[i] indexed at each use as in sh3.exe (no reference locals)
        sprintf(name, "Flotilla%d", k);
        m_flotillas[k].m_flotilla = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
        sprintf(name, "TO%d", k);
        m_flotillas[k].m_to = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
        sprintf(name, "NbStartingDate%d", k);
        m_flotillas[k].m_nbStartingDate = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
        sprintf(name, "NbDate%d", k);
        m_flotillas[k].m_nbDate = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0); STAB_DO(m_flotillas[k].m_nbDate = StabClamp(m_flotillas[k].m_nbDate, 0, 10))   // SIM-210: [10] tables
        sprintf(name, "Emblem%d", k);
        g_flotillaIni_8.GetPrivateProfileString("Flotilla", name, "NULL", m_flotillas[k].m_emblem, 0xff);
        sprintf(name, "NbBases%d", k);
        m_flotillas[k].m_nbBases = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0); STAB_DO(m_flotillas[k].m_nbBases = StabClamp(m_flotillas[k].m_nbBases, 0, 10))   // SIM-210
        for (cnt = 0; cnt < m_flotillas[k].m_nbBases; cnt++) {
            sprintf(name, "Base%d_%d", k, cnt);
            m_flotillas[k].m_base[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Date%d_%d_0", k, cnt);
            m_flotillas[k].m_date0[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Month%d_%d_0", k, cnt);
            m_flotillas[k].m_month0[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Date%d_%d_1", k, cnt);
            m_flotillas[k].m_date1[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Month%d_%d_1", k, cnt);
            m_flotillas[k].m_month1[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Month%d_%d_1", k, cnt);     // (sic: read twice)
            m_flotillas[k].m_month1[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "DeparturePointLong%d_%d", k, cnt);
            m_flotillas[k].m_departurePointLong[cnt] = g_flotillaIni_8.GetPrivateProfileDouble("Flotilla", name, 0.0);
            sprintf(name, "DeparturePointLat%d_%d", k, cnt);
            m_flotillas[k].m_departurePointLat[cnt] = g_flotillaIni_8.GetPrivateProfileDouble("Flotilla", name, 0.0);
            sprintf(name, "Heading%d_%d", k, cnt);
            m_flotillas[k].m_heading[cnt] = g_flotillaIni_8.GetPrivateProfileFloat("Flotilla", name, 0);
        }
        for (cnt = 0; cnt < m_flotillas[k].m_nbDate; cnt++) {   // (gi6) logic fix: sh3.exe 0x4f5501 counts the NbDate%d value (+8), not NbStartingDate%d
            sprintf(name, "Date%d%d", k, cnt);
            m_flotillas[k].m_date[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Month%d%d", k, cnt);
            m_flotillas[k].m_month[cnt] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "Starting%d%d", k, cnt);
            m_flotillas[k].m_starting[cnt] = g_flotillaIni_8.GetPrivateProfileYesNo("Flotilla", name, false);
            int y = m_flotillas[k].m_date[cnt] - 1939;   // (gi6) before the test, as sh3.exe 0x4f55de
            if (STAB_SEL(m_flotillas[k].m_starting[cnt] && (unsigned)y < 10, m_flotillas[k].m_starting[cnt])) {   // SIM-210: years 1939..1948 only
                m_flotillasByYear[y][0] = m_flotillas[k].m_date[cnt];
                int i; for (i = 0; i < 10; i++)
                    if (m_flotillasByYear[y][1 + i] == -1)
                        break;
                m_flotillasByYear[y][1 + STAB_SEL(i < 10 ? i : 9, i)] = m_flotillas[k].m_flotilla;   // SIM-210: a full year row: the last slot
            }
            sprintf(name, "TypeSub%d%d", k, cnt);
            m_flotillas[k].m_subs[cnt].m_typeSub = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "VersionSub%d%d", k, cnt);
            m_flotillas[k].m_subs[cnt].m_versionSub = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            sprintf(name, "iNbName%d%d", k, cnt);
            m_flotillas[k].m_iNbName = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0); STAB_DO(m_flotillas[k].m_iNbName = StabClamp(m_flotillas[k].m_iNbName, 0, 50))   // SIM-210: m_name[10][50]
            for (int i = 0; i < m_flotillas[k].m_iNbName; i++) {
                sprintf(name, "Name%d%d%d", k, cnt, i);
                g_flotillaIni_8.GetPrivateProfileString("Flotilla", name, "", m_flotillas[k].m_name[cnt][i], 9);
            }
            for (int i = 0; i < 10; i++) {
                sprintf(name, "T%d_%d%d%d", i, k, cnt, 0);
                m_flotillas[k].m_subs[cnt].m_t[0][i] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
                sprintf(name, "T%d_%d%d%d", i, k, cnt, 1);
                m_flotillas[k].m_subs[cnt].m_t[1][i] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
            }
            sprintf(name, "PlayerStartRenown%d%d", k, cnt);
            m_flotillas[k].m_playerStartRenown[cnt] = g_flotillaIni_8.GetPrivateProfileFloat("Flotilla", name, 0);
            char months[12][10] = { "Jan", "Febr", "March", "April", "May", "June",
                                    "July", "Aug", "Sept", "Oct", "Nov", "Dec" };
            for (int mo = 0; mo < 12; mo++)
                for (int a = 0; a < 4; a++)
                    for (int b = 0; b < 5; b++) {
                        sprintf(name, "%s%d%d%d%d", months[mo], k, cnt, a, b);
                        g_flotillaIni_8.GetPrivateProfileString("Flotilla", name, "0", m_flotillas[k].m_months[cnt][mo][a][b], 9);
                    }
        }
        sprintf(name, "NbUboats%d", k);
        m_flotillas[k].m_nbUboats = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0); STAB_DO(m_flotillas[k].m_nbUboats = StabClamp(m_flotillas[k].m_nbUboats, 0, 4))   // SIM-210: m_uboat[4]
        for (int i = 0; i < m_flotillas[k].m_nbUboats; i++) {
            sprintf(name, "Uboat%d_%d", k, i);
            m_flotillas[k].m_uboat[i] = g_flotillaIni_8.GetPrivateProfileInt("Flotilla", name, 0);
        }
    }
    // the crew message templates of the 6 categories (data\cfg\Message_XX.cfg)
    for (int i = 0; i < 6; i++)
        LoadMessageTemplates(i);

    // ---- basic.cfg
    g_crewConfigIdx = 1;
    m_renownReachGridObjCompleted = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "RenownReachGridObjCompleted", 0);
    m_renownPatrolGridObjCompleted = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "RenownPatrolGridObjCompleted", 0);
    m_renownCompletedPatrol = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "CompletedPatrol", 0);

        char sides[3][20] = { "NEUTRAL", "ALLIED", "AXIS" };
        for (int i = 0; i < 3; i++)
            m_sideRenown[i] = g_careerIni_e.GetPrivateProfileFloat("RENOWN", sides[i], 0);

    m_firstRankRenown = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "FirstRankRenown", 0);
    m_secondRankRenown = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "SecondRankRenown", 0);
    m_endCampaign = g_careerIni_e.GetPrivateProfileFloat("RENOWN", "EndCampaign", 0);
    m_decreaseFatigueMax = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "DecreaseFatigueMax", 0);
    m_increaseMoraleMin = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "IncreaseMoraleMin", 0);
    m_renownStepCrew = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "RenownStep", 0);
    m_sunkInPatrol = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "SunkInPatrol", 0);
    m_renownStep2ndClass = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "RenownStep2ndClass", 0);
    m_sunkInPatrol1stClass = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "SunkInPatrol1stClass", 0);
    m_sunkInPatrolGerman = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "SunkInPatrolGerman", 0);
    m_sunkInPatrolKnights = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "SunkInPatrolKnights", 0);
    m_hpStep = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "HpStep", 0);
    m_hpStep1stClass = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "HpStep1stClass", 0);
    m_experienceCrew = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "Experience", 0);
    m_stepForMorale = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "StepForMorale", 0);
    m_stepForFatigue = g_careerIni_e.GetPrivateProfileFloat("MEDALS_CREW", "StepForFatigue", 0);
    for (int i = 0; i < 4; i++) {
        sprintf(name, "RenownStep%d", i);
        m_renownStep[i] = g_careerIni_e.GetPrivateProfileFloat("PROMOTIONS", name, 0);
    }
    int nbExams = g_careerIni_e.GetPrivateProfileInt("NAVAL_ACADEMY", "Nb", 0);
    for (int i = 0; i < nbExams; i++)
        for (int j = 0; j < 4; j++) {
            sprintf(str, "Nivel%d_%d", i, j);
            m_examLimits[i][j] = g_careerIni_e.GetPrivateProfileFloat("NAVAL_ACADEMY", str, 0);
        }
    m_academyBonus = g_careerIni_e.GetPrivateProfileFloat("PLAYER_RENOWN", "AcademyBonus", 0);
    for (int i = 0; i < 4; i++) {
        sprintf(str, "RankLevel%d", i);
        m_rankLevel[i] = g_careerIni_e.GetPrivateProfileFloat("PLAYER_RENOWN", str, 0);
    }
    for (int i = 0; i < 3; i++) {
        sprintf(str, "MedalSettings%d", i);
        m_medalSettings[i] = g_careerIni_e.GetPrivateProfileFloat("PLAYER_RENOWN", str, 0);
    }
    for (int i = 0; i < 7; i++) {
        sprintf(str, "MedalScore%d", i);
        m_medalRenown[i] = g_careerIni_e.GetPrivateProfileFloat("PLAYER_RENOWN", str, 0);
    }
    m_transferFlotilla = g_careerIni_e.GetPrivateProfileInt("TIME", "TransferFlotilla", 0);
    m_nbDaysInBase = g_careerIni_e.GetPrivateProfileInt("TIME", "NbDaysInBase", 0);
    g_daysAtBase = m_nbDaysInBase;
    m_nbPatrolsInFlotilla = g_careerIni_e.GetPrivateProfileInt("TIME", "NbPatrolsInFlotilla", 0);
    m_nbMonthsInFlotilla = g_careerIni_e.GetPrivateProfileInt("TIME", "NbMonthsInFlotilla", 0);
    for (int i = 0; i < 9; i++) {   // [CREW_0..8]: morale / fatigue limits, steps and effects (per crew grade, presumably)
        sprintf(subkey, "CREW_%d", i);
        g_crewMoraleMin[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "MoraleMin", 0);
        g_crewMoraleMax[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "MoraleMax", 0);
        g_crewMoraleStep[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "MoraleStep", 0);
        g_crewFatigueMin[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "FatigueMin", 0);
        g_crewFatigueMax[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "FatigueMax", 0);
        g_crewFatigueStep[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "FatigueStep", 0);
        g_crewCoefMorale[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "CoefMorale", 0);
        g_crewCoefFatigue[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "CoefFatigue", 0);
        g_crewQualEffect[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "QualEffect", 0);
        g_crewHp[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Hp", 0);
        g_crewWounded[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Wounded", 0);
        g_crewDead[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Dead", 0);
        g_crewSunkShips[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "SunkShips", 0);
        // A3-G1-17 (B, FixTorpedoHitMorale): Basic.cfg (stock and GWX) names the key "TorpedoHit" (0.05 in all nine
        // [CREW_n]); "TorpedoImpact" exists in no data, so the morale gain per hit was always 0.  Fixed: "TorpedoHit"
        // is the value when "TorpedoImpact" is absent (a mod that supplies "TorpedoImpact" keeps its value).
        g_crewTorpedoImpact[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "TorpedoImpact", STAB_FIX(FixTorpedoHitMorale) ? g_careerIni_e.GetPrivateProfileFloat(subkey, "TorpedoHit", 0) : 0);
        g_crewExperience[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Experience", 0);
    }
    for (cnt = 0; cnt < 3; cnt++) {
        sprintf(subkey, "COLOR_%d", cnt);
        m_colors[cnt][0] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Red", 0) * (1.0f / 255.0f);
        m_colors[cnt][1] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Green", 0) * (1.0f / 255.0f);
        m_colors[cnt][2] = g_careerIni_e.GetPrivateProfileFloat(subkey, "Blue", 0) * (1.0f / 255.0f);
        m_colors[cnt][3] = 1.0f;
    }
    for (int i = 0; i < 0x79; i++)
        g_crewIdentity[i] = i;
    for (cnt = 0; cnt < 12; cnt++) {   // [FATIGUE_COEF]: 12 fatigue factor sets (regular / specific / bad weather, two values each)
        sprintf(subkey, "RegularFactor%d0", cnt);
        g_fatigueCoef[cnt].m_regular[0] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
        sprintf(subkey, "RegularFactor%d1", cnt);
        g_fatigueCoef[cnt].m_regular[1] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
        sprintf(subkey, "SpecificFactor%d0", cnt);
        g_fatigueCoef[cnt].m_specific[0] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
        sprintf(subkey, "SpecificFactor%d1", cnt);
        g_fatigueCoef[cnt].m_specific[1] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
        sprintf(subkey, "BadWeather%d", cnt);
        g_fatigueCoef[cnt].m_badWeather[0] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
        sprintf(subkey, "BadWeather%d1", cnt);
        g_fatigueCoef[cnt].m_badWeather[1] = g_careerIni_e.GetPrivateProfileFloat("FATIGUE_COEF", subkey, 0);
    }
    sprintf(subkey, "COMPARTMENT");
    for (int i = 0; i < 13; i++) {   // [COMPARTMENT]: crew number and three interval values of 13 compartment types
        sprintf(name, "NumberOfCrew%d", i);
        g_compNumberOfCrew[i] = g_careerIni_e.GetPrivateProfileInt(subkey, name, 0);
        sprintf(name, "Interval1_%d", i);
        g_compInterval1[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, name, 0);
        sprintf(name, "Interval2_%d", i);
        g_compInterval2[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, name, 0);
        sprintf(name, "Interval3_%d", i);
        g_compInterval3[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, name, 0);
    }

    // [SUBMARINE%d]: crew limits, versions and the "Comp%d" records of each boat type
    for (cnt = 0; cnt < 4; cnt++) {
        // (gi6) g_submarineCfg[s] and m_comps[s][k] indexed at each use as in sh3.exe (IV bases 0x5fd334 and &m_count)
        sprintf(name, "SUBMARINE%d", cnt);
        g_submarineCfg[cnt].m_nrMinOff = g_careerIni_e.GetPrivateProfileInt(name, "NrMinOff", 0);
        g_submarineCfg[cnt].m_nrMaxOff = g_careerIni_e.GetPrivateProfileInt(name, "NrMaxOff", 0);
        g_submarineCfg[cnt].m_nrMinPO = g_careerIni_e.GetPrivateProfileInt(name, "NrMinPO", 0);
        g_submarineCfg[cnt].m_nrMaxPO = g_careerIni_e.GetPrivateProfileInt(name, "NrMaxPO", 0);
        g_submarineCfg[cnt].m_nrMinSeamen = g_careerIni_e.GetPrivateProfileInt(name, "NrMinSeamen", 0);
        g_submarineCfg[cnt].m_nrMaxSeamen = g_careerIni_e.GetPrivateProfileInt(name, "NrMaxSeamen", 0);
        g_submarineCfg[cnt].m_nbVersion = g_careerIni_e.GetPrivateProfileInt(name, "NbVersion", 0);
        g_submarineCfg[cnt].m_daysSpentInBase = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpentInBase", 0);
        for (int i = 0; i < g_submarineCfg[cnt].m_nbVersion; i++) {
            sprintf(key, "Version%d", i);
            g_submarineCfg[cnt].m_version[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Name%d", i);
            g_careerIni_e.GetPrivateProfileString(name, key, "", g_submarineCfg[cnt].m_name[i], 0x13);
            sprintf(key, "Month%d", i);
            g_submarineCfg[cnt].m_month[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Year%d", i);
            g_submarineCfg[cnt].m_year[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        }

        for (int k = 0; k < 15; k++) {
            m_comps[cnt][k].m_type = -1;
            m_comps[cnt][k].m_count = -1;
            for (int j = 0; j < 15; j++) {
                m_comps[cnt][k].m_subs[j][0] = 0;
                m_comps[cnt][k].m_slots[j] = -100;
            }
        }
        int nbComp = g_careerIni_e.GetPrivateProfileInt(name, "NbComp", -1);
        for (int k = 0; k < nbComp; k++) {
            // compartment k: its type, crew count, the crew slot ids (keys named by Subs%d%d), days of leave
            sprintf(key, "Comp%d", k);
            m_comps[cnt][k].m_type = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Nb%d", k);
            m_comps[cnt][k].m_count = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            for (int j = 0; j < m_comps[cnt][k].m_count; j++) {
                sprintf(key, "Subs%d%d", k, j);
                g_careerIni_e.GetPrivateProfileString(name, key, "", m_comps[cnt][k].m_subs[j], 0x31);
                sprintf(key, "%s", m_comps[cnt][k].m_subs[j]);
                m_comps[cnt][k].m_slots[j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
                sprintf(key, "TimeRecovery%d%d", k, j);
                m_comps[cnt][k].m_timeRecovery[j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
        }
        for (int i = 0; i < 200; i++) {
            sprintf(key, "%d", i);
            m_subCrewSlots[cnt][i] = (unsigned char)g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        }
    }

    // [SUBMARINE_AMMO%d]: torpedo room layout per boat type and year
    for (cnt = 0; cnt < 11; cnt++) {
        // tube counts and per year: tube/reload slot contents, guns and upgrades available (-100: none), renown
        sprintf(name, "SUBMARINE_AMMO%d", cnt);
        g_subAmmoCfg[cnt].m_type = g_careerIni_e.GetPrivateProfileInt(name, "Type", 0);
        g_subAmmoCfg[cnt].m_version = g_careerIni_e.GetPrivateProfileInt(name, "Version", 0);
        g_subAmmoCfg[cnt].m_foreTubes = g_careerIni_e.GetPrivateProfileInt(name, "ForeTubes", 0);
        g_subAmmoCfg[cnt].m_aftTubes = g_careerIni_e.GetPrivateProfileInt(name, "AftTubes", 0);
        g_subAmmoCfg[cnt].m_foreResIntern = g_careerIni_e.GetPrivateProfileInt(name, "ForeResIntern", 0);
        g_subAmmoCfg[cnt].m_foreResExtern = g_careerIni_e.GetPrivateProfileInt(name, "ForeResExtern", 0);
        g_subAmmoCfg[cnt].m_foreResExtra = g_careerIni_e.GetPrivateProfileInt(name, "ForeResExtra", 0);
        g_subAmmoCfg[cnt].m_aftResIntern = g_careerIni_e.GetPrivateProfileInt(name, "AftResIntern", 0);
        g_subAmmoCfg[cnt].m_aftResExtern = g_careerIni_e.GetPrivateProfileInt(name, "AftResExtern", 0);
        g_shellSlots[cnt] = g_careerIni_e.GetPrivateProfileInt(name, "ShellSlots", 0);
        g_subAmmoCfg[cnt].m_nbYears = g_careerIni_e.GetPrivateProfileInt(name, "NbYears", 0);
        g_careerIni_e.GetPrivateProfileString(name, "SNK_MASK", "", g_subAmmoCfg[cnt].m_snkMask, 0x31);
        for (int y = 0; y < g_subAmmoCfg[cnt].m_nbYears; y++) {
            sprintf(key, "Year%d", y);
            g_subAmmoCfg[cnt].m_year[y] = g_careerIni_e.GetPrivateProfileInt(name, key, 0);
            for (int k = 0; k < g_subAmmoCfg[cnt].m_foreTubes; k++) {
                sprintf(key, "ForeTube%d%d", y, k);
                g_subAmmoCfg[cnt].m_foreTubeSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_aftTubes; k++) {
                sprintf(key, "AftTubes%d%d", y, k);
                g_subAmmoCfg[cnt].m_aftTubesSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_foreResIntern; k++) {
                sprintf(key, "ForeResIntern%d%d", y, k);
                g_subAmmoCfg[cnt].m_foreResInternSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_foreResExtern; k++) {
                sprintf(key, "ForeResExtern%d%d", y, k);
                g_subAmmoCfg[cnt].m_foreResExternSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_foreResExtra; k++) {
                sprintf(key, "ForeResExtra%d%d", y, k);
                g_subAmmoCfg[cnt].m_foreResExtraSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_aftResIntern; k++) {
                sprintf(key, "AftResIntern%d%d", y, k);
                g_subAmmoCfg[cnt].m_aftResInternSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            for (int k = 0; k < g_subAmmoCfg[cnt].m_aftResExtern; k++) {
                sprintf(key, "AftResExtern%d%d", y, k);
                g_subAmmoCfg[cnt].m_aftResExternSlot[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            sprintf(key, "Z01_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][0] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][0] = -100;
            sprintf(key, "M01_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][1] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][1] = -100;
            sprintf(key, "A01_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][2] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][2] = -100;
            sprintf(key, "A02_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][3] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][3] = -100;
            sprintf(key, "S01_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][4] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][4] = -100;
            sprintf(key, "S02_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][5] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][5] = -100;
            sprintf(key, "S03_%d%d", y, 0);
            if (g_careerIni_e.EntryExists(name, key))
                g_subAmmoCfg[cnt].m_guns[y][6] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            else
                g_subAmmoCfg[cnt].m_guns[y][6] = -100;
            char upgrades[10][50] = { "SuperCharger", "Batteries", "Hydrophone", "Sonar", "Radar",
                                      "RadarWarningReceiver", "Decoy_Launcher", "Snorkel",
                                      "SonarCoatings", "RadarCoatings" };
            for (int k = 0; k < 10; k++) {
                sprintf(key, "%s_%d%d", upgrades[k], y, 0);
                if (g_careerIni_e.EntryExists(name, key))
                    g_subAmmoCfg[cnt].m_upgrades[y][k] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
                else
                    g_subAmmoCfg[cnt].m_upgrades[y][k] = -100;
            }
            sprintf(key, "Renown%d", y);
            g_subAmmoCfg[cnt].m_renown[y] = g_careerIni_e.GetPrivateProfileFloat(name, key, 0);
        }
    }

    for (int i = 0; i < 11; i++)
        for (int j = 0; j < 15; j++)
            m_compCrew[i][j] = -100;
    m_openComp = g_careerIni_e.GetPrivateProfileFloat("DAMAGE", "OpenComp", 1.0f);
    m_partiallyOpenComp = g_careerIni_e.GetPrivateProfileFloat("DAMAGE", "PartiallyOpenComp", 0.5f);
    m_enclosedComp = g_careerIni_e.GetPrivateProfileFloat("DAMAGE", "EnclosedComp", 0.1f);
    for (cnt = 0; cnt < 10; cnt++) {
        // torpedo type: availability date (and prototype date) and its renown value
        sprintf(name, "TORPEDO_TYPE%d", cnt);
        m_torpedoTypes[cnt].m_idx = g_careerIni_e.GetPrivateProfileInt(name, "Idx", -1);
        m_torpedoTypes[cnt].m_year = g_careerIni_e.GetPrivateProfileInt(name, "Year", -1);
        m_torpedoTypes[cnt].m_month = g_careerIni_e.GetPrivateProfileInt(name, "Month", -1);
        m_torpedoTypes[cnt].m_prototypeYear = g_careerIni_e.GetPrivateProfileInt(name, "PrototypeYear", -1);
        m_torpedoTypes[cnt].m_prototypeMonth = g_careerIni_e.GetPrivateProfileInt(name, "PrototypeMonth", -1);
        m_torpedoTypes[cnt].m_renown = g_careerIni_e.GetPrivateProfileFloat(name, "Renown", -1.0f);
    }
    for (cnt = 0; cnt < 13; cnt++) {
        // conning tower type: availability date, the boats it fits, its gun mounts and renown value
        sprintf(name, "CONING_TYPE%d", cnt);
        m_coningTypes[cnt].m_idx = g_careerIni_e.GetPrivateProfileInt(name, "Idx", -1);
        m_coningTypes[cnt].m_year = g_careerIni_e.GetPrivateProfileInt(name, "Year", -1);
        m_coningTypes[cnt].m_month = g_careerIni_e.GetPrivateProfileInt(name, "Month", -1);
        m_coningTypes[cnt].m_subNb = g_careerIni_e.GetPrivateProfileInt(name, "SubNb", -1);
        m_coningTypes[cnt].m_renown = g_careerIni_e.GetPrivateProfileFloat(name, "Renown", -1.0f);
        for (int j = 0; j < m_coningTypes[cnt].m_subNb; j++) {
            sprintf(key, "SubType%d", j);
            m_coningTypes[cnt].m_subs[j].m_type = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "SubVersion%d", j);
            m_coningTypes[cnt].m_subs[j].m_version = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        }
        if (g_careerIni_e.EntryExists(name, "M01"))
            m_coningTypes[cnt].m_guns[0] = g_careerIni_e.GetPrivateProfileInt(name, "M01", -1);
        else
            m_coningTypes[cnt].m_guns[0] = -100;
        if (g_careerIni_e.EntryExists(name, "A01"))
            m_coningTypes[cnt].m_guns[1] = g_careerIni_e.GetPrivateProfileInt(name, "A01", -1);
        else
            m_coningTypes[cnt].m_guns[1] = -100;
        if (g_careerIni_e.EntryExists(name, "A02"))
            m_coningTypes[cnt].m_guns[2] = g_careerIni_e.GetPrivateProfileInt(name, "A02", -1);
        else
            m_coningTypes[cnt].m_guns[2] = -100;
        if (g_careerIni_e.EntryExists(name, "S01"))
            m_coningTypes[cnt].m_guns[3] = g_careerIni_e.GetPrivateProfileInt(name, "S01", -1);
        else
            m_coningTypes[cnt].m_guns[3] = -100;
        if (g_careerIni_e.EntryExists(name, "S02"))
            m_coningTypes[cnt].m_guns[4] = g_careerIni_e.GetPrivateProfileInt(name, "S02", -1);
        else
            m_coningTypes[cnt].m_guns[4] = -100;
        if (g_careerIni_e.EntryExists(name, "S03"))
            m_coningTypes[cnt].m_guns[5] = g_careerIni_e.GetPrivateProfileInt(name, "S03", -1);
        else
            m_coningTypes[cnt].m_guns[5] = -100;
    }
    // one block per gun section
    sprintf(name, "Z01");
    m_gunCfg[0].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[0].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[0].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[0].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[0].m_dummy[cnt], 0x31);
    }
    sprintf(name, "M01");
    m_gunCfg[1].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[1].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[1].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[1].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[1].m_dummy[cnt], 0x31);
    }
    sprintf(name, "A01");
    m_gunCfg[2].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[2].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[2].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[2].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[2].m_dummy[cnt], 0x31);
    }
    sprintf(name, "A02");
    m_gunCfg[3].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[3].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[3].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[3].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[3].m_dummy[cnt], 0x31);
    }
    sprintf(name, "S01");
    m_gunCfg[4].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[4].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[4].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[4].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[4].m_dummy[cnt], 0x31);
    }
    sprintf(name, "S02");
    m_gunCfg[5].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[5].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[5].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[5].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[5].m_dummy[cnt], 0x31);
    }
    sprintf(name, "S03");
    m_gunCfg[6].m_nbGuns = g_careerIni_e.GetPrivateProfileInt(name, "NbGuns", -1);
    m_gunCfg[6].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
    for (cnt = 0; cnt < m_gunCfg[6].m_nbGuns; cnt++) {
        sprintf(key, "Idx%d", cnt);
        m_gunCfg[6].m_idx[cnt] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
        sprintf(key, "Dummy%d", cnt);
        g_careerIni_e.GetPrivateProfileString(name, key, "", m_gunCfg[6].m_dummy[cnt], 0x31);
    }
    sprintf(name, "LINE_COLORS");
    sprintf(key, "ColorSelected");
    g_careerIni_e.GetPrivateProfileString(name, key, "", text, 0x31);
    sscanf(text, "0x%X", &m_lineColors[0]);
    sprintf(key, "ColorNotSelectable");
    g_careerIni_e.GetPrivateProfileString(name, key, "", text, 0x31);
    sscanf(text, "0x%X", &m_lineColors[1]);
    sprintf(key, "ColorOthers");
    g_careerIni_e.GetPrivateProfileString(name, key, "", text, 0x31);
    sscanf(text, "0x%X", &m_lineColors[2]);
    for (cnt = 0; cnt < 11; cnt++) {
        // deck/flak gun ammunition: availability date, which shell kinds (AP/HE/AA/SS) it has, renown value
        sprintf(name, "AMMO_TYPE%d", cnt);
        m_ammoTypes[cnt].m_idx = g_careerIni_e.GetPrivateProfileInt(name, "Idx", -1);
        m_ammoTypes[cnt].m_year = g_careerIni_e.GetPrivateProfileInt(name, "Year", -1);
        m_ammoTypes[cnt].m_month = g_careerIni_e.GetPrivateProfileInt(name, "Month", -1);
        if (g_careerIni_e.EntryExists(name, "AP")) m_ammoTypes[cnt].m_ap = g_careerIni_e.GetPrivateProfileInt(name, "AP", -1); else m_ammoTypes[cnt].m_ap = 0;
        if (g_careerIni_e.EntryExists(name, "HE")) m_ammoTypes[cnt].m_he = g_careerIni_e.GetPrivateProfileInt(name, "HE", -1); else m_ammoTypes[cnt].m_he = 0;
        if (g_careerIni_e.EntryExists(name, "AA")) m_ammoTypes[cnt].m_aa = g_careerIni_e.GetPrivateProfileInt(name, "AA", -1); else m_ammoTypes[cnt].m_aa = 0;
        if (g_careerIni_e.EntryExists(name, "SS")) m_ammoTypes[cnt].m_ss = g_careerIni_e.GetPrivateProfileInt(name, "SS", -1); else m_ammoTypes[cnt].m_ss = 0;
        m_ammoTypes[cnt].m_renown = g_careerIni_e.GetPrivateProfileFloat(name, "Renown", -1.0f);
    }
    for (int i = 0; i < 4; i++) {
        sprintf(name, "SUBMARINE_AMMOLIMITS%d", i + 1);
        g_maxAmmoPerSlot[i] = g_careerIni_e.GetPrivateProfileInt(name, "MaxAmmoPerSlot", 0); STAB_DO(if (g_maxAmmoPerSlot[i] == 0) g_maxAmmoPerSlot[i] = 1)   // SH3B-38: the shell page divides by it (only PageShell reads it)
    }

    // [EQUIP%d] (0: speed boost, 1: energy) and [SPECIAL%d]
    for (cnt = 0; cnt < 7; cnt++) {
        // equipment items: availability date, boats (Sub/Vers) they fit, renown value, item names
        sprintf(name, "EQUIP%d", cnt);
        m_equip[cnt].m_nb = g_careerIni_e.GetPrivateProfileInt(name, "Nb", -1);
        m_equip[cnt].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
        for (int i = 0; i < m_equip[cnt].m_nb; i++) {
            sprintf(key, "NameIdx%d", i);
            m_equip[cnt].m_nameIdx[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Year%d", i);
            m_equip[cnt].m_year[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Month%d", i);
            m_equip[cnt].m_month[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "NbSub%d", i);
            m_equip[cnt].m_nbSub[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Renown%d", i);
            m_equip[cnt].m_renown[i] = g_careerIni_e.GetPrivateProfileFloat(name, key, -1.0f);
            for (int j = 0; j < m_equip[cnt].m_nbSub[i]; j++) {
                m_equip[cnt].m_name[i][j][0] = 0;
                sprintf(key, "Sub%d%d", i, j);
                m_equip[cnt].m_sub[i][j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
                sprintf(key, "Vers%d%d", i, j);
                m_equip[cnt].m_vers[i][j] = -1;
                if (g_careerIni_e.EntryExists(name, key))
                    m_equip[cnt].m_vers[i][j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
                if ((cnt == 0 && i == 2) || cnt == 2 || cnt == 4) {   // gi5: an || chain (sh3.exe 0x4f8551: test e / cmp i,2 / cmp e,2 / cmp e,4 branches); the ?: form gave a sete value and 16 extra bytes
                    sprintf(key, "Name%d%d", i, j);
                    g_careerIni_e.GetPrivateProfileString(name, key, "", m_equip[cnt].m_name[i][j], 0x1d);
                }
            }
            if (m_equip[cnt].m_name[i][0][0] == 0) {
                sprintf(key, "Name%d", i);
                g_careerIni_e.GetPrivateProfileString(name, key, "", m_equip[cnt].m_name[i][0], 0x1d);
            }
            if (cnt == 1) {
                sprintf(key, "Energy%d", i);
                m_equip[cnt].m_value[i] = g_careerIni_e.GetPrivateProfileFloat(name, key, -1.0f);
            } else if (cnt == 0) {
                sprintf(key, "SpeedBoost%d", i);
                m_equip[cnt].m_value[i] = g_careerIni_e.GetPrivateProfileFloat(name, key, -1.0f);
            }
        }
    }
    for (cnt = 0; cnt < 3; cnt++) {
        // special items, same keys as [EQUIP%d] without the per-boat names
        sprintf(name, "SPECIAL%d", cnt);
        m_special[cnt].m_nb = g_careerIni_e.GetPrivateProfileInt(name, "Nb", -1);
        m_special[cnt].m_daysSpent = g_careerIni_e.GetPrivateProfileInt(name, "DaysSpent", -1);
        for (int i = 0; i < m_special[cnt].m_nb; i++) {
            sprintf(key, "NameIdx%d", i);
            m_special[cnt].m_nameIdx[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Year%d", i);
            m_special[cnt].m_year[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Month%d", i);
            m_special[cnt].m_month[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "NbSub%d", i);
            m_special[cnt].m_nbSub[i] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            sprintf(key, "Renown%d", i);
            m_special[cnt].m_renown[i] = g_careerIni_e.GetPrivateProfileFloat(name, key, -1.0f);
            for (int j = 0; j < m_special[cnt].m_nbSub[i]; j++) {
                sprintf(key, "Sub%d%d", i, j);
                m_special[cnt].m_sub[i][j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
                sprintf(key, "Vers%d%d", i, j);
                m_special[cnt].m_vers[i][j] = -1;
                if (g_careerIni_e.EntryExists(name, key))
                    m_special[cnt].m_vers[i][j] = g_careerIni_e.GetPrivateProfileInt(name, key, -1);
            }
            sprintf(key, "Name%d", i);
            g_careerIni_e.GetPrivateProfileString(name, key, "", m_special[cnt].m_name[i][0], 0x1d);
        }
    }
    LoadCrewConfig();

    // ---- medals.cfg / submarine.cfg
    char section[50];   // FITTED size (49..52: the slot below damage[] at 0x49c)
    for (int i = 0; i < 9; i++) {
        sprintf(section, "AWARDED_MEDAL_%d", i);
        g_awardedMedals[i].m_idx = g_crewCfgIni_8.GetPrivateProfileInt(section, "Idx", -1);
        g_awardedMedals[i].m_cantity = g_crewCfgIni_8.GetPrivateProfileInt(section, "Cantity", -1);
    }
    for (int i = 0; i < 20; i++) {
        sprintf(section, "EQUIPMENT_%d", i);
        g_equipment[i].m_idx = g_submarineIni_a.GetPrivateProfileInt(section, "Idx", -1);
        g_equipment[i].m_idxVersion = g_submarineIni_a.GetPrivateProfileInt(section, "Idx_Version", -1);
        g_equipment[i].m_cantity = g_submarineIni_a.GetPrivateProfileInt(section, "Cantity", -1);
    }
    for (int i = 0; i < 20; i++) {
        sprintf(section, "WEAPON_%d", i);
        g_weapons[i].m_idx = g_submarineIni_a.GetPrivateProfileInt(section, "Idx", -1);
        g_weapons[i].m_idxVersion = g_submarineIni_a.GetPrivateProfileInt(section, "Idx_Version", -1);
        g_weapons[i].m_cantity = g_submarineIni_a.GetPrivateProfileInt(section, "Cantity", -1);
    }
    g_gameInfoInit = true;
}
// Selects crew configuration n of the campaign's boat type (data\cfg\crew_config_<II|VII|IX|XXI>_<n>.cfg) and loads it.
// FUNCTION: SH3 0x004f8af0
void CGameInfo::SetCrewConfig(int n)
{
    char path[52];
    if (STAB_FIX(FixPortTorpedoLoadout))    // A3-G1-39: a new career or a single mission begins: the torpedo page's port arrangement belongs to no career
        StabPortLoadoutReset();
    STAB_RET((unsigned)g_CampaignMode > 3)   // GB-08: a mode outside 0..3 left path uninitialised
    switch (g_CampaignMode) {
    case 0: sprintf(path, "data\\cfg\\crew_config_II_%d.cfg", n); break;
    case 1: sprintf(path, "data\\cfg\\crew_config_VII_%d.cfg", n); break;
    case 2: sprintf(path, "data\\cfg\\crew_config_IX_%d.cfg", n); break;
    case 3: sprintf(path, "data\\cfg\\crew_config_XXI_%d.cfg", n); break;
    }
    g_crewConfigIdx = n;
    g_crewIni_a.Destroy();
    g_crewIni_a.CreateIniData(path);
    LoadCrewConfig();
}

// Index of the current player's career (or of the first free slot).
// FUNCTION: SH3 0x004f8b90
void CGameInfo::FindCareerSlot(int *out)
{
    char cwd[256];
    char dir[1024];
    char path[1024];
    _finddata_t fd;
    if (g_nbCareer > 110) {
        getcwd(cwd, 260);
        sprintf(dir, "%s/data/Cfg/Careers", GetUserPath());
        int res = chdir(dir);
        long h = _findfirst("*", &fd);
        if (h == -1) {
            _findclose(h);
            return;
        }
        do {
            if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && (fd.attrib & _A_SUBDIR)) {
                chdir(fd.name);
                if (!HasCareersFile()) {
                    chdir("../");
                    sprintf(path, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), fd.name);
                    DeleteFolder(path);
                } else
                    chdir("../");
            }
        } while (_findnext(h, &fd) == 0);
        _findclose(h);
        if (res == 0)
            chdir(cwd);
        LoadCareerList();
    }
    for (int i = 0; i < g_nbCareer; i++) {
        if (strcmpi(g_PlayerName, m_careers[i]->m_name) == 0 || m_careers[i]->m_name[0] == 0) {
            *out = i;
            return;
        }
    }
    *out = g_nbCareer;
}
// Slot for a new career of the current player (-1 if the name is taken); prunes folders without a Careers file above 109 careers.
// FUNCTION: SH3 0x004f8d70
void CGameInfo::NewCareerSlot(int *out)
{
    for (int i = 0; i < g_nbCareer; i++) {
        if (strcmpi(g_PlayerName, m_careers[i]->m_name) == 0) {
            *out = -1;
            return;
        }
    }

    char cwd[256];
    char dir[1024];
    char path[1024];
    _finddata_t fd;
    if (g_nbCareer > 109) {
        getcwd(cwd, 260);
        sprintf(dir, "%s/data/Cfg/Careers", GetUserPath());
        int res = chdir(dir);
        long h = _findfirst("*", &fd);
        if (h == -1) {
            _findclose(h);
            return;
        }
        do {
            if (strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && (fd.attrib & _A_SUBDIR)) {
                chdir(fd.name);
                if (!HasCareersFile()) {
                    chdir("../");
                    sprintf(path, "%s\\data\\cfg\\Careers\\%s", GetUserPath(), fd.name);
                    DeleteFolder(path);
                } else
                    chdir("../");
            }
        } while (_findnext(h, &fd) == 0);
        _findclose(h);
        if (res == 0)
            chdir(cwd);
        LoadCareerList();
    }
    *out = g_nbCareer > 0 ? g_nbCareer : 0;
    if (g_nbCareer < 0)
        g_nbCareer = 0;
    g_nbCareer++;
    m_curPatrol = 0;
    m_281838 = true;
}

// Lists the save games (.cfg) of a patrol folder and sorts them by date.
// FUNCTION: SH3 0x004f8f80
void CGameInfo::GetSavedFilesPerPatrol(int patrol)
{
    char cwd[1024];
    char path[1024];
    char name[256];
    _finddata_t fd;
    int career = m_curCareer;
    CheckIndex(career, patrol, "GetSavedFilesPerPatrol");
    getcwd(cwd, 260);
    sprintf(path, "%s/data/Cfg/Careers/%s/%d", GetUserPath(), g_PlayerName, patrol);
    int res = chdir(path);
    int n = 0;
    if (res == -1) {
        m_patrols[career][patrol].m_nSaves = 0;
        return;
    }
    STAB_DO(StabCleanSaveLeftovers())     // the leftovers of an interrupted save are not listed as saves (StabFile.h)
    long h = _findfirst("*", &fd);
    if (h == -1) {
        _findclose(h); STAB_DO(chdir(cwd); m_patrols[career][patrol].m_nSaves = 0)     // GW-GetSavedFilesPerPatrol: cwd back, no stale count
        return;
    }
    do { STAB_DO(if (n >= 100) break)    // GW-GetSavedFilesPerPatrol: m_saves holds 100
        if (!(fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") != 0 && strcmp(fd.name, "..") != 0 && strstr(fd.name, ".cfg")) {
            STAB_DO(if (strstr(fd.name, "crew_config_") != fd.name || strlen(fd.name) >= 12 + 4 + 0x20 || _stricmp(fd.name + strlen(fd.name) - 4, ".cfg")) continue)   // GW-GetSavedFilesPerPatrol: only crew_config_<name>.cfg whose name fits the 32-byte slot
            if (StabOn())           // A2-EXE-05: the name is cut out of fd.name, not via the slot (the whole file name overflowed m_saves[99])
                StabCopy(name, fd.name + 12, sizeof name);
            else {
                strcpy(m_patrols[career][patrol].m_saves[n], fd.name);
                strcpy(name, m_patrols[career][patrol].m_saves[n] + 12);
            }
            name[strlen(name) - 4] = 0;
            strcpy(m_patrols[career][patrol].m_saves[n++], name);
        }
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    m_patrols[career][patrol].m_nSaves = n;
    SortSavesByDate(patrol);
    if (res == 0)
        chdir(cwd);
}

// Re-orders the save games of a patrol by their file dates.
// FUNCTION: SH3 0x004ef240
void CGameInfo::SortSavesByDate(int patrol)
{
    char text[256];
    long times[256];
    long dates[256];
    char path[1024];
    char names[256][50];
    int career = m_curCareer;
    int i;
    for (i = 0; i < m_patrols[career][patrol].m_nSaves; i++) {
        sprintf(path, "%s/data/Cfg/Careers/%s/%d/%s.sav", GetUserPath(), g_PlayerName, patrol, m_patrols[career][patrol].m_saves[i]);
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
        GetFileWriteTime(h, text, &dates[i], &times[i]);
        CloseHandle(h);
    }
    int n = 0;
    for (int k = PopEarliest(career, patrol, dates, times); k < m_patrols[career][patrol].m_nSaves; k = PopEarliest(career, patrol, dates, times))
        strcpy(names[n++], m_patrols[career][patrol].m_saves[k]);
    for (i = 0; i < m_patrols[career][patrol].m_nSaves; i++)
        strcpy(m_patrols[career][patrol].m_saves[i], names[i]);
}

// Reads the CREW_MEMBER_%d sections of the crew configuration (g_crewIni_a) into the
// 121 crew records, counts the crew per grade class and clamps the model indices to
// the head/body sets found on disk.
// FUNCTION: SH3 0x004ef450
void CGameInfo::LoadCrewConfig()
{
    char sec[52];
    char key[52];
    char flagKey[20];
    g_nSeamen = 0;
    g_nPettyOfficers = 0;
    g_nOfficers = 0;
    for (int i = 0; i < 121; i++) {
        int k;
        sprintf(sec, "CREW_MEMBER_%d", i);
        g_crewIni_a.GetPrivateProfileString(sec, "Name", "", g_crew[i].name, 49);
        g_crew[i].m_index = g_crewIni_a.GetPrivateProfileInt(sec, "Index", 0);
        g_crew[i].id = g_crewIni_a.GetPrivateProfileInt(sec, "NrComp", -1);
        g_crew[i].m_type = g_crewIni_a.GetPrivateProfileInt(sec, "Type", 0);
        g_crew[i].m_grade = g_crewIni_a.GetPrivateProfileInt(sec, "Grad", 0); STAB_DO(if (i != 1) g_crew[i].m_grade = StabClamp(g_crew[i].m_grade, 0, 8))   // SH3A-46/SH3A-13; A2-EXE-02: record 1 keeps its value, as in LoadCrewFile (H.sie stores the BdU tonnage there; this runs on every barracks close with the career crew file loaded)
        g_crew[i].m_renown = g_crewIni_a.GetPrivateProfileFloat(sec, "Renown", 0);
        g_crew[i].m_patrols = g_crewIni_a.GetPrivateProfileInt(sec, "Patrols", 0);
        g_crew[i].m_4c = false;
        g_crew[i].m_ac = false;
        if (g_crew[i].id != -1) {   // aboard: count by grade (0..2 seamen, 3..5 petty officers, 6..8 officers)
            switch (g_crew[i].m_grade) {
            case 0:
            case 1:
            case 2:
                g_nSeamen++;
                break;
            case 3:
            case 4:
            case 5:
                g_nPettyOfficers++;
                break;
            case 6:
            case 7:
            case 8:
                g_nOfficers++;
                break;
            }
        }
        g_crew[i].m_morale = g_crewIni_a.GetPrivateProfileFloat(sec, "Morale", 0);
        g_crew[i].m_fatigue = g_crewIni_a.GetPrivateProfileFloat(sec, "Fatigue", 0);
        g_crew[i].m_healthStatus = g_crewIni_a.GetPrivateProfileInt(sec, "HealthStatus", 0);
        g_crew[i].m_wasWounded = g_crewIni_a.GetPrivateProfileYesNo(sec, "WasWounded", false);
        g_crew[i].m_hitPoints = g_crewIni_a.GetPrivateProfileFloat(sec, "HitPoints", 0);
        g_crew[i].m_exp = g_crewIni_a.GetPrivateProfileFloat(sec, "Experience", 0);
        g_crew[i].m_rank = g_crewIni_a.GetPrivateProfileInt(sec, "Rank", 0);
        g_crew[i].m_nQual = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "NrQual", 0), 0, 3), g_crewIni_a.GetPrivateProfileInt(sec, "NrQual", 0));   // GW-LoadCrewFile: crew-file values bounded
        for (k = 0; k < g_crew[i].m_nQual; k++) {
            if (g_crew[i].m_type) {
                sprintf(key, "Qualification%d", k);
                g_crew[i].m_qual[k] = g_crewIni_a.GetPrivateProfileInt(sec, key, 0);
            }
        }
        if (g_crew[i].m_type == 2)
            g_crew[i].m_special = g_crewIni_a.GetPrivateProfileInt(sec, "SpecialAbility", -1);
        for (k = 0; k < 9; k++) {
            sprintf(key, "MedalsInx%d", k);
            g_crew[i].m_medalIdx[k] = g_crewIni_a.GetPrivateProfileInt(sec, key, -1);
        }
        if (g_crew[i].m_grade >= 6) {
            g_crew[i].m_head = g_crewIni_a.GetPrivateProfileInt(sec, "HeadIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_head >= (unsigned)StabClamp(m_headSets[0].m_nNations, 0, 20), g_crew[i].m_head > m_headSets[0].m_nNations - 1))
                g_crew[i].m_head = STAB_SEL(StabWrap(g_crew[i].m_head, StabClamp(m_headSets[0].m_nNations, 0, 20)), g_crew[i].m_head % m_headSets[0].m_nNations);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_headTga = g_crewIni_a.GetPrivateProfileInt(sec, "HeadTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_headTga >= (unsigned)m_headSets[0].m_nHeadTga[g_crew[i].m_head], g_crew[i].m_headTga > m_headSets[0].m_nHeadTga[g_crew[i].m_head] - 1))
                g_crew[i].m_headTga = STAB_SEL(StabWrap(g_crew[i].m_headTga, m_headSets[0].m_nHeadTga[g_crew[i].m_head]), g_crew[i].m_headTga % m_headSets[0].m_nHeadTga[g_crew[i].m_head]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_body = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0), 0, 1), g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0));   // GW-LoadCrewFile: crew-file values bounded
            if (g_crew[i].m_body == 0)
                g_crew[i].m_headTga = 0;
            g_crew[i].m_bodyTga = g_crewIni_a.GetPrivateProfileInt(sec, "BodyTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_bodyTga >= (unsigned)m_headSets[0].m_nTga[g_crew[i].m_body], g_crew[i].m_bodyTga > m_headSets[0].m_nTga[g_crew[i].m_body] - 1))
                g_crew[i].m_bodyTga = STAB_SEL(StabWrap(g_crew[i].m_bodyTga, m_headSets[0].m_nTga[g_crew[i].m_body]), g_crew[i].m_bodyTga % m_headSets[0].m_nTga[g_crew[i].m_body]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_hasHelmet = g_crewIni_a.GetPrivateProfileYesNo(sec, "HasHelmet", false);
            g_crew[i].m_helmet = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetIdx", 0);
            g_crew[i].m_helmetTga = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetTgaIdx", 0);
        } else {
            g_crew[i].m_head = g_crewIni_a.GetPrivateProfileInt(sec, "HeadIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_head >= (unsigned)StabClamp(m_headSets[1].m_nNations, 0, 20), g_crew[i].m_head > m_headSets[1].m_nNations - 1))
                g_crew[i].m_head = STAB_SEL(StabWrap(g_crew[i].m_head, StabClamp(m_headSets[1].m_nNations, 0, 20)), g_crew[i].m_head % m_headSets[1].m_nNations);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_headTga = g_crewIni_a.GetPrivateProfileInt(sec, "HeadTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_headTga >= (unsigned)m_headSets[1].m_nHeadTga[g_crew[i].m_head], g_crew[i].m_headTga > m_headSets[1].m_nHeadTga[g_crew[i].m_head] - 1))
                g_crew[i].m_headTga = STAB_SEL(StabWrap(g_crew[i].m_headTga, m_headSets[1].m_nHeadTga[g_crew[i].m_head]), g_crew[i].m_headTga % m_headSets[1].m_nHeadTga[g_crew[i].m_head]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_body = STAB_SEL(StabClamp(g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0), 0, 1), g_crewIni_a.GetPrivateProfileInt(sec, "BodyIdx", 0));   // GW-LoadCrewFile: crew-file values bounded
            if (g_crew[i].m_body == 0)
                g_crew[i].m_headTga = 0;
            g_crew[i].m_bodyTga = g_crewIni_a.GetPrivateProfileInt(sec, "BodyTgaIdx", 0);
            if (STAB_SEL((unsigned)g_crew[i].m_bodyTga >= (unsigned)m_headSets[1].m_nTga[g_crew[i].m_body], g_crew[i].m_bodyTga > m_headSets[1].m_nTga[g_crew[i].m_body] - 1))
                g_crew[i].m_bodyTga = STAB_SEL(StabWrap(g_crew[i].m_bodyTga, m_headSets[1].m_nTga[g_crew[i].m_body]), g_crew[i].m_bodyTga % m_headSets[1].m_nTga[g_crew[i].m_body]);   // GW-LoadCrewFile: crew-file values bounded
            g_crew[i].m_hasHelmet = g_crewIni_a.GetPrivateProfileYesNo(sec, "HasHelmet", false);
            g_crew[i].m_helmet = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetIdx", 0);
            g_crew[i].m_helmetTga = g_crewIni_a.GetPrivateProfileInt(sec, "HelmetTgaIdx", 0);
        }
        g_crew[i].m_voice = g_crewIni_a.GetPrivateProfileInt(sec, "VoiceIdx", 0);
        g_crew[i].m_prom = g_crewIni_a.GetPrivateProfileYesNo(sec, "Prom", false);
        for (k = 0; k < 9; k++) {
            sprintf(flagKey, "Medal%d", k);
            g_crew[i].m_medal[k] = g_crewIni_a.GetPrivateProfileYesNo(sec, flagKey, false);
            sprintf(flagKey, "Qual%d", k);
            g_crew[i].m_qualFlag[k] = g_crewIni_a.GetPrivateProfileYesNo(sec, flagKey, false);
        }
    }
    ResetPatrolState();
}

// Log book entry + crew message [cat][msg] of the watch officer, with a date taken
// beforehand; stores value into *pFlag once reported.  The `new` is that of the inlined
// report helper at gameinfo.cpp line 4639 (hence the literal).  FITTED (gi5): `stopCompr` is CrewReport's time-compression tail; both sites pass false (sh3.exe 0x4f91d0 has no SetTimeCompr call), and that folded bool test keeps the function's 44-entry loop rolled as in sh3.exe (codegen-recipes item 80; the fold leaves no code, so the parameter itself is not visible in the binary).
template <class T> __forceinline void WatchReport(CGameInfo *gi, CGameSim *sim, int strId, int cat, int msg,
                                      long date, long time, T value, T *pFlag, bool stopCompr)
{
    char text[256];
    text[0] = 0;
    sprintf(text + strlen(text), "%s", sim->m_getString(strId));
    if (!text[0] || g_crew[2].id == -1 || g_crew[2].m_healthStatus == 2)
        return;
    sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, 4639) CLogText(text, 0, cat, date, time, 0));
    if (pFlag)
        *pFlag = value;
    gi->QueueMessage(cat, msg, date, time);
    if (stopCompr) GetTimeComprManager()->SetTimeCompr(1, 1.0f);
}

// Non-null if the parent of rec's object is on the parent chain of the object ap points to.
__forceinline sObject *IsOnParentChain(sAutoPointer &ap, wpn_Cannon *rec)
{
    for (sObject *o = (sObject *)ap.Get(); o; o = o->parent)
        if (o->parent == rec->target)
            return o->parent;
    return 0;
}

// Updates the damage gauges of the boat (torpedo tubes / equipment, damage zones, hull,
// injured crew) and reports hull damage (text 0x253) and worsening damage (0x25c).
// Returns 1 if some damage got worse, 2 if something is damaged, else 0.
// FUNCTION: SH3 0x004f91d0 (fableB5: the gauge call written per conning-tower arm; the 44-item loop is rolled as in sh3.exe (WatchReport's folded stopCompr, item 80); gi6: the zone child read at each use; fableS5: WatchReport leaves by an early `return` (its exit is a second edge into the join behind the report, so the tail web of `this` has benefit 0 and is reloaded per block, and the flag pointer is folded into its use: item 188))
int CGameInfo::CheckDamageStatus(int *msg, CGameSim *sim, int atSurface, bool *unused)
{
    if (g_gameMode == 3)   // museum: no damage reports
        return 0;
    int nTubes = 0, nIntact = 0, hullIntact = 0, nDamaged = 0, nWorse = 0;
    bool hullDamaged = false;
    int item = 0x40;
    int i;
    if (!m_281830)
        m_281830 = (unit_Submarine *)((sRuntimeInstance *)PlayerUnit(sim))->FindSubObjectByID(0, 0x2e7a6593, 0);
    if (m_281830) {
        for (SSimAutoList *n = m_281830->SSimArmament::m_pWeapons; n; n = (SSimAutoList *)n->next) {
            wpn_Cannon *rec = (wpn_Cannon *)n->m_pCtl;
            if (rec->m_n134 == 1) {
                if (m_coningTower == 8) {
                    if (IsOnParentChain(g_546da8, rec))
                        item = g_CampaignMode != 3 ? 0x40 : 0x7a;
                    else if (IsOnParentChain(g_546e70, rec))
                        item = g_CampaignMode != 3 ? 0x41 : 0x7b;
                    else if (g_CampaignMode != 3)
                        item = 0x42;
                    UpdateGauge2(*rec->m_pA4, g_566960[item], &nIntact, &nDamaged, &nWorse, &nTubes, atSurface, 1, msg); } else {
                    if (IsOnParentChain(g_5468f8, rec))
                        item = g_CampaignMode != 3 ? 0x40 : 0x7a;
                    else if (IsOnParentChain(g_54695c, rec))
                        item = g_CampaignMode != 3 ? 0x41 : 0x7b;
                    else
                        item = g_CampaignMode != 3 ? 0x42 : 0x7b;
                    UpdateGauge2(*rec->m_pA4, g_566960[item], &nIntact, &nDamaged, &nWorse, &nTubes, atSurface, 1, msg);
                }
            } else if (rec->m_n134 == 0) {
                item = 0x3e;
                UpdateGauge2(*rec->m_pA4, g_566960[item], &nIntact, &nDamaged, &nWorse, &nTubes, atSurface, 1, msg);
            }
        }
    }
    for (SelNode *z = (SelNode *)g_FullSelNodes; z; z = (SelNode *)z->next) {
        int type = z->m_pPoint->m_pZone->m_nType;
        if (g_566898[type] != -1) {
            if (z->m_pPoint->m_nLinks) {
                for (i = 0; i < z->m_pPoint->m_nLinks; i++) {
                    if (g_566898[type] != 10 && g_566898[type] != 9) {

                        if (z->m_pPoint->m_pLinks[i] && g_566960[z->m_pPoint->m_pLinks[i]->m_pZone->m_nType] != -1) {

                            UpdateGauge2(z->m_pPoint->m_pLinks[i]->m_fLevel, g_566960[z->m_pPoint->m_pLinks[i]->m_pZone->m_nType], &nIntact, &nDamaged, &nWorse, &nTubes,
                                         atSurface, z->m_pPoint->m_pLinks[i]->m_nType, msg);
                        }
                    }
                }
            }
            UpdateGauge(z->m_pPoint->m_fLevel, z->m_pPoint->m_fFlood, g_566898[type], &nIntact, &nDamaged, &nWorse,
                        atSurface, z->m_pPoint->m_nType, msg, (int)unused);
        }
    }
    UpdateHull(sim, &hullIntact, &nDamaged, &nWorse, atSurface, msg, (int)unused);
    if (!hullIntact)
        hullDamaged = true;
    for (i = 0; i < 44; i++) {
        if (m_onBoard[i] != -1 && !m_flags1da43c[0x16 + i])
            nDamaged++;
    }
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (hullDamaged != m_1feacb)
        WatchReport(this, sim, 0x253, 0, 6, date, time, hullDamaged, &m_1feacb, false);
    if (nWorse) {
        if (nWorse > m_1fea90)
            WatchReport(this, sim, 0x25c, 0, 2, date, time, nWorse, &m_1fea90, false);
        if (nWorse > 0)
            return 1;
    } else
        m_1fea90 = 0;
    return nDamaged > 0 ? 2 : 0;
}

// One crew report with a date taken beforehand: log book entry with text strId (if the
// reporting crew slot cat is manned), then crew message [cat][msg].  The `new` is that
// of the inlined report helper at gameinfo.cpp line 4639 (hence the literal).
#define DATED_REPORT(strId, cat, msg)                                                         \
    do {                                                                                      \
        text[0] = 0;                                                                          \
        sprintf(text + strlen(text), "%s", sim->m_getString(strId));                          \
        if (text[0] && IsCrewSlotFilled(cat)) {                                               \
            sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, 4639) CLogText(text, 0, cat, date, time, 0)); \
            QueueMessage(cat, msg, date, time);                                               \
        }                                                                                     \
    } while (0)

// Log book entry with text strId (if crew slot cat is manned) and crew message [cat][msg],
// dated date/time.  The `new` is that of the inlined report helper at gameinfo.cpp line
// 4639 (hence the literal).
__forceinline void DatedCrewReport(CGameInfo *gi, CGameSim *sim, int strId, int cat, int msg,
                                          long date, long time)
{
    char text[256];
    text[0] = 0;
    sprintf(text + strlen(text), "%s", sim->m_getString(strId));
    if (text[0] && gi->IsCrewSlotFilled(cat)) {
        sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, 4639) CLogText(text, 0, cat, date, time, 0));
        gi->QueueMessage(cat, msg, date, time);
    }
}

__forceinline void DatedCrewReport(CGameInfo *gi, CGameSim *sim, int strId, int cat, int msg,
                                          long date, long time);
// Damage crew reports (texts 0x254..0x25f): kind 1/2 selects the report of a hit.
// FUNCTION: SH3 0x004f97c0
void CGameInfo::CheckDamageReports(int kind, int side, CGameSim *sim, bool flag)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (side) {
        if (m_1fead2)
            DatedCrewReport(this, sim, 0x25f, 4, 4, date, time);
        else if (PlayerUnit(sim)->geometry->bboxMin[1] + PlayerUnit(sim)->world.t[1] > -1.2f) {
            if (m_1fead4)
                DatedCrewReport(this, sim, 0x25e, 2, 0xb, date, time);
            else if (m_1fead3)
                DatedCrewReport(this, sim, 0x25d, 1, 0, date, time);
            else if (m_1fea94)
                DatedCrewReport(this, sim, 0x256, 4, 2, date, time);
            else if (flag)
                DatedCrewReport(this, sim, 0x259, 2, 9, date, time);
        } else if (m_1fea94)
            DatedCrewReport(this, sim, 0x256, 4, 2, date, time);
        else if (flag)
            DatedCrewReport(this, sim, 0x259, 2, 9, date, time);
    } else if (m_1fead4)
        DatedCrewReport(this, sim, 0x25e, 2, 0xb, date, time);
    else if (m_1fead3)
        DatedCrewReport(this, sim, 0x25d, 1, 0, date, time);
    else if (m_1feab4)
        DatedCrewReport(this, sim, 0x254, 2, 0xa, date, time);
    else if (m_1feab5 && flag) {
        if (kind == 1)
            DatedCrewReport(this, sim, 0x257, 4, 3, date, time);
        else if (kind == 2)
            DatedCrewReport(this, sim, 0x258, 5, 1, date, time);
    }
}

#ifdef CP_ENABLED   // community-patch build: DatedCrewReport with the text Stiebler's Fido hook may replace (0x25b)
__forceinline void DatedCrewReportFido(CGameInfo *gi, CGameSim *sim, int strId, int cat, int msg,
                                       long date, long time)
{
    char text[256];
    text[0] = 0;
    sprintf(text + strlen(text), "%s", cp::hooks::FidoHullReportText(sim->m_getString(strId)));
    if (text[0] && gi->IsCrewSlotFilled(cat)) {
        sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, 4639) CLogText(text, 0, cat, date, time, 0));
        gi->QueueMessage(cat, msg, date, time);
    }
}
#endif
#line 4129
// Hull damage crew reports (texts 0x25a..0x25e). Each report is the log book + crew
// message sequence of CrewReport, with the date taken once at the start; the `new` is
// that of the inlined report helper, gameinfo.cpp line 4639 (hence the literal).
// FUNCTION: SH3 0x004fa070
void CGameInfo::CheckHullReports(int side, CGameSim *sim, bool flag)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (side) {
        if (PlayerUnit(sim)->geometry->bboxMin[1] + PlayerUnit(sim)->world.t[1] > -1.2f) {
            if (m_1fead4) {
                DatedCrewReport(this, sim, 0x25e, 2, 0xb, date, time);
            } else if (m_1fead3) {
                DatedCrewReport(this, sim, 0x25d, 1, 0, date, time);
            } else if (m_1fea9c) {
                CP_DATED_REPORT_25B(this, sim, 0x25b, 4, 0, date, time);   // (community-patch build: stiebler.air_torpedo_fido)
            }
        } else if (m_1fea9c) {
            CP_DATED_REPORT_25B(this, sim, 0x25b, 4, 0, date, time);       // (both: one call site in sh3.exe)
        }
    } else if (m_1fead4) {
        DatedCrewReport(this, sim, 0x25e, 2, 0xb, date, time);
    } else if (m_1fead3) {
        DatedCrewReport(this, sim, 0x25d, 1, 0, date, time);
    } else if (flag) {
        DatedCrewReport(this, sim, 0x25a, 2, 8, date, time);
    }
}

// Message variant of a report (by watch officer / side).
__forceinline int ReportVariant(int a3, int a4)
{
    if (a3 == 2 && a4 == 1)
        return 4;
    return a4 + a3 * 2;
}

// Picks the next crew report message (*msg) of the monitoring loop: hull, damage,
// contacts in range; clears the per-frame alarm counters.
// FUNCTION: SH3 0x004fa5c0
void CGameInfo::UpdateMonitoring(int *msg, CGameSim *sim, bool damage, int a3, int side, bool a5, bool a6, int)
{
    int type, dmgB, dmgA;
    int comps[2];
    comps[0] = 0;
    comps[1] = 0;
    dmgA = 0;
    dmgB = 0;
    type = 0;
    CheckContactsInRange(sim, side); CP_FIDO_AFTER_CONTACTS()   // (community-patch build: stiebler.air_torpedo_fido)
    if (m_1fea8c) {
        if (m_1fea98 > 0) {
            if (*msg < 0x3e || *msg > 0x42)
                CheckHullReports(side, sim, true);
            *msg = 0x3e + ReportVariant(a3, side);
        } else {
            int kind = m_1fead0 ? 1 : (m_1fead1 ? 2 : 0);
            if (*msg < 0x39 || (*msg > 0x3d && m_1fead5))
                CP_FIDO_KIND(kind) CheckDamageReports(kind, side, sim, m_1fead5);   // (community-patch build: stiebler.air_torpedo_fido)
            else if (side && m_1fea94 && !m_1fea80)
                CP_FIDO_KIND(kind) CheckDamageReports(kind, side, sim, m_1fead5);   // (both calls: one call site in sh3.exe)
            *msg = 0x39 + ReportVariant(a3, side);
        }
    } else if (!HasUnseenEnemyContacts()) {
        *msg = a3 + 1;
    } else if (a5) {
        *msg = a3 + 4;
    } else if (!CheckShipsInRange(sim, side, comps, &dmgA, &dmgB, &type)) {
        *msg = a3 + 4;
    } else {
        int base;
        if (CheckContactDistance(sim, side, comps, &dmgA, &dmgB) && a6) {
            if (!TakeAlarmFlags()) {
                if (damage) {
                    if (*msg < 0x39 || *msg > 0x3d)
                        CheckDamageReports(type, side, sim, m_1fead5);
                    else if (side && m_1fea94 && !m_1fea80)
                        CheckDamageReports(type, side, sim, m_1fead5);
                    base = 0x39;
                } else
                    base = m_1fead1 && side ? 4 : 7;
                *msg = base + ReportVariant(a3, side);
            } else
                *msg = 0xc + ReportVariant(a3, side);
        } else {
            if (damage) {
                if (*msg >= 0x39 && *msg <= 0x3d)
                    CheckHullReports(side, sim, false);
                else
                    CheckDamageReports(type, side, sim, false);
                base = 0x39;
            } else
                base = m_1fead1 && side ? 4 : 7;
            *msg = base + ReportVariant(a3, side);
        }
    }
    m_1fea98 = 0;
    m_1fea9c = 0;
    m_bLaunchRequest = false;
    m_bTorpedoFired = false;
}
// Naval academy exam score: the renown values of the units sunk (ships, or with !ships aircraft) plus the mission's scored items of type 1; keeps the best result.
// FUNCTION: SH3 0x004fa8e0
void CGameInfo::UpdateExamScore(CGameSim *sim, bool ships)
{
    CDestroyedUnit *u = sim->m_units->m_destroyed.m_pFirst;
    float tonnage = 0;
    for (int i = 0; i < sim->m_units->m_destroyed.m_nCount; i++) {
        if (ships) {
            if ((u->m_eType >= 0 && u->m_eType <= 13) || (u->m_eType >= 100 && u->m_eType <= 104)) {
                CPlatform *p = sim->m_simData->m_platforms.FindPlatform(u->m_pszClass, u->m_eType);
                if (p)
                    tonnage += p->m_fRenown;      // (sic: the renown value, as the original)
            }
        } else if (u->m_eType >= 300 && u->m_eType <= 306) {
            CPlatform *p = sim->m_simData->m_platforms.FindPlatform(u->m_pszClass, u->m_eType);
            if (p)
                tonnage += p->m_fRenown;      // (sic: the renown value, as the original)
        }
        u = (CDestroyedUnit *)u->next;
    }
    int score = 0;
    for (int k = 0; k < sim->m_mission->m_objectives.size(); k++)
        if (sim->m_mission->m_objectives[k]->m_nState == 1)
            score += sim->m_mission->m_objectives[k]->m_nRenown;
    float total = score + tonnage;
    if (total > g_AcademyResults[m_examIdx])
        g_AcademyResults[m_examIdx] = total;
}

// Crew report state machine, every 10 s of game time: sets the time compression limit,
// keeps the career date, evaluates the damage state and picks the next report (*state).
// FUNCTION: SH3 0x004fa9f0
void CGameInfo::UpdateReports(int *state, CGameSim *sim, float dt)
{
    float &timer = *(float *)&m_1feac0;
    if (!m_1da364) {
        void *p = m_1da368->Get(0x226e57a4);
        if (p)
            p = (void *)((sRefTarget *)p)->Message(0x7dbc4114, 0, 0);   // the report flags (camera/CameraBehavior/ReportCamera.h REPORTFLAGS_ID)
        m_1da360 = (char *)p;
        if (m_1da360 && !m_1da364)
            m_1da364 = true;
    }
    if (m_1da360) {
        if (m_1da360[0])
            return;
        if (m_1da360[1])
            timer = 10.0f;
    }
    if (g_gameMode == 3)
        return;
    if (*state >= 7 && *state <= 0x1f)   // time compression limits by report state (contact / damage / normal); a compartment below 0.33 adds another
        GetTimeComprManager()->SetTimeCompr(8, 1.0f);
    else if (*state >= 0x39 && *state <= 0x42)
        GetTimeComprManager()->SetTimeCompr(9, 1.0f);
    else
        GetTimeComprManager()->SetTimeCompr(0xe, 1.0f);
    for (int i = 0; i < 11; i++) {
        if (m_compState[i] < 0.33f) {
            GetTimeComprManager()->vf06(7, 1.0f);
            break;
        }
    }
    timer += dt;
    if (timer < 10.0f) {
        if (timer < 10.0f - dt)
            m_1fead5 = false;
        return;
    }
    timer = 0;
    if (g_gameMode == 1 || g_gameMode == 7) {   // keep the career date in step with the game clock
        long date, time;
        GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
        g_startYear = date / 10000;
        g_startMonth = (date - g_startYear * 10000) / 100;
        g_startDay = date - (g_startYear * 100 + g_startMonth) * 100;
        g_startHour = time / 100;
        g_startMinute = time - g_startHour * 100;
        UpdateCareerDate();
    }
    int atSurface;
    if (sim->m_gameInfo->m_1da484 || PlayerUnit(sim)->geometry->bboxMax[1] + PlayerUnit(sim)->world.t[1] > 0.1f)
        atSurface = 0;
    else
        atSurface = 1;
    if (*state >= 0x4e)
        return;
    bool unused;
    int damage = CheckDamageStatus(state, sim, atSurface, &unused);
    if (*state >= 0x4e) {   // states 0x4e and up: the boat is lost; tell the unit config
        unit_Submarine *ctl = m_281830;
        if (ctl)
            sim->m_units->OnUnitDestroyed(ctl->m_p, (sObject *)ctl->target, 0);
        return;
    }
    if (sim->m_units->m_nCampaignDay - g_crewWoundedCount - g_crewLostCount
        < g_crewSlotPos[g_CampaignMode][3].y + g_crewSlotPos[g_CampaignMode][2].y * 2) {
        *state = 0x52;
        return;
    }
    if ((g_gameMode == 0 || g_gameMode == 6) && !m_1feaca && sim->m_units->m_b30 && !atSurface && !m_1fea8c)
        *state = 0x4d;
    if (m_1fea70 > 0)   // priority: hits on the enemy, new enemy contacts, then the per-state monitoring below
        GetHullMessage(state, damage, atSurface, (int)sim);
    else if (UpdateEnemyContacts())
        *state = 0x16 + ReportVariant(damage, atSurface);
    else {
        switch (*state) {
        case 0:
            UpdateMonitoring(state, sim, false, damage, atSurface, true, true, 0);
            break;
        case 1: case 2: case 3:
            UpdateMonitoring(state, sim, false, damage, atSurface, true, true, 0);
            break;
        case 4: case 5: case 6:
            UpdateMonitoring(state, sim, false, damage, atSurface, false, false, 0);
            break;
        case 7: case 8: case 9: case 0xa: case 0xb:
            UpdateMonitoring(state, sim, false, damage, atSurface, false, true, 0);
            break;
        case 0x39: case 0x3a: case 0x3b: case 0x3c: case 0x3d:
        case 0x3e: case 0x3f: case 0x40: case 0x41: case 0x42:
            UpdateMonitoring(state, sim, true, damage, atSurface, false, true, 0);
            break;
        case 0xc: case 0xd: case 0xe: case 0xf: case 0x10:
            if (m_1feac9 && !m_1feac8) {
                m_1feac8 = false;
                m_1feac9 = false;
                UpdateMonitoring(state, sim, false, damage, atSurface, false, true, 0);
            } else {
                *state = 0x11 + ReportVariant(damage, atSurface);
                m_1feac8 = false;
                m_1feac9 = false;
                m_bTorpedoFired = false;
            }
            break;
        case 0x11: case 0x12: case 0x13: case 0x14: case 0x15:
            if (!HasUnseenEnemyContacts())
                *state = damage + 1;
            else if (m_1fea6c > 0)
                *state = 0x11 + ReportVariant(damage, atSurface);
            else if (m_1fea68 > 0) {
                if (!HullChanged())
                    *state = 0x11 + ReportVariant(damage, atSurface);
            } else {
                long date, time;
                GetDateTimeFromSystemTime(&m_sim->m_time, &date, &time);
                DatedCrewReport(this, sim, 0x2c7, 2, 1, date, time);
                *state = 0x1b + ReportVariant(damage, atSurface);
            }
            m_bTorpedoFired = false;
            break;
        case 0x16: case 0x17: case 0x18: case 0x19: case 0x1a:
        case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
            if (m_1fea68 > 0 && HasUnseenEnemyContacts())
                *state = 0x11 + ReportVariant(damage, atSurface);
            else
                UpdateMonitoring(state, sim, false, damage, atSurface, false, true, 0);
            m_bTorpedoFired = false;
            break;
        case 0x4d:
            UpdateMonitoring(state, sim, false, damage, atSurface, false, true, 0);
            break;
        }
    }
    m_1fea8c = false;
    m_1fead5 = false;
    m_1fea80 = m_1fea94;
    m_1fea94 = false;
    m_1feab4 = false;
    m_1feab5 = false;
    m_1fead0 = false;
    m_1fead1 = false;
    m_1fead2 = false;
    m_1fead3 = false;
    m_1fead4 = false;
}
// (padding: keeps the EngAlloc __LINE__ values of the original)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
__forceinline void CrewReportEntry(CGameInfo *gi, CGameSim *sim, int strId, int cat, bool *pFlag,
                                          int msg, long d, bool v, long t)
{
    char text[256];
    text[0] = 0;
    sprintf(text + strlen(text), "%s", sim->m_getString(strId));
    if (text[0] && gi->IsCrewSlotFilled(cat)) {
        sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, 4639) CLogText(text, 0, cat, d, t, 0));
        if (pFlag)
            *pFlag = v;
        gi->QueueMessage(cat, msg, d, t);
    }
}
//
//
//

// Crew report: log book entry with text strId, then crew message msg of category 0
// (inlined into its callers; its `new` is gameinfo.cpp line 4639).
__forceinline void CGameInfo::CrewReport(CGameSim *sim, int strId, int cat, const bool &value, bool *pFlag, int msg, bool stopCompr)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    CrewReportEntry(this, sim, strId, cat, pFlag, msg, date, value, time);
    // FITTED (2026-11-10 seventh sweep): the entry as an inner inline with value parameters (d, v, t in
    // this order). sh3.exe (CheckDepthReports 0x4fb150) copies date into a frame slot and time into ebx after
    // GetDateTimeFromSystemTime, re-reads the flag member only after the call (so `value` is a reference)
    // and keeps the flag copy in a temp slot; text is 256 bytes (frame 0x114). Logic fix (binary evidence:
    // the IsCrewSlotFilled / text[0] tests jump past the flag store and QueueMessage, 0x4fb217 / 0x4fb224):
    // the flag store and the crew message happen only with the log entry; the old body did both always.
    //
    //
    if (stopCompr) GetTimeComprManager()->SetTimeCompr(1, 1.0f);
}

// Queues a copy of message template [cat][idx] (gameinfo.cpp line 4650).
// FUNCTION: SH3 0x004ef9e0
void CGameInfo::QueueMessage(int cat, int idx, long date, long time)
{
    CMsgRecord *rec = new(__FILE__, __LINE__) CMsgRecord;
    rec->m_id = m_msgTemplates[cat][idx].m_id;
    rec->m_priority = m_msgTemplates[cat][idx].m_priority;
    rec->m_timeout = m_msgTemplates[cat][idx].m_timeout;
    rec->m_nParams = m_msgTemplates[cat][idx].m_nParams;
    for (int p = 0; p < rec->m_nParams; p++) {
        rec->m_param[p] = m_msgTemplates[cat][idx].m_param[p];
        rec->m_val[p] = m_msgTemplates[cat][idx].m_val[p];
        for (int k = 0; k < rec->m_param[p]; k++)
            strcpy(rec->m_ogg[p][k], m_msgTemplates[cat][idx].m_ogg[p][k]);
    }
    m_msgLists[cat].Insert(rec, date, time);
}
// (padding: keeps the EngAlloc __LINE__ values of the original)
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Writes a log book entry and queues the crew message (lines 4693/4696).
// FUNCTION: SH3 0x004efb40
void CGameInfo::PostLogMessage(const char *text, int cat, CGameSim *sim, int idx, bool setVals, int *vals)
{
    long date, time;
    GetDateTimeFromSystemTime(&sim->m_time, &date, &time);
    if (cat == -1)
        sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, __LINE__) CLogText(text, 0, cat, date, time, 0));
    else
    if (IsCrewSlotFilled(cat)) {
        sim->m_units->m_log3.AddEntry((CLogEntry*)new(__FILE__, __LINE__) CLogText(text, 0, cat, date, time, 0));
        if (idx != -1) {
            if (setVals) {
                for (int k = 0; k < 7; k++)
                    if (vals[k] != -1)
                        m_msgTemplates[cat][idx].m_val[k] = vals[k];
            }
            QueueMessage(cat, idx, date, time);
        }
    }
}

// Latches the two per-frame alarm flags (m_bTorpedoFired / m_bLaunchRequest) into m_1feac8 / m_1feac9;
// true if either was raised.
// FUNCTION: SH3 0x004efd20
bool CGameInfo::TakeAlarmFlags()
{
    // bool, one expression: the body still ends in the full-eax 0/1 (as IsFlagSet46a)
    return (m_1feac8 = m_bTorpedoFired) != 0 || (m_1feac9 = m_bLaunchRequest) != 0;

}

// Close-range alarms from the enemy contacts seen visually (flag bit 0): a warship within 250 m while at
// periscope depth (m_1fead2), or any ship within 150 m showing its bow to us within 90 deg
// (m_1fead4).  Distances are those of sUnitContact::DistanceTo (metres, presumably).
// STUB: SH3 0x004efd50 (branch layout of the side test (constant 1 kept in ebx))
void CGameInfo::CheckContactsInRange(CGameSim *sim, int periscope)
{
    for (sUnitContact *c = g_pContactList; c; c = (sUnitContact *)c->next) {
        int side = c->m_side;
        if ((m_side == 2 && side == 1) || (m_side != 2 && m_side == 1 && side == 2)) {   // FITTED `m_side != 2`:
            if ((c->m_flags & 1) && !c->m_bRemoved && c->m_kind && c->m_kind != 3) {   // sh3.exe jumps from the failed
                float d = c->DistanceTo(&g_pOwnContact->m_samples[0].m_pos);      // `side == 1` test straight to the
                int t = c->m_type;                                               // next contact (0x4efd83)
                if ((t >= 0 && t <= 13) || (t >= 100 && t <= 104)) {
                    if (t >= 0 && t <= 13 && periscope && d < 250.0f)
                        m_1fead2 = true;
                    else if (d < 150.0f) {
                        if (!periscope || IsPeriscopeDepth(sim)) {
                            if (IsBowAspect(&c->m_samples[0].m_pos, &c->m_samples[0].m_fHeading, &g_pOwnContact->m_samples[0].m_pos, 90.0f))
                                m_1fead4 = true;
                        }
                    }
                }
            }
        }
    }
}

// Deletes the current player's career: clears its patrol and career records, its files
// (DeleteCareerFiles) and Careers.cfg.
// FUNCTION: SH3 0x004efe80
void CGameInfo::DeleteCurrentCareer(int, bool all)
{
    char path[1024];
    if (STAB_FIX(FixPortTorpedoLoadout))    // A3-G1-39: the remembered port arrangement may be the deleted career's
        StabPortLoadoutReset();
    for (int i = 0; i < g_nbCareer; i++) {
        if (strcmpi(g_PlayerName, m_careers[i]->m_name) == 0) {
            m_curCareer = i;
            int j;
            for (j = 0; j < m_nPatrols; j++)
                ResetPatrol(i, j);
            for (j = 0; j < m_nPatrols; j++)
                ResetCareerRecord(i, j);
            DeleteCareerFiles(all);
            break;
        }
    }
    sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Careers.cfg", GetUserPath(), g_PlayerName);
    remove(path);
    m_curPatrol = 0;
    m_281838 = true;
}

// Days of leave after a patrol: hull damage plus the medals of the crew on board;
// the career date is advanced by them.  In detail: one day per percent of hull integrity
// lost (g_lastHull / m_hull), plus, for each damaged equipment item i (g_gaugeRecord2[i] > 0)
// whose crew slot is manned, the TimeRecovery days of that slot (basic.cfg Comp records).
// FUNCTION: SH3 0x004eff70 (2026-11-10 sweep: date/time declared in the block that uses them)
void CGameInfo::ComputeCrewQualification()
{
    SCompCrew filled[12];
    SCompCrew all[12];

    int group, idx;
    int days = 0;
    float hull = g_lastHull / m_hull * 100.0f;
    if (hull < 100.0f)
        days = 100 - (int)hull;
    int c, s;
    for (c = 0; c < 11; c++) {
        filled[c].count = 0;
        for (s = 0; s < 15; s++) {
            all[c].crew[s] = m_compCrew[c][s];
            if (all[c].crew[s] >= 0)
                filled[c].count++;
        }
        int *out = filled[c].crew;
        for (s = 0; s < 15; s++)
            if (all[c].crew[s] >= 0)
                *out++ = all[c].crew[s];
    }
    int i;
    for (i = 0; i < 44; i++)
        for (c = 0; c < 11; c++)
            for (s = 0; s < filled[c].count; s++)
                if (filled[c].crew[s] == i)
                    m_onBoard[i] = i;
    for (i = 0; i < 44; i++) {
        int id = m_onBoard[i];
        group = -1;
        idx = -1;
        FindMedal(id, &group, &idx);
        if (id != -1 && group != -1 && idx != -1 && g_gaugeRecord2[i] > 0.0f)
            days += m_comps[g_CampaignMode][group].m_timeRecovery[idx];
    }
    g_daysAtBase = days;
    days *= 1440;
    if ((float)days > 0.0f) { long date, time;
        AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay, g_startHour * 100 + g_startMinute, days, &date, &time);
        g_startYear = date / 10000;
        g_startMonth = (date - g_startYear * 10000) / 100;
        g_startDay = date - (g_startYear * 100 + g_startMonth) * 100;
        g_startHour = time / 100;
        g_startMinute = time - g_startHour * 100;
    }
}

// Depth reports: periscope depth / below.  Crew report 0x202 once the boat goes deeper than
// 15 scene units (depth + m_94 < -15; 150 m if the unit is the usual 10 m) and 0x203 deeper
// than 17; each fires once per crossing and stops time compression.
// FUNCTION: SH3 0x004fb150 (gi3: each report as a `?:` statement, FITTED: the `!flag` exit then reaches the first tail copy, as in sh3.exe; CrewReport rebuilt, see there)
void CGameInfo::CheckDepthReports(CGameSim *sim, float)
{
    sObject *p = PlayerUnit(sim);
    m_1feacd = p->geometry->bboxMax[1] + p->world.t[1] < -15.0f;
    m_1feacd && m_1feacd != m_1feacc ? CrewReport(sim, 0x202, 0, m_1feacd, &m_1feacc, 7, true)
        : (void)0;
    m_1feacc = m_1feacd;
    m_1feacf = p->geometry->bboxMax[1] + p->world.t[1] < -17.0f;
    m_1feacf && m_1feacf != m_1feace ? CrewReport(sim, 0x203, 0, m_1feacf, &m_1feace, 8, true)
        : (void)0;
    m_1feace = m_1feacf;
}

// The MessageNet stream helpers as this TU sees them (inline in the MessageNet headers):
// big-endian dwords, single bytes and length-prefixed strings.  Serialize below inlines
// them until cl's inline budget runs out; past that point it calls the out-of-line
// copies (ReadInt 0x409430, WriteInt 0x429230).
class CGameInfoStream : public CNetStream   // on SH3/Pages/NetStream.h CNetStream (through Mission/MisUnitsConfig.h; the two out-of-line helpers by the name their definers give them: ReadBytes 0x4b36b0 MisContacts.obj, WriteString 0x409660 Game.obj; fableL20, alias-decisions.md)
{
public:
    bool WriteByte(unsigned char v);
    bool ReadByte(void *v);
    bool WriteInt(unsigned int v);
    bool ReadInt(void *v); bool WriteFloat(float v); void SerializeFloat(float *v);   // the float form: the value by value, written as its four bytes (fableS14, codegen-recipes item 203)
    // ReadBytes 0x4b36b0 (MisContacts.cpp)
    // WriteString 0x409660: both are the base view's
    bool ReadString(char *s);
    bool SerializeByte(void *v);
    void SerializeInt(void *v);
    void SerializeString(char *s);
};
#define GI_P1(n) z = 0;
#define GI_P10(n) GI_P1(n##0) GI_P1(n##1) GI_P1(n##2) GI_P1(n##3) GI_P1(n##4) GI_P1(n##5) GI_P1(n##6) GI_P1(n##7) GI_P1(n##8) GI_P1(n##9)
#define GI_P100(n) GI_P10(n##0) GI_P10(n##1) GI_P10(n##2) GI_P10(n##3) GI_P10(n##4) GI_P10(n##5) GI_P10(n##6) GI_P10(n##7) GI_P10(n##8) GI_P10(n##9)
__forceinline void GiPadA() { int z; GI_P100(a00) GI_P100(a01) GI_P100(a02) GI_P100(a03) GI_P100(a04) GI_P100(a05) GI_P100(a06) GI_P100(a07) GI_P100(a08) GI_P100(a09) GI_P100(a10) GI_P100(a11) GI_P100(a12) GI_P100(a13) GI_P100(a14) GI_P100(a15) GI_P100(a16) GI_P100(a17) GI_P100(a18) GI_P100(a19) GI_P100(a20) GI_P100(a21) GI_P100(a22) GI_P100(a23) GI_P100(a24) GI_P100(a25) GI_P100(a26) GI_P100(a27) GI_P100(a28) GI_P100(a29) GI_P10(a300) GI_P10(a301) GI_P10(a302) GI_P10(a303) }   // FITTED weight (fableS14 / fableS15; no code; listed in pinned_matches): 3040 dead stores to one local = 3040 IL tuples in front of the first site.  c2 refuses ReadInt once the caller's tuple count passes 9000 (item 200); sh3.exe's count at g_startYear is that much higher than the sites give (window 2985 .. 3104).  Dead stores, not dead locals: thousands of extra symbols change the optimizer's code (item 204)
__forceinline void GiPadB() { int z; GI_P100(b0) GI_P100(b1) GI_P100(b2) GI_P100(b3) GI_P100(b4) GI_P10(b50) GI_P10(b51) GI_P10(b52) GI_P10(b53) }   // FITTED weight (the same): 540 tuples in front of m_tubeCounts[0], where sh3.exe's WriteInt cut stands (at least 501 there)
// FUNCTION: SH3 0x004fb440 (fableS14 / fableS15, codegen-recipes items 203 / 204; MATCH with the two FITTED weights above, pinned.  The float members go through WriteFloat(float) by value; the loops are plain loops (c2 unrolls 12 floats as 2 x 6, 3 as 3 straight copies, 44 as 11 x 4, 11 as 8 + a loop of 3, 6 bytes as 2 x 3); m_60[3] is one loop: its three sites have the loops' slot for the read arm's `x'; the helpers are inline candidates and the two cuts are c2's with the two weights)
// IMessage::Serialize: the save-game / network state of CGameInfo (one routine for both
// directions: each Serialize* helper reads or writes depending on the stream): compartment
// states, event and report flags, gauges and hull memories, the boat configuration, the
// patrol counters and the career date.
void CGameInfo::Serialize(MsgNet::CMsgStream *stream)
{
    CGameInfoStream *s = (CGameInfoStream *)stream;
    int i, j;
    GiPadA();
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_compState[i]);
    for (i = 0; i < 3; i++)
        s->SerializeFloat(&m_radioSkill[i]);
    // (the three share the loop's symbols, which is where the read arm's x gets its slot; c2 unrolls the loop)
    s->SerializeFloat(&m_sonarSkill[0]);
    s->SerializeFloat(&m_sonarSkill[1]);
    for (i = 0; i < 12; i++)
        s->SerializeFloat(&m_compSkill[i]);
    for (i = 0; i < 11; i++)
        s->SerializeByte(&m_flags1da43c[i]);
    for (i = 0; i < 11; i++)
        s->SerializeByte(&m_flags1da43c[11 + i]);
    for (i = 0; i < 44; i++)
        s->SerializeByte(&m_flags1da43c[22 + i]);
    for (i = 0; i < 6; i++)
        s->SerializeByte(&m_reported[i]);
    s->SerializeByte(&m_1da484);
    s->SerializeInt(&m_1fea58);
    s->SerializeByte(&m_bSilentRunning);
    s->SerializeFloat(&m_1fea60);
    s->SerializeFloat(&g_lastHull);
    s->SerializeFloat(&m_hull);
    for (i = 0; i < 44; i++)
        s->SerializeFloat(&g_gaugeRecord2[i]);
    for (i = 0; i < 11; i++)
        s->SerializeFloat(&g_gaugeRecord[i]);































    s->SerializeInt(&m_1fea80);
    s->SerializeInt(&m_1fea84);
    s->SerializeInt(&m_1fea88);
    s->SerializeInt(&m_1fea90);
    s->SerializeInt(&m_1fea78);
    s->SerializeByte(&m_1feacb);
    s->SerializeByte(&m_1feacc);
    s->SerializeByte(&m_1feace);
    s->SerializeByte(&m_1feac8);
    s->SerializeByte(&m_1feac9);
    s->SerializeInt(&m_1fea6c);
    s->SerializeByte(&m_bLaunchRequest);
    s->SerializeInt(&m_1fea7c);
    s->SerializeInt(&m_1fea98);
    s->SerializeInt(&m_1fea9c);
    s->SerializeByte(&m_1feab5);
    s->SerializeByte(&m_1fead5);
    s->SerializeByte(&m_1feab4);
    s->SerializeByte(&m_1fea8c);
    s->SerializeByte(&m_1fea94);
    { int was = m_1feaa0; s->SerializeInt(&m_1feaa0); if (m_1feaa0 != was) s_stabHitBase = m_1feaa0; }   // A3-G1-17: a read (a loaded save) that changed the counter: the barracks counts from here
    s->SerializeInt(&m_1fea70);
    s->SerializeByte(&m_1feaca);
    s->SerializeByte(&m_1fead0);
    s->SerializeByte(&m_1fead1);
    s->SerializeInt(&g_startYear);
    s->SerializeInt(&g_CampaignMode); STAB_DO(if ((unsigned)g_CampaignMode > 3) g_CampaignMode = 0)   // SIM-211: m_comps[4]
    s->SerializeInt(&g_subVersion);
    s->SerializeString(m_subClassName);

    // crew of each compartment slot; unused slots are emptied
    for (i = 0; i < 11; i++) {
        for (j = 0; j < m_comps[g_CampaignMode][i].m_count; j++)
            s->SerializeInt(&m_compCrew[i][j]);
        for (j = STAB_SEL(m_comps[g_CampaignMode][i].m_count < 0 ? 0 : m_comps[g_CampaignMode][i].m_count, m_comps[g_CampaignMode][i].m_count); j < 15; j++)   // SIM-211: undefined compartments (m_count -1) wrote [i][-1]
            m_compCrew[i][j] = -1;
    }

    s->SerializeInt(&m_coningTower);
    for (i = 0; i < 10; i++)
        s->SerializeInt(&m_guns[i]);
    for (i = 0; i < 10; i++)
        s->SerializeInt(&m_1d9e90[i]);
    for (i = 0; i < 4; i++)
        s->SerializeInt(&m_1d9eb8[i]);
    GiPadB(); s->SerializeInt(&m_tubeCounts[0]);
    s->SerializeInt(&m_tubeCounts[1]);
    s->SerializeInt(&m_tubeCounts[2]);
    s->SerializeInt(&m_tubeCounts[3]);
    s->SerializeInt(&m_tubeCounts[4]);
    s->SerializeInt(&m_tubeCounts[5]);
    s->SerializeInt(&m_tubeCounts[6]);
    for (i = 0; i < m_tubeCounts[0]; i++)
        s->SerializeInt(&m_foreTube[STAB_SEL(i < 10 ? i : 9, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[1]; i++)
        s->SerializeInt(&m_aftTubes[STAB_SEL(i < 2 ? i : 1, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[2]; i++)
        s->SerializeInt(&m_foreResIntern[STAB_SEL(i < 17 ? i : 16, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[3]; i++)
        s->SerializeInt(&m_foreResExtern[STAB_SEL(i < 8 ? i : 7, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[4]; i++)
        s->SerializeInt(&m_foreResExtra[STAB_SEL(i < 2 ? i : 1, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[5]; i++)
        s->SerializeInt(&m_aftResIntern[STAB_SEL(i < 2 ? i : 1, i)]);   // SIM-211: extra values are consumed into the last slot
    for (i = 0; i < m_tubeCounts[6]; i++)
        s->SerializeInt(&m_aftResExtern[STAB_SEL(i < 4 ? i : 3, i)]);   // SIM-211: extra values are consumed into the last slot
    STAB_DO(m_tubeCounts[0] = StabClamp(m_tubeCounts[0], 0, 10); m_tubeCounts[1] = StabClamp(m_tubeCounts[1], 0, 2); m_tubeCounts[2] = StabClamp(m_tubeCounts[2], 0, 17); m_tubeCounts[3] = StabClamp(m_tubeCounts[3], 0, 8); m_tubeCounts[4] = StabClamp(m_tubeCounts[4], 0, 2); m_tubeCounts[5] = StabClamp(m_tubeCounts[5], 0, 2); m_tubeCounts[6] = StabClamp(m_tubeCounts[6], 0, 4)) s->SerializeInt(&g_startYear);   // SIM-211: the counts bounded to their tables
    s->SerializeInt(&g_startMonth);
    s->SerializeInt(&g_startDay);
    s->SerializeInt(&g_startHour);
    s->SerializeInt(&g_startMinute);
    s->SerializeInt(&m_yearIdx);
}

// The stream helpers, defined after Serialize: Serialize (0x4fb440) is emitted in the end
// phase in the original (after CheckDepthReports), i.e. it uses inline functions defined later.
inline bool CGameInfoStream::WriteByte(unsigned char v)
{
    if (error)
        return false;
    if (pos + 1 > size) {
        error = true;
        return false;
    }
    buffer[pos] = v;
    pos++;
    return true;
}

inline bool CGameInfoStream::ReadByte(void *v)
{
    if (error)
        return false;
    if (pos + 1 > size) {
        error = true;
        return false;
    }
    *(unsigned char *)v = buffer[pos];
    pos++;
    return true;
}

inline bool CGameInfoStream::WriteInt(unsigned int v)
{
    if (error)
        return false;
    if (pos + 4 > size) {
        error = true;
        return false;
    }
    unsigned char *p = buffer + pos;
    p[0] = ((unsigned char *)&v)[3];
    p[1] = ((unsigned char *)&v)[2];
    p[2] = ((unsigned char *)&v)[1];
    p[3] = ((unsigned char *)&v)[0];
    pos += 4;
    return true;
}

inline bool CGameInfoStream::ReadInt(void *v)
{
    if (error)
        return false;
    if (pos + 4 > size) {
        error = true;
        return false;
    }
    unsigned int x = *(unsigned int *)(buffer + pos);
    ((unsigned char *)v)[0] = ((unsigned char *)&x)[3];
    ((unsigned char *)v)[1] = ((unsigned char *)&x)[2];
    ((unsigned char *)v)[2] = ((unsigned char *)&x)[1];
    ((unsigned char *)v)[3] = ((unsigned char *)&x)[0];
    pos += 4;
    return true;
}

inline bool CGameInfoStream::ReadString(char *s)
{
    unsigned char n;
    if (!ReadByte(&n))
        return false;
    if (!ReadBytes(s, n))
        return false;
    s[n] = 0;
    return true;
}

inline bool CGameInfoStream::SerializeByte(void *v)
{
    if (writing)
        return WriteByte(*(unsigned char *)v);
    return ReadByte(v);
}
inline bool CGameInfoStream::WriteFloat(float v) { return WriteInt(*(unsigned int *)&v); }
inline void CGameInfoStream::SerializeFloat(float *v) { if (writing) WriteFloat(*v); else ReadInt(v); }
inline void CGameInfoStream::SerializeInt(void *v)
{
    if (writing)
        WriteInt(*(unsigned int *)v);
    else
        ReadInt(v);
}

inline void CGameInfoStream::SerializeString(char *s)
{
    if (writing)
        WriteString(s);
    else
        ReadString(s);
}

// ---------------------------------------------------------------- in-class / compiler-generated
// FUNCTION: SH3 0x004db650
// CMsgRecord::`scalar deleting destructor'


// FUNCTION: SH3 0x004e4260
// CGameInfoMsg::GetObjectType (in-class)

// FUNCTION: SH3 0x004e4270
// CGameInfoMsg::GetID (in-class)

// FUNCTION: SH3 0x004e4280
// CGameInfoMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x004e42a0
// CGameInfoMsg::~CGameInfoMsg (in-class)

// FUNCTION: SH3 0x004e4590
// CGameInfo::GetObjectType (in-class)

// FUNCTION: SH3 0x004e45a0
// CGameInfo::GetID (in-class)



// FUNCTION: SH3 0x004f0230
// CGameInfo::`scalar deleting destructor'

// (0x4e1a10, the `xor al, al / ret 4' of the listener's OnCollision / OnImpact slots, is CGameInfo::OnCollision,
// defined out of line behind GetValue1feaa0 and annotated there: the fold group's survivor lies in this
// object in sh3.exe, so this object defines a member of it under a name of its own; fableL16)

// FUNCTION: SH3 0x004e42e0
// CGameInfoMsg `this`-adjusting thunk (IMessage subobject, -4) of the deleting destructor

// FUNCTION: SH3 0x004e45b0
// CGameInfo `this`-adjusting thunk (IMessage subobject, -4) of the deleting destructor

// ---------------------------------------------------------------- the module's data
// gameinfo.obj's .data 0x53d2d8-0x541c70 and .bss 0x566898-0x5fd920 (sh3exe-link.md, fableL3): sh3.exe has scene.obj's data
// in front of both ranges and this file's 19 CIniFile objects behind the second, so every global between them is this
// object's, whichever file uses it.  .data: definition order.  .bss: FITTED (layout only): the explicit zero initialisers put
// the variables into cl's definition-ordered .bss group (cl-data-order.md); the original's were probably uninitialised, in the
// order of the front end's hash walk, which the reconstructed names cannot reproduce.  g_<address> names: no user is known.
extern int g_bShowSensors; int *g_53d2d0[2] = { &g_bShowSensors, 0 };   // 0x53d2d0 (fableL4): the object's first .data, a table nothing references: one pointer to GameInfoSensor.cpp's g_bShowSensors 0x5fefbc and a null (type and name unknown; scene.obj's .data ends at 0x53d2d0 with DrawMuseum's function static).  Types of other modules (their headers are not this file's): same-named stand-ins of the same size.
char g_BoatNames[4][5][0x100] = {                                  // 0x53d2d8  [version][variant]: the unit type of each boat
    { "SSTypeIIA", "SSTypeIID", "", "", "" },
    { "SSTypeVIIB", "SSTypeVIIC", "SSTypeVIIC", "SSTypeVIIC", "" },
    { "SSTypeIXB", "SSTypeIXC", "SSTypeIXC", "SSTypeIXD2", "" },
    { "SSTypeXXI", "", "", "", "" },
};
char g_OfficerFaces[52][256] = {                                     // 0x53e6d8
    "Off011", "Off012", "Off013", "Off014", "Off021", "Off022", "Off023", "Off024",
    "Off031", "Off032", "Off033", "Off034", "Off011", "Off012", "Off013", "Off014",
    "Off021", "Off022", "Off023", "Off024", "Off031", "Off032", "Off033", "Off034",
    "Off011", "Off012", "Off013", "Off014", "Off021", "Off022", "Off023", "Off024",
    "Off031", "Off032", "Off033", "Off034", "Off011", "Off012", "Off013", "Off014",
    "Off021", "Off022", "Off023", "Off024", "Off031", "Off032", "Off033", "Off034",
    "Off012", "Off013", "Off014", "Off021",
};
SSlotPos g_crewSlotPosDefault[4][12] = {                             // 0x541ad8
    { {1, 4}, {0, 2}, {3, 3}, {1, 6}, {1, 6}, {1, 10}, {1, 14}, {1, 6}, {0, 0}, {0, 0}, {0, 2}, {1, 8} },
    { {1, 4}, {0, 2}, {3, 3}, {1, 8}, {1, 8}, {1, 14}, {1, 16}, {1, 8}, {1, 6}, {0, 3}, {0, 4}, {1, 10} },
    { {1, 4}, {0, 2}, {3, 3}, {1, 8}, {1, 8}, {1, 14}, {1, 16}, {1, 12}, {1, 8}, {0, 3}, {0, 4}, {1, 10} },
    { {1, 4}, {0, 2}, {3, 3}, {1, 10}, {1, 10}, {1, 12}, {1, 16}, {1, 16}, {0, 0}, {0, 0}, {0, 2}, {1, 12} },
};
bool g_voiceCommand = true;                          // 0x541c58
bool g_loadingMovie = true;                          // 0x541c59
bool g_Music = true;                                 // 0x541c5a
bool g_dynamicShadows = true;                        // 0x541c5b
bool g_FullScreen = true;                            // 0x541c5c
bool g_Synchronized = true;                          // 0x541c5d
bool g_EventCamera = true;                           // 0x541c5e
int g_crewConfigIdx = 1;                         // 0x541c60
bool g_TextureResHigh = true;                    // 0x541c64
float g_ParticleDensity = 100.0f;                // 0x541c68
int g_541c6c = 2;                                // 0x541c6c  (SH3/Pages/PageBarracks_ext.h)
// CCrewRange: SH3/CrewData.h (included at the top)
// CCrewPool: SH3/CrewData.h (the recruit pools, 0x6bd0 bytes)
struct SCareerMedals { int m_daysAtBase; SAwardedMedal m_awarded[9]; };   // g_daysAtBase and g_awardedMedals[9] (72 bytes at an address that is not 8-aligned: cl aligns every object of 64 bytes or more, so the array is a member; the real extent of the enclosing object is not known, this is the smallest)
#if _MSC_VER >= 1900   // VS2022 orders a TU's zero-initialised globals by its own hash, cl 13.10 by definition. The
// group below keeps the definition order, i.e. the VC7.1 build's layout (until cleanup C6, SH3/CrewData.h laid one
// struct over g_CrewRanges .. g_CrewPoolSel). Each variable gets its own grouped section; the linker orders them by the name after the $
#define SH3_GI_BSS(sec) __pragma(section(sec, read, write)) __declspec(allocate(sec))
#else
#define SH3_GI_BSS(sec)
#endif
SH3_GI_BSS(".bss$sh3gi001") char g_reportIdx[200] = {0};                     // 0x566898
SH3_GI_BSS(".bss$sh3gi002") char g_566960[200] = {0};                        // 0x566960
SH3_GI_BSS(".bss$sh3gi003") float g_lastHull = 0;                            // 0x566a28
SH3_GI_BSS(".bss$sh3gi004") int g_maxAmmoPerSlot[4] = {0};                   // 0x566a2c  PageTorpedo_ext.h: g_566a2c .. g_566a38
SH3_GI_BSS(".bss$sh3gi005") int g_shellSlots[12] = {0};                      // 0x566a3c  PageTorpedo_ext.h: g_566a3c
SH3_GI_BSS(".bss$sh3gi006") SSubAmmoCfg g_subAmmoCfg[12] = {0};              // 0x566a70
SH3_GI_BSS(".bss$sh3gi007") CCrewRange g_CrewRanges2[12] = {0};              // 0x56e6c0
SH3_GI_BSS(".bss$sh3gi008") CCrewRange g_CrewRanges[12] = {0};               // 0x56e720
SH3_GI_BSS(".bss$sh3gi009") int g_crewIdentity[4 * 0x79] = {0};              // 0x56e780
SH3_GI_BSS(".bss$sh3gi010") SFatigueCoef g_fatigueCoef[12] = {0};            // 0x56ef10
SH3_GI_BSS(".bss$sh3gi011") int g_compNumberOfCrew[13] = {0};                // 0x56f030
SH3_GI_BSS(".bss$sh3gi012") float g_compInterval1[13] = {0};                 // 0x56f064
SH3_GI_BSS(".bss$sh3gi013") float g_compInterval2[13] = {0};                 // 0x56f098
SH3_GI_BSS(".bss$sh3gi014") float g_compInterval3[13] = {0};                 // 0x56f0cc
SH3_GI_BSS(".bss$sh3gi015") float g_crewMoraleStep[9] = {0};                 // 0x56f100
SH3_GI_BSS(".bss$sh3gi016") float g_crewFatigueStep[9] = {0};                // 0x56f124
SH3_GI_BSS(".bss$sh3gi017") float g_crewMoraleMin[9] = {0};                  // 0x56f148
SH3_GI_BSS(".bss$sh3gi018") float g_crewMoraleMax[9] = {0};                  // 0x56f16c
SH3_GI_BSS(".bss$sh3gi019") float g_crewFatigueMin[9] = {0};                 // 0x56f190
SH3_GI_BSS(".bss$sh3gi020") float g_crewFatigueMax[9] = {0};                 // 0x56f1b4
SH3_GI_BSS(".bss$sh3gi021") float g_crewCoefMorale[9] = {0};                 // 0x56f1d8
SH3_GI_BSS(".bss$sh3gi022") float g_crewCoefFatigue[9] = {0};                // 0x56f1fc
SH3_GI_BSS(".bss$sh3gi023") float g_crewQualEffect[9] = {0};                 // 0x56f220
SH3_GI_BSS(".bss$sh3gi024") float g_crewHp[9] = {0};                         // 0x56f244
SH3_GI_BSS(".bss$sh3gi025") float g_crewWounded[9] = {0};                    // 0x56f268
SH3_GI_BSS(".bss$sh3gi026") float g_crewDead[9] = {0};                       // 0x56f28c
SH3_GI_BSS(".bss$sh3gi027") float g_crewSunkShips[9] = {0};                  // 0x56f2b0
SH3_GI_BSS(".bss$sh3gi028") float g_crewTorpedoImpact[9] = {0};              // 0x56f2d4
SH3_GI_BSS(".bss$sh3gi029") float g_crewExperience[9] = {0};                 // 0x56f2f8
SH3_GI_BSS(".bss$sh3gi030") CCrewPool g_CrewPools[20] = {0};                 // 0x56f320
SH3_GI_BSS(".bss$sh3gi031") char g_PlayerName[0x31] = {0};                   // 0x5f5f60
SH3_GI_BSS(".bss$sh3gi032") int g_playerPatrols = 0;                         // 0x5f5f94
SH3_GI_BSS(".bss$sh3gi033") int g_playerShipsSunk = 0;                       // 0x5f5f98
SH3_GI_BSS(".bss$sh3gi034") int g_playerTonnage = 0;                         // 0x5f5f9c
SH3_GI_BSS(".bss$sh3gi035") int g_playerTorpedoes = 0;                       // 0x5f5fa0
SH3_GI_BSS(".bss$sh3gi036") int g_PlayerRank = 0;                            // 0x5f5fa4
SH3_GI_BSS(".bss$sh3gi037") float g_playerExperience = 0;                    // 0x5f5fa8
SH3_GI_BSS(".bss$sh3gi038") float g_PlayerRenown = 0;                        // 0x5f5fac
SH3_GI_BSS(".bss$sh3gi039") float g_renownAcademy = 0;                       // 0x5f5fb0
SH3_GI_BSS(".bss$sh3gi040") int g_startYear = 0;                             // 0x5f5fb4
SH3_GI_BSS(".bss$sh3gi041") int g_startMonth = 0;                            // 0x5f5fb8
SH3_GI_BSS(".bss$sh3gi042") int g_startDay = 0;                              // 0x5f5fbc
SH3_GI_BSS(".bss$sh3gi043") int g_startHour = 0;                             // 0x5f5fc0
SH3_GI_BSS(".bss$sh3gi044") int g_startMinute = 0;                           // 0x5f5fc4
SH3_GI_BSS(".bss$sh3gi045") SCareerMedals g_5f5fc8 = {0};                    // 0x5f5fc8  views: g_daysAtBase 0x5f5fc8, g_awardedMedals 0x5f5fcc
SH3_GI_BSS(".bss$sh3gi046") int g_PlayerMedals[10] = {0};                    // 0x5f6014
SH3_GI_BSS(".bss$sh3gi047") int g_CampaignMode = 0;                          // 0x5f603c
SH3_GI_BSS(".bss$sh3gi048") int g_subVersion = 0;                            // 0x5f6040
SH3_GI_BSS(".bss$sh3gi049") char g_subName[12] = {0};                        // 0x5f6044
SH3_GI_BSS(".bss$sh3gi050") bool g_subEmblem = false;                        // 0x5f6050
SH3_GI_BSS(".bss$sh3gi051") int g_subEmblemIdx = 0;                          // 0x5f6054
SH3_GI_BSS(".bss$sh3gi052") SEquipItem g_equipment[20] = {0};                // 0x5f6058
SH3_GI_BSS(".bss$sh3gi053") SEquipItem g_weapons[20] = {0};                  // 0x5f6148
SH3_GI_BSS(".bss$sh3gi054") SCrewRec g_crew[121] = {0};                      // 0x5f6238
SH3_GI_BSS(".bss$sh3gi055") int g_nOfficers = 0;                             // 0x5fcdfc
SH3_GI_BSS(".bss$sh3gi056") int g_nPettyOfficers = 0;                        // 0x5fce00
SH3_GI_BSS(".bss$sh3gi057") int g_nSeamen = 0;                               // 0x5fce04
SH3_GI_BSS(".bss$sh3gi058") char g_LastMission[1024] = {0};                  // 0x5fce08
SH3_GI_BSS(".bss$sh3gi059") char g_customMission[260] = {0};                 // 0x5fd208
SH3_GI_BSS(".bss$sh3gi060") int g_crewWoundedCount = 0;                      // 0x5fd30c  (the barracks page's wounded counter)
SH3_GI_BSS(".bss$sh3gi061") int g_crewLostCount = 0;                         // 0x5fd310  (its lost counter)
SH3_GI_BSS(".bss$sh3gi062") float g_AcademyResults[5] = {0};                 // 0x5fd314
SH3_GI_BSS(".bss$sh3gi063") bool g_examPassed[5] = {0};                      // 0x5fd328
SH3_GI_BSS(".bss$sh3gi064") SSubmarineCfg g_submarineCfg[4] = {0};           // 0x5fd330  PageUboat: g_UboatTypes is a view from +0x18
SH3_GI_BSS(".bss$sh3gi065") SSlotPos g_crewSlotPos[4][12] = {0};             // 0x5fd6b0  .y: the crew quota per category (Pages)
SH3_GI_BSS(".bss$sh3gi066") float g_gaugeRecord[12] = {0};                   // 0x5fd830  PageLayout: g_5fd854 / g_5fd858 are [9] / [10]
SH3_GI_BSS(".bss$sh3gi067") float g_gaugeRecord2[0x2c] = {0};                // 0x5fd860  Sensors: g_fHydrophoneRange [4], g_fRadarRange [6], g_fRadarWarningRange [40], g_fSonarRange [41]
SH3_GI_BSS(".bss$sh3gi068") bool g_gameInfoInit = false;                     // 0x5fd910
SH3_GI_BSS(".bss$sh3gi069") int g_gameMode = 0;                              // 0x5fd914
SH3_GI_BSS(".bss$sh3gi070") int g_CrewPoolSel = 0;                                // 0x5fd918
SH3_GI_BSS(".bss$sh3gi071") int g_5fd91c = 0;                                // 0x5fd91c
SH3_GI_BSS(".bss$sh3gi072") int g_nbCareer = 0;                              // 0x5fd920  number of careers

// FUNCTION: SH3 0x004e45c0
// CGameInfo `this`-adjusting thunk (IExplosive subobject, -0x24)

// FUNCTION: SH3 0x004e45d0
// CGameInfo `this`-adjusting thunk (ISaveLoad subobject, -0x28)
