// ClientPlayer.cpp - a player of the client's list (Multiplayer.act, 0x100418c0-0x10041ae8, vftable 0x10054d80;
// the array of ClientPlayerList.cpp).  An item (GSItem.cpp) with two timers and the state of a running transfer.
// No __FILE__: the file name and every member name are FITTED (GSItem.h); the class name is
// ClientPlayerList.cpp's.  Its `??_E` is ClientPlayerList.cpp's COMDAT copy (0x10040820).  No /GS
// (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"

// FUNCTION: MULTIPLAYER 0x100418c0
ClientPlayer::~ClientPlayer()
{
}

// FUNCTION: MULTIPLAYER 0x100418f0
void ClientPlayer::Copy(ClientPlayer *from)
{
    CGSItemBase::Copy(from);
    m_b1C = from->m_b1C;
    m_TimerA.Copy(&from->m_TimerA);
    m_TimerB.Copy(&from->m_TimerB);
    m_b78 = from->m_b78;
    m_b79 = from->m_b79;
    m_n7C = from->m_n7C;
    m_n80 = from->m_n80;
    m_n84 = from->m_n84;
    m_n88 = from->m_n88;
    m_n8C = from->m_n8C;
    m_b90 = from->m_b90;
    m_n94 = from->m_n94;
    m_n98 = from->m_n98;
    m_n9C = from->m_n9C;
    m_nA0 = from->m_nA0;
    m_nA4 = from->m_nA4;
    m_nA8 = from->m_nA8;
    m_nAC = from->m_nAC;
}

// FUNCTION: MULTIPLAYER 0x100419d0
bool ClientPlayer::Begin(int a, int b, int start, int size)
{
    if (m_b90)
        return false;
    m_b90 = true;
    m_n94 = size;
    m_n98 = start + size;
    m_n9C = a;
    m_nA0 = b;
    m_nA4 = 0;
    m_nA8 = 0;
    m_nAC = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041a30
void ClientPlayer::Reset()
{
    m_n4 = 0;
    SetName("");
    m_n8 = 0;
    m_b1C = false;
    m_TimerA.Reset();
    m_TimerB.Reset();
    m_b78 = false;
    m_b79 = false;
    m_n7C = 0;
    m_n80 = 0;
    m_n88 = 0;
    m_n8C = 0;
    m_b90 = false;
    m_n94 = 0;
    m_n98 = 0;
    m_n9C = 0;
    m_nA0 = 0;
    m_nA4 = 0;
    m_nA8 = 0;
    m_nAC = 0;
    m_n84 = -1;
}

// FUNCTION: MULTIPLAYER 0x10041ac0
ClientPlayer::ClientPlayer()
{
    Reset();
}
