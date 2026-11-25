// GSAddress.cpp - the game-service library's socket address (Multiplayer.act, 0x1003e530-0x1003eaa7, vftable
// 0x1005351c; the object after GSSocket.cpp, before GSMessage.cpp).  No __FILE__: the file name and every name are
// FITTED (GSSocket.h).  Reset is inlined into the members after it (/Ob2).  No /GS (docs/multiplayer.md).
#include <winsock2.h>
#include <string.h>
#include "GSItem.h"
#include "GSSocket.h"

void GSLog(const char *fmt, ...);                           // 0x10041430

// FUNCTION: MULTIPLAYER 0x1003e530
void CGSAddress::Reset()
{
    SGSInAddr *a = &m_Addr;
    memset(a, 0, sizeof(*a));
    a->family = AF_INET;
    a->addr = INADDR_ANY;
    a->port = 0;
    GSClearString(m_szIp);
    m_nPort = 0;
}

// FUNCTION: MULTIPLAYER 0x1003e570
CGSAddress::CGSAddress()
{
    Reset();
}

// FUNCTION: MULTIPLAYER 0x1003e5b0
CGSAddress::~CGSAddress()
{
}

// FUNCTION: MULTIPLAYER 0x1003e5c0
unsigned int CGSAddress::ParseIp(const char *text)
{
    if (!text)
        return 0;
    if (!*text)
        return 0;
    return inet_addr(text);
}

// FUNCTION: MULTIPLAYER 0x1003e5e0
// (the address-taken parameter, read as in_addr bytes: the original reloads ip for the low bytes)
void CGSAddress::Format(unsigned int ip, char *text)
{
    char buf[0x20]; in_addr *a = (in_addr *)&ip;
    GSSprintf(buf, "%d.%d.%d.%d", a->S_un.S_un_b.s_b1, a->S_un.S_un_b.s_b2, a->S_un.S_un_b.s_b3, a->S_un.S_un_b.s_b4);
    CopyName(text, buf, 0x10);
}

// FUNCTION: MULTIPLAYER 0x1003e630
unsigned int CGSAddress::GetIp()
{
    return m_Addr.addr;
}

// FUNCTION: MULTIPLAYER 0x1003e640
const char *CGSAddress::GetString()
{
    return m_szIp;
}

// FUNCTION: MULTIPLAYER 0x1003e650
unsigned short CGSAddress::GetPort()
{
    return m_nPort;
}

// FUNCTION: MULTIPLAYER 0x1003e660
void CGSAddress::SetPort(unsigned short port)
{
    m_nPort = port;
    m_Addr.port = GSHtons(port);
}

// FUNCTION: MULTIPLAYER 0x1003e680
bool CGSAddress::Equals(CGSAddress *other)
{
    if (m_Addr.addr == other->m_Addr.addr && m_Addr.port == other->m_Addr.port)
        return true;
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003e6a0
void CGSAddress::Set(unsigned int ip, unsigned short port)
{
    SGSInAddr *p = &m_Addr;
    Reset();
    m_nPort = port;
    Format(ip, m_szIp);
    p->addr = ip;
    p->port = GSHtons(port);
}

// FUNCTION: MULTIPLAYER 0x1003e730
void CGSAddress::SetFrom(SGSInAddr *a)
{
    SGSInAddr *p = &m_Addr;
    *p = *a;
    m_nPort = GSNtohs(p->port);
    Format(p->addr, m_szIp);
}

// FUNCTION: MULTIPLAYER 0x1003e7c0
bool CGSAddress::Equals(SGSInAddr *a)
{
    if (m_Addr.addr == a->addr && m_Addr.port == a->port)
        return true;
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003e7e0
void CGSAddress::Copy(CGSAddress *from)
{
    if (from == this)
        return;
    m_Addr = from->m_Addr;
    m_nPort = from->m_nPort;
    CopyName(m_szIp, from->m_szIp, 0x10);
}

// FUNCTION: MULTIPLAYER 0x1003e830
// (the original inlines Set here, /Ob2; ours calls it, so the body is written out: FITTED form)
void CGSAddress::SetBroadcast(unsigned short port)
{
    SGSInAddr *p = &m_Addr;
    Reset();
    m_nPort = port;
    Format(INADDR_BROADCAST, m_szIp);
    p->addr = INADDR_BROADCAST;
    p->port = GSHtons(port);
}

// FUNCTION: MULTIPLAYER 0x1003e8e0
unsigned int CGSAddress::Resolve(const char *host)
{
    if (!host)
        return 0;
    if (!*host)
        return 0;
    unsigned int ip = inet_addr(host);
    if (ip != INADDR_NONE)
        return ip;
    hostent *h = gethostbyname(host);
    if (!h) {
        GSLog("Cannot resolve hostname\n");
        return 0;
    }
    return *(unsigned int *)h->h_addr_list[0];
}

// FUNCTION: MULTIPLAYER 0x1003e920
unsigned int CGSAddress::GetLocalIp()
{
    char name[0x81];
    if (gethostname(name, sizeof(name)) != 0)
        return 0;
    return Resolve(name);
}

// FUNCTION: MULTIPLAYER 0x1003e990
void CGSAddress::GetLocalIpString(char *text)
{
    unsigned int ip = GetLocalIp();
    if (ip)
        Format(ip, text);
    else
        CopyName(text, "127.0.0.1", 0x10);
}

// FUNCTION: MULTIPLAYER 0x1003ea00
bool CGSAddress::Lookup(const char *host, unsigned short port)
{
    SGSInAddr *p = &m_Addr;
    Reset();
    m_nPort = port;
    if (host && GSStrCmp(host, "0.0.0.0") != 0) {
        unsigned int ip = Resolve(host);
        Format(ip, m_szIp);
        if (ip) {
            p->addr = ip;
            p->port = GSHtons(port);
            return true;
        }
        return false;
    }
    p->port = GSHtons(port);
    GetLocalIpString(m_szIp);
    return true;
}
