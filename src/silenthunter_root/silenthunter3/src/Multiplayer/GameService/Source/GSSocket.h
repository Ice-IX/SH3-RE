// GSSocket.h - the game-service library's socket address and socket (GSAddress.cpp, Multiplayer.act
// 0x1003e530-0x1003eaa7, vftable 0x1005351c; GSSocket.cpp, 0x1003de20-0x1003e51e, vftable 0x10053454).
// FITTED: the header, the file names and every name in it (no __FILE__, no log text names them).  Every member
// is out of line: the users call them (the .\Source objects are /Ob2 compiles, an inline body would be inlined).
// The address keeps a sockaddr_in (0x14 bytes are cleared and copied: the record below), its dotted text and the
// port in host order; the socket a TCP (1) or UDP (2) descriptor, a connected flag and the peer's address.
#ifndef GSSOCKET_H
#define GSSOCKET_H

#define GSSOCK_TCP  1
#define GSSOCK_UDP  2

// A sockaddr_in as the library copies it (0x14 bytes: FITTED, the original copies five dwords).
struct SGSInAddr
{
    short          family;      // +0x00
    unsigned short port;        // +0x02 (network order)
    unsigned int   addr;        // +0x04
    char           zero[8];     // +0x08
    int            extra;       // +0x10
};

class CGSAddress
{
public:
    SGSInAddr      m_Addr;      // +0x04
    char           m_szIp[0x10];// +0x18
    unsigned short m_nPort;     // +0x28 (host order)

    CGSAddress();
    virtual ~CGSAddress();
    void Reset();
    static unsigned int ParseIp(const char *text);
    static void Format(unsigned int ip, char *text);
    unsigned int GetIp();
    const char *GetString();
    unsigned short GetPort();
    void SetPort(unsigned short port);
    bool Equals(CGSAddress *other);
    void Set(unsigned int ip, unsigned short port);
    void SetFrom(SGSInAddr *a);
    bool Equals(SGSInAddr *a);
    void Copy(CGSAddress *from);
    void SetBroadcast(unsigned short port);
    static unsigned int Resolve(const char *host);
    static unsigned int GetLocalIp();
    static void GetLocalIpString(char *text);
    bool Lookup(const char *host, unsigned short port);
};

class CGSSocket
{
public:
    int            m_nType;     // +0x04: GSSOCK_TCP / GSSOCK_UDP
    unsigned int   m_hSocket;   // +0x08
    bool           m_bConnected;// +0x0C
    CGSAddress     m_Addr;      // +0x10: the peer

    CGSSocket();
    virtual ~CGSSocket();
    bool Accept(CGSSocket *to);
    int Recv(char *buf, int size);
    int RecvFrom(char *buf, int size, CGSAddress *from);
    bool Shutdown();
    bool Close();
    int GetError();
    bool IsPending();
    bool SetOption(int opt, bool value);
    bool SetBuffers(int send, int recv);
    bool Listen(int backlog);
    void Attach(CGSSocket *from);
    void Reset();
    bool GetLocal(CGSAddress *addr);
    bool Open(int type, CGSAddress *bind, bool retry);
    bool Connect(CGSAddress *to);
    bool ConnectTimed(CGSAddress *to, int seconds);         // stage 2 (MP-206), GSSocket.cpp
    int Send(char *data, int size);
    int SendTo(char *data, int size, CGSAddress *to);
};

#endif
