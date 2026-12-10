// GSLobbyStub.cpp - NOT recovered source: the functional stand-in for the ubi.com game-service SDK
// (user decision QUESTIONS.md Q10 c: "the ubi.com online part becomes a graceful stub that keeps LAN
// play"; docs/dll-rebuild/P12.md lists exactly what is stubbed).  Functional from-source build only
// (re/tools/dll_recipes.py 'multiplayer'); no annotations, so the byte-level layouts neither compile nor
// splice it.
//
// The original links the third-party SDK (0x100100e0-0x100355b8 and the late object 0x10046884-
// 0x1004d6e0, ~177 KB, no source).  The game's own code calls only three of its classes:
//   * CGSLobbyRemote (LobbyRemote.cpp's CLobbyRemote: ubi.com router login, lobby, session list),
//   * CGSLobbyLan (LobbyLan.cpp's CLobbyLan: registers a hosted ubi.com session on the router; despite
//     the name it is not the LAN game, which runs on Lobby.cpp's CLobby over GameService\Source's
//     GameLobbyLan / GameServer / GameClient, all reconstructed),
//   * CGSIniFile, the reader of the downloaded GSDownload.ini that GSConfig.cpp (SDK source, written)
//     wraps for CLobbyRemote::LoadServers.
// ubi.com's servers are gone, so these stand-ins never talk to the network: every request fails at
// once or reports the failure through the game's own callback, the way the SDK reports an unreachable
// router, and the game's code then shows the lobby as unavailable (its error codes, LobbyRemote.cpp).
// Nothing here is called on the LAN path.
#include <string.h>
#include "GSSdk.h"
#include "../Lobbies.h"
#include "GSLobbyRemote.h"

// The error the stand-ins report through the callbacks: the game's own "login failed" code
// (LobbyLan.cpp: 5005), so the game's messages stay the ones it shows for a refused ubi.com login.
#define GSSTUB_UNAVAILABLE 5005

// ---------------------------------------------------------------- CGSIniFile (GSDownload.ini reader)
// No configuration is ever downloaded (the gsconnect URL is dead), so the reader behaves as for a
// missing file: every string lookup fails, every integer is its default.

CGSIniFile::CGSIniFile(char *file, bool load)
{
    memset(m_Data, 0, sizeof(m_Data));
}

CGSIniFile::~CGSIniFile()
{
}

bool CGSIniFile::GetString(char *section, char *key, char *def, char *buf, int size)
{
    return false;
}

int CGSIniFile::GetInt(char *section, char *key, int def)
{
    return def;
}

// ---------------------------------------------------------------- CGSLobbyRemote (ubi.com lobby)
// Login, Connect, JoinLobby and Refresh refuse at once (CLobbyRemote: errors 5004 / 667 and no state
// change); the other requests do nothing; no callback is ever made.  CLobbyRemote cannot reach the
// states (6..9) that need a live router.

CGSLobbyRemote::CGSLobbyRemote()
{
    memset(m_GSData, 0, sizeof(m_GSData));
}

CGSLobbyRemote::~CGSLobbyRemote()
{
}

// The SDK's message handlers (IGSRemoteCallbacks slots 0-3, 5-8): no router ever sends a message.
void IGSRemoteCallbacks::vf00(int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
}

void IGSRemoteCallbacks::vf01(int a, int b, int c, int d)
{
}

void IGSRemoteCallbacks::vf02(int a, int b)
{
}

void IGSRemoteCallbacks::vf03(int a, int b)
{
}

void IGSRemoteCallbacks::vf05()
{
}

void IGSRemoteCallbacks::vf06(int a, int b)
{
}

void IGSRemoteCallbacks::vf07(int a, int b)
{
}

void IGSRemoteCallbacks::vf08(int a, int b, int c, int d)
{
}

bool CGSLobbyRemote::Login(SRouter *routers, unsigned short port, char *user, char *password, char *version)
{
    return false;
}

void CGSLobbyRemote::Process(int a, int b)
{
}

void CGSLobbyRemote::Logout()
{
}

bool CGSLobbyRemote::Connect(SRouter *routers, unsigned short port, char *version, char *name, char *b,
                             char *c, char *d, char *e, char *f)
{
    return false;
}

bool CGSLobbyRemote::JoinLobby(char *b, char *c, char *d, char *e, char *f)
{
    return false;
}

void CGSLobbyRemote::LeaveSession(int lobby, int id)
{
}

bool CGSLobbyRemote::Refresh(char *game)
{
    return false;
}

void CGSLobbyRemote::JoinSession(int lobby, int id, char *password, char *info, char *game, char *x, int y)
{
}

// ---------------------------------------------------------------- CGSLobbyLan (ubi.com session host)
// Init and Login accept, and the next Process reports the login as failed through OnLogin (result
// 0x27, the library's failure code).  Failing in Init or Login instead would leave CLobbyLan's ping
// socket member unset (its constructor returns before it opens the socket), which its destructor then
// closes: reporting the failure through the callback lets CLobbyLan open and later close its socket
// normally, drop to state 0 with the error, and CLobbyRemote::Action delete it.

// the stand-in's state in the library's member bytes
struct SGSLanStub
{
    int m_bLoginPending;        // Login accepted, the failure not reported yet
};

static SGSLanStub *LanStub(CGSLobbyLan *l)
{
    return (SGSLanStub *)l->m_GSData;
}

CGSLobbyLan::CGSLobbyLan()
{
    memset(m_GSData, 0, sizeof(m_GSData));
}

CGSLobbyLan::~CGSLobbyLan()
{
}

bool CGSLobbyLan::Init(char *addr, int port)
{
    return true;
}

bool CGSLobbyLan::Login(char *user, char *password, char *game)
{
    LanStub(this)->m_bLoginPending = 1;
    return true;
}

void CGSLobbyLan::Close()
{
    LanStub(this)->m_bLoginPending = 0;
}

void CGSLobbyLan::Logout()
{
    LanStub(this)->m_bLoginPending = 0;
}

bool CGSLobbyLan::Join(int lobby, int session, int a, int b, int c)
{
    return false;
}

void CGSLobbyLan::Ping(char *user, int id)
{
}

void CGSLobbyLan::RequestSessions(char *password)
{
}

unsigned char CGSLobbyLan::CreateSession(int a, int b, char *name, char *game, int type, int max,
                                         int players, char *password, char *data, int dataSize, char *x,
                                         int y, int z, int w, unsigned short port, char *ver, char *info,
                                         int u, int v)
{
    return 0;
}

void CGSLobbyLan::Process()
{
    if (LanStub(this)->m_bLoginPending) {
        LanStub(this)->m_bLoginPending = 0;
        OnLogin(0x27, GSSTUB_UNAVAILABLE, 0);
    }
}
