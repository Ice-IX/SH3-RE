// GSPlayerList.cpp - the game-service library's player list base (Multiplayer.act, 0x10041590-0x100417e0,
// vftable 0x10054d50; after GSTrace.cpp).  No __FILE__: the file name and every name are ours.  A task
// (GSTask.h) whose storage is provided by the derived list (ClientPlayerList.cpp: Create, Destroy and the
// accessors); m_nCapacity is the capacity, m_nCount the number of players, packed at the front.  No /GS
// (docs/multiplayer.md).
#include "ClientPlayerList.h"

// FUNCTION: MULTIPLAYER 0x10041590
CGSPlayerList::CGSPlayerList()
{
}

// FUNCTION: MULTIPLAYER 0x100415b0
CGSPlayerList::~CGSPlayerList()
{
    Release();
}

// FUNCTION: MULTIPLAYER 0x10041600
bool CGSPlayerList::Init(int count)
{
    m_nCount = 0;
    if (!Create(count)) {
        m_nCapacity = 0;
        return false;
    }
    m_nCapacity = count;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041630
bool CGSPlayerList::Shutdown()
{
    bool r = Destroy();
    m_nCount = 0;
    m_nCapacity = 0;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10041650
ClientPlayer *CGSPlayerList::Add(ClientPlayer *p)
{
    if (!p)
        return 0;
    if (m_nCount >= m_nCapacity)
        return 0;
    ClientPlayer *r = Set(m_nCount, p);
    if (r)
        m_nCount++;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10041680
bool CGSPlayerList::Remove(int i)
{
    if (i < 0)
        return false;
    if (i >= m_nCount)
        return false;
    ClientPlayer *p = Get(i);
    if (p)
        p->Release();
    if (!Clear(i))
        return false;
    m_nCount--;
    if (i != m_nCount)
        Move(i, m_nCount);
    return true;
}

// FUNCTION: MULTIPLAYER 0x100416e0
void CGSPlayerList::Purge()
{
    if (m_nCount > 0) {
        for (int i = 0; i < m_nCount; i++) {
            ClientPlayer *p = Get(i);
            if (p)
                p->Release();
            Clear(i);
        }
        m_nCount = 0;
    }
}

// FUNCTION: MULTIPLAYER 0x10041720
int CGSPlayerList::IndexOf(int id)
{
    int found = -1;
    for (int i = 0; i < m_nCount; i++) {
        ClientPlayer *p = GetAt(i);
        if (p && p->m_nId == id) {
            found = i;
            break;
        }
    }
    return found;
}

// FUNCTION: MULTIPLAYER 0x10041770
ClientPlayer *CGSPlayerList::GetChecked(int i)
{
    if (i < 0)
        return 0;
    if (i >= m_nCount)
        return 0;
    return Get(i);
}

// FUNCTION: MULTIPLAYER 0x10041790
bool CGSPlayerList::RemoveById(int id)
{
    return Remove(IndexOf(id));
}

// FUNCTION: MULTIPLAYER 0x100417b0
ClientPlayer *CGSPlayerList::Find(int id)
{
    int i = IndexOf(id);
    if (i < 0)
        return 0;
    if (i >= m_nCount)
        return 0;
    return Get(i);
}

// FUNCTION: MULTIPLAYER 0x100415d0
// ??_GCGSPlayerList
