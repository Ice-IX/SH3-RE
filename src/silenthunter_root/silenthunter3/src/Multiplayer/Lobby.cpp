// Lobby.cpp - CLobby, the session list of a game-service lobby (Multiplayer.act,
// 0x10007850-0x10007ea0; no __FILE__ string: the file name is a reconstruction, the class name is
// attested by its Trace texts).  The master creates it (IMaster::CreateLobby); it opens a LAN or
// ubi.com lobby of the game-service library, receives its callbacks (IGSLobbyCallback, +4) and keeps
// the sessions it announces (up to 64).  No /GS (docs/multiplayer.md).
#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"

#define MPERR_FAILED       (-1000)

// The game-service lobby: GSLobby.h (IGSLobby, CGSLobbySettings; the factories are GameLobbyLan.cpp's and
// GameLobbyRemote.cpp's).
#include "GameService/Source/GSLobby.h"

// --- the lobby ---

#include "Lobby.h"             // ILobby, CLobby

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
    return m_pLobby->Join((char *)session, password);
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
void CLobby::OnSessionUpdate(SGSSessionInfo *info)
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
void CLobby::OnSessionPlayers(int id, int ping)   // ping: the session's m_n4C (the library: players; C9)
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
void CLobby::OnClosed()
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
        OnClosed();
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
void CLobby::OnSessionNew(SGSSessionInfo *info)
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
void CLobby::OnSessionGone(SGSSessionInfo *info)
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
