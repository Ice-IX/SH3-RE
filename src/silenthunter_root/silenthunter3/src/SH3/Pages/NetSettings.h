// NetSettings.h -- the multiplayer settings of the game (CGame::m_net, +0x10c) and the
// helpers the net pages share: network error texts, the multiplayer event listener and the
// MessageNet stream helpers first instantiated in Game.cpp (0x4093c0-0x40975f, Game.obj's tail).
// Names are reconstructed.  Part of sh3.exe (the multiplayer front end; the session itself runs in
// Multiplayer.act, reached through its master IMaster: MPMaster.h).
#pragma once

#include <string.h>
#include "../../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#include "../MPMaster.h"

class MenuItem;

// The session's records and interfaces, Multiplayer.act's: the page (IPage.h: CPageRecord, SPagePlayer, SPageEntry,
// IPageCallback), the ubi.com lobby (IRemoteLobby.h: SRemoteSession, CGSConnectInfo, SUbiAccount) and the replay
// converter (IReplayConverter.h).
#include "../../Multiplayer/IPage.h"
#include "../../Multiplayer/IRemoteLobby.h"
#include "../../Multiplayer/IReplayConverter.h"

// The MessageNet stream helpers (CNetStream): NetStream.h.  The copies in sh3.exe at
// 0x409430-0x409760 come from Game.cpp (callees of the two Serialize virtuals below, which Game.cpp
// defines inline: it emits both vftables).
#include "NetStream.h"

// A text sent between the players (CNetSettings +0x15c; vtable 0x51e318, emitted in Game.cpp).
// The host fills it with the briefing of the chosen mission (PageNetGameSettings /
// PageNetMissionSettings) and sends it as session settings message type 4 (PageNetSession.cpp).
class CNetText {
public:
    CNetText()
    {
        m_missionIdx = 0;
        m_text[0] = 0;
        m_unused_3f0 = false;
    }
    virtual bool Serialize(CNetStream* s);          // 0x4093c0 (inline in Game.cpp)

    int m_missionIdx;           // +0x04  index of the mission selected in the host's mission list
    char m_text[1000];          // +0x08  briefing text (copied with strncpy, at most 999 chars)
    bool m_unused_3f0;          // +0x3f0  set to false by the ctor and the reset button (0x58000019), never read; not serialised
};

// The multiplayer settings (CGame::m_net, 0x550 bytes; vtable 0x51de60, emitted in Game.cpp
// with the inline constructor 0x403ee0).  Persistent fields live in data\cfg\main.cfg (g_MainCfg:
// sections [Ubi.Com] and [Multiplayer]); the session fields are edited on "Page net session
// settings" and sent to the clients as session settings message type 0 (Serialize).  The
// constructor's values are the same defaults that page's reset button restores.
class CNetSettings {
public:
    CNetSettings()
    {
        m_sessionType = 0;
        m_password[0] = 0;
        strcpy(m_maxPlayers, "8");
        m_options[0] = 1;
        m_options[1] = 1;
        m_options[2] = 1;
        m_options[3] = 1;
        m_options[4] = 1;
        m_missionFile[0] = 0;
        LoadPort();
        m_showPlayersNames = true;
        m_showNamesOnTorpedos = true;
    }
    ~CNetSettings() {}
    virtual bool Serialize(CNetStream* s);          // 0x409590 (inline in Game.cpp)

    void Save();                                    // 0x409780
    void LoadPort();                                // 0x409800
    void FillSession(struct CPageRecord* desc); // 0x409ab0
    void Load();                                    // 0x409c10

    char m_serverName[0x21];    // +0x04  [Ubi.Com] ServerName: the session name
    char m_password[0x13];      // +0x25  the session password (edit box 0x57000001 Name=Password, 17 characters; FillSession copies it)
    int m_port;                 // +0x38  [Ubi.Com] GamePort (default 0x4970 = 18800)
    char m_sessionType;         // +0x3c  session type (string ids 0xbf5/0xbf6): 0 a mission picked from a list
                                //        (Page net game settings), 1 a generated mission (Page net mission settings)
    char m_maxPlayers[3];       // +0x3d  maximum players as decimal text, 1..8
    char m_options[5];          // +0x40  session options (Page net session settings list boxes):
                                //        [0] realism preset (EDefaultSettings, 4 values), [1] a two-valued
                                //        option (string ids 0xbf8/0xbf7), [2] players choose their own boat
                                //        (0: the host's boat type is copied to every player), [3] players
                                //        choose their own side (0: the host's side), [4] an on/off flag that
                                //        PageGame.cpp broadcasts to the units as message 0x13403e63
    char m_missionFile[0x104];  // +0x45  file name of the selected mission (session type 0)
    char m_lanName[0x10];       // +0x149  [Multiplayer] LANName: the local player's name on a LAN
    bool m_showPlayersNames;    // +0x159  [Multiplayer] ShowPlayersNames (labels over the players' boats)
    bool m_showNamesOnTorpedos; // +0x15a  [Multiplayer] ShowNamesOnTorpedos
    CNetText m_text;            // +0x15c  the mission briefing sent to the clients
};

// Multiplayer events are passed to every page of the menu tree that answers the interface
// 0x1a463f73 (vtable 0x51f68c; embedded in the net pages).  Constructing one registers it as the
// session's listener (IPage::SetListener), so the session's (event, state, error) triples
// reach each net page's OnNetEvent; only the root's direct children are visited.
class CNetListener : public IPageCallback {
public:
    CNetListener();                                             // 0x409970
    ~CNetListener();                                            // 0x4099e0
    virtual void OnEvent(int a, int b, int c);                  // 0x409760
    virtual void Broadcast(MenuItem* root, int a, int b, int c);   // 0x409a40
};

struct INetEventSink {          // vtable 0x51f630 holds _purecall
    virtual void OnNetEvent(int a, int b, int c) = 0;
};

// The session's master (a macro: one more inline level changes cl's block layout).
#define GetNetSession() (GetMultiplayerMaster())
// The ubi.com lobby and the current page of the session (NULL without one).
inline IRemoteLobby* GetSessionGame()
{
    IMaster* session = GetNetSession();
    if (!session) return NULL;
    return session->GetRemoteLobby();
}
inline IPage* GetNetState()
{
    IMaster* session = GetNetSession();
    if (!session) return NULL;
    return session->GetCurrentPage();
}

IRemoteLobby* GetNetGame(IMaster* session);                     // 0x409920  the ubi.com lobby (NULL on a LAN)
bool DeleteSaveFiles(const char* dir, const char* name);       // 0x409830  removes the files <dir>\<name>.xxx
char* GetNetErrorText(int code);                                // 0x409cc0  menu string for an error code
void ShowNetError(int code);                                    // 0x40a430  OK box with that text (not for 0x29a = success)
int StartNetGame();                                             // 0x40a480  host a session; 0x29a on success, else an error code
