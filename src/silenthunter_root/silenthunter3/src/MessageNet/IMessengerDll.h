// IMessengerDll.h - the DLL's view of MsgNet::IMessenger (included by IMessageNet.h under
// MESSAGENET_EXPORTS; sh3.exe keeps the placeholder names of the client view).  Same slots;
// names chosen from the implementation CMessenger (Messenger.h), types exact (they decide
// the implementation's code, e.g. Post returns bool and takes a float delay).
// What each slot does is described at its definition in Message.cpp (CMessenger).
// SNetStats: messages and bytes sent or received since the last GetSendStats/GetRecvStats(false).
#ifndef MESSAGENET_IMESSENGERDLL_H
#define MESSAGENET_IMESSENGERDLL_H

class INetTransport;
struct SNetStats { unsigned int count; unsigned int bytes; };

class MSGNET_API IMessenger
{
public:
    virtual void DispatchToHandlers(IMessage *msg) = 0;                         // 0
    virtual bool Post(IMessage *msg, float delay, unsigned int reserved) = 0;   // 1
    virtual bool CancelMessage(IMessage *msg) = 0;                              // 2
    virtual void AddHandler(unsigned short type, IBaseObject *handler) = 0;     // 3
    virtual void RemoveHandler(unsigned short type, IBaseObject *handler) = 0;  // 4
    virtual int  Update() = 0;                                                  // 5
    virtual void Reset() = 0;                                                   // 6
    virtual float GetTime() = 0;                                                // 7
    virtual IIDManager *SetIDManager(IIDManager *idManager) = 0;                // 8
    virtual IIDManager *GetIDManager() = 0;                                     // 9
    virtual void SetTransport(INetTransport *transport) = 0;                    // 10
    virtual INetTransport *GetTransport() = 0;                                  // 11
    virtual void SetMaxQueue(unsigned int max) = 0;                             // 12
    virtual void SetEnabled(bool enabled) = 0;                                  // 13
    virtual unsigned int GetStat(int which) = 0;                                // 14
    virtual SNetStats GetSendStats(bool keep) = 0;                              // 15
    virtual SNetStats GetRecvStats(bool keep) = 0;                              // 16
    virtual ~IMessenger();

    IMessenger();
    static IMessenger *__cdecl CreateMessenger();
    static void __cdecl ReleaseMessenger(IMessenger *m);
};

#endif // MESSAGENET_IMESSENGERDLL_H
