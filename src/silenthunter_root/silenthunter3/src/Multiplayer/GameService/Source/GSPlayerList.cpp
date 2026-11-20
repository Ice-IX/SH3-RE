// GSPlayerList.cpp - the game-service library's player list base (Multiplayer.act, 0x10041590-0x100417e0,
// vftable 0x10054d50; after GSTrace.cpp).  No __FILE__: the file name and every name are FITTED.  A task
// (GSTask.h) whose storage is provided by the derived list (ClientPlayerList.cpp: Create, Destroy and the
// accessors); m_n1C is the capacity, m_n20 the number of players, packed at the front.  No /GS
// (docs/multiplayer.md).
#include "ClientPlayerList.h"

// FUNCTION: MULTIPLAYER 0x10041590
CGSPlayerList::CGSPlayerList()
{
}

// FUNCTION: MULTIPLAYER 0x100415b0
CGSPlayerList::~CGSPlayerList()
{
    Reset();
}

// FUNCTION: MULTIPLAYER 0x10041600
bool CGSPlayerList::Init(int count)
{
    m_n20 = 0;
    if (!Create(count)) {
        m_n1C = 0;
        return false;
    }
    m_n1C = count;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041630
bool CGSPlayerList::Shutdown()
{
    bool r = Destroy();
    m_n20 = 0;
    m_n1C = 0;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10041650
ClientPlayer *CGSPlayerList::Add(ClientPlayer *p)
{
    if (!p)
        return 0;
    if (m_n20 >= m_n1C)
        return 0;
    ClientPlayer *r = Set(m_n20, p);
    if (r)
        m_n20++;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10041680
bool CGSPlayerList::Remove(int i)
{
    if (i < 0)
        return false;
    if (i >= m_n20)
        return false;
    ClientPlayer *p = Get(i);
    if (p)
        p->OnRemove();
    if (!Clear(i))
        return false;
    m_n20--;
    if (i != m_n20)
        Move(i, m_n20);
    return true;
}

// FUNCTION: MULTIPLAYER 0x100416e0
void CGSPlayerList::Purge()
{
    if (m_n20 > 0) {
        for (int i = 0; i < m_n20; i++) {
            ClientPlayer *p = Get(i);
            if (p)
                p->OnRemove();
            Clear(i);
        }
        m_n20 = 0;
    }
}

// FUNCTION: MULTIPLAYER 0x10041720
int CGSPlayerList::IndexOf(int id)
{
    int found = -1;
    for (int i = 0; i < m_n20; i++) {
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
    if (i >= m_n20)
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
    if (i >= m_n20)
        return 0;
    return Get(i);
}

// FUNCTION: MULTIPLAYER 0x100415d0
// ??_GCGSPlayerList
