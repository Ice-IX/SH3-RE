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
// The game-service library's bit stream (our view; ctor 0x10038360, the destructor is an empty
// out-of-line function, ICF-folded to 0x100085e0).
class CGSBitStream
{
public:
    CGSBitStream();
    ~CGSBitStream();
    void SetWriteBuffer(char *buf, int size);               // 0x10038200
    void SetReadBuffer(char *buf, int size);                // 0x100381e0
    bool WriteByte(unsigned char v);                        // 0x100383b0
    bool WriteString(char *s, int size);                    // 0x10038220 (P12: was WriteBytes, 0x10038270)
    bool ReadByte(unsigned char *v);                        // 0x100384a0
    bool ReadString(char *s, int size);                     // 0x100382c0 (P12: was ReadBytes, 0x10038310)
    char m_Data[0x10];
};

#include "PlayerId.h"      // SPlayerId

// FUNCTION: MULTIPLAYER 0x1000a770
void SPlayerId::Reset()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_nPing = 0;
    m_n18 = 0;
    m_bMaster = 0;
}

// FUNCTION: MULTIPLAYER 0x1000a790
SPlayerId::SPlayerId()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_nPing = 0;
    m_n18 = 0;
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
    s->SerializeInt(&m_n18);
    STAB_DO(if (!s->writing && s->Check(1) && s->buffer[s->pos] >= sizeof m_Name) s->error = true) s->SerializeString(m_Name);    // MP-103: a name longer than m_Name[0x11] fails the stream
}

// The server parameters (0xf0 bytes; IMaster::CreateServer, IMaster::NewSessionInfo).  The member
// names are reconstructions: the session page fills them crosswise (e.g. "version" gets the
// session name and "name" the version string "SH3PC1.4"; PageNetSession.cpp Request4).
struct SServerInfo
{
    char name[0x21];            // +0x00
    char game[0x10];            // +0x21
    char version[0x21];         // +0x31
    char password[0x80];        // +0x52
    char info[0x12];            // +0xD2
    int  port;                  // +0xE4
    int  maxPlayers;            // +0xE8
    int  flags;                 // +0xEC

    SServerInfo();
    ~SServerInfo();
};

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

// FITTED: an empty destructor (Master's DeleteSessionInfo calls it: 0x100085e0, the ICF survivor of the empty
// members).
SServerInfo::~SServerInfo()
{
}

#include "Session.h"       // SSessionInfo, CSession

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
short CSession::Set(SSessionInfo *info)
{
    m_nId = info->m_nId;
    strcpy(m_Name, info->m_Name);
    strcpy(m_Version, info->m_Version);
    strcpy(m_Address, info->m_Address);
    strcpy(m_Game, info->m_Game);
    strcpy(m_Info, info->m_Info);
    m_nPort = info->m_nPort;
    m_nPing = info->m_nPing;
    m_bStarted = info->m_bStarted;
    m_bLocked = info->m_bLocked;
    m_nFlags = info->m_nFlags;
    m_nMaxPlayers = info->m_nMaxPlayers;
    m_nMode = info->m_nMode;
    m_nPlayers = info->m_nPlayers;
    return 0;
}

#include "SessionDesc.h"   // CSessionDesc

// FUNCTION: MULTIPLAYER 0x1000a9a0
void CSessionDesc::Clear()
{
    memset(m_Name, 0, sizeof(m_Name));      // (one inline memset of 0x21 bytes; item 17)
    memset(m_Packed, 0, sizeof(m_Packed));
    memset(m_Text, 0, sizeof(m_Text));
    memset(m_Title, 0, sizeof(m_Title));
    m_n1A4 = 0;
    m_n1A8 = 0;
    m_n1AC = 0;
    m_n1B0 = 0;
    m_n1B4 = 0;
    m_nState = 0;
    m_n1BC = 0;
}

// FUNCTION: MULTIPLAYER 0x1000aa10
void CSessionDesc::Pack()
{
    memset(m_Packed, 0, sizeof(m_Packed));
    CGSBitStream bs;
    bs.SetWriteBuffer(m_Packed, sizeof(m_Packed));
    unsigned char n = strlen(m_Title);
    if (bs.WriteByte(n + 1) && bs.WriteString(m_Title, n)) {
        unsigned char m = strlen(m_Text);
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
