// IcfFolds.cpp - FITTED (not recovered source), for the functional from-source build only
// (re/tools/dll_recipes.py 'multiplayer'; docs/dll-rebuild/P12.md).  It has no annotations: the byte-level
// layouts (re/layouts/multiplayer*.py) neither compile nor splice it.
//
// The original's link folded (/OPT:ICF) these empty out-of-line destructors into one `ret`
// (0x100085e0, the address sh3match binds to Master::DeleteMe), so no object of the original holds a
// copy under their own names and their home TU is not known.  The TUs that destroy such objects declare
// them out of line (Client.cpp, Lobby.cpp, Pages.h, GameServer.h) and call them; this object defines
// them, empty, under the names those calls use.  Minimal views (the name and the destructor only):
// an empty non-virtual destructor reads and writes nothing, so the members are not needed.

// Client.cpp's SPlayerId (0x20 bytes; SessionInfo.cpp has the class's other members)
struct SPlayerId
{
    ~SPlayerId();
};

SPlayerId::~SPlayerId()
{
}

// Client.cpp's CSessionDesc (0x1c0 bytes; SessionInfo.cpp)
class CSessionDesc
{
public:
    ~CSessionDesc();
};

CSessionDesc::~CSessionDesc()
{
}

// Lobby.cpp's CSession (0x178 bytes; SessionInfo.cpp)
class CSession
{
public:
    ~CSession();
};

CSession::~CSession()
{
}

// Pages.h's records (Replay.cpp / PageNetSession.cpp)
class CPageRecord
{
public:
    ~CPageRecord();
};

CPageRecord::~CPageRecord()
{
}

struct SPagePlayer
{
    ~SPagePlayer();
};

SPagePlayer::~SPagePlayer()
{
}

struct SPageSession
{
    ~SPageSession();
};

SPageSession::~SPageSession()
{
}

// GameServer.h's SGameResult (0x114 bytes; GSResult.cpp)
struct SGameResult
{
    ~SGameResult();
};

SGameResult::~SGameResult()
{
}

// Two getters the original folded with other one-instruction bodies, so they have no copy of their own
// either (and adding them to their classes' TUs would move the byte-level layouts' code):
// CPageBase::GetC (Pages.h; folded with SByteFifo::GetCount 0x1003eb00, `mov eax, [ecx+0xc]`) and
// SByteFifo::GetBuffer (GameService.h / GSLink.h; folded with CPageBase::GetId 0x1000c090, `mov eax, [ecx+4]`).
// Views: the vptr and the members up to the one returned.
class CPageBase
{
public:
    virtual int GetC();
    int m_nId;                  // +0x04
    int m_nB;                   // +0x08
    int m_nC;                   // +0x0C
};

int CPageBase::GetC()
{
    return m_nC;
}

class SByteFifo
{
public:
    virtual ~SByteFifo();
    char *GetBuffer();
    char *m_pBuf;               // +0x04
};

char *SByteFifo::GetBuffer()
{
    return m_pBuf;
}
