// Master.cpp - the "Multiplayer.Master" controller (Multiplayer.act, 0x10007ea0-0x10008b10; no
// __FILE__ string: the file name is a reconstruction).  A singleton sController (made by the
// runtime class's CreateInstance as a function-local static) that owns the multiplayer objects
// (LAN lobby, game server, client, ubi.com lobby, the replay recorder/players) and drives them from
// its own worker thread under a mutex.  The game reaches it through the abstract interface IMaster
// (+0x40; ID 0xAB0220BA, vftable 0x1004f0b0: destructor + 34 pure virtuals).
// Runtime class 0x1005f930 (dynamic initializer 0x1004d880, class ID 0xAB0110BA); the object
// 0x10059810 (guard 0x1005b88c, atexit 0x1004de10).  No /GS (docs/multiplayer.md).
//
// Role: the root of the multiplayer plug-in.  The game's menus get IMaster through
// Message(0xAB0220BA) and use it to create and release, one of each at a time, the lobby (CLobby),
// the game server (hosting a session), the client (the connection every player has, the host
// included), the ubi.com lobby and the replay objects (recorder, writer, two readers).  Every
// object is updated in Action, which runs under the mutex, either from the engine or from the
// worker thread (StartThread: every 150 ms) so that the network keeps running while the game is
// busy, e.g. loading.  The four page objects follow the session's progress (Pages.h); SetMode
// selects which of them the game shows (0 PageModeC, 1 the session page, 2 PageModeA, 3 PageModeB).
#include <windows.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "MultiplayerShared.h"
#include "../Stability/Stability.h"
#include <stdarg.h>
#include <stdlib.h>          // malloc / free (A2-MP-10)
#include "../FileManager/FileManager.h"     // stage 2: GetUserPath (StabMpLog)
using namespace MsgNet;

#define MASTER_CLASSID  0xAB0110BA
#define IID_MASTER      0xAB0220BA
#define IID_CLIENTIF    0xAB0550BA

// Error codes (short) of the IMaster create functions.
#define MPERR_FAILED    (-1000)
#define MPERR_NOINFO    (-1001)
#define MPERR_NOMEM     (-1004)
#define MPERR_NOSESSION (-1100)
#define MPERR_BUSY      (-1101)

// --- views of the objects the master owns (FITTED: slot placeholders, the layout is attested) ---

// LAN lobby (CLobby, 0x124 bytes, vftable 0x1004efe4).
class CLobby
{
public:
    CLobby();
    virtual ~CLobby();
    virtual short Init(void *owner);                         // 1
    virtual void vf02();
    virtual void Action(float dt);                           // 3
    virtual void vf04();
    virtual short Connect(char *name, char *password);       // 5
    char m_Data[0x124 - 4];
};

// The ubi.com game server (game-service library, 0x5c70 bytes, ctor 0x1003c9b0).
struct SServerInfo
{
    char name[0x21];            // +0x00
    char game[0x10];            // +0x21
    char version[0x21];         // +0x31
    char password[0x80];        // +0x52
    char info[0x12];            // +0xD2
    int  port;                  // +0xE4
    int  maxPlayers;            // +0xE8
    int  flags;                 // +0xEC

    SServerInfo();              // 0x1000a850 (SessionInfo.cpp)
    ~SServerInfo();             // SessionInfo.cpp (empty: ICF-folded to 0x100085e0)
};

class CGameServer
{
public:
    CGameServer();
    virtual ~CGameServer();
    virtual bool Init(int mode, int arg);                    // 1
    virtual void vf02();
    virtual void Action();                                   // 3
    bool SetPort(unsigned short port);                       // 0x10039e50
    bool Create(char *version, int a, char *game, bool b, int maxPlayers, int flags, char *info,
                char *name, char *password, bool c, unsigned short d);   // 0x1003b060
    char m_Data[0x5c70 - 4];
};

// The game client (CClient, 0x3a4 bytes): the network interface at +0x1c.
class CClientBase
{
public:
    virtual ~CClientBase();
    virtual void vf01(); virtual void vf02();
    virtual void *Message(unsigned int iid, unsigned int a, unsigned int b);    // 3
    int m_Base[6];              // +0x04
};

class INetClient
{
public:
    virtual void vf00();
    virtual void Action(float dt);                           // 1
    virtual void vf02(); virtual void vf03(); virtual void vf04(); virtual void vf05();
    virtual void vf06(); virtual void vf07(); virtual void vf08(); virtual void vf09();
    virtual unsigned int GetTimeMs();                        // 10
    virtual int Disconnect();                                // 11
};

class CClient : public CClientBase, public INetClient
{
public:
    char  m_Data[0x39c - 0x20];
    void *m_pSession;           // +0x39C
    bool  m_bActive;            // +0x3A0

    CClient();
    virtual ~CClient();
};

// The ubi.com (remote) lobby (0x5fc bytes, vftable 0x1004ee58; LobbyRemote.cpp).
class CLobbyRemote
{
public:
    CLobbyRemote(char *ini);
    virtual ~CLobbyRemote();
    virtual void vf01(); virtual void vf02(); virtual void vf03(); virtual void vf04(); virtual void vf05();
    virtual void Disconnect();                               // 6
    virtual void vf07(); virtual void vf08(); virtual void vf09(); virtual void vf10();
    virtual void vf11(); virtual void vf12(); virtual void vf13(); virtual void vf14(); virtual void vf15();
    virtual int GetState();                                  // 16
    virtual void vf17(); virtual void vf18();
    virtual void Action(float dt);                           // 19
    bool LoadServers();                                      // 0x100053a0
    char m_Data[0x5fc - 4];
};

// Replay recorder and players (vftables 0x1004f7ac, 0x1004f870, 0x1004f8b8).
class CReplayMux
{
public:
    CReplayMux();
    virtual void vf00(); virtual void vf01(); virtual void vf02();
    virtual ~CReplayMux();                              // 3
    char m_Data[0x40a4 - 4];
};

// P12 fix: Replay.cpp's reader is the 0x8050-byte class (ctor 0x1000b3d0, vftable 0x1004f870) and its
// writer the 0x8138-byte one (ctor 0x1000bac0, vftable 0x1004f8b8, SetTime in slot 7); these views had the
// two names the other way round, so our build constructed a writer in a 0x8050-byte block (heap overrun)
// and readers where the original makes writers.  The master's member and slot names below are FITTED and
// stay: "m_pWriter" (CreateWriter) holds the replay READER, "m_pReaderA/B" hold WRITERS (as the pages'
// IMasterView slots 19 GetWriterB / SaveAs show).
class CReplayReader
{
public:
    CReplayReader();
    virtual void vf00(); virtual void vf01(); virtual void vf02();
    virtual ~CReplayReader();                                // 3
    virtual void Action(float dt);                           // 4
    char m_Data[0x8050 - 4];
};

class CReplayWriter
{
public:
    CReplayWriter();
    virtual void vf00(); virtual void vf01(); virtual void vf02();
    virtual ~CReplayWriter();                                // 3
    virtual void Action(float dt);                           // 4
    virtual void vf05(); virtual void vf06();
    virtual void SetTime(float t);                           // 7
    char m_Data[0x8138 - 4];
};

// Session info packing: SServerInfo above (0xf0 bytes, ctor 0x1000a850; nineteenth pass: was the CSessionInfo view).

// The four page objects (XCU slots 5-8, dynamic initializers 0x1004d800-0x1004d860, atexit thunks
// 0x1004ddc0-0x1004ddf0; their .bss lies before the runtime class's).  Views of the page classes of
// PageNetSession.cpp and PageModes.cpp (Pages.h): the constructors and the virtual destructors are out
// of line, the sizes are the classes' (vptr included in the filler).
class CPageBase
{
public:
    virtual ~CPageBase();                                    // 0x1000c170
    virtual class IPage *GetPage();                          // 0x1000c0b0 (Pages.h, in-class)
    virtual void SetB(int b);                                // 0x1000c080 (Pages.cpp)
};
class CPageNetSession : public CPageBase
{
public:
    CPageNetSession();                                       // 0x1000c540
    virtual ~CPageNetSession();                              // 0x1000ece0
    virtual void Poll(int dt);                               // 0x1000ed30 (dt: the master's float, passed as its bits)
    char m_Data[0x406c - 4];
};
class CPageModeA : public CPageBase
{
public:
    CPageModeA();                                            // 0x1000ee40
    virtual ~CPageModeA();                                   // 0x1000f170
    virtual void Poll(int dt);                               // 0x10025290 (empty; ICF)
    char m_Data[0x10 - 4];
};
class CPageModeB : public CPageBase
{
public:
    CPageModeB();                                            // 0x1000f1d0
    virtual ~CPageModeB();                                   // 0x1000f9f0
    virtual void Poll(int dt);                               // 0x1000f1f0
    char m_Data[0x14 - 4];
};
class CPageModeC : public CPageBase
{
public:
    CPageModeC();                                            // 0x1000fa60
    virtual ~CPageModeC();                                   // 0x1000fff0
    virtual void Poll(int dt);                               // 0x1000f1f0 (ICF)
    char m_Data[0x10 - 4];
};
CPageNetSession g_PageNetSession;           // 0x1005b890 (XCU 5)
CPageModeA      g_PageModeAObj;             // 0x1005f8fc (XCU 6)
CPageModeC      g_PageModeCObj;             // 0x1005f90c (XCU 7)
CPageModeB      g_PageModeBMain;            // 0x1005f91c (XCU 8)

class CGSConfig; class IGSDownload; class IClientPlayers;
IGSDownload *CreateGSDownload(IClientPlayers *players);     // 0x10005320 (FileTransfer.cpp)
void ReleaseDownload(IGSDownload *d);                       // 0x10002f80 (FileTransfer.cpp)
int GSStartup();                                            // 0x10039dc0 (GameLobbyRemote.cpp)

// --- the master ---

class IMaster
{
public:
    virtual ~IMaster() {}
    virtual short CreateLobby(void *owner) = 0;              // 1
    virtual short ReleaseLobby() = 0;
    virtual CLobby *GetLobby() = 0;
    virtual short CreateServer(SServerInfo *info, int arg) = 0;   // 4
    virtual short ReleaseServer() = 0;
    virtual CGameServer *GetServer() = 0;
    virtual short CreateClient() = 0;                        // 7
    virtual short ReleaseClient() = 0;
    virtual CClient *GetClient() = 0;
    virtual short CreateRemoteLobby(void *arg) = 0;          // 10
    virtual short ReleaseRemoteLobby() = 0;
    virtual CLobbyRemote *GetRemoteLobby() = 0;
    virtual void StartThread() = 0;                          // 13
    virtual void StopThread() = 0;
    virtual void *GetCurrentPage() = 0;                      // 15
    virtual int DisconnectClient() = 0;
    virtual CReplayMux *CreateRecorder() = 0;                       // 17
    virtual CReplayReader *CreateWriter() = 0;
    virtual CReplayWriter *CreateReaderA() = 0;
    virtual CReplayWriter *CreateReaderB() = 0;
    virtual bool HasRecorder() = 0;                          // 21
    virtual bool HasWriter() = 0;
    virtual bool HasReaderA() = 0;
    virtual bool HasReaderB() = 0;
    virtual bool ReleaseRecorder() = 0;                      // 25
    virtual bool ReleaseWriter() = 0;
    virtual bool ReleaseReaderA() = 0;
    virtual bool ReleaseReaderB() = 0;
    virtual CGSConfig *NewConfig() = 0;                      // 29
    virtual void DeleteObject(sVirtual *p) = 0;
    virtual int GetMode() = 0;                               // 31
    virtual void SetMode(int mode) = 0;
    virtual SServerInfo *NewSessionInfo() = 0;              // 33
    virtual bool DeleteSessionInfo(SServerInfo *p) = 0;
};

class Master : public sController, public IMaster
{
public:
    int            m_nMode;                 // +0x44
    char           m_Name[0x400];           // +0x48
    char           m_Password[0x400];       // +0x448
    char           m_Text1[0x800];          // +0x848
    char           m_Text2[0x800];          // +0x1048
    char           m_Text3[0x800];          // +0x1848
    void          *m_pPage;                 // +0x2048  page of the current mode
    int            m_nStop;                 // +0x204C  stops the worker thread
    DWORD          m_ThreadId;              // +0x2050
    HANDLE         m_hThread;               // +0x2054
    HANDLE         m_hMutex;                // +0x2058
    CLobby        *m_pLobby;                // +0x205C
    CGameServer   *m_pServer;               // +0x2060
    CClient       *m_pClient;               // +0x2064
    CLobbyRemote  *m_pRemote;               // +0x2068
    CReplayMux *m_pRecorder;           // +0x206C
    CReplayReader *m_pWriter;               // +0x2070
    CReplayWriter *m_pReaderA;              // +0x2074
    CReplayWriter *m_pReaderB;              // +0x2078
    // stage 2 (A2-MP-10): the worker generation.  StopThread raises it; a worker runs while the value it was
    // started with is current, so a worker a timed-out StopThread left ends by itself and a new one can start.
    volatile long  m_nStabGen;
    HANDLE         m_hStabOld;              // that left worker (closed once it has ended)

    Master(sRuntimeInstance **list, unsigned int);
    virtual ~Master();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return 0; }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void DeleteMe() {}

    // IMaster
    virtual short CreateLobby(void *owner);
    virtual short ReleaseLobby();
    virtual CLobby*GetLobby();
    virtual short CreateServer(SServerInfo *info, int arg);
    virtual short ReleaseServer();
    virtual CGameServer*GetServer();
    virtual short CreateClient();
    virtual short ReleaseClient();
    virtual CClient*GetClient();
    virtual short CreateRemoteLobby(void *arg);
    virtual short ReleaseRemoteLobby();
    virtual CLobbyRemote*GetRemoteLobby();
    virtual void StartThread();
    virtual void StopThread();
    virtual void*GetCurrentPage();
    virtual int DisconnectClient();
    virtual CReplayMux *CreateRecorder();
    virtual CReplayReader *CreateWriter();
    virtual CReplayWriter *CreateReaderA();
    virtual CReplayWriter *CreateReaderB();
    virtual bool HasRecorder();
    virtual bool HasWriter();
    virtual bool HasReaderA();
    virtual bool HasReaderB();
    virtual bool ReleaseRecorder();
    virtual bool ReleaseWriter();
    virtual bool ReleaseReaderA();
    virtual bool ReleaseReaderB();
    virtual CGSConfig *NewConfig();
    virtual void DeleteObject(sVirtual *p);
    virtual int GetMode() { return m_nMode; }
    virtual void SetMode(int mode);
    virtual SServerInfo*NewSessionInfo();
    virtual bool DeleteSessionInfo(SServerInfo *p)
    {
        if (!p)
            return false;
        delete p;
        return true;
    }

    static DWORD WINAPI ThreadProc(void *param);
    static DWORD WINAPI StabThreadProc(void *param);    // A2-MP-10
};

class MasterClass : public CRuntimeProps
{
public:
    MasterClass() { ExportClass("Multiplayer.Master", "Multiplayer controller", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return MASTER_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == MASTER_CLASSID || sAutoList::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        static Master s_Master(0, 0);
        return &s_Master;
    }
};

MasterClass g_MasterClassData;  // 0x1005f930 (dynamic initializer 0x1004d880)

// The master instance, through its runtime class (the class keeps one object).  An inline helper
// (inlined into GetClientInterface and NewConfig) with an out-of-line copy for the pages.  FITTED:
// how the original got both forms is not known.
inline sRuntimeInstance *MasterInstance()
{
    sRuntimeClass *rc = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    if (!rc)
        return 0;
    return rc->CreateInstance(0, 0, 0);
}

// FUNCTION: MULTIPLAYER 0x10007ea0
sRuntimeInstance *GetMasterInstance()
{
    return MasterInstance();
}

// --- stage 2 helpers (MultiplayerShared.h) ---
static Master *s_pStabMaster;       // MP-107: the master object while it exists (set by its constructor)
extern "C" long __cdecl _InterlockedIncrement(long volatile *p);
#pragma intrinsic(_InterlockedIncrement)

void StabMpLog(const char *fmt, ...)
{
    static long s_nLines;
    if (!StabOn() || _InterlockedIncrement(&s_nLines) > 200)
        return;
    char text[0x200];
    char name[0x400];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(text, fmt, ap);        // callers pass short formats with numbers only
    va_end(ap);
    const char *dir = GetUserPath();
    if (!dir || strlen(dir) > sizeof(name) - 20)
        return;
    sprintf(name, "%s\\MPStability.log", dir);
    FILE *f = fopen(name, "a");
    if (!f)
        return;
    fprintf(f, "%lu %s\n", GetTickCount(), text);
    fclose(f);
}

void *StabMasterMutex()
{
    return s_pStabMaster ? s_pStabMaster->m_hMutex : 0;
}

// MP-20: MessageNet counts the messages it had to drop because they did not fit an empty stream
// (GetStat 3..5, see MultiplayerShared.h); each new drop is logged once.
void StabMpPoll()
{
    static unsigned int s_nDropped;
    IMessengerStats *ms = (IMessengerStats *)MsgNet::GetDefaultMessenger();
    if (!ms)
        return;
    unsigned int n = (unsigned int)ms->vf14(STAB_MSGSTAT_DROPPED);
    if (n == s_nDropped)
        return;
    if (n > s_nDropped)
        StabMpLog("MP-20: MessageNet dropped %u message(s) bigger than a send stream (total %u; last: object type 0x%04x, %u bytes)",
                  n - s_nDropped, n, (unsigned int)ms->vf14(STAB_MSGSTAT_DROPTYPE), (unsigned int)ms->vf14(STAB_MSGSTAT_DROPSIZE));
    s_nDropped = n;
}

// FUNCTION: MULTIPLAYER 0x10007ed0
sRuntimeClass *Master::GetRuntimeClass()
{
    return &g_MasterClassData;
}

// One update of everything the master owns (dt in seconds).  The replay readers are driven by the
// client's session clock (ms -> s), so a replay plays in step with the session.
// FUNCTION: MULTIPLAYER 0x10007ee0
void Master::Action(float dt)
{
    WaitForSingleObject(m_hMutex, INFINITE);
    if (m_pLobby)
        m_pLobby->Action(dt);
    if (m_pServer)
        m_pServer->Action();
    if (m_pClient)
        m_pClient->Action(dt);
    if (m_pReaderA)
        m_pReaderA->Action(dt);
    if (m_pWriter)
        m_pWriter->Action(dt);
    if (m_pReaderB)
        m_pReaderB->Action(dt);
    if (m_pReaderA && m_pClient)
        m_pReaderA->SetTime(m_pClient->GetTimeMs() * 0.001f);
    if (m_pReaderB && m_pClient)
        m_pReaderB->SetTime(m_pClient->GetTimeMs() * 0.001f);
    if (m_pRemote)
        m_pRemote->Action(dt);
    g_PageNetSession.Poll(*(int *)&dt);
    g_PageModeAObj.Poll(*(int *)&dt);
    g_PageModeCObj.Poll(*(int *)&dt);
    g_PageModeBMain.Poll(*(int *)&dt);
    if (m_pClient && m_pClient->m_pSession)
        g_PageNetSession.SetB((int)m_pClient->m_pSession);
    STAB_DO(if (m_pClient) StabMpPoll())    // MP-20: log the messages MessageNet had to drop (a session: the messenger exists)
    ReleaseMutex(m_hMutex);
}

// Interface query: IID_MASTER returns the IMaster interface.
// FUNCTION: MULTIPLAYER 0x10008070
int Master::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == IID_MASTER)
        return (int)(IMaster *)this;
    return 0;
}

// The worker thread: runs Action (dt 0) every 150 ms until StopThread sets m_nStop.
// FUNCTION: MULTIPLAYER 0x10008090
DWORD WINAPI Master::ThreadProc(void *param)
{
    Master *m = (Master *)param;
    while (!m->m_nStop) {
        Sleep(150);
        m->Action(0);
    }
    return 0;
}

// A2-MP-10: the worker with the fixes on: param is a malloc'ed {master, generation}; it runs while its
// generation is current (StopThread raises it), so it never outlives its StartThread / StopThread pair.
struct SStabWorker { Master *m; long gen; };
DWORD WINAPI Master::StabThreadProc(void *param)
{
    SStabWorker w = *(SStabWorker *)param;
    free(param);
    while (!w.m->m_nStop && w.gen == w.m->m_nStabGen) {
        Sleep(150);
        if (w.gen != w.m->m_nStabGen)
            break;
        w.m->Action(0);
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100080d0
void Master::StartThread()
{
    if (StabOn()) {         // MP-14 / A2-MP-10: one worker of the current generation, also while a left one ends
        if (m_hStabOld && WaitForSingleObject(m_hStabOld, 0) == WAIT_OBJECT_0) {
            CloseHandle(m_hStabOld);
            m_hStabOld = 0;
        }
        if (m_hThread)
            return;
        SStabWorker *p = (SStabWorker *)malloc(sizeof(SStabWorker));
        if (!p)
            return;
        p->m = this;
        p->gen = m_nStabGen;
        m_nStop = 0;
        m_hThread = CreateThread(0, 0, StabThreadProc, p, 0, &m_ThreadId);
        if (!m_hThread)
            free(p);
        else if (!m_hMutex)     // a left worker still uses the mutex it locks in Action: keep that one
            m_hMutex = CreateMutexA(0, 0, 0);
        Sleep(0);
        return;
    }
    if (!m_hThread) {
        m_nStop = 0;
        m_hThread = CreateThread(0, 0, ThreadProc, this, 0, &m_ThreadId);
        if (m_hThread)
            m_hMutex = CreateMutexA(0, 0, 0);
        Sleep(0);
    }
}

// FUNCTION: MULTIPLAYER 0x10008130
void Master::StopThread()
{
    if (m_hThread) {
        m_nStop++;
        if (StabOn()) {     // MP-14 / A2-MP-10
            m_nStabGen++;   // the worker ends at its next test, whatever StartThread does to m_nStop meanwhile
            if (WaitForSingleObject(m_hThread, 2000) == WAIT_TIMEOUT) {
                // still in Action: it keeps the mutex (left open); StartThread may start the next worker at once
                if (m_hStabOld)
                    CloseHandle(m_hStabOld);    // (an older one: only its handle goes; it ends by itself)
                m_hStabOld = m_hThread;
                m_hThread = 0;
                return;
            }
            CloseHandle(m_hThread);
            m_hThread = 0;
            if (!m_hStabOld || WaitForSingleObject(m_hStabOld, 0) == WAIT_OBJECT_0) {
                if (m_hStabOld)
                    CloseHandle(m_hStabOld);
                m_hStabOld = 0;
                CloseHandle(m_hMutex);
                m_hMutex = 0;
            }
            return;
        }
        WaitForSingleObject(m_hThread, 2000);
        CloseHandle(m_hThread);
        CloseHandle(m_hMutex);
        m_hThread = 0;
        m_hMutex = 0;
    }
}

// The members are defined in address order (twenty-first pass): the original emits each one at its
// place (the Release members are inline: the destructor and the Create members inline them).

// FUNCTION: MULTIPLAYER 0x10008190
inline short Master::ReleaseLobby()
{
    if (m_pLobby) {
        delete m_pLobby;
        m_pLobby = 0;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100081c0
CLobby *Master::GetLobby()
{
    return m_pLobby;
}

// FUNCTION: MULTIPLAYER 0x100081d0
inline short Master::ReleaseServer()
{
    if (m_pServer) {
        delete m_pServer;
        m_pServer = 0;
    }
    if (m_pRemote)
        m_pRemote->Disconnect();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10008210
CGameServer *Master::GetServer()
{
    return m_pServer;
}

// FUNCTION: MULTIPLAYER 0x10008220
inline short Master::ReleaseClient()
{
    if (m_pClient) {
        delete m_pClient;
        m_pClient = 0;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10008250
CClient *Master::GetClient()
{
    return m_pClient;
}

// FUNCTION: MULTIPLAYER 0x10008260
inline short Master::ReleaseRemoteLobby()
{
    if (m_pRemote) {
        delete m_pRemote;
        m_pRemote = 0;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10008290
CLobbyRemote *Master::GetRemoteLobby()
{
    return m_pRemote;
}

// FUNCTION: MULTIPLAYER 0x100082a0
void *Master::GetCurrentPage()
{
    return m_pPage;
}

// Despite the (view) name this returns slot 11 of the client's connection interface, which in
// Client.cpp is GetCallback: the pages pass the result to the messenger as its network callback.
// FUNCTION: MULTIPLAYER 0x100082b0
int Master::DisconnectClient()
{
    if (m_pClient)
        return m_pClient->Disconnect();
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100082d0
bool Master::HasRecorder()
{
    return m_pRecorder != 0;
}

// FUNCTION: MULTIPLAYER 0x100082e0
bool Master::HasWriter()
{
    return m_pWriter != 0;
}

// FUNCTION: MULTIPLAYER 0x100082f0
bool Master::HasReaderA()
{
    return m_pReaderA != 0;
}

// FUNCTION: MULTIPLAYER 0x10008300
bool Master::HasReaderB()
{
    return m_pReaderB != 0;
}

// FUNCTION: MULTIPLAYER 0x10008310
inline bool Master::ReleaseRecorder()
{
    if (!m_pRecorder)
        return false;
    delete m_pRecorder;
    m_pRecorder = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10008340
inline bool Master::ReleaseWriter()
{
    if (!m_pWriter)
        return false;
    delete m_pWriter;
    m_pWriter = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10008370
inline bool Master::ReleaseReaderA()
{
    if (!m_pReaderA)
        return false;
    delete m_pReaderA;
    m_pReaderA = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100083a0
inline bool Master::ReleaseReaderB()
{
    if (!m_pReaderB)
        return false;
    delete m_pReaderB;
    m_pReaderB = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x100083d0
void Master::DeleteObject(sVirtual *p)
{
    ReleaseDownload((IGSDownload *)p);
}

// FUNCTION: MULTIPLAYER 0x100083e0
void Master::SetMode(int mode)
{
    m_nMode = mode;
    m_pPage = 0;
    switch (mode) {
    case 0:
        m_pPage = g_PageModeCObj.GetPage();
        break;
    case 1:
        m_pPage = g_PageNetSession.GetPage();
        break;
    case 2:
        m_pPage = g_PageModeAObj.GetPage();
        break;
    case 3:
        m_pPage = g_PageModeBMain.GetPage();
        break;
    }
}

// FUNCTION: MULTIPLAYER 0x10008460
SServerInfo *Master::NewSessionInfo()
{
    return new SServerInfo;
}

// The client's interface 0xAB0550BA (of the master's client when `client` is 0).
__forceinline void *QueryClientInterface(CClient *client)
{
    if (!client) {
        sRuntimeInstance *inst = MasterInstance();
        if (!inst)
            return 0;
        IMaster *m = (IMaster *)inst->Message(IID_MASTER, 0, 0);
        if (!m)
            return 0;
        client = m->GetClient();
        if (!client)
            return 0;
    }
    return client->Message(IID_CLIENTIF, 0, 0);
}

// FUNCTION: MULTIPLAYER 0x100084e0
void *GetClientInterface(CClient *client)
{
    return QueryClientInterface(client);
}

// FUNCTION: MULTIPLAYER 0x10008540
Master::Master(sRuntimeInstance **list, unsigned int) : sController(list)
{
    m_pLobby = 0;
    m_pServer = 0;
    m_pClient = 0;
    m_pRecorder = 0;
    m_pWriter = 0;
    m_pReaderA = 0;
    m_nMode = 0;
    m_Name[0] = 0;
    m_Password[0] = 0;
    m_Text1[0] = 0;
    m_Text2[0] = 0;
    m_Text3[0] = 0;
    m_pPage = 0;
    m_nStop = 0;
    m_ThreadId = 0;
    m_hThread = 0;
    m_hMutex = 0;
    m_nStabGen = 0;          // A2-MP-10
    m_hStabOld = 0;
    GSStartup();
    s_pStabMaster = this;    // MP-107 (StabMasterMutex)
}

// FUNCTION: MULTIPLAYER 0x100085f0
Master::~Master()
{
    StopThread();
    s_pStabMaster = 0;       // MP-107 (the worker has stopped)
    if (m_pClient)
        m_pClient->m_bActive = false;
    ReleaseClient();
    ReleaseServer();
    ReleaseLobby();
    ReleaseRecorder();
    ReleaseWriter();
    ReleaseReaderA();
    ReleaseReaderB();
    ReleaseRemoteLobby();
    IMessenger *msg = GetDefaultMessenger();
    if (msg)
        msg->vf10(0);
}

// (slot 5 of the view is CLobby::Join, i.e. the library lobby's SetName: the name the lobby is
// entered with (LAN: only stored; ubi.com lobby: an auth request).  The hard-coded name "Ioan" is
// in the original.)
// FUNCTION: MULTIPLAYER 0x10008710
short Master::CreateLobby(void *owner)
{
    ReleaseLobby();
    m_pLobby = new CLobby;
    if (!m_pLobby)
        return MPERR_NOMEM;
    short r;
    if (m_pLobby->Init(owner) < 0 || (r = m_pLobby->Connect("Ioan", "")) < 0) {
        ReleaseLobby();
        return MPERR_FAILED;
    }
    return r;
}

// Hosting: a game server of the game-service library on the given port (0: its default), created
// with the session's version, game name, player limit, flags, info, name and password.
// FUNCTION: MULTIPLAYER 0x10008790
short Master::CreateServer(SServerInfo *info, int arg)
{
    ReleaseServer();
    if (!info)
        return MPERR_NOINFO;
    m_pServer = new CGameServer;
    if (!m_pServer)
        return MPERR_NOMEM;
    if (info->port)
        m_pServer->SetPort((unsigned short)info->port);
    bool ok = m_pServer->Init(1, arg)
        && m_pServer->Create(info->version, 0, info->game, 1, info->maxPlayers, info->flags, info->info,
                             info->name, info->password, 0, 0);
    if (!ok) {
        ReleaseServer();
        return MPERR_FAILED;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10008860
short Master::CreateClient()
{
    ReleaseClient();
    m_pClient = new CClient;
    return m_pClient ? 0 : MPERR_NOMEM;
}

// The ubi.com lobby (arg: the ini file with the [Ubi.Com] keys).  An existing one only reloads
// its router list.  -1100: the download could not start (lobby state 0), -1101: the URL could
// not be opened (state stayed 1, no router list).
// FUNCTION: MULTIPLAYER 0x100088b0
short Master::CreateRemoteLobby(void *arg)
{
    if (m_pRemote && m_pRemote->LoadServers())
        return 0;
    ReleaseRemoteLobby();
    m_pRemote = new CLobbyRemote((char *)arg);
    if (!m_pRemote)
        return MPERR_NOMEM;
    if (m_pRemote->GetState() == 0)
        return MPERR_NOSESSION;
    return m_pRemote->GetState() == 1 ? MPERR_BUSY : 0;
}

// FUNCTION: MULTIPLAYER 0x10008940
CReplayMux *Master::CreateRecorder()
{
    if (m_pRecorder)
        return m_pRecorder;
    return m_pRecorder = new CReplayMux;
}

// FUNCTION: MULTIPLAYER 0x10008980
CReplayReader *Master::CreateWriter()
{
    if (m_pWriter)
        return m_pWriter;
    return m_pWriter = new CReplayReader;
}

// FUNCTION: MULTIPLAYER 0x100089c0
CReplayWriter *Master::CreateReaderA()
{
    if (m_pReaderA)
        return m_pReaderA;
    return m_pReaderA = new CReplayWriter;
}

// FUNCTION: MULTIPLAYER 0x10008a00
CReplayWriter *Master::CreateReaderB()
{
    if (m_pReaderB)
        return m_pReaderB;
    return m_pReaderB = new CReplayWriter;
}

// The file-transfer manager of FileTransfer.cpp for the current client's players (released with
// DeleteObject).
// FUNCTION: MULTIPLAYER 0x10008a40
CGSConfig *Master::NewConfig()
{
    return (CGSConfig *)CreateGSDownload((IClientPlayers *)QueryClientInterface(0));
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x10008480
// ??_GIMaster
// FUNCTION: MULTIPLAYER 0x100084a0
// MasterClass::GetClassID
// FUNCTION: MULTIPLAYER 0x100084b0
// MasterClass::IsKindOf
// FUNCTION: MULTIPLAYER 0x100085d0
// adjustor thunk of ??_GMaster (IMaster)
// FUNCTION: MULTIPLAYER 0x100085e0
// Master::DeleteMe
// FUNCTION: MULTIPLAYER 0x10008ab0
// ??_GMaster
// FUNCTION: MULTIPLAYER 0x10008ad0
// MasterClass::CreateInstance
// FUNCTION: MULTIPLAYER 0x1004d800
// dynamic initializer of g_PageNetSession
// FUNCTION: MULTIPLAYER 0x1004d820
// dynamic initializer of g_PageModeAObj
// FUNCTION: MULTIPLAYER 0x1004d840
// dynamic initializer of g_PageModeCObj
// FUNCTION: MULTIPLAYER 0x1004d860
// dynamic initializer of g_PageModeBMain
// FUNCTION: MULTIPLAYER 0x1004ddc0
// atexit destructor thunk of g_PageNetSession
// FUNCTION: MULTIPLAYER 0x1004ddd0
// atexit destructor thunk of g_PageModeAObj
// FUNCTION: MULTIPLAYER 0x1004dde0
// atexit destructor thunk of g_PageModeCObj
// FUNCTION: MULTIPLAYER 0x1004ddf0
// atexit destructor thunk of g_PageModeBMain
// FUNCTION: MULTIPLAYER 0x1004d880
// dynamic initializer of g_MasterClassData
// FUNCTION: MULTIPLAYER 0x1004de00
// atexit destructor thunk of g_MasterClassData
// FUNCTION: MULTIPLAYER 0x1004de10
// atexit destructor thunk of the Master object (MasterClass::CreateInstance's static)
