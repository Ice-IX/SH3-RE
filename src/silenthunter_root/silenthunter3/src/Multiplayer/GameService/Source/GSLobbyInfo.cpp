// GSLobbyInfo.cpp - a 0x1d8-byte record of the game-service library (Multiplayer.act, 0x100442a0-0x10044398,
// between GSLobbyMsgs.cpp and GSLink.cpp; vftable 0x10054f68).  No __FILE__: the file name and every name are
// ours.  A CGSItemBase (GSItem.h) with a session's texts, counters and flags and eight player entries (id,
// flag, name).  Its vector deleting destructor 0x10046170 is the strong ??_E of GSService.cpp's array new (this
// object's ??_E is a weak alias of its ??_G).  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"

#include "GSLobbyInfo.h"

// FUNCTION: MULTIPLAYER 0x100442a0
CGSLobbyInfo::~CGSLobbyInfo()
{
}

// FUNCTION: MULTIPLAYER 0x100442b0
void CGSLobbyInfo::Clear()
{
    m_n1C = 0;
    m_nId = 0;
    SetName("");
    GSClearString(m_Host);
    m_b30 = false;
    GSClearString(m_Addr);
    m_nPort = 0;
    m_n44 = 0;
    m_b48 = false;
    m_b49 = false;
    m_n4A = 0;
    m_nMaxPlayers = 0;
    m_nMaxSpectators = 0;
    m_n54 = 0;
    m_n58 = 0;
    GSClearString(m_Key);
    m_bLocked = false;
    m_bPassword = false;
    m_nStart = 0;
    m_nEnd = 0;
    GSClearString(m_Game);
    GSClearString(m_Info);
    GSClearString(m_Pass);
    m_n12C = 0;
    m_n130 = 0;
    for (int i = 0; i < 8; i++) {
        m_Entries[i].m_nId = 0;
        m_Entries[i].m_bFlag = false;
        GSClearString(m_Entries[i].m_Name);
    }
    m_n1D4 = 0;
}

// FUNCTION: MULTIPLAYER 0x10044380
CGSLobbyInfo::CGSLobbyInfo()
{
    Clear();
}
