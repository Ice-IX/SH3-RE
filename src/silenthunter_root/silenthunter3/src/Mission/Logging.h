// Logging.h -- the patrol log book.
// sh3.exe.  A CLogbook is a list of text entries saved to / loaded from an ini-style file
// ("Log Entry %d" sections, Logging.cpp).  CMisUnitsConfig keeps four of them; their save-game
// files are <save>.clg, .rms, .rmr and .crp (MisNet.h, CMissLogicSaveMsg); the radio messages
// shown in a mission go to the third one (m_log2).
#ifndef LOGGING_H
#define LOGGING_H

#include "MissionBase.h"

sAutoList** GetListTail(sAutoList** pp);
char* LogStrDup(const char* s);

// Log entry types ("Type" key of a "Log Entry %d" section).
enum ELogEntryType {
    LOG_NONE = -1,
    LOG_TEXT = 0,
    LOG_LAST = LOG_TEXT
};
class CLogEntry : public sAutoList {
public:
    CLogEntry(sAutoList** list) : sAutoList(list) { m_nC = 0; m_unused_10 = -1; }
    virtual ~CLogEntry() {}
    virtual unsigned int GetClassID() { return 0xffffffff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }   // folded 0x456ee0 (vftable 0x529ef8 slot 2), as CReplayEntry (PageReplay.h)
    int m_nC;                   // +0c
    int m_unused_10;            // +10 set -1 by the constructor, never read
};

class CLogText : public CLogEntry {
public:
    CLogText(const char* text, const char* title, int categ, int date, int time, sAutoList** list);
    virtual ~CLogText() { if (m_pszText) EngFree(m_pszText); if (m_pszTitle) EngFree(m_pszTitle); }   // in-class: sh3.exe emits it on demand right after ??_GCLogText (0x4b7eb0)
    virtual unsigned int GetClassID() { return LOG_TEXT; }
    virtual bool IsKindOf(unsigned int id) { return id == 0 || id == 0xffffffff || sVirtual::IsKindOf(id); }
    char* m_pszText;            // +14
    char* m_pszTitle;           // +18
    int m_nCateg;               // +1c
    int m_nDate;                // +20
    int m_nTime;                // +24
};

class CLogbook {
public:
    // +00 vftable 0x5237a4: Load, Save (the same class as SH3/GameShared.h's CLogbook)
    int m_nCount;               // +04
    int m_nCursor;              // +08 an index its user keeps (PageLayout: the first crew group shown)
    CLogEntry* m_pFirst;        // +0c
    CLogbook() { m_pFirst = 0; m_nCount = 0; m_nCursor = 0; }
    ~CLogbook() { while (m_pFirst) delete m_pFirst; }
    void Clear();
    virtual void Load(const char* file, bool append);
    virtual void Save(const char* file);
    void AddEntry(CLogEntry* e);
    CLogEntry* GetEntry(int i);
};

#endif // LOGGING_H
