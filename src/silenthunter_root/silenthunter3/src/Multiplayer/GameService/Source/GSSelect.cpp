// GSSelect.cpp - the game-service library's select() set (Multiplayer.act, 0x10045aa0-0x10045c40,
// vftable 0x10055140; the object after ServerPlayer.cpp).  No __FILE__: the file name and every name
// are FITTED.  Three socket sets (read, write, error) of 255 entries each, filled with the winsock
// FD_SET macro (its FD_SETSIZE 64 check), and the highest descriptor.  No /GS (docs/multiplayer.md).
#include <winsock2.h>
#include "GameService.h"

// The sockets are GSSocket.cpp's (GSSocket.h, through GameService.h; the set reads the descriptor at +8).






timeval g_GSSelectTimeout;          // 0x1006d060 (.bss after ServerPlayer.cpp's packet; FITTED: defined here)

#include "GSSelect.h"     // SGSFdSet, CGSSelect

// FUNCTION: MULTIPLAYER 0x10045aa0
CGSSelect::CGSSelect()
{
    m_nMax = 0;
}

// FUNCTION: MULTIPLAYER 0x10045ac0
CGSSelect::~CGSSelect()
{
}

// FUNCTION: MULTIPLAYER 0x10045ad0
void CGSSelect::Clear()
{
    m_nMax = 0;
    FD_ZERO((fd_set *)&m_Read);
    FD_ZERO((fd_set *)&m_Write);
    FD_ZERO((fd_set *)&m_Error);
}

// FUNCTION: MULTIPLAYER 0x10045af0
void CGSSelect::Add(CGSSocket *s, unsigned char sets)
{
    SOCKET h = s->m_hSocket;
    if (h > m_nMax)
        m_nMax = h;
    if (sets & 1)
        FD_SET(h, (fd_set *)&m_Read);
    if (sets & 2)
        FD_SET(h, (fd_set *)&m_Write);
    if (sets & 4)
        FD_SET(h, (fd_set *)&m_Error);
}

// FUNCTION: MULTIPLAYER 0x10045bd0
bool CGSSelect::Select()
{
    return select(m_nMax + 1, (fd_set *)&m_Read, (fd_set *)&m_Write, (fd_set *)&m_Error, &g_GSSelectTimeout) != -1 ? true : false;
}

// FUNCTION: MULTIPLAYER 0x10045c00
bool CGSSelect::IsReadable(CGSSocket *s)
{
    return FD_ISSET(s->m_hSocket, (fd_set *)&m_Read) ? true : false;
}

// FUNCTION: MULTIPLAYER 0x10045c20
// ??_GCGSSelect (the destructor is inlined: the library is built with /O2 alone, i.e. /Ob2; tenth pass)
