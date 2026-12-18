// cServer.cpp - the editor connection: cServer (client: sends a request, receives the reply) and
// cAnswer (server: polled every frame, accepts one client and answers its requests through the
// virtual Answer; cEngAnswer in Load.cpp is the engine's implementation).  Also replays a
// recorded request stream from a file (cAnswer::Load).
//
// Kernel.dll .text 0x10046d60-0x100473e2 (the constructor is at 0x10047380, last).
//
// Packet format (both directions start with the same 0x2004-byte buffer):
//   request: int code, int arg, int size, then up to 0x1FF8 bytes of data (the rest follows)
//   reply:   int size, then up to 0x2000 bytes of data (the rest follows)
#include <winsock2.h>
#include <stdio.h>
#include <string.h>
#include "cServer.h"
#include "../../Stability/Stability.h"
#include "../LoadTimes.h"           // [Debug] LoadTimeLog: the time of each scene file
static timeval timeout;          // 0x1006ba38: zero, select() only polls

// Connects (TCP) to `h` (0: this machine) on port p + 5001.
// FUNCTION: KERNEL 0x10047380
cServer::cServer(char *h, int p)
{
    port = p + 5001;
    if (h == 0)
        gethostname(host, sizeof(host));
    else
        strcpy(host, h);
    sock = -1;
    response = 0;
    connected = false;
    Connect();
}

// FUNCTION: KERNEL 0x10046d60
cServer::~cServer()
{
    if (sock != -1)
        closesocket(sock);
    if (response)
        EngFree(response);
}

// FUNCTION: KERNEL 0x10046d90
bool cServer::Connect()
{
    sockaddr_in addr;
    hostent *he;
    if (connected)
        return true;
    if (sock != -1)
        closesocket(sock);
    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    he = gethostbyname(host);
    if (he && sock != -1) {
        memcpy(&addr.sin_addr, he->h_addr, he->h_length);
        addr.sin_family = he->h_addrtype;
        addr.sin_port = htons((u_short)port);
        connected = connect(sock, (sockaddr *)&addr, sizeof(addr)) == 0;
    }
    return connected;
}

// FUNCTION: KERNEL 0x10046e40
int cServer::Request(int code, int arg, char *data, int size)
{
    if (!Connect())
        return -1;
    *(int *)buffer = code;
    *(int *)(buffer + 4) = arg;
    *(int *)(buffer + 8) = size;
    int n = size < 0x1FF8 ? size : 0x1FF8;
    if (n)
        memcpy(buffer + 12, data, n);
    if (send(sock, buffer, n + 12, 0) == n + 12
        && (size <= n || send(sock, data + n, size - n, 0) == size - n)) {
        int got = recv(sock, buffer, 0x2004, 0) - 4;
        if (got >= 0) {
            int total = *(int *)buffer;
            if (total == 0)
                return 0;
            if (response)
                EngFree(response);
            response = (char *)operator new(total);
            memcpy(response, buffer + 4, got);
            char *p = response + got;
            int left = total - got;
            while (left) {
                int r = recv(sock, p, left, 0);
                if (r <= 0)
                    goto fail;
                p += r;
                left -= r;
            }
            return total;
        }
    }
fail:
    connected = false;
    return -1;
}

// FUNCTION: KERNEL 0x10046f80
char *cServer::GetResponseData()
{
    char *r = response;
    response = 0;
    return r;
}

// FUNCTION: KERNEL 0x10046fa0
cAnswer::cAnswer(int p)
{
    port = p + 5001;
    data = 0;
    sock = -1;
    connected = false;
}

// FUNCTION: KERNEL 0x10046fd0
cAnswer::~cAnswer()
{
    if (sock != -1)
        closesocket(sock);
    if (data)
        EngFree(data);
}

// FUNCTION: KERNEL 0x10047000
bool cAnswer::Poll()
{
    if (sock == -1) {
        sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock != -1) {
            sockaddr_in addr;
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = INADDR_ANY;
            addr.sin_port = htons((u_short)port);
            if (bind(sock, (sockaddr *)&addr, sizeof(addr)) == -1)
                goto fail;
            listen(sock, 1);
        }
        return false;
    }
    fd_set fds;
    fds.fd_array[0] = sock;
    fds.fd_count = 1;
    if (select((int)sock + 1, &fds, 0, 0, &timeout) != 1)
        return false;
    if (!connected) {
        if (!AcceptConnexion())
            goto fail;
        SOCKET s = sock;
        sock = accept(s, 0, 0);
        closesocket(s);
        connected = true;
        return true;
    }
    {
        struct Header { int code, arg, size; };
        int got = recv(sock, buffer, 0x2004, 0);
        if (got < 12)
            goto fail;
        Header h = *(Header *)buffer;
        if (h.size) {
            if (data)
                EngFree(data);
            data = (char *)operator new(h.size);
            dataSize = got - 12;
            memcpy(data, buffer + 12, dataSize);
            while (dataSize < h.size) {
                int r = recv(sock, data + dataSize, h.size - dataSize, 0);
                if (r <= 0)
                    goto fail;
                dataSize += r;
            }
        }
        int len = Answer(h.code, h.arg, h.size);
        *(int *)buffer = len;
        int n = len < 0x2000 ? len : 0x2000;
        if (n)
            memcpy(buffer + 4, data, n);
        if (send(sock, buffer, n + 4, 0) == n + 4) {
            len -= n;
            if (len <= 0 || send(sock, data + n, len, 0) == len)
                return true;
        }
    }
fail:
    connected = false;
    closesocket(sock);
    sock = -1;
    return false;
}

// FUNCTION: KERNEL 0x10047270
bool cAnswer::Load(char *file)
{
    bool ok = false;
    FILE *f = fopen(file, "rb");
    if (!f)
        return false;
    // [Debug] LoadTimeLog (LoadTimes.h): the file's time, its chunk bytes and the late-binding time of its passes
    LONGLONG lt0 = 0, ltOuterBind = 0;
    const char *ltOuter = 0;
    unsigned int ltBytes = 0;
    if (g_krnLtOn) {
        ltOuter = KrnLtSceneEnter(file);
        ltOuterBind = g_krnLtSceneBind;
        g_krnLtSceneBind = 0;
        lt0 = LtNow();
    }
    if (CheckVersion(f)) {
        unsigned int header[3];
        while (fread(header, 1, sizeof(header), f) == sizeof(header) && header[2] < 15000000) {
            dataSize = header[2];
            STAB_DO(if (!header[2] && data) { EngFree(data); data = 0; }) if (header[2]) {     // KRN-14: an empty chunk must not see the previous chunk's data (it is still dispatched: begin/end)
                if (data)
                    EngFree(data);
                data = (char *)operator new(header[2]);
                if (!data || fread(data, 1, header[2], f) != header[2])
                    break;
            }
            if (lt0)
                ltBytes += 12 + header[2];
            Answer(header[0], header[1], header[2]);
        }
        if (data)
            EngFree(data);
        data = 0;
        ok = true;
    }
    fclose(f);
    if (lt0) {
        LONGLONG bind = g_krnLtSceneBind;
        KrnLtFile(LT_SCENE, file, ltBytes, LtNow() - lt0, bind);
        g_krnLtSceneBind = ltOuterBind + bind;
        KrnLtSceneLeave(ltOuter);
    }
    return ok;
}
