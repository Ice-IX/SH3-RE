// GSSocket.cpp - the game-service library's socket (Multiplayer.act, 0x1003de20-0x1003e51e, vftable 0x10053454;
// the object after GameServer.cpp, before GSAddress.cpp).  A TCP or UDP winsock descriptor with a connected flag and
// the peer's address (CGSAddress, called out of line: another object).  GetError 0x1003e020 is a bare
// `jmp [__imp_WSAGetLastError]` (a tail call, not an import thunk).  No __FILE__: the file name and every name are
// FITTED (GSSocket.h).  No /GS (docs/multiplayer.md).
#include <winsock2.h>
#include "../../../Kernel/Kernel.h"
#include "GSItem.h"
#include "GSSocket.h"
#include "../../../Stability/Stability.h"
void GSLog(const char *fmt, ...);                           // 0x10041430

// FUNCTION: MULTIPLAYER 0x1003de20
CGSSocket::CGSSocket()
{
    m_nType = 0;
    m_bConnected = false;
    m_hSocket = INVALID_SOCKET;
}

// FUNCTION: MULTIPLAYER 0x1003de50
CGSSocket::~CGSSocket()
{
}

// FUNCTION: MULTIPLAYER 0x1003de60
bool CGSSocket::Accept(CGSSocket *to)
{
    if (to) {
        sockaddr_in a;
        int len = sizeof(a);
        SOCKET s = accept(m_hSocket, (sockaddr *)&a, &len);
        if (s != INVALID_SOCKET) {
            to->m_nType = GSSOCK_TCP;
            to->m_hSocket = s;
            to->m_Addr.Set(a.sin_addr.s_addr, GSNtohs(a.sin_port));
            to->m_bConnected = true;
            return true;
        }
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003ded0
// FITTED form: the redundant `else n = -1;` (the original's second `or edi, -1` on the invalid-socket path)
int CGSSocket::Recv(char *buf, int size)
{
    int n = -1;
    sockaddr_in from;
    int len = sizeof(from);
    if (m_hSocket != INVALID_SOCKET) {
        if (m_nType == GSSOCK_TCP)
            n = recv(m_hSocket, buf, size, 0);
        if (m_nType == GSSOCK_UDP) {
            n = recvfrom(m_hSocket, buf, size, 0, (sockaddr *)&from, &len);
            if (m_bConnected && n > 0 && !m_Addr.Equals((SGSInAddr *)&from))
                return 0;
        }
    } else
        n = -1;
    return n;
}

// FUNCTION: MULTIPLAYER 0x1003df60
// FITTED form: the redundant `else n = -1;` (the original's own `or eax, -1` exit for the invalid socket)
int CGSSocket::RecvFrom(char *buf, int size, CGSAddress *from)
{
    sockaddr_in a;
    int len = sizeof(a);
    int n = -1;
    if (m_hSocket != INVALID_SOCKET) {
        if (m_nType == GSSOCK_UDP) {
            n = recvfrom(m_hSocket, buf, size, 0, (sockaddr *)&a, &len);
            if (n > 0 && from)
                from->SetFrom((SGSInAddr *)&a);
        }
    } else
        n = -1;
    return n;
}

// FUNCTION: MULTIPLAYER 0x1003dfd0
bool CGSSocket::Shutdown()
{
    if (m_hSocket != INVALID_SOCKET)
        shutdown(m_hSocket, SD_SEND);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003dff0
bool CGSSocket::Close()
{
    if (m_hSocket != INVALID_SOCKET)
        closesocket(m_hSocket);
    m_hSocket = INVALID_SOCKET;
    m_bConnected = false;
    m_Addr.Reset();
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003e020
int CGSSocket::GetError()
{
    return WSAGetLastError();
}

// FUNCTION: MULTIPLAYER 0x1003e030
bool CGSSocket::IsPending()
{
    return WSAGetLastError() == WSAEWOULDBLOCK ? true : false;
}

// FUNCTION: MULTIPLAYER 0x1003e040
bool CGSSocket::SetOption(int opt, bool value)
{
    switch (opt) {
    case 1: {
        u_long v = !value;
        return ioctlsocket(m_hSocket, FIONBIO, &v) != SOCKET_ERROR ? true : false;
    }
    case 2: {
        int v = !value;
        return setsockopt(m_hSocket, IPPROTO_TCP, TCP_NODELAY, (char *)&v, 4) != SOCKET_ERROR ? true : false;
    }
    case 3: {
        int v = value != 0;
        return setsockopt(m_hSocket, SOL_SOCKET, SO_BROADCAST, (char *)&v, 4) != SOCKET_ERROR ? true : false;
    }
    }
    return false;
}

// FUNCTION: MULTIPLAYER 0x1003e0e0
bool CGSSocket::SetBuffers(int send, int recv)
{
    if (send > 0 && setsockopt(m_hSocket, SOL_SOCKET, SO_SNDBUF, (char *)&send, 4) == SOCKET_ERROR)
        return false;
    if (recv > 0 && setsockopt(m_hSocket, SOL_SOCKET, SO_RCVBUF, (char *)&recv, 4) == SOCKET_ERROR)
        return false;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003e140
bool CGSSocket::Listen(int backlog)
{
    return listen(m_hSocket, backlog) != SOCKET_ERROR ? true : false;
}

// FUNCTION: MULTIPLAYER 0x1003e160
void CGSSocket::Attach(CGSSocket *from)
{
    if (!from || from == this)
        return;
    m_bConnected = from->m_bConnected;
    m_hSocket = from->m_hSocket;
    m_nType = from->m_nType;
    m_Addr.Copy(&from->m_Addr);
}

// FUNCTION: MULTIPLAYER 0x1003e190
void CGSSocket::Reset()
{
    m_bConnected = false;
    m_hSocket = INVALID_SOCKET;
    m_Addr.Reset();
}

// FUNCTION: MULTIPLAYER 0x1003e1b0
bool CGSSocket::GetLocal(CGSAddress *addr)
{
    if (!addr)
        return false;
    if (m_hSocket == INVALID_SOCKET)
        return false;
    sockaddr_in a;
    int len = sizeof(a);
    if (getsockname(m_hSocket, (sockaddr *)&a, &len) == SOCKET_ERROR)
        return false;
    addr->SetFrom((SGSInAddr *)&a);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003e200
// ??_GCGSSocket

// FUNCTION: MULTIPLAYER 0x1003e230
bool CGSSocket::Open(int type, CGSAddress *bind, bool retry)
{
    SOCKET s;
    m_nType = type;
    m_hSocket = INVALID_SOCKET;
    m_bConnected = false;
    if (type == GSSOCK_TCP)
        s = socket(AF_INET, type, IPPROTO_TCP);
    else if (type == GSSOCK_UDP)
        s = socket(AF_INET, type, IPPROTO_UDP);
    else
        s = INVALID_SOCKET;
    if (s == INVALID_SOCKET) {
        GSLog("Cannot create socket (mode %d).\n", m_nType);
        return false;
    }
    m_hSocket = s;
    if (type == GSSOCK_TCP)
        SetBuffers(0x80000, 0x80000);
    else if (type == GSSOCK_UDP)
        SetBuffers(0x40000, 0x40000);
    int r;
    if (!bind) {
        if (type != GSSOCK_UDP)
            return true;
        sockaddr_in a;
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = INADDR_ANY;
        a.sin_port = 0;
        r = ::bind(m_hSocket, (sockaddr *)&a, sizeof(a));
    } else {
        bool busy = false;
        unsigned short port = bind->GetPort();
        r = ::bind(m_hSocket, (sockaddr *)&bind->m_Addr, sizeof(sockaddr_in));
        if (retry) {
            if (r == SOCKET_ERROR && WSAGetLastError() == WSAEADDRINUSE)
                busy = true;
            int tries = 0;
            while (busy && tries < 10000) {
                tries++;
                port += 2;
                if (port == 0)
                    port = 0x400;
                else if (port == 1)
                    port = 0x401;
                bind->SetPort(port);
                r = ::bind(m_hSocket, (sockaddr *)&bind->m_Addr, sizeof(sockaddr_in));
                if (r != SOCKET_ERROR)
                    return true;
                if (WSAGetLastError() != WSAEADDRINUSE)
                    break;
            }
        }
    }
    if (r == SOCKET_ERROR) {
        GSLog("Cannot bind the socket\n");
        closesocket(s); STAB_DO(m_hSocket = INVALID_SOCKET)    // MP-207
        return false;
    }
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003e410
bool CGSSocket::Connect(CGSAddress *to)
{
    m_Addr.Copy(to);
    if (m_nType == GSSOCK_TCP) {
        if (m_bConnected)
            GSLog("Socket already connected, you should disconnect first\n");
        if (connect(m_hSocket, (sockaddr *)&m_Addr.m_Addr, sizeof(sockaddr_in)) != 0) {
            GSLog("Cannot establish connection(connect).\n");
            m_bConnected = false;
            return false;
        }
    }
    m_bConnected = true;
    return true;
}

// MP-206 (stage 2): Connect for a freshly opened, blocking TCP socket, with the wait bounded: a plain
// connect() to a host that drops the SYNs blocks the game thread for the system's connect timeout
// (about 21 s on Windows: SYNs at 0, 3 and 9 s).  Here the connect runs non-blocking and select() waits
// at most `seconds` for it; the socket is blocking again afterwards, as Connect leaves it.  A connect
// that succeeds (any answer within the limit) or is refused gives the same result as Connect.
bool CGSSocket::ConnectTimed(CGSAddress *to, int seconds)
{
    if (m_nType != GSSOCK_TCP || m_hSocket == INVALID_SOCKET)
        return Connect(to);
    u_long nb = 1;
    if (ioctlsocket(m_hSocket, FIONBIO, &nb) == SOCKET_ERROR)
        return Connect(to);
    m_Addr.Copy(to);
    if (m_bConnected)
        GSLog("Socket already connected, you should disconnect first\n");
    bool ok = connect(m_hSocket, (sockaddr *)&m_Addr.m_Addr, sizeof(sockaddr_in)) == 0;
    if (!ok && WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set w, e;
        FD_ZERO(&w);
        FD_ZERO(&e);
        FD_SET(m_hSocket, &w);
        FD_SET(m_hSocket, &e);
        timeval tv;
        tv.tv_sec = seconds;
        tv.tv_usec = 0;
        if (select(0, 0, &w, &e, &tv) > 0 && FD_ISSET(m_hSocket, &w)) {
            int err = -1;
            int len = sizeof(err);
            ok = getsockopt(m_hSocket, SOL_SOCKET, SO_ERROR, (char *)&err, &len) == 0 && err == 0;
        }
    }
    nb = 0;
    if (ioctlsocket(m_hSocket, FIONBIO, &nb) == SOCKET_ERROR)
        ok = false;
    if (!ok) {
        GSLog("Cannot establish connection(connect).\n");
        m_bConnected = false;
        return false;
    }
    m_bConnected = true;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1003e470
// (a single `return n;`: cl duplicates the return block, hence the original's `mov eax, edi` on the invalid-socket exit)
int CGSSocket::Send(char *data, int size)
{
    int n = -1;
    if (m_hSocket != INVALID_SOCKET) {
        if (m_nType == GSSOCK_TCP)
            n = send(m_hSocket, data, size, 0);
        if (m_nType == GSSOCK_UDP) {
            if (m_bConnected)
                n = sendto(m_hSocket, data, size, 0, (sockaddr *)&m_Addr.m_Addr, sizeof(sockaddr_in));
            else
                GSLog("Called send on UDP but not connected\n");
        }
    }
    return n;
}

// FUNCTION: MULTIPLAYER 0x1003e4f0
int CGSSocket::SendTo(char *data, int size, CGSAddress *to)
{
    int n = -1;
    if (m_hSocket != INVALID_SOCKET && m_nType == GSSOCK_UDP)
        n = sendto(m_hSocket, data, size, 0, (sockaddr *)&to->m_Addr, sizeof(sockaddr_in));
    return n;
}
