// Lobby.cpp - CLobby, the session list of a game-service lobby (Multiplayer.act,
// 0x10007850-0x10007ea0; no __FILE__ string: the file name is a reconstruction, the class name is
// attested by its Trace texts).  The master creates it (IMaster::CreateLobby); it opens a LAN or
// ubi.com lobby of the game-service library, receives its callbacks (ILobbyCallback, +4) and keeps
// the sessions it announces (up to 64).  No /GS (docs/multiplayer.md).
#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"

#define LOBBY_MAX_SESSIONS 64
#define MPERR_FAILED       (-1000)

// --- views of the game-service lobby (FITTED: slot placeholders; the virtual base is attested by
// the vbptr at +4) ---

// Lobby settings (game-service library, ctor 0x10038620, dtor 0x10038650).
class CGSLobbySettings
{
public:
    CGSLobbySettings();
    virtual ~CGSLobbySettings();                            // (GSLobbySettings.cpp: virtual)
    void Set(int type, const char *address);                // 0x100385a0
    char m_Data[0x8c - 4];
};

class IGSLobbyCore
{
public:
    virtual short Configure(CGSLobbySettings *settings);    // 0
    virtual short Open();                                   // 1
    virtual short Process();                                // 2
    virtual short Shutdown();                               // 3
};

class ILobbyCallback;

class IGSLobby : public virtual IGSLobbyCore
{
public:
    virtual short SetCallback(ILobbyCallback *cb);          // 0
    virtual short Start();                                  // 1
    virtual short Stop();                                   // 2
    virtual short Join(void *session, void *password);      // 3
    virtual short Refresh(bool all);                        // 4
};

short CreateGameLobbyRemote(IGSLobby **lobby);              // 0x10039c50 (GameLobbyRemote.cpp)
short CreateGameLobbyLan(IGSLobby **lobby);                 // 0x10038d20 (GameLobbyLan.cpp)
short ReleaseGameLobbyLan(void *lobby);                     // 0x10038890

// A session announced by the lobby (0x178 bytes; the session-info TU).
struct SSessionInfo
{
    int m_nId;
};

class CSession
{
public:
    int  m_nId;                                             // +0x00
    char m_Data[0x158];
    int  m_nPing;                                           // +0x15C
    char m_Data2[0x18];

    CSession();                                             // 0x1000a880
    ~CSession();
    short Set(SSessionInfo *info);                          // 0x1000a8d0
};

// --- the lobby ---

// Notifications the game-service lobby sends back to the controller while it is processed (Poll):
// the result of a join, sessions appearing, disappearing or changing in the list, a session's
// measured ping (unit as the library reports it; not checked), and the loss of the lobby connection.
class ILobbyCallback
{
public:
    virtual void OnJoin(short err, bool host, char *name) = 0;
    virtual void OnSessionNew(SSessionInfo *info) = 0;
    virtual void OnSessionDel(SSessionInfo *info) = 0;
    virtual void OnSessionUpdate(SSessionInfo *info) = 0;
    virtual void OnSessionPing(int id, int ping) = 0;
    virtual void OnDisconnect() = 0;
};

// The lobby interface the master creates (IMaster::CreateLobby): open a lobby (Init: an
// address = the ubi.com lobby server, none = the LAN), poll it every frame, read the session list
// and join one.  IsChanged/SetChanged is a "list has changed" flag set on every update and cleared
// by the caller.
class ILobby
{
public:
    virtual ~ILobby() {}
    virtual short Init(char *address) = 0;                  // 1
    virtual short Close() = 0;
    virtual short Poll(float dt) = 0;                       // 3
    virtual int IsConnected() = 0;
    virtual short Join(void *session, void *password) = 0;  // 5
    virtual short Refresh(int mode) = 0;
    virtual IGSLobby *GetLobby() = 0;                       // 7
    virtual int GetSessionCount() = 0;
    virtual CSession *GetSession(int i) = 0;
    virtual int IsChanged() = 0;                            // 10
    virtual void SetChanged(int changed) = 0;
};

// The implementation: owns the library lobby object and a flat array of the announced sessions
// (heap CSession records, compacted on removal).
class CLobby : public ILobby, public ILobbyCallback
{
public:
    IGSLobby *m_pLobby;                                     // +0x08 the library lobby (LAN or remote), 0 when closed
    int       m_bConnected;                                 // +0x0C lobby open and still connected
    int       m_bJoined;                                    // +0x10 OnJoin reported success
    int       m_bHost;                                      // +0x14 the join made this machine the host
    char     *m_pName;                                      // +0x18 name returned by the join (heap copy)
    int       m_bChanged;                                   // +0x1C "list has changed" flag
    CSession *m_Sessions[LOBBY_MAX_SESSIONS];               // +0x20 announced sessions, m_nSessions used
    int       m_nSessions;                                  // +0x120

    CLobby();
    virtual ~CLobby() { Close(); }

    // ILobby
    virtual short Init(char *address);
    virtual short Close();
    virtual short Poll(float dt);
    virtual int IsConnected();
    virtual short Join(void *session, void *password);
    virtual short Refresh(int mode);
    virtual IGSLobby *GetLobby() { return m_pLobby; }
    virtual int GetSessionCount();
    virtual CSession *GetSession(int i);
    virtual int IsChanged();
    virtual void SetChanged(int changed);

    // ILobbyCallback
    virtual void OnJoin(short err, bool host, char *name);
    virtual void OnSessionNew(SSessionInfo *info);
    virtual void OnSessionDel(SSessionInfo *info);
    virtual void OnSessionUpdate(SSessionInfo *info);
    virtual void OnSessionPing(int id, int ping);
    virtual void OnDisconnect();
};

// The members are defined in address order (twenty-first pass): the original emits each one at its
// place in the file (none of them is an in-class body).

// FUNCTION: MULTIPLAYER 0x10007850
int CLobby::IsConnected()
{
    return m_pLobby && m_bConnected ? 1 : 0;
}

// FUNCTION: MULTIPLAYER 0x10007870
short CLobby::Join(void *session, void *password)
{
    if (!m_bConnected)
        return MPERR_FAILED;
    return m_pLobby->Join(session, password);
}

// FUNCTION: MULTIPLAYER 0x10007890
short CLobby::Poll(float dt)
{
    if (!m_pLobby)
        return 0;
    short r = m_pLobby->Process();
    if (!m_bConnected) {
        Trace("CLobby::Poll(): pLobby!=NULL, but nConnected==0");
        r = Close();
    }
    return r;
}

// FUNCTION: MULTIPLAYER 0x100078e0
int CLobby::GetSessionCount()
{
    return m_nSessions;
}

// FUNCTION: MULTIPLAYER 0x100078f0
CSession *CLobby::GetSession(int i)
{
    if (i < m_nSessions && i >= 0)
        return m_Sessions[i];
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10007910
int CLobby::IsChanged()
{
    return m_bChanged;
}

// FUNCTION: MULTIPLAYER 0x10007920
void CLobby::SetChanged(int changed)
{
    m_bChanged = changed;
}

// FUNCTION: MULTIPLAYER 0x10007930
void CLobby::OnSessionUpdate(SSessionInfo *info)
{
    for (int i = 0; i < m_nSessions; i++) {
        if (m_Sessions[i]->m_nId == info->m_nId) {
            m_Sessions[i]->Set(info);
            m_bChanged = 1;
            return;
        }
    }
}

// FUNCTION: MULTIPLAYER 0x10007990
void CLobby::OnSessionPing(int id, int ping)
{
    for (int i = 0; i < m_nSessions; i++) {
        if (m_Sessions[i]->m_nId == id) {
            m_Sessions[i]->m_nPing = ping;
            m_bChanged = 1;
            return;
        }
    }
}

// FUNCTION: MULTIPLAYER 0x100079e0
void CLobby::OnDisconnect()
{
    m_bConnected = 0;
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x100079f0
// ??_GILobby

// FUNCTION: MULTIPLAYER 0x10007a10
CLobby::CLobby()
{
    m_bConnected = 0;
    m_bJoined = 0;
    m_nSessions = 0;
    m_bChanged = 1;
    for (int i = 0; i < LOBBY_MAX_SESSIONS; i++)
        m_Sessions[i] = 0;
    m_pLobby = 0;
    m_pName = 0;
}

// Opens a lobby: with an address the ubi.com (remote) lobby, settings type 2; without one the LAN
// lobby, settings type 1.  The library lobby is configured, given this object as its callback,
// opened, started and asked for a full session list; any failure closes it again.
// FUNCTION: MULTIPLAYER 0x10007a60
short CLobby::Init(char *address)
{
    Close();
    CGSLobbySettings settings;
    short r;
    if (address) {
        r = CreateGameLobbyRemote(&m_pLobby);
        if (r < 0)
            return r;
        settings.Set(2, address);
    } else {
        r = CreateGameLobbyLan(&m_pLobby);
        if (r < 0)
            return r;
        settings.Set(1, "");
    }
    bool ok = m_pLobby->Configure(&settings) >= 0 && m_pLobby->SetCallback(this) >= 0
        && m_pLobby->Open() >= 0 && m_pLobby->Start() >= 0 && m_pLobby->Refresh(1) >= 0;
    if (!ok) {
        m_bChanged = 1;
        Close();
        return MPERR_FAILED;
    }
    m_bConnected = 1;
    m_bChanged = 1;
    return 0;
}

// Drops the current list and asks the library for it again (mode 1: the full list).
// FUNCTION: MULTIPLAYER 0x10007b80
short CLobby::Refresh(int mode)
{
    if (!m_bConnected)
        return MPERR_FAILED;
    for (int i = 0; i < m_nSessions; i++) {
        delete m_Sessions[i];
        m_Sessions[i] = 0;
    }
    m_nSessions = 0;
    m_pLobby->Refresh(mode == 1);
    m_bChanged = 1;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10007c00
void CLobby::OnJoin(short err, bool host, char *name)
{
    if (err < 0) {
        OnDisconnect();
        return;
    }
    m_bJoined = 1;
    m_bHost = host;
    if (m_pName)
        delete m_pName;
    m_pName = new char[strlen(name) + 1];
    strcpy(m_pName, name);
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10007c80
void CLobby::OnSessionNew(SSessionInfo *info)
{
    if (m_nSessions >= LOBBY_MAX_SESSIONS) {
        Trace("CLobyy::OnReceive_SessionNew(): too many sessions!");
        return;
    }
    m_Sessions[m_nSessions] = new CSession;
    m_Sessions[m_nSessions++]->Set(info);
    m_bChanged = 1;
}

// FUNCTION: MULTIPLAYER 0x10007cf0
void CLobby::OnSessionDel(SSessionInfo *info)
{
    for (int i = 0; i < m_nSessions; i++) {
        if (m_Sessions[i]->m_nId == info->m_nId) {
            delete m_Sessions[i];
            for (int j = i + 1; j < m_nSessions; j++)
                m_Sessions[j - 1] = m_Sessions[j];
            m_Sessions[--m_nSessions] = 0;
            m_bChanged = 1;
            return;
        }
    }
}

// Stops and shuts down the library lobby and frees it (the same release function serves both lobby
// kinds), then forgets the session list and the join state.  Returns the last error, if any.
// FUNCTION: MULTIPLAYER 0x10007d90
short CLobby::Close()
{
    if (!m_pLobby)
        return 0;
    short r = m_pLobby->Stop();
    short e = m_pLobby->Shutdown();
    if (e < 0)
        r = e;
    e = ReleaseGameLobbyLan(m_pLobby);
    if (e < 0)
        r = e;
    for (int i = 0; i < m_nSessions; i++) {
        delete m_Sessions[i];
        m_Sessions[i] = 0;
    }
    m_nSessions = 0;
    m_pLobby = 0;
    m_bJoined = 0;
    m_bConnected = 0;
    m_bChanged = 1;
    if (m_pName)
        delete m_pName;
    m_pName = 0;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10007e60
// ??_GCLobby
