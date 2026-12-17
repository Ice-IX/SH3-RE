// PlayerId.h - a player ID of the multiplayer controllers (reconstruction; the original header is not
// attested; the names are ours).  The members are defined in SessionInfo.cpp (the ctor / Reset /
// Serialize); the empty destructor is IcfFolds.cpp's (folded into 0x100085e0 by the original's link).
// Client.cpp keeps the player list in them.
#ifndef MULTIPLAYER_PLAYERID_H
#define MULTIPLAYER_PLAYERID_H

class CMPStream;

// A player ID as sent in the controllers' messages (0x20 bytes).
struct SPlayerId
{
    unsigned short m_nId;       // +0x00 the library's player id
    unsigned char m_nSlot;      // +0x02 index in the start-of-game player list (set by StartGame)
    char  m_Name[0x11];         // +0x03 player name
    int   m_nPing;              // +0x14 as reported by the library
    int   m_unused_18;          // +0x18 cleared and serialized only
    int   m_bMaster;            // +0x1C this player hosts the session

    SPlayerId();                                            // 0x1000a790
    ~SPlayerId();                                           // empty (0x100085e0)
    void Reset();                                           // 0x1000a770
    void Serialize(CMPStream *s);                           // 0x1000a7b0
};

#endif
