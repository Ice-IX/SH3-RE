// CampaignRadioMessages.cpp -- scripted campaign radio messages and the air-strike settings.
// TU: 0x4c85f0-0x4c993f (rdata 0x52c554-0x52c5a7, .bss 0x554c80-0x564c7f).
#include "CampaignRadioMessages.h"
#include "MisUnitsHelpers.h"   // MisUnitsConfig.h and its helpers
#include "../Stability/Stability.h"
STAB_SWITCH(FixRadioFileLastLine, 1)
STAB_SWITCH(FixRadioQueueSkip, 0)
STAB_SWITCH(FixRadioLineNoText, 1)       // FA-sim-1
STAB_SWITCH(FixSunkShipsReturn, 1)        // AI-02
char g_szRadioLine[0xffff];             // 0x554c80 line buffer of CRadioMessageList::Load
double g_cr564c80 = 0, g_cr564c88 = 0; double *g_cr53d130 = &g_cr564c88, *g_cr53d134 = &g_cr564c80;   // unreferenced: two 8-byte .bss objects (0x564c80, 0x564c88) and two .data pointers to them (0x53d130, 0x53d134); names and types unknown
// Copies of the three strings are made on the engine heap.
// FUNCTION: SH3 0x004c85f0
CCampaignRadioMsg::CCampaignRadioMsg(int year, int month, int day, int hour, int deferred, float range, int minute,
                                     char* text, char* from, char* title)
{
    m_nDeferred = deferred;
    int len = strlen(text);
    m_pszText = (char*)EngAlloc(len + 1, __FILE__, __LINE__);
    strncpy(m_pszText, text, len);
    m_pszText[len] = 0;
    if (from) {
        len = strlen(from);
        m_pszFrom = (char*)EngAlloc(len + 1, __FILE__, __LINE__);
        strncpy(m_pszFrom, from, len);
        m_pszFrom[len] = 0;
    } else {
        m_pszFrom = 0;
    }
    if (title) {
        len = strlen(title);
        m_pszTitle = (char*)EngAlloc(len + 1, __FILE__, __LINE__);
        strncpy(m_pszTitle, title, len);
        m_pszTitle[len] = 0;
    } else {
        m_pszTitle = 0;
    }
    m_nYear = year;
    m_nMonth = month;
    m_nDay = day;
    m_nLastDate = 0;
    m_nLastTime = 0;
    m_nHour = hour;
    m_nMinute = minute;
    m_fRange = range;
}

// FUNCTION: SH3 0x004c88d0
// CCampaignRadioMsg `scalar deleting destructor' (inline destructor)

// FUNCTION: SH3 0x004c8710
CRadioMessageList::CRadioMessageList()
{
}

// FUNCTION: SH3 0x004c8780
CRadioMessageList::~CRadioMessageList()
{
    for (int i = 0; i < m_msgs.size(); i++) {
        if (m_msgs[i])
            delete m_msgs[i];
    }
}

// FUNCTION: SH3 0x004c8920
// CRadioMessageList `scalar deleting destructor'

// FUNCTION: SH3 0x004c87d0 -- NotBefore(e, year, month, 0, 0, 0) written out
void CRadioMessageList::Seek(int year, int month)
{
    for (int i = 0; i < m_msgs.size(); i++) {
        CCampaignRadioMsg* e = m_msgs[i]; int y = e->m_nYear, mo = e->m_nMonth; if (y < year) continue; if (y != year) goto found;
        if (mo < month) continue; if (mo != month) goto found; { int d = e->m_nDay, h = e->m_nHour; if (d < 0) continue; if (d != 0) goto found;
        if (h < 0) continue; if (h != 0) goto found; if (e->m_nMinute >= 0) goto found; }   // the block: the gotos to found skip no initialization (C2362)
        continue; found: m_nNext = i; return;
    }
    m_nNext = m_msgs.size();
}

// FUNCTION: SH3 0x004c8840
// TVector<CCampaignRadioMsg*>::insert (lib/include/TVector.h)

// File format: one message per line,
//   year month day hour deferred range minute [@from@] [^title^] text   ('|' = new line, '#' = comment)
// FUNCTION: SH3 0x004c8940
void CRadioMessageList::Load(char* file)
{
    CCampaignRadioMsg msg;
    FILE* fp = fopen(file, "r");
    if (!fp)
        return;
    while (!feof(fp)) {   // VC7.1's feof macro is this _flag test; UCRT's FILE is opaque
        // MIS-21 (B, FixRadioFileLastLine): stop when fgets reads nothing (after a last line that ends with a newline,
        // fgets returns NULL and the original parses the old buffer again; a read error: it would loop for ever)
        if (!fgets(g_szRadioLine, 0xffff, fp) && STAB_FIX(FixRadioFileLastLine))
            break;
        int i; bool comment = false;
        for (i = 0; i < 0xffff; i++) {
            char c = g_szRadioLine[i];
            if (c && c != '\t' && c != ' ') {
                if (g_szRadioLine[i] == '#') comment = true;
                break; }
        }
        if (comment) continue;
        int n = sscanf(g_szRadioLine, "%d %d %d %d %d %f %d", &msg.m_nYear, &msg.m_nMonth, &msg.m_nDay,
                       &msg.m_nHour, &msg.m_nDeferred, &msg.m_fRange, &msg.m_nMinute);
        if (n == 0 || n != 7)
            continue;
        char* text = 0;   // the text starts at the 8th token
        int tokens = 0;
        bool inToken = false;
        for (i = 0; i < 0xffff; i++) {
            char c = g_szRadioLine[i];
            // FA-sim-1 (B, FixRadioLineNoText): the original scans on past the line's end (its NUL) into what is left
            // of an earlier, longer line in g_szRadioLine, so a line of 7 numbers without a text takes that leftover
            // as its text.  With the switch the scan ends at the NUL: such a line has no text and is skipped, as 1.4b
            // skips it when nothing is left over (a buffer of zeros after it).
            if (!c && STAB_FIX(FixRadioLineNoText))
                break;
            if (c == '\t' || c == ' ') {
                inToken = false;
            } else {
                if (!inToken && ++tokens == 8) {
                    text = &g_szRadioLine[i];
                    break;
                }
                inToken = true;
            }
        }
        if (!text)
            continue;
        bool bad = false;
        int end = 0xfffe;
        g_szRadioLine[0xfffe] = '\n';
        for (i = 0; i < 0xffff; i++) {
            char c = g_szRadioLine[i];
            if (c == '\n' || c == '\r') {
                g_szRadioLine[i] = 0;
                end = i;
                break;
            }
            if (c == '|')
                g_szRadioLine[i] = '\n';
        }
        int fromStart = 0, fromEnd = 0;
        bool fromOpen = false, fromClosed = false;
        for (i = 0; i < 0xffff; i++) {
            char c = g_szRadioLine[i];
            if (c == '@') {
                if (fromOpen) {
                    fromEnd = i;
                    fromClosed = true;
                    break;
                }
                fromStart = i;
                fromOpen = true;
            } else if (!c && fromOpen) {
                bad = true;
                break;
            }
        }
        bool titleOpen = false, titleClosed = false;
        int titleStart = 0, titleEnd = 0;
        for (i = 0; i < 0xffff; i++) {
            char c = g_szRadioLine[i];
            if (c == '^') {
                if (titleOpen) {
                    titleEnd = i;
                    titleClosed = true;
                    break;
                }
                titleStart = i;
                titleOpen = true;
            } else if (!c && titleOpen) {
                bad = true;
                break;
            }
        }
        if (bad || end == fromEnd + 1 || end == titleEnd + 1)
            continue;
        {
            char* from = 0;
            if (fromOpen && fromClosed) {
                g_szRadioLine[fromEnd] = 0;
                from = &g_szRadioLine[fromStart + 1];
                text = &g_szRadioLine[fromEnd + 1];
            }
            char* title = 0;
            if (titleOpen && titleClosed) {
                title = &g_szRadioLine[titleStart + 1];
                g_szRadioLine[titleEnd] = 0;
                if (fromOpen && fromClosed) {
                    if (titleEnd > fromEnd)
                        text = &g_szRadioLine[titleEnd + 1];
                } else {
                    text = &g_szRadioLine[titleEnd + 1];
                }
            }
            CCampaignRadioMsg* m = new(__FILE__, __LINE__) CCampaignRadioMsg(msg.m_nYear, msg.m_nMonth, msg.m_nDay, msg.m_nHour, msg.m_nDeferred, msg.m_fRange, msg.m_nMinute, text, from, title);
            bool done = false;
            for (int k = 0; k < m_msgs.size(); k++) {
                if (NotBefore(m_msgs[k], m)) {
                    m_msgs.insert(k, m);
                    done = true;
                    break;
                }
            }
            if (!done) m_msgs.push_back(m);
        }
    }
    fclose(fp);
}
// Not reconstructed yet (also this TU: rdata 0x52c598 (100.0) sits between this file's last
// string 0x52c590 and MisConsole's first vtable 0x52c5a8; called from CMisUnitsConfig 0x4bbac0;
// the 0x4c9130/0x4c91d0/0x4c9280 helpers feed radio contact reports into UpdateContact 0x4b3710):
//   (all now written below).

// (d1, t1) <= (d2, t2)
inline bool NotAfter(long d1, long t1, long d2, long t2)
{
    if (d1 < d2)
        return true;
    if (d1 != d2)
        return false;
    if (t1 < t2)
        return true;
    if (t1 != t2)
        return false;
    return true;
}

// Sort key of a radio message (same layout as CCampaignRadioMsg's key fields).
struct SRadioKey {
    char _k00[0x14];
    long m_nYear;               // +14
    long m_nMonth;              // +18
    long m_nDay;                // +1c
    long m_nHour;               // +20
    long m_nLastDate;           // +24
    long m_nLastTime;           // +28
    long m_nMinute;             // +2c
    float m_fRange;             // +30
    bool IsBefore(CCampaignRadioMsg* m)
    {
        int y = m->m_nYear, mo = m->m_nMonth;
        if (m_nYear < y) return true;
        if (m_nYear != y)
            return false;
        if (m_nMonth < mo) return true;
        if (m_nMonth != mo)
            return false;
        int d = m->m_nDay, h = m->m_nHour;
        if (m_nDay < d) return true;
        if (m_nDay != d)
            return false;
        if (m_nHour < h)
            return true;
        if (m_nHour != h)
            return false;
        if (m_nMinute < m->m_nMinute) return true; return false;
    }
};

// The radio reports / message display (0x55408c, g_pRadioReports) is declared in
// MisUnitsConfig.h; used here for radio messages:
//     bool AreRadioReportsOn();                                                       // 0x491980
//     void ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title);   // 0x4917d0
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP5)
#include "../CommunityPatches/CPHsieSensors.h"
#else                                       // community patches off: the vanilla behaviour
#define CP_WARNEWS_TC_STOP()                    SH3MOD_TC_CAUSE(1, SH3TC_CAMPAIGN_MESSAGE, 0)
#endif
#include "../ModApi/ModHooks.h"             // SH3MOD_TC_CAUSE (5H H2): the game's call without the mod API
// The mod API (5H H1): the messages' source for SH3OV_RADIO, and its owner's answer on the time compression's drop
// after each.  VC7.1: the game's code.
// (part 2) SH3OV_RADIO's Step (CRadioMessageList::Update) and ContactReport (UpdateRadioReports, after the game's roll:
// the game's answer is evaluated once, as the argument of an inline wrapper).
#if defined(SH3MOD_ENABLED)
#include "../ModApi/ModFilterHooks.h"
static __declspec(noinline) bool ModRadioStep(long date, long time, bool radio, int waiting)
{
    SH3RadioStep s = { sizeof(s), (sh3i32)date, (sh3i32)time, radio ? 1 : 0, waiting };
    sh3i32 play = 1;
    if (SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_STEP, &s, &play) != SH3MOD_OK)
        return true;
    return play != 0;
}
static __declspec(noinline) bool ModRadioContact(int kind, CUnit* u, int type, int side, int chance, bool reports,
                                                 bool game)
{
    SH3RadioContact c = { sizeof(c), kind, u ? SH3MOD_UNIT_HANDLE(u) : SH3_NO_UNIT, type, side, chance, reports ? 1 : 0 };
    sh3i32 report = game ? 1 : 0;
    if (SH3MOD_OVERRIDE(SH3OV_RADIO, SH3MOD_RADIO_CONTACT, &c, &report) != SH3MOD_OK)
        return game;
    return report != 0;
}
inline bool RadioModContact(int kind, CUnit* u, int type, int side, int chance, bool reports, bool game)
{
    return SH3MOD_OWNED(SH3OV_RADIO) ? ModRadioContact(kind, u, type, side, chance, reports, game) : game;
}
// A random group's ship: its type and side as ReportRandomGroup reads them (its command entry; -1 when outside the
// list, MIS-03)
static __declspec(noinline) bool ModRadioContactRandom(CRandomUnitGroup* group, int chance, bool reports, bool game)
{
    int type = -1, side = -1;
    if ((unsigned)group->m_nCommandEntry < (unsigned)group->m_units.m_size) {
        type = group->m_units.m_data[group->m_nCommandEntry]->m_eType;
        side = group->m_units.m_data[group->m_nCommandEntry]->m_nSide;
    }
    return ModRadioContact(SH3RR_RANDOM_GROUP, 0, type, side, chance, reports, game);
}
inline bool RadioModContactRandom(CRandomUnitGroup* group, int chance, bool reports, bool game)
{
    return SH3MOD_OWNED(SH3OV_RADIO) ? ModRadioContactRandom(group, chance, reports, game) : game;
}
#define RADIOMOD_STEP(date, time, radio)    if (SH3MOD_OWNED(SH3OV_RADIO) && !ModRadioStep(date, time, radio, m_played.m_size)) return;
#define RADIOMOD_CONTACT(kind, u, type, side, chance, reports, game) RadioModContact(kind, u, type, side, chance, reports, game)
#define RADIOMOD_CONTACT_RANDOM(group, chance, reports, game) RadioModContactRandom(group, chance, reports, game)
#else
#define SH3MOD_RADIO_SOURCE(source, text)       (text)
#define SH3MOD_RADIO_TC_DROP()                  1
#define RADIOMOD_STEP(date, time, radio)
#define RADIOMOD_CONTACT(kind, u, type, side, chance, reports, game) (game)
#define RADIOMOD_CONTACT_RANDOM(group, chance, reports, game) (game)
#endif
// Plays the messages that are due at (date, time): first the repeating ones queued earlier
// (removed once they are more than five minutes late), then the next messages of the
// date-ordered list.  m_nDay/m_nHour are the message's date/time key, m_nLastDate/m_nLastTime the time it
// was last played and m_nMinute the repeat interval in minutes.
// FUNCTION: SH3 0x004c8e10
void CRadioMessageList::Update(intptr_t x, intptr_t y, long date, long time)
{
    bool radio = g_pRadioReports->AreRadioReportsOn();
    RADIOMOD_STEP(date, time, radio)
    SRadioKey key;              // (date, time) now + the key of the last queued message
    key.m_nDay = 0;
    key.m_nHour = 0;
    key.m_nMinute = 1;
    key.m_nYear = date;
    key.m_nMonth = time;
    int i;
    for (i = 0; i < m_played.m_size; i++) {
        CCampaignRadioMsg* m = m_played.m_data[i];
        key.m_nDay = m->m_nDay;
        key.m_nHour = m->m_nHour;
        key.m_nMinute = m->m_nMinute;
        bool expired = false;
        if ((m->m_nDay < date || m->m_nDay == date && m->m_nHour < time)
            && MinutesBetweenDates(m->m_nDay, m->m_nHour, date, time) > 5) {
            expired = true;
            m_played.erase(i);
            if (STAB_FIX(FixRadioQueueSkip))   // MIS-31 (B, FixRadioQueueSkip): the next message moved to i:
                i--;                           // check it in this pass (m stays valid: erase only moves pointers)
        }
        long nextDate, nextTime;
        AddMinutesToDateAndTime(m->m_nLastDate, m->m_nLastTime, m->m_nMinute, &nextDate, &nextTime);
        if (NotAfter(nextDate, nextTime, date, time) && !expired) {
            m->m_nLastTime = time;
            m->m_nLastDate = date;
            if (radio) {
                g_pRadioReports->ShowRadioMessage((CGameSim*)x, (CLogbook*)y, SH3MOD_RADIO_SOURCE(SH3RS_CAMPAIGN, m->m_pszText), 0, m->m_pszFrom, m->m_pszTitle);
                if (SH3MOD_RADIO_TC_DROP())
                    SH3MOD_TC_CAUSE(1, SH3TC_CAMPAIGN_MESSAGE, 0);
                m_played.erase(i);
                if (STAB_FIX(FixRadioQueueSkip))   // MIS-31 (B, FixRadioQueueSkip)
                    i--;
            }
        }
    }
    for (int k = m_nNext; k < m_msgs.m_size; k++) {
        CCampaignRadioMsg* m = m_msgs.m_data[k];
        if (key.IsBefore(m))
            break;
        bool late = false;
        if ((m->m_nDay < date || m->m_nDay == date && m->m_nHour < time)
            && MinutesBetweenDates(m->m_nDay, m->m_nHour, date, time) > 5)
            late = true;
        m_nNext++;
        if (late)
            continue;
        float r = (float)(100.0 * (Random32() * (1.0 / 4294967296.0)));   // float: sh3.exe compares with fcomp dword [m_fRange]
        bool hit = false; if (r <= m->m_fRange)
            hit = true;
        if (m->m_nDeferred == 1) {
            if (!hit)
                continue;
            if (!radio) {
                m->m_nLastDate = date;
                m->m_nLastTime = time;
                m_played.push_back(m);
                continue;
            }   g_pRadioReports->ShowRadioMessage((CGameSim*)x, (CLogbook*)y, SH3MOD_RADIO_SOURCE(SH3RS_CAMPAIGN, m->m_pszText), 0, m->m_pszFrom, m->m_pszTitle); if (SH3MOD_RADIO_TC_DROP()) { CP_WARNEWS_TC_STOP(); } continue;
        } else if (!hit || !radio) {
            continue;
        }
        g_pRadioReports->ShowRadioMessage((CGameSim*)x, (CLogbook*)y, SH3MOD_RADIO_SOURCE(SH3RS_CAMPAIGN, m->m_pszText), 0, m->m_pszFrom, m->m_pszTitle);
        if (SH3MOD_RADIO_TC_DROP()) {
            CP_WARNEWS_TC_STOP();
        }
    }
}

// ---------------------------------------------------------------------------
// CMisUnitsConfig: radio contact reports of units within reporting range of the player
// ---------------------------------------------------------------------------
#include "ContactSettings.h"

// A radio contact report (sensor flag 0x40) of a unit within the display range: types 0-13 use
// Contacts.cfg's "important" range, others the "opportunity" range (km).  ReportGroup and
// ReportRandomGroup do the same for a group (by its leader) and a random-group instance.
// FUNCTION: SH3 0x004c9130
void CMisUnitsConfig::ReportUnit(CUnit* unit, unsigned long time)
{
    if (!g_pContactsMgr)
        return;
    if (STAB_FIX(FixSunkShipsReturn) && (unit->m_nFlags & 1))   // AI-02: a unit booked as sunk (RegisterKill) is no radio contact
        return;
    float range = g_ContactSettings.m_displayRangeOpportunity;
    if (unit->m_eType >= 0 && unit->m_eType <= 13)
        range = g_ContactSettings.m_displayRangeImportant;
    if (!(DistanceToPlayer(unit) > range * 1000.0f)) {
        float dir[3];
        dir[2] = 0.0f;
        dir[1] = 0.0f;
        dir[0] = 0.0f;
        g_pContactsMgr->UpdateContact((CTypeID*)unit, time, unit, dir, unit->m_fHeading, unit->m_fSpeed, 0x40, unit->m_eType,
                                      unit->m_nSide, 1);
    }
}

// FUNCTION: SH3 0x004c91d0
void CMisUnitsConfig::ReportGroup(CUnitGroup* group, unsigned long time)
{
    if (!g_pContactsMgr)
        return;
    CUnit* leader = group->m_pLeader;
    if (!leader)
        return;
    int count = group->m_units.m_size;
    // AI-02 (FixSunkShipsReturn): units booked as sunk are not counted, and a group whose leader is sunk is
    // reported from its first living member, or not at all when none is left.  (A guard: in a normal game a
    // sunk unit has left its group before it is booked, cmdr_AIUnit::Leave.)
    if (STAB_FIX(FixSunkShipsReturn)) {
        CUnit* live = 0;
        count = 0;
        for (int k = 0; k < group->m_units.m_size; k++) {
            CUnit* m = group->m_units.m_data[k];
            if (!(m->m_nFlags & 1)) {
                count++;
                if (!live)
                    live = m;
            }
        }
        if (leader->m_nFlags & 1)
            leader = live;
        if (!leader)
            return;
    }
    float range = g_ContactSettings.m_displayRangeOpportunity;
    if (leader->m_eType >= 0 && leader->m_eType <= 13)
        range = g_ContactSettings.m_displayRangeImportant;
    if (!(DistanceToPlayer(leader) > range * 1000.0f)) {
        float dir[3];
        dir[2] = 0.0f;
        dir[1] = 0.0f;
        dir[0] = 0.0f;
        CUnit* u = leader;   // AI-02: the original reads group->m_pLeader again (the same unit with the fix off)
        g_pContactsMgr->UpdateContact((CTypeID*)group, time, u, dir, u->m_fHeading, u->m_fSpeed, 0x40, u->m_eType, u->m_nSide,
                                      count);
    }
}

// FUNCTION: SH3 0x004c9280
void CMisUnitsConfig::ReportRandomGroup(CRandomUnitGroup* group, int count, CRandomUnitGroupInst* inst,
                                        unsigned long time)
{
    if (!g_pContactsMgr)
        return;
    float dir[3];
    dir[2] = 0.0f;
    dir[1] = 0.0f;
    dir[0] = 0.0f;
    STAB_RET((unsigned)group->m_nCommandEntry >= (unsigned)group->m_units.m_size) CRandomUnit* def = group->m_units.m_data[group->m_nCommandEntry];   // MIS-03: CommandEntry outside the unit list (+5c: m_units' size)
    float range = g_ContactSettings.m_displayRangeOpportunity;
    if (def->m_eType >= 0 && def->m_eType <= 13)
        range = g_ContactSettings.m_displayRangeImportant;
    if (!(DistanceToPlayer((CUnit*)inst) > range * 1000.0f))
        g_pContactsMgr->UpdateContact((CTypeID*)inst, time, inst, dir, inst->m_fHeading, inst->m_fSpeed, 0x40, def->m_eType,
                                      def->m_nSide, count);
}

extern SYSTEMTIME g_StartDate;                                          // 0x554a8c (MisUnitsConfig.cpp)
unsigned long __cdecl SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to);   // 0x4b83b0 (Logging.cpp)
inline void SetReportTimer(CUnitGroup* group, double seconds) { group->SetSecondsUntilReport(seconds); }
// Radio contact reports for every unit, group and random-group instance that is in the mission
// right now (inside its entry/exit window), except the human player's own units.
// FUNCTION: SH3 0x004c9330
void CMisUnitsConfig::ReportContacts()
{
    unsigned long now = SecondsBetween(&g_StartDate, &g_pSim->m_time);
    int i, j;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        if (IsInTimeWindow(unit) && unit->m_nCommander != 1)
            ReportUnit(unit, now);
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];

        if (group->m_pLeader && IsInTimeWindow(group)) {
            ReportGroup(group, now);
            for (j = 0; j < group->m_units.m_size; j++)
                ReportUnit(group->m_units.m_data[j], now);
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_randomGroups.m_size; i++) {
        CRandomUnitGroup* group = g_pSim->m_mission->m_randomGroups.m_data[i];
        if (IsInTimeWindow(group)) {
            int count = ((CRandomUnitGroup*)group)->GetAverageUnitsNo();
            for (j = 0; j < group->m_instances.m_size; j++)
                ReportRandomGroup(group, count, group->m_instances.m_data[j], now);
        }
    }
}

int __cdecl RandomInt(int n);       // 0x417f30

// Percent roll 0..99 (sh3.exe: Random32() * 2^-32 * 100.0, truncated).
inline int RandomPercent()
{
    double r = Random32() * (1.0 / 4294967296.0);
    return (int)(r * 100.0);
}

// Every 20 updates: counts down each unit's / group's / random-group instance's radio report
// timer and, when it expires, sends a contact report with the unit's report chance.
// (Called from every 91 s logic step, so a pass every 20 * 91 s; the intervals in the mission
// file are minutes, the chances percent.  Not on network clients, not with "showall".)
// FUNCTION: SH3 0x004c9550
void CMisUnitsConfig::UpdateRadioReports(float dt)
{
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3, GetMultiplayerMaster()->GetMode() == 3) || m_bShowAll)   // SH3A-15: no Multiplayer.Master (act not loaded): as single player
        return;
    if (--m_nRadioReportSteps > 0)
        return;
    m_nRadioReportSteps = 20;
    float elapsed = dt * 20.0f;
    unsigned long now = SecondsBetween(&g_StartDate, &g_pSim->m_time);
    bool reports = g_pRadioReports->AreRadioReportsOn();
    int i, j;
    for (i = 0; i < g_pSim->m_mission->m_units.m_size; i++) {
        CUnit* unit = g_pSim->m_mission->m_units.m_data[i];
        if (IsInTimeWindow(unit)) {
            double t = unit->m_dReportTimer - elapsed;
            unit->m_dReportTimer = t;
            if (unit->m_nReportInterval >= 0 && t <= 0.0) {
                if (RADIOMOD_CONTACT(SH3RR_UNIT, unit, unit->m_eType, unit->m_nSide, unit->m_nReportChance, reports,
                                     RandomInt(100) < unit->m_nReportChance && reports))
                    ReportUnit(unit, now);
                unit->m_dReportTimer = unit->m_nReportInterval * 60;
            }
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_groups.m_size; i++) {
        CUnitGroup* group = g_pSim->m_mission->m_groups.m_data[i];

        if (group->m_pLeader && IsInTimeWindow(group)) {
            SetReportTimer(group, group->m_pLeader->m_dReportTimer - elapsed);
            if (group->m_pLeader->m_nReportInterval >= 0 && group->m_pLeader->m_dReportTimer <= 0.0) {
                if (RADIOMOD_CONTACT(SH3RR_GROUP, group->m_pLeader, group->m_pLeader->m_eType, group->m_pLeader->m_nSide,
                                     group->m_pLeader->m_nReportChance, reports,
                                     RandomPercent() < group->m_pLeader->m_nReportChance && reports))
                    ReportGroup(group, now);
                SetReportTimer(group, group->m_pLeader->m_nReportInterval * 60);
            }
        }
    }
    for (i = 0; i < g_pSim->m_mission->m_randomGroups.m_size; i++) {
        CRandomUnitGroup* group = g_pSim->m_mission->m_randomGroups.m_data[i];
        if (group->m_instances.m_size) {
            int count = ((CRandomUnitGroup*)group)->GetAverageUnitsNo();
            for (j = 0; j < group->m_instances.m_size; j++) {
                CRandomUnitGroupInst* inst = group->m_instances.m_data[j];
                double t = inst->m_dReportTimer - elapsed;
                inst->m_dReportTimer = t;
                if (inst->m_nReportInterval >= 0 && t <= 0.0) {
                    if (RADIOMOD_CONTACT_RANDOM(group, inst->m_nReportChance, reports,
                                                RandomPercent() < inst->m_nReportChance && reports))
                        ReportRandomGroup(group, count, inst, now);
                    inst->m_dReportTimer = inst->m_nReportInterval * 60;
                }
            }
        }
    }
} inline void CCampaignRadioMsg::operator delete(void* p) { EngFree(p); }   // the message's class operator delete (EngFree, as Kernel.h's)
