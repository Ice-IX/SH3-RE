// PageNetSession.cpp - the network-session page of the multiplayer controllers (Multiplayer.act,
// 0x1000c540-; vftable 0x1004fa60, the global of .CRT$XCU slot 5, 0x1005b890).  A separate TU from
// the page base: its constructor calls CPageBase::CPageBase without knowing its registers (esi
// keeps `this`).  No __FILE__: the file name and the names are reconstructions ("PageNetSession"
// is attested as a string).  No /GS, no /EHsc (docs/multiplayer.md).
//
// The network game's state machine (GetC; Poll dispatches on it):
//   0 idle                         1 browsing the LAN session list (PollConnecting)
//   2 joining a LAN session        3 joining a ubi.com session (PollJoining)
//   4 hosting via ubi.com, waiting for the lobby registration (PollJoined)
//   5 in the session, before the start: player list kept up to date (PollHosting)
//   6 just left a session (CheckServer)
//   7 start requested, waiting for start barrier 0 (PollStarting)
//   8 loading: exchanging PlayerSettings.cfg / themap.map (PollLoading)
//   9 game running (PollRunning)
// Requests (OnMessage msg): 0 leave the current state, 1 open the LAN lobby, 2 join a LAN
// session, 3 join a ubi.com session, 4 host on the LAN, 5 host through ubi.com, 6 start the game,
// 0x130 save the session files (state 9 only).
// GetB holds the last result: 666 (0x29A) ok, 667 (0x29B) failed / busy, the client's disconnect
// code, or the lobby's error codes (5001 no ubi.com lobby, 5003 hosting failed, 5007 client
// creation or connection failed, 5008 server creation failed, 5011 connection lost).
// Every host also runs a client connected to its own server on 127.0.0.1, so host and guests go
// through the same client code.  When the game starts, MessageNet is set up with the player's slot
// as its machine/world number, the host's slot as the object server, and the session's random
// seed, and the game's message traffic is recorded to <data>/replay.tmp.
#include <stdio.h>
#include "Pages.h"
#include "../FileManager/FileManager.h"
#include "../Stability/Stability.h"
// FUNCTION: MULTIPLAYER 0x1000c540
CPageNetSession::CPageNetSession()
{
    memset(m_Sessions, 0, sizeof(m_Sessions));
    for (int i = 0; i < PAGE_MAX_PLAYERS; i++) {
        m_PlayersA[i] = 0;
        m_PlayersB[i] = 0;
    }
    m_nPlayersB = 0;
    m_nPlayersA = 0;
    m_nSessions = 0;
    m_pX = 0;
    m_pCallback = 0;
    m_pDownload = 0;
    m_nY = 0;
}

// FUNCTION: MULTIPLAYER 0x1000c5f0
void CPageNetSession::SetCallback(IPageCallback *cb)
{
    m_pCallback = cb;
}

// FUNCTION: MULTIPLAYER 0x1000c600
void CPageNetSession::SetC(int c)
{
    int old = GetC();
    CPageBase::SetC(c);
    if (m_pCallback)
        m_pCallback->OnChanged(old, c, GetB());
}

// FUNCTION: MULTIPLAYER 0x1000c640
unsigned int CPageNetSession::GetSessionCount()
{
    return m_nSessions;
}

// FUNCTION: MULTIPLAYER 0x1000c650
CPageRecord *CPageNetSession::GetSession(int i)
{
    return m_Sessions[i];
}

// FUNCTION: MULTIPLAYER 0x1000c660
CPageRecord *CPageNetSession::GetX()
{
    return m_pX;
}

// FUNCTION: MULTIPLAYER 0x1000c670
CPageRecord *CPageNetSession::FindSession(int id)
{
    for (unsigned int i = 0; i < m_nSessions; i++)
        if (m_Sessions[i] && m_Sessions[i]->m_nId == id)
            return m_Sessions[i];
    return 0;
}

// FUNCTION: MULTIPLAYER 0x1000c6b0
unsigned int CPageNetSession::GetPlayerCount(bool b)
{
    if (b)
        return m_nPlayersB;
    return m_nPlayersA;
}

// FUNCTION: MULTIPLAYER 0x1000c6d0
SPagePlayer *CPageNetSession::GetPlayer(int i, bool b)
{
    if (b)
        return m_PlayersB[i];
    return m_PlayersA[i];
}

// FUNCTION: MULTIPLAYER 0x1000c700
int CPageNetSession::GetY()
{
    return m_nY;
}

// FUNCTION: MULTIPLAYER 0x1000c710
SPagePlayer *CPageNetSession::FindPlayer(int id, bool b)
{
    unsigned int i;
    if (b) {
        for (i = 0; i < m_nPlayersB; i++)
            if (m_PlayersB[i] && m_PlayersB[i]->m_nId == id)
                return m_PlayersB[i];
    } else {
        for (i = 0; i < m_nPlayersA; i++)
            if (m_PlayersA[i] && m_PlayersA[i]->m_nId == id)
                return m_PlayersA[i];
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x1000c7a0
void CPageNetSession::ClearPlayersB()
{
    for (unsigned int i = 0; i < m_nPlayersB; i++) {
        if (m_PlayersB[i]) {
            delete m_PlayersB[i];
            m_PlayersB[i] = 0;
        }
    }
    m_nPlayersB = 0;
}

// The master's objects, queried through its runtime class (our names).
// FUNCTION: MULTIPLAYER 0x1000c800
int GetConnection(sRuntimeInstance *client)
{
    if (!client) {
        IMaster *m = QueryMaster();
        if (!m)
            return 0;
        client = m->GetClient();
        if (!client)
            return 0;
    }
    return client->Message(0xAB0440BA, 0, 0);
}

// FUNCTION: MULTIPLAYER 0x1000c860
ILobby *GetLobby(IMaster *m)
{
    if (!m) {
        m = QueryMaster();
        if (!m)
            return 0;
    }
    return m->GetLobby();
}

// FUNCTION: MULTIPLAYER 0x1000c8b0
CLobbyRemote *GetRemoteLobby(IMaster *m)
{
    if (!m) {
        m = QueryMaster();
        if (!m)
            return 0;
    }
    return m->GetRemoteLobby();
}

// State 3: wait for the ubi.com lobby to join the session, then connect the client to its host.
// (logic complete; the original inlines both master queries (GetRuntimeClass cached in edi, `this`
// in ebx); ours calls the second QueryMaster out of line, and with QueryMaster __forceinline it
// keeps `this` in edi and spills it; `int`/`short` result forms tried)
// FUNCTION: MULTIPLAYER 0x1000c900
void CPageNetSession::PollJoining(int dt)
{
    int err;
    IMaster *m = QueryMaster();
    CLobbyRemote *r;
    if (!m || (r = m->GetRemoteLobby()) == 0)
        err = 0x1389;
    else if (r->GetState() >= 8) {
        if (r->GetState() != 9)
            return;
        if (!InitNet(0, 0, 1))
            goto fail;
        IMaster *m2 = QueryMaster();
        if (m2->CreateClient() < 0) {
            OnMessage(0, 0);
            SetB(0x138f);
            return;
        }
        MsgNet::GetDefaultMessenger()->SetTransport((MsgNet::INetTransport *)m2->GetClientCallback());   // the client's net callback, see Master.cpp
        IClientConnection *c = (IClientConnection *)GetConnection(0);
        short res = c->Connect((int)r->m_Session.m_szAltAddr, (unsigned short)r->m_Session.m_Game.m_nPort, (int)r->m_szUser, (int)r->m_Session.m_szPassword, 0);
        // a connection error (-1100..-1106) on the first address: try the host's other address
        if (res >= -1106 && res <= -1100)
            res = c->Connect((int)r->m_Session.m_szAddr, (unsigned short)r->m_Session.m_Game.m_nPort, (int)r->m_szUser, (int)r->m_Session.m_szPassword, 0);
        if (res < 0) {
            SetB(res);
            OnMessage(0, 0);
            return;
        }
        SetC(2);
        return;
    } else
        err = r->GetError();
    SetB(err);
fail:
    OnMessage(0, 0);
}

// State 2 (our name): wait for the joined client's session description, then start the network
// and enter the session (state 5).
// FUNCTION: MULTIPLAYER 0x1000cad0
void CPageNetSession::PollLobby(int dt)
{
    IClientConnection *cn = QueryConnection();
    IClientPlayers *pl = QueryPlayers();
    if (!cn || !cn->IsConnected() || !pl) {
        int code;
        STAB_ORIG(cn->GetDisconnectReason(&code, 0)) STAB_DO(if (cn) cn->GetDisconnectReason(&code, 0); else code = 0x1393)    // MP-28: no client: "connection lost"
        SetB(code);
        OnMessage(0, 0);
        return;
    }
    if (!cn->IsJoined())
        return;
    if (pl->GetMe()->m_nId == 0)
        return;
    if (!pl->GetMaster())
        return;
    if (!InitNet(0, 0, 1)) {
        OnMessage(0, 0);
        return;
    }
    SetC(5);
}

// State 6: back to the LAN list (1), unless a ubi.com hosting/join helper is still running; with
// a ubi.com lobby the state is left once more (back to idle).
// FUNCTION: MULTIPLAYER 0x1000cc20
void CPageNetSession::CheckServer(int arg)
{
    IMaster *m = QueryMaster();
    CLobbyRemote *r;
    if (!m)
        r = 0;
    else
        r = m->GetRemoteLobby();
    if (r && r->IsInLan())
        return;
    SetC(1);
    if (r)
        OnMessage(0, 0);
}

// State 7 (our name): wait for the start barrier (all players reached barrier 0 and its
// release time passed; GetB is 667 meanwhile), then load.
// FUNCTION: MULTIPLAYER 0x1000cca0
void CPageNetSession::PollStarting(int dt)
{
    IMaster *m = QueryMaster();
    IClientConnection *cn = QueryConnection();
    IClientBarriers *bar = QueryBarriers();
    IClientPlayers *pl = QueryPlayers();
    if (cn && cn->IsJoined() && pl) {
        if (m && bar && m_pDownload) {
            if (bar->IsBarrierSet(0))
                SetB(0x29b);
            else
                SetC(8);
            return;
        }
        SetB(0x29b);
        OnMessage(0, 0);
        return;
    }
    SetB(0x1393);
    OnMessage(0, 0);
}

// State 8 (our name): load the game; when it is ready, hand it to the master and run.  "Ready"
// = every file transfer complete (and a ubi.com hosting helper finished).
// FUNCTION: MULTIPLAYER 0x1000ce50
void CPageNetSession::PollLoading(int dt)
{
    IMaster *m = QueryMaster();
    IClientConnection *cn = QueryConnection();
    if (cn && cn->IsJoined()) {
        if (m && m_pDownload) {
            m_pDownload->Update(dt);
            MsgNet::GetDefaultMessenger()->Update();
            if (!m_pDownload->IsComplete())
                return;
            CLobbyRemote *r = GetRemoteLobby(0);
            if (r) {
                if (r->IsInLan() && r->GetState() != 2)
                    return;
                m->ReleaseRemoteLobby();
            }
            m->ReleaseDownload(m_pDownload);
            SetC(9);
            return;
        }
        SetB(0x29b);
        OnMessage(0, 0);
        return;
    }
    SetB(0x1393);
    OnMessage(0, 0);
}

// Request 1: open the LAN lobby and ask for its session list.
// FUNCTION: MULTIPLAYER 0x1000cfb0
bool CPageNetSession::Connect(int arg)
{
    if (GetC() != 0)
        return false;
    IMaster *m = QueryMaster();
    if (m->CreateLobby(0) < 0)
        return false;
    ILobby *l = GetLobby(m);
    if (l)
        l->Refresh(1);
    SetC(1);
    SetB(666);
    return true;
}

// Request 2 (our name): join a LAN session of the list (the entry's value is the session ID; its
// name and text are the user and the password).  The session records are CPageRecords (FITTED cast).
// FUNCTION: MULTIPLAYER 0x1000d050
bool CPageNetSession::Request2(SPageEntry *e)
{
    if (GetC() != 1)
        return false;
    if (!e)
        return false;
    CPageRecord *s = 0;
    for (unsigned int i = 0; i < m_nSessions; i++)
        if (((CPageRecord *)m_Sessions[i])->m_nId == e->m_nValue) {
            s = (CPageRecord *)m_Sessions[i];
            break;
        }
    if (!s)
        return false;
    IMaster *m = QueryMaster();
    if (m->CreateClient() < 0)
        return false;
    MsgNet::GetDefaultMessenger()->SetTransport((MsgNet::INetTransport *)m->GetClientCallback());
    IClientConnection *cn = QueryConnection();
    if (cn->Connect((int)s->m_szA1, (unsigned short)s->m_n19C, (int)e->m_Name, (int)e->m_Text, 0) < 0) {
        m->ReleaseClient();
        return false;
    }
    SetC(2);
    SetB(0x29a);
    return true;
}

// Request 3 (our name): join a session of the ubi.com lobby.
// FUNCTION: MULTIPLAYER 0x1000d1e0
bool CPageNetSession::Request3(SPageEntry *e)
{
    if (GetC() != 0) {
        SetB(0x29b);
        return false;
    }
    IMaster *m = QueryMaster();
    CLobbyRemote *r = m ? m->GetRemoteLobby() : 0;
    if (!r || !e || !e->m_nValue) {
        SetB(0x29b);
        return false;
    }
    if (!OnMessage(1, 0)) {
        SetB(0x29b);
        return false;
    }
    int res = r->Join((SRemoteSession *)e->m_nValue, e->m_Text);
    if (res != 0x29a) {
        SetB(res);
        return false;
    }
    SetC(3);
    SetB(0x29a);
    return true;
}

// Request 4 (our name): host a LAN session described by the record, join it as a client and
// wait (at most 32 master actions) for the session description.
// FUNCTION: MULTIPLAYER 0x1000d2e0
bool CPageNetSession::Request4(SPageEntry *e)
{
    CPageRecord *rec = (CPageRecord *)e;
    if (GetC() != 1)
        return false;
    if (!rec)
        return false;
    if (!rec->Format())
        return false;
    if (!InitNet(0, 0, 1))
        return false;
    IMaster *m = QueryMaster();
    SServerInfo *si = m->NewSessionInfo();
    si->maxPlayers = rec->m_nMaxPlayers;
    si->flags = 0;
    strcpy(si->game, rec->m_sz173);
    strcpy(si->info, rec->m_szPassword);
    strcpy(si->password, rec->m_szDesc);
    strcpy(si->version, rec->m_szName);
    strcpy(si->name, "SH3PC1.4");
    si->port = rec->GetPort();
    if (m->CreateServer(si, 1) < 0) {
        SetB(0x1390);
        m->DeleteSessionInfo(si);
        return false;
    }
    m->DeleteSessionInfo(si);
    if (m->CreateClient() < 0) {
        m->ReleaseServer();
        return false;
    }
    MsgNet::GetDefaultMessenger()->SetTransport((MsgNet::INetTransport *)m->GetClientCallback());
    int port = rec->GetPort();
    IClientConnection *cn = (IClientConnection *)GetConnection(0);
    if (cn->Connect((int)"127.0.0.1", port, (int)rec->m_sz173, (int)rec->m_szPassword, 0) < 0) {
        m->ReleaseClient();
        m->ReleaseServer();
        return false;
    }
    SetC(5);
    IClientPlayers *pl = (IClientPlayers *)GetClientInterface(0);
    int i = 0;
    if (pl) {
top:     // FITTED: the goto keeps the wait loop top-tested (codegen-recipes item 6)
        while (pl->GetMe()->m_nId == 0 && !pl->GetMaster() && i < 32) {
            ((sController *)GetMasterInstance())->Action(0);
            i++;
            goto top;
        }
    }
    SetB(0x29a);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000d540
void CPageNetSession::ClearSessions()
{
    for (unsigned int i = 0; i < m_nSessions; i++) {
        if (m_Sessions[i]) {
            delete m_Sessions[i];
            m_Sessions[i] = 0;
        }
    }
    m_nSessions = 0;
    if (m_pX) {
        delete m_pX;
        m_pX = 0;
    }
}

// FUNCTION: MULTIPLAYER 0x1000d5c0
void CPageNetSession::ClearPlayers()
{
    // the players' interface is queried and not used
    IMaster *m = QueryMaster();
    if (m) {
        sRuntimeInstance *c = m->GetClient();
        if (c)
            c->Message(0xAB0550BA, 0, 0);
    }
    for (unsigned int i = 0; i < m_nPlayersA; i++) {
        SPagePlayer *p = m_PlayersA[i];
        if (!p)
            continue;
        for (unsigned int j = 0; j < m_nPlayersB; j++) {
            if (m_PlayersB[j] && m_PlayersB[j]->m_nOwner == p->m_nId) {
                m_PlayersB[j]->m_bLeft = true;
                break;
            }
        }
        delete m_PlayersA[i];
        m_PlayersA[i] = 0;
    }
    m_nPlayersA = 0;
    m_nY = 0;
    NextId();
}

// Copy the joined players to the second list (our name): the slot comes from the client.  The
// second list is the roster of the started game; its entries are marked m_bLeft when a player
// drops out later (ClearPlayers).
// FUNCTION: MULTIPLAYER 0x1000d6c0
void CPageNetSession::CopyPlayers()
{
    IClientPlayers *pl = QueryPlayers();
    ClearPlayersB();
    for (unsigned int i = 0; i < m_nPlayersA; i++) {
        SPagePlayer *p = new SPagePlayer;
        SPagePlayer *src = m_PlayersA[i];
        p->m_b22 = src->m_b22;
        p->m_b20 = src->m_b20;
        p->m_b21 = src->m_b21;
        strcpy(p->m_szName, src->m_szName);
        strcpy(p->m_sz10, src->m_sz10);
        p->m_nId = pl->GetSlotById((unsigned short)src->m_nId);
        p->m_n28 = src->m_n28;
        p->m_bLeft = false;
        p->m_b24 = false;
        p->m_nOwner = src->m_nId;
        m_PlayersB[i] = p;
    }
    m_nPlayersB = m_nPlayersA;
}

// Start recording the game to <data>/replay.tmp (our name): the recorder sits between the
// messenger and the client's network callback, with the session seed stored in the replay.
// FUNCTION: MULTIPLAYER 0x1000d810
void CPageNetSession::StartRecording(int arg)
{
    IMaster *m = QueryMaster();
    MsgNet::IMessenger *msg = MsgNet::GetDefaultMessenger();
    MsgNet::IIDManager *idm = MsgNet::GetDefaultIDManager();
    CReplayMux *rec = m->CreateRecorder();
    rec->SetSourceA((MsgNet::INetTransport *)m->GetClientCallback());    // the client's net callback (Master.cpp)
    CReplayWriter *rd = m->CreateWriterA();
    char name[1024];
    sprintf(name, "%s/replay.tmp", GetDataPath());
    rd->Open(name, arg, false);
    rec->SetSourceB(0);
    rec->SetSourceC(0);
    rec->SetMachine(idm->GetLocalMachine());
    msg->SetTransport((MsgNet::INetTransport *)rec);
}

// State 1 (our name): rebuild the session list from the LAN lobby when it changed (sessions of
// this version only; records of sessions still listed are kept).
// (98%: the inline memcmp loads ecx = 9 before the two pointers; the original after.  Length forms,
// operand order, the test form and the literal's first use tried)
// FUNCTION: MULTIPLAYER 0x1000d8f0
void CPageNetSession::PollConnecting(int dt)
{
    IMaster *m = QueryMaster();
    ILobby *l = m ? m->GetLobby() : 0;
    if (!l) {
        OnMessage(0, 0);
        return;
    }
    if (!l->IsChanged())
        return;
    l->SetChanged(0);
    int n = l->GetSessionCount();
    CPageRecord *list[PAGE_MAX_SESSIONS];
    int count = 0;
    for (int i = 0; i < n; i++) {
        CSession *ls = l->GetSession(i);
        if (ls->m_bStarted)
            continue;
        if (memcmp(ls->m_Info, "SH3PC1.4", 9))
            continue;
        CPageRecord *r = 0;
        for (unsigned int j = 0; j < m_nSessions; j++)
            if (m_Sessions[j] && ((CPageRecord *)m_Sessions[j])->m_nId == ls->m_nId) {
                list[count++] = r = (CPageRecord *)m_Sessions[j];
                m_Sessions[j] = 0;
                break;
            }
        if (!r)
            r = list[count++] = new CPageRecord;
        r->m_b190 = ls->m_bStarted != 0;
        strcpy(r->m_szDesc, ls->m_Address);
        strcpy(r->m_szA1, ls->m_Version);
        STAB_SEL(StabCopy(r->m_szName, ls->m_Name, sizeof r->m_szName), strcpy(r->m_szName, ls->m_Name));    // MP-02 (hardening)
        r->m_nId = ls->m_nId;
        r->m_nMaxPlayers = ls->m_nMaxPlayers;
        r->m_n184 = ls->m_nFlags;
        r->m_n1A0 = ls->m_nPing;
        r->m_n19C = ls->m_nPort;
        r->m_n18C = 0;
        r->m_b183 = !r->Parse();
        r->m_b191 = ls->m_bLocked != 0;
    }
    ClearSessions();
    for (int k = 0; k < count; k++)
        m_Sessions[k] = (CPageRecord *)list[k];
    m_nSessions = count;
    NextId();
}

// The game's player list (our name): rebuild it from the client's players when the connection
// reports a change; the master's own entry becomes Y.
// FUNCTION: MULTIPLAYER 0x1000db50
void CPageNetSession::PollGame(int dt)
{
    IClientConnection *cn = QueryConnection();
    IClientPlayers *pl = QueryPlayers();
    if (!cn->IsChanged())
        return;
    cn->SetChanged(0);
    SPagePlayer *list[PAGE_MAX_PLAYERS];
    unsigned int count = 0;
    SPlayerId *cp = 0;
    int it = pl->BeginPlayers(&cp);
    if (it != -1) {
        while (cp) {
            for (unsigned int i = 0; i < m_nPlayersA; i++)
                if (m_PlayersA[i] && cp->m_nId == m_PlayersA[i]->m_nId) {
                    list[count] = m_PlayersA[i];
                    m_PlayersA[i] = 0;
                    goto found;
                }
            list[count] = new SPagePlayer;
found:
            strcpy(list[count]->m_szName, cp->m_Name);
            list[count]->m_n28 = cp->m_nPing;
            list[count]->m_nId = cp->m_nId;
            count++;
            pl->NextPlayer(&cp, (int *)it);           // the iterator is a heap int (CClient::BeginPlayers)
        }
        pl->EndPlayers(it);
    }
    ClearPlayers();
    for (unsigned int k = 0; k < count; k++)
        m_PlayersA[k] = list[k];
    m_nPlayersA = count;
    int id = pl->GetMyId();
    for (unsigned int j = 0; j < m_nPlayersA; j++)
        if (m_PlayersA[j]->m_nId == id) {
            m_nY = (int)m_PlayersA[j];
            break;
        }
    NextId();
}

// State 5 (our name): in the session before the start: keep the disconnect reason in GetB and
// follow the player list while joined; leave otherwise.
// (eighth pass: matches with the __forceinline queries of Pages.h)
// FUNCTION: MULTIPLAYER 0x1000dda0
void CPageNetSession::PollHosting(int dt)
{
    IClientConnection *cn = QueryConnection();
    IClientPlayers *pl = QueryPlayers();
    if (cn) {
        int code;
        cn->GetDisconnectReason(&code, 0);
        SetB(code);
        if (pl && cn->IsJoined()) {
            PollGame(dt);
            return;
        }
    }
    OnMessage(0, 0);
}

// State 9: the game runs while the client is joined; otherwise leave.
// FUNCTION: MULTIPLAYER 0x1000deb0
void CPageNetSession::PollRunning(int dt)
{
    IMaster *m = QueryMaster();
    sRuntimeInstance *c;
    IClientConnection *cn;
    if (m && (c = m->GetClient()) != 0 && (cn = (IClientConnection *)c->Message(0xAB0440BA, 0, 0)) != 0
        && cn->IsJoined()) {
        PollGame(dt);
        return;
    }
    OnMessage(0, 0);
}

// Leave the current state (request 0): release what the state holds and fall back (recursively
// through the ubi.com lobby states).
// FUNCTION: MULTIPLAYER 0x1000df40
bool CPageNetSession::Leave(int arg)
{
    IMaster *m;
    ILobby *l;
    CLobbyRemote *r;
    switch (GetC()) {
    case 0:
        return false;
    case 1:
        SetC(0);
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        if (l)
            l->Refresh(0);
        if (m)
            m->ReleaseLobby();
        return true;
    case 2:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        if (m)
            m->ReleaseClient();
        if (l)
            l->Refresh(1);
        r = GetRemoteLobby(0);
        SetC(1);
        if (r) {
            r->Leave();
            Leave(0);
        }
        return true;
    case 4:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        if (m) {
            m->ReleaseClient();
            m->ReleaseServer();
            m->ReleaseLobby();
        }
        r = GetRemoteLobby(0);
        if (r)
            r->Leave();
        SetC(0);
        return true;
    case 3:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        Reset();
        if (m) {
            m->ReleaseClient();
            m->ReleaseServer();
        }
        if (l)
            l->Refresh(1);
        SetC(1);
        r = GetRemoteLobby(0);
        if (r) {
            r->Leave();
            Leave(0);
        }
        return true;
    case 5:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        Reset();
        if (m) {
            m->ReleaseClient();
            m->ReleaseServer();
        }
        if (l)
            l->Refresh(1);
        r = GetRemoteLobby(0);
        if (r)
            r->Leave();
        SetC(6);
        return true;
    case 6:
        SetC(1);
        if (GetRemoteLobby(0))
            OnMessage(0, 0);
        return true;
    case 7:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        Reset();
        if (m) {
            if (m_pDownload) {
                m->ReleaseDownload(m_pDownload);
                m_pDownload = 0;
            }
            m->ReleaseClient();
            m->ReleaseServer();
        }
        STAB_ORIG(l->Refresh(1)) STAB_DO(if (l) l->Refresh(1))    // MP-28
        SetC(1);
        if (GetRemoteLobby(0))
            Leave(0);
        return true;
    case 8:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        l = GetLobby(m);
        Reset();
        if (m) {
            if (m_pDownload) {
                m->ReleaseDownload(m_pDownload);
                m_pDownload = 0;
            }
            m->ReleaseClient();
            m->ReleaseServer();
        }
        if (l)
            l->Refresh(1);
        SetC(1);
        if (GetRemoteLobby(0))
            Leave(0);
        return true;
    case 9:
        ClearPlayers();
        ClearSessions();
        m = QueryMaster();
        Reset();
        if (m) {
            m->ReleaseClient();
            m->ReleaseServer();
            STAB_ORIG(GetLobby(m)->Refresh(1)) STAB_DO(if (GetLobby(m)) GetLobby(m)->Refresh(1))    // MP-28
        }
        SetC(1);
        if (GetRemoteLobby(0))
            Leave(0);
        return true;
    }
    return false;
}

// Request 5 (our name): host a session through the ubi.com lobby: start the server and the
// client as Request4 does, then announce the session to the lobby.
// FUNCTION: MULTIPLAYER 0x1000e4b0
bool CPageNetSession::Request5(SPageEntry *e)
{
    CPageRecord *rec = (CPageRecord *)e;
    if (!rec)
        return false;
    IMaster *m = QueryMaster();
    CLobbyRemote *r;
    if (!m)
        r = 0;
    else
        r = m->GetRemoteLobby();
    if (!rec->Format())
        return false;
    if (!InitNet(0, 0, 1))
        return false;
    STAB_RETV(!r, (SetB(0x29b), false)) if (r->GetState() && !OnMessage(1, 0)) {    // MP-28: no remote lobby: fail at the dereference (1.4b 0x1000e546), after Format/InitNet as 1.4b
        SetB(0x138b);
        return false;
    }
    if (GetC() != 1)
        return false;
    m = QueryMaster();
    SServerInfo *si = m->NewSessionInfo();
    si->maxPlayers = rec->m_nMaxPlayers;
    si->flags = 0;
    strcpy(si->game, rec->m_sz173);
    strcpy(si->info, rec->m_szPassword);
    strcpy(si->password, rec->m_szDesc);
    strcpy(si->version, rec->m_szName);
    strcpy(si->name, "SH3PC1.4");
    si->port = rec->GetPort();
    if (m->CreateServer(si, 0) < 0) {
        SetB(0x138b);
        m->DeleteSessionInfo(si);
        OnMessage(0, 0);
        return false;
    }
    m->DeleteSessionInfo(si);
    if (m->CreateClient() < 0) {
        SetB(0x138f);
        m->ReleaseServer();
        OnMessage(0, 0);
        return false;
    }
    MsgNet::GetDefaultMessenger()->SetTransport((MsgNet::INetTransport *)m->GetClientCallback());
    int port = rec->GetPort();
    IClientConnection *cn = (IClientConnection *)GetConnection(0);
    if (cn->Connect((int)"127.0.0.1", port, (int)rec->m_sz173, (int)rec->m_szPassword, 0) < 0) {
        SetB(0x138f);
        m->ReleaseClient();
        m->ReleaseServer();
        OnMessage(0, 0);
        return false;
    }
    SRemoteSession rs(rec->m_n19C);
    strncpy(rs.m_szName, rec->m_szName, 0x21);
    rs.m_nMaxPlayers = rec->m_nMaxPlayers;
    rs.m_nPlayers = 0;
    strncpy(rs.m_szPassword, rec->m_szPassword, 0x11);
    rs.m_Game.m_nMode = rec->m_n194;
    rs.m_Game.m_nType = rec->m_n198;
    rs.m_Game.m_n8 = rec->m_szPassword[0] != 0;
    strncpy(rs.m_szHost, rec->m_sz173, 0x21);
    if (r->StartLan(&rs) != 0x29a) {
        SetB(0x138f);
        m->ReleaseClient();
        m->ReleaseServer();
        OnMessage(0, 0);
        return false;
    }
    SetC(4);
    SetB(0x29a);
    return true;
}

// The start parameters of request 6 (FITTED).
struct SStartParams
{
    int m_nHumans;              // +0x0
    int m_nMySlot;              // +0x4
    int m_nMasterSlot;          // +0x8
    int m_nC;                   // +0xC
};

// Request 6 (our name): start the game in state 5: fill the start parameters, start the network
// and the recording, seed the random generator and set up the download of the settings and the map.
// Every player sends its own PlayerSettings.cfg; the player that has the map (HasMap) sends
// themap.map to all; in master mode 2 both are only expected.  Then barrier 0 is set.
// FUNCTION: MULTIPLAYER 0x1000e860
bool CPageNetSession::Request6(SPageEntry *e)
{
    SStartParams *sp = (SStartParams *)e;
    if (GetC() != 5) {
        SetB(-1000);
        return false;
    }
    IMaster *m = QueryMaster();
    if (!sp || !m) {
        SetB(0x29b);
        return false;
    }
    IClientPlayers *pl = QueryPlayers();
    CSessionDesc *sd = STAB_SEL(pl ? pl->GetSession() : 0, pl->GetSession());    // MP-28
    IClientBarriers *bar = QueryBarriers();
    if (!sd || !bar) {
        SetB(0x29b);
        return false;
    }
    CLobbyRemote *r = GetRemoteLobby(0);
    if (r && r->IsInLan())
        r->Leave();
    sp->m_nC = 0;
    sp->m_nHumans = pl->GetPlayerCount();
    sp->m_nMasterSlot = pl->GetMasterSlot();
    sp->m_nMySlot = pl->GetMySlot();
    CopyPlayers();
    if (!InitNet(sp->m_nMySlot, sp->m_nMySlot, sp->m_nMasterSlot == sp->m_nMySlot))
        return false;
    StartRecording(CClient::FromSession(sd)->m_nStartParam);
    if (!sp->m_nHumans)
        Trace("PageNetSession: Action: Error! No human players!");
    RandomSeed(CClient::FromSession(sd)->m_nStartParam);
    m_pDownload = m->CreateDownload();
    if (!m_pDownload) {
        OnMessage(0, 0);
        return false;
    }
    if (m->GetMode() == 2)
        m_pDownload->AddFile("Data/Cfg/PlayerSettings.cfg");
    else
        m_pDownload->Send("Data/Cfg/PlayerSettings.cfg", 0);
    if (!pl->IsMaster() || m->GetMode() == 2)
        m_pDownload->AddFile("Data/Cfg/themap.map");
    else
        m_pDownload->Load("Data/Cfg/themap.map", 0);
    if (bar->SetBarrier(0) < 0)
        return false;
    SetC(7);
    SetB(0x29a);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000eb40
bool CPageNetSession::OnMessage(int msg, int arg)
{
    switch (msg) {
    case 0:
        return Leave(arg);
    case 1:
        return Connect(arg);
    case 2:
        return Request2((SPageEntry *)arg);
    case 3:
        return Request3((SPageEntry *)arg);
    case 4:
        return Request4((SPageEntry *)arg);
    case 5:
        return Request5((SPageEntry *)arg);
    case 6:
        return Request6((SPageEntry *)arg);
    case 0x130:
        if (GetC() == 9)
            return StartGame(arg);
        break;
    }
    return false;
}

// State 4: joined through the ubi.com lobby; host polling, then wait for the lobby (our names).
// FUNCTION: MULTIPLAYER 0x1000ec20
void CPageNetSession::PollJoined(int dt)
{
    PollHosting(dt);
    if (GetC() != 4)
        return;
    int err;
    IMaster *m = QueryMaster();
    CLobbyRemote *r;
    if (!m || (r = m->GetRemoteLobby()) == 0)
        err = 0x29b;
    else if (r->GetState() != 2 && r->IsInLan()) {
        if (r->GetState() == 9)
            SetC(5);
        return;
    } else
        err = r->GetError();
    SetB(err);
    Leave(0);
}

// FUNCTION: MULTIPLAYER 0x1000ece0
CPageNetSession::~CPageNetSession()
{
    while (GetC())
        Leave(0);
    ClearSessions();
    ClearPlayers();
    ClearPlayersB();
}

// FUNCTION: MULTIPLAYER 0x1000ed30
void CPageNetSession::Poll(int dt)
{
    switch (GetC()) {
    case 0:
        break;
    case 1:
        PollConnecting(dt);
        break;
    case 2:
        PollLobby(dt);
        break;
    case 3:
        PollJoining(dt);
        break;
    case 4:
        PollJoined(dt);
        break;
    case 5:
        PollHosting(dt);
        break;
    case 6:
        CheckServer(dt);
        break;
    case 7:
        PollStarting(dt);
        break;
    case 8:
        PollLoading(dt);
        break;
    case 9:
        PollRunning(dt);
        break;
    default:
        Trace("CMM: Poll(): Unknown state.");
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x1000ee20
// ??_GCPageNetSession
