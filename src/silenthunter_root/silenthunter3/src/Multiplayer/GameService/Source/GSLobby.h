// GSLobby.h - the game-service library's lobby base (GSLobby.cpp, 0x10041d70-0x10042233) and its interfaces,
// shared with the LAN lobby (GameLobbyLan.cpp).  ours: the header and every name in it.
#ifndef GSLOBBY_H
#define GSLOBBY_H

#include "GSSession.h"

#define GSERR_NOARG     (-1001)
#define GSERR_STATE     (-1006)


// The library's helpers and members of other objects (our views; the calls bind by address).
void GSClearString(char *s);                                // 0x10041be0

#include "GSSettings.h"                        // CGSSettings, CGSLobbySettings

#include "GSTimerBase.h"                       // CGSTimer

class IGSLobbyCallback
{
public:
    virtual void OnJoin(short result, bool ok, char *name) = 0;
    virtual void OnSessionNew(SGSSessionInfo *s) = 0;
    virtual void OnSessionGone(SGSSessionInfo *s) = 0;
    virtual void OnSessionUpdate(SGSSessionInfo *s) = 0;
    virtual void OnSessionPlayers(int id, int players) = 0;
    virtual void OnClosed() = 0;
};

class IGSLobbyCore
{
public:
    virtual short Configure(CGSLobbySettings *settings) = 0;
    virtual short Open() = 0;
    virtual short Process() = 0;
    virtual short Shutdown() = 0;
};

class IGSLobby : public virtual IGSLobbyCore
{
public:
    virtual short SetCallback(IGSLobbyCallback *cb) = 0;
    virtual short Start() = 0;
    virtual short Stop() = 0;
    virtual short Join(char *name, void *password) = 0;    // log in to the lobby (the answer: IGSLobbyCallback::OnJoin)
    virtual short Refresh(bool notify) = 0;
};

// The lobby factories (GameLobbyLan.cpp, GameLobbyRemote.cpp; the release serves both kinds).
short CreateGameLobbyLan(IGSLobby **lobby);                 // 0x10038d20
short CreateGameLobbyRemote(IGSLobby **lobby);              // 0x10039c50
short ReleaseGameLobbyLan(void *lobby);                     // 0x10038890

class CGSLobby : public IGSLobby
{
public:
    CGSLobbySettings  m_Settings;       // +0x08
    bool              m_bConfigured;    // +0x94
    bool              m_bOpen;          // +0x95
    bool              m_bNotify;        // +0x96
    CGSSessionList    m_List;           // +0x98
    char              m_Name[0x10];     // +0x95A4
    CGSHiResTimer     m_Timer;          // +0x95B8
    IGSLobbyCallback *m_pCallback;      // +0x95F0

    CGSLobby();
    virtual short Configure(CGSLobbySettings *settings);
    virtual short Open();
    virtual short Process();
    virtual short Shutdown();
    virtual short SetCallback(IGSLobbyCallback *cb);
    virtual short Start();
    virtual short Stop();
    virtual short Join(char *name, void *password);
    virtual short Refresh(bool notify);
    virtual short DoConfigure(CGSLobbySettings *settings) = 0;
    virtual short DoOpen() = 0;
    virtual short DoProcess() = 0;
    virtual short DoShutdown() = 0;
    virtual ~CGSLobby();
    void NotifyJoin(short result, bool ok);
    void NotifyNew(CGSSession *s);
    void NotifyGone(CGSSession *s);
    void NotifyUpdate(CGSSession *s);
    void NotifyPlayers(CGSSession *s);
    void NotifyClosed();
};

#endif
