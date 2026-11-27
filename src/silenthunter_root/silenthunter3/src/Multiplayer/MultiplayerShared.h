// MultiplayerShared.h - declarations shared by the Multiplayer.act controllers (reconstruction;
// the original header names are not attested).
#ifndef MULTIPLAYERSHARED_H
#define MULTIPLAYERSHARED_H

#include <stdio.h>
#include <string.h>
#include "../MessageNet/IMessageNet.h"

// Utils.dll's Trace, called through the import thunk (jmp [__imp_?Trace@@YAXPBDZZ], 0x100461e6):
// a plain declaration, not UTILS_API (that would call through [__imp_]).
void Trace(char const *fmt, ...);

// virtual-key codes used with sInput (windows.h is not included by the controllers)
#define MP_VK_CONTROL 0x11
#define MP_VK_F10     0x79

// Traffic counters returned by the messenger (MessageNet's IMessengerDll.h SNetStats; a member
// function returns it through a hidden pointer, which comes back in eax).
struct SNetStats { unsigned int count; unsigned int bytes; };

// A view of MsgNet::IMessenger with the slot types of MessageNet's own view (IMessengerDll.h:
// GetTime 7, GetSendStats 15, GetRecvStats 16); IMessageNet.h's client view has placeholder
// signatures there and the shared header is not changed for this.  FITTED (the cast): cast
// from MsgNet::GetDefaultMessenger().
class IMessengerStats
{
public:
    virtual int vf00(void *a) = 0;
    virtual int vf01(void *msg, int a, int b) = 0;
    virtual int vf02(void *msg) = 0;
    virtual int vf03(int a, int b) = 0;
    virtual int vf04(int a, int b) = 0;
    virtual int vf05() = 0;
    virtual int vf06() = 0;
    virtual float GetTime() = 0;                            // 7
    virtual int vf08(int a) = 0;
    virtual int vf09() = 0;
    virtual int vf10(int a) = 0;
    virtual int vf11() = 0;
    virtual int vf12(int a) = 0;
    virtual int vf13(int a) = 0;
    virtual int vf14(int a) = 0;
    virtual SNetStats GetSendStats(bool keep) = 0;          // 15
    virtual SNetStats GetRecvStats(bool keep) = 0;          // 16
};

// IIDManager's slot 18 as MessageNet's own view types it (IsServer, bool); the client view in
// IMessageNet.h returns int there.  FITTED (the cast): cast from MsgNet::GetDefaultIDManager().
class IIDManagerServer
{
public:
    virtual void s00() = 0; virtual void s01() = 0; virtual void s02() = 0; virtual void s03() = 0;
    virtual void s04() = 0; virtual void s05() = 0; virtual void s06() = 0; virtual void s07() = 0;
    virtual void s08() = 0; virtual void s09() = 0; virtual void s10() = 0; virtual void s11() = 0;
    virtual void s12() = 0; virtual void s13() = 0; virtual void s14() = 0; virtual void s15() = 0;
    virtual void s16() = 0; virtual void s17() = 0;
    virtual bool IsServer() = 0;                            // 18
};

// --- stage 2 (docs/stability/STABILITY_FIXES.md), Master.cpp ---
// A diagnostic line, appended to <user path>/MPStability.log with the fixes on (nothing with
// [Stability] Enabled=0); at most 200 lines per run.  Only abnormal cases write (MP-13, MP-20, MP-106,
// MP-118), so a normal session leaves no file.  Imports the plugin already has (fopen, fprintf, vsprintf).
void StabMpLog(const char *fmt, ...);
// MP-107: the master's worker-thread mutex (0 while no worker runs).
void *StabMasterMutex();
// MP-20 / MP-118: checks the counters once per master Action and logs what grew (under the mutex).
void StabMpPoll();
// MessageNet GetStat values added in stage 2 (MP-20; an unpatched MessageNet answers 0):
// 3 messages dropped because they did not fit an empty stream, 4 the last one's object type, 5 its size.
#define STAB_MSGSTAT_DROPPED      3
#define STAB_MSGSTAT_DROPTYPE     4
#define STAB_MSGSTAT_DROPSIZE     5
// A2-MP-09: 6 messages Send wrote (once per message, whatever the number of send passes; the MP-13 diagnostic).
#define STAB_MSGSTAT_SENTMSGS     6

#endif
