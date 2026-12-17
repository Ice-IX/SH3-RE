// GSItem.cpp - the game-service library's item base (Multiplayer.act, 0x10041af0-0x10041bdb, vftable
// 0x10054d88): an id, a key and a 16-byte name.  The base of the client's players, the tasks and services
// (GSService.cpp) and GameServer.cpp's list items.  No __FILE__: the file name and every name are ours
// (GSItem.h).  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"

// FUNCTION: MULTIPLAYER 0x10041af0
CGSItemBase::CGSItemBase()
{
    m_nId = 0;
    m_nMark = 0;
    GSClearString(m_Name);
}

// FUNCTION: MULTIPLAYER 0x10041b20
CGSItemBase::~CGSItemBase()
{
}

// FUNCTION: MULTIPLAYER 0x10041b30
void CGSItemBase::Copy(CGSItemBase *from)
{
    m_nId = from->m_nId;
    m_nMark = from->m_nMark;
    CopyName(m_Name, from->m_Name, 0x10);
}

// FUNCTION: MULTIPLAYER 0x10041b60
void CGSItemBase::SetName(const char *name)
{
    CopyName(m_Name, name, 0x10);
}

// FUNCTION: MULTIPLAYER 0x10041b80
bool CGSItemBase::Match(const char *name)
{
    return GSStrCmp(m_Name, name) ? false : true;
}

// FUNCTION: MULTIPLAYER 0x10041bc0
void CGSItemBase::Clear()
{
    m_nId = 0;
    m_nMark = 0;
    CopyName(m_Name, "", 0x10);
}

// FUNCTION: MULTIPLAYER 0x10041ba0
// ??_GCGSItemBase
