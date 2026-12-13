// GSSettings.h - the game-service library's typed settings base CGSSettings and the lobby's settings
// CGSLobbySettings (GSLobbySettings.cpp, 0x10038550-0x10038657; vftable 0x10051600, base vftable 0x100515f8).
// The link's settings (GSLink.h, type 0xc3b6) derive from the base too.  ours: the header and every name in it.
#ifndef GSSETTINGS_H
#define GSSETTINGS_H

#define GS_SETTINGS_BASE    0xc3b4
#define GS_SETTINGS_LOBBY   0xc3b9

class CGSSettings
{
public:
    CGSSettings() {}           // FITTED: in-class (an implicit one has no IL position and defers the derived constructors)
    virtual int GetType();
    virtual ~CGSSettings() {}
};

// The lobby's settings: a mode (1 = LAN, 2 = a server address with the port 0x496d = 18797) and the address.
class CGSLobbySettings : public CGSSettings
{
public:
    int            m_nType;         // +0x04
    char           m_Addr[0x81];    // +0x08
    unsigned short m_nPort;         // +0x8A

    CGSLobbySettings();                         // 0x10038620
    virtual int GetType();
    virtual ~CGSLobbySettings();                // 0x10038650
    void Copy(CGSLobbySettings *from);          // 0x10038560
    void Set(int type, const char *addr);       // 0x100385a0
};

#endif
