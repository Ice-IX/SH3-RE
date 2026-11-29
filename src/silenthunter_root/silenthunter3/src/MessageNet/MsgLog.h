// MsgLog.h - communitypatches.ini [Debug] MessageLog (stage 3a WP8 item 6; docs/modernization/WP8_MESSAGELOG.md):
// a text log of every message MessageNet writes into a send stream, reads from a received packet and delivers
// locally, so that one replay (a save's message log, which a load plays back through the messenger) can be compared
// between two builds (re/tools/msglog_compare.py).  Included by Message.cpp only, after Stability.h and Messenger.h.
//
// Off (the default; also without communitypatches.ini): each hook is one test of a cached int; no file is opened,
// nothing is allocated or written.  The key is read once, at the first hook (the first Update), from the
// communitypatches.ini next to sh3.exe, as Stability.cpp reads [Stability] (the exe's SH3_StabilitySwitch export
// reads only that section, so the DLL reads its [Debug] key itself; the value rules are StabSwitchValue's).
// Independent of [Stability] Enabled and of [General] Enabled.
// On: <game folder>\MessageNet.log, rewritten at each start of the game, flushed at the end of every Update.
//
// One line per message, fields separated by one blank:
//   # ...                                                          comment lines (the first names the compiler)
//   S <n> g=<seq> t=<time> ty=<type> m=<machine> r=<0|1> x=<0|1> n=<bytes> <hex>   written into machine m's stream
//   R <n> g=<seq> t=<time> ty=<type> m=<machine> o=<0|1> n=<bytes> <hex>           read from a packet of machine m
//   D <n> g=<seq> t=<time> ty=<type> to=<id>.<machine>                   delivered locally (CMessenger::Deliver)
// <n> counts the lines of each letter from 1; g= counts all lines.  t= the messenger clock of the current Update
// (INetTransport::GetTime) as the 8 hex digits of the float's bits: during a load it is the save's own chunk time,
// so it is the same in every build; in live play it follows the frame times.  ty= the object type of the message's
// owner (IBaseObject::GetObjectType; also for a message addressed by ID; ffff: no object took it).  r= the reliable stream; x= sent as an
// MP-20 large message (a packet of its own); o= an object took the message (0: no creator or no object with that
// ID: skipped, as the original does).  <hex> the message's wire bytes from its 16-bit header on (Messenger.h: the
// header word, the object type or ID, then the body of IMessage::Serialize); a received message is cut at the end
// of its packet.
#ifndef MESSAGENET_MSGLOG_H
#define MESSAGENET_MSGLOG_H

#include <windows.h>
#include <stdio.h>
#include <string.h>

namespace MsgNet {

static int s_msgLog = -1;               // -1 not read yet, 0 off, 1 on
static FILE *s_msgLogFile;
static unsigned int s_msgLogSeq;        // g=
static unsigned int s_msgLogNum[3];     // S, R, D
static float s_msgLogNow;               // t=

static int MsgLogOpen()
{
    s_msgLog = 0;
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return 0;
    path[n] = 0;
    unsigned int dir = 0;
    for (unsigned int i = 0; path[i]; i++)
        if (path[i] == '\\' || path[i] == '/')
            dir = i + 1;
    StabCopy(path + dir, "communitypatches.ini", sizeof(path) - dir);
    char v[16];
    v[0] = 0;
    GetPrivateProfileStringA("Debug", "MessageLog", "", v, sizeof(v), path);
    if (!StabSwitchValue(v, 0))
        return 0;
    StabCopy(path + dir, "MessageNet.log", sizeof(path) - dir);
    s_msgLogFile = fopen(path, "w");
    if (!s_msgLogFile)
        return 0;
    fprintf(s_msgLogFile, "# MessageNet message log, format 1 (communitypatches.ini [Debug] MessageLog=1); _MSC_VER %d\n",
            (int)_MSC_VER);
    s_msgLog = 1;
    return 1;
}

static inline int MsgLogOn()
{
    return s_msgLog < 0 ? MsgLogOpen() : s_msgLog;
}

static unsigned int MsgLogTime()
{
    unsigned int bits;
    memcpy(&bits, &s_msgLogNow, sizeof(bits));
    return bits;
}

static void MsgLogBytes(const unsigned char *p, unsigned int n)
{
    static const char hex[] = "0123456789abcdef";
    char buf[2 * 256 + 1];
    while (n) {
        unsigned int k = n < 256 ? n : 256;
        for (unsigned int i = 0; i < k; i++) {
            buf[2 * i] = hex[p[i] >> 4];
            buf[2 * i + 1] = hex[p[i] & 15];
        }
        buf[2 * k] = 0;
        fprintf(s_msgLogFile, "%s", buf);
        p += k;
        n -= k;
    }
    fprintf(s_msgLogFile, "\n");
}

static void MsgLogSend(const unsigned char *p, unsigned int n, unsigned int type, unsigned int machine, bool reliable,
                       bool large)
{
    fprintf(s_msgLogFile, "S %u g=%u t=%08x ty=%04x m=%u r=%d x=%d n=%u ", ++s_msgLogNum[0], ++s_msgLogSeq,
            MsgLogTime(), type, machine, reliable ? 1 : 0, large ? 1 : 0, n);
    MsgLogBytes(p, n);
}

// p .. p + n: the message as the packet holds it, cut at the packet's end (size bytes from base)
static void MsgLogRecv(const void *base, unsigned int size, unsigned int start, unsigned int end, unsigned int type,
                       unsigned int machine, bool taken)
{
    if (start > size)
        start = size;
    if (end > size || end < start)
        end = size;
    fprintf(s_msgLogFile, "R %u g=%u t=%08x ty=%04x m=%u o=%d n=%u ", ++s_msgLogNum[1], ++s_msgLogSeq, MsgLogTime(),
            type, machine, taken ? 1 : 0, end - start);
    MsgLogBytes((const unsigned char *)base + start, end - start);
}

static void MsgLogDeliver(unsigned int type, SIDNet const &to)
{
    fprintf(s_msgLogFile, "D %u g=%u t=%08x ty=%04x to=%04x.%02x\n", ++s_msgLogNum[2], ++s_msgLogSeq, MsgLogTime(),
            type, (unsigned int)to.id, (unsigned int)to.machine);
}

// the owner's object type for ty= (ffff without one)
static unsigned int MsgLogType(IMessage *msg)
{
    IBaseObject *o = msg ? msg->GetOwner() : 0;
    return o ? o->GetObjectType() : 0xFFFF;
}

static void MsgLogFlush()
{
    fflush(s_msgLogFile);
}

} // namespace MsgNet

#endif // MESSAGENET_MSGLOG_H
