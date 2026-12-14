// ServerPlayer.cpp - a player as the game server keeps it (game-service library, Multiplayer.act;
// the constructor 0x100456b0 holds the first references to its __FILE__ string, lines 27-31).
// Reconstruction: only the file name is attested; every other name is ours.
#include "GameService.h"

// One connected player on the server side: its TCP link, the server's UDP socket (m_pServer) and
// the player's registered UDP address (m_TimerA), 10000-byte buffers for the incoming TCP stream
// (Poll appends what arrives to m_pSendFifo despite the reconstructed name), the three ciphers,
// name, id and statistics.  m_nState is the connection state read by the server: 1 accepted, 3
// registered (messages are posted to it from 3 on), 4 UDP confirmed (unreliable messages are
// sent from 4 only); 0 dropped.  m_bSpectator marks a spectator.  Poll results: 0 data, 1 socket error,
// 2 closed by the peer, 3 buffer full.
// Times (m_nLastRecv, m_nCreated) are the server timer's milliseconds: last message received and creation.
// Sending: reliable over the TCP link, unreliable as a UDP datagram to the registered address.
// Every packet is encrypted with the player's cipher for its direction (CSimpleCrypt).


// FUNCTION: MULTIPLAYER 0x100456b0
ServerPlayer::ServerPlayer(short id, int unused, void *server, int param)
{
    m_nId = id;
    m_pLink = &m_Link;
    m_pServer = server;
    CopyName(m_Name, "<unknown>", 0x10);
    m_nLastRecv = m_nCreated = param;
    m_pSendBuf = (char *)EngAlloc(10000, __FILE__, __LINE__);
    m_pRecvBuf = (char *)EngAlloc(10000, __FILE__, __LINE__);

    m_pSendFifo = new(__FILE__, __LINE__) SByteFifo;
    m_pRecvFifo = new(__FILE__, __LINE__) SByteFifo;
    m_pSendFifo->Init(m_pSendBuf, 10000);
    m_pRecvFifo->Init(m_pRecvBuf, 10000);
    m_nState = 0;
    m_nLastState = 0;
    m_bUdpAddr = false;
    m_QueueA.Reset();
    m_QueueB.Reset();
    memset(m_Info, 0, sizeof(m_Info));
    memset(&m_Stats, 0, sizeof(m_Stats));
}

// Views of the other library objects (ours).

#include "GSMessage.h"           // CStaticMessage::WriteMsg 0x1003ef00

char g_GSPacket[0x1000];                                        // 0x1006c060 (.bss after GSResult.cpp's timer)
void GSLog(const char *fmt, ...);                               // 0x10041430

// FUNCTION: MULTIPLAYER 0x10045830
bool ServerPlayer::Send(char *data, int size, bool reliable)
{
    int sent = -1;
    if (reliable) {
        if (m_pLink)
            sent = m_pLink->Send(data, size);
    } else {
        if (m_nState != 4)
            return true;
        if (m_pServer)
            sent = ((CGSSocket *)m_pServer)->SendTo(data, size, &m_TimerA);
    }
    return sent == size ? true : false;
}

// FUNCTION: MULTIPLAYER 0x10045890
bool ServerPlayer::Post(CStaticMessage *msg)
{
    if (m_nState < 3)
        return true;
    int n;
    if (msg->m_bReliable)
        n = msg->WriteMsg(g_GSPacket, 0x1000, true, &m_QueueA);
    else
        n = msg->WriteMsg(g_GSPacket, 0x1000, false, &m_QueueC);
    if (n <= 0)
        return false;
    return Send(g_GSPacket, n, msg->m_bReliable);
}

// FUNCTION: MULTIPLAYER 0x10045900
void ServerPlayer::SetName(char *name)
{
    CopyName(m_Name, name, 0x10);
}

// FUNCTION: MULTIPLAYER 0x10045920
void ServerPlayer::SetFlag(bool flag)
{
    m_bSpectator = flag;
}

// FUNCTION: MULTIPLAYER 0x10045930
void ServerPlayer::SetState(int state)
{
    m_nState = state;
    if (state)
        m_nLastState = state;
}

// FUNCTION: MULTIPLAYER 0x10045950
int ServerPlayer::Poll()
{
    int n = m_pLink->Recv(g_GSPacket, 0x1000);
    if (n < 0) {
        GSLog("Socket error :%d", m_pLink->GetError());
        return 1;
    }
    if (n == 0)
        return 2;
    return m_pSendFifo->Write(g_GSPacket, n) ? 0 : 3;
}

// FUNCTION: MULTIPLAYER 0x100459b0
void ServerPlayer::SetInfo(void *info)
{
    if (info)
        memcpy(m_Info, info, sizeof(m_Info));
}

// FUNCTION: MULTIPLAYER 0x100459d0
void ServerPlayer::SetStats(SPlayerStats *stats)
{
    if (stats)
        m_Stats = *stats;
}

// FUNCTION: MULTIPLAYER 0x10045a00
ServerPlayer::~ServerPlayer()
{
    delete m_pSendFifo;
    delete m_pRecvFifo;
    EngFree(m_pSendBuf);
    EngFree(m_pRecvBuf);
}

// FUNCTION: MULTIPLAYER 0x10045a80
// ??_GServerPlayer
