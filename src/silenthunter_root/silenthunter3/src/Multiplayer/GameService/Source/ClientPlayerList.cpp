#include "ClientPlayerList.h"
// FUNCTION: MULTIPLAYER 0x10040650
ClientPlayerList::ClientPlayerList()
{
    m_pPlayers = 0;
}
// FUNCTION: MULTIPLAYER 0x10040730
ClientPlayer *ClientPlayerList::Find(int id)
{
    if (!m_pPlayers) return 0;
    return CGSPlayerList::Find(id);
}
// FUNCTION: MULTIPLAYER 0x10040750
ClientPlayer *ClientPlayerList::GetChecked(int i)
{
    if (!m_pPlayers) return 0;
    return CGSPlayerList::GetChecked(i);
}

// FUNCTION: MULTIPLAYER 0x10040770
ClientPlayerList::~ClientPlayerList()
{
    if (m_pPlayers)
        delete[] m_pPlayers;
}
// FUNCTION: MULTIPLAYER 0x100407b0
bool ClientPlayerList::Create(int count)
{
    if (m_pPlayers) return false;
    m_pPlayers = new(__FILE__, __LINE__) ClientPlayer[count];
    return m_pPlayers ? true : false;
}

// FUNCTION: MULTIPLAYER 0x100408a0
bool ClientPlayerList::Destroy()
{
    if (!m_pPlayers)
        return false;
    delete[] m_pPlayers;
    m_pPlayers = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100408e0
ClientPlayer *ClientPlayerList::AddNext()
{
    if (!m_pPlayers)
        return 0;
    if (m_n20 >= m_n1C)
        return 0;
    return Add(&m_pPlayers[m_n20]);
}

// FUNCTION: MULTIPLAYER 0x10040670
// ClientPlayerList::Set (in the class)

// FUNCTION: MULTIPLAYER 0x100406a0
// ClientPlayerList::Clear (in the class)

// FUNCTION: MULTIPLAYER 0x100406d0
// ClientPlayerList::Get (in the class; ICF-folded with GetAt)

// FUNCTION: MULTIPLAYER 0x100406f0
// ClientPlayerList::Move (in the class)

// FUNCTION: MULTIPLAYER 0x10040820
// ??_EClientPlayer (the vector deleting destructor of the list's players: this object is linked
// before ClientPlayer's, so its COMDAT copy is the one kept)

// FUNCTION: MULTIPLAYER 0x10040910
// ??_GClientPlayerList

// ClientPlayerList.cpp - the client's list of the session's players (game-service library,
// Multiplayer.act, 0x10040650-0x10040960; the first reference to its __FILE__ string is the array new
// on line 30, 0x100407b0).  Reconstruction: only the file name is attested; the class and member names
// are FITTED (ClientPlayerList.h), and so is the compact layout of the first lines (it keeps line 30).
// No /GS (docs/multiplayer.md).
