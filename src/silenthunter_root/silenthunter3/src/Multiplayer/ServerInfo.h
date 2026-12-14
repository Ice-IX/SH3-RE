// ServerInfo.h - the server parameters of IMaster::CreateServer (reconstruction; the original header
// is not attested; the names are ours).  The ctor and the empty destructor are defined in SessionInfo.cpp;
// Master.cpp makes them (IMaster::NewSessionInfo) and the session page fills them (PageNetSession.cpp).
#ifndef MULTIPLAYER_SERVERINFO_H
#define MULTIPLAYER_SERVERINFO_H

// The server parameters (0xf0 bytes).  The member names are reconstructions: the session page fills
// them crosswise (e.g. "version" gets the session name and "name" the version string "SH3PC1.4";
// PageNetSession.cpp Request4).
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

    SServerInfo();                                          // 0x1000a850
    ~SServerInfo();                                         // empty (0x100085e0)
};

#endif
