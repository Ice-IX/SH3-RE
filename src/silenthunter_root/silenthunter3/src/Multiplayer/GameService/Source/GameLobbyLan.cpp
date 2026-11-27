// GameLobbyLan.cpp - the game-service LAN lobby (Multiplayer.act; the object starts at 0x10038d20 with
// the factory, the first reference to its __FILE__ string).  Reconstruction: only the file name is
// attested; the factory's new is on line 18.  The class (CGSLobby's LAN lobby): GameLobbyLan.h.
#include "GameLobbyLan.h"
#include "../../../Stability/Stability.h"






// FUNCTION: MULTIPLAYER 0x10038d20
short CreateGameLobbyLan(IGSLobby **lobby)
{
    if (!lobby)
        return GSERR_NOARG;
    *lobby = 0;
    GameLobbyLan *p = new(__FILE__, __LINE__) GameLobbyLan;
    if (!p)
        return GSERR_NOMEM;
    *lobby = p;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038890
short ReleaseGameLobbyLan(void *lobby)
{
    if (!lobby)
        return GSERR_NOARG;
    operator delete(lobby);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038660
GameLobbyLan::~GameLobbyLan()
{
}

// FUNCTION: MULTIPLAYER 0x100386d0
short GameLobbyLan::DoConfigure(CGSLobbySettings *settings)
{
    if (settings->m_nType != 1)
        return GSERR_SETTINGS;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100386f0
short GameLobbyLan::DoOpen()
{
    m_SeekA.SetBroadcast(0x496f);
    m_SeekB.SetBroadcast(0x496e);
    if (!m_Socket.Open(2, 0, 0)) {
        GSLog("Cannot create Lobby Session Seek socket\n");
        return GSERR_LISTEN;
    }
    GSLog("Lobby Session Seek socket OK\n");
    if (!m_Socket.SetOption(1, 0)) {
        GSLog("Cannot set Lobby Session Seek socket in nonblocking mode\n");
        m_Socket.Close();
        return GSERR_SOCKET;
    }
    GSLog("Lobby Session Seek socket set in nonblocking mode OK\n");
    if (!m_Socket.SetOption(3, 1)) {
        GSLog("Cannot set Lobby Session Seek socket to broadcast mode\n");
        m_Socket.Close();
        return GSERR_SOCKET;
    }
    GSLog("Lobby Session Seek socket set to broadcast mode OK\n");
    if (!m_Socket.SetBuffers(0, 0x8000))
        GSLog("Could not change buffers for Lobby Session Seek socket\n");
    m_SeekTimer.Reset();
    m_nSeekTime = 0;
    m_nSeekId = 0;
    m_bJoined = false;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038800
short GameLobbyLan::DoShutdown()
{
    m_Socket.Close();
    m_bJoined = false;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038820
short GameLobbyLan::SetName(char *name, void *unused)
{
    CopyName(m_Name, name, sizeof(m_Name));
    m_bJoined = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100388b0
GameLobbyLan::GameLobbyLan()
{
    m_bRefresh = false;
    m_bJoined = false;
    m_nSeekTime = 0;
    m_nSeekId = 0;
}

// FUNCTION: MULTIPLAYER 0x10038980
short GameLobbyLan::Refresh(bool notify)
{
    short r = CGSLobby::Refresh(notify);
    if (r < 0)
        return r;
    m_bRefresh = true;
    return 0;
}

// Session discovery: once a second (or at once after Refresh) a 32-byte "[SES_SEEK]" packet with a
// sequence id and the send time (ms) is broadcast to UDP ports 18799 and 18798; servers answer
// with "[SES_RPLY]" (GSRegistry.cpp).
// FUNCTION: MULTIPLAYER 0x100389a0
short GameLobbyLan::Seek()
{
    if (!m_bNotify)
        return 0;
    if (m_bRefresh || m_SeekTimer.Elapsed() >= 1000) {
        m_bRefresh = false;
        m_SeekTimer.Reset();
        m_nSeekTime = m_Timer.Elapsed();
        m_nSeekId++;
        memset(m_Seek, 0, 0x20);
        GSStrCpy(m_Seek, "[SES_SEEK]");
        GSPutInt(m_Seek + 0xa, m_nSeekId);
        GSPutInt(m_Seek + 0xe, m_nSeekTime);
        if (m_Socket.SendTo(m_Seek, 0x20, &m_SeekA) != 0x20)
            return GSERR_SEND;
        if (m_Socket.SendTo(m_Seek, 0x20, &m_SeekB) != 0x20)
            return GSERR_SEND;
    }
    return 0;
}

// Reads up to 20 answers per call; only answers of exactly the reply size that echo the last
// seek's id and time are accepted.
// FUNCTION: MULTIPLAYER 0x10038d70
short GameLobbyLan::Receive()
{
    unsigned int now = m_Timer.Elapsed();
    for (int i = 0; i < 20; i++) {
        int n = m_Socket.RecvFrom(m_Recv, 0x800, &m_From);
        if (n != g_nGSSessionHead + g_nGSSessionPlayers + 0x20) {
            if (n < 0)
                return m_Socket.IsPending() ? 0 : GSERR_RECV;
            GSLog("Incorrect sessionseek reply message (size) from (%s:%d)\n", m_From.GetString(), m_From.GetPort());
        } else {
            int c = GSStrCmp(m_Recv, "[SES_RPLY]");
            unsigned int id = GSGetInt(m_Recv + 0xa);
            unsigned int t = GSGetInt(m_Recv + 0xe);
            if (c == 0 && id == m_nSeekId && t == m_nSeekTime)
                OnSession(m_Recv + 0x20, 0x7e0, now);
            else
                GSLog("Incorrect sessionseek reply message (data) from (%s:%d)\n", m_From.GetString(), m_From.GetPort());
        }
    }
    return 0;
}

// One answer: the session is identified by name and sender address; its ping is the time since
// the seek was sent.  Known sessions are updated (callback only when their change counter moved),
// new ones get the next list id and are announced to the callback.
// FUNCTION: MULTIPLAYER 0x10038ab0
short GameLobbyLan::OnSession(char *buf, int size, unsigned int time)
{
    if (!m_bNotify)
        return 0;
    if (m_Session.Pack(buf, size, false) < g_nGSSessionHead)
        return GSERR_SETTINGS;
    const char *from = m_From.GetString();
    CopyName(m_Session.m_Host, from, sizeof(m_Session.m_Host));
    int ping = m_Timer.Elapsed() - m_nSeekTime;
    CGSSessionList *list = &m_List;    // FITTED: the list address in ebp (item 20)
    CGSSession *s = list->Find(m_Session.m_Name, from);
    if (s) {
        if (m_Session.m_n238 != s->m_n238) {
            GSClearString(m_Session.m_Key);
            m_Session.m_nId = s->m_nId;
            m_Session.m_n4C = ping;
            GSLog("Session Update(%s:%d) > %s\n", from, m_From.GetPort(), m_Session.m_Name);
            s->Copy(&m_Session);
            NotifyUpdate(s);
        } else {
            s->m_n4C = ping;
            NotifyPlayers(s);
        }
        s->m_n23C = time;
        return 0;
    }
    GSClearString(m_Session.m_Key);
    int id = list->m_n8++;             // FITTED: the increment before the id store
    m_Session.m_nId = id;
    m_Session.m_n4C = ping;
    m_Session.m_nAge = GSTime() - m_Session.m_nStart;
    GSLog("Session New(%s:%d) > %s\n", from, m_From.GetPort(), m_Session.m_Name);
    m_Session.m_n23C = time;
    STAB_ORIG(NotifyNew(&m_Session)) STAB_DO(if (!list->Add(&m_Session)) return 0)    // MP-205: a session the full list cannot hold is not announced (again and again)
    STAB_ORIG(list->Add(&m_Session)) STAB_DO(NotifyNew(&m_Session))    // MP-205
    return 0;
}

// Sessions not heard of within the session timeout (3000 ms, GSSession.cpp) are removed.
// FUNCTION: MULTIPLAYER 0x10038c70
short GameLobbyLan::Expire()
{
    if (m_bNotify) {
        unsigned int now = m_Timer.Elapsed();
        for (int i = 0; i < m_List.m_nCount; i++) {
            CGSSession *s = m_List.Get(i);
            if (s && now - s->m_n23C > g_nGSSessionTimeout) {
                GSLog("Session Removed > %s\n", s->m_Name);
                NotifyGone(s);
                s->m_bValid = false;
            }
        }
        m_List.Purge();
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038eb0
short GameLobbyLan::DoProcess()
{
    if (m_bJoined) {
        NotifyJoin(0, 0);
        m_bJoined = false;
    }
    Seek();
    short r = Receive();
    if (r < 0)
        return r;
    r = Expire();
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10038960
// ??_GGameLobbyLan

// The vtordisp thunks of the IGSLobbyCore slots (compiler-generated).
// FUNCTION: MULTIPLAYER 0x10038850
// ?Configure@CGSLobby@@$4PPPPPPPM@PDI@AEFPAVCGSLobbySettings@@@Z

// FUNCTION: MULTIPLAYER 0x10038860
// ?Open@CGSLobby@@$4PPPPPPPM@PDI@AEFXZ

// FUNCTION: MULTIPLAYER 0x10038870
// ?Process@CGSLobby@@$4PPPPPPPM@PDI@AEFXZ

// FUNCTION: MULTIPLAYER 0x10038880
// ?Shutdown@CGSLobby@@$4PPPPPPPM@PDI@AEFXZ
