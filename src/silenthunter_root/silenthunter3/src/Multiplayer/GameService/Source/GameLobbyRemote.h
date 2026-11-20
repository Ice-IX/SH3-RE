// GameLobbyRemote.h - the game-service ubi.com lobby (GameLobbyRemote.cpp; Multiplayer.act 0x10038f00-0x10039de9).
// FITTED: the header and every name in it except GameLobbyRemote.  A CGSLobby (GSLobby.h; vftable 0x100518d0,
// vbtable 0x100518f8, IGSLobbyCore vftable 0x100518b4 in the virtual base at +0xe87c with its vtordisp at +0xe878)
// and a link callback (GSLink.h; vftable 0x100518c4 at +0x95f8) that keeps the session list up to date from the
// lobby server's messages (GSLobbyMsgs.cpp: LOBBYSESSIONNEW .. LOBBYAUTHREPLY) over a connecting link service
// (GSConnect.cpp): the link, the message, the handler, a busy flag (the connect loop of Start), the ping time and
// id (a LOBBYPING every 5 s, the reply refreshes the sessions' ping within 2 s), a session record and the
// LOBBYSESSIONNEW record (GSLobbyInfo.h).
#ifndef GAMELOBBYREMOTE_H
#define GAMELOBBYREMOTE_H

#include "../../../Kernel/Kernel.h"
#include "GSLink.h"
#include "GSLobby.h"
#include "GSLobbyInfo.h"

#define GSERR_FAILED    (-1000)
#define GSERR_TOOMANY   (-1002)
#define GSERR_NOMEM     (-1004)
#define GSERR_SETTINGS  (-1010)

#define GS_LOBBY_REMOTE 2           // CGSLobbySettings::m_nType of the ubi.com lobby

// The library's helpers (FITTED views; the calls bind by address).
void GSLog(const char *fmt, ...);                           // 0x10041430

class GameLobbyRemote : public CGSLobby, public IGSLinkCallback
{
public:
    CGSConnectService m_Link;           // +0x95FC
    CGSLinkMsg        m_Msg;            // +0xC628
    char              m_Buf[0xc00];     // +0xD838 (not used by this object)
    CGSLinkHandler    m_Handler;        // +0xE438
    bool              m_bBusy;          // +0xE43C
    unsigned int      m_nPingTime;      // +0xE440
    int               m_nPingId;        // +0xE444
    CGSSession        m_Session;        // +0xE448
    CGSLobbyInfo      m_Info;           // +0xE69C

    GameLobbyRemote();
    virtual ~GameLobbyRemote();
    virtual short Start();
    virtual short Stop();
    virtual short SetName(char *name, void *password);
    virtual short Refresh(bool notify);
    virtual short DoConfigure(CGSLobbySettings *settings);
    virtual short DoOpen();
    virtual short DoProcess();
    virtual short DoShutdown();
    virtual void OnMessage(CGSLinkService *svc, CGSLinkMsg *msg);
    virtual void OnConnected(CGSLinkService *svc) {}            // ICF: 0x10025290 (an empty member)
    virtual void OnDisconnect(CGSLinkService *svc);
    short Ping();
    short OnSessionNew(CGSLinkMsg *msg);
    short OnSessionRemoved(CGSLinkMsg *msg);
    short OnPlayerNew(CGSLinkMsg *msg);
    short OnPlayerRemoved(CGSLinkMsg *msg);
    short OnMasterChanged(CGSLinkMsg *msg);
    short OnSessionLocked(CGSLinkMsg *msg);
    short OnSessionInfo(CGSLinkMsg *msg);
    short OnPingReply(CGSLinkMsg *msg);
    short OnAuthReply(CGSLinkMsg *msg);
};

#endif
