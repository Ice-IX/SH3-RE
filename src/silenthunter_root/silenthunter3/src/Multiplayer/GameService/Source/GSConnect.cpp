// GSConnect.cpp - the game-service library's connecting link service (Multiplayer.act, 0x10042d60-0x10043097,
// after GSSessionList.cpp).  No __FILE__: the file name and every name are FITTED.  A CGSLinkService (GSLink.h;
// vftable 0x10054e28, IGSService vftable 0x10054e18, vbtable 0x10054e4c, the virtual base at +0x3028) with its
// own settings (an address and a port, +0x2f6c), an address resolver (+0x2ff4) and a pending flag: Start opens
// the link, Process polls the resolver and the link and then attaches the connection (CGSLinkService::Connect);
// failures call the callback's OnDisconnect and close the link.  No /GS (docs/multiplayer.md).
#include "../../../Kernel/Kernel.h"
#include "GSLink.h"

#define GSERR_SETTINGS  (-1010)
#define GSERR_RESOLVE   (-1105)
#define GSERR_LISTEN    (-1106)

// FUNCTION: MULTIPLAYER 0x10042d60
CGSConnectService::~CGSConnectService()
{
}

// FUNCTION: MULTIPLAYER 0x10042db0
short CGSConnectService::DoStop()
{
    if (m_bPending) {
        m_Link.Close();
        m_bPending = false;
    }
    return CGSLinkService::DoStop();
}

// FUNCTION: MULTIPLAYER 0x10042e20
CGSConnectService::CGSConnectService()
{
    m_Link.Reset();
    m_bPending = false;
}

// FUNCTION: MULTIPLAYER 0x10042f00
short CGSConnectService::DoConfigure(void *settings)
{
    CGSLinkSettings *s = (CGSLinkSettings *)settings;
    if (s->GetType() != GS_SETTINGS_LINK)
        return GSERR_SETTINGS;
    short r = CGSLinkService::DoConfigure(s);
    if (r < 0)
        return r;
    m_Settings.Copy(s);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10042f40
short CGSConnectService::DoStart()
{
    short r = CGSLinkService::DoStart();
    if (r < 0)
        return r;
    if (!m_Link.Open(1, 0, 0)) {
        CGSLinkService::DoStop();
        return GSERR_LISTEN;
    }
    m_bPending = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10042f80
short CGSConnectService::Poll()
{
    if (!m_bStarted)
        return GSERR_STATE;
    if (!m_bPending)
        return 0;
    if (!m_Resolver.Lookup(m_Settings.m_Addr, m_Settings.m_nPort)) {
        if (m_pCallback)
            m_pCallback->OnDisconnect(this);
        m_Link.Close();
        m_bPending = false;
        return GSERR_RESOLVE;
    }
    if (!m_Link.Connect(&m_Resolver)) {
        if (m_pCallback)
            m_pCallback->OnDisconnect(this);
        m_Link.Close();
        m_bPending = false;
        return GSERR_CONNECT;
    }
    short r = Connect(&m_Link);
    if (r < 0) {
        if (m_pCallback)
            m_pCallback->OnDisconnect(this);
        m_Link.Close();
        m_bPending = false;
        return r;
    }
    m_bPending = false;
    if (m_pCallback)
        m_pCallback->OnConnected(this);
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10043080
short CGSConnectService::DoProcess()
{
    short r = CGSLinkService::DoProcess();
    if (r < 0)
        return r;
    return Poll();
}

// FUNCTION: MULTIPLAYER 0x10042ea0
// ??_GCGSConnectService

// The vtordisp thunks of the inherited IGSService slots (compiler-generated).
// FUNCTION: MULTIPLAYER 0x10042de0
// ?Configure@CGSService@@$4PPPPPPPM@DAAM@AEFPAX@Z

// FUNCTION: MULTIPLAYER 0x10042df0
// ?Start@CGSService@@$4PPPPPPPM@DAAM@AEFXZ

// FUNCTION: MULTIPLAYER 0x10042e00
// ?Process@CGSService@@$4PPPPPPPM@DAAM@AEFXZ

// FUNCTION: MULTIPLAYER 0x10042e10
// ?Stop@CGSService@@$4PPPPPPPM@DAAM@AEFXZ
