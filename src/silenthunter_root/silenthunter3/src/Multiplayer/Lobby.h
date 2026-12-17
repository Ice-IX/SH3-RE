// Lobby.h - the lobby of the multiplayer controllers, CLobby (reconstruction; the original header is not
// attested; the names are ours).  Lobby.cpp defines the members; the master creates it (Master.cpp) and the
// session page reads its session list through ILobby (PageNetSession.cpp).
#ifndef MULTIPLAYER_LOBBY_H
#define MULTIPLAYER_LOBBY_H

#include "Session.h"           // CSession

#define LOBBY_MAX_SESSIONS 64

#include "GameService/Source/GSLobby.h"   // IGSLobby, IGSLobbyCallback (the notifications the library's lobby
                                        // sends while it is processed: join result, sessions new / gone / updated,
                                        // a session's m_nPing, the loss of the lobby connection)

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
class CLobby : public ILobby, public IGSLobbyCallback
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

    // IGSLobbyCallback
    virtual void OnJoin(short err, bool host, char *name);
    virtual void OnSessionNew(SGSSessionInfo *info);
    virtual void OnSessionGone(SGSSessionInfo *info);
    virtual void OnSessionUpdate(SGSSessionInfo *info);
    virtual void OnSessionPlayers(int id, int ping);
    virtual void OnClosed();
};

#endif
