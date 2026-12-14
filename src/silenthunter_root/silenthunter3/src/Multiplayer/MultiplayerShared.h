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

// The messenger's traffic counters: MsgNet::IMessenger::GetSendStats / GetRecvStats (SNetStats, IMessengerDll.h).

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

// The object creator of a network message (FileTransfer.cpp's CFileMessage, NetworkTester.cpp's CNTMessage):
// statically initialised, registered by the dynamic initializer, as SH3Collisions' TColCreator (our name).
template <class T, unsigned short ID>
class TMPCreator : public MsgNet::IObjectCreator
{
public:
    TMPCreator() { Register(this); }
    virtual ~TMPCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual MsgNet::IBaseObject *CreateObject() { return new T(false); }
    virtual void OnUnRegister() {}
    virtual MsgNet::IObjectCreator *GetCreator() { return &T::s_creator; }
    static void operator delete(void *p) { EngFree(p); }
};

#endif
