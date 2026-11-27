#define KERNEL_DEFER_OPERATORS  // Logging.cpp -- the patrol log book (log entries saved to an ini file).  TU: 0x4b7940-0x4b7eef (0x4b7940/0x4b7950 precede the __FILE__ use; rdata 0x529ee8-0x529faf). The unit helpers 0x4b7ef0-0x4b851f are UnitUtils.cpp.
#include "../Stability/Stability.h"
#include "Logging.h"
#include "../Kernel/EngOperators.h"   // FITTED (emission order): the operators after the class header, so both ??_G wait for them and head the end phase as in sh3.exe (MisConsole precedent); placement new: MissionBase.h
// FUNCTION: SH3 0x004b7950 (last link of an engine auto list, where a new node is appended; defined before LogStrDup as in sh3.exe)
sAutoList** GetListTail(sAutoList** pp)
{
    if (!pp) return 0;   // hA13: inlined into Load, the constant 0 gives sh3.exe 0x4b7bda its own push path (same value as pp)
    while (*pp)
        pp = &(*pp)->next;
    return pp;
}
// FUNCTION: SH3 0x004b7970 (duplicates a string on the engine heap)
char* LogStrDup(const char* s)
{
    if (!s)
        return 0;
    char* p = (char*)EngAlloc(strlen(s) + 1, __FILE__, __LINE__);
    strcpy(p, s);
    return p;
}

// FUNCTION: SH3 0x004b79c0
CLogText::CLogText(const char* text, const char* title, int categ, int date, int time, sAutoList** list)
    : CLogEntry(list)
{
    m_pszText = LogStrDup(text);
    m_pszTitle = LogStrDup(title);
    m_nCateg = categ;
    m_nDate = date;
    m_nTime = time;
}

// FUNCTION: SH3 0x004b7a50
void CLogbook::Clear()
{
    while (m_pFirst)
        delete m_pFirst;
    m_nCount = 0;
}


static const char s_szLogEntrySection[] = "Log Entry %d";   // FITTED name: a plain .rdata object, so it heads the TU's .rdata before the vftables (sh3.exe 0x529ee8)


















// (line padding: the two log-entry allocations in Load() are on lines 84/85)

// Reads the log book from an ini file ("Log Entry 0", "Log Entry 1", ... sections).
// FUNCTION: SH3 0x004b7a80 (hA13: n after the CIniFile ctor, GetListTail returns 0 for a null list, the final n test)
void CLogbook::Load(const char* file, bool append)
{
    CIniFile ini(file, false);
    int n = 0;
    char section[256];
    sprintf(section, s_szLogEntrySection, n);
    int type;
    while ((type = ini.GetPrivateProfileInt(section, "Type", LOG_NONE)) != LOG_NONE) {
        if (type >= LOG_NONE && type <= LOG_LAST) {
            switch (type) {
            case LOG_TEXT: {
                char* text = ini.GetPrivateProfileStringPtr(section, "EntryText", 0);
                char* title = ini.GetPrivateProfileStringPtr(section, "EntryTitle", 0);
                ini.GetPrivateProfileInt(section, "Date", 19380101);
                int date = ini.GetPrivateProfileInt(section, "Date", 19380101);
                int time = ini.GetPrivateProfileInt(section, "Time", 0);
                int categ = ini.GetPrivateProfileInt(section, "Categ", 0);
                if (append)
                    new(__FILE__, __LINE__) CLogText(text, title, categ, date, time, GetListTail((sAutoList**)&m_pFirst));
                else new(__FILE__, __LINE__) CLogText(text, title, categ, date, time, (sAutoList**)&m_pFirst);
                m_nCount++;
                break;
            }
            default:
                STAB_ORIG(MessageBox(0, "Don't know how to load this log entry!!", "Warning", MB_ICONWARNING))   // MIS-35: no hidden modal box per unknown entry (the entry is skipped)
                break;
            }
        }
        n++;
        sprintf(section, s_szLogEntrySection, n);
    } if (!n) return;   // FITTED: sh3.exe 0x4b7c84 keeps a dead `test edi,edi` (n) before ~CIniFile; this keeps n in edi with a stack home
}




















// FUNCTION: SH3 0x004b7ca0
void CLogbook::Save(const char* file)
{
    int n = 0;
    CIniFile ini(0, false);
    ini.Empty();
    for (CLogEntry* e = m_pFirst; e; e = (CLogEntry*)e->next) {
        char section[256];
        sprintf(section, s_szLogEntrySection, n);
        if (e->GetClassID() != LOG_TEXT) {
            STAB_ORIG(MessageBox(0, "Don't know how to save this log entry!!", "Warning", MB_ICONWARNING))   // MIS-35
            continue;
        }
        CLogText* t = (CLogText*)e;
        ini.SetPrivateProfileInt(section, "Type", LOG_TEXT, 0);
        ini.SetPrivateProfileString(section, "EntryText", t->m_pszText, 0);
        if (t->m_pszTitle)
            ini.SetPrivateProfileString(section, "EntryTitle", t->m_pszTitle, 0);
        ini.SetPrivateProfileInt(section, "Date", t->m_nDate, 0);
        ini.SetPrivateProfileInt(section, "Time", t->m_nTime, 0);
        ini.SetPrivateProfileInt(section, "Categ", t->m_nCateg, 0);
        n++;
    }
    ini.SaveFileAs(file);
}

// FUNCTION: SH3 0x004b7df0
void CLogbook::AddEntry(CLogEntry* e)
{
    e->Link(GetListTail((sAutoList**)&m_pFirst));
    m_nCount++;
}

// FUNCTION: SH3 0x004b7e20
CLogEntry* CLogbook::GetEntry(int i)
{
    if (i >= m_nCount || !m_nCount)
        return 0;
    int j = 0;
    CLogEntry* e = m_pFirst;
    for (; j < i; j++) {
        if (!e)
            break;
        e = (CLogEntry*)e->next;
    }
    return j == i ? e : 0;
}

// FUNCTION: SH3 0x004b7eb0
// (CLogText::~CLogText, in-class __declspec(noinline) in Logging.h: emitted on demand after ??_GCLogText)







// FUNCTION: SH3 0x004b7940
// (CLogEntry::GetClassID, inline above)
// FUNCTION: SH3 0x004b7e60
// (CLogEntry scalar deleting destructor)
// FUNCTION: SH3 0x004b7e90
// (CLogText scalar deleting destructor; ~CLogText is __declspec(noinline) so it is called, not inlined)

// FUNCTION: SH3 0x004b7a20
// (CLogText::IsKindOf, in-class in Logging.h: a vftable-only inline virtual, emitted after the ctor)
//
//
//

// All functions of the TU are reconstructed and match (0x4b7a80 CLogbook::Load since hA13).
