// ClientPlayer.cpp - a player of the client's list (Multiplayer.act, 0x100418c0-0x10041ae8, vftable 0x10054d80;
// the array of ClientPlayerList.cpp).  An item (GSItem.cpp) with two timers and the state of a running transfer.
// No __FILE__: the file name and every member name are ours (GSItem.h); the class name is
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
    m_bReady = from->m_bReady;
    m_AddrA.Copy(&from->m_AddrA);
    m_AddrB.Copy(&from->m_AddrB);
    m_bAddrA = from->m_bAddrA;
    m_bAddrB = from->m_bAddrB;
    m_nUdp = from->m_nUdp;
    m_unused_80 = from->m_unused_80;
    m_nPing = from->m_nPing;
    m_nPings = from->m_nPings;
    m_nPingsSent = from->m_nPingsSent;
    m_bTest = from->m_bTest;
    m_nTestStart = from->m_nTestStart;
    m_nTestEnd = from->m_nTestEnd;
    m_nTestRate = from->m_nTestRate;
    m_nTestSize = from->m_nTestSize;
    m_nTestRecv = from->m_nTestRecv;
    m_nTestSent = from->m_nTestSent;
    m_nTestDelay = from->m_nTestDelay;
}

// FUNCTION: MULTIPLAYER 0x100419d0
bool ClientPlayer::Begin(int a, int b, int start, int size)
{
    if (m_bTest)
        return false;
    m_bTest = true;
    m_nTestStart = size;
    m_nTestEnd = start + size;
    m_nTestRate = a;
    m_nTestSize = b;
    m_nTestRecv = 0;
    m_nTestSent = 0;
    m_nTestDelay = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10041a30
void ClientPlayer::Reset()
{
    m_nId = 0;
    SetName("");
    m_nMark = 0;
    m_bReady = false;
    m_AddrA.Reset();
    m_AddrB.Reset();
    m_bAddrA = false;
    m_bAddrB = false;
    m_nUdp = 0;
    m_unused_80 = 0;
    m_nPings = 0;
    m_nPingsSent = 0;
    m_bTest = false;
    m_nTestStart = 0;
    m_nTestEnd = 0;
    m_nTestRate = 0;
    m_nTestSize = 0;
    m_nTestRecv = 0;
    m_nTestSent = 0;
    m_nTestDelay = 0;
    m_nPing = -1;
}

// FUNCTION: MULTIPLAYER 0x10041ac0
ClientPlayer::ClientPlayer()
{
    Reset();
}
