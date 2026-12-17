// SessionDesc.h - the session description of a client (reconstruction; the original header is not attested).
// The names are ours.  The members are defined in SessionInfo.cpp (Clear / Pack / Unpack / the ctor); the empty
// destructor is IcfFolds.cpp's (folded into 0x100085e0 by the original's link).  Client.cpp holds one
// (CClient::m_Session).
#ifndef MULTIPLAYER_SESSIONDESC_H
#define MULTIPLAYER_SESSIONDESC_H

// The session text of a server, packed into the game-service session data (0x1c0 bytes).  The host
// packs a title and a text (each as length+1 byte and the characters, 128 bytes in all) and the
// library distributes the packed block to every client (CClient::UpdateSession / OnReceive_SessionInfo).
class CSessionDesc
{
public:
    char m_Name[0x21];          // +0x00  the session's name (CClient::JoinSession)
    char m_Packed[0x80];        // +0x21  the packed title and text (the game-service session data)
    char m_Text[0x80];          // +0xA1
    char m_Title[0x80];         // +0x121
    char _pad1A1[3];
    int  m_unused_1a4;                // +0x1A4
    int  m_nMaxPlayers;         // +0x1A8 CClient::OnRegister: the server's PackRegister2 sends its queue's m_nMaxPlayers,
    int  m_nMaxSpectators;      // +0x1AC m_nMaxSpectators
    int  m_bP2P;                // +0x1B0 and m_bP2P (the register message's last bool)
    int  m_unused_1b4;                // +0x1B4
    int  m_nState;              // +0x1B8
    int  m_nStartTime;          // +0x1BC the start message's time (SStartInfo::m_nTime)

    CSessionDesc();                                         // 0x1000abe0
    ~CSessionDesc();                                        // empty (0x100085e0)
    void Clear();                                           // 0x1000a9a0
    void Pack();                                            // 0x1000aa10
    void Unpack();                                          // 0x1000ab00
};

#endif
