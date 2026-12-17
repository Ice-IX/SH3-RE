// SessionInfo.cpp - the session descriptions of the multiplayer controllers (Multiplayer.act,
// 0x1000a770-0x1000abf0; no __FILE__ string: the file name and the type names are reconstructions,
// "Error while packing session info!" / "Error while unpacking the session info!" are attested).
// A player ID sent in messages, the server parameters (SServerInfo, made by IMaster::NewSessionInfo),
// a session of the lobby list (CSession) and the session text packed into a bit stream of the
// game-service library (CSessionDesc).  No /GS (docs/multiplayer.md).
#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "../Stability/Stability.h"
#include "GameService/Source/GSBitStream.h"   // CGSBitStream, the game-service library's message stream

#include "PlayerId.h"      // SPlayerId

// FUNCTION: MULTIPLAYER 0x1000a770
void SPlayerId::Reset()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_nPing = 0;
    m_unused_18 = 0;
    m_bMaster = 0;
}

// FUNCTION: MULTIPLAYER 0x1000a790
SPlayerId::SPlayerId()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_nPing = 0;
    m_unused_18 = 0;
    m_bMaster = 0;
}

// Wire order: id (16 bit), slot (8 bit), three ints (master, ping, +0x18), the name (length-prefixed); big-endian.
// FUNCTION: MULTIPLAYER 0x1000a7b0
void SPlayerId::Serialize(CMPStream *s)
{
    s->SerializeShort((short *)&m_nId);
    s->SerializeByte(&m_nSlot);
    s->SerializeInt(&m_bMaster);
    s->SerializeInt(&m_nPing);
    s->SerializeInt(&m_unused_18);
    STAB_DO(if (!s->writing && s->Check(1) && s->buffer[s->pos] >= sizeof m_Name) s->error = true) s->SerializeString(m_Name);    // MP-103: a name longer than m_Name[0x11] fails the stream
}

#include "ServerInfo.h"    // SServerInfo

// FUNCTION: MULTIPLAYER 0x1000a850
SServerInfo::SServerInfo()
{
    name[0] = 0;
    game[0] = 0;
    version[0] = 0;
    password[0] = 0;
    info[0] = 0;
    maxPlayers = 0;
    flags = 0;
    port = 0;
}

// An empty destructor (Master's DeleteSessionInfo calls it: 0x100085e0, the ICF survivor of the empty
// members).
SServerInfo::~SServerInfo()
{
}

#include "Session.h"       // CSession
#include "GameService/Source/GSSession.h"   // SGSSessionInfo

// FUNCTION: MULTIPLAYER 0x1000a880
CSession::CSession()
{
    m_nId = 0;
    m_Name[0] = 0;
    m_Version[0] = 0;
    m_Address[0] = 0;
    m_Game[0] = 0;
    m_Info[0] = 0;
    m_nPort = 0;
    m_nPing = 0;
    m_bStarted = 0;
    m_bLocked = 0;
    m_nFlags = 0;
    m_nMaxPlayers = 0;
    m_nMode = 0;
    m_nPlayers = 0;
}

// FUNCTION: MULTIPLAYER 0x1000a8d0
// (the plug-in's names, crosswise to the library's: see the class)
short CSession::Set(SGSSessionInfo *info)
{
    m_nId = info->m_nId;
    strcpy(m_Name, info->m_Name);
    strcpy(m_Version, info->m_Host);
    strcpy(m_Address, info->m_Info);
    strcpy(m_Game, info->m_Addr);
    strcpy(m_Info, info->m_Game);
    m_nPort = info->m_nPort;
    m_nPing = info->m_nPing;
    m_bStarted = info->m_bLocked;
    m_bLocked = info->m_bPassword;
    m_nFlags = info->m_nCountA;
    m_nMaxPlayers = info->m_nMaxPlayers;
    m_nMode = info->m_nCountB;
    m_nPlayers = info->m_nMaxSpectators;
    return 0;
}

#include "SessionDesc.h"   // CSessionDesc

// FUNCTION: MULTIPLAYER 0x1000a9a0
void CSessionDesc::Clear()
{
    memset(m_Name, 0, sizeof(m_Name));
    memset(m_Packed, 0, sizeof(m_Packed));
    memset(m_Text, 0, sizeof(m_Text));
    memset(m_Title, 0, sizeof(m_Title));
    m_unused_1a4 = 0;
    m_nMaxPlayers = 0;
    m_nMaxSpectators = 0;
    m_bP2P = 0;
    m_unused_1b4 = 0;
    m_nState = 0;
    m_nStartTime = 0;
}

// FUNCTION: MULTIPLAYER 0x1000aa10
void CSessionDesc::Pack()
{
    memset(m_Packed, 0, sizeof(m_Packed));
    CGSBitStream bs;
    bs.SetWriteBuffer(m_Packed, sizeof(m_Packed));
    unsigned char n = (unsigned char)strlen(m_Title);
    if (bs.WriteByte(n + 1) && bs.WriteString(m_Title, n)) {
        unsigned char m = (unsigned char)strlen(m_Text);
        if (bs.WriteByte(m + 1) && bs.WriteString(m_Text, m))
            return;
    }
    strcpy(m_Text, "Error while packing session info!");
    strcpy(m_Title, "Error while packing session info!");
}

// FUNCTION: MULTIPLAYER 0x1000ab00
void CSessionDesc::Unpack()
{
    memset(m_Text, 0, sizeof(m_Text));
    memset(m_Title, 0, sizeof(m_Title));
    CGSBitStream bs;
    bs.SetReadBuffer(m_Packed, sizeof(m_Packed));
    unsigned char n;
    if (bs.ReadByte(&n) && n) {
        n--;
        if (bs.ReadString(m_Title, n) && bs.ReadByte(&n) && n) {
            n--;
            if (bs.ReadString(m_Text, n))
                return;
        }
    }
    strcpy(m_Text, "Error while unpacking the session info!");
    strcpy(m_Title, "Error while unpacking the session info!");
}

// FUNCTION: MULTIPLAYER 0x1000abe0
CSessionDesc::CSessionDesc()
{
    Clear();
}
