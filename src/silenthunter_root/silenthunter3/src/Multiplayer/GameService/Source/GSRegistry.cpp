// GSRegistry.cpp - the game server's LAN session registry, its id map and its player table (Multiplayer.act,
// 0x10044b10-0x10045446; the object after GSLink.cpp, before GSResult.cpp).  No __FILE__: the file name and every
// name are FITTED.  The registry (vftable 0x10055094, the global g_GSRegistry 0x1005fad0, .CRT$XCU slot 15) answers
// the LAN lobbies' "[SES_SEEK]" packets on UDP port 0x496f with a "[SES_RPLY]" packet per registered session
// (GameLobbyLan.cpp is the other side).  The id map (vftable 0x100550ec) is 256 flags; the player table (vftable
// 0x100550f0) holds the server's players (at most 8) and hands out their ids ("ID:%d").  No /GS (docs/multiplayer.md).
#include <string.h>
#include "GameService.h"
#include "GSSession.h"
#include "GSTimerBase.h"
#include "../../../Stability/Stability.h"
// The library's helpers (GSItem.h; that header's ClientPlayer is GameService.h's too).
void GSLog(const char *fmt, ...);                           // 0x10041430
void GSStrCpy(char *dst, const char *src);                  // 0x10041bf0
void CopyName(char *dst, const char *src, int size);        // 0x10041c10
int GSStrCmp(const char *a, const char *b);                 // 0x10041ca0
int GSStrNCmp(const char *a, const char *b, int n);         // 0x10041cf0
void GSStrCat(char *dst, const char *src);                  // 0x10041d00
int GSSprintf(char *dst, const char *fmt, ...);             // 0x10041d40
void GSPutInt(char *p, unsigned int v);                     // 0x10041810
unsigned int GSGetInt(char *p);                             // 0x10041840
extern const int g_nGSSessionHead;                          // 0x10054e00 (0xe1)
extern const int g_nGSSessionPlayers;                       // 0x10054e08 (0x108)

#define GS_REGISTRY_SESSIONS    64
#define GS_SEEK_PORT            0x496f

class CGSRegistry
{
public:
    int          m_nRefs;                           // +0x04
    bool         m_bOpen;                           // +0x08
    CGSAddress   m_Bind;                            // +0x0C
    CGSAddress   m_From;                            // +0x38
    CGSSocket    m_Socket;                          // +0x64
    int          m_nCount;                          // +0xA0
    CGSSession   m_Sessions[GS_REGISTRY_SESSIONS];  // +0xA4
    char         m_Buf[0x800];                      // +0x95A4
    CGSTimer     m_Timer;                           // +0x9DA4

    CGSRegistry();
    virtual ~CGSRegistry();
    bool Open();
    bool Close();
    bool Add(CGSSession *s);
    bool Remove(CGSSession *s);
    bool Update(CGSSession *s);
    int AddRef();
    int Release();
    bool Receive();
    bool Poll();
};

class CGSIdMap
{
public:
    bool m_bUsed[0x100];        // +0x04

    CGSIdMap();
    virtual ~CGSIdMap();
    bool IsUsed(unsigned short id);
};

class CGSPlayerTable
{
public:
    unsigned short m_nNextId;   // +0x04
    int            m_nCount;    // +0x08
    ServerPlayer  *m_Players[8];// +0x0C

    CGSPlayerTable();
    virtual ~CGSPlayerTable();
    void ResetIds();
    int Add(ServerPlayer *p);
    ServerPlayer *Find(unsigned int id);
    ServerPlayer *Find(const char *name);
    void Clear();
    void MakeName(const char *name, char *out);
    void Purge();
};

CGSRegistry g_GSRegistry;

// FUNCTION: MULTIPLAYER 0x1004dd20
// dynamic initializer of g_GSRegistry

// FUNCTION: MULTIPLAYER 0x1004de80
// atexit destructor thunk of g_GSRegistry

// FUNCTION: MULTIPLAYER 0x10044b10
bool CGSRegistry::Open()
{
    if (m_bOpen)
        return false;
    m_Timer.Reset();
    if (!m_Socket.Open(GSSOCK_UDP, &m_Bind, false)) {
        GSLog("Cannot create UDP session seek socket\n");
        return false;
    }
    GSLog("UDP session seek socket OK. Bound to %s:%d\n", m_Bind.GetString(), m_Bind.GetPort());
    if (!m_Socket.SetOption(1, false)) {
        GSLog("Cannot set UDP session seek socket in nonblocking mode\n");
        m_Socket.Close();
        return false;
    }
    GSLog("UDP session seek socket set in nonblocking mode\n");
    m_bOpen = true;
    m_nCount = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10044bd0
bool CGSRegistry::Close()
{
    if (!m_bOpen)
        return false;
    m_Socket.Close();
    GSLog("UDP session seek socket closed\n");
    m_bOpen = false;
    m_nCount = 0;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10044c10
bool CGSRegistry::Add(CGSSession *s)
{
    if (!m_bOpen)
        return false;
    if (m_nCount >= GS_REGISTRY_SESSIONS)
        return false;
    for (int i = 0; i < m_nCount; i++)
        if (GSStrCmp(m_Sessions[i].m_Name, s->m_Name) == 0)
            return false;
    m_Sessions[m_nCount].Clear();
    m_Sessions[m_nCount].Copy(s);
    m_Sessions[m_nCount].m_n238++;
    m_nCount++;
    return true;
}

// FUNCTION: MULTIPLAYER 0x10044ce0
bool CGSRegistry::Remove(CGSSession *s)
{
    if (!m_bOpen)
        return false;
    int i;
    for (i = 0; i < m_nCount; i++)
        if (GSStrCmp(m_Sessions[i].m_Name, s->m_Name) == 0)
            break;
    if (i < m_nCount) {
        m_nCount--;
        if (i < m_nCount)
            m_Sessions[i].Copy(&m_Sessions[m_nCount]);
        m_Sessions[m_nCount].Clear();
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10044d90
bool CGSRegistry::Update(CGSSession *s)
{
    if (!m_bOpen)
        return false;
    int i;
    for (i = 0; i < m_nCount; i++)
        if (GSStrCmp(m_Sessions[i].m_Name, s->m_Name) == 0)
            break;
    if (i < m_nCount) {
        int n = m_Sessions[i].m_n238;
        m_Sessions[i].Copy(s);
        m_Sessions[i].m_n238 = n + 1;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10044e20
int CGSRegistry::AddRef()
{
    if (m_nRefs < 0)
        m_nRefs = 0;
    return ++m_nRefs;
}

// FUNCTION: MULTIPLAYER 0x10044e40
int CGSRegistry::Release()
{
    if (--m_nRefs < 0)
        m_nRefs = 0;
    return m_nRefs;
}

// FUNCTION: MULTIPLAYER 0x10044e50
CGSRegistry::CGSRegistry()
{
    m_bOpen = false;
    m_Bind.Set(0, GS_SEEK_PORT);
    m_Timer.Reset();
    m_nCount = 0;
    m_nRefs = 0;
}

// FUNCTION: MULTIPLAYER 0x10044ed0
CGSRegistry::~CGSRegistry()
{
}

// FITTED: the flags `volatile` (the original stores and reloads both from stack bytes, no folding) and the
// error path's `break` (one `return ok` reference: ok's slot above more's, the tail duplicated by cl).
// FUNCTION: MULTIPLAYER 0x10044f20
bool CGSRegistry::Receive()
{
    if (!m_bOpen)
        return false;
    volatile bool ok = true;
    volatile bool more = true;
    int n = 0;
    do {
        n++;
        int size = m_Socket.RecvFrom(m_Buf, 0x80, &m_From);
        if (size < 0) {
            if (!m_Socket.IsPending()) {
                GSLog("UDP session seek socket error: %d\n", m_Socket.GetError());
                ok = false;
                break;
            }
            more = false;
        } else if (size == 0x20 && GSStrNCmp(m_Buf, "[SES_SEEK]", 10) == 0) {
            unsigned int time = GSGetInt(m_Buf + 10);
            unsigned int id = GSGetInt(m_Buf + 14);
            GSStrCpy(m_Buf, "[SES_RPLY]");
            GSPutInt(m_Buf + 10, time);
            GSPutInt(m_Buf + 14, id);
            for (int i = 0; i < m_nCount; i++) {
                int len = g_nGSSessionPlayers + g_nGSSessionHead;
                m_Sessions[i].Pack(m_Buf + 0x20, len, true);
                m_Socket.SendTo(m_Buf, len + 0x20, &m_From);
            }
        } else
            GSLog("Error in UDP session seek message. Ignoring\n");
    } while (more && n <= 10);
    return ok;
}

// FUNCTION: MULTIPLAYER 0x100450a0
// ??_GCGSRegistry

// FUNCTION: MULTIPLAYER 0x100450c0
bool CGSRegistry::Poll()
{
    if (!m_bOpen)
        return false;
    Receive();
    return true;
}

// FUNCTION: MULTIPLAYER 0x10045110
CGSIdMap::CGSIdMap()
{
    for (int i = 0; i < 0x100; i++)
        m_bUsed[i] = false;
}

// FUNCTION: MULTIPLAYER 0x100450e0
CGSIdMap::~CGSIdMap()
{
}

// FUNCTION: MULTIPLAYER 0x100450f0
bool CGSIdMap::IsUsed(unsigned short id)
{
    if (id > 0xff)
        return false;
    return m_bUsed[id];
}

// FUNCTION: MULTIPLAYER 0x10045130
// ??_GCGSIdMap

// FUNCTION: MULTIPLAYER 0x10045150
CGSPlayerTable::CGSPlayerTable()
{
    m_nCount = 0;
    m_nNextId = 2;
    for (int i = 0; i < 8; i++)
        m_Players[i] = 0;
}

// FUNCTION: MULTIPLAYER 0x10045180
CGSPlayerTable::~CGSPlayerTable()
{
}

// FUNCTION: MULTIPLAYER 0x10045190
void CGSPlayerTable::ResetIds()
{
    m_nNextId = 2;
}

// FUNCTION: MULTIPLAYER 0x100451a0
int CGSPlayerTable::Add(ServerPlayer *p)
{
    if (STAB_SEL(m_nCount >= 8, m_nCount > 8))    // MP-202: m_Players has 8 entries
        return 0;
    m_Players[m_nCount] = p;
    m_nCount++;
    char name[0x10];
    GSSprintf(name, "ID:%d", m_nNextId);
    p->SetName(name);
    p->m_nId = m_nNextId;
    m_nNextId++;
    return (unsigned short)p->m_nId;
}

// FUNCTION: MULTIPLAYER 0x10045210
ServerPlayer *CGSPlayerTable::Find(unsigned int id)
{
    for (int i = 0; i < m_nCount; i++) {
        ServerPlayer *p = m_Players[i];
        if (p && (unsigned short)p->m_nId == id)
            return p;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10045250
ServerPlayer *CGSPlayerTable::Find(const char *name)
{
    for (int i = 0; i < m_nCount; i++) {
        ServerPlayer *p = m_Players[i];
        if (p && GSStrCmp(p->m_Name, name) == 0)
            return p;
    }
    return 0;
}

// FUNCTION: MULTIPLAYER 0x100452a0
void CGSPlayerTable::Clear()
{
    m_nCount = 0;
    for (int i = 0; i < 8; i++)
        m_Players[i] = 0;
    m_nNextId = 2;
}

// FUNCTION: MULTIPLAYER 0x100452d0
void CGSPlayerTable::MakeName(const char *name, char *out)
{
    char tmp[0x10];
    char base[0x10];
    char suffix[0x10];
    CopyName(base, name, 0x10);
    base[0xd] = 0;
    int i;
    for (i = 2; i < 10; i++) {
        CopyName(tmp, base, 0x10);
        GSSprintf(suffix, "_%d", i);
        GSStrCat(tmp, suffix);
        if (!Find(tmp))
            break;
    }
    if (i < 10) {
        CopyName(out, tmp, 0x10);
        return;
    }
    base[0xc] = 0;
    for (; i < 100; i++) {
        CopyName(tmp, base, 0x10);
        GSSprintf(suffix, "_%d", i);
        GSStrCat(tmp, suffix);
        if (!Find(tmp))
            break;
    }
    CopyName(out, tmp, 0x10);
}

// FUNCTION: MULTIPLAYER 0x100453d0
// ??_GCGSPlayerTable

// FUNCTION: MULTIPLAYER 0x100453f0
void CGSPlayerTable::Purge()
{
    int i = 0;
    while (i < m_nCount) {
        ServerPlayer *p = m_Players[i];
        if (p && p->m_nB4 == 0) {
            if (i < m_nCount - 1) {
                m_Players[i] = m_Players[m_nCount - 1];
                m_Players[m_nCount - 1] = 0;
            } else
                m_Players[i] = 0;
            m_nCount--;
        } else
            i++;
    }
}
