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
// The game-service library's bit stream (FITTED view; ctor 0x10038360, the destructor is an empty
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

// A player ID as sent in the controllers' messages (0x20 bytes).
struct SPlayerId
{
    short m_nId;                // +0x00
    unsigned char m_nSlot;      // +0x02
    char  m_Name[0x11];         // +0x03
    int   m_n14;                // +0x14
    int   m_n18;                // +0x18
    int   m_n1C;                // +0x1C

    SPlayerId();
    void Reset();
    void Serialize(CMPStream *s);
};

// FUNCTION: MULTIPLAYER 0x1000a770
void SPlayerId::Reset()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_n14 = 0;
    m_n18 = 0;
    m_n1C = 0;
}

// FUNCTION: MULTIPLAYER 0x1000a790
SPlayerId::SPlayerId()
{
    m_nId = 0;
    m_nSlot = 0;
    m_Name[0] = 0;
    m_n14 = 0;
    m_n18 = 0;
    m_n1C = 0;
}

// Wire order: id (16 bit), slot (8 bit), three ints, the name (length-prefixed); big-endian.
// FUNCTION: MULTIPLAYER 0x1000a7b0
void SPlayerId::Serialize(CMPStream *s)
{
    s->SerializeShort(&m_nId);
    s->SerializeByte(&m_nSlot);
    s->SerializeInt(&m_n1C);
    s->SerializeInt(&m_n14);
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

// A session as the game-service lobby announces it.
struct SSessionInfo
{
    int   m_nId;                // +0x00
    char  m_Name[0x21];         // +0x04
    char  m_Game[0x10];         // +0x25
    char  m_Version[0x11];      // +0x35
    unsigned short m_nPort;     // +0x46
    int   m_nPing;              // +0x48
    int   m_nMaxPlayers;        // +0x4C
    int   m_nPlayers;           // +0x50
    int   m_nFlags;             // +0x54
    int   m_nMode;              // +0x58
    unsigned char m_bLocked;    // +0x5C
    unsigned char m_bStarted;   // +0x5D
    char  _pad5E[0x0B];
    char  m_Info[0x21];         // +0x69
    char  m_Address[0x80];      // +0x8A
};

// A session of the lobby list (0x178 bytes).
class CSession
{
public:
    int  m_nId;                 // +0x00
    char m_Name[0x21];          // +0x04
    char m_Game[0x10];          // +0x25
    char m_Version[0x81];       // +0x35
    char m_Address[0x80];       // +0xB6
    char m_Info[0x22];          // +0x136
    int  m_nPort;               // +0x158
    int  m_nPing;               // +0x15C
    int  m_bStarted;            // +0x160
    int  m_bLocked;             // +0x164
    int  m_nFlags;              // +0x168
    int  m_nMaxPlayers;         // +0x16C
    int  m_nMode;               // +0x170
    int  m_nPlayers;            // +0x174

    CSession();
    short Set(SSessionInfo *info);
};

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

// The session text of a server, packed into the game-service session data (0x1c0 bytes).  The host
// packs a title and a text (each as length+1 byte and the characters, 128 bytes in all) and the
// library distributes the packed block to every client (CClient::UpdateSession / OnReceive_SessionInfo).
class CSessionDesc
{
public:
    int  m_n[8];                // +0x00
    char m_b20;                 // +0x20
    char m_Packed[0x80];        // +0x21
    char m_Text[0x80];          // +0xA1
    char m_Title[0x80];         // +0x121
    char _pad1A1[3];
    int  m_n1A4[7];             // +0x1A4

    CSessionDesc();
    void Clear();
    void Pack();
    void Unpack();
};

// FUNCTION: MULTIPLAYER 0x1000a9a0
void CSessionDesc::Clear()
{
    memset(this, 0, 0x21);                  // m_n and m_b20 in one inline memset (FITTED form; item 17)
    memset(m_Packed, 0, sizeof(m_Packed));
    memset(m_Text, 0, sizeof(m_Text));
    memset(m_Title, 0, sizeof(m_Title));
    m_n1A4[0] = 0;
    m_n1A4[1] = 0;
    m_n1A4[2] = 0;
    m_n1A4[3] = 0;
    m_n1A4[4] = 0;
    m_n1A4[5] = 0;
    m_n1A4[6] = 0;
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
