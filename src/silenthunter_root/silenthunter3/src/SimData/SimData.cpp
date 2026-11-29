// SimData.cpp -- CSimData (the data singleton), DllMain and the date/time and misc helpers
// exported by SimData.dll.  (SimData.dll 0x10013840-0x100145ff; file name assumed.)
#include "StdAfx.h"
#include "../Kernel/EngOperators.h"
#include "SimExternalData.h"
#include "../Stability/Stability.h"
#include "SimIdLog.h"     // [Debug] MessageLog: SimDataIDs.log (stage 3a WP8)
// Explicitly zero-initialised: cl lays these out in definition order (re/docs/cl-data-order.md).
CSimData *CSimData::ms_pstSimData = NULL;   // 0x100262c8
static bool s_bAttached = false;            // 0x100262cc
static char s_szDateTime[64] = { 0 };       // 0x100262d0
static char s_szDateTimeDDMMYY[64] = { 0 }; // 0x10026310
static char s_szTime[32] = { 0 };           // 0x10026350

// Deterministic pseudo random number in [0, range) derived from a string.
// FUNCTION: SIMDATA 0x10013840
unsigned int PseudoRandom(char *seed, unsigned int range)
{
    if (!seed || !range)
        return 0;
    int sum = 0;
    for (int i = 0; i < (int)strlen(seed); i++)
        sum += seed[i];
    return (unsigned int)(sum - (int)(range * -0.71f)) % range;
}

// 0 = Sunday.
// FUNCTION: SIMDATA 0x100138c0
int GetDayOfWeek(int year, int month, int day)
{
    SYSTEMTIME st;
    FILETIME ft;
    memset(&st, 0, sizeof(st));
    st.wYear = (WORD)year;
    st.wMonth = (WORD)month;
    st.wDay = (WORD)day;
    st.wHour = 0;
    st.wMinute = 0;
    SystemTimeToFileTime(&st, &ft);
    FileTimeToSystemTime(&ft, &st);
    return st.wDayOfWeek;
}

// Date as yyyymmdd, time as hhmm.
// FUNCTION: SIMDATA 0x10013930
void GetDateTimeFromSystemTime(_SYSTEMTIME *st, long *date, long *time)
{
    *date = (st->wYear * 100 + st->wMonth) * 100 + st->wDay;
    *time = st->wHour * 100 + st->wMinute;
}

// FUNCTION: SIMDATA 0x10013970
char *FormatDateTime(int year, int month, int day, int hour, int minute)
{
    sprintf(s_szDateTime, "%4d/%02d/%02d %02d:%02d", year, month, day, hour, minute);
    return s_szDateTime;
}

// FUNCTION: SIMDATA 0x100139b0
char *FormatDateTimeDDMMYY(int year, int month, int day, int hour, int minute)
{
    sprintf(s_szDateTimeDDMMYY, "%02d/%02d/%4d %02d:%02d", day, month, year, hour, minute);
    return s_szDateTimeDDMMYY;
}

// FUNCTION: SIMDATA 0x100139f0
char *FormatTime(int hour, int minute)
{
    sprintf(s_szTime, "%02d:%02d", hour, minute);
    return s_szTime;
}

// Ordnance units keep their date window at +0x54/+0x5c (layout not declared yet).
struct SOrdnanceDates {
    char _a[0x54];
    long m_nEntryDate;          // +54
    long m_nEntryTime;          // +58
    long m_nExitDate;           // +5c
};

// true when the object is present at some point of [from, to].
// FUNCTION: SIMDATA 0x10013a20
bool FilterByDate(CTypeID *obj, long from, long to)
{
    switch (obj->GetTypeID()) {
    case 0x20001000: {
        CUnit *u = (CUnit *)obj;
        if (u->m_nEntryDate > to || u->m_nExitDate < from)
            return false;
        break;
    }
    case 0x20001001: {
        CUnit *u = ((CUnitGroup *)obj)->m_pLeader; STAB_RETV(!u, false)   // MIS-08: a leaderless group is filtered out
        if (u->m_nEntryDate > to || u->m_nExitDate < from)
            return false;
        break;
    }
    case 0x20001101: {
        CRandomUnitGroup *g = (CRandomUnitGroup *)obj;
        if (g->m_nEntryDate > to || g->m_nExitDate < from)
            return false;
        break;
    }
    case 0x20005000: {
        SOrdnanceDates *o = (SOrdnanceDates *)obj;
        if (o->m_nEntryDate > to || o->m_nExitDate < from)
            return false;
        break;
    }
    }
    return true;
}

// FUNCTION: SIMDATA 0x10013ab0
CMissObjID::~CMissObjID()
{
    if (CSimData::ms_pstSimData->m_pIDManager && !m_ID.IsNil())
        { SIMIDLOG_RELEASE(this, m_pTypeIDObj, m_ID); CSimData::ms_pstSimData->m_pIDManager->ReleaseID(m_ID); }
}

// FUNCTION: SIMDATA 0x10013af0
void CSimData::ClearData()
{
    m_sides.Clear();
    m_cargo.Clear();
    m_roster.Clear();
    m_platforms.Clear();
}

// FUNCTION: SIMDATA 0x10013b20
void CSimData::Serialize()
{
    m_sides.Save();
    m_cargo.Save();
    m_roster.Save();
    m_platforms.Save();
}

// FUNCTION: SIMDATA 0x10013b50
BOOL APIENTRY DllMain(HANDLE module, DWORD reason, LPVOID reserved)
{
    switch (reason) {
    case DLL_PROCESS_ATTACH:
    case DLL_THREAD_ATTACH:
        if (!s_bAttached)
            s_bAttached = true;
        break;
    }
    return TRUE;
}

// FUNCTION: SIMDATA 0x10013c50
CDisplayNames::CDisplayNames()
{
    m_apNames[0] = 0;
    m_apNames[1] = 0;
    m_apNames[2] = 0;
    m_apNames[3] = 0;
    m_apNames[4] = 0;
    m_pClassNames = 0;
    m_szLanguage = 0;
}

// FUNCTION: SIMDATA 0x10013c70
CDisplayNames::~CDisplayNames()
{
    Clear();
    if (m_szLanguage)
        EngFree(m_szLanguage);
}

// FUNCTION: SIMDATA 0x10013c90
void CDisplayNames::SetLanguage(char *language)
{
    if (m_szLanguage)
        EngFree(m_szLanguage);
    m_szLanguage = StrDup(language);
    Clear();
}

// Deletes every object of the vector (virtual scalar deleting destructor) and empties it.
// FUNCTION: SIMDATA 0x10013cc0
void ClearTypeIDVector(TVector<void *> *v, int *count)
{
    for (int i = 0; i < v->m_size; i++) {
        CTypeID *p = (CTypeID *)v->m_data[i];
        if (p)
            delete p;
    }
    if (v->m_data)
        EngFree(v->m_data);
    v->m_data = 0;
    v->m_capacity = 0;
    v->m_size = 0;
    *count = 0;
}

// FUNCTION: SIMDATA 0x10013d20
void ClearTypeIDVector(TVector<void *> *v)
{
    for (int i = 0; i < v->m_size; i++) {
        CTypeID *p = (CTypeID *)v->m_data[i];
        if (p)
            delete p;
    }
    if (v->m_data)
        EngFree(v->m_data);
    v->m_data = 0;
    v->m_capacity = 0;
    v->m_size = 0;
}

// yyyymmdd / hhmm -> SYSTEMTIME (seconds and milliseconds zero).  `hour` is computed before the
// stores (the original schedules time / 100 ahead of the wYear/wMonth stores).
static __forceinline void SplitDateTime(SYSTEMTIME &st, long date, long time)
{
    int year = date / 10000;
    int month = (date - year * 10000) / 100;
    int hour = time / 100;
    st.wYear = (WORD)year;
    st.wMonth = (WORD)month;
    st.wDay = (WORD)(date - month * 100 - year * 10000);
    st.wHour = (WORD)hour;
    st.wMinute = (WORD)(time - hour * 100);
}

// Date arithmetic goes through the Windows FILETIME (100 ns ticks): one minute is 600,000,000
// ticks.  Dates are yyyymmdd and times hhmm throughout the game's data.
// FUNCTION: SIMDATA 0x10013d80
void AddMinutesToDateAndTime(long date, long time, long minutes, long *outDate, long *outTime)
{
    SYSTEMTIME st;
    FILETIME ft;
    memset(&st, 0, sizeof(st));
    SplitDateTime(st, date, time);
    STAB_DO(if (!SystemTimeToFileTime(&st, &ft)) { *outDate = date; *outTime = time; return; }) STAB_ORIG(SystemTimeToFileTime(&st, &ft))   // MIS-29: invalid date: unchanged, not garbage
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (ULONGLONG)minutes * 600000000;
    *(ULONGLONG *)&ft = u.QuadPart;
    FileTimeToSystemTime(&ft, &st);
    GetDateTimeFromSystemTime(&st, outDate, outTime);
}

// FUNCTION: SIMDATA 0x10013e90
long MinutesBetweenDates(long date1, long time1, long date2, long time2)
{
    SYSTEMTIME st;
    FILETIME ft;
    memset(&st, 0, sizeof(st));
    SplitDateTime(st, date1, time1);
    STAB_DO(if (!SystemTimeToFileTime(&st, &ft)) return 0) STAB_ORIG(SystemTimeToFileTime(&st, &ft))   // MIS-29
    ULARGE_INTEGER u1, u2;
    u1.LowPart = ft.dwLowDateTime;
    u1.HighPart = ft.dwHighDateTime;
    SplitDateTime(st, date2, time2);
    STAB_DO(if (!SystemTimeToFileTime(&st, &ft)) return 0) STAB_ORIG(SystemTimeToFileTime(&st, &ft))   // MIS-29
    u2.LowPart = ft.dwLowDateTime;
    u2.HighPart = ft.dwHighDateTime;
    return (long)((__int64)(u2.QuadPart - u1.QuadPart) / 10000000 / 60);   // signed (__alldiv): date2 < date1 is negative
}

// FUNCTION: SIMDATA 0x10014000
void SubstractMinutesFromDateAndTime(long date, long time, long minutes, long *outDate, long *outTime)
{
    SYSTEMTIME st;
    FILETIME ft;
    memset(&st, 0, sizeof(st));
    SplitDateTime(st, date, time);
    STAB_DO(if (!SystemTimeToFileTime(&st, &ft)) { *outDate = date; *outTime = time; return; }) STAB_ORIG(SystemTimeToFileTime(&st, &ft))   // MIS-29
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart -= (ULONGLONG)minutes * 600000000;
    *(ULONGLONG *)&ft = u.QuadPart;
    FileTimeToSystemTime(&ft, &st);
    GetDateTimeFromSystemTime(&st, outDate, outTime);
}

// FUNCTION: SIMDATA 0x10014110
void MinutesFromStartToSystemTime(_SYSTEMTIME *st, long startDate, long startTime, long minutes)
{
    long date, time;
    AddMinutesToDateAndTime(startDate, startTime, minutes, &date, &time);
    SplitDateTime(*st, date, time);
    st->wSecond = 0;
    st->wMilliseconds = 0;
    st->wDayOfWeek = 0;
}

// FUNCTION: SIMDATA 0x100141c0
char *FormatDateTime(long date, long time)
{
    int year = date / 10000;
    int month = (date - year * 10000) / 100;
    int hour = time / 100;
    sprintf(s_szDateTime, "%4d/%02d/%02d %02d:%02d", year, month, date - (year * 100 + month) * 100, hour,
            time - hour * 100);
    return s_szDateTime;
}

// FUNCTION: SIMDATA 0x10014240
char *FormatDateTimeDDMMYY(long date, long time)
{
    int year = date / 10000;
    int month = (date - year * 10000) / 100;
    int hour = time / 100;
    sprintf(s_szDateTimeDDMMYY, "%02d/%02d/%4d %02d:%02d", date - (year * 100 + month) * 100, month, year, hour,
            time - hour * 100);
    return s_szDateTimeDDMMYY;
}

// FUNCTION: SIMDATA 0x100142c0
char *FormatTime(long time)
{
    int hour = time / 100;
    sprintf(s_szTime, "%02d:%02d", hour, time - hour * 100);
    return s_szTime;
}

// FUNCTION: SIMDATA 0x10014300
CMissObjID::CMissObjID(CTypeID *obj)
{
    m_pTypeIDObj = obj;
    if (CSimData::ms_pstSimData->m_pIDManager) {
        MsgNet::SIDNet id = CSimData::ms_pstSimData->m_pIDManager->RegisterObject((MsgNet::IBaseObject *)obj);
        m_ID = id; SIMIDLOG_REGISTER(this, obj, id);
    }
}

// The singleton: creates the MessageNet ID manager that gives every mission object its network
// id, with a trace file SimData_ID_<Windows user name>.trace in the current directory.  (DIFF, FUNC-EQ: only the 0 argument of I_CreateIDManager is pushed before the inlined CDisplayNames zero stores, the original pushes it after them; docs/dll-rebuild/P3.md)
// FUNCTION: SIMDATA 0x10014350
CSimData::CSimData()
{
    ms_pstSimData = this;
    m_pIDManager = MsgNet::IIDManager::I_CreateIDManager(0x8000, 0, 1);
    char user[256];
    char file[256];
    DWORD size;
    user[0] = 0;
    size = sizeof(user);
    GetUserName(user, &size);
    strcpy(file, "SimData_ID_");
    strcat(file, user);
    strcat(file, ".trace");
    m_pIDManager->vf12((int)file);      // trace file of the ID manager
    m_pIDManager->vf14();
}

// FUNCTION: SIMDATA 0x10014490
CSimData::~CSimData()
{
    ClearData();
    MsgNet::IIDManager::I_ReleaseIDManager(m_pIDManager);
}

// FUNCTION: SIMDATA 0x10014520
void CSimData::LoadLanguage(char *language)
{
    m_names.SetLanguage(language);
    m_names.LoadNames();
}

// Loads all static data at start-up: default sides, cargo list, platforms (unit classes), the
// roster, the English display names; then sorts the platforms and links every roster class to
// its platform by name.
// FUNCTION: SIMDATA 0x100145e0
void CSimData::Deserialize()
{
    m_sides.Load();
    m_cargo.Load();
    m_platforms.Load();
    m_roster.Load();
    m_names.SetLanguage("English");
    m_names.LoadNames();
    m_platforms.SortPlatforms();
    m_roster.LinkClassesToPlatforms();
    m_roster.SortRoster();
}
