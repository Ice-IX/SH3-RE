// cServer.h - the network library's own header: cServer and cAnswer as the DLL builds them.
// Kernel.h includes it: the one declaration of both classes, for the engine's clients and the DLL's other
// objects too.
//
// This object sees nothing else of Kernel.h. Without a declaration of operator delete[],
// cAnswer's ??_E calls the scalar operator delete on the vector path too (see Kernel.h).
#ifndef KERNEL_CSERVER_H
#define KERNEL_CSERVER_H

#include <stdio.h>
#include <stddef.h>             // uintptr_t (the sockets: SOCKET, X3)

#ifndef KERNEL_API              // (Kernel.h's, when it includes this header)
#define KERNEL_API __declspec(dllexport)
#endif

KERNEL_API void EngFree(void *p);

// vtable: [0] ~cAnswer [1] Answer (pure) [2] CheckVersion [3] AcceptConnexion
class KERNEL_API cAnswer
{
public:
    uintptr_t sock;            // +0x0004  listening socket, then the accepted one (-1: none); a SOCKET (X3: was an int)
    int  port;                 // +0x0008  param + 5001
    char buffer[0x2010 - 0x0C]; // +0x000C request: 3 ints + data; reply: length + data
    char *data;                // +0x2010  current chunk (EngAlloc'd; Answer may replace it)
    int   dataSize;            // +0x2014
    bool connected;            // +0x2018  a client was accepted

    virtual ~cAnswer();
    virtual int Answer(int, int, int) = 0;
    virtual bool CheckVersion(_iobuf *f) { return true; }
    virtual bool AcceptConnexion() { return true; }

    cAnswer(int port);
    bool Poll();
    bool Load(char *file);
};

class KERNEL_API cServer
{
public:
    uintptr_t sock;            // +0x0000  -1: none; a SOCKET (X3: was an int)
    int   port;                // +0x0004  param + 5001
    char  buffer[0x2004];      // +0x0008  request: 3 ints + data; reply: size + first data
    char  host[0x80];          // +0x200C
    char *response;            // +0x208C  EngAlloc'd reply (GetResponseData hands it over)
    bool  connected;           // +0x2090

    cServer(char *host, int port);
    ~cServer();
    int Request(int, int, char *, int);
    char *GetResponseData();
    char *AccesResponseData() { return response; }
private:
    bool Connect();
};

#endif // KERNEL_CSERVER_H
