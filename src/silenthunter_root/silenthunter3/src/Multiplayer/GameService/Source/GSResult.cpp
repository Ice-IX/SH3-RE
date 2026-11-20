// GSResult.cpp - the game result record (Multiplayer.act, 0x10045450-0x100456a8, the object before
// ServerPlayer.cpp): four values and up to eight named entries of four values each; GSPacker.cpp packs it.
// Equals tolerates a difference of 2 in the entries' second and third values.  No __FILE__: the file name and
// every name are FITTED (GSPacker.cpp keeps its own view).  No /GS (docs/multiplayer.md).
#include <string.h>
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"

struct SResultEntry
{
    char         m_Name[16];
    unsigned int m_n[4];
};

struct SGameResult
{
    unsigned int   m_n[4];          // +0x00
    unsigned short m_nCount;        // +0x10
    SResultEntry   m_Entries[8];    // +0x14

    SGameResult();
    void Clear();
    void Copy(SGameResult *from);
    bool Add(SResultEntry *e);
    bool Get(unsigned short i, SResultEntry *e);
    SResultEntry *Find(const char *name);
    bool Equals(SGameResult *o);
    bool SameCount(SGameResult *o)
    {
        return o && this != o && m_nCount == o->m_nCount && m_nCount <= 8;
    }
};

// FUNCTION: MULTIPLAYER 0x10045450
void SGameResult::Clear()
{
    m_nCount = 0;
    memset(m_Entries, 0, sizeof(m_Entries));
    m_n[0] = 0;
    m_n[1] = 0;
    m_n[2] = 0;
    m_n[3] = 0;
}

// FUNCTION: MULTIPLAYER 0x10045480
void SGameResult::Copy(SGameResult *from)
{
    if (!from || this == from)
        return;
    m_nCount = from->m_nCount;
    memcpy(m_Entries, from->m_Entries, sizeof(m_Entries));
    m_n[0] = from->m_n[0];
    m_n[1] = from->m_n[1];
    m_n[2] = from->m_n[2];
    m_n[3] = from->m_n[3];
}

// FUNCTION: MULTIPLAYER 0x100454c0
bool SGameResult::Add(SResultEntry *e)
{
    if (!e)
        return false;
    if (m_nCount >= 8)
        return false;
    m_Entries[m_nCount] = *e;
    m_nCount++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10045500
bool SGameResult::Get(unsigned short i, SResultEntry *e)
{
    if (!e)
        return false;
    if (i >= m_nCount)
        return false;
    *e = m_Entries[i];
    return true;
}

// FUNCTION: MULTIPLAYER 0x10045540
SResultEntry *SGameResult::Find(const char *name)
{
    for (unsigned short i = 0; i < m_nCount; i++)
        if (!GSStrCmp(name, m_Entries[i].m_Name))
            return &m_Entries[i];
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10045590
SGameResult::SGameResult()
{
    Clear();
}

// (SameCount, FITTED: an inline helper puts the first failure block in front of the body)
// FUNCTION: MULTIPLAYER 0x100455c0
bool SGameResult::Equals(SGameResult *o)
{
    if (!SameCount(o))
        return false;
    if (m_n[0] != o->m_n[0] || m_n[1] != o->m_n[1] || m_n[2] != o->m_n[2] || m_n[3] != o->m_n[3])
        return false;
    for (unsigned short i = 0; i < m_nCount; i++) {
        SResultEntry *b = o->Find(m_Entries[i].m_Name);
        if (!b)
            return false;
        int d1 = m_Entries[i].m_n[1] - b->m_n[1];
        bool f1 = d1 < -2 || d1 > 2;
        int d2 = m_Entries[i].m_n[2] - b->m_n[2];
        bool f2 = d2 < -2 || d2 > 2;
        if (m_Entries[i].m_n[0] != b->m_n[0] || f1 || f2 || m_Entries[i].m_n[3] != b->m_n[3])
            return false;
    }
    return true;
}

// The library's millisecond timer (GSTimerBase.cpp; FITTED view, the calls bind by address).
class CGSTimer
{
public:
    CGSTimer();                                 // 0x100422f0
    virtual void Reset();
    virtual unsigned int Elapsed();
    virtual unsigned int Delta();
    virtual void Wait(unsigned int ms);
    virtual void WaitUntil(unsigned int t);
    virtual unsigned int GetTime();
    virtual ~CGSTimer();                        // 0x10042240
    unsigned int m_nStart;
    unsigned int m_nLast;
    int          m_n[2];
};

// A global timer (.bss 0x1006c048, XCU slot 16; no code refers to it).  Its dynamic initializer calls the
// constructor out of line, so it is not GSTimerBase.cpp's (an /Ob2 compile inlines it there); the .bss address
// (just before ServerPlayer.cpp's packet buffer) and the XCU slot (after GameServer.cpp's) place it in this
// object.  FITTED: the object and the name.
CGSTimer g_GSTimer;

// FUNCTION: MULTIPLAYER 0x1004dd40
// dynamic initializer of g_GSTimer

// FUNCTION: MULTIPLAYER 0x1004de90
// atexit destructor thunk of g_GSTimer
