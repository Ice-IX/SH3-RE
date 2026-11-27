// GSLink.cpp - the game-service library's client link service (Multiplayer.act, 0x100443a0-0x10044b05, the
// object before GSResult.cpp).  No __FILE__: the file name and every name are FITTED.  A CGSService
// (GSService.h; vftable 0x10054f88, IGSService vftable 0x10054f78, vbtable 0x10054fac, the virtual base at
// +0x2f70 with its vtordisp at +0x2f6c) that keeps one TCP link to a server: a 4 KB receive fifo, the link,
// a message (0x1d8.. class of the object before, +0x1074), a callback, a millisecond timer with the last
// receive and send times (a keep-alive message every 30 s, a time-out after 120 s), the peer's address
// string, the two ciphers of the send and receive direction and a 0x820-byte packet buffer.  Its settings
// record (type 0xc3b6: an address and a port) derives from the lobby settings' base (GSLobbySettings.cpp;
// the deleting destructor is ICF-folded with 0x10038600).  Declarations: GSLink.h.  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSLink.h"
#include "../../../Stability/Stability.h"

// FUNCTION: MULTIPLAYER 0x100443a0
int CGSLinkSettings::GetType()
{
    return GS_SETTINGS_LINK;
}

// FUNCTION: MULTIPLAYER 0x100443b0
void CGSLinkSettings::Copy(CGSLinkSettings *from)
{
    if (!from)
        return;
    m_nPort = from->m_nPort;
    CopyName(m_Addr, from->m_Addr, sizeof(m_Addr));
}

// FUNCTION: MULTIPLAYER 0x100443e0
CGSLinkSettings::CGSLinkSettings()
{
    m_nPort = 0;
    GSClearString(m_Addr);
}

// FITTED (where it is defined): ICF-folded with GSLobbySettings.cpp's destructor 0x10038650 (not annotated).
CGSLinkSettings::~CGSLinkSettings()
{
}

// FUNCTION: MULTIPLAYER 0x10044410
CGSLinkService::~CGSLinkService()
{
}

// FUNCTION: MULTIPLAYER 0x10044490
void CGSLinkService::ResetState()
{
    m_bConnected = false;
    m_b25 = false;
    m_nLastSend = 0;
    m_nLastRecv = 0;
    m_Fifo.Clear();
    m_SendCrypt.Reset();
    m_RecvCrypt.Reset();
    GSClearString(m_Peer);
}

// FUNCTION: MULTIPLAYER 0x100444e0
short CGSLinkService::DoConfigure(void *settings)
{
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100444f0
short CGSLinkService::DoStart()
{
    m_Timer.Reset();
    ResetState();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044550
short CGSLinkService::SetCallback(IGSLinkCallback *cb)
{
    m_pCallback = cb;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044560
char *CGSLinkService::GetPeer()
{
    return m_Peer;
}

// FUNCTION: MULTIPLAYER 0x100445b0
CGSLinkService::CGSLinkService()
{
    m_Fifo.Init(m_RecvBuf, sizeof(m_RecvBuf));
    m_pCallback = 0;
    m_Timer.Reset();
    ResetState();
}

// FUNCTION: MULTIPLAYER 0x100446d0
short CGSLinkService::DoProcess()
{
    short r = KeepAlive();
    if (r < 0)
        return r;
    r = Receive();
    if (r < 0)
        return r;
    r = Dispatch();
    if (r < 0)
        return r;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044700
short CGSLinkService::Connect(CGSSocket *link)
{
    if (!link)
        return GSERR_NOARG;
    if (!m_bStarted)
        return GSERR_STATE;
    if (m_bConnected)
        return GSERR_STATE;
    ResetState();
    m_Link.Attach(link);
    if (!m_Link.SetOption(1, 0))
        return GSERR_CONNECT;
    m_Link.SetOption(2, 0);
    CopyName(m_Peer, m_Link.m_Addr.GetString(), sizeof(m_Peer));
    m_nLastRecv = m_nLastSend = m_Timer.Elapsed();
    m_bConnected = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100447b0
bool CGSLinkService::IsConnected()
{
    if (!m_bStarted)
        return false;
    return m_bConnected;
}

// FUNCTION: MULTIPLAYER 0x100447c0
bool CGSLinkService::IsReady()
{
    if (!m_bStarted)
        return false;
    if (!m_bConnected)
        return false;
    return m_b25;
}

// FUNCTION: MULTIPLAYER 0x100447e0
short CGSLinkService::Disconnect()
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (m_bConnected)
        m_Link.Close();
    ResetState();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044810
CGSAddress *CGSLinkService::GetAddress()
{
    return &m_Link.m_Addr;
}

// FUNCTION: MULTIPLAYER 0x10044820
short CGSLinkService::Receive()
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (m_bConnected) {
        int n = m_Link.Recv(m_Packet, 0x800);
        bool ok;
        if (n < 0)
            ok = m_Link.IsPending();
        else if (n == 0)
            ok = false;
        else
            ok = m_Fifo.Write(m_Packet, n);
        if (!ok) {
            if (m_pCallback)
                m_pCallback->OnDisconnect(this);
            Disconnect();
        }
    }
    return 0;
}

// STUB (97%: the original pushes edi before the fifo address load; the loop forms of item 6 tried).
// FUNCTION: MULTIPLAYER 0x100448a0
short CGSLinkService::Dispatch()
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (!m_bConnected)
        return 0;
    {
    top:
        for (;;) {
            int n = m_Fifo.GetCount();
            if (n < 0)
                goto fail;
            if (n == 0)
                break;
            n = m_Msg.ReadMsg(m_Fifo.GetBuffer(), n, &m_RecvCrypt);
            if (n < 0)
                goto fail;
            if (n == 0)
                break;
            if (!m_Fifo.Read(0, n))
                goto fail;
            m_nLastRecv = m_Timer.Elapsed();
            CGSLinkMsg *msg = &m_Msg;      // FITTED: the message pointer in edi
            if (msg->m_nType != 1 && m_pCallback)
                m_pCallback->OnMessage(this, msg);
            goto top;
        }
    }
done:
    return 0;
fail:
    if (m_pCallback)
        m_pCallback->OnDisconnect(this);
    Disconnect();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044950
short CGSLinkService::Send(CGSLinkMsg *msg)
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (!m_bConnected)
        return GSERR_LINK;
    if (!msg)
        return GSERR_NOARG;
    int n = msg->WriteMsg(m_Packet, sizeof(m_Packet), &m_SendCrypt);
    if (n < 0)
        return GSERR_PACK;
    if (n != m_Link.Send(m_Packet, n)) {
        if (m_pCallback)
            m_pCallback->OnDisconnect(this);
        Disconnect();
        return GSERR_LINK;
    }
    m_nLastSend = m_Timer.Elapsed();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10044a00
short CGSLinkService::DoStop()
{
    if (m_bConnected && m_bStarted)
        Disconnect();
    ResetState();
    return 0;
}

// (the failure block written twice, as cl tail-merges it: one more IL reference, item 20; with one shared
// block the second time test and the failure call take other scratch registers)
// FUNCTION: MULTIPLAYER 0x10044a70
short CGSLinkService::KeepAlive()
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (!m_bConnected)
        return 0;
    unsigned int t = m_Timer.Elapsed();
    if (t - m_nLastRecv > 120000) {
        if (m_pCallback)
            m_pCallback->OnDisconnect(this);
        Disconnect();
        return 0;
    }
    if (t - m_nLastSend > 30000) {
        m_nLastSend = t;
        m_Msg.Clear();
        m_Msg.Make(0, 1, 0);
        if (Send(&m_Msg) < 0) {
            if (STAB_SEL(m_bConnected ? m_pCallback : 0, m_pCallback))    // MP-208: Send has already reported and dropped the link
                m_pCallback->OnDisconnect(this);
            Disconnect();
            return 0;
        }
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100446b0
// ??_GCGSLinkService

// The vtordisp thunks of the inherited IGSService slots (compiler-generated).
// FUNCTION: MULTIPLAYER 0x10044570
// ?Configure@CGSService@@$4PPPPPPPM@CPEI@AEFPAX@Z

// FUNCTION: MULTIPLAYER 0x10044580
// ?Start@CGSService@@$4PPPPPPPM@CPEI@AEFXZ

// FUNCTION: MULTIPLAYER 0x10044590
// ?Process@CGSService@@$4PPPPPPPM@CPEI@AEFXZ

// FUNCTION: MULTIPLAYER 0x100445a0
// ?Stop@CGSService@@$4PPPPPPPM@CPEI@AEFXZ
