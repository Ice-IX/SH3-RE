// GSLobby.cpp - the game-service library's lobby base (Multiplayer.act, 0x10041d70-0x10042233, between
// GSString.cpp and GSTimerBase.cpp).  No __FILE__: the file name and every name are FITTED.  An abstract lobby
// (vftable 0x10054db4, IGSLobby vftable 0x10054d90, vbtable 0x10054ddc) with the virtual base IGSLobbyCore
// (vftable 0x10054da4 in it, at +0x95fc with its vtordisp at +0x95f8): the lobby settings (GSLobbySettings.cpp),
// the configured/open/notify flags, the session list of the next object (64 records of 0x254 bytes), a name,
// the high-resolution timer (GSTimer.cpp) and the callback.  Configure/Open/Process/Shutdown check the flags and
// call the derived lobby's Do* implementation; the Notify* members forward the session events to the callback.
// The LAN and ubi.com lobbies (GameLobbyLan.cpp, GameLobbyRemote.cpp) derive from it.  No /GS
// (docs/multiplayer.md).  Declarations: GSLobby.h.
#include "../../../Kernel/Kernel.h"

#include "GSLobby.h"

// FUNCTION: MULTIPLAYER 0x10041d70
CGSLobby::~CGSLobby()
{
}

// FUNCTION: MULTIPLAYER 0x10041dc0
short CGSLobby::Process()
{
    if (!m_bOpen)
        return GSERR_STATE;
    return DoProcess();
}

// FUNCTION: MULTIPLAYER 0x10041de0
short CGSLobby::Shutdown()
{
    if (!m_bOpen)
        return GSERR_STATE;
    short r = DoShutdown();
    m_bNotify = false;
    m_List.Reset();
    GSClearString(m_Name);
    m_bOpen = false;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10041e30
short CGSLobby::SetCallback(IGSLobbyCallback *cb)
{
    if (!cb)
        return GSERR_NOARG;
    m_pCallback = cb;
    return 0;
}

short CGSLobby::Start()
{
    return 0;
}

short CGSLobby::Stop()
{
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10041e50
short CGSLobby::SetName(char *name, void *unused)
{
    CopyName(m_Name, name, sizeof(m_Name));
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10041e70
short CGSLobby::Refresh(bool notify)
{
    if (!m_bOpen)
        return GSERR_STATE;
    m_bNotify = notify;
    m_List.Reset();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10041ea0
void CGSLobby::NotifyJoin(short result, bool ok)
{
    if (m_pCallback)
        m_pCallback->OnJoin(result, ok, m_Name);
}

// FUNCTION: MULTIPLAYER 0x10041ed0
void CGSLobby::NotifyNew(CGSSession *s)
{
    if (!m_bNotify)
        return;
    s->m_bTimed = s->m_nEnd != 0;
    s->m_nLeft = s->m_nEnd - GSTime();
    if (m_pCallback)
        m_pCallback->OnSessionNew(s);
}

// FUNCTION: MULTIPLAYER 0x10041f20
void CGSLobby::NotifyGone(CGSSession *s)
{
    if (m_bNotify && m_pCallback)
        m_pCallback->OnSessionGone(s);
}

// FUNCTION: MULTIPLAYER 0x10041f60
void CGSLobby::NotifyUpdate(CGSSession *s)
{
    if (!m_bNotify)
        return;
    s->m_bTimed = s->m_nEnd != 0;
    s->m_nAge = GSTime() - s->m_nStart;
    s->m_nLeft = s->m_nEnd - GSTime();
    if (m_pCallback)
        m_pCallback->OnSessionUpdate(s);
}

// FUNCTION: MULTIPLAYER 0x10041fc0
void CGSLobby::NotifyPlayers(CGSSession *s)
{
    if (m_bNotify && m_pCallback)
        m_pCallback->OnSessionPlayers(s->m_nId, s->m_n4C);
}

// FUNCTION: MULTIPLAYER 0x10041ff0
void CGSLobby::NotifyClosed()
{
    if (m_pCallback)
        m_pCallback->OnClosed();
}

// FUNCTION: MULTIPLAYER 0x10042030
CGSLobby::CGSLobby()
{
    m_bConfigured = false;
    m_bOpen = false;
    m_bNotify = false;
    m_pCallback = 0;
    GSClearString(m_Name);
    m_List.Reset();
}

// FUNCTION: MULTIPLAYER 0x10042140
short CGSLobby::Configure(CGSLobbySettings *settings)
{
    if (!settings)
        return GSERR_NOARG;
    if (m_bOpen)
        return GSERR_STATE;
    if (settings->GetType() != GS_SETTINGS_LOBBY)
        return GSERR_NOARG;
    short r = DoConfigure(settings);
    if (r < 0)
        return r;
    m_Settings.Copy(settings);
    m_bConfigured = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100421b0
short CGSLobby::Open()
{
    if (m_bOpen)
        return GSERR_STATE;
    if (!m_bConfigured)
        return GSERR_STATE;
    m_bNotify = false;
    m_Timer.Reset();
    m_List.Reset();
    GSClearString(m_Name);
    short r = DoOpen();
    if (r < 0)
        return r;
    m_bOpen = true;
    return 1;
}

// FUNCTION: MULTIPLAYER 0x100420e0
// ??_GCGSLobby

// The vtordisp thunks of the IGSLobbyCore slots (compiler-generated).
// FUNCTION: MULTIPLAYER 0x10042010
// ?Process@CGSLobby@@$4PPPPPPPM@A@AEFXZ

// FUNCTION: MULTIPLAYER 0x10042020
// ?Shutdown@CGSLobby@@$4PPPPPPPM@A@AEFXZ

// FUNCTION: MULTIPLAYER 0x10042220
// ?Configure@CGSLobby@@$4PPPPPPPM@A@AEFPAVCGSLobbySettings@@@Z

// FUNCTION: MULTIPLAYER 0x10042230
// ?Open@CGSLobby@@$4PPPPPPPM@A@AEFXZ
