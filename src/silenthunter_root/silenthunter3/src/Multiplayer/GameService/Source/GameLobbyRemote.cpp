// GameLobbyRemote.cpp - the game-service ubi.com lobby (Multiplayer.act; the object starts at 0x10039c50 with
// the factory, the first reference to its __FILE__ string).  Reconstruction: only the file name is
// attested; the factory's new is on line 18.  The class (CGSLobby's ubi.com lobby): GameLobbyRemote.h.
#include <winsock2.h>
#include "GameLobbyRemote.h"

// FUNCTION: MULTIPLAYER 0x10039c50
short CreateGameLobbyRemote(IGSLobby **lobby)
{
    if (!lobby)
        return GSERR_NOARG;
    *lobby = 0;
    GameLobbyRemote *p = new(__FILE__, __LINE__) GameLobbyRemote;
    if (!p)
        return GSERR_NOMEM;
    *lobby = p;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038f00
GameLobbyRemote::~GameLobbyRemote()
{
}

// FUNCTION: MULTIPLAYER 0x10038f70
short GameLobbyRemote::DoConfigure(CGSLobbySettings *settings)
{
    if (settings->m_nType != GS_LOBBY_REMOTE)
        return GSERR_SETTINGS;
    CGSLinkSettings s;
    CopyName(s.m_Addr, settings->m_Addr, sizeof(s.m_Addr));
    s.m_nPort = settings->m_nPort;
    m_Link.Configure(&s);
    m_Link.SetCallback(this);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039010
short GameLobbyRemote::DoOpen()
{
    m_Link.ResetState();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039020
short GameLobbyRemote::Stop()
{
    if (!m_bOpen)
        return GSERR_STATE;
    CGSLobby::Refresh(false);
    m_Link.Stop();
    return 0;
}

// LOBBYPING to the lobby server every 5 s (id + time, ms); the reply updates the sessions' ping.
// FUNCTION: MULTIPLAYER 0x10039060
short GameLobbyRemote::Ping()
{
    if (!m_Link.IsReady())
        return 0;
    if (!m_bNotify)
        return 0;
    unsigned int t = m_Timer.Elapsed();
    if (m_nPingId == 0 && m_nPingTime == 0 || t - m_nPingTime > 5000) {
        m_nPingId++;
        m_nPingTime = t;
        m_Handler.MakePing(&m_Msg, 0, m_nPingId, t);
        return m_Link.Send(&m_Msg);
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039100
void GameLobbyRemote::OnDisconnect(CGSLinkService *svc)
{
    if (!m_bBusy)
        NotifyClosed();
}

// FUNCTION: MULTIPLAYER 0x10039160
GameLobbyRemote::GameLobbyRemote()
{
    m_Link.ResetState();
    m_bBusy = false;
    m_nPingTime = 0;
    m_nPingId = 0;
}

// FUNCTION: MULTIPLAYER 0x10039250
short GameLobbyRemote::DoProcess()
{
    short r = m_Link.Process();
    if (r < 0)
        return r;
    r = Ping();
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039290
short GameLobbyRemote::DoShutdown()
{
    if (m_Link.m_bStarted)
        m_Link.Stop();
    CGSLobby::Refresh(false);
    return 0;
}

// Connects to the lobby server synchronously: the link is processed in a loop until the
// connection attempt is over (m_bBusy keeps OnDisconnect quiet meanwhile).
// FUNCTION: MULTIPLAYER 0x100392d0
short GameLobbyRemote::Start()
{
    if (!m_bOpen)
        return GSERR_STATE;
    m_nPingTime = 0;
    m_nPingId = 0;
    Refresh(false);
    short r = m_Link.Start();
    if (r < 0)
        return r;
    while (m_Link.m_bPending) {
        m_bBusy = true;
        r = m_Link.Process();
        m_bBusy = false;
        if (r < 0)
            return r;
    }
    return m_Link.IsConnected() ? 0 : GSERR_LINK;
}

// The lobby's "join": log in to the lobby server with a name and password (LOBBYAUTHREQUEST; the
// answer arrives in OnAuthReply).
// FUNCTION: MULTIPLAYER 0x10039380
short GameLobbyRemote::Join(char *name, void *password)
{
    if (!m_bOpen)
        return GSERR_STATE;
    CopyName(m_Name, name, sizeof(m_Name));
    short r = m_Handler.MakeAuthRequest(&m_Msg, 0, name, (const char *)password);
    if (r < 0)
        return r;
    return m_Link.Send(&m_Msg);
}

// Clears the list and asks the server to (re)send it (LOBBYACTIVATE with the notify flag).
// FUNCTION: MULTIPLAYER 0x100393e0
short GameLobbyRemote::Refresh(bool notify)
{
    short r = CGSLobby::Refresh(notify);
    if (r < 0)
        return r;
    if (!m_Link.IsReady())
        return GSERR_STATE;
    r = m_Handler.MakeActivate(&m_Msg, 0, notify);
    if (r < 0)
        return r;
    return m_Link.Send(&m_Msg);
}

// FUNCTION: MULTIPLAYER 0x10039440
short GameLobbyRemote::OnSessionNew(CGSLinkMsg *msg)
{
    if (!m_bNotify)
        return 0;
    m_Info.Clear();
    short r = m_Handler.GetSessionNew(msg, &m_Info);
    if (r < 0)
        return r;
    m_Session.Clear();
    CopyName(m_Session.m_Name, m_Info.m_Name, sizeof(m_Session.m_Name));
    CopyName(m_Session.m_Addr, m_Info.m_Host, sizeof(m_Session.m_Addr));
    CopyName(m_Session.m_Host, m_Link.GetPeer(), sizeof(m_Session.m_Host));
    m_Session.m_nPort = m_Info.m_nPort;
    m_Session.m_nMaxPlayers = m_Info.m_nMaxPlayers;
    m_Session.m_nMaxSpectators = m_Info.m_nMaxSpectators;
    m_Session.m_nCountA = 0;
    m_Session.m_nCountB = 0;
    m_Session.m_bPassword = m_Info.m_bPassword;
    m_Session.m_bLocked = m_Info.m_bLocked;
    m_Session.m_nStart = m_Info.m_nStart;
    m_Session.m_nAge = GSTime() - m_Session.m_nStart;
    m_Session.m_nEnd = m_Info.m_nEnd;
    m_Session.m_nDeadline = 0;
    m_Session.m_nLeft = 0;
    m_Session.m_bTimed = false;
    CopyName(m_Session.m_Game, m_Info.m_Game, sizeof(m_Session.m_Game));
    CopyName(m_Session.m_Info, m_Info.m_Info, sizeof(m_Session.m_Info));
    CGSAddress *addr = m_Link.GetAddress();
    CGSSessionList *list = &m_List;
    CGSSession *s = list->Find(m_Session.m_Name, m_Session.m_Host);
    if (s) {
        m_Session.m_nRevision = s->m_nRevision + 1;
        m_Session.m_nId = s->m_nId;
        GSLog("(!)Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), m_Session.m_Name);
        s->Copy(&m_Session);
        NotifyUpdate(s);
        return 0;
    }
    int id = list->m_nNextId++;
    m_Session.m_nId = id;
    GSLog("Session New(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), m_Session.m_Name);
    NotifyNew(&m_Session);
    list->Add(&m_Session);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039660
short GameLobbyRemote::OnSessionRemoved(CGSLinkMsg *msg)
{
    char name[0x21];
    if (m_bNotify) {
        short r = m_Handler.GetSessionRemoved(msg, name);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(name, m_Link.GetPeer());
        if (s) {
            CGSAddress *addr = m_Link.GetAddress();
            GSLog("Session Remove(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), name);
            NotifyGone(s);
            m_List.Remove(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039710
short GameLobbyRemote::OnPlayerNew(CGSLinkMsg *msg)
{
    char data[0x10];
    char player[0x10];
    char session[0x21];
    bool flag;
    if (m_bNotify) {
        short r = m_Handler.GetPlayerNew(msg, player, session, &flag);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(session, m_Link.GetPeer());
        if (s) {
            memset(data, 0, sizeof(data));
            if (s->AddPlayer(player, data, flag)) {
                s->m_nRevision++;
                CGSAddress *addr = m_Link.GetAddress();
                GSLog("Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), session);
                NotifyUpdate(s);
            }
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100397f0
short GameLobbyRemote::OnPlayerRemoved(CGSLinkMsg *msg)
{
    char player[0x10];
    char session[0x21];
    if (m_bNotify) {
        short r = m_Handler.GetPlayerRemoved(msg, player, session);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(session, m_Link.GetPeer());
        if (s && s->RemovePlayer(player)) {
            s->m_nRevision++;
            CGSAddress *addr = m_Link.GetAddress();
            GSLog("Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), session);
            NotifyUpdate(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100398b0
short GameLobbyRemote::OnMasterChanged(CGSLinkMsg *msg)
{
    char session[0x21];
    char player[0x21];
    if (m_bNotify) {
        short r = m_Handler.GetMasterChanged(msg, player, session);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(session, m_Link.GetPeer());
        if (s) {
            CopyName(s->m_Addr, player, sizeof(s->m_Addr));
            s->m_nRevision++;
            CGSAddress *addr = m_Link.GetAddress();
            GSLog("Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), session);
            NotifyUpdate(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039970
short GameLobbyRemote::OnSessionLocked(CGSLinkMsg *msg)
{
    char session[0x21];
    bool locked;
    if (m_bNotify) {
        short r = m_Handler.GetSessionLocked(msg, session, &locked);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(session, m_Link.GetPeer());
        if (s) {
            s->m_bLocked = locked;
            s->m_nStart = GSTime();
            s->m_nRevision++;
            CGSAddress *addr = m_Link.GetAddress();
            GSLog("Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), session);
            NotifyUpdate(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039a30
short GameLobbyRemote::OnSessionInfo(CGSLinkMsg *msg)
{
    char session[0x21];
    char info[0x80];
    if (m_bNotify) {
        short r = m_Handler.GetSessionInfo(msg, session, info);
        if (r < 0)
            return r;
        CGSSession *s = m_List.Find(session, m_Link.GetPeer());
        if (s) {
            CopyName(s->m_Info, info, sizeof(s->m_Info));
            s->m_nRevision++;
            CGSAddress *addr = m_Link.GetAddress();
            GSLog("Session Update(%s:%d) > %s\n", addr->GetString(), addr->GetPort(), session);
            NotifyUpdate(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039b00
short GameLobbyRemote::OnPingReply(CGSLinkMsg *msg)
{
    int id;
    int time;
    if (!m_bNotify)
        return 0;
    short r = m_Handler.GetPingReply(msg, &id, &time);
    if (r < 0)
        return r;
    if (id != m_nPingId || time != (int)m_nPingTime)
        return 0;
    unsigned int ping = m_Timer.Elapsed() - m_nPingTime;
    if (ping > 2000)
        return 0;
    int n = m_List.m_nCount;
    for (int i = 0; i < n; i++) {
        CGSSession *s = m_List.Get(i);
        if (s) {
            s->m_nPing = ping;
            NotifyPlayers(s);
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039bd0
short GameLobbyRemote::OnAuthReply(CGSLinkMsg *msg)
{
    bool ok;
    char name[0x10];
    short result;
    short r = m_Handler.GetAuthReply(msg, &ok, name, &result);
    if (r < 0)
        return r;
    if (!m_Link.IsReady()) {
        if (result >= 0) {
            m_Link.m_bAuthenticated = true;
            CopyName(m_Name, name, sizeof(m_Name));
        }
        NotifyJoin(result, ok);
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10039ca0
void GameLobbyRemote::OnMessage(CGSLinkService *svc, CGSLinkMsg *msg)
{
    GSLog("Remote Lobby Message : ");
    m_Handler.Dump(msg);
    short r;
    switch (msg->m_nType) {
    case 0x65:
        r = OnSessionNew(msg);
        break;
    case 0x6a:
        r = OnMasterChanged(msg);
        break;
    case 0x67:
        r = OnPlayerNew(msg);
        break;
    case 0x68:
        r = OnPlayerRemoved(msg);
        break;
    case 0x6b:
        r = OnSessionInfo(msg);
        break;
    case 0x6c:
        r = OnSessionLocked(msg);
        break;
    case 0x66:
        r = OnSessionRemoved(msg);
        break;
    case 0x6e:
        r = OnPingReply(msg);
        break;
    case 0x70:
        r = OnAuthReply(msg);
        break;
    default:
        return;
    }
    if (r < 0) {
        GSLog("Error in message. Disconnecting remote lobby.\n");
        OnDisconnect(&m_Link);
        m_Link.Disconnect();
        m_Link.Stop();
    }
}

// FUNCTION: MULTIPLAYER 0x10039dc0
int GSStartup()
{
    WSADATA data;
    CSimpleCrypt::Init();
    return WSAStartup(0x101, &data) ? GSERR_FAILED : 0;
}

// FUNCTION: MULTIPLAYER 0x10039230
// ??_GGameLobbyRemote

// The vtordisp thunks of the IGSLobbyCore slots (compiler-generated).
// FUNCTION: MULTIPLAYER 0x10039120
// ?Configure@CGSLobby@@$4PPPPPPPM@FCIA@AEFPAVCGSLobbySettings@@@Z

// FUNCTION: MULTIPLAYER 0x10039130
// ?Open@CGSLobby@@$4PPPPPPPM@FCIA@AEFXZ

// FUNCTION: MULTIPLAYER 0x10039140
// ?Process@CGSLobby@@$4PPPPPPPM@FCIA@AEFXZ

// FUNCTION: MULTIPLAYER 0x10039150
// ?Shutdown@CGSLobby@@$4PPPPPPPM@FCIA@AEFXZ
