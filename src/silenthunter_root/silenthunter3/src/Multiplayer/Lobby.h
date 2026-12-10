// Lobby.h - the lobby of the multiplayer controllers, CLobby (reconstruction; the original header is not
// attested).  FITTED: the names.  Lobby.cpp defines the members; the master creates it (Master.cpp) and the
// session page reads its session list through ILobby (PageNetSession.cpp).
#ifndef MULTIPLAYER_LOBBY_H
#define MULTIPLAYER_LOBBY_H

#include "Session.h"           // SSessionInfo, CSession

#define LOBBY_MAX_SESSIONS 64

class IGSLobby;                 // the game-service library's lobby (Lobby.cpp's view)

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

#endif
