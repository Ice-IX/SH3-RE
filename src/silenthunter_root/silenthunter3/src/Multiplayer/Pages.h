// Pages.h - declarations shared by the multiplayer page TUs (Pages.cpp, PageNetSession.cpp;
// reconstruction: the header and all names are FITTED).  Image: Multiplayer.act.  Most of it is
// views (partial class declarations with placeholder slots s00..) of objects defined in other TUs
// of the plug-in, typed the way the page code calls them.
#ifndef MP_PAGES_H
#define MP_PAGES_H

#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"

// --- views of other TUs (FITTED: names) ---

class CReplayConverter;
extern CReplayConverter g_ReplayConverter;  // 0x1005f984 (Replay.cpp)

// A player record kept by the session page (the client TU's view: id at +0x2c).
struct SPagePlayer
{
    char m_szName[0x10];        // +0x00
    char m_sz10[0x10];          // +0x10
    bool m_b20;                 // +0x20
    bool m_b21;                 // +0x21
    bool m_b22;                 // +0x22
    bool m_bLeft;               // +0x23
    bool m_b24;                 // +0x24
    char _pad25[3];
    int  m_n28;                 // +0x28
    int  m_nId;                 // +0x2C
    int  m_nOwner;              // +0x30

    SPagePlayer();              // 0x1000be90 (Replay.cpp)
    ~SPagePlayer();             // empty, out of line (ICF 0x100085e0)
};

// A session record (0x1a8 bytes; id at +0x1a4).
struct SPageSession
{
    char m_Data[0x1a4];
    int  m_nId;                 // +0x1A4

    ~SPageSession();            // empty, out of line (ICF 0x100085e0)
};

// A small record of the pages (0x204 bytes, ctor 0x1000c520).
struct SPageEntry
{
    char m_Name[0x100];         // +0x000
    char m_Text[0x100];         // +0x100
    int  m_nValue;              // +0x200

    SPageEntry();
};

// A record of the replay TU (0x1a8 bytes, ctor 0x1000bec0); its destructor is empty, out of
// line, ICF-folded to 0x100085e0.  It describes one network session as the session page lists
// or hosts it (name, host address, password, player limit, game port); Format/Parse convert the
// extra fields to and from the lobby's description string m_szDesc.
class CPageRecord
{
public:
    CPageRecord();                                          // 0x1000bec0 (Replay.cpp)
    ~CPageRecord();
    bool Format();                                          // 0x1000bf30
    bool Parse();                                           // 0x1000bf70
    int GetPort() { return m_n19C ? m_n19C : 0x4970; }      // FITTED (the default game port)

    char m_szName[0x21];        // +0x000
    char m_szDesc[0x80];        // +0x021 ("%u %d %d $%s$%s$")
    char m_szA1[0x81];          // +0x0A1
    char m_szPassword[0x11];    // +0x122
    char m_sz133[0x40];         // +0x133
    char m_sz173[0x10];         // +0x173
    bool m_b183;                // +0x183
    int  m_n184;                // +0x184
    int  m_nMaxPlayers;         // +0x188
    unsigned int m_n18C;        // +0x18C
    bool m_b190;                // +0x190
    bool m_b191;                // +0x191
    int  m_n194;                // +0x194
    int  m_n198;                // +0x198
    int  m_n19C;                // +0x19C
    int  m_n1A0;                // +0x1A0
    int  m_nId;                 // +0x1A4
};

// The master's replay writer (Replay.cpp; FITTED view: slot 13 gives the random seed).
class IReplayWriterView
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void s04(); virtual void s05(); virtual void s06(); virtual void s07();
    virtual void s08(); virtual void s09(); virtual void s10();
    virtual bool SaveAs(char *name);                        // 11
    virtual void s12();
    virtual unsigned int GetSeed();                         // 13
};

// The master's LAN lobby (Lobby.cpp's ILobby) and ubi.com lobby (LobbyRemote.cpp's IRemoteLobby).
// A session of the LAN lobby's list (the game-service library's record; FITTED view).
struct SLobbySession
{
    int  m_nId;                 // +0x000
    char m_szName[0x31];        // +0x004
    char m_szHost[0x81];        // +0x035
    char m_szDesc[0x80];        // +0x0B6
    char m_szVersion[0x22];     // +0x136
    int  m_n158;                // +0x158
    int  m_n15C;                // +0x15C
    int  m_n160;                // +0x160
    int  m_n164;                // +0x164
    int  m_n168;                // +0x168
    int  m_n16C;                // +0x16C
};

class ILobbyView
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void s04(); virtual void s05();
    virtual short Refresh(int mode);                        // 6
    virtual void s07();
    virtual int GetSessionCount();                          // 8
    virtual SLobbySession *GetSession(int i);               // 9
    virtual int HasChanged();                               // 10
    virtual void SetChanged(int changed);                   // 11
};

// A session of the ubi.com lobby (LobbyRemote.cpp's SRemoteSession, Lobbies.h; FITTED copy of the
// declaration: the page TUs do not include the lobby's STL header).
struct SGameData
{
    int m_nMode;                        // +0x0
    int m_nType;                        // +0x4
    int m_n8;                           // +0x8
    int m_nPort;                        // +0xC

    SGameData() { m_nType = 3; m_nMode = 0; m_n8 = 0; m_nPort = 0; }
};

struct SRemoteSession
{
    char  m_szName[0x24];               // +0x000
    int   m_nMaxPlayers;                // +0x024
    int   m_nPlayers;                   // +0x028
    char  m_szPassword[0x11];           // +0x02C
    char  _pad3D[3];
    SGameData m_Game;                   // +0x040
    char  m_szHost[0x24];               // +0x050
    int   m_nLobby;                     // +0x074
    int   m_nId;                        // +0x078
    char  m_szVersion[0x21];            // +0x07C
    char  m_szInfo[0x23];               // +0x09D
    int   m_nC0;                        // +0x0C0
    int   m_nC4;                        // +0x0C4
    char  m_szC8[0x64];                 // +0x0C8
    int   m_n12C;                       // +0x12C
    char  m_szAddr[0x81];               // +0x130
    char  m_szAltAddr[0x83];            // +0x1B1
    int   m_nPing;                      // +0x234
    float m_fPingTimer;                 // +0x238

    SRemoteSession(int port = 0);       // 0x10005bc0 (LobbyRemote.cpp)
};

class IRemoteLobbyView
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void s04();
    virtual int Host(SRemoteSession *s);                    // 5
    virtual void s06();
    virtual int Join(int id, char *password);               // 7
    virtual void LeaveSession();                            // 8
    virtual void s09();
    virtual bool IsInLan();                                 // 10
    virtual void s11(); virtual void s12(); virtual void s13(); virtual void s14();
    virtual void s15();
    virtual int GetState();                                 // 16
    virtual int GetError();                                 // 17

    // CLobbyRemote's data as the session page reads it (FITTED view; LobbyRemote.cpp)
    char           _pad004[0x1be - 4];
    char           m_szUser[0x10];                          // +0x1BE (CGSConnectInfo::m_szUser)
    char           _pad1ce[0x3ec - 0x1ce];
    char           m_szPassword[0x11];                      // +0x3EC (the joined session's password)
    char           _pad3fd[0x40c - 0x3fd];
    unsigned short m_nPort;                                 // +0x40C (its game port)
    char           _pad40e[0x4f0 - 0x40e];
    char           m_szHostB[0x81];                         // +0x4F0 (its second address)
    char           m_szHostA[0x81];                         // +0x571 (its first address)
};

// The client's connection (ID 0xAB0440BA; Client.cpp's IClientConnection).  FITTED view.
class IConnectionView
{
public:
    virtual void s00(); virtual void s01();
    virtual short Connect(char *host, unsigned short port, char *user, char *password, int mode);   // 2
    virtual void s03();
    virtual bool IsConnected();                             // 4
    virtual bool IsJoined();                                // 5
    virtual void s06();
    virtual int HasChanged();                               // 7
    virtual void SetChanged(int changed);                   // 8
    virtual void GetDisconnectReason(int *code, char *text);    // 9
};

// The master's interface (ID 0xAB0220BA; Master.cpp's IMaster).  FITTED view: placeholder slots.
class IPageDownload;

// The master's replay recorder (Replay.cpp's CReplayMux; FITTED view) and a replay file opened with
// a name and a value (slot 5 of the object of IMaster slot 19; FITTED view).
class IRecorderView
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void SetSourceA(int s);                         // 4
    virtual void SetSourceB(int s);                         // 5
    virtual void SetSourceC(int s);                         // 6
    virtual void s07(); virtual void s08(); virtual void s09();
    virtual void SetFlag(bool flag);                        // 10
};

// IIDManager's slot 16 typed bool (FITTED view, as MultiplayerShared.h's IIDManagerServer).
class IIDManagerFlag
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void s04(); virtual void s05(); virtual void s06(); virtual void s07();
    virtual void s08(); virtual void s09(); virtual void s10(); virtual void s11();
    virtual void s12(); virtual void s13(); virtual void s14(); virtual void s15();
    virtual bool GetFlag();                                 // 16
};

// IIDManager's slots 15 and 17 with MessageNet's own parameter types (FITTED view; the client view in
// IMessageNet.h takes int there).
class IIDManagerNet
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03();
    virtual void s04(); virtual void s05(); virtual void s06(); virtual void s07();
    virtual void s08(); virtual void s09(); virtual void s10(); virtual void s11();
    virtual void s12(); virtual void s13(); virtual void s14();
    virtual void SetLocalMachine(unsigned char machine);    // 15
    virtual void s16();
    virtual void SetServer(bool server);                    // 17
};

class IReplayOpenView
{
public:
    virtual void s00(); virtual void s01(); virtual void s02(); virtual void s03(); virtual void s04();
    virtual bool Open(char *name, int value, bool append);  // 5
};

// The server description of IMaster::CreateServer (Master.cpp's SServerInfo; FITTED copy).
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
};

// Master.cpp's out-of-line master queries.
class CClient;
sRuntimeInstance *GetMasterInstance();                      // 0x10007ea0
void *GetClientInterface(CClient *client);                  // 0x100084e0

class IMasterView
{
public:
    virtual void s00();
    virtual short CreateLobby(void *owner);                 // 1
    virtual short ReleaseLobby();                           // 2
    virtual ILobbyView *GetLobby();                         // 3
    virtual short CreateServer(SServerInfo *info, int arg); // 4
    virtual short ReleaseServer();                          // 5
    virtual void s06();
    virtual short CreateClient();                           // 7
    virtual void ReleaseClient();                           // 8
    virtual sRuntimeInstance *GetClient();                  // 9
    virtual void s10(); virtual void s11();
    virtual IRemoteLobbyView *GetRemoteLobby();             // 12
    virtual void s13();
    virtual void s14(); virtual void s15();
    virtual int DisconnectClient();                         // 16 (Master.cpp's name)
    virtual IRecorderView *CreateRecorder();                // 17
    virtual IReplayWriterView *CreateWriter();              // 18
    virtual IReplayWriterView *GetWriterB();                // 19
    virtual void *GetReaderB();                             // 20
    virtual void s21();
    virtual void s22(); virtual void s23(); virtual void s24();
    virtual void ReleaseRecorder();                         // 25
    virtual void ReleaseWriter();                           // 26
    virtual void ReleaseReaderA();                          // 27
    virtual void ReleaseReaderB();                          // 28
    virtual IPageDownload *NewConfig();                     // 29
    virtual void DeleteObject(IPageDownload *p);            // 30
    virtual int GetMode();                                  // 31
    virtual void s32();
    virtual SServerInfo *NewSessionInfo();                  // 33
    virtual bool DeleteSessionInfo(SServerInfo *p);         // 34
};

// The client's player interface (ID 0xAB0550BA; Client.cpp's IClientPlayers).  FITTED view.
// A player of the client's list (FITTED view).
struct SClientPlayer
{
    unsigned short m_nId;       // +0x00
    char           _pad2;
    char           m_szName[0x11];  // +0x03
    int            m_n14;       // +0x14
};

// The client's session description (FITTED view: the random seed at +0x1C0).
struct SSessionDescView
{
    char         _pad[0x1c0];
    unsigned int m_nSeed;       // +0x1C0
};

class IClientPlayersView
{
public:
    virtual void s00();
    virtual int GetHumanCount();                            // 1
    virtual int First(SClientPlayer **p);                   // 2
    virtual void Next(SClientPlayer **p, int it);           // 3
    virtual void End(int it);                               // 4
    virtual void s05(); virtual void s06();
    virtual int GetMyId();                                  // 7
    virtual int GetMySlot();                                // 8
    virtual int GetMasterId();                              // 9
    virtual int GetMasterSlot();                            // 10
    virtual int HasMap();                                   // 11
    virtual int GetSessionDesc();                           // 12
    virtual short *GetStartInfo();                          // 13
    virtual SSessionDescView *GetDesc();                    // 14
    virtual void s15(); virtual void s16();
    virtual unsigned char GetSlot(unsigned short id);       // 17
};

// The client's barriers (ID 0xBAC27C49; Client.cpp's IClientBarriers).  FITTED view.
class IBarrierView
{
public:
    virtual void s00();
    virtual short Set(int id);                              // 1
    virtual bool IsSet(int id);                             // 2
};

// The download manager the session page creates through the master (+0x4064; FileTransfer.cpp's
// IGSDownload, made by IMaster::NewConfig).  FITTED view.
class IPageDownload
{
public:
    virtual void s00();
    virtual void Update(int dt);                            // 1
    virtual short Load(char *file, char *name);             // 2
    virtual short Send(char *name, void *fn);               // 3
    virtual short AddFile(char *name);                      // 4
    virtual bool IsComplete();                              // 5
};
// The master, through its runtime class (as Master.cpp's MasterInstance).
__forceinline IMasterView *QueryMaster()
{
    sRuntimeClass *rc = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance *inst = rc ? rc->CreateInstance(0, 0, 0) : 0;
    if (!inst)
        return 0;
    return (IMasterView *)inst->Message(0xAB0220BA, 0, 0);
}

__forceinline IClientPlayersView *QueryPlayers()
{
    IMasterView *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IClientPlayersView *)c->Message(0xAB0550BA, 0, 0);
}

// The replay file converter (Replay.cpp's IReplayConverter; FITTED view).
class IConverterView
{
public:
    virtual void s00(); virtual void s01();
    virtual int ConvertFile(char *src, char *dst);          // 2
};

// StartGame's argument: the save directory and file name (FITTED).
struct SSavePaths
{
    char *m_pPath;
    char *m_pFile;
};

__forceinline IBarrierView *QueryBarriers()
{
    IMasterView *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IBarrierView *)c->Message(0xBAC27C49, 0, 0);
}

__forceinline IConnectionView *QueryConnection()
{
    IMasterView *m = QueryMaster();
    sRuntimeInstance *c = m ? m->GetClient() : 0;
    if (!c)
        return 0;
    return (IConnectionView *)c->Message(0xAB0440BA, 0, 0);
}

class IPageCallback
{
public:
    virtual void OnChanged(int a, int b, int c) = 0;
};

// --- the page interface and base ---

// What the game sees of a page (Pages.cpp explains the idea): Poll every frame, OnMessage for the
// requests, GetC = state, GetB = last result code, GetId = change counter, and the session and
// player lists of the network page (the local pages return empty lists).
class IPage
{
public:
    virtual ~IPage() {}                                     // 0
    virtual void Poll(int dt) = 0;                          // 1
    virtual int GetC() = 0;                                 // 2
    virtual int GetB() = 0;                                 // 3
    virtual bool OnMessage(int msg, int arg) = 0;           // 4
    virtual int GetId() = 0;                                // 5
    virtual void SetCallback(IPageCallback *cb) = 0;        // 6
    virtual unsigned int GetSessionCount() = 0;             // 7
    virtual SPageSession *GetSession(int i) = 0;            // 8
    virtual SPageSession *FindSession(int id) = 0;          // 9
    virtual SPageSession *GetX() = 0;                                 // 10
    virtual unsigned int GetPlayerCount(bool b) = 0;        // 11
    virtual SPagePlayer *GetPlayer(int i, bool b) = 0;      // 12
    virtual SPagePlayer *FindPlayer(int id, bool b) = 0;    // 13
    virtual int GetY() = 0;                                 // 14
    virtual int GetMaster(bool slot) = 0;                   // 15
    virtual CPageRecord *NewRecord() = 0;                   // 16
    virtual bool DeleteRecord(CPageRecord *r) = 0;          // 17
    virtual SPageEntry *NewEntryA() = 0;                    // 18
    virtual bool DeleteEntryA(CPageRecord *r) = 0;          // 19
    virtual SPageEntry *NewEntryB() = 0;                    // 20
    virtual bool DeleteEntryB(CPageRecord *r) = 0;          // 21
    virtual IPage *GetPage() = 0;                           // 22
    virtual CReplayConverter *GetConverter() = 0;           // 23
};

class CPageBase : public IPage
{
public:
    int m_nId;                  // +0x04
    int m_nB;                   // +0x08
    int m_nC;                   // +0x0C

    CPageBase();
    virtual ~CPageBase();                                   // 0x1000c170
    // out of line (the pages' destructors call them directly; ICF-folded with the game-service
    // library's getters 0x1003eb00, 0x1003e630)
    virtual int GetC();
    virtual int GetB() { return m_nB; }   // ICF: 0x1003e630
    virtual int GetId() { return m_nId; }
    virtual void SetCallback(IPageCallback *cb) {}
    virtual int GetMaster(bool slot)
    {
        IClientPlayersView *p = QueryPlayers();
        if (slot)
            return p->GetMasterSlot();
        return p->GetMasterId();
    }
    virtual CPageRecord *NewRecord() { return new CPageRecord; }
    virtual bool DeleteRecord(CPageRecord *r)
    {
        if (!r)
            return false;
        delete r;
        return true;
    }
    virtual SPageEntry *NewEntryA() { return new SPageEntry; }
    virtual bool DeleteEntryA(CPageRecord *r) { return CPageBase::DeleteRecord(r); }  // static: ICF with DeleteRecord (0x1000c4f0)
    virtual SPageEntry *NewEntryB() { return new SPageEntry; }
    virtual bool DeleteEntryB(CPageRecord *r) { return CPageBase::DeleteRecord(r); }  // static: ICF with DeleteRecord (0x1000c4f0)
    virtual IPage *GetPage() { return this; }
    virtual CReplayConverter *GetConverter() { return &g_ReplayConverter; }
    virtual void SetC(int c);                               // 24
    virtual void SetB(int b);                               // 25
    virtual void Reset();                                   // 26

    void NextId();
    bool InitNet(unsigned char world, unsigned char machine, bool server);
    bool StartGame(int arg);                                // 0x1000c2a0
};

// --- the three local pages (vftables 0x1004fb68, 0x1004fbd8, 0x1004fc78; PageModes.cpp).  FITTED:
// the class names; the empty session/player slots are the same in-class bodies in each ---
#define PAGE_LOCAL_SLOTS(PLAYERS) \
    virtual unsigned int GetSessionCount() { return 0; } \
    virtual SPageSession *GetSession(int i) { return 0; } \
    virtual SPageSession *FindSession(int id) { return 0; } \
    virtual SPageSession *GetX() { return 0; } \
    virtual unsigned int GetPlayerCount(bool b) { return PLAYERS; } \
    virtual SPagePlayer *GetPlayer(int i, bool b) { return 0; } \
    virtual SPagePlayer *FindPlayer(int id, bool b) { return 0; } \
    virtual int GetY() { return 0; }

class CPageModeA : public CPageBase
{
public:
    CPageModeA();
    virtual ~CPageModeA();
    virtual void Poll(int dt) {}
    virtual bool OnMessage(int msg, int arg);
    PAGE_LOCAL_SLOTS(0)
    bool Load(int arg);                                     // 0x1000ee60
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return true;
        case 1:
            SetC(0);
            return true;
        }
        return false;
    }
};

class CPageModeB : public CPageBase
{
public:
    CPageModeB();
    virtual ~CPageModeB();
    virtual void Poll(int dt) { switch (GetC()) {} }
    virtual bool OnMessage(int msg, int arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(int arg);                                   // 0x1000f200
    bool Sync(class IMasterRunView *m, class IReplayReaderView *r);   // 0x1000f230 (PageModes.cpp)
    bool Start(int arg);                                    // 0x1000f320
    bool Seed(int arg);                                     // 0x1000f590
    bool Run(int arg);                                      // 0x1000f610
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return true;
        case 1:
            Reset();
            SetC(0);
            return true;
        case 2:
            Reset();
            SetC(0);
            return true;
        }
        return false;
    }
};

class CPageModeC : public CPageBase
{
public:
    CPageModeC();
    virtual ~CPageModeC();
    virtual void Poll(int dt) { switch (GetC()) {} }
    virtual bool OnMessage(int msg, int arg);
    PAGE_LOCAL_SLOTS(1)
    bool Cancel(int arg);                                   // 0x1000fa80
    bool Save(int arg);                                     // 0x1000fad0
    bool Load(int arg);                                     // 0x1000fc40
    bool Abort()
    {
        switch (GetC()) {
        case 0:
            return false;
        case 1:
            SetC(0);
            Reset();
            return true;
        }
        return false;
    }
};

// --- the network-session page (vftable 0x1004fa60) ---

#define PAGE_MAX_SESSIONS 0x1000
#define PAGE_MAX_PLAYERS  8

// The network game page (PageNetSession.cpp has the state machine).
class CPageNetSession : public CPageBase
{
public:
    SPageSession *m_Sessions[PAGE_MAX_SESSIONS];    // +0x0010 LAN session list (CPageRecords)
    unsigned int  m_nSessions;                      // +0x4010
    SPagePlayer  *m_PlayersA[PAGE_MAX_PLAYERS];     // +0x4014 players of the current session
    unsigned int  m_nPlayersA;                      // +0x4034
    SPageSession *m_pX;                             // +0x4038
    int           m_nY;                             // +0x403C the local player's entry of m_PlayersA
    SPagePlayer  *m_PlayersB[PAGE_MAX_PLAYERS];     // +0x4040 roster frozen at the game start
    unsigned int  m_nPlayersB;                      // +0x4060
    IPageDownload    *m_pDownload;                          // +0x4064 file exchange while loading
    IPageCallback *m_pCallback;                     // +0x4068 told of every state change (SetC)

    CPageNetSession();
    virtual void SetCallback(IPageCallback *cb);
    virtual unsigned int GetSessionCount();
    virtual SPageSession *GetSession(int i);
    virtual SPageSession *FindSession(int id);
    virtual SPageSession *GetX();
    virtual unsigned int GetPlayerCount(bool b);
    virtual SPagePlayer *GetPlayer(int i, bool b);
    virtual SPagePlayer *FindPlayer(int id, bool b);
    virtual int GetY();
    virtual void SetC(int c);

    virtual ~CPageNetSession();
    void ClearPlayersB();                                   // 0x1000c7a0
    void ClearSessions();                                   // 0x1000d540
    void ClearPlayers();                                    // 0x1000d5c0
    void CheckServer(int arg);                              // 0x1000cc20
    bool Connect(int arg);                                  // 0x1000cfb0
    bool Leave(int arg);                                    // 0x1000df40
    virtual bool OnMessage(int msg, int arg);               // 4
    // the other requests of OnMessage (not written; FITTED names)
    bool Request2(SPageEntry *e);                                 // 0x1000d050
    bool Request3(SPageEntry *e);                                 // 0x1000d1e0
    bool Request4(SPageEntry *e);                                 // 0x1000d2e0
    bool Request5(SPageEntry *e);                                 // 0x1000e4b0
    bool Request6(SPageEntry *e);                                 // 0x1000e860
    void PollGame(int dt);                                  // 0x1000db50
    void CopyPlayers();                                     // 0x1000d6c0
    void StartRecording(int arg);                           // 0x1000d810
    virtual void Poll(int dt);                              // 1
    // the states' handlers (not written)
    void PollConnecting(int dt);                            // 0x1000d8f0
    void PollLobby(int dt);                                 // 0x1000cad0
    void PollJoining(int dt);                               // 0x1000c900
    void PollJoined(int dt);                                // 0x1000ec20
    void PollHosting(int dt);                               // 0x1000dda0
    void PollStarting(int dt);                              // 0x1000cca0
    void PollLoading(int dt);                               // 0x1000ce50
    void PollRunning(int dt);                               // 0x1000deb0
};

#endif
