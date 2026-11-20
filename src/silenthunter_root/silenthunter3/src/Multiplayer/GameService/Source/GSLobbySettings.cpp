// GSLobbySettings.cpp - the lobby's settings record (Multiplayer.act, 0x10038550-0x10038657, between
// GSBitStream.cpp and GameLobbyLan.cpp; vftable 0x10051600, base vftable 0x100515f8).  A typed settings base
// (only a vptr; GetType: 0xc3b4; the lobbies' Configure accepts type 0xc3b9 only, e.g. 0x10042165; the service
// settings 0x100443a0- (type 0xc3b6) derive from it too) and the lobby's
// settings: a mode (1 = LAN, 2 = a server address with the port 0x496d = 18797) and the address.  Lobby.cpp
// (CLobby::Init) makes one on the stack.  No __FILE__: the file name and every name are FITTED.  The derived
// deleting destructor is ICF-folded with the base's (0x10038600).  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"

#define GS_SETTINGS_BASE    0xc3b4
#define GS_SETTINGS_LOBBY   0xc3b9

class CGSSettings
{
public:
    virtual int GetType();
    virtual ~CGSSettings() {}
};

class CGSLobbySettings : public CGSSettings
{
public:
    int            m_nType;         // +0x04
    char           m_Addr[0x81];    // +0x08
    unsigned short m_nPort;         // +0x8A

    CGSLobbySettings();
    virtual int GetType();
    virtual ~CGSLobbySettings();
    void Copy(CGSLobbySettings *from);
    void Set(int type, const char *addr);
};

// FUNCTION: MULTIPLAYER 0x10038550
int CGSLobbySettings::GetType()
{
    return GS_SETTINGS_LOBBY;
}

// FUNCTION: MULTIPLAYER 0x10038560
void CGSLobbySettings::Copy(CGSLobbySettings *from)
{
    if (!from)
        return;
    m_nType = from->m_nType;
    m_nPort = from->m_nPort;
    CopyName(m_Addr, from->m_Addr, sizeof(m_Addr));
}

// FUNCTION: MULTIPLAYER 0x100385a0
void CGSLobbySettings::Set(int type, const char *addr)
{
    m_nType = type;
    switch (type) {
    case 1:
        GSClearString(m_Addr);
        m_nPort = 0;
        break;
    case 2:
        CopyName(m_Addr, addr, sizeof(m_Addr));
        m_nPort = 0x496d;
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x100385f0
int CGSSettings::GetType()
{
    return GS_SETTINGS_BASE;
}

// FUNCTION: MULTIPLAYER 0x10038620
CGSLobbySettings::CGSLobbySettings()
{
    m_nType = 0;
    m_nPort = 0;
    GSClearString(m_Addr);
}

// FUNCTION: MULTIPLAYER 0x10038650
CGSLobbySettings::~CGSLobbySettings()
{
}

// FUNCTION: MULTIPLAYER 0x10038600
// ??_GCGSSettings
