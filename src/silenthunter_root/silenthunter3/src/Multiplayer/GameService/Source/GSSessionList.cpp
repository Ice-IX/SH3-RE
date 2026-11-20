// GSSessionList.cpp - the game-service library's session list (Multiplayer.act, 0x10042a90-0x10042d57, after
// GSSession.cpp).  No __FILE__: the file name and every name are FITTED.  CGSSessionList (0x950c bytes, vftable
// 0x10054e14): 64 session records with a count; the lobby base (GSLobby.cpp) keeps one.  The record's members
// are called out of line (another object).  Declarations: GSSession.h.  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSSession.h"

// FUNCTION: MULTIPLAYER 0x10042a90
void CGSSessionList::Reset()
{
    m_nCount = 0;
    m_n8 = 1;
    for (int i = 0; i < GS_SESSIONS; i++)
        m_Sessions[i].Clear();
}

// A result local set before a `break` (the 0 is preloaded in eax and the ebp/edi pushes sink below the count test).
// FUNCTION: MULTIPLAYER 0x10042ac0
CGSSession *CGSSessionList::Find(const char *name, const char *host)
{
    CGSSession *r = 0;
    for (int i = 0; i < m_nCount; i++)
        if (!GSStrCmp(name, m_Sessions[i].m_Name) && !GSStrCmp(host, m_Sessions[i].m_Host)) {
            r = &m_Sessions[i];
            break;
        }
    return r;
}

// FUNCTION: MULTIPLAYER 0x10042b30
CGSSession *CGSSessionList::Get(int i)
{
    if (i < 0 || i >= m_nCount)
        return 0;
    return &m_Sessions[i];
}

// FUNCTION: MULTIPLAYER 0x10042b50
bool CGSSessionList::Add(CGSSession *s)
{
    if (!s)
        return false;
    if (m_nCount >= GS_SESSIONS)
        return false;
    if (Find(s->m_Name, s->m_Host))
        return false;
    m_Sessions[m_nCount].Copy(s);
    m_nCount++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10042ba0
bool CGSSessionList::Remove(CGSSession *s)
{
    if (!s)
        return false;
    for (int i = 0; i < m_nCount; i++) {
        if (s->m_nId == m_Sessions[i].m_nId) {
            m_nCount--;
            m_Sessions[i].Copy(&m_Sessions[m_nCount]);
            m_Sessions[m_nCount].Clear();
            return true;
        }
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x10042c20
bool CGSSessionList::Purge()
{
    if (m_nCount <= 0)
        return true;
    for (int i = 0; i < m_nCount; ) {
        if (!m_Sessions[i].m_bValid) {
            m_nCount--;
            m_Sessions[i].Copy(&m_Sessions[m_nCount]);
            m_Sessions[m_nCount].Clear();
        } else
            i++;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10042c80
CGSSessionList::CGSSessionList()
{
    Reset();
}

// FUNCTION: MULTIPLAYER 0x10042ce0
CGSSessionList::~CGSSessionList()
{
}

// FUNCTION: MULTIPLAYER 0x10042d10
// ??_GCGSSessionList
