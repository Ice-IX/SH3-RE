// GSSession.cpp - the game-service library's session record (Multiplayer.act, 0x10042330-0x10042a87, after
// GSTimerBase.cpp).  No __FILE__: the file name and every name are ours.  CGSSession (0x254 bytes, vftable
// 0x10054e10): the session data (a base at +4: id, name, host, address, counters, two player counts, flags,
// times, two texts, eight player slots of 0x21 bytes) with the record's start/end times and a bit stream for
// packing; Pack writes or reads the record (at least 0x1e9 bytes).  Declarations: GSSession.h.  No /GS
// (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSSession.h"
#include "../../../Stability/Stability.h"
// The session record's sizes and the lobby's session timeout (.rdata 0x10054e00-0x10054e0f, before the vftable;
// GameLobbyLan.cpp and GSRegistry.cpp read them).  The names and the place are ours; g_nGSSessionName is not read.
extern const int g_nGSSessionHead = 0xe1;               // 0x10054e00
extern const int g_nGSSessionName = 0x21;               // 0x10054e04
extern const int g_nGSSessionPlayers = 0x108;           // 0x10054e08
extern const unsigned int g_nGSSessionTimeout = 3000;   // 0x10054e0c

// FUNCTION: MULTIPLAYER 0x10042330
CGSSession::~CGSSession()
{
}

// FUNCTION: MULTIPLAYER 0x10042350
void CGSSession::Copy(CGSSession *from)
{
    if (!from || from == this)
        return;
    m_nId = from->m_nId;
    CopyName(m_Name, from->m_Name, sizeof(m_Name));
    CopyName(m_Addr, from->m_Addr, sizeof(m_Addr));
    CopyName(m_Host, from->m_Host, sizeof(m_Host));
    m_nPort = from->m_nPort;
    m_nPing = from->m_nPing;
    m_nMaxPlayers = from->m_nMaxPlayers;
    m_nMaxSpectators = from->m_nMaxSpectators;
    m_nCountA = from->m_nCountA;
    m_nCountB = from->m_nCountB;
    m_bPassword = from->m_bPassword;
    m_bLocked = from->m_bLocked;
    CopyName(m_Key, from->m_Key, sizeof(m_Key));
    m_nStart = from->m_nStart;
    m_nAge = from->m_nAge;
    m_nEnd = from->m_nEnd;
    m_nDeadline = from->m_nDeadline;
    m_nLeft = from->m_nLeft;
    m_bTimed = from->m_bTimed;
    CopyName(m_Game, from->m_Game, sizeof(m_Game));
    CopyName(m_Info, from->m_Info, sizeof(m_Info));
    m_nRevision = from->m_nRevision;
    m_nLastSeen = from->m_nLastSeen;
    m_bValid = from->m_bValid;
    memcpy(m_Players, from->m_Players, sizeof(m_Players));
}

// FUNCTION: MULTIPLAYER 0x10042480
int CGSSession::Pack(char *buf, int size, bool write)
{
    if (!buf)
        return -1;
    if (size < 0x1e9)
        return -2;
    m_Stream.Clear();
    if (write) {
        int n = m_nCountA + m_nCountB;
        if (n > GS_SESSION_PLAYERS)
            return -3;
        memset(buf, 0, size);
        m_Stream.SetWriteBuffer(buf, size);
        m_Stream.WriteString(m_Name, sizeof(m_Name));
        m_Stream.WriteString(m_Host, sizeof(m_Host));
        m_Stream.WriteShort(m_nPort);
        m_Stream.WriteInt(m_nRevision);
        m_Stream.WriteString(m_Addr, sizeof(m_Addr));
        m_Stream.WriteInt(m_nMaxPlayers);
        m_Stream.WriteInt(m_nMaxSpectators);
        m_Stream.WriteInt(m_nCountA);
        m_Stream.WriteInt(m_nCountB);
        m_Stream.WriteBool(m_bPassword);
        m_Stream.WriteBool(m_bLocked);
        m_Stream.WriteInt(GSTime() - m_nStart);
        m_Stream.WriteBool(m_nEnd != 0);
        m_Stream.WriteInt(GSTime() - m_nEnd);
        m_Stream.WriteString(m_Game, sizeof(m_Game));
        m_Stream.WriteString(m_Info, sizeof(m_Info));
        for (int i = 0; i < n; i++) {
            m_Stream.WriteString(m_Players[i].m_Name, sizeof(m_Players[i].m_Name));
            m_Stream.WriteBytes(m_Players[i].m_Data, sizeof(m_Players[i].m_Data));
            m_Stream.WriteBool(m_Players[i].m_bFlag);
        }
    } else {
        unsigned int t;
        bool timed;
        m_Stream.SetReadBuffer(buf, size);
        m_Stream.ReadString(m_Name, sizeof(m_Name));
        m_Stream.ReadString(m_Host, sizeof(m_Host));
        m_Stream.ReadShort(&m_nPort);
        m_Stream.ReadInt((unsigned int *)&m_nRevision);
        m_Stream.ReadString(m_Addr, sizeof(m_Addr));
        m_Stream.ReadInt((unsigned int *)&m_nMaxPlayers);
        m_Stream.ReadInt((unsigned int *)&m_nMaxSpectators);
        m_Stream.ReadInt((unsigned int *)&m_nCountA);
        m_Stream.ReadInt((unsigned int *)&m_nCountB);
        m_Stream.ReadBool(&m_bPassword);
        m_Stream.ReadBool(&m_bLocked);
        m_Stream.ReadInt(&t);
        m_nStart = GSTime() - t;
        m_Stream.ReadBool(&timed);
        m_Stream.ReadInt(&t);
        if (timed)
            m_nEnd = GSTime() - t;
        else
            m_nEnd = 0;
        m_Stream.ReadString(m_Game, sizeof(m_Game));
        m_Stream.ReadString(m_Info, sizeof(m_Info));
        int n = m_nCountA + m_nCountB;
        if (STAB_SEL((unsigned int)m_nCountA > GS_SESSION_PLAYERS || (unsigned int)m_nCountB > GS_SESSION_PLAYERS || n > GS_SESSION_PLAYERS, n > GS_SESSION_PLAYERS))    // MP-204: each count, not only their (wrapping) sum
            return -3;
        for (int i = 0; i < n; i++) {
            m_Stream.ReadString(m_Players[i].m_Name, sizeof(m_Players[i].m_Name));
            m_Stream.ReadBytes(m_Players[i].m_Data, sizeof(m_Players[i].m_Data));
            m_Stream.ReadBool(&m_Players[i].m_bFlag);
        }
    }
    return (m_nCountA + m_nCountB) * sizeof(SGSSessionPlayer) + 0xe1;
}

// FUNCTION: MULTIPLAYER 0x100427b0
void CGSSession::Clear()
{
    m_nId = 0;
    GSClearString(m_Name);
    GSClearString(m_Addr);
    GSClearString(m_Host);
    m_nPort = 0;
    m_nPing = 0;
    m_nMaxPlayers = 0;
    m_nMaxSpectators = 0;
    m_nCountA = 0;
    m_nCountB = 0;
    m_bPassword = false;
    m_bLocked = false;
    GSClearString(m_Key);
    m_nStart = 0;
    m_nAge = 0;
    m_nEnd = 0;
    m_nDeadline = 0;
    m_nLeft = 0;
    m_bTimed = false;
    GSClearString(m_Game);
    GSClearString(m_Info);
    m_nRevision = 0;
    m_nLastSeen = 0;
    m_bValid = true;
    memset(m_Players, 0, sizeof(m_Players));
    m_Stream.Clear();
}

// FUNCTION: MULTIPLAYER 0x10042860
int CGSSession::FindPlayer(const char *name)
{
    int r = -1;
    for (unsigned int i = 0; i < (unsigned int)(m_nCountA + m_nCountB); i++)
        if (!GSStrCmp(m_Players[i].m_Name, name)) {
            r = i;
            break;
        }
    return r;
}

// FUNCTION: MULTIPLAYER 0x100428c0
CGSSession::CGSSession()
{
    Clear();
}

// FUNCTION: MULTIPLAYER 0x10042910
bool CGSSession::AddPlayer(const char *name, void *data, bool flag)
{
    if (FindPlayer(name) != -1)
        return false;
    if ((unsigned int)(m_nCountA + m_nCountB) >= GS_SESSION_PLAYERS)
        return false;
    CopyName(m_Players[m_nCountA + m_nCountB].m_Name, name, sizeof(m_Players[0].m_Name));
    memcpy(m_Players[m_nCountA + m_nCountB].m_Data, data, sizeof(m_Players[0].m_Data));
    m_Players[m_nCountA + m_nCountB].m_bFlag = flag;
    if (flag)
        m_nCountB++;
    else
        m_nCountA++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100429b0
bool CGSSession::RemovePlayer(const char *name)
{
    int i = FindPlayer(name);
    if (i < 0)
        return false;
    if (m_Players[i].m_bFlag)
        m_nCountB--;
    else
        m_nCountA--;
    if ((unsigned int)i < (unsigned int)(m_nCountA + m_nCountB))
        m_Players[i] = m_Players[m_nCountA + m_nCountB];
    memset(&m_Players[m_nCountA + m_nCountB], 0, sizeof(SGSSessionPlayer));
    return true;
}

// FUNCTION: MULTIPLAYER 0x10042a40
bool CGSSession::SetPlayerData(const char *name, void *data)
{
    if (!data)
        return false;
    int i = FindPlayer(name);
    if (i == -1)
        return false;
    memcpy(m_Players[i].m_Data, data, sizeof(m_Players[i].m_Data));
    return true;
}

// FUNCTION: MULTIPLAYER 0x100428e0
// ??_GCGSSession
