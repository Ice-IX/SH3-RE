// NetSettings.h -- the multiplayer settings of the game (CGame::m_net, +0x10c) and the
// helpers the net pages share: network error texts, the multiplayer event listener and the
// MessageNet stream helpers first instantiated in Game.cpp (0x4093c0-0x40975f, Game.obj's tail).
// Names are reconstructed.  Part of sh3.exe (the multiplayer front end; the session itself runs in
// Multiplayer.act, reached through the IMultiplayerSession interface of MPMaster.h).
#pragma once

#include <string.h>
#include "../../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I (its __FILE__ must be "../MessageNet/IMessageNet.h")
#include "../MPMaster.h"

class MenuItem;
class CNetListener;
struct CNetSessionDesc;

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
    void FillSession(struct CNetSessionDesc* desc); // 0x409ab0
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

// The session description CNetSettings::FillSession fills in (owner unknown).
// It is handed to the session (INetState Command 4/5) when the local player hosts a game.
struct CNetSessionDesc {
    char name[0x122];           // +0x000  session name (CNetSettings::m_serverName)
    char m_password[0x11];      // +0x122  CNetSettings::m_password (Multiplayer's CPageRecord::m_szPassword)
    char m_lastMission[0x40];   // +0x133  the last mission played (g_LastMission)
    char m_hostName[0x11];      // +0x173  host's name (Ubi.com account name, else the LAN name)
    int m_flags;                // +0x184  always 0 here (Multiplayer's CPageRecord::m_nFlags)
    int m_maxPlayers;           // +0x188  at least 1
    unsigned int m_seed;        // +0x18c  random seed (Random32) shared by the session
    int m_started;              // +0x190  (Multiplayer's CPageRecord bools at +0x190 = the lobby session's m_bStarted, and +0x191); FillSession leaves it
    int m_sessionType;          // +0x194  session type (CNetSettings::m_sessionType)
    int m_realism;              // +0x198  realism preset (CNetSettings::m_options[0])
    int m_port;                 // +0x19c  game port; StartNetGame forces 18800 for a LAN game
};

// Multiplayer events are passed to every page of the menu tree that answers the interface
// 0x1a463f73 (vtable 0x51f68c; embedded in the net pages).  Constructing one registers it as the
// session's listener (INetState::SetListener), so the session's (event, state, error) triples
// reach each net page's OnNetEvent; only the root's direct children are visited.
class CNetListener {
public:
    CNetListener();                                             // 0x409970
    ~CNetListener();                                            // 0x4099e0
    virtual void OnEvent(int a, int b, int c);                  // 0x409760
    virtual void Broadcast(MenuItem* root, int a, int b, int c);   // 0x409a40
};

struct INetEventSink {          // vtable 0x51f630 holds _purecall
    virtual void OnNetEvent(int a, int b, int c) = 0;
};

// The multiplayer game of the session (IMultiplayerSession slot 12: the Ubi.com game
// object) and its local player (slot 9).  Slot names from the callers (PageComMain,
// PageComLobby, GroupComStatus, PageNetMain, NetSettings).
struct INetPlayer {
    virtual char* GetName();                        // slot 0
    char _pad_04[0x1ba - 4];
    char m_name[1];                                 // +0x1ba
};
struct CUbiAccount;                                 // PageComMain.h
struct CUbiSession;                                 // PageComLobby.cpp
struct INetGame {
    virtual void _v00();
    virtual void Login(char* name, char* password);         // slot 1 (+0x04)
    virtual void CreateAccount(CUbiAccount* acc);           // slot 2 (+0x08)
    virtual void UpdateAccount(CUbiAccount* acc);           // slot 3 (+0x0c)
    virtual void Logout(int a);                             // slot 4 (+0x10)  (1 from the cancel button)
    virtual void _v05(); virtual void _v06(); virtual void _v07(); virtual void _v08();
    virtual INetPlayer* GetLocalPlayer();                   // slot 9 (+0x24)
    virtual void _v10();
    virtual void RefreshList();                             // slot 11 (+0x2c)
    virtual int GetSessionCount();                          // slot 12 (+0x30)
    virtual CUbiSession* GetSession(int i);                 // slot 13 (+0x34)
    virtual void _v14();
    virtual int GetVersion();                               // slot 15 (+0x3c)
    virtual int GetStatus();                                // slot 16 (+0x40)  0 idle, > 2 busy, 5, >= 6 logged in
    virtual int GetError();                                 // slot 17 (+0x44)
};

// The state object of the session (IMultiplayerSession slot 15, GetState).
// Request objects of slots 18-21 (login / join parameters).
struct CNetRequest {
    char m_name[0x100];         // +0x000
    char m_password[0x100];     // +0x100
    int m_session;              // +0x200  (x64: a CUbiSession * from the Ubi.com lobby truncated: Multiplayer's SPageEntry::m_nValue, open)
};
struct CNetSessionInfo;                             // PagesH_ext.h
// A player of the session (INetState slots 12-14; 0x30 bytes at least).
struct CNetPlayerInfo {
    char m_name[0x10];          // +0x00
    char m_boatName[0x10];      // +0x10
    signed char m_side;         // +0x20
    signed char m_sortKey;      // +0x21  compared by the player list's sort column 3 (CNetSessionModel::Compare); nothing else reads it here
    bool m_ready;               // +0x22
    bool m_joined;              // +0x23  (sync page)
    bool m_announced;           // +0x24  (sync page)
    char _pad_25[3];
    unsigned int m_ping;        // +0x28
    union {
        int m_id;               // +0x2c
        int m_unit;             // +0x2c  index in the mission's unit table (sync page)
    };
};
struct IMissionWriter {
    virtual void _v00(); virtual void _v01();
    virtual int Write(char* mission, char* file);   // slot 2  0: ok
};
struct INetState {
    virtual void _v00(); virtual void _v01();
    virtual int GetStatus();                                // slot 2 (+0x08)  0 idle (else busy); 5 in game, 9 joining
    virtual int GetError();                                 // slot 3 (+0x0c)  last error (GetNetErrorText)
    virtual bool Command(int cmd, void* args);              // slot 4 (+0x10)  0 cancel, 1 connect, 2 login, 3 join,
                                                            //   4/5 create (CNetSessionDesc), 6 mission, 0x12f save, 0x130 replay
    virtual int GetVersion();                               // slot 5 (+0x14)
    virtual void SetListener(CNetListener* listener);       // slot 6 (+0x18)
    virtual int GetSessionCount();                          // slot 7 (+0x1c)
    virtual CNetSessionInfo* GetSession(int i);             // slot 8 (+0x20)
    virtual void _v09(); virtual void _v10();
    virtual int GetPlayerCount(int a);                      // slot 11 (+0x2c)
    virtual CNetPlayerInfo* GetPlayer(int i, int a);        // slot 12 (+0x30)
    virtual CNetPlayerInfo* FindPlayer(int id, int a);      // slot 13 (+0x34)
    virtual CNetPlayerInfo* GetLocalPlayer();               // slot 14 (+0x38)
    virtual int GetLocalID(int a);                          // slot 15 (+0x3c)
    virtual CNetSessionDesc* GetDesc();                     // slot 16 (+0x40)
    virtual void SetDesc(CNetSessionDesc* desc);            // slot 17 (+0x44)
    virtual CNetRequest* NewLogin();                        // slot 18 (+0x48)
    virtual void FreeLogin(CNetRequest* r);                 // slot 19 (+0x4c)
    virtual CNetRequest* NewJoin();                         // slot 20 (+0x50)
    virtual void FreeJoin(CNetRequest* r);                  // slot 21 (+0x54)
    virtual void _v22();
    virtual IMissionWriter* GetWriter();                    // slot 23 (+0x5c)
};
// The session (MPMaster.h IMultiplayerSession; the former INetSession view).
typedef IMultiplayerSession INetSession;
// The session as INetSession (a macro: one more inline level changes cl's block layout).
#define GetNetSession() ((INetSession*)GetMultiplayerMaster())
inline INetGame* GetSessionGame()
{
    INetSession* session = GetNetSession();
    if (!session) return NULL;
    return session->GetGame();
}
inline INetState* GetNetState()
{
    INetSession* session = GetNetSession();
    if (!session) return NULL;
    return session->GetState();
}

INetGame* GetNetGame(INetSession* session);                     // 0x409920  the Ubi.com game object (NULL on a LAN)
bool DeleteSaveFiles(const char* dir, const char* name);       // 0x409830  removes the files <dir>\<name>.xxx
char* GetNetErrorText(int code);                                // 0x409cc0  menu string for an error code
void ShowNetError(int code);                                    // 0x40a430  OK box with that text (not for 0x29a = success)
int StartNetGame();                                             // 0x40a480  host a session; 0x29a on success, else an error code
