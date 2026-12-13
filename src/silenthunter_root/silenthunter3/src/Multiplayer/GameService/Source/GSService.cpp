// GSService.cpp - two small classes of the game-service library (Multiplayer.act, 0x10045f20-0x100461e6,
// the object after GSNames.cpp and before the CRT's thunks).  No __FILE__: the file name and every name
// are FITTED.  Both derive from the library's item base (GameServer.cpp's CGSItem: ctor 0x10041af0,
// destructor 0x10041b20, vftable 0x10054d88).  CGSTask (vftable 0x100553bc) adds three words;
// CGSService (vftable 0x100553e0) adds the virtual base IGSService (vftable 0x100553d0 in it, vbtable
// 0x100553f8, a vtordisp at +0x24): Configure/Start/Process/Stop check the state flags and call the
// derived class's implementation.  The 0x1d8-byte record (GSLobbyInfo.h, vftable 0x10054f68) has its ??_E
// 0x10046170 here (below).  The declarations are in GSService.h (shared with GSLink.cpp).  No /GS (docs/multiplayer.md).
#include "GameService.h"
#include "GSService.h"

// FUNCTION: MULTIPLAYER 0x10045f20
CGSTask::CGSTask()
{
    m_n1C = 0;
    m_n20 = 0;
    m_n24 = 0;
}

// FUNCTION: MULTIPLAYER 0x10045f40
CGSTask::~CGSTask()
{
}

// FUNCTION: MULTIPLAYER 0x10045f50
void CGSTask::Release()
{
    Purge();
}

// FUNCTION: MULTIPLAYER 0x10045f90
CGSService::~CGSService()
{
}

// FUNCTION: MULTIPLAYER 0x10045fc0
short CGSService::Process()
{
    if (!m_bStarted)
        return GSERR_STATE;
    return DoProcess();
}

// FUNCTION: MULTIPLAYER 0x10045fe0
short CGSService::Stop()
{
    if (!m_bStarted)
        return GSERR_STATE;
    short r = DoStop();
    m_bStarted = false;
    return r;
}

// FUNCTION: MULTIPLAYER 0x10046020
CGSService::CGSService()
{
    m_bConfigured = false;
    m_bStarted = false;
}

// FUNCTION: MULTIPLAYER 0x100460c0
short CGSService::Configure(void *settings)
{
    if (!settings)
        return GSERR_NOARG;
    if (m_bStarted)
        return GSERR_STATE;
    short r = DoConfigure(settings);
    if (r < 0)
        return r;
    m_bConfigured = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10046100
short CGSService::Start()
{
    if (m_bStarted)
        return GSERR_STATE;
    if (!m_bConfigured)
        return GSERR_STATE;
    short r = DoStart();
    if (r < 0)
        return r;
    m_bStarted = true;
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10046130
void CGSService::Release()
{
    if (m_bStarted)
        Stop();
}

// FUNCTION: MULTIPLAYER 0x10045f60
// ??_GCGSTask

// FUNCTION: MULTIPLAYER 0x10046070
// ??_GCGSService

// The vtordisp thunks of the IGSService slots (compiler-generated; `this` is adjusted by the vtordisp at -4).
// FUNCTION: MULTIPLAYER 0x10046000
// ?Process@CGSService@@$4PPPPPPPM@A@AEFXZ

// FUNCTION: MULTIPLAYER 0x10046010
// ?Stop@CGSService@@$4PPPPPPPM@A@AEFXZ

// FUNCTION: MULTIPLAYER 0x10046150
// ?Configure@CGSService@@$4PPPPPPPM@A@AEFPAX@Z

// FUNCTION: MULTIPLAYER 0x10046160
// ?Start@CGSService@@$4PPPPPPPM@A@AEFXZ

#include "GSLobbyInfo.h"

// FITTED: an array of the 0x1d8-byte records.  The object ends with CGSLobbyInfo's vector deleting destructor
// ??_E 0x10046170: the TU that emits the class's vftable (GSLobbyInfo.cpp) defines ??_E only as a weak alias of
// its ??_G; a `new CGSLobbyInfo[n]` emits the strong ??_E (the full vector form), which wins and stays in this
// object.  The function that held the array new is unreferenced (/OPT:REF dropped it); its name and form are
// not attested (an unused inline one emits nothing: twelfth pass).
CGSLobbyInfo *GSNewLobbyInfos(int n)
{
    return new CGSLobbyInfo[n];
}

// FUNCTION: MULTIPLAYER 0x10046170
// ??_ECGSLobbyInfo
